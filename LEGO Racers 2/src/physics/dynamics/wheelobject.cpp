#include "physics/dynamics/wheelobject.h"

#include "frontend/preview/cardisplay.h"
#include "game/character/charactervisual.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/race/carbase.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisioncontacts.h"
#include "physics/dynamics/cachedconstraint.h"
#include "physics/dynamics/physicallifecycle.h"
#include "scene/objects/foyermodelrender.h"

#include <math.h>
#include <new.h>

void ReleaseFoyerModelRenderBase(GameObject* p_object);
extern const GameObjectDispatchView g_characterVisualHeadDispatch;
extern const PhysicalLifecycleDispatch g_characterVisualHeadLifecycleDispatch;
extern LegoFloat g_currentSimulationStep;

// A wheel placed on a car ("cWheel", type 9; PS2 Wheel). Each frame (slot
// +0x20) the wheel measures how far its anchor on the parent is from the
// point it touches along the suspension axis, turns that into a spring and
// damper force (at most 20000), adds the sideways grip force that cancels the
// contact point's slip, and applies both through its constraint; then it
// spins up from the car's drive and brake (UpdateWheelSpin) and places
// itself below the anchor. Slot +0x24 re-attaches a wheel knocked off its
// car and counts the frames the wheel has (not) been driving, keeping the
// car's contact mask current. The debug cCar's horn button knocks the wheel
// off its car.

static LegoU32 __fastcall GetWheelSize(GameObject*, void*);
static void __fastcall UpdateWheelSpin(WheelObject* p_wheel, void*, LegoFloat p_length, LegoFloat p_torque);
static LegoU32 __fastcall MarkWheelContact(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact);
static LegoU32 __fastcall MoveWheelLifecycle(PhysicalLifecycleState* p_state, void*);
static LegoU32 __fastcall ApplyWheelLifecycleForces(PhysicalLifecycleState* p_state, void*);

// Retail table 0x00536864.
static const WheelDispatch g_wheelDispatch = {
	{&DestroyWheel,
	 &GameObjectBaseApplyChildTransform,
	 &AttachWheel,
	 &DetachWheel,
	 &InitializeWheel,
	 &GameObjectBaseTrue,
	 &GameObjectBaseZeroOneArgument,
	 &CarDisplayModelRemove,
	 &MoveWheel,
	 &ApplyWheelForces,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &DrawFoyerModelRenderObject,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 (GameObjectDispatchView::Update) &UpdateFoyerModelRenderRegion},
	&GetWheelSize
};

#define WHEEL_CALLBACK(p_function) ((void(__cdecl*)())(p_function))
// Retail table 0x00536814.
extern const PhysicalLifecycleDispatch g_wheelLifecycleDispatch = {
	{WHEEL_CALLBACK(&IsLifecycleActive),
	 WHEEL_CALLBACK(&GetLifecycleParentValue),
	 WHEEL_CALLBACK(&GameObjectBaseTrue),
	 WHEEL_CALLBACK(&CarDisplayLifecycleCopyTargetData),
	 WHEEL_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 WHEEL_CALLBACK(&GetLifecyclePosition),
	 WHEEL_CALLBACK(&GetLifecycleRotation),
	 WHEEL_CALLBACK(&GetLifecycleOrientation),
	 WHEEL_CALLBACK(&SetLifecyclePosition),
	 WHEEL_CALLBACK(&SetLifecycleOrientation),
	 WHEEL_CALLBACK(&GetLifecycleParent),
	 WHEEL_CALLBACK(&MoveWheelLifecycle),
	 WHEEL_CALLBACK(&ApplyWheelLifecycleForces),
	 WHEEL_CALLBACK(&MarkWheelContact),
	 WHEEL_CALLBACK(&TakeWheelContact),
	 WHEEL_CALLBACK(&GameObjectBaseNoOpTwoArguments),
	 WHEEL_CALLBACK(&CaptureLifecycleTransform),
	 WHEEL_CALLBACK(&GetCapturedLifecycleTransform),
	 WHEEL_CALLBACK(&DestroyWheelLifecycle),
	 WHEEL_CALLBACK(&ClearWheelMotion)}
};
#undef WHEEL_CALLBACK

