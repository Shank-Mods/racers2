#include "scene/scripts/foyersceneactionhelpers.h"

#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectrenderprep.h"
#include "math/matrix3.h"
#include "math/spline.h"
#include "physics/collision/collisiongeometry.h"
#include "physics/collision/collisionqueries.h"
#include "physics/collision/collisionservice.h"
#include "physics/dynamics/physicallifecycle.h"
#include "scene/scripts/foyersceneactionsbase.h"
#include "scene/scripts/foyersceneaudiotarget.h"
#include "scene/scripts/foyerscenescheduledaction.h"

#include <math.h>

extern LegoFloat g_currentSimulationStep;

// GLOBAL: LEGORACERS2 0x0056fa88
void* g_foyerSceneDefaultTarget;

typedef void(__fastcall* ScheduledActionSetup)(FoyerSceneScheduledAction*, void*);

// A spline context (0x30 bytes): the path, the last evaluated point, and an
// optional object whose position drags the path's last control point.
struct ScheduledPathView {
	SplinePath* m_path;
	Vector3 m_position;
	LegoU32 m_hasDynamicControl;
	LegoU8 m_padding0x14[0x0c];
	void* m_controlObject;
};

void __fastcall InitializeScheduledActionPosition(FoyerSceneScheduledAction*, void*);
void __fastcall InitializeScheduledActionRotation(FoyerSceneScheduledAction*, void*);
void __fastcall InitializeScheduledActionPathProgress(FoyerSceneScheduledAction*, void*);
void __fastcall InitializeScheduledActionPathControl(FoyerSceneScheduledAction*, void*);
LegoFloat __fastcall GetScheduledActionContextValue(FoyerSceneScheduledAction*, void*, void*);

// Retail slots 0-3, 6, 7 and 9 hold an empty routine (0x00479030).
void __fastcall NoScheduledActionSetup(FoyerSceneScheduledAction*, void*)
{
}

// Retail table 0x005324e0, indexed by the callback index (slots checked).
// GLOBAL: LEGORACERS2 0x005324e0
extern const ScheduledActionSetup g_scheduledActionSetupCallbacks[10] = {
	&NoScheduledActionSetup,
	&NoScheduledActionSetup,
	&NoScheduledActionSetup,
	&NoScheduledActionSetup,
	&InitializeScheduledActionPosition,
	&InitializeScheduledActionRotation,
	&NoScheduledActionSetup,
	&NoScheduledActionSetup,
	&InitializeScheduledActionPathProgress,
	&NoScheduledActionSetup,
};

// STUB: LEGORACERS2 0x0045b660
LegoFloat __fastcall GetSceneTargetProgress(void* p_sceneTarget, void*, const Vector3* p_position)
{
	LegoU8* target = (LegoU8*) p_sceneTarget;
	Vector3 delta;
	delta.m_x = p_position->m_x - *(LegoFloat*) (target + 0x84);
	delta.m_y = p_position->m_y - *(LegoFloat*) (target + 0x88);
	delta.m_z = p_position->m_z - *(LegoFloat*) (target + 0x8c);
	LegoFloat dot = delta.m_x * *(LegoFloat*) (target + 0x90);
	dot += delta.m_y * *(LegoFloat*) (target + 0x94);
	dot += delta.m_z * *(LegoFloat*) (target + 0x98);
	dot *= *(LegoFloat*) (target + 0x9c);
	if (dot < 0.0f) {
		return 0.0f;
	}
	if (dot > 1.0f) {
		return 1.0f;
	}
	return dot;
}

// A scheduled action starts with the static default scene target (the
// audio target built at start-up). Run by the CRT through 0x0045c640.
// FUNCTION: LEGORACERS2 0x0045c650
static void InitializeFoyerSceneDefaultTarget()
{
	g_foyerSceneDefaultTarget = g_foyerSceneAudioTarget;
}

struct FoyerSceneDefaultTargetStartup {
	FoyerSceneDefaultTargetStartup() { InitializeFoyerSceneDefaultTarget(); }
};
static FoyerSceneDefaultTargetStartup g_foyerSceneDefaultTargetStartup;

