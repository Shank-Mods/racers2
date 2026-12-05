#include "frontend/overlay/globaloverlayglyph.h"

#include "frontend/overlay/globaloverlaymanager.h"
#include "frontend/overlay/overlayrecords.h"

namespace
{

LegoFloat GetRecordGlyphOffsetScale(const GlobalOverlayRecord* p_record)
{
	if ((p_record->m_animationFlags & 8) != 0) {
		return p_record->m_scale;
	}
	return 1.0f;
}

} // namespace

// STUB: LEGORACERS2 0x004c4f70
LegoBool32 __fastcall HasGlobalOverlayGlyphReplacement(
	GlobalOverlayGlyphReplacementManagerView* p_manager,
	void*,
	const LegoU16* p_text,
	LegoU32* p_matchedLength
)
{
	for (LegoS32 index = 0; index < p_manager->m_entryCount; ++index) {
		if (CompareOverlayTextPrefix(p_manager, NULL, p_manager->m_entries[index]->m_text, p_text, p_matchedLength)) {
			return TRUE;
		}
	}
	return FALSE;
}

// STUB: LEGORACERS2 0x004c4fc0
void __fastcall ApplyGlobalOverlayGlyphReplacement(
	GlobalOverlayGlyphReplacementManagerView* p_manager,
	void*,
	LegoU32 p_glyphIndex,
	GlobalOverlayRecord* p_record,
	BitmapGlyphQuad* p_quad,
	LegoFloat* p_advance
)
{
	GlobalOverlayGlyphEntryView* entry = p_manager->m_entries[p_glyphIndex];
	LegoFloat scale;
	LegoFloat baseHeight;
	scale = GetRecordGlyphOffsetScale(p_record);
	baseHeight = *(LegoFloat*) ((LegoU8*) p_record->m_font + 0x18) * *(LegoFloat*) ((LegoU8*) p_record->m_font + 0x20);
	LegoFloat scaledHeight = entry->m_heightScale * baseHeight;
	LegoFloat topOffset = ((baseHeight - scaledHeight) * scale) * 0.5f;
	*p_advance = entry->m_widthScale * scaledHeight;
	p_quad->m_top += topOffset;
	p_quad->m_right = p_quad->m_left + *p_advance;
	LegoU32* destination = (LegoU32*) &p_quad->m_texture;
	p_quad->m_bottom = p_quad->m_top + scaledHeight;
	LegoU32 index = 0;
	const LegoU32* source = (const LegoU32*) &entry->m_texture;
	while (index < 5) {
		destination[index] = source[index];
		index += 1;
	}
}

// FUNCTION: LEGORACERS2 0x004c5030
LegoFloat GlobalOverlayGlyphReplacementManagerView::MeasureGlobalOverlayGlyphReplacement(
	const LegoU16* p_text,
	LegoU32* p_matchedLength,
	BitmapFont* p_font
)
{
	LegoS32 index = 0;
	GlobalOverlayGlyphEntryView* entry;
	while (index < m_entryCount) {
		entry = m_entries[index];
		if (DecompThiscallFunction(&CompareOverlayTextPrefix, this, entry->m_text, p_text, p_matchedLength)) {
			return ((*(LegoFloat*) ((LegoU8*) p_font + 0x20) * p_font->m_scaleY) * entry->m_heightScale) * entry->m_widthScale;
		}
		++index;
	}
	return 0.0f;
}

// FUNCTION: LEGORACERS2 0x004c5090
LegoFloat __fastcall GetGlobalOverlayGlyphReplacementAdvance(
	GlobalOverlayGlyphReplacementManagerView* p_manager,
	void*,
	LegoU32 p_glyphIndex,
	BitmapFont* p_font
)
{
	GlobalOverlayGlyphEntryView* entry = p_manager->m_entries[p_glyphIndex];
	// The explicit grouping is load-bearing in VC6 (50% without it), the value is the same.
	return ((*(LegoFloat*) ((LegoU8*) p_font + 0x20) * p_font->m_scaleY) * entry->m_heightScale) * entry->m_widthScale;
}
