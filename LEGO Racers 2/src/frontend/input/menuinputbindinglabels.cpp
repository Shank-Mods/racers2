#include "frontend/input/menuinputbindinglabels.h"

#include "frontend/secondary/secondarymanager.h"
#include "game/controller/gamecontroller.h"
#include "io/localization/localizedstringtable.h"

// The name tables are arrays of constructed entries; each has a start-up
// initialiser (0x004131e0, 0x00413310, 0x00414b00, 0x004154f0; markers in
// core/runtime/staticinitializers.h).

// The sixteen controller buttons: string 0x23c with the button number
// appended (see GetMenuInputName).
// clang-format off
// GLOBAL: LEGORACERS2 0x0055e658
MenuInputNameEntry g_menuInputMode3Names[16] = {
	MenuInputNameEntry(NULL, 0x23c), MenuInputNameEntry(NULL, 0x23c), MenuInputNameEntry(NULL, 0x23c),
	MenuInputNameEntry(NULL, 0x23c), MenuInputNameEntry(NULL, 0x23c), MenuInputNameEntry(NULL, 0x23c),
	MenuInputNameEntry(NULL, 0x23c), MenuInputNameEntry(NULL, 0x23c), MenuInputNameEntry(NULL, 0x23c),
	MenuInputNameEntry(NULL, 0x23c), MenuInputNameEntry(NULL, 0x23c), MenuInputNameEntry(NULL, 0x23c),
	MenuInputNameEntry(NULL, 0x23c), MenuInputNameEntry(NULL, 0x23c), MenuInputNameEntry(NULL, 0x23c),
	MenuInputNameEntry(NULL, 0x23c)
};
// clang-format on

// The keyboard keys by DirectInput scan code: a fixed label, a localised
// string, or nothing (the name then comes from g_menuInputTranslations).
// clang-format off
#define KEY_NONE MenuInputNameEntry("", -1)
#define KEY_TEXT(p_text) MenuInputNameEntry(p_text, -1)
#define KEY_STRING(p_stringIndex) MenuInputNameEntry(NULL, p_stringIndex)
// GLOBAL: LEGORACERS2 0x0055ed50
MenuInputNameEntry g_menuInputMode1Names[256] = {
	KEY_NONE, KEY_STRING(844), KEY_NONE, KEY_NONE, // 0x00
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x04
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x08
	KEY_NONE, KEY_NONE, KEY_TEXT("~~BACK"), KEY_STRING(845), // 0x0c
	KEY_NONE, KEY_NONE, KEY_TEXT("E"), KEY_TEXT("R"), // 0x10
	KEY_TEXT("T"), KEY_NONE, KEY_TEXT("U"), KEY_TEXT("I"), // 0x14
	KEY_TEXT("O"), KEY_TEXT("P"), KEY_NONE, KEY_NONE, // 0x18
	KEY_TEXT("~~X"), KEY_STRING(846), KEY_NONE, KEY_TEXT("S"), // 0x1c
	KEY_TEXT("D"), KEY_TEXT("F"), KEY_TEXT("G"), KEY_TEXT("H"), // 0x20
	KEY_TEXT("J"), KEY_TEXT("K"), KEY_TEXT("L"), KEY_NONE, // 0x24
	KEY_NONE, KEY_NONE, KEY_STRING(847), KEY_NONE, // 0x28
	KEY_NONE, KEY_TEXT("X"), KEY_TEXT("C"), KEY_TEXT("V"), // 0x2c
	KEY_TEXT("B"), KEY_TEXT("N"), KEY_NONE, KEY_NONE, // 0x30
	KEY_NONE, KEY_NONE, KEY_STRING(848), KEY_STRING(849), // 0x34
	KEY_STRING(850), KEY_STRING(851), KEY_STRING(852), KEY_NONE, // 0x38
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x3c
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x40
	KEY_NONE, KEY_STRING(853), KEY_NONE, KEY_STRING(854), // 0x44
	KEY_STRING(855), KEY_STRING(856), KEY_STRING(857), KEY_STRING(858), // 0x48
	KEY_STRING(859), KEY_STRING(860), KEY_STRING(861), KEY_STRING(862), // 0x4c
	KEY_STRING(863), KEY_STRING(864), KEY_STRING(865), KEY_STRING(866), // 0x50
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x54
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x58
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x5c
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x60
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x64
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x68
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x6c
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x70
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x74
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x78
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x7c
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x80
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x84
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x88
	KEY_NONE, KEY_STRING(867), KEY_NONE, KEY_NONE, // 0x8c
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x90
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x94
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0x98
	KEY_STRING(868), KEY_STRING(869), KEY_NONE, KEY_NONE, // 0x9c
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0xa0
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0xa4
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0xa8
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0xac
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_STRING(870), // 0xb0
	KEY_NONE, KEY_STRING(871), KEY_NONE, KEY_NONE, // 0xb4
	KEY_STRING(872), KEY_NONE, KEY_NONE, KEY_NONE, // 0xb8
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0xbc
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0xc0
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_STRING(873), // 0xc4
	KEY_STRING(874), KEY_STRING(875), KEY_NONE, KEY_STRING(876), // 0xc8
	KEY_NONE, KEY_STRING(877), KEY_NONE, KEY_STRING(878), // 0xcc
	KEY_STRING(879), KEY_STRING(880), KEY_STRING(881), KEY_STRING(882), // 0xd0
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0xd4
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0xd8
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0xdc
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0xe0
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0xe4
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0xe8
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0xec
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0xf0
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0xf4
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE, // 0xf8
	KEY_NONE, KEY_NONE, KEY_NONE, KEY_NONE  // 0xfc
};
// clang-format on
#undef KEY_NONE
#undef KEY_TEXT
#undef KEY_STRING

