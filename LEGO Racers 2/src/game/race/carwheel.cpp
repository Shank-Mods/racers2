#include "game/race/carwheel.h"

#include "core/strings/charbuffer24.h"
#include "frontend/preview/cardisplay.h"
#include "game/character/charactercollisioneffects.h"
#include "game/character/charactervisualbehavior.h"
#include "game/character/charactervisualbodylifecycle.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameeventnames.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/race/carbase.h"
#include "game/race/legocar.h"
#include "game/session/gamecontrollersession.h"
#include "game/state/gamerandom.h"
#include "math/floatabs.h"
#include "math/floatround.h"
#include "math/matrix3.h"
#include "math/quaternion.h"
#include "physics/collision/collisioncontacts.h"
#include "scene/effects/effectsmanager.h"
#include "scene/effects/skideffects.h"
#include "scene/objects/foyermodelrender.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <math.h>
#include <new.h>
#include <string.h>

extern LegoFloat g_currentSimulationStep;

// The racer's wheel ("Car x Wheel x"). It moves like a WheelObject with these
// differences: the ground's material (the terrain's at the car, or the
// touched object's) is offered to the racer's current surface, a kind-100
// surface holds the wheel to any face within 45 degrees of the racer's up
// axis for five frames, the spring force is capped at 25000 and is not
// clamped at zero, the grip is scaled by the racer's catch-up factor and the
// car's grip, and sideways grip is dropped while the car is stopped (flag 8).
// The racer's surface flags turn on skid marks (bit 1) and, on the rear
// wheels, ice cracks (bit 0); a powered racer, or one going faster than 50
// mph, leaves tyre tracks from the rear wheels. A driving rear wheel also
// throws up the surface's dust at its contacts.

// LegoRacer fields the wheels read (see game/race/legoracer.h).
static inline GameObject* GetCarWheelRacer(GameObject* p_car)
{
	return ((LegoCar*) p_car)->m_racer;
}

static inline CharacterContactMaterial* GetRacerSurface(GameObject* p_racer)
{
	return (CharacterContactMaterial*) ((LegoU8*) p_racer + 0xe4);
}

static inline LegoU32& GetCarDriveFlags(GameObject* p_car)
{
	return ((LegoCar*) p_car)->m_driveFlags;
}

// A colour given byte by byte.
struct CarWheelColor {
	CarWheelColor(LegoU8 p_first, LegoU8 p_second, LegoU8 p_third, LegoU8 p_fourth);
	LegoU8 m_bytes[4];
};

static LegoU32 __fastcall GetCarWheelSize(GameObject*, void*);
void __fastcall InitializeCarWheel(GameObject* p_object, void*);
static void __fastcall ApplyCarWheelChildTransform(
	GameObject* p_object,
	void*,
	LegoU32 p_position,
	LegoU32 p_orientation
);
static LegoU32 __fastcall TakeCarWheelContact(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact);
static LegoU32 __fastcall MarkCarWheelContact(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact);
static void __fastcall ForwardCarWheelEvent(GameObject* p_object, void*, LegoU32 p_name, LegoU32 p_value);
static void __fastcall EmitCarWheelContactDust(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact);
static LegoU32 __fastcall MoveCarWheelLifecycle(PhysicalLifecycleState* p_state, void*);
static LegoU32 __fastcall ApplyCarWheelLifecycleForces(PhysicalLifecycleState* p_state, void*);

// GLOBAL: LEGORACERS2 0x00531a88
static const WheelDispatch g_carWheelDispatch = {
	{&DestroyWheel,
	 &ApplyCarWheelChildTransform,
	 &AttachWheel,
	 &DetachWheel,
	 &InitializeCarWheel,
	 &GameObjectBaseTrue,
	 &GameObjectBaseZeroOneArgument,
	 &CarDisplayModelRemove,
	 &MoveCarWheel,
	 &ApplyCarWheelForces,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &DrawFoyerModelRenderObject,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &ForwardCarWheelEvent,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 (GameObjectDispatchView::Update) &UpdateFoyerModelRenderRegion},
	&GetCarWheelSize
};

#define CAR_WHEEL_CALLBACK(p_function) ((void(__cdecl*)())(p_function))
// GLOBAL: LEGORACERS2 0x00531a38
static const PhysicalLifecycleDispatch g_carWheelLifecycleDispatch = {
	{CAR_WHEEL_CALLBACK(&IsLifecycleActive),
	 CAR_WHEEL_CALLBACK(&GetLifecycleParentValue),
	 CAR_WHEEL_CALLBACK(&GameObjectBaseZero), // 0x08 can sleep: 0x00403910, never
	 CAR_WHEEL_CALLBACK(&CarDisplayLifecycleCopyTargetData),
	 CAR_WHEEL_CALLBACK(&EmitCarWheelContactDust),
	 CAR_WHEEL_CALLBACK(&GetLifecyclePosition),
	 CAR_WHEEL_CALLBACK(&GetLifecycleRotation),
	 CAR_WHEEL_CALLBACK(&GetLifecycleOrientation),
	 CAR_WHEEL_CALLBACK(&SetLifecyclePosition),
	 CAR_WHEEL_CALLBACK(&SetLifecycleOrientation),
	 CAR_WHEEL_CALLBACK(&GetLifecycleParent),
	 CAR_WHEEL_CALLBACK(&MoveCarWheelLifecycle),
	 CAR_WHEEL_CALLBACK(&ApplyCarWheelLifecycleForces),
	 CAR_WHEEL_CALLBACK(&MarkCarWheelContact),
	 CAR_WHEEL_CALLBACK(&TakeCarWheelContact),
	 CAR_WHEEL_CALLBACK(&GameObjectBaseNoOpTwoArguments),
	 CAR_WHEEL_CALLBACK(&CaptureLifecycleTransform),
	 CAR_WHEEL_CALLBACK(&GetCapturedLifecycleTransform),
	 CAR_WHEEL_CALLBACK(&DestroyWheelLifecycle),
	 CAR_WHEEL_CALLBACK(&ClearWheelMotion)}
};
#undef CAR_WHEEL_CALLBACK

