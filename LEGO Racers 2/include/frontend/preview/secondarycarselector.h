#ifndef LR2_SECONDARYCARSELECTOR_H
#define LR2_SECONDARYCARSELECTOR_H
#include "types.h"
class BitmapFont;
struct SecondaryManagerMediaState;
void __fastcall LoadSecondaryCarSelector(void*, void*, BitmapFont*, LegoS32);
void __fastcall ReleaseSecondaryCarSelector(void*, void*);
void __fastcall BeginSecondaryCarSelection(void*, void*, LegoU32 p_player, LegoS32 p_carSet, LegoU32 p_canGoBack);
LegoS32 __fastcall UpdateSecondaryCarSelection(void*, void*, LegoFloat, SecondaryManagerMediaState*);
void __fastcall FinishSecondaryCarSelection(void*, void*);
LegoS32 __fastcall GetSecondaryCarBuilderHelpStep(void*, void*, LegoU32* p_flags);
#endif
