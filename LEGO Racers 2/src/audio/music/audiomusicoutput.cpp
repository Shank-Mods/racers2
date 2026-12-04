#include "audio/music/audiomusiccontroller.h"
#include "audio/sources/audiochannelreload.h"

#if LR2_PLATFORM_LAYER
#include "platform/host/hostapp.h"
#endif

// This projection fills the previously untyped PCM-format/device interval.
// Existing controller members outside that interval are accessed by name.
struct DigitalMusicOutputPrefix {
	undefined m_unk0x00[0x40];
	WAVEFORMATEX m_format;
	undefined m_unk0x52[0x6c - 0x52];
	AudioDeviceHandle m_device;
};
DECOMP_STATIC_ASSERT(offsetof(DigitalMusicOutputPrefix, m_device) == 0x6c);

// STUB: LEGORACERS2 0x004f1c00
void __fastcall RestoreDigitalMusicOutput(
	DigitalMusicController* p_music,
	void*,
	AudioDeviceHandle p_device,
	LegoU32,
	LegoU32
)
{
	DigitalMusicOutputPrefix* output = (DigitalMusicOutputPrefix*) p_music;
	output->m_device = p_device;
	// Fork fix, not retail: after an audio restart (sound quality option)
	// with no music file open (it failed to open), retail made a buffer from
	// a stale or never-read format and later decoded from the missing PCM
	// ring (access violation). The device is still kept for the next track.
	if (p_music->m_streamHeader == NULL) {
		return;
	}
	ZeroMemory(&output->m_format, sizeof(output->m_format));
	WAVEFORMATEX& format = output->m_format;
	format.wFormatTag = WAVE_FORMAT_PCM;
	format.nChannels = p_music->m_waveFormat.nChannels;
	format.nSamplesPerSec = p_music->m_waveFormat.nSamplesPerSec;
	format.nBlockAlign = (WORD) (format.nChannels * 2);
	format.nAvgBytesPerSec = format.nBlockAlign * format.nSamplesPerSec;
	format.wBitsPerSample = 16;
	format.cbSize = 0;
	p_music->m_chunkByteCount = (format.nSamplesPerSec >> 4) * format.nChannels * 2;
	p_music->m_bufferByteCount = p_music->m_chunkByteCount * 8;

	DSBUFFERDESC description;
	ZeroMemory(&description, sizeof(description));
	description.dwSize = 0x24;
	description.dwFlags = 0x10180;
	description.dwBufferBytes = p_music->m_bufferByteCount;
	description.lpwfxFormat = &format;
#if LR2_PLATFORM_LAYER
	HostAudioCreateBuffer(p_device, &description, &p_music->m_playbackBuffer);
#else
	p_device->CreateSoundBuffer(&description, &p_music->m_playbackBuffer, NULL);
#endif
	// Fork fix, not retail: retail used the buffer and its notification
	// interface without checking them (a NULL call when DirectSound refused
	// the buffer). Without a buffer the music stays silent; every other use
	// checks m_playbackBuffer.
	if (p_music->m_playbackBuffer == NULL) {
		return;
	}
#if LR2_PLATFORM_LAYER
	// QueryInterface(IID_IDirectSoundNotify), SetNotificationPositions and
	// Release in one call; the event is a HostEvent*.
	DSBPOSITIONNOTIFY positions[8];
	for (LegoU32 i = 0; i < 8; ++i) {
		positions[i].dwOffset = p_music->m_chunkByteCount * (i + 1) - 1;
		positions[i].hEventNotify = (HANDLE) p_music->m_workerEvent;
	}
	HostAudioBufferSetNotificationPositions(p_music->m_playbackBuffer, 8, positions);
#else
	IDirectSoundNotify* notification = NULL;
	p_music->m_playbackBuffer->QueryInterface(IID_IDirectSoundNotify, (void**) &notification);
	if (notification == NULL) {
		return;
	}
	DSBPOSITIONNOTIFY positions[8];
	for (LegoU32 i = 0; i < 8; ++i) {
		positions[i].dwOffset = p_music->m_chunkByteCount * (i + 1) - 1;
		positions[i].hEventNotify = p_music->m_workerEvent;
	}
	notification->SetNotificationPositions(8, positions);
	notification->Release();
#endif
}

// FUNCTION: LEGORACERS2 0x004f1d40
void DigitalMusicController::SetDigitalMusicBufferGain(LegoFloat p_gain)
{
	if (m_playbackBuffer != NULL) {
		LegoS32 volume = (LegoS32) ((p_gain * 4.0f - 4.0f) * 1000.0f);
#if LR2_PLATFORM_LAYER
		HostAudioBufferSetVolume(m_playbackBuffer, volume);
#else
		m_playbackBuffer->SetVolume(volume);
#endif
	}
}

// STUB: LEGORACERS2 0x004f2ec0
void CommentaryAudioStream::RestorePlaybackBuffer(AudioDeviceHandle p_device, LegoU32 p_rate, LegoU32 p_channels)
{
	WAVEFORMATEX format;
	ZeroMemory(&format, sizeof(format));
	format.wFormatTag = WAVE_FORMAT_PCM;
	format.nChannels = (WORD) p_channels;
	format.nSamplesPerSec = p_rate;
	format.nBlockAlign = (WORD) (p_channels * 2);
	format.nAvgBytesPerSec = format.nBlockAlign * p_rate;
	format.wBitsPerSample = 16;
	format.cbSize = 0;
	DSBUFFERDESC description;
	ZeroMemory(&description, sizeof(description));
	description.dwSize = 0x24;
	description.dwFlags = 0x10080;
	description.dwBufferBytes = 0x5622;
	description.lpwfxFormat = &format;
#if LR2_PLATFORM_LAYER
	if (HostAudioCreateBuffer(p_device, &description, &m_buffer) != DS_OK) {
		HostDebugBreak();
	}
#else
	if (p_device->CreateSoundBuffer(&description, &m_buffer, NULL) != DS_OK) {
		DebugBreak();
	}
#endif
	void* data = NULL;
	DWORD bytes = 0;
#if LR2_PLATFORM_LAYER
	if (HostAudioBufferLock(m_buffer, 0, 0, &data, &bytes, NULL, NULL, DSBLOCK_ENTIREBUFFER) == DS_OK) {
		ClearAudioBytes(data, bytes);
		HostAudioBufferUnlock(m_buffer, data, bytes, NULL, 0);
#else
	if (m_buffer->Lock(0, 0, &data, &bytes, NULL, NULL, DSBLOCK_ENTIREBUFFER) == DS_OK) {
		ClearAudioBytes(data, bytes);
		m_buffer->Unlock(data, bytes, NULL, 0);
#endif
	}
	Play(0, (DWORD) -1);
}
