#include "game/ai/mechaiobject.h"

#include "floatorder.h"
#include "game/ai/caraiobject.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/race/racemanager.h"
#include "game/session/gamecontrollersession.h"
#include "game/world/checkpoints.h"
#include "math/matrix3.h"
#include "memory/memoryheap.h"
#include "physics/dynamics/physicallifecycle.h"

#include <math.h>
#include <new.h>

extern LegoFloat g_currentSimulationStep; // 0x005790d4, game/runtime/gamemovement.cpp

typedef void(__fastcall* MechAIAction)(GameObject*, void*);
typedef LegoU32(__fastcall* MechAIValue)(GameObject*, void*);
typedef void(__fastcall* MechAITwoArguments)(GameObject*, void*, LegoU32, LegoU32);

// Object table 0x0053226c: the GameObject slots and the AI object slots +0x50
// to +0x6c, laid out like cCarAIObject's (game/ai/caraiobject.cpp).
struct MechAIObjectDispatch {
	GameObjectDispatchView m_base;
	MechAIAction m_reset;               // 0x50
	MechAIValue m_size;                 // 0x54
	MechAIAction m_findRoutePosition;   // 0x58, nothing to do
	MechAIAction m_resetStartTimer;     // 0x5c
	MechAIAction m_restart;             // 0x60
	MechAITwoArguments m_driveToPoint;  // 0x64, nothing to do
	MechAIAction m_resumeDriving;       // 0x68
	MechAIValue m_hasArrived;           // 0x6c
};
DECOMP_SIZE_ASSERT(MechAIObjectDispatch, 0x70);

static LegoU32 __fastcall UpdateMechAIObject(GameObject* p_object, void*, LegoFloat p_elapsed);
static void __fastcall ResetMechAIObject(GameObject* p_object, void*);
static LegoU32 __fastcall GetMechAIObjectSize(GameObject*, void*);
static void __fastcall ResetMechAIObjectStartTimer(GameObject* p_object, void*);
static void __fastcall RestartMechAIObject(GameObject* p_object, void*);

// Retail table 0x0053226c. There is no destructor of its own: slot 0 is the
// shared GameObject one.
static const MechAIObjectDispatch g_mechAIObjectDispatch = {
	{&GameObjectBaseDestroy,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeMechAIObject,
	 &GameObjectBaseTrue,
	 (GameObjectDispatchView::ValueArgument) &UpdateMechAIObject,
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
	&ResetMechAIObject,
	&GetMechAIObjectSize,
	&GameObjectBaseNoOp,
	&ResetMechAIObjectStartTimer,
	&RestartMechAIObject,
	&GameObjectBaseNoOpTwoArguments,
	&ResumeAIObjectDriving,
	&HasBossAIObjectArrived
};

static inline const MechAIObjectDispatch* GetMechAIDispatch(const MechAIObject* p_object)
{
	return (const MechAIObjectDispatch*) p_object->m_vtable;
}

// Retail 0x00532254: the kinds of neighbour ChooseTarget reacts to, in order
// (GameObject flag byte at bit 13): 5 another walker, 0 an obstacle.
static const LegoS32 g_mechAITargetKinds[2] = {5, 0};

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

// Retail 0x004598e0 (factory slot +0x04; inside the inventory entry at 0x004598c0).
static GameObject* __fastcall ConstructMechAIObject(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(MechAIObject));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) MechAIObject(p_template);
}

// STUB: LEGORACERS2 0x00459910
MechAIObject::MechAIObject(GameObjectTemplate* p_template) : AIObject(e_gameObjectClass9, p_template)
{
	// Retail constructs the control word with 0x00427470.
	RacerControlData* control = GetControl();
	control->m_axes[0] = 0;
	control->m_axes[1] = 0;
	control->m_buttons[0] = 0;
	control->m_buttons[1] = 0;
	m_vtable = &g_mechAIObjectDispatch.m_base;
}

// Retail 0x00459940 (slot +0x54; inside the inventory entry at 0x00459910).
static LegoU32 __fastcall GetMechAIObjectSize(GameObject*, void*)
{
	return sizeof(MechAIObject);
}

