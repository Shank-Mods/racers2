#include "audio/service/audioservice.h"

#include "audio/output/audioprovider.h"
#include "audio/output/stereoaudioprovider.h"
#include "audio/output/threedimensionalaudioprovider.h"
#include "audio/service/audiosettings.h"
#include "core/application/application.h"
#include "core/debug/diagnostics.h"
#include "memory/memoryheap.h"
#include "platform/window/nativewindow.h"

#include <new.h>
#include <stdlib.h>

#if LR2_PLATFORM_LAYER
// Portable builds: the CD player through the host layer
// (docs/platform-layer.md, stage 4).
#include "platform/host/hostaudio.h"
#endif

extern LegoU32 g_audioServiceExitCallbackRegistered;

// This accessor is recovered in the application/configuration slice. The
// AudioService constructor currently consumes but does not read its argument.

// The atexit callback: a separate function that tail-calls DestroyAudioService.
// FUNCTION: LEGORACERS2 0x004af2e0
static void __cdecl DestroyAudioServiceAtExit()
{
	DestroyAudioService();
}

// FUNCTION: LEGORACERS2 0x004af2f0
AudioService* GetAudioService(LegoBool32 p_create)
{
	if (g_audioService == NULL && p_create == TRUE) {
		g_audioWindow = GetMainWindow();
		void* storage = AllocateHeapMemory(sizeof(AudioService));
		if (storage != NULL) {
			g_audioService = new (storage) AudioService(GetConfiguredAudioServiceMode());
		}
		else {
			g_audioService = NULL;
		}

		if (g_audioServiceExitCallbackRegistered != FALSE) {
			g_audioServiceExitCallbackRegistered = FALSE;
			atexit(DestroyAudioServiceAtExit);
		}
	}

	return g_audioService;
}

// FUNCTION: LEGORACERS2 0x004af360
void DestroyAudioService()
{
	if (g_audioService != NULL) {
		DecompThiscall(&g_audioService->m_vtable->m_deleteObject, g_audioService, 1);
		g_audioService = NULL;
	}
}

// FUNCTION: LEGORACERS2 0x004af380
AudioService::AudioService(LegoU32 p_initialMode)
{
	(void) p_initialMode;
	m_vtable = &g_audioServiceBaseDispatch;

	LegoU32 i;
	for (i = 0; i < 512; ++i) {
		(&m_sources[i])->ConstructAudioSourceRecord();
	}
	for (i = 0; i < 256; ++i) {
		(&m_channels[i])->ConstructAudioChannelRecord();
	}
	for (i = 0; i < 8; ++i) {
		(&m_devices[i])->ConstructAudioDeviceRecord();
	}

	m_vtable = &g_audioServiceOperationalDispatch;
	Initialize();
}

// Service table slot 0x00: destructor plus optional free (bit 0 of p_flags).
// FUNCTION: LEGORACERS2 0x004af410
AudioService* __fastcall DeleteAudioService(AudioService* p_service, void*, LegoU32 p_flags)
{
	p_service->DestructAudioService();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_service);
	}
	return p_service;
}

// FUNCTION: LEGORACERS2 0x004af430
void AudioService::DestructAudioService()
{
	m_vtable = &g_audioServiceOperationalDispatch;
	this->ReleaseAudioSources();
	this->DestroyAudioChannels();
	this->StopAndReleaseAudioMusic();
	GetMemoryHeap()->m_useCRT = TRUE;
	if (g_audioBackend != NULL) {
		DecompThiscall(&g_audioBackend->m_vtable->m_destroy, g_audioBackend, 1);
		g_audioBackend = NULL;
	}
	GetMemoryHeap()->m_useCRT = FALSE;

	// Member array destructors, last element first.
	AudioDeviceRecord* device = m_devices + 8;
	LegoS32 count;
	for (count = 8; count != 0; --count) {
		--device;
		device->DestructAudioDeviceRecord();
	}
	AudioChannelRecord* channel = m_channels + 256;
	for (count = 256; count != 0; --count) {
		--channel;
		channel->DestructAudioChannelRecord();
	}
	AudioSourceRecord* source = m_sources + 512;
	for (count = 512; count != 0; --count) {
		--source;
		source->Dispose();
	}
	m_vtable = &g_audioServiceBaseDispatch;
}