// Setup for callback 4 (the chase camera): follow the rotation source, and
// start a shot in state 10 straight in state 8 (the bumper view). State 9
// starts the camera offset at its target values.
// FUNCTION: LEGORACERS2 0x0045c920
void __fastcall InitializeScheduledActionPosition(FoyerSceneScheduledAction* p_action, void*)
{
	p_action->m_sceneTarget = g_foyerSceneDefaultTarget;
	p_action->m_origin = *(void**) ((LegoU8*) p_action + 0x30);
	if (p_action->m_state == 10) {
		p_action->m_state = 8;
	}
	else if (p_action->m_state == 9) {
		*(Vector3*) ((LegoU8*) p_action + 0xc0) = *(Vector3*) ((LegoU8*) p_action + 0x38);
		*(Vector3*) ((LegoU8*) p_action + 0xcc) = *(Vector3*) ((LegoU8*) p_action + 0x44);
	}
	*(LegoFloat*) ((LegoU8*) p_action + 0xd8) = 0.25f;
}

// FUNCTION: LEGORACERS2 0x0045c990
void __fastcall InitializeScheduledActionRotation(FoyerSceneScheduledAction* p_action, void*)
{
	p_action->m_sceneTarget = g_foyerSceneDefaultTarget;
	*(Vector3*) ((LegoU8*) p_action + 0xc0) = *(Vector3*) ((LegoU8*) p_action + 0x38);
	*(Vector3*) ((LegoU8*) p_action + 0xcc) = *(Vector3*) ((LegoU8*) p_action + 0x44);
	*(LegoFloat*) ((LegoU8*) p_action + 0xd8) = 0.25f;
}

// Setup for callback 8 (the spline camera): when the cinematic camera has a
// "cine_track", start the camera at the distance along its spline that
// matches the car's progress along the track.
// STUB: LEGORACERS2 0x0045c9e0
void __fastcall InitializeScheduledActionPathProgress(FoyerSceneScheduledAction* p_action, void*)
{
	LegoU8* target = (LegoU8*) p_action->m_sceneTarget;
	void** targetVtable = *(void***) target;
	if (((LegoBool32(__fastcall*)(void*, void*)) targetVtable[0x54 / 4])(target, NULL) != 0) {
		PhysicalLifecycleState* subject = (PhysicalLifecycleState*) p_action->m_origin;
		const Vector3* position = DecompThiscall(&subject->GetTransformDispatch()->m_position, subject);
		LegoFloat* trackProgress = (LegoFloat*) ((LegoU8*) p_action + 0xf8);
		LegoFloat* splineLength = (LegoFloat*) ((LegoU8*) p_action + 0xfc);
		LegoFloat* wantedDistance = (LegoFloat*) ((LegoU8*) p_action + 0xf4);
		*trackProgress = DecompThiscallFunction(&GetSceneTargetProgress, target, position);
		// Retail reads the length through a getter (0x0045dc60).
		*splineLength = ((ScheduledPathView*) p_action->m_target)->m_path->m_totalLength;
		*trackProgress = *splineLength * *trackProgress;
		*wantedDistance = *trackProgress;
	}
}

// STUB: LEGORACERS2 0x0045ca30
void __fastcall InitializeFoyerSceneScheduledActionRecord(FoyerSceneScheduledAction* p_action, void*)
{
	g_scheduledActionSetupCallbacks[p_action->m_callbackIndex](p_action, NULL);
	p_action->m_referenceDistance = GetScheduledActionContextValue(p_action, NULL, p_action->m_origin);
	p_action->m_progress = GetScheduledActionContextValue(p_action, NULL, *(void**) ((LegoU8*) p_action + 0x30));
	p_action->m_elapsed = 0.0f;
	p_action->m_firstUpdate = 1;
	p_action->m_endThreshold = p_action->m_startTime * 0.5f;
	p_action->m_inverseEndDuration = 1.0f / p_action->m_endThreshold;
	p_action->m_inverseStartDuration = 1.0f / p_action->m_startTime;
	p_action->m_phaseScale = 1.0f / p_action->m_endTime;
	DecompThiscallFunctionVoid(&InitializeScheduledActionPathControl, p_action);
}

// STUB: LEGORACERS2 0x0045cad0
LegoU32 __fastcall UpdateScheduledActionState(FoyerSceneScheduledAction* p_action, void*, LegoFloat p_elapsed)
{
	LegoU8* owner = (LegoU8*) p_action->m_owner;
	if (p_action->m_firstUpdate != 0) {
		p_action->m_firstUpdate = 0;
		void* ownerTransform = owner + 0x58;
		void** ownerVtable = *(void***) ownerTransform;
		((void(__fastcall*)(void*, void*)) ownerVtable[0x40 / 4])(ownerTransform, NULL);
		*(LegoU32*) (owner + 0x348) = 2;
		DecompThiscallFunctionVoid(&MarkReverbStateDirty, g_gameController.m_reverbManager);
	}
	DecompThiscallFunctionVoid(&UpdateScheduledOwnerVelocity, (GameObject*) p_action->m_owner);

	LegoU32 active = p_action->m_callbackIndex == 3;
	if (active == 0) {
		void** targetVtable = *(void***) p_action->m_sceneTarget;
		active = ((
			LegoU32(__fastcall*)(void*, void*, const Vector3*)
		) targetVtable[0x50 / 4])(p_action->m_sceneTarget, NULL, (const Vector3*) ((LegoU8*) p_action + 0x94));
	}
	if (active != 0 || p_action->m_elapsed <= 1.5f) {
		p_action->m_elapsed += p_elapsed;
		if (p_action->m_elapsed < p_action->m_startTime) {
			return 0;
		}
		if (p_action->m_elapsed < p_action->m_endTime) {
			return 1;
		}
	}
	return 2;
}

