#ifndef LR2_AUDIOSOURCETEMPLATE_H
#define LR2_AUDIOSOURCETEMPLATE_H

#include "core/strings/charbuffer128.h"
#include "core/strings/charbuffer24.h"
#include "decomp.h"
#include "types.h"

// The record AudioService dispatch slot +0x34 (add source) reads. Callers fill
// one on the stack per sound. Field meanings beyond the names are inferred
// from the values the callers store and are not confirmed against the reader.
struct AudioSourceTemplate {
	CharBuffer24 m_ownerName;  // 0x00, the owning GameObject's first name
	CharBuffer24 m_sourceName; // 0x18, name later passed to find-source (+0x44)
	CharBuffer128 m_path;      // 0x30
	CharBuffer24 m_empty;      // 0xb0, always "Empty" in recovered callers
	LegoFloat m_gain[3];       // 0xc8
	LegoU32 m_flags[4];        // 0xd4
	LegoFloat m_falloff;       // 0xe4, 30.0f in recovered callers
	LegoFloat m_range;         // 0xe8, 150.0f in recovered callers
	LegoU32 m_values[11];      // 0xec
};
DECOMP_SIZE_ASSERT(AudioSourceTemplate, 0x118);

// The settings every recovered in-game caller uses: unit gains, flags
// {0, 1, 1, 5}, falloff 30, range 150, zeroed values and the name "Empty".
inline AudioSourceTemplate MakeAudioSourceTemplate(
	const CharBuffer24& p_ownerName,
	const CharBuffer24& p_sourceName,
	const CharBuffer128& p_path
)
{
	AudioSourceTemplate source;
	source.m_ownerName = p_ownerName;
	source.m_sourceName = p_sourceName;
	source.m_path = p_path;
	source.m_flags[1] = 1;
	source.m_flags[2] = 1;
	source.m_gain[0] = 1.0f;
	source.m_gain[1] = 1.0f;
	source.m_gain[2] = 1.0f;
	source.m_flags[0] = 0;
	source.m_flags[3] = 5;
	source.m_falloff = 30.0f;
	source.m_range = 150.0f;
	for (LegoS32 value = 0; value < 11; value++) {
		source.m_values[value] = 0;
	}
	source.m_empty = CharBuffer24("Empty");
	return source;
}

#endif // LR2_AUDIOSOURCETEMPLATE_H
