#ifndef LR2_WEAPONICESPIKES_H
#define LR2_WEAPONICESPIKES_H

#include "game/weapons/weaponcommon.h"
#include "math/vector3.h"
#include "scene/effects/effectexplosions.h"

// One shard: a three-corner quad record (drawn as sorted kind 3), its pivot,
// velocity and spin about the x axis.
// The shards' packet header. Unlike the quads' it has a constructor of its
// own that is not expanded in line (weaponclasses.cpp).
struct IceSpikeShardHeader : ExplosionPacketHeader {
	IceSpikeShardHeader(LegoU32 p_kind); // 485d00
};

// The header's +0x04 is 2 from the setup.
struct IceSpikeShard : IceSpikeShardHeader {
	IceSpikeShard() : IceSpikeShardHeader(0) {}

	ExplosionQuadCorner m_corners[3]; // 0x10
	Vector3 m_position;               // 0x58
	Vector3 m_unk0x64;                // 0x64
	Vector3 m_velocity;               // 0x70
	LegoFloat m_spinSine;             // 0x7c
	LegoFloat m_spinCosine;           // 0x80
};
DECOMP_SIZE_ASSERT(IceSpikeShard, 0x84);

struct WeaponIcespikes : LegoWeapon {
	WeaponIcespikes(GameObjectTemplate* p_template); // 485c90
	LegoU32 PlaceIceSpikes();
	LegoS32 m_texture;          // 0x194
	IceSpikeShard m_shards[16]; // 0x198
	LegoFloat m_height;         // 0x9d8, how far the spike stands out of the ground
	Vector3 m_base;             // 0x9dc, the spike's ground point
	Vector3 m_top;              // 0x9e8, the base raised by m_height: the model's position
	LegoU32 m_shardColor;       // 0x9f4
};
DECOMP_SIZE_ASSERT(WeaponIcespikes, 0x9f8);
DECOMP_STATIC_ASSERT(offsetof(WeaponIcespikes, m_height) == 0x9d8);
DECOMP_STATIC_ASSERT(offsetof(WeaponIcespikes, m_shardColor) == 0x9f4);

#endif // LR2_WEAPONICESPIKES_H
