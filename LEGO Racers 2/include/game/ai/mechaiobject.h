#ifndef LR2_MECHAIOBJECT_H
#define LR2_MECHAIOBJECT_H

#include "game/ai/aisupervisor.h"
#include "game/race/legoracer.h"
#include "math/quaternion.h"
#include "math/vector3.h"

// The computer driver of the Mars boss, a walking mech ("cMechAIObject",
// 0x2e0 bytes). LegoMechRacer asks for it by name before the racer is
// initialised. It is a cut-down cCarAIObject: it follows the AI route
// (steering towards the route direction, pulling towards the route's middle
// and holding a speed band), swerves around obstacles (kind 0) and passes
// other walkers (kind 5). A boss that stays on one route point for 2.5 s or
// drops 100 below the route is put back on it. There is no weapon, power or
// lane logic and no instance numbering; the difficulty comes straight from
// the session.
//
// Registration 0x004598c0, construct 0x004598e0, constructor 0x00459910,
// object table 0x0053226c, factory table 0x0053225c. cBergAIObject (the
// Arctic boss) derives from it.
//
// The control word's buttons (byte 1 of RacerControlData::m_buttons) are the
// cCarAIObject ones: 1 accelerate, 2 brake, 4 reverse, 8 fire. Axis 0 is the
// steering.
struct MechAIObject : AIObject {
	enum {
		e_buttonAccelerate = 0x01,
		e_buttonBrake = 0x02,
		e_buttonReverse = 0x04,
		e_buttonFire = 0x08
	};

	// m_state values (as cCarAIObject's).
	enum {
		e_stateStarting = 0,   // waiting for the start delay
		e_stateDriving = 1,    // following the route
		e_stateSwerving = 2,   // steering along m_steerDirection for a moment
		e_stateReversing = 5,  // counted down only
		e_stateTurning = 6,    // counted down only
		e_stateRecovering = 7  // walking back to the route
	};

	MechAIObject(GameObjectTemplate* p_template);

	void Initialize();
	void Reset();
	void ResetStartTimer();
	LegoU32 Update(LegoFloat p_elapsed);
	void Steer(LegoFloat p_elapsed);
	void ReturnToRoute();
	void ChooseTarget();
	LegoBool32 SwerveAroundTarget();
	LegoBool32 PassTarget();
	void Restart();
	void CheckDirection(LegoFloat p_elapsed);

	RacerControlData* GetControl() { return (RacerControlData*) &m_unk0x5c; }
	LegoU8& Buttons() { return GetControl()->m_buttons[1]; }

	LegoS32 m_frame;                    // 0x1f8, 1..24; staggers the periodic work
	Vector3 m_restartPosition;          // 0x1fc
	Quaternion m_restartOrientation;    // 0x208
	LegoU32 m_hasCheckPointRestart;     // 0x218, the racer sets it with the two below
	Vector3 m_checkPointPosition;       // 0x21c, written by the racer at each checkpoint
	Quaternion m_checkPointOrientation; // 0x228
	LegoS32 m_unk0x238;                 // 0x238, cCarAIObject's reverse count; unused
	LegoFloat m_restartSaveTime;        // 0x23c
	// cCarAIObject's difficulty traits: two are the session's difficulty
	// (+0x20), the others fixed. Only m_traitSteering is read.
	LegoFloat m_traitPatience;   // 0x240
	LegoFloat m_traitSteering;   // 0x244, 0.3; the extra steering gain near the edge
	LegoFloat m_traitUnk0x248;   // 0x248, 1
	LegoFloat m_traitSkill;      // 0x24c
	LegoFloat m_traitAggression; // 0x250, 1
	LegoFloat m_topSpeed;        // 0x254
	undefined m_unk0x258[0x260 - 0x258];
	LegoU32 m_unk0x260;               // 0x260, set to 1 by slot +0x68 only
	undefined m_unk0x264[0x26c - 0x264];
	LegoU32 m_busy;                   // 0x26c, reacting to m_target; 0 lets ChooseTarget pick
	AISection* m_previousSection;     // 0x270
	LegoS32 m_previousRecord;         // 0x274
	Vector3 m_steerDirection;         // 0x278
	PhysicalLifecycleState* m_target; // 0x284, the neighbour body reacted to
	undefined m_unk0x288[0x2a4 - 0x288];
	LegoU32 m_arrived;           // 0x2a4, read by slot +0x6c (cCarAIObject's)
	LegoFloat m_timer;           // 0x2a8, the start delay, then the state timer or time off the edge
	LegoU32 m_unk0x2ac;          // 0x2ac, cleared by Reset only
	LegoS32 m_state;             // 0x2b0
	LegoFloat m_speed;           // 0x2b4
	LegoFloat m_wrongWayTime;    // 0x2b8
	LegoFloat m_directionCheckTime; // 0x2bc
	LegoFloat m_stuckTime;       // 0x2c0, on the same route point
	LegoU32 m_unk0x2c4;          // 0x2c4, cleared by Reset only
	Vector3 m_velocity;          // 0x2c8, normalised when measured
	LegoU32 m_forward;           // 0x2d4, walking the route forwards
	LegoFloat m_fireTime;        // 0x2d8, the fire button is let go when it runs out
	undefined m_unk0x2dc[0x2e0 - 0x2dc];
};
DECOMP_SIZE_ASSERT(MechAIObject, 0x2e0);
DECOMP_STATIC_ASSERT(offsetof(MechAIObject, m_frame) == 0x1f8);
DECOMP_STATIC_ASSERT(offsetof(MechAIObject, m_hasCheckPointRestart) == 0x218);
DECOMP_STATIC_ASSERT(offsetof(MechAIObject, m_restartSaveTime) == 0x23c);
DECOMP_STATIC_ASSERT(offsetof(MechAIObject, m_topSpeed) == 0x254);
DECOMP_STATIC_ASSERT(offsetof(MechAIObject, m_unk0x260) == 0x260);
DECOMP_STATIC_ASSERT(offsetof(MechAIObject, m_busy) == 0x26c);
DECOMP_STATIC_ASSERT(offsetof(MechAIObject, m_target) == 0x284);
DECOMP_STATIC_ASSERT(offsetof(MechAIObject, m_arrived) == 0x2a4);
DECOMP_STATIC_ASSERT(offsetof(MechAIObject, m_state) == 0x2b0);
DECOMP_STATIC_ASSERT(offsetof(MechAIObject, m_velocity) == 0x2c8);
DECOMP_STATIC_ASSERT(offsetof(MechAIObject, m_fireTime) == 0x2d8);

// Slot +0x10 of both boss tables (0x00459950).
void __fastcall InitializeMechAIObject(GameObject* p_object, void*);

// Slot +0x6c of both boss tables (cCarAIObject's HasArrived, 0x00455d10).
LegoU32 __fastcall HasBossAIObjectArrived(GameObject* p_object, void*);

// Slot +0x68 of both boss tables and of cBonusAIObject's (retail 0x004534b0,
// game/ai/bergaiobject.cpp): writes 1 to +0x260 and clears +0x26c. For the
// bonus driver those are its state (driving) and +0x26c; for the bosses
// +0x260 is not the state, so only m_busy has an effect.
void __fastcall ResumeAIObjectDriving(GameObject* p_object, void*);

#endif // LR2_MECHAIOBJECT_H
