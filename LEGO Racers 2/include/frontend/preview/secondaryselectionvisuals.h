#ifndef LR2_SECONDARYSELECTIONVISUALS_H
#define LR2_SECONDARYSELECTIONVISUALS_H

#include "portable.h" // __fastcall off x86

void __fastcall InitializeSelectionGridSprites(void*, void*);
void __fastcall InitializeSelectionGridModels(void*, void*);
void __fastcall InitializeSelectionGridCarDisplays(void*, void*);
void __fastcall InitializeSelectionGridNavigationArrows(void*, void*);
void __fastcall ReleaseSelectionGridNavigationArrows(void*, void*);

#endif