// Retail table 0x00536810.
extern const ConstraintBaseDispatch g_wheelConstraintDispatch = {&DestroyWheelConstraint};

// Retail 0x0067b6ac, set at start-up by 0x004cc810.
LegoFloat g_wheelFullTurn = 3.14159265f + 3.14159265f;

// Also the car wheel's slot +0x00 (the two destructors are identical).
// STUB: LEGORACERS2 0x0044b360
GameObject* __fastcall DestroyWheel(GameObject* p_object, void*, LegoU32 p_flags)
{
	((WheelObject*) p_object)->~WheelObject();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// Retail 0x0044ca30 (lifecycle slot +0x48; inside the inventory entry at
// 0x0044c750), shared with the car wheel.
GameObject* __fastcall DestroyWheelLifecycle(PhysicalLifecycleState* p_state, void*, LegoU32 p_flags)
{
	return DestroyWheel(WheelFromPhysical(p_state), NULL, p_flags);
}

// Retail 0x0044ca40 (constraint slot +0x00), shared with the car wheel.
CachedConstraint* __fastcall DestroyWheelConstraint(CachedConstraint* p_constraint, void*, LegoU32 p_flags)
{
	return (CachedConstraint*) DestroyWheel(
		(GameObject*) ((LegoU8*) p_constraint - offsetof(WheelObject, m_constraint)),
		NULL,
		p_flags
	);
}

// STUB: LEGORACERS2 0x004cc820
WheelObject::WheelObject(GameObjectTemplate* p_template) : GameObject(0x900, p_template, (LegoU8*) this + 0x58)
{
	InitializeCharacterVisualHeadBase(this, p_template);
	new (m_constraint) CachedConstraint();
	const WheelObjectTemplate* record = (const WheelObjectTemplate*) p_template;
	m_steeringScale = record->m_steeringScale;
	m_brakeScale = record->m_brakeScale;
	m_driveScale = record->m_driveScale;
	m_suspensionAxis = record->m_suspensionAxis;
	m_axle = record->m_axle;
	m_radius = record->m_radius;
	m_springRate = -record->m_springRate;
	m_damping = -record->m_damping;
	m_restLength = record->m_restLength;
	m_grip = record->m_grip;
	m_spinResponse = record->m_spinResponse;
	m_contactHeightScale = record->m_contactHeightScale;
	m_axisFlags = record->m_axisFlags;
	m_vtable = &g_wheelDispatch.m_base;
	*(const PhysicalLifecycleDispatch**) &m_physical = &g_wheelLifecycleDispatch;
	*(const ConstraintBaseDispatch**) m_constraint = &g_wheelConstraintDispatch;
}

WheelObject::~WheelObject()
{
	*(const ConstraintBaseDispatch**) m_constraint = &g_constraintBaseDispatch;
	m_vtable = &g_characterVisualHeadDispatch;
	*(const PhysicalLifecycleDispatch**) &m_physical = &g_characterVisualHeadLifecycleDispatch;
	ReleaseFoyerModelRenderBase(this);
}

// Retail 0x004cc930 (slot +0x50; inside the inventory entry at 0x004cc820).
static LegoU32 __fastcall GetWheelSize(GameObject*, void*)
{
	return sizeof(WheelObject);
}

// PS2 Wheel::InitialiseObject.
// STUB: LEGORACERS2 0x004cc940
void __fastcall InitializeWheel(GameObject* p_object, void*)
{
	WheelObject* wheel = (WheelObject*) p_object;
	InitializeFoyerModelRenderObject(wheel);
	wheel->m_flags = (wheel->m_flags & 0xffe03fff) | 0x2000;
	wheel->m_contactNormal.m_x = 0.0f;
	wheel->m_contactNormal.m_y = 0.0f;
	wheel->m_contactNormal.m_z = 0.0f;
	wheel->m_contactSequence = 0;
	wheel->m_contactPenetration = 0.0f;
	wheel->m_spinAngle = 0.0f;
	wheel->m_spinSpeed = 0.0f;
	wheel->m_groundObject = NULL;
	wheel->m_attachedParent = NULL;
	wheel->m_partner = NULL;
	wheel->m_contactFrames = 0;
	wheel->m_inContact = 0;
	wheel->m_slipSpeed = 0.0f;
	wheel->m_suspensionLength = wheel->m_restLength;
	wheel->m_attachedOffset.m_x = -99999.0f;
	wheel->m_attachedOffset.m_y = -99999.0f;
	wheel->m_attachedOffset.m_z = -99999.0f;
}

// Retail 0x004cca10 (slot +0x08; inside the inventory entry at 0x004cc940):
// remembers the parent and the offset it was attached at.
void __fastcall AttachWheel(GameObject* p_object, void*)
{
	WheelObject* wheel = (WheelObject*) p_object;
	wheel->m_attachedParent = wheel->m_parent;
	wheel->m_attachedOffset = wheel->m_physical.m_parentOffset;
}

// Retail 0x004cca40 (slot +0x0c).
void __fastcall DetachWheel(GameObject* p_object, void*)
{
	((WheelObject*) p_object)->m_attachedParent = NULL;
}

// The car the wheel is fitted to.
// FUNCTION: LEGORACERS2 0x004cca50
GameObject* __fastcall GetWheelParent(GameObject* p_object, void*)
{
	return p_object->m_parent;
}

// Retail 0x004cca60 (lifecycle slot +0x34; inside the inventory entry at
// 0x004cca50): a wheel with a parent marks its contacts.
static LegoU32 __fastcall MarkWheelContact(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact)
{
	if (WheelFromPhysical(p_state)->m_parent != NULL) {
		p_contact->m_flags = 0x20;
	}
	return 0;
}

static LegoBool32 IsContactBodyActive(GameLifecycleComponent* p_body)
{
	PhysicalLifecycleState* body = (PhysicalLifecycleState*) p_body;
	return body->GetTransformDispatch()->m_isActive(body, NULL, 0);
}

// Lifecycle slot +0x38. Until the wheel has taken a contact this movement
// step, a contact with a body that is not moving is kept in the constraint;
// one pushed up far enough is the step's contact.
// STUB: LEGORACERS2 0x004cca80
LegoU32 __fastcall TakeWheelContact(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact)
{
	WheelObject* wheel = WheelFromPhysical(p_state);
	if (wheel->m_parent == NULL) {
		return 0;
	}
	if (IsContactBodyActive(p_contact->m_first) && IsContactBodyActive(p_contact->m_second)) {
		return 0;
	}
	if (wheel->m_contactSequence == g_gameMovementSequence) {
		return 0;
	}
	wheel->GetConstraint()->CopyContact(p_contact);
	wheel->m_contactNormal = p_contact->m_normal;
	wheel->m_contactPenetration = p_contact->m_penetration;
	if (!(wheel->m_contactNormal.m_y < 0.25f)) {
		wheel->m_contactSequence = g_gameMovementSequence;
	}
	return 0;
}

// PS2 Wheel::ApplyForces (slot +0x24). A wheel knocked off is put back on
// the car it was attached to, at the same offset. The wheel is in contact
// when it took one this movement step; m_inContact flips (and the car's
// contact mask with it) on the first frame the wheel starts or stops driving.
// STUB: LEGORACERS2 0x004ccb10
LegoU32 __fastcall ApplyWheelForces(GameObject* p_object, void*)
{
	WheelObject* wheel = (WheelObject*) p_object;
	if (wheel->m_parent != wheel->m_attachedParent) {
		Vector3 offset = wheel->m_attachedOffset;
		if (wheel->m_parent != NULL) {
			wheel->ClearParent(1);
		}
		wheel->SetParent(wheel->m_attachedParent, 1);
		wheel->m_attachedOffset = offset;
	}
	GetWheelParent(wheel, NULL);
	CarBase* car = (CarBase*) wheel->m_parent;
	if (car == NULL) {
		return ApplyPhysicalLifecycleDampingAndGravity(&wheel->m_physical, NULL);
	}
	if (wheel->m_contactSequence != g_gameMovementSequence) {
		if (wheel->m_inContact == 0) {
			wheel->m_contactFrames++;
			return 0;
		}
		wheel->m_inContact = 0;
		wheel->m_contactFrames = 0;
		if (car != NULL) {
			car->m_wheelContacts &= ~wheel->m_axisFlags;
		}
		return 0;
	}
	if (wheel->m_inContact != 0) {
		wheel->m_contactFrames++;
	}
	else {
		wheel->m_inContact = 1;
		wheel->m_contactFrames = 0;
		if (car != NULL) {
			car->m_wheelContacts |= wheel->m_axisFlags;
		}
	}
	wheel->GetEndpoint(0)->UpdateWorldOffset();
	wheel->GetEndpoint(1)->UpdateWorldOffset();
	return 0;
}

// PS2 Wheel::Move (slot +0x20).
// STUB: LEGORACERS2 0x004ccc40
LegoU32 __fastcall MoveWheel(GameObject* p_object, void*)
{
	WheelObject* wheel = (WheelObject*) p_object;
	if (wheel->m_parent == NULL) {
		return IntegratePhysicalLifecycleMotion(&wheel->m_physical, NULL);
	}
	CarBase* car = (CarBase*) GetWheelParent(wheel, NULL);
	if (car->m_stallTime > 0.0f) {
		typedef void(__fastcall * ClearMotion)(PhysicalLifecycleState*, void*);
		((ClearMotion) ((const PhysicalLifecycleDispatch*) wheel->m_physical.m_base.m_vtable)->m_slots[19])(
			&wheel->m_physical,
			NULL
		);
	}
	if ((car->m_wheelContacts & wheel->m_axisFlags) == 0) {
		UpdateWheelSpin(wheel, NULL, wheel->m_restLength, 0.0f);
		wheel->m_groundObject = NULL;
		wheel->m_slipSpeed = 0.0f;
		if (PollCarHornButton(car, NULL)) {
			wheel->ClearParent(0);
		}
		return 1;
	}

	PhysicalLifecycleState* body = (PhysicalLifecycleState*) wheel->m_parent->m_lifecycle0x54;
	Vector3 axis = wheel->m_suspensionAxis;
	axis.FUN_004a4e00(body->GetTransformDispatch()->m_rotation(body, NULL));
	LegoU32 groundIndex = wheel->GetEndpoint(0)->m_body == body ? 1 : 0;
	ConstraintEndpoint* ground = wheel->GetEndpoint(groundIndex);
	wheel->m_groundObject = ground->m_body->m_base.m_owner;
	Vector3 groundPosition;
	ground->GetWorldPosition(&groundPosition);

	// Suspension length: the anchor's distance from the contact point along
	// the axis, at most twice the rest length.
	Vector3 delta = wheel->m_attachedOffset;
	delta.FUN_004a4e00(body->GetTransformDispatch()->m_rotation(body, NULL));
	const Vector3* origin = body->GetTransformDispatch()->m_position(body, NULL);
	delta.m_x += origin->m_x;
	delta.m_y += origin->m_y;
	delta.m_z += origin->m_z;
	delta.m_x -= groundPosition.m_x;
	delta.m_y -= groundPosition.m_y;
	delta.m_z -= groundPosition.m_z;
	LegoFloat length = delta.m_z * axis.m_z + delta.m_y * axis.m_y + axis.m_x * delta.m_x;
	if (length > wheel->m_restLength + wheel->m_restLength) {
		length = wheel->m_restLength + wheel->m_restLength;
	}
	if (length < 0.0f) {
		length = 0.0f;
	}

	Vector3 groundVelocity;
	ground->GetPointVelocity(&groundVelocity);
	Vector3 anchorVelocity;
	wheel->m_physical.GetParentVelocityAtOffset(&wheel->m_attachedOffset, &anchorVelocity);
	LegoFloat closing = (anchorVelocity.m_z - groundVelocity.m_z) * axis.m_z +
						(anchorVelocity.m_y - groundVelocity.m_y) * axis.m_y +
						(anchorVelocity.m_x - groundVelocity.m_x) * axis.m_x;
	LegoFloat force = closing * wheel->m_damping + (length - wheel->m_restLength) * wheel->m_springRate;
	if (force < 0.0f) {
		force = 0.0f;
	}
	else if (force > 20000.0f) {
		force = 20000.0f;
	}
	Vector3 suspensionForce;
	suspensionForce.m_x = axis.m_x * force;
	suspensionForce.m_y = axis.m_y * force;
	suspensionForce.m_z = axis.m_z * force;
	if (suspensionForce.m_z * wheel->m_contactNormal.m_z + suspensionForce.m_y * wheel->m_contactNormal.m_y +
			suspensionForce.m_x * wheel->m_contactNormal.m_x <=
		0.0f) {
		suspensionForce.m_x = 0.0f;
		suspensionForce.m_y = 0.0f;
		suspensionForce.m_z = 0.0f;
		force = 0.0f;
		length = wheel->m_restLength;
	}
	LegoFloat grip = wheel->m_grip;

	// The contact point's slip: its velocity relative to the ground plus the
	// rolling speed, in the contact plane.
	Quaternion orientation;
	GetWheelSteeringRotation(wheel, NULL, &orientation, FALSE);
	orientation.MultiplyRight(body->GetTransformDispatch()->m_orientation(body, NULL));
	Matrix3 rotation;
	rotation.FUN_004a4d30(&orientation.m_x);
	CachedConstraint* constraint = wheel->GetConstraint();
	Vector3 slip;
	constraint->GetVelocityDifference(&slip);
	slip.m_x *= -1.0f;
	slip.m_y *= -1.0f;
	slip.m_z *= -1.0f;
	Vector3 rolling;
	rolling.m_z = wheel->m_axle.m_x * wheel->m_suspensionAxis.m_y - wheel->m_suspensionAxis.m_x * wheel->m_axle.m_y;
	rolling.m_x = wheel->m_suspensionAxis.m_z * wheel->m_axle.m_y - wheel->m_axle.m_z * wheel->m_suspensionAxis.m_y;
	rolling.m_y = wheel->m_axle.m_z * wheel->m_suspensionAxis.m_x - wheel->m_suspensionAxis.m_z * wheel->m_axle.m_x;
	rolling.FUN_004a4e00(&rotation);
	wheel->m_rollingVelocity = rolling;
	LegoFloat rollingSpeed = wheel->m_spinSpeed * wheel->m_radius;
	wheel->m_rollingVelocity.m_x *= rollingSpeed;
	wheel->m_rollingVelocity.m_y *= rollingSpeed;
	wheel->m_rollingVelocity.m_z *= rollingSpeed;
	slip.m_x += wheel->m_rollingVelocity.m_x;
	slip.m_y += wheel->m_rollingVelocity.m_y;
	slip.m_z += wheel->m_rollingVelocity.m_z;
	Vector3 sideForce;
	sideForce.m_x = 0.0f;
	sideForce.m_y = 0.0f;
	sideForce.m_z = 0.0f;
	LegoFloat torque = 0.0f;
	LegoFloat normalPart = -(slip.m_z * wheel->m_contactNormal.m_z + slip.m_y * wheel->m_contactNormal.m_y +
							 slip.m_x * wheel->m_contactNormal.m_x);
	slip.m_x = normalPart * wheel->m_contactNormal.m_x + slip.m_x;
	slip.m_y = normalPart * wheel->m_contactNormal.m_y + slip.m_y;
	slip.m_z = normalPart * wheel->m_contactNormal.m_z + slip.m_z;
	LegoFloat slipSpeed = (LegoFloat) sqrt(slip.m_y * slip.m_y + slip.m_z * slip.m_z + slip.m_x * slip.m_x);
	wheel->m_slipSpeed = slipSpeed;

	// Grip: a force against the slip, up to grip * load (ramped in below a
	// slip of 0.25), whose turning moment drives the wheel's spin.
	if (slipSpeed > 0.0001f) {
		LegoFloat traction = grip * force;
		if (slipSpeed < 0.25f) {
			traction *= slipSpeed * 4.0f;
		}
		traction /= slipSpeed;
		sideForce.m_x = traction * slip.m_x;
		sideForce.m_y = slip.m_y * traction;
		sideForce.m_z = slip.m_z * traction;
		torque = -((sideForce.m_z * rolling.m_z + sideForce.m_y * rolling.m_y + sideForce.m_x * rolling.m_x) *
				   wheel->m_radius);
	}

	ConstraintEndpoint* anchor = wheel->GetEndpoint(1 - groundIndex);
	Vector3 anchorPosition = anchor->m_localPosition;
	anchorPosition.m_y *= wheel->m_contactHeightScale;
	anchor->m_localPosition = anchorPosition;
	anchor->UpdateWorldOffset();

	// The grip comes in over the first ten frames of driving (averaged with
	// the partner wheel on the axle).
	LegoS32 frames = wheel->m_contactFrames;
	WheelObject* partner = wheel->m_partner;
	if (partner != NULL && partner->m_inContact != 0) {
		frames = (partner->m_contactFrames + frames) >> 1;
	}
	LegoFloat ramp = (LegoFloat) frames * 0.1f;
	if (ramp > 1.0f) {
		ramp = 1.0f;
	}
	sideForce.m_x *= ramp;
	sideForce.m_y *= ramp;
	sideForce.m_z *= ramp;
	if (wheel->m_inContact != 0) {
		constraint->m_force = suspensionForce;
		constraint->m_force.m_x += sideForce.m_x;
		constraint->m_force.m_y += sideForce.m_y;
		constraint->m_force.m_z += sideForce.m_z;
		constraint->ApplyForces(0);
	}
	UpdateWheelSpin(wheel, NULL, length, torque);
	if (car != NULL && PollCarHornButton(car, NULL)) {
		wheel->ClearParent(0);
	}
	return 1;
}

// The wheel's steering turn: half the parent's steering angle (scaled by the
// wheel's share) around the parent's up axis, or for p_local around the
// wheel's own Y axis, half a turn more for the wheels mirrored on the other
// side (axis bits 0x10 and 0x40).
// STUB: LEGORACERS2 0x004cd2d0
void __fastcall GetWheelSteeringRotation(WheelObject* p_wheel, void*, Quaternion* p_result, LegoBool32 p_local)
{
	CarBase* car = (CarBase*) GetWheelParent(p_wheel, NULL);
	LegoFloat angle;
	if (car != NULL) {
		angle = GetCarSteering(car, NULL, p_wheel->m_steeringScale);
	}
	else {
		angle = 0.0f;
	}
	if (p_local) {
		if ((p_wheel->m_axisFlags & 0x50) != 0) {
			angle += 3.14159265f;
		}
		LegoFloat half = angle * 0.5f;
		p_result->m_x = 0.0f;
		p_result->m_y = (LegoFloat) sin(half);
		p_result->m_z = 0.0f;
		p_result->m_w = (LegoFloat) cos(half);
		return;
	}
	LegoFloat half = angle * 0.5f;
	LegoFloat sine = (LegoFloat) sin(half);
	const Matrix3* rotation = car->m_physical.GetTransformDispatch()->m_rotation(&car->m_physical, NULL);
	p_result->m_x = rotation->m_values[0][1] * sine;
	p_result->m_y = rotation->m_values[1][1] * sine;
	p_result->m_z = rotation->m_values[2][1] * sine;
	p_result->m_w = (LegoFloat) cos(half);
}

// The wheel's spin: friction (100 plus the speed plus the car's brake)
// against the turning moment from the ground, plus the car's drive; a spin
// that would cross zero is left just past it. Then the wheel is placed on its
// suspension (smoothed over eight frames) below the anchor, turned by the
// steering and the spin angle.
// STUB: LEGORACERS2 0x004cd3e0
static void __fastcall UpdateWheelSpin(WheelObject* p_wheel, void*, LegoFloat p_length, LegoFloat p_torque)
{
	const LegoFloat pi = 3.14159265f;
	LegoFloat drive = 0.0f;
	CarBase* car = (CarBase*) GetWheelParent(p_wheel, NULL);
	LegoFloat friction;
	if (car != NULL) {
		friction = GetCarBrake(car, NULL, p_wheel->m_brakeScale);
	}
	else {
		friction = 0.0f;
	}
	LegoFloat spin = p_wheel->m_spinSpeed;
	friction = friction + (LegoFloat) fabs(spin) + 100.0f;
	if (spin < 0.0f) {
		friction = -friction;
	}
	LegoFloat net = p_torque - friction;
	if (car != NULL) {
		drive = -GetCarDrive(car, NULL, p_wheel->m_driveScale, spin);
	}
	spin = g_currentSimulationStep * p_wheel->m_spinResponse * drive + p_wheel->m_spinSpeed;
	p_wheel->m_spinSpeed = spin;
	LegoFloat next = g_currentSimulationStep * p_wheel->m_spinResponse * net + spin;
	if (!(spin < 0.001f) && next < 0.001f) {
		next = -0.001f;
	}
	if (!(spin > -0.001f) && next > -0.001f) {
		next = 0.001f;
	}
	p_wheel->m_spinSpeed = next;
	LegoFloat turn = next * g_currentSimulationStep + p_wheel->m_spinAngle;
	p_wheel->m_spinAngle = turn;
	if (turn > pi + pi) {
		p_wheel->m_spinAngle = turn - (pi + pi);
	}
	if (p_wheel->m_spinAngle < 0.0f) {
		p_wheel->m_spinAngle = pi + pi + p_wheel->m_spinAngle;
	}
	LegoFloat drawnAngle = p_wheel->m_spinAngle;
	if ((p_wheel->m_axisFlags & 0x50) != 0) {
		drawnAngle = pi + pi - p_wheel->m_spinAngle;
	}

	LegoFloat length = (p_length - p_wheel->m_suspensionLength) * 0.125f + p_wheel->m_suspensionLength;
	p_wheel->m_suspensionLength = length;
	LegoFloat drop = -(length - p_wheel->m_radius);
	Vector3 offset = p_wheel->m_suspensionAxis;
	offset.m_x *= drop;
	offset.m_y *= drop;
	offset.m_z *= drop;
	offset.m_x += p_wheel->m_attachedOffset.m_x;
	offset.m_y += p_wheel->m_attachedOffset.m_y;
	offset.m_z += p_wheel->m_attachedOffset.m_z;
	p_wheel->m_physical.m_parentOffset = offset;

	LegoFloat half = drawnAngle * 0.5f;
	Quaternion spinRotation;
	spinRotation.m_y = 0.0f;
	spinRotation.m_z = 0.0f;
	spinRotation.m_x = (LegoFloat) sin(half);
	spinRotation.m_w = (LegoFloat) cos(half);
	Quaternion orientation;
	GetWheelSteeringRotation(p_wheel, NULL, &orientation, TRUE);
	orientation.MultiplyRight(&spinRotation);
	p_wheel->m_physical.m_parentOrientation = orientation;
}

// Retail 0x004cd6a0 (lifecycle slot +0x4c; inside the inventory entry at
// 0x004cd3e0): stops the body and the wheel's spin.
void __fastcall ClearWheelMotion(PhysicalLifecycleState* p_state, void*)
{
	ClearLifecycleMotion(p_state, NULL);
	WheelFromPhysical(p_state)->m_spinSpeed = 0.0f;
}

static const LegoChar* __fastcall GetWheelFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004cd750 (inside the inventory entry at 0x004cd730).
static GameObject* __fastcall ConstructWheel(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(WheelObject));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) WheelObject(p_template);
}

// Retail 0x004cd780 (lifecycle slot +0x2c).
static LegoU32 __fastcall MoveWheelLifecycle(PhysicalLifecycleState* p_state, void*)
{
	return MoveWheel(WheelFromPhysical(p_state), NULL);
}

// Retail 0x004cd790 (lifecycle slot +0x30).
static LegoU32 __fastcall ApplyWheelLifecycleForces(PhysicalLifecycleState* p_state, void*)
{
	return ApplyWheelForces(WheelFromPhysical(p_state), NULL);
}

// Retail table 0x005368bc.
static const GameObjectFactoryDispatch g_wheelFactoryDispatch = {
	&GetWheelFactoryClassName,
	&ConstructWheel,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct WheelFactoryRegistration : GameObjectFactoryEntry {
	WheelFactoryRegistration() : GameObjectFactoryEntry("cWheel") { m_vtable = &g_wheelFactoryDispatch; }
};

// Registered by the static initializer at 0x004cd730.
// GLOBAL: LEGORACERS2 0x0067b690
static WheelFactoryRegistration g_wheelFactoryRegistration;
