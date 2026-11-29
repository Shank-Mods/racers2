#include "scene/effects/effectexplosions.h"

#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/state/gamerandom.h"
#include "math/matrix3.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisioncontacts.h"
#include "physics/collision/collisionservice.h"
#include "physics/dynamics/physicallifecycle.h"
#include "physics/timing/simulationtiming.h"
#include "render/buffers/rendererbuffer.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/models/modelrendering.h"
#include "render/models/modelresource.h"
#include "scene/effects/effectsystems.h"
#include "scene/objects/foyermodelrender.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <math.h>
#include <new.h>
#include <stdio.h>
#include <string.h>

// Retail passes the writable empty string at 0x00553888; its extent is unknown.
static LegoChar g_explosionEmptyName[8] = "";

void __fastcall FUN_00471180(void*, void*); // pool 0 slot 0: clears +0x08
void __fastcall ExplosionParticleBurstInitialize(void*, void*);
void __fastcall ExplosionQuadSetInitialize(void*, void*);
void __fastcall ExplosionBoulderInitialize(void*, void*);
void __fastcall ExplosionFlashInitialize(void*, void*);
void __fastcall ExplosionElement0x30Reset(void*, void*);
void __fastcall ExplosionParticleBurstReset(void*, void*);
void __fastcall ExplosionElementShutdownByReset(void*, void*);
void __fastcall ExplosionBoulderReset(void*, void*);
void __fastcall ExplosionBoulderShutdown(void*, void*);
void __fastcall ExplosionFlashReset(void*, void*);
void __fastcall ExplosionFlashShutdown(void*, void*);
LegoU32 __fastcall ExplosionFlashUpdate(void*, void*);
void __fastcall ExplosionElement0x30Draw(void*, void*);
LegoU32 __fastcall ExplosionElement0x30Update(void*, void*);
LegoU32 __fastcall ExplosionElement0x08UpdateResult(void*, void*);
extern FoyerSceneCirclePool g_foyerSceneCirclePool;
LegoU32 __fastcall ExplosionBoulderUpdate(void*, void*);
void __fastcall ExplosionBoulderDraw(void*, void*);
void __fastcall ExplosionBoulderRender(void*, void*, LegoU32);
void __fastcall DrawExplosionBoulderObject(GameObject*, void*);
void __fastcall RefreshExplosionBoulderObjectModel(GameObject*, void*, LegoU32);
void __fastcall OnExplosionBoulderContact(PhysicalLifecycleState*, void*, CollisionContact*, LegoU32);
void __fastcall ApplyLookupResourceState(void*, void*, void*); // 4a7510
// Unfinished boundary; see controllerdeferred.cpp.
void __fastcall UnfinishedExplosionElementSlot(void*, void*); // any unrecovered element slot

// Stand-ins for the shared retail empty functions 0x00479030 / 0x004038d0
// (no arguments) and 0x00403930 (one stack argument).
static void __fastcall ExplosionElementNoOp(void*, void*)
{
}
static void __fastcall ExplosionElementNoOpOneArgument(void*, void*, LegoU32)
{
}
#define EXPLOSION_ONE_ARGUMENT_NOOP ((ExplosionElementSlot) &ExplosionElementNoOpOneArgument)

// Retail tables 0x00532db0 (abstract base), 0x00532de0, 0x00532dc8, 0x00532e98,
// 0x00532d98, 0x00532eb0, 0x00532d80 and 0x00532d68. None is labelled as data
// until its unfinished slots hold recovered functions.
static const ExplosionElementDispatch g_explosionElementBaseDispatch = {
	&UnfinishedExplosionElementSlot,
	&UnfinishedExplosionElementSlot,
	&UnfinishedExplosionElementSlot,
	EXPLOSION_ONE_ARGUMENT_NOOP,
	&UnfinishedExplosionElementSlot,
	&ExplosionElementNoOp
};
static const ExplosionElementDispatch g_explosionElement0x30Dispatch = {
	&FUN_00471180,
	(ExplosionElementSlot) &ExplosionElement0x30Update,
	&ExplosionElement0x30Draw,
	EXPLOSION_ONE_ARGUMENT_NOOP,
	&ExplosionElementShutdownByReset,
	&ExplosionElement0x30Reset
};
static const ExplosionElementDispatch g_explosionParticleBurstDispatch = {
	&ExplosionParticleBurstInitialize,
	&UnfinishedExplosionElementSlot,
	&UnfinishedExplosionElementSlot,
	&UnfinishedExplosionElementSlot,
	&ExplosionElementShutdownByReset,
	&ExplosionParticleBurstReset
};
static const ExplosionElementDispatch g_explosionQuadSetDispatch = {
	&ExplosionQuadSetInitialize,
	&UnfinishedExplosionElementSlot,
	&UnfinishedExplosionElementSlot,
	EXPLOSION_ONE_ARGUMENT_NOOP,
	&ExplosionElementNoOp,
	&ExplosionElementNoOp
};
// Pools 3 and 6 share their five targets; only slot +0x04 has code.
static const ExplosionElementDispatch g_explosionElement0x08Dispatch = {
	&ExplosionElementNoOp,
	(ExplosionElementSlot) &ExplosionElement0x08UpdateResult,
	&ExplosionElementNoOp,
	EXPLOSION_ONE_ARGUMENT_NOOP,
	&ExplosionElementNoOp,
	&ExplosionElementNoOp
};
static const ExplosionElementDispatch g_explosionBoulderDispatch = {
	&ExplosionBoulderInitialize,
	(ExplosionElementSlot) &ExplosionBoulderUpdate,
	&ExplosionBoulderDraw,
	(ExplosionElementSlot) &ExplosionBoulderRender,
	&ExplosionBoulderShutdown,
	&ExplosionBoulderReset
};
static const ExplosionElementDispatch g_explosionFlashDispatch = {
	&ExplosionFlashInitialize,
	(ExplosionElementSlot) &ExplosionFlashUpdate,
	&UnfinishedExplosionElementSlot,
	EXPLOSION_ONE_ARGUMENT_NOOP,
	&ExplosionFlashShutdown,
	&ExplosionFlashReset
};

// The boulder model object uses retail tables 0x00532e48 (object) and
// 0x00532df8 (physical state at +0x58). They equal the foyer model tables
// except object slots +0x30 and +0x34 and physical slot +0x3c, so the rebuild
// copies those tables at start-up and replaces the three slots. Retail has
// them as constant data. Retail also differs in object slot +0x18 and physical
// slot +0x34 (0x00403900 where the foyer tables have 0x004047a0); the copies
// keep the foyer targets there.
extern const PhysicalLifecycleDispatch g_foyerModelLifecycleDispatch;
static FoyerModelRenderDispatch g_explosionBoulderObjectDispatch;
static PhysicalLifecycleDispatch g_explosionBoulderLifecycleDispatch;
struct ExplosionBoulderDispatchStartup {
	ExplosionBoulderDispatchStartup()
	{
		g_explosionBoulderObjectDispatch = g_foyerModelRenderDispatch;
		g_explosionBoulderObjectDispatch.m_object.m_action0x30 = &DrawExplosionBoulderObject;
		g_explosionBoulderObjectDispatch.m_object.m_action0x34 = &RefreshExplosionBoulderObjectModel;
		g_explosionBoulderLifecycleDispatch = g_foyerModelLifecycleDispatch;
		g_explosionBoulderLifecycleDispatch.m_slots[0x3c / 4] = (void(__cdecl*)()) & OnExplosionBoulderContact;
	}
};
static ExplosionBoulderDispatchStartup g_explosionBoulderDispatchStartup;

