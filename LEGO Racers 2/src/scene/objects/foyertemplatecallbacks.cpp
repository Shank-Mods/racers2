#include "frontend/preview/cardisplay.h"
#include "game/character/charactervisual.h"
#include "game/objects/gameobjectdispatch.h"
#include "scene/objects/foyermesh.h"
#include "scene/objects/foyertemplateinstance.h"

extern LegoFloat g_currentSimulationStep;

static LegoU32 __fastcall IntegrateFoyerTemplateLifecycle(PhysicalLifecycleState*, void*);
static LegoU32 __fastcall ApplyFoyerTemplateLifecycleForces(PhysicalLifecycleState*, void*);

#define FOYER_CALLBACK(p_function) ((void(__cdecl*)())(p_function))
// Retail ABI function-pointer table: 0x00536500.
// GLOBAL: LEGORACERS2 0x005341ec
const PhysicalLifecycleDispatch g_foyerTemplateLifecycleDispatch = {
	{FOYER_CALLBACK(&IsLifecycleActive),
	 FOYER_CALLBACK(&GetLifecycleParentValue),
	 FOYER_CALLBACK(&GameObjectBaseZero),
	 FOYER_CALLBACK(&CarDisplayLifecycleCopyTargetData),
	 FOYER_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 FOYER_CALLBACK(&GetLifecyclePosition),
	 FOYER_CALLBACK(&GetLifecycleRotation),
	 FOYER_CALLBACK(&GetLifecycleOrientation),
	 FOYER_CALLBACK(&SetLifecyclePosition),
	 FOYER_CALLBACK(&SetLifecycleOrientation),
	 FOYER_CALLBACK(&GetLifecycleParent),
	 FOYER_CALLBACK(&IntegrateFoyerTemplateLifecycle),
	 FOYER_CALLBACK(&ApplyFoyerTemplateLifecycleForces),
	 FOYER_CALLBACK(&GameObjectBaseZeroOneArgument),
	 FOYER_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 FOYER_CALLBACK(&GameObjectBaseNoOpTwoArguments),
	 FOYER_CALLBACK(&CaptureLifecycleTransform),
	 FOYER_CALLBACK(&GetCapturedLifecycleTransform),
	 FOYER_CALLBACK(&DestroyCharacterVisualHeadLifecycle),
	 FOYER_CALLBACK(&ClearLifecycleMotion)}
};
#undef FOYER_CALLBACK

// STUB: LEGORACERS2 0x00493420
static LegoU32 __fastcall IntegrateFoyerTemplateLifecycle(PhysicalLifecycleState* p_state, void*)
{
	return DecompThiscallFunction(&IntegrateFoyerTemplateMotion, (GameObject*) ((LegoU8*) p_state - 0x58));
}

// STUB: LEGORACERS2 0x00493430
static LegoU32 __fastcall ApplyFoyerTemplateLifecycleForces(PhysicalLifecycleState* p_state, void*)
{
	return DecompThiscallFunction(&ApplyFoyerTemplateForces, (GameObject*) ((LegoU8*) p_state - 0x58));
}

// FUNCTION: LEGORACERS2 0x004c1da0
LegoU32 __fastcall UpdateFoyerTemplateInstance(GameObject* p_object, void*, LegoFloat p_step)
{
	FoyerTemplateInstance* object = (FoyerTemplateInstance*) p_object;
	if ((object->m_state & 1) == 0) {
		return 0;
	}
	DecompThiscallFunctionVoid(&RebuildFoyerSkeletonTransforms, object);
	if (object->m_lookEnabled == 1) {
		object->UpdateFoyerTemplateLookOrientation(p_step);
	}
	object->m_state |= 2;
	if (object->m_attachment != NULL) {
		*(LegoU32*) ((LegoU8*) object->m_attachment + 0x14) = 1;
		object->m_state |= 0x2000;
	}
	return 1;
}

// STUB: LEGORACERS2 0x004c1e70
void __fastcall UpdateFoyerTemplateAttachment(GameObject* p_object, void*)
{
	FoyerTemplateInstance* object = (FoyerTemplateInstance*) p_object;
	LegoU32 state = object->m_state;
	object->m_state = state | 0x4000;
	// Retail additionally compares (state & 4) with 1; that comparison never equals.
	if ((state & 0x2000) != 0 && (state & 0x1000) != 0) {
		if (object->m_attachment != NULL &&
			TryUpdateFoyerMeshWithRenderer((FoyerMeshAttachment*) object->m_attachment) == FALSE) {
			DecompThiscallFunctionVoid(&UpdateFoyerMeshVertices, (FoyerMeshAttachment*) object->m_attachment);
			DecompThiscallFunctionVoid(&UploadFoyerMeshVertices, (FoyerMeshAttachment*) object->m_attachment);
		}
		object->m_state &= ~0x2000u;
	}
}

