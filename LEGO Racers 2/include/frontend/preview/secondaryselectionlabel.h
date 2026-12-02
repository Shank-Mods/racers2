#ifndef LR2_SECONDARYSELECTIONLABEL_H
#define LR2_SECONDARYSELECTIONLABEL_H

#include "decomp.h"
#include "types.h"

class BitmapFont;
struct GlobalOverlayRecord;

struct SecondarySelectionLabel {
	void LoadSecondarySelectionLabel();
	void ReleaseSecondarySelectionLabel();
	void ScrollSecondarySelectionLabel(const LegoFloat* p_offset);
	void SetSecondarySelectionLabelString(const LegoU16* p_text, LegoU32 p_flags, LegoFloat p_time);
	void SetSecondarySelectionLabelFont(BitmapFont* p_font, LegoFloat p_scale);
	void SetSecondarySelectionLabelText(LegoS32 p_stringIndex, LegoU32 p_flags, LegoFloat p_time);
	GlobalOverlayRecord* m_record;
	LegoFloat m_width;
	LegoFloat m_scale;
};
DECOMP_SIZE_ASSERT(SecondarySelectionLabel, 0x0c);

void* __fastcall ConstructSecondarySelectionLabel(void*, void*);
void __fastcall UpdateSecondarySelectionLabel(void*, void*, LegoFloat p_elapsed);

#endif
