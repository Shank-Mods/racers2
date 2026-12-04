// Host layer, portable backend of the audio interface (docs/platform-layer.md,
// stage 4; interface in platform/host/hostaudio.h, mixer entry points in
// platform/host/hostaudiomixer.h): DirectSound's buffers, 3D controls and
// position notifications on a software mixer in plain C++, fed to an output
// driver (hostaudiosdl.cpp, hostaudionull.cpp, later a console's).
// Compiled into portable builds that do not use DirectSound
// (LR2_HOST_AUDIO_DSOUND 0: SDL2 builds, non-Windows builds, the self-test).
// The retail-matching build compiles this file to an empty object.
//
// What it does, in DirectSound's terms:
// - Secondary buffers of 8- or 16-bit PCM, mono or stereo, any rate; the
//   samples are the bytes the game locks and writes (16-bit samples in the
//   host's byte order, which is DirectSound's little-endian on the PC).
//   Duplicates share the samples.
// - Each playing buffer is resampled to the output rate (linear
//   interpolation) at its frequency, scaled by its volume and pan (or, for a
//   3D buffer, by the distance model, the side it is heard on and the
//   Doppler shift), and summed with saturation.
// - The play cursor advances as the output is mixed; looping buffers wrap,
//   others stop at the end and go back to the start. Notification events
//   are signalled when the cursor passes their offsets (DSBPN_OFFSETSTOP
//   when the buffer stops).
// - 3D settings made with DS3D_DEFERRED take effect at the listener's
//   CommitDeferredSettings, DS3D_IMMEDIATE at once.
#include "portable.h"

#if LR2_PLATFORM_LAYER

#include "platform/host/hostaudiomixer.h"

#if !LR2_HOST_AUDIO_DSOUND

#include "platform/host/hostthread.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#if !defined(_WIN32)
// The 3D algorithms the game names, with DirectSound's values (dxguid.lib
// on Windows). The mixer has one algorithm (panning) whichever is asked.
const GUID DS3DALG_NO_VIRTUALIZATION = {0xc241333f, 0x1c1b, 0x11d2, {0x94, 0xf5, 0x00, 0xc0, 0x4f, 0xc2, 0x8a, 0xca}};
const GUID DS3DALG_HRTF_FULL = {0xc2413340, 0x1c1b, 0x11d2, {0x94, 0xf5, 0x00, 0xc0, 0x4f, 0xc2, 0x8a, 0xca}};
#endif

struct HostAudioVector {
	float m_x;
	float m_y;
	float m_z;
};

struct HostAudio3DState {
	HostAudioVector m_position;
	HostAudioVector m_velocity;
	float m_minimumDistance;
	float m_maximumDistance;
};

struct HostAudioListenerState {
	HostAudioVector m_position;
	HostAudioVector m_velocity;
	HostAudioVector m_front;
	HostAudioVector m_top;
	float m_dopplerFactor;
	float m_rolloffFactor;
	float m_distanceFactor;
};

// Sample memory, shared by a buffer and its duplicates.
struct HostAudioSamples {
	LegoS32 m_references;
	LegoU8* m_data;
	LegoU32 m_bytes;
};

struct HostAudioNotify {
	LegoU32 m_offset;
	HostEvent* m_event;
};

// The 3D and listener "interfaces" live inside their buffer and hold
// references on it, as DirectSound's do.
struct HostAudio3DBuffer {
	HostAudioBuffer* m_buffer;
};

struct HostAudioListener {
	HostAudioBuffer* m_buffer;
};

struct HostAudioBuffer {
	HostAudio* m_audio;
	HostAudioBuffer* m_next;
	LegoS32 m_references;
	LegoU32 m_flags;
	LegoBool32 m_primary;
	LegoU32 m_channels;
	LegoU32 m_bits;
	LegoU32 m_blockAlign;
	LegoU32 m_originalRate;
	HostAudioSamples* m_samples;
	LegoU32 m_frames;
	LegoS32 m_volume;
	LegoS32 m_pan;
	LegoU32 m_frequency;
	LegoBool32 m_playing;
	LegoBool32 m_looping;
	LegoU32 m_frame;    // play cursor, in frames
	LegoU32 m_fraction; // and 1/65536 frames
	HostAudioNotify* m_notify;
	LegoU32 m_notifyCount;
	HostAudio3DState m_3d;
	HostAudio3DState m_3dPending;
	HostAudio3DBuffer m_3dInterface;
	HostAudioListener m_listenerInterface;
};

struct HostAudio {
	LegoS32 m_references; // HostAudioRelease
	LegoS32 m_bufferCount;
	HostMutex* m_lock;
	HostAudioBuffer* m_buffers;
	HostAudioBuffer* m_primary;
	HostAudioListenerState m_listener;
	HostAudioListenerState m_listenerPending;
	LegoU32 m_outputRate;
	void* m_driver;
	LegoBool32 m_outputOpen;
	float m_mix[HOST_AUDIO_MIX_BLOCK * 2];
};

// The laws.

float HostAudioVolumeToGain(LegoS32 p_volume)
{
	if (p_volume <= DSBVOLUME_MIN) {
		return 0.0f;
	}
	if (p_volume >= DSBVOLUME_MAX) {
		return 1.0f;
	}
	return (float) pow(10.0, (double) p_volume / 2000.0);
}

void HostAudioPanToGains(LegoS32 p_pan, float* p_left, float* p_right)
{
	*p_left = 1.0f;
	*p_right = 1.0f;
	if (p_pan > 0) {
		*p_left = HostAudioVolumeToGain(-p_pan);
	}
	else if (p_pan < 0) {
		*p_right = HostAudioVolumeToGain(p_pan);
	}
}