// A particle pool record as the boulder trail uses it. The words up to +0x48
// follow EffectParticle; the trail keeps its own counters after them.
struct ExplosionBoulderParticle {
	Vector3 m_velocity;                // 0x00, added every update (falling trail only)
	LegoU32 m_baseColor;               // 0x0c
	Vector3 m_position;                // 0x10
	LegoU32 m_color;                   // 0x1c, the boulder's colour scaled by the fade
	EffectSpriteFrame m_frame;         // 0x20
	LegoFloat m_unk0x34;               // 0x34, sprite batch argument, 0.5
	LegoFloat m_width;                 // 0x38
	LegoFloat m_height;                // 0x3c
	undefined m_unk0x40[0x48 - 0x40];  // 0x40
	LegoU32 m_unk0x48;                 // 0x48, sprite batch argument, 4
	LegoS32 m_age;                     // 0x4c, updates; freed at 30
	LegoS32 m_alpha;                   // 0x50, 128..255
	LegoS32 m_frameCursor;             // 0x54, 16.16 cell of the texture sheet
	LegoS32 m_frameStep;               // 0x58
};
DECOMP_SIZE_ASSERT(ExplosionBoulderParticle, 0x5c);
DECOMP_STATIC_ASSERT(offsetof(ExplosionBoulderParticle, m_frame) == 0x20);
DECOMP_STATIC_ASSERT(offsetof(ExplosionBoulderParticle, m_age) == 0x4c);

// The boulder model object (0x188 bytes) is a physical model object (0x180
// bytes) with two words of its own.
static inline PhysicalLifecycleState* ExplosionBoulderState(GameObject* p_object)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58);
}

// +0x180: set when the boulder hits something that does not move; the trail
// stops then.
static inline LegoU32& ExplosionBoulderLanded(GameObject* p_object)
{
	return *(LegoU32*) ((LegoU8*) p_object + 0x180);
}

// +0x184: how far the model has faded out, 0 (solid) to 1.
static inline LegoFloat& ExplosionBoulderFade(GameObject* p_object)
{
	return *(LegoFloat*) ((LegoU8*) p_object + 0x184);
}

static inline const Vector3* GetExplosionBoulderPosition(GameObject* p_object)
{
	PhysicalLifecycleState* state = ExplosionBoulderState(p_object);
	return state->GetTransformDispatch()->m_position(state, NULL);
}

// Retail converts through the x87 FPU in its current rounding mode.
static LegoS32 RoundExplosionValue(LegoFloat p_value)
{
	LegoS32 result;
	__asm {
		fld p_value
		fistp result
	}
	return result;
}

// A value in [0, 1) from the second float stream; retail writes it in line.
static inline LegoFloat NextExplosionRandom()
{
	GameFloatRandom* stream = &GetGameRandomState()->m_floatStreams[1];
	stream->m_frame = stream->m_multiplier * stream->m_frame + stream->m_increment;
	LegoU32 bits = (stream->m_mantissaMask & stream->m_frame) | stream->m_state;
	return *(LegoFloat*) &bits - 1.0f;
}

// A value in [0, 1) from the first float stream, or 0 while the game's
// random state is switched off.
static inline LegoFloat NextExplosionGatedRandom()
{
	GameRandomState* random = GetGameRandomState();
	if (random->m_unk0x48 == 0) {
		return 0.0f;
	}
	return GetFoyerSceneRandomUnit(&random->m_floatStreams[0], NULL);
}

static inline void QueueExplosionDraw(LegoU32 p_kind, void* p_object, LegoS32 p_sortKey)
{
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
	DecompThiscallVoid((const Insert*) queue->m_vtable, queue, p_kind, 0, (LegoU32) p_object, p_sortKey);
}

void __fastcall ExplosionParticleBurstInitialize(void* p_object, void*)
{
	((ExplosionParticleBurst*) p_object)->Initialize();
}

// FUNCTION: LEGORACERS2 0x00471190
void __fastcall ExplosionElement0x30Reset(void* p_object, void*)
{
	ExplosionElement0x30* element = (ExplosionElement0x30*) p_object;
	g_foyerSceneCirclePool.FreeRecord(element->m_record);
	element->m_record = NULL;
}

// Ages the sprite, frees its particle record when the lifetime is reached,
// and otherwise advances the animation cursor and writes the matching cell of
// the 4x4 texture sheet into the record's frame.
// Retail 0x004711b0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 __fastcall ExplosionElement0x30Update(void* p_object, void*)
{
	ExplosionElement0x30* element = (ExplosionElement0x30*) p_object;
	EffectParticle* record = (EffectParticle*) element->m_record;
	if (record == NULL) {
		return 0;
	}
	element->m_age++;
	if (element->m_age == element->m_lifetime) {
		g_foyerSceneCirclePool.FreeRecord(record);
		element->m_record = NULL;
		return 0;
	}
	element->m_cursor += element->m_cursorStep;
	if (element->m_cursor >= element->m_cursorLimit) {
		element->m_cursor -= element->m_cursorLimit;
	}
	EffectSpriteFrame frame;
	frame.m_texture = element->m_texture;
	LegoS32 column = (element->m_cursor >> 16) & 3;
	LegoS32 row = element->m_cursor >> 18;
	frame.m_uv[0][0] = column * 0.25f;
	frame.m_uv[0][1] = 1.0f - row * 0.25f;
	frame.m_uv[1][0] = frame.m_uv[0][0] + 0.25f;
	frame.m_uv[1][1] = frame.m_uv[0][1] - 0.25f;
	record->m_frame = frame;
	return 1;
}

