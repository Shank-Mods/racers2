#include "scene/objects/foyermodelrender.h"

#include "frontend/preview/cardisplay.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/objects/gameobjectrenderprep.h"
#include "memory/memoryheap.h"
#include "physics/dynamics/physicallifecycle.h"

#include <new>


LegoU32 __fastcall IntegrateFoyerLifecycleMotion(PhysicalLifecycleState*, void*);
LegoU32 __fastcall ApplyFoyerLifecycleForces(PhysicalLifecycleState*, void*);
static GameObject* __fastcall DestroyFoyerLifecycleOwner(PhysicalLifecycleState*, void*, LegoU32);
LegoU32 __fastcall IntegrateFoyerModelRenderMotion(GameObject*, void*);
LegoU32 __fastcall ApplyFoyerModelRenderForces(GameObject*, void*);

static const void* __fastcall GetFoyerModelRenderTypeAddress(GameObject* p_object, void*)
{
	// Retail 0x40ec90 is the shared LEA EAX,[ECX+4]; RET body.
	return &p_object->m_type;
}

#define FOYER_CALLBACK(p_function) ((void(__cdecl*)())(p_function))
// Retail ABI function-pointer table: 0x00536264.
extern const PhysicalLifecycleDispatch g_foyerModelLifecycleDispatch;
const PhysicalLifecycleDispatch g_foyerModelLifecycleDispatch = {
	{FOYER_CALLBACK(&IsLifecycleActive),
	 FOYER_CALLBACK(&GetLifecycleParentValue),
	 FOYER_CALLBACK(&GameObjectBaseTrue),
	 FOYER_CALLBACK(&CarDisplayLifecycleCopyTargetData),
	 FOYER_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 FOYER_CALLBACK(&GetLifecyclePosition),
	 FOYER_CALLBACK(&GetLifecycleRotation),
	 FOYER_CALLBACK(&GetLifecycleOrientation),
	 FOYER_CALLBACK(&SetLifecyclePosition),
	 FOYER_CALLBACK(&SetLifecycleOrientation),
	 FOYER_CALLBACK(&GetLifecycleParent),
	 FOYER_CALLBACK(&IntegrateFoyerLifecycleMotion),
	 FOYER_CALLBACK(&ApplyFoyerLifecycleForces),
	 FOYER_CALLBACK(&GameObjectBaseZeroOneArgument),
	 FOYER_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 FOYER_CALLBACK(&GameObjectBaseNoOpTwoArguments),
	 FOYER_CALLBACK(&CaptureLifecycleTransform),
	 FOYER_CALLBACK(&GetCapturedLifecycleTransform),
	 FOYER_CALLBACK(&DestroyFoyerLifecycleOwner),
	 FOYER_CALLBACK(&ClearLifecycleMotion)}
};
#undef FOYER_CALLBACK

// Retail ABI function-pointer table: 0x005362b4.
const FoyerModelRenderDispatch g_foyerModelRenderDispatch = {
	{&DestroyFoyerModelRenderObject,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeFoyerModelRenderObject,
	 &GameObjectBaseTrue,
	 &GameObjectBaseZeroOneArgument,
	 &CarDisplayModelRemove,
	 &IntegrateFoyerModelRenderMotion,
	 &ApplyFoyerModelRenderForces,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseDrawChild,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 (GameObjectDispatchView::Update) &UpdateFoyerModelRenderRegion},
	&GetFoyerModelRenderTypeAddress
};

void InitializeFoyerModelRenderBase(GameObject* p_object, GameObjectTemplate* p_template)
{
	PhysicalLifecycleState* state = (PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58);
	FoyerModelRenderTemplate* parameters = (FoyerModelRenderTemplate*) p_template;
	state->ConstructPhysicalLifecycleState(p_object, &parameters->m_physical);
	p_object->m_vtable = &g_foyerModelRenderDispatch.m_object;
	state->m_base.m_vtable = (const GameLifecycleDispatchView*) &g_foyerModelLifecycleDispatch;
	const Quaternion* orientation = state->m_parent == NULL ? &state->m_orientation : state->GetWorldOrientation();
	const Vector3* position = state->m_parent == NULL ? &state->m_position : state->GetWorldPosition();
	ConstructGameObjectModelBinding(
		p_object,
		NULL,
		(const LegoU8*) parameters->m_path,
		&position->m_x,
		&orientation->m_x,
		parameters->m_childFlags & 1
	);
}