// GLOBAL: LEGORACERS2 0x00531a34
static const ConstraintBaseDispatch g_carWheelConstraintDispatch = {&DestroyWheelConstraint};

// Called by LegoCar's InitialiseObject for each of the four wheels.
// STUB: LEGORACERS2 0x0044b2f0
CarWheel::CarWheel(GameObjectTemplate* p_template)
	: WheelObject(p_template), m_skid(0.3f, 0.8f, 8.0f, 15.0f)
{
	m_surfaceFrames = 0;
	m_vtable = &g_carWheelDispatch.m_base;
	*(const PhysicalLifecycleDispatch**) &m_physical = &g_carWheelLifecycleDispatch;
	*(const ConstraintBaseDispatch**) m_constraint = &g_carWheelConstraintDispatch;
}

// Retail 0x0044b350 (slot +0x50; inside the inventory entry at 0x0044b2f0).
static LegoU32 __fastcall GetCarWheelSize(GameObject*, void*)
{
	return sizeof(CarWheel);
}

// Slot +0x20.
// STUB: LEGORACERS2 0x0044b3d0
LegoU32 __fastcall MoveCarWheel(GameObject* p_object, void*)
{
	CarWheel* wheel = (CarWheel*) p_object;
	CarBase* car = (CarBase*) wheel->m_parent;
	GameObject* racer = GetCarWheelRacer(car);
	CharacterContactMaterial* surface = GetRacerSurface(racer);
	if (car->m_stallTime > 0.0f) {
		typedef void(__fastcall * ClearMotion)(PhysicalLifecycleState*, void*);
		((ClearMotion) ((const PhysicalLifecycleDispatch*) wheel->m_physical.m_base.m_vtable)->m_slots[19])(
			&wheel->m_physical,
			NULL
		);
	}
	if (wheel->m_surfaceFrames > 0) {
		wheel->m_surfaceFrames--;
	}
	if ((car->m_wheelContacts & wheel->m_axisFlags) == 0) {
		wheel->UpdateSpin(wheel->m_restLength, 0.0f);
		wheel->m_groundObject = NULL;
		wheel->m_slipSpeed = 0.0f;
		wheel->m_skid.EndSkidMark();
		return 1;
	}

	Vector3 suspensionForce;
	suspensionForce.m_x = 0.0f;
	suspensionForce.m_y = 0.0f;
	suspensionForce.m_z = 0.0f;
	PhysicalLifecycleState* body = (PhysicalLifecycleState*) wheel->m_parent->m_lifecycle0x54;
	const Matrix3* rotation = body->GetTransformDispatch()->m_rotation(body, NULL);
	Vector3 axis = wheel->m_suspensionAxis;
	axis.FUN_004a4e00(rotation);
	Vector3 carPosition = *car->m_physical.GetTransformDispatch()->m_position(&car->m_physical, NULL);
	LegoU32 groundIndex = wheel->GetEndpoint(0)->m_body == body ? 1 : 0;
	ConstraintEndpoint* ground = wheel->GetEndpoint(groundIndex);
	ConstraintEndpoint* anchor = wheel->GetEndpoint(1 - groundIndex);
	wheel->m_groundObject = ground->m_body->m_base.m_owner;

	// Offer the ground's material to the racer's surface: the terrain's at
	// the car (sampled once per frame by the first wheel on it), or the
	// touched object's. The higher kind wins.
	if (surface != NULL) {
		CharacterContactMaterial material;
		material.m_values.m_x = 1.0f;
		material.m_values.m_y = 0.0f;
		material.m_values.m_z = 0.0f;
		new (&material.m_color) CarWheelColor(0, 0, 0, 0);
		material.m_kind = 0;
		material.m_flags = 2;
		GameObject* terrain = (GameObject*) g_gameControllerSession->m_unk0x48;
		if (terrain != NULL && wheel->m_groundObject == terrain && (GetCarDriveFlags(car) & 1) == 0) {
			GetCarDriveFlags(car) |= 1;
			PhysicalLifecycleState* terrainState = (PhysicalLifecycleState*) ((LegoU8*) terrain + 0x58);
			typedef void(__fastcall * GetMaterial)(
				PhysicalLifecycleState*,
				void*,
				CharacterContactMaterial*,
				const Vector3*,
				LegoFloat
			);
			GetMaterial getMaterial = *(GetMaterial*) ((const LegoU8*) terrainState->m_base.m_vtable + 0x0c);
			getMaterial(terrainState, NULL, &material, &carPosition, 1.0f);
			if ((LegoS16) material.m_kind >= (LegoS16) surface->m_kind) {
				*surface = material;
			}
		}
		if ((GetCarDriveFlags(car) & 1) == 0) {
			PhysicalLifecycleState* ground = (PhysicalLifecycleState*) wheel->m_groundObject->m_lifecycle0x54;
			const CharacterContactMaterial* other = ground->GetCharacterContactMaterial();
			if (other != NULL) {
				if (other->m_kind == 100) {
					wheel->m_surfaceFrames = 5;
				}
				GetCarDriveFlags(car) |= 2;
				if ((LegoS16) other->m_kind >= (LegoS16) surface->m_kind) {
					*surface = *other;
				}
			}
		}
	}

	// Suspension length and force (see MoveWheel).
	Vector3 groundPosition;
	ground->GetWorldPosition(&groundPosition);
	Vector3 offset = wheel->m_attachedOffset;
	offset.FUN_004a4e00(rotation);
	Vector3 delta;
	delta.m_x = offset.m_x + carPosition.m_x - groundPosition.m_x;
	delta.m_y = offset.m_y + carPosition.m_y - groundPosition.m_y;
	delta.m_z = offset.m_z + carPosition.m_z - groundPosition.m_z;
	// The sums of three products below are split into two statements: VC6
	// (no /Op) reorders a single three-term sum, and retail's order (x, z,
	// then y here) decides the rounding the physics depends on.
	LegoFloat length = axis.m_x * delta.m_x + delta.m_z * axis.m_z;
	length += delta.m_y * axis.m_y;
	if (length < 0.0f) {
		length = 0.0f;
	}
	else if (length > wheel->m_restLength + wheel->m_restLength) {
		length = wheel->m_restLength + wheel->m_restLength;
	}
	const Vector3* angular = &body->m_worldAngularVelocity;
	const Vector3* linear = &body->m_linearVelocity;
	Vector3 anchorVelocity;
	anchorVelocity.m_x = linear->m_x + (offset.m_z * angular->m_y - offset.m_y * angular->m_z);
	anchorVelocity.m_y = linear->m_y + (offset.m_x * angular->m_z - offset.m_z * angular->m_x);
	anchorVelocity.m_z = linear->m_z + (offset.m_y * angular->m_x - offset.m_x * angular->m_y);
	Vector3 groundVelocity;
	ground->GetPointVelocity(&groundVelocity);
	LegoFloat closing =
		(anchorVelocity.m_x - groundVelocity.m_x) * axis.m_x + (anchorVelocity.m_z - groundVelocity.m_z) * axis.m_z;
	closing += (anchorVelocity.m_y - groundVelocity.m_y) * axis.m_y;
	LegoFloat force = closing * wheel->m_damping + (length - wheel->m_restLength) * wheel->m_springRate;
	if (force > 0.0f) {
		if (force > 25000.0f) {
			force = 25000.0f;
		}
		suspensionForce.m_x = axis.m_x * force;
		suspensionForce.m_y = axis.m_y * force;
		suspensionForce.m_z = axis.m_z * force;
	}
	LegoFloat along =
		suspensionForce.m_z * wheel->m_contactNormal.m_z + suspensionForce.m_y * wheel->m_contactNormal.m_y;
	along += suspensionForce.m_x * wheel->m_contactNormal.m_x;
	if (along <= 0.0f) {
		suspensionForce.m_x = 0.0f;
		suspensionForce.m_y = 0.0f;
		suspensionForce.m_z = 0.0f;
		force = 0.0f;
		length = wheel->m_restLength;
	}
	LegoFloat grip = wheel->m_grip;

	// Slip at the contact point (see MoveWheel); the wheel's frame uses the
	// body's rotation matrix.
	Quaternion orientation;
	wheel->GetWheelSteeringRotation(&orientation, FALSE);
	Quaternion bodyOrientation;
	bodyOrientation.FromMatrix(rotation);
	orientation.MultiplyRight(&bodyOrientation);
	Matrix3 wheelRotation;
	wheelRotation.FUN_004a4d30(&orientation.m_x);
	CachedConstraint* constraint = wheel->GetConstraint();
	Vector3 slip;
	constraint->GetVelocityDifference(&slip);
	slip.m_x *= -1.0f;
	slip.m_y *= -1.0f;
	slip.m_z *= -1.0f;
	Vector3 rolling;
	rolling.m_z = wheel->m_suspensionAxis.m_y * wheel->m_axle.m_x - wheel->m_suspensionAxis.m_x * wheel->m_axle.m_y;
	rolling.m_x = wheel->m_axle.m_y * wheel->m_suspensionAxis.m_z - wheel->m_suspensionAxis.m_y * wheel->m_axle.m_z;
	rolling.m_y = wheel->m_suspensionAxis.m_x * wheel->m_axle.m_z - wheel->m_axle.m_x * wheel->m_suspensionAxis.m_z;
	rolling.FUN_004a4e00(&wheelRotation);
	wheel->m_rollingVelocity = rolling;
	LegoFloat rollingSpeed = wheel->m_spinSpeed * wheel->m_radius;
	wheel->m_rollingVelocity.m_x *= rollingSpeed;
	wheel->m_rollingVelocity.m_y *= rollingSpeed;
	wheel->m_rollingVelocity.m_z *= rollingSpeed;
	slip.m_x += wheel->m_rollingVelocity.m_x;
	slip.m_y += wheel->m_rollingVelocity.m_y;
	slip.m_z += wheel->m_rollingVelocity.m_z;
	LegoFloat normalPart = slip.m_z * wheel->m_contactNormal.m_z + slip.m_y * wheel->m_contactNormal.m_y;
	normalPart += slip.m_x * wheel->m_contactNormal.m_x;
	normalPart = -normalPart;
	slip.m_x = normalPart * wheel->m_contactNormal.m_x + slip.m_x;
	slip.m_y = normalPart * wheel->m_contactNormal.m_y + slip.m_y;
	slip.m_z = normalPart * wheel->m_contactNormal.m_z + slip.m_z;
	Vector3 sideForce;
	sideForce.m_x = 0.0f;
	sideForce.m_y = 0.0f;
	sideForce.m_z = 0.0f;
	LegoFloat torque = 0.0f;
	wheel->m_slipSpeed = (LegoFloat) sqrt(slip.Dot(&slip));
	LegoFloat slipSpeed = (LegoFloat) sqrt(slip.Dot(&slip));

	// Grip: up to grip * load * the racer's catch-up * the car's grip,
	// ramped in below a slip of 2.
	if (slipSpeed > 0.0001f) {
		LegoFloat catchUp = *(LegoFloat*) ((LegoU8*) racer + 0x128);
		LegoFloat carGrip = ((LegoCar*) car)->GetGripScale();
		// Retail multiplies in this order: ((grip * force) * catch-up) * car grip.
		LegoFloat traction = grip * force;
		traction *= catchUp;
		traction *= carGrip;
		if (slipSpeed < 2.0f) {
			traction *= slipSpeed * 0.5f;
		}
		traction /= slipSpeed;
		sideForce.m_x = traction * slip.m_x;
		sideForce.m_y = slip.m_y * traction;
		sideForce.m_z = slip.m_z * traction;
		torque = sideForce.m_x * rolling.m_x + sideForce.m_z * rolling.m_z;
		torque += sideForce.m_y * rolling.m_y;
		torque = -(torque * wheel->m_radius);
	}

	Vector3 anchorPosition = anchor->m_localPosition;
	anchorPosition.m_y *= wheel->m_contactHeightScale;
	anchor->m_localPosition = anchorPosition;
	anchor->UpdateWorldOffset();
	LegoBool32 rearWheel = wheel->m_axisFlags == 0x40 || wheel->m_axisFlags == 0x80;
	constraint->m_force = suspensionForce;
	if ((car->m_controlFlags & 8) != 8) {
		constraint->m_force.m_x += sideForce.m_x;
		constraint->m_force.m_y += sideForce.m_y;
		constraint->m_force.m_z += sideForce.m_z;
	}
	constraint->ApplyForces(0);

	CharacterContactMaterial* racerSurface = (CharacterContactMaterial*) ((LegoCar*) car)->m_racerGrip;
	if ((racerSurface->m_flags & 2) != 0) {
		LegoU32 color;
		LegoU8* channels = (LegoU8*) &color;
		channels[LR2_WORD_BYTE(0)] = 0xc8;
		channels[LR2_WORD_BYTE(1)] = 0xc8;
		channels[LR2_WORD_BYTE(2)] = 0xc8;
		channels[LR2_WORD_BYTE(3)] = 0x20;
		wheel->m_skid.UpdateSkidMark(&groundPosition, &wheel->m_contactNormal, &color, wheel->m_slipSpeed);
	}
	else {
		wheel->m_skid.EndSkidMark();
	}
	racerSurface = (CharacterContactMaterial*) ((LegoCar*) car)->m_racerGrip;
	if ((racerSurface->m_flags & 1) != 0 && rearWheel) {
		wheel->m_skid.UpdateIceCrack(&groundPosition, &wheel->m_contactNormal);
	}
	else {
		wheel->m_skid.EndIceCrack();
	}

	// Tyre tracks from the rear wheels of a powered or fast racer, while the
	// racer's mobile is upright.
	if (rearWheel && racer != NULL) {
		LegoBool32 powered = *(LegoFloat*) ((LegoU8*) racer + 0x194) != 0.0f;
		LegoU32 style = 0;
		LegoBool32 emit = FALSE;
		if (((LegoCar*) car)->m_speedScale != 0.0f) {
			const Vector3* velocity =
				(const Vector3*) ((LegoU8*) *(GameObject**) ((LegoU8*) racer + 0x1e8) + 0x118);
			LegoFloat speed = (LegoFloat) sqrt(velocity->m_x * velocity->m_x + velocity->m_y * velocity->m_y +
											   velocity->m_z * velocity->m_z);
			// Metres per second to miles per hour, retail's 0x400f31cd (the
			// shorter 2.23741f is 0x400f31ba).
			if (speed * 2.237414598464966f > 50.0f) {
				style = 1;
				emit = TRUE;
			}
		}
		if (!emit && powered) {
			emit = TRUE;
		}
		if (emit) {
			GameObject* mobile = *(GameObject**) ((LegoU8*) racer + 0x1e8);
			Matrix3 mobileRotation;
			mobileRotation.FUN_004a4d30((const LegoFloat*) ((LegoU8*) mobile->m_unk0x48 + 0x8c));
			// The mobile's up axis (the matrix's second column, retail reads
			// +0x4, +0x10, +0x1c): no trail once the car leans past ~75 degrees.
			Vector3 direction;
			direction.m_x = mobileRotation.m_values[0][1];
			direction.m_y = mobileRotation.m_values[1][1];
			direction.m_z = mobileRotation.m_values[2][1];
			if (direction.m_y > 0.25f) {
				DecompThiscallFunctionVoid(&AddCharacterFootstepTrail, ((EffectsManager*) g_gameController.m_effectsManager)->m_flameTrails, &groundPosition, &direction, wheel != NULL ? (GameLifecycleComponent*) &wheel->m_physical : NULL, style);
			}
		}
	}
	wheel->UpdateSpin(length, torque);
	return 1;
}

