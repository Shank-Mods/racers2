#include "frontend/foyer/foyermanager.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"

#include <new.h>

// A starting place in the foyer ("cFoyerStartPos", type 9): the race start
// position (cRaceStartPos) plus a slot number. While a foyer manager exists,
// setup puts the object in the manager's slot table and shutdown clears it.
// Retail builds it through the same three constructors as the race start
// position (tables 0x0052f848 and 0x00530e00) before its own table.

struct FoyerStartPositionTemplate {
	GameObjectTemplate m_base; // 0x00
	Vector3 m_position;        // 0x34
	Quaternion m_orientation;  // 0x40
	LegoS32 m_slot;            // 0x50
};
DECOMP_SIZE_ASSERT(FoyerStartPositionTemplate, 0x54);

struct FoyerStartPosition : GameObject {
	Vector3 m_position;       // 0x58
	Quaternion m_orientation; // 0x64
	LegoS32 m_slot;           // 0x74, index into FoyerManager::m_sceneObjects
};
DECOMP_SIZE_ASSERT(FoyerStartPosition, 0x78);

struct FoyerStartPositionDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getAllocationSize)(GameObject*, void*);
};
DECOMP_SIZE_ASSERT(FoyerStartPositionDispatch, 0x54);

static LegoU32 __fastcall GetFoyerStartPositionSize(GameObject*, void*);
void __fastcall InitializeFoyerStartPosition(GameObject* p_object, void*);
void __fastcall RemoveFoyerStartPosition(GameObject* p_object, void*);
void __fastcall AddFoyerSceneObject(FoyerManager* p_manager, void*, FoyerStartPosition* p_position);
void __fastcall RemoveFoyerSceneObject(FoyerManager* p_manager, void*, FoyerStartPosition* p_position);

// Retail table 0x00530dac.
static const FoyerStartPositionDispatch g_foyerStartPositionDispatch = {
	{&GameObjectBaseDestroy,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeFoyerStartPosition,
	 &GameObjectBaseTrue,
	 &GameObjectBaseZeroOneArgument,
	 &RemoveFoyerStartPosition,
	 &GameObjectBaseZero,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseDrawChild,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 &GameObjectBaseNoOpOneArgument},
	&GetFoyerStartPositionSize
};

static const LegoChar* __fastcall GetFoyerStartPositionFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x0043a200 (inside the inventory entry at 0x0043a1e0). The record is
// always kept (flag 4).
static GameObject* __fastcall ConstructFoyerStartPosition(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	if ((p_template->m_flags & 4) != 4) {
		p_template->m_flags |= 4;
	}
	void* storage = AllocateHeapMemory(sizeof(FoyerStartPosition));
	if (storage == NULL) {
		return NULL;
	}
	const FoyerStartPositionTemplate* source = (const FoyerStartPositionTemplate*) p_template;
	FoyerStartPosition* position = (FoyerStartPosition*) new (storage) GameObject(0x900, p_template, NULL);
	position->m_position = source->m_position;
	position->m_orientation = source->m_orientation;
	position->m_slot = source->m_slot;
	position->m_vtable = &g_foyerStartPositionDispatch.m_base;
	return position;
}

// Retail 0x0043a2a0 (slot +0x50).
static LegoU32 __fastcall GetFoyerStartPositionSize(GameObject*, void*)
{
	return sizeof(FoyerStartPosition);
}

// FUNCTION: LEGORACERS2 0x0043a2b0
void __fastcall InitializeFoyerStartPosition(GameObject* p_object, void*)
{
	FoyerManager* manager = (FoyerManager*) g_gameController.m_foyerManager;
	if (manager != NULL) {
		DecompThiscallFunctionVoid(&AddFoyerSceneObject, manager, (FoyerStartPosition*) p_object);
	}
	p_object->Initialize();
}

// FUNCTION: LEGORACERS2 0x0043a2d0
void __fastcall RemoveFoyerStartPosition(GameObject* p_object, void*)
{
	FoyerManager* manager = (FoyerManager*) g_gameController.m_foyerManager;
	if (manager != NULL) {
		DecompThiscallFunctionVoid(&RemoveFoyerSceneObject, manager, (FoyerStartPosition*) p_object);
	}
	p_object->Remove();
}

// FUNCTION: LEGORACERS2 0x0043a440
void __fastcall AddFoyerSceneObject(FoyerManager* p_manager, void*, FoyerStartPosition* p_position)
{
	LegoS32 slot = p_position->m_slot;
	if (slot >= 0 && slot < 13) {
		p_manager->m_sceneObjects[slot] = p_position;
	}
}

// FUNCTION: LEGORACERS2 0x0043a460
void __fastcall RemoveFoyerSceneObject(FoyerManager* p_manager, void*, FoyerStartPosition* p_position)
{
	LegoS32 slot = p_position->m_slot;
	if (slot >= 0 && slot < 13) {
		p_manager->m_sceneObjects[slot] = NULL;
	}
}

// Retail table 0x00530d9c.
static const GameObjectFactoryDispatch g_foyerStartPositionFactoryDispatch = {
	&GetFoyerStartPositionFactoryClassName,
	&ConstructFoyerStartPosition,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct FoyerStartPositionFactoryRegistration : GameObjectFactoryEntry {
	FoyerStartPositionFactoryRegistration() : GameObjectFactoryEntry("cFoyerStartPos")
	{
		m_vtable = &g_foyerStartPositionFactoryDispatch;
	}
};

// Registered by the static initializer at 0x0043a1e0.
// GLOBAL: LEGORACERS2 0x0056cb90
static FoyerStartPositionFactoryRegistration g_foyerStartPositionFactoryRegistration;