// Queues the element's particle record on the renderer's first sorted draw
// list with kind 2, sorted by the element's position.
// STUB: LEGORACERS2 0x00471280
void __fastcall ExplosionElement0x30Draw(void* p_object, void*)
{
	ExplosionElement0x30* element = (ExplosionElement0x30*) p_object;
	if (element->m_record != NULL) {
		LegoS32 sortKey = GetModelPointSortKey(g_displayRenderer, NULL, &element->m_position);
		RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
		typedef void(__fastcall* Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
		DecompThiscallVoid((const Insert*) queue->m_vtable, queue, 2, 0, (LegoU32) element->m_record, sortKey);
	}
}

// STUB: LEGORACERS2 0x00471450
void ExplosionParticleBurst::Initialize()
{
	for (LegoS32 index = 0; index < m_count; index++) {
		m_records[index] = NULL;
	}
	m_count = 0;
}

void __fastcall ExplosionQuadSetInitialize(void* p_object, void*)
{
	((ExplosionQuadSet*) p_object)->Initialize();
}

// Gives every quad the corner coordinates (0,0), (1,0), (0,1), (1,1).
// Retail 0x00471b80. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void ExplosionQuadSet::Initialize()
{
	for (LegoS32 index = 0; index < 0x18; index++) {
		ExplosionQuad* quad = &m_quads[index];
		quad->m_texture = -1;
		quad->m_corners[0].m_u = 0.0f;
		quad->m_corners[1].m_u = 1.0f;
		quad->m_corners[2].m_u = 0.0f;
		quad->m_corners[3].m_u = 1.0f;
		quad->m_corners[0].m_v = 0.0f;
		quad->m_corners[1].m_v = 0.0f;
		quad->m_corners[2].m_v = 1.0f;
		quad->m_corners[3].m_v = 1.0f;
		quad->m_unk0x04 = 4;
	}
}

void __fastcall ExplosionBoulderInitialize(void* p_object, void*)
{
	((ExplosionBoulder*) p_object)->Initialize();
}

// Retail 0x00472110. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void ExplosionBoulder::Initialize()
{
	for (LegoS32 index = 0; index < 0x6e; index++) {
		m_records[index] = NULL;
	}
}

// STUB: LEGORACERS2 0x00471480
void __fastcall ExplosionParticleBurstReset(void* p_object, void*)
{
	ExplosionParticleBurst* burst = (ExplosionParticleBurst*) p_object;
	for (LegoS32 index = 0; index < burst->m_count; index++) {
		g_foyerSceneCirclePool.FreeRecord(burst->m_records[index]);
		burst->m_records[index] = NULL;
	}
	burst->m_count = 0;
}

// Shutdown slot of pools 0 and 1: runs the element's reset slot.
// Retail 0x004718c0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall ExplosionElementShutdownByReset(void* p_object, void*)
{
	ExplosionElement* element = (ExplosionElement*) p_object;
	DecompThiscallVoid(&element->m_vtable->m_reset, element);
}

// Frees the boulder's particle records, runs the model object's setup again
// and hides it.
// STUB: LEGORACERS2 0x00472120
void __fastcall ExplosionBoulderReset(void* p_object, void*)
{
	ExplosionBoulder* boulder = (ExplosionBoulder*) p_object;
	for (LegoS32 index = 0; index < 0x6e; index++) {
		g_foyerSceneCirclePool.FreeRecord(boulder->m_records[index]);
		boulder->m_records[index] = NULL;
	}
	GameObject* object = boulder->m_object;
	if ((object->m_flags & 1) != 1) {
		object->m_flags = (object->m_flags & ~1) ^ 1;
	}
	object = boulder->m_object;
	DecompThiscallVoid(&object->m_vtable->m_initialize, object);
	object = boulder->m_object;
	*(LegoU32*) ((LegoU8*) object + 0x180) = 0;
	*(LegoU32*) ((LegoU8*) object + 0x184) = 0;
	boulder->m_object->m_flags |= 0x400000;
	boulder->SetActive(0);
}

// Lays trail sprites while the boulder is in the air (by distance for a
// burning trail, by time for a falling one), ages the boulder and fades the
// model over its last 60 updates, then ages the sprites: each lives 30
// updates, fading in over 3 and out from the 15th. Returns 0 (finished) when
// the lifetime ends, after freeing the sprites and hiding the model.
// Retail 0x004721b0 (slot +0x04; inside the inventory entry at 0x00472120).
LegoU32 __fastcall ExplosionBoulderUpdate(void* p_object, void*)
{
	ExplosionBoulder* boulder = (ExplosionBoulder*) p_object;
	if (ExplosionBoulderLanded(boulder->m_object) == 0) {
		if (boulder->m_frameStep != 0) {
			const Vector3* position = GetExplosionBoulderPosition(boulder->m_object);
			LegoFloat dx = position->m_x - boulder->m_lastEmit.m_x;
			LegoFloat dy = position->m_y - boulder->m_lastEmit.m_y;
			LegoFloat dz = position->m_z - boulder->m_lastEmit.m_z;
			if (dz * dz + dy * dy + dx * dx > 0.25f) {
				boulder->EmitParticle();
				boulder->m_lastEmit = *GetExplosionBoulderPosition(boulder->m_object);
			}
		}
		else {
			boulder->m_elapsed = g_simulationStepMilliseconds + boulder->m_elapsed;
			if (boulder->m_elapsed > boulder->m_nextEmit) {
				do {
					boulder->EmitParticle();
					boulder->m_nextEmit = boulder->m_emitInterval + boulder->m_nextEmit;
				} while (boulder->m_nextEmit < boulder->m_elapsed);
			}
		}
	}

	LegoFloat age = boulder->m_age + 1.0f;
	boulder->m_age = age;
	LegoS32 index;
	if (!(age < boulder->m_lifetime)) {
		for (index = 0; index < 0x6e; index++) {
			if (boulder->m_records[index] != NULL) {
				g_foyerSceneCirclePool.FreeRecord(boulder->m_records[index]);
				boulder->m_records[index] = NULL;
			}
		}
		boulder->SetActive(0);
		return 0;
	}
	LegoFloat fadeStart = boulder->m_lifetime - 60.0f;
	if (age > fadeStart) {
		ExplosionBoulderFade(boulder->m_object) = (age - fadeStart) * (1.0f / 60.0f);
	}

	for (index = 0; index < 0x6e; index++) {
		ExplosionBoulderParticle* particle = (ExplosionBoulderParticle*) boulder->m_records[index];
		if (particle == NULL) {
			continue;
		}
		particle->m_age++;
		if (particle->m_age >= 30) {
			g_foyerSceneCirclePool.FreeRecord(boulder->m_records[index]);
			boulder->m_records[index] = NULL;
			continue;
		}
		if (boulder->m_frameStep == 0) {
			particle->m_position.m_x = particle->m_velocity.m_x + particle->m_position.m_x;
			particle->m_position.m_y = particle->m_velocity.m_y + particle->m_position.m_y;
			particle->m_position.m_z = particle->m_velocity.m_z + particle->m_position.m_z;
			particle->m_velocity.m_y = particle->m_velocity.m_y - 0.001f;
		}
		else {
			particle->m_frameCursor = (particle->m_frameStep + particle->m_frameCursor) & boulder->m_frameMask;
		}
		LegoS32 particleAge = particle->m_age;
		LegoS32 level;
		if (particleAge < 3) {
			level = (particleAge * 0x5500) >> 8;
		}
		else if (particleAge < 15) {
			level = 0x100;
		}
		else {
			level = 0x100 - (((particleAge - 15) * 0x1100) >> 8);
		}
		LegoS32 scale = (particle->m_alpha * level) >> 8;
		particle->m_color = ScaleEffectColor(boulder->m_color, (LegoU32) scale);
	}
	return 1;
}

// Queues the boulder's trail on the renderer's first sorted draw list (kind
// 4), sorted by the model's position. The list later calls slot +0x0c.
// STUB: LEGORACERS2 0x00472490
void __fastcall ExplosionBoulderDraw(void* p_object, void*)
{
	ExplosionBoulder* boulder = (ExplosionBoulder*) p_object;
	LegoS32 sortKey =
		GetModelPointSortKey(g_displayRenderer, NULL, GetExplosionBoulderPosition(boulder->m_object));
	QueueExplosionDraw(4, boulder, sortKey);
}

// Draws the trail sprites as one sprite batch between texture operations 5
// and 6, using the first live sprite's settings and the boulder's texture. A
// burning trail picks each sprite's texture-sheet cell first.
// Retail 0x004724d0 (slot +0x0c; inside the inventory entry at 0x00472490).
void __fastcall ExplosionBoulderRender(void* p_object, void*, LegoU32)
{
	ExplosionBoulder* boulder = (ExplosionBoulder*) p_object;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 5);
	LegoS32 index = 0;
	void** record = boulder->m_records;
	while (index < 0x6e && *record == NULL) {
		index++;
		record++;
	}
	if (index < 0x6e) {
		ExplosionBoulderParticle* first = (ExplosionBoulderParticle*) *record;
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		DecompThiscallVoid(
			&renderer->m_beginSpriteBatch,
			g_displayRenderer,
			boulder->m_texture,
			first->m_unk0x48,
			first->m_width,
			first->m_unk0x34
		);
	}
	if (boulder->m_frameStep == 0) {
		for (; index < 0x6e; index++, record++) {
			if (*record != NULL) {
				renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
				DecompThiscallVoid(&renderer->m_drawSpriteGeometry, g_displayRenderer, (RendererSpriteRecord*) *record);
			}
		}
	}
	else {
		for (; index < 0x6e; index++, record++) {
			if (*record != NULL) {
				boulder->SetParticleFrame(*record);
				renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
				DecompThiscallVoid(&renderer->m_drawSpriteGeometry, g_displayRenderer, (RendererSpriteRecord*) *record);
			}
		}
	}
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 6);
}

