#include "game/ai/bergaiobject.h"

#include "floatorder.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameeventnames.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/race/racemanager.h"
#include "game/session/gamecontrollersession.h"
#include "game/weapons/weaponsmanager.h"
#include "game/world/checkpoints.h"
#include "math/matrix3.h"
#include "memory/memoryheap.h"
#include "physics/dynamics/physicallifecycle.h"

#include <math.h>
#include <new.h>

extern LegoFloat g_currentSimulationStep; // 0x005790d4, game/runtime/gamemovement.cpp

typedef void(__fastcall* BergAIAction)(GameObject*, void*);
typedef LegoU32(__fastcall* BergAIValue)(GameObject*, void*);
typedef void(__fastcall* BergAITwoArguments)(GameObject*, void*, LegoU32, LegoU32);

// Object table 0x00531f30: the GameObject slots and the AI object slots +0x50
// to +0x6c, laid out like cCarAIObject's (game/ai/caraiobject.cpp).
struct BergAIObjectDispatch {
	GameObjectDispatchView m_base;
	BergAIAction m_reset;               // 0x50
	BergAIValue m_size;                 // 0x54
	BergAIAction m_findRoutePosition;   // 0x58, nothing to do
	BergAIAction m_resetStartTimer;     // 0x5c
	BergAIAction m_restart;             // 0x60
	BergAITwoArguments m_driveToPoint;  // 0x64, nothing to do
	BergAIAction m_resumeDriving;       // 0x68
	BergAIValue m_hasArrived;           // 0x6c
};
DECOMP_SIZE_ASSERT(BergAIObjectDispatch, 0x70);

static LegoU32 __fastcall UpdateBergAIObject(GameObject* p_object, void*, LegoFloat p_elapsed);
static void __fastcall ResetBergAIObject(GameObject* p_object, void*);
static LegoU32 __fastcall GetBergAIObjectSize(GameObject*, void*);
static void __fastcall ResetBergAIObjectStartTimer(GameObject* p_object, void*);
static void __fastcall RestartBergAIObject(GameObject* p_object, void*);

// Retail table 0x00531f30. As cMechAIObject's, slot 0 is the shared
// GameObject destructor and slot +0x10 is cMechAIObject's Initialize.
static const BergAIObjectDispatch g_bergAIObjectDispatch = {
	{&GameObjectBaseDestroy,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeMechAIObject,
	 &GameObjectBaseTrue,
	 (GameObjectDispatchView::ValueArgument) &UpdateBergAIObject,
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
	&ResetBergAIObject,
	&GetBergAIObjectSize,
	&GameObjectBaseNoOp,
	&ResetBergAIObjectStartTimer,
	&RestartBergAIObject,
	&GameObjectBaseNoOpTwoArguments,
	&ResumeAIObjectDriving,
	&HasBossAIObjectArrived
};

static inline const BergAIObjectDispatch* GetBergAIDispatch(const BergAIObject* p_object)
{
	return (const BergAIObjectDispatch*) p_object->m_vtable;
}

// Retail 0x00531f18: the kinds of neighbour ChooseTarget reacts to, in order
// (GameObject flag byte at bit 13): 5 another walker, 0 an obstacle.
static const LegoS32 g_bergAITargetKinds[2] = {5, 0};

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
	return p_vector->m_x * p_vector->m_x + p_vector->m_y * p_vector->m_y + p_vector->m_z * p_vector->m_z;
}

// The squared length in the ground plane.
static inline LegoFloat FlatLengthSquared(const Vector3* p_vector)
{
	return p_vector->m_z * p_vector->m_z + p_vector->m_x * p_vector->m_x;
}

static inline void SetVector(Vector3* p_vector, LegoFloat p_x, LegoFloat p_y, LegoFloat p_z)
{
	p_vector->m_x = p_x;
	p_vector->m_y = p_y;
	p_vector->m_z = p_z;
}

// A section's floor height (AISection +0xa4): below it the boss has left the
// route; 100 below it the boss is put back.
static inline LegoFloat GetSectionFloor(const AISection* p_section)
{
	return *(const LegoFloat*) &p_section->m_unk0xa4;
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

// Retail 0x00453450 (factory slot +0x04; inside the inventory entry at 0x00453430).
static GameObject* __fastcall ConstructBergAIObject(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(BergAIObject));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) BergAIObject(p_template);
}

