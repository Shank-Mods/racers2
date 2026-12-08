#include "game/ai/bonusaiobject.h"

#include "floatorder.h"
#include "game/ai/caraiobject.h"
#include "game/ai/mechaiobject.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/race/legocar.h"
#include "game/race/legoracer.h"
#include "game/session/gamecontrollersession.h"
#include "math/matrix3.h"
#include "memory/memoryheap.h"
#include "physics/dynamics/physicallifecycle.h"
#include "physics/timing/simulationtiming.h"

#include <math.h>
#include <new.h>

extern LegoFloat g_currentSimulationStep; // 0x005790d4, game/runtime/gamemovement.cpp

extern LegoU32 g_unk0x00572f94; // 0x00572f94, game/pause/pausedetector.cpp

typedef void(__fastcall* BonusAIAction)(GameObject*, void*);
typedef LegoU32(__fastcall* BonusAIValue)(GameObject*, void*);
typedef void(__fastcall* BonusAITwoArguments)(GameObject*, void*, LegoU32, LegoU32);

// Object table 0x00531fd4: the GameObject slots and the AI object slots +0x50
// to +0x6c, laid out like cCarAIObject's (game/ai/caraiobject.cpp).
struct BonusAIObjectDispatch {
	GameObjectDispatchView m_base;
	BonusAIAction m_reset;             // 0x50
	BonusAIValue m_size;               // 0x54
	BonusAIAction m_findRoutePosition; // 0x58, nothing to do
	BonusAIAction m_resetStartTimer;   // 0x5c, nothing to do
	BonusAIAction m_restart;           // 0x60
	BonusAITwoArguments m_driveToPoint; // 0x64, nothing to do
	BonusAIAction m_resumeDriving;     // 0x68
	BonusAIValue m_hasArrived;         // 0x6c
};
DECOMP_SIZE_ASSERT(BonusAIObjectDispatch, 0x70);

GameObject* __fastcall DestroyBonusAIObject(GameObject* p_object, void*, LegoU32 p_flags);
static void __fastcall InitializeBonusAIObject(GameObject* p_object, void*);
static LegoU32 __fastcall UpdateBonusAIObject(GameObject* p_object, void*, LegoFloat p_elapsed);
static void __fastcall ResetBonusAIObject(GameObject* p_object, void*);
// Slot +0x54 is the menu manager's shared "return 0x2b4" (0x0041c3f0),
// which is also sizeof(BonusAIObject).
LegoU32 __fastcall MenuManagerAllocationSizeBridge(GameObject*, void*);
static void __fastcall RestartBonusAIObject(GameObject* p_object, void*);
static LegoU32 __fastcall HasBonusAIObjectArrived(GameObject* p_object, void*);

// GLOBAL: LEGORACERS2 0x00531fd4
static const BonusAIObjectDispatch g_bonusAIObjectDispatch = {
	{&DestroyBonusAIObject,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeBonusAIObject,
	 &GameObjectBaseTrue,
	 (GameObjectDispatchView::ValueArgument) &UpdateBonusAIObject,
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
	&ResetBonusAIObject,
	&MenuManagerAllocationSizeBridge,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&RestartBonusAIObject,
	&GameObjectBaseNoOpTwoArguments,
	&ResumeAIObjectDriving,
	&HasBonusAIObjectArrived
};

static inline const BonusAIObjectDispatch* GetBonusAIDispatch(const BonusAIObject* p_object)
{
	return (const BonusAIObjectDispatch*) p_object->m_vtable;
}

// Live cBonusAIObject instances; each takes the next number as its instance.
// GLOBAL: LEGORACERS2 0x0056f7c0
LegoS32 g_bonusAIObjectCount;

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

static inline void SetVector(Vector3* p_vector, LegoFloat p_x, LegoFloat p_y, LegoFloat p_z)
{
	p_vector->m_x = p_x;
	p_vector->m_y = p_y;
	p_vector->m_z = p_z;
}

// The squared length in the ground plane.
static inline LegoFloat FlatLengthSquared(const Vector3* p_vector)
{
	return p_vector->m_z * p_vector->m_z + p_vector->m_x * p_vector->m_x;
}

static inline LegoFloat LengthSquared(const Vector3* p_vector)
{
	return p_vector->m_x * p_vector->m_x + p_vector->m_y * p_vector->m_y + p_vector->m_z * p_vector->m_z;
}

// Retail 0x00454cb0 (factory slot +0x04; inside the inventory entry at 0x00454c90).
static GameObject* __fastcall ConstructBonusAIObject(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(BonusAIObject));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) BonusAIObject(p_template);
}

