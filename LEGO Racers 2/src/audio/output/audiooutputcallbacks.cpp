#include "audio/output/audioformat.h"
#include "audio/output/audioprovider.h"
#include "audio/service/audioservice.h"

#include <string.h>

static inline AudioBufferHandle CreateOutputBuffer(
	AudioBackendStateView* p_provider,
	const void* p_audioFile,
	DWORD p_flags,
	const GUID* p_algorithm
)
{
	WAVEFORMATEX* format = NULL;
	const LegoU8* sampleData = NULL;
	LegoU32 sampleByteCount = 0;
	LegoU32 bitsPerSample = 0;
	if (!ParseWaveOrAiffAudioData(p_audioFile, &format, &sampleData, &sampleByteCount, &bitsPerSample) ||
		format == NULL || sampleData == NULL || sampleByteCount == 0) {
		return NULL;
	}

	DSBUFFERDESC description;
	ZeroMemory(&description, sizeof(description));
	description.dwSize = 0x24;
	description.dwFlags = p_flags;
	description.dwBufferBytes = sampleByteCount;
	description.lpwfxFormat = format;
	if (p_algorithm != NULL) {
		description.guid3DAlgorithm = *p_algorithm;
	}

	AudioBufferHandle buffer = NULL;
#if LR2_PLATFORM_LAYER
	if (HostAudioCreateBuffer(p_provider->m_device, &description, &buffer) != DS_OK) {
#else
	if (p_provider->m_device->CreateSoundBuffer(&description, &buffer, NULL) != DS_OK) {
#endif
		return NULL;
	}

	void* firstRegion = NULL;
	void* secondRegion = NULL;
	DWORD firstBytes = 0;
	DWORD secondBytes = 0;
#if LR2_PLATFORM_LAYER
	if (HostAudioBufferLock(buffer, 0, sampleByteCount, &firstRegion, &firstBytes, &secondRegion, &secondBytes, 2) !=
		DS_OK) {
#else
	if (buffer->Lock(0, sampleByteCount, &firstRegion, &firstBytes, &secondRegion, &secondBytes, 2) != DS_OK) {
#endif
#if LR2_PLATFORM_LAYER
		HostAudioBufferRelease(buffer);
#else
		buffer->Release();
#endif
		return NULL;
	}

	DWORD firstCopyBytes = firstBytes;
	if (firstCopyBytes > sampleByteCount) {
		firstCopyBytes = sampleByteCount;
	}
	if (firstCopyBytes != 0) {
		if (format == &g_aiffPcmFormat) {
			ConvertBigEndianPcm((LegoU8*) firstRegion, sampleData, firstCopyBytes, bitsPerSample);
		}
		else {
			memcpy(firstRegion, sampleData, firstCopyBytes);
		}
	}

	DWORD secondCopyBytes = secondBytes;
	if (secondCopyBytes > sampleByteCount - firstCopyBytes) {
		secondCopyBytes = sampleByteCount - firstCopyBytes;
	}
	if (secondCopyBytes != 0) {
		if (format == &g_aiffPcmFormat) {
			ConvertBigEndianPcm((LegoU8*) secondRegion, sampleData + firstCopyBytes, secondCopyBytes, bitsPerSample);
		}
		else {
			memcpy(secondRegion, sampleData + firstCopyBytes, secondCopyBytes);
		}
	}

#if LR2_PLATFORM_LAYER
	if (HostAudioBufferUnlock(buffer, firstRegion, firstBytes, secondRegion, secondBytes) != DS_OK) {
#else
	if (buffer->Unlock(firstRegion, firstBytes, secondRegion, secondBytes) != DS_OK) {
#endif
#if LR2_PLATFORM_LAYER
		HostAudioBufferRelease(buffer);
#else
		buffer->Release();
#endif
		return NULL;
	}
	return buffer;
}

// STUB: LEGORACERS2 0x004efb20
AudioBufferHandle __fastcall CreateThreeDimensionalSourceBuffer(
	AudioBackendStateView* p_provider,
	void*,
	const void* p_audioFile,
	LegoU32
)
{
	// Retail asks for DS3DALG_NO_VIRTUALIZATION (GUID at 0x005382b8). With
	// DS3DALG_HRTF_FULL, DirectSound returns the success code
	// DS_NO_VIRTUALIZATION when HRTF is unavailable, which the != DS_OK check
	// treated as failure, so every 3D sound lost its buffer.
	return CreateOutputBuffer(p_provider, p_audioFile, 0x000400b0, &DS3DALG_NO_VIRTUALIZATION);
}

// FUNCTION: LEGORACERS2 0x004efd60
void __fastcall ReleaseThreeDimensionalSourceBuffer(
	AudioBackendStateView* p_provider,
	void*,
	AudioSourceRecord* p_source
)
{
	if (p_source->m_playbackBuffer != NULL) {
		DecompThiscall(&p_provider->m_vtable->m_stopPlayback, p_provider, p_source->m_playbackBuffer);
#if LR2_PLATFORM_LAYER
		// m_unk0xc8 is never set (always 0).
		p_source->m_unk0xc8 = 0;
		if (p_source->m_spatialBuffer != NULL) {
			HostAudio3DBufferRelease(p_source->m_spatialBuffer);
			p_source->m_spatialBuffer = NULL;
		}
		HostAudioBufferRelease(p_source->m_playbackBuffer);
#else
		if (p_source->m_unk0xc8 != 0) {
			((IUnknown*) p_source->m_unk0xc8)->Release();
			p_source->m_unk0xc8 = 0;
		}
		if (p_source->m_unk0xc4 != 0) {
			((IUnknown*) p_source->m_unk0xc4)->Release();
			p_source->m_unk0xc4 = 0;
		}
		p_source->m_playbackBuffer->Release();
#endif
		p_source->m_playbackBuffer = NULL;
	}
}


// FUNCTION: LEGORACERS2 0x004f06c0
void __fastcall ReleaseStereoSourceBuffer(AudioBackendStateView* p_provider, void*, AudioSourceRecord* p_source)
{
	if (p_source->m_playbackBuffer != NULL) {
		p_provider->CanStopStereoAudioBuffer(p_source->m_playbackBuffer);
#if LR2_PLATFORM_LAYER
		HostAudioBufferRelease(p_source->m_playbackBuffer);
#else
		p_source->m_playbackBuffer->Release();
#endif
		p_source->m_playbackBuffer = NULL;
	}
}

// FUNCTION: LEGORACERS2 0x004f06f0
LegoBool32 AudioBackendStateView::CanStopStereoAudioBuffer(AudioBufferHandle p_buffer)
{
	if (p_buffer == NULL) {
		return FALSE;
	}
#if LR2_PLATFORM_LAYER
	if (m_vtable->m_isPlaybackActive(this, NULL, p_buffer) != FALSE && HostAudioBufferStop(p_buffer) != DS_OK) {
#else
	if (m_vtable->m_isPlaybackActive(this, NULL, p_buffer) != FALSE && p_buffer->Stop() != DS_OK) {
#endif
		return FALSE;
	}
	return TRUE;
}

// STUB: LEGORACERS2 0x004f0c50
AudioBufferHandle __fastcall CreatePcmSourceBuffer(
	AudioBackendStateView* p_provider,
	void*,
	const void* p_audioFile,
	LegoU32
)
{
	return CreateOutputBuffer(
		p_provider,
		p_audioFile,
		DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLPAN | DSBCAPS_CTRLVOLUME,
		NULL
	);
}
