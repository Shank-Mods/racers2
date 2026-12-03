#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "core/strings/charbuffer128.h"
#include "core/strings/charbuffer24.h"
#include "frontend/preview/cardisplay.h"
#include "game/controller/gamecontroller.h"
#include "game/controller/gamecontrollerconfig.h"
#include "game/objects/gameeventnames.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectgeometry.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/race/racemanager.h"
#include "game/session/gamecontrollersession.h"
#include "game/state/gamerandom.h"
#include "game/weapons/weaponsmanager.h"
#include "math/clipplanes.h"
#include "math/floatround.h"
#include "math/matrix3.h"
#include "math/quaternion.h"
#include "math/scalarutil.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisioncontacts.h"
#include "physics/collision/collisionservice.h"
#include "physics/dynamics/physicallifecycle.h"
#include "physics/timing/simulationtiming.h"
#include "render/core/colorbytes.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/draw/renderersprite.h"
#include "render/models/modelrendering.h"
#include "render/models/modelresource.h"
#include "render/models/modelresourcecache.h"
#include "render/models/modelresourceloading.h"
#include "scene/objects/foyermodelrender.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <math.h>
#include <new.h>
#include <string.h>

// The three bonus objects placed along a track:
//
// - "cBonusVortex" (type 9; PS2 BonusVortex): a spinning tornado of 80
//   textured quads in six rings plus 30 wisps around it. The story manager
//   decides whether it shows and in which colours; a racer touching it gets
//   the "HIT A BONUS VORTEX" event.
// - "cGoldenBrick" (type 9; PS2 GoldenBrick): one of the three golden bricks
//   of a track. It spins, is circled by six shards and sheds snowflake dust;
//   a racer touching it gets the "HIT A GOLDEN BRICK" event. The story
//   manager remembers the bricks that are still to be collected.
// - "cWeaponPickup" (type 9; PS2 WeaponPickup): a bobbing yellow power-up
//   brick (a separate "PowerupBrick" physical model object) with a pickup
//   sound. Touching it sends "HIT A PICKUP"; once taken it waits ten seconds,
//   then two more, and comes back.
//
// All three derive from the placed model object (0xb4 bytes) whose transform
// target sits at 0x58. Every slot of the three classes is recovered. The
// weapon pickup's draw queues the weapons manager's pickup band renderer
// (draw slot 0x00491040 in weaponsmanager.cpp).

void __fastcall SetSecondaryObjectEnabled(GameObject* p_object, void*, LegoU32 p_enabled);
void __fastcall SetSecondaryBonusObjectState(GameObject* p_object, void*, LegoU32 p_show);
 // 40b250
void __fastcall SetSecondaryBonusProgress(LegoU32*, void*, LegoU32, LegoU32);                         // 410d90
void __fastcall RestoreSecondaryBonusObject(GameObject*, void*);                                       // 43c190
void __fastcall GoToFoyerBonusGame(GameObject* p_manager, void*, LegoU32 p_bonus, LegoU32 p_vortex); // 43ab40
LegoU32 __fastcall IsFoyerBonusProgressSet(const LegoU32* p_progress, void*, LegoU32 p_world, LegoU32 p_bonus);
void __fastcall ApplyLookupResourceState(void* p_owner, void*, void* p_resource);
void __fastcall IgnoreAIObjectSleeping(void*, void*, LegoU32, LegoU32);
const Vector3* __fastcall CarDisplayLifecycleGetPosition(void*, void*);
const LegoFloat* __fastcall CarDisplayLifecycleGetAuxiliaryVector(void*, void*);
const LegoFloat* __fastcall CarDisplayLifecycleGetRotation(void*, void*);
void __fastcall CarDisplayLifecycleSetPosition(void*, void*, const Vector3*);
void __fastcall CarDisplayLifecycleSetRotation(void*, void*, const LegoFloat*);

extern LegoFloat g_spriteSineTable[256];
extern LegoU32 g_spriteSineTableInitialized;
extern ModelResourceCache g_modelResourceCache;

// The object dispatch of the three classes ends with the allocation size
// (slot +0x50), like the other placed model objects.
struct TrackPickupDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getAllocationSize)(GameObject*, void*);
};

// The transform target's dispatch at 0x58 (20 slots).
struct TrackPickupTransformDispatch {
	void(__cdecl* m_slots[20])();
};
DECOMP_SIZE_ASSERT(TrackPickupTransformDispatch, 0x50);

#define PICKUP_CALLBACK(p_function) ((void(__cdecl*)())(p_function))

static inline void SetTransformDispatch(GameObject* p_object, const TrackPickupTransformDispatch* p_dispatch)
{
	*(const TrackPickupTransformDispatch**) ((LegoU8*) p_object + 0x58) = p_dispatch;
}

// Transform slot +0x14.
static inline const Vector3* GetPickupPosition(GameObject* p_object)
{
	void* target = (LegoU8*) p_object + 0x58;
	typedef const Vector3*(__fastcall * GetPosition)(void*, void*);
	return (*(const GetPosition*) (*(const LegoU8**) target + 0x14))(target, NULL);
}

// Transform slot +0x20.
static inline void SetPickupPosition(GameObject* p_object, const Vector3* p_position)
{
	void* target = (LegoU8*) p_object + 0x58;
	typedef void(__fastcall * SetPosition)(void*, void*, const Vector3*);
	(*(const SetPosition*) (*(const LegoU8**) target + 0x20))(target, NULL, p_position);
}

// The collision proxy of a transform target or physical lifecycle (+0x08 of
// the part at 0x58).
static inline CollisionProxy* GetPickupCollisionProxy(GameObject* p_object)
{
	return *(CollisionProxy**) ((LegoU8*) p_object + 0x60);
}

// The object touched in a contact that is not this one.
static inline GameObject* GetContactOther(GameObject* p_object, const CollisionContact* p_contact)
{
	GameObject* other = p_contact->m_first->m_owner;
	if (other == p_object) {
		other = p_contact->m_second->m_owner;
	}
	return other;
}

// Queues a draw on the renderer's first sorted list (DisplayRenderer +0x7c):
// kind 3 draws a quad packet, kind 4 calls the target's slot +0x0c with the
// resource, kind 5 its slot +0x34.
static inline void QueuePickupDraw(LegoU32 p_kind, void* p_resource, void* p_target, LegoS32 p_sortKey)
{
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
	(*(const Insert*) queue->m_vtable)(queue, NULL, p_kind, (LegoU32) p_resource, (LegoU32) p_target, p_sortKey);
}

// Converts with the current FPU rounding mode, as retail does.
static inline LegoS32 RoundPickupFloat(LegoFloat p_value)
{
	LegoS32 result;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld p_value
		fistp result
	}
#else
	result = RoundToNearestEvenInt(p_value);
#endif
	return result;
}

// The event names the touched object compares by content (see
// ForwardCharacterBodyEvent).
static inline const CharBuffer24* GetGoldenBrickEventName()
{
	return &g_hitGoldenBrickEventName;
}

static inline const CharBuffer24* GetBonusVortexEventName()
{
	return &g_hitBonusVortexEventName;
}

static inline const CharBuffer24* GetPickupEventName()
{
	return &g_hitPickupEventName;
}

static GameObject* __fastcall DestroyPickupFromTransform(void* p_target, void*, LegoU32 p_flags)
{
	return CarDisplayModelDestroy((GameObject*) ((LegoU8*) p_target - 0x58), NULL, p_flags);
}

// ---------------------------------------------------------------------------
// Story manager (GameController +0x8c) helpers used by the bonus objects.

static inline LegoU8* GetStoryManager()
{
	return (LegoU8*) g_gameController.m_unk0x8c;
}

// Remembers a golden brick that is still to be collected. The brick's name
// ends in its number, 1 to 3; the track's bonus progress says whether it was
// already taken. Returns whether the brick should show.
// PS2 StoryManager::RegisterGoldenBrick (inferred).
// STUB: LEGORACERS2 0x004111b0
LegoBool32 __fastcall RegisterStoryGoldenBrick(LegoU8* p_story, void*, GameObject* p_brick)
{
	GameControllerSession* session = g_gameControllerSession;
	if (session->m_unk0x04 == 0) {
		return FALSE;
	}
	const LegoChar* end = p_brick->m_first.m_data;
	while (*end != '\0') {
		end++;
	}
	LegoChar last = end[-1];
	if (last < '1' || last >= '4') {
		return FALSE;
	}
	LegoS32 index = last - '1';
	LegoU32 collected =
		IsFoyerBonusProgressSet((const LegoU32*) (p_story + 0x1df4), NULL, session->m_selectedMode, index);
	if (collected == 0) {
		((GameObject**) (p_story + 0x3c68))[index] = p_brick;
	}
	return collected == 0;
}

// STUB: LEGORACERS2 0x00411230
void __fastcall UnregisterStoryGoldenBrick(LegoU8* p_story, void*, GameObject* p_brick)
{
	GameObject** bricks = (GameObject**) (p_story + 0x3c68);
	for (LegoS32 index = 0; index < 3; index++) {
		if (bricks[index] == p_brick) {
			bricks[index] = NULL;
			return;
		}
	}
}

// A golden brick touched by the player: when it is one of the track's three
// registered bricks, its bit in the story's bonus progress (+0x1df4) is set
// for the selected world and the brick goes (0x0043c190).
// PS2 StoryManager::GoldenBrickCollected.
// STUB: LEGORACERS2 0x00411260
void __fastcall CollectStoryGoldenBrick(LegoU8* p_story, void*, GameObject* p_brick)
{
	GameObject** bricks = (GameObject**) (p_story + 0x3c68);
	LegoS32 index;
	for (index = 0; index < 3; index++) {
		if (bricks[index] == p_brick) {
			break;
		}
	}
	if (index >= 3) {
		return;
	}
	DecompThiscallFunctionVoid(&SetSecondaryBonusProgress, (LegoU32*) (p_story + 0x1df4), g_gameControllerSession->m_selectedMode, index);
	DecompThiscallFunctionVoid(&RestoreSecondaryBonusObject, p_brick);
}