// STUB: LEGORACERS2 0x00454ce0
BonusAIObject::BonusAIObject(GameObjectTemplate* p_template) : AIObject(e_gameObjectClass9, p_template)
{
	// Retail clears the two axes with RacerControlData::SetAxis.
	RacerControlData* control = GetControl();
	control->m_axes[0] = 0;
	control->m_axes[1] = 0;
	control->m_buttons[0] = 0;
	control->m_buttons[1] = 0;
	m_vtable = &g_bonusAIObjectDispatch.m_base;
	m_instance = ++g_bonusAIObjectCount;
}

// Slot +0x10: retail's slot is cCarAIObject's Initialize (0x00455d60), which
// only runs the GameObject set-up and calls slot +0x50.
static void __fastcall InitializeBonusAIObject(GameObject* p_object, void*)
{
	((CarAIObject*) p_object)->Initialize();
}

// Slot +0x6c: retail's slot is cCarAIObject's HasArrived (0x00455d10), which
// reads +0x2a4.
static LegoU32 __fastcall HasBonusAIObjectArrived(GameObject* p_object, void*)
{
	return ((CarAIObject*) p_object)->HasArrived();
}

// The destructor is written out here, as retail has it in line.
// FUNCTION: LEGORACERS2 0x00454d40
GameObject* __fastcall DestroyBonusAIObject(GameObject* p_object, void*, LegoU32 p_flags)
{
	p_object->m_vtable = &g_bonusAIObjectDispatch.m_base;
	g_bonusAIObjectCount--;
	p_object->~GameObject();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// Slot +0x50: the start of a bonus game. Takes the first route section, a
// one second start delay, the top speed from the difficulty and the mobile's
// place as the restart point.
// Retail 0x00454d80 (inside the inventory entry at 0x00454d40).
void BonusAIObject::Reset()
{
	m_neighbourRangeSquared = 40.0f * 40.0f;
	if (m_supervisor->m_sectionCount > 0) {
		m_section = m_supervisor->m_sections[0];
		m_unk0x6c = 0;
	}

	LegoFloat halfSpeed = 18.0f * 0.5f;
	SetVector(&m_steerDirection, 0.0f, 0.0f, 1.0f);
	m_state = e_stateStarting;
	m_frame = m_instance;
	m_timer = 1.0f;
	m_speed = 0.0f;
	m_airTime = 0.0f;
	m_recoverTime = 0.0f;
	// Retail's grouping (VC6 would factor it into (difficulty + 1) * half).
	m_topSpeed = KeepFloatOrder(halfSpeed * GetGameControllerSession()->m_unk0x20) + halfSpeed;
	m_chaseCooldown = 0.0f;
	m_previousDistance = 0.0f;

	m_restartPosition = *GetObjectPosition(m_mobile);
	m_restartOrientation = *GetObjectOrientation(m_mobile);

	Buttons() &= ~e_buttonAccelerate;
	Buttons() &= ~e_buttonBrake;
	Buttons() &= ~e_buttonReverse;
	GetControl()->m_axes[0] = 0;
	GetControl()->m_axes[1] = 0;
}

static void __fastcall ResetBonusAIObject(GameObject* p_object, void*)
{
	((BonusAIObject*) p_object)->Reset();
}

// Slot +0x18. Only runs on a track with a route. The frame counter runs 1..5:
// the neighbours are gathered on frame 4, the route position advances on odd
// frames, and on even frames the speed is measured and, unless chasing, the
// player is looked for. Then the state machine steers.
// Retail 0x00454eb0 (inside the inventory entry at 0x00454d40).
LegoU32 BonusAIObject::Update(LegoFloat p_elapsed)
{
	if (m_supervisor->m_sectionCount > 0 && m_section != NULL) {
		m_frame++;
		if (m_frame == 4) {
			GatherAIObjectNeighbours(this, NULL);
		}
		if ((m_frame & 1) != 0) {
			Vector3 heading;
			GetRotationColumn(GetObjectRotation(m_mobile), 2, &heading);
			m_supervisor->AdvanceAIRoutePosition(
				&m_section,
				(LegoS32*) &m_unk0x6c,
				GetObjectPosition(m_mobile),
				&heading,
				TRUE,
				FALSE,
				NULL
			);
		}
		else {
			Vector3 velocity = GetObjectBody(m_mobile)->m_linearVelocity;
			if (velocity.m_y * velocity.m_y + velocity.m_z * velocity.m_z + velocity.m_x * velocity.m_x < 0.001f) {
				m_speed = 0.0f;
			}
			else {
				m_speed = velocity.Normalize();
			}
			if (m_state != e_stateChasing) {
				LookForPlayer();
			}
		}
		if (m_frame == 5) {
			m_frame = 0;
		}

		if (m_state == e_stateChasing) {
			ChasePlayer(p_elapsed);
		}
		else if (m_state == e_stateRecovering) {
			ReturnToRoute();
		}

		if (m_state == e_stateStarting) {
			m_timer -= p_elapsed;
			if (m_timer < 0.0f) {
				m_supervisor->FindAIRoutePosition(&m_section, (LegoS32*) &m_unk0x6c, GetObjectPosition(m_mobile));
				m_state = e_stateDriving;
			}
		}
		else {
			Steer(p_elapsed);
		}
	}

	if (m_chaseCooldown > 0.0f) {
		m_chaseCooldown -= p_elapsed;
	}
	return 1;
}

static LegoU32 __fastcall UpdateBonusAIObject(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	return ((BonusAIObject*) p_object)->Update(p_elapsed);
}

// Steers towards the route direction (while driving) or m_steerDirection: the
// angle between the car's forward axis and the target direction in the
// ground plane, as a share of 90 degrees, signed by the side. While driving it
// also pulls towards the route point's line (the signed distance across the
// route as a share of that side's half width, times 0.3), accelerates and
// brakes above the top speed. After 0.6 s with no wheel on the ground it
// brakes and centres the steering.
// STUB: LEGORACERS2 0x00455070
void BonusAIObject::Steer(LegoFloat p_elapsed)
{
	const AIRouteRecord* record = &m_section->m_records[m_unk0x6c];

	Vector3 direction;
	if (m_state == e_stateDriving) {
		Vector3 heading;
		GetRotationColumn(GetObjectRotation(m_mobile), 2, &heading);
		m_supervisor->GetAIRouteDirection(
			&m_section,
			(const LegoS32*) &m_unk0x6c,
			GetObjectPosition(m_mobile),
			TRUE,
			&direction,
			FALSE,
			heading
		);
	}
	else {
		direction = m_steerDirection;
	}

	Vector3 forward;
	GetRotationColumn(GetObjectRotation(m_mobile), 2, &forward);
	forward.m_y = 0.0f;
	direction.m_y = 0.0f;
	if (FlatLengthSquared(&direction) < 0.001f) {
		SetVector(&direction, 0.0f, 0.0f, 1.0f);
	}
	if (FlatLengthSquared(&forward) < 0.001f) {
		SetVector(&forward, 0.0f, 0.0f, 1.0f);
	}
	forward.Normalize();
	direction.Normalize();

	LegoFloat cosine = direction.m_z * forward.m_z + direction.m_x * forward.m_x + direction.m_y * forward.m_y;
	if (cosine > 1.0f) {
		cosine = 1.0f;
	}
	else if (cosine < -1.0f) {
		cosine = -1.0f;
	}
	LegoFloat steering = (LegoFloat) acos(cosine) / (3.1415927f * (1.0f / 180.0f) * 90.0f);

	Vector3 right;
	GetRotationColumn(GetObjectRotation(m_mobile), 0, &right);
	right.m_y = 0.0f;
	if (FlatLengthSquared(&right) < 0.001f) {
		SetVector(&right, 1.0f, 0.0f, 0.0f);
	}
	right.Normalize();
	if (direction.m_z * right.m_z + direction.m_x * right.m_x + direction.m_y * right.m_y < 0.0f) {
		steering = -steering;
	}

	if (m_state == e_stateDriving) {
		const Vector3* position = GetObjectPosition(m_mobile);
		Vector3 offset;
		offset.m_x = record->m_position.m_x - position->m_x;
		offset.m_y = 0.0f;
		offset.m_z = record->m_position.m_z - position->m_z;

		// The route's sideways axis: its direction turned a quarter in the ground plane.
		Vector3 across;
		across.m_x = record->m_direction.m_z;
		across.m_y = 0.0f;
		across.m_z = -record->m_direction.m_x;
		across.Normalize();

		LegoFloat lateral = across.m_z * offset.m_z + across.m_x * offset.m_x + across.m_y * offset.m_y;
		if (lateral >= 0.0f) {
			LegoFloat share = lateral / record->m_widthA;
			steering = share - share * 0.7f + steering;
		}
		else {
			LegoFloat share = -lateral / record->m_widthB;
			steering = steering - (share - share * 0.7f);
		}

		Buttons() &= ~e_buttonBrake;
		Buttons() |= e_buttonAccelerate;
		Buttons() &= ~e_buttonReverse;
		m_timer = 0.0f;
		if (m_speed > m_topSpeed) {
			Buttons() |= e_buttonBrake;
		}
	}

	if (((LegoCar*) m_mobile)->m_wheelsOnGround == 0) {
		m_airTime += p_elapsed;
		if (m_airTime > 0.6f) {
			steering = 0.0f;
			Buttons() |= e_buttonBrake;
		}
	}
	else {
		m_airTime = 0.0f;
	}

	if (steering < -1.0f) {
		steering = -1.0f;
	}
	else if (steering > 1.0f) {
		steering = 1.0f;
	}
	GetControl()->m_axes[0] = (LegoS8) (LegoS32) (steering * 127.0f);
}

// State 7: drives straight at the current route point until it is within the
// narrower half width of it, then follows the route again. After five
// seconds of trying the car is put back on the route (slot +0x60).
// STUB: LEGORACERS2 0x004554e0
void BonusAIObject::ReturnToRoute()
{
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
	}

	m_recoverTime += g_currentSimulationStep;
	if (m_recoverTime > 5.0f) {
		DecompThiscallVoid(&GetBonusAIDispatch(this)->m_restart, this);
	}
	Buttons() |= e_buttonAccelerate;
	Buttons() &= ~e_buttonBrake;
	Buttons() &= ~e_buttonReverse;
}

