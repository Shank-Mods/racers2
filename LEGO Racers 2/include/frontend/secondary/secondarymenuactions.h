#ifndef LR2_SECONDARYMENUACTIONS_H
#define LR2_SECONDARYMENUACTIONS_H
#include "frontend/menu/menumanager.h"
void __fastcall DisableSecondaryInactivityTimer(void*, void*);
LegoBool32 __fastcall ApplyMenuConfirmAction(MenuManager*, void*);
LegoS32 __fastcall GetMenuParentAction(MenuManager*, void*);
#endif