// How a bonus vortex shows: -2 not at all, -1 or 1 in the "already
// unlocked" colours, 0 in the "new" colours; in the world selection hub it
// can also return the vortex's own index. The body continues at 0x004112ca
// (a separate inventory entry). PS2 StoryManager::IsBonusVortexActive.
// STUB: LEGORACERS2 0x004112b0
LegoS32 __fastcall GetStoryBonusVortexState(LegoU8* p_story, void*, GameObject* p_vortex)
{
	GameControllerSession* session = g_gameControllerSession;
	if (session->m_unk0x04 == 0) {
		return -2;
	}
	GameControllerSelection* storySelection = (GameControllerSelection*) (p_story + 0x1e04);
	GameControllerSelection selection = *storySelection;
	LegoU32 index = *(LegoU32*) ((LegoU8*) p_vortex + 0xb4);
	LegoS32 unlockOrder = -1;
	LegoBool32 first = selection.HasReward(session->m_selectedMode, 0);
	LegoBool32 second = selection.HasReward(session->m_selectedMode, 1);
	if (first || second) {
		// 0x0040b1e0
		unlockOrder = (selection.m_values[1] >> ((session->m_selectedMode * 3 + 2) & 31)) & 1;
	}
	LegoBool32 shown = FALSE;
	LegoBool32 ownIndex = FALSE;
	if (session->m_mode == 6) {
		shown = TRUE;
	}
	else if (session->m_mode == 7) {
		if (session->m_selectedMode == 0) {
			shown = TRUE;
		}
		LegoU8* foyer = (LegoU8*) g_gameController.m_foyerManager;
		LegoU32 hubValue = *(LegoU32*) (foyer + 0x58) == 9 ? *(LegoU32*) (foyer + 0xe8) : *(LegoU32*) (foyer + 0xe4);
		if (hubValue != 0) {
			shown = TRUE;
		}
		else if (!shown && storySelection->HasReward(session->m_selectedMode, index)) {
			shown = TRUE;
			ownIndex = TRUE;
		}
	}
	if (!shown) {
		return -2;
	}
	if (unlockOrder == -1) {
		return -1;
	}
	if (ownIndex) {
		return (LegoS32) index;
	}
	return unlockOrder != (LegoS32) index;
}

// A bonus vortex touched by the player: unlocks the world's bonus game (the
// vortex's colour, +0xb8 == 1, picks which of the two) in the story's
// selection and in the saved settings, then leaves for the bonus game: from
// the world hub through the foyer manager (0x0043ab40), from a story race
// through the race manager (0x0040e970).
// PS2 StoryManager::BonusVortexActivated.
// FUNCTION: LEGORACERS2 0x004113e0
void __fastcall ActivateStoryBonusVortex(LegoU8* p_story, void*, GameObject* p_vortex)
{
	LegoU32 bonus = *(LegoU32*) ((LegoU8*) p_vortex + 0xb8) == 1;
	GameControllerSelection* storySelection = (GameControllerSelection*) (p_story + 0x1e04);
	if (!storySelection->HasReward(g_gameControllerSession->m_selectedMode, bonus)) {
		storySelection->UnlockReward(
			g_gameControllerSession->m_selectedMode,
			bonus,
			*(LegoU32*) ((LegoU8*) p_vortex + 0xb4)
		);
		GameControllerSelection* saved = (GameControllerSelection*) ((LegoU8*) g_gameControllerSettings + 0x220);
		saved->MergeSecondarySelection(storySelection);
		((GameControllerSelection*) ((LegoU8*) g_gameControllerSettings + 0x220))->UnlockDefaults(1, 0);
	}
	if (g_gameControllerSession->m_mode == 7) {
		if (*(LegoU32*) ((LegoU8*) g_gameController.m_foyerManager + 0x58) == 1) {
			DecompThiscallFunctionVoid(&GoToFoyerBonusGame, g_gameController.m_foyerManager, bonus, *(LegoU32*) ((LegoU8*) p_vortex + 0xb4));
		}
	}
	else if (g_gameControllerSession->m_mode == 6) {
		((RaceManager*) g_gameController.m_raceManager)->QuitToBonusGame(bonus);
	}
}

// ---------------------------------------------------------------------------
// cBonusVortex

struct BonusVortexVertex {
	Vector3 m_position; // 0x00
	LegoU32 m_color;    // 0x0c
	LegoFloat m_u;      // 0x10
	LegoFloat m_v;      // 0x14
};
DECOMP_SIZE_ASSERT(BonusVortexVertex, 0x18);

// A renderer quad packet (kind 2: four vertices as a strip).
struct BonusVortexQuad {
	LegoU32 m_packetKind;              // 0x00, 2
	LegoU32 m_blendMode;               // 0x04, 1 funnel, 2 wisp
	LegoU16 m_packetFlags;             // 0x08
	LegoU16 m_unk0x0a;                 // 0x0a
	LegoS32 m_texture;                 // 0x0c
	BonusVortexVertex m_vertices[4];   // 0x10
};
DECOMP_SIZE_ASSERT(BonusVortexQuad, 0x70);

struct BonusVortex : GameObject {
	undefined m_transform[0xb4 - 0x58]; // 0x058, the model object's transform target
	LegoU32 m_bonusIndex;               // 0x0b4, record +0xdc
	LegoS32 m_storyState;               // 0x0b8, GetStoryBonusVortexState
	LegoU32 m_active;                   // 0x0bc
	Vector3 m_base;                     // 0x0c0, 3.5 below the placed position
	LegoFloat m_scale;                  // 0x0cc
	LegoFloat m_frameTimer;             // 0x0d0
	LegoS32 m_frame;                    // 0x0d4, funnel texture animation, 0 to 15
	LegoFloat m_drift;                  // 0x0d8
	LegoFloat m_swirl;                  // 0x0dc
	LegoFloat m_wobble;                 // 0x0e0
	LegoFloat m_whispAngles[5];         // 0x0e4
	BonusVortexQuad m_funnel[80];       // 0x0f8, five bands of sixteen
	LegoS32 m_funnelTextures[16];       // 0x23f8
	BonusVortexQuad m_whisps[30];       // 0x2438, five rings of six
	LegoS32 m_whispTextures[6];         // 0x3158
};
DECOMP_SIZE_ASSERT(BonusVortex, 0x3170);
DECOMP_STATIC_ASSERT(offsetof(BonusVortex, m_funnel) == 0xf8);
DECOMP_STATIC_ASSERT(offsetof(BonusVortex, m_funnelTextures) == 0x23f8);
DECOMP_STATIC_ASSERT(offsetof(BonusVortex, m_whisps) == 0x2438);
DECOMP_STATIC_ASSERT(offsetof(BonusVortex, m_whispTextures) == 0x3158);

// The vortex colours by story state (0, 1, other), each built by its own
// start-up routine: a translucent funnel and a half-transparent whisp colour.
// GLOBAL: LEGORACERS2 0x0056cb70
static ColorBytes g_bonusVortexBlueFunnel(0xa0, 0xa0, 0xff, 0x46);
// GLOBAL: LEGORACERS2 0x0056c310
static ColorBytes g_bonusVortexGreenFunnel(0xa0, 0xff, 0xa0, 0x46);
// GLOBAL: LEGORACERS2 0x0056c33c
static ColorBytes g_bonusVortexRedFunnel(0xff, 0xa0, 0xa0, 0x46);
// GLOBAL: LEGORACERS2 0x0056c334
static ColorBytes g_bonusVortexYellowWhisp(0xff, 0xff, 0x00, 0x80);
// GLOBAL: LEGORACERS2 0x0056cb20
static ColorBytes g_bonusVortexMagentaWhisp(0xff, 0x00, 0xff, 0x80);
// GLOBAL: LEGORACERS2 0x0056c344
static ColorBytes g_bonusVortexCyanWhisp(0x00, 0xff, 0xff, 0x80);
// The angle between the sixteen points of a ring.
// GLOBAL: LEGORACERS2 0x0056c340
static LegoFloat g_bonusVortexPointStep = (g_pi + g_pi) * 0.0625f;

// The draw's work buffers (function statics in retail at 0x0056cb28,
// 0x0056c350 and 0x0056c7d8).
static Vector3 g_bonusVortexCentres[6];
static Vector3 g_bonusVortexRings[6][16];
static Vector3 g_bonusVortexWhisps[5][14];

GameObject* __fastcall ConstructBonusVortexObject(BonusVortex* p_object, void*, GameObjectTemplate* p_template);
void __fastcall InitializeBonusVortex(GameObject* p_object, void*);
void __fastcall RemoveBonusVortex(GameObject* p_object, void*);
static LegoU32 __fastcall UpdateBonusVortex(GameObject* p_object, void*, LegoFloat p_elapsed);
static void __fastcall DrawBonusVortex(GameObject* p_object, void*);
static LegoU32 __fastcall GetBonusVortexSize(GameObject*, void*);
static LegoU32 __fastcall TouchBonusVortex(void* p_target, void*, CollisionContact* p_contact);

// Retail table 0x00530c00.
static const TrackPickupDispatch g_bonusVortexDispatch = {
	{&CarDisplayModelDestroy,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeBonusVortex,
	 &GameObjectBaseTrue,
	 (GameObjectDispatchView::ValueArgument) &UpdateBonusVortex,
	 &RemoveBonusVortex,
	 &GameObjectBaseZero,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &DrawBonusVortex,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 &GameObjectBaseNoOpOneArgument},
	&GetBonusVortexSize
};

// Retail table 0x00530bb0.
static const TrackPickupTransformDispatch g_bonusVortexTransformDispatch = {
	{PICKUP_CALLBACK(&GameObjectBaseZeroOneArgument),
	 PICKUP_CALLBACK(&GameObjectBaseZero),
	 PICKUP_CALLBACK(&GameObjectBaseTrue),
	 PICKUP_CALLBACK(&CarDisplayLifecycleCopyTargetData),
	 PICKUP_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 PICKUP_CALLBACK(&CarDisplayLifecycleGetPosition),
	 PICKUP_CALLBACK(&CarDisplayLifecycleGetAuxiliaryVector),
	 PICKUP_CALLBACK(&CarDisplayLifecycleGetRotation),
	 PICKUP_CALLBACK(&CarDisplayLifecycleSetPosition),
	 PICKUP_CALLBACK(&CarDisplayLifecycleSetRotation),
	 PICKUP_CALLBACK(&GameObjectBaseZero),
	 PICKUP_CALLBACK(&GameObjectBaseZero),
	 PICKUP_CALLBACK(&GameObjectBaseZero),
	 PICKUP_CALLBACK(&TouchBonusVortex),
	 PICKUP_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 PICKUP_CALLBACK(&GameObjectBaseNoOpTwoArguments),
	 PICKUP_CALLBACK(&GameObjectBaseNoOp),
	 PICKUP_CALLBACK(&GameObjectBaseZeroTwoArguments),
	 PICKUP_CALLBACK(&DestroyPickupFromTransform),
	 PICKUP_CALLBACK(&GameObjectBaseNoOp)}
};

