#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/state/gamerandom.h"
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
void __fastcall RemoveEffectFlare(EffectFlares* p_flares, void*, LegoS32 p_index);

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

static EffectFlares* GetTrackFlares()
{
	return ((EffectsManager*) g_gameController.m_effectsManager)->m_flares;
}

// Retail rounds with the current FPU rounding mode.
static LegoS32 RoundFlareCount(LegoFloat p_value)
{
	LegoS32 result;
	__asm {
		fld p_value
		fistp result
	}
	return result;
}

// Places the flares once (the first index is -1 until then).
// STUB: LEGORACERS2 0x0043c7a0
void __fastcall InitializeFlareCircle(GameObject* p_object, void*)
{
	FlareCircle* circle = (FlareCircle*) p_object;
	if (circle->m_flares[0] == -1) {
		const FlareCircleTemplate* data = (const FlareCircleTemplate*) circle->m_template;
		EffectFlareRequest description;
		LegoU8* color = (LegoU8*) &description.m_color;
		description.m_object = NULL;
		description.m_size = data->m_size;
		color[2] = data->m_color[0];
		color[1] = data->m_color[1];
		color[0] = data->m_color[2];
		color[3] = data->m_color[3];
		description.m_kind = data->m_kind;
		circle->m_count = data->m_count;
		LegoS32 level = g_displayRenderer->m_unk0x4d0;
		if (level < 7) {
			circle->m_count = RoundFlareCount((LegoFloat) ((level + 3) * data->m_count) * 0.1f);
		}
		LegoFloat angle = 0.0f;
		LegoFloat step = (3.14159274f + 3.14159274f) / (LegoFloat) circle->m_count;
		for (LegoS32 index = 0; index < circle->m_count; index++) {
			description.m_position = data->m_center;
			description.m_position.m_x = (LegoFloat) cos(angle) * data->m_radius + description.m_position.m_x;
			description.m_position.m_z = (LegoFloat) sin(angle) * data->m_radius + description.m_position.m_z;
			circle->m_flares[index] = AddEffectFlare(GetTrackFlares(), NULL, &description);
			angle += step;
		}
	}
	circle->Initialize();
}

// STUB: LEGORACERS2 0x0043c8d0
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
		RemoveEffectFlare(((EffectsManager*) g_gameController.m_effectsManager)->m_flares, NULL, circle->m_flares[index]);
		circle->m_flares[index] = -1;
	}
}

// EffectFlares::RemoveFlare.
// STUB: LEGORACERS2 0x00477350
void __fastcall RemoveEffectFlare(EffectFlares* p_flares, void*, LegoS32 p_index)
{
	if (p_index >= 0 && p_index < 0x100) {
		EffectFlares::Entry* entry = &p_flares->m_entries[p_index];
		g_foyerSceneCirclePool.FreeRecord(entry->m_record);
		entry->m_record = NULL;
		p_flares->m_count--;
	}
}

static const LegoChar* __fastcall GetFlareCircleFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x0043c750 (inside the inventory entry at 0x0043c730).
static GameObject* __fastcall ConstructFlareCircle(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	FlareCircle* circle = (FlareCircle*) AllocateHeapMemory(sizeof(FlareCircle));
	if (circle == NULL) {
		return NULL;
	}
	new (circle) GameObject(0x900, p_template, NULL);
	circle->m_vtable = &g_flareCircleDispatch;
	memset(circle->m_flares, 0xff, sizeof(circle->m_flares));
	return circle;
}

// Retail table 0x005310a4.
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