// FUNCTION: LEGORACERS2 0x0044bda0
CarWheelColor::CarWheelColor(LegoU8 p_first, LegoU8 p_second, LegoU8 p_third, LegoU8 p_fourth)
{
	m_bytes[0] = p_first;
	m_bytes[1] = p_second;
	m_bytes[2] = p_third;
	m_bytes[3] = p_fourth;
}

// Slot +0x10.
// FUNCTION: LEGORACERS2 0x0044bdc0
void __fastcall InitializeCarWheel(GameObject* p_object, void*)
{
	DecompThiscallFunctionVoid(&InitializeWheel, p_object);
	((CarWheel*) p_object)->m_surfaceFrames = 0;
}

// Places the wheel on the car's drawn body: its suspension offset (plus the
// two drawing offsets) in the body node's frame, tilted with the racer.
// Retail 0x0044bde0 (slot +0x04; inside the inventory entry at 0x0044bdc0).
static void __fastcall ApplyCarWheelChildTransform(
	GameObject* p_object,
	void*,
	LegoU32 p_position,
	LegoU32 p_orientation
)
{
	CarWheel* wheel = (CarWheel*) p_object;
	if (wheel->m_parent == NULL) {
		wheel->ApplyChildTransform((const LegoFloat*) p_position, (const LegoFloat*) p_orientation);
		return;
	}
	Quaternion orientation = *(const Quaternion*) p_orientation;
	LegoU8* node = (LegoU8*) wheel->m_parent->m_unk0x48;
	GameObject* racer = GetCarWheelRacer(GetWheelParent(wheel, NULL));
	Quaternion tilt = *(const Quaternion*) ((LegoU8*) racer + 0x13c);
	orientation.MultiplyRight(&tilt);
	Vector3 position = wheel->m_physical.m_parentOffset;
	position.m_x = position.m_x + wheel->m_unk0x294.m_x - wheel->m_unk0x2a0.m_x;
	position.m_y = position.m_y + wheel->m_unk0x294.m_y - wheel->m_unk0x2a0.m_y;
	position.m_z = position.m_z + wheel->m_unk0x294.m_z - wheel->m_unk0x2a0.m_z;
	Matrix3 nodeRotation;
	nodeRotation.FUN_004a4d30((const LegoFloat*) (node + 0x8c));
	position.FUN_004a4e00(&nodeRotation);
	const Vector3* nodePosition = (const Vector3*) (node + 0x9c);
	position.m_x += nodePosition->m_x;
	position.m_y += nodePosition->m_y;
	position.m_z += nodePosition->m_z;
	wheel->ApplyChildTransform(&position.m_x, &orientation.m_x);
}

