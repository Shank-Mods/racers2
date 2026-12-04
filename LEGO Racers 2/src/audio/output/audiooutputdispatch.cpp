#include "audio/output/audioprovider.h"
#include "audio/output/stereoaudioprovider.h"
#include "audio/output/threedimensionalaudioprovider.h"
#include "audio/service/audioservice.h"
#include "memory/memoryheap.h"

extern "C" int __cdecl _purecall(void);

// Provider operations whose bodies are shared between the three output
// implementations or reconstructed in the adjacent callback unit.
AudioBufferHandle __fastcall CreatePcmSourceBuffer(AudioBackendStateView*, void*, const void*, LegoU32);
AudioBufferHandle __fastcall CreateThreeDimensionalSourceBuffer(AudioBackendStateView*, void*, const void*, LegoU32);
void __fastcall ReleaseStereoSourceBuffer(AudioBackendStateView*, void*, AudioSourceRecord*);
void __fastcall ReleaseThreeDimensionalSourceBuffer(AudioBackendStateView*, void*, AudioSourceRecord*);
void __fastcall UpdateMonoAudioSource(AudioBackendStateView*, void*, AudioSourceRecord*);
void __fastcall UpdateStereoAudioSource(AudioBackendStateView*, void*, AudioSourceRecord*);
void __fastcall UpdateThreeDimensionalAudioSource(AudioBackendStateView*, void*, AudioSourceRecord*);
void __fastcall UpdateThreeDimensionalListener(AudioBackendStateView*, void*);
AudioBackendStateView* __fastcall DeleteThreeDimensionalDirectSoundProvider(AudioBackendStateView*, void*, LegoU32);
AudioBackendStateView* __fastcall DeleteStereoDirectSoundProvider(AudioBackendStateView*, void*, LegoU32);

static AudioBackendStateView* __fastcall DeleteMonoProvider(AudioBackendStateView* p_provider, void*, LegoU32 p_flags)
{
	MonoDirectSoundProvider* provider = (MonoDirectSoundProvider*) p_provider;
	provider->m_vtable = &g_monoDirectSoundProviderDispatch;
	provider->ReleaseDeviceInterfaces();
	provider->m_vtable = &g_audioBackendBaseDispatch;
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_provider);
	}
	return p_provider;
}

static void __fastcall InitializeMonoProvider(AudioBackendStateView* p_provider, void*, HWND p_window)
{
	((MonoDirectSoundProvider*) p_provider)->Initialize(p_window);
}

static void __fastcall InitializeStereoProvider(AudioBackendStateView* p_provider, void*, HWND p_window)
{
	((StereoDirectSoundProvider*) p_provider)->Initialize(p_window);
}

static void __fastcall InitializeThreeDimensionalProvider(AudioBackendStateView* p_provider, void*, HWND p_window)
{
	((ThreeDimensionalDirectSoundProvider*) p_provider)->Initialize(p_window);
}

static void __fastcall ReleaseMonoProviderInterfaces(AudioBackendStateView* p_provider, void*)
{
	((MonoDirectSoundProvider*) p_provider)->ReleaseDeviceInterfaces();
}

static void __fastcall ReleaseStereoProviderInterfaces(AudioBackendStateView* p_provider, void*)
{
	((StereoDirectSoundProvider*) p_provider)->ReleaseDeviceInterfaces();
}

static void __fastcall ReleaseThreeDimensionalProviderInterfaces(AudioBackendStateView* p_provider, void*)
{
	((ThreeDimensionalDirectSoundProvider*) p_provider)->ReleaseDeviceInterfaces();
}

static void __fastcall ReleaseMonoBufferPointer(AudioBackendStateView* p_provider, void*, AudioBufferHandle* p_buffer)
{
	((MonoDirectSoundProvider*) p_provider)->ReleasePlaybackObject(p_buffer);
}

static void __fastcall ReleaseStereoBufferPointer(AudioBackendStateView* p_provider, void*, AudioBufferHandle* p_buffer)
{
	if (*p_buffer != NULL) {
		StopAudioPlaybackObject(*p_buffer);
#if LR2_PLATFORM_LAYER
		HostAudioBufferRelease(*p_buffer);
#else
		(*p_buffer)->Release();
#endif
		*p_buffer = NULL;
	}
}

static void __fastcall ReleaseThreeDimensionalBufferPointer(
	AudioBackendStateView* p_provider,
	void*,
	AudioBufferHandle* p_buffer
)
{
	if (*p_buffer != NULL) {
		StopAudioPlaybackObject(*p_buffer);
#if LR2_PLATFORM_LAYER
		HostAudioBufferRelease(*p_buffer);
#else
		(*p_buffer)->Release();
#endif
		*p_buffer = NULL;
	}
}

