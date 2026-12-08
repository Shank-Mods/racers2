#ifndef LR2_WEAPONCOMMON_H
#define LR2_WEAPONCOMMON_H

#include "game/objects/gamemanager.h"
#include "game/weapons/weapontables.h"
#include "physics/dynamics/physicallifecycle.h"
#include "scene/objects/foyermodelrender.h"

// Helpers shared by the weapon class files. The weapon classes are described
// by offsets until enough of their code is recovered to name their fields.

__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_originalAddress);

struct LegoRacer;

// The fields every weapon class shares (PS2 LegoWeapon). A weapon is a foyer
// model object (its physical state is the second base, at +0x58).
//   m_state  0 idle, 2 held by a racer, 3 asked to fire, 4 and above fired
//            (classes use their own values from 4 on)
//   m_owner  the racer the weapon was given to (slot +0x58's argument)
// The constructor is a real one: the weapon classes' constructors call it
// directly (no null test) before building their own members.
struct LegoWeapon : FoyerModelRenderObject {
	LegoWeapon(GameObjectTemplate* p_template); // 4813c0

	LegoS32 m_kind;     // 0x180
	LegoS32 m_state;    // 0x184
	LegoS32 m_phase;    // 0x188, per-class sub-state once fired
	LegoFloat m_timer;  // 0x18c
	LegoRacer* m_owner; // 0x190

	// The physical state (the second base, at +0x58). Retail addresses it
	// directly; a base-class conversion would add a null test.
	PhysicalLifecycleState* GetBody() { return (PhysicalLifecycleState*) ((LegoU8*) this + 0x58); }

	// The base weapon routines (weaponclasses.cpp).
	void SleepWeaponCollision(); // 481450
	void WakeWeaponCollision();  // 481460
};
DECOMP_SIZE_ASSERT(LegoWeapon, 0x194);
DECOMP_STATIC_ASSERT(offsetof(LegoWeapon, m_kind) == 0x180);
DECOMP_STATIC_ASSERT(offsetof(LegoWeapon, m_state) == 0x184);
DECOMP_STATIC_ASSERT(offsetof(LegoWeapon, m_owner) == 0x190);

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

inline void SetWeaponTables(
	GameObject* p_object,
	const WeaponSensorObjectDispatch* p_dispatch,
	const PhysicalLifecycleDispatch* p_lifecycle
)
{
	p_object->m_vtable = (const GameObjectDispatchView*) p_dispatch;
	WeaponField<const PhysicalLifecycleDispatch*>(p_object, 0x58) = p_lifecycle;
}

void __fastcall InitializeWeapon(GameObject*, void*); // 481410

#endif // LR2_WEAPONCOMMON_H
