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
	AudioSourceTemplate() {}

	// The settings every recovered in-game caller uses: unit gains, flags
	// {0, 1, 1, 5}, falloff 30, range 150, zeroed values and the name
	// "Empty". Retail builds the record in place (the names and path copied,
	// each value stored separately). The owner comes last: retail callers
	// build a temporary owner name before the path and the sound name.
	// p_positional (+0xd8) is 0 for sounds heard at full volume wherever the
	// listener is (the start-light countdown).
	AudioSourceTemplate(
		const CharBuffer24& p_sourceName,
		const CharBuffer128& p_path,
		const CharBuffer24& p_ownerName,
		LegoU32 p_positional = 1
	)
		: m_ownerName(p_ownerName), m_sourceName(p_sourceName), m_path(p_path)
	{
		m_gain[0] = 1.0f;
		m_gain[1] = 1.0f;
		m_gain[2] = 1.0f;
		m_flags[0] = 0;
		m_flags[1] = p_positional;
		m_flags[2] = 1;
		m_flags[3] = 5;
		m_falloff = 30.0f;
		m_range = 150.0f;
		m_values[0] = 0;
		m_values[1] = 0;
		m_values[2] = 0;
		m_values[3] = 0;
		m_values[4] = 0;
		m_values[5] = 0;
		m_values[6] = 0;
		m_values[7] = 0;
		m_values[8] = 0;
		m_values[9] = 0;
		m_values[10] = 0;
		m_empty = CharBuffer24("Empty");
	}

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

// The same record built on the caller's stack and copied out (the shape
// several retail callers have).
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