// STUB: LEGORACERS2 0x004c24e0
LegoU32 __fastcall IntegrateFoyerTemplateMotion(GameObject* p_object, void*)
{
	FoyerTemplateInstance* object = (FoyerTemplateInstance*) p_object;
	if ((object->m_state & 0x400) == 0) {
		if ((object->m_state & 0x40000) != 0) {
			object->m_state &= ~0x40000u;
			Vector3 zero = {0.0f, 0.0f, 0.0f};
			object->m_physical.m_force = zero;
		}
		if ((object->m_state & 0x20000) != 0) {
			object->m_physical.m_force.m_x += object->m_impulse.m_x;
			object->m_physical.m_force.m_y += object->m_impulse.m_y;
			object->m_physical.m_force.m_z += object->m_impulse.m_z;
			object->m_state &= ~0x20000u;
		}
		return DecompThiscallFunction(&IntegratePhysicalLifecycleMotion, &object->m_physical);
	}
	if ((object->m_state & 0x10000) == 0) {
		object->m_state |= 0x10000;
		PhysicalLifecycleState* state = (PhysicalLifecycleState*) object->m_lifecycle0x54;
		object->m_movementStart = *DecompThiscall(&state->GetTransformDispatch()->m_position, state);
		object->m_movementInitialized = 0;
	}
	PhysicalLifecycleState* state = &object->m_physical;
	Vector3 position = *DecompThiscall(&state->GetTransformDispatch()->m_position, state);
	Vector3 velocity = object->m_localVelocity;
	const Quaternion* orientation = DecompThiscall(&state->GetTransformDispatch()->m_orientation, state);
	Matrix3 rotation;
	rotation.FUN_004a4d30(&orientation->m_x);
	velocity.FUN_004a4e00(&rotation);
	velocity.m_x *= g_currentSimulationStep;
	velocity.m_y *= g_currentSimulationStep;
	velocity.m_z *= g_currentSimulationStep;
	position.m_x += velocity.m_x;
	position.m_y += velocity.m_y;
	position.m_z += velocity.m_z;
	state = (PhysicalLifecycleState*) object->m_lifecycle0x54;
	DecompThiscallVoid(&state->GetTransformDispatch()->m_setPosition, state, &position);
	return 1;
}

// FUNCTION: LEGORACERS2 0x004c26c0
LegoU32 __fastcall ApplyFoyerTemplateForces(GameObject* p_object, void*)
{
	FoyerTemplateInstance* object = (FoyerTemplateInstance*) p_object;
	if ((object->m_state & 0x400) == 0) {
		return DecompThiscallFunction(&ApplyPhysicalLifecycleDampingAndGravity, &object->m_physical);
	}
	return 0;
}

// STUB: LEGORACERS2 0x004c2790
void FoyerTemplateInstance::UpdateFoyerTemplateLookOrientation(LegoFloat p_step)
{
	if (m_attachmentSkeletonIndex < 0) {
		return;
	}
	FoyerSkeletonRecord* record = m_skeletons + m_attachmentSkeletonIndex;
	FoyerSkeletonRecord* parent = m_skeletons + record->m_parentIndex;
	Vector3 target = m_lookTarget;
	const Vector3* position = DecompThiscall(&m_physical.GetTransformDispatch()->m_position, &m_physical);
	target.m_x -= position->m_x;
	target.m_y -= position->m_y;
	target.m_z -= position->m_z;
	const Quaternion* orientation = DecompThiscall(&m_physical.GetTransformDispatch()->m_orientation, &m_physical);
	Quaternion inverse = *orientation;
	inverse.m_z = -inverse.m_z;
	inverse.m_x = -inverse.m_x;
	inverse.m_y = -inverse.m_y;
	Matrix3 rotation;
	rotation.FUN_004a4d30(&inverse.m_x);
	target.FUN_004a4e00(&rotation);
	inverse = parent->m_worldOrientation;
	inverse.m_y = -inverse.m_y;
	inverse.m_x = -inverse.m_x;
	inverse.m_z = -inverse.m_z;
	rotation.FUN_004a4d30(&inverse.m_x);
	target.FUN_004a4e00(&rotation);
	target.Normalize();
	Vector3 zero = {0.0f, 0.0f, 0.0f};
	Quaternion candidate = {0.0f, 0.0f, 0.0f, 1.0f};
	candidate.LookAt(&target, &zero, &m_lookUp, 1);
	Vector3 forward = {0.0f, 0.0f, 1.0f};
	rotation.FUN_004a4d30(&inverse.m_x);
	forward.FUN_004a4e00(&rotation);
	LegoFloat dot = (forward.m_y * target.m_y + target.m_z * forward.m_z) + target.m_x * forward.m_x;
	if (!(dot >= m_lookThreshold)) {
		LegoFloat blend;
		if ((m_lookFlags & 1) != 0) {
			m_lookBlend = 0.0f;
			m_lookFlags &= ~1u;
		}
		blend = m_lookBlend;
		if (!(blend >= 1.0f)) {
			Quaternion local = record->m_localOrientation;
			Quaternion saved = m_lookOrientation;
			candidate.Interpolate(&local, &saved, blend);
			m_lookBlend += p_step;
		}
		else {
			candidate = record->m_localOrientation;
		}
	}
	else if (m_lookBlend > 0.0f) {
		m_lookBlend -= p_step;
		if (!(m_lookBlend >= 0.0f)) {
			m_lookBlend = 0.0f;
		}
		Quaternion saved = m_lookOrientation;
		Quaternion targetOrientation = candidate;
		candidate.Interpolate(&saved, &targetOrientation, m_lookBlend);
	}
	record->m_localOrientation = candidate;
	record->RebuildFoyerSkeletonRecordTransform();
	m_appliedLookOrientation = candidate;
	m_lookOrientation = candidate;
}

// FUNCTION: LEGORACERS2 0x004c8150 FOLDED
LegoU32 __fastcall GetFoyerTemplateObjectCategory(GameObject*, void*)
{
	return 2;
}