float HostAudioDistanceGain(float p_distance, float p_minimum, float p_maximum, float p_rolloff)
{
	if (p_minimum <= 0.0f) {
		p_minimum = 0.0001f;
	}
	if (p_distance > p_maximum) {
		p_distance = p_maximum;
	}
	if (p_distance <= p_minimum) {
		return 1.0f;
	}
	float denominator = p_minimum + p_rolloff * (p_distance - p_minimum);
	if (denominator <= p_minimum) {
		return 1.0f;
	}
	return p_minimum / denominator;
}

void HostAudioSideToGains(float p_side, float* p_left, float* p_right)
{
	if (p_side > 1.0f) {
		p_side = 1.0f;
	}
	else if (p_side < -1.0f) {
		p_side = -1.0f;
	}
	float left = (float) sqrt((double) (1.0f - p_side));
	float right = (float) sqrt((double) (1.0f + p_side));
	*p_left = left > 1.0f ? 1.0f : left;
	*p_right = right > 1.0f ? 1.0f : right;
}

float HostAudioDopplerFactor(float p_sourceSpeed, float p_listenerSpeed, float p_dopplerFactor)
{
	float numerator = HOST_AUDIO_SPEED_OF_SOUND + p_listenerSpeed * p_dopplerFactor;
	float denominator = HOST_AUDIO_SPEED_OF_SOUND + p_sourceSpeed * p_dopplerFactor;
	if (denominator < 1.0f) {
		denominator = 1.0f;
	}
	float factor = numerator / denominator;
	if (factor < 0.5f) {
		factor = 0.5f;
	}
	else if (factor > 2.0f) {
		factor = 2.0f;
	}
	return factor;
}

// Small vector helpers.

static void SetVector(HostAudioVector* p_vector, float p_x, float p_y, float p_z)
{
	p_vector->m_x = p_x;
	p_vector->m_y = p_y;
	p_vector->m_z = p_z;
}

static float Dot(const HostAudioVector& p_a, const HostAudioVector& p_b)
{
	return p_a.m_x * p_b.m_x + p_a.m_y * p_b.m_y + p_a.m_z * p_b.m_z;
}

static HostAudioVector Cross(const HostAudioVector& p_a, const HostAudioVector& p_b)
{
	HostAudioVector result;
	result.m_x = p_a.m_y * p_b.m_z - p_a.m_z * p_b.m_y;
	result.m_y = p_a.m_z * p_b.m_x - p_a.m_x * p_b.m_z;
	result.m_z = p_a.m_x * p_b.m_y - p_a.m_y * p_b.m_x;
	return result;
}

static float Length(const HostAudioVector& p_vector)
{
	return (float) sqrt((double) Dot(p_vector, p_vector));
}

// Device bookkeeping.

static void FreeDeviceIfUnused(HostAudio* p_audio)
{
	// Called with the lock released. The device's memory stays while any
	// buffer is alive (a buffer released after the device still finds its
	// lock).
	if (p_audio->m_references == 0 && p_audio->m_bufferCount == 0) {
		HostDestroyMutex(p_audio->m_lock);
		free(p_audio);
	}
}

HRESULT HostAudioCreate(HostAudio** p_audio)
{
	*p_audio = NULL;
	HostAudio* audio = (HostAudio*) malloc(sizeof(HostAudio));
	if (audio == NULL) {
		return DSERR_OUTOFMEMORY;
	}
	memset(audio, 0, sizeof(HostAudio));
	audio->m_references = 1;
	audio->m_lock = HostCreateMutex();
	HostAudioListenerState& listener = audio->m_listener;
	SetVector(&listener.m_front, 0.0f, 0.0f, 1.0f);
	SetVector(&listener.m_top, 0.0f, 1.0f, 0.0f);
	listener.m_dopplerFactor = DS3D_DEFAULTDOPPLERFACTOR;
	listener.m_rolloffFactor = DS3D_DEFAULTROLLOFFFACTOR;
	listener.m_distanceFactor = DS3D_DEFAULTDISTANCEFACTOR;
	audio->m_listenerPending = listener;
	audio->m_outputRate = 44100;
	if (!HostAudioOutputOpen(audio, &audio->m_outputRate, &audio->m_driver)) {
		HostDestroyMutex(audio->m_lock);
		free(audio);
		return DSERR_NODRIVER;
	}
	audio->m_outputOpen = TRUE;
	*p_audio = audio;
	return DS_OK;
}

HRESULT HostAudioSetCooperativeLevel(HostAudio* p_audio, HWND p_window, DWORD p_level)
{
	(void) p_audio;
	(void) p_window;
	(void) p_level;
	return DS_OK;
}

static HostAudioBuffer* NewBuffer(HostAudio* p_audio)
{
	HostAudioBuffer* buffer = (HostAudioBuffer*) malloc(sizeof(HostAudioBuffer));
	if (buffer == NULL) {
		return NULL;
	}
	memset(buffer, 0, sizeof(HostAudioBuffer));
	buffer->m_audio = p_audio;
	buffer->m_references = 1;
	buffer->m_3dInterface.m_buffer = buffer;
	buffer->m_listenerInterface.m_buffer = buffer;
	buffer->m_3d.m_minimumDistance = DS3D_DEFAULTMINDISTANCE;
	buffer->m_3d.m_maximumDistance = DS3D_DEFAULTMAXDISTANCE;
	buffer->m_3dPending = buffer->m_3d;
	return buffer;
}

static void LinkBuffer(HostAudio* p_audio, HostAudioBuffer* p_buffer)
{
	p_buffer->m_next = p_audio->m_buffers;
	p_audio->m_buffers = p_buffer;
	p_audio->m_bufferCount++;
}

