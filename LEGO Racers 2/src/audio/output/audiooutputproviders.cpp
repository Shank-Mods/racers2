#include "audio/output/audioprovider.h"
#include "audio/output/stereoaudioprovider.h"
#include "audio/output/threedimensionalaudioprovider.h"
#include "core/debug/diagnostics.h"
#include "memory/memoryheap.h"

#include <new.h>

struct DirectSoundOutputProviderPrefix;
void __fastcall ReleaseDirectSoundOutputInterfaces(DirectSoundOutputProviderPrefix* p_provider, void* p_edx);

// STUB: LEGORACERS2 0x004ef930
ThreeDimensionalDirectSoundProvider::ThreeDimensionalDirectSoundProvider(HWND p_window)
{
	m_vtable = &g_threeDimensionalDirectSoundProviderDispatch;
	m_device = NULL;
	m_primaryBuffer = NULL;
	m_initializationStatus = 0;
	m_unk0x10 = 0;
	m_listener = NULL;
	m_unk0x18 = NULL;
	m_unk0x1c = NULL;
	m_unk0x20 = NULL;
	Initialize(p_window);
}

// Provider table slot 0x00: destructor plus optional free (bit 0 of p_flags).
// FUNCTION: LEGORACERS2 0x004ef970
AudioBackendStateView* __fastcall DeleteThreeDimensionalDirectSoundProvider(
	AudioBackendStateView* p_provider,
	void*,
	LegoU32 p_flags
)
{
	p_provider->DestroyThreeDimensionalDirectSoundProvider();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_provider);
	}
	return p_provider;
}

// FUNCTION: LEGORACERS2 0x004ef990
void AudioBackendStateView::DestroyThreeDimensionalDirectSoundProvider()
{
	ThreeDimensionalDirectSoundProvider* provider = (ThreeDimensionalDirectSoundProvider*) this;
	provider->m_vtable = &g_threeDimensionalDirectSoundProviderDispatch;
	provider->ReleaseDeviceInterfaces();
	provider->m_vtable = &g_audioBackendBaseDispatch;
}

// FUNCTION: LEGORACERS2 0x004ef9d0
void ThreeDimensionalDirectSoundProvider::Initialize(HWND p_window)
{
#if LR2_PLATFORM_LAYER
	HRESULT result = HostAudioCreate(&m_device);
#else
#if LR2_PLATFORM_LAYER
	HRESULT result = HostAudioCreate(&m_device);
#else
	HRESULT result = DirectSoundCreate8(NULL, &m_device, NULL);
#endif
#endif
	if (result < 0) {
		return;
	}

#if LR2_PLATFORM_LAYER
	result = HostAudioSetCooperativeLevel(m_device, p_window, DSSCL_PRIORITY);
#else
#if LR2_PLATFORM_LAYER
	result = HostAudioSetCooperativeLevel(m_device, p_window, DSSCL_PRIORITY);
#else
	result = m_device->SetCooperativeLevel(p_window, DSSCL_PRIORITY);
#endif
#endif
	if (result != DS_OK) {
#if LR2_PLATFORM_LAYER
		HostAudioRelease(m_device);
#else
		m_device->Release();
#endif
		return;
	}

	DSBUFFERDESC description;
	ZeroMemory(&description, sizeof(description));
	description.dwSize = 0x24;
	description.dwFlags = DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRL3D;
	description.dwBufferBytes = 0;
	description.lpwfxFormat = NULL;
#if LR2_PLATFORM_LAYER
	result = HostAudioCreateBuffer(m_device, &description, &m_primaryBuffer);
#else
	result = m_device->CreateSoundBuffer(&description, &m_primaryBuffer, NULL);
#endif
	if (result != DS_OK) {
#if LR2_PLATFORM_LAYER
		HostAudioRelease(m_device);
#else
		m_device->Release();
#endif
		return;
	}

#if LR2_PLATFORM_LAYER
	result = HostAudioBufferGetListener(m_primaryBuffer, &m_listener);
#else
	result = m_primaryBuffer->QueryInterface(IID_IDirectSound3DListener, (void**) &m_listener);
#endif
	if (result != DS_OK) {
		ReportDirectSoundError(result, "DS3d listener creation");
#if LR2_PLATFORM_LAYER
		HostAudioRelease(m_device);
#else
		m_device->Release();
#endif
		return;
	}

	// Retail slot 0x30 is SetDopplerFactor (the rebuild called SetDistanceFactor).
#if LR2_PLATFORM_LAYER
	HostAudioListenerSetDopplerFactor(m_listener, 0.75f, DS3D_DEFERRED);
#else
	m_listener->SetDopplerFactor(0.75f, DS3D_DEFERRED);
#endif
	m_initializationStatus = TRUE;
}

