// Host layer, Windows backend of the audio interface (docs/platform-layer.md,
// stage 4; interface in platform/host/hostaudio.h): DirectSound 8 and the
// MCI CD player themselves. Each function is the call that the
// retail-matching build makes directly (audio/output, audio/music,
// audio/streaming, audio/service), with the same arguments; the handles are
// the COM interface pointers. Only compiled into portable builds
// (LR2_PLATFORM_LAYER) on Windows without SDL (LR2_HOST_AUDIO_DSOUND).
// The retail-matching build compiles this file to an empty object (no
// headers either, so no start-up code).
#include "portable.h"

#if LR2_PLATFORM_LAYER

#include "platform/host/hostaudio.h"

#if LR2_HOST_AUDIO_DSOUND

static IDirectSound8* HostDirectSound(HostAudio* p_audio)
{
	return reinterpret_cast<IDirectSound8*>(p_audio);
}

static IDirectSoundBuffer* HostDirectSoundBuffer(HostAudioBuffer* p_buffer)
{
	return reinterpret_cast<IDirectSoundBuffer*>(p_buffer);
}

static IDirectSound3DBuffer* HostDirectSound3DBuffer(HostAudio3DBuffer* p_buffer)
{
	return reinterpret_cast<IDirectSound3DBuffer*>(p_buffer);
}

static IDirectSound3DListener* HostDirectSoundListener(HostAudioListener* p_listener)
{
	return reinterpret_cast<IDirectSound3DListener*>(p_listener);
}

// The device.

HRESULT HostAudioCreate(HostAudio** p_audio)
{
	IDirectSound8* device = NULL;
	HRESULT result = DirectSoundCreate8(NULL, &device, NULL);
	*p_audio = reinterpret_cast<HostAudio*>(device);
	return result;
}

HRESULT HostAudioSetCooperativeLevel(HostAudio* p_audio, HWND p_window, DWORD p_level)
{
	return HostDirectSound(p_audio)->SetCooperativeLevel(p_window, p_level);
}

HRESULT HostAudioCreateBuffer(HostAudio* p_audio, LPCDSBUFFERDESC p_description, HostAudioBuffer** p_buffer)
{
	IDirectSoundBuffer* buffer = NULL;
	HRESULT result = HostDirectSound(p_audio)->CreateSoundBuffer(p_description, &buffer, NULL);
	*p_buffer = reinterpret_cast<HostAudioBuffer*>(buffer);
	return result;
}

HRESULT HostAudioDuplicateBuffer(HostAudio* p_audio, HostAudioBuffer* p_source, HostAudioBuffer** p_copy)
{
	// Retail passes the source as the initial value of the out pointer.
	IDirectSoundBuffer* copy = HostDirectSoundBuffer(p_source);
	HRESULT result = HostDirectSound(p_audio)->DuplicateSoundBuffer(HostDirectSoundBuffer(p_source), &copy);
	*p_copy = reinterpret_cast<HostAudioBuffer*>(copy);
	return result;
}

HRESULT HostAudioCompact(HostAudio* p_audio)
{
	return HostDirectSound(p_audio)->Compact();
}

ULONG HostAudioRelease(HostAudio* p_audio)
{
	return HostDirectSound(p_audio)->Release();
}

// Buffers.

HRESULT HostAudioBufferSetFormat(HostAudioBuffer* p_buffer, LPCWAVEFORMATEX p_format)
{
	return HostDirectSoundBuffer(p_buffer)->SetFormat(p_format);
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
	return HostDirectSoundBuffer(p_buffer)
		->Lock(p_offset, p_bytes, p_first, p_firstBytes, p_second, p_secondBytes, p_flags);
}

HRESULT HostAudioBufferUnlock(
	HostAudioBuffer* p_buffer,
	LPVOID p_first,
	DWORD p_firstBytes,
	LPVOID p_second,
	DWORD p_secondBytes
)
{
	return HostDirectSoundBuffer(p_buffer)->Unlock(p_first, p_firstBytes, p_second, p_secondBytes);
}

HRESULT HostAudioBufferPlay(HostAudioBuffer* p_buffer, DWORD p_reserved, DWORD p_priority, DWORD p_flags)
{
	return HostDirectSoundBuffer(p_buffer)->Play(p_reserved, p_priority, p_flags);
}

HRESULT HostAudioBufferStop(HostAudioBuffer* p_buffer)
{
	return HostDirectSoundBuffer(p_buffer)->Stop();
}

HRESULT HostAudioBufferGetStatus(HostAudioBuffer* p_buffer, LPDWORD p_status)
{
	return HostDirectSoundBuffer(p_buffer)->GetStatus(p_status);
}

