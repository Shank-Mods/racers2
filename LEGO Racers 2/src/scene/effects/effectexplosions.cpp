#include "scene/effects/effectexplosions.h"

#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/session/gamecontrollersession.h"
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
#include "scene/terrain/terrain.h"
#include "math/floatround.h"

#include <math.h>
#include <new.h>
#include <stdio.h>
#include <string.h>

// Retail passes the writable empty string at 0x00553888; its extent is unknown.
static LegoChar g_explosionEmptyName[8] = "";

void __fastcall FUN_00471180(void*, void*); // pool 0 slot 0: clears +0x08
void __fastcall ExplosionParticleBurstInitialize(void*, void*);
void __fastcall ExplosionRingInitialize(void*, void*);
void __fastcall ExplosionBoulderInitialize(void*, void*);
void __fastcall ExplosionFlashInitialize(void*, void*);
void __fastcall ExplosionSpriteReset(void*, void*);
void __fastcall ExplosionParticleBurstReset(void*, void*);
LegoU32 __fastcall ExplosionParticleBurstUpdate(void*, void*);
void __fastcall ExplosionParticleBurstDraw(void*, void*);
void __fastcall ExplosionParticleBurstRender(void*, void*, LegoU32);
void __fastcall ExplosionElementShutdownByReset(void*, void*);
LegoU32 __fastcall ExplosionRingUpdate(void*, void*);
void __fastcall ExplosionRingDraw(void*, void*);
void __fastcall ExplosionBoulderReset(void*, void*);
void __fastcall ExplosionBoulderShutdown(void*, void*);
void __fastcall ExplosionFlashReset(void*, void*);
void __fastcall ExplosionFlashShutdown(void*, void*);
LegoU32 __fastcall ExplosionFlashUpdate(void*, void*);
void __fastcall ExplosionFlashDraw(void*, void*);
void __fastcall ExplosionSpriteDraw(void*, void*);
LegoU32 __fastcall ExplosionSpriteUpdate(void*, void*);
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
// GLOBAL: LEGORACERS2 0x00532db0
static const ExplosionElementDispatch g_explosionElementBaseDispatch = {
	&UnfinishedExplosionElementSlot,
	&UnfinishedExplosionElementSlot,
	&UnfinishedExplosionElementSlot,
	EXPLOSION_ONE_ARGUMENT_NOOP,
	&UnfinishedExplosionElementSlot,
	&ExplosionElementNoOp
};
// GLOBAL: LEGORACERS2 0x00532de0
static const ExplosionElementDispatch g_explosionSpriteDispatch = {
	&FUN_00471180,
	(ExplosionElementSlot) &ExplosionSpriteUpdate,
	&ExplosionSpriteDraw,
	EXPLOSION_ONE_ARGUMENT_NOOP,
	&ExplosionElementShutdownByReset,
	&ExplosionSpriteReset
};
// GLOBAL: LEGORACERS2 0x00532dc8
static const ExplosionElementDispatch g_explosionParticleBurstDispatch = {
	&ExplosionParticleBurstInitialize,
	(ExplosionElementSlot) &ExplosionParticleBurstUpdate,
	&ExplosionParticleBurstDraw,
	(ExplosionElementSlot) &ExplosionParticleBurstRender,
	&ExplosionElementShutdownByReset,
	&ExplosionParticleBurstReset
};
static const ExplosionElementDispatch g_explosionRingDispatch = {
	&ExplosionRingInitialize,
	(ExplosionElementSlot) &ExplosionRingUpdate,
	&ExplosionRingDraw,
	EXPLOSION_ONE_ARGUMENT_NOOP,
	&ExplosionElementNoOp,
	&ExplosionElementNoOp
};
// Pools 3 and 6 share their five targets; only slot +0x04 has code.
// GLOBAL: LEGORACERS2 0x00532d68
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
// GLOBAL: LEGORACERS2 0x00532d80
static const ExplosionElementDispatch g_explosionFlashDispatch = {
	&ExplosionFlashInitialize,
	(ExplosionElementSlot) &ExplosionFlashUpdate,
	&ExplosionFlashDraw,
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
// GLOBAL: LEGORACERS2 0x00532e48
		g_explosionBoulderObjectDispatch = g_foyerModelRenderDispatch;
		g_explosionBoulderObjectDispatch.m_object.m_action0x30 = &DrawExplosionBoulderObject;
		g_explosionBoulderObjectDispatch.m_object.m_action0x34 = &RefreshExplosionBoulderObjectModel;
// GLOBAL: LEGORACERS2 0x00532df8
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
static inline LegoS32 RoundExplosionValue(LegoFloat p_value)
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

// A colour level as retail clamps it after rounding: negative values become
// 0 and values above 255 become 255.
static inline LegoU32 ClampExplosionLevel(LegoS32 p_level)
{
	if ((p_level & 0x80000000) != 0) {
		return 0;
	}
	if ((LegoU32) p_level > 0xff) {
		return 0xff;
	}
	return (LegoU32) p_level;
}

// Whether a sphere around p_center is inside every view plane of the current
// camera. p_limit is minus the sphere's radius.
static inline LegoBool32 IsExplosionSphereInView(const Vector3* p_center, LegoFloat p_limit)
{
	LegoU8* camera = (LegoU8*) g_unk0x00679ef0;
	LegoU8* end = *(LegoU8**) (camera + 0x300);
	for (LegoU8* normal = camera + 0x270; normal < end; normal += 0x0c) {
		const LegoFloat* direction = (const LegoFloat*) normal;
		const LegoFloat* point = (const LegoFloat*) (normal + 0x48);
		LegoFloat distance = (p_center->m_x - point[0]) * direction[0];
		distance += (p_center->m_y - point[1]) * direction[1];
		distance += (p_center->m_z - point[2]) * direction[2];
		if (!(distance > p_limit)) {
			return FALSE;
		}
	}
	return TRUE;
}

// The current camera's position (its transform's slot +0x14).
static inline const Vector3* GetExplosionCameraPosition()
{
	void* transform = (LegoU8*) g_unk0x00679ef0 + 0x58;
	typedef const Vector3*(__fastcall * GetPosition)(void*, void*);
	return (*(GetPosition**) transform)[0x14 / 4](transform, NULL);
}

// A whole-texture sprite frame.
static inline EffectSpriteFrame WholeExplosionFrame(LegoS32 p_texture)
{
	EffectSpriteFrame frame;
	frame.m_texture = p_texture;
	frame.m_uv[0][0] = 0.0f;
	frame.m_uv[0][1] = 1.0f;
	frame.m_uv[1][0] = 1.0f;
	frame.m_uv[1][1] = 0.0f;
	return frame;
}

static inline Vector3* ExplosionCornerPosition(ExplosionQuadCorner* p_corner)
{
	return (Vector3*) p_corner->m_unk0x00;
}

void __fastcall ExplosionParticleBurstInitialize(void* p_object, void*)
{
	((ExplosionParticleBurst*) p_object)->Initialize();
}

// FUNCTION: LEGORACERS2 0x00471190
void __fastcall ExplosionSpriteReset(void* p_object, void*)
{
	ExplosionSprite* element = (ExplosionSprite*) p_object;
	g_foyerSceneCirclePool.FreeRecord(element->m_record);
	element->m_record = NULL;
}

// Ages the sprite, frees its particle record when the lifetime is reached,
// and otherwise advances the animation cursor and writes the matching cell of
// the 4x4 texture sheet into the record's frame.
// Retail 0x004711b0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 __fastcall ExplosionSpriteUpdate(void* p_object, void*)
{
	ExplosionSprite* element = (ExplosionSprite*) p_object;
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
// FUNCTION: LEGORACERS2 0x00471280
void __fastcall ExplosionSpriteDraw(void* p_object, void*)
{
	ExplosionSprite* element = (ExplosionSprite*) p_object;
	if (element->m_record != NULL) {
		LegoS32 sortKey = DecompThiscallFunction(&GetModelPointSortKey, g_displayRenderer, &element->m_position);
		RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
		typedef void(__fastcall* Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
		DecompThiscallVoid((const Insert*) queue->m_vtable, queue, 2, 0, (LegoU32) element->m_record, sortKey);
	}
}

// Starts the sprite at p_position: p_frameCount cells of the texture sheet,
// p_frameTime milliseconds each, played once at size 5. The record starts
// white with the whole texture; the update run at the end picks the first
// cell.
// STUB: LEGORACERS2 0x004712c0
void ExplosionSprite::Start(const Vector3* p_position, LegoFloat p_frameTime, LegoS32 p_frameCount, LegoS32 p_texture)
{
	m_age = 0;
	m_position = *p_position;
	m_lifetime = RoundExplosionValue(
		(LegoFloat) p_frameCount * p_frameTime * 0.001f * (LegoFloat) (LegoS32) g_simulationFrameRate
	);
	m_cursor = 0;
	if (p_frameTime > 0.0f) {
		m_cursorStep = RoundExplosionValue(g_simulationStepMilliseconds / p_frameTime * 65536.0f);
	}
	else {
		m_cursorStep = 0;
	}
	m_cursorLimit = p_frameCount << 16;
	m_texture = p_texture;
	EffectParticle* record = (EffectParticle*) g_foyerSceneCirclePool.AllocateRecord();
	m_record = record;
	if (record == NULL) {
		return;
	}
	record->m_width = 5.0f;
	record->m_height = 5.0f;
	record->m_unk0x34 = 2.0f;
	// Retail rounds 255.0 and stores the result in all four colour bytes.
	record->m_color = 0xffffffff;
	record->m_position = m_position;
	record->m_frame = WholeExplosionFrame(-1);
	record->m_unk0x48 = 4;
	record->m_velocity.m_x = 0.0f;
	record->m_velocity.m_y = 0.0f;
	record->m_velocity.m_z = 0.0f;
	*(LegoFloat*) record->m_unk0x44 = -0.005f;
	DecompThiscall(EFFECT_UPDATE_SLOT(&m_vtable->m_update), this);
}

// STUB: LEGORACERS2 0x00471450
void ExplosionParticleBurst::Initialize()
{
	for (LegoS32 index = 0; index < m_count; index++) {
		m_records[index] = NULL;
	}
	m_count = 0;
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

// Ages the burst. At its lifetime it frees every spark and reports itself
// finished; otherwise each spark moves by its velocity, which then loses 1%
// and is pulled down by 0.0005, and the twinkle advances.
// STUB: LEGORACERS2 0x004714d0
LegoU32 __fastcall ExplosionParticleBurstUpdate(void* p_object, void*)
{
	ExplosionParticleBurst* burst = (ExplosionParticleBurst*) p_object;
	burst->m_age = burst->m_age + 1.0f;
	void** record = burst->m_records;
	LegoS32 index;
	if (!(burst->m_age < burst->m_lifetime)) {
		for (index = 0; index < burst->m_count; index++, record++) {
			g_foyerSceneCirclePool.FreeRecord(*record);
			*record = NULL;
		}
		burst->m_count = 0;
		return 0;
	}
	for (index = 0; index < burst->m_count; index++, record++) {
		EffectParticle* spark = (EffectParticle*) *record;
		spark->m_position.m_x = spark->m_position.m_x + spark->m_velocity.m_x;
		spark->m_position.m_y = spark->m_velocity.m_y + spark->m_position.m_y;
		spark->m_position.m_z = spark->m_velocity.m_z + spark->m_position.m_z;
		spark->m_velocity.m_x *= 0.99f;
		spark->m_velocity.m_y *= 0.99f;
		spark->m_velocity.m_z *= 0.99f;
		spark->m_velocity.m_y -= 0.0005f;
	}
	burst->m_phase = burst->m_phaseStep + burst->m_phase;
	return 1;
}

// Queues the burst on the first sorted draw list (kind 4, keyed by its
// centre) when a sphere round the centre reaching past the first spark by
// that spark's size is inside every view plane. The list later calls slot
// +0x0c.
// Retail 0x004715d0 (slot +0x08; inside the inventory entry at 0x004714d0).
void __fastcall ExplosionParticleBurstDraw(void* p_object, void*)
{
	ExplosionParticleBurst* burst = (ExplosionParticleBurst*) p_object;
	if (burst->m_count <= 0) {
		return;
	}
	const Vector3* center = &burst->m_center;
	const EffectParticle* first = (const EffectParticle*) burst->m_records[0];
	LegoFloat dx = center->m_x - first->m_position.m_x;
	LegoFloat dy = center->m_y - first->m_position.m_y;
	LegoFloat dz = center->m_z - first->m_position.m_z;
	LegoFloat size = first->m_height < first->m_width ? first->m_width : first->m_height;
	LegoFloat limit = -((LegoFloat) sqrt(dz * dz + dy * dy + dx * dx) + size);
	if (!IsExplosionSphereInView(center, limit)) {
		return;
	}
	LegoS32 sortKey = GetModelPointSortKey(g_displayRenderer, NULL, center);
	QueueExplosionDraw(4, burst, sortKey);
}

// Draws the sparks as one sprite batch between texture operations 5 and 6,
// using the first spark's settings. Spark i takes the colour of twinkle phase
// i & 15: the sixteen phases are spread evenly round a sine wave. The twinkle
// fades in over the first quarter of the burst's life (from a steady full
// brightness) and out over the last 35%.
// STUB: LEGORACERS2 0x004716e0
void __fastcall ExplosionParticleBurstRender(void* p_object, void*, LegoU32)
{
	ExplosionParticleBurst* burst = (ExplosionParticleBurst*) p_object;
	LegoFloat twinkle;
	LegoFloat steady;
	LegoFloat phase = burst->m_phase;
	LegoFloat fadeInEnd = burst->m_lifetime * 0.25f;
	if (burst->m_age < fadeInEnd) {
		twinkle = burst->m_age / fadeInEnd;
		steady = 1.0f - twinkle;
	}
	else {
		LegoFloat fadeOutStart = burst->m_lifetime * 0.65f;
		if (burst->m_age < fadeOutStart) {
			// Retail multiplies 0 by a local it never set here.
			twinkle = 1.0f;
			steady = 0.0f;
		}
		else {
			twinkle = 1.0f - (burst->m_age - fadeOutStart) / (burst->m_lifetime * 0.35f);
			steady = 0.0f;
		}
	}

	LegoU32 colors[16];
	LegoU32* color = colors;
	for (LegoS32 count = 16; count != 0; count--, color++) {
		LegoFloat level = (((LegoFloat) sin(phase) * 0.5f + 0.5f) * twinkle + steady) * 255.0f;
		*color = ScaleEffectColor(burst->m_color, ClampExplosionLevel(RoundExplosionValue(level)));
		phase += (3.14159274f + 3.14159274f) * 0.0625f;
	}

	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 5);
	// Retail reads the first spark without checking the count; the draw slot
	// only queues a burst that has sparks.
	EffectParticle* first = (EffectParticle*) burst->m_records[0];
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(
		&renderer->m_beginSpriteBatch,
		g_displayRenderer,
		first->m_frame.m_texture,
		first->m_unk0x48,
		first->m_width,
		first->m_unk0x34
	);
	void** record = burst->m_records;
	for (LegoS32 index = 0; index < burst->m_count; index++, record++) {
		EffectParticle* spark = (EffectParticle*) *record;
		spark->m_color = colors[index & 0xf];
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		DecompThiscallVoid(&renderer->m_drawSpriteGeometry, g_displayRenderer, (RendererSpriteRecord*) *record);
	}
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 6);
}

// Shutdown slot of pools 0 and 1: runs the element's reset slot.
// Retail 0x004718c0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall ExplosionElementShutdownByReset(void* p_object, void*)
{
	ExplosionElement* element = (ExplosionElement*) p_object;
	DecompThiscallVoid(&element->m_vtable->m_reset, element);
}

// Throws p_count sparks (fewer below render detail 8, at most 1000) from
// p_position, each in a random direction at p_speed plus a random push of up
// to a fifth of p_speed on each axis, sized p_size / 4. The burst lives
// p_lifetime updates; the update runs once at the end.
// STUB: LEGORACERS2 0x004718d0
void ExplosionParticleBurst::Start(
	const Vector3* p_position,
	LegoFloat p_speed,
	LegoFloat p_lifetime,
	LegoS32 p_texture,
	LegoS32 p_count,
	LegoU32 p_color,
	LegoFloat p_size
)
{
	LegoFloat jitter = p_speed * 0.2f;
	m_center = *p_position;
	LegoFloat size = p_size * 0.25f;
	m_color = p_color;
	m_lifetime = p_lifetime;
	((LegoU8*) &m_color)[3] = 0xff;
	m_age = 0.0f;
	m_phase = 0.0f;
	m_phaseStep = 3.14159274f * 4.0f * g_simulationStepSeconds;
	LegoS32 detail = g_displayRenderer->m_unk0x4d0;
	if (detail < 8) {
		p_count = RoundExplosionValue((1.0f - (LegoFloat) (8 - detail) * 0.09f) * (LegoFloat) p_count);
	}
	if (p_count > 1000) {
		p_count = 1000;
	}

	LegoS32 index = 0;
	void** slot = m_records;
	for (; index < p_count; index++, slot++) {
		EffectParticle* spark = (EffectParticle*) g_foyerSceneCirclePool.AllocateRecord();
		*slot = spark;
		if (spark == NULL) {
			break;
		}
		GameRandomState* random = GetGameRandomState();
		LegoFloat pushY = DecompThiscallFunction(&GetFoyerSceneRandomUnit, &GetGameRandomState()->m_floatStreams[1]) * jitter;
		LegoFloat pushX = DecompThiscallFunction(&GetFoyerSceneRandomUnit, &GetGameRandomState()->m_floatStreams[1]) * jitter;
		LegoFloat pushZ = DecompThiscallFunction(&GetFoyerSceneRandomUnit, &random->m_floatStreams[1]) * jitter;
		spark->m_width = size;
		spark->m_height = size;
		spark->m_unk0x34 = 0.05f;
		spark->m_position = m_center;
		spark->m_frame = WholeExplosionFrame(p_texture);
		spark->m_unk0x48 = 4;
		LegoFloat heading = NextExplosionRandom() * (3.14159274f + 3.14159274f);
		LegoFloat pitch = NextExplosionRandom() * (3.14159274f + 3.14159274f);
		LegoFloat sinPitch = (LegoFloat) sin(pitch);
		spark->m_velocity.m_x = pushX + (LegoFloat) sin(heading) * sinPitch * p_speed;
		spark->m_velocity.m_y = pushY + -((LegoFloat) cos(pitch) * p_speed);
		spark->m_velocity.m_z = pushZ + (LegoFloat) cos(heading) * sinPitch * p_speed;
	}
	m_count = index;
	DecompThiscall(EFFECT_UPDATE_SLOT(&m_vtable->m_update), this);
}

void __fastcall ExplosionRingInitialize(void* p_object, void*)
{
	((ExplosionRing*) p_object)->Initialize();
}

// Gives every quad the corner coordinates (0,0), (1,0), (0,1), (1,1).
// Retail 0x00471b80. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void ExplosionRing::Initialize()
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

// Grows the ring and advances its texture animation. Returns 0 (finished)
// once the inner edge reaches the maximum radius.
// Retail 0x00471bc0 (slot +0x04; inside the inventory entry at 0x004718d0).
LegoU32 __fastcall ExplosionRingUpdate(void* p_object, void*)
{
	ExplosionRing* ring = (ExplosionRing*) p_object;
	ring->m_radius = ring->m_growth + ring->m_radius;
	ring->m_cursor += ring->m_cursorStep;
	ring->m_time = ring->m_timeStep + ring->m_time;
	if (ring->m_cursor >= ring->m_cursorLimit) {
		ring->m_cursor -= ring->m_cursorLimit;
	}
	return ring->m_radius < ring->m_maxRadius ? 1 : 0;
}

// Lays 25 spokes round the centre in the horizontal plane (an inner and an
// outer point each; the last spoke repeats the first) and queues the 24 quads
// between them one by one (kind 3), each keyed by its first corner. Outer
// corners take the outer colour and inner corners the inner one, both faded
// once the ring has passed half its maximum radius.
// STUB: LEGORACERS2 0x00471c30
void __fastcall ExplosionRingDraw(void* p_object, void*)
{
	ExplosionRing* ring = (ExplosionRing*) p_object;
	LegoFloat angleStep = (3.14159274f + 3.14159274f) * (1.0f / 24.0f);
	LegoS32 texture = ring->m_textures[ring->m_cursor >> 16];
	LegoFloat outerRadius = ring->m_width + ring->m_radius;
	LegoFloat fadeStart = ring->m_maxRadius * 0.5f;
	if (ring->m_follow != NULL) {
		ring->m_center = *ring->m_follow;
	}

	Vector3 points[25 * 2]; // inner and outer point of each spoke
	Vector3* point = points;
	LegoFloat angle = 0.0f;
	for (LegoS32 spoke = 25; spoke != 0; spoke--) {
		LegoFloat sine = (LegoFloat) sin(angle);
		LegoFloat cosine = (LegoFloat) cos(angle);
		point[0] = ring->m_center;
		point[1] = ring->m_center;
		point[0].m_x += sine * ring->m_radius;
		point[0].m_z += cosine * ring->m_radius;
		point[1].m_x += sine * outerRadius;
		point[1].m_z += cosine * outerRadius;
		point += 2;
		angle += angleStep;
	}

	LegoFloat level;
	if (ring->m_radius < fadeStart) {
		level = 1.0f;
	}
	else {
		level = 1.0f - (ring->m_radius - fadeStart) / fadeStart;
	}
	LegoU32 scale = ClampExplosionLevel(RoundExplosionValue(level * 255.0f));
	LegoU32 innerColor = ScaleEffectColor(ring->m_innerColor, scale);
	LegoU32 outerColor = ScaleEffectColor(ring->m_outerColor, scale);

	ExplosionQuad* quad = ring->m_quads;
	point = points;
	for (LegoS32 count = 0x18; count != 0; count--, quad++, point += 2) {
		*ExplosionCornerPosition(&quad->m_corners[0]) = point[1];
		*ExplosionCornerPosition(&quad->m_corners[1]) = point[3];
		*ExplosionCornerPosition(&quad->m_corners[2]) = point[0];
		*ExplosionCornerPosition(&quad->m_corners[3]) = point[2];
		quad->m_texture = texture;
		ExplosionQuadCorner* corner = quad->m_corners;
		for (LegoS32 index = 0; index < 4; index++, corner++) {
			corner->m_color = (index & 2) != 0 ? innerColor : outerColor;
		}
		LegoS32 sortKey =
			DecompThiscallFunction(&GetModelPointSortKey, g_displayRenderer, ExplosionCornerPosition(&quad->m_corners[0]));
		QueueExplosionDraw(3, quad, sortKey);
	}
}

// Starts the ring at p_follow (or p_position when that is NULL) with an inner
// radius of p_width / 10, growing to p_maxRadius over p_updates updates and
// animated through p_frameCount textures at p_frameTime milliseconds each.
// When both colours are zero it picks one of four colour pairs at random.
// The update runs once at the end.
// STUB: LEGORACERS2 0x00471f40
void ExplosionRing::Start(
	const Vector3* p_position,
	LegoFloat p_maxRadius,
	LegoFloat p_width,
	LegoFloat p_updates,
	LegoFloat p_timeStep,
	LegoFloat p_frameTime,
	LegoS32 p_frameCount,
	const LegoS32* p_textures,
	LegoU32 p_innerColor,
	LegoU32 p_outerColor,
	const Vector3* p_follow
)
{
	m_follow = p_follow;
	m_center = *(p_follow != NULL ? p_follow : p_position);
	m_growth = p_maxRadius / p_updates;
	m_time = 0.0f;
	m_timeStep = p_timeStep;
	m_maxRadius = p_maxRadius;
	m_width = p_width;
	m_cursor = 0;
	m_radius = p_width * 0.1f;
	if (p_frameTime > 0.0f) {
		m_cursorStep = RoundExplosionValue(g_simulationStepMilliseconds / p_frameTime * 65536.0f);
	}
	else {
		m_cursorStep = 0;
	}
	m_cursorLimit = p_frameCount << 16;
	m_textures = p_textures;
	if (p_innerColor == 0 && p_outerColor == 0) {
		// The rounded value is 0..4; 3 and 4 share the last pair.
		switch (RoundExplosionValue(NextExplosionRandom() * 4.0f)) {
		case 0:
			m_innerColor = 0xffff0000;
			m_outerColor = 0xffffff00;
			break;
		case 1:
			m_innerColor = 0xff00ff00;
			m_outerColor = 0xffffff00;
			break;
		case 2:
			m_innerColor = 0xff0000ff;
			m_outerColor = 0xffff00ff;
			break;
		default:
			m_innerColor = 0xff0000ff;
			m_outerColor = 0xffffff00;
			break;
		}
	}
	else {
		m_innerColor = p_innerColor;
		m_outerColor = p_outerColor;
	}
	DecompThiscall(EFFECT_UPDATE_SLOT(&m_vtable->m_update), this);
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
		DecompThiscallFunction(&GetModelPointSortKey, g_displayRenderer, GetExplosionBoulderPosition(boulder->m_object));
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
		LegoFloat first = DecompThiscallFunction(&GetFoyerSceneRandomUnit, &GetGameRandomState()->m_floatStreams[1]) * 0.8f - 0.4f;
		LegoFloat second = DecompThiscallFunction(&GetFoyerSceneRandomUnit, &GetGameRandomState()->m_floatStreams[1]) * 0.8f - 0.4f;
		offset.m_z = DecompThiscallFunction(&GetFoyerSceneRandomUnit, &random->m_floatStreams[1]) * 0.8f - 0.4f;
		offset.m_x = second;
		offset.m_y = first;
		size = 1.0f;
	}
	else {
		GameRandomState* random = GetGameRandomState();
		LegoFloat first = DecompThiscallFunction(&GetFoyerSceneRandomUnit, &GetGameRandomState()->m_floatStreams[1]) * 0.6f - 0.3f;
		LegoFloat second = DecompThiscallFunction(&GetFoyerSceneRandomUnit, &GetGameRandomState()->m_floatStreams[1]) * 0.6f - 0.3f;
		offset.m_z = DecompThiscallFunction(&GetFoyerSceneRandomUnit, &random->m_floatStreams[1]) * 0.6f - 0.3f;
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

// Fades the overlay: shows it at the current alpha and lowers the alpha by
// the step, or hides it and reports the element as finished.
// FUNCTION: LEGORACERS2 0x00472f80
LegoU32 __fastcall ExplosionFlashUpdate(void* p_object, void*)
{
	ExplosionFlash* flash = (ExplosionFlash*) p_object;
	if (flash->m_alpha > 0.0f) {
		LegoFloat scaled = flash->m_alpha * 255.0f;
		flash->m_sprite->SetAlpha((LegoU8) RoundFloatToInt(scaled));
		flash->m_sprite->SetVisible(1);
		flash->m_alpha -= flash->m_alphaStep;
		return 1;
	}
	flash->m_sprite->SetVisible(0);
	return 0;
}

// Hides the flash when the current camera's word +0x1cc is clear. A flash
// with a position is then dimmed by the camera's distance from it (to
// nothing at m_radius), overriding the alpha the update set; one without a
// position is left as the update set it.
// STUB: LEGORACERS2 0x00472ff0
void __fastcall ExplosionFlashDraw(void* p_object, void*)
{
	ExplosionFlash* flash = (ExplosionFlash*) p_object;
	if (*(LegoU32*) ((LegoU8*) g_unk0x00679ef0 + 0x1cc) == 0) {
		flash->m_sprite->SetVisible(0);
		return;
	}
	if (flash->m_hasPosition != 1) {
		return;
	}
	Vector3 eye = *GetExplosionCameraPosition();
	LegoFloat dx = eye.m_x - flash->m_position.m_x;
	LegoFloat dy = eye.m_y - flash->m_position.m_y;
	LegoFloat dz = eye.m_z - flash->m_position.m_z;
	LegoFloat distanceSquared = dz * dz + dy * dy + dx * dx;
	LegoFloat distance = distanceSquared > 0.01f ? (LegoFloat) sqrt(distanceSquared) : 0.0f;
	LegoFloat level = (1.0f - distance / flash->m_radius) * flash->m_alpha;
	if (level > 0.0f) {
		flash->m_sprite->SetAlpha((LegoU8) RoundExplosionValue(level * 255.0f));
		flash->m_sprite->SetVisible(1);
		return;
	}
	flash->m_sprite->SetVisible(0);
}

// Retail 0x004730d0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall ExplosionFlashShutdown(void* p_object, void*)
{
	((ExplosionFlash*) p_object)->m_sprite->Release();
}

// Sets the overlay's colour and the fade (starting alpha, and the amount
// taken off every update). p_position may be NULL; see ExplosionFlashDraw.
// STUB: LEGORACERS2 0x004730e0
void ExplosionFlash::Start(
	LegoU32 p_color,
	LegoFloat p_alpha,
	LegoFloat p_alphaStep,
	const Vector3* p_position,
	LegoFloat p_radius
)
{
	m_sprite->SetColor(&p_color);
	m_radius = p_radius;
	m_alpha = p_alpha;
	m_alphaStep = p_alphaStep;
	if (p_position != NULL) {
		m_position = *p_position;
		m_hasPosition = 1;
	}
	else {
		m_hasPosition = 0;
	}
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

static inline void InitializeExplosionPool(ExplosionPool* p_pool, void* p_elements, LegoS32 p_stride, LegoS32 p_count)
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

GameObject* __fastcall ConstructExplosionBoulderObject(GameObject*, void*, GameObjectType, GameObjectTemplate*);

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
	m_rockTextureApplied = 0;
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
	ExplosionSprite* sprites = (ExplosionSprite*) AllocateHeapMemory(0x20 * sizeof(ExplosionSprite));
	if (sprites != NULL) {
		for (index = 0; index < 0x20; index++) {
			new (&sprites[index]) ExplosionElement;
			sprites[index].m_vtable = &g_explosionSpriteDispatch;
		}
	}
	InitializeExplosionPool(&m_pools[0], sprites, sizeof(ExplosionSprite), 0x20);

	ExplosionParticleBurst* bursts = (ExplosionParticleBurst*) AllocateHeapMemory(8 * sizeof(ExplosionParticleBurst));
	if (bursts != NULL) {
		for (index = 0; index < 8; index++) {
			new (&bursts[index]) ExplosionElement;
			bursts[index].m_vtable = &g_explosionParticleBurstDispatch;
		}
	}
	InitializeExplosionPool(&m_pools[1], bursts, sizeof(ExplosionParticleBurst), 8);

	ExplosionRing* rings = (ExplosionRing*) AllocateHeapMemory(8 * sizeof(ExplosionRing));
	if (rings != NULL) {
		for (index = 0; index < 8; index++) {
			new (&rings[index]) ExplosionRing;
		}
	}
	InitializeExplosionPool(&m_pools[2], rings, sizeof(ExplosionRing), 8);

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
			object = ConstructExplosionBoulderObject(object, NULL, e_gameObjectClass8, &boulderTemplate.m_base);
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
	m_rockModel = *(void**) ((LegoU8*) first->m_unk0x48 + 8);
}

// FUNCTION: LEGORACERS2 0x00473aa0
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
	GameObjectType p_type,
	GameObjectTemplate* p_template
)
{
	DecompThiscallFunction(&ConstructFoyerModelRenderObject, p_object, p_type, p_template);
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
ExplosionRing::ExplosionRing()
{
	for (LegoS32 index = 0; index < 0x18; index++) {
		m_quads[index].m_unk0x00 = 2;
		m_quads[index].m_unk0x08 = 0;
	}
	m_vtable = &g_explosionRingDispatch;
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
		*(void**) ((LegoU8*) boulder->m_object->m_unk0x48 + 8) = m_rockModel;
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
	m_rockTextureApplied = 0;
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

// The explosion texture's 16 cells at 80 ms each. Retail ignores p_scale.
// FUNCTION: LEGORACERS2 0x00473f80
void EffectExplosions::AddFireball(const Vector3* p_position, LegoFloat)
{
	ExplosionSprite* sprite = (ExplosionSprite*) AcquireElement(&m_pools[0]);
	if (sprite != NULL) {
		sprite->Start(p_position, 80.0f, 16, m_explosionTexture);
	}
}

// p_count snowflake-textured sparks at speed p_scale * 0.15, living
// p_seconds.
// FUNCTION: LEGORACERS2 0x00473fb0
void EffectExplosions::AddSparks(
	const Vector3* p_position,
	LegoFloat p_scale,
	LegoFloat p_seconds,
	LegoS32 p_count,
	LegoU32 p_color,
	LegoFloat p_size
)
{
	ExplosionParticleBurst* burst = (ExplosionParticleBurst*) AcquireElement(&m_pools[1]);
	if (burst != NULL) {
		burst->Start(
			p_position,
			p_scale * 0.15f,
			(LegoFloat) (LegoS32) g_simulationFrameRate * p_seconds,
			m_snowflakeTexture,
			p_count,
			p_color,
			p_size
		);
	}
}

// A ring reaching radius p_scale * 50 after p_seconds, animated through the
// sixteen ring textures at 60 ms each. Zero colours pick a random pair.
// FUNCTION: LEGORACERS2 0x00474010
void EffectExplosions::AddRing(
	const Vector3* p_position,
	LegoFloat p_scale,
	LegoFloat p_width,
	LegoFloat p_seconds,
	LegoFloat p_timeStep,
	LegoU32 p_innerColor,
	LegoU32 p_outerColor,
	const Vector3* p_follow
)
{
	ExplosionRing* ring = (ExplosionRing*) AcquireElement(&m_pools[2]);
	if (ring != NULL) {
		ring->Start(
			p_position,
			p_scale * 50.0f,
			p_width,
			(LegoFloat) (LegoS32) g_simulationFrameRate * p_seconds,
			p_timeStep,
			60.0f,
			16,
			m_ringTextures,
			p_innerColor,
			p_outerColor,
			p_follow
		);
	}
}

// Throws p_count boulders from p_position with falling trails (snowflake
// texture, speed 20), using p_model or the default rock. The first call after
// set-up gives the default rock the terrain's rock texture. Nothing happens
// while the game's random state is off. Retail ignores p_scale.
// STUB: LEGORACERS2 0x00474070
void EffectExplosions::AddBoulders(const Vector3* p_position, LegoFloat, LegoS32 p_count, void* p_model)
{
	if (p_model == NULL) {
		p_model = m_rockModel;
	}
	if (GetGameRandomState()->m_unk0x48 == 0) {
		return;
	}
	if (m_rockTextureApplied == 0) {
		Terrain* terrain = (Terrain*) g_gameControllerSession->m_unk0x48;
		m_rockTextureApplied = 1;
		if (terrain != NULL && terrain->m_rockTexture != -1) {
			((ModelResource*) m_rockModel)->RemapTextureIndices(-1, (LegoS16) terrain->m_rockTexture);
		}
	}
	for (LegoS32 count = p_count; count > 0; count--) {
		ExplosionBoulder* boulder = (ExplosionBoulder*) AcquireElement(&m_pools[4]);
		if (boulder != NULL) {
			boulder->Launch(p_position, p_model, 0.0f, 1, m_snowflakeTexture, 20.0f, 1.0f);
		}
	}
}

// Shows the flash in p_color, fading out over p_seconds. When the flash is
// already in use it is restarted.
// STUB: LEGORACERS2 0x00474120
void EffectExplosions::AddFlash(LegoU32 p_color, const Vector3* p_position, LegoFloat p_seconds, LegoFloat p_radius)
{
	ExplosionFlash* flash = (ExplosionFlash*) AcquireElement(&m_pools[5]);
	if (flash == NULL) {
		// Retail reads the pool's only element in line, without a NULL check.
		flash = (ExplosionFlash*) m_pools[5].Get(0);
	}
	flash->Start(
		p_color,
		1.0f,
		1.0f / ((LegoFloat) (LegoS32) g_simulationFrameRate * p_seconds),
		p_position,
		p_radius
	);
}

// Throws a burning boulder (fireball texture sheet of eight rows at 100 ms
// per cell) from p_position. p_model replaces the boulder's model; NULL uses
// the default rock. Nothing happens while the game's random state is off.
// FUNCTION: LEGORACERS2 0x00474170
void EffectExplosions::LaunchBoulder(const Vector3* p_position, LegoFloat p_speed, LegoFloat p_pitchSpread, void* p_model)
{
	if (GetGameRandomState()->m_unk0x48 == 0) {
		return;
	}
	if (p_model == NULL) {
		p_model = m_rockModel;
	}
	ExplosionBoulder* boulder = (ExplosionBoulder*) AcquireElement(&m_pools[4]);
	if (boulder != NULL) {
		boulder->Launch(p_position, p_model, 100.0f, 8, m_fireballTexture, p_speed, p_pitchSpread);
	}
}

// Starts an explosion at p_position made of the parts whose e_explosion* bits
// are set in p_kinds (retail tests only the low byte). p_scale sizes the
// sparks' speed and the ring's radius.
// STUB: LEGORACERS2 0x004741d0
void EffectExplosions::Spawn(const Vector3* p_position, LegoFloat p_scale, LegoU32 p_kinds)
{
	if ((p_kinds & e_explosionFireball) != 0) {
		AddFireball(p_position, p_scale);
	}
	if ((p_kinds & e_explosionSparks) != 0) {
		AddSparks(p_position, p_scale, 3.0f, 1000, 0x00ffff00, 1.0f);
	}
	if ((p_kinds & e_explosionRing) != 0) {
		AddRing(p_position, p_scale, 15.0f, 2.0f, 0.0f, 0, 0, NULL);
	}
	if ((p_kinds & e_explosionBoulders) != 0) {
		AddBoulders(p_position, p_scale, 5, NULL);
	}
	if ((p_kinds & e_explosionFlash) != 0) {
		AddFlash(0xffff8000, NULL, 1.0f, 1.0f);
	}
}
