#include "game/pause/pausedetector.h"

#include "frontend/secondary/secondarymanager.h"
#include "game/controller/gamecontroller.h"
#include "game/modes/battlemanager.h"
#include "game/controller/gamecontrollerinitialization.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/pause/globalpause.h"
#include "game/session/gamecontrollersession.h"
#include "physics/timing/simulationscheduler.h"

#include <new.h>

// GLOBAL: LEGORACERS2 0x00572f94
LegoU32 g_unk0x00572f94;

void* __fastcall SelectPauseTargetData(GameObject* p_object, void* p_unusedEdx, LegoU32 p_mode);

namespace
{
struct PauseTargetFlagsView {
	undefined m_unk0x00[0x04];
	LegoU32 m_flags; // 0x04
};

struct PauseManagerStateView {
	undefined m_unk0x00[0x58];
	LegoS32 m_state; // 0x58
	undefined m_unk0x5c[4];
	LegoS32 m_secondaryState; // 0x60
};

struct PauseManagerRequestView {
	undefined m_unk0x00[0x58];
	void* m_request; // 0x58
};

} // namespace

// Retail constructor first installs the base-compatible table at 0x0052f63c;
// its startup caller then replaces it with the update table at 0x0052f5ec.
// GLOBAL: LEGORACERS2 0x0052f63c
extern const GameObjectDispatchView g_pauseDetectorInitialDispatch = GAME_OBJECT_BASE_DISPATCH_INITIALIZER;
extern const GameObjectDispatchView g_pauseDetectorDispatch = {
	&GameObjectBaseDestroy,      &GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,         &GameObjectBaseNoOp,
	&FoyerManagerInitialize,   &GameObjectBaseTrue,
	&PauseDetectorUpdate,        &GameObjectBaseRemove,
	&GameObjectBaseZero,         &GameObjectBaseZero,
	&GameObjectBaseNoOp,         &GameObjectBaseNoOp,
	&GameObjectBaseDrawChild,    &GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,         &GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,         &GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion, &GameObjectBaseNoOpOneArgument,
};

// FUNCTION: LEGORACERS2 0x00407f00
PauseDetector::PauseDetector(GameObjectTemplate* p_template) : GameObject(e_gameObjectClass9, p_template, NULL)
{
	m_vtable = &g_pauseDetectorInitialDispatch;
}

// This startup bridge applies the final dispatch after the retail constructor
// returns, matching the store at 0x004073c2.
GameObject* __fastcall ConstructPauseDetector(void* p_storage, void*, GameObjectTemplate* p_template)
{
	PauseDetector* detector = new (p_storage) PauseDetector(p_template);
	detector->m_vtable = &g_pauseDetectorDispatch;
	return detector;
}

// STUB: LEGORACERS2 0x0040b4e0
LegoU32 __fastcall PauseDetectorUpdate(GameObject*, void*, LegoU32)
{
	void* selectedData;
	if (g_gameControllerSession->m_unk0x00 == 2 || GetGlobalPauseController().m_paused != 0 ||
		GetGlobalPauseController().IsBeforeDeadline() != FALSE) {
		return 0;
	}

	LegoBool32 shouldRequestPause = FALSE;
	switch (g_gameController.m_state) {
	case 3:
		shouldRequestPause =
			(((PauseManagerStateView*) g_gameController.m_foyerManager)->m_state == 1 &&
			 ((PauseManagerStateView*) g_gameController.m_secondaryManager)->m_state != 2);
		break;
	case 4: {
		PauseManagerStateView* manager = (PauseManagerStateView*) g_gameController.m_raceManager;
		shouldRequestPause = manager->m_secondaryState == 0 && manager->m_state >= 1 && manager->m_state <= 2 &&
							 g_gameControllerSession->m_mode != 8;
		break;
	}
	case 5:
		shouldRequestPause = ((BattleManager*) g_gameController.m_battleManager)->m_state == BattleManager::e_stateFighting;
		break;
	case 6:
		shouldRequestPause = *(LegoU32*) ((LegoU8*) g_gameController.m_bonusGameManager + 0xf8) == 2;
		break;
	}

	if (g_unk0x00572f94 != 0) {
		shouldRequestPause = FALSE;
	}
	PauseManagerRequestView* requestState = (PauseManagerRequestView*) g_gameController.m_secondaryFxManager;
	if (*(LegoU32*) requestState->m_request != 0) {
		shouldRequestPause = FALSE;
	}

	SecondaryManager* secondary = (SecondaryManager*) g_gameController.m_secondaryManager;
	if (secondary->m_state != 9 || shouldRequestPause == FALSE) {
		return 0;
	}

	LegoS32 index;
	GameControllerSession* session = g_gameControllerSession;
	GameObject* selectedObject = NULL;
	LegoBool32 foundInputObject = FALSE;
	index = 0;
	if ((LegoS32) session->m_unk0x18 > 0) {
		while (1) {
			session = g_gameControllerSession;
			if ((LegoS32) session->m_unk0x18 <= index) {
				break;
			}
			GameObject* object = (GameObject*) session->m_unk0x28[index];
			if (object != NULL && ((LegoU32*) object)[0x6c / 4] == 1) {
				selectedData = DecompThiscallFunction(&SelectPauseTargetData, object, 0);
				if (((PauseTargetFlagsView*) selectedData)->m_flags & 0x200) {
					foundInputObject = TRUE;
					selectedObject = object;
					break;
				}
			}
			++index;
		}
	}

	if (secondary->m_unk0x78->PauseConditionSlotIsSet() != FALSE) {
		selectedObject = secondary;
	}
	else if (!foundInputObject) {
		return 0;
	}

	GetGlobalPauseController().RequestPauseForObject(selectedObject);
	return TRUE;
}

// STUB: LEGORACERS2 0x0042b300
LegoBool32 SecondaryManagerMediaState::PauseConditionSlotIsSet()
{
	if (IsSlotEnabled(2) == FALSE) {
		return FALSE;
	}
	Refresh(4);
	return (((const LegoU8*) this)[0x28] & 0x40) >> 6;
}

// STUB: LEGORACERS2 0x0044a520
void* __fastcall SelectPauseTargetData(GameObject* p_object, void*, LegoU32 p_mode)
{
	LegoU32 state = *(LegoU32*) ((LegoU8*) p_object + 0x68);
	if (p_mode == 0 && state != 1 && state != 3) {
		return (LegoU8*) p_object + 0xc8;
	}
	return (LegoU8*) p_object + 0xb4;
}

// FUNCTION: LEGORACERS2 0x004bb760
void GlobalPauseController::RequestPauseForObject(GameObject* p_object)
{
	m_enterRequested = 1;
	m_observerMode = (LegoU32) p_object;
}