// FUNCTION: LEGORACERS2 0x004af4e0
void AudioService::Initialize()
{
	// Retail leaves m_unk0x24ba4 as it is.
	m_unk0x1c = 12;
	m_unk0x24ba0 = 0;
	m_usesDigitalAudio = 0;
	m_digitalPlaybackStarted = 0;
	m_currentCdTrack = 0;
	m_unk0x249f8 = 0;
	m_unk0x249f4 = NULL;
	m_unk0x24870 = 0;
	m_shutdown = 0;
	m_initializationFailed = 0;
	m_listenerCount = 0;
	DecompThiscallVoid(&m_vtable->m_setParameters, this, 0.0f, 0.0f);
	m_elapsedTime = GetAudioFrameDuration();
	GetMemoryHeap()->m_useCRT = TRUE;

	void* providerStorage;
	switch (m_qualityMode) {
	case 0:
		providerStorage = AllocateHeapMemory(0x10);
		g_audioBackend = providerStorage != NULL ? (AudioBackendStateView*) new (providerStorage)
													   MonoDirectSoundProvider(g_audioWindow)
												 : NULL;
		if (g_audioBackend->m_initializationStatus == 0) {
			m_initializationFailed = 1;
			if (g_audioBackend != NULL) {
				DecompThiscall(&((const AudioBackendStateDispatch*) g_audioBackend->m_vtable)->m_destroy, g_audioBackend, 1);
				g_audioBackend = NULL;
			}
		}
		break;
	case 1:
		providerStorage = AllocateHeapMemory(0x10);
		g_audioBackend = providerStorage != NULL ? (AudioBackendStateView*) new (providerStorage)
													   StereoDirectSoundProvider(g_audioWindow)
												 : NULL;
		if (g_audioBackend->m_initializationStatus == 0) {
			DecompThiscallVoid(&m_vtable->m_setQuality, this, 0);
		}
		break;
	case 2:
		providerStorage = AllocateHeapMemory(0x24);
		g_audioBackend = providerStorage != NULL ? (AudioBackendStateView*) new (providerStorage)
													   ThreeDimensionalDirectSoundProvider(g_audioWindow)
												 : NULL;
		if (g_audioBackend->m_initializationStatus == 0) {
			DecompThiscallVoid(&m_vtable->m_setQuality, this, 1);
		}
		break;
	case 3:
		m_initializationFailed = 1;
		if (g_audioBackend != NULL) {
			DecompThiscall(&((const AudioBackendStateDispatch*) g_audioBackend->m_vtable)->m_destroy, g_audioBackend, 1);
			g_audioBackend = NULL;
		}
		break;
	default:
		providerStorage = AllocateHeapMemory(0x10);
		g_audioBackend = providerStorage != NULL ? (AudioBackendStateView*) new (providerStorage)
													   StereoDirectSoundProvider(g_audioWindow)
												 : NULL;
		if (g_audioBackend->m_initializationStatus == 0) {
			DecompThiscallVoid(&m_vtable->m_setQuality, this, 0);
		}
		break;
	}

	GetMemoryHeap()->m_useCRT = FALSE;
	this->InitializeAudioSources();
	this->InitializeAudioChannels();
	this->InitializeAudioDevices();
	DecompThiscallVoid(&m_vtable->m_setVolumes, this, 1.0f, 1.0f);
	DecompThiscallVoid(&m_vtable->m_setParameters, this, 0.0f, 0.0f);
	m_currentTrack = -1;
	DecompThiscallVoid(&m_vtable->m_setMusicEnabled, this, 0);
}

// FUNCTION: LEGORACERS2 0x004af6c0
void AudioService::GetQualityMode(LegoU32* p_mode)
{
	*p_mode = m_qualityMode;
}

// FUNCTION: LEGORACERS2 0x004af6d0
void AudioService::SetQualityMode(LegoU32 p_mode)
{
	if (m_qualityMode == p_mode) {
		return;
	}

	m_qualityMode = p_mode;
	if (m_initializationFailed == 0 && g_audioBackend->m_initializationStatus != 0) {
		DecompThiscallVoid(&m_vtable->m_shutdown, this);
	}
	DecompThiscallVoid(&m_vtable->m_restart, this);
}