static void InitializeBonusVortexQuad(BonusVortexQuad* p_quad, LegoU32 p_blendMode, LegoS32 p_texture, LegoU32 p_color)
{
	p_quad->m_blendMode = p_blendMode;
	p_quad->m_texture = p_texture;
	for (LegoS32 vertex = 0; vertex < 4; vertex++) {
		p_quad->m_vertices[vertex].m_color = p_color;
	}
	p_quad->m_vertices[0].m_u = 0.0f;
	p_quad->m_vertices[0].m_v = 0.0f;
	p_quad->m_vertices[1].m_u = 1.0f;
	p_quad->m_vertices[1].m_v = 0.0f;
	p_quad->m_vertices[2].m_u = 0.0f;
	p_quad->m_vertices[2].m_v = 1.0f;
	p_quad->m_vertices[3].m_u = 1.0f;
	p_quad->m_vertices[3].m_v = 1.0f;
}

// STUB: LEGORACERS2 0x004395b0
GameObject* __fastcall ConstructBonusVortexObject(BonusVortex* p_object, void*, GameObjectTemplate* p_template)
{
	ConstructCarDisplayModelObject((CarDisplayModelObject*) p_object, NULL, e_gameObjectClass9, p_template);
	p_object->m_bonusIndex = *(const LegoU32*) ((const LegoU8*) p_template + 0xdc);
	p_object->m_storyState = -2;
	p_object->m_active = 0;
	LegoS32 quad;
	for (quad = 0; quad < 80; quad++) {
		p_object->m_funnel[quad].m_packetKind = 2;
		p_object->m_funnel[quad].m_packetFlags = 0;
	}
	for (quad = 0; quad < 30; quad++) {
		p_object->m_whisps[quad].m_packetKind = 2;
		p_object->m_whisps[quad].m_packetFlags = 0;
	}
	p_object->m_vtable = &g_bonusVortexDispatch.m_base;
	SetTransformDispatch(p_object, &g_bonusVortexTransformDispatch);
	return p_object;
}

// Retail 0x00439670 (slot +0x50; inside the inventory entry at 0x004395b0).
static LegoU32 __fastcall GetBonusVortexSize(GameObject*, void*)
{
	return sizeof(BonusVortex);
}

// Loads the textures, asks the story manager whether the vortex shows and
// sets the quads up in its colours. PS2 BonusVortex::InitialiseObject.
// STUB: LEGORACERS2 0x00439680
void __fastcall InitializeBonusVortex(GameObject* p_object, void*)
{
	BonusVortex* vortex = (BonusVortex*) p_object;
	if ((vortex->m_flags & 0x800000) == 0) {
		LegoChar funnelPath[] = "game data\\common\\effects\\common\\textures\\tornado\\test01.tga";
		LegoS32 number;
		for (number = 1; number <= 16; number++) {
			funnelPath[53] = (LegoChar) ('0' + number / 10);
			funnelPath[54] = (LegoChar) ('0' + number % 10);
			vortex->m_funnelTextures[number - 1] = g_displayRenderer->CreateTextureResource(funnelPath, 0, -1, 1, 1);
		}
		LegoChar whispPath[] = "game data\\common\\effects\\common\\textures\\tornado\\whisp01.tga";
		for (number = 1; number <= 6; number++) {
			whispPath[54] = (LegoChar) ('0' + number / 10);
			whispPath[55] = (LegoChar) ('0' + number % 10);
			vortex->m_whispTextures[number - 1] = g_displayRenderer->CreateTextureResource(whispPath, 0, -1, 1, 1);
		}
	}
	CarDisplayModelInitialize(vortex, NULL);

	LegoS32 state = GetStoryBonusVortexState(GetStoryManager(), NULL, vortex);
	vortex->m_storyState = state;
	LegoU32 enabled = state != -2;
	LegoU32 funnelColor;
	LegoU32 whispColor;
	switch (state) {
	case 0:
		funnelColor = *g_bonusVortexGreenFunnel.GetWord();
		whispColor = *g_bonusVortexMagentaWhisp.GetWord();
		break;
	case 1:
		funnelColor = *g_bonusVortexRedFunnel.GetWord();
		whispColor = *g_bonusVortexCyanWhisp.GetWord();
		break;
	default:
		funnelColor = *g_bonusVortexBlueFunnel.GetWord();
		whispColor = *g_bonusVortexYellowWhisp.GetWord();
		break;
	}

	LegoS32 quad;
	for (quad = 0; quad < 80; quad++) {
		InitializeBonusVortexQuad(&vortex->m_funnel[quad], 1, vortex->m_funnelTextures[0], funnelColor);
	}
	// The top band fades out.
	for (quad = 64; quad < 80; quad++) {
		vortex->m_funnel[quad].m_vertices[2].m_color = funnelColor & 0x00ffffff;
		vortex->m_funnel[quad].m_vertices[3].m_color = funnelColor & 0x00ffffff;
	}
	for (LegoS32 ring = 0; ring < 5; ring++) {
		for (LegoS32 whisp = 0; whisp < 6; whisp++) {
			BonusVortexQuad* record = &vortex->m_whisps[ring * 6 + whisp];
			InitializeBonusVortexQuad(record, 2, vortex->m_whispTextures[whisp], whispColor);
			// Both ends of a wisp fade out.
			if (whisp == 0) {
				record->m_vertices[2].m_color = 0;
				record->m_vertices[0].m_color = 0;
			}
			else if (whisp == 5) {
				record->m_vertices[3].m_color = 0;
				record->m_vertices[1].m_color = 0;
			}
		}
	}

	vortex->m_base = *GetPickupPosition(vortex);
	vortex->m_base.m_y -= 3.5f;
	vortex->m_frameTimer = 0.0f;
	vortex->m_scale = 1.0f;
	vortex->m_frame = 0;
	vortex->m_drift = 0.0f;
	vortex->m_swirl = 0.0f;
	vortex->m_wobble = 0.0f;
	for (LegoS32 angle = 4; angle >= 0; angle--) {
		GameFloatRandom* random = &GetGameRandomState()->m_floatStreams[1];
		vortex->m_whispAngles[angle] = GetFoyerSceneRandomUnit(random, NULL) * (3.1415927f + 3.1415927f);
	}
	SetSecondaryObjectEnabled(vortex, NULL, enabled);
	vortex->m_active = enabled != 0 ? 1 : 0;
}

// FUNCTION: LEGORACERS2 0x004399d0
void __fastcall RemoveBonusVortex(GameObject* p_object, void*)
{
	BonusVortex* vortex = (BonusVortex*) p_object;
	DecompThiscallFunctionVoid(&CarDisplayModelRemove, vortex);
	LegoS32 texture;
	for (texture = 5; texture >= 0; texture--) {
		g_displayRenderer->ReleaseTextureResourceReference(vortex->m_whispTextures[texture], 1);
	}
	for (texture = 15; texture >= 0; texture--) {
		g_displayRenderer->ReleaseTextureResourceReference(vortex->m_funnelTextures[texture], 1);
	}
}

// Retail 0x00439a20 (slot +0x18; inside the inventory entry at 0x004399d0):
// turns the funnel and the wisps and steps the texture animation at 60
// frames a second.
static LegoU32 __fastcall UpdateBonusVortex(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	BonusVortex* vortex = (BonusVortex*) p_object;
	if (vortex->m_active == 0) {
		return 0;
	}
	vortex->m_swirl += p_elapsed + p_elapsed;
	vortex->m_drift += p_elapsed * 0.5f;
	vortex->m_wobble += p_elapsed * 2.6f;
	LegoFloat frameTimer = p_elapsed * 60.0f + vortex->m_frameTimer;
	vortex->m_frameTimer = frameTimer;
	if (frameTimer > 1.0f) {
		vortex->m_frameTimer = frameTimer - 1.0f;
		if (++vortex->m_frame >= 16) {
			vortex->m_frame = 0;
		}
	}
	for (LegoS32 ring = 4; ring >= 0; ring--) {
		LegoFloat direction = (ring & 1) != 0 ? 1.0f : -1.0f;
		vortex->m_whispAngles[ring] += (LegoFloat) (ring + 3) * direction * p_elapsed;
	}
	return 0;
}

// Retail 0x00439b10 (transform slot +0x34): while shown, tells what touched
// it.
static LegoU32 __fastcall TouchBonusVortex(void* p_target, void*, CollisionContact* p_contact)
{
	BonusVortex* vortex = (BonusVortex*) ((LegoU8*) p_target - 0x58);
	if (vortex->m_active == 1) {
		GameObject* other = GetContactOther(vortex, p_contact);
		other->m_vtable->m_action0x3c(other, NULL, (LegoU32) GetBonusVortexEventName(), (LegoU32) vortex);
	}
	return 1;
}

