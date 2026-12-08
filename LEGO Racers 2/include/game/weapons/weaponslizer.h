#ifndef LR2_WEAPONSLIZER_H
#define LR2_WEAPONSLIZER_H

#include "game/weapons/weaponcommon.h"
#include "math/vector3.h"
#include "scene/effects/effectexplosions.h"

struct AudioSourceRecord;
struct EffectParticle;

// One point of the trail, written every update at the disk's position.
struct SlizerTrailPoint {
	Vector3 m_center;  // 0x00
	Vector3 m_left;    // 0x0c, centre - side * width
	Vector3 m_right;   // 0x18, centre + side * width
	Vector3 m_side;    // 0x24, 1.8 across the direction of travel
	LegoFloat m_width; // 0x30, grows by 0.35 per second
	LegoFloat m_alpha; // 0x34, fades by 1 per second
};
DECOMP_SIZE_ASSERT(SlizerTrailPoint, 0x38);

// The slizer weapon's layout (0x2cb8 bytes). Its constructor is in
// weaponclasses.cpp.
struct WeaponSlizer : LegoWeapon {
	WeaponSlizer(GameObjectTemplate* p_template); // 48b850

	// LegoWeapon: m_kind 5, m_state 5 charging and 4 flying.
	LegoFloat m_flightTime;            // 0x194, also the charge time
	LegoFloat m_spinAngle;             // 0x198
	LegoFloat m_spinPhase;             // 0x19c, 0..0.6 seconds
	LegoU32 m_launched;                // 0x1a0
	Vector3 m_launchDirection;         // 0x1a4
	Vector3 m_up;                      // 0x1b0, eased towards m_targetUp
	LegoFloat m_speed;                 // 0x1bc, 80 falling to 70
	Vector3 m_targetVelocity;          // 0x1c0
	Vector3 m_targetUp;                // 0x1cc, the ground normal under the sensor
	LegoS32 m_bounces;                 // 0x1d8
	GameObject* m_sensor;              // 0x1dc
	EffectParticle* m_particles[0x30]; // 0x1e0, sparks from the particle pool
	LegoS32 m_particleCounter;         // 0x2a0
	SlizerTrailPoint m_trail[0x40];    // 0x2a4
	ExplosionQuad m_trailQuads[0x40];  // 0x10a4
	LegoS32 m_trailHead;               // 0x2ca4
	AudioSourceRecord* m_fireSound;    // 0x2ca8, SL_FIRE
	AudioSourceRecord* m_flySound;     // 0x2cac, SL_FLY
	AudioSourceRecord* m_bounceSound;  // 0x2cb0, SL_BOUNCE
	AudioSourceRecord* m_explodeSound; // 0x2cb4, SL_EXPLODE
};
DECOMP_SIZE_ASSERT(WeaponSlizer, 0x2cb8);
DECOMP_STATIC_ASSERT(offsetof(WeaponSlizer, m_state) == 0x184);
DECOMP_STATIC_ASSERT(offsetof(WeaponSlizer, m_launchDirection) == 0x1a4);
DECOMP_STATIC_ASSERT(offsetof(WeaponSlizer, m_sensor) == 0x1dc);
DECOMP_STATIC_ASSERT(offsetof(WeaponSlizer, m_trail) == 0x2a4);
DECOMP_STATIC_ASSERT(offsetof(WeaponSlizer, m_trailQuads) == 0x10a4);
DECOMP_STATIC_ASSERT(offsetof(WeaponSlizer, m_explodeSound) == 0x2cb4);

#endif // LR2_WEAPONSLIZER_H
