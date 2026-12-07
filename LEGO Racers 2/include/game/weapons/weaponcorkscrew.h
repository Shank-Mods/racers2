#ifndef LR2_WEAPONCORKSCREW_H
#define LR2_WEAPONCORKSCREW_H

#include "game/weapons/weapondrafthelpers.h"
#include "scene/objects/foyermodelrender.h"

struct AudioSourceRecord;

// The corkscrew's ground sensor (0x1a0 bytes, type 0xb00, tables 0x00533cf4
// and 0x00533ca4): a hidden model object whose collision shape is a beam
// along its local -y axis. Each step the corkscrew places it ahead of itself
// (PlaceDiskSensor) and its contact callback keeps the nearest static
// surface the beam touches.
struct DiskSensor : FoyerModelRenderObject {
	DiskSensor();
	void ResetDiskSensorHit();
	void Destruct();

	LegoS32 m_hitCount;                // 0x180, contacts since the last placement
	Vector3 m_hitNormal;               // 0x184, the nearest surface's normal, facing along m_direction
	LegoFloat m_hitDistance;           // 0x190, FLT_MAX when nothing was hit
	Vector3 m_direction;               // 0x194, the placement up vector
};
DECOMP_SIZE_ASSERT(DiskSensor, 0x1a0);

// The corkscrew (kind 4, PS2 WeaponCorkScrew): a drill that is launched
// along the racer's forward axis, then follows the ground the sensor finds
// for up to five seconds. Holding the fire button (bit 8 of the racer's
// controls) carries the racer along with it; it explodes on contact or when
// its time is up.
struct WeaponCorkscrew : GameObject {
	void Destruct();

	enum {
		e_phaseIdle = 0,
		e_phaseLaunch = 1,     // first update after firing
		e_phaseRiseUp = 2,     // held at the racer while the launch offset rises
		e_phaseDrilling = 3    // flying along the ground
	};

	PhysicalLifecycleState m_physical; // 0x58
	LegoS32 m_kind;                    // 0x180, 4
	LegoU32 m_state;                   // 0x184, base weapon state (4 once fired)
	LegoU32 m_unk0x188;                // 0x188
	LegoFloat m_timeLeft;              // 0x18c, base weapon timer
	LegoRacer* m_owner;                // 0x190
	undefined m_unk0x194[0x19c - 0x194];
	LegoFloat m_flightTime;            // 0x19c, seconds since firing
	LegoS32 m_phase;                   // 0x1a0
	LegoU32 m_exploded;                // 0x1a4, set by a contact or when the sensor finds nothing
	LegoU32 m_buttonReleased;          // 0x1a8, the fire button was let go after firing
	Vector3 m_up;                      // 0x1ac
	Vector3 m_surfaceUp;               // 0x1b8, the up vector m_up turns towards
	Vector3 m_thrust;                  // 0x1c4, the racer's forward axis times 1500
	Vector3 m_launchOffset;            // 0x1d0, from the racer in its own axes
	Vector3 m_skidNormal;              // 0x1dc
	LegoFloat m_speed;                 // 0x1e8, 50 slowing to 40 over four seconds
	LegoU32 m_unk0x1ec;                // 0x1ec
	LegoU32 m_unk0x1f0;                // 0x1f0, cleared when fired
	GameObject* m_drill;               // 0x1f4
	GameObject* m_spinner;             // 0x1f8
	LegoU32 m_trailColor;              // 0x1fc, colour bytes ff ff 80 80
	LegoU32 m_flashColor;              // 0x200, colour bytes ff ff 10 80
	LegoS32 m_skidMark;                // 0x204, furrow handle or -1
	DiskSensor* m_sensor;              // 0x208
	Vector3 m_targetVelocity;          // 0x20c
	LegoS32 m_trailTextures[4];        // 0x218
	LegoS32 m_trailFrame;              // 0x228, 0..7; the texture is m_trailTextures[frame / 2]
	ExplosionQuad m_trail[8];          // 0x22c
	AudioSourceRecord* m_sounds[4];    // 0x5ac, Launch, FlyLoop, Explode, Drill
};
DECOMP_SIZE_ASSERT(WeaponCorkscrew, 0x5bc);

#endif // LR2_WEAPONCORKSCREW_H
