#include "game/objects/gamemanager.h"
#include "game/weapons/weapontables.h"
#include "scene/objects/foyermodelrender.h"

#include <math.h>

__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_originalAddress);

// The weapon classes. Every weapon is a foyer model object (a GameObject with
// a physical state at +0x58) of type 0xb00 with a weapon kind at +0x180; the
// nine classes add their own storage and tables. Only the constructors are
// recovered, so the classes are described by offsets here until their other
// code shows what the fields are. Their tables come from weapontables.cpp.
//
// Several classes hold arrays of quads (0x70 bytes: a word 2, a zero word at
// +0x08 and four 0x18-byte corners whose constructor is empty), the same
// record the explosion quad set uses.

template <class T>
inline T& WeaponField(GameObject* p_weapon, LegoU32 p_offset)
{
	return *(T*) ((LegoU8*) p_weapon + p_offset);
}

inline void SetWeaponTables(
	GameObject* p_weapon,
	const WeaponObjectDispatch* p_object,
	const PhysicalLifecycleDispatch* p_lifecycle
)
{
	p_weapon->m_vtable = (const GameObjectDispatchView*) p_object;
	WeaponField<const PhysicalLifecycleDispatch*>(p_weapon, 0x58) = p_lifecycle;
}

inline void ConstructWeaponQuads(GameObject* p_weapon, LegoU32 p_offset, LegoS32 p_count)
{
	for (LegoS32 index = 0; index < p_count; index++) {
		WeaponField<LegoU32>(p_weapon, p_offset + index * 0x70) = 2;
		WeaponField<LegoU16>(p_weapon, p_offset + index * 0x70 + 8) = 0;
	}
}

// The base weapon constructor. Retail builds the type word with the
// unrecovered helper at 0x00401410.
// STUB: LEGORACERS2 0x004813c0
GameObject* __fastcall ConstructWeapon(GameObject* p_weapon, void*, GameObjectTemplate* p_template)
{
	ConstructFoyerModelRenderObject(p_weapon, NULL, 0xb00, p_template);
	WeaponField<LegoU32>(p_weapon, 0x184) = 0;
	SetWeaponTables(p_weapon, &g_weaponBaseObjectDispatch, &g_weaponBaseLifecycleDispatch);
	return p_weapon;
}

// Kind 3. Eight 0x58-byte records at +0x1f8 (a zero word, a zero word at
// +0x08 and three 0x18-byte corners). Also fills four statics with the cosine
// and sine of 4 and 8 degrees.
// GLOBAL: LEGORACERS2 0x005737b8
LegoFloat g_weapon0x4f0Cosine4;
// GLOBAL: LEGORACERS2 0x005737bc
LegoFloat g_weapon0x4f0Sine4;
// GLOBAL: LEGORACERS2 0x005737c0
LegoFloat g_weapon0x4f0Cosine8;
// GLOBAL: LEGORACERS2 0x005737c4
LegoFloat g_weapon0x4f0Sine8;

// STUB: LEGORACERS2 0x00481910
GameObject* __fastcall ConstructWeapon0x4f0(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	for (LegoS32 index = 0; index < 8; index++) {
		WeaponField<LegoU32>(weapon, 0x1f8 + index * 0x58) = 0;
		WeaponField<LegoU16>(weapon, 0x1f8 + index * 0x58 + 8) = 0;
	}
	SetWeaponTables(weapon, &g_weaponX4f0ObjectDispatch, &g_weaponX4f0LifecycleDispatch);
	WeaponField<LegoU32>(weapon, 0x180) = 3;
	LegoFloat degree = 3.14159274f * (1.0f / 180.0f);
	g_weapon0x4f0Cosine4 = (LegoFloat) cos(degree * 4.0f);
	g_weapon0x4f0Sine4 = (LegoFloat) sqrt(1.0f - g_weapon0x4f0Cosine4 * g_weapon0x4f0Cosine4);
	g_weapon0x4f0Cosine8 = (LegoFloat) cos(degree * 8.0f);
	g_weapon0x4f0Sine8 = (LegoFloat) sqrt(1.0f - g_weapon0x4f0Cosine8 * g_weapon0x4f0Cosine8);
	return weapon;
}

// Kind 4: the corkscrew. Eight quads at +0x22c.
// STUB: LEGORACERS2 0x00483a50
GameObject* __fastcall ConstructWeaponCorkscrew(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	ConstructWeaponQuads(weapon, 0x22c, 8);
	SetWeaponTables(weapon, &g_weaponCorkscrewObjectDispatch, &g_weaponCorkscrewLifecycleDispatch);
	WeaponField<LegoU32>(weapon, 0x180) = 4;
	WeaponField<LegoS32>(weapon, 0x218) = -1;
	return weapon;
}

// Kind 9. Sixteen 0x84-byte records at +0x198, each built by the small
// constructor at 0x00485d00 with a zero argument (the argument, then a zero
// word at +0x08) followed by three 0x18-byte corners.
// GLOBAL: LEGORACERS2 0x005740a0
LegoU32 g_weapon0x9f8Unk0x5740a0;