// The owning object's size (GameObject +0x50) of a body, or 0 without one;
// the angle zoom curve frames it.
// FUNCTION: LEGORACERS2 0x0045d460
LegoFloat __fastcall GetScheduledActionContextValue(FoyerSceneScheduledAction*, void*, void* p_context)
{
	if (p_context != NULL) {
		return ((GameLifecycleComponent*) p_context)->m_owner->m_unk0x50;
	}
	return 0.0f;
}

// STUB: LEGORACERS2 0x0045d480
void __fastcall UpdateScheduledActionTarget(FoyerSceneScheduledAction* p_action, void*, LegoFloat p_elapsed)
{
	void* transform = (void*) p_action->m_origin;
	void** vtable = *(void***) transform;
	Vector3* worldPosition = (Vector3*) ((LegoU8*) p_action + 0x94);
	Vector3* target = (Vector3*) ((LegoU8*) p_action + 0xa0);
	LegoFloat smoothing = *(LegoFloat*) ((LegoU8*) p_action + 0xb8);
	const Vector3* origin = ((const Vector3*(__fastcall*) (void*, void*) ) vtable[0x14 / 4])(transform, NULL);
	*worldPosition = *origin;
	target->m_x += (origin->m_x - target->m_x) * smoothing * p_elapsed;
	target->m_y += (origin->m_y - target->m_y) * smoothing * p_elapsed;
	target->m_z += (origin->m_z - target->m_z) * smoothing * p_elapsed;
	Vector3* result = (Vector3*) ((LegoU8*) p_action + 0xac);
	if (*(LegoU32*) ((LegoU8*) p_action + 0xbc) != 0) {
		Vector3 rotatedOrigin = *(Vector3*) ((LegoU8*) p_action + 0x58);
		const Matrix3* rotation = ((const Matrix3*(__fastcall*) (void*, void*) ) vtable[0x18 / 4])(transform, NULL);
		rotatedOrigin.FUN_004a4e00(rotation);
		result->m_x = target->m_x + rotatedOrigin.m_x;
		result->m_y = target->m_y + rotatedOrigin.m_y;
		result->m_z = target->m_z + rotatedOrigin.m_z;
	}
	else {
		*result = *target;
	}
}

// Starts the look point at the followed body, with its follow rate (+0x54)
// and whether the look offset (+0x58) is used at all.
// STUB: LEGORACERS2 0x0045d5c0
void __fastcall InitializeScheduledActionPathControl(FoyerSceneScheduledAction* p_action, void*)
{
	PhysicalLifecycleState* subject = (PhysicalLifecycleState*) p_action->m_origin;
	if (subject == NULL) {
		return;
	}
	*(Vector3*) ((LegoU8*) p_action + 0xa0) = *subject->GetTransformDispatch()->m_position(subject, NULL);
	*(LegoFloat*) ((LegoU8*) p_action + 0xb8) = *(LegoFloat*) ((LegoU8*) p_action + 0x54);
	const Vector3* offset = (const Vector3*) ((LegoU8*) p_action + 0x58);
	*(LegoU32*) ((LegoU8*) p_action + 0xbc) =
		fabsf(offset->m_x) > 0.0001f || fabsf(offset->m_y) > 0.0001f || fabsf(offset->m_z) > 0.0001f;
}