void ReleaseFoyerModelRenderBase(GameObject* p_object)
{
	p_object->m_vtable = &g_foyerModelRenderDispatch.m_object;
	PhysicalLifecycleState* state = (PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58);
	state->m_base.m_vtable = (const GameLifecycleDispatchView*) &g_foyerModelLifecycleDispatch;
	DestroyGameObjectModelBindingForOwner(p_object, NULL);
	state->m_base.m_vtable = (const GameLifecycleDispatchView*) &g_carDisplayBaseTransformDispatch;
}

void RemoveFoyerModelRenderObject(GameObject* p_object)
{
	CarDisplayModelRemove(p_object, NULL);
}

void ApplyFoyerModelRenderTransform(GameObject* p_object, const LegoFloat* p_position, const LegoFloat* p_rotation)
{
	PhysicalLifecycleState* state = (PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58);
	const LifecycleTransformDispatch* dispatch = state->GetTransformDispatch();
	dispatch->m_setPosition(state, NULL, (const Vector3*) p_position);
	typedef void(__fastcall * SetOrientation)(PhysicalLifecycleState*, void*, const Quaternion*);
	SetOrientation setOrientation = *(SetOrientation*) ((const LegoU8*) state->m_base.m_vtable + 0x24);
	setOrientation(state, NULL, (const Quaternion*) p_rotation);
}

// STUB: LEGORACERS2 0x00433480
LegoU32 __fastcall IntegrateFoyerLifecycleMotion(PhysicalLifecycleState* p_state, void*)
{
	return DecompThiscallFunction(&IntegrateFoyerModelRenderMotion, (GameObject*) ((LegoU8*) p_state - 0x58));
}

// STUB: LEGORACERS2 0x00433490
LegoU32 __fastcall ApplyFoyerLifecycleForces(PhysicalLifecycleState* p_state, void*)
{
	return DecompThiscallFunction(&ApplyFoyerModelRenderForces, (GameObject*) ((LegoU8*) p_state - 0x58));
}