// Retail 0x00439bd0 (slot +0x30): builds six rings stacked along a drifting
// centre line and the wisps around the lower five, then queues every quad.
static void __fastcall DrawBonusVortex(GameObject* p_object, void*)
{
	BonusVortex* vortex = (BonusVortex*) p_object;
	if (vortex->m_active == 0) {
		return;
	}
	if (vortex->m_unk0x48 != NULL && !vortex->IsVisible()) {
		return;
	}
	Vector3 base = vortex->m_base;
	LegoS32 ring;
	for (ring = 0; ring < 6; ring++) {
		Vector3* centre = &g_bonusVortexCentres[ring];
		LegoFloat radius = (LegoFloat) (ring + 1) * 0.2f;
		LegoFloat angle = (LegoFloat) ring * 0.6f + vortex->m_drift;
		centre->m_x = (LegoFloat) cos(angle) * radius;
		centre->m_z = (LegoFloat) sin(angle) * radius;
		centre->m_y = (LegoFloat) ring * vortex->m_scale * 0.8f;
		centre->m_x = base.m_x + centre->m_x;
		centre->m_y = base.m_y + centre->m_y;
		centre->m_z = base.m_z + centre->m_z;
	}

	LegoFloat ringRadius = vortex->m_scale;
	for (ring = 0; ring < 6; ring++) {
		const Vector3* centre = &g_bonusVortexCentres[ring];
		LegoFloat width = ringRadius * 1.5f;
		LegoFloat nextRadius = ringRadius * 1.2f;
		LegoFloat swirl = vortex->m_swirl;
		LegoFloat wobble = vortex->m_wobble;
		for (LegoS32 point = 0; point < 16; point++) {
			Vector3* vertex = &g_bonusVortexRings[ring][point];
			vertex->m_x = (LegoFloat) cos(swirl) * width + centre->m_x;
			vertex->m_y = (LegoFloat) cos(wobble) * width * 0.1f + centre->m_y;
			vertex->m_z = (LegoFloat) sin(swirl) * width + centre->m_z;
			swirl += g_bonusVortexPointStep;
			wobble += g_bonusVortexPointStep;
		}
		if (ring != 5) {
			LegoFloat whispRadius = width * 1.1f + 0.2f;
			LegoFloat around = vortex->m_whispAngles[ring];
			LegoFloat whispWobble = vortex->m_wobble;
			LegoFloat height = whispRadius * 0.2f;
			LegoFloat step = 3.1415927f * 0.0055555557f * 15.0f;
			for (LegoS32 pair = 0; pair < 7; pair++) {
				Vector3* lower = &g_bonusVortexWhisps[ring][pair * 2];
				Vector3* upper = lower + 1;
				lower->m_x = (LegoFloat) cos(around) * whispRadius * 1.1f + centre->m_x;
				lower->m_y = (LegoFloat) cos(whispWobble) * whispRadius * 0.1f + centre->m_y;
				lower->m_z = (LegoFloat) sin(around) * whispRadius * 1.1f + centre->m_z;
				*upper = *lower;
				upper->m_y = height + upper->m_y;
				around += step;
				whispWobble += step;
			}
		}
		ringRadius = nextRadius;
	}

	for (ring = 0; ring < 5; ring++) {
		for (LegoS32 point = 0; point < 16; point++) {
			LegoS32 next = point + 1 < 16 ? point + 1 : 0;
			BonusVortexQuad* record = &vortex->m_funnel[ring * 16 + point];
			record->m_vertices[0].m_position = g_bonusVortexRings[ring][point];
			record->m_vertices[2].m_position = g_bonusVortexRings[ring + 1][point];
			record->m_vertices[1].m_position = g_bonusVortexRings[ring][next];
			record->m_vertices[3].m_position = g_bonusVortexRings[ring + 1][next];
			record->m_texture = vortex->m_funnelTextures[(vortex->m_frame + ring) % 16];
			QueuePickupDraw(3, NULL, record, 100);
		}
	}
	for (ring = 0; ring < 5; ring++) {
		for (LegoS32 whisp = 0; whisp < 6; whisp++) {
			BonusVortexQuad* record = &vortex->m_whisps[ring * 6 + whisp];
			record->m_vertices[0].m_position = g_bonusVortexWhisps[ring][whisp * 2];
			record->m_vertices[1].m_position = g_bonusVortexWhisps[ring][whisp * 2 + 2];
			record->m_vertices[2].m_position = g_bonusVortexWhisps[ring][whisp * 2 + 1];
			record->m_vertices[3].m_position = g_bonusVortexWhisps[ring][whisp * 2 + 3];
			QueuePickupDraw(3, NULL, record, 100);
		}
	}
}

static const LegoChar* __fastcall GetBonusVortexFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x00439580 (inside the inventory entry at 0x00439560).
static GameObject* __fastcall ConstructBonusVortex(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	void* storage = AllocateHeapMemory(sizeof(BonusVortex));
	if (storage == NULL) {
		return NULL;
	}
	return ConstructBonusVortexObject((BonusVortex*) storage, NULL, p_template);
}

