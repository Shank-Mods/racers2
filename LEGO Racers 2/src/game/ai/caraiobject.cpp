#include "game/ai/caraiobject.h"

#include "floatorder.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameeventnames.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/race/legocar.h"
#include "game/race/legoracer.h"
#include "game/race/racemanager.h"
#include "game/session/gamecontrollersession.h"
#include "game/state/gamerandom.h"
#include "game/weapons/weaponsmanager.h"
#include "game/world/checkpoints.h"
#include "game/world/killspheresupervisor.h"
#include "math/matrix3.h"
#include "memory/memoryheap.h"
#include "physics/dynamics/physicallifecycle.h"
#include "physics/timing/simulationtiming.h"

#include <math.h>
#include <new.h>

extern LegoFloat g_currentSimulationStep; // 0x005790d4, game/runtime/gamemovement.cpp

extern LegoU32 g_unk0x00572f94; // 0x00572f94, game/pause/pausedetector.cpp

typedef void(__fastcall* CarAIAction)(GameObject*, void*);
typedef LegoU32(__fastcall* CarAIValue)(GameObject*, void*);
typedef void(__fastcall* CarAIDriveTo)(GameObject*, void*, const Vector3*, const Vector3*);

// Object table 0x00532180: the GameObject slots and the AI object's own
// slots +0x50 to +0x6c.
struct CarAIObjectDispatch {
	GameObjectDispatchView m_base;
	CarAIAction m_reset;             // 0x50
	CarAIValue m_size;               // 0x54
	CarAIAction m_findRoutePosition; // 0x58, the racer calls it when the computer takes over
	CarAIAction m_resetStartTimer;   // 0x5c
	CarAIAction m_restart;           // 0x60, back to the last restart point
	CarAIDriveTo m_driveToPoint;     // 0x64
	CarAIAction m_resumeDriving;     // 0x68
	CarAIValue m_hasArrived;         // 0x6c
};
DECOMP_SIZE_ASSERT(CarAIObjectDispatch, 0x70);

GameObject* __fastcall DestroyCarAIObject(GameObject* p_object, void*, LegoU32 p_flags);
static void __fastcall InitializeCarAIObject(GameObject* p_object, void*);
static LegoU32 __fastcall UpdateCarAIObject(GameObject* p_object, void*, LegoFloat p_elapsed);
static void __fastcall ResetCarAIObject(GameObject* p_object, void*);
static LegoU32 __fastcall GetCarAIObjectSize(GameObject*, void*);
static void __fastcall FindCarAIObjectRoutePosition(GameObject* p_object, void*);
static void __fastcall ResetCarAIObjectStartTimer(GameObject* p_object, void*);
static void __fastcall RestartCarAIObject(GameObject* p_object, void*);
static void __fastcall DriveCarAIObjectToPoint(GameObject* p_object, void*, const Vector3* p_point, const Vector3* p_direction);
static void __fastcall ResumeCarAIObjectDriving(GameObject* p_object, void*);
static LegoU32 __fastcall HasCarAIObjectArrived(GameObject* p_object, void*);

// GLOBAL: LEGORACERS2 0x00532180
static const CarAIObjectDispatch g_carAIObjectDispatch = {
	{&DestroyCarAIObject,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeCarAIObject,
	 &GameObjectBaseTrue,
	 (GameObjectDispatchView::ValueArgument) &UpdateCarAIObject,
	 &GameObjectBaseRemove,
	 &GameObjectBaseZero,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseDrawChild,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 &GameObjectBaseNoOpOneArgument},
	&ResetCarAIObject,
	&GetCarAIObjectSize,
	&FindCarAIObjectRoutePosition,
	&ResetCarAIObjectStartTimer,
	&RestartCarAIObject,
	&DriveCarAIObjectToPoint,
	&ResumeCarAIObjectDriving,
	&HasCarAIObjectArrived
};

static inline const CarAIObjectDispatch* GetCarAIDispatch(const CarAIObject* p_object)
{
	return (const CarAIObjectDispatch*) p_object->m_vtable;
}

// Live cCarAIObject instances; each takes the next number as its instance.
// GLOBAL: LEGORACERS2 0x0056f818
LegoS32 g_carAIObjectCount;

// The distance within which a car beside the AI blocks a lane change (named,
// retail .rdata; OvertakeTarget reads it too).
// GLOBAL: LEGORACERS2 0x005320ac
static const LegoFloat g_carAILaneBlockDistance = 6.0f;

// Its square (static initializer 0x00455bf0).
// GLOBAL: LEGORACERS2 0x0056f7c8
LegoFloat g_carAILaneBlockDistanceSquared = g_carAILaneBlockDistance * g_carAILaneBlockDistance;

// The cosine of 20 degrees: anything within it of the forward axis is ahead
// (static initializer 0x00455c20, from the file's pi).
// GLOBAL: LEGORACERS2 0x0056f7dc
LegoFloat g_carAIAheadCosine = (LegoFloat) cos(20.0f * (g_pi * (1.0f / 180.0f)));

// The route speed band (retail .rdata, defined after CarAIObject::Steer so
// that their differences are computed at run time as retail does): the top
// speed and the lowest coast and brake speeds, the easier pair for selected
// mode 1.
extern const LegoFloat g_carAITopSpeed;
extern const LegoFloat g_carAICoastFloor;
extern const LegoFloat g_carAIBrakeFloor;
extern const LegoFloat g_carAIEasyCoastFloor;
extern const LegoFloat g_carAIEasyBrakeFloor;

// Retail 0x005320b8: the order in which ChooseTarget considers the kinds of
// neighbour (GameObject flag byte at bit 13; 3 is a car).
static const LegoS32 g_carAITargetKinds[6] = {2, 5, 3, 4, 6, 0};

// Retail 0x005320d0: the five difficulty traits of instances 1 to 8 (retail
// indexes 0x005320bc by the instance number).
static const LegoFloat g_carAITraits[8][5] = {
	{0.9f, 0.9f, 0.9f, 0.9f, 0.9f},
	{0.3f, 0.8f, 0.6f, 0.9f, 0.9f},
	{0.4f, 0.8f, 0.6f, 0.8f, 0.6f},
	{0.9f, 0.5f, 0.2f, 0.4f, 0.5f},
	{0.8f, 0.4f, 0.6f, 0.8f, 0.8f},
	{0.9f, 0.3f, 0.6f, 0.6f, 0.6f},
	{0.8f, 0.8f, 0.8f, 0.8f, 0.8f},
	{0.6f, 0.9f, 0.8f, 0.8f, 0.8f}
};

static inline LegoU8 GetObjectKind(const GameObject* p_object)
{
	return (LegoU8) (p_object->m_flags >> 13);
}

static inline PhysicalLifecycleState* GetObjectBody(GameObject* p_object)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58);
}

static inline const Vector3* GetBodyPosition(PhysicalLifecycleState* p_body)
{
	return DecompThiscall(&p_body->GetTransformDispatch()->m_position, p_body);
}

static inline const Matrix3* GetBodyRotation(PhysicalLifecycleState* p_body)
{
	return DecompThiscall(&p_body->GetTransformDispatch()->m_rotation, p_body);
}

static inline const Quaternion* GetBodyOrientation(PhysicalLifecycleState* p_body)
{
	return DecompThiscall(&p_body->GetTransformDispatch()->m_orientation, p_body);
}

// Retail's in-line form of these reads: the body as `this` first, its
// table read through the object again (the same pointer).
inline static const Vector3* GetObjectPosition(GameObject* p_object)
{
	PhysicalLifecycleState* body = GetObjectBody(p_object);
	return DecompThiscall(&GetObjectBody(p_object)->GetTransformDispatch()->m_position, body);
}

inline static const Matrix3* GetObjectRotation(GameObject* p_object)
{
	PhysicalLifecycleState* body = GetObjectBody(p_object);
	return DecompThiscall(&GetObjectBody(p_object)->GetTransformDispatch()->m_rotation, body);
}

inline static const Quaternion* GetObjectOrientation(GameObject* p_object)
{
	PhysicalLifecycleState* body = GetObjectBody(p_object);
	return DecompThiscall(&GetObjectBody(p_object)->GetTransformDispatch()->m_orientation, body);
}

static inline void GetRotationColumn(const Matrix3* p_rotation, LegoS32 p_column, Vector3* p_result)
{
	p_result->m_x = p_rotation->m_values[0][p_column];
	p_result->m_y = p_rotation->m_values[1][p_column];
	p_result->m_z = p_rotation->m_values[2][p_column];
}

static inline LegoFloat LengthSquared(const Vector3* p_vector)
{
	return p_vector->m_x * p_vector->m_x + p_vector->m_z * p_vector->m_z + p_vector->m_y * p_vector->m_y;
}

static inline void SetVector(Vector3* p_vector, LegoFloat p_x, LegoFloat p_y, LegoFloat p_z)
{
	p_vector->m_x = p_x;
	p_vector->m_y = p_y;
	p_vector->m_z = p_z;
}

// The racer driving p_mobile: the car's racer, or for another mobile (the
// minifigure on foot) the racer at +0x5c of its owner at +0x39c.
static inline LegoRacer* GetMobileRacer(GameObject* p_mobile)
{
	if (GetObjectKind(p_mobile) == 3) {
		return (LegoRacer*) ((LegoCar*) p_mobile)->m_racer;
	}
	return *(LegoRacer**) (*(LegoU8**) ((LegoU8*) p_mobile + 0x39c) + 0x5c);
}

// A neighbour's collision radius: owner +0x48, +0x08, +0x08.
static inline LegoFloat GetOwnerCollisionRadius(GameObject* p_owner)
{
	LegoU8* proxy = *(LegoU8**) ((LegoU8*) p_owner->m_unk0x48 + 8);
	return *(LegoFloat*) (proxy + 8);
}

// A section's floor height (AISection +0xa4): below it the car has left the
// route; 100 below it the car is put back.
static inline LegoFloat GetSectionFloor(const AISection* p_section)
{
	return *(const LegoFloat*) &p_section->m_unk0xa4;
}

