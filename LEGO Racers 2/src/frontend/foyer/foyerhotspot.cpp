#include "frontend/foyer/foyermanager.h"
#include "frontend/foyer/foyerselectionhelpers.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"

#include <new.h>
#include <stddef.h>

// A spot in the Adventure foyer that the player can walk into ("cFoyerHotSpot",
// type 9; PS2 FoyerHotSpot): a sphere with a slot number. While a foyer
// manager exists, setup puts the hot spot in the manager's m_objectStates
// table at its slot and shutdown clears it. The foyer manager's update tests
// every hot spot each frame (CheckFoyerHotSpotActivation) and takes the slot of
// the first one the player stands in as its current selection (0..2 and so
// on: the doors the foyer menus open).

// Retail .rdata 0x00530fa8.
static const LegoFloat c_foyerHotSpotPi = 3.14159274f;

// The record of a hot spot.
struct FoyerHotSpotTemplate {
	GameObjectTemplate m_base; // 0x00
	Vector3 m_position;        // 0x34, centre of the sphere
	LegoFloat m_radius;        // 0x40
	LegoS32 m_slot;            // 0x44, index into FoyerManager::m_objectStates
};
DECOMP_SIZE_ASSERT(FoyerHotSpotTemplate, 0x48);

struct FoyerHotSpot : GameObject {
	Vector3 m_position;          // 0x58
	LegoFloat m_radiusSquared;   // 0x64
	LegoS32 m_slot;              // 0x68, read by FoyerManagerUpdateObject as the selection
};
DECOMP_SIZE_ASSERT(FoyerHotSpot, 0x6c);
DECOMP_STATIC_ASSERT(offsetof(FoyerHotSpot, m_radiusSquared) == 0x64);
DECOMP_STATIC_ASSERT(offsetof(FoyerHotSpot, m_slot) == 0x68);

// Two pi, set by the static initializer at 0x0043c240. The hot spot code does
// not read it.
// GLOBAL: LEGORACERS2 0x0056cc24
LegoFloat g_foyerHotSpotTwoPi = c_foyerHotSpotPi * 2.0f;

void __fastcall FUN_0043a410(void* p_this, void*, void* p_entry); // foyermanager.cpp: m_objectStates[slot] = entry
void __fastcall FUN_0043a420(void* p_this, void*, void* p_entry); // foyermanager.cpp: m_objectStates[slot] = NULL

void __fastcall InitializeFoyerHotSpot(GameObject* p_object, void*);
void __fastcall RemoveFoyerHotSpot(GameObject* p_object, void*);

// Retail 0x0042d260 (shared through code folding with cMapMarker's size
// slot): slot +0x50, the object size 0x6c.
static LegoU32 __fastcall GetFoyerHotSpotSize(GameObject*, void*)
{
	return sizeof(FoyerHotSpot);
}

// Retail table 0x00530fc4: 21 slots, with the object size at +0x50. Keep
// retail's length: a call through a missing slot reads whatever follows.
static const GameObjectSizedDispatchView g_foyerHotSpotDispatch = {
	{&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeFoyerHotSpot,
	&GameObjectBaseZero,
	&GameObjectBaseZeroOneArgument,
	&RemoveFoyerHotSpot,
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
	&GetFoyerHotSpotSize
};

static const LegoChar* __fastcall GetFoyerHotSpotFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x0043c280 (factory slot +0x04; inside the inventory entry at
// 0x0043c260). Retail briefly stores the intermediate table 0x0052f848 (the
// race start position's) before its own. The record keeps the radius; the
// object keeps its square.
static GameObject* __fastcall ConstructFoyerHotSpot(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	FoyerHotSpot* spot = (FoyerHotSpot*) AllocateHeapMemory(sizeof(FoyerHotSpot));
	if (spot == NULL) {
		return NULL;
	}
	new (spot) GameObject(0x900, p_template, NULL);
	const FoyerHotSpotTemplate* source = (const FoyerHotSpotTemplate*) p_template;
	spot->m_position = source->m_position;
	spot->m_radiusSquared = source->m_radius * source->m_radius;
	spot->m_slot = source->m_slot;
	spot->m_vtable = &g_foyerHotSpotDispatch.m_base;
	return spot;
}

// Slot +0x10. Retail does not check that a foyer manager exists here (only
// the shutdown does); the check keeps a hot spot loaded outside the foyer
// (Sandy Bay's "Track 5" layer in a race) from writing through NULL.
// FUNCTION: LEGORACERS2 0x0043c2f0
void __fastcall InitializeFoyerHotSpot(GameObject* p_object, void*)
{
	p_object->Initialize();
	// Retail does not test the manager here (Remove does).
	FoyerManager* manager = (FoyerManager*) g_gameController.m_foyerManager;
	DecompThiscallFunctionVoid(&FUN_0043a410, manager, p_object);
}

// Slot +0x1c.
// FUNCTION: LEGORACERS2 0x0043c310
void __fastcall RemoveFoyerHotSpot(GameObject* p_object, void*)
{
	FoyerManager* manager = (FoyerManager*) g_gameController.m_foyerManager;
	if (manager != NULL) {
		DecompThiscallFunctionVoid(&FUN_0043a420, manager, p_object);
	}
	p_object->Remove();
}

// Whether p_position lies strictly inside the hot spot's sphere. PS2
// FoyerHotSpot::CheckObjectActivation.
// STUB: LEGORACERS2 0x0043c330
LegoS32 __fastcall CheckFoyerHotSpotActivation(void* p_hotSpot, void*, const LegoFloat* p_position)
{
	FoyerHotSpot* spot = (FoyerHotSpot*) p_hotSpot;
	LegoFloat x = p_position[0] - spot->m_position.m_x;
	LegoFloat y = p_position[1] - spot->m_position.m_y;
	LegoFloat z = p_position[2] - spot->m_position.m_z;
	return x * x + y * y + z * z < spot->m_radiusSquared;
}

// Retail table 0x00530fb4.
static const GameObjectFactoryDispatch g_foyerHotSpotFactoryDispatch = {
	&GetFoyerHotSpotFactoryClassName,
	&ConstructFoyerHotSpot,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct FoyerHotSpotFactoryRegistration : GameObjectFactoryEntry {
	FoyerHotSpotFactoryRegistration() : GameObjectFactoryEntry("cFoyerHotSpot") { m_vtable = &g_foyerHotSpotFactoryDispatch; }
};

// Registered by the static initializer at 0x0043c260.
// GLOBAL: LEGORACERS2 0x0056cc08
static FoyerHotSpotFactoryRegistration g_foyerHotSpotFactoryRegistration;