HRESULT HostAudioBufferGetCurrentPosition(HostAudioBuffer* p_buffer, LPDWORD p_play, LPDWORD p_write)
{
	return HostDirectSoundBuffer(p_buffer)->GetCurrentPosition(p_play, p_write);
}

HRESULT HostAudioBufferSetCurrentPosition(HostAudioBuffer* p_buffer, DWORD p_offset)
{
	return HostDirectSoundBuffer(p_buffer)->SetCurrentPosition(p_offset);
}

HRESULT HostAudioBufferSetVolume(HostAudioBuffer* p_buffer, LONG p_volume)
{
	return HostDirectSoundBuffer(p_buffer)->SetVolume(p_volume);
}

HRESULT HostAudioBufferSetPan(HostAudioBuffer* p_buffer, LONG p_pan)
{
	return HostDirectSoundBuffer(p_buffer)->SetPan(p_pan);
}

HRESULT HostAudioBufferSetFrequency(HostAudioBuffer* p_buffer, DWORD p_frequency)
{
	return HostDirectSoundBuffer(p_buffer)->SetFrequency(p_frequency);
}

HRESULT HostAudioBufferGetFrequency(HostAudioBuffer* p_buffer, LPDWORD p_frequency)
{
	return HostDirectSoundBuffer(p_buffer)->GetFrequency(p_frequency);
}

HRESULT HostAudioBufferSetNotificationPositions(
	HostAudioBuffer* p_buffer,
	DWORD p_count,
	LPCDSBPOSITIONNOTIFY p_positions
)
{
	IDirectSoundNotify* notification = NULL;
	HostDirectSoundBuffer(p_buffer)->QueryInterface(IID_IDirectSoundNotify, (void**) &notification);
	if (notification == NULL) {
		return E_NOINTERFACE;
	}
	HRESULT result = notification->SetNotificationPositions(p_count, p_positions);
	notification->Release();
	return result;
}

HRESULT HostAudioBufferGet3DBuffer(HostAudioBuffer* p_buffer, HostAudio3DBuffer** p_buffer3d)
{
	IDirectSound3DBuffer* buffer = NULL;
	HRESULT result = HostDirectSoundBuffer(p_buffer)->QueryInterface(IID_IDirectSound3DBuffer, (void**) &buffer);
	*p_buffer3d = reinterpret_cast<HostAudio3DBuffer*>(buffer);
	return result;
}

HRESULT HostAudioBufferGetListener(HostAudioBuffer* p_buffer, HostAudioListener** p_listener)
{
	IDirectSound3DListener* listener = NULL;
	HRESULT result = HostDirectSoundBuffer(p_buffer)->QueryInterface(IID_IDirectSound3DListener, (void**) &listener);
	*p_listener = reinterpret_cast<HostAudioListener*>(listener);
	return result;
}

ULONG HostAudioBufferRelease(HostAudioBuffer* p_buffer)
{
	return HostDirectSoundBuffer(p_buffer)->Release();
}

// 3D buffers.

HRESULT HostAudio3DBufferSetPosition(
	HostAudio3DBuffer* p_buffer,
	D3DVALUE p_x,
	D3DVALUE p_y,
	D3DVALUE p_z,
	DWORD p_apply
)
{
	return HostDirectSound3DBuffer(p_buffer)->SetPosition(p_x, p_y, p_z, p_apply);
}

HRESULT HostAudio3DBufferSetVelocity(
	HostAudio3DBuffer* p_buffer,
	D3DVALUE p_x,
	D3DVALUE p_y,
	D3DVALUE p_z,
	DWORD p_apply
)
{
	return HostDirectSound3DBuffer(p_buffer)->SetVelocity(p_x, p_y, p_z, p_apply);
}

HRESULT HostAudio3DBufferSetMinDistance(HostAudio3DBuffer* p_buffer, D3DVALUE p_distance, DWORD p_apply)
{
	return HostDirectSound3DBuffer(p_buffer)->SetMinDistance(p_distance, p_apply);
}

HRESULT HostAudio3DBufferSetMaxDistance(HostAudio3DBuffer* p_buffer, D3DVALUE p_distance, DWORD p_apply)
{
	return HostDirectSound3DBuffer(p_buffer)->SetMaxDistance(p_distance, p_apply);
}

ULONG HostAudio3DBufferRelease(HostAudio3DBuffer* p_buffer)
{
	return HostDirectSound3DBuffer(p_buffer)->Release();
}

// The listener.

HRESULT HostAudioListenerSetPosition(
	HostAudioListener* p_listener,
	D3DVALUE p_x,
	D3DVALUE p_y,
	D3DVALUE p_z,
	DWORD p_apply
)
{
	return HostDirectSoundListener(p_listener)->SetPosition(p_x, p_y, p_z, p_apply);
}