static inline WeaponsManager* GetWeaponsManager()
{
	return (WeaponsManager*) g_gameController.m_weaponsManager;
}

// The game's first float stream in [0, 1), or 0 while the random state is
// off. Retail writes this out in line at every use.
static inline LegoFloat CarAIRandom()
{
	GameRandomState* state = GetGameRandomState();
	if (state->m_unk0x48 == 0) {
		return 0.0f;
	}
	GameFloatRandom* stream = &state->m_floatStreams[0];
	stream->m_frame = stream->m_multiplier * stream->m_frame + stream->m_increment;
	LegoU32 bits = (stream->m_mantissaMask & stream->m_frame) | stream->m_state;
	return *(LegoFloat*) &bits - 1.0f;
}

// RacerControlData::SetAxis(0, ...) written out in line, as retail does.
static inline void SetSteering(RacerControlData* p_control, LegoFloat p_value)
{
	if (p_value < -1.0f) {
		p_value = -1.0f;
	}
	else if (p_value > 1.0f) {
		p_value = 1.0f;
	}
	p_control->m_axes[0] = (LegoS8) (LegoS32) (p_value * 127.0f);
}

// The checkpoint supervisor's record of the AI object's mobile, or NULL.
static inline CheckPointRacer* FindMobileProgress(CheckPointSupervisor* p_checkPoints, GameObject* p_mobile)
{
	for (LegoS32 index = 0; index < p_checkPoints->m_racerCount; index++) {
		if (p_checkPoints->m_racers[index].m_racer == p_mobile) {
			return &p_checkPoints->m_racers[index];
		}
	}
	return NULL;
}

// Retail 0x00455c70 (factory slot +0x04; inside the inventory entry at 0x00455c50).
static GameObject* __fastcall ConstructCarAIObject(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(CarAIObject));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) CarAIObject(p_template);
}

// STUB: LEGORACERS2 0x00455ca0
CarAIObject::CarAIObject(GameObjectTemplate* p_template) : AIObject(e_gameObjectClass9, p_template)
{
	// Retail constructs the control word with 0x00427470.
	RacerControlData* control = GetControl();
	control->m_axes[0] = 0;
	control->m_axes[1] = 0;
	control->m_buttons[0] = 0;
	control->m_buttons[1] = 0;
	m_vtable = &g_carAIObjectDispatch.m_base;
	m_instance = ++g_carAIObjectCount;
}

// Retail 0x00455ce0 (slot +0x54; inside the inventory entry at 0x00455ca0).
static LegoU32 __fastcall GetCarAIObjectSize(GameObject*, void*)
{
	return sizeof(CarAIObject);
}

// Slot +0x68: back to following the route after DriveToPoint.
// Retail 0x00455cf0 (inside the inventory entry at 0x00455ca0).
void CarAIObject::ResumeDriving()
{
	m_state = e_stateDriving;
	m_busy = 0;
}

static void __fastcall ResumeCarAIObjectDriving(GameObject* p_object, void*)
{
	((CarAIObject*) p_object)->ResumeDriving();
}

// Slot +0x6c: the point given to DriveToPoint has been reached.
// Retail 0x00455d10 (inside the inventory entry at 0x00455ca0).
LegoU32 CarAIObject::HasArrived()
{
	return m_arrived;
}

static LegoU32 __fastcall HasCarAIObjectArrived(GameObject* p_object, void*)
{
	return ((CarAIObject*) p_object)->HasArrived();
}

