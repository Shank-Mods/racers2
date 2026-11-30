#ifndef LR2_BONUSAIOBJECT_H
#define LR2_BONUSAIOBJECT_H

#include "game/ai/aisupervisor.h"
#include "game/race/legoracer.h"
#include "math/quaternion.h"
#include "math/vector3.h"

// The computer driver of a bonus game's racers ("cBonusAIObject", 0x2b4
// bytes). LegoNormalRacer asks for it for racer type 3. It shares the start of
// the cCarAIObject layout (frame counter, restart point, steering direction,
// target, instance number) but is much simpler: it drives along the bonus
// track's AI route, and when the player's car comes within 40 units in front
// of it, chases the player for up to 20 seconds. After a chase it drives back
// to the route and waits 10 seconds before chasing again.
//
// Registration 0x00454c90, construct 0x00454cb0, constructor 0x00454ce0,
// object table 0x00531fd4, factory table 0x00531fc4.
//
// The control word's buttons (byte 1 of RacerControlData::m_buttons) are the
// cCarAIObject ones: 1 accelerate, 2 brake, 4 reverse. Axis 0 is the steering.
struct BonusAIObject : AIObject {
	enum {
		e_buttonAccelerate = 0x01,
		e_buttonBrake = 0x02,
		e_buttonReverse = 0x04
	};

	// m_state values.
	enum {
		e_stateStarting = 0,  // waiting one second, then finds its route position
		e_stateDriving = 1,   // following the route
		e_stateChasing = 3,   // driving at the player (m_target)
		e_stateRecovering = 7 // driving back to the route after a chase
	};

	BonusAIObject(GameObjectTemplate* p_template);

	void ResumeDriving();
	void Reset();
	LegoU32 Update(LegoFloat p_elapsed);
	void Steer(LegoFloat p_elapsed);
	void ReturnToRoute();
	void ChasePlayer(LegoFloat p_elapsed);
	void LookForPlayer();
	void Restart();

	RacerControlData* GetControl() { return (RacerControlData*) &m_unk0x5c; }
	LegoU8& Buttons() { return GetControl()->m_buttons[1]; }

	LegoS32 m_frame;                 // 0x1f8, 0..4; the neighbours on 4, the route on odd frames
	Vector3 m_restartPosition;       // 0x1fc
	Quaternion m_restartOrientation; // 0x208
	// The racer writes cCarAIObject's checkpoint restart fields (+0x218 to
	// +0x238) into any AI object; the bonus driver never reads them.
	undefined m_unk0x218[0x254 - 0x218];
	LegoFloat m_topSpeed;            // 0x254, 9 + 9 x the session's difficulty
	LegoFloat m_timer;               // 0x258, the start delay, then the chase time left
	LegoFloat m_previousDistance;    // 0x25c, to the player while chasing
	LegoS32 m_state;                 // 0x260
	LegoFloat m_speed;               // 0x264
	LegoFloat m_airTime;             // 0x268, with no wheel on the ground
	LegoU32 m_unk0x26c;              // 0x26c, cleared by Restart and ResumeDriving only
	undefined m_unk0x270[0x278 - 0x270];
	Vector3 m_steerDirection;        // 0x278
	PhysicalLifecycleState* m_target; // 0x284, the player's mobile's body
	undefined m_unk0x288[0x2a4 - 0x288];
	LegoU32 m_arrived;               // 0x2a4, read by slot +0x6c (cCarAIObject's); never written
	LegoS32 m_instance;              // 0x2a8, 1-based instance number
	LegoFloat m_recoverTime;         // 0x2ac, time spent driving back to the route
	LegoFloat m_chaseCooldown;       // 0x2b0, no new chase until it runs out
};
DECOMP_SIZE_ASSERT(BonusAIObject, 0x2b4);
DECOMP_STATIC_ASSERT(offsetof(BonusAIObject, m_frame) == 0x1f8);
DECOMP_STATIC_ASSERT(offsetof(BonusAIObject, m_restartOrientation) == 0x208);
DECOMP_STATIC_ASSERT(offsetof(BonusAIObject, m_topSpeed) == 0x254);
DECOMP_STATIC_ASSERT(offsetof(BonusAIObject, m_state) == 0x260);
DECOMP_STATIC_ASSERT(offsetof(BonusAIObject, m_steerDirection) == 0x278);
DECOMP_STATIC_ASSERT(offsetof(BonusAIObject, m_target) == 0x284);
DECOMP_STATIC_ASSERT(offsetof(BonusAIObject, m_instance) == 0x2a8);
DECOMP_STATIC_ASSERT(offsetof(BonusAIObject, m_chaseCooldown) == 0x2b0);

#endif // LR2_BONUSAIOBJECT_H