// Slot +0x10: the GameObject set-up, the difficulty from the session, then
// slot +0x50.
// FUNCTION: LEGORACERS2 0x00459950
void MechAIObject::Initialize()
{
	GameObject::Initialize();
	m_traitPatience = GetGameControllerSession()->m_unk0x20;
	m_traitSkill = GetGameControllerSession()->m_unk0x20;
	m_traitSteering = 0.3f;
	m_traitAggression = 1.0f;
	m_traitUnk0x248 = 1.0f;
	DecompThiscallVoid(&GetMechAIDispatch(this)->m_reset, this);
}

void __fastcall InitializeMechAIObject(GameObject* p_object, void*)
{
	((MechAIObject*) p_object)->Initialize();
}

// Slot +0x50: the start of a race. Takes the first route section, a top
// speed of 22.5 plus 22.5 x the difficulty and the mobile's place as the
// restart point. The start delay is set by slot +0x5c.
// Retail 0x004599a0 (inside the inventory entry at 0x00459950).
void MechAIObject::Reset()
{
	m_neighbourRangeSquared = 1400.0f;
	if (m_supervisor->m_sectionCount > 0) {
		m_section = m_supervisor->m_sections[0];
		m_unk0x6c = 0;
	}

	LegoFloat halfSpeed = 45.0f * 0.5f;
	SetVector(&m_steerDirection, 0.0f, 0.0f, 1.0f);
	m_state = e_stateStarting;
	m_timer = 10000.0f;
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

static void __fastcall ResetMechAIObject(GameObject* p_object, void*)
{
	((MechAIObject*) p_object)->Reset();
}

// Slot +0x5c: the boss sets off 3.2 s after the countdown.
// Retail 0x00459ab0 (inside the inventory entry at 0x00459950).
void MechAIObject::ResetStartTimer()
{
	m_timer = 0.8f * 4.0f;
}

static void __fastcall ResetMechAIObjectStartTimer(GameObject* p_object, void*)
{
	((MechAIObject*) p_object)->ResetStartTimer();
}

// Slot +0x18. Does nothing while the game controller is in state 3. Every two
// seconds the mobile's place becomes the restart point. On odd frames it
// measures the velocity and advances along the route; below the section's
// floor it looks for its route position again (and is put back when 100
// below). The staggered work: neighbours on frame 1, direction on 9 (in a
// race), a target on 17. Then the state machine; a boss stuck on one route
// point for 2.5 s is put back on the route, otherwise it steers.
// Retail 0x00459ad0 (inside the inventory entry at 0x00459950).
LegoU32 MechAIObject::Update(LegoFloat p_elapsed)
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
				DecompThiscallVoid(&GetMechAIDispatch(this)->m_restart, this);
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
		DecompThiscallVoid(&GetMechAIDispatch(this)->m_restart, this);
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

static LegoU32 __fastcall UpdateMechAIObject(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	return ((MechAIObject*) p_object)->Update(p_elapsed);
}

extern const LegoFloat g_mechAITurnDelay;

extern const LegoFloat g_mechAISteerShare;

extern const LegoFloat g_mechAICloseDistance;

extern const LegoFloat g_mechAISharpTurnShare;

extern const LegoFloat g_mechAICoastSpeed;

extern const LegoFloat g_mechAIBrakeSpeed;

// Steers towards the route direction (or m_steerDirection outside the
// driving state), in the ground plane: the steering is sqrt(1 - cos) of the
// angle, signed by the side. While driving it also pulls half of the way
// back towards the route's middle, brakes or lets go of the accelerator near
// or past the route's edge (counting the time off the edge in m_timer), and
// holds the speed band of the route point (its +0x20 word; higher is
// slower). After 1.5 s off the edge it walks back to the route.
// STUB: LEGORACERS2 0x00459ed0
void MechAIObject::Steer(LegoFloat p_elapsed)
{
	LegoFloat distance;
	const AIRouteRecord* record = NULL;
	LegoU16 slowShare;
	if (m_supervisor->m_sectionCount > 0 && m_section != 0) {
		record = &m_section->m_records[m_unk0x6c];
	}

	Vector3 target;
	if (m_state == e_stateDriving) {
		Vector3 heading;
		GetRotationColumn(GetObjectRotation(m_mobile), 2, &heading);
		if (m_supervisor->m_sectionCount > 0 && m_section) {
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
	LegoFloat cosine = axis.m_y * target.m_y + (target.m_x * axis.m_x + axis.m_z * target.m_z);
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
	if (target.m_z * axis.m_z + target.m_x * axis.m_x + axis.m_y * target.m_y < 0.0f) {
		steer = -steer;
	}

	if (m_state == e_stateDriving && record) {
		LegoFloat share;
		Vector3 toPoint = record->m_position;
		const Vector3* position = GetObjectPosition(m_mobile);
		toPoint.m_x -= position->m_x;
		toPoint.m_y -= position->m_y;
		toPoint.m_z -= position->m_z;
		toPoint.m_y = 0.0f;

		Vector3 direction = record->m_direction;
		if (m_forward == 0) {
			direction.m_z = -direction.m_z;
			direction.m_x = -direction.m_x;
		}
		// The route's sideways axis: up x the direction.
		Vector3 lateral;
		lateral.m_x = direction.m_z - 0.0f;
		lateral.m_y = 0.0f;
		lateral.m_z = 0.0f - direction.m_x;
		lateral.Normalize();

		LegoFloat offset = lateral.m_z * toPoint.m_z + lateral.m_x * toPoint.m_x + toPoint.m_y * lateral.m_y;
		LegoFloat widthB = record->m_widthB;
		LegoFloat widthA = record->m_widthA;
		if (offset >= 0.0f) {
			distance = offset;
			share = m_forward != 0 ? offset / widthA : offset / widthB;
			steer = share - share * g_mechAISteerShare + steer;
		}
		else {
			distance = -offset;
			share = m_forward != 0 ? distance / widthB : distance / widthA;
			steer -= (share - share * g_mechAISteerShare);
		}

		if (distance < g_mechAICloseDistance && share > g_mechAISharpTurnShare && m_speed > g_mechAICoastSpeed) {
			Buttons() |= e_buttonBrake;
			steer = (m_traitSteering + 1.0f) * steer;
			m_timer += p_elapsed;
		}
		else if (share > 1.0f) {
			Buttons() &= ~e_buttonAccelerate;
			steer = (1.0f + m_traitSteering) * steer;
			m_timer += p_elapsed;
		}
		else {
			Buttons() &= ~e_buttonBrake;
			Buttons() |= e_buttonAccelerate;
			Buttons() &= ~e_buttonReverse;
			m_timer = 0.0f;
		}

		// The speed band: a route point with share 0 has none.
		slowShare = (LegoU16) record->m_unk0x20;
		if (slowShare > 0) {
			LegoFloat scale = 1.0f - 0.00125f * slowShare;
			LegoFloat coastSpeed = (45.0f - g_mechAICoastSpeed) * scale + g_mechAICoastSpeed;
			LegoFloat brakeSpeed = (45.0f - g_mechAIBrakeSpeed) * scale + g_mechAIBrakeSpeed;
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

		if (m_timer > g_mechAITurnDelay) {
			m_previousSection = m_section;
			m_previousRecord = m_unk0x6c;
			m_supervisor->FindAIRoutePosition(&m_section, (LegoS32*) &m_unk0x6c, GetObjectPosition(m_mobile));
			m_state = e_stateRecovering;
		}
	}

	SetSteering(GetControl(), steer);
}

// The recovering state: walk at the current route point (aiming 4 below the
// mobile's height), blending in the route direction within four of the
// point's narrower half widths; within one it is driving again.
// STUB: LEGORACERS2 0x0045a4e0
void MechAIObject::ReturnToRoute()
{
	if (m_supervisor->m_sectionCount > 0 && m_section != NULL) {
		m_stuckTime += g_currentSimulationStep * 0.2f;
		const AIRouteRecord* record = &m_section->m_records[m_unk0x6c];
		m_steerDirection = record->m_position;
		Vector3 position = *GetObjectPosition(m_mobile);
		position.m_y -= 4.0f;
		m_steerDirection.m_x -= position.m_x;
		m_steerDirection.m_y -= position.m_y;
		m_steerDirection.m_z -= position.m_z;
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

// Sorts the neighbours by how far ahead they are, then reacts to the first
// one, by kind in the order of g_mechAITargetKinds, whose reaction succeeds.
// Only for a mobile of kind 3.
// STUB: LEGORACERS2 0x0045a740
void MechAIObject::ChooseTarget()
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
	for (const LegoS32* kind = g_mechAITargetKinds; kind < g_mechAITargetKinds + 2; kind++) {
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

extern const LegoFloat g_mechAISwerveAngle;

extern const LegoFloat g_mechAISwerveMinimumSpeed;

// Swerves past m_target (not below 5 units of speed, and only when it is on
// the boss's path): turns the route direction by up to 50 degrees away from
// it, more the closer it is to the middle of the path, braking at speed.
// STUB: LEGORACERS2 0x0045a8c0
LegoBool32 MechAIObject::SwerveAroundTarget()
{
	if (m_speed < g_mechAISwerveMinimumSpeed) {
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
	LegoFloat angle = KeepFloatOrder(g_pi * (1.0f / 180.0f)) * g_mechAISwerveAngle;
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
	if (m_speed > g_mechAIBrakeSpeed) {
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
// STUB: LEGORACERS2 0x0045ab70
LegoBool32 MechAIObject::PassTarget()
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
	if (ClassifyAIObjectDirection(this, NULL, &targetForward, &fromTarget, &up) != 0) {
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
// race 10 above the current route point facing along the route, or else 2
// above the last saved restart point.
// Retail 0x0045ae60 (inside the inventory entry at 0x0045ab70).
void MechAIObject::Restart()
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
		position.m_y += 10.0f;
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

static void __fastcall RestartMechAIObject(GameObject* p_object, void*)
{
	((MechAIObject*) p_object)->Restart();
}

// Slot +0x6c of both boss tables: retail's slot is cCarAIObject's HasArrived
// (0x00455d10), which reads +0x2a4.
LegoU32 __fastcall HasBossAIObjectArrived(GameObject* p_object, void*)
{
	return ((CarAIObject*) p_object)->HasArrived();
}

// In a race, every 25 frames: compares the direction of travel along the
// route with the direction to the racer's next checkpoint, and turns round
// after 1.5 s of walking the wrong way. After the last lap it walks forwards.
// FUNCTION: LEGORACERS2 0x0045b060
void MechAIObject::CheckDirection(LegoFloat p_elapsed)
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
	if (m_wrongWayTime > g_mechAITurnDelay) {
		m_forward = m_forward == 0;
		m_wrongWayTime = 0.0f;
	}
}

static const LegoChar* __fastcall GetMechAIFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// GLOBAL: LEGORACERS2 0x0053225c
static const GameObjectFactoryDispatch g_mechAIObjectFactoryDispatch = {
	&GetMechAIFactoryClassName,
	&ConstructMechAIObject,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct MechAIObjectFactoryRegistration : GameObjectFactoryEntry {
	MechAIObjectFactoryRegistration() : GameObjectFactoryEntry("cMechAIObject") { m_vtable = &g_mechAIObjectFactoryDispatch; }
};

// Registered by the static initializer at 0x004598c0.
// GLOBAL: LEGORACERS2 0x0056f828
static MechAIObjectFactoryRegistration g_mechAIObjectFactoryRegistration;

// Seconds before the start timer and the wrong-way check act. Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00532234
extern const LegoFloat g_mechAITurnDelay = 1.5f;

// Share of the steering correction kept.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00532224
extern const LegoFloat g_mechAISteerShare = 0.5f;

// Distance under which a sharp turn brakes.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00532228
extern const LegoFloat g_mechAICloseDistance = 9.0f;

// Steering share that counts as a sharp turn.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x0053222c
extern const LegoFloat g_mechAISharpTurnShare = 0.7f;

// Swerve angle in degrees.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00532230
extern const LegoFloat g_mechAISwerveAngle = 50.0f;

// Lowest coasting speed.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00532240
extern const LegoFloat g_mechAICoastSpeed = 15.0f;

// Lowest braking speed; also the swerve speed limit.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00532244
extern const LegoFloat g_mechAIBrakeSpeed = 30.0f;

// Slowest speed at which the boss swerves.
// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00532250
extern const LegoFloat g_mechAISwerveMinimumSpeed = 5.0f;
