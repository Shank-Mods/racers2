#ifndef LR2_WEAPONNEMESIS_H
#define LR2_WEAPONNEMESIS_H

#include "game/weapons/weaponcommon.h"
#include "scene/effects/effectexplosions.h"

struct AudioSourceRecord;

// The Nemesis weapon (kind 1, PS2 WeaponNemesis): a tornado drawn as a grid
// of 7 x 16 quads (the funnel) and a grid of 7 x 6 quads (the whisps). Only
// the constructor uses the class so far; the routines in weaponnemesis.cpp
// still address the fields by offset (see the field list there).
struct WeaponNemesis : LegoWeapon {
	WeaponNemesis(GameObjectTemplate* p_template); // 486b90

	undefined m_unk0x194[0x1dc - 0x194];
	ExplosionQuad m_funnel[7][16];  // 0x1dc
	LegoS32 m_funnelTextures[16];   // 0x32dc
	ExplosionQuad m_whisps[7][6];   // 0x331c
	LegoS32 m_whispTextures[6];     // 0x457c
	LegoU32 m_ridesOnCar;           // 0x4594, bit 0
	AudioSourceRecord* m_sounds[4]; // 0x4598, Grow, Loop, Fade, Drop
};
DECOMP_SIZE_ASSERT(WeaponNemesis, 0x45a8);
DECOMP_STATIC_ASSERT(offsetof(WeaponNemesis, m_funnel) == 0x1dc);
DECOMP_STATIC_ASSERT(offsetof(WeaponNemesis, m_whisps) == 0x331c);
DECOMP_STATIC_ASSERT(offsetof(WeaponNemesis, m_sounds) == 0x4598);

#endif // LR2_WEAPONNEMESIS_H