static AudioBufferHandle __fastcall DuplicateMonoPlaybackBuffer(
	AudioBackendStateView* p_provider,
	void*,
	AudioBufferHandle p_source
)
{
	AudioBufferHandle result = p_source;
#if LR2_PLATFORM_LAYER
	if (HostAudioDuplicateBuffer(((MonoDirectSoundProvider*) p_provider)->m_device, p_source, &result) != DS_OK) {
		return NULL;
	}
	HostAudioCompact(((MonoDirectSoundProvider*) p_provider)->m_device);
#else
	if (((MonoDirectSoundProvider*) p_provider)->m_device->DuplicateSoundBuffer(p_source, &result) != DS_OK) {
		return NULL;
	}
	((MonoDirectSoundProvider*) p_provider)->m_device->Compact();
#endif
	return result;
}

static AudioBufferHandle __fastcall DuplicateStereoPlaybackBuffer(
	AudioBackendStateView* p_provider,
	void*,
	AudioBufferHandle p_source
)
{
	AudioBufferHandle result = p_source;
#if LR2_PLATFORM_LAYER
	if (HostAudioDuplicateBuffer(((StereoDirectSoundProvider*) p_provider)->m_device, p_source, &result) != DS_OK) {
		return NULL;
	}
	HostAudioCompact(((StereoDirectSoundProvider*) p_provider)->m_device);
#else
	if (((StereoDirectSoundProvider*) p_provider)->m_device->DuplicateSoundBuffer(p_source, &result) != DS_OK) {
		return NULL;
	}
	((StereoDirectSoundProvider*) p_provider)->m_device->Compact();
#endif
	return result;
}

static AudioBufferHandle __fastcall DuplicateThreeDimensionalPlaybackBuffer(
	AudioBackendStateView* p_provider,
	void*,
	AudioBufferHandle p_source
)
{
	AudioBufferHandle result = p_source;
#if LR2_PLATFORM_LAYER
	if (HostAudioDuplicateBuffer(((ThreeDimensionalDirectSoundProvider*) p_provider)->m_device, p_source, &result) !=
		DS_OK) {
		return NULL;
	}
	HostAudioCompact(((ThreeDimensionalDirectSoundProvider*) p_provider)->m_device);
#else
	if (((ThreeDimensionalDirectSoundProvider*) p_provider)->m_device->DuplicateSoundBuffer(p_source, &result) !=
		DS_OK) {
		return NULL;
	}
	((ThreeDimensionalDirectSoundProvider*) p_provider)->m_device->Compact();
#endif
	return result;
}

static void __fastcall ReleaseMonoSource(AudioBackendStateView* p_provider, void*, AudioSourceRecord* p_source)
{
	((MonoDirectSoundProvider*) p_provider)->ReleaseSourcePlaybackBuffer(p_source);
}

static void __fastcall ProviderNoOp(AudioBackendStateView*, void*)
{
}

static LegoBool32 __fastcall StartProviderPlayback(
	AudioBackendStateView*,
	void*,
	AudioBufferHandle p_buffer,
	LegoU32 p_loop
)
{
	return StartAudioPlaybackObject(p_buffer, p_loop);
}

static LegoBool32 __fastcall StopProviderPlayback(AudioBackendStateView*, void*, AudioBufferHandle p_buffer)
{
	return StopAudioPlaybackObject(p_buffer);
}

static LegoBool32 __fastcall IsProviderPlaybackActive(AudioBackendStateView*, void*, AudioBufferHandle p_buffer)
{
	return IsAudioPlaybackObjectActive(p_buffer);
}

static LegoBool32 __fastcall SetProviderPlaybackFrequency(
	AudioBackendStateView*,
	void*,
	AudioBufferHandle p_buffer,
	LegoS32 p_frequency
)
{
	return SetAudioPlaybackFrequency(p_buffer, p_frequency);
}

static LegoBool32 __fastcall SetThreeDimensionalProviderPlaybackFrequency(
	AudioBackendStateView*,
	void*,
	AudioBufferHandle p_buffer,
	LegoS32 p_frequency
)
{
	return SetThreeDimensionalPlaybackFrequency(p_buffer, p_frequency);
}

static LegoBool32 __fastcall ResetProviderPlaybackPosition(AudioBackendStateView*, void*, AudioBufferHandle p_buffer)
{
	return ResetAudioPlaybackPosition(p_buffer);
}

