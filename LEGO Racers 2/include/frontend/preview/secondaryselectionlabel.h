#ifndef LR2_SECONDARYSELECTIONLABEL_H
#define LR2_SECONDARYSELECTIONLABEL_H

#include "decomp.h"
#include "types.h"

class BitmapFont;
struct GlobalOverlayRecord;

struct SecondarySelectionLabel {
	GlobalOverlayRecord* m_record;
	LegoFloat m_width;
	LegoFloat m_scale;
};
DECOMP_SIZE_ASSERT(SecondarySelectionLabel, 0x0c);

void* __fastcall ConstructSecondarySelectionLabel(void*, void*);
void __fastcall LoadSecondarySelectionLabel(void*, void*);
void __fastcall ReleaseSecondarySelectionLabel(void*, void*);
void __fastcall ScrollSecondarySelectionLabel(void*, void*, const LegoFloat* p_offset);
void __fastcall SetSecondarySelectionLabelFont(void*, void*, BitmapFont*, LegoFloat);
void __fastcall SetSecondarySelectionLabelText(void*, void*, LegoS32 p_stringIndex, LegoU32 p_flags, LegoFloat p_time);
void __fastcall SetSecondarySelectionLabelString(void*, void*, const LegoU16* p_text, LegoU32 p_flags, LegoFloat p_time);
void __fastcall UpdateSecondarySelectionLabel(void*, void*, LegoFloat p_elapsed);

#endif