// Retail table 0x00530ba0.
// GLOBAL: LEGORACERS2 0x00530ba0
static const GameObjectFactoryDispatch g_bonusVortexFactoryDispatch = {
	&GetBonusVortexFactoryClassName,
	&ConstructBonusVortex,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct BonusVortexFactoryRegistration : GameObjectFactoryEntry {
	BonusVortexFactoryRegistration() : GameObjectFactoryEntry("cBonusVortex") { m_vtable = &g_bonusVortexFactoryDispatch; }
};

// Registered by the static initializer at 0x00439560.
// GLOBAL: LEGORACERS2 0x0056c318
static BonusVortexFactoryRegistration g_bonusVortexFactoryRegistration;

// ---------------------------------------------------------------------------
// cGoldenBrick

// A snowflake from the shared particle pool: a sprite record with a life
// counter (16.16 fixed point; its high byte picks the fade from the sine
// table) and the amount taken off it each frame.
struct GoldenBrickDust {
	RendererSpriteRecord m_sprite; // 0x00, +0x0c holds the undimmed colour
	LegoS32 m_life;                // 0x4c
	LegoS32 m_decay;               // 0x50
};
DECOMP_STATIC_ASSERT(offsetof(GoldenBrickDust, m_life) == 0x4c);

static inline LegoU32* GetDustBaseColor(GoldenBrickDust* p_dust)
{
	return (LegoU32*) ((LegoU8*) p_dust + 0x0c);
}

struct GoldenBrick : GameObject {
	undefined m_transform[0xb4 - 0x58];   // 0x058, the model object's transform target
	LegoU32 m_state;                      // 0x0b4, 0 hidden, 1 shown, 2 fading in, 3 fading out
	LegoFloat m_fade;                     // 0x0b8, 1 invisible
	ModelResource* m_shardModels[2];      // 0x0bc
	GameObjectModelBinding* m_shardBinding; // 0x0c4
	Quaternion m_spin;                    // 0x0c8
	Quaternion m_shardStep;               // 0x0d8, a sixth of a turn about Y
	Quaternion m_spinStep;                // 0x0e8, 40 turns a minute about -Y
	Quaternion m_shardTilt;               // 0x0f8, 30 degrees about X
	LegoFloat m_bobPhase;                 // 0x108
	LegoFloat m_dustTimer;                // 0x10c, milliseconds
	LegoFloat m_dustInterval;             // 0x110
	LegoS32 m_nextDust;                   // 0x114
	LegoS32 m_dustCount;                  // 0x118
	GoldenBrickDust** m_dust;             // 0x11c
	LegoS32 m_dustTexture;                // 0x120
	LegoS32 m_spinSteps;                  // 0x124
};
DECOMP_SIZE_ASSERT(GoldenBrick, 0x128);
DECOMP_STATIC_ASSERT(offsetof(GoldenBrick, m_state) == 0xb4);
DECOMP_STATIC_ASSERT(offsetof(GoldenBrick, m_shardBinding) == 0xc4);
DECOMP_STATIC_ASSERT(offsetof(GoldenBrick, m_bobPhase) == 0x108);

// The golden brick fades in and out over 0.2 s; its shards tilt by a twelfth
// of a turn. Defined at the end of the file, read from memory.
extern const LegoFloat g_goldenBrickFadeTime;
extern const LegoFloat g_goldenBrickShardTiltTurns;

// Start-up values (markers in core/runtime/staticinitializers.h). Retail's
// golden brick unit has its own pi copy; ours shares this file's.
// GLOBAL: LEGORACERS2 0x0056cbf8
static LegoFloat g_goldenBrickFadeRate = 1.0f / g_goldenBrickFadeTime;
// GLOBAL: LEGORACERS2 0x0056cc00
static LegoFloat g_goldenBrickShardTilt = (g_pi + g_pi) * g_goldenBrickShardTiltTurns;
// GLOBAL: LEGORACERS2 0x0056cbf0
static LegoFloat g_goldenBrickBobRate = (g_pi + g_pi) + (g_pi + g_pi);

GameObject* __fastcall ConstructGoldenBrickObject(GoldenBrick* p_object, void*, GameObjectTemplate* p_template);
static void __fastcall InitializeGoldenBrick(GameObject* p_object, void*);
void __fastcall RemoveGoldenBrick(GameObject* p_object, void*);
LegoU32 __fastcall UpdateGoldenBrick(GameObject* p_object, void*, LegoFloat p_elapsed);
static void __fastcall DrawGoldenBrick(GameObject* p_object, void*);
void __fastcall RenderGoldenBrickDust(GameObject* p_object, void*, LegoU32);
void __fastcall DrawGoldenBrickShard(
	GoldenBrick* p_brick,
	void*,
	const Vector3* p_position,
	const Quaternion* p_orientation,
	ModelResource* p_model
);
static LegoU32 __fastcall TouchGoldenBrick(void* p_target, void*, CollisionContact* p_contact);
Quaternion* __fastcall MakeGoldenBrickRotation(
	GoldenBrick*,
	void*,
	Quaternion* p_output,
	const Vector3* p_axis,
	LegoFloat p_angle
);
static LegoU32 __fastcall GetGoldenBrickSize(GameObject*, void*);

// GLOBAL: LEGORACERS2 0x00530f3c
static const TrackPickupDispatch g_goldenBrickDispatch = {
	{&CarDisplayModelDestroy,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeGoldenBrick,
	 &GameObjectBaseTrue,
	 (GameObjectDispatchView::ValueArgument) &UpdateGoldenBrick,
	 &RemoveGoldenBrick,
	 &GameObjectBaseZero,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &DrawGoldenBrick,
	 &RenderGoldenBrickDust,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 &GameObjectBaseNoOpOneArgument},
	&GetGoldenBrickSize
};

// GLOBAL: LEGORACERS2 0x00530eec
static const TrackPickupTransformDispatch g_goldenBrickTransformDispatch = {
	{PICKUP_CALLBACK(&GameObjectBaseZeroOneArgument),
	 PICKUP_CALLBACK(&GameObjectBaseZero),
	 PICKUP_CALLBACK(&GameObjectBaseTrue),
	 PICKUP_CALLBACK(&CarDisplayLifecycleCopyTargetData),
	 PICKUP_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 PICKUP_CALLBACK(&CarDisplayLifecycleGetPosition),
	 PICKUP_CALLBACK(&CarDisplayLifecycleGetAuxiliaryVector),
	 PICKUP_CALLBACK(&CarDisplayLifecycleGetRotation),
	 PICKUP_CALLBACK(&CarDisplayLifecycleSetPosition),
	 PICKUP_CALLBACK(&CarDisplayLifecycleSetRotation),
	 PICKUP_CALLBACK(&GameObjectBaseZero),
	 PICKUP_CALLBACK(&GameObjectBaseZero),
	 PICKUP_CALLBACK(&GameObjectBaseZero),
	 PICKUP_CALLBACK(&TouchGoldenBrick),
	 PICKUP_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 PICKUP_CALLBACK(&GameObjectBaseNoOpTwoArguments),
	 PICKUP_CALLBACK(&GameObjectBaseNoOp),
	 PICKUP_CALLBACK(&GameObjectBaseZeroTwoArguments),
	 PICKUP_CALLBACK(&DestroyPickupFromTransform),
	 PICKUP_CALLBACK(&GameObjectBaseNoOp)}
};

// PS2 GoldenBrick::GoldenBrick.
// STUB: LEGORACERS2 0x0043b4e0
GameObject* __fastcall ConstructGoldenBrickObject(GoldenBrick* p_object, void*, GameObjectTemplate* p_template)
{
	ConstructCarDisplayModelObject((CarDisplayModelObject*) p_object, NULL, e_gameObjectClass9, p_template);
	p_object->m_state = 0;
	p_object->m_fade = 0.0f;
	p_object->m_shardBinding = NULL;
	p_object->m_bobPhase = 0.0f;
	p_object->m_spinSteps = 0;
	p_object->m_vtable = &g_goldenBrickDispatch.m_base;
	SetTransformDispatch(p_object, &g_goldenBrickTransformDispatch);
	p_object->m_shardModels[0] = NULL;
	p_object->m_shardModels[1] = NULL;
	return p_object;
}

// Retail 0x0043b540 (slot +0x50; inside the inventory entry at 0x0043b4e0).
static LegoU32 __fastcall GetGoldenBrickSize(GameObject*, void*)
{
	return sizeof(GoldenBrick);
}

// An empty model binding owned by the brick; the shards borrow it to draw.
static GameObjectModelBinding* CreateGoldenBrickShardBinding(GoldenBrick* p_brick)
{
	GameObjectModelBinding* binding = (GameObjectModelBinding*) AllocateHeapMemory(sizeof(GameObjectModelBinding));
	if (binding == NULL) {
		return NULL;
	}
	binding->m_owner = p_brick;
	binding->m_model = NULL;
	memset(binding->m_path, 0, sizeof(binding->m_path));
	binding->m_rotation[0] = 0.0f;
	binding->m_rotation[1] = 0.0f;
	binding->m_rotation[2] = 0.0f;
	binding->m_rotation[3] = 1.0f;
	binding->m_position[0] = 0.0f;
	binding->m_position[1] = 0.0f;
	binding->m_position[2] = 0.0f;
	binding->m_boundMinimumX = -1;
	binding->m_boundMinimumY = -1; // 0x0043b860
	binding->m_boundMinimumZ = 0xffff;
	binding->m_layer = 0x0f;
	binding->m_alpha = 3;
	binding->m_unk0xC0 = 0;
	binding->m_flags = (binding->m_flags & 0xffffffc8) | 8;
	binding->m_clipScale = 1.0f / (g_modelClipFar - g_modelClipNear);
	binding->m_clipNear = g_modelClipNear;
	binding->m_clipFar = g_modelClipFar;
	binding->m_bounds = NULL;
	binding->m_unk0xD4 = 0xffffffff; // 0x0043b880
	binding->m_unk0xD8 = 0;
	binding->m_unk0xDC = 0;
	binding->m_unk0xE0 = 0;
	binding->m_vtable = &g_gameObjectModelBindingDispatch;
	return binding;
}

// Retail 0x0043b550 (slot +0x10; inside the inventory entry at 0x0043b4e0).
// A brick the story manager still wants collected fades in with its two
// shard models and spin; any other brick is switched off. The dust and its
// texture are set up either way. PS2 GoldenBrick::InitialiseObject.
static void __fastcall InitializeGoldenBrick(GameObject* p_object, void*)
{
	GoldenBrick* brick = (GoldenBrick*) p_object;
	if ((brick->m_flags & 0x800000) == 0) {
		if (RegisterStoryGoldenBrick(GetStoryManager(), NULL, brick)) {
			SetSecondaryBonusObjectState(brick, NULL, 1);
			brick->m_shardBinding = CreateGoldenBrickShardBinding(brick);
			LegoChar shardPath[] = "game data\\common\\models\\Pickups\\gbshard_01.MD2";
			for (LegoS32 number = 1; number <= 2; number++) {
				shardPath[40] = (LegoChar) ('0' + number / 10);
				shardPath[41] = (LegoChar) ('0' + number % 10);
				brick->m_shardModels[number - 1] = LoadModelResource(shardPath, 0, 0, 0);
			}
			brick->m_spin.m_x = 0.0f;
			brick->m_spin.m_y = 0.0f;
			brick->m_spin.m_z = 0.0f;
			brick->m_spin.m_w = 1.0f;
			brick->m_spinSteps = 0;
			Vector3 axis;
			axis.m_x = 0.0f;
			axis.m_y = 1.0f;
			axis.m_z = 0.0f;
			MakeGoldenBrickRotation(
				brick,
				NULL,
				&brick->m_shardStep,
				&axis,
				(3.1415927f + 3.1415927f) * 0.16666667f
			);
			axis.m_x = 0.0f;
			axis.m_y = -1.0f;
			axis.m_z = 0.0f;
			MakeGoldenBrickRotation(
				brick,
				NULL,
				&brick->m_spinStep,
				&axis,
				40.0f * 3.1415927f * 2.0f * 0.016666668f * g_simulationStepSeconds
			);
			axis.m_x = 1.0f;
			axis.m_y = 0.0f;
			axis.m_z = 0.0f;
			MakeGoldenBrickRotation(brick, NULL, &brick->m_shardTilt, &axis, g_goldenBrickShardTilt);
		}
		else {
			SetSecondaryObjectEnabled(brick, NULL, 0);
		}
		brick->m_dustTimer = 0.0f;
		brick->m_dustInterval = 20.0f;
		brick->m_nextDust = 0;
		brick->m_dustCount = 0x55;
		brick->m_dust = (GoldenBrickDust**) GetMemoryHeap()->Allocate(
			brick->m_dustCount * sizeof(GoldenBrickDust*),
			"Golden brick dust particles"
		);
		for (LegoS32 dust = 0; dust < brick->m_dustCount; dust++) {
			brick->m_dust[dust] = NULL;
		}
		brick->m_dustTexture = g_displayRenderer->CreateTextureResource(
			"game data\\arctic\\textures\\snowflakes\\snowflake2.tga",
			0,
			-1,
			1,
			1
		);
	}
	CarDisplayModelInitialize(brick, NULL);
}

// PS2 GoldenBrick::Shutdown (inferred).
// STUB: LEGORACERS2 0x0043b8c0
void __fastcall RemoveGoldenBrick(GameObject* p_object, void*)
{
	GoldenBrick* brick = (GoldenBrick*) p_object;
	DecompThiscallFunctionVoid(&CarDisplayModelRemove, brick);
	g_displayRenderer->ReleaseTextureResourceReference(brick->m_dustTexture, 1);
	for (LegoS32 dust = 0; dust < brick->m_dustCount; dust++) {
		g_foyerSceneCirclePool.FreeRecord(brick->m_dust[dust]);
		brick->m_dust[dust] = NULL;
	}
	GetMemoryHeap()->Free(brick->m_dust);
	for (LegoS32 shard = 1; shard >= 0; shard--) {
		if (brick->m_shardModels[shard] != NULL) {
			g_modelResourceCache.Release(brick->m_shardModels[shard]);
			brick->m_shardModels[shard] = NULL;
		}
	}
	if (brick->m_shardBinding != NULL) {
		DecompThiscall(&brick->m_shardBinding->m_vtable->m_destroy, brick->m_shardBinding, 1);
		brick->m_shardBinding = NULL;
	}
	if (GetStoryManager() != NULL) {
		DecompThiscallFunctionVoid(&UnregisterStoryGoldenBrick, GetStoryManager(), brick);
	}
}

// Spins the brick, sheds a snowflake every 20 ms on a sphere around it, ages
// the snowflakes and runs the fades. PS2 GoldenBrick::Update.
// STUB: LEGORACERS2 0x0043b980
LegoU32 __fastcall UpdateGoldenBrick(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	GoldenBrick* brick = (GoldenBrick*) p_object;
	if (brick->m_state == 0) {
		return 0;
	}
	brick->m_spin.MultiplyRight(&brick->m_spinStep);
	if (++brick->m_spinSteps >= 0x2000) {
		brick->m_spin.Normalize();
		brick->m_spinSteps = 0;
	}
	LegoFloat bobPhase = g_goldenBrickBobRate * p_elapsed + brick->m_bobPhase;
	brick->m_bobPhase = bobPhase;
	LegoFloat fullTurn = 3.1415927f + 3.1415927f;
	if (bobPhase > fullTurn) {
		brick->m_bobPhase = bobPhase - fullTurn;
	}

	brick->m_dustTimer += g_simulationStepMilliseconds;
	while (brick->m_dustTimer > brick->m_dustInterval) {
		brick->m_dustTimer -= brick->m_dustInterval;
		GoldenBrickDust** slot = &brick->m_dust[brick->m_nextDust];
		if (++brick->m_nextDust == brick->m_dustCount) {
			brick->m_nextDust = 0;
		}
		if (*slot == NULL) {
			*slot = (GoldenBrickDust*) g_foyerSceneCirclePool.AllocateRecord();
		}
		GoldenBrickDust* dust = *slot;
		if (dust == NULL) {
			continue;
		}
		LegoFloat around = DecompThiscallFunction(&GetFoyerSceneRandomUnit, &GetGameRandomState()->m_floatStreams[1]) * fullTurn;
		LegoFloat tilt = DecompThiscallFunction(&GetFoyerSceneRandomUnit, &GetGameRandomState()->m_floatStreams[1]) * fullTurn;
		LegoFloat sinTilt = (LegoFloat) sin(tilt);
		Vector3 offset;
		offset.m_x = (LegoFloat) sin(around) * sinTilt * 1.5f;
		offset.m_y = (LegoFloat) cos(tilt) * -1.5f;
		offset.m_z = (LegoFloat) cos(around) * sinTilt * 1.5f;
		const Vector3* position = GetPickupPosition(brick);
		dust->m_sprite.m_position.m_x = offset.m_x + position->m_x;
		dust->m_sprite.m_position.m_y = offset.m_y + position->m_y;
		dust->m_sprite.m_position.m_z = offset.m_z + position->m_z;
		dust->m_sprite.m_halfWidth = 0.25f;
		dust->m_sprite.m_halfHeight = 0.25f;
		dust->m_sprite.m_maximumWidthFraction = 0.5f;
		*GetDustBaseColor(dust) = 0xffffff00;
		dust->m_sprite.m_blendMode = 4;
		dust->m_sprite.m_textureId = brick->m_dustTexture;
		dust->m_sprite.m_u0 = 0.0f;
		dust->m_sprite.m_v0 = 1.0f;
		dust->m_sprite.m_u1 = 1.0f;
		dust->m_sprite.m_v1 = 0.0f;
		dust->m_life = 0x800000;
		LegoFloat frames = g_simulationFrameRateScale * 50.0f;
		dust->m_decay = dust->m_life / RoundPickupFloat(frames);
	}
	GoldenBrickDust** dust = brick->m_dust;
	for (LegoS32 index = 0; index < brick->m_dustCount; index++, dust++) {
		if (*dust != NULL) {
			(*dust)->m_life -= (*dust)->m_decay;
		}
	}

	if (brick->m_state == 2) {
		brick->m_fade = brick->m_fade - g_goldenBrickFadeRate * p_elapsed;
		if (brick->m_fade < 0.0f) {
			brick->m_state = 1;
			brick->m_fade = 0.0f;
		}
	}
	else if (brick->m_state == 3) {
		brick->m_fade = g_goldenBrickFadeRate * p_elapsed + brick->m_fade;
		if (brick->m_fade > 1.0f) {
			brick->m_state = 0;
			brick->m_fade = 1.0f;
			DecompThiscallFunctionVoid(&SetSecondaryObjectEnabled, brick, 0);
		}
	}
	return 0;
}

// Retail 0x0043bce0 (slot +0x30): draws the brick, then the six shards
// circling 1.5 above it, and queues the snowflakes (slot +0x34) by depth.
static void __fastcall DrawGoldenBrick(GameObject* p_object, void*)
{
	GoldenBrick* brick = (GoldenBrick*) p_object;
	if (brick->m_state == 0 || brick->m_unk0x48 == NULL || !brick->IsVisible()) {
		return;
	}
	GameObjectModelBinding* binding = (GameObjectModelBinding*) brick->m_unk0x48;
	if (brick->m_fade > 0.0f) {
		binding->m_unk0xC0 = *(const LegoU32*) &brick->m_fade;
	}
	binding = (GameObjectModelBinding*) brick->m_unk0x48;
	binding->m_vtable->m_update(binding, NULL);

	const Vector3* position = GetPickupPosition(brick);
	Vector3 centre;
	centre.m_x = position->m_x;
	centre.m_y = position->m_y + 1.5f;
	centre.m_z = position->m_z;
	Vector3 offset;
	offset.m_x = 0.0f;
	offset.m_y = 0.0f;
	offset.m_z = 1.3f;
	Matrix3 matrix;
	matrix.FUN_004a4d30(&brick->m_spin.m_x);
	offset.FUN_004a4e00(&matrix);
	Quaternion orientation = brick->m_spin;
	LegoFloat phase = brick->m_bobPhase;
	for (LegoS32 shard = 0;; shard++) {
		Vector3 shardPosition;
		shardPosition.m_x = centre.m_x + offset.m_x;
		shardPosition.m_y = (LegoFloat) sin(phase) * 0.2f + (offset.m_y + centre.m_y);
		shardPosition.m_z = centre.m_z + offset.m_z;
		Quaternion shardOrientation = orientation;
		shardOrientation.MultiplyRight(&brick->m_shardTilt);
		DrawGoldenBrickShard(brick, NULL, &shardPosition, &shardOrientation, brick->m_shardModels[shard & 1]);
		if (shard == 5) {
			break;
		}
		matrix.FUN_004a4d30(&brick->m_shardStep.m_x);
		offset.FUN_004a4e00(&matrix);
		orientation.MultiplyRight(&brick->m_shardStep);
		phase += 4.0f;
	}

	LegoS32 sortKey = GetModelPointSortKey(g_displayRenderer, NULL, GetPickupPosition(brick));
	QueuePickupDraw(5, NULL, brick, sortKey);
}

// Slot +0x34, called back by the sorted draw list: draws the live
// snowflakes as one sprite batch, dimmed along their life.
// STUB: LEGORACERS2 0x0043bee0
void __fastcall RenderGoldenBrickDust(GameObject* p_object, void*, LegoU32)
{
	GoldenBrick* brick = (GoldenBrick*) p_object;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	renderer->m_applyTextureOperation(g_displayRenderer, NULL, 5);
	GoldenBrickDust** dust = brick->m_dust;
	LegoS32 index = 0;
	for (; index < brick->m_dustCount; index++, dust++) {
		if (*dust != NULL) {
			GoldenBrickDust* first = *dust;
			renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
			renderer->m_beginSpriteBatch(
				g_displayRenderer,
				NULL,
				first->m_sprite.m_textureId,
				first->m_sprite.m_blendMode,
				first->m_sprite.m_halfWidth,
				first->m_sprite.m_maximumWidthFraction
			);
			break;
		}
	}
	for (; index < brick->m_dustCount; index++, dust++) {
		GoldenBrickDust* particle = *dust;
		if (particle == NULL || particle->m_life <= 0) {
			continue;
		}
		LegoU32 color = *GetDustBaseColor(particle);
		LegoU32 phase = ((LegoU32) particle->m_life >> 16) & 0xff;
		if (g_spriteSineTableInitialized == 0) {
			BuildSineTable(g_spriteSineTable, 0x100);
			g_spriteSineTableInitialized = 1;
		}
		LegoS32 level = RoundPickupFloat(g_spriteSineTable[phase] * 255.0f);
		if ((level & 0x80000000) != 0) {
			level = 0;
		}
		else if ((LegoU32) level > 0xff) {
			level = 0xff;
		}
		LegoU32 dimmed = 0;
		for (LegoS32 channel = 0; channel < 32; channel += 8) {
			LegoU32 value = (((color >> channel) & 0xff) * (LegoU32) level) >> 8;
			dimmed |= (value & 0xff) << channel;
		}
		particle->m_sprite.m_color = dimmed;
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		renderer->m_drawSpriteGeometry(g_displayRenderer, NULL, &particle->m_sprite);
	}
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	renderer->m_applyTextureOperation(g_displayRenderer, NULL, 6);
}

// Draws one shard model through the brick's spare binding, which stands in
// for the brick's own while it does.
// STUB: LEGORACERS2 0x0043c060
void __fastcall DrawGoldenBrickShard(
	GoldenBrick* p_brick,
	void*,
	const Vector3* p_position,
	const Quaternion* p_orientation,
	ModelResource* p_model
)
{
	void* saved = p_brick->m_unk0x48;
	p_brick->m_unk0x48 = p_brick->m_shardBinding;
	((GameObjectChildGeometry*) p_brick->m_unk0x48)->SetPosition(&p_position->m_x);
	((GameObjectChildGeometry*) p_brick->m_unk0x48)->SetRotation(&p_orientation->m_x);
	((GameObjectModelBinding*) p_brick->m_unk0x48)->m_model = p_model;
	if (p_brick->IsVisible() == 1) {
		GameObjectModelBinding* binding = (GameObjectModelBinding*) p_brick->m_unk0x48;
		const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		binding->m_unk0xBC = renderer->m_scaleProjectionCoordinate(
			g_displayRenderer,
			NULL,
			*(const LegoFloat*) &p_model->m_unk0x08,
			binding->m_unk0xB8
		);
		((GameObjectModelBinding*) p_brick->m_unk0x48)->m_unk0xD4 = 0xffffffff;
		DecompThiscallFunctionVoid(&ApplyLookupResourceState, p_model, p_brick->m_unk0x48);
	}
	((GameObjectModelBinding*) p_brick->m_unk0x48)->m_model = NULL;
	p_brick->m_unk0x48 = saved;
}

// Retail 0x0043c100 (transform slot +0x34): while shown, tells what touched
// it.
static LegoU32 __fastcall TouchGoldenBrick(void* p_target, void*, CollisionContact* p_contact)
{
	GoldenBrick* brick = (GoldenBrick*) ((LegoU8*) p_target - 0x58);
	if (brick->m_state == 1) {
		GameObject* other = GetContactOther(brick, p_contact);
		DecompThiscallVoid(&other->m_vtable->m_action0x3c, other, (LegoU32) GetGoldenBrickEventName(), (LegoU32) brick);
	}
	return 1;
}

// A rotation of p_angle about p_axis.
// STUB: LEGORACERS2 0x0043c1a0
Quaternion* __fastcall MakeGoldenBrickRotation(
	GoldenBrick*,
	void*,
	Quaternion* p_output,
	const Vector3* p_axis,
	LegoFloat p_angle
)
{
	LegoFloat half = p_angle * 0.5f;
	Vector3 axis = *p_axis;
	axis.Normalize();
	LegoFloat sine = (LegoFloat) sin(half);
	p_output->m_x = axis.m_x * sine;
	p_output->m_y = axis.m_y * sine;
	p_output->m_z = axis.m_z * sine;
	p_output->m_w = (LegoFloat) cos(half);
	return p_output;
}

static const LegoChar* __fastcall GetGoldenBrickFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x0043b4b0 (inside the inventory entry at 0x0043b490).
static GameObject* __fastcall ConstructGoldenBrick(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	void* storage = AllocateHeapMemory(sizeof(GoldenBrick));
	if (storage == NULL) {
		return NULL;
	}
	return ConstructGoldenBrickObject((GoldenBrick*) storage, NULL, p_template);
}

// Retail table 0x00530edc.
// GLOBAL: LEGORACERS2 0x00530edc
static const GameObjectFactoryDispatch g_goldenBrickFactoryDispatch = {
	&GetGoldenBrickFactoryClassName,
	&ConstructGoldenBrick,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct GoldenBrickFactoryRegistration : GameObjectFactoryEntry {
	GoldenBrickFactoryRegistration() : GameObjectFactoryEntry("cGoldenBrick") { m_vtable = &g_goldenBrickFactoryDispatch; }
};

// Registered by the static initializer at 0x0043b490.
// GLOBAL: LEGORACERS2 0x0056cbd0
static GoldenBrickFactoryRegistration g_goldenBrickFactoryRegistration;

// ---------------------------------------------------------------------------
// cWeaponPickup

struct WeaponPickup : GameObject {
	void MoveWeaponPickupBrick(LegoFloat p_elapsed);
	undefined m_transform[0xb4 - 0x58]; // 0x58, the model object's transform target
	LegoU32 m_state;                    // 0xb4, 0 off, 1 about to return, 2 shown, 3 taken
	LegoFloat m_timer;                  // 0xb8
	LegoU32 m_unk0xbc;                  // 0xbc
	GameObject* m_brick;                // 0xc0, the "PowerupBrick" physical model object
	LegoFloat m_spinPhase;              // 0xc4
	LegoFloat m_bobPhase;               // 0xc8
	AudioSourceRecord* m_sound;         // 0xcc
};
DECOMP_SIZE_ASSERT(WeaponPickup, 0xd0);
DECOMP_STATIC_ASSERT(offsetof(WeaponPickup, m_brick) == 0xc0);

// The floating brick's record, built at start-up by 0x00489090.
// GLOBAL: LEGORACERS2 0x00575920
static FoyerModelRenderTemplate g_powerupBrickTemplate;

GameObject* __fastcall ConstructWeaponPickupObject(WeaponPickup* p_object, void*, GameObjectTemplate* p_template);
GameObject* __fastcall DestroyWeaponPickup(GameObject* p_object, void*, LegoU32 p_flags);
void __fastcall DestructWeaponPickup(GameObject* p_object, void*);
static void __fastcall InitializeWeaponPickup(GameObject* p_object, void*);
void __fastcall RemoveWeaponPickup(GameObject* p_object, void*);
LegoU32 __fastcall UpdateWeaponPickup(GameObject* p_object, void*, LegoFloat p_elapsed);
void __fastcall SetWeaponPickupState(WeaponPickup* p_pickup, void*, LegoU32 p_state);
static LegoU32 __fastcall TouchWeaponPickup(void* p_target, void*, CollisionContact* p_contact);
void __fastcall DrawWeaponPickup(GameObject* p_object, void*);
static LegoU32 __fastcall GetWeaponPickupSize(GameObject*, void*);
static GameObject* __fastcall DestroyWeaponPickupFromTransform(void* p_target, void*, LegoU32 p_flags);
void __fastcall RegisterWeaponPickup(WeaponsManager* p_manager, void*, GameObject* p_pickup);

// GLOBAL: LEGORACERS2 0x00533a38
static const TrackPickupDispatch g_weaponPickupDispatch = {
	{&DestroyWeaponPickup,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeWeaponPickup,
	 &GameObjectBaseTrue,
	 (GameObjectDispatchView::ValueArgument) &UpdateWeaponPickup,
	 &RemoveWeaponPickup,
	 &GameObjectBaseZero,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &DrawWeaponPickup,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 (GameObjectDispatchView::TwoArguments) &IgnoreAIObjectSleeping,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 &GameObjectBaseNoOpOneArgument},
	&GetWeaponPickupSize
};

// GLOBAL: LEGORACERS2 0x005339e8
static const TrackPickupTransformDispatch g_weaponPickupTransformDispatch = {
	{PICKUP_CALLBACK(&GameObjectBaseZeroOneArgument),
	 PICKUP_CALLBACK(&GameObjectBaseZero),
	 PICKUP_CALLBACK(&GameObjectBaseTrue),
	 PICKUP_CALLBACK(&CarDisplayLifecycleCopyTargetData),
	 PICKUP_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 PICKUP_CALLBACK(&CarDisplayLifecycleGetPosition),
	 PICKUP_CALLBACK(&CarDisplayLifecycleGetAuxiliaryVector),
	 PICKUP_CALLBACK(&CarDisplayLifecycleGetRotation),
	 PICKUP_CALLBACK(&CarDisplayLifecycleSetPosition),
	 PICKUP_CALLBACK(&CarDisplayLifecycleSetRotation),
	 PICKUP_CALLBACK(&GameObjectBaseZero),
	 PICKUP_CALLBACK(&GameObjectBaseZero),
	 PICKUP_CALLBACK(&GameObjectBaseZero),
	 PICKUP_CALLBACK(&TouchWeaponPickup),
	 PICKUP_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 PICKUP_CALLBACK(&GameObjectBaseNoOpTwoArguments),
	 PICKUP_CALLBACK(&GameObjectBaseNoOp),
	 PICKUP_CALLBACK(&GameObjectBaseZeroTwoArguments),
	 PICKUP_CALLBACK(&DestroyWeaponPickupFromTransform),
	 PICKUP_CALLBACK(&GameObjectBaseNoOp)}
};

#undef PICKUP_CALLBACK

// A "PowerupBrick" without a parent, at the origin, mass 1, unit inertia.
// STUB: LEGORACERS2 0x00489090
void InitializePowerupBrickTemplate()
{
	FoyerModelRenderTemplate* brick = &g_powerupBrickTemplate;
	brick->m_base.m_flags = 2;
	brick->m_base.m_first = CharBuffer24("PowerupBrick");
	brick->m_base.m_second = CharBuffer24("");
	brick->m_physical.m_position.m_x = 0.0f;
	brick->m_physical.m_position.m_y = 0.0f;
	brick->m_physical.m_position.m_z = 0.0f;
	brick->m_physical.m_orientation.m_x = 0.0f;
	brick->m_physical.m_orientation.m_y = 0.0f;
	brick->m_physical.m_orientation.m_z = 0.0f;
	brick->m_physical.m_orientation.m_w = 1.0f;
	brick->m_physical.m_contactFriction = 0.5f;
	brick->m_physical.m_contactResponse = 0.5f;
	brick->m_physical.m_propertyIndex = 0;
	brick->m_physical.m_mass = 1.0f;
	brick->m_physical.m_inertia.m_x = 1.0f;
	brick->m_physical.m_inertia.m_y = 1.0f;
	brick->m_physical.m_inertia.m_z = 1.0f;
	CharBuffer128 path("game data\\common\\models\\pickups\\yellow_brick.md2");
	memcpy(brick->m_path, path.m_data, sizeof(brick->m_path));
	brick->m_childFlags &= ~3u;
}

struct PowerupBrickTemplateStartup {
	PowerupBrickTemplateStartup() { InitializePowerupBrickTemplate(); }
};
static PowerupBrickTemplateStartup g_powerupBrickTemplateStartup;

// STUB: LEGORACERS2 0x00489220
GameObject* __fastcall ConstructWeaponPickupObject(WeaponPickup* p_object, void*, GameObjectTemplate* p_template)
{
	ConstructCarDisplayModelObject((CarDisplayModelObject*) p_object, NULL, e_gameObjectClass9, p_template);
	p_object->m_vtable = &g_weaponPickupDispatch.m_base;
	SetTransformDispatch(p_object, &g_weaponPickupTransformDispatch);
	return p_object;
}

// Retail 0x00489250 (slot +0x50; inside the inventory entry at 0x00489220).
static LegoU32 __fastcall GetWeaponPickupSize(GameObject*, void*)
{
	return sizeof(WeaponPickup);
}

// FUNCTION: LEGORACERS2 0x00489260
GameObject* __fastcall DestroyWeaponPickup(GameObject* p_object, void*, LegoU32 p_flags)
{
	DecompThiscallFunctionVoid(&DestructWeaponPickup, p_object);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// FUNCTION: LEGORACERS2 0x00489280
void __fastcall DestructWeaponPickup(GameObject* p_object, void*)
{
	p_object->m_vtable = &g_weaponPickupDispatch.m_base;
	SetTransformDispatch(p_object, &g_weaponPickupTransformDispatch);
	DecompThiscallFunctionVoid(&DestructCarDisplayModelObject, p_object);
}

// Retail 0x004892a0 (slot +0x10; inside the inventory entry at 0x00489280):
// creates the floating brick and the pickup sound, lifts the pickup half a
// unit, registers it with the weapons manager and shows it, except in mode 5
// where pickups stay off. PS2 WeaponPickup::InitialiseObject.
static void __fastcall InitializeWeaponPickup(GameObject* p_object, void*)
{
	WeaponPickup* pickup = (WeaponPickup*) p_object;
	if ((pickup->m_flags & 0x800000) == 0) {
		void* storage = AllocateHeapMemory(0x180);
		pickup->m_brick = storage != NULL ? ConstructFoyerModelRenderObject(
												(GameObject*) storage,
												NULL,
												e_gameObjectClass8,
												&g_powerupBrickTemplate.m_base
											)
										  : NULL;
		pickup->m_brick->m_flags |= 0x400000;

		AudioService* audio = GetAudioService(1);
		// Retail function statics at 0x00575a18 and 0x00575a30.
		static CharBuffer24 soundName("Rev");
		static CharBuffer128 soundPath("Game Data\\sounds\\common\\weppick.vag");
		AudioSourceTemplate source = MakeAudioSourceTemplate(pickup->m_first, soundName, soundPath);
		audio->m_vtable->m_addSource(audio, NULL, (const LegoU32*) &source, (LegoU32) pickup, 0);
		AudioSourceRecord* sound = audio->m_vtable->m_findSource(audio, NULL, (LegoU32) pickup, soundName.m_data);
		pickup->m_sound = sound;
		sound->m_vtable->m_setPlaybackGains(sound, NULL, 1.0f, 1.0f);
		pickup->m_sound->m_vtable->m_setMaximumGain(pickup->m_sound, NULL, 1.0f);
		pickup->m_sound->m_vtable->m_setFlagsHigh(pickup->m_sound, NULL, 0x80);
		pickup->m_sound->m_vtable->m_clearSourceFlag(pickup->m_sound, NULL);

		Vector3 position = *GetPickupPosition(pickup);
		position.m_y += 0.5f;
		SetPickupPosition(pickup, &position);
	}
	CarDisplayModelInitialize(pickup, NULL);
	pickup->m_unk0x50 = 1.0f;
	RegisterWeaponPickup((WeaponsManager*) g_gameController.m_weaponsManager, NULL, pickup);
	pickup->m_flags = (pickup->m_flags & 0xffe05fff) | 0x4000;
	pickup->m_brick->m_vtable->m_initialize(pickup->m_brick, NULL);
	DetachCollisionProxy(GetPickupCollisionProxy(pickup->m_brick));
	pickup->m_unk0xbc = 0;
	pickup->m_spinPhase = 0.0f;
	pickup->m_bobPhase = 0.0f;
	if (g_gameControllerSession->m_mode == 5) {
		SetWeaponPickupState(pickup, NULL, 0);
	}
	else {
		SetWeaponPickupState(pickup, NULL, 2);
	}
}

// PS2 WeaponPickup::Shutdown (inferred).
// STUB: LEGORACERS2 0x004895b0
void __fastcall RemoveWeaponPickup(GameObject* p_object, void*)
{
	WeaponPickup* pickup = (WeaponPickup*) p_object;
	DetachCollisionProxy(GetPickupCollisionProxy(pickup));
	DecompThiscallVoid(&pickup->m_brick->m_vtable->m_remove, pickup->m_brick);
	DecompThiscallFunctionVoid(&CarDisplayModelRemove, pickup);
	AudioService* audio = GetAudioService(1);
	DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, pickup->m_sound);
	if (pickup->m_brick != NULL) {
		DecompThiscall(&pickup->m_brick->m_vtable->m_destroy, pickup->m_brick, 1);
	}
}

// PS2 WeaponPickup::Update.
// STUB: LEGORACERS2 0x00489600
LegoU32 __fastcall UpdateWeaponPickup(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	WeaponPickup* pickup = (WeaponPickup*) p_object;
	switch (pickup->m_state) {
	case 1:
		pickup->m_timer = pickup->m_timer - p_elapsed;
		if (pickup->m_timer < 0.0f) {
			pickup->m_timer = 0.0f;
			SetWeaponPickupState(pickup, NULL, 2);
		}
		break;
	case 2: {
		pickup->MoveWeaponPickupBrick(p_elapsed);
		LegoFloat timer = p_elapsed + pickup->m_timer;
		pickup->m_timer = timer;
		if (timer > 0.05f) {
			pickup->m_timer = timer - 0.05f;
		}
		break;
	}
	case 3:
		pickup->m_timer = pickup->m_timer - p_elapsed;
		if (pickup->m_timer < 0.0f) {
			SetWeaponPickupState(pickup, NULL, 1);
		}
		break;
	}
	return 0;
}

// Flag 8 hides an object; clearing it also raises flag 0x2000000.
static inline void HideWeaponPickupObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 8) {
		p_object->m_flags |= 8;
	}
}