HRESULT HostAudioListenerSetVelocity(
	HostAudioListener* p_listener,
	D3DVALUE p_x,
	D3DVALUE p_y,
	D3DVALUE p_z,
	DWORD p_apply
)
{
	return HostDirectSoundListener(p_listener)->SetVelocity(p_x, p_y, p_z, p_apply);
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
	return HostDirectSoundListener(p_listener)
		->SetOrientation(p_frontX, p_frontY, p_frontZ, p_topX, p_topY, p_topZ, p_apply);
}

HRESULT HostAudioListenerSetDopplerFactor(HostAudioListener* p_listener, D3DVALUE p_factor, DWORD p_apply)
{
	return HostDirectSoundListener(p_listener)->SetDopplerFactor(p_factor, p_apply);
}

HRESULT HostAudioListenerCommitDeferredSettings(HostAudioListener* p_listener)
{
	return HostDirectSoundListener(p_listener)->CommitDeferredSettings();
}

ULONG HostAudioListenerRelease(HostAudioListener* p_listener)
{
	return HostDirectSoundListener(p_listener)->Release();
}

// The CD player.

MCIERROR HostCdAudioCommand(MCIDEVICEID p_device, UINT p_message, DWORD_PTR p_flags, DWORD_PTR p_parameters)
{
	return mciSendCommandA(p_device, p_message, p_flags, p_parameters);
}

// Retail stops at the first failure (a fatal error), except that the open
// and the queries after it go on; the first failure is what is reported.
LegoS32 HostCdAudioVolume(LegoBool32 p_set, LegoU32* p_value)
{
	HMIXER mixer = NULL;
	UINT devices = mixerGetNumDevs();
	if (devices == 0 || devices > 1) {
		return e_hostCdVolumeNoMixer;
	}
	MIXERCAPSA capabilities;
	for (UINT i = 0; i < devices; ++i) {
		if (mixerGetDevCapsA(i, &capabilities, sizeof(capabilities)) != MMSYSERR_NOERROR) {
			return e_hostCdVolumeCapsFailed;
		}
	}
	if (mixerOpen(&mixer, 0, 0, 0, 0x10000) != MMSYSERR_NOERROR) {
		return e_hostCdVolumeOpenFailed;
	}
	LegoS32 result = e_hostCdVolumeOk;
	MIXERLINEA line;
	line.dwComponentType = MIXERLINE_COMPONENTTYPE_SRC_COMPACTDISC;
	line.cbStruct = sizeof(line);
	if (mixerGetLineInfoA((HMIXEROBJ) mixer, &line, MIXER_GETLINEINFOF_COMPONENTTYPE) != MMSYSERR_NOERROR) {
		result = e_hostCdVolumeLineFailed;
	}
	MIXERCONTROLA control;
	MIXERLINECONTROLSA lineControls;
	lineControls.cbStruct = sizeof(lineControls);
	lineControls.dwLineID = line.dwLineID;
	lineControls.dwControlType = MIXERCONTROL_CONTROLTYPE_VOLUME;
	lineControls.cbmxctrl = sizeof(control);
	lineControls.pamxctrl = &control;
	if (mixerGetLineControlsA((HMIXEROBJ) mixer, &lineControls, MIXER_GETLINECONTROLSF_ONEBYTYPE) != MMSYSERR_NOERROR &&
		result == e_hostCdVolumeOk) {
		result = e_hostCdVolumeControlsFailed;
	}
	DWORD values[3];
	MIXERCONTROLDETAILS details;
	details.cbStruct = sizeof(details);
	details.dwControlID = control.dwControlID;
	details.cChannels = p_set ? 1 : line.cChannels;
	details.cMultipleItems = p_set ? 0 : control.cMultipleItems;
	details.cbDetails = sizeof(values[0]);
	details.paDetails = values;
	if (mixerGetControlDetailsA((HMIXEROBJ) mixer, &details, MIXER_GETCONTROLDETAILSF_VALUE) != MMSYSERR_NOERROR &&
		result == e_hostCdVolumeOk) {
		result = e_hostCdVolumeGetFailed;
	}
	if (p_set) {
		values[0] = *p_value;
		if (mixerSetControlDetails((HMIXEROBJ) mixer, &details, MIXER_SETCONTROLDETAILSF_VALUE) != MMSYSERR_NOERROR &&
			result == e_hostCdVolumeOk) {
			result = e_hostCdVolumeSetFailed;
		}
	}
	else {
		*p_value = values[0];
	}
	if (mixerClose(mixer) != MMSYSERR_NOERROR && result == e_hostCdVolumeOk) {
		result = e_hostCdVolumeCloseFailed;
	}
	return result;
}

#endif // LR2_HOST_AUDIO_DSOUND

#endif // LR2_PLATFORM_LAYER
