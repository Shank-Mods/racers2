#include "game/weapons/weaponsmanager.h"

#include "game/objects/gameobjectdispatch.h"
#include "memory/memoryheap.h"

GameObject* __fastcall WeaponsManagerDestroy(GameObject*, void*, LegoU32);
// Unfinished boundaries; see controllerdeferred.cpp.
void __fastcall WeaponsManagerInitialize(GameObject*, void*);                 // 48fea0
void __fastcall WeaponsManagerRemove(GameObject*, void*);                     // 48ff30
LegoU32 __fastcall WeaponsManagerUpdate(GameObject*, void*, LegoU32);         // 48ff80
void __fastcall WeaponsManagerSlot0x3c(GameObject*, void*, LegoU32, LegoU32); // 48ffb0
void __fastcall UnfinishedWeaponPickupBandSlot(void*, void*);                 // table 5341b8
void __fastcall UnfinishedWeaponsManagerPartSlot(void*, void*);               // table 5341a4

// Retail table 0x00534150. It is not labelled as data until the four
// unfinished slots hold recovered functions.
extern const GameObjectDispatchView g_weaponsManagerDispatch = {
	&WeaponsManagerDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&WeaponsManagerInitialize,
	&GameObjectBaseTrue,
	&WeaponsManagerUpdate,
	&WeaponsManagerRemove,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&GameObjectBaseDrawChild,
	&GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,
	&WeaponsManagerSlot0x3c,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

typedef void(__fastcall* WeaponsManagerPartSlot)(void*, void*);

// Stand-ins for retail tables 0x005341b8 (five slots) and 0x005341a4 (six
// slots). None of their functions is recovered, so every slot stops the game
// and reports the table.
static const WeaponsManagerPartSlot g_weaponPickupBandDispatch[5] = {
	&UnfinishedWeaponPickupBandSlot,
	&UnfinishedWeaponPickupBandSlot,
	&UnfinishedWeaponPickupBandSlot,
	&UnfinishedWeaponPickupBandSlot,
	&UnfinishedWeaponPickupBandSlot
};
static const WeaponsManagerPartSlot g_weaponsManagerPartDispatch[6] = {
	&UnfinishedWeaponsManagerPartSlot,
	&UnfinishedWeaponsManagerPartSlot,
	&UnfinishedWeaponsManagerPartSlot,
	&UnfinishedWeaponsManagerPartSlot,
	&UnfinishedWeaponsManagerPartSlot,
	&UnfinishedWeaponsManagerPartSlot
};

// The stores follow retail order. Retail builds the type word with the
// unrecovered helper at 0x00401410 and inlines the constructors of the two
// embedded parts, which is why their fields are set here.
// STUB: LEGORACERS2 0x0048fdd0
WeaponsManager::WeaponsManager(GameObjectTemplate* p_template) : GameObject(0x700, p_template, NULL)
{
	m_weaponCount = 0;
	m_unk0x19c = 0;
	m_unk0x228 = -1;
	m_unk0x22c = -1;
	m_unk0x274 = 0;
	m_unk0x290 = -1;
	m_unk0x294 = -1;
	m_unk0x2dc = 0;
	m_pickupBands.m_vtable = g_weaponPickupBandDispatch;
	m_unk0x2fc = -1;
	m_unk0x300 = -1;
	m_unk0x36c = 0;
	m_unk0x2f8.m_vtable = g_weaponsManagerPartDispatch;
	m_unk0x394 = 0;
	m_vtable = &g_weaponsManagerDispatch;
}

// Retail 0x0048fe60. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 WeaponsManagerGetObjectSize()
{
	return sizeof(WeaponsManager);
}

// FUNCTION: LEGORACERS2 0x0048fe70
GameObject* __fastcall WeaponsManagerDestroy(GameObject* p_object, void*, LegoU32 p_flags)
{
	((WeaponsManager*) p_object)->~WeaponsManager();
	if (p_flags & 1) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// STUB: LEGORACERS2 0x0048fe90
WeaponsManager::~WeaponsManager()
{
	m_vtable = &g_weaponsManagerDispatch;
}
