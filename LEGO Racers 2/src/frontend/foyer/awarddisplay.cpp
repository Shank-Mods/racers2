#include "frontend/foyer/foyerselectionquery.h"
#include "frontend/preview/cardisplay.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/session/gamecontrollersession.h"
#include "memory/memoryheap.h"
#include "render/models/modelresourcecache.h"
#include "render/models/modelresourceloading.h"

#include <stddef.h>
#include <string.h>

// A trophy stand in an Adventure world's foyer ("cAwardDisplay", type 9; PS2
// AwardDisplay). It is a placed model (the general static model object,
// cardisplay.cpp) with a second model, the award. While the award for its
// kind is not earned the stand shows its own model; once it is (checked at
// setup and every update) it shows the award model instead.
//
// Kinds 0..3 are the current world's four tracks, 4..6 its three bonus
// games, 7 its boss: the PlayerData progress words (game controller +0x8c,
// +0x1df4 tracks, +0x1df8 bonus games, +0x1dfc bosses, +0x1e00 the last
// boss) for the world the session has selected.

struct AwardDisplayTemplate {
	GameObjectTemplate m_base;  // 0x00
	undefined m_transform[0x28]; // 0x34: position, rotation, scale (read by the base)
	LegoChar m_modelPath[0x80];  // 0x5c, the stand
	LegoChar m_awardPath[0x80];  // 0xdc, the award
	LegoS32 m_kind;              // 0x15c
};
DECOMP_SIZE_ASSERT(AwardDisplayTemplate, 0x160);

// Mirrors CarDisplayModelObject (frontend/preview/cardisplay.cpp).
struct AwardDisplay : GameObject {
	undefined m_transform[0x5c];       // 0x58, CarDisplayTransformTarget
	LegoChar m_modelPath[0x80];        // 0xb4
	LegoChar m_awardPath[0x80];        // 0x134
	ModelResource* m_model;            // 0x1b4
	ModelResource* m_awardModel;       // 0x1b8
	LegoS32 m_kind;                    // 0x1bc
	LegoU32 m_showingAward;            // 0x1c0

	GameObjectModelBinding* GetBinding() { return (GameObjectModelBinding*) m_unk0x48; }
	LegoU32 IsAwardEarned();
};
DECOMP_SIZE_ASSERT(AwardDisplay, 0x1c4);
DECOMP_STATIC_ASSERT(offsetof(AwardDisplay, m_modelPath) == 0xb4);
DECOMP_STATIC_ASSERT(offsetof(AwardDisplay, m_model) == 0x1b4);
DECOMP_STATIC_ASSERT(offsetof(AwardDisplay, m_showingAward) == 0x1c0);

struct AwardDisplayDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getAllocationSize)(GameObject*, void*);
};
DECOMP_SIZE_ASSERT(AwardDisplayDispatch, 0x54);

LegoU32 __fastcall IsFoyerTrackProgressSet(const LegoU32* p_progress, void*, LegoU32 p_world, LegoU32 p_track);
LegoU32 __fastcall IsFoyerBonusProgressSet(const LegoU32* p_progress, void*, LegoU32 p_world, LegoU32 p_bonus);
LegoU32 __fastcall IsFoyerModeProgressMapped(const LegoU32* p_flags, void*, LegoU32 p_mode);

static LegoU32 __fastcall GetAwardDisplaySize(GameObject*, void*);
GameObject* __fastcall DestroyAwardDisplay(GameObject* p_object, void*, LegoU32 p_flags);
void __fastcall InitializeAwardDisplay(GameObject* p_object, void*);
void __fastcall RemoveAwardDisplay(GameObject* p_object, void*);
LegoU32 __fastcall UpdateAwardDisplay(GameObject* p_object, void*, LegoU32);

// Retail table 0x00530b30.
static const AwardDisplayDispatch g_awardDisplayDispatch = {
	{&DestroyAwardDisplay,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeAwardDisplay,
	 &GameObjectBaseTrue,
	 &UpdateAwardDisplay,
	 &RemoveAwardDisplay,
	 &GameObjectBaseZero,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseDrawChild,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 &GameObjectBaseNoOpOneArgument},
	&GetAwardDisplaySize
};

