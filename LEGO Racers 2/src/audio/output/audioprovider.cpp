#include "audio/output/audioprovider.h"

#include "audio/output/audioformat.h"
#include "audio/service/audioservice.h"
#include "core/debug/diagnostics.h"

struct DirectSoundOutputProviderPrefix {
	const void* m_vtable;
	AudioDeviceHandle m_device;
	AudioBufferHandle m_primaryBuffer;
	LegoU32 m_initializationStatus;
};

DECOMP_STATIC_ASSERT(offsetof(DirectSoundOutputProviderPrefix, m_device) == 0x04);
DECOMP_STATIC_ASSERT(offsetof(DirectSoundOutputProviderPrefix, m_initializationStatus) == 0x0c);

// This is a source-level helper for the shared setup sequence used by the
// stereo and mono DirectSound providers; it does not claim either retail ABI.
LegoBool32 InitializeDirectSoundOutput(
	AudioDeviceHandle* p_device,
	AudioBufferHandle* p_primaryBuffer,
	LegoU32* p_initializationStatus,
	HWND p_window,
	LegoBool32 p_mono
)
{
#if LR2_PLATFORM_LAYER
	HRESULT result = HostAudioCreate(p_device);
#else
	HRESULT result = DirectSoundCreate8(NULL, p_device, NULL);
#endif
	if (result != DS_OK) {
		if (p_mono == FALSE) {
			*p_device = NULL;
		}
		return FALSE;
	}

	AudioDeviceHandle device = *p_device;
#if LR2_PLATFORM_LAYER
	result = HostAudioSetCooperativeLevel(device, p_window, DSSCL_PRIORITY);
#else
	result = device->SetCooperativeLevel(p_window, DSSCL_PRIORITY);
#endif
	if (result != DS_OK) {
#if LR2_PLATFORM_LAYER
		HostAudioRelease(device);
#else
		device->Release();
#endif
		return FALSE;
	}

	DSBUFFERDESC description;
	ZeroMemory(&description, sizeof(description));
	description.dwSize = 0x24;
	description.dwFlags = DSBCAPS_PRIMARYBUFFER;

	AudioBufferHandle primaryBuffer;
#if LR2_PLATFORM_LAYER
	result = HostAudioCreateBuffer(device, &description, p_primaryBuffer);
#else
	result = device->CreateSoundBuffer(&description, p_primaryBuffer, NULL);
#endif
	if (result != DS_OK) {
#if LR2_PLATFORM_LAYER
		HostAudioRelease(device);
#else
		device->Release();
#endif
		return FALSE;
	}

	WAVEFORMATEX format;
	format.wFormatTag = WAVE_FORMAT_PCM;
	format.nChannels = p_mono ? 1 : 2;
	format.nSamplesPerSec = 0x5654;
	format.nAvgBytesPerSec = p_mono ? 0xaca8 : 0x15950;
	format.nBlockAlign = p_mono ? 2 : 4;
	format.wBitsPerSample = 16;
	format.cbSize = 0;

	primaryBuffer = *p_primaryBuffer;
#if LR2_PLATFORM_LAYER
	result = HostAudioBufferSetFormat(primaryBuffer, &format);
#else
	result = primaryBuffer->SetFormat(&format);
#endif
	if (result != DS_OK) {
#if LR2_PLATFORM_LAYER
		HostAudioBufferRelease(primaryBuffer);
#else
		primaryBuffer->Release();
#endif
#if LR2_PLATFORM_LAYER
		HostAudioRelease(device);
#else
		device->Release();
#endif
		return FALSE;
	}

#if LR2_PLATFORM_LAYER
	if (HostAudioBufferRelease(primaryBuffer) != 0) {
#else
	if (primaryBuffer->Release() != 0) {
#endif
#if LR2_PLATFORM_LAYER
		HostAudioRelease(device);
#else
		device->Release();
#endif
		return FALSE;
	}
	*p_primaryBuffer = NULL;
	*p_initializationStatus = TRUE;
	return TRUE;
}

// FUNCTION: LEGORACERS2 0x004efdd0
LegoU32 __fastcall GetWaveSampleRate(AudioBackendStateView*, void*, const void* p_source, LegoU32)
{
	WAVEFORMATEX* format = NULL;
	const LegoU8* sampleData = NULL;
	LegoU32 sampleByteCount = 0;
	if (ParseWaveOrAiffAudioData(p_source, &format, &sampleData, &sampleByteCount, NULL) && format != NULL &&
		sampleData != NULL && (LegoS32) sampleByteCount > 0) {
		return format->nSamplesPerSec;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x004efe40
LegoBool32 __stdcall StopAudioPlaybackObject(AudioPlaybackObjectView* p_object)
{
	if (p_object == NULL) {
		return FALSE;
	}

	if (IsAudioPlaybackObjectActive(p_object) != FALSE) {
#if LR2_PLATFORM_LAYER
		if (HostAudioBufferStop(p_object) != DS_OK) {
#else
		if (p_object->Stop() != DS_OK) {
#endif
			return FALSE;
		}
	}

	return TRUE;
}

// The 3D provider's frequency slot: unlike SetAudioPlaybackFrequency it does
// not read the current frequency first, and a failure is fatal.
// Retail 0x004efe80 (inside the inventory entry at 0x004efe40).
LegoBool32 __stdcall SetThreeDimensionalPlaybackFrequency(AudioPlaybackObjectView* p_object, LegoS32 p_frequency)
{
	LegoBool32 result = TRUE;
	if (p_object == NULL) {
		return result;
	}

	if (p_frequency < 100) {
		p_frequency = 100;
	}
	else if (p_frequency > 100000) {
		p_frequency = 100000;
	}

#if LR2_PLATFORM_LAYER
	if (HostAudioBufferSetFrequency(p_object, p_frequency) != DS_OK) {
#else
	if (p_object->SetFrequency(p_frequency) != DS_OK) {
#endif
		ReportFatalError("DXS_SetBufferFrequency:IDirectSoundBuffer_SetFrequency, frequency=%d", p_frequency);
		result = FALSE;
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x004f0690
void __fastcall ReleaseDirectSoundOutputInterfaces(DirectSoundOutputProviderPrefix* p_provider, void*)
{
	if (p_provider->m_primaryBuffer != NULL) {
#if LR2_PLATFORM_LAYER
		HostAudioBufferRelease(p_provider->m_primaryBuffer);
#else
		p_provider->m_primaryBuffer->Release();
#endif
		p_provider->m_primaryBuffer = NULL;
	}

	if (p_provider->m_device != NULL) {
#if LR2_PLATFORM_LAYER
		HostAudioRelease(p_provider->m_device);
#else
		p_provider->m_device->Release();
#endif
		p_provider->m_device = NULL;
	}
}

void MonoDirectSoundProvider::ReleaseDeviceInterfaces()
{
	ReleaseDirectSoundOutputInterfaces((DirectSoundOutputProviderPrefix*) this, NULL);
}

// STUB: LEGORACERS2 0x004f0aa0
MonoDirectSoundProvider::MonoDirectSoundProvider(HWND p_window)
{
	m_vtable = &g_monoDirectSoundProviderDispatch;
	m_primaryBuffer = NULL;
	m_device = NULL;
	m_initializationStatus = 0;
	Initialize(p_window);
}

// STUB: LEGORACERS2 0x004f0b10
void MonoDirectSoundProvider::Initialize(HWND p_window)
{
	InitializeDirectSoundOutput(&m_device, &m_primaryBuffer, &m_initializationStatus, p_window, TRUE);
}

// FUNCTION: LEGORACERS2 0x004f0e30
void MonoDirectSoundProvider::ReleasePlaybackObject(AudioPlaybackObjectView** p_object)
{
	if (*p_object != NULL) {
		StopAudioPlaybackObject(*p_object);
#if LR2_PLATFORM_LAYER
		HostAudioBufferRelease(*p_object);
#else
		(*p_object)->Release();
#endif
		*p_object = NULL;
	}
}

// FUNCTION: LEGORACERS2 0x004f0ea0
void MonoDirectSoundProvider::ReleaseSourcePlaybackBuffer(AudioSourceRecord* p_source)
{
	if (p_source->m_playbackBuffer != NULL) {
		AudioBackendStateView* provider = (AudioBackendStateView*) this;
		DecompThiscall(&provider->m_vtable->m_stopPlayback, provider, p_source->m_playbackBuffer);
#if LR2_PLATFORM_LAYER
		HostAudioBufferRelease(p_source->m_playbackBuffer);
#else
		p_source->m_playbackBuffer->Release();
#endif
		p_source->m_playbackBuffer = NULL;
	}
}

// FUNCTION: LEGORACERS2 0x004f0ed0
LegoBool32 __stdcall StartAudioPlaybackObject(AudioPlaybackObjectView* p_object, LegoU32 p_loop)
{
	if (p_object == NULL) {
		return FALSE;
	}

#if LR2_PLATFORM_LAYER
	if (IsAudioPlaybackObjectActive(p_object) == FALSE &&
		HostAudioBufferPlay(p_object, 0, 0, p_loop != 0 ? DSBPLAY_LOOPING : 0) != DS_OK) {
#else
	if (IsAudioPlaybackObjectActive(p_object) == FALSE &&
		p_object->Play(0, 0, p_loop != 0 ? DSBPLAY_LOOPING : 0) != DS_OK) {
#endif
		return FALSE;
	}
	return TRUE;
}

// FUNCTION: LEGORACERS2 0x004f0f20
LegoBool32 __stdcall IsAudioPlaybackObjectActive(AudioPlaybackObjectView* p_object)
{
	if (p_object == NULL) {
		return FALSE;
	}

	DWORD state;
#if LR2_PLATFORM_LAYER
	if (HostAudioBufferGetStatus(p_object, &state) != DS_OK) {
#else
	if (p_object->GetStatus(&state) != DS_OK) {
#endif
		return FALSE;
	}

	return (LegoBool32) (state & 1);
}

// STUB: LEGORACERS2 0x004f0f50
LegoBool32 __stdcall SetAudioPlaybackFrequency(AudioPlaybackObjectView* p_object, LegoS32 p_frequency)
{
	if (p_object == NULL) {
		return FALSE;
	}

	LegoS32 frequency = p_frequency;
	if (frequency < 100) {
		frequency = 100;
	}
	else if (frequency > 100000) {
		frequency = 100000;
	}

	DWORD currentFrequency;
#if LR2_PLATFORM_LAYER
	if (HostAudioBufferGetFrequency(p_object, &currentFrequency) != DS_OK || currentFrequency != (LegoU32) frequency) {
#else
	if (p_object->GetFrequency(&currentFrequency) != DS_OK || currentFrequency != (LegoU32) frequency) {
#endif
#if LR2_PLATFORM_LAYER
		if (HostAudioBufferSetFrequency(p_object, (LegoU32) frequency) != DS_OK) {
#else
		if (p_object->SetFrequency((LegoU32) frequency) != DS_OK) {
#endif
			return FALSE;
		}
	}

	return TRUE;
}

// FUNCTION: LEGORACERS2 0x004f0fb0
LegoBool32 __stdcall ResetAudioPlaybackPosition(AudioPlaybackObjectView* p_object)
{
	if (p_object == NULL) {
		return FALSE;
	}

#if LR2_PLATFORM_LAYER
	return HostAudioBufferSetCurrentPosition(p_object, 0) == DS_OK;
#else
	return p_object->SetCurrentPosition(0) == DS_OK;
#endif
}
