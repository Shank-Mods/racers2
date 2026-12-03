#include "frontend/preview/cardisplay.h"
#include "game/objects/gameobjectdispatch.h"
#include "physics/dynamics/physicallifecycle.h"

// GLOBAL: LEGORACERS2 0x00549bb4
LegoU32 g_nextPhysicalLifecycleId = 1;

#define PHYSICAL_CALLBACK(p_function) ((void(__cdecl*)())(p_function))
// Retail ABI function-pointer table: 0x00535398; complete inventory verified
// against both the original PE and the rebuilt linker map.
// GLOBAL: LEGORACERS2 0x00535398
const PhysicalLifecycleDispatch g_physicalLifecycleDispatch = {
	{PHYSICAL_CALLBACK(&IsLifecycleActive),
	 PHYSICAL_CALLBACK(&GetLifecycleParentValue),
	 PHYSICAL_CALLBACK(&GameObjectBaseTrue),
	 PHYSICAL_CALLBACK(&CarDisplayLifecycleCopyTargetData),
	 PHYSICAL_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 PHYSICAL_CALLBACK(&GetLifecyclePosition),
	 PHYSICAL_CALLBACK(&GetLifecycleRotation),
	 PHYSICAL_CALLBACK(&GetLifecycleOrientation),
	 PHYSICAL_CALLBACK(&SetLifecyclePosition),
	 PHYSICAL_CALLBACK(&SetLifecycleOrientation),
	 PHYSICAL_CALLBACK(&GetLifecycleParent),
	 PHYSICAL_CALLBACK(&GameObjectBaseZero),
	 PHYSICAL_CALLBACK(&GameObjectBaseZero),
	 PHYSICAL_CALLBACK(&GameObjectBaseZeroOneArgument),
	 PHYSICAL_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 PHYSICAL_CALLBACK(&GameObjectBaseNoOpTwoArguments),
	 PHYSICAL_CALLBACK(&CaptureLifecycleTransform),
	 PHYSICAL_CALLBACK(&GetCapturedLifecycleTransform),
	 PHYSICAL_CALLBACK(&DestroyCarDisplayBaseTransform),
	 PHYSICAL_CALLBACK(&ClearLifecycleMotion)}
};
#undef PHYSICAL_CALLBACK

// FUNCTION: LEGORACERS2 0x004a6070
PhysicalLifecycleState* PhysicalLifecycleState::ConstructPhysicalLifecycleState(GameObject* p_owner, const PhysicalLifecycleParameters* p_parameters)
{
	m_base.m_owner = p_owner;
	m_base.m_stateFlags &= ~1u;
	m_base.m_collisionProxy = NULL;
	m_orientation = p_parameters->m_orientation;
	m_position = p_parameters->m_position;
	m_contactFriction = p_parameters->m_contactFriction;
	m_contactResponse = p_parameters->m_contactResponse;
	m_unk0x58 = p_parameters->m_propertyIndex;
	m_base.m_vtable = (const GameLifecycleDispatchView*) &g_carDisplayBaseTransformDispatch;
	m_base.m_stateFlags &= ~2u;
	m_orientation.Normalize();
	m_rotation.FUN_004a4d30(&m_orientation.m_x);
	m_base.m_vtable = (const GameLifecycleDispatchView*) &g_physicalLifecycleDispatch;
	((LegoU8*) &m_unk0xa0)[0] = 0;
	((LegoU8*) &m_unk0xa0)[1] = 0;
	m_parentValue = g_nextPhysicalLifecycleId++;
	m_mass = p_parameters->m_mass;
	m_inverseMass = 1.0f / m_mass;
	m_inverseInertia = p_parameters->m_inertia;
	LegoFloat inverseMass = m_inverseMass;
	Vector3* inertia = &m_inverseInertia;
	inertia->m_x *= inverseMass;
	inertia->m_y *= inverseMass;
	inertia->m_z *= inverseMass;
	m_parameters = p_parameters;
	ResetPhysicalLifecycleState(p_owner);
	return this;
}

// FUNCTION: LEGORACERS2 0x004a61b0
void AdvancePhysicalLifecycleParentValue()
{
	++g_gameObjectInitializationValue;
	if ((LegoS32) g_gameObjectInitializationValue > 499) {
		g_gameObjectInitializationValue = 100;
	}
}

// STUB: LEGORACERS2 0x004a61d0
void PhysicalLifecycleState::ResetPhysicalLifecycleState(GameObject*)
{
	Vector3 zero = {0.0f, 0.0f, 0.0f};
	m_base.m_stateFlags &= ~2u;
	m_linearMomentum = zero;
	m_angularMomentum = zero;
	m_linearVelocity = zero;
	m_worldAngularVelocity = zero;
	m_force = zero;
	m_torque = zero;
	RebuildInverseInertiaTensor();
	UpdateAndClampVelocities();
	m_parentOffset = zero;
	Quaternion identity = {0.0f, 0.0f, 0.0f, 1.0f};
	m_parentOrientation = identity;
	m_parentValue = g_gameObjectInitializationValue;
	m_savedParentValue = g_gameObjectInitializationValue;
	m_parent = NULL;
	AdvancePhysicalLifecycleParentValue();
	if (m_parameters != NULL) {
		if (m_parameters->m_mass > 999999.875f) {
			LegoU32 active = DecompThiscall(&GetTransformDispatch()->m_isActive, this, 0) != 0;
			m_base.m_stateFlags =
				((m_base.m_stateFlags ^ active) & 1u) ^ m_base.m_stateFlags;
		}
		m_position = m_parameters->m_position;
		m_orientation = m_parameters->m_orientation;
		m_rotation.FUN_004a4d30(&m_orientation.m_x);
		((LegoU8*) &m_unk0xa0)[0] = 0;
		RebuildInverseInertiaTensor();
	}
}