// Retail 0x004725a0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall ExplosionBoulderShutdown(void* p_object, void*)
{
	ExplosionBoulder* boulder = (ExplosionBoulder*) p_object;
	for (LegoS32 index = 0; index < 0x6e; index++) {
		g_foyerSceneCirclePool.FreeRecord(boulder->m_records[index]);
		boulder->m_records[index] = NULL;
	}
}

// Throws the boulder from p_position with model p_model. A positive
// p_frameTime (milliseconds per texture-sheet cell, p_frameRows rows) makes a
// burning trail that lives 20 seconds and starts the boulder's sound;
// otherwise the trail falls and the boulder lives 10 seconds. The direction
// is a random heading with the pitch pi plus up to p_pitchSpread, at speed
// p_speed plus a random push of up to a fifth of it on each axis, with a
// random spin. Then the boulder is shown and updated once.
// STUB: LEGORACERS2 0x004725d0
void ExplosionBoulder::Launch(
	const Vector3* p_position,
	void* p_model,
	LegoFloat p_frameTime,
	LegoS32 p_frameRows,
	LegoS32 p_texture,
	LegoFloat p_speed,
	LegoFloat p_pitchSpread
)
{
	LegoFloat jitter = p_speed * 0.2f;
	m_unk0x1d8 = 0;
	LegoS32 frameStep;
	if (p_frameTime > 0.0f) {
		frameStep = RoundExplosionValue(g_simulationStepMilliseconds / p_frameTime * 65536.0f);
	}
	else {
		frameStep = 0;
	}
	m_frameStep = frameStep;
	m_frameMask = (p_frameRows << 16) - 1;
	m_texture = p_texture;
	m_age = 0.0f;
	m_nextEmit = 0.0f;
	m_elapsed = 0.0f;
	if (frameStep != 0) {
		m_emitInterval = 50.0f;
		m_color = 0xffffffff;
		m_lifetime = (LegoS32) g_simulationFrameRate * 20.0f;
		DecompThiscallVoid(&m_sound->m_vtable->m_resetPlaybackState, m_sound);
	}
	else {
		m_emitInterval = 10.0f;
		m_color = 0xffff8000;
		m_lifetime = (LegoS32) g_simulationFrameRate * 10.0f;
	}

	LegoFloat heading = NextExplosionGatedRandom() * (3.14159274f + 3.14159274f);
	LegoFloat pitch = NextExplosionGatedRandom() * p_pitchSpread + 3.14159274f;
	LegoFloat jitterZ = NextExplosionGatedRandom() * jitter;
	LegoFloat jitterY = NextExplosionGatedRandom() * jitter;
	LegoFloat jitterX = NextExplosionGatedRandom() * jitter;
	PhysicalLifecycleState* state = ExplosionBoulderState(m_object);
	LegoFloat sinPitch = (LegoFloat) sin(pitch);
	Vector3 direction;
	direction.m_x = (LegoFloat) sin(heading) * sinPitch * p_speed;
	direction.m_y = -((LegoFloat) cos(pitch) * p_speed);
	direction.m_z = (LegoFloat) cos(heading) * sinPitch * p_speed;
	state->m_linearMomentum.m_x = jitterX + direction.m_x;
	state->m_linearMomentum.m_y = jitterY + direction.m_y;
	state->m_linearMomentum.m_z = jitterZ + direction.m_z;
	state->m_linearMomentum.Scale(state->m_mass);
	state->UpdateAndClampVelocities();

	LegoFloat spinZ = NextExplosionGatedRandom() * 10.0f;
	LegoFloat spinY = NextExplosionGatedRandom() * 10.0f;
	LegoFloat spinX = NextExplosionGatedRandom() * 10.0f;
	state = ExplosionBoulderState(m_object);
	state->m_angularMomentum.m_x = spinX;
	state->m_angularMomentum.m_y = spinY;
	state->m_angularMomentum.m_z = spinZ;
	Matrix3 inverseInertia;
	inverseInertia.FUN_004a5150(&state->m_inverseInertiaTensor);
	state->m_angularMomentum.FUN_004a4e00(&inverseInertia);
	state->UpdateAndClampVelocities();

	state = ExplosionBoulderState(m_object);
	state->GetTransformDispatch()->m_setPosition(state, NULL, p_position);
	((GameObjectModelBinding*) m_object->m_unk0x48)->m_model = p_model;
	ModelResource* model = (ModelResource*) ((GameObjectModelBinding*) m_object->m_unk0x48)->m_model;
	m_object->m_unk0x50 = *(LegoFloat*) &model->m_unk0x08;
	SetActive(1);
	memset(m_records, 0, sizeof(m_records));
	m_lastEmit = *p_position;
	DecompThiscallVoid(&m_vtable->m_update, this);
}