// clang-format off
// GLOBAL: LEGORACERS2 0x0055e8e8
MenuInputTranslationEntry g_menuInputTranslations[28] = {
	MenuInputTranslationEntry(0x2, 0x31, 0x31, 0x31, 0x31, 0x26, 0x31, 0x31, 0x31, 0x31),
	MenuInputTranslationEntry(0x3, 0x32, 0x32, 0x32, 0x32, 0xe9, 0x32, 0x32, 0x32, 0x32),
	MenuInputTranslationEntry(0x4, 0x33, 0x33, 0x33, 0x33, 0x22, 0x33, 0x33, 0x33, 0x33),
	MenuInputTranslationEntry(0x5, 0x34, 0x34, 0x34, 0x34, 0x27, 0x34, 0x34, 0x34, 0x34),
	MenuInputTranslationEntry(0x6, 0x35, 0x35, 0x35, 0x35, 0x28, 0x35, 0x35, 0x35, 0x35),
	MenuInputTranslationEntry(0x7, 0x36, 0x36, 0x36, 0x36, 0x2d, 0x36, 0x36, 0x36, 0x36),
	MenuInputTranslationEntry(0x8, 0x37, 0x37, 0x37, 0x37, 0xe8, 0x37, 0x37, 0x37, 0x37),
	MenuInputTranslationEntry(0x9, 0x38, 0x38, 0x38, 0x38, 0x5f, 0x38, 0x38, 0x38, 0x38),
	MenuInputTranslationEntry(0xa, 0x39, 0x39, 0x39, 0x39, 0xe7, 0x39, 0x39, 0x39, 0x39),
	MenuInputTranslationEntry(0xb, 0x30, 0x30, 0x30, 0x30, 0xe0, 0x30, 0x30, 0x30, 0x30),
	MenuInputTranslationEntry(0xc, 0x2b, 0x2f, 0x2d, 0x2d, 0x29, 0xdf, 0x27, 0x27, 0x2b),
	MenuInputTranslationEntry(0xd, 0xb4, 0xb0, 0x3d, 0x3d, 0x3d, 0xb4, 0xec, 0xa1, 0xb4),
	MenuInputTranslationEntry(0x10, 0x71, 0x71, 0x71, 0x71, 0x61, 0x71, 0x71, 0x71, 0x71),
	MenuInputTranslationEntry(0x11, 0x77, 0x77, 0x77, 0x77, 0x7a, 0x77, 0x77, 0x77, 0x77),
	MenuInputTranslationEntry(0x15, 0x79, 0x79, 0x79, 0x79, 0x79, 0x7a, 0x79, 0x79, 0x79),
	MenuInputTranslationEntry(0x1a, 0xe5, 0xa8, 0x5b, 0x5b, 0x5e, 0xfc, 0xe8, 0x60, 0xe5),
	MenuInputTranslationEntry(0x1b, 0xa8, 0x2a, 0x5d, 0x5d, 0x24, 0x2b, 0x2b, 0x2b, 0xa8),
	MenuInputTranslationEntry(0x1e, 0x61, 0x61, 0x61, 0x61, 0x71, 0x61, 0x61, 0x61, 0x61),
	MenuInputTranslationEntry(0x27, 0xe6, 0x2b, 0x3b, 0x3b, 0x6d, 0xf6, 0xf2, 0xf1, 0xf6),
	MenuInputTranslationEntry(0x28, 0xf8, 0xb4, 0x27, 0x27, 0xf9, 0xe4, 0xe0, 0xb4, 0xe4),
	MenuInputTranslationEntry(0x29, 0xbd, 0x40, 0x60, 0x60, 0xb2, 0x5e, 0x5c, 0xba, 0xa7),
	MenuInputTranslationEntry(0x2b, 0x27, 0x3c, 0x23, 0x5c, 0x2a, 0x23, 0xf9, 0xe7, 0x27),
	MenuInputTranslationEntry(0x2c, 0x7a, 0x7a, 0x7a, 0x7a, 0x77, 0x79, 0x7a, 0x7a, 0x7a),
	MenuInputTranslationEntry(0x32, 0x6d, 0x6d, 0x6d, 0x6d, 0x2c, 0x6d, 0x6d, 0x6d, 0x6d),
	MenuInputTranslationEntry(0x33, 0x2c, 0x2c, 0x2c, 0x2c, 0x3b, 0x2c, 0x2c, 0x2c, 0x2c),
	MenuInputTranslationEntry(0x34, 0x2e, 0x2e, 0x2e, 0x2e, 0x3a, 0x2e, 0x2e, 0x2e, 0x2e),
	MenuInputTranslationEntry(0x35, 0x2d, 0x2d, 0x2f, 0x2f, 0x21, 0x2d, 0x2d, 0x2d, 0x2d),
	MenuInputTranslationEntry(0x56, 0x3c, 0x5d, 0x5c, 0x5c, 0x3c, 0x3c, 0x3c, 0x3c, 0x3c)
};
// clang-format on

