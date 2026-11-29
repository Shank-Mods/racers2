#include "frontend/preview/cardisplay.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisioncontacts.h"
#include "physics/dynamics/cachedconstraint.h"
#include "physics/dynamics/physicallifecycle.h"
#include "scene/objects/foyermodelrender.h"

#include <new.h>

__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_address);
void InitializeCharacterVisualHeadBase(GameObject* p_object, GameObjectTemplate* p_template);
void ReleaseFoyerModelRenderBase(GameObject* p_object);
GameObject* __fastcall DestroyCharacterVisualHead(GameObject* p_object, void*, LegoU32 p_flags);
extern const GameObjectDispatchView g_characterVisualHeadDispatch;
extern const PhysicalLifecycleDispatch g_characterVisualHeadLifecycleDispatch;

// A wheel placed on a track ("cWheel", type 9; PS2 Wheel): a physical model
// object (the same base as a character head) with a contact constraint at
// 0x18c. It spins around an axis and, once a contact pushes it high enough,
// drives against what it touches. Stage one: construction, setup, the
// parent and contact callbacks and destruction. Moving the wheel (0x004ccc40)
// and its forces (0x004ccb10) are guards.

struct WheelObject : GameObject {
	PhysicalLifecycleState m_physical;  // 0x058
	undefined m_unk0x180[0x18c - 0x180]; // 0x180, the model base
	LegoU8 m_constraint[0x68];           // 0x18c, CachedConstraint base part
	GameObject* m_attachedParent;        // 0x1f4
	LegoFloat m_unk0x1f8;                // 0x1f8, record +0xf0
	LegoFloat m_unk0x1fc;                // 0x1fc, record +0xf4
	LegoFloat m_unk0x200;                // 0x200, record +0xf8
	Vector3 m_unk0x204;                  // 0x204, record +0xfc
	Vector3 m_unk0x210;                  // 0x210, record +0x108
	LegoFloat m_unk0x21c;                // 0x21c, record +0x114
	LegoFloat m_unk0x220;                // 0x220, negated record +0x118
	LegoFloat m_unk0x224;                // 0x224, negated record +0x11c
	LegoFloat m_unk0x228;                // 0x228, record +0x120
	LegoU32 m_unk0x22c;                  // 0x22c, record +0x128
	LegoU32 m_unk0x230;                  // 0x230, record +0x12c
	LegoU32 m_unk0x234;                  // 0x234, record +0x124
	LegoU32 m_axisFlags;                 // 0x238, record +0x130
	LegoFloat m_contactState;            // 0x23c, 2.0 once driving
	Vector3 m_contactNormal;             // 0x240
	undefined m_unk0x24c[0x258 - 0x24c];
	LegoFloat m_contactPenetration; // 0x258
	LegoU32 m_unk0x25c;             // 0x25c
	LegoFloat m_unk0x260;           // 0x260
	LegoFloat m_unk0x264;           // 0x264
	Vector3 m_attachedOffset;       // 0x268
	LegoU32 m_unk0x274;             // 0x274
	LegoU32 m_unk0x278;             // 0x278
	LegoU32 m_unk0x27c;             // 0x27c
	LegoU32 m_unk0x280;             // 0x280
	LegoU32 m_unk0x284;             // 0x284
	undefined m_unk0x288[0x294 - 0x288];

	WheelObject(GameObjectTemplate* p_template);
	~WheelObject();
	CachedConstraint* GetConstraint() { return (CachedConstraint*) m_constraint; }
};
DECOMP_SIZE_ASSERT(WheelObject, 0x294);
DECOMP_STATIC_ASSERT(offsetof(WheelObject, m_physical) == 0x58);
DECOMP_STATIC_ASSERT(offsetof(WheelObject, m_attachedParent) == 0x1f4);
DECOMP_STATIC_ASSERT(offsetof(WheelObject, m_contactState) == 0x23c);

struct WheelDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getAllocationSize)(GameObject*, void*);
};

static inline WheelObject* WheelFromPhysical(PhysicalLifecycleState* p_state)
{
	return (WheelObject*) ((LegoU8*) p_state - offsetof(WheelObject, m_physical));
}