// Lifecycle slot +0x38 (see TakeWheelContact). On a kind-100 surface the
// wheel takes any face within 45 degrees of the racer's up axis, otherwise
// only faces pointing up enough.
// Retail 0x0044bf50 (inside the inventory entry at 0x0044bdc0).
static LegoU32 __fastcall TakeCarWheelContact(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact)
{
	CarWheel* wheel = (CarWheel*) WheelFromPhysical(p_state);
	GameObject* car = wheel->m_parent;
	PhysicalLifecycleState* first = (PhysicalLifecycleState*) p_contact->m_first;
	PhysicalLifecycleState* second = (PhysicalLifecycleState*) p_contact->m_second;
	if (first->GetTransformDispatch()->m_isActive(first, NULL, 1) &&
		second->GetTransformDispatch()->m_isActive(second, NULL, 1)) {
		return 0;
	}
	if (wheel->m_contactSequence == g_gameMovementSequence) {
		return 0;
	}
	wheel->GetConstraint()->CopyContact(p_contact);
	if (wheel->m_surfaceFrames == 0) {
		if (p_contact->m_normal.m_y < 0.25f) {
			return 0;
		}
	}
	else {
		Vector3 up = *(const Vector3*) ((LegoU8*) GetCarWheelRacer(car) + 0x104);
		if (up.m_y * p_contact->m_normal.m_y + up.m_z * p_contact->m_normal.m_z + up.m_x * p_contact->m_normal.m_x <
			0.7f) {
			return 0;
		}
	}
	wheel->m_contactNormal = p_contact->m_normal;
	wheel->m_contactPenetration = p_contact->m_penetration;
	wheel->m_contactSequence = g_gameMovementSequence;
	return 0;
}