static inline void ShowWeaponPickupObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 0) {
		p_object->m_flags &= ~8u;
		p_object->m_flags |= 0x2000000;
	}
}

// 0 off and 3 taken (ten seconds) hide the pickup and its brick and take
// them out of collisions, 1 waits two seconds more, 2 shows them again.
// STUB: LEGORACERS2 0x004896e0
void __fastcall SetWeaponPickupState(WeaponPickup* p_pickup, void*, LegoU32 p_state)
{
	CollisionProxy* proxy = GetPickupCollisionProxy(p_pickup);
	switch (p_state) {
	case 1:
		p_pickup->m_state = 1;
		p_pickup->m_timer = 2.0f;
		break;
	case 2:
		ShowWeaponPickupObject(p_pickup);
		ShowWeaponPickupObject(p_pickup->m_brick);
		p_pickup->m_timer = 0.0f;
		p_pickup->m_state = 2;
		AttachCollisionProxy(proxy);
		p_pickup->MoveWeaponPickupBrick(0.0f);
		break;
	case 3:
		HideWeaponPickupObject(p_pickup);
		HideWeaponPickupObject(p_pickup->m_brick);
		p_pickup->m_timer = 10.0f;
		p_pickup->m_state = 3;
		DetachCollisionProxy(proxy);
		break;
	default:
		p_pickup->m_state = 0;
		p_pickup->m_timer = 0.0f;
		HideWeaponPickupObject(p_pickup);
		HideWeaponPickupObject(p_pickup->m_brick);
		DetachCollisionProxy(proxy);
		break;
	}
}

