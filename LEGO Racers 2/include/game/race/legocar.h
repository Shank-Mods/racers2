#ifndef LR2_LEGOCAR_H
#define LR2_LEGOCAR_H

#include "game/race/carbase.h"
#include "math/quaternion.h"
#include "math/vector3.h"

struct AudioSourceRecord;
struct CarBrickManager;
struct CarShellManager;
struct CarWheel;
struct CharacterPartPreset;
struct GameControllerItemBlock;
struct GameObjectModelBinding;

// A racer's car (PS2 cLegoCar, class "cLegoCar", 0x2d0 bytes). It derives
// from cCar (CarBase, 0x1b8 bytes, game/race/carbase.h). LegoCar::
// CreateALegoCar (0x00443360) builds the template; the factory (0x00440830)
// allocates the car and the constructor (0x004408a0) fills it.
// InitialiseObject (0x004409a0, slot +0x10) creates the four "Car x Wheel x"
// wheels (CarWheel), the CarBrickManager with its CarShellManager and the
// nine engine and effect sounds.
//
// Object table 0x00531604, physical-state table 0x005315b4 (on m_physical).
//
// The racer (m_racer, PS2 cLegoRacer) is owned by the racer core package;
// this file mostly reads its fields by offset.
struct LegoCar : CarBase {
	LegoCar(GameObjectTemplate* p_template); // 0x004408a0
	~LegoCar();                              // 0x00440980

	LegoU32 m_unk0x1b8; // 0x1b8, not written by the LegoCar constructor

	// LegoCar part.
	GameObject* m_racer;                // 0x1bc, template +0x104 (cLegoRacer)
	CarWheel* m_wheels[4];              // 0x1c0, front left, front right, rear left, rear right
	CharacterPartPreset* m_layout;      // 0x1d0, the chassis's wheel layout (session player +0x320)
	LegoFloat* m_racerGrip;             // 0x1d4, points at racer +0xe4
	LegoU32 m_wheelsOnGround;           // 0x1d8
	LegoS32 m_groundState;              // 0x1dc, -1 until the first contact pass
	LegoU32 m_groundStateFrames;        // 0x1e0
	Quaternion m_groundOrientation;     // 0x1e4
	LegoFloat m_boost;                  // 0x1f4
	Vector3 m_uprightAxis;              // 0x1f8
	LegoU32 m_unk0x204;                 // 0x204
	Vector3 m_wheelBase;                // 0x208, layout's third vector
	LegoU32 m_driveFlags;               // 0x214; 1, 2 per frame, 4 = boosting, 8 = last frame's 1
	LegoFloat m_speedScale;             // 0x218, racer +0x7c doubled
	LegoFloat m_unk0x21c;               // 0x21c, racer +0x74
	LegoFloat m_unk0x220;               // 0x220, racer +0x78
	LegoFloat m_startTime;              // 0x224, counts to 4 s after the start lights
	LegoS32 m_engineKind;               // 0x228, picks the engine sounds (0..6)
	LegoFloat m_bumpTime;               // 0x22c
	LegoFloat m_bumpStrength;           // 0x230
	Vector3 m_bumpDirection;            // 0x234
	LegoFloat m_cameraDistance;         // 0x240
	LegoFloat m_cameraDistanceTarget;   // 0x244
	LegoU32 m_hasWheelShadows;          // 0x248
	void* m_wheelShadows[4];            // 0x24c, 0x14-byte shadow records
	LegoFloat m_maxWheelSpin;           // 0x25c
	LegoFloat m_maxRearSlip;            // 0x260
	LegoFloat m_skidGain;               // 0x264
	LegoFloat m_whooshGain;             // 0x268
	AudioSourceRecord* m_idleSound;     // 0x26c "Idle"
	AudioSourceRecord* m_revSound;      // 0x270 "Rev"
	AudioSourceRecord* m_skidSound;     // 0x274 "Skid"
	AudioSourceRecord* m_whooshSound;   // 0x278 "Whoosh"
	AudioSourceRecord* m_boomSound;     // 0x27c "Boom"
	AudioSourceRecord* m_pitHumSound;   // 0x280 "PitHum"
	AudioSourceRecord* m_addBrickSound; // 0x284 "PitAddBrick"
	AudioSourceRecord* m_lostBrickSound; // 0x288 "BrickLost"
	AudioSourceRecord* m_brokenSound;   // 0x28c "ChassisBroken"
	LegoU32 m_lastImpactSequence;       // 0x290
	GameControllerItemBlock* m_configuration; // 0x294, template +0x108 (the car's bricks)
	CarBrickManager* m_brickManager;    // 0x298
	CarShellManager* m_shellManager;    // 0x29c
	LegoU32 m_unk0x2a0;                 // 0x2a0
	LegoFloat m_pitRepairRate;          // 0x2a4, the last pit surface's repair amount
	LegoFloat m_pitContactTime;         // 0x2a8
	LegoFloat m_pitHumTime;             // 0x2ac
	LegoFloat m_maxHealth;              // 0x2b0, 15
	LegoFloat m_unk0x2b4;               // 0x2b4, 12
	LegoFloat m_chassisHealth;          // 0x2b8, 3; below it only the chassis is left
	LegoFloat m_health;                 // 0x2bc
	LegoFloat m_healthPerBrick;         // 0x2c0, 12 / brick count
	LegoFloat m_impactSpeed;            // 0x2c4
	LegoFloat m_impactGain;             // 0x2c8
	LegoS32 m_impactSound;              // 0x2cc