// FUNCTION: LEGORACERS2 0x004efab0
void ThreeDimensionalDirectSoundProvider::ReleaseDeviceInterfaces()
{
	if (m_primaryBuffer != NULL) {
#if LR2_PLATFORM_LAYER
		// m_unk0x18, m_unk0x1c and m_unk0x20 are never obtained (always NULL).
		if (m_listener != NULL) {
			HostAudioListenerRelease(m_listener);
		}
		HostAudioBufferRelease(m_primaryBuffer);
#else
		if (m_unk0x18 != NULL) {
			m_unk0x18->Release();
		}
		if (m_listener != NULL) {
			m_listener->Release();
		}
		if (m_unk0x20 != NULL) {
			m_unk0x20->Release();
		}
		if (m_unk0x1c != NULL) {
			m_unk0x1c->Release();
		}
		m_primaryBuffer->Release();
#endif
		m_primaryBuffer = NULL;
	}

	if (m_device != NULL) {
#if LR2_PLATFORM_LAYER
		HostAudioRelease(m_device);
#else
		m_device->Release();
#endif
		m_device = NULL;
	}
}

// STUB: LEGORACERS2 0x004f04e0
StereoDirectSoundProvider::StereoDirectSoundProvider(HWND p_window)
{
	m_vtable = &g_stereoDirectSoundProviderDispatch;
	m_primaryBuffer = NULL;
	m_device = NULL;
	m_initializationStatus = 0;
	Initialize(p_window);
}

// Provider table slot 0x00: destructor plus optional free (bit 0 of p_flags).
// FUNCTION: LEGORACERS2 0x004f0510
AudioBackendStateView* __fastcall DeleteStereoDirectSoundProvider(
	AudioBackendStateView* p_provider,
	void*,
	LegoU32 p_flags
)
{
	p_provider->DestroyStereoDirectSoundProvider();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_provider);
	}
	return p_provider;
}

// FUNCTION: LEGORACERS2 0x004f0530
void AudioBackendStateView::DestroyStereoDirectSoundProvider()
{
	m_vtable = &g_stereoDirectSoundProviderDispatch;
	DecompThiscallFunctionVoid(&ReleaseDirectSoundOutputInterfaces, (DirectSoundOutputProviderPrefix*) this);
	m_vtable = &g_audioBackendBaseDispatch;
}

// STUB: LEGORACERS2 0x004f0550
void StereoDirectSoundProvider::Initialize(HWND p_window)
{
	InitializeDirectSoundOutput(&m_device, &m_primaryBuffer, &m_initializationStatus, p_window, FALSE);
}

void StereoDirectSoundProvider::ReleaseDeviceInterfaces()
{
	ReleaseDirectSoundOutputInterfaces((DirectSoundOutputProviderPrefix*) this, NULL);
}

// Source-level placement adapters used by AudioService::Initialize.
void* ConstructStereoAudioProvider(void* p_storage, HWND p_window)
{
	return new (p_storage) StereoDirectSoundProvider(p_window);
}

void* ConstructThreeDimensionalAudioProvider(void* p_storage, HWND p_window)
{
	return new (p_storage) ThreeDimensionalDirectSoundProvider(p_window);
}