// Restarts the pickup sound; the weapons manager calls it when a racer takes
// a weapon from the pickup.
// FUNCTION: LEGORACERS2 0x00489850
void __fastcall PlayWeaponPickupSound(WeaponPickup* p_pickup, void*)
{
	DecompThiscallVoid(&p_pickup->m_sound->m_vtable->m_resetPlaybackState, p_pickup->m_sound);
}

// Retail 0x00489860 (transform slot +0x34; inside the inventory entry at
// 0x00489850): tells what touched it. A racer passes "HIT A PICKUP" on to the
// weapons manager as "PLAYER WANTS WEAPON" (LegoRacer::ProcessMessage, inside
// the inventory entry at 0x0044a1b0, not recovered); the minifigure body
// ignores it, as in retail.
static LegoU32 __fastcall TouchWeaponPickup(void* p_target, void*, CollisionContact* p_contact)
{
	WeaponPickup* pickup = (WeaponPickup*) ((LegoU8*) p_target - 0x58);
	GameObject* other = GetContactOther(pickup, p_contact);
	DecompThiscallVoid(&other->m_vtable->m_action0x3c, other, (LegoU32) GetPickupEventName(), (LegoU32) pickup);
	return 1;
}

// Bobs the brick 0.2 up and down above the pickup and turns it.
// STUB: LEGORACERS2 0x004898a0
void WeaponPickup::MoveWeaponPickupBrick(LegoFloat p_elapsed)
{
	Vector3 position = *GetPickupPosition(this);
	LegoFloat bob = p_elapsed + m_bobPhase;
	m_bobPhase = bob;
	LegoFloat spin = p_elapsed + m_spinPhase;
	m_spinPhase = spin;
	position.m_y = (LegoFloat) sin(bob * 3.0f) * 0.2f + position.m_y;
	Quaternion orientation;
	orientation.m_x = 0.0f;
	orientation.m_y = (LegoFloat) cos(spin);
	orientation.m_z = 0.0f;
	orientation.m_w = (LegoFloat) sin(spin);
	PhysicalLifecycleState* state = (PhysicalLifecycleState*) ((LegoU8*) m_brick + 0x58);
	typedef void(__fastcall * SetPosition)(PhysicalLifecycleState*, void*, const Vector3*);
	typedef void(__fastcall * SetOrientation)(PhysicalLifecycleState*, void*, const Quaternion*);
	(*(const SetPosition*) ((const LegoU8*) state->m_base.m_vtable + 0x20))(state, NULL, &position);
	state = (PhysicalLifecycleState*) ((LegoU8*) m_brick + 0x58);
	(*(const SetOrientation*) ((const LegoU8*) state->m_base.m_vtable + 0x24))(state, NULL, &orientation);
}

