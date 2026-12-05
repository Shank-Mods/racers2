#include "audio/output/audioprovider.h"
#include "audio/service/audioservice.h"
#include "audio/sources/audiochannelreload.h"
#include "core/strings/charbuffer128.h"

#include <string.h>



// STUB: LEGORACERS2 0x004b0800
AudioChannelRecord* AudioService::FindAudioChannelByName(const LegoChar* p_name)
{
	AudioChannelRecord* channel = m_channels;
	for (LegoS32 i = 0; i < 256; ++i, ++channel) {
		if (channel->m_unk0x84 != 0 && strcmp(channel->m_fileName, p_name) == 0) {
			return channel;
		}
	}
	return NULL;
}

// FUNCTION: LEGORACERS2 0x004b0870
AudioChannelRecord* AudioService::FindAvailableAudioChannel()
{
	LegoS32 i = 0;
	AudioChannelRecord* channel = m_channels;
	while (i < 256) {
		if (channel->m_unk0x84 == 0) {
			return channel;
		}
		++i;
		++channel;
	}
	return NULL;
}

// STUB: LEGORACERS2 0x004b08a0
AudioChannelRecord* AudioService::FindOrCreateAudioChannel(const LegoChar* p_path)
{
	if (m_initializationFailed != 0) {
		return NULL;
	}

	CharBuffer128 normalizedPath;
	this->BuildAudioChannelFileName(&normalizedPath, p_path);
	AudioChannelRecord* channel = this->FindAudioChannelByName(normalizedPath.m_data);
	if (channel != NULL) {
		return channel;
	}

	channel = this->FindAvailableAudioChannel();
	if (channel == NULL) {
		return NULL;
	}
	// LoadAudioChannelFile copies the name into the record.
	if (!DecompThiscallFunction(&LoadAudioChannelFile, channel, normalizedPath)) {
		channel->DestroyAudioChannelRecordResources();
		return NULL;
	}

	// Retail does not check the created buffer.
	channel->m_playbackBuffer =
		g_audioBackend->m_vtable
			->m_createSourceBuffer(g_audioBackend, NULL, channel->m_cachedBuffer, channel->m_unk0x88);
	channel->m_unk0x94 = g_audioBackend->m_vtable
							 ->m_getSourceSampleRate(g_audioBackend, NULL, channel->m_cachedBuffer, channel->m_unk0x88);
	channel->ReleaseAudioChannelRecordBuffer();
	channel->m_referenceCount = 0;
	channel->m_unk0x84 = TRUE;
	return channel;
}

// Copies the path, replaces its extension with "aif" and lowercases it.
// STUB: LEGORACERS2 0x004b09b0
void AudioService::BuildAudioChannelFileName(CharBuffer128* p_output, const LegoChar* p_path)
{
	memcpy(p_output->m_data, p_path, sizeof(p_output->m_data));
	LegoChar* extension = NULL;
	LegoU32 i = 0;
	if (p_output->m_data[i] != '\0' && i < 0x7e) {
		do {
			if (p_output->m_data[i] == '.') {
				extension = p_output->m_data + i + 1;
			}
			i++;
		} while (p_output->m_data[i] != '\0' && i < 0x7e);
	}
	if (extension) {
		strcpy(extension, "aif");
	}
	_strlwr(p_output->m_data);
}
