#ifndef LR2_COLORBYTES_H
#define LR2_COLORBYTES_H

#include "types.h"

// A 32-bit A8R8G8B8 colour built byte by byte by an inline constructor.
// Retail's file-scope colours have this shape: each gets a start-up routine
// that stores the four bytes.
struct ColorBytes {
	ColorBytes(LegoU8 p_red, LegoU8 p_green, LegoU8 p_blue, LegoU8 p_alpha)
	{
		m_blue = p_blue;
		m_green = p_green;
		m_red = p_red;
		m_alpha = p_alpha;
	}

	// The colour as the word the overlay and renderer calls take.
	const LegoU32* GetWord() const { return (const LegoU32*) this; }

	LegoU8 m_blue;  // 0x00
	LegoU8 m_green; // 0x01
	LegoU8 m_red;   // 0x02
	LegoU8 m_alpha; // 0x03
};

// The same colour as a word. Calling it gives a start-up routine with one
// 32-bit store, the shape retail has for file-scope colour words.
inline LegoU32 MakeColorWord(LegoU8 p_red, LegoU8 p_green, LegoU8 p_blue, LegoU8 p_alpha)
{
	return ((LegoU32) p_alpha << 24) | ((LegoU32) p_red << 16) | ((LegoU32) p_green << 8) | p_blue;
}

#endif // LR2_COLORBYTES_H