// STUB: LEGORACERS2 0x004af710
void AudioService::SetVolumes(LegoFloat p_volumeA, LegoFloat p_volumeB)
{
	m_volumeA = 0.0f;
	if (p_volumeA >= 0.0f) {
		m_volumeA = p_volumeA;
		if (p_volumeA > 1.0f) {
			m_volumeA = 1.0f;
		}
	}

	if (!(p_volumeB < 0.0f)) {
		if (p_volumeB <= 1.0f) {
			m_volumeB = p_volumeB;
		}
		else {
			m_volumeB = 1.0f;
		}
	}
	else {
		m_volumeB = 0.0f;
	}
}

// FUNCTION: LEGORACERS2 0x004af790
void AudioService::GetVolumes(LegoFloat* p_volumeA, LegoFloat* p_volumeB)
{
	*p_volumeA = m_volumeA;
	*p_volumeB = m_volumeB;
}

// FUNCTION: LEGORACERS2 0x004b02d0
void AudioService::InitializeAudioSources()
{
	LegoS32 i = 0;
	AudioSourceRecord* source = m_sources;
	for (; i < 512; ++i, ++source) {
		source->InitializeAudioSourceRecordFields();
		source->m_recordIndex = i;
	}
}

// STUB: LEGORACERS2 0x004b0340
AudioSourceRecord* AudioSourceRecord::ConstructAudioSourceRecord()
{
	m_vtable = &g_audioSourceRecordBaseDispatch;
	ZeroMemory(m_unkName0x4c, sizeof(m_unkName0x4c));
	ZeroMemory(m_unkName0x64, sizeof(m_unkName0x64));
	m_vtable = &g_audioSourceRecordOperationalDispatch;
	InitializeAudioSourceRecordFields();
	return this;
}

// STUB: LEGORACERS2 0x004b03b0
void AudioSourceRecord::InitializeAudioSourceRecordFields()
{
	m_unk0xd0 = 0;
	m_unk0x2c = 0;
	m_unk0x30 = 0;
	m_unk0x34 = 0;
	m_unk0x3c = 0;
	m_unk0x40 = 1;
	m_unk0x48 = 1;
	m_unk0x44 = 0;
	m_unk0xb8 = 0;
	ZeroMemory(m_unkName0x4c, sizeof(m_unkName0x4c));
	ZeroMemory(m_unkName0x64, sizeof(m_unkName0x64));
	m_unk0x7c = 1.0f;
	m_unk0x80 = 1.0f;
	m_unk0x84 = 1.0f;
	ZeroMemory(m_unk0x90, sizeof(m_unk0x90));
	m_defaultRange = 150.0f;
	m_defaultFalloff = 30.0f;
	m_channelResource = NULL;
	m_playbackBuffer = NULL;
	m_unk0xc4 = 0;
	m_unk0xc8 = 0;
	m_unk0xcc = 0;
	m_unk0x24 = 0;
	m_unk0x20 = 0;
	m_unk0x1c = 0;
	m_unk0x18 = 0;
	m_unk0x14 = 0;
	m_unk0x10 = 0;
	m_unk0x0c = 0;
	m_unk0x08 = 0;
	m_unk0x04 = 0;
	m_unk0xac = 0;
	m_unk0xb0 = 0;
	m_unk0xb4 = 1.0f;
}

// FUNCTION: LEGORACERS2 0x004b07c0
void AudioService::InitializeAudioChannels()
{
	for (LegoS32 i = 0; i < 256; ++i) {
		(&m_channels[i])->InitializeAudioChannelRecord();
	}
}

// FUNCTION: LEGORACERS2 0x004b07e0
void AudioService::DestroyAudioChannels()
{
	AudioChannelRecord* channel = m_channels;
	for (LegoS32 i = 256; i != 0; --i, ++channel) {
		channel->DestroyAudioChannelRecordResources();
	}
}

// STUB: LEGORACERS2 0x004b0a20
AudioChannelRecord* AudioChannelRecord::ConstructAudioChannelRecord()
{
	ZeroMemory(this, sizeof(*this));
	return this;
}

// STUB: LEGORACERS2 0x004b0a40
void AudioChannelRecord::InitializeAudioChannelRecord()
{
	ZeroMemory(this, sizeof(*this));
}

