#ifndef LR2_SECONDARYDEFERRED_H
#define LR2_SECONDARYDEFERRED_H
#include "frontend/secondary/secondarymanager.h"
// Explicit unfinished post-menu operations. See secondarydeferred.cpp.
void __fastcall RestartSecondaryBattle(void*, void*);
void __fastcall RestartSecondaryRace(void*, void*, LegoU32);
void __fastcall StartSecondarySessionRace(void*, void*, LegoU32, LegoU32, LegoU32);
#endif
