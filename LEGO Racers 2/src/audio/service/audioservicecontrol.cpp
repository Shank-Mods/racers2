#include "audio/music/audiomusiccontroller.h"
#include "audio/output/audioprovider.h"
#include "audio/output/stereoaudioprovider.h"
#include "audio/output/threedimensionalaudioprovider.h"
#include "audio/service/audioservice.h"
#include "audio/sources/audiochannelreload.h"
#include "audio/streaming/audiocommentary.h"
#include "core/debug/diagnostics.h"
#include "memory/memoryheap.h"

#include <new.h>
#include <string.h>


// FUNCTION: LEGORACERS2 0x004b1020
void AudioService::Shutdown()
{
	if (m_shutdown != 0 || m_initializationFailed != 0) {
		return;
	}
	AudioCommentaryState& commentary = *(AudioCommentaryState*) &m_unk0x24ba0;
	if (commentary.m_active != 0 && commentary.m_stream != NULL) {
		commentary.m_stream->ReleasePlaybackBuffer();
	}
	if (m_usesDigitalAudio != 0 && m_unk0x249f4 != NULL) {
		((DigitalMusicController*) m_unk0x249f4)->StopAndReleasePlaybackBuffer();
	}

	LegoU32 i;
	for (i = 0; i < 512; ++i) {
		AudioSourceRecord* source = &m_sources[i];
		if (source->m_unk0x2c != 0) {
			DecompThiscallVoid(&g_audioBackend->m_vtable->m_releaseSourceBuffer, g_audioBackend, source);
		}
	}
	for (i = 0; i < 256; ++i) {
		AudioChannelRecord* channel = &m_channels[i];
		if (channel->m_unk0x84 != 0) {
			DecompThiscallVoid(&g_audioBackend->m_vtable->m_releaseBufferPointer, g_audioBackend, &channel->m_playbackBuffer);
		}
	}
	for (i = 0; i < 512; ++i) {
		AudioSourceRecord& source = m_sources[i];
		if (source.m_unk0xc4 != 0 || source.m_playbackBuffer != NULL) {
			PrintDiagnostic("Monkeys on fire: %s", source.m_unkName0x4c);
		}
	}
	for (i = 0; i < 256; ++i) {
		AudioChannelRecord& channel = m_channels[i];
		if (channel.m_playbackBuffer != NULL) {
			PrintDiagnostic("Monkeys exploding: %s %x", channel.m_fileName, channel.m_playbackBuffer);
		}
	}
	GetMemoryHeap()->m_useCRT = TRUE;
	if (g_audioBackend != NULL) {
		DecompThiscall(&g_audioBackend->m_vtable->m_destroy, g_audioBackend, 1);
		g_audioBackend = NULL;
	}
	GetMemoryHeap()->m_useCRT = FALSE;
	m_shutdown = 1;
}

// STUB: LEGORACERS2 0x004b1150
void AudioService::Restart()
{
	GetMemoryHeap()->m_useCRT = TRUE;
	void* storage;
	switch (m_qualityMode) {
	case 0:
		storage = AllocateHeapMemory(0x10);
		g_audioBackend =
			storage != NULL ? (AudioBackendStateView*) new (storage) MonoDirectSoundProvider(g_audioWindow) : NULL;
		if (g_audioBackend->m_initializationStatus == 0) {
			m_initializationFailed = 1;
			if (g_audioBackend != NULL) {
				DecompThiscall(&g_audioBackend->m_vtable->m_destroy, g_audioBackend, 1);
				g_audioBackend = NULL;
			}
		}
		break;
	case 1:
		storage = AllocateHeapMemory(0x10);
		g_audioBackend =
			storage != NULL ? (AudioBackendStateView*) ConstructStereoAudioProvider(storage, g_audioWindow) : NULL;
		if (g_audioBackend->m_initializationStatus == 0) {
			DecompThiscallVoid(&m_vtable->m_setQuality, this, 0);
		}
		break;
	case 2:
		storage = AllocateHeapMemory(0x24);
		g_audioBackend = storage != NULL
							 ? (AudioBackendStateView*) ConstructThreeDimensionalAudioProvider(storage, g_audioWindow)
							 : NULL;
		if (g_audioBackend->m_initializationStatus == 0) {
			DecompThiscallVoid(&m_vtable->m_setQuality, this, 1);
		}
		break;
	case 3:
		m_initializationFailed = 1;
		if (g_audioBackend != NULL) {
			DecompThiscall(&g_audioBackend->m_vtable->m_destroy, g_audioBackend, 1);
			g_audioBackend = NULL;
		}
		break;
	default:
		storage = AllocateHeapMemory(0x10);
		g_audioBackend =
			storage != NULL ? (AudioBackendStateView*) ConstructStereoAudioProvider(storage, g_audioWindow) : NULL;
		if (g_audioBackend->m_initializationStatus == 0) {
			DecompThiscallVoid(&m_vtable->m_setQuality, this, 0);
		}
		break;
	}
	GetMemoryHeap()->m_useCRT = FALSE;
	if (m_initializationFailed != 0) {
		return;
	}
	LegoU32 i;
	for (i = 0; i < 256; ++i) {
		AudioChannelRecord* channel = &m_channels[i];
		if (channel->m_unk0x84 != 0 && channel != NULL) {
			CharBuffer128 path;
			memcpy(path.m_data, channel->m_fileName, sizeof(path.m_data));
			DecompThiscallFunction(&LoadAudioChannelFile, channel, path);
			channel->m_playbackBuffer =
				g_audioBackend->m_vtable
					->m_createSourceBuffer(g_audioBackend, NULL, channel->m_cachedBuffer, channel->m_unk0x88);
			channel->ReleaseAudioChannelRecordBuffer();
		}
	}
	for (i = 0; i < 512; ++i) {
		AudioSourceRecord& source = m_sources[i];
		if (source.m_channelResource != NULL) {
			source.m_playbackBuffer = DecompThiscall(&g_audioBackend->m_vtable->m_duplicatePlaybackBuffer, g_audioBackend, source.m_channelResource->m_playbackBuffer);
		}
		if (source.m_unk0x38 != 0) {
			DecompThiscallVoid(&source.m_vtable->m_resetPlaybackState, &source);
		}
	}
	AudioCommentaryState& commentary = *(AudioCommentaryState*) &m_unk0x24ba0;
	if (commentary.m_active != 0 && commentary.m_stream != NULL) {
		DecompThiscallFunctionVoid(&RestoreCommentaryPlaybackBuffer, commentary.m_stream, g_audioBackend->m_device, 0x5622, 1);
	}
	if (m_usesDigitalAudio != 0 && m_unk0x249f4 != NULL) {
		DecompThiscallFunctionVoid(&RestoreDigitalMusicOutput, (DigitalMusicController*) m_unk0x249f4, g_audioBackend->m_device, 0x5622, 2);
	}
	m_shutdown = 0;
}