// Adds a trail sprite in the first free record slot, near the model: within
// 0.4 units for a burning trail (size 1) or 0.3 for a falling one (size
// 0.25), sinking at up to 0.03 per update with a random brightness of
// 128..255. Returns the record, or NULL when the slots or the pool are full.
// STUB: LEGORACERS2 0x00472900
void* ExplosionBoulder::EmitParticle()
{
	LegoS32 index;
	for (index = 0; index < 0x6e; index++) {
		if (m_records[index] == NULL) {
			break;
		}
	}
	if (index == 0x6e) {
		return NULL;
	}
	ExplosionBoulderParticle* particle = (ExplosionBoulderParticle*) g_foyerSceneCirclePool.AllocateRecord();
	if (particle == NULL) {
		return NULL;
	}
	m_records[index] = particle;

	Vector3 offset;
	LegoFloat size;
	if (m_frameStep != 0) {
		GameRandomState* random = GetGameRandomState();
		LegoFloat first = GetFoyerSceneRandomUnit(&GetGameRandomState()->m_floatStreams[1], NULL) * 0.8f - 0.4f;
		LegoFloat second = GetFoyerSceneRandomUnit(&GetGameRandomState()->m_floatStreams[1], NULL) * 0.8f - 0.4f;
		offset.m_z = GetFoyerSceneRandomUnit(&random->m_floatStreams[1], NULL) * 0.8f - 0.4f;
		offset.m_x = second;
		offset.m_y = first;
		size = 1.0f;
	}
	else {
		GameRandomState* random = GetGameRandomState();
		LegoFloat first = GetFoyerSceneRandomUnit(&GetGameRandomState()->m_floatStreams[1], NULL) * 0.6f - 0.3f;
		LegoFloat second = GetFoyerSceneRandomUnit(&GetGameRandomState()->m_floatStreams[1], NULL) * 0.6f - 0.3f;
		offset.m_z = GetFoyerSceneRandomUnit(&random->m_floatStreams[1], NULL) * 0.6f - 0.3f;
		offset.m_x = second;
		offset.m_y = first;
		size = 0.25f;
	}
	particle->m_width = size;
	particle->m_height = size;
	const Vector3* position = GetExplosionBoulderPosition(m_object);
	particle->m_position.m_x = offset.m_x + position->m_x;
	particle->m_position.m_y = offset.m_y + position->m_y;
	particle->m_position.m_z = offset.m_z + position->m_z;
	particle->m_color = 0;
	particle->m_unk0x34 = 0.5f;
	particle->m_unk0x48 = 4;
	particle->m_velocity.m_x = 0.0f;
	particle->m_age = 0;
	particle->m_velocity.m_y = -(NextExplosionRandom() * 0.03f);
	particle->m_velocity.m_z = 0.0f;
	particle->m_alpha = RoundExplosionValue(NextExplosionRandom() * 127.0f + 128.0f);
	particle->m_frameCursor = 0;
	particle->m_frameStep = m_frameStep;
	SetParticleFrame(particle);
	return particle;
}

// Gives a trail sprite its texture frame: the whole texture for a falling
// trail; for a burning trail the cell of the 4x2 sheet under the sprite's
// cursor, shrinking the sprite from 1.5 by a sixtieth per update of age.
// STUB: LEGORACERS2 0x00472b70
void ExplosionBoulder::SetParticleFrame(void* p_record)
{
	ExplosionBoulderParticle* particle = (ExplosionBoulderParticle*) p_record;
	EffectSpriteFrame frame;
	frame.m_texture = m_texture;
	if (m_frameStep != 0) {
		LegoS32 cursor = particle->m_frameCursor;
		frame.m_uv[0][0] = ((cursor >> 16) & 3) * 0.25f;
		frame.m_uv[0][1] = 1.0f - (cursor >> 18) * 0.5f;
		frame.m_uv[1][0] = frame.m_uv[0][0] + 0.25f;
		frame.m_uv[1][1] = frame.m_uv[0][1] - 0.5f;
		particle->m_frame = frame;
		LegoFloat size = 1.5f - particle->m_age * (1.0f / 60.0f);
		particle->m_width = size;
		particle->m_height = size;
	}
	else {
		frame.m_uv[0][0] = 0.0f;
		frame.m_uv[0][1] = 1.0f;
		frame.m_uv[1][0] = 1.0f;
		frame.m_uv[1][1] = 0.0f;
		particle->m_frame = frame;
	}
}

// Shows or hides the boulder: clears or sets object flags 8, 4 and 2 and
// attaches or detaches its collision proxy. Clearing flag 8 also sets
// 0x2000000.
// STUB: LEGORACERS2 0x00472c80
void ExplosionBoulder::SetActive(LegoU32 p_active)
{
	GameObject* object = m_object;
	CollisionProxy* proxy = *(CollisionProxy**) ((LegoU8*) object + 0x60);
	if (p_active == 1) {
		if (object->m_flags & 8) {
			object->m_flags &= ~8;
			object->m_flags |= 0x2000000;
		}
		if (m_object->m_flags & 4) {
			m_object->m_flags &= ~4;
		}
		if (m_object->m_flags & 2) {
			m_object->m_flags &= ~2;
		}
		AttachCollisionProxy(proxy);
		*(LegoU32*) ((LegoU8*) m_object + 0x180) = 0;
		*(LegoU32*) ((LegoU8*) m_object + 0x184) = 0;
	}
	else {
		if ((object->m_flags & 8) != 8) {
			object->m_flags |= 8;
		}
		if ((m_object->m_flags & 4) != 4) {
			m_object->m_flags |= 4;
		}
		if ((m_object->m_flags & 2) != 2) {
			m_object->m_flags |= 2;
		}
		DetachCollisionProxy(proxy);
	}
}

// The boulder model object's draw slot. Passes the fade to the model binding
// and scales its projection size; a solid model is drawn at once (slot
// +0x34), a fading one is queued on the first sorted draw list with kind 5.
// Retail 0x00472d60 (object slot +0x30; inside the inventory entry at 0x00472c80).
void __fastcall DrawExplosionBoulderObject(GameObject* p_object, void*)
{
	if (p_object->IsVisible() != 1) {
		return;
	}
	GameObjectModelBinding* binding = (GameObjectModelBinding*) p_object->m_unk0x48;
	*(LegoFloat*) &binding->m_unk0xC0 = ExplosionBoulderFade(p_object);
	binding = (GameObjectModelBinding*) p_object->m_unk0x48;
	LegoFloat projectedSize = binding->m_unk0xB8;
	LegoFloat radius = *(LegoFloat*) &((ModelResource*) binding->m_model)->m_unk0x08;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	binding->m_unk0xBC =
		DecompThiscall(&renderer->m_scaleProjectionCoordinate, g_displayRenderer, radius, projectedSize);
	((GameObjectModelBinding*) p_object->m_unk0x48)->m_unk0xD4 = 0xffffffff;
	if (ExplosionBoulderFade(p_object) == 0.0f) {
		DecompThiscallVoid(&p_object->m_vtable->m_action0x34, p_object, 0);
		return;
	}
	LegoS32 sortKey = GetModelPointSortKey(g_displayRenderer, NULL, GetExplosionBoulderPosition(p_object));
	QueueExplosionDraw(5, p_object, sortKey);
}

// Object slot +0x34: draws the model through its binding.
// Retail 0x00472e20 (inside the inventory entry at 0x00472c80).
void __fastcall RefreshExplosionBoulderObjectModel(GameObject* p_object, void*, LegoU32)
{
	GameObjectModelBinding* binding = (GameObjectModelBinding*) p_object->m_unk0x48;
	ApplyLookupResourceState(binding->m_model, NULL, binding);
}

void __fastcall ExplosionFlashInitialize(void* p_object, void*)
{
	((ExplosionFlash*) p_object)->Initialize();
}

