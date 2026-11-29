#include "game/controller/gamecontroller.h"
#include "game/weapons/weaponsmanager.h"
#include "types.h"

struct ControllerTaskTargetStateView {
	undefined m_gap0x00[0xdc];
	LegoU32 m_state;
	undefined m_gap0xe0[0xb8];
	LegoFloat m_taskType6Value;  // +0x198
	LegoFloat m_taskType10Value; // +0x19c
	LegoFloat m_taskType9Value;  // +0x1a0
	LegoFloat m_taskType5Value;  // +0x1a4
};

// STUB: LEGORACERS2 0x0044a870
LegoU32 __fastcall GetControllerTaskTypeForTarget(GameObject* p_target, void*)
{
	GameObject* owner = ((WeaponsManager*) g_gameController.m_weaponsManager)->FindRacerWeapon(p_target);
	ControllerTaskTargetStateView* state = (ControllerTaskTargetStateView*) p_target;
	if (owner != NULL && *(LegoU32*) ((LegoU8*) owner + 0x180) == 7) {
		return 0;
	}
	if (state->m_taskType10Value > 0.0f) {
		return 10;
	}
	if (state->m_taskType9Value > 0.0f) {
		return 9;
	}
	if (state->m_taskType6Value < 0.0f || state->m_taskType6Value > 0.0f) {
		return 6;
	}
	if (state->m_taskType5Value > 0.0f) {
		return 5;
	}
	if (state->m_state == 2) {
		return 3;
	}
	return *(LegoU32*) (*(LegoU32*) ((LegoU8*) p_target + 0x120) + 0x3c) == 1 ? 7 : 4;
}