// State 3: drives at the player's car. The chase ends (and the car drives back
// to the route, with a ten second wait before the next chase) when the chase
// timer runs out (it only counts down while the player gets away) or the
// player is no longer in front. Within 4 units it lets go of the accelerator.
// STUB: LEGORACERS2 0x00455610
void BonusAIObject::ChasePlayer(LegoFloat p_elapsed)
{
	Vector3 forward;
	GetRotationColumn(GetObjectRotation(m_mobile), 2, &forward);
	m_steerDirection = *GetBodyPosition(m_target);
	const Vector3* position = GetObjectPosition(m_mobile);
	m_steerDirection.m_x -= position->m_x;
	m_steerDirection.m_y -= position->m_y;
	m_steerDirection.m_z -= position->m_z;
	if (LengthSquared(&m_steerDirection) < 0.001f) {
		SetVector(&m_steerDirection, 0.0f, 0.0f, 1.0f);
	}
	LegoFloat distance = m_steerDirection.Normalize();
	if (distance > m_previousDistance) {
		m_timer -= p_elapsed;
	}
	m_previousDistance = distance;

	Vector3 up;
	SetVector(&up, 0.0f, 1.0f, 0.0f);
	LegoS32 side = DecompThiscallFunction(&ClassifyAIObjectDirection, this, &forward, &m_steerDirection, &up);
	if (m_timer < 0.0f || side != 0) {
		m_recoverTime = 0.0f;
		m_chaseCooldown = 10.0f;
		m_state = e_stateRecovering;
	}

	Buttons() |= e_buttonAccelerate;
	Buttons() &= ~e_buttonBrake;
	Buttons() &= ~e_buttonReverse;
	if (distance < 4.0f) {
		Buttons() &= ~e_buttonAccelerate;
	}
}

