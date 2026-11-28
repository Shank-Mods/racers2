#ifndef LR2_WEAPONCOMMON_H
#define LR2_WEAPONCOMMON_H

#include "game/objects/gamemanager.h"
#include "game/weapons/weapontables.h"
#include "physics/dynamics/physicallifecycle.h"

// Helpers shared by the weapon class files. The weapon classes are described
// by offsets until enough of their code is recovered to name their fields.

__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_originalAddress);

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

void __fastcall SleepWeaponCollision(GameObject*, void*); // 481450
void __fastcall InitializeWeapon(GameObject*, void*);     // 481410

#endif // LR2_WEAPONCOMMON_H