HRESULT HostAudioCreateBuffer(HostAudio* p_audio, LPCDSBUFFERDESC p_description, HostAudioBuffer** p_buffer)
{
	*p_buffer = NULL;
	if (p_description == NULL || p_description->dwSize < 0x24) {
		return DSERR_INVALIDPARAM;
	}
	DWORD flags = p_description->dwFlags;
	HostLockMutex(p_audio->m_lock);
	if ((flags & DSBCAPS_PRIMARYBUFFER) != 0) {
		if (p_description->dwBufferBytes != 0 || p_description->lpwfxFormat != NULL) {
			HostUnlockMutex(p_audio->m_lock);
			return DSERR_INVALIDPARAM;
		}
		HostAudioBuffer* primary = p_audio->m_primary;
		if (primary != NULL) {
			primary->m_references++;
			primary->m_flags |= flags;
		}
		else {
			primary = NewBuffer(p_audio);
			if (primary == NULL) {
				HostUnlockMutex(p_audio->m_lock);
				return DSERR_OUTOFMEMORY;
			}
			primary->m_primary = TRUE;
			primary->m_flags = flags;
			primary->m_channels = 2;
			primary->m_bits = 16;
			primary->m_blockAlign = 4;
			primary->m_originalRate = p_audio->m_outputRate;
			LinkBuffer(p_audio, primary);
			p_audio->m_primary = primary;
		}
		HostUnlockMutex(p_audio->m_lock);
		*p_buffer = primary;
		return DS_OK;
	}

	const WAVEFORMATEX* format = p_description->lpwfxFormat;
	if (format == NULL || format->wFormatTag != WAVE_FORMAT_PCM || format->nChannels < 1 || format->nChannels > 2 ||
		(format->wBitsPerSample != 8 && format->wBitsPerSample != 16) || format->nSamplesPerSec < DSBFREQUENCY_MIN ||
		format->nSamplesPerSec > DSBFREQUENCY_MAX ||
		format->nBlockAlign != format->nChannels * (format->wBitsPerSample / 8)) {
		HostUnlockMutex(p_audio->m_lock);
		return DSERR_BADFORMAT;
	}
	if (p_description->dwBufferBytes < DSBSIZE_MIN || p_description->dwBufferBytes > DSBSIZE_MAX ||
		((flags & DSBCAPS_CTRL3D) != 0 && (format->nChannels != 1 || (flags & DSBCAPS_CTRLPAN) != 0))) {
		HostUnlockMutex(p_audio->m_lock);
		return DSERR_INVALIDPARAM;
	}
	HostAudioBuffer* buffer = NewBuffer(p_audio);
	HostAudioSamples* samples = (HostAudioSamples*) malloc(sizeof(HostAudioSamples));
	LegoU8* data = (LegoU8*) malloc(p_description->dwBufferBytes);
	if (buffer == NULL || samples == NULL || data == NULL) {
		free(buffer);
		free(samples);
		free(data);
		HostUnlockMutex(p_audio->m_lock);
		return DSERR_OUTOFMEMORY;
	}
	memset(data, format->wBitsPerSample == 8 ? 0x80 : 0, p_description->dwBufferBytes);
	samples->m_references = 1;
	samples->m_data = data;
	samples->m_bytes = p_description->dwBufferBytes;
	buffer->m_flags = flags;
	buffer->m_channels = format->nChannels;
	buffer->m_bits = format->wBitsPerSample;
	buffer->m_blockAlign = format->nBlockAlign;
	buffer->m_originalRate = format->nSamplesPerSec;
	buffer->m_frequency = format->nSamplesPerSec;
	buffer->m_samples = samples;
	buffer->m_frames = samples->m_bytes / buffer->m_blockAlign;
	LinkBuffer(p_audio, buffer);
	HostUnlockMutex(p_audio->m_lock);
	*p_buffer = buffer;
	return DS_OK;
}

HRESULT HostAudioDuplicateBuffer(HostAudio* p_audio, HostAudioBuffer* p_source, HostAudioBuffer** p_copy)
{
	*p_copy = NULL;
	if (p_source == NULL || p_source->m_primary) {
		return DSERR_INVALIDCALL;
	}
	HostLockMutex(p_audio->m_lock);
	HostAudioBuffer* copy = NewBuffer(p_audio);
	if (copy == NULL) {
		HostUnlockMutex(p_audio->m_lock);
		return DSERR_OUTOFMEMORY;
	}
	copy->m_flags = p_source->m_flags;
	copy->m_channels = p_source->m_channels;
	copy->m_bits = p_source->m_bits;
	copy->m_blockAlign = p_source->m_blockAlign;
	copy->m_originalRate = p_source->m_originalRate;
	copy->m_frequency = p_source->m_originalRate;
	copy->m_samples = p_source->m_samples;
	copy->m_samples->m_references++;
	copy->m_frames = p_source->m_frames;
	LinkBuffer(p_audio, copy);
	HostUnlockMutex(p_audio->m_lock);
	*p_copy = copy;
	return DS_OK;
}

HRESULT HostAudioCompact(HostAudio* p_audio)
{
	(void) p_audio;
	return DS_OK;
}

ULONG HostAudioRelease(HostAudio* p_audio)
{
	if (p_audio->m_references == 1 && p_audio->m_outputOpen) {
		// Stop the output first: its thread takes the lock to mix.
		HostAudioOutputClose(p_audio, p_audio->m_driver);
		p_audio->m_outputOpen = FALSE;
	}
	HostLockMutex(p_audio->m_lock);
	LegoS32 references = --p_audio->m_references;
	HostUnlockMutex(p_audio->m_lock);
	if (references == 0) {
		FreeDeviceIfUnused(p_audio);
	}
	return (ULONG) references;
}

