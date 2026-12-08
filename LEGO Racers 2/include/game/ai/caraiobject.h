#ifndef LR2_CARAIOBJECT_H
#define LR2_CARAIOBJECT_H

#include "game/ai/aisupervisor.h"
#include "game/race/legoracer.h"
#include "math/quaternion.h"
#include "math/vector3.h"

// The computer driver of a racer's car ("cCarAIObject", 0x32c bytes). The AI
// supervisor creates one per computer racer (AddAISupervisorObject) and the
// racer reads its control word (+0x5c) every frame in place of a controller.
// Each frame the object follows the AI route (steering towards the route
// direction, keeping a lane and a speed band from the route points), and on
// staggered frames gathers the objects around its mobile, reacts to one of
// them (swerve, overtake, collect a pickup), uses its weapon, uses its power
// and checks it is not driving the wrong way. A stuck car reverses, a car that
// falls off the track or stays stuck is put back on the route.
//
// Construct 0x00455c70, constructor 0x00455ca0, object table 0x00532180,
// factory table 0x00532170. The difficulty traits come from a table indexed
// by the object's instance number (1 to 8).
//
// The control word's buttons (byte 1 of RacerControlData::m_buttons):
//   1 accelerate, 2 brake, 4 reverse, 8 fire the weapon, 0x10 use the power.
// Axis 0 is the steering.
struct CarAIObject : AIObject {
	enum {
		e_buttonAccelerate = 0x01,
		e_buttonBrake = 0x02,
		e_buttonReverse = 0x04,
		e_buttonFire = 0x08,
		e_buttonPower = 0x10
	};

	// m_state values.
	enum {
		e_stateStarting = 0,   // waiting for the start delay, then driving
		e_stateDriving = 1,    // following the route
		e_stateSwerving = 2,   // steering along m_steerDirection for a moment
		e_stateChasing = 3,    // driving at m_target
		e_stateReversing = 5,  // backing out after being stuck
		e_stateTurning = 6,    // braking and reversing to turn after backing out
		e_stateRecovering = 7, // steering back onto the route
		e_stateParking = 9,    // driving to the point given by DriveToPoint
		e_stateSwervingThenParking = 10
	};

	CarAIObject(GameObjectTemplate* p_template);

	void Initialize();
	void Reset();
	void ResetStartTimer();
	LegoU32 Update(LegoFloat p_elapsed);
	void Steer(LegoFloat p_elapsed);
	void UpdateLane();
	void ReturnToRoute();
	void ChaseTarget(LegoFloat p_elapsed);
	void ChooseTarget();
	LegoBool32 SwerveAroundTarget();
	LegoBool32 OvertakeTarget();
	LegoBool32 PassTarget();
	LegoBool32 CollectTarget();
	void ResetToRoute();
	LegoBool32 IsResetAfterReversingTrack();
	void Restart();
	void CheckDirection(LegoFloat p_elapsed);
	void UpdatePower();
	void SwitchingToAIControl();
	void CheckTarget();
	void UseWeapon(GameObject* p_weapon);
	void UseWeaponKind5(LegoBool32 p_skilled);
	void UseWeaponInTraffic(LegoBool32 p_skilled);
	void FireWeapon(LegoBool32 p_skilled);
	void UseWeaponKind4(LegoBool32 p_skilled);
	void UseWeaponKind7(LegoBool32 p_skilled);
	void UseWeaponKind1(LegoBool32 p_skilled);
	void FireAtRacerAhead();
	void UseBonusWeapon();
	void DriveToPoint(const Vector3* p_point, const Vector3* p_direction);
	void ResumeDriving();
	LegoU32 HasArrived();
	void Park(LegoFloat p_elapsed);

	RacerControlData* GetControl() { return (RacerControlData*) &m_unk0x5c; }
	LegoU8& Buttons() { return GetControl()->m_buttons[1]; }