// STUB: LEGORACERS2 0x0045d690
void __fastcall UpdateScheduledActionRotation(
	FoyerSceneScheduledAction* p_action,
	void*,
	Vector3* p_position,
	LegoFloat p_elapsed
)
{
	void* rotationSource = *(void**) ((LegoU8*) p_action + 0x30);
	void** vtable = *(void***) rotationSource;
	*p_position = *(Vector3*) ((const Vector3*(__fastcall*) (void*, void*) ) vtable[0x14 / 4])(rotationSource, NULL);
	const Matrix3* matrix = ((const Matrix3*(__fastcall*) (void*, void*) ) vtable[0x18 / 4])(rotationSource, NULL);
	Vector3* currentDirection = (Vector3*) ((LegoU8*) p_action + 0xdc);
	Vector3* targetDirection = (Vector3*) ((LegoU8*) p_action + 0xe8);
	Vector3 matrixDirection = {matrix->m_values[0][2], matrix->m_values[1][2], matrix->m_values[2][2]};
	if (matrix->m_values[1][2] < 0.8f) {
		*targetDirection = matrixDirection;
	}
	if (p_action->m_firstUpdate != 0) {
		*currentDirection = matrixDirection;
		*targetDirection = matrixDirection;
	}
	currentDirection->m_x += (targetDirection->m_x - currentDirection->m_x) * 2.0f * p_elapsed;
	currentDirection->m_y += (targetDirection->m_y - currentDirection->m_y) * 2.0f * p_elapsed;
	currentDirection->m_z += (targetDirection->m_z - currentDirection->m_z) * 2.0f * p_elapsed;
	currentDirection->Normalize();

	LegoFloat* currentAngles = (LegoFloat*) ((LegoU8*) p_action + 0xc0);
	LegoFloat* targetAngles = (LegoFloat*) ((LegoU8*) p_action + 0xcc);
	LegoFloat angleScale = *(LegoFloat*) ((LegoU8*) p_action + 0xd8) * p_elapsed;
	currentAngles[0] += (targetAngles[0] - currentAngles[0]) * angleScale;
	currentAngles[1] += (targetAngles[1] - currentAngles[1]) * angleScale;
	currentAngles[2] += (targetAngles[2] - currentAngles[2]) * angleScale;
	LegoFloat xAngle = currentAngles[0];
	LegoFloat yAngle = currentAngles[1];
	LegoFloat zAngle = currentAngles[2];
	if (g_gameController.m_state == 6) {
		p_position->m_x +=
			xAngle * matrix->m_values[0][0] + yAngle * matrix->m_values[0][1] + zAngle * currentDirection->m_x;
		p_position->m_y +=
			xAngle * matrix->m_values[1][0] + yAngle * matrix->m_values[1][1] + zAngle * currentDirection->m_y;
		p_position->m_z +=
			xAngle * matrix->m_values[2][0] + yAngle * matrix->m_values[2][1] + zAngle * currentDirection->m_z;
	}
	else {
		p_position->m_x += xAngle * *(LegoFloat*) ((LegoU8*) p_action + 0xe4) + zAngle * currentDirection->m_x;
		p_position->m_y += yAngle;
		p_position->m_z += xAngle * -currentDirection->m_x + zAngle * *(LegoFloat*) ((LegoU8*) p_action + 0xe4);
	}
}

// STUB: LEGORACERS2 0x0045d920
void __fastcall UpdateScheduledActionFinalCamera(FoyerSceneScheduledAction* p_action, void*)
{
	// The height above the followed body: its first collision box's third
	// half extent when its collision model has boxes, else 2.
	const GameLifecycleComponent* body = (const GameLifecycleComponent*) p_action->m_origin;
	const CollisionGeometryView* geometry =
		(const CollisionGeometryView*) ((const LegoU8*) body->m_collisionProxy->m_model + sizeof(LegoU32));
	LegoFloat lookDistance = 2.0f;
	if (geometry->m_boxCount != 0) {
		lookDistance = ((const CollisionBoxRecord*) geometry->m_boxRecords)->m_values[14];
	}
	void* originTransform = p_action->m_origin;
	void** originVtable = *(void***) originTransform;
	const Vector3* originPosition =
		((const Vector3*(__fastcall*) (void*, void*) ) originVtable[0x14 / 4])(originTransform, NULL);
	void* rotationSource = *(void**) ((LegoU8*) p_action + 0x30);
	void** rotationVtable = *(void***) rotationSource;
	const Matrix3* matrix =
		((const Matrix3*(__fastcall*) (void*, void*) ) rotationVtable[0x18 / 4])(rotationSource, NULL);
	Vector3 position;
	Vector3 target;
	Vector3 up = {0.0f, 1.0f, 0.0f};
	// The bumper view: 3 units up the body's Y axis and 1.25 half-lengths
	// along its Z (forward) axis, looking 10 units ahead.
	LegoFloat distance = lookDistance * 1.25f;
	position.m_x = originPosition->m_x + matrix->m_values[0][1] * 3.0f + matrix->m_values[0][2] * distance;
	position.m_y = originPosition->m_y + matrix->m_values[1][1] * 3.0f + matrix->m_values[1][2] * distance;
	position.m_z = originPosition->m_z + matrix->m_values[2][1] * 3.0f + matrix->m_values[2][2] * distance;
	target.m_x = position.m_x + matrix->m_values[0][2] * 10.0f;
	target.m_y = position.m_y + matrix->m_values[1][2] * 10.0f;
	target.m_z = position.m_z + matrix->m_values[2][2] * 10.0f;
	DecompThiscallFunction(&SetGameObjectLookAt, p_action->m_owner, &position, &target, &up);
	*(LegoFloat*) ((LegoU8*) p_action->m_owner + 0x1a4) = p_action->m_output;
}