// The destructor is written out here, as retail has it in line.
// FUNCTION: LEGORACERS2 0x00455d20
GameObject* __fastcall DestroyCarAIObject(GameObject* p_object, void*, LegoU32 p_flags)
{
	p_object->m_vtable = &g_carAIObjectDispatch.m_base;
	g_carAIObjectCount--;
	p_object->~GameObject();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// Slot +0x10.
// FUNCTION: LEGORACERS2 0x00455d60
void CarAIObject::Initialize()
{
	GameObject::Initialize();
	DecompThiscallVoid(&GetCarAIDispatch(this)->m_reset, this);
}

static void __fastcall InitializeCarAIObject(GameObject* p_object, void*)
{
	((CarAIObject*) p_object)->Initialize();
}

// Slot +0x50: the start of a race. Takes the first route section, the
// instance's difficulty traits and the mobile's place as the restart point.
// Retail 0x00455d80 (inside the inventory entry at 0x00455d60).
void CarAIObject::Reset()
{
	if (GetObjectKind(m_mobile) == 3) {
		m_isBonusRacer = ((LegoRacer*) ((LegoCar*) m_mobile)->m_racer)->m_type == 5;
	}
	m_neighbourRangeSquared = 2100.0f;
	if (m_supervisor->m_sectionCount > 0) {
		m_section = m_supervisor->m_sections[0];
		m_unk0x6c = 0;
	}

	LegoFloat halfSpeed = g_carAITopSpeed * 0.5f;
	m_bonusInterval = 10000.0f;
	m_straightTime = 0.0f;
	m_wrongWayTime = 0.0f;
	m_fireTime = 0.0f;
	// Retail's grouping (VC6 would factor it into (difficulty + 1) * half).
	m_topSpeed = KeepFloatOrder(halfSpeed * GetGameControllerSession()->m_unk0x20) + halfSpeed;
	m_state = e_stateStarting;
	m_timer = 10000.0f;
	SetVector(&m_steerDirection, 0.0f, 0.0f, 1.0f);
	m_frame = m_instance;
	m_forward = 1;
	m_takeMarked = 0;
	m_speed = 0.0f;
	SetVector(&m_velocityDirection, 0.0f, 0.0f, 0.0f);
	m_busy = 1;
	m_arrived = 1;
	m_stuckTime = 0.0f;
	m_targetDistance = 0.0f;
	m_unk0x2dc = 0;
	m_weaponHeldTime = 0.0f;
	m_directionCheckTime = 0.0f;
	m_unk0x2b8 = 0;
	m_fireWhenCaught = 0;
	m_restartSaveTime = 0.0f;
	m_laneOffset = 0.0f;
	m_lane = 10001.0f;
	m_targetLane = 0.0f;
	m_bonusTime = 0.0f;
	m_restartOnRoute = 0;
	m_hasCheckPointRestart = 0;
	m_reverseCount = 0;
	m_target = NULL;
	m_rival = NULL;
	for (LegoS32 index = 0; index < 32; index++) {
		m_neighbours[index].m_distance = 0.0f;
		m_neighbours[index].m_alignment = 0.0f;
		m_neighbours[index].m_body = NULL;
	}
	m_neighbourCount = 0;

	const LegoFloat* traits = g_carAITraits[m_instance - 1];
	m_traitPatience = traits[0] * GetGameControllerSession()->m_unk0x20;
	m_traitSteering = traits[1];
	m_traitUnk0x248 = traits[2];
	m_traitSkill = traits[3] * GetGameControllerSession()->m_unk0x20;
	m_traitAggression = traits[4];

	GetControl()->m_axes[0] = 0;
	GetControl()->m_axes[1] = 0;
	Buttons() &= ~e_buttonAccelerate;
	Buttons() &= ~e_buttonBrake;
	Buttons() &= ~e_buttonReverse;

	PhysicalLifecycleState* body = GetObjectBody(m_mobile);
	const Vector3* position = GetBodyPosition(body);
	m_restartPosition = *position;
	m_safePosition = *position;
	m_restartOrientation = *GetObjectOrientation(m_mobile);
}

static void __fastcall ResetCarAIObject(GameObject* p_object, void*)
{
	((CarAIObject*) p_object)->Reset();
}

// Slot +0x5c: the delay before the car pulls away at the start, 1.85 s, or
// for a skilled driver 1.6 s give or take 0.25 s.
// Retail 0x00456010 (inside the inventory entry at 0x00455d60).
void CarAIObject::ResetStartTimer()
{
	LegoFloat delay = 0.8f * 2.0f;
	if (CarAIRandom() < m_traitSkill) {
		m_timer = 0.25f * (CarAIRandom() * 2.0f - 1.0f) + delay;
	}
	else {
		m_timer = 0.25f + delay;
	}
	m_bonusInterval = 10.0f;
}

static void __fastcall ResetCarAIObjectStartTimer(GameObject* p_object, void*)
{
	((CarAIObject*) p_object)->ResetStartTimer();
}

// Slot +0x18. Clears the control word and, every frame: keeps a restart
// point (the upright place, or in a race the current route point every two
// seconds), advances along the route on odd frames, and puts the car back
// when it has dropped 100 below the route. For a computer racer it then
// steers by the state machine and handles the staggered work (neighbours on
// frame 1, direction on 9, weapon, power and target on 17), the stuck timer
// (reverse after 4 s without progress), the weapon timer and the race end.
// The delay before firing a chosen weapon: a named constant read from memory
// by nine routines (retail 0x005320b4); defined at the end of the file.
extern const LegoFloat g_carAIFireDelay;

// Retail 0x004560f0 (inside the inventory entry at 0x00455d60).
LegoU32 CarAIObject::Update(LegoFloat p_elapsed)
{
	RacerControlData* control = GetControl();
	control->m_axes[0] = 0;
	control->m_axes[1] = 0;
	control->m_buttons[1] = 0;
	control->m_buttons[0] = 0;

	// Fork test option "/autodrive" (legoracer.cpp): steer for the human too.
	LegoBool32 notComputer = GetMobileRacer(m_mobile)->m_control != 2 && IsTestAutoDriveEnabled() == FALSE;

	if (m_isBonusRacer != 0) {
		m_bonusTime += p_elapsed;
		if (m_bonusTime > m_bonusInterval) {
			UseBonusWeapon();
		}
	}
	m_directionCheckTime += p_elapsed;
	m_restartSaveTime -= p_elapsed;
	if (m_restartSaveTime < 0.0f && GetObjectKind(m_mobile) == 3) {
		LegoCar* car = (LegoCar*) m_mobile;
		LegoU32 raging = ((LegoRacer*) car->m_racer)->m_racerFlags & 4;
		if (car->m_wheelsOnGround == 4 && raging == 0) {
			if (g_gameController.m_state != 4) {
				Vector3 up;
				GetRotationColumn(GetObjectRotation(car), 1, &up);
				up.Normalize();
				if (up.m_y > 0.95f) {
					m_restartPosition = *GetObjectPosition(m_mobile);
					m_restartOrientation = *GetObjectOrientation(m_mobile);
				}
			}
			else {
				const AIRouteRecord* record = &m_section->m_records[m_unk0x6c];
				m_restartPosition = record->m_position;
				Vector3 direction = record->m_direction;
				if (m_forward == 0) {
					direction.m_x = -direction.m_x;
					direction.m_y = -direction.m_y;
					direction.m_z = -direction.m_z;
				}
				Vector3 up;
				Vector3 origin;
				SetVector(&up, 0.0f, 1.0f, 0.0f);
				SetVector(&origin, 0.0f, 0.0f, 0.0f);
				m_restartOrientation.LookAt(&direction, &origin, &up, 0);
			}
			m_restartSaveTime = 2.0f;
		}
	}

	m_frame++;
	if ((m_frame & 1) != 0) {
		PhysicalLifecycleState* body = GetObjectBody(m_mobile);
		Vector3 heading;
		GetRotationColumn(GetBodyRotation(body), 2, &heading);
		m_velocityDirection = GetObjectBody(m_mobile)->m_linearVelocity;
		if (LengthSquared(&m_velocityDirection) < 0.0001f) {
			m_speed = 0.0f;
		}
		else {
			m_speed = m_velocityDirection.Normalize();
			heading = m_velocityDirection;
		}
		if (m_supervisor->m_sectionCount > 0 && m_section != NULL) {
			m_previousSection = m_section;
			m_previousRecord = m_unk0x6c;
			m_supervisor->AdvanceAIRoutePosition(
				&m_section,
				(LegoS32*) &m_unk0x6c,
				GetObjectPosition(m_mobile),
				&heading,
				m_forward,
				m_takeMarked,
				m_rival
			);
		}
	}
	if (m_frame == 25) {
		m_frame = 0;
	}

	if (m_supervisor->m_sectionCount > 0 && m_section != NULL) {
		LegoFloat floor = GetSectionFloor(m_section);
		if (GetObjectPosition(m_mobile)->m_y < floor) {
			m_previousSection = m_section;
			m_previousRecord = m_unk0x6c;
			m_supervisor->FindAIRoutePosition(&m_section, (LegoS32*) &m_unk0x6c, GetObjectPosition(m_mobile));
			floor = GetSectionFloor(m_section);
			if (floor - 100.0f > GetObjectPosition(m_mobile)->m_y) {
				DecompThiscallVoid(&GetCarAIDispatch(this)->m_restart, this);
			}
		}
	}

	if (GetGameControllerSession()->m_mode == 3 || notComputer) {
		return 1;
	}

	if (m_frame == 1) {
		GatherAIObjectNeighbours(this, NULL);
	}
	if (m_frame == 9) {
		if (g_gameController.m_state == 4) {
			CheckDirection(m_directionCheckTime);
		}
		m_directionCheckTime = 0.0f;
	}
	if (m_frame == 17) {
		if (GetObjectKind(m_mobile) == 3 && m_busy == 0) {
			GameObject* weapon = GetWeaponsManager()->FindRacerWeapon(((LegoCar*) m_mobile)->m_racer);
			if (weapon != NULL) {
				UseWeapon(weapon);
			}
			UpdatePower();
		}
		if (GetObjectKind(m_mobile) != 3) {
			m_takeMarked = 1;
		}
		else {
			LegoCar* car = (LegoCar*) m_mobile;
			if (m_traitSteering * 0.5f > car->m_health / car->m_maxHealth) {
				m_takeMarked = 1;
			}
			else {
				m_takeMarked = 0;
			}
		}
		if (m_busy == 0) {
			ChooseTarget();
		}
		else {
			CheckTarget();
		}
	}

	switch (m_state) {
	case e_stateSwerving:
	case e_stateTurning:
		m_timer -= p_elapsed;
		if (m_timer < 0.0f) {
			m_state = e_stateDriving;
			m_busy = 0;
		}
		break;
	case e_stateChasing:
		ChaseTarget(p_elapsed);
		break;
	case e_stateReversing:
		m_timer -= p_elapsed;
		if (m_timer < 0.0f) {
			m_stuckTime = 4.0f + 1.0f;
			if (IsResetAfterReversingTrack()) {
				ResetToRoute();
			}
		}
		break;
	case e_stateRecovering:
		ReturnToRoute();
		break;
	case e_stateParking:
		Park(p_elapsed);
		break;
	case e_stateSwervingThenParking:
		m_timer -= p_elapsed;
		if (m_timer < 0.0f) {
			m_state = e_stateParking;
		}
		break;
	}

	if (m_reverseCount >= 2) {
		ResetToRoute();
		m_reverseCount = 0;
	}
	if (m_state == e_stateReversing) {
		m_stuckTime += p_elapsed;
	}

	if (m_state == e_stateStarting) {
		m_timer -= p_elapsed;
		if (m_timer < 0.0f) {
			m_state = e_stateDriving;
			m_busy = 0;
			Steer(p_elapsed);
		}
	}
	else if (m_stuckTime > 4.0f) {
		if (m_state == e_stateReversing) {
			// Backed out: brake and reverse a little longer to turn.
			GetControl()->m_axes[0] = 0;
			Buttons() &= ~e_buttonAccelerate;
			Buttons() &= ~e_buttonBrake;
			Buttons() |= e_buttonReverse;
			m_reverseCount++;
			m_state = e_stateTurning;
			m_timer = 0.6f;
			m_busy = 1;
			m_stuckTime = 0.0f;
		}
		else if (m_state == e_stateTurning) {
			ResetToRoute();
		}
		else {
			GetControl()->m_axes[0] = 0;
			Buttons() |= e_buttonBrake;
			Buttons() &= ~e_buttonAccelerate;
			Buttons() |= e_buttonReverse;
			m_state = e_stateReversing;
			m_timer = 1.0f;
			m_busy = 1;
			m_stuckTime = 0.0f;
		}
	}
	else {
		Steer(p_elapsed);
	}

	// Count the time spent on the same route point.
	if (m_state != e_stateStarting && m_state != e_stateRecovering && m_supervisor->m_sectionCount > 0 &&
		m_section != NULL) {
		if (m_previousSection == m_section && m_previousRecord == (LegoS32) m_unk0x6c) {
			m_stuckTime += p_elapsed;
		}
		else {
			m_stuckTime = 0.0f;
		}
	}

	// Fire a weapon held for ten seconds.
	if (GetWeaponsManager()->FindRacerWeapon(((LegoCar*) m_mobile)->m_racer) != NULL && m_fireTime <= 0.0f) {
		m_weaponHeldTime += p_elapsed;
	}
	else {
		m_weaponHeldTime = 0.0f;
	}
	if (m_weaponHeldTime > 10.0f) {
		m_weaponHeldTime = 0.0f;
		m_fireTime = g_carAIFireDelay;
		Buttons() |= e_buttonFire;
	}
	if (m_fireTime > 0.0f) {
		m_fireTime -= p_elapsed;
	}
	else {
		Buttons() &= ~e_buttonFire;
	}

	// After the last lap: no power and no weapons.
	if (g_gameController.m_state == 4) {
		CheckPointSupervisor* checkPoints = ((RaceManager*) g_gameController.m_raceManager)->m_checkPoints;
		if (checkPoints != NULL) {
			CheckPointRacer* progress = FindMobileProgress(checkPoints, m_mobile);
			if (progress != NULL && progress->m_lap > progress->m_lapLimit) {
				m_hasCheckPointRestart = 0;
				Buttons() &= ~e_buttonPower;
				Buttons() &= ~e_buttonFire;
			}
		}
	}

	LegoRacer* racer = GetMobileRacer(m_mobile);
	if (((racer->m_racerFlags & 1) == 1 && m_state != e_stateStarting) || g_unk0x00572f94 != 0) {
		control->m_axes[0] = 0;
		control->m_axes[1] = 0;
		control->m_buttons[0] = 0;
		control->m_buttons[1] = 0;
	}
	return 1;
}

static LegoU32 __fastcall UpdateCarAIObject(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	return ((CarAIObject*) p_object)->Update(p_elapsed);
}

// Steers towards the route direction (or m_steerDirection outside the
// driving state). While driving it also keeps the lane (the signed share of
// the route's half width, smoothed towards m_targetLane), brakes when about
// to leave the track, and holds the speed band of the route point (its +0x20
// word is a percentage; lower means faster). After 1.5 s off the track it
// switches to recovering.
// STUB: LEGORACERS2 0x00456a00
void CarAIObject::Steer(LegoFloat p_elapsed)
{
	LegoFloat distance;
	LegoFloat brakeSpeed;
	LegoFloat coastSpeed;
	const AIRouteRecord* record = NULL;
	if (m_supervisor->m_sectionCount > 0 && m_section != NULL) {
		record = &m_section->m_records[m_unk0x6c];
	}

	Vector3 target;
	if (m_state == e_stateDriving) {
		Vector3 heading;
		if (m_velocityDirection.m_x == 0.0f && !m_velocityDirection.m_z) {
			GetRotationColumn(GetObjectRotation(m_mobile), 2, &heading);
		}
		else {
			heading = m_velocityDirection;
		}
		if (m_supervisor->m_sectionCount > 0 && m_section != NULL) {
			m_supervisor->GetAIRouteDirection(
				&m_section,
				(const LegoS32*) &m_unk0x6c,
				GetObjectPosition(m_mobile),
				m_forward,
				&target,
				m_takeMarked,
				heading
			);
		}
		else {
			target = m_steerDirection;
		}
	}
	else {
		target = m_steerDirection;
	}

	Vector3 axis;
	GetRotationColumn(GetObjectRotation(m_mobile), 2, &axis);
	if (LengthSquared(&target) < 0.001f) {
		SetVector(&target, 0.0f, 0.0f, 1.0f);
	}
	if (LengthSquared(&axis) < 0.001f) {
		SetVector(&axis, 0.0f, 0.0f, 1.0f);
	}
	axis.Normalize();
	target.Normalize();
	LegoFloat cosine = target.m_y * axis.m_y + (target.m_x * axis.m_x + target.m_z * axis.m_z);
	if (cosine > 1.0f) {
		cosine = 1.0f;
	}
	else if (cosine < -1.0f) {
		cosine = -1.0f;
	}
	LegoFloat steer = (LegoFloat) sqrt(1.0f - cosine);

	GetRotationColumn(GetObjectRotation(m_mobile), 0, &axis);
	if (LengthSquared(&axis) < 0.001f) {
		SetVector(&axis, 1.0f, 0.0f, 0.0f);
	}
	axis.Normalize();
	LegoFloat side = target.m_x * axis.m_x + target.m_z * axis.m_z + target.m_y * axis.m_y;
	if (steer < 0.2f) {
		m_straightTime += p_elapsed;
	}
	else {
		m_straightTime = 0.0f;
	}
	if (side < 0.0f) {
		steer = -steer;
	}

	if (m_state == e_stateDriving && record != NULL) {
		const Vector3* position = GetObjectPosition(m_mobile);
		Vector3 toPoint;
		toPoint.m_x = record->m_position.m_x - position->m_x;
		toPoint.m_y = record->m_position.m_y - position->m_y;
		toPoint.m_z = record->m_position.m_z - position->m_z;

		Vector3 up;
		GetRotationColumn(GetObjectRotation(m_mobile), 1, &up);
		Vector3 direction = record->m_direction;
		if (m_forward == 0) {
			direction.m_x = -direction.m_x;
			direction.m_z = -direction.m_z;
		}
		Vector3 lateral;
		lateral.m_x = up.m_y * direction.m_z - direction.m_y * up.m_z;
		lateral.m_y = up.m_z * direction.m_x - up.m_x * direction.m_z;
		lateral.m_z = direction.m_y * up.m_x - up.m_y * direction.m_x;
		if (LengthSquared(&lateral) < 0.001f) {
			SetVector(&lateral, 0.0f, 1.0f, 0.0f);
		}
		else {
			lateral.Normalize();
		}

		LegoFloat offset = toPoint.m_y * lateral.m_y + (lateral.m_x * toPoint.m_x + lateral.m_z * toPoint.m_z);
		LegoFloat widthA = record->m_widthA;
		LegoFloat widthB = record->m_widthB;
		if (offset >= 0.0f) {
			distance = offset;
			if (m_forward == 0) {
				m_laneOffset = offset / widthB;
			}
			else {
				m_laneOffset = offset / widthA;
			}
		}
		else {
			distance = -offset;
			if (m_forward != 0) {
				m_laneOffset = offset / widthB;
			}
			else {
				m_laneOffset = offset / widthA;
			}
		}
		if (m_lane > 5.0f) {
			m_safePosition = *GetObjectPosition(m_mobile);
			m_lane = m_laneOffset;
		}
		steer = steer - (m_lane - m_laneOffset) * 0.6f;
		UpdateLane();

		LegoFloat absoluteOffset = m_laneOffset;
		if (absoluteOffset < 0.0f) {
			absoluteOffset = -absoluteOffset;
		}
		if (distance < 10.0f && absoluteOffset > 0.9f && m_speed > g_carAICoastFloor) {
			Buttons() |= e_buttonBrake;
			steer = (m_traitSteering + 1.0f) * steer;
			m_timer += p_elapsed;
		}
		else if (absoluteOffset > 1.0f) {
			Buttons() &= ~e_buttonAccelerate;
			steer = (m_traitSteering + 1.0f) * steer;
			m_timer += p_elapsed;
		}
		else {
			Buttons() &= ~e_buttonBrake;
			Buttons() |= e_buttonAccelerate;
			Buttons() &= ~e_buttonReverse;
			m_timer = 0.0f;
		}
		if (absoluteOffset > 0.5f) {
			m_straightTime = 0.0f;
		}

		// The speed band: a route point with share 0 has none.
		LegoU16 share = (LegoU16) record->m_unk0x20;
		LegoFloat scale = share * 0.01f;
		if (GetObjectKind(m_mobile) == 3) {
			LegoRacer* racer = (LegoRacer*) ((LegoCar*) m_mobile)->m_racer;
			scale *= *(LegoFloat*) &racer->m_unk0x7c + 1.0f;
		}
		LegoFloat slowness = 1.0f - scale;
		if (GetGameControllerSession()->m_selectedMode == 1) {
			coastSpeed = (g_carAITopSpeed - g_carAIEasyCoastFloor) * slowness + g_carAIEasyCoastFloor;
			brakeSpeed = (g_carAITopSpeed - g_carAIEasyBrakeFloor) * slowness + g_carAIEasyBrakeFloor;
		}
		else {
			coastSpeed = (g_carAITopSpeed - g_carAICoastFloor) * slowness + g_carAICoastFloor;
			brakeSpeed = (g_carAITopSpeed - g_carAIBrakeFloor) * slowness + g_carAIBrakeFloor;
		}
		if (share > 0) {
			if (share > 50) {
				m_straightTime = 0.0f;
			}
			if (brakeSpeed < m_speed) {
				Buttons() |= e_buttonBrake;
			}
			else if (coastSpeed < m_speed) {
				Buttons() &= ~e_buttonAccelerate;
			}
		}
		if (GetObjectKind(m_mobile) == 3 && coastSpeed < m_speed && ((LegoCar*) m_mobile)->m_maxRearSlip > 4.0f) {
			Buttons() &= ~e_buttonAccelerate;
		}
		if ((Buttons() & e_buttonPower) == 0 && m_speed > m_topSpeed) {
			Buttons() &= ~e_buttonAccelerate;
		}

		if (m_timer > 1.5f) {
			m_previousSection = m_section;
			m_previousRecord = m_unk0x6c;
			m_supervisor->FindAIRoutePosition(&m_section, (LegoS32*) &m_unk0x6c, GetObjectPosition(m_mobile));
			m_state = e_stateRecovering;
		}
	}

	if (GetObjectKind(m_mobile) != 3) {
		if (steer > 0.1f) {
			steer = 1.0f;
		}
		else if (steer < -0.1f) {
			steer = -1.0f;
		}
		Buttons() &= ~e_buttonBrake;
		Buttons() |= e_buttonAccelerate;
		m_targetLane = 0.0f;
	}
	SetSteering(GetControl(), steer);
}

// GLOBAL: LEGORACERS2 0x00532090
extern const LegoFloat g_carAICoastFloor = 20.0f;
// GLOBAL: LEGORACERS2 0x00532094
extern const LegoFloat g_carAIBrakeFloor = 35.0f;
// GLOBAL: LEGORACERS2 0x00532098
extern const LegoFloat g_carAIEasyCoastFloor = 15.0f;
// GLOBAL: LEGORACERS2 0x0053209c
extern const LegoFloat g_carAIEasyBrakeFloor = 25.0f;
// GLOBAL: LEGORACERS2 0x005320a0
extern const LegoFloat g_carAITopSpeed = 60.0f;

// Moves the smoothed lane 5% of the way to the target lane, unless a car
// beside the mobile (within 6 units) is on the side the lane would move to.
// STUB: LEGORACERS2 0x00457260
void CarAIObject::UpdateLane()
{
	LegoBool32 blocked = FALSE;
	if (m_targetLane > 0.9f) {
		m_targetLane = 0.9f;
	}
	else if (-0.9f > m_targetLane) {
		m_targetLane = -0.9f;
	}

	LegoFloat difference = m_targetLane - m_lane;
	if (difference > 0.05f || difference < -0.05f) {
		LegoBool32 towardsRight = m_targetLane < m_lane;
		Vector3 forward;
		Vector3 up;
		GetRotationColumn(GetObjectRotation(m_mobile), 2, &forward);
		GetRotationColumn(GetObjectRotation(m_mobile), 1, &up);
		if (m_neighbourCount > 0) {
			for (LegoS32 index = 0; index < m_neighbourCount; index++) {
				if (blocked) {
					return;
				}
				PhysicalLifecycleState* body = m_neighbours[index].m_body;
				if (GetObjectKind(body->m_base.m_owner) == 3 &&
					m_neighbours[index].m_distance < g_carAILaneBlockDistanceSquared) {
					const Vector3* position = GetBodyPosition(body);
					Vector3 toNeighbour = *position;
					const Vector3* own = GetObjectPosition(m_mobile);
					toNeighbour.m_x -= own->m_x;
					toNeighbour.m_y -= own->m_y;
					toNeighbour.m_z -= own->m_z;
					LegoS32 direction =
						DecompThiscallFunction(&ClassifyAIObjectDirection, this, &forward, &toNeighbour, &up);
					if (towardsRight) {
						if (direction == 3) {
							blocked = TRUE;
						}
					}
					else if (direction == 1) {
						blocked = TRUE;
					}
				}
			}
			if (blocked) {
				return;
			}
		}
	}
	m_lane = m_lane - (m_lane - m_targetLane) * 0.05f;
}

// The recovering state: drive at the current route point, blending in the
// route direction as the car gets close; within the point's narrower half
// width it is driving again.
// STUB: LEGORACERS2 0x00457430
void CarAIObject::ReturnToRoute()
{
	m_stuckTime += g_currentSimulationStep * 0.3f;
	if (m_supervisor->m_sectionCount > 0 && m_section != NULL) {
		const AIRouteRecord* record = &m_section->m_records[m_unk0x6c];
		m_steerDirection = record->m_position;
		const Vector3* position = GetObjectPosition(m_mobile);
		m_steerDirection.m_x -= position->m_x;
		m_steerDirection.m_y -= position->m_y;
		m_steerDirection.m_z -= position->m_z;
		if (LengthSquared(&m_steerDirection) < 0.001f) {
			SetVector(&m_steerDirection, 0.0f, 0.0f, 1.0f);
		}
		LegoFloat distance = m_steerDirection.Normalize();
		LegoFloat width = record->m_widthB > record->m_widthA ? record->m_widthA : record->m_widthB;
		if (distance < width) {
			m_state = e_stateDriving;
			m_stuckTime = 0.0f;
		}
		else if (width * 4.0f > distance) {
			LegoFloat blend = (distance - width) / (width * 3.0f);
			Vector3 forward;
			GetRotationColumn(GetObjectRotation(m_mobile), 2, &forward);
			Vector3 direction;
			m_supervisor->GetAIRouteDirection(
				&m_section,
				(const LegoS32*) &m_unk0x6c,
				GetObjectPosition(m_mobile),
				m_forward,
				&direction,
				FALSE,
				forward
			);
			LegoFloat keep = 1.0f - blend;
			direction.m_x *= keep;
			direction.m_y *= keep;
			direction.m_z *= keep;
			m_steerDirection.m_x = blend * m_steerDirection.m_x + direction.m_x;
			m_steerDirection.m_y = blend * m_steerDirection.m_y + direction.m_y;
			m_steerDirection.m_z = blend * m_steerDirection.m_z + direction.m_z;
		}
	}
	Buttons() |= e_buttonAccelerate;
	Buttons() &= ~e_buttonBrake;
	Buttons() &= ~e_buttonReverse;
}

// The chasing state: drive at m_target until the timer runs out (it only
// runs while the target gets away, or always when firing on arrival).
// STUB: LEGORACERS2 0x00457670
void CarAIObject::ChaseTarget(LegoFloat p_elapsed)
{
	m_steerDirection = *GetBodyPosition(m_target);
	const Vector3* position = GetObjectPosition(m_mobile);
	m_steerDirection.m_x -= position->m_x;
	m_steerDirection.m_y -= position->m_y;
	m_steerDirection.m_z -= position->m_z;
	if (LengthSquared(&m_steerDirection) < 0.001f) {
		SetVector(&m_steerDirection, 0.0f, 0.0f, 1.0f);
	}
	LegoFloat distance = m_steerDirection.Normalize();
	if (distance > m_targetDistance || m_fireWhenCaught != 0) {
		m_timer -= p_elapsed;
	}
	m_targetDistance = distance;
	if (m_timer < 0.0f) {
		m_state = e_stateDriving;
		m_busy = 0;
		if (m_fireWhenCaught != 0) {
			Buttons() |= e_buttonFire;
			m_fireTime = g_carAIFireDelay;
			m_fireWhenCaught = 0;
		}
	}
	Buttons() |= e_buttonAccelerate;
	Buttons() &= ~e_buttonBrake;
	Buttons() &= ~e_buttonReverse;
}

// Sorts the neighbours by how far ahead they are, then reacts to the first
// one, by kind in the order of g_carAITargetKinds, whose reaction succeeds.
// A newly chosen car becomes the route rival when the driver is aggressive.
// STUB: LEGORACERS2 0x004577b0
void CarAIObject::ChooseTarget()
{
	if (GetObjectKind(m_mobile) != 3 || m_neighbourCount == 0) {
		return;
	}
	if (m_neighbourCount > 1) {
		m_overtaking = 0;
		LegoBool32 swapped;
		do {
			swapped = FALSE;
			for (LegoS32 pair = 0; pair < m_neighbourCount - 1; pair++) {
				if (m_neighbours[pair].m_alignment < m_neighbours[pair + 1].m_alignment) {
					AIObjectNeighbour swap = m_neighbours[pair + 1];
					m_neighbours[pair + 1] = m_neighbours[pair];
					m_neighbours[pair] = swap;
					swapped = TRUE;
				}
			}
		} while (swapped);
	}

	PhysicalLifecycleState* previous = m_target;
	LegoS32 chosen = -1;
	LegoBool32 found = FALSE;
	const LegoS32* kind;
	for (kind = g_carAITargetKinds; kind < g_carAITargetKinds + 6; kind++) {
		found = FALSE;
		for (LegoS32 index = 0; index < m_neighbourCount; index++) {
			AIObjectNeighbour* neighbour = &m_neighbours[index];
			m_target = neighbour->m_body;
			LegoS32 targetKind = (LegoS8) (m_target->m_base.m_owner->m_flags >> 13);
			if (targetKind == *kind) {
				switch (targetKind) {
				case 0:
					if (m_neighbourRangeSquared * 0.5f > neighbour->m_distance) {
						found = SwerveAroundTarget();
					}
					break;
				case 2:
					if (neighbour->m_alignment > g_carAIAheadCosine) {
						found = CollectTarget();
					}
					break;
				case 3:
					if (m_neighbourRangeSquared * 0.5f > neighbour->m_distance) {
						found = OvertakeTarget();
					}
					break;
				case 4:
					if (CarAIRandom() < m_traitAggression && m_neighbourRangeSquared * 0.5f > neighbour->m_distance) {
						found = SwerveAroundTarget();
					}
					break;
				case 5:
					if (m_neighbourRangeSquared * 0.5f > neighbour->m_distance) {
						found = PassTarget();
					}
					break;
				case 6:
					if (m_state == e_stateParking && m_neighbourRangeSquared * 0.5f > neighbour->m_distance) {
						SwerveAroundTarget();
					}
					found = FALSE;
					break;
				default:
					found = FALSE;
					break;
				}
			}
			if (found) {
				chosen = index;
				break;
			}
		}
		if (found) {
			break;
		}
	}

	if (!found) {
		m_target = previous;
		return;
	}
	if (m_target != previous) {
		m_rival = NULL;
		if (GetObjectKind(m_neighbours[chosen].m_body->m_base.m_owner) == 3 && CarAIRandom() < m_traitAggression) {
			m_rival = m_target->m_base.m_owner;
		}
	}
}

// Swerves past m_target (not below 10 units of speed, and only when it is on
// the car's path): turns the route direction by up to 50 degrees away from
// it, more the closer it is to the middle of the path, braking at speed.
// STUB: LEGORACERS2 0x00457ab0
LegoBool32 CarAIObject::SwerveAroundTarget()
{
	if (m_speed < 10.0f) {
		return FALSE;
	}
	Vector3 targetPosition = *GetBodyPosition(m_target);
	LegoFloat offset =
		GetAIObjectPathOffset(&targetPosition, m_target->m_base.m_owner->m_unk0x50);
	if (offset > 1.0f) {
		return FALSE;
	}
	LegoFloat closeness = 1.0f - offset;

	Vector3 toTarget = *GetBodyPosition(m_target);
	const Vector3* position = GetObjectPosition(m_mobile);
	toTarget.m_x -= position->m_x;
	toTarget.m_y -= position->m_y;
	toTarget.m_z -= position->m_z;
	Vector3 forward;
	GetRotationColumn(GetObjectRotation(m_mobile), 2, &forward);
	Vector3 direction;
	if (m_state == e_stateDriving && m_supervisor->m_sectionCount > 0 && m_section != NULL) {
		m_supervisor->GetAIRouteDirection(
			&m_section,
			(const LegoS32*) &m_unk0x6c,
			GetObjectPosition(m_mobile),
			m_forward,
			&direction,
			FALSE,
			forward
		);
	}
	else {
		direction = forward;
	}

	// The horizontal perpendicular of the direction to the target (up x it).
	Vector3 up;
	SetVector(&up, 0.0f, 1.0f, 0.0f);
	Vector3 lateral;
	lateral.m_x = toTarget.m_z - 0.0f;
	lateral.m_y = 0.0f;
	lateral.m_z = 0.0f - toTarget.m_x;
	if (LengthSquared(&lateral) < 0.001f) {
		SetVector(&lateral, 0.0f, 1.0f, 0.0f);
	}
	else {
		lateral.Normalize();
	}
	// Retail multiplies pi / 180 at run time, then by the angle.
	LegoFloat angle = KeepFloatOrder(g_pi * (1.0f / 180.0f)) * 50.0f;
	if (lateral.m_z * direction.m_z + lateral.m_y * direction.m_y + lateral.m_x * direction.m_x < 0.0f) {
		angle = -angle;
	}
	RotateVectorAboutAxis(&direction, &up, (KeepFloatOrder(closeness * 0.5f) + 0.5f) * angle, FALSE);
	m_steerDirection = direction;
	m_state = m_state != e_stateParking ? e_stateSwerving : e_stateSwervingThenParking;
	m_timer = 0.21f;
	Buttons() |= e_buttonAccelerate;
	Buttons() &= ~e_buttonBrake;
	Buttons() &= ~e_buttonReverse;
	if (m_speed > g_carAIBrakeFloor) {
		if (closeness > 0.5f) {
			Buttons() &= ~e_buttonAccelerate;
		}
		if (closeness > 0.8f) {
			Buttons() |= e_buttonBrake;
		}
	}
	return TRUE;
}

// A car on the path ahead (only while the lane is settled, and for a car
// only when the other racer is in play): swerve past it when closing fast,
// or pick a side lane when following it slowly. Patient drivers often do
// neither.
// STUB: LEGORACERS2 0x00457dd0
LegoBool32 CarAIObject::OvertakeTarget()
{
	LegoBool32 result = FALSE;
	LegoFloat difference = m_targetLane - m_lane;
	if (difference > 0.05f) {
		return FALSE;
	}
	if (difference < -0.05f) {
		return FALSE;
	}
	GameObject* other = m_target->m_base.m_owner;
	if (GetObjectKind(m_mobile) == 3 && ((LegoRacer*) ((LegoCar*) other)->m_racer)->m_unk0x80 == 0) {
		return FALSE;
	}

	Vector3 targetPosition = *GetBodyPosition(m_target);
	LegoFloat offset = GetAIObjectPathOffset(&targetPosition, GetOwnerCollisionRadius(m_target->m_base.m_owner));
	m_velocityDirection = GetObjectBody(m_mobile)->m_linearVelocity;
	Vector3 velocity = GetObjectBody(m_mobile)->m_linearVelocity;
	if (LengthSquared(&velocity) > 0.001f) {
		velocity.Normalize();
	}
	Vector3 targetVelocity = GetObjectBody(m_target->m_base.m_owner)->m_linearVelocity;
	LegoFloat closing = m_speed - (velocity.m_y * targetVelocity.m_y + targetVelocity.m_z * velocity.m_z +
								   velocity.m_x * targetVelocity.m_x);
	if (LengthSquared(&targetVelocity) >= 0.001f) {
		targetVelocity.Normalize();
	}

	if (offset < 1.0) {
		LegoFloat distance;
		const Vector3* position = GetObjectPosition(m_mobile);
		Vector3 toTarget;
		toTarget.m_x = targetPosition.m_x - position->m_x;
		toTarget.m_y = targetPosition.m_y - position->m_y;
		toTarget.m_z = targetPosition.m_z - position->m_z;
		distance = toTarget.Normalize();
		if (CarAIRandom() < m_traitPatience) {
			return result;
		}
		if ((closing > 26.0f && distance < 20.0f) || (closing > 10.0f && distance < 5.0f)) {
			result = SwerveAroundTarget();
			if (result) {
				m_overtaking = 1;
			}
			return result;
		}
		if (closing > 0.0f && closing < 10.0f && distance < g_carAILaneBlockDistance) {
			if (m_targetLane > 0.05f) {
				m_targetLane = 0.3f;
			}
			else if (m_targetLane < -0.05f) {
				m_targetLane = -0.3f;
			}
			else if (CarAIRandom() > 0.5f) {
				m_targetLane = 0.3f;
			}
			else {
				m_targetLane = -0.3f;
			}
		}
		return result;
	}
	m_targetLane = 0.0f;
	return result;
}

// An object of kind 5 straight ahead and facing the car (head-on in the
// car's route sense) that is on the path: centre the lane and count as
// overtaking.
// STUB: LEGORACERS2 0x00458160
LegoBool32 CarAIObject::PassTarget()
{
	LegoBool32 result = FALSE;
	Vector3 forward;
	Vector3 up;
	GetRotationColumn(GetObjectRotation(m_mobile), 2, &forward);
	GetRotationColumn(GetObjectRotation(m_mobile), 1, &up);
	Vector3 toTarget = *GetBodyPosition(m_target);
	const Vector3* position = GetObjectPosition(m_mobile);
	toTarget.m_x -= position->m_x;
	toTarget.m_y -= position->m_y;
	toTarget.m_z -= position->m_z;
	if (DecompThiscallFunction(&ClassifyAIObjectDirection, this, &forward, &toTarget, &up) != 0) {
		return result;
	}

	Vector3 targetForward;
	GetRotationColumn(GetBodyRotation(m_target), 2, &targetForward);
	GetRotationColumn(GetBodyRotation(m_target), 1, &up);
	if (m_forward != 0) {
		targetForward.m_x = -targetForward.m_x;
		targetForward.m_y = -targetForward.m_y;
		targetForward.m_z = -targetForward.m_z;
	}
	Vector3 back;
	back.m_x = -toTarget.m_x;
	back.m_y = -toTarget.m_y;
	back.m_z = -toTarget.m_z;
	if (DecompThiscallFunction(&ClassifyAIObjectDirection, this, &targetForward, &back, &up) != 0) {
		return result;
	}

	Vector3 targetPosition = *GetBodyPosition(m_target);
	LegoFloat offset = GetAIObjectPathOffset(&targetPosition, GetOwnerCollisionRadius(m_target->m_base.m_owner));
	if (offset <= 1.0f && offset < 0.8f) {
		return FALSE;
	}
	result = TRUE;
	m_targetLane = 0.0f;
	m_overtaking = result;
	return result;
}

// A pickup (kind 2) ahead on the route while the racer holds no weapon: aim
// the lane at the route point nearest to it.
// STUB: LEGORACERS2 0x00458340
LegoBool32 CarAIObject::CollectTarget()
{
	if (GetWeaponsManager()->FindRacerWeapon(((LegoCar*) m_mobile)->m_racer) != NULL) {
		return FALSE;
	}
	AISection* section = m_section;
	LegoS32 record = m_unk0x6c;
	LegoBool32 result = FALSE;
	Vector3 targetPosition = *GetBodyPosition(m_target);
	m_supervisor->FindAIRoutePosition(&section, &record, &targetPosition);
	if (m_supervisor->IsRoutePositionAhead(m_section, m_unk0x6c, section, record, m_forward, TRUE) == 0) {
		return result;
	}

	const AIRouteRecord* point = &section->m_records[record];
	// Retail leaves the height difference out (the lateral axis is flat).
	LegoFloat toPointX = point->m_position.m_x - targetPosition.m_x;
	LegoFloat toPointZ = point->m_position.m_z - targetPosition.m_z;
	Vector3 direction = point->m_direction;
	if (m_forward == 0) {
		direction.m_x = -direction.m_x;
		direction.m_z = -direction.m_z;
	}
	Vector3 lateral;
	lateral.m_x = direction.m_z - 0.0f;
	lateral.m_y = 0.0f;
	lateral.m_z = 0.0f - direction.m_x;
	if (LengthSquared(&lateral) < 0.001f) {
		SetVector(&lateral, 0.0f, 1.0f, 0.0f);
	}
	else {
		lateral.Normalize();
	}
	LegoFloat offset = lateral.m_z * toPointZ + lateral.m_x * toPointX;
	LegoFloat widthA = point->m_widthA;
	LegoFloat widthB = point->m_widthB;
	if (offset >= 0.0f) {
		m_targetLane = m_forward == 0 ? offset / widthB : offset / widthA;
	}
	else {
		m_targetLane = m_forward == 0 ? offset / widthA : offset / widthB;
	}
	result = TRUE;
	m_busy = result;
	return result;
}

// In a race between start and finish (race manager states 2 to 6), moves the
// restart point to the current route point (2 up, facing along the route)
// and restarts there.
// FUNCTION: LEGORACERS2 0x00458540
void CarAIObject::ResetToRoute()
{
	LegoU32 raceState = ((RaceManager*) g_gameController.m_raceManager)->m_state;
	if (g_gameController.m_state != 4 || m_supervisor->m_sectionCount <= 0 || m_section == NULL) {
		return;
	}
	if ((LegoS32) raceState < 2 || (LegoS32) raceState > 6) {
		return;
	}
	const AIRouteRecord* record = &m_section->m_records[m_unk0x6c];
	m_restartPosition = record->m_position;
	m_restartPosition.m_y += 2.0f;
	Vector3 direction = record->m_direction;
	if (m_forward == 0) {
		direction.m_x = -direction.m_x;
		direction.m_y = -direction.m_y;
		direction.m_z = -direction.m_z;
	}
	Vector3 up;
	Vector3 origin;
	SetVector(&up, 0.0f, 1.0f, 0.0f);
	SetVector(&origin, 0.0f, 0.0f, 0.0f);
	m_restartOrientation.LookAt(&direction, &origin, &up, 0);
	m_restartOnRoute = 1;
	DecompThiscallVoid(&GetCarAIDispatch(this)->m_restart, this);
	m_state = e_stateDriving;
	m_stuckTime = 0.0f;
}

// True in session mode 6 (selected modes 2 and 4) on track 5, where a car
// that has backed out is put back on the route instead.
// FUNCTION: LEGORACERS2 0x00458680
LegoBool32 CarAIObject::IsResetAfterReversingTrack()
{
	GameControllerSession* session = GetGameControllerSession();
	if (session->m_mode != 6) {
		return FALSE;
	}
	if (session->m_selectedMode != 2 && session->m_selectedMode != 4) {
		return FALSE;
	}
	return session->m_track == 5;
}

// Slot +0x60: puts the mobile back at the restart point (in a race the last
// checkpoint's when the racer recorded one), pushed out to the mobile's
// radius, moved to the last safe place when inside a kill zone, and lifted 2
// unless it is a checkpoint point. The car is stunned for four simulation
// steps and its chassis repaired; the racer's camera is told to cut.
// Retail 0x004586b0 (inside the inventory entry at 0x00458680).
void CarAIObject::Restart()
{
	Vector3 position;
	Quaternion orientation;
	if (g_gameController.m_state == 4 && m_restartOnRoute == 0) {
		if (m_hasCheckPointRestart != 0) {
			position = m_checkPointPosition;
			orientation = m_checkPointOrientation;
		}
		else {
			position = m_restartPosition;
			orientation = m_restartOrientation;
		}
	}
	else {
		m_restartOnRoute = 0;
		position = m_restartPosition;
		orientation = m_restartOrientation;
	}

	LegoFloat radius = m_mobile->m_unk0x50;
	const Vector3* current = GetObjectPosition(m_mobile);
	Vector3 offset;
	offset.m_x = position.m_x - current->m_x;
	offset.m_y = position.m_y - current->m_y;
	offset.m_z = position.m_z - current->m_z;
	LegoFloat distanceSquared = offset.Dot(&offset);
	if (radius < 100.0f && distanceSquared < radius * radius) {
		current = GetObjectPosition(m_mobile);
		offset.m_x = position.m_x - current->m_x;
		offset.m_y = position.m_y - current->m_y;
		offset.m_z = position.m_z - current->m_z;
		offset.Normalize();
		position.m_x += offset.m_x * radius;
		position.m_y += offset.m_y * radius;
		position.m_z += offset.m_z * radius;
	}

	KillSphereSupervisor* killZones = (KillSphereSupervisor*) g_gameController.m_killSphereSupervisor;
	if (killZones != NULL && killZones->Contains(&position)) {
		position = m_safePosition;
	}
	if (m_hasCheckPointRestart == 0) {
		position.m_y += 2.0f;
		if (killZones != NULL && killZones->Contains(&position)) {
			position.m_y -= 2.0f;
		}
	}

	typedef void(__fastcall * SetBodyPosition)(PhysicalLifecycleState*, void*, const Vector3*);
	typedef void(__fastcall * SetBodyOrientation)(PhysicalLifecycleState*, void*, const Quaternion*);
	typedef void(__fastcall * BodyAction)(PhysicalLifecycleState*, void*);
	typedef void(__fastcall * CarStun)(GameObject*, void*, LegoFloat);

	GameObject* mobile = m_mobile;
	PhysicalLifecycleState* body = GetObjectBody(mobile);
	const LegoU8* bodySlots = (const LegoU8*) body->m_base.m_vtable;
	LegoRacer* racer;
	if (GetObjectKind(mobile) != 3) {
		DecompThiscallVoid((const SetBodyPosition*) (bodySlots + 0x20), body, &position);
		DecompThiscallVoid((const SetBodyOrientation*) (bodySlots + 0x24), body, &orientation);
		DecompThiscallVoid((const BodyAction*) (bodySlots + 0x4c), body);
		racer = GetMobileRacer(m_mobile);
	}
	else {
		LegoCar* car = (LegoCar*) mobile;
		racer = (LegoRacer*) car->m_racer;
		const LegoRacerDispatch* racerSlots = (const LegoRacerDispatch*) racer->m_vtable;
		DecompThiscallVoid(&racerSlots->m_setPosition, racer, &position, (LegoU32) 0);
		DecompThiscallVoid(&racerSlots->m_setOrientation, racer, &orientation, (LegoU32) 0);
		DecompThiscallVoid((const SetBodyPosition*) (bodySlots + 0x20), body, &position);
		DecompThiscallVoid((const SetBodyOrientation*) (bodySlots + 0x24), body, &orientation);
		// Car slot +0x54 (0x004449e0) stuns the car for the given time.
		DecompThiscallVoid(
			(const CarStun*) ((const LegoU8*) car->m_vtable + 0x54),
			car,
			g_simulationStepSeconds * 4.0f
		);
		car->RepairChassisDamage();
	}

	if (g_gameController.m_state == 4 && m_supervisor->m_sectionCount > 0 && m_section != NULL) {
		m_previousRecord = m_unk0x6c;
		m_previousSection = m_section;
		m_supervisor->FindAIRoutePosition(&m_section, (LegoS32*) &m_unk0x6c, GetObjectPosition(m_mobile));
	}
	m_state = e_stateDriving;
	m_busy = 0;
	Buttons() &= ~e_buttonAccelerate;
	Buttons() &= ~e_buttonBrake;
	Buttons() &= ~e_buttonReverse;
	GameObject* camera = racer->m_camera;
	if (camera != NULL) {
		*(LegoU32*) ((LegoU8*) camera + 0x348) = 2;
	}
}

static void __fastcall RestartCarAIObject(GameObject* p_object, void*)
{
	((CarAIObject*) p_object)->Restart();
}

// Every 25 frames in a race: finds where the next checkpoint is on the
// route; when it has been on the wrong side of the driving direction for
// more than 1.5 s of checks the route direction flips. After the last lap
// the car always drives forwards.
// FUNCTION: LEGORACERS2 0x00458a70
void CarAIObject::CheckDirection(LegoFloat p_elapsed)
{
	if (m_supervisor->m_sectionCount <= 0 || m_section == NULL) {
		return;
	}
	CheckPointSupervisor* checkPoints = ((RaceManager*) g_gameController.m_raceManager)->m_checkPoints;
	if (checkPoints == NULL) {
		return;
	}
	CheckPointRacer* progress = FindMobileProgress(checkPoints, m_mobile);
	if (progress == NULL) {
		return;
	}
	if (progress->m_lap > progress->m_lapLimit) {
		m_forward = 1;
		return;
	}
	LegoS32 nextCheckPoint = progress->m_nextCheckPoint;
	if (nextCheckPoint == 0) {
		return;
	}

	AISection* section = m_section;
	LegoS32 record = m_unk0x6c;
	GameObject* gate = (GameObject*) checkPoints->GetCheckPoint(nextCheckPoint);
	Vector3 gatePosition = *GetObjectPosition(gate);
	m_supervisor->FindAIRoutePosition(&section, &record, &gatePosition);
	LegoBool32 ahead =
		m_supervisor->IsRoutePositionAhead(m_section, m_unk0x6c, section, record, m_forward, FALSE);
	if ((m_forward != 0 && ahead == 0) || (m_forward == 0 && ahead != 0)) {
		m_wrongWayTime += p_elapsed;
	}
	else {
		m_wrongWayTime = 0.0f;
	}
	if (m_wrongWayTime > 1.5f) {
		m_forward = m_forward == 0;
		m_wrongWayTime = 0.0f;
	}
}

// Every 25 frames: may let go of the fire button for weapon kind 4, and
// holds the power button after driving straight for a while (longer for a
// careful driver) while the racer has enough power.
// Seconds of straight driving per unit of steering trait. Retail reads it
// from read-only data (0x00532084) in UpdatePower and UseWeaponKind4.
extern const LegoFloat g_carAIStraightTimeUnit;

// STUB: LEGORACERS2 0x00458be0
void CarAIObject::UpdatePower()
{
	LegoRacer* racer = (LegoRacer*) ((LegoCar*) m_mobile)->m_racer;
	GameObject* weapon = GetWeaponsManager()->FindRacerWeapon(racer);
	if (weapon && *(LegoS32*) ((LegoU8*) weapon + 0x180) == 4 && (Buttons() & e_buttonFire) && CarAIRandom() < 0.2f) {
		Buttons() &= ~e_buttonFire;
	}

	if (m_usingPower != 0) {
		if (m_straightTime < g_carAIStraightTimeUnit) {
			m_usingPower = 0;
		}
	}
	else if (g_carAIStraightTimeUnit * m_traitSteering + g_carAIStraightTimeUnit * 0.5f < m_straightTime) {
		racer = (LegoRacer*) ((LegoCar*) m_mobile)->m_racer;
		if (racer->m_power > 0.5f * m_traitSkill) {
			m_usingPower = 1;
		}
	}
	if (m_usingPower != 0) {
		Buttons() |= e_buttonPower;
	}
	else {
		Buttons() &= ~e_buttonPower;
	}
}

// Slot +0x58: finds the mobile on the route again and starts driving
// forwards with no neighbours (the racer calls it when the computer takes
// over the car).
// STUB: LEGORACERS2 0x00458cf0
void CarAIObject::SwitchingToAIControl()
{
	if (m_supervisor->m_sectionCount > 0 && m_section != NULL) {
		m_previousSection = m_section;
		m_previousRecord = m_unk0x6c;
		m_supervisor->FindAIRoutePosition(&m_section, (LegoS32*) &m_unk0x6c, GetObjectPosition(m_mobile));
	}
	m_state = e_stateDriving;
	m_forward = 1;
	m_busy = 0;
	for (LegoS32 index = 0; index < 32; index++) {
		m_neighbours[index].m_distance = 0.0f;
		m_neighbours[index].m_alignment = 0.0f;
		m_neighbours[index].m_body = NULL;
	}
	m_neighbourCount = 0;
}

static void __fastcall FindCarAIObjectRoutePosition(GameObject* p_object, void*)
{
	((CarAIObject*) p_object)->SwitchingToAIControl();
}

// Drops the target (back to driving) once it is no longer among the
// neighbours. Retail does not look at the last neighbour.
// STUB: LEGORACERS2 0x00458d70
void CarAIObject::CheckTarget()
{
	LegoBool32 lost = TRUE;
	if (m_state != e_stateDriving && m_state != e_stateChasing) {
		return;
	}
	LegoS32 count = m_neighbourCount - 1;
	if (count <= 0) {
		return;
	}
	for (LegoS32 index = 0; index < count; index++) {
		if (m_neighbours[index].m_body == m_target) {
			lost = FALSE;
		}
	}
	if (lost) {
		m_busy = 0;
		m_state = e_stateDriving;
	}
}

// Decides whether to fire the held weapon, by its kind (weapon +0x180).
// STUB: LEGORACERS2 0x00458dc0
void CarAIObject::UseWeapon(GameObject* p_weapon)
{
	if ((Buttons() & e_buttonFire) != 0) {
		return;
	}
	LegoBool32 skilled = m_traitSkill > 0.6f ? TRUE : FALSE;
	switch (*(LegoS32*) ((LegoU8*) p_weapon + 0x180)) {
	case 1:
		UseWeaponKind1(skilled);
		break;
	case 2:
		// Retail calls 0x00459160, a byte-identical copy of FireWeapon.
		FireWeapon(skilled);
		break;
	case 3:
		FireWeapon(skilled);
		break;
	case 4:
		UseWeaponKind4(skilled);
		break;
	case 5:
		UseWeaponKind5(skilled);
		break;
	case 6:
		UseWeaponInTraffic(skilled);
		break;
	case 7:
		UseWeaponKind7(skilled);
		break;
	}
}

// Weapon kind 5: fire at a racer ahead.
// FUNCTION: LEGORACERS2 0x00458e60
void CarAIObject::UseWeaponKind5(LegoBool32)
{
	FireAtRacerAhead();
}

// Weapon kind 6: fire when enough cars are around (near ones count double);
// a skilled driver usually holds the button for one to two seconds.
// STUB: LEGORACERS2 0x00458e70
void CarAIObject::UseWeaponInTraffic(LegoBool32 p_skilled)
{
	LegoFloat nearCars = 0.0f;
	LegoFloat farCars = 0.0f;
	LegoS32 index = 0;
	while (index < m_neighbourCount) {
		if (GetObjectKind(m_neighbours[index].m_body->m_base.m_owner) == 3) {
			if (m_neighbours[index].m_distance < 4096.0f) {
				nearCars += 1.0f;
			}
			else {
				farCars += 1.0f;
			}
		}
		++index;
	}
	LegoFloat crowd = (farCars * 5.0f + nearCars * 10.0f) * (1.0f / 70.0f);
	LegoFloat patience = m_traitPatience * 0.25f;
	LegoFloat aggression = m_traitAggression * 0.25f;
	if (crowd > patience + aggression) {
		Buttons() |= e_buttonFire;
		if (p_skilled && CarAIRandom() >= 0.3f) {
			m_fireTime = CarAIRandom() + 1.0f;
			return;
		}
		m_fireTime = g_carAIFireDelay;
	}
}

// Weapon kinds 2 and 3: fire at once.
// FUNCTION: LEGORACERS2 0x00458fc0
void CarAIObject::FireWeapon(LegoBool32)
{
	Buttons() |= e_buttonFire;
	m_fireTime = g_carAIFireDelay;
}

// Weapon kind 4: fire at a racer ahead; a skilled driver also holds the
// button for a second after driving straight for a while.
// STUB: LEGORACERS2 0x00458fe0
void CarAIObject::UseWeaponKind4(LegoBool32 p_skilled)
{
	FireAtRacerAhead();
	if (p_skilled && (Buttons() & e_buttonFire) == 0 &&
		g_carAIStraightTimeUnit * m_traitSteering + g_carAIStraightTimeUnit * 0.75f < m_straightTime) {
		Buttons() |= e_buttonFire;
		m_fireTime = 1.0f;
	}
}

// GLOBAL: LEGORACERS2 0x00532084
extern const LegoFloat g_carAIStraightTimeUnit = 1.0f;

// Weapon kind 7: fire at once, or for a skilled driver only with a car or a
// kind 4 object nearby.
// STUB: LEGORACERS2 0x00459040
void CarAIObject::UseWeaponKind7(LegoBool32 p_skilled)
{
	if (!p_skilled) {
		Buttons() |= e_buttonFire;
		m_fireTime = g_carAIFireDelay;
		return;
	}
	for (LegoS32 index = 0; index < m_neighbourCount; index++) {
		LegoU32 kind = GetObjectKind(m_neighbours[index].m_body->m_base.m_owner);
		if (kind == 3 || kind == 4) {
			Buttons() |= e_buttonFire;
			m_fireTime = g_carAIFireDelay;
			break;
		}
	}
}

// Weapon kind 1: fire while overtaking; a skilled driver holds the button
// for 5 s give or take up to 4 (less spread the more skilled).
// STUB: LEGORACERS2 0x004590b0
void CarAIObject::UseWeaponKind1(LegoBool32 p_skilled)
{
	if (m_overtaking == 0) {
		return;
	}
	Buttons() |= e_buttonFire;
	if (!p_skilled) {
		m_fireTime = g_carAIFireDelay;
		return;
	}
	LegoFloat spread = 1.0f - m_traitSkill;
	LegoFloat value = -spread + (spread - -spread) * CarAIRandom();
	m_fireTime = value * 4.0f + (g_nemesisHoldTime - 1.0f);
}

// Fires when another racer in play is ahead within 20 degrees of the car's
// flat forward axis.
// STUB: LEGORACERS2 0x00459180
void CarAIObject::FireAtRacerAhead()
{
	GameObject* ahead[8];
	LegoS32 count = 0;
	Vector3 forward;
	Vector3 up;
	GetRotationColumn(GetObjectRotation(m_mobile), 2, &forward);
	GetRotationColumn(GetObjectRotation(m_mobile), 1, &up);
	GameControllerSession* session = GetGameControllerSession();
	for (LegoS32 index = 0; (LegoS32) session->m_unk0x18 > index; ++index) {
		GameObject* mobile = ((LegoRacer*) session->m_unk0x28[index])->m_mobile;
		Vector3 position = *GetObjectPosition(mobile);
		// Retail classifies the position itself, not its offset from the car.
		LegoS32 direction = ClassifyAIObjectDirection(this, NULL, &forward, &position, &up);
		LegoRacer* racer = (LegoRacer*) session->m_unk0x28[index];
		LegoU32 inPlay = 1;
		if (racer->m_type != 4 && racer->m_type != 2) {
			inPlay = racer->m_unk0x80;
		}
		if (direction == 0 && mobile != m_mobile && inPlay != 0) {
			ahead[count++] = mobile;
		}
	}
	if (count == 0) {
		return;
	}

	GetRotationColumn(GetObjectRotation(m_mobile), 2, &forward);
	forward.m_y = 0.0f;
	if (forward.m_x * forward.m_x + forward.m_z * forward.m_z < 0.001f) {
		SetVector(&forward, 0.0f, 0.0f, 1.0f);
	}
	else {
		forward.Normalize();
	}
	LegoS32 other = 0;
	while (other < count) {
		Vector3 toRacer = *GetObjectPosition(ahead[other]);
		const Vector3* position = GetObjectPosition(m_mobile);
		toRacer.m_x -= position->m_x;
		toRacer.m_y -= position->m_y;
		toRacer.m_z -= position->m_z;
		if (LengthSquared(&toRacer) < 0.001f) {
			SetVector(&toRacer, 0.0f, 0.0f, 1.0f);
		}
		else {
			toRacer.Normalize();
		}
		LegoFloat cosine = toRacer.m_x * forward.m_x + (toRacer.m_z * forward.m_z + toRacer.m_y * forward.m_y);
		if (cosine > 1.0f) {
			cosine = 1.0f;
		}
		else if (cosine < -1.0f) {
			cosine = -1.0f;
		}
		if (cosine > g_carAIAheadCosine) {
			Buttons() |= e_buttonFire;
			m_fireTime = g_carAIFireDelay;
			return;
		}
		other++;
	}
}

// The racer of type 5 demands weapon kind 8 and fires it every
// m_bonusInterval seconds, the interval shrinking by 0.05 s to at least 1 s.
// FUNCTION: LEGORACERS2 0x00459460
void CarAIObject::UseBonusWeapon()
{
	if (GetObjectKind(m_mobile) == 3) {
		struct {
			GameObject* m_racer;
			LegoU32 m_kind;
		} request;
		request.m_racer = ((LegoCar*) m_mobile)->m_racer;
		request.m_kind = 8;
		WeaponsManager* weapons = GetWeaponsManager();
		DecompThiscallVoid(
			&weapons->m_vtable->m_action0x3c,
			weapons,
			(LegoU32) &g_playerDemandsWeaponEventName,
			(LegoU32) &request
		);
		weapons = GetWeaponsManager();
		DecompThiscallVoid(
			&weapons->m_vtable->m_action0x3c,
			weapons,
			(LegoU32) &g_playerFiresWeaponEventName,
			(LegoU32) ((LegoCar*) m_mobile)->m_racer
		);
	}
	m_bonusTime = 0.0f;
	m_bonusInterval -= 0.05f;
	if (m_bonusInterval < 1.0f) {
		m_bonusInterval = 1.0f;
	}
}

// Slot +0x64: parks at p_point (height ignored) by first driving to the
// point 15 units back along p_direction.
// Retail 0x004594f0 (inside the inventory entry at 0x00459460).
void CarAIObject::DriveToPoint(const Vector3* p_point, const Vector3* p_direction)
{
	Vector3 direction = *p_direction;
	m_approachPoint = *p_point;
	m_parkPoint = *p_point;
	m_approachPoint.m_y = 0.0f;
	m_parkPoint.m_y = 0.0f;
	direction.Normalize();
	// Retail does not scale the height (it is 0 for the flat points).
	m_approachPoint.m_x -= direction.m_x * 15.0f;
	m_approachPoint.m_y -= direction.m_y;
	m_approachPoint.m_z -= direction.m_z * 15.0f;
	m_approaching = 1;
	m_busy = 1;
	m_state = e_stateParking;
	m_arrived = 0;
}

static void __fastcall DriveCarAIObjectToPoint(GameObject* p_object, void*, const Vector3* p_point, const Vector3* p_direction)
{
	((CarAIObject*) p_object)->DriveToPoint(p_point, p_direction);
}

// The parking state: drive to the approach point, then to the park point,
// swerving round neighbours ahead that are nearer than the point, and stop
// within 4 units of it.
// STUB: LEGORACERS2 0x004595c0
void CarAIObject::Park(LegoFloat)
{
	// Retail also stores 17 (approaching) or 12 (parking) as a second speed
	// limit that it never reads.
	LegoFloat brakeSpeed;
	if (m_approaching != 0) {
		m_steerDirection = m_approachPoint;
		brakeSpeed = 12.0f;
	}
	else {
		m_steerDirection = m_parkPoint;
		brakeSpeed = 7.0f;
	}
	const Vector3* position = GetObjectPosition(m_mobile);
	m_steerDirection.m_x -= position->m_x;
	m_steerDirection.m_z -= position->m_z;
	if (LengthSquared(&m_steerDirection) < 0.001f) {
		SetVector(&m_steerDirection, 0.0f, 0.0f, 1.0f);
	}
	LegoFloat distance = m_steerDirection.Normalize();
	Buttons() |= e_buttonAccelerate;
	Buttons() &= ~e_buttonBrake;
	Buttons() &= ~e_buttonReverse;
	for (LegoS32 index = 0; index < m_neighbourCount; index++) {
		if (m_neighbours[index].m_alignment > g_carAIAheadCosine && m_neighbours[index].m_distance < distance) {
			m_target = m_neighbours[index].m_body;
			SwerveAroundTarget();
		}
	}
	// Retail tests the same limit twice, so the second branch never runs.
	if (m_speed > brakeSpeed) {
		Buttons() |= e_buttonBrake;
	}
	else if (m_speed > brakeSpeed) {
		Buttons() &= ~e_buttonAccelerate;
	}
	if (m_approaching != 0) {
		if (distance < 8.0f) {
			m_approaching = 0;
		}
	}
	else if (distance < 4.0f) {
		Buttons() |= e_buttonBrake;
		m_arrived = 1;
	}
}

static const LegoChar* __fastcall GetCarAIFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// GLOBAL: LEGORACERS2 0x00532170
static const GameObjectFactoryDispatch g_carAIObjectFactoryDispatch = {
	&GetCarAIFactoryClassName,
	&ConstructCarAIObject,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct CarAIObjectFactoryRegistration : GameObjectFactoryEntry {
	CarAIObjectFactoryRegistration() : GameObjectFactoryEntry("cCarAIObject") { m_vtable = &g_carAIObjectFactoryDispatch; }
};

// Registered by the static initializer at 0x00455c50.
// GLOBAL: LEGORACERS2 0x0056f7e0
static CarAIObjectFactoryRegistration g_carAIObjectFactoryRegistration;

// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x005320b4
extern const LegoFloat g_carAIFireDelay = 0.1f;
