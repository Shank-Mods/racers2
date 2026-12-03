#ifndef LR2_MENUINPUTBINDINGLABELS_H
#define LR2_MENUINPUTBINDINGLABELS_H

#include "decomp.h"
#include "types.h"

#include <stddef.h>

// The name of one input in the controls menu: a UTF-16 label (the
// characters of an ASCII text) or, when m_stringIndex is not -1, a localised
// string. The 36-byte stride and field offsets are observed in 0x004155b0
// and 0x004167e0.
struct MenuInputNameEntry {
	// The name tables are arrays of these, built by their start-up
	// initialisers, which call an out-of-line copy once their in-line budget
	// is spent.
	// FUNCTION: LEGORACERS2 0x004132c0
	// MenuInputNameEntry::MenuInputNameEntry
	MenuInputNameEntry(const LegoChar* p_text, LegoS32 p_stringIndex)
	{
		if (p_text != NULL) {
			const LegoChar* source = p_text;
			LegoU16* target = m_text;
			do {
				*target++ = *source;
			} while (*source++ != 0);
		}
		else {
			m_text[0] = 0;
		}
		m_stringIndex = p_stringIndex;
	}

	LegoU16 m_text[16];
	LegoS32 m_stringIndex;
};
DECOMP_SIZE_ASSERT(MenuInputNameEntry, 0x24);
DECOMP_STATIC_ASSERT(offsetof(MenuInputNameEntry, m_stringIndex) == 0x20);

// A one-character UTF-16 string: the character and its terminator.
struct MenuInputCharacter {
	MenuInputCharacter() : m_character(0), m_terminator(0) {}
	MenuInputCharacter(LegoU8 p_character) : m_character(p_character), m_terminator(0) {}

	LegoU16 m_character;
	LegoU16 m_terminator;
};
DECOMP_SIZE_ASSERT(MenuInputCharacter, 4);

// The character a key produces in each of the nine menu languages, for the
// keys whose label depends on the keyboard layout (digits, some letters and
// punctuation). m_inputCode is the DirectInput scan code.
struct MenuInputTranslationEntry {
	// Out of line for most of the table, as above.
	// FUNCTION: LEGORACERS2 0x004153d0
	// MenuInputTranslationEntry::MenuInputTranslationEntry
	MenuInputTranslationEntry(
		LegoS32 p_inputCode,
		LegoU8 p_language0,
		LegoU8 p_language1,
		LegoU8 p_language2,
		LegoU8 p_language3,
		LegoU8 p_language4,
		LegoU8 p_language5,
		LegoU8 p_language6,
		LegoU8 p_language7,
		LegoU8 p_language8
	)
		: m_inputCode(p_inputCode)
	{
		m_languages[0] = MenuInputCharacter(p_language0);
		m_languages[1] = MenuInputCharacter(p_language1);
		m_languages[2] = MenuInputCharacter(p_language2);
		m_languages[3] = MenuInputCharacter(p_language3);
		m_languages[4] = MenuInputCharacter(p_language4);
		m_languages[5] = MenuInputCharacter(p_language5);
		m_languages[6] = MenuInputCharacter(p_language6);
		m_languages[7] = MenuInputCharacter(p_language7);
		m_languages[8] = MenuInputCharacter(p_language8);
	}

	LegoS32 m_inputCode;
	MenuInputCharacter m_languages[9];
};
DECOMP_SIZE_ASSERT(MenuInputTranslationEntry, 0x28);

// Mode 3 reads the first table; the other observed capture mode reads the
// second. Names deliberately describe the mode split rather than guessing
// which physical device class each mode represents.
extern MenuInputNameEntry g_menuInputMode3Names[16];
extern MenuInputNameEntry g_menuInputMode1Names[256];
extern MenuInputTranslationEntry g_menuInputTranslations[28];
extern MenuInputNameEntry g_menuInputFallbackNames[2];

const LegoU16* GetMenuInputName(LegoS32 p_mode, const LegoS32* p_binding);

#endif
