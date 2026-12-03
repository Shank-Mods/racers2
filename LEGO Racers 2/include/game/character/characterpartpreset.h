#ifndef LR2_CHARACTERPARTPRESET_H
#define LR2_CHARACTERPARTPRESET_H

#include "math/vector3.h"

// The exact interpretation of the three vectors is still being traced.
// Character/player setup selects these records at a 0x28-byte stride.
struct CharacterPartPreset {
	CharacterPartPreset();
	// Out of line for the second half of the table (the initialiser's in-line
	// budget is spent).
	// FUNCTION: LEGORACERS2 0x00467380
	// CharacterPartPreset::CharacterPartPreset
	CharacterPartPreset(
		LegoS32 p_kind,
		const Vector3Value& p_first,
		const Vector3Value& p_second,
		const Vector3Value& p_third
	)
		: m_kind(p_kind), m_first(p_first), m_second(p_second), m_third(p_third)
	{
	}

	// The vectors have retail's in-line Vector constructor (Vector3Value);
	// it decides how much of the table's initialiser VC6 expands in line.
	LegoS32 m_kind; // retail compares it signed
	Vector3Value m_first;
	Vector3Value m_second;
	Vector3Value m_third;
};
DECOMP_SIZE_ASSERT(CharacterPartPreset, 0x28);
extern CharacterPartPreset g_characterPartPresets[41];

#endif