// STUB: LEGORACERS2 0x0045da90
LegoBool32 __fastcall IsScheduledActionOccluded(
	FoyerSceneScheduledAction* p_action,
	void*,
	const Vector3* p_targetPosition
)
{
	void* originTransform = p_action->m_origin;
	void** vtable = *(void***) originTransform;
	const Vector3* originPosition =
		((const Vector3*(__fastcall*) (void*, void*) ) vtable[0x14 / 4])(originTransform, NULL);
	CollisionQueryResult queryResult;
	LegoU32 hits = g_collisionProxyService->m_vtable
					   ->m_querySegment(g_collisionProxyService, NULL, p_targetPosition, originPosition, &queryResult);
	return hits != 0 && queryResult.m_first != p_action->m_origin;
}

void __fastcall UpdateScheduledPathControl(struct ScheduledPathView* p_path, void*);

// STUB: LEGORACERS2 0x0045db10
Vector3* __fastcall UpdateScheduledPathPoint(void* p_context, void*, LegoFloat p_fraction)
{
	ScheduledPathView* p_path = (ScheduledPathView*) p_context;
	if (p_path->m_hasDynamicControl != 0) {
		DecompThiscallFunctionVoid(&UpdateScheduledPathControl, p_path);
	}
	LegoS32 segmentIndex; // output only
	p_path->m_path->FUN_004d1d90(&p_path->m_position, p_path->m_path->m_totalLength * p_fraction, &segmentIndex);
	return &p_path->m_position;
}

// STUB: LEGORACERS2 0x0045db50
void __fastcall UpdateScheduledPathControl(ScheduledPathView* p_path, void*)
{
	SplinePath* path = p_path->m_path;
	LegoS32 segmentCount = path->m_segmentCount;
	void* control = p_path->m_controlObject;
	void** vtable = *(void***) control;
	const Vector3* position = ((const Vector3*(__fastcall*) (void*, void*) ) vtable[0x14 / 4])(control, NULL);
	const Matrix3* matrix = ((const Matrix3*(__fastcall*) (void*, void*) ) vtable[0x18 / 4])(control, NULL);
	Vector3* endpoint = &path->m_segments[segmentCount - 1].m_vector0x00;
	endpoint->m_x = matrix->m_values[0][2] * -7.0f + position->m_x;
	endpoint->m_y = 4.0f - matrix->m_values[1][2] * 7.0f + position->m_y;
	endpoint->m_z = position->m_z + matrix->m_values[2][2] * -7.0f;
	path->FUN_004d1aa0(segmentCount - 2, 1.0f, 0.0f, 1);
	path->FUN_004d1a70();
}

// The point at a distance (not a fraction) along the path, without moving
// its dynamic end point.
// FUNCTION: LEGORACERS2 0x0045dc70
void __fastcall EvaluateScheduledPathAtDistance(
	void* p_context,
	void*,
	Vector3* p_result,
	LegoFloat p_distance,
	LegoS32* p_segmentIndex
)
{
	((ScheduledPathView*) p_context)->m_path->FUN_004d1d90(p_result, p_distance, p_segmentIndex);
}

// STUB: LEGORACERS2 0x004ba9f0
void __fastcall UpdateScheduledOwnerVelocity(GameObject* p_owner, void*)
{
	LegoU32* timer = (LegoU32*) ((LegoU8*) p_owner + 0x348);
	if (*timer != 0) {
		--*timer;
		return;
	}
	LegoFloat inverseStep = 1.0f / g_currentSimulationStep;
	LegoFloat* position = (LegoFloat*) ((LegoU8*) p_owner + 0x78);
	LegoFloat* target = (LegoFloat*) ((LegoU8*) p_owner + 0xb4);
	LegoFloat* velocity = (LegoFloat*) ((LegoU8*) p_owner + 0x118);
	velocity[0] = (position[0] - target[0]) * inverseStep;
	velocity[1] = (position[1] - target[1]) * inverseStep;
	velocity[2] = (position[2] - target[2]) * inverseStep;
}
