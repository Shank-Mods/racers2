#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/state/gamerandom.h"
#include "math/floatround.h"
#include "memory/memoryheap.h"
#include "render/core/renderer.h"
#include "scene/effects/effectsmanager.h"
#include "scene/effects/effectsystems.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <math.h>
#include <new.h>
#include <string.h>

// A ring of light flares placed on a track ("cFlareCircle", type 9). At
// setup it hands one flare per point of the ring to the effects manager's
// flare system (EffectFlares, which draws them); at shutdown it takes them
// back. Lower detail levels (renderer +0x4d0 below 7) use fewer flares.
// The single flare ("cFlare", just before it in retail) is here too.

struct FlareCircleTemplate {
	GameObjectTemplate m_base; // 0x00
	Vector3 m_center;          // 0x34
	LegoFloat m_radius;        // 0x40, in the X/Z plane
	LegoS32 m_count;           // 0x44
	LegoFloat m_size;          // 0x48, flare width and height
	LegoU8 m_color[4];         // 0x4c, R, G, B, A
	LegoS32 m_kind;            // 0x50, flare texture: bh_flare, light_flare, floaty_flare
};
DECOMP_SIZE_ASSERT(FlareCircleTemplate, 0x54);

struct FlareCircle : GameObject {
	LegoS32 m_count;       // 0x58, the flares actually placed
	LegoS32 m_flares[128]; // 0x5c, EffectFlares entry indices, -1 when not placed
};
DECOMP_SIZE_ASSERT(FlareCircle, 0x25c);

// What EffectFlares::Add (0x00477170) reads. The same definition as in
// thrustermobile.cpp, which implements AddEffectFlare.
struct EffectFlareRequest {
	Vector3 m_position;   // 0x00, world position, or the offset from m_object
	GameObject* m_object; // 0x0c, object the flare follows, or NULL
	LegoU32 m_color;      // 0x10, colour bytes B, G, R, A
	LegoFloat m_size;     // 0x14
	LegoS32 m_kind;       // 0x18, index into EffectFlares::m_textures
};
DECOMP_SIZE_ASSERT(EffectFlareRequest, 0x1c);

LegoS32 __fastcall AddEffectFlare(EffectFlares* p_flares, void*, const EffectFlareRequest* p_request);

void __fastcall InitializeFlareCircle(GameObject* p_object, void*);
void __fastcall RemoveFlareCircle(GameObject* p_object, void*);

// Retail table 0x005310b4.
static const GameObjectDispatchView g_flareCircleDispatch = {
	&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeFlareCircle,
	&GameObjectBaseTrue,
	&GameObjectBaseZeroOneArgument,
	&RemoveFlareCircle,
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
	&GameObjectBaseNoOpOneArgument
};

static inline EffectFlares* GetTrackFlares()
{
	return ((EffectsManager*) g_gameController.m_effectsManager)->m_flares;
}

// ---------------------------------------------------------------------------
// cFlare: one light flare placed on a track ("cFlare", type 9). Setup hands
// it to the effects manager's flare system and shutdown takes it back.

struct FlareTemplate {
	GameObjectTemplate m_base; // 0x00
	Vector3 m_position;        // 0x34
	LegoFloat m_size;          // 0x40, flare width and height
	LegoU8 m_color[4];         // 0x44, R, G, B, A
	LegoS32 m_kind;            // 0x48, flare texture: bh_flare, light_flare, floaty_flare
};
DECOMP_SIZE_ASSERT(FlareTemplate, 0x4c);

struct Flare : GameObject {
	LegoS32 m_flare; // 0x58, EffectFlares entry index, -1 when not placed
};
DECOMP_SIZE_ASSERT(Flare, 0x5c);

static void __fastcall InitializeFlare(GameObject* p_object, void*);
void __fastcall RemoveFlare(GameObject* p_object, void*);

// Retail table 0x00531054.
static const GameObjectDispatchView g_flareDispatch = {
	&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeFlare,
	&GameObjectBaseTrue,
	&GameObjectBaseZeroOneArgument,
	&RemoveFlare,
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
	&GameObjectBaseNoOpOneArgument
};

static const LegoChar* __fastcall GetFlareFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x0043c600 (factory slot +0x04; inside the inventory entry at 0x0043c5e0).
static GameObject* __fastcall ConstructFlare(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	Flare* flare = (Flare*) AllocateHeapMemory(sizeof(Flare));
	if (flare == NULL) {
		return NULL;
	}
	new (flare) GameObject(e_gameObjectClass9, p_template, NULL);
	flare->m_flare = -1;
	flare->m_vtable = &g_flareDispatch;
	return flare;
}

// Places the flare once. Retail first fills the request with an object of
// NULL, colour 0xffffffff, size 0.5 and kind 0, then overwrites all but the
// object from the record.
// Retail 0x0043c650 (slot +0x10; inside the inventory entry at 0x0043c5e0).
static void __fastcall InitializeFlare(GameObject* p_object, void*)
{
	Flare* flare = (Flare*) p_object;
	if (flare->m_flare == -1) {
		const FlareTemplate* data = (const FlareTemplate*) flare->m_template;
		EffectFlareRequest description;
		LegoU8* color = (LegoU8*) &description.m_color;
		description.m_object = NULL;
		description.m_position = data->m_position;
		description.m_size = data->m_size;
		color[LR2_WORD_BYTE(2)] = data->m_color[0];
		color[LR2_WORD_BYTE(1)] = data->m_color[1];
		color[LR2_WORD_BYTE(0)] = data->m_color[2];
		color[LR2_WORD_BYTE(3)] = data->m_color[3];
		description.m_kind = data->m_kind;
		flare->m_flare = AddEffectFlare(GetTrackFlares(), NULL, &description);
	}
	flare->Initialize();
}

