#ifndef LR2_WEAPONHELPERS_H
#define LR2_WEAPONHELPERS_H

#include "game/state/gamerandom.h"
#include "game/weapons/weaponcommon.h"
#include "math/vector3.h"
#include "physics/dynamics/physicallifecycle.h"
#include "render/core/renderer.h"
#include "scene/effects/effectexplosions.h"
#include "math/floatround.h"

#include <math.h>


// The weapon slots past the twenty GameObject slots (WeaponObjectDispatch).
struct LegoWeaponDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getObjectSize)(GameObject*, void*);    // 0x50
	LegoFloat(__fastcall* m_getFlashTime)(GameObject*, void*);   // 0x54, read by the race HUD
	void(__fastcall* m_giveToRacer)(GameObject*, void*, void*);  // 0x58
	void(__fastcall* m_fire)(GameObject*, void*);                // 0x5c
	void(__fastcall* m_stop)(GameObject*, void*);                // 0x60
	LegoU32(__fastcall* m_value0x64)(GameObject*, void*, LegoU32); // 0x64
};
DECOMP_SIZE_ASSERT(LegoWeaponDispatch, 0x68);

inline const LegoWeaponDispatch* GetWeaponDispatch(GameObject* p_weapon)
{
	return (const LegoWeaponDispatch*) p_weapon->m_vtable;
}

// Calls the weapon's own slot +0x60 (stop), as retail does through the table.
inline void StopWeaponThroughTable(GameObject* p_weapon)
{
	DecompThiscallVoid(&GetWeaponDispatch(p_weapon)->m_stop, p_weapon);
}

// The base weapon routines (weaponclasses.cpp).
LegoU32 __fastcall UpdateWeapon(GameObject*, void*, LegoFloat);   // 481470
void __fastcall FireWeapon(GameObject*, void*, void*);            // 4814b0
void __fastcall StopWeapon(GameObject*, void*);                   // 481500
void __fastcall CarDisplayModelRemove(GameObject*, void*);        // 4bcef0
LegoFloat __fastcall GetFoyerSceneRandomUnit(GameFloatRandom*, void*); // 43bcb0

// The renderer's first sorted draw list (DisplayRenderer +0x7c). Kind 3
// draws a quad record; kind 2 a particle record.
inline void QueueWeaponDraw(LegoU32 p_kind, void* p_record, LegoS32 p_sortKey)
{
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, void*, LegoS32);
	DecompThiscallVoid((const Insert*) queue->m_vtable, queue, p_kind, 0, p_record, p_sortKey);
}

// A uniform value in [0, 1) from the game's first float stream, or 0 while
// the generator is off (GameRandomState +0x48 clear).
inline LegoFloat NextWeaponRandomUnit()
{
	GameRandomState* random = GetGameRandomState();
	if (random->m_unk0x48 == 0) {
		return 0.0f;
	}
	return GetFoyerSceneRandomUnit(&random->m_floatStreams[0], NULL);
}

// A value in [-p_range, p_range), or 0 while the generator is off.
inline LegoFloat NextWeaponRandomSpread(LegoFloat p_range)
{
	GameRandomState* random = GetGameRandomState();
	if (random->m_unk0x48 == 0) {
		return 0.0f;
	}
	return GetFoyerSceneRandomUnit(&random->m_floatStreams[0], NULL) * p_range * 2.0f - p_range;
}

// Retail converts with fistp (round to nearest); the colour byte is the low
// byte of the result.
inline LegoU8 WeaponColorByte(LegoFloat p_value)
{
	return (LegoU8) RoundFloatToInt(p_value);
}

// The same byte in all four colour channels.
inline LegoU32 WeaponGreyColor(LegoU8 p_byte)
{
	return (LegoU32) p_byte * 0x01010101;
}

// Quad corners keep their position in the first twelve bytes.
inline Vector3* WeaponCornerPosition(ExplosionQuadCorner* p_corner)
{
	return (Vector3*) p_corner->m_unk0x00;
}

inline Vector3* WeaponCornerPosition(TexturedQuadCorner* p_corner)
{
	return (Vector3*) p_corner->m_unk0x00;
}

// Hides the object (flag 8). Retail's second test can never pass; it is kept
// because the original sets 0x2000000 in that case.
inline void HideWeaponObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 8) {
		p_object->m_flags |= 8;
		if ((p_object->m_flags & 8) == 0) {
			p_object->m_flags |= 0x2000000;
		}
	}
}

// Shows the object: clears flag 8 and marks it 0x2000000.
inline void ShowWeaponObject(GameObject* p_object)
{
	if (p_object->m_flags & 8) {
		p_object->m_flags &= ~8;
		if ((p_object->m_flags & 8) == 0) {
			p_object->m_flags |= 0x2000000;
		}
	}
}

#endif // LR2_WEAPONHELPERS_H
