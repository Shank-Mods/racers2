#include "audio/output/audioprovider.h"
#include "audio/service/audioservice.h"
#include "audio/sources/audiochannelreload.h"
#include "core/strings/charbuffer128.h"

#include <string.h>

extern void __fastcall ReleaseAudioChannelRecordBuffer(AudioChannelRecord* p_channel, void* p_edx);

static void __fastcall BuildAudioChannelFileName(
	AudioService* p_service,
	void* p_edx,
	CharBuffer128* p_output,
	const LegoChar* p_path
);

// STUB: LEGORACERS2 0x004b0800
static AudioChannelRecord* __fastcall FindAudioChannelByName(AudioService* p_service, void*, const LegoChar* p_name)
{
	AudioChannelRecord* channel = p_service->m_channels;
	for (LegoS32 i = 0; i < 256; ++i, ++channel) {
		if (channel->m_unk0x84 != 0 && strcmp(channel->m_fileName, p_name) == 0) {
			return channel;
		}
	}
	return NULL;
}

// STUB: LEGORACERS2 0x004b0870
static AudioChannelRecord* __fastcall FindAvailableAudioChannel(AudioService* p_service, void*)
{
	AudioChannelRecord* channel = p_service->m_channels;
	for (LegoS32 i = 0; i < 256; ++i, ++channel) {
		if (channel->m_unk0x84 == 0) {
			return channel;
		}
	}
	return NULL;
}

// STUB: LEGORACERS2 0x004b08a0
AudioChannelRecord* __fastcall FindOrCreateAudioChannel(AudioService* p_service, void*, const LegoChar* p_path)
{
	if (p_service->m_initializationFailed != 0) {
		return NULL;
	}

	CharBuffer128 normalizedPath;
	BuildAudioChannelFileName(p_service, NULL, &normalizedPath, p_path);
	AudioChannelRecord* channel = FindAudioChannelByName(p_service, NULL, normalizedPath.m_data);
	if (channel != NULL) {
		return channel;
	}

	channel = FindAvailableAudioChannel(p_service, NULL);
	if (channel == NULL) {
		return NULL;
	}
	// LoadAudioChannelFile copies the name into the record.
	if (!LoadAudioChannelFile(channel, NULL, normalizedPath)) {
		DestroyAudioChannelRecordResources(channel, NULL);
		return NULL;
	}

	// Retail does not check the created buffer.
	channel->m_playbackBuffer =
		g_audioBackend->m_vtable
			->m_createSourceBuffer(g_audioBackend, NULL, channel->m_cachedBuffer, channel->m_unk0x88);
	channel->m_unk0x94 = g_audioBackend->m_vtable
							 ->m_getSourceSampleRate(g_audioBackend, NULL, channel->m_cachedBuffer, channel->m_unk0x88);
	ReleaseAudioChannelRecordBuffer(channel, NULL);
	channel->m_referenceCount = 0;
	channel->m_unk0x84 = TRUE;
	return channel;
}

// Copies the path, replaces its extension with "aif" and lowercases it.
// STUB: LEGORACERS2 0x004b09b0
static void __fastcall BuildAudioChannelFileName(AudioService*, void*, CharBuffer128* p_output, const LegoChar* p_path)
{
	memcpy(p_output->m_data, p_path, sizeof(p_output->m_data));
	LegoChar* extension = NULL;
	for (LegoU32 i = 0; p_output->m_data[i] != '\0' && i < 0x7e; ++i) {
		if (p_output->m_data[i] == '.') {
			extension = p_output->m_data + i + 1;
		}
	}
	if (extension != NULL) {
		strcpy(extension, "aif");
	}
	_strlwr(p_output->m_data);
}