// Buffers.

HRESULT HostAudioBufferSetFormat(HostAudioBuffer* p_buffer, LPCWAVEFORMATEX p_format)
{
	if (!p_buffer->m_primary) {
		return DSERR_INVALIDCALL;
	}
	if (p_format == NULL || p_format->wFormatTag != WAVE_FORMAT_PCM) {
		return DSERR_BADFORMAT;
	}
	// The output keeps its own format; the mixer converts to it.
	return DS_OK;
}

HRESULT HostAudioBufferLock(
	HostAudioBuffer* p_buffer,
	DWORD p_offset,
	DWORD p_bytes,
	LPVOID* p_first,
	LPDWORD p_firstBytes,
	LPVOID* p_second,
	LPDWORD p_secondBytes,
	DWORD p_flags
)
{
	if (p_first == NULL || p_firstBytes == NULL || p_buffer->m_primary || p_buffer->m_samples == NULL) {
		return DSERR_INVALIDPARAM;
	}
	LegoU32 size = p_buffer->m_samples->m_bytes;
	if ((p_flags & DSBLOCK_FROMWRITECURSOR) != 0) {
		DWORD write = 0;
		HostAudioBufferGetCurrentPosition(p_buffer, NULL, &write);
		p_offset = write;
	}
	if ((p_flags & DSBLOCK_ENTIREBUFFER) != 0) {
		p_bytes = size;
	}
	if (p_offset >= size || p_bytes == 0 || p_bytes > size) {
		return DSERR_INVALIDPARAM;
	}
	LegoU8* data = p_buffer->m_samples->m_data;
	LegoU32 first = size - p_offset;
	if (first > p_bytes) {
		first = p_bytes;
	}
	*p_first = data + p_offset;
	*p_firstBytes = first;
	if (p_second != NULL) {
		LegoU32 second = p_bytes - first;
		*p_second = second != 0 ? data : NULL;
		if (p_secondBytes != NULL) {
			*p_secondBytes = second;
		}
	}
	else if (p_secondBytes != NULL) {
		*p_secondBytes = 0;
	}
	return DS_OK;
}

HRESULT HostAudioBufferUnlock(
	HostAudioBuffer* p_buffer,
	LPVOID p_first,
	DWORD p_firstBytes,
	LPVOID p_second,
	DWORD p_secondBytes
)
{
	if (p_buffer->m_samples == NULL) {
		return DSERR_INVALIDPARAM;
	}
	LegoU8* start = p_buffer->m_samples->m_data;
	LegoU8* end = start + p_buffer->m_samples->m_bytes;
	if (p_first != NULL && ((LegoU8*) p_first < start || (LegoU8*) p_first + p_firstBytes > end)) {
		return DSERR_INVALIDPARAM;
	}
	if (p_second != NULL && ((LegoU8*) p_second != start || (LegoU8*) p_second + p_secondBytes > end)) {
		return DSERR_INVALIDPARAM;
	}
	return DS_OK;
}

HRESULT HostAudioBufferPlay(HostAudioBuffer* p_buffer, DWORD p_reserved, DWORD p_priority, DWORD p_flags)
{
	(void) p_reserved;
	(void) p_priority;
	if (p_buffer->m_primary) {
		return DS_OK;
	}
	HostLockMutex(p_buffer->m_audio->m_lock);
	p_buffer->m_looping = (p_flags & DSBPLAY_LOOPING) != 0;
	p_buffer->m_playing = TRUE;
	HostUnlockMutex(p_buffer->m_audio->m_lock);
	return DS_OK;
}

static void SignalStopNotifications(HostAudioBuffer* p_buffer)
{
	for (LegoU32 i = 0; i < p_buffer->m_notifyCount; ++i) {
		if (p_buffer->m_notify[i].m_offset == DSBPN_OFFSETSTOP && p_buffer->m_notify[i].m_event != NULL) {
			HostSignalEvent(p_buffer->m_notify[i].m_event);
		}
	}
}

HRESULT HostAudioBufferStop(HostAudioBuffer* p_buffer)
{
	if (p_buffer->m_primary) {
		return DS_OK;
	}
	HostLockMutex(p_buffer->m_audio->m_lock);
	if (p_buffer->m_playing) {
		p_buffer->m_playing = FALSE;
		SignalStopNotifications(p_buffer);
	}
	HostUnlockMutex(p_buffer->m_audio->m_lock);
	return DS_OK;
}

HRESULT HostAudioBufferGetStatus(HostAudioBuffer* p_buffer, LPDWORD p_status)
{
	if (p_status == NULL) {
		return DSERR_INVALIDPARAM;
	}
	HostLockMutex(p_buffer->m_audio->m_lock);
	DWORD status = 0;
	if (p_buffer->m_playing) {
		status |= DSBSTATUS_PLAYING;
		if (p_buffer->m_looping) {
			status |= DSBSTATUS_LOOPING;
		}
	}
	HostUnlockMutex(p_buffer->m_audio->m_lock);
	*p_status = status;
	return DS_OK;
}

