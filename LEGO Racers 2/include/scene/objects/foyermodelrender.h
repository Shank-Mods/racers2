#ifndef LR2_FOYERMODELRENDER_H
#define LR2_FOYERMODELRENDER_H

#include "core/strings/charbuffer128.h"
#include "game/objects/gamemanager.h"
#include "physics/dynamics/physicallifecycle.h"

// The flag word at the end of a model template. Bit 0 is passed to the model
// binding (retail cRenderObject's last argument); the others are unknown.
struct FoyerModelRenderFlagBits {
	LegoU32 m_bindingFlag : 1;
	LegoU32 m_unk0x01 : 1;
	LegoU32 m_unk0x02 : 30;
};

// Construction parameters of a physical model object (retail
// sInitGeneralMobile). Retail's file-scope templates are built from nested
// temporaries of these constructors, e.g.
//   FoyerModelRenderTemplate(GameObjectTemplate(flags),
//     PhysicalLifecycleParameters(AtomPhysicsParameters(position,
//       orientation, friction, response, index), mass, inertia), path)
// VC6 expands in-line temporaries (with their default arguments) before it
// constructs plain ones such as the path; templates whose path retail builds
// first are ModelTemplateFromFlags (below).
struct FoyerModelRenderTemplate {
	FoyerModelRenderTemplate() {}
	FoyerModelRenderTemplate(
		const GameObjectTemplate& p_base,
		const PhysicalLifecycleParameters& p_physical,
		const CharBuffer128& p_path,
		LegoU32 p_bindingFlag = 0
	)
		: m_base(p_base), m_physical(p_physical)
	{
		SetPath(p_path);
		SetFlagBits(p_bindingFlag);
	}
	// The path array is copied as a whole, as the CharBuffer128 it came from.
	void SetPath(const CharBuffer128& p_path) { *(CharBuffer128*) m_path = p_path; }
	void SetFlagBits(LegoU32 p_bindingFlag)
	{
		m_flagBits.m_bindingFlag = p_bindingFlag;
		m_flagBits.m_unk0x01 = 0;
		m_flagBits.m_unk0x02 = 0;
	}

	GameObjectTemplate m_base;
	PhysicalLifecycleParameters m_physical; // 0x34
	LegoChar m_path[128];                   // 0x6c
	union {
		LegoU32 m_childFlags; // 0xec
		FoyerModelRenderFlagBits m_flagBits;
	};
};
DECOMP_SIZE_ASSERT(FoyerModelRenderTemplate, 0xf0);
DECOMP_STATIC_ASSERT(offsetof(FoyerModelRenderTemplate, m_physical) == 0x34);
DECOMP_STATIC_ASSERT(offsetof(FoyerModelRenderTemplate, m_path) == 0x6c);
DECOMP_STATIC_ASSERT(offsetof(FoyerModelRenderTemplate, m_childFlags) == 0xec);

// A model template given its object flags (and name) instead of a
// GameObjectTemplate: the object template is built inside, after the path.
struct ModelTemplateFromFlags : FoyerModelRenderTemplate {
	ModelTemplateFromFlags(
		LegoU32 p_flags,
		const PhysicalLifecycleParameters& p_physical,
		const CharBuffer128& p_path
	)
		: FoyerModelRenderTemplate(GameObjectTemplate(p_flags), p_physical, p_path)
	{
	}
	ModelTemplateFromFlags(
		LegoU32 p_flags,
		const CharBuffer24& p_name,
		const PhysicalLifecycleParameters& p_physical,
		const CharBuffer128& p_path
	)
		: FoyerModelRenderTemplate(GameObjectTemplate(p_flags, p_name), p_physical, p_path)
	{
	}
};

struct FoyerModelRenderDispatch {
	GameObjectDispatchView m_object;
	const void*(__fastcall* m_getTypeAddress)(GameObject*, void*);
};
DECOMP_SIZE_ASSERT(FoyerModelRenderDispatch, 0x54);
extern const FoyerModelRenderDispatch g_foyerModelRenderDispatch;

// A physical model object: a GameObject with its PhysicalLifecycleState at
// +0x58, the base of weapons, pickups and mobiles. Only its non-virtual
// methods are modelled; derived objects reach them through a cast.
struct FoyerModelRenderObject : GameObject {
	void Destruct();
};

GameObject* __fastcall ConstructFoyerModelRenderObject(GameObject*, void*, GameObjectType, GameObjectTemplate*);
GameObject* __fastcall DestroyFoyerModelRenderObject(GameObject*, void*, LegoU32);
void InitializeFoyerModelRenderBase(GameObject*, GameObjectTemplate*);
void ReleaseFoyerModelRenderBase(GameObject*);
LegoU32 __fastcall IntegrateFoyerLifecycleMotion(PhysicalLifecycleState*, void*);
LegoU32 __fastcall ApplyFoyerLifecycleForces(PhysicalLifecycleState*, void*);
// Slot +0x48 of the physical-state table: destroys the owning object.
GameObject* __fastcall DestroyFoyerLifecycleOwner(PhysicalLifecycleState*, void*, LegoU32);
LegoU32 __fastcall IntegrateFoyerModelRenderMotion(GameObject*, void*);
LegoU32 __fastcall ApplyFoyerModelRenderForces(GameObject*, void*);
void __fastcall DrawFoyerModelRenderObject(GameObject*, void*);
void __fastcall InitializeFoyerModelRenderObject(GameObject*, void* = NULL);
void RemoveFoyerModelRenderObject(GameObject*);
void ApplyFoyerModelRenderTransform(GameObject*, const LegoFloat*, const LegoFloat*);
LegoBool32 __fastcall UpdateFoyerModelRenderRegion(GameObject*, void*, void*);

#endif
