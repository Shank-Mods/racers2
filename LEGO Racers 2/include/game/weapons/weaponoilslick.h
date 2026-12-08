#ifndef LR2_WEAPONOILSLICK_H
#define LR2_WEAPONOILSLICK_H

#include "game/weapons/weaponcommon.h"
#include "math/vector3.h"
#include "scene/effects/effectexplosions.h"

// The oil slick (kind 8, PS2 WeaponOilslick). Fired, it lies on the ground
// under its racer for twenty seconds, fading over the last ten; any other
// driving racer within 3.5 units has its slip timer (+0x110) set to 1.
// The constructor and setup are in weaponclasses.cpp.
struct WeaponOilslick : LegoWeapon {
	WeaponOilslick(GameObjectTemplate* p_template); // 488970
	LegoU32 PlaceOilslick();
	LegoS32 m_texture;   // 0x194
	TexturedQuad m_quad; // 0x198, 3.5 units either side of the centre
	Vector3 m_center;    // 0x208, on the ground, lifted 0.1 along the normal
	Vector3 m_normal;    // 0x214
};
DECOMP_SIZE_ASSERT(WeaponOilslick, 0x220);
DECOMP_STATIC_ASSERT(offsetof(WeaponOilslick, m_quad) == 0x198);
DECOMP_STATIC_ASSERT(offsetof(WeaponOilslick, m_center) == 0x208);

#endif // LR2_WEAPONOILSLICK_H