// Retail 0x0044c040 (lifecycle slot +0x34; inside the inventory entry at 0x0044bdc0).
static LegoU32 __fastcall MarkCarWheelContact(PhysicalLifecycleState*, void*, CollisionContact* p_contact)
{
	p_contact->m_flags = 0x20;
	return 0;
}

// Slot +0x24 (see ApplyWheelForces; the car wheel is never knocked off).
// FUNCTION: LEGORACERS2 0x0044c050
LegoU32 __fastcall ApplyCarWheelForces(GameObject* p_object, void*)
{
	CarWheel* wheel = (CarWheel*) p_object;
	CarBase* car = (CarBase*) wheel->m_parent;
	if (wheel->m_contactSequence != g_gameMovementSequence) {
		if (wheel->m_inContact == 0) {
			wheel->m_contactFrames++;
			return 0;
		}
		wheel->m_inContact = 0;
		wheel->m_contactFrames = 0;
		car->m_wheelContacts &= ~wheel->m_axisFlags;
		return 0;
	}
	if (wheel->m_inContact != 0) {
		wheel->m_contactFrames++;
	}
	else {
		wheel->m_inContact = 1;
		wheel->m_contactFrames = 0;
		car->m_wheelContacts |= wheel->m_axisFlags;
	}
	wheel->GetEndpoint(0)->UpdateWorldOffset();
	wheel->GetEndpoint(1)->UpdateWorldOffset();
	return 0;
}