HRESULT HostAudioBufferGetCurrentPosition(HostAudioBuffer* p_buffer, LPDWORD p_play, LPDWORD p_write)
{
	if (p_buffer->m_primary || p_buffer->m_samples == NULL) {
		if (p_play != NULL) {
			*p_play = 0;
		}
		if (p_write != NULL) {
			*p_write = 0;
		}
		return DS_OK;
	}
	HostLockMutex(p_buffer->m_audio->m_lock);
	LegoU32 play = p_buffer->m_frame * p_buffer->m_blockAlign;
	// The write cursor: about 10 ms ahead, where the mixer has not read yet.
	LegoU32 lead = (p_buffer->m_frequency / 100 + 1) * p_buffer->m_blockAlign;
	LegoU32 size = p_buffer->m_samples->m_bytes;
	HostUnlockMutex(p_buffer->m_audio->m_lock);
	if (p_play != NULL) {
		*p_play = play;
	}
	if (p_write != NULL) {
		*p_write = (play + (p_buffer->m_playing ? lead : 0)) % size;
	}
	return DS_OK;
}

HRESULT HostAudioBufferSetCurrentPosition(HostAudioBuffer* p_buffer, DWORD p_offset)
{
	if (p_buffer->m_primary || p_buffer->m_samples == NULL) {
		return DSERR_INVALIDCALL;
	}
	if (p_offset >= p_buffer->m_samples->m_bytes) {
		return DSERR_INVALIDPARAM;
	}
	HostLockMutex(p_buffer->m_audio->m_lock);
	p_buffer->m_frame = p_offset / p_buffer->m_blockAlign;
	p_buffer->m_fraction = 0;
	HostUnlockMutex(p_buffer->m_audio->m_lock);
	return DS_OK;
}

HRESULT HostAudioBufferSetVolume(HostAudioBuffer* p_buffer, LONG p_volume)
{
	if ((p_buffer->m_flags & DSBCAPS_CTRLVOLUME) == 0) {
		return DSERR_CONTROLUNAVAIL;
	}
	if (p_volume < DSBVOLUME_MIN || p_volume > DSBVOLUME_MAX) {
		return DSERR_INVALIDPARAM;
	}
	p_buffer->m_volume = p_volume;
	return DS_OK;
}

HRESULT HostAudioBufferSetPan(HostAudioBuffer* p_buffer, LONG p_pan)
{
	if ((p_buffer->m_flags & DSBCAPS_CTRLPAN) == 0) {
		return DSERR_CONTROLUNAVAIL;
	}
	if (p_pan < DSBPAN_LEFT || p_pan > DSBPAN_RIGHT) {
		return DSERR_INVALIDPARAM;
	}
	p_buffer->m_pan = p_pan;
	return DS_OK;
}

HRESULT HostAudioBufferSetFrequency(HostAudioBuffer* p_buffer, DWORD p_frequency)
{
	if ((p_buffer->m_flags & DSBCAPS_CTRLFREQUENCY) == 0 || p_buffer->m_primary) {
		return DSERR_CONTROLUNAVAIL;
	}
	if (p_frequency == DSBFREQUENCY_ORIGINAL) {
		p_frequency = p_buffer->m_originalRate;
	}
	if (p_frequency < DSBFREQUENCY_MIN || p_frequency > DSBFREQUENCY_MAX) {
		return DSERR_INVALIDPARAM;
	}
	p_buffer->m_frequency = p_frequency;
	return DS_OK;
}

HRESULT HostAudioBufferGetFrequency(HostAudioBuffer* p_buffer, LPDWORD p_frequency)
{
	if ((p_buffer->m_flags & DSBCAPS_CTRLFREQUENCY) == 0 || p_buffer->m_primary) {
		return DSERR_CONTROLUNAVAIL;
	}
	if (p_frequency == NULL) {
		return DSERR_INVALIDPARAM;
	}
	*p_frequency = p_buffer->m_frequency;
	return DS_OK;
}

HRESULT HostAudioBufferSetNotificationPositions(
	HostAudioBuffer* p_buffer,
	DWORD p_count,
	LPCDSBPOSITIONNOTIFY p_positions
)
{
	if ((p_buffer->m_flags & DSBCAPS_CTRLPOSITIONNOTIFY) == 0 || p_buffer->m_primary) {
		return E_NOINTERFACE;
	}
	if (p_count != 0 && p_positions == NULL) {
		return DSERR_INVALIDPARAM;
	}
	LegoU32 i;
	for (i = 0; i < p_count; ++i) {
		if (p_positions[i].dwOffset != DSBPN_OFFSETSTOP && p_positions[i].dwOffset >= p_buffer->m_samples->m_bytes) {
			return DSERR_INVALIDPARAM;
		}
	}
	HostAudioNotify* notify = NULL;
	if (p_count != 0) {
		notify = (HostAudioNotify*) malloc(p_count * sizeof(HostAudioNotify));
		if (notify == NULL) {
			return DSERR_OUTOFMEMORY;
		}
		for (i = 0; i < p_count; ++i) {
			notify[i].m_offset = p_positions[i].dwOffset;
			notify[i].m_event = (HostEvent*) p_positions[i].hEventNotify;
		}
	}
	HostLockMutex(p_buffer->m_audio->m_lock);
	if (p_buffer->m_playing) {
		HostUnlockMutex(p_buffer->m_audio->m_lock);
		free(notify);
		return DSERR_INVALIDCALL;
	}
	free(p_buffer->m_notify);
	p_buffer->m_notify = notify;
	p_buffer->m_notifyCount = p_count;
	HostUnlockMutex(p_buffer->m_audio->m_lock);
	return DS_OK;
}

HRESULT HostAudioBufferGet3DBuffer(HostAudioBuffer* p_buffer, HostAudio3DBuffer** p_buffer3d)
{
	*p_buffer3d = NULL;
	if ((p_buffer->m_flags & DSBCAPS_CTRL3D) == 0 || p_buffer->m_primary) {
		return E_NOINTERFACE;
	}
	HostLockMutex(p_buffer->m_audio->m_lock);
	p_buffer->m_references++;
	HostUnlockMutex(p_buffer->m_audio->m_lock);
	*p_buffer3d = &p_buffer->m_3dInterface;
	return DS_OK;
}