// Creates the hidden overlay sprite. Words 8 and 9 of the creation record are
// left as they were on the stack, as in other sprite callers.
// Retail 0x00472e30. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void ExplosionFlash::Initialize()
{
	LegoU32 parameters[21];
	parameters[0] = 0;
	parameters[1] = 0;
	parameters[2] = 0x3f800000;
	parameters[3] = 0x3f800000;
	parameters[4] = 0;
	parameters[5] = 0;
	parameters[6] = 0x3f800000;
	parameters[7] = 0x3f800000;
	parameters[10] = 0xffff8000;
	parameters[11] = 0xffffffff;
	parameters[12] = 0;
	parameters[13] = 0x3f800000;
	parameters[14] = 0x3f800000;
	parameters[15] = 0;
	parameters[16] = 0;
	parameters[17] = 3;
	parameters[18] = 0;
	parameters[19] = 3;
	parameters[20] = 0;
	m_sprite = g_globalOverlayManager.AllocateSprite(parameters);
	m_sprite->SetVisible(0);
}

// Retail 0x00472f70. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall ExplosionFlashReset(void* p_object, void*)
{
	((ExplosionFlash*) p_object)->m_sprite->SetVisible(0);
}

// Retail 0x004730d0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall ExplosionFlashShutdown(void* p_object, void*)
{
	((ExplosionFlash*) p_object)->m_sprite->Release();
}

// Fades the overlay: shows it at the current alpha and lowers the alpha by
// the step, or hides it and reports the element as finished.
// STUB: LEGORACERS2 0x00472f80
LegoU32 __fastcall ExplosionFlashUpdate(void* p_object, void*)
{
	ExplosionFlash* flash = (ExplosionFlash*) p_object;
	if (flash->m_alpha > 0.0f) {
		LegoFloat scaled = flash->m_alpha * 255.0f;
		flash->m_sprite->SetAlpha((LegoU8) (LegoS32) scaled);
		flash->m_sprite->SetVisible(1);
		flash->m_alpha -= flash->m_alphaStep;
		return 1;
	}
	flash->m_sprite->SetVisible(0);
	return 0;
}

// Update slot of pools 3 and 6: always reports the element as finished. The
// table slot is typed without a result; callers read it through
// EFFECT_UPDATE_SLOT.
// Retail 0x00473140. Not annotated: the linker folds this body with the shared
// zero-returning function at 0x00403910, and an annotation here takes that
// function's place in the report.
LegoU32 __fastcall ExplosionElement0x08UpdateResult(void*, void*)
{
	return 0;
}

// FUNCTION: LEGORACERS2 0x004731f0
EffectExplosions::EffectExplosions()
{
	m_active = NULL;
	m_pools[0].m_elements = NULL;
	m_pools[1].m_elements = NULL;
	m_pools[2].m_elements = NULL;
	m_pools[3].m_elements = NULL;
	m_pools[4].m_elements = NULL;
	m_pools[5].m_elements = NULL;
	m_pools[6].m_elements = NULL;
}

// Calls the reset slot of the first p_count elements of a pool.
// STUB: LEGORACERS2 0x00473210
void EffectExplosions::ResetPool(LegoS32 p_count, ExplosionPool* p_pool)
{
	for (LegoS32 index = 0; index < p_count; index++) {
		ExplosionElement* element = p_pool->Get(index);
		DecompThiscallVoid(&element->m_vtable->m_reset, element);
	}
}

static void InitializeExplosionPool(ExplosionPool* p_pool, void* p_elements, LegoS32 p_stride, LegoS32 p_count)
{
	p_pool->m_elements = p_elements;
	p_pool->m_stride = p_stride;
	p_pool->m_count = p_count;
	p_pool->m_used = 0;
	for (LegoS32 index = 0; index < p_pool->m_count; index++) {
		ExplosionElement* element = p_pool->Get(index);
		DecompThiscallVoid(&element->m_vtable->m_initialize, element);
	}
}

GameObject* __fastcall ConstructExplosionBoulderObject(GameObject*, void*, LegoU32, GameObjectTemplate*);

