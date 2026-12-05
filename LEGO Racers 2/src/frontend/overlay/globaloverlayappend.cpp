#include "frontend/overlay/globaloverlayglyph.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "io/localization/localizedstringtable.h"

// These are separate shared scratch areas, not aliases of the narrow-text
// initialization scratch at 654e20. Retail copies without a bound; the original
// declarations' capacities are unproven. Reserve the available 0x200-byte gaps.
// GLOBAL: LEGORACERS2 0x00654c20
static LegoU16 g_overlayAppendNarrowBuffer[256];
// GLOBAL: LEGORACERS2 0x00655020
static LegoU16 g_overlayAppendBuffer[256];

// STUB: LEGORACERS2 0x004b3bb0
void GlobalOverlayRecord::AppendText(const LegoU16* p_text, LegoU32 p_addSpace)
{
	const LegoU16* source = m_text;
	LegoU32 nextGlyph = m_textLength == 0 ? 0xffffffff : m_characterAnimationIndices[0];
	LegoS32 glyph = 0;
	LegoU32 offset = 0;
	LegoU16* destination = g_overlayAppendBuffer;
	GlobalOverlayGlyphReplacementManagerView* glyphManager =
		(GlobalOverlayGlyphReplacementManagerView*) g_globalOverlayManager.m_unk0x2494c;
	if (*source != 0) {
		do {
			if (nextGlyph == offset) {
				++glyph;
				nextGlyph = glyph < m_textLength ? m_characterAnimationIndices[glyph] : 0xffffffff;
				const LegoU16* keyword = glyphManager->GetIconKeyword(*source - 0xd903);
				if (*keyword != 0) {
					do {
						*destination++ = *keyword++;
					} while (*keyword != 0);
				}
			}
			else {
				*destination++ = *source;
			}
			++source;
			++offset;
		} while (*source != 0);
	}
	if (p_addSpace != 0) {
		*destination++ = ' ';
	}
	do {
		*destination++ = *p_text;
	} while (*p_text++ != 0);
	InitializeText(g_overlayAppendBuffer, m_animationFlags, m_elapsed);
}

// Appends a localized string; -1 appends nothing. Used by the race HUD's
// target text.
// STUB: LEGORACERS2 0x004b3cc0
void GlobalOverlayRecord::AppendTextByIndex(LegoS32 p_stringIndex, LegoU32 p_addSpace)
{
	if (p_stringIndex == -1) {
		return;
	}
	const LegoU16* text;
	if (GetLocalizedStringTable()->GetString(p_stringIndex, &text)) {
		AppendText(text, p_addSpace);
	}
}

// FUNCTION: LEGORACERS2 0x004b3d00
void GlobalOverlayRecord::AppendNarrowText(const LegoChar* p_text, LegoU32 p_addSpace)
{
	const LegoU8* source = (const LegoU8*) p_text;
	LegoU16* destination = g_overlayAppendNarrowBuffer;
	do {
		*destination++ = *source;
	} while (*source++ != 0);
	AppendText(g_overlayAppendNarrowBuffer, p_addSpace);
}

// FUNCTION: LEGORACERS2 0x004c5100
const LegoU16* GlobalOverlayGlyphReplacementManagerView::GetIconKeyword(LegoU32 p_index) const
{
	return m_entries[p_index]->m_text;
}