// Slot +0x30: a visible pickup is drawn by the weapons manager's pickup band
// renderer.
// FUNCTION: LEGORACERS2 0x00489980
void __fastcall DrawWeaponPickup(GameObject* p_object, void*)
{
	if (p_object->IsVisible()) {
		((WeaponsManager*) g_gameController.m_weaponsManager)->QueueWeaponPickupDraw(p_object);
	}
}

static const LegoChar* __fastcall GetWeaponPickupFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004899d0 (inside the inventory entry at 0x004899b0).
static GameObject* __fastcall ConstructWeaponPickup(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	void* storage = AllocateHeapMemory(sizeof(WeaponPickup));
	if (storage == NULL) {
		return NULL;
	}
	return ConstructWeaponPickupObject((WeaponPickup*) storage, NULL, p_template);
}

// Retail 0x00489a00 (transform slot +0x48; inside the inventory entry at
// 0x004899b0).
static GameObject* __fastcall DestroyWeaponPickupFromTransform(void* p_target, void*, LegoU32 p_flags)
{
	return DestroyWeaponPickup((GameObject*) ((LegoU8*) p_target - 0x58), NULL, p_flags);
}

// Retail table 0x00533a8c.
// GLOBAL: LEGORACERS2 0x00533a8c
static const GameObjectFactoryDispatch g_weaponPickupFactoryDispatch = {
	&GetWeaponPickupFactoryClassName,
	&ConstructWeaponPickup,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct WeaponPickupFactoryRegistration : GameObjectFactoryEntry {
	WeaponPickupFactoryRegistration() : GameObjectFactoryEntry("cWeaponPickup") { m_vtable = &g_weaponPickupFactoryDispatch; }
};

// Registered by the static initializer at 0x004899b0.
// GLOBAL: LEGORACERS2 0x00575900
static WeaponPickupFactoryRegistration g_weaponPickupFactoryRegistration;

// ---------------------------------------------------------------------------
// Weapons manager (GameController +0xac) helpers for the pickups.

// Keeps up to 64 pickups in the list at +0x398.
// FUNCTION: LEGORACERS2 0x004900a0
void __fastcall RegisterWeaponPickup(WeaponsManager* p_manager, void*, GameObject* p_pickup)
{
	if ((LegoS32) p_manager->m_unk0x394 < 0x40) {
		((GameObject**) p_manager->m_unk0x398)[p_manager->m_unk0x394] = p_pickup;
		p_manager->m_unk0x394++;
	}
}

// Queues the pickup for the pickup band renderer (kind 4: the renderer's
// slot +0x0c with the pickup), sorted by the pickup's position. The
// inventory entry also holds the following function at 0x00491220.
// STUB: LEGORACERS2 0x004911e0
void WeaponsManager::QueueWeaponPickupDraw(GameObject* p_pickup)
{
	LegoS32 sortKey = DecompThiscallFunction(&GetModelPointSortKey, g_displayRenderer, GetPickupPosition(p_pickup));
	QueuePickupDraw(4, p_pickup, &m_pickupBands, sortKey);
}

// GLOBAL: LEGORACERS2 0x00530ebc
extern const LegoFloat g_goldenBrickFadeTime = 0.2f;

// GLOBAL: LEGORACERS2 0x00530ed8
extern const LegoFloat g_goldenBrickShardTiltTurns = 1.0f / 12.0f;