	LegoS32 m_frame;                    // 0x1f8, 0..24; staggers the periodic work by instance
	Vector3 m_restartPosition;          // 0x1fc
	Quaternion m_restartOrientation;    // 0x208
	LegoU32 m_hasCheckPointRestart;     // 0x218, the racer sets it with the two below
	Vector3 m_checkPointPosition;       // 0x21c, written by the racer at each checkpoint
	Quaternion m_checkPointOrientation; // 0x228
	LegoS32 m_reverseCount;             // 0x238
	LegoFloat m_restartSaveTime;        // 0x23c
	// Difficulty traits, from the instance's table row; two are scaled by
	// the session's difficulty (+0x20).
	LegoFloat m_traitPatience;   // 0x240, chance of not overtaking (scaled)
	LegoFloat m_traitSteering;   // 0x244, steering gain and pit threshold
	LegoFloat m_traitUnk0x248;   // 0x248
	LegoFloat m_traitSkill;      // 0x24c, start delay, power and weapon use (scaled)
	LegoFloat m_traitAggression; // 0x250, chance of reacting to other cars
	LegoFloat m_topSpeed;        // 0x254
	undefined m_unk0x258[0x26c - 0x258];
	LegoU32 m_busy;                     // 0x26c, reacting to m_target; 0 lets ChooseTarget pick
	AISection* m_previousSection;       // 0x270
	LegoS32 m_previousRecord;           // 0x274
	Vector3 m_steerDirection;           // 0x278
	PhysicalLifecycleState* m_target;   // 0x284, the neighbour body reacted to
	Vector3 m_parkPoint;                // 0x288
	Vector3 m_approachPoint;            // 0x294
	LegoU32 m_approaching;              // 0x2a0
	LegoU32 m_arrived;                  // 0x2a4
	LegoS32 m_instance;                 // 0x2a8, 1-based instance number
	LegoU32 m_takeMarked;               // 0x2ac, prefer marked branches (to the pits when damaged)
	LegoU32 m_forward;                  // 0x2b0, driving the route forwards
	LegoU32 m_unk0x2b4;                 // 0x2b4
	LegoU32 m_unk0x2b8;                 // 0x2b8
	LegoU32 m_usingPower;               // 0x2bc
	LegoFloat m_timer;                  // 0x2c0
	LegoFloat m_targetDistance;         // 0x2c4
	LegoS32 m_state;                    // 0x2c8
	LegoFloat m_speed;                  // 0x2cc
	LegoFloat m_wrongWayTime;           // 0x2d0
	LegoFloat m_directionCheckTime;     // 0x2d4
	LegoFloat m_stuckTime;              // 0x2d8
	LegoU32 m_unk0x2dc;                 // 0x2dc
	LegoFloat m_straightTime;           // 0x2e0
	LegoFloat m_fireTime;               // 0x2e4
	LegoFloat m_weaponHeldTime;         // 0x2e8
	Vector3 m_velocityDirection;        // 0x2ec
	Vector3 m_safePosition;             // 0x2f8
	LegoU32 m_fireWhenCaught;           // 0x304
	LegoU32 m_overtaking;               // 0x308
	LegoFloat m_laneOffset;             // 0x30c, signed share of the half width
	LegoFloat m_lane;                   // 0x310, smoothed lane
	LegoFloat m_targetLane;             // 0x314
	LegoU32 m_restartOnRoute;           // 0x318
	LegoFloat m_bonusTime;              // 0x31c
	LegoFloat m_bonusInterval;          // 0x320
	LegoU32 m_isBonusRacer;             // 0x324, the racer's type is 5
	GameObject* m_rival;                // 0x328, passed to AdvanceAIRoutePosition
};
DECOMP_SIZE_ASSERT(CarAIObject, 0x32c);
DECOMP_STATIC_ASSERT(offsetof(CarAIObject, m_frame) == 0x1f8);
DECOMP_STATIC_ASSERT(offsetof(CarAIObject, m_hasCheckPointRestart) == 0x218);
DECOMP_STATIC_ASSERT(offsetof(CarAIObject, m_traitPatience) == 0x240);
DECOMP_STATIC_ASSERT(offsetof(CarAIObject, m_busy) == 0x26c);
DECOMP_STATIC_ASSERT(offsetof(CarAIObject, m_instance) == 0x2a8);
DECOMP_STATIC_ASSERT(offsetof(CarAIObject, m_state) == 0x2c8);
DECOMP_STATIC_ASSERT(offsetof(CarAIObject, m_velocityDirection) == 0x2ec);
DECOMP_STATIC_ASSERT(offsetof(CarAIObject, m_rival) == 0x328);

#endif // LR2_CARAIOBJECT_H