// First call: allocates the seven pools and sets every element up, loads the
// explosion textures, and creates the 32 boulder model objects with their
// sounds. Later calls reset every element and empty the active list instead.
// PS2 ExplosionManager::Initialise.
//
// Retail keeps the boulder template (0x00571d50), the sound name (0x00571cb8)
// and the sound path (0x00571cd0) as function-local statics behind guard byte
// 0x00571cac, and writes the pool set-up in line seven times. This draft is a
// behavioural reconstruction, not a match attempt.
// STUB: LEGORACERS2 0x00473250
void EffectExplosions::Initialize()
{
	m_unk0xcc = 0;
	if (m_active != NULL) {
		ResetPool(0x20, &m_pools[0]);
		ResetPool(8, &m_pools[1]);
		ResetPool(8, &m_pools[2]);
		ResetPool(0x10, &m_pools[3]);
		ResetPool(0x20, &m_pools[4]);
		ResetPool(1, &m_pools[5]);
		ResetPool(8, &m_pools[6]);

		// Release every active entry, each time moving the last one into the
		// first position.
		ExplosionActiveEntry* entry = m_active;
		ExplosionActiveEntry* end = m_active + m_activeCount;
		while (entry < end) {
			entry->m_element->m_inUse = 0;
			entry->m_pool->m_used--;
			if (entry < end - 1) {
				*entry = *(end - 1);
			}
			end--;
			m_activeCount--;
		}
		return;
	}

	static FoyerModelRenderTemplate boulderTemplate;
	static LegoBool32 boulderTemplateReady = FALSE;
	if (!boulderTemplateReady) {
		boulderTemplateReady = TRUE;
		boulderTemplate.m_base.m_flags = 2;
		boulderTemplate.m_base.m_first = CharBuffer24("Explosion Object");
		boulderTemplate.m_base.m_second = CharBuffer24(g_explosionEmptyName);
		boulderTemplate.m_physical.m_position.m_x = 0.0f;
		boulderTemplate.m_physical.m_position.m_y = 0.0f;
		boulderTemplate.m_physical.m_position.m_z = 0.0f;
		boulderTemplate.m_physical.m_orientation.m_x = 0.0f;
		boulderTemplate.m_physical.m_orientation.m_y = 0.0f;
		boulderTemplate.m_physical.m_orientation.m_z = 0.0f;
		boulderTemplate.m_physical.m_orientation.m_w = 1.0f;
		boulderTemplate.m_physical.m_contactFriction = 2.0f;
		boulderTemplate.m_physical.m_contactResponse = 0.8f;
		boulderTemplate.m_physical.m_propertyIndex = 0;
		boulderTemplate.m_physical.m_mass = 1000.0f;
		boulderTemplate.m_physical.m_inertia.m_x = 1.0f;
		boulderTemplate.m_physical.m_inertia.m_y = 1.0f;
		boulderTemplate.m_physical.m_inertia.m_z = 1.0f;
		CharBuffer128 modelPath("game data\\common\\effects\\explosions\\models\\rock.md2");
		memcpy(boulderTemplate.m_path, modelPath.m_data, sizeof(boulderTemplate.m_path));
		boulderTemplate.m_childFlags &= ~1;
		boulderTemplate.m_childFlags &= ~2;
		boulderTemplate.m_childFlags &= 3;
	}

	m_activeCount = 0;
	m_activeCapacity = 0x69;
	m_active = (ExplosionActiveEntry*) AllocateHeapMemory(0x69 * sizeof(ExplosionActiveEntry));

	LegoS32 index;
	ExplosionElement0x30* tiny = (ExplosionElement0x30*) AllocateHeapMemory(0x20 * sizeof(ExplosionElement0x30));
	if (tiny != NULL) {
		for (index = 0; index < 0x20; index++) {
			new (&tiny[index]) ExplosionElement;
			tiny[index].m_vtable = &g_explosionElement0x30Dispatch;
		}
	}
	InitializeExplosionPool(&m_pools[0], tiny, sizeof(ExplosionElement0x30), 0x20);

	ExplosionParticleBurst* bursts = (ExplosionParticleBurst*) AllocateHeapMemory(8 * sizeof(ExplosionParticleBurst));
	if (bursts != NULL) {
		for (index = 0; index < 8; index++) {
			new (&bursts[index]) ExplosionElement;
			bursts[index].m_vtable = &g_explosionParticleBurstDispatch;
		}
	}
	InitializeExplosionPool(&m_pools[1], bursts, sizeof(ExplosionParticleBurst), 8);

	ExplosionQuadSet* quadSets = (ExplosionQuadSet*) AllocateHeapMemory(8 * sizeof(ExplosionQuadSet));
	if (quadSets != NULL) {
		for (index = 0; index < 8; index++) {
			new (&quadSets[index]) ExplosionQuadSet;
		}
	}
	InitializeExplosionPool(&m_pools[2], quadSets, sizeof(ExplosionQuadSet), 8);

	ExplosionElement* plain = (ExplosionElement*) AllocateHeapMemory(0x10 * sizeof(ExplosionElement));
	if (plain != NULL) {
		for (index = 0; index < 0x10; index++) {
			new (&plain[index]) ExplosionElement;
			plain[index].m_vtable = &g_explosionElement0x08Dispatch;
		}
	}
	InitializeExplosionPool(&m_pools[3], plain, sizeof(ExplosionElement), 0x10);

	ExplosionBoulder* boulders = (ExplosionBoulder*) AllocateHeapMemory(0x20 * sizeof(ExplosionBoulder));
	if (boulders != NULL) {
		for (index = 0; index < 0x20; index++) {
			new (&boulders[index]) ExplosionBoulder;
		}
	}
	InitializeExplosionPool(&m_pools[4], boulders, sizeof(ExplosionBoulder), 0x20);

	ExplosionFlash* flash = (ExplosionFlash*) AllocateHeapMemory(sizeof(ExplosionFlash));
	if (flash != NULL) {
		new (flash) ExplosionElement;
		flash->m_vtable = &g_explosionFlashDispatch;
	}
	InitializeExplosionPool(&m_pools[5], flash, sizeof(ExplosionFlash), 1);

	plain = (ExplosionElement*) AllocateHeapMemory(8 * sizeof(ExplosionElement));
	if (plain != NULL) {
		for (index = 0; index < 8; index++) {
			new (&plain[index]) ExplosionElement;
			plain[index].m_vtable = &g_explosionElement0x08Dispatch;
		}
	}
	InitializeExplosionPool(&m_pools[6], plain, sizeof(ExplosionElement), 8);

	m_explosionTexture =
		g_displayRenderer->CreateTextureResource("game data\\common\\textures\\explosion2\\combined.tga", 0, -1, 1, 1);
	m_fireballTexture = g_displayRenderer->CreateTextureResource(
		"game data\\common\\effects\\common\\textures\\fireball\\combined.tga",
		0,
		-1,
		1,
		1
	);
	m_snowflakeTexture =
		g_displayRenderer->CreateTextureResource("game data\\arctic\\textures\\snowflakes\\snowflake2.tga", 0, -1, 1, 1);
	for (LegoS32 ring = 1; ring <= 0x10; ring++) {
		LegoChar path[128];
		sprintf(path, "game data\\common\\effects\\explosions\\textures\\ring%02d.tga", ring);
		m_ringTextures[ring - 1] = g_displayRenderer->CreateTextureResource(path, 0, -1, 1, 1);
	}

	static CharBuffer24 soundName("Lava Fire");
	static CharBuffer128 soundPath("Game Data\\sounds\\common\\lavashot.vag");
	AudioService* audio = GetAudioService(1);
	for (index = 0; index < 0x20; index++) {
		ExplosionBoulder* boulder = (ExplosionBoulder*) m_pools[4].Get(index);
		sprintf(boulderTemplate.m_base.m_first.m_data, "Explosion Boulder %d", index);
		GameObject* object = (GameObject*) AllocateHeapMemory(0x188);
		if (object != NULL) {
			object = ConstructExplosionBoulderObject(object, NULL, 0x800, &boulderTemplate.m_base);
		}
		boulder->m_object = object;
		DecompThiscallVoid(&object->m_vtable->m_initialize, object);
		boulder->m_object->m_flags |= 0x400000;
		boulder->SetActive(0);

		AudioSourceTemplate source;
		source.m_ownerName = boulderTemplate.m_base.m_first;
		source.m_sourceName = soundName;
		source.m_path = soundPath;
		source.m_flags[1] = 1;
		source.m_flags[2] = 1;
		source.m_gain[0] = 1.0f;
		source.m_gain[1] = 1.0f;
		source.m_gain[2] = 1.0f;
		source.m_flags[0] = 0;
		source.m_flags[3] = 5;
		source.m_falloff = 30.0f;
		source.m_range = 150.0f;
		for (LegoS32 value = 0; value < 11; value++) {
			source.m_values[value] = 0;
		}
		source.m_empty = CharBuffer24("Empty");
		DecompThiscallVoid(
			&audio->m_vtable->m_addSource,
			audio,
			(const LegoU32*) &source,
			(LegoU32) boulder->m_object,
			0
		);
		AudioSourceRecord* sound =
			DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) boulder->m_object, (LPCSTR) soundName.m_data);
		boulder->m_sound = sound;
		DecompThiscallVoid(&sound->m_vtable->m_setFlagsHigh, sound, 0x180);
		sound = boulder->m_sound;
		DecompThiscallVoid(&sound->m_vtable->m_setFalloff, sound, 0x43160000, 250.0f);
	}

	GameObject* first = (m_pools[4].m_count > 0) ? ((ExplosionBoulder*) m_pools[4].m_elements)->m_object : NULL;
	m_unk0xc8 = *(void**) ((LegoU8*) first->m_unk0x48 + 8);
}

// STUB: LEGORACERS2 0x00473aa0
ExplosionElement::ExplosionElement()
{
	m_inUse = 0;
	m_vtable = &g_explosionElementBaseDispatch;
}