// FUNCTION: LEGORACERS2 0x00473b10
GameObject* __fastcall DestroyFoyerModelRenderObject(GameObject* p_object, void*, LegoU32 p_flags)
{
	((FoyerModelRenderObject*) p_object)->Destruct();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// Retail: ret 8. A virtual slot in three dispatch tables (0x005313ac, 0x00533a74,
// 0x005364a0); the PS2 name map suggests cAISupervisor::SetAIObjectSleeping (low confidence).
// FUNCTION: LEGORACERS2 0x00489970 FOLDED
void __fastcall IgnoreAIObjectSleeping(void*, void*, LegoU32, LegoU32)
{
}

// Retail: mov eax, dword ptr [esp + 4] ; mov dword ptr [ecx + 0x1c], eax ; ret 4
// FUNCTION: LEGORACERS2 0x0048b0c0
void __fastcall FUN_0048b0c0(void* p_this, void*, LegoU32 p_value)
{
	*(LegoU32*) ((LegoU8*) p_this + 0x1c) = p_value;
}

// STUB: LEGORACERS2 0x0048da40
static GameObject* __fastcall DestroyFoyerLifecycleOwner(PhysicalLifecycleState* p_state, void*, LegoU32 p_flags)
{
	return DecompThiscallFunction(&DestroyFoyerModelRenderObject, (GameObject*) ((LegoU8*) p_state - 0x58), p_flags);
}

// STUB: LEGORACERS2 0x004bce10
GameObject* __fastcall ConstructFoyerModelRenderObject(
	GameObject* p_object,
	void*,
	GameObjectType p_type,
	GameObjectTemplate* p_template
)
{
	new (p_object) GameObject(p_type, p_template, p_object == NULL ? NULL : (LegoU8*) p_object + 0x58);
	InitializeFoyerModelRenderBase(p_object, p_template);
	return p_object;
}

// STUB: LEGORACERS2 0x004bcea0
void FoyerModelRenderObject::Destruct()
{
	// ReleaseFoyerModelRenderBase, written out in place as retail does.
	m_vtable = &g_foyerModelRenderDispatch.m_object;
	PhysicalLifecycleState* state = (PhysicalLifecycleState*) ((LegoU8*) this + 0x58);
	state->m_base.m_vtable = (const GameLifecycleDispatchView*) &g_foyerModelLifecycleDispatch;
	DecompThiscallFunctionVoid(&DestroyGameObjectModelBindingForOwner, this);
	state->m_base.m_vtable = (const GameLifecycleDispatchView*) &g_carDisplayBaseTransformDispatch;
	this->GameObject::~GameObject();
}

// STUB: LEGORACERS2 0x004bced0
void __fastcall InitializeFoyerModelRenderObject(GameObject* p_object, void*)
{
	((GameObjectModelBinding*) p_object->m_unk0x48)->InitializeGameObjectModelBinding();
	((PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58))->ResetPhysicalLifecycleState(p_object);
	p_object->GameObject::Initialize();
}

// FUNCTION: LEGORACERS2 0x004bcf10
LegoU32 __fastcall IntegrateFoyerModelRenderMotion(GameObject* p_object, void* p_edx)
{
	return IntegratePhysicalLifecycleMotion((PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58), p_edx);
}

// FUNCTION: LEGORACERS2 0x004bcf20
LegoU32 __fastcall ApplyFoyerModelRenderForces(GameObject* p_object, void* p_edx)
{
	return ApplyPhysicalLifecycleDampingAndGravity((PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58), p_edx);
}

struct FoyerModelRenderDrawState {
	undefined m_prefix[0x180];
	LegoFloat m_visibilityOverride;
	LegoU32 m_anyView;
	void* m_view;
};
DECOMP_STATIC_ASSERT(offsetof(FoyerModelRenderDrawState, m_visibilityOverride) == 0x180);

// STUB: LEGORACERS2 0x004bcf60
void __fastcall DrawFoyerModelRenderObject(GameObject* p_object, void*)
{

	FoyerModelRenderDrawState* state = (FoyerModelRenderDrawState*) p_object;
	if (p_object->m_unk0x48 != NULL && (state->m_anyView != 0 || state->m_view == g_unk0x00679ef0)) {
		LegoBool32 visible = p_object->IsVisible();
		if (state->m_visibilityOverride > 0.0f) {
			((GameObjectModelBinding*) p_object->m_unk0x48)->m_unk0xC0 = *(LegoU32*) &state->m_visibilityOverride;
		}
		// Retail tests only x87 carry, accepting unordered overrides here.
		if (!(state->m_visibilityOverride >= 1.0f)) {
			GameObjectModelBinding* binding = (GameObjectModelBinding*) p_object->m_unk0x48;
			if (visible == 1) {
				binding->m_vtable->m_update(binding, NULL);
			}
			else {
				binding->UpdateGameObjectModelBindingVisibility();
			}
		}
	}
}

// The track's moving scenery ("cGeneralMobile") is this physical model object
// with type 9. The saved record is always kept (flag 4) first.
// STUB: LEGORACERS2 0x004bd040
static GameObject* __fastcall ConstructGeneralMobile(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	if ((p_template->m_flags & 4) != 4) {
		p_template->m_flags |= 4;
	}
	void* storage = AllocateHeapMemory(0x180);
	if (storage == NULL) {
		return NULL;
	}
	return ConstructFoyerModelRenderObject((GameObject*) storage, NULL, e_gameObjectClass9, p_template);
}

static const LegoChar* __fastcall GetGeneralMobileFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// GLOBAL: LEGORACERS2 0x00536304
static const GameObjectFactoryDispatch g_generalMobileFactoryDispatch = {
	&GetGeneralMobileFactoryClassName,
	&ConstructGeneralMobile,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct GeneralMobileFactoryRegistration : GameObjectFactoryEntry {
	GeneralMobileFactoryRegistration() : GameObjectFactoryEntry("cGeneralMobile") { m_vtable = &g_generalMobileFactoryDispatch; }
};

// Registered by the static initializer at 0x004bd020.
// GLOBAL: LEGORACERS2 0x0067a070
static GeneralMobileFactoryRegistration g_generalMobileFactoryRegistration;