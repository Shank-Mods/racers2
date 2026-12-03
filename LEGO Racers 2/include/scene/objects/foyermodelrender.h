#ifndef LR2_FOYERMODELRENDER_H
#define LR2_FOYERMODELRENDER_H

#include "core/strings/charbuffer128.h"
#include "game/objects/gamemanager.h"
#include "physics/dynamics/physicallifecycle.h"

// Construction parameters of a physical model object (retail
// sInitGeneralMobile). Retail's file-scope templates are built from nested
// temporaries of these constructors and copied, e.g.
//   FoyerModelRenderTemplate(GameObjectTemplate(flags),
//     PhysicalLifecycleParameters(AtomPhysicsParameters(position,
//       orientation, friction, response, index), mass, inertia), path)
struct FoyerModelRenderTemplate {
	FoyerModelRenderTemplate() {}
	FoyerModelRenderTemplate(
		const GameObjectTemplate& p_base,
		const PhysicalLifecycleParameters& p_physical,
		const CharBuffer128& p_path,
		LegoU32 p_childFlags = 0
	)
		: m_base(p_base), m_physical(p_physical)
	{
		// The path array is copied as a whole, as the CharBuffer128 it came from.
		*(CharBuffer128*) m_path = p_path;
		m_childFlags = p_childFlags;
	}
	GameObjectTemplate m_base;
	PhysicalLifecycleParameters m_physical; // 0x34
	LegoChar m_path[128];                   // 0x6c
	LegoU32 m_childFlags;                   // 0xec
};
DECOMP_SIZE_ASSERT(FoyerModelRenderTemplate, 0xf0);
DECOMP_STATIC_ASSERT(offsetof(FoyerModelRenderTemplate, m_physical) == 0x34);
DECOMP_STATIC_ASSERT(offsetof(FoyerModelRenderTemplate, m_path) == 0x6c);
DECOMP_STATIC_ASSERT(offsetof(FoyerModelRenderTemplate, m_childFlags) == 0xec);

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