// FUNCTION: LEGORACERS2 0x0043c6e0
void __fastcall RemoveFlare(GameObject* p_object, void*)
{
	Flare* flare = (Flare*) p_object;
	flare->Remove();
	if (flare->m_flare == -1) {
		return;
	}
	EffectsManager* effects = (EffectsManager*) g_gameController.m_effectsManager;
	if (effects != NULL && effects->m_flares != NULL) {
		effects->m_flares->RemoveEffectFlare(flare->m_flare);
	}
	flare->m_flare = -1;
}

// Retail table 0x00531044.
// GLOBAL: LEGORACERS2 0x00531044
static const GameObjectFactoryDispatch g_flareFactoryDispatch = {
	&GetFlareFactoryClassName,
	&ConstructFlare,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct FlareFactoryRegistration : GameObjectFactoryEntry {
	FlareFactoryRegistration() : GameObjectFactoryEntry("cFlare") { m_vtable = &g_flareFactoryDispatch; }
};

// Registered by the static initializer at 0x0043c5e0.
// GLOBAL: LEGORACERS2 0x0056ccf0
static FlareFactoryRegistration g_flareFactoryRegistration;

// ---------------------------------------------------------------------------
// cFlareCircle

// Retail rounds with the current FPU rounding mode.
static inline LegoS32 RoundFlareCount(LegoFloat p_value)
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

// Places the flares once (the first index is -1 until then).
// STUB: LEGORACERS2 0x0043c7a0
void __fastcall InitializeFlareCircle(GameObject* p_object, void*)
{
	LegoS32 level;
	FlareCircle* circle = (FlareCircle*) p_object;
	if (circle->m_flares[0] == -1) {
		const FlareCircleTemplate* data = (const FlareCircleTemplate*) circle->m_template;
		EffectFlareRequest description;
		LegoU8* color = (LegoU8*) &description.m_color;
		description.m_object = NULL;
		description.m_size = data->m_size;
		color[LR2_WORD_BYTE(2)] = data->m_color[0];
		color[LR2_WORD_BYTE(1)] = data->m_color[1];
		color[LR2_WORD_BYTE(0)] = data->m_color[2];
		color[LR2_WORD_BYTE(3)] = data->m_color[3];
		description.m_kind = data->m_kind;
		circle->m_count = data->m_count;
		level = g_displayRenderer->m_unk0x4d0;
		if (level < 7) {
			circle->m_count = RoundFlareCount((LegoFloat) ((level + 3) * data->m_count) * 0.1f);
		}
		LegoFloat angle;
		LegoFloat step = (3.14159274f + 3.14159274f) / (LegoFloat) circle->m_count;
		angle = 0.0f;
		LegoS32 index = 0;
		if (index < circle->m_count) {
			do {
				description.m_position = data->m_center;
				description.m_position.m_x = (LegoFloat) cos(angle) * data->m_radius + description.m_position.m_x;
				description.m_position.m_z = (LegoFloat) sin(angle) * data->m_radius + description.m_position.m_z;
				circle->m_flares[index] = DecompThiscallFunction(&AddEffectFlare, GetTrackFlares(), &description);
				++index;
				angle += step;
			} while (index < circle->m_count);
		}
	}
	circle->Initialize();
}

// FUNCTION: LEGORACERS2 0x0043c8d0
void __fastcall RemoveFlareCircle(GameObject* p_object, void*)
{
	FlareCircle* circle = (FlareCircle*) p_object;
	circle->Remove();
	if (circle->m_flares[0] == -1) {
		return;
	}
	EffectsManager* effects = (EffectsManager*) g_gameController.m_effectsManager;
	if (effects == NULL || effects->m_flares == NULL) {
		return;
	}
	for (LegoS32 index = 0; index < circle->m_count; index++) {
		(((EffectsManager*) g_gameController.m_effectsManager)->m_flares)->RemoveEffectFlare(circle->m_flares[index]);
		circle->m_flares[index] = -1;
	}
}

// EffectFlares::RemoveFlare.
// FUNCTION: LEGORACERS2 0x00477350
void EffectFlares::RemoveEffectFlare(LegoS32 p_index)
{
	if (p_index >= 0 && p_index < 0x100) {
		EffectFlares::Entry* entry = &m_entries[p_index];
		g_foyerSceneCirclePool.FreeRecord(entry->m_record);
		entry->m_record = NULL;
		m_count--;
	}
}

static const LegoChar* __fastcall GetFlareCircleFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x0043c750 (inside the inventory entry at 0x0043c730).
static GameObject* __fastcall ConstructFlareCircle(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	FlareCircle* circle = (FlareCircle*) AllocateHeapMemory(sizeof(FlareCircle));
	if (circle == NULL) {
		return NULL;
	}
	new (circle) GameObject(e_gameObjectClass9, p_template, NULL);
	circle->m_vtable = &g_flareCircleDispatch;
	memset(circle->m_flares, 0xff, sizeof(circle->m_flares));
	return circle;
}

// Retail table 0x005310a4.
// GLOBAL: LEGORACERS2 0x005310a4
static const GameObjectFactoryDispatch g_flareCircleFactoryDispatch = {
	&GetFlareCircleFactoryClassName,
	&ConstructFlareCircle,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct FlareCircleFactoryRegistration : GameObjectFactoryEntry {
	FlareCircleFactoryRegistration() : GameObjectFactoryEntry("cFlareCircle") { m_vtable = &g_flareCircleFactoryDispatch; }
};

// Registered by the static initializer at 0x0043c730.
// GLOBAL: LEGORACERS2 0x0056ccd0
static FlareCircleFactoryRegistration g_flareCircleFactoryRegistration;