// Retail writes cMechAIObject's constructor out in line (the GameObject
// base and the control word) before its own table.
// STUB: LEGORACERS2 0x00453480
BergAIObject::BergAIObject(GameObjectTemplate* p_template) : MechAIObject(p_template)
{
	m_vtable = &g_bergAIObjectDispatch.m_base;
}

// Slot +0x68 of the boss tables and of cBonusAIObject's (retail folds them).
// Retail 0x004534b0 (inside the inventory entry at 0x00453480).
void __fastcall ResumeAIObjectDriving(GameObject* p_object, void*)
{
	*(LegoU32*) ((LegoU8*) p_object + 0x260) = 1;
	((MechAIObject*) p_object)->m_busy = 0;
}

// Retail 0x004534d0 (slot +0x54; inside the inventory entry at 0x00453480).
static LegoU32 __fastcall GetBergAIObjectSize(GameObject*, void*)
{
	return sizeof(BergAIObject);
}

// Slot +0x50: the start of a race. Takes the first route section, a top
// speed of 21 plus 21 x the difficulty and the mobile's place as the restart
// point. The start delay and the first throw are set by slot +0x5c.
// Retail 0x00453500 (inside the inventory entry at 0x004534e0).
void BergAIObject::Reset()
{
	m_neighbourRangeSquared = 1400.0f;
	if (m_supervisor->m_sectionCount > 0) {
		m_section = m_supervisor->m_sections[0];
		m_unk0x6c = 0;
	}

	LegoFloat halfSpeed = 42.0f * 0.5f;
	SetVector(&m_steerDirection, 0.0f, 0.0f, 1.0f);
	m_state = e_stateStarting;
	m_timer = 10000.0f;
	m_weaponInterval = 10000.0f;
	m_forward = 1;
	m_busy = 1;
	m_arrived = 1;
	m_frame = 1;
	// Retail's grouping (VC6 would factor it into (difficulty + 1) * half).
	m_topSpeed = KeepFloatOrder(halfSpeed * GetGameControllerSession()->m_unk0x20) + halfSpeed;
	m_speed = 0.0f;
	m_stuckTime = 0.0f;
	m_unk0x2ac = 0;
	m_unk0x2c4 = 0;
	m_wrongWayTime = 0.0f;
	m_fireTime = 0.0f;
	m_directionCheckTime = 0.0f;
	m_restartSaveTime = 0.0f;
	m_weaponTime = 0.0f;
	m_target = NULL;
	for (AIObjectNeighbour* neighbour = m_neighbours; neighbour != m_neighbours + 32; neighbour++) {
		neighbour->m_distance = 0.0f;
		neighbour->m_alignment = 0.0f;
		neighbour->m_body = NULL;
	}
	m_neighbourCount = 0;

	Buttons() &= ~e_buttonAccelerate;
	Buttons() &= ~e_buttonBrake;
	Buttons() &= ~e_buttonReverse;
	GetControl()->m_axes[0] = 0;
	GetControl()->m_axes[1] = 0;
}

static void __fastcall ResetBergAIObject(GameObject* p_object, void*)
{
	((BergAIObject*) p_object)->Reset();
}

// Slot +0x5c: the boss sets off 0.8 s after the countdown and throws the
// first icicles two seconds in.
// Retail 0x00453620 (inside the inventory entry at 0x004534e0).
void BergAIObject::ResetStartTimer()
{
	m_timer = 0.8f;
	m_weaponInterval = 2.0f;
}

static void __fastcall ResetBergAIObjectStartTimer(GameObject* p_object, void*)
{
	((BergAIObject*) p_object)->ResetStartTimer();
}