HRESULT HostAudioBufferGetListener(HostAudioBuffer* p_buffer, HostAudioListener** p_listener)
{
	*p_listener = NULL;
	if ((p_buffer->m_flags & DSBCAPS_CTRL3D) == 0 || !p_buffer->m_primary) {
		return E_NOINTERFACE;
	}
	HostLockMutex(p_buffer->m_audio->m_lock);
	p_buffer->m_references++;
	HostUnlockMutex(p_buffer->m_audio->m_lock);
	*p_listener = &p_buffer->m_listenerInterface;
	return DS_OK;
}

ULONG HostAudioBufferRelease(HostAudioBuffer* p_buffer)
{
	HostAudio* audio = p_buffer->m_audio;
	HostLockMutex(audio->m_lock);
	LegoS32 references = --p_buffer->m_references;
	if (references == 0) {
		HostAudioBuffer** link = &audio->m_buffers;
		while (*link != NULL && *link != p_buffer) {
			link = &(*link)->m_next;
		}
		if (*link == p_buffer) {
			*link = p_buffer->m_next;
		}
		if (audio->m_primary == p_buffer) {
			audio->m_primary = NULL;
		}
		audio->m_bufferCount--;
		HostAudioSamples* samples = p_buffer->m_samples;
		if (samples != NULL && --samples->m_references == 0) {
			free(samples->m_data);
			free(samples);
		}
		free(p_buffer->m_notify);
		free(p_buffer);
	}
	HostUnlockMutex(audio->m_lock);
	if (references == 0) {
		FreeDeviceIfUnused(audio);
	}
	return (ULONG) references;
}

// 3D buffers.

static HostAudio3DState* Choose3DState(HostAudio3DBuffer* p_buffer, DWORD p_apply)
{
	return p_apply == DS3D_IMMEDIATE ? &p_buffer->m_buffer->m_3d : &p_buffer->m_buffer->m_3dPending;
}

HRESULT HostAudio3DBufferSetPosition(
	HostAudio3DBuffer* p_buffer,
	D3DVALUE p_x,
	D3DVALUE p_y,
	D3DVALUE p_z,
	DWORD p_apply
)
{
	HostAudio* audio = p_buffer->m_buffer->m_audio;
	HostLockMutex(audio->m_lock);
	SetVector(&p_buffer->m_buffer->m_3dPending.m_position, p_x, p_y, p_z);
	SetVector(&Choose3DState(p_buffer, p_apply)->m_position, p_x, p_y, p_z);
	HostUnlockMutex(audio->m_lock);
	return DS_OK;
}

HRESULT HostAudio3DBufferSetVelocity(
	HostAudio3DBuffer* p_buffer,
	D3DVALUE p_x,
	D3DVALUE p_y,
	D3DVALUE p_z,
	DWORD p_apply
)
{
	HostAudio* audio = p_buffer->m_buffer->m_audio;
	HostLockMutex(audio->m_lock);
	SetVector(&p_buffer->m_buffer->m_3dPending.m_velocity, p_x, p_y, p_z);
	SetVector(&Choose3DState(p_buffer, p_apply)->m_velocity, p_x, p_y, p_z);
	HostUnlockMutex(audio->m_lock);
	return DS_OK;
}

HRESULT HostAudio3DBufferSetMinDistance(HostAudio3DBuffer* p_buffer, D3DVALUE p_distance, DWORD p_apply)
{
	if (!(p_distance > 0.0f)) {
		return DSERR_INVALIDPARAM;
	}
	HostAudio* audio = p_buffer->m_buffer->m_audio;
	HostLockMutex(audio->m_lock);
	p_buffer->m_buffer->m_3dPending.m_minimumDistance = p_distance;
	Choose3DState(p_buffer, p_apply)->m_minimumDistance = p_distance;
	HostUnlockMutex(audio->m_lock);
	return DS_OK;
}

HRESULT HostAudio3DBufferSetMaxDistance(HostAudio3DBuffer* p_buffer, D3DVALUE p_distance, DWORD p_apply)
{
	if (!(p_distance > 0.0f)) {
		return DSERR_INVALIDPARAM;
	}
	HostAudio* audio = p_buffer->m_buffer->m_audio;
	HostLockMutex(audio->m_lock);
	p_buffer->m_buffer->m_3dPending.m_maximumDistance = p_distance;
	Choose3DState(p_buffer, p_apply)->m_maximumDistance = p_distance;
	HostUnlockMutex(audio->m_lock);
	return DS_OK;
}

ULONG HostAudio3DBufferRelease(HostAudio3DBuffer* p_buffer)
{
	return HostAudioBufferRelease(p_buffer->m_buffer);
}

// The listener.

static HostAudioListenerState* ChooseListenerState(HostAudioListener* p_listener, DWORD p_apply)
{
	HostAudio* audio = p_listener->m_buffer->m_audio;
	return p_apply == DS3D_IMMEDIATE ? &audio->m_listener : &audio->m_listenerPending;
}

HRESULT HostAudioListenerSetPosition(
	HostAudioListener* p_listener,
	D3DVALUE p_x,
	D3DVALUE p_y,
	D3DVALUE p_z,
	DWORD p_apply
)
{
	HostAudio* audio = p_listener->m_buffer->m_audio;
	HostLockMutex(audio->m_lock);
	SetVector(&audio->m_listenerPending.m_position, p_x, p_y, p_z);
	SetVector(&ChooseListenerState(p_listener, p_apply)->m_position, p_x, p_y, p_z);
	HostUnlockMutex(audio->m_lock);
	return DS_OK;
}

