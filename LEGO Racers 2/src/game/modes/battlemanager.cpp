#include "frontend/foyer/foyermanager.h"
#include "game/controller/gamecontrollerinitialization.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/session/gamecontrollersession.h"
#include "memory/memoryheap.h"

#include <new>

struct BattleManager : GameObject {
	LegoU32 m_state;
	LegoFloat m_elapsed;
	LegoU8 m_unk0x60[0xc4 - 0x60];
	BattleManager(GameObjectTemplate*);
	~BattleManager();
};
DECOMP_SIZE_ASSERT(BattleManager, 0xc4);
static LegoU32 __fastcall GetBattleManagerSize(GameObject*, void*);
static GameObject* __fastcall DestroyBattleManager(GameObject*, void*, LegoU32);
static LegoU32 __fastcall UpdateBattleManager(GameObject*, void*, LegoU32);
void __fastcall RunDeferredBattleState(GameObject*, void*, LegoU32);
struct BattleManagerDispatch {
	GameObjectDispatchView m_object;
	GameObjectDispatchView::Value m_size;
};
// Retail52f444, complete21-slotinterface.
// GLOBAL: LEGORACERS2 0x0052f444
extern const BattleManagerDispatch g_battleManagerDispatch = {
	{&DestroyBattleManager,       &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,         &GameObjectBaseNoOp,
	 &FoyerManagerInitialize,     &GameObjectBaseTrue,
	 &UpdateBattleManager,        &GameObjectBaseRemove,
	 &GameObjectBaseZero,         &GameObjectBaseZero,
	 &GameObjectBaseNoOp,         &GameObjectBaseNoOp,
	 &GameObjectBaseDrawChild,    &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,         &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,         &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion, &GameObjectBaseNoOpOneArgument},
	&GetBattleManagerSize
};

// STUB: LEGORACERS2 0x00406040
BattleManager::BattleManager(GameObjectTemplate* p_template) : GameObject(0x900, p_template, NULL)
{
	m_state = 8;
	m_vtable = &g_battleManagerDispatch.m_object;
}
GameObject* __fastcall ConstructBattleManager(void* p_storage, void*, GameObjectTemplate* p_template)
{
	return new (p_storage) BattleManager(p_template);
}
// FUNCTION: LEGORACERS2 0x00406070
static LegoU32 __fastcall GetBattleManagerSize(GameObject*, void*)
{
	return 0xc4;
}
// FUNCTION: LEGORACERS2 0x00406080
static GameObject* __fastcall DestroyBattleManager(GameObject* p_object, void*, LegoU32 p_flags)
{
	((BattleManager*) p_object)->~BattleManager();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}
// FUNCTION: LEGORACERS2 0x004060a0
BattleManager::~BattleManager()
{
	m_vtable = &g_battleManagerDispatch.m_object;
}
// STUB: LEGORACERS2 0x004060b0
static LegoU32 __fastcall UpdateBattleManager(GameObject* p_object, void*, LegoU32 p_frame)
{
	BattleManager* manager = (BattleManager*) p_object;
	union {
		LegoU32 m_word;
		LegoFloat m_float;
	} elapsed;
	elapsed.m_word = p_frame;
	manager->m_elapsed += elapsed.m_float;
	// Construction sets8; the retail switch has cases0..6 and returns1 for8.
	// Gameplay changes this state only after a battle is selected in the menu.
	if (manager->m_state <= 6) {
		RunDeferredBattleState(p_object, NULL, p_frame);
	}
	return 1;
}

// The racer that is not p_racer (the last such in the session list): the
// two-player battle's opponent.
// STUB: LEGORACERS2 0x004067e0
GameObject* __fastcall FindBattleOpponent(GameObject*, void*, GameObject* p_racer)
{
	GameControllerSession* session = GetGameControllerSession();
	GameObject* opponent = NULL;
	for (LegoS32 index = 0; index < (LegoS32) session->m_unk0x18; ++index) {
		GameObject* racer = (GameObject*) session->m_unk0x28[index];
		if (racer != p_racer) {
			opponent = racer;
		}
	}
	return opponent;
}

// The battle's per-racer word at +0x68 (12 bytes per session racer), 0 for
// a racer not in the session. The race HUD shows it as the place.
// STUB: LEGORACERS2 0x00406980
LegoS32 __fastcall GetBattleRacerPlace(GameObject* p_manager, void*, GameObject* p_racer)
{
	GameControllerSession* session = GetGameControllerSession();
	for (LegoS32 index = 0; index < (LegoS32) session->m_unk0x18; ++index) {
		if ((GameObject*) session->m_unk0x28[index] == p_racer) {
			return *(LegoS32*) ((LegoU8*) p_manager + 0x68 + index * 12);
		}
	}
	return 0;
}