// Starts a 20 second chase when the player's car is within 40 units
// (m_neighbourRangeSquared) and in front, unless the game is paused or the
// last chase ended less than ten seconds ago. The player is the session's
// first racer (+0x28).
// STUB: LEGORACERS2 0x004557a0
void BonusAIObject::LookForPlayer()
{
	if (g_unk0x00572f94 != 0 || m_chaseCooldown > 0.0f) {
		return;
	}
	LegoRacer* player = (LegoRacer*) GetGameControllerSession()->m_unk0x28[0];
	m_target = (PhysicalLifecycleState*) player->m_mobile->m_lifecycle0x54;
	const Vector3* target = GetBodyPosition(m_target);
	const Vector3* position = GetObjectPosition(m_mobile);
	Vector3 offset;
	offset.m_x = position->m_x - target->m_x;
	offset.m_y = position->m_y - target->m_y;
	offset.m_z = position->m_z - target->m_z;
	if (LengthSquared(&offset) > m_neighbourRangeSquared) {
		return;
	}

	Vector3 forward;
	GetRotationColumn(GetObjectRotation(m_mobile), 2, &forward);
	Vector3 toTarget = *GetBodyPosition(m_target);
	position = GetObjectPosition(m_mobile);
	toTarget.m_x -= position->m_x;
	toTarget.m_y -= position->m_y;
	toTarget.m_z -= position->m_z;
	Vector3 up;
	SetVector(&up, 0.0f, 1.0f, 0.0f);
	if (DecompThiscallFunction(&ClassifyAIObjectDirection, this, &forward, &toTarget, &up) == 0) {
		m_timer = 20.0f;
		m_state = e_stateChasing;
	}
}

