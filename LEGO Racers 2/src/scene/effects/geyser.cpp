#include "core/debug/diagnostics.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "scene/effects/effectsmanager.h"
#include "scene/effects/effectsystems.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <stddef.h>

// A geyser placed on a track ("cGeyser"; PS2 Geyser). The class makes no
// object of its own: its construct slot starts the next of the effects
// manager's eight geyser systems (EffectGeysers, effectsystems.cpp) at the
// record's vent and returns 1, which LegoWorld's loader takes as "nothing to
// keep". The geyser system then rests, rises, erupts and dies down in a loop,
// throwing up to 128 droplets from the particle pool.

// The record of a geyser.
struct GeyserTemplate {
	GameObjectTemplate m_base; // 0x00
	Vector3 m_position;        // 0x34, the vent
	LegoFloat m_launchSpeed;   // 0x40, droplet speed at full strength
	LegoU32 m_color;           // 0x44, the droplets' colour bytes
};
DECOMP_SIZE_ASSERT(GeyserTemplate, 0x48);

// The geyser's view of a particle pool record (GeyserDroplet in
// effectsystems.cpp has the same fields).
struct GeyserParticle {
	EffectParticle m_base;  // 0x00; m_time (0x4c) is the droplet's age
	LegoFloat m_spreadX;    // 0x58
	LegoFloat m_strength;   // 0x5c
};
DECOMP_STATIC_ASSERT(offsetof(GeyserParticle, m_spreadX) == 0x58);

void __fastcall AddEffectGeyser(
	EffectGeysers* p_geysers,
	void*,
	const Vector3* p_position,
	const LegoU32* p_color,
	LegoFloat p_launchSpeed
);

static const LegoChar* __fastcall GetGeyserFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x00477520 (factory slot +0x04; inside the inventory entry at
// 0x00477500).
static GameObject* __fastcall ConstructGeyser(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	GeyserTemplate* data = (GeyserTemplate*) p_template;
	EffectsManager* effects = (EffectsManager*) g_gameController.m_effectsManager;
	AddEffectGeyser(effects->m_geysers, NULL, &data->m_position, &data->m_color, data->m_launchSpeed);
	return (GameObject*) 1;
}

// PS2 GeyserObject::GetParticles: places the geyser at p_position, puts it in
// the rising phase (30 s of eruption and 10 s of rest to follow) and takes its
// 128 droplets from the particle pool, all idle (spread 0) and coloured
// p_color.
// STUB: LEGORACERS2 0x00477e70
void __fastcall StartGeyserObject(GeyserObject* p_geyser, void*, const Vector3* p_position, LegoU32 p_color, LegoFloat p_launchSpeed)
{
	p_geyser->m_position = *p_position;
	p_geyser->m_dropletColor = p_color;
	p_geyser->m_unk0x28 = p_launchSpeed;
	p_geyser->m_unk0x08 = 1;
	p_geyser->m_unk0x2c = 0.0f;
	p_geyser->m_unk0x30 = 30.0f;
	p_geyser->m_unk0x34 = 10.0f;
	for (LegoS32 index = 0; index < 0x80; index++) {
		GeyserParticle* droplet = (GeyserParticle*) g_foyerSceneCirclePool.AllocateRecord();
		if (droplet == NULL) {
			ReportFatalError("Not enough Particals to generate the Geyser effect\r\n");
		}
		p_geyser->m_unk0x38[index] = droplet;
		droplet->m_base.m_time = 0.0f;
		droplet->m_base.m_duration = 0.0f;
		*(LegoU32*) &droplet->m_base.m_state = 0;
		droplet->m_spreadX = 0.0f;
		droplet->m_strength = 0.0f;
		droplet->m_base.m_unk0x48 = 2;
		droplet->m_base.m_unk0x34 = 5.0f;
		droplet->m_base.m_baseColor = p_geyser->m_dropletColor;
	}
}

// Draws the live droplets (spread above 0) as sprites between texture
// operations 5 and 6; the first sets the sprite state up.
// Retail 0x00477f50 (slot +0x0c; inside the inventory entry at 0x00477f20).
void __fastcall RenderGeyserObject(void* p_object, void*, LegoU32)
{
	GeyserObject* geyser = (GeyserObject*) p_object;
	if (geyser->m_unk0x38[0] == NULL) {
		return;
	}
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 5);
	LegoBool32 started = FALSE;
	for (LegoS32 index = 0; index < 0x80; index++) {
		EffectParticle* droplet = (EffectParticle*) geyser->m_unk0x38[index];
		if (droplet == NULL || !(droplet->m_duration > 0.0f)) {
			continue;
		}
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		if (!started) {
			DecompThiscallVoid(&renderer->m_drawSprite, g_displayRenderer, (RendererSpriteRecord*) droplet);
			started = TRUE;
		}
		else {
			DecompThiscallVoid(&renderer->m_drawSpriteGeometry, g_displayRenderer, (RendererSpriteRecord*) droplet);
		}
	}
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 6);
}

// Starts the next geyser system. Retail counts first and reports the eighth
// request as one too many (so only seven of the eight are ever used), then
// carries on with it anyway.
// STUB: LEGORACERS2 0x004780b0
void __fastcall AddEffectGeyser(
	EffectGeysers* p_geysers,
	void*,
	const Vector3* p_position,
	const LegoU32* p_color,
	LegoFloat p_launchSpeed
)
{
	GeyserObject* geyser = (GeyserObject*) p_geysers->m_geysers[p_geysers->m_unk0x00];
	p_geysers->m_unk0x00++;
	if (p_geysers->m_unk0x00 == 8) {
		ReportFatalError("Trying to allocate Too many Geysers\r\n");
	}
	StartGeyserObject(geyser, NULL, p_position, *p_color, p_launchSpeed);
}

// Retail table 0x00532f70.
static const GameObjectFactoryDispatch g_geyserFactoryDispatch = {
	&GetGeyserFactoryClassName,
	&ConstructGeyser,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct GeyserFactoryRegistration : GameObjectFactoryEntry {
	GeyserFactoryRegistration() : GameObjectFactoryEntry("cGeyser") { m_vtable = &g_geyserFactoryDispatch; }
};

// Registered by the static initializer at 0x00477500.
// GLOBAL: LEGORACERS2 0x005726a8
static GeyserFactoryRegistration g_geyserFactoryRegistration;