static const CharBuffer24* GetCarWheelEventName(LegoU32 p_index)
{
	const CharBuffer24* names[8] = {
		&g_hitPickupEventName,
		&g_hitRacerEventName,
		&g_hitGoldenBrickEventName,
		&g_hitBonusVortexEventName,
		&g_hitBonusPickupEventName,
		&g_hitBySlizerEventName,
		&g_hitByBloodhoundEventName,
		&g_hitIceSpikeEventName
	};
	return names[p_index];
}

// Slot +0x3c: the wheel passes what it hit on to the racer. The first four
// messages end the search; the rest are each compared in turn.
// Retail 0x0044c100 (inside the inventory entry at 0x0044c050).
static void __fastcall ForwardCarWheelEvent(GameObject* p_object, void*, LegoU32 p_name, LegoU32 p_value)
{
	GameObject* car = p_object->m_parent;
	if (car == NULL) {
		return;
	}
	const CharBuffer24* name = (const CharBuffer24*) p_name;
	LegoU32 index;
	for (index = 0; index < 4; index++) {
		const CharBuffer24* known = GetCarWheelEventName(index);
		if (strncmp(name->m_data, known->m_data, 24) == 0) {
			GameObject* racer = GetCarWheelRacer(car);
			racer->m_vtable->m_action0x3c(racer, NULL, (LegoU32) known, p_value);
			return;
		}
	}
	for (index = 4; index < 8; index++) {
		const CharBuffer24* known = GetCarWheelEventName(index);
		if (strncmp(name->m_data, known->m_data, 24) == 0) {
			GameObject* racer = GetCarWheelRacer(car);
			racer->m_vtable->m_action0x3c(racer, NULL, (LegoU32) known, p_value);
		}
	}
}

// FUNCTION: LEGORACERS2 0x0044c2d0
CarWheelSkid::CarWheelSkid(LegoFloat p_width, LegoFloat p_crackWidth, LegoFloat p_minimumSlip, LegoFloat p_fullSlip)
{
	m_width = p_width;
	m_crackWidth = p_crackWidth;
	m_skidMark = -1;
	m_iceCrack = -1;
	m_minimumSlip = p_minimumSlip;
	m_fullSlip = p_fullSlip;
}

// 0 at the minimum slip, rising to 1 at the full slip (and on, capped at
// the full slip speed itself); just below zero under the minimum.
// FUNCTION: LEGORACERS2 0x0044c300
LegoFloat CarWheelSkid::GetSlipIntensity(LegoFloat p_slip)
{
	LegoFloat intensity = (p_slip - m_minimumSlip) / (m_fullSlip - m_minimumSlip);
	if (intensity < 0.0f) {
		intensity = -0.0001f;
	}
	if (intensity > m_fullSlip) {
		intensity = m_fullSlip;
	}
	return intensity;
}