// STUB: LEGORACERS2 0x00485c90
GameObject* __fastcall ConstructWeapon0x9f8(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	for (LegoS32 index = 0; index < 0x10; index++) {
		WeaponField<LegoU32>(weapon, 0x198 + index * 0x84) = 0;
		WeaponField<LegoU16>(weapon, 0x198 + index * 0x84 + 8) = 0;
	}
	SetWeaponTables(weapon, &g_weaponX9f8ObjectDispatch, &g_weaponX9f8LifecycleDispatch);
	WeaponField<LegoU32>(weapon, 0x180) = 9;
	g_weapon0x9f8Unk0x5740a0 = 0;
	return weapon;
}

// Kind 1. 0x70 quads at +0x1dc and 0x2a quads at +0x331c.
// STUB: LEGORACERS2 0x00486b90
GameObject* __fastcall ConstructWeapon0x45a8(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	ConstructWeaponQuads(weapon, 0x1dc, 0x70);
	ConstructWeaponQuads(weapon, 0x331c, 0x2a);
	SetWeaponTables(weapon, &g_weaponX45a8ObjectDispatch, &g_weaponX45a8LifecycleDispatch);
	WeaponField<LegoU32>(weapon, 0x180) = 1;
	return weapon;
}

// Kind 8. Four 0x18-byte records at +0x1b8 with an empty constructor.
// STUB: LEGORACERS2 0x00488970
GameObject* __fastcall ConstructWeapon0x220(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	WeaponField<LegoU32>(weapon, 0x198) = 2;
	WeaponField<LegoU16>(weapon, 0x1a0) = 0;
	SetWeaponTables(weapon, &g_weaponX220ObjectDispatch, &g_weaponX220LifecycleDispatch);
	WeaponField<LegoU32>(weapon, 0x180) = 8;
	return weapon;
}

// The shockwave has two embedded parts with their own tables (retail
// 0x00533b84 at +0x194 and 0x00533b70 at +0x5b4). None of their functions is
// recovered, so every slot stops the game and reports the table.
static void __fastcall UnfinishedShockwavePart0x194Slot(void*, void*)
{
	ReportUnfinishedFunction(0x00533b84);
}
static void __fastcall UnfinishedShockwavePart0x5b4Slot(void*, void*)
{
	ReportUnfinishedFunction(0x00533b70);
}
typedef void(__fastcall* ShockwavePartSlot)(void*, void*);
static const ShockwavePartSlot g_shockwavePart0x194Dispatch[5] = {
	&UnfinishedShockwavePart0x194Slot,
	&UnfinishedShockwavePart0x194Slot,
	&UnfinishedShockwavePart0x194Slot,
	&UnfinishedShockwavePart0x194Slot,
	&UnfinishedShockwavePart0x194Slot
};
static const ShockwavePartSlot g_shockwavePart0x5b4Dispatch[6] = {
	&UnfinishedShockwavePart0x5b4Slot,
	&UnfinishedShockwavePart0x5b4Slot,
	&UnfinishedShockwavePart0x5b4Slot,
	&UnfinishedShockwavePart0x5b4Slot,
	&UnfinishedShockwavePart0x5b4Slot,
	&UnfinishedShockwavePart0x5b4Slot
};

// Kind 2. PS2 WeaponShockwave.
// STUB: LEGORACERS2 0x00489ae0
GameObject* __fastcall ConstructWeaponShockwave(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	WeaponField<LegoS32>(weapon, 0x584) = -1;
	WeaponField<LegoU32>(weapon, 0x580) = 0;
	WeaponField<const ShockwavePartSlot*>(weapon, 0x194) = g_shockwavePart0x194Dispatch;
	WeaponField<LegoU32>(weapon, 0x5b8) = 0;
	WeaponField<LegoU32>(weapon, 0x5c4) = 0;
	WeaponField<const ShockwavePartSlot*>(weapon, 0x5b4) = g_shockwavePart0x5b4Dispatch;
	SetWeaponTables(weapon, &g_weaponShockwaveObjectDispatch, &g_weaponShockwaveLifecycleDispatch);
	WeaponField<LegoU32>(weapon, 0x180) = 2;
	return weapon;
}

// Kind 5. PS2 WeaponSlizer. 0x40 quads at +0x10a4.
// STUB: LEGORACERS2 0x0048b850
GameObject* __fastcall ConstructWeaponSlizer(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	ConstructWeaponQuads(weapon, 0x10a4, 0x40);
	SetWeaponTables(weapon, &g_weaponSlizerObjectDispatch, &g_weaponSlizerLifecycleDispatch);
	WeaponField<LegoU32>(weapon, 0x180) = 5;
	return weapon;
}

// Kind 7.
// STUB: LEGORACERS2 0x0048db50
GameObject* __fastcall ConstructWeapon0x1b0(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	SetWeaponTables(weapon, &g_weaponX1b0ObjectDispatch, &g_weaponX1b0LifecycleDispatch);
	WeaponField<LegoU32>(weapon, 0x180) = 7;
	return weapon;
}

// The constructor sets no kind. The PS2 symbols name slot +0x10 of its table
// WeaponThunderBall::Initialise.
// STUB: LEGORACERS2 0x0048e4f0
GameObject* __fastcall ConstructWeapon0x258(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	SetWeaponTables(weapon, &g_weaponThunderBallObjectDispatch, &g_weaponThunderBallLifecycleDispatch);
	return weapon;
}
