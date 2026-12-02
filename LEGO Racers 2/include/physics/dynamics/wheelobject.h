#ifndef LR2_WHEELOBJECT_H
#define LR2_WHEELOBJECT_H

#include "game/objects/gamemanager.h"
#include "math/vector3.h"
#include "physics/dynamics/cachedconstraint.h"
#include "physics/dynamics/physicallifecycle.h"
#include "scene/objects/foyermodelrender.h"

#include <stddef.h>

struct CollisionContact;

// Construction record of a wheel: a physical model template followed by the
// suspension and drive parameters.
struct WheelObjectTemplate {
	FoyerModelRenderTemplate m_model;
	LegoFloat m_steeringScale;      // 0xf0
	LegoFloat m_brakeScale;         // 0xf4
	LegoFloat m_driveScale;         // 0xf8
	Vector3 m_suspensionAxis;       // 0xfc, the travel direction in the parent's space
	Vector3 m_axle;                 // 0x108
	LegoFloat m_radius;             // 0x114
	LegoFloat m_springRate;         // 0x118, stored negated
	LegoFloat m_damping;            // 0x11c, stored negated
	LegoFloat m_restLength;         // 0x120
	LegoFloat m_contactHeightScale; // 0x124
	LegoFloat m_grip;               // 0x128
	LegoFloat m_spinResponse;       // 0x12c
	LegoU32 m_axisFlags;            // 0x130, the wheel's bit in the parent's contact mask
};
DECOMP_SIZE_ASSERT(WheelObjectTemplate, 0x134);

// A wheel on a car ("cWheel", type 9; PS2 Wheel): a physical model object
// (the same base as a character head) with a suspension constraint at 0x18c.
// It spins around an axis, is pulled towards its rest offset on the parent by
// a spring and damper, and drives against what it touches.
struct WheelObject : GameObject {
	void UpdateSpin(LegoFloat p_length, LegoFloat p_torque);
	PhysicalLifecycleState m_physical;   // 0x058
	undefined m_unk0x180[0x18c - 0x180]; // 0x180, the model base
	LegoU8 m_constraint[0x68];           // 0x18c, CachedConstraint base part
	GameObject* m_attachedParent;        // 0x1f4
	LegoFloat m_steeringScale;           // 0x1f8, template +0xf0
	LegoFloat m_brakeScale;              // 0x1fc, template +0xf4
	LegoFloat m_driveScale;              // 0x200, template +0xf8
	Vector3 m_suspensionAxis;            // 0x204, template +0xfc
	Vector3 m_axle;                      // 0x210, template +0x108
	LegoFloat m_radius;                  // 0x21c, template +0x114
	LegoFloat m_springRate;              // 0x220, negated template +0x118
	LegoFloat m_damping;                 // 0x224, negated template +0x11c
	LegoFloat m_restLength;              // 0x228, template +0x120
	LegoFloat m_grip;                    // 0x22c, template +0x128
	LegoFloat m_spinResponse;            // 0x230, template +0x12c
	LegoFloat m_contactHeightScale;      // 0x234, template +0x124
	LegoU32 m_axisFlags;                 // 0x238, template +0x130
	LegoU32 m_contactSequence;           // 0x23c, g_gameMovementSequence when the wheel last took a contact
	Vector3 m_contactNormal;             // 0x240
	undefined m_unk0x24c[0x258 - 0x24c];
	LegoFloat m_contactPenetration; // 0x258
	LegoFloat m_spinAngle;          // 0x25c, radians in [0, 2pi)
	LegoFloat m_spinSpeed;          // 0x260
	LegoFloat m_suspensionLength;   // 0x264, smoothed
	Vector3 m_attachedOffset;       // 0x268
	LegoU32 m_inContact;            // 0x274
	LegoS32 m_contactFrames;        // 0x278, frames in (or out of) contact
	WheelObject* m_partner;         // 0x27c, the wheel on the same axle
	GameObject* m_groundObject;     // 0x280, owner of the body touched
	LegoFloat m_slipSpeed;          // 0x284
	Vector3 m_rollingVelocity;      // 0x288

	WheelObject(GameObjectTemplate* p_template);
	~WheelObject();
	CachedConstraint* GetConstraint() { return (CachedConstraint*) m_constraint; }
	ConstraintEndpoint* GetEndpoint(LegoU32 p_index) { return &GetConstraint()->m_endpoints[p_index]; }
};
DECOMP_SIZE_ASSERT(WheelObject, 0x294);
DECOMP_STATIC_ASSERT(offsetof(WheelObject, m_physical) == 0x58);
DECOMP_STATIC_ASSERT(offsetof(WheelObject, m_attachedParent) == 0x1f4);
DECOMP_STATIC_ASSERT(offsetof(WheelObject, m_contactSequence) == 0x23c);

// The number of the current movement step (GameManager::MoveObjects). A wheel
// takes at most one contact per step.
extern LegoU32 g_gameMovementSequence;
DECOMP_STATIC_ASSERT(offsetof(WheelObject, m_spinAngle) == 0x25c);
DECOMP_STATIC_ASSERT(offsetof(WheelObject, m_rollingVelocity) == 0x288);

struct WheelDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getAllocationSize)(GameObject*, void*);
};

inline WheelObject* WheelFromPhysical(PhysicalLifecycleState* p_state)
{
	return (WheelObject*) ((LegoU8*) p_state - offsetof(WheelObject, m_physical));
}

// Shared by the car wheel (Car x Wheel x), which derives from WheelObject.
GameObject* __fastcall DestroyWheel(GameObject* p_object, void*, LegoU32 p_flags);
void __fastcall InitializeWheel(GameObject* p_object, void*);
void __fastcall AttachWheel(GameObject* p_object, void*);
void __fastcall DetachWheel(GameObject* p_object, void*);
GameObject* __fastcall GetWheelParent(GameObject* p_object, void*);
LegoU32 __fastcall TakeWheelContact(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact);
LegoU32 __fastcall ApplyWheelForces(GameObject* p_object, void*);
LegoU32 __fastcall MoveWheel(GameObject* p_object, void*);
void __fastcall GetWheelSteeringRotation(WheelObject* p_wheel, void*, Quaternion* p_result, LegoBool32 p_local);
void __fastcall ClearWheelMotion(PhysicalLifecycleState* p_state, void*);
CachedConstraint* __fastcall DestroyWheelConstraint(CachedConstraint* p_constraint, void*, LegoU32 p_flags);
GameObject* __fastcall DestroyWheelLifecycle(PhysicalLifecycleState* p_state, void*, LegoU32 p_flags);

extern const PhysicalLifecycleDispatch g_wheelLifecycleDispatch;
extern const ConstraintBaseDispatch g_wheelConstraintDispatch;

#endif // LR2_WHEELOBJECT_H
