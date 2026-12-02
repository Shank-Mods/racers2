#ifndef LR2_WEAPONBLOODHOUND_H
#define LR2_WEAPONBLOODHOUND_H

#include "game/weapons/weapondrafthelpers.h"

struct AISection;
struct AudioSourceRecord;

// One flame of the engine burst: a triangle (three ExplosionQuad corners)
// queued as a sorted draw of kind 3.
struct WeaponBurstTriangle {
	LegoU32 m_unk0x00;                // 0x00
	LegoU32 m_unk0x04;                // 0x04, 2
	LegoU16 m_unk0x08;                // 0x08
	undefined m_unk0x0a[2];           // 0x0a
	LegoS32 m_texture;                // 0x0c
	ExplosionQuadCorner m_corners[3]; // 0x10
};
DECOMP_SIZE_ASSERT(WeaponBurstTriangle, 0x58);

// The bloodhound (kind 3, PS2 WeaponBloodhound): a homing missile. Phase 1
// puts it on the car, phase 2 lifts it off for 1.2 seconds, phase 3 follows
// the AI route towards the chosen target, phase 4 homes in on the target and
// phase 5 explodes. Before it is fired the owner can step the target through
// the race places with the buttons 0x80 and 0x100.
class Vector3;
struct WeaponBloodhound : GameObject {
	void SteerBloodhound(const Vector3* p_aim, LegoU32 p_homing);
	enum {
		e_phaseMount = 1,
		e_phaseLift = 2,
		e_phaseFollowRoute = 3,
		e_phaseHome = 4,
		e_phaseExplode = 5
	};

	PhysicalLifecycleState m_physical;     // 0x58
	LegoS32 m_kind;                        // 0x180, 3
	LegoU32 m_state;                       // 0x184, base weapon state (4 once fired)
	LegoS32 m_phase;                       // 0x188
	LegoFloat m_timeLeft;                  // 0x18c, base weapon timer
	LegoRacer* m_owner;                    // 0x190
	LegoFloat m_burstRing[16];             // 0x194, 0.28 cos(k / 8 turn), twice; [k + 2] is the sine
	LegoFloat m_phaseTime;                 // 0x1d4
	LegoFloat m_liftSpeed;                 // 0x1d8, 4.5 slowing by 3.75 per second
	Vector3 m_up;                          // 0x1dc
	LegoS32 m_flare;                       // 0x1e8, flare index or -1
	LegoFloat m_volume;                    // 0x1ec, fly loop gain, 0..1
	LegoFloat m_burstLevel;                // 0x1f0, flicker brightness
	LegoU32 m_flicker;                     // 0x1f4, set by every update, cleared by every draw
	WeaponBurstTriangle m_burst[8];        // 0x1f8
	LegoS32 m_burstTextures[3];            // 0x4b8
	AISection* m_section;                  // 0x4c4
	LegoS32 m_record;                      // 0x4c8
	LegoRacer* m_target;                   // 0x4cc
	Vector3 m_aim;                         // 0x4d0
	LegoFloat m_speed;                     // 0x4dc, 10..90
	LegoU32 m_unk0x4e0;                    // 0x4e0
	AudioSourceRecord* m_sounds[3];        // 0x4e4, Launch, FlyLoop, Explode
};
DECOMP_SIZE_ASSERT(WeaponBloodhound, 0x4f0);
DECOMP_STATIC_ASSERT(offsetof(WeaponBloodhound, m_burst) == 0x1f8);
DECOMP_STATIC_ASSERT(offsetof(WeaponBloodhound, m_target) == 0x4cc);

#endif // LR2_WEAPONBLOODHOUND_H