static const LegoChar* __fastcall GetAwardDisplayFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x00439120 (factory slot +0x04). The base constructor leaves the
// model object's transform table (0x0053529c) in place; retail then stores
// its own copy of that table (0x00530ae0, the same slots).
// STUB: LEGORACERS2 0x00439120
static GameObject* __fastcall ConstructAwardDisplay(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	AwardDisplay* display = (AwardDisplay*) AllocateHeapMemory(sizeof(AwardDisplay));
	if (display == NULL) {
		return NULL;
	}
	ConstructCarDisplayModelObject((CarDisplayModelObject*) display, NULL, 0x900, p_template);
	const AwardDisplayTemplate* source = (const AwardDisplayTemplate*) p_template;
	memcpy(display->m_modelPath, source->m_modelPath, sizeof(display->m_modelPath));
	memcpy(display->m_awardPath, source->m_awardPath, sizeof(display->m_awardPath));
	display->m_showingAward = 0;
	display->m_kind = source->m_kind;
	display->m_vtable = &g_awardDisplayDispatch.m_base;
	return display;
}

// Retail 0x004391b0 (slot +0x50; inside the inventory entry at 0x00439120).
static LegoU32 __fastcall GetAwardDisplaySize(GameObject*, void*)
{
	return sizeof(AwardDisplay);
}

// STUB: LEGORACERS2 0x004391c0
GameObject* __fastcall DestroyAwardDisplay(GameObject* p_object, void*, LegoU32 p_flags)
{
	DestructCarDisplayModelObject(p_object, NULL);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// Loads both models (unless the object came from saved data), sets the
// model object up and shows the award if it is already earned.
// STUB: LEGORACERS2 0x004391e0
void __fastcall InitializeAwardDisplay(GameObject* p_object, void*)
{
	AwardDisplay* display = (AwardDisplay*) p_object;
	if ((display->m_flags & 0x800000) == 0) {
		display->m_model = LoadModelResource(display->m_modelPath, 1, 0, 0);
		display->m_awardModel = LoadModelResource(display->m_awardPath, 1, 0, 0);
	}
	CarDisplayModelInitialize(display, NULL);
	if (display->IsAwardEarned()) {
		display->m_showingAward = 1;
		display->GetBinding()->m_model = display->m_awardModel;
	}
}

// Puts the stand's own model back, shuts the model object down and releases
// both models.
// STUB: LEGORACERS2 0x00439250
void __fastcall RemoveAwardDisplay(GameObject* p_object, void*)
{
	AwardDisplay* display = (AwardDisplay*) p_object;
	display->GetBinding()->m_model = display->m_model;
	CarDisplayModelRemove(display, NULL);
	g_modelResourceCache.Release(display->m_awardModel);
	g_modelResourceCache.Release(display->m_model);
}

// Switches to the award model as soon as the award is earned; returns 1 on
// that update only.
// STUB: LEGORACERS2 0x00439290
LegoU32 __fastcall UpdateAwardDisplay(GameObject* p_object, void*, LegoU32)
{
	AwardDisplay* display = (AwardDisplay*) p_object;
	if (display->m_showingAward == 0 && display->IsAwardEarned()) {
		display->m_showingAward = 1;
		display->GetBinding()->m_model = display->m_awardModel;
		return 1;
	}
	return 0;
}

// STUB: LEGORACERS2 0x004392d0
LegoU32 AwardDisplay::IsAwardEarned()
{
	const LegoU8* playerData = (const LegoU8*) g_gameController.m_unk0x8c;
	LegoU32 progress[2];
	progress[0] = *(const LegoU32*) (playerData + 0x1df4);
	progress[1] = *(const LegoU32*) (playerData + 0x1df8);
	LegoU32 world = (LegoU32) g_gameControllerSession->m_selectedMode;
	switch (m_kind) {
	case 0:
	case 1:
	case 2:
	case 3:
		return IsFoyerTrackProgressSet(progress, NULL, world, m_kind + 1);
	case 4:
	case 5:
	case 6:
		return IsFoyerBonusProgressSet(progress, NULL, world, m_kind - 4);
	case 7:
		if (world == 4) {
			return *(const LegoU32*) (playerData + 0x1e00);
		}
		return IsFoyerModeProgressMapped((const LegoU32*) (playerData + 0x1dfc), NULL, world);
	default:
		return 0;
	}
}

// Retail table 0x00530ad0.
static const GameObjectFactoryDispatch g_awardDisplayFactoryDispatch = {
	&GetAwardDisplayFactoryClassName,
	&ConstructAwardDisplay,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct AwardDisplayFactoryRegistration : GameObjectFactoryEntry {
	AwardDisplayFactoryRegistration() : GameObjectFactoryEntry("cAwardDisplay") { m_vtable = &g_awardDisplayFactoryDispatch; }
};

// Registered by the static initializer at 0x00439100.
// GLOBAL: LEGORACERS2 0x0056c2f0
static AwardDisplayFactoryRegistration g_awardDisplayFactoryRegistration;
