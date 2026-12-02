#ifndef LR2_BODYPARTRESOURCES_H
#define LR2_BODYPARTRESOURCES_H

#include "game/character/bodypartmanager.h"

void __fastcall ReleaseCharacterVisualHeadModels(BodypartManager*, void*);
void __fastcall InitializeSecondaryCharacterResources(void*, void*);
void __fastcall ReleaseSecondaryCharacterResources(void*, void*);

#endif
