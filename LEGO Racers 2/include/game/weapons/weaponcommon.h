#ifndef LR2_WEAPONCOMMON_H
#define LR2_WEAPONCOMMON_H

#include "game/objects/gamemanager.h"
#include "game/weapons/weapontables.h"
#include "physics/dynamics/physicallifecycle.h"

// Helpers shared by the weapon class files. The weapon classes are described
// by offsets until enough of their code is recovered to name their fields.

__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_originalAddress);

struct LegoRacer;

// The fields every weapon class shares (PS2 LegoWeapon). A weapon is a foyer
// model object: a GameObject with its physical state at +0x58.
//   m_state  0 idle, 2 held by a racer, 3 asked to fire, 4 and above fired
//            (classes use their own values from 4 on)
//   m_owner  the racer the weapon was given to (slot +0x58's argument)
struct LegoWeapon : GameObject {
	PhysicalLifecycleState m_body; // 0x058
	LegoS32 m_kind;                // 0x180
	LegoS32 m_state;               // 0x184
	LegoS32 m_phase;               // 0x188, per-class sub-state once fired
	LegoFloat m_timer;             // 0x18c
	LegoRacer* m_owner;            // 0x190

	// The base weapon routines (weaponclasses.cpp).
	LegoWeapon* ConstructWeapon(GameObjectTemplate* p_template); // 4813c0
	void SleepWeaponCollision();                                 // 481450
	void WakeWeaponCollision();                                  // 481460
};
DECOMP_SIZE_ASSERT(LegoWeapon, 0x194);
DECOMP_STATIC_ASSERT(offsetof(LegoWeapon, m_body) == 0x58);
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

inline void ConstructWeaponQuads(GameObject* p_weapon, LegoU32 p_offset, LegoS32 p_count)
{
	for (LegoS32 index = 0; index < p_count; index++) {
		WeaponField<LegoU32>(p_weapon, p_offset + index * 0x70) = 2;
		WeaponField<LegoU16>(p_weapon, p_offset + index * 0x70 + 8) = 0;
	}
}

void __fastcall InitializeWeapon(GameObject*, void*); // 481410

#endif // LR2_WEAPONCOMMON_H