// Lays a skid mark slightly above the contact point, faded by the slip.
// STUB: LEGORACERS2 0x0044c340
void CarWheelSkid::UpdateSkidMark(
	const Vector3* p_position,
	const Vector3* p_normal,
	const LegoU32* p_color,
	LegoFloat p_slip
)
{
	LegoFloat intensity = GetSlipIntensity(p_slip);
	if (intensity <= 0.0f) {
		EndSkidMark();
		return;
	}
	LegoFloat level = intensity * 255.0f;
	Vector3 position = *p_position;
	const LegoU8* input = (const LegoU8*) p_color;
	LegoS32 alpha;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld level
		fistp alpha
	}
#else
	alpha = RoundToNearestEvenInt(level);
#endif
	if (alpha < 0) {
		alpha = 0;
	}
	else if ((LegoU32) alpha > 0xff) {
		alpha = 0xff;
	}
	position.m_x = p_normal->m_x * 0.1f + position.m_x;
	position.m_y = p_normal->m_y * 0.1f + position.m_y;
	position.m_z = p_normal->m_z * 0.1f + position.m_z;
	LegoU32 color;
	LegoU8* output = (LegoU8*) &color;
	output[3] = (LegoU8) ((input[3] * (LegoU32) alpha) >> 8);
	output[1] = (LegoU8) ((input[1] * (LegoU32) alpha) >> 8);
	output[2] = (LegoU8) ((input[2] * (LegoU32) alpha) >> 8);
	output[0] = (LegoU8) ((input[0] * (LegoU32) alpha) >> 8);
	EffectSkidmarks* marks = ((EffectsManager*) g_gameController.m_effectsManager)->m_skidmarks;
	if (m_skidMark == -1) {
		m_skidMark = marks->StartSkidmark(m_width, &position, p_normal, &color);
		return;
	}
	marks->ContinueSkidmark(m_skidMark, &position, p_normal, &color);
}

// FUNCTION: LEGORACERS2 0x0044c4b0
void CarWheelSkid::EndSkidMark()
{
	if (m_skidMark != -1) {
		(((EffectsManager*) g_gameController.m_effectsManager)->m_skidmarks)->EndSkidmark(&m_skidMark);
	}
}

// FUNCTION: LEGORACERS2 0x0044c4d0
void CarWheelSkid::EndIceCrack()
{
	if (m_iceCrack != -1) {
		(((EffectsManager*) g_gameController.m_effectsManager)->m_iceCracks)->EndSkidmark(&m_iceCrack);
	}
}

// Lays an ice crack of random brightness and width (the crack width +-20%).
// STUB: LEGORACERS2 0x0044c4f0
void CarWheelSkid::UpdateIceCrack(const Vector3* p_position, const Vector3* p_normal)
{
	LegoU8 color[4];
	color[LR2_WORD_BYTE(0)] = 0x14;
	color[LR2_WORD_BYTE(1)] = 0x14;
	color[LR2_WORD_BYTE(2)] = 0x32;
	color[LR2_WORD_BYTE(3)] = 0xff;
	LegoFloat level = DecompThiscallFunction(&GetFoyerSceneRandomUnit, &GetGameRandomState()->m_floatStreams[1]) * 255.0f;
	LegoS32 brightness;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld level
		fistp brightness
	}
#else
	brightness = RoundToNearestEvenInt(level);
#endif
	if (brightness < 0) {
		brightness = 0;
	}
	else if ((LegoU32) brightness > 0xff) {
		brightness = 0xff;
	}
	color[LR2_WORD_BYTE(2)] = (LegoU8) (color[LR2_WORD_BYTE(2)] + ((LegoU32) (brightness * 150) >> 8));
	color[LR2_WORD_BYTE(1)] = (LegoU8) (color[LR2_WORD_BYTE(1)] + ((LegoU32) (brightness * 100) >> 8));
	color[LR2_WORD_BYTE(0)] = (LegoU8) (color[LR2_WORD_BYTE(0)] + ((LegoU32) (brightness * 100) >> 8));
	color[LR2_WORD_BYTE(3)] = (LegoU8) (color[LR2_WORD_BYTE(3)] + ((LegoU32) (brightness * 255) >> 8));
	LegoFloat random = DecompThiscallFunction(&GetFoyerSceneRandomUnit, &GetGameRandomState()->m_floatStreams[1]);
	LegoFloat width = m_crackWidth - (random - 0.5f) * m_crackWidth * 0.4f;
	EffectSkidmarks* cracks = ((EffectsManager*) g_gameController.m_effectsManager)->m_iceCracks;
	if (m_iceCrack == -1) {
		m_iceCrack = cracks->StartSkidmark(width, p_position, p_normal, (const LegoU32*) color);
		return;
	}
	cracks->ContinueSkidmark(m_iceCrack, p_position, p_normal, (const LegoU32*) color);
}

