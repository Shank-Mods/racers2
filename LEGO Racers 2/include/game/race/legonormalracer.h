#ifndef LR2_LEGONORMALRACER_H
#define LR2_LEGONORMALRACER_H

#include "core/strings/charbuffer24.h"
#include "game/objects/gamemanager.h"
#include "game/race/legoracer.h"
#include "math/quaternion.h"
#include "math/vector3.h"

struct CharacterVisual;
struct GameSpotLight;

// The racer that drives a LEGO car with its minifigure in the seat (PS2
// LegoNormalRacer; racer types 1, 3, 5 and 6, table 0x0053180c, 0x208 bytes).
// Its base is LegoRacer (game/race/legoracer.h).
// m_action is 1 driving, 2 on foot after the car broke apart, 4 on foot
// (0x00447a00), 5 suspended (0x0044a4c0); bit 1 of m_racerFlags is set by a
// hit that throws the car up; m_powerRequest is set to 1 while input bit
// 0x1000 is held; m_weaponDelay is set by weapon kind after firing
// (0x00448330); slot +0x68 sets m_unk0x1a4 to 3 when zero.
struct LegoNormalRacer : LegoRacer {
	CharacterVisual* m_miniFig; // 0x1f4
	GameObject* m_car;          // 0x1f8, the LegoCar
	LegoFloat m_leanTime;       // 0x1fc, seconds of lean left
	LegoFloat m_lean;           // 0x200, 0..1
	GameSpotLight* m_light;     // 0x204, optional head light
};
DECOMP_SIZE_ASSERT(LegoNormalRacer, 0x208);
DECOMP_STATIC_ASSERT(offsetof(LegoNormalRacer, m_aiClassName) == 0x90);
DECOMP_STATIC_ASSERT(offsetof(LegoNormalRacer, m_action) == 0xdc);
DECOMP_STATIC_ASSERT(offsetof(LegoNormalRacer, m_mobileOffset) == 0x130);
DECOMP_STATIC_ASSERT(offsetof(LegoNormalRacer, m_position) == 0x14c);
DECOMP_STATIC_ASSERT(offsetof(LegoNormalRacer, m_hitCooldown) == 0x19c);
DECOMP_STATIC_ASSERT(offsetof(LegoNormalRacer, m_mobile) == 0x1e8);
DECOMP_STATIC_ASSERT(offsetof(LegoNormalRacer, m_light) == 0x204);

// The hit description slot +0x80 receives for kind 1.
struct LegoNormalRacerHit {
	LegoS32 m_kind;      // 0x00, 1 throws the car up
	LegoFloat m_scale;   // 0x04
	Vector3 m_direction; // 0x08, added to the velocity times m_scale
};

// The racer's table past the 20 game object slots.
struct LegoNormalRacerDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getAllocationSize)(GameObject*, void*);                         // 0x50
	const Vector3*(__fastcall* m_getPosition)(GameObject*, void*);                        // 0x54
	const Quaternion*(__fastcall* m_getOrientation)(GameObject*, void*);                  // 0x58
	void(__fastcall* m_setPosition)(GameObject*, void*, const Vector3*, LegoU32);        // 0x5c
	void(__fastcall* m_setOrientation)(GameObject*, void*, const Quaternion*, LegoU32);  // 0x60
	void(__fastcall* m_repair)(GameObject*, void*);                                       // 0x64
	void(__fastcall* m_unk0x68)(GameObject*, void*, LegoU32);                             // 0x68
	void(__fastcall* m_addBoost)(GameObject*, void*, LegoFloat);                          // 0x6c
	void(__fastcall* m_enterCar)(GameObject*, void*);                                     // 0x70
	void(__fastcall* m_setCarControlFlags)(GameObject*, void*, LegoU32);                  // 0x74
	void(__fastcall* m_unk0x78)(GameObject*, void*);                                      // 0x78
	void(__fastcall* m_setIgnoreControllerInputs)(GameObject*, void*, LegoU32);           // 0x7c
	void(__fastcall* m_hit)(GameObject*, void*, LegoS32, LegoFloat, const LegoNormalRacerHit*); // 0x80
};
DECOMP_SIZE_ASSERT(LegoNormalRacerDispatch, 0x84);

extern const LegoNormalRacerDispatch g_legoNormalRacerDispatch;

// 0x004472c0: runs the LegoRacer constructor (0x004484b0), then installs the
// table above. The racer builder allocates 0x208 bytes for racer types 1, 3,
// 5 and 6.
LegoNormalRacer* __fastcall ConstructLegoNormalRacer(LegoNormalRacer* p_this, void*, GameObjectTemplate* p_template);

void __fastcall EjectNormalRacerFromCar(LegoNormalRacer*, void*);            // 447930
void __fastcall AddNormalRacerLeanTime(LegoNormalRacer*, void*, LegoFloat);  // 447c60
void __fastcall SetRacerWeaponDelay(LegoNormalRacer*, void*);                // 448330

#endif // LR2_LEGONORMALRACER_H
