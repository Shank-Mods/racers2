#ifndef LR2_GAMECONTROLLERSESSIONQUERIES_H
#define LR2_GAMECONTROLLERSESSIONQUERIES_H
#include "game/controller/gamecontroller.h"
const LegoU32* __fastcall GetSecondarySessionCharacter(void*, void*, LegoU32, LegoU32*);
GameControllerScore* __fastcall GetControllerTrackScore(void*, void*, LegoU32, LegoU32);
GameControllerScore* __fastcall GetControllerWorldScore(void*, void*, LegoU32, LegoU32);
void __fastcall IncrementSecondaryModeProgress(LegoU32*, void*, LegoU32);
#endif