// STUB: LEGORACERS2 0x004b0c20
void AudioService::AddListener(const LegoU32* p_listenerData, LegoU32 p_listenerId)
{
	AudioDeviceRecord* listener = FindAvailableListener();
	if (listener != NULL) {
		for (LegoS32 i = 0; i < 6; ++i) {
			listener->m_unk0x0c[i] = p_listenerData[i];
		}
		listener->m_active = 1;
		listener->m_listenerId = p_listenerId;
		++m_listenerCount;
	}
}

// FUNCTION: LEGORACERS2 0x004b0c60
void AudioService::RemoveListener(LegoU32 p_listenerId)
{
	AudioDeviceRecord* listener = FindListenerById(p_listenerId);
	if (listener != NULL) {
		listener->m_active = 0;
		--m_listenerCount;
		if (m_listenerCount < 0) {
			ReportFatalError("Invalid amount of listeners <0");
		}
	}
}

// FUNCTION: LEGORACERS2 0x004b0ca0
void AudioService::SetListenerField0x04(LegoU32 p_listenerId, LegoU32 p_value)
{
	AudioDeviceRecord* listener = FindListenerById(p_listenerId);
	if (listener != NULL) {
		listener->m_unk0x04 = p_value;
	}
}

// FUNCTION: LEGORACERS2 0x004b0cc0
void AudioService::SetListenerField0x30(LegoU32 p_listenerId, LegoU32 p_value)
{
	AudioDeviceRecord* listener = FindListenerById(p_listenerId);
	if (listener != NULL) {
		listener->m_unk0x30 = p_value;
	}
}

// STUB: LEGORACERS2 0x004b0ce0
void AudioService::SetListenerGains(LegoU32 p_listenerId, LegoFloat p_gainA, LegoFloat p_gainB)
{
	AudioDeviceRecord* listener = FindListenerById(p_listenerId);
	if (listener == NULL) {
		return;
	}

	// Both gains are clamped to 0..1.
	listener->m_gainA = p_gainA < 0.0f ? 0.0f : (p_gainA > 1.0f ? 1.0f : p_gainA);
	if (!(p_gainB < 0.0f)) {
		listener->m_gainB = (p_gainB > 1.0f ? 1.0f : p_gainB);
	}
	else {
		listener->m_gainB = 0.0f;
	}
}

// FUNCTION: LEGORACERS2 0x004b0d80
void AudioService::InitializeAudioDevices()
{
	LegoS32 i = 0;
	for (AudioDeviceRecord* device = m_devices; i < 8; ++i, ++device) {
		device->InitializeAudioDeviceRecord();
		device->m_unk0x08 = i;
	}
}

// STUB: LEGORACERS2 0x004b0da0
AudioDeviceRecord* AudioService::FindAvailableListener()
{
	for (LegoS32 i = 0; i < 8; ++i) {
		if (m_devices[i].m_active == 0) {
			return &m_devices[i];
		}
	}
	return NULL;
}

// STUB: LEGORACERS2 0x004b0dc0
AudioDeviceRecord* AudioService::FindListenerById(LegoU32 p_listenerId)
{
	LegoS32 i = 0;
	if (i < 8) {
		do {
			if (m_devices[i].m_active != 0 && m_devices[i].m_listenerId == p_listenerId) {
				return &m_devices[i];
			}
			i += 1;
		} while (i < 8);
	}
	return NULL;
}

// FUNCTION: LEGORACERS2 0x004b0f90
LegoBool32 AudioService::HasAudioListeners()
{
	return m_listenerCount > 0;
}

// STUB: LEGORACERS2 0x004b0fa0
AudioDeviceRecord* AudioDeviceRecord::ConstructAudioDeviceRecord()
{
	InitializeAudioDeviceRecord();
	return this;
}

// STUB: LEGORACERS2 0x004b0fc0
void AudioDeviceRecord::InitializeAudioDeviceRecord()
{
	ZeroMemory(this, sizeof(*this));
}

// Retail's AudioDeviceRecord destructor goes through two tail calls to the
// field reset.
// FUNCTION: LEGORACERS2 0x004b1000
void AudioDeviceRecord::DestructAudioDeviceRecord()
{
	ResetAudioDeviceRecord();
}

