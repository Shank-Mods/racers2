#include "audio/music/audiomusiccontroller.h"
#include "audio/output/audioprovider.h"
#include "audio/service/audioservice.h"
#include "audio/streaming/audiocommentary.h"
#include "math/floatround.h"

// STUB: LEGORACERS2 0x004af7e0
void AudioService::SetMusicEnabled(LegoU32 p_enabled)
{
	LegoU32 enabled = p_enabled != 0;
	m_musicEnabled = enabled;
	if (m_unk0x249f4 != NULL) {
		((DigitalMusicController*) m_unk0x249f4)->SetDigitalMusicControllerEnabled(p_enabled);
	}
}

// FUNCTION: LEGORACERS2 0x004af810
void AudioService::Update(LegoU32)
{
	if (m_initializationFailed != 0 || m_shutdown != 0) {
		return;
	}

	m_elapsedTime = this->GetAudioFrameDuration();
	this->ProcessAudioSourceFrames();
	this->UpdateAudioDeviceBuffers();
	this->UpdateAudioSourceOutputs();
	DecompThiscallVoid(&g_audioBackend->m_vtable->m_unk0x1c, g_audioBackend);
	if (m_unk0x24ba0 != 0) {
		this->PlayNextAudioCommentary();
	}
}

// STUB: LEGORACERS2 0x004af860
void AudioService::UpdateAudioDeviceBuffers()
{
	for (LegoU32 i = 0; i < 512; ++i) {
		AudioSourceRecord* source = &m_sources[i];
		if (source->m_unk0x2c != 0 && source->m_unk0x38 == 0 && (source->m_unk0x34 == 0 || source->m_unk0x30 == 0)) {
			LegoU32 flags = source->m_unk0xb8;
			DecompThiscall(&g_audioBackend->m_vtable->m_stopPlayback, g_audioBackend, source->m_playbackBuffer);
			if (((flags >> 10) & 1) != 0) {
				source->m_unk0x30 = 1;
			}
			else {
				source->m_unk0x34 = 1;
			}
		}
	}
}

// Retail stores the scaled value to a float local before FISTP, which observes
// the active x87 rounding mode.
static inline LegoS32 ConvertAudioScaleToInteger(LegoFloat p_value)
{
	volatile LegoFloat storedValue = p_value;
	LegoS32 result;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld storedValue
		fistp result
	}
#else
	result = RoundToNearestEvenInt(storedValue);
#endif
	return result;
}

// STUB: LEGORACERS2 0x004af8d0
void AudioService::UpdateAudioSourceOutputs()
{
	AudioSourceRecord* source = (AudioSourceRecord*) m_unk0x20;
	while (source != NULL) {
		LegoU32 flags = source->m_unk0xb8;
		IDirectSoundBuffer* playback = source->m_playbackBuffer;
		if (source->m_unk0x3c != 0) {
			if ((flags & 0x400) == 0) {
				DecompThiscall(&g_audioBackend->m_vtable->m_resetPlaybackPosition, g_audioBackend, playback);
			}
			source->m_unk0x3c = 0;
		}
		if (source->m_unk0xcc != 0) {
			LegoFloat scaled = (LegoFloat) source->m_unk0xcc * source->m_unk0x7c;
			g_audioBackend->m_vtable
				->m_setPlaybackFrequency(g_audioBackend, NULL, playback, ConvertAudioScaleToInteger(scaled));
		}
		if (source->m_unk0x30 != 0) {
			DecompThiscall(&g_audioBackend->m_vtable->m_startPlayback, g_audioBackend, playback, (flags >> 10) & 1);
			source->m_unk0x30 = 0;
		}
		source = (AudioSourceRecord*) source->m_unk0xd0;
	}
}

// FUNCTION: LEGORACERS2 0x004b13d0 FOLDED
LegoU32 __fastcall GetAudioServiceShutdownStatus(AudioService* p_service, void*)
{
	return p_service->m_shutdown;
}