// Slot +0x18. Does nothing while the game controller is in state 3. Every two
// seconds the mobile's place becomes the restart point. On odd frames it
// measures the velocity and advances along the route; below the section's
// floor it looks for its route position again (and is put back when 100
// below). The staggered work: neighbours on frame 1, direction on 9 (in a
// race), a target on 17. Then the state machine; a boss stuck on one route
// point for 2.5 s is put back on the route, otherwise it steers. Unlike
// cMechAIObject's it also throws icicles when the interval has passed.
// Retail 0x00453640 (inside the inventory entry at 0x004534e0).
LegoU32 BergAIObject::Update(LegoFloat p_elapsed)
{
	if (g_gameController.m_state == 3) {
		return 0;
	}

	m_directionCheckTime += p_elapsed;
	m_restartSaveTime -= p_elapsed;
	if (m_restartSaveTime < 0.0f) {
		m_restartPosition = *GetObjectPosition(m_mobile);
		m_restartOrientation = *GetObjectOrientation(m_mobile);
		m_restartSaveTime = 2.0f;
	}
	m_weaponTime += p_elapsed;
	if (m_weaponTime > m_weaponInterval) {
		ThrowIcicles();
	}

	m_frame++;
	if ((m_frame & 1) != 0) {
		Vector3 heading;
		GetRotationColumn(GetObjectRotation(m_mobile), 2, &heading);
		m_velocity = GetObjectBody(m_mobile)->m_linearVelocity;
		if (m_supervisor->m_sectionCount > 0 && m_section != NULL) {
			m_previousSection = m_section;
			m_previousRecord = m_unk0x6c;
			m_supervisor->AdvanceAIRoutePosition(
				&m_section,
				(LegoS32*) &m_unk0x6c,
				GetObjectPosition(m_mobile),
				&heading,
				m_forward,
				FALSE,
				NULL
			);
		}
		if (LengthSquared(&m_velocity) < 0.001f) {
			m_speed = 0.0f;
		}
		else {
			m_speed = m_velocity.Normalize();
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
				DecompThiscallVoid(&GetBergAIDispatch(this)->m_restart, this);
			}
		}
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
	if (m_frame == 17 && m_busy == 0) {
		ChooseTarget();
	}

	switch (m_state) {
	case e_stateSwerving:
	case e_stateReversing:
	case e_stateTurning:
		m_timer -= p_elapsed;
		if (m_timer < 0.0f) {
			m_state = e_stateDriving;
			m_busy = 0;
		}
		break;
	case e_stateRecovering:
		ReturnToRoute();
		break;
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

	if (m_state == e_stateStarting) {
		m_timer -= p_elapsed;
		if (m_timer < 0.0f) {
			m_state = e_stateDriving;
			m_busy = 0;
		}
	}
	else if (m_stuckTime > 2.5f) {
		GetControl()->m_axes[0] = 127;
		Buttons() &= ~e_buttonAccelerate;
		Buttons() |= e_buttonReverse;
		DecompThiscallVoid(&GetBergAIDispatch(this)->m_restart, this);
		m_busy = 1;
		m_stuckTime = 0.0f;
	}
	else {
		Steer(p_elapsed);
	}

	if (m_fireTime > 0.0f) {
		m_fireTime -= p_elapsed;
	}
	else {
		Buttons() &= ~e_buttonFire;
	}
	return 1;
}

static LegoU32 __fastcall UpdateBergAIObject(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	return ((BergAIObject*) p_object)->Update(p_elapsed);
}

extern const LegoFloat g_bergAITurnDelay;

extern const LegoFloat g_bergAISteerShare;

extern const LegoFloat g_bergAICloseDistance;

extern const LegoFloat g_bergAISharpTurnShare;

extern const LegoFloat g_bergAICoastSpeed;

extern const LegoFloat g_bergAIBrakeSpeed;

// Steers towards the route direction (or m_steerDirection outside the
// driving state), in the ground plane: the steering is sqrt(1 - cos) of the
// angle, signed by the side. While driving it also pulls half of the way
// back towards the route's middle, brakes or lets go of the accelerator near
// or past the route's edge (counting the time off the edge in m_timer), and
// holds the speed band of the route point (its +0x20 word; higher is
// slower). After 1.5 s off the edge it walks back to the route.
// STUB: LEGORACERS2 0x00453a60
void BergAIObject::Steer(LegoFloat p_elapsed)
{
	const AIRouteRecord* record = NULL;
	if (m_supervisor->m_sectionCount > 0 && m_section != NULL) {
		record = &m_section->m_records[m_unk0x6c];
	}

	Vector3 target;
	if (m_state == e_stateDriving) {
		Vector3 heading;
		GetRotationColumn(GetObjectRotation(m_mobile), 2, &heading);
		if (m_supervisor->m_sectionCount > 0 && m_section != NULL) {
			m_supervisor->GetAIRouteDirection(
				&m_section,
				(const LegoS32*) &m_unk0x6c,
				GetObjectPosition(m_mobile),
				m_forward,
				&target,
				FALSE,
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
	axis.m_y = 0.0f;
	target.m_y = 0.0f;
	if (FlatLengthSquared(&target) < 0.001f) {
		SetVector(&target, 0.0f, 0.0f, 1.0f);
	}
	if (FlatLengthSquared(&axis) < 0.001f) {
		SetVector(&axis, 0.0f, 0.0f, 1.0f);
	}
	axis.Normalize();
	target.Normalize();
	LegoFloat cosine = target.m_z * axis.m_z + target.m_x * axis.m_x + target.m_y * axis.m_y;
	if (cosine > 1.0f) {
		cosine = 1.0f;
	}
	else if (cosine < -1.0f) {
		cosine = -1.0f;
	}
	LegoFloat steer = (LegoFloat) sqrt(1.0f - cosine);

	GetRotationColumn(GetObjectRotation(m_mobile), 0, &axis);
	axis.m_y = 0.0f;
	if (FlatLengthSquared(&axis) < 0.001f) {
		SetVector(&axis, 1.0f, 0.0f, 0.0f);
	}
	axis.Normalize();
	if (target.m_z * axis.m_z + target.m_x * axis.m_x + target.m_y * axis.m_y < 0.0f) {
		steer = -steer;
	}

	if (m_state == e_stateDriving && record != NULL) {
		Vector3 toPoint = record->m_position;
		const Vector3* position = GetObjectPosition(m_mobile);
		toPoint.m_x -= position->m_x;
		toPoint.m_y -= position->m_y;
		toPoint.m_z -= position->m_z;
		toPoint.m_y = 0.0f;

		Vector3 direction = record->m_direction;
		if (m_forward == 0) {
			direction.m_x = -direction.m_x;
			direction.m_z = -direction.m_z;
		}
		// The route's sideways axis: up x the direction.
		Vector3 lateral;
		lateral.m_x = direction.m_z - 0.0f;
		lateral.m_y = 0.0f;
		lateral.m_z = 0.0f - direction.m_x;
		lateral.Normalize();

		LegoFloat offset = lateral.m_z * toPoint.m_z + lateral.m_x * toPoint.m_x + lateral.m_y * toPoint.m_y;
		LegoFloat widthA = record->m_widthA;
		LegoFloat widthB = record->m_widthB;
		LegoFloat distance;
		LegoFloat share;
		if (offset >= 0.0f) {
			distance = offset;
			share = m_forward != 0 ? offset / widthA : offset / widthB;
			steer = share - share * g_bergAISteerShare + steer;
		}
		else {
			distance = -offset;
			share = m_forward != 0 ? distance / widthB : distance / widthA;
			steer = steer - (share - share * g_bergAISteerShare);
		}

		if (distance < g_bergAICloseDistance && share > g_bergAISharpTurnShare && m_speed > g_bergAICoastSpeed) {
			Buttons() |= e_buttonBrake;
			steer = (m_traitSteering + 1.0f) * steer;
			m_timer += p_elapsed;
		}
		else if (share > 1.0f) {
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

		// The speed band: a route point with share 0 has none.
		LegoU16 slowShare = (LegoU16) record->m_unk0x20;
		if (slowShare > 0) {
			LegoFloat scale = 1.0f - slowShare * 0.00125f;
			LegoFloat coastSpeed = (42.0f - g_bergAICoastSpeed) * scale + g_bergAICoastSpeed;
			LegoFloat brakeSpeed = (42.0f - g_bergAIBrakeSpeed) * scale + g_bergAIBrakeSpeed;
			if (m_speed > brakeSpeed) {
				Buttons() |= e_buttonBrake;
			}
			else if (m_speed > coastSpeed) {
				Buttons() &= ~e_buttonAccelerate;
			}
		}
		if (m_speed > m_topSpeed) {
			Buttons() &= ~e_buttonAccelerate;
		}

		if (m_timer > g_bergAITurnDelay) {
			m_previousSection = m_section;
			m_previousRecord = m_unk0x6c;
			m_supervisor->FindAIRoutePosition(&m_section, (LegoS32*) &m_unk0x6c, GetObjectPosition(m_mobile));
			m_state = e_stateRecovering;
		}
	}

	SetSteering(GetControl(), steer);
}

// Sorts the neighbours by how far ahead they are, then reacts to the first
// one, by kind in the order of g_bergAITargetKinds, whose reaction succeeds.
// Only for a mobile of kind 3.
// STUB: LEGORACERS2 0x00454070
void BergAIObject::ChooseTarget()
{
	if (GetObjectKind(m_mobile) != 3 || m_neighbourCount == 0) {
		return;
	}
	if (m_neighbourCount > 1) {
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
	for (const LegoS32* kind = g_bergAITargetKinds; kind < g_bergAITargetKinds + 2; kind++) {
		LegoBool32 found = FALSE;
		for (LegoS32 index = 0; index < m_neighbourCount; index++) {
			AIObjectNeighbour* neighbour = &m_neighbours[index];
			m_target = neighbour->m_body;
			LegoS8 targetKind = (LegoS8) (m_target->m_base.m_owner->m_flags >> 13);
			if (targetKind == *kind) {
				if (targetKind == 0) {
					if (m_neighbourRangeSquared * 0.5f > neighbour->m_distance) {
						found = SwerveAroundTarget();
					}
				}
				else if (targetKind == 5) {
					if (m_neighbourRangeSquared * 0.5f > neighbour->m_distance) {
						found = PassTarget();
					}
				}
				else {
					found = FALSE;
				}
			}
			if (found) {
				return;
			}
		}
	}
	m_target = previous;
}

extern const LegoFloat g_bergAISwerveAngle;

// Swerves past m_target (not below 5 units of speed, and only when it is on
// the boss's path): turns the route direction by up to 50 degrees away from
// it, more the closer it is to the middle of the path, braking at speed.
// STUB: LEGORACERS2 0x004541f0
LegoBool32 BergAIObject::SwerveAroundTarget()
{
	if (m_speed < 5.0f) {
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
	lateral.Normalize();
	// Retail multiplies pi / 180 at run time, then by the angle.
	LegoFloat angle = KeepFloatOrder(g_pi * (1.0f / 180.0f)) * g_bergAISwerveAngle;
	if (lateral.m_z * direction.m_z + lateral.m_y * direction.m_y + lateral.m_x * direction.m_x < 0.0f) {
		angle = -angle;
	}
	RotateVectorAboutAxis(&direction, &up, (KeepFloatOrder(closeness * 0.5f) + 0.5f) * angle, FALSE);
	m_steerDirection = direction;
	m_state = e_stateSwerving;
	m_timer = 0.21f;
	Buttons() |= e_buttonAccelerate;
	Buttons() &= ~e_buttonBrake;
	Buttons() &= ~e_buttonReverse;
	if (m_speed > g_bergAIBrakeSpeed) {
		if (closeness > 0.5f) {
			Buttons() &= ~e_buttonAccelerate;
		}
		if (closeness > 0.8f) {
			Buttons() |= e_buttonBrake;
		}
	}
	return TRUE;
}

// Another walker in front that is walking towards the boss (each in front of
// the other) and near the edge of the boss's path (offset 0.8 or more): turn
// up to 90 degrees away from it for a moment.
// STUB: LEGORACERS2 0x004544a0
LegoBool32 BergAIObject::PassTarget()
{
	Vector3 forward;
	GetRotationColumn(GetObjectRotation(m_mobile), 2, &forward);
	Vector3 toTarget = *GetBodyPosition(m_target);
	const Vector3* position = GetObjectPosition(m_mobile);
	toTarget.m_x -= position->m_x;
	toTarget.m_y -= position->m_y;
	toTarget.m_z -= position->m_z;
	Vector3 up;
	SetVector(&up, 0.0f, 1.0f, 0.0f);
	if (DecompThiscallFunction(&ClassifyAIObjectDirection, this, &forward, &toTarget, &up) != 0) {
		return FALSE;
	}

	Vector3 targetForward;
	GetRotationColumn(GetBodyRotation(m_target), 2, &targetForward);
	if (m_forward != 0) {
		targetForward.m_x = -targetForward.m_x;
		targetForward.m_y = -targetForward.m_y;
		targetForward.m_z = -targetForward.m_z;
	}
	Vector3 fromTarget;
	fromTarget.m_x = -toTarget.m_x;
	fromTarget.m_y = -toTarget.m_y;
	fromTarget.m_z = -toTarget.m_z;
	SetVector(&up, 0.0f, 1.0f, 0.0f);
	if (DecompThiscallFunction(&ClassifyAIObjectDirection, this, &targetForward, &fromTarget, &up) != 0) {
		return FALSE;
	}

	Vector3 targetPosition = *GetBodyPosition(m_target);
	LegoFloat offset =
		GetAIObjectPathOffset(&targetPosition, m_target->m_base.m_owner->m_unk0x50);
	if (offset > 1.0f) {
		offset = 1.0f;
	}
	else if (offset < 0.8f) {
		return FALSE;
	}

	Vector3 lateral;
	lateral.m_x = toTarget.m_z - 0.0f;
	lateral.m_y = 0.0f;
	lateral.m_z = 0.0f - toTarget.m_x;
	Vector3 axis;
	SetVector(&axis, 0.0f, 1.0f, 0.0f);
	lateral.Normalize();
	LegoFloat angle = KeepFloatOrder(g_pi * (1.0f / 180.0f));
	if (lateral.m_z * forward.m_z + lateral.m_y * forward.m_y + lateral.m_x * forward.m_x < 0.0f) {
		angle *= 90.0f;
	}
	else {
		angle *= -90.0f;
	}
	RotateVectorAboutAxis(&forward, &axis, offset * 0.5f * angle, FALSE);
	m_steerDirection = forward;
	m_state = e_stateSwerving;
	m_timer = 0.21f;
	Buttons() |= e_buttonAccelerate;
	Buttons() &= ~e_buttonBrake;
	Buttons() &= ~e_buttonReverse;
	if (offset > 0.9f && m_speed > 20.0f) {
		Buttons() &= ~e_buttonAccelerate;
	}
	return TRUE;
}

// Slot +0x60: puts the boss back at the racer's checkpoint restart, or in a
// race 2 above the current route point facing along the route, or else 2
// above the last saved restart point.
// Retail 0x00454790 (inside the inventory entry at 0x004544a0).
void BergAIObject::Restart()
{
	Vector3 position;
	Quaternion orientation;
	orientation.m_x = 0.0f;
	orientation.m_y = 0.0f;
	orientation.m_z = 0.0f;
	orientation.m_w = 1.0f;
	if (m_hasCheckPointRestart != 0) {
		position = m_checkPointPosition;
		orientation = m_checkPointOrientation;
	}
	else if (g_gameController.m_state == 4 && m_supervisor->m_sectionCount > 0 && m_section != NULL) {
		const AIRouteRecord* record = &m_section->m_records[m_unk0x6c];
		position = record->m_position;
		position.m_y += 2.0f;
		Vector3 direction = record->m_direction;
		if (m_forward == 0) {
			direction.m_x = -direction.m_x;
			direction.m_y = -direction.m_y;
			direction.m_z = -direction.m_z;
		}
		Vector3 origin;
		Vector3 up;
		SetVector(&up, 0.0f, 1.0f, 0.0f);
		SetVector(&origin, 0.0f, 0.0f, 0.0f);
		orientation.LookAt(&direction, &origin, &up, 0);
	}
	else {
		position = m_restartPosition;
		position.m_y += 2.0f;
		orientation = m_restartOrientation;
	}

	typedef void(__fastcall * SetBodyPosition)(PhysicalLifecycleState*, void*, const Vector3*);
	typedef void(__fastcall * SetBodyOrientation)(PhysicalLifecycleState*, void*, const Quaternion*);
	typedef void(__fastcall * BodyAction)(PhysicalLifecycleState*, void*);
	PhysicalLifecycleState* body = GetObjectBody(m_mobile);
	DecompThiscallVoid((const SetBodyPosition*) ((const LegoU8*) body->m_base.m_vtable + 0x20), body, &position);
	body = GetObjectBody(m_mobile);
	DecompThiscallVoid((const SetBodyOrientation*) ((const LegoU8*) body->m_base.m_vtable + 0x24), body, &orientation);
	body = GetObjectBody(m_mobile);
	DecompThiscallVoid((const BodyAction*) ((const LegoU8*) body->m_base.m_vtable + 0x4c), body);

	m_state = e_stateDriving;
	m_busy = 0;
	Buttons() &= ~e_buttonAccelerate;
	Buttons() &= ~e_buttonBrake;
	Buttons() &= ~e_buttonReverse;
}

static void __fastcall RestartBergAIObject(GameObject* p_object, void*)
{
	((BergAIObject*) p_object)->Restart();
}

// In a race, every 25 frames: compares the direction of travel along the
// route with the direction to the racer's next checkpoint, and turns round
// after 1.5 s of walking the wrong way. After the last lap it walks forwards.
// FUNCTION: LEGORACERS2 0x00454990
void BergAIObject::CheckDirection(LegoFloat p_elapsed)
{
	if (m_supervisor->m_sectionCount <= 0 || m_section == NULL) {
		return;
	}
	CheckPointSupervisor* checkPoints = ((RaceManager*) g_gameController.m_raceManager)->m_checkPoints;
	if (checkPoints == NULL) {
		return;
	}
	CheckPointRacer* progress = NULL;
	for (LegoS32 index = 0; index < checkPoints->m_racerCount; index++) {
		if (checkPoints->m_racers[index].m_racer == m_mobile) {
			progress = &checkPoints->m_racers[index];
			break;
		}
	}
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
	if (m_wrongWayTime > g_bergAITurnDelay) {
		m_forward = m_forward == 0;
		m_wrongWayTime = 0.0f;
	}
}

// Throws icicles: demands weapon kind 9 for the walker's racer (the walker
// body's owner at +0x39c) from the weapons manager and fires it, unless the
// boss has finished the race. Each throw shortens the interval by 0.05 s,
// down to one second. Written like cCarAIObject::UseBonusWeapon.
// FUNCTION: LEGORACERS2 0x00454b00
void BergAIObject::ThrowIcicles()
{
	if (g_gameController.m_state == 4) {
		CheckPointSupervisor* checkPoints = ((RaceManager*) g_gameController.m_raceManager)->m_checkPoints;
		if (checkPoints != NULL) {
			CheckPointRacer* progress = NULL;
			for (LegoS32 index = 0; index < checkPoints->m_racerCount; index++) {
				if (checkPoints->m_racers[index].m_racer == m_mobile) {
					progress = &checkPoints->m_racers[index];
					break;
				}
			}
			if (progress != NULL && progress->m_lap > progress->m_lapLimit) {
				return;
			}
		}
	}

	GameObject* racer = *(GameObject**) ((LegoU8*) m_mobile + 0x39c);
	struct {
		GameObject* m_racer;
		LegoU32 m_kind;
	} request;
	request.m_racer = racer;
	request.m_kind = 9;
	WeaponsManager* weapons = (WeaponsManager*) g_gameController.m_weaponsManager;
	DecompThiscallVoid(
		&weapons->m_vtable->m_action0x3c,
		weapons,
		(LegoU32) &g_playerDemandsWeaponEventName,
		(LegoU32) &request
	);
	weapons = (WeaponsManager*) g_gameController.m_weaponsManager;
	DecompThiscallVoid(
		&weapons->m_vtable->m_action0x3c,
		weapons,
		(LegoU32) &g_playerFiresWeaponEventName,
		(LegoU32) * (GameObject**) ((LegoU8*) m_mobile + 0x39c)
	);
	m_weaponTime = 0.0f;
	m_weaponInterval -= 0.05f;
	if (m_weaponInterval < 1.0f) {
		m_weaponInterval = 1.0f;
	}
}

static const LegoChar* __fastcall GetBergAIFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// GLOBAL: LEGORACERS2 0x00531f20
static const GameObjectFactoryDispatch g_bergAIObjectFactoryDispatch = {
	&GetBergAIFactoryClassName,
	&ConstructBergAIObject,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct BergAIObjectFactoryRegistration : GameObjectFactoryEntry {
	BergAIObjectFactoryRegistration() : GameObjectFactoryEntry("cBergAIObject") { m_vtable = &g_bergAIObjectFactoryDispatch; }
};

// Registered by the static initializer at 0x00453430.
// GLOBAL: LEGORACERS2 0x0056f748
static BergAIObjectFactoryRegistration g_bergAIObjectFactoryRegistration;

// Seconds before the start timer and the wrong-way check act. Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00531ef4
extern const LegoFloat g_bergAITurnDelay = 1.5f;

// Share of the steering correction kept.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00531ee4
extern const LegoFloat g_bergAISteerShare = 0.5f;

// Distance under which a sharp turn brakes.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00531ee8
extern const LegoFloat g_bergAICloseDistance = 9.0f;

// Steering share that counts as a sharp turn.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00531eec
extern const LegoFloat g_bergAISharpTurnShare = 0.6f;

// Swerve angle in degrees.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00531ef0
extern const LegoFloat g_bergAISwerveAngle = 50.0f;

// Lowest coasting speed.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00531f04
extern const LegoFloat g_bergAICoastSpeed = 15.0f;

// Lowest braking speed; also the swerve speed limit.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00531f08
extern const LegoFloat g_bergAIBrakeSpeed = 30.0f;
