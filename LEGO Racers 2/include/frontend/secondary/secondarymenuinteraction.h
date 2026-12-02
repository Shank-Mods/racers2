#ifndef LR2_SECONDARYMENUINTERACTION_H
#define LR2_SECONDARYMENUINTERACTION_H
#include "frontend/menu/menumanager.h"
#include "frontend/secondary/secondarymanager.h"
LegoU32 __fastcall UpdateSecondaryMenuManager(
	MenuManager*,
	void*,
	LegoU32,
	LegoU32,
	LegoU32,
	SecondaryManagerMediaState*
);
void __fastcall ReleaseSecondaryObject8c(void*, void*);
#endif
