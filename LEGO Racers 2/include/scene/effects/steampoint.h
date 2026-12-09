#ifndef LR2_STEAMPOINT_H
#define LR2_STEAMPOINT_H

#include "game/objects/gamemanager.h"
#include "game/objects/gameobjectcontrol.h"
#include "math/quaternion.h"
#include "math/vector3.h"

#include <stddef.h>

struct PhysicalLifecycleState;

// The record of a steam point ("cSteamPoint"; PS2 SteamPoint). Track records
// use it directly; the thruster mobile builds one for each of its jets.
struct SteamPointTemplate {
	SteamPointTemplate() : m_base(GameObjectControl().m_value) {}
	GameObjectTemplate m_base; // 0x00
	Vector3 m_position;        // 0x34
	Quaternion m_orientation;  // 0x40, gives the direction of m_speed
	LegoU8 m_color[4];         // 0x50, R, G, B, A
	LegoFloat m_lifetime;      // 0x54, of one puff, in seconds of puff age
	LegoFloat m_growth;        // 0x58, size change per unit of age
	LegoFloat m_size;          // 0x5c, size at age 0
	LegoFloat m_radius;        // 0x60, puffs start within this distance of the point
	LegoFloat m_height;        // 0x64, rise over one lifetime
	LegoFloat m_density;       // 0x68, sixteen puffs per unit
	LegoFloat m_speed;         // 0x6c, 0 keeps the puffs from drifting
	LegoFloat m_spin;          // 0x70, sprite turns per unit of age (scaled by 256 / 2 pi)
	LegoFloat m_alpha;         // 0x74
	CharBuffer24 m_parentName; // 0x78, optional object to follow
	Vector3 m_offset;          // 0x90, from the followed object, in its own axes
	LegoU32 m_dormant;         // 0x9c, nonzero sets object flags 4 and 8 (not updated)
};
DECOMP_SIZE_ASSERT(SteamPointTemplate, 0xa0);
DECOMP_STATIC_ASSERT(offsetof(SteamPointTemplate, m_color) == 0x50);
DECOMP_STATIC_ASSERT(offsetof(SteamPointTemplate, m_parentName) == 0x78);

struct SteamPoint : GameObject {
	SteamPoint(SteamPointTemplate* p_template);

	void Attach(PhysicalLifecycleState* p_lifecycle, const Vector3* p_offset);
	void FollowParent();

	SteamPointTemplate m_data;           // 0x058
	void** m_particles;                  // 0x0f8, particle pool records, m_particleCount of them
	LegoS32 m_particleCount;             // 0x0fc
	LegoS32 m_texture;                   // 0x100, smoke1.tga
	LegoU32 m_color;                     // 0x104, the record colour as B, G, R with alpha 0xff
	LegoU32 m_fullColor;                 // 0x108, m_color scaled by the record alpha
	Vector3 m_velocity;                  // 0x10c, given to new puffs
	Vector3 m_baseVelocity;              // 0x118, before the followed object's orientation
	Vector3 m_center;                    // 0x124, culling sphere
	LegoFloat m_cullRadius;              // 0x130
	LegoFloat m_riseStep;                // 0x134, rise per simulation frame
	LegoS32 m_fadeInEnd;                 // 0x138, ages in 8.8 fixed point
	LegoS32 m_holdEnd;                   // 0x13c
	LegoS32 m_fadeOutEnd;                // 0x140
	LegoS32 m_fadeInScale;               // 0x144, 16.16 alpha per fixed-point age
	LegoS32 m_fadeOutScale;              // 0x148
	PhysicalLifecycleState* m_followed;  // 0x14c, lifecycle of the followed object
};
DECOMP_SIZE_ASSERT(SteamPoint, 0x150);
DECOMP_STATIC_ASSERT(offsetof(SteamPoint, m_particles) == 0xf8);
DECOMP_STATIC_ASSERT(offsetof(SteamPoint, m_followed) == 0x14c);

#endif // LR2_STEAMPOINT_H
