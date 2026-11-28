#include "game/weapons/weaponsmanager.h"

#include "game/objects/gameobjectdispatch.h"
#include "memory/memoryheap.h"

#include <string.h>

// The weapon templates, retail 0x00572fc0 (shared by five classes), 0x00573580,
// 0x00573fb0 (corkscrew), 0x005740a8 and 0x00576490 (PS2 WeaponSlizer). They
// are zero in the executable image and filled by start-up initialisers at
// 0x00481050, 0x00481760, 0x00483880, 0x00485ae0 and 0x0048b540, none of
// which is recovered. Until they are, the rebuild's copies stay zero; that is
// harmless only because every weapon constructor is still a guard.
// The extents are the gaps to the next known global, not proven sizes.
static LegoU32 g_weaponTemplate[0x5c0 / 4];
static LegoU32 g_weaponTemplate0x4f0[0xa30 / 4];
static LegoU32 g_weaponCorkscrewTemplate[0xf8 / 4];
static LegoU32 g_weaponTemplate0x9f8[0x23e8 / 4];
static LegoU32 g_weaponSlizerTemplate[0x400 / 4];

GameObject* __fastcall WeaponsManagerDestroy(GameObject*, void*, LegoU32);
void __fastcall WeaponsManagerInitialize(GameObject*, void*);
void __fastcall WeaponsManagerRemove(GameObject*, void*);
// Unfinished boundaries; see controllerdeferred.cpp.
// Constructors of the nine weapon classes. Each takes the object's storage
// and its template and returns the object.
GameObject* __fastcall ConstructWeapon0x4f0(void*, void*, GameObjectTemplate*);   // 481910
GameObject* __fastcall ConstructWeaponCorkscrew(void*, void*, GameObjectTemplate*); // 483a50
GameObject* __fastcall ConstructWeapon0x9f8(void*, void*, GameObjectTemplate*);   // 485c90
GameObject* __fastcall ConstructWeapon0x45a8(void*, void*, GameObjectTemplate*);  // 486b90
GameObject* __fastcall ConstructWeapon0x220(void*, void*, GameObjectTemplate*);   // 488970
GameObject* __fastcall ConstructWeaponShockwave(void*, void*, GameObjectTemplate*); // 489ae0
GameObject* __fastcall ConstructWeaponSlizer(void*, void*, GameObjectTemplate*);  // 48b850
GameObject* __fastcall ConstructWeapon0x1b0(void*, void*, GameObjectTemplate*);   // 48db50
GameObject* __fastcall ConstructWeapon0x258(void*, void*, GameObjectTemplate*);   // 48e4f0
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

void __fastcall WeaponsManagerInitialize(GameObject* p_object, void*)
{
	((WeaponsManager*) p_object)->Initialize();
}

// Sets the two embedded parts up, creates every weapon object, then runs each
// weapon's own setup and clears the sixteen pairs at +0x1a0.
// Retail 0x0048fea0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void WeaponsManager::Initialize()
{
	if ((m_flags & 0x800000) == 0) {
		DecompThiscallVoid(&m_pickupBands.m_vtable[0], &m_pickupBands);
		DecompThiscallVoid(&m_unk0x2f8.m_vtable[0], &m_unk0x2f8);
		m_weaponCount = 0;
		CreateAllWeapons();
	}
	GameObject::Initialize();
	m_unk0x394 = 0;
	m_unk0x19c = 0;
	for (LegoS32 index = 0; index < m_weaponCount; index++) {
		GameObject* weapon = m_weapons[index];
		DecompThiscallVoid(&weapon->m_vtable->m_initialize, weapon);
	}
	for (LegoS32 pair = 0; pair < 16; pair++) {
		m_unk0x1a0[pair][1] = 0;
		m_unk0x1a0[pair][0] = 0;
	}
}

void __fastcall WeaponsManagerRemove(GameObject* p_object, void*)
{
	((WeaponsManager*) p_object)->Remove();
}

// Retail 0x0048ff30. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void WeaponsManager::Remove()
{
	for (LegoS32 index = m_weaponCount - 1; index >= 0; index--) {
		GameObject* weapon = m_weapons[index];
		DecompThiscallVoid(&weapon->m_vtable->m_remove, weapon);
	}
	GameObject::Remove();
	DestroyAllWeapons();
	DecompThiscallVoid(&m_unk0x2f8.m_vtable[4], &m_unk0x2f8);
	DecompThiscallVoid(&m_pickupBands.m_vtable[4], &m_pickupBands);
}

// Appends p_count objects of one weapon class, each flagged 0x400000.
#define CREATE_WEAPONS(p_count, p_size, p_construct, p_template)                                                       \
	for (index = p_count; index != 0; index--) {                                                                       \
		void* storage = AllocateHeapMemory(p_size);                                                                    \
		GameObject* weapon =                                                                                           \
			(storage != NULL) ? p_construct(storage, NULL, (GameObjectTemplate*) (p_template)) : NULL;                 \
		weapon->m_flags |= 0x400000;                                                                                   \
		m_weapons[m_weaponCount] = weapon;                                                                             \
		m_weaponCount++;                                                                                               \
	}

// Creates the 42 weapon objects of the nine weapon classes. The two
// corkscrews are named "CorkScrew1" and "CorkScrew2" in their template before
// each is built. PS2 WeaponsManager::CreateAllWeaponsForThisGame.
// STUB: LEGORACERS2 0x00490290
void WeaponsManager::CreateAllWeapons()
{
	LegoS32 index;
	CREATE_WEAPONS(2, 0x45a8, ConstructWeapon0x45a8, g_weaponTemplate)
	CREATE_WEAPONS(2, 0x6bc, ConstructWeaponShockwave, g_weaponTemplate)
	CREATE_WEAPONS(4, 0x258, ConstructWeapon0x258, g_weaponTemplate)

	const LegoChar* suffixes[2];
	suffixes[0] = "1";
	suffixes[1] = "2";
	for (LegoS32 corkscrew = 0; corkscrew < 2; corkscrew++) {
		LegoChar* name = (LegoChar*) &g_weaponCorkscrewTemplate[1];
		strcpy(name, "CorkScrew");
		strcat(name, suffixes[corkscrew]);
		CREATE_WEAPONS(1, 0x5bc, ConstructWeaponCorkscrew, g_weaponCorkscrewTemplate)
	}

	CREATE_WEAPONS(8, 0x2cb8, ConstructWeaponSlizer, g_weaponSlizerTemplate)
	CREATE_WEAPONS(4, 0x4f0, ConstructWeapon0x4f0, g_weaponTemplate0x4f0)
	CREATE_WEAPONS(4, 0x1b0, ConstructWeapon0x1b0, g_weaponTemplate)
	CREATE_WEAPONS(8, 0x220, ConstructWeapon0x220, g_weaponTemplate)
	CREATE_WEAPONS(8, 0x9f8, ConstructWeapon0x9f8, g_weaponTemplate0x9f8)
}
#undef CREATE_WEAPONS

// Destroys every weapon object, last first.
// STUB: LEGORACERS2 0x00490570
void WeaponsManager::DestroyAllWeapons()
{
	for (LegoS32 index = m_weaponCount - 1; index >= 0; index--) {
		GameObject* weapon = m_weapons[index];
		if (weapon != NULL) {
			DecompThiscall(&weapon->m_vtable->m_destroy, weapon, 1);
		}
	}
}