// Lifecycle slot +0x10: a rear wheel throws up the racer's surface dust at
// each contact, by the car's speed.
// Retail 0x0044c630 (inside the inventory entry at 0x0044c4f0).
static void __fastcall EmitCarWheelContactDust(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact)
{
	CarWheel* wheel = (CarWheel*) WheelFromPhysical(p_state);
	if (wheel->m_axisFlags != 0x40 && wheel->m_axisFlags != 0x80) {
		return;
	}
	PhysicalLifecycleState* first = (PhysicalLifecycleState*) p_contact->m_first;
	Vector3 position = p_contact->m_point;
	const Vector3* origin = first->GetTransformDispatch()->m_position(first, NULL);
	position.m_x += origin->m_x;
	position.m_y += origin->m_y;
	position.m_z += origin->m_z;
	if (p_contact->m_second == wheel->m_lifecycle0x54) {
		LegoFloat depth = p_contact->m_penetration;
		position.m_x = depth * p_contact->m_normal.m_x + position.m_x;
		position.m_y = depth * p_contact->m_normal.m_y + position.m_y;
		position.m_z = depth * p_contact->m_normal.m_z + position.m_z;
	}
	GameObject* car = wheel->m_parent;
	CharacterContactMaterial* surface = GetRacerSurface(GetCarWheelRacer(car));
	if (surface->m_values.m_z < 0.1f) {
		return;
	}
	Vector3 velocity;
	if (car != NULL) {
		velocity = ((CarBase*) car)->m_physical.m_linearVelocity;
	}
	else {
		velocity = wheel->m_physical.m_linearVelocity;
	}
	LegoU32 color;
	ReorderCharacterCollisionColor(&color, NULL, &surface->m_color);
	EmitCharacterCollisionDust(
		NULL,
		NULL,
		&position,
		velocity.GetCharacterCollisionSpeed(),
		color,
		surface->m_values.m_z
	);
}

// The car wheel's spin (see UpdateWheelSpin): the drive only turns a wheel
// that is driving.
// STUB: LEGORACERS2 0x0044c750
void CarWheel::UpdateSpin(LegoFloat p_length, LegoFloat p_torque)
{
	const LegoFloat pi = 3.14159265f;
	LegoFloat friction = 0.0f;
	LegoFloat drive = 0.0f;
	CarBase* car = (CarBase*) GetWheelParent(this, NULL);
	if (car != NULL) {
		friction = car->GetCarBrake(m_brakeScale);
	}
	friction = friction + AbsoluteFloat(m_spinSpeed) + 100.0f;
	LegoFloat spin = m_spinSpeed;
	if (spin < 0.0f) {
		friction = -friction;
	}
	LegoFloat net = p_torque - friction;
	if (car) {
		drive = -car->GetCarDrive(m_driveScale, spin);
	}
	if (m_inContact == 1) {
		m_spinSpeed = g_currentSimulationStep * m_spinResponse * drive + m_spinSpeed;
	}
	LegoFloat next = g_currentSimulationStep * m_spinResponse * net + m_spinSpeed;
	if (!(m_spinSpeed < 0.001f)) {
		if (next < 0.001f) {
			next = -0.001f;
		}
	}
	else if (!(m_spinSpeed > -0.001f) && next > -0.001f) {
		next = 0.001f;
	}
	m_spinSpeed = next;
	LegoFloat turn = next * g_currentSimulationStep + m_spinAngle;
	m_spinAngle = turn;
	if (turn > pi + pi) {
		m_spinAngle = turn - (pi + pi);
	}
	if (m_spinAngle < 0.0f) {
		m_spinAngle = pi + pi + m_spinAngle;
	}
	LegoFloat drawnAngle = m_spinAngle;
	if (m_axisFlags & 0x50) {
		drawnAngle = pi + pi - m_spinAngle;
	}

	LegoFloat length = (p_length - m_suspensionLength) * 0.125f + m_suspensionLength;
	m_suspensionLength = length;
	LegoFloat drop = -(length - m_radius);
	Vector3 offset = m_suspensionAxis;
	offset.m_x *= drop;
	offset.m_y *= drop;
	offset.m_z *= drop;
	offset.m_x += m_attachedOffset.m_x;
	offset.m_y += m_attachedOffset.m_y;
	offset.m_z += m_attachedOffset.m_z;
	m_physical.m_parentOffset = offset;

	LegoFloat half = drawnAngle * 0.5f;
	Quaternion spinRotation;
	spinRotation.m_y = 0.0f;
	spinRotation.m_z = 0.0f;
	spinRotation.m_x = (LegoFloat) sin(half);
	spinRotation.m_w = (LegoFloat) cos(half);
	Quaternion orientation;
	this->GetWheelSteeringRotation(&orientation, TRUE);
	orientation.MultiplyRight(&spinRotation);
	m_physical.m_parentOrientation = orientation;
}

// Retail 0x0044ca10 (lifecycle slot +0x2c; inside the inventory entry at 0x0044c750).
static LegoU32 __fastcall MoveCarWheelLifecycle(PhysicalLifecycleState* p_state, void*)
{
	return MoveCarWheel(WheelFromPhysical(p_state), NULL);
}

// Retail 0x0044ca20 (lifecycle slot +0x30; inside the inventory entry at 0x0044c750).
static LegoU32 __fastcall ApplyCarWheelLifecycleForces(PhysicalLifecycleState* p_state, void*)
{
	return ApplyCarWheelForces(WheelFromPhysical(p_state), NULL);
}