HRESULT HostAudioListenerSetVelocity(
	HostAudioListener* p_listener,
	D3DVALUE p_x,
	D3DVALUE p_y,
	D3DVALUE p_z,
	DWORD p_apply
)
{
	HostAudio* audio = p_listener->m_buffer->m_audio;
	HostLockMutex(audio->m_lock);
	SetVector(&audio->m_listenerPending.m_velocity, p_x, p_y, p_z);
	SetVector(&ChooseListenerState(p_listener, p_apply)->m_velocity, p_x, p_y, p_z);
	HostUnlockMutex(audio->m_lock);
	return DS_OK;
}

HRESULT HostAudioListenerSetOrientation(
	HostAudioListener* p_listener,
	D3DVALUE p_frontX,
	D3DVALUE p_frontY,
	D3DVALUE p_frontZ,
	D3DVALUE p_topX,
	D3DVALUE p_topY,
	D3DVALUE p_topZ,
	DWORD p_apply
)
{
	HostAudio* audio = p_listener->m_buffer->m_audio;
	HostLockMutex(audio->m_lock);
	SetVector(&audio->m_listenerPending.m_front, p_frontX, p_frontY, p_frontZ);
	SetVector(&audio->m_listenerPending.m_top, p_topX, p_topY, p_topZ);
	HostAudioListenerState* state = ChooseListenerState(p_listener, p_apply);
	SetVector(&state->m_front, p_frontX, p_frontY, p_frontZ);
	SetVector(&state->m_top, p_topX, p_topY, p_topZ);
	HostUnlockMutex(audio->m_lock);
	return DS_OK;
}

HRESULT HostAudioListenerSetDopplerFactor(HostAudioListener* p_listener, D3DVALUE p_factor, DWORD p_apply)
{
	if (p_factor < 0.0f || p_factor > 10.0f) {
		return DSERR_INVALIDPARAM;
	}
	HostAudio* audio = p_listener->m_buffer->m_audio;
	HostLockMutex(audio->m_lock);
	audio->m_listenerPending.m_dopplerFactor = p_factor;
	ChooseListenerState(p_listener, p_apply)->m_dopplerFactor = p_factor;
	HostUnlockMutex(audio->m_lock);
	return DS_OK;
}

HRESULT HostAudioListenerCommitDeferredSettings(HostAudioListener* p_listener)
{
	HostAudio* audio = p_listener->m_buffer->m_audio;
	HostLockMutex(audio->m_lock);
	audio->m_listener = audio->m_listenerPending;
	for (HostAudioBuffer* buffer = audio->m_buffers; buffer != NULL; buffer = buffer->m_next) {
		buffer->m_3d = buffer->m_3dPending;
	}
	HostUnlockMutex(audio->m_lock);
	return DS_OK;
}

ULONG HostAudioListenerRelease(HostAudioListener* p_listener)
{
	return HostAudioBufferRelease(p_listener->m_buffer);
}

// The CD player: none.

MCIERROR HostCdAudioCommand(MCIDEVICEID p_device, UINT p_message, DWORD_PTR p_flags, DWORD_PTR p_parameters)
{
	(void) p_device;
	(void) p_message;
	(void) p_flags;
	(void) p_parameters;
	return MCIERR_DEVICE_NOT_INSTALLED;
}

LegoS32 HostCdAudioVolume(LegoBool32 p_set, LegoU32* p_value)
{
	(void) p_set;
	(void) p_value;
	return e_hostCdVolumeNoMixer;
}

// Mixing.

LegoU32 HostAudioMixerGetOutputRate(HostAudio* p_audio)
{
	return p_audio->m_outputRate;
}

// One frame of a buffer as left and right values (-32768..32767).
static void ReadFrame(const HostAudioBuffer* p_buffer, LegoU32 p_frame, float* p_left, float* p_right)
{
	const LegoU8* data = p_buffer->m_samples->m_data + p_frame * p_buffer->m_blockAlign;
	if (p_buffer->m_bits == 16) {
		const LegoS16* samples = (const LegoS16*) data;
		*p_left = (float) samples[0];
		*p_right = p_buffer->m_channels == 2 ? (float) samples[1] : *p_left;
	}
	else {
		*p_left = (float) (((LegoS32) data[0] - 128) << 8);
		*p_right = p_buffer->m_channels == 2 ? (float) (((LegoS32) data[1] - 128) << 8) : *p_left;
	}
}

// The gains and the pitch factor of a playing buffer for the next block.
static void ComputeVoice(
	const HostAudio* p_audio,
	const HostAudioBuffer* p_buffer,
	float* p_left,
	float* p_right,
	float* p_pitch
)
{
	float gain = HostAudioVolumeToGain(p_buffer->m_volume);
	*p_pitch = 1.0f;
	if ((p_buffer->m_flags & DSBCAPS_CTRL3D) == 0) {
		float left;
		float right;
		HostAudioPanToGains(p_buffer->m_pan, &left, &right);
		*p_left = gain * left;
		*p_right = gain * right;
		return;
	}

	const HostAudioListenerState& listener = p_audio->m_listener;
	const HostAudio3DState& source = p_buffer->m_3d;
	HostAudioVector relative;
	relative.m_x = source.m_position.m_x - listener.m_position.m_x;
	relative.m_y = source.m_position.m_y - listener.m_position.m_y;
	relative.m_z = source.m_position.m_z - listener.m_position.m_z;
	float distance = Length(relative) * listener.m_distanceFactor;
	gain *= HostAudioDistanceGain(
		distance,
		source.m_minimumDistance * listener.m_distanceFactor,
		source.m_maximumDistance * listener.m_distanceFactor,
		listener.m_rolloffFactor
	);

	float left = 1.0f;
	float right = 1.0f;
	float length = Length(relative);
	if (length > 0.0001f) {
		HostAudioVector direction;
		direction.m_x = relative.m_x / length;
		direction.m_y = relative.m_y / length;
		direction.m_z = relative.m_z / length;
		HostAudioVector side = Cross(listener.m_top, listener.m_front);
		float sideLength = Length(side);
		if (sideLength > 0.0001f) {
			HostAudioSideToGains(Dot(direction, side) / sideLength, &left, &right);
		}
		if (listener.m_dopplerFactor > 0.0f) {
			*p_pitch = HostAudioDopplerFactor(
				Dot(source.m_velocity, direction) * listener.m_distanceFactor,
				Dot(listener.m_velocity, direction) * listener.m_distanceFactor,
				listener.m_dopplerFactor
			);
		}
	}
	*p_left = gain * left;
	*p_right = gain * right;
}

