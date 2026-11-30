#ifndef LR2_FOYER_SELECTION_HELPERS_H
#define LR2_FOYER_SELECTION_HELPERS_H

#include "types.h"

struct FoyerSceneResourceView;
struct GameObject;

void __fastcall ClearFoyerNpcText(GameObject*, void*);
// Defined in foyerhotspot.cpp.
LegoS32 __fastcall CheckFoyerHotSpotActivation(void* p_hotSpot, void*, const LegoFloat* p_position);
LegoU32 __fastcall IsFoyerSceneTransitionComplete(FoyerSceneResourceView* p_resource, void*);
class FoyerSceneResource;
GameObject* __fastcall GetFoyerSceneTriggerObject(FoyerSceneResource* p_resource, void*);

#endif
