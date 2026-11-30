#ifndef LR2_SECONDARYCARSELECTOR_H
#define LR2_SECONDARYCARSELECTOR_H
#include "types.h"
class BitmapFont;
void __fastcall LoadSecondaryCarSelector(void*, void*, BitmapFont*, LegoS32);
void __fastcall ReleaseSecondaryCarSelector(void*, void*);
LegoS32 __fastcall GetSecondaryCarBuilderHelpStep(void*, void*, LegoU32* p_flags);
#endif
