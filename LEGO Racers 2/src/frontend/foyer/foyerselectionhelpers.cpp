#include "frontend/foyer/foyerselectionhelpers.h"

#include "frontend/overlay/textboxmanager.h"
#include "scene/scripts/foyerscene.h"

// FUNCTION: LEGORACERS2 0x00460070
void __fastcall ClearFoyerNpcText(GameObject* p_textState, void*)
{
	LegoU8* state = (LegoU8*) p_textState;
	if (*(LegoS32*) (state + 0x5c) != -1) {
		GameObject* textObject = *(GameObject**) (state + 0x60);
		if (textObject != NULL && *(LegoU32*) ((LegoU8*) textObject + 0x58) != 0) {
			DecompThiscallFunctionVoid(&ClearTextBoxManagerResources, textObject);
			*(GameObject**) (state + 0x60) = NULL;
		}
		*(LegoS32*) (state + 0x5c) = -1;
	}
}

// STUB: LEGORACERS2 0x004801c0
LegoU32 __fastcall IsFoyerSceneRunning(FoyerSceneResourceView* p_resource, void*)
{
	LegoS32 state = *(LegoS32*) ((LegoU8*) p_resource + 0x58);
	return state >= 1 && state <= 4;
}

// The object a scene's "$trigger" names: an actor index (0-12) gives that
// actor's object, anything larger is already the object.
// FUNCTION: LEGORACERS2 0x004801e0
GameObject* __fastcall GetFoyerSceneTriggerObject(FoyerSceneResource* p_resource, void*)
{
	LegoU32 trigger = p_resource->m_unk0x68;
	if (trigger > 12) {
		return (GameObject*) trigger;
	}
	return *(GameObject**) ((LegoU8*) p_resource->m_eventStorage + trigger * 0x94);
}