// The boulder's 0x188-byte model object: a foyer model object with its own
// two tables.
// STUB: LEGORACERS2 0x00473ab0
GameObject* __fastcall ConstructExplosionBoulderObject(
	GameObject* p_object,
	void*,
	LegoU32 p_type,
	GameObjectTemplate* p_template
)
{
	ConstructFoyerModelRenderObject(p_object, NULL, p_type, p_template);
	p_object->m_vtable = &g_explosionBoulderObjectDispatch.m_object;
	*(const void**) ((LegoU8*) p_object + 0x58) = &g_explosionBoulderLifecycleDispatch;
	return p_object;
}

// Physical-state slot +0x3c, called for each contact: when the other body is
// not active (it does not move), marks the boulder as landed.
// STUB: LEGORACERS2 0x00473ae0
void __fastcall OnExplosionBoulderContact(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact, LegoU32)
{
	GameObject* object = (GameObject*) ((LegoU8*) p_state - 0x58);
	GameLifecycleComponent* other = p_contact->m_first;
	if (other == object->m_lifecycle0x54) {
		other = p_contact->m_second;
	}
	if (!DecompThiscall(&other->m_vtable->m_isActive, other, 0)) {
		ExplosionBoulderLanded(object) = 1;
	}
}

// FUNCTION: LEGORACERS2 0x00473b30
ExplosionElement* ExplosionPool::Get(LegoS32 p_index)
{
	if (p_index >= m_count) {
		return NULL;
	}
	return (ExplosionElement*) ((LegoU8*) m_elements + m_stride * p_index);
}

// Retail also runs the corners' empty constructor through the compiler's array
// constructor helper (0x00401020).
// STUB: LEGORACERS2 0x00473b80
ExplosionQuadSet::ExplosionQuadSet()
{
	for (LegoS32 index = 0; index < 0x18; index++) {
		m_quads[index].m_unk0x00 = 2;
		m_quads[index].m_unk0x08 = 0;
	}
	m_vtable = &g_explosionQuadSetDispatch;
}

// STUB: LEGORACERS2 0x00473be0
ExplosionBoulder::ExplosionBoulder()
{
	m_inUse = 0;
	m_vtable = &g_explosionBoulderDispatch;
}

// Updates every active element and releases the ones that report they are
// finished, each time moving the last entry into the freed position.
// STUB: LEGORACERS2 0x00473bf0
LegoU32 EffectExplosions::Update()
{
	ExplosionActiveEntry* entry = m_active;
	ExplosionActiveEntry* end = m_active + m_activeCount;
	while (entry < end) {
		ExplosionElement* element = entry->m_element;
		if (DecompThiscall(EFFECT_UPDATE_SLOT(&element->m_vtable->m_update), element) == 0) {
			entry->m_element->m_inUse = 0;
			entry->m_pool->m_used--;
			if (entry < end - 1) {
				*entry = *(end - 1);
			}
			end--;
			m_activeCount--;
		}
		else {
			entry++;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x00473c60
void EffectExplosions::Draw()
{
	ExplosionActiveEntry* entry = m_active;
	ExplosionActiveEntry* end = m_active + m_activeCount;
	for (; entry < end; entry++) {
		ExplosionElement* element = entry->m_element;
		DecompThiscallVoid(&element->m_vtable->m_draw, element);
	}
}

// Releases the boulder sounds and model objects, the textures, every pool and
// the active list.
// STUB: LEGORACERS2 0x00473c80
void EffectExplosions::Shutdown()
{
	AudioService* audio = GetAudioService(1);
	LegoS32 index;
	for (index = 0x1f; index >= 0; index--) {
		ExplosionBoulder* boulder = (ExplosionBoulder*) m_pools[4].Get(index);
		DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, boulder->m_sound);
		*(void**) ((LegoU8*) boulder->m_object->m_unk0x48 + 8) = m_unk0xc8;
		GameObject* object = boulder->m_object;
		DecompThiscallVoid(&object->m_vtable->m_remove, object);
		object = boulder->m_object;
		if (object != NULL) {
			DecompThiscall(&object->m_vtable->m_destroy, object, 1);
		}
		boulder->m_object = NULL;
	}
	for (index = 0xf; index >= 0; index--) {
		g_displayRenderer->ReleaseTextureResourceReference(m_ringTextures[index], 1);
	}
	g_displayRenderer->ReleaseTextureResourceReference(m_snowflakeTexture, 1);
	g_displayRenderer->ReleaseTextureResourceReference(m_fireballTexture, 1);
	g_displayRenderer->ReleaseTextureResourceReference(m_explosionTexture, 1);
	for (index = 6; index >= 0; index--) {
		m_pools[index].Shutdown();
	}
	if (m_active != NULL) {
		FreeHeapMemory(m_active);
		m_active = NULL;
	}
	m_unk0xcc = 0;
}

// Shuts every element down, last first, and frees the pool's storage.
// STUB: LEGORACERS2 0x00473ec0
void ExplosionPool::Shutdown()
{
	if (m_elements != NULL) {
		for (LegoS32 index = m_count - 1; index >= 0; index--) {
			ExplosionElement* element = Get(index);
			DecompThiscallVoid(&element->m_vtable->m_shutdown, element);
		}
		FreeHeapMemory(m_elements);
		m_elements = NULL;
	}
}

// Takes the first free element of a pool and adds it to the active list.
// Returns NULL when the active list or the pool is full. Retail does not
// count the element as used in the pool (m_used), although releasing one
// lowers that count. The inventory lists the part after the first test as
// its own entry (0x00473f0f).
// STUB: LEGORACERS2 0x00473f00
ExplosionElement* EffectExplosions::AcquireElement(ExplosionPool* p_pool)
{
	if (m_activeCount == m_activeCapacity) {
		return NULL;
	}
	if (p_pool->m_used == p_pool->m_count) {
		return NULL;
	}
	ExplosionElement* element = (ExplosionElement*) p_pool->m_elements;
	LegoS32 index;
	for (index = 0; index < p_pool->m_count; index++) {
		if (element->m_inUse == 0) {
			break;
		}
		element = (ExplosionElement*) ((LegoU8*) element + p_pool->m_stride);
	}
	if (index >= p_pool->m_count) {
		return NULL;
	}
	element->m_inUse = 1;
	if (element != NULL) {
		m_active[m_activeCount].m_pool = p_pool;
		m_active[m_activeCount].m_element = element;
		m_activeCount++;
	}
	return element;
}

// Throws a burning boulder (fireball texture sheet of eight rows at 100 ms
// per cell) from p_position. p_model replaces the boulder's model; NULL uses
// the default rock. Nothing happens while the game's random state is off.
// STUB: LEGORACERS2 0x00474170
void EffectExplosions::LaunchBoulder(const Vector3* p_position, LegoFloat p_speed, LegoFloat p_pitchSpread, void* p_model)
{
	if (GetGameRandomState()->m_unk0x48 == 0) {
		return;
	}
	if (p_model == NULL) {
		p_model = m_unk0xc8;
	}
	ExplosionBoulder* boulder = (ExplosionBoulder*) AcquireElement(&m_pools[4]);
	if (boulder != NULL) {
		boulder->Launch(p_position, p_model, 100.0f, 8, m_fireballTexture, p_speed, p_pitchSpread);
	}
}
