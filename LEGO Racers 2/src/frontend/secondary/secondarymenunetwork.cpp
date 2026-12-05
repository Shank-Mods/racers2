#include "frontend/overlay/globaloverlaymanager.h"
#include "frontend/secondary/secondarymenuinteraction.h"
#include "game/controller/gamecontroller.h"
#include "render/core/colorbytes.h"


// The colour of unavailable menu options: half-transparent white (static
// initializer 0x0041c270).
// GLOBAL: LEGORACERS2 0x00561700
ColorBytes g_menuDisabledColor(0xff, 0xff, 0xff, 0x80);

// STUB: LEGORACERS2 0x00422d60
void MenuManager::RefreshMenuNetworkList()
{
	LegoU32 color;
	LegoS32 previous = m_unk0x198 == 0 ? -1 : *(LegoS32*) ((LegoU8*) this + (m_unk0x198 * 5 + 0x14) * 4);
	LegoS32 selected = -1;
	LegoU16 oldName[24];
	if (previous < 0 || previous > 4) {
		oldName[0] = 0;
		selected = previous;
	}
	else {
		const LegoU16* from = ((GlobalOverlayRecord*) m_overlayRecords[previous])->m_text;
		LegoU16* to = oldName;
		do {
			*to++ = *from;
		} while (*from++ != 0);
	}
	LegoBool32 found = FALSE;
	const LegoU8* network = (const LegoU8*) g_gameController.m_networkApp;
	static const LegoChar emptyName[] = "----------";
	for (LegoS32 i = 0; i < 5; i += 1) {
		const LegoChar* name = (const LegoChar*) network + 0x89c + i * 0x8c;
		if (i >= *(const LegoS32*) (network + 0xb58) || name == NULL) {
			name = emptyName;
		}
		LegoU16 wideName[24];
		const LegoU8* source = (const LegoU8*) name;
		LegoU16* destination = wideName;
		do {
			*destination++ = *source;
		} while (*source++ != 0);
		LegoBool32 unchanged = TRUE;
		if (!found && name != emptyName) {
			const LegoU16* a = oldName;
			const LegoU16* b = wideName;
			if (*a == *b) {
				do {
					if (*a == 0) {
						found = TRUE;
						selected = i;
						break;
					}
					++a;
					++b;
				} while (*a == *b);
			}
			if (!found) {
				unchanged = FALSE;
			}
		}
		if (name == emptyName) {
			*(LegoU32*) ((LegoU8*) this + 0x1f0 + i * 4) = 1;
			color = *g_menuDisabledColor.GetWord();
		}
		else {
			*(LegoU32*) ((LegoU8*) this + 0x1f0 + i * 4) = 0;
			color = -1;
		}
		if (!unchanged || previous != i) {
			GlobalOverlayRecord* record = (GlobalOverlayRecord*) m_overlayRecords[i];
			record->InitializeText(wideName, 1, 0.0f);
			record->SetColor(&color);
		}
	}
	if (selected == -1) {
		LegoS32 j = 0;
		while (j < 6) {
			if (IsOptionEnabled(j)) {
				selected = j;
				break;
			}
			j++;
		}
	}
	*(LegoS32*) ((LegoU8*) this + (m_unk0x198 + 4) * 0x14) = selected;
	HighlightMenuOption(previous, 0);
	HighlightMenuOption(selected, 1);
}