// GLOBAL: LEGORACERS2 0x0055e8a0
MenuInputNameEntry g_menuInputFallbackNames[2] = {
	MenuInputNameEntry("~~DOWNDIR", -1),
	MenuInputNameEntry("~~UPDIR", -1)
};

// p_binding is {fallback, code}: fallback 1 or 2 names a direction from
// g_menuInputFallbackNames, 0 the input code in the mode's table (mode 3:
// controller buttons, otherwise keyboard keys). Returns the entry's label or
// localised string; a numbered button gets its number appended; a key with
// no name of its own gets the character it produces in the menu language.
// STUB: LEGORACERS2 0x004155b0
const LegoU16* GetMenuInputName(LegoS32 p_mode, const LegoS32* p_binding)
{
	const MenuInputNameEntry* table = p_mode == 3 ? g_menuInputMode3Names : g_menuInputMode1Names;
	LegoS32 code = p_binding[1];
	LegoS32 fallback = p_binding[0];
	const LegoU16* name = NULL;
	if (fallback != 0) {
		// Retail does not check the range.
		const MenuInputNameEntry* entry = &g_menuInputFallbackNames[fallback - 1];
		const LegoU16* text = NULL;
		if (entry->m_stringIndex == -1) {
			text = entry->m_text;
		}
		else {
			GetLocalizedStringTable()->GetString(entry->m_stringIndex, &text);
		}
		name = text;
	}
	else if (table != NULL) {
		const MenuInputNameEntry* entry = &table[code];
		const LegoU16* text = NULL;
		// Retail reads the entry before the table for code -1 (the word
		// there is zero, so it shows string 0); do the same without reading
		// outside the table.
		LegoS32 stringIndex = code != -1 ? entry->m_stringIndex : 0;
		if (stringIndex == -1) {
			text = entry->m_text;
		}
		else {
			GetLocalizedStringTable()->GetString(stringIndex, &text);
			if ((stringIndex == 0x23c || stringIndex == 0x390) && p_mode == 3 && code != -1) {
				// The name, a space and the button number.
				static LegoU16 numberedName[256];
				LegoU16* target = numberedName;
				const LegoU16* source = text;
				do {
					*target++ = *source;
				} while (*source++ != 0);
				target--; // back over the terminator
				*target++ = ' ';
				LegoS32 number = code + 1;
				if (number > 9) {
					*target++ = (LegoU16) ('0' + number / 10 % 10);
				}
				*target++ = (LegoU16) ('0' + number % 10);
				*target = 0;
				text = numberedName;
			}
		}
		name = text;
	}
	if (name != NULL && name[0] != 0) {
		return name;
	}
	LegoS32 language = ((SecondaryManager*) g_gameController.m_secondaryManager)->m_unk0x4cc;
	for (LegoS32 i = 0; i < 28; i++) {
		if (g_menuInputTranslations[i].m_inputCode == code) {
			return &g_menuInputTranslations[i].m_languages[language].m_character;
		}
	}
	return name;
}

extern const LegoFloat g_menuInputTextScale; // menuinputbindings.cpp

// The height of one binding row (static initializer 0x00415740).
// GLOBAL: LEGORACERS2 0x0055e898
LegoFloat g_menuInputRowSpacing = g_menuInputTextScale * 0.05f;