// FUNCTION: LEGORACERS2 0x004b1010
void AudioDeviceRecord::ResetAudioDeviceRecord()
{
	InitializeAudioDeviceRecord();
}

// FUNCTION: LEGORACERS2 0x004eec30
void AudioService::StopAndReleaseAudioMusic()
{
	DecompThiscallVoid(&m_vtable->m_stopCdTrack, this);
	ReleaseDigitalMusic();
}

// STUB: LEGORACERS2 0x004eec50
void AudioService::PlayCdTrack(LegoS32 p_track)
{
	if (m_initializationFailed != 0 || m_shutdown != 0) {
		return;
	}

	if (m_usesDigitalAudio != 0) {
		this->StartDigitalMusicTrack(p_track);
		return;
	}

	m_mciOpenParameters.lpstrDeviceType = "cdaudio";
	if (m_mciPlaybackStarted == 0) {
#if LR2_PLATFORM_LAYER
		if (HostCdAudioCommand(0, MCI_OPEN, MCI_OPEN_TYPE, (DWORD_PTR) &m_mciOpenParameters) != 0) {
#else
		if (mciSendCommandA(0, MCI_OPEN, MCI_OPEN_TYPE, (DWORD_PTR) &m_mciOpenParameters) != 0) {
#endif
			return;
		}

		MCI_SET_PARMS setTimeFormat;
		setTimeFormat.dwTimeFormat = MCI_FORMAT_TMSF;
#if LR2_PLATFORM_LAYER
		if (HostCdAudioCommand(
				m_mciOpenParameters.wDeviceID,
				MCI_SET,
				MCI_SET_TIME_FORMAT,
				(DWORD_PTR) &setTimeFormat
			) != 0) {
			HostCdAudioCommand(m_mciOpenParameters.wDeviceID, MCI_CLOSE, 0, 0);
#else
		if (mciSendCommandA(m_mciOpenParameters.wDeviceID, MCI_SET, MCI_SET_TIME_FORMAT, (DWORD_PTR) &setTimeFormat) !=
			0) {
			mciSendCommandA(m_mciOpenParameters.wDeviceID, MCI_CLOSE, 0, 0);
#endif
			return;
		}
	}

	MCI_PLAY_PARMS play;
	play.dwCallback = (DWORD_PTR) g_audioWindow & 0xffff;
	if (p_track == -1) {
		play.dwFrom = (LegoU8) m_currentCdTrack;
	}
	else {
		play.dwFrom = (LegoU8) p_track;
	}
	play.dwTo = (LegoU8) (play.dwFrom + 1);
#if LR2_PLATFORM_LAYER
	if (HostCdAudioCommand(
			m_mciOpenParameters.wDeviceID,
			MCI_PLAY,
			MCI_NOTIFY | MCI_FROM | MCI_TO,
			(DWORD_PTR) &play
		) == 0) {
#else
	if (mciSendCommandA(m_mciOpenParameters.wDeviceID, MCI_PLAY, MCI_NOTIFY | MCI_FROM | MCI_TO, (DWORD_PTR) &play) ==
		0) {
#endif
		m_mciPlaybackStarted = 1;
		if (p_track != -1) {
			m_currentCdTrack = p_track;
		}
	}
}

// FUNCTION: LEGORACERS2 0x004eed90
void AudioService::StopCdTrack()
{
	if (m_initializationFailed != 0 || m_shutdown != 0) {
		return;
	}
	if (m_usesDigitalAudio != 0) {
		this->StopDigitalMusic();
		return;
	}
#if LR2_PLATFORM_LAYER
	HostCdAudioCommand(m_mciOpenParameters.wDeviceID, MCI_STOP, 0, 0);
	HostCdAudioCommand(m_mciOpenParameters.wDeviceID, MCI_CLOSE, 0, 0);
#else
	mciSendCommandA(m_mciOpenParameters.wDeviceID, MCI_STOP, 0, 0);
	mciSendCommandA(m_mciOpenParameters.wDeviceID, MCI_CLOSE, 0, 0);
#endif
	m_mciPlaybackStarted = 0;
}

// FUNCTION: LEGORACERS2 0x004f12e0
LegoFloat AudioService::GetAudioFrameDuration()
{
	return 1.0f / (LegoS32) GetApplication()->GetFrameRate();
}