GameObject* __fastcall DestroyWheel(GameObject* p_object, void*, LegoU32 p_flags);
static LegoU32 __fastcall GetWheelSize(GameObject*, void*);
void __fastcall InitializeWheel(GameObject* p_object, void*);
static void __fastcall AttachWheel(GameObject* p_object, void*);
static void __fastcall DetachWheel(GameObject* p_object, void*);
LegoU32 __fastcall MoveWheel(GameObject* p_object, void*);
LegoU32 __fastcall ApplyWheelForces(GameObject* p_object, void*);
static LegoU32 __fastcall MarkWheelContact(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact);
LegoU32 __fastcall TakeWheelContact(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact);
static LegoU32 __fastcall MoveWheelLifecycle(PhysicalLifecycleState* p_state, void*);
static LegoU32 __fastcall ApplyWheelLifecycleForces(PhysicalLifecycleState* p_state, void*);
static GameObject* __fastcall DestroyWheelLifecycle(PhysicalLifecycleState* p_state, void*, LegoU32 p_flags);
static void __fastcall ClearWheelMotion(PhysicalLifecycleState* p_state, void*);
static CachedConstraint* __fastcall DestroyWheelConstraint(CachedConstraint* p_constraint, void*, LegoU32 p_flags);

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
static const PhysicalLifecycleDispatch g_wheelLifecycleDispatch = {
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
static const ConstraintBaseDispatch g_wheelConstraintDispatch = {&DestroyWheelConstraint};

// Retail 0x0067b6ac, set at start-up by 0x004cc810.
LegoFloat g_wheelFullTurn = 3.14159265f + 3.14159265f;

// STUB: LEGORACERS2 0x0044b360
GameObject* __fastcall DestroyWheel(GameObject* p_object, void*, LegoU32 p_flags)
{
	((WheelObject*) p_object)->~WheelObject();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// STUB: LEGORACERS2 0x004cc820
WheelObject::WheelObject(GameObjectTemplate* p_template) : GameObject(0x900, p_template, (LegoU8*) this + 0x58)
{
	InitializeCharacterVisualHeadBase(this, p_template);
	new (m_constraint) CachedConstraint();
	const LegoU8* record = (const LegoU8*) p_template;
	m_unk0x1f8 = *(const LegoFloat*) (record + 0xf0);
	m_unk0x1fc = *(const LegoFloat*) (record + 0xf4);
	m_unk0x200 = *(const LegoFloat*) (record + 0xf8);
	m_unk0x204 = *(const Vector3*) (record + 0xfc);
	m_unk0x210 = *(const Vector3*) (record + 0x108);
	m_unk0x21c = *(const LegoFloat*) (record + 0x114);
	m_unk0x220 = -*(const LegoFloat*) (record + 0x118);
	m_unk0x224 = -*(const LegoFloat*) (record + 0x11c);
	m_unk0x228 = *(const LegoFloat*) (record + 0x120);
	m_unk0x22c = *(const LegoU32*) (record + 0x128);
	m_unk0x230 = *(const LegoU32*) (record + 0x12c);
	m_unk0x234 = *(const LegoU32*) (record + 0x124);
	m_axisFlags = *(const LegoU32*) (record + 0x130);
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
	wheel->m_contactState = 0.0f;
	wheel->m_contactPenetration = 0.0f;
	wheel->m_unk0x25c = 0;
	wheel->m_unk0x260 = 0.0f;
	wheel->m_unk0x280 = 0;
	wheel->m_attachedParent = NULL;
	wheel->m_unk0x27c = 0;
	wheel->m_unk0x278 = 0;
	wheel->m_unk0x274 = 0;
	wheel->m_unk0x284 = 0;
	wheel->m_unk0x264 = wheel->m_unk0x228;
	wheel->m_attachedOffset.m_x = -99999.0f;
	wheel->m_attachedOffset.m_y = -99999.0f;
	wheel->m_attachedOffset.m_z = -99999.0f;
}

// Retail 0x004cca10 (slot +0x08; inside the inventory entry at 0x004cc940):
// remembers the parent and the offset it was attached at.
static void __fastcall AttachWheel(GameObject* p_object, void*)
{
	WheelObject* wheel = (WheelObject*) p_object;
	wheel->m_attachedParent = wheel->m_parent;
	wheel->m_attachedOffset = *(const Vector3*) ((LegoU8*) wheel + 0xd4);
}

// Retail 0x004cca40 (slot +0x0c).
static void __fastcall DetachWheel(GameObject* p_object, void*)
{
	((WheelObject*) p_object)->m_attachedParent = NULL;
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

// Lifecycle slot +0x38. Until the wheel is driving, a contact with a body
// that is not moving is kept in the constraint; one pushed up far enough
// starts the wheel driving.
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
	if (wheel->m_contactState == 2.0f) {
		return 0;
	}
	wheel->GetConstraint()->CopyContact(p_contact);
	wheel->m_contactNormal = p_contact->m_normal;
	wheel->m_contactPenetration = p_contact->m_penetration;
	if (!(wheel->m_contactNormal.m_y < 0.25f)) {
		wheel->m_contactState = 2.0f;
	}
	return 0;
}

// PS2 Wheel::ApplyForces (slot +0x24).
// STUB: LEGORACERS2 0x004ccb10
LegoU32 __fastcall ApplyWheelForces(GameObject*, void*)
{
	ReportUnfinishedFunction(0x004ccb10);
}

// PS2 Wheel::Move (slot +0x20).
// STUB: LEGORACERS2 0x004ccc40
LegoU32 __fastcall MoveWheel(GameObject*, void*)
{
	ReportUnfinishedFunction(0x004ccc40);
}

// Retail 0x004cd6a0 (lifecycle slot +0x4c; inside the inventory entry at
// 0x004cd3e0): stops the body and the wheel's spin.
static void __fastcall ClearWheelMotion(PhysicalLifecycleState* p_state, void*)
{
	ClearLifecycleMotion(p_state, NULL);
	WheelFromPhysical(p_state)->m_unk0x260 = 0.0f;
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

// Retail 0x0044ca30 (lifecycle slot +0x48).
static GameObject* __fastcall DestroyWheelLifecycle(PhysicalLifecycleState* p_state, void*, LegoU32 p_flags)
{
	return DestroyWheel(WheelFromPhysical(p_state), NULL, p_flags);
}

// Retail 0x0044ca40 (constraint slot +0x00).
static CachedConstraint* __fastcall DestroyWheelConstraint(CachedConstraint* p_constraint, void*, LegoU32 p_flags)
{
	return (CachedConstraint*) DestroyWheel(
		(GameObject*) ((LegoU8*) p_constraint - offsetof(WheelObject, m_constraint)),
		NULL,
		p_flags
	);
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