// Slot +0x60: puts the car back on the current route point, 2 above it and
// facing along the route, and follows the route again. Unlike cCarAIObject's
// restart there is no kill-zone check, repair or camera cut.
// Retail 0x00455900 (inside the inventory entry at 0x004557a0).
void BonusAIObject::Restart()
{
	const AIRouteRecord* record = &m_section->m_records[m_unk0x6c];
	m_restartPosition = record->m_position;
	m_restartPosition.m_y += 2.0f;
	Vector3 direction = record->m_direction;
	Vector3 origin;
	Vector3 up;
	SetVector(&up, 0.0f, 1.0f, 0.0f);
	SetVector(&origin, 0.0f, 0.0f, 0.0f);
	m_restartOrientation.LookAt(&direction, &origin, &up, 0);

	Vector3 position = m_restartPosition;
	Quaternion orientation = m_restartOrientation;

	typedef void(__fastcall * SetBodyPosition)(PhysicalLifecycleState*, void*, const Vector3*);
	typedef void(__fastcall * SetBodyOrientation)(PhysicalLifecycleState*, void*, const Quaternion*);
	typedef void(__fastcall * BodyAction)(PhysicalLifecycleState*, void*);
	typedef void(__fastcall * CarStun)(GameObject*, void*, LegoFloat);

	GameObject* mobile = m_mobile;
	PhysicalLifecycleState* body = GetObjectBody(mobile);
	const LegoU8* bodySlots = (const LegoU8*) body->m_base.m_vtable;
	if (GetObjectKind(mobile) != 3) {
		DecompThiscallVoid((const SetBodyPosition*) (bodySlots + 0x20), body, &position);
		DecompThiscallVoid((const SetBodyOrientation*) (bodySlots + 0x24), body, &orientation);
		DecompThiscallVoid((const BodyAction*) (bodySlots + 0x4c), body);
	}
	else {
		LegoCar* car = (LegoCar*) mobile;
		LegoRacer* racer = (LegoRacer*) car->m_racer;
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
	}

	m_state = e_stateDriving;
	m_unk0x26c = 0;
	Buttons() &= ~e_buttonAccelerate;
	Buttons() &= ~e_buttonBrake;
	Buttons() &= ~e_buttonReverse;
}

static void __fastcall RestartBonusAIObject(GameObject* p_object, void*)
{
	((BonusAIObject*) p_object)->Restart();
}

static const LegoChar* __fastcall GetBonusAIFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// GLOBAL: LEGORACERS2 0x00531fc4
static const GameObjectFactoryDispatch g_bonusAIObjectFactoryDispatch = {
	&GetBonusAIFactoryClassName,
	&ConstructBonusAIObject,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct BonusAIObjectFactoryRegistration : GameObjectFactoryEntry {
	BonusAIObjectFactoryRegistration() : GameObjectFactoryEntry("cBonusAIObject") { m_vtable = &g_bonusAIObjectFactoryDispatch; }
};

// Registered by the static initializer at 0x00454c90.
// GLOBAL: LEGORACERS2 0x0056f788
static BonusAIObjectFactoryRegistration g_bonusAIObjectFactoryRegistration;
