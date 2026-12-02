#include "audio/music/audiomusiccontroller.h"
#include "audio/sources/audiochannelreload.h"

#include <math.h>

// FUNCTION: LEGORACERS2 0x004ef560
void AudioService::SetDigitalMusicGain(LegoFloat p_gain, LegoU32)
{
	m_unk0x249f8 = MapGameAudioGain(p_gain);
	if (m_unk0x24870 != 0 && m_unk0x249f4 != NULL) {
		((DigitalMusicController*) m_unk0x249f4)->SetDigitalMusicBufferGain(p_gain);
	}
}

// FUNCTION: LEGORACERS2 0x004ef5a0
void AudioService::GetDigitalMusicGain(LegoFloat* p_first, LegoFloat* p_second)
{
	LegoFloat value = m_unk0x249f8;
	*p_second = value;
	*p_first = value;
}

// FUNCTION: LEGORACERS2 0x00503340
LegoFloat __cdecl MapGameAudioGain(LegoFloat p_gain)
{
	if (!(p_gain > 0.1f)) {
		return 0.0f;
	}
	if (p_gain >= 0.95f) {
		return 1.0f;
	}
	return log10(p_gain * 10.0f);
}