// Signals the notifications whose frame lies in the p_travelled frames
// passed from p_start (wrapping at the end of a looping buffer).
static void SignalPassedNotifications(const HostAudioBuffer* p_buffer, LegoU32 p_start, LegoU32 p_travelled)
{
	if (p_travelled == 0) {
		return;
	}
	for (LegoU32 i = 0; i < p_buffer->m_notifyCount; ++i) {
		const HostAudioNotify& notify = p_buffer->m_notify[i];
		if (notify.m_offset == DSBPN_OFFSETSTOP || notify.m_event == NULL) {
			continue;
		}
		LegoU32 frame = notify.m_offset / p_buffer->m_blockAlign;
		LegoU32 distance = (frame + p_buffer->m_frames - p_start) % p_buffer->m_frames;
		if (distance < p_travelled) {
			HostSignalEvent(notify.m_event);
		}
	}
}

static void MixVoice(HostAudio* p_audio, HostAudioBuffer* p_buffer, LegoU32 p_frames)
{
	if (p_buffer->m_frames == 0) {
		p_buffer->m_playing = FALSE;
		return;
	}
	float left;
	float right;
	float pitch;
	ComputeVoice(p_audio, p_buffer, &left, &right, &pitch);
	double stepValue = (double) p_buffer->m_frequency * pitch / (double) p_audio->m_outputRate * 65536.0;
	LegoU32 step = (LegoU32) stepValue;
	if (step == 0) {
		step = 1;
	}

	LegoU32 start = p_buffer->m_frame;
	LegoU32 travelled = 0;
	LegoBool32 stopped = FALSE;
	float* mix = p_audio->m_mix;
	for (LegoU32 i = 0; i < p_frames; ++i) {
		LegoU32 frame = p_buffer->m_frame;
		LegoU32 next = frame + 1;
		if (next >= p_buffer->m_frames) {
			next = p_buffer->m_looping ? 0 : frame;
		}
		float left0;
		float right0;
		float left1;
		float right1;
		ReadFrame(p_buffer, frame, &left0, &right0);
		ReadFrame(p_buffer, next, &left1, &right1);
		float t = (float) p_buffer->m_fraction * (1.0f / 65536.0f);
		mix[i * 2] += (left0 + (left1 - left0) * t) * left;
		mix[i * 2 + 1] += (right0 + (right1 - right0) * t) * right;

		LegoU32 fraction = p_buffer->m_fraction + step;
		LegoU32 advance = fraction >> 16;
		p_buffer->m_fraction = fraction & 0xffff;
		travelled += advance;
		LegoU32 position = frame + advance;
		if (position >= p_buffer->m_frames) {
			if (p_buffer->m_looping) {
				position %= p_buffer->m_frames;
			}
			else {
				// The end: DirectSound stops the buffer and puts the cursor
				// back at the start.
				travelled -= position - p_buffer->m_frames;
				position = 0;
				p_buffer->m_fraction = 0;
				stopped = TRUE;
			}
		}
		p_buffer->m_frame = position;
		if (stopped) {
			break;
		}
	}
	if (travelled >= p_buffer->m_frames) {
		travelled = p_buffer->m_frames;
	}
	SignalPassedNotifications(p_buffer, start, travelled);
	if (stopped) {
		p_buffer->m_playing = FALSE;
		SignalStopNotifications(p_buffer);
	}
}

void HostAudioMixerRender(HostAudio* p_audio, LegoS16* p_output, LegoU32 p_frames)
{
	HostLockMutex(p_audio->m_lock);
	while (p_frames != 0) {
		LegoU32 block = p_frames < HOST_AUDIO_MIX_BLOCK ? p_frames : HOST_AUDIO_MIX_BLOCK;
		memset(p_audio->m_mix, 0, block * 2 * sizeof(float));
		for (HostAudioBuffer* buffer = p_audio->m_buffers; buffer != NULL; buffer = buffer->m_next) {
			if (buffer->m_playing && !buffer->m_primary) {
				MixVoice(p_audio, buffer, block);
			}
		}
		for (LegoU32 i = 0; i < block * 2; ++i) {
			float value = p_audio->m_mix[i];
			if (value > 32767.0f) {
				value = 32767.0f;
			}
			else if (value < -32768.0f) {
				value = -32768.0f;
			}
			p_output[i] = (LegoS16) value;
		}
		p_output += block * 2;
		p_frames -= block;
	}
	HostUnlockMutex(p_audio->m_lock);
}

#endif // !LR2_HOST_AUDIO_DSOUND

#endif // LR2_PLATFORM_LAYER
