#ifndef LR2_FOYERMODELRENDER_H
#define LR2_FOYERMODELRENDER_H

#include "core/strings/charbuffer128.h"
#include "game/objects/gamemanager.h"
#include "physics/dynamics/physicallifecycle.h"

// The flag word at the end of a model template. Bit 0 goes to the model
// binding (retail cRenderObject's last argument): the object loads its own
// copy of the model instead of sharing the cached one (characters, whose
// models are recoloured). The other bits are unknown.
// The fields are also read as the word m_childFlags (bit 0 = m_uncachedModel);
// big-endian GCC allocates bitfields from the most significant bit, so they
// are listed in reverse there to keep the same bits.
struct FoyerModelRenderFlagBits {
#if LR2_BIG_ENDIAN
	LegoU32 m_unk0x02 : 30;
	LegoU32 m_unk0x01 : 1;
	LegoU32 m_uncachedModel : 1;
#else
	LegoU32 m_uncachedModel : 1;
	LegoU32 m_unk0x01 : 1;
	LegoU32 m_unk0x02 : 30;
#endif
};

// Construction parameters of a physical model object (retail
// sInitGeneralMobile). Retail's file-scope templates are built from nested
// temporaries of these constructors, e.g.
//   FoyerModelRenderTemplate(GameObjectTemplate(flags),
//     PhysicalLifecycleParameters(AtomPhysicsParameters(position,
//       orientation, friction, response, index), mass, inertia), path)
// VC6 expands in-line temporaries (with their default arguments) before it
// constructs plain ones such as CharBuffer128("..."), but converts a plain
// string argument before either: retail templates whose path is built first
// pass the path as a string.
struct FoyerModelRenderTemplate {
	FoyerModelRenderTemplate() {}
	FoyerModelRenderTemplate(
		const GameObjectTemplate& p_base,
		const PhysicalLifecycleParameters& p_physical,
		const CharBuffer128& p_path,
		LegoU32 p_sharedModel = TRUE
	)
		: m_base(p_base), m_physical(p_physical)
	{
		SetPath(p_path);
		SetFlagBits(p_sharedModel);
	}
	// The path array is copied as a whole, as the CharBuffer128 it came from.
	void SetPath(const CharBuffer128& p_path) { *(CharBuffer128*) m_path = p_path; }
	void SetFlagBits(LegoU32 p_sharedModel)
	{
		m_flagBits.m_uncachedModel = !p_sharedModel;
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

// A skinned model's template: a model template plus the skeleton and skin
// paths (character bodies, the walking bosses, the foyer's animated models).
struct SkinnedModelTemplate : FoyerModelRenderTemplate {
	SkinnedModelTemplate(
		const FoyerModelRenderTemplate& p_model,
		const CharBuffer128& p_skeletonPath,
		const CharBuffer128& p_skinPath
	)
		: FoyerModelRenderTemplate(p_model), m_skeletonPath(p_skeletonPath), m_skinPath(p_skinPath)
	{
	}
	CharBuffer128 m_skeletonPath; // 0xf0
	CharBuffer128 m_skinPath;     // 0x170
};
DECOMP_SIZE_ASSERT(SkinnedModelTemplate, 0x1f0);
DECOMP_STATIC_ASSERT(offsetof(SkinnedModelTemplate, m_skeletonPath) == 0xf0);
DECOMP_STATIC_ASSERT(offsetof(SkinnedModelTemplate, m_skinPath) == 0x170);

struct FoyerModelRenderDispatch {
	GameObjectDispatchView m_object;
	const void*(__fastcall* m_getTypeAddress)(GameObject*, void*);
};
DECOMP_SIZE_ASSERT(FoyerModelRenderDispatch, 0x54);
extern const FoyerModelRenderDispatch g_foyerModelRenderDispatch;

// A physical model object: a GameObject with its PhysicalLifecycleState at
// +0x58 (a second base: retail converts the object pointer with a null test),
// the base of weapons, pickups and mobiles. Only its non-virtual methods are
// modelled; derived objects reach them through a cast. The constructor is a
// real one so that callers build the GameObjectType argument in place, as
// retail does (`new FoyerModelRenderObject(type, template)` or a derived
// constructor's base initialiser).
struct FoyerModelRenderObject : GameObject, PhysicalLifecycleState {
	FoyerModelRenderObject(GameObjectType p_type, GameObjectTemplate* p_template);
	void Destruct();
};
DECOMP_SIZE_ASSERT(FoyerModelRenderObject, 0x180);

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