// FUNCTION: LEGORACERS2 0x004ef9b0
static AudioBackendStateView* __fastcall DeleteBaseAudioProvider(
	AudioBackendStateView* p_provider,
	void*,
	LegoU32 p_flags
)
{
	p_provider->m_vtable = &g_audioBackendBaseDispatch;
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_provider);
	}
	return p_provider;
}

// Retail table 0x00536f8c; every slot is checked by tools/check_audio_dispatch.py.
// ABI bridges and original method bodies are measured separately.
// GLOBAL: LEGORACERS2 0x00536f8c
const AudioBackendStateDispatch g_audioBackendBaseDispatch = {
	DeleteBaseAudioProvider,
	(AudioBackendStateDispatch::Initialize) _purecall,
	(AudioBackendStateDispatch::Action) _purecall,
	(AudioBackendStateDispatch::CreateSourceBuffer) _purecall,
	(AudioBackendStateDispatch::ReleaseBufferPointer) _purecall,
	(AudioBackendStateDispatch::DuplicatePlaybackBuffer) _purecall,
	(AudioBackendStateDispatch::ReleaseSourceBuffer) _purecall,
	(AudioBackendStateDispatch::Action) _purecall,
	(AudioBackendStateDispatch::GetSourceSampleRate) _purecall,
	(AudioBackendStateDispatch::StartPlayback) _purecall,
	(AudioBackendStateDispatch::StopPlayback) _purecall,
	(AudioBackendStateDispatch::IsPlaybackActive) _purecall,
	(AudioBackendStateDispatch::SetPlaybackFrequency) _purecall,
	(AudioBackendStateDispatch::PlaybackAction) _purecall,
	(AudioBackendStateDispatch::UpdateSource) _purecall,
};

// Retail table 0x00536f50; every slot is checked by tools/check_audio_dispatch.py.
// ABI bridges and original method bodies are measured separately.
// GLOBAL: LEGORACERS2 0x00536f50
const AudioBackendStateDispatch g_threeDimensionalDirectSoundProviderDispatch = {
	DeleteThreeDimensionalDirectSoundProvider,
	InitializeThreeDimensionalProvider,
	ReleaseThreeDimensionalProviderInterfaces,
	CreateThreeDimensionalSourceBuffer,
	ReleaseThreeDimensionalBufferPointer,
	DuplicateThreeDimensionalPlaybackBuffer,
	ReleaseThreeDimensionalSourceBuffer,
	UpdateThreeDimensionalListener,
	GetWaveSampleRate,
	StartProviderPlayback,
	StopProviderPlayback,
	IsProviderPlaybackActive,
	SetThreeDimensionalProviderPlaybackFrequency,
	ResetProviderPlaybackPosition,
	UpdateThreeDimensionalAudioSource,
};

// Retail table 0x00536fcc; every slot is checked by tools/check_audio_dispatch.py.
// ABI bridges and original method bodies are measured separately.
// GLOBAL: LEGORACERS2 0x00536fcc
const AudioBackendStateDispatch g_stereoDirectSoundProviderDispatch = {
	DeleteStereoDirectSoundProvider,
	InitializeStereoProvider,
	ReleaseStereoProviderInterfaces,
	CreatePcmSourceBuffer,
	ReleaseStereoBufferPointer,
	DuplicateStereoPlaybackBuffer,
	ReleaseStereoSourceBuffer,
	ProviderNoOp,
	GetWaveSampleRate,
	StartProviderPlayback,
	StopProviderPlayback,
	IsProviderPlaybackActive,
	SetProviderPlaybackFrequency,
	ResetProviderPlaybackPosition,
	UpdateStereoAudioSource,
};

// Retail table 0x0053700c; every slot is checked by tools/check_audio_dispatch.py.
// ABI bridges and original method bodies are measured separately.
// GLOBAL: LEGORACERS2 0x0053700c
const AudioBackendStateDispatch g_monoDirectSoundProviderDispatch = {
	DeleteMonoProvider,
	InitializeMonoProvider,
	ReleaseMonoProviderInterfaces,
	CreatePcmSourceBuffer,
	ReleaseMonoBufferPointer,
	DuplicateMonoPlaybackBuffer,
	ReleaseMonoSource,
	ProviderNoOp,
	GetWaveSampleRate,
	StartProviderPlayback,
	StopProviderPlayback,
	IsProviderPlaybackActive,
	SetProviderPlaybackFrequency,
	ResetProviderPlaybackPosition,
	UpdateMonoAudioSource,
};
