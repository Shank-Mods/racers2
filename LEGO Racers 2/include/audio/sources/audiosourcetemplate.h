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

#endif // LR2_AUDIOSOURCETEMPLATE_H