	// Members used by the racer packages (thiscall).
	void ApplyForwardImpulse(LegoFloat p_strength);                  // 0x00443790
	void GetRearWheelsCentre(Vector3* p_result);                     // 0x00443830
	void GetRearWheelsLocalCentre(Vector3* p_result);                // 0x004438b0
	void AddRearAxleOffset(Vector3* p_result, const Quaternion* p_orientation); // 0x00443930
	void UpdateGroundContact();                                      // 0x00443cd0
	void UpdateMaxWheelSpin();                                       // 0x00444280
	void UpdateMaxRearSlip();                                        // 0x00444310
	void DisableCollisions();                                        // 0x00444370
	void EnableCollisions();                                         // 0x00444440
	void DamageChassis(LegoFloat p_amount);                          // 0x00444530
	void AddHealth(LegoFloat p_amount);                              // 0x00444580
	void RestoreAllBricks();                                         // 0x004445a0
	void StartPitHum(LegoFloat p_amount);                            // 0x004445e0
	void Repair(LegoFloat p_amount);                                 // 0x00444650
	void Damage(LegoFloat p_amount);                                 // 0x004447f0
	void RepairChassisDamage();                                      // 0x00444960
	LegoFloat GetGripScale();                                        // 0x00444d70
	void UpdateEngineSounds();                                       // 0x00444db0
	void StopSounds();                                               // 0x00445160
	void UpdateEffects(LegoFloat p_speed);                           // 0x00445640
	// Registers (1) or removes (0) the binding's "TRACKS" texture animation
	// with the game controller, driven by this car's physical state.
	void RegisterTrackTextures(LegoU32 p_register, GameObjectModelBinding* p_binding); // 0x00445a80
	// 0x004447d0 (play "PitAddBrick") and 0x004447e0 (play "BrickLost") are
	// FUN_004447d0 / FUN_004447e0 in frontend/foyer/foyerassetcache.cpp.

	static GameObject* CreateALegoCar(GameObject* p_racer, const LegoChar* p_name, const Vector3* p_position); // 0x00443360
};
DECOMP_SIZE_ASSERT(LegoCar, 0x2d0);
DECOMP_STATIC_ASSERT(offsetof(LegoCar, m_racer) == 0x1bc);
DECOMP_STATIC_ASSERT(offsetof(LegoCar, m_layout) == 0x1d0);
DECOMP_STATIC_ASSERT(offsetof(LegoCar, m_boost) == 0x1f4);
DECOMP_STATIC_ASSERT(offsetof(LegoCar, m_engineKind) == 0x228);
DECOMP_STATIC_ASSERT(offsetof(LegoCar, m_bumpDirection) == 0x234);
DECOMP_STATIC_ASSERT(offsetof(LegoCar, m_wheelShadows) == 0x24c);
DECOMP_STATIC_ASSERT(offsetof(LegoCar, m_idleSound) == 0x26c);
DECOMP_STATIC_ASSERT(offsetof(LegoCar, m_brokenSound) == 0x28c);
DECOMP_STATIC_ASSERT(offsetof(LegoCar, m_configuration) == 0x294);
DECOMP_STATIC_ASSERT(offsetof(LegoCar, m_shellManager) == 0x29c);
DECOMP_STATIC_ASSERT(offsetof(LegoCar, m_health) == 0x2bc);
DECOMP_STATIC_ASSERT(offsetof(LegoCar, m_impactSound) == 0x2cc);

// Construction template LegoCar::CreateALegoCar fills (0x110 bytes): cCar's
// template, the racer, the car's bricks and a pointer to three tuning
// floats.
struct LegoCarTemplate : CarBaseTemplate {
	LegoCarTemplate(
		const CarBaseTemplate& p_base,
		GameObject* p_racer,
		GameControllerItemBlock* p_configuration,
		const LegoFloat* p_tuning
	)
		: CarBaseTemplate(p_base), m_racer(p_racer), m_configuration(p_configuration), m_tuning(p_tuning)
	{
	}

	GameObject* m_racer;                      // 0x104
	GameControllerItemBlock* m_configuration; // 0x108
	const LegoFloat* m_tuning;                // 0x10c
};
DECOMP_SIZE_ASSERT(LegoCarTemplate, 0x110);

#endif // LR2_LEGOCAR_H
