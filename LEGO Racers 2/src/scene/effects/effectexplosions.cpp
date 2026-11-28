#include "scene/effects/effectexplosions.h"

#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisionservice.h"
#include "physics/dynamics/physicallifecycle.h"
#include "render/buffers/rendererbuffer.h"
#include "render/core/renderer.h"
#include "render/models/modelrendering.h"
#include "scene/effects/effectsystems.h"
#include "scene/objects/foyermodelrender.h"
#include "scene/scripts/foyerscenecirclepool.h"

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
// Unfinished boundaries; see controllerdeferred.cpp.
void __fastcall UnfinishedExplosionElementSlot(void*, void*);           // any unrecovered element slot
void __fastcall DrawExplosionBoulderObject(GameObject*, void*);         // 472d60
void __fastcall ExplosionBoulderObjectSlot0x34(GameObject*, void*, LegoU32); // 472e20
void __cdecl ExplosionBoulderLifecycleSlot0x3c();                       // 473ae0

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
	&UnfinishedExplosionElementSlot,
	&UnfinishedExplosionElementSlot,
	&UnfinishedExplosionElementSlot,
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
		g_explosionBoulderObjectDispatch.m_object.m_action0x34 = &ExplosionBoulderObjectSlot0x34;
		g_explosionBoulderLifecycleDispatch = g_foyerModelLifecycleDispatch;
		g_explosionBoulderLifecycleDispatch.m_slots[0x3c / 4] = &ExplosionBoulderLifecycleSlot0x3c;
	}
};
static ExplosionBoulderDispatchStartup g_explosionBoulderDispatchStartup;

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
