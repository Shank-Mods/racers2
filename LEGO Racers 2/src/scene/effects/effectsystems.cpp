#include "scene/effects/effectsystems.h"

#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "core/debug/diagnostics.h"
#include "memory/memoryheap.h"
#include "math/matrix3.h"
#include "physics/timing/simulationtiming.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/buffers/rendererbuffer.h"
#include "game/controller/gamecontroller.h"
#include "game/state/gamerandom.h"
#include "game/race/legoracer.h"
#include "game/session/gamecontrollersession.h"
#include "input/controller/inputcontrollermanager.h"
#include "input/devices/inputdevice.h"
#include "input/service/inputdispatch.h"
#include "physics/dynamics/physicallifecycle.h"
#include "render/draw/rendererdrawpacketview.h"
#include "scene/effects/effectsmanager.h"
#include "render/models/modelrendering.h"
#include "render/resources/renderermaterialloading.h"
#include "scene/scripts/foyerscenecirclepool.h"
#include "math/floatround.h"

#include <math.h>
#include <new.h>
#include <string.h>

extern FoyerSceneCirclePool g_foyerSceneCirclePool;

void __fastcall EffectSmokeInitialize(void*, void*);
void __fastcall EffectSmokeShutdown(void*, void*);
void __fastcall EffectSparklesInitialize(void*, void*);
void __fastcall EffectSkidmarksInitialize(void*, void*);
void __fastcall EffectDustPuffsInitialize(void*, void*);
void __fastcall GeyserObjectInitialize(void*, void*);
void __fastcall FireWorkInitialize(void*, void*);
void __fastcall EffectFlameTrailsInitialize(void*, void*);
void __fastcall EffectFlaresInitialize(void*, void*);
void __fastcall EffectFlaresShutdown(void*, void*);
void __fastcall EffectDustPuffsShutdown(void*, void*);
void __fastcall EffectSparklesShutdown(void*, void*);
void __fastcall EffectSkidmarksShutdown(void*, void*);
void __fastcall EffectFlameTrailsShutdown(void*, void*);
void __fastcall FireWorkShutdown(void*, void*);
void __fastcall EffectSmokeDraw(void*, void*);
void __fastcall EffectDustPuffsDraw(void*, void*);
void __fastcall EffectSparklesDraw(void*, void*);
LegoU32 __fastcall EffectSkidmarksUpdate(void*, void*);
void __fastcall EffectSkidmarksDraw(void*, void*);
void __fastcall EffectSkidmarksRender(void*, void*, LegoU32);
LegoU32 __fastcall EffectFlaresUpdate(void*, void*);
void __fastcall EffectFlaresDraw(void*, void*);
void __fastcall EffectFlameTrailsDraw(void*, void*);
LegoU32 __fastcall EffectFlameTrailsUpdate(void*, void*);
void __fastcall EffectFlameTrailsRender(void*, void*, LegoU32);
void __fastcall GeyserObjectDraw(void*, void*);
LegoU32 __fastcall GeyserObjectUpdate(void*, void*);
void __fastcall GeyserObjectShutdown(void*, void*);
void __fastcall RenderGeyserObject(void*, void*, LegoU32); // geyser.cpp
LegoU32 __fastcall FireWorkUpdate(void*, void*);            // fireworks.cpp
void __fastcall FireWorkRender(void*, void*, LegoU32);     // fireworks.cpp
void __fastcall FireWorkDraw(void*, void*);
struct CharacterCollisionParticleManager;
void __fastcall EffectSmokeRender(void*, void*, LegoU32);
LegoU32 __fastcall EffectSmokeUpdate(void*, void*);
LegoU32 __fastcall EffectSparklesUpdate(void*, void*);
LegoU32 __fastcall EffectDustPuffsUpdate(void*, void*);
LegoU32 __fastcall StepEffectDustPuff(void*, void*, void*);
LegoU32 __fastcall RemoveCharacterCollisionParticle(CharacterCollisionParticleManager*, void*, LegoU32); // 470bb0
void __fastcall EffectDustPuffsRender(void*, void*, LegoU32);
void __fastcall EffectSparklesRender(void*, void*, LegoU32);
LegoBool32 __fastcall IsCharacterCollisionParticleActive(CharacterCollisionParticleManager*, void*, void*); // 470ba0
struct CharacterCollisionParticleManager;
void __fastcall ClearCharacterCollisionParticles(CharacterCollisionParticleManager*, void*); // 4707c0
// Unfinished boundaries; see controllerdeferred.cpp.
void __fastcall UnfinishedEffectSystemSlot(void*, void*); // any unrecovered slot

// Retail tables 0x00532d28, 0x00532d14, 0x00533100, 0x00532d00, 0x00532cec,
// 0x00532c68 and 0x00532cd8. None is labelled as data until its unfinished
// slots hold recovered functions.
// Retail table 0x00532a3c: the abstract base, every slot a pure-virtual stub
// except +0x0c (the shared empty function).
// GLOBAL: LEGORACERS2 0x00532a3c
extern const EffectSystemDispatch g_effectSystemBaseDispatch = {
	&UnfinishedEffectSystemSlot,
	&UnfinishedEffectSystemSlot,
	&UnfinishedEffectSystemSlot,
	&UnfinishedEffectSystemSlot,
	&UnfinishedEffectSystemSlot
};
// Retail table 0x00532f40.
extern const EffectSystemDispatch g_effectFlameTrailsDispatch = {
	&EffectFlameTrailsInitialize,
	EFFECT_SLOT(&EffectFlameTrailsUpdate),
	&EffectFlameTrailsDraw,
	EFFECT_SLOT(&EffectFlameTrailsRender),
	&EffectFlameTrailsShutdown
};
// Retail tables 0x00532f80 and 0x00532ee4.
extern const EffectSystemDispatch g_geyserObjectDispatch = {
	&GeyserObjectInitialize,
	EFFECT_SLOT(&GeyserObjectUpdate),
	&GeyserObjectDraw,
	EFFECT_SLOT(&RenderGeyserObject),
	&GeyserObjectShutdown
};
extern const EffectSystemDispatch g_fireWorkDispatch = {
	&FireWorkInitialize,
	EFFECT_SLOT(&FireWorkUpdate),
	&FireWorkDraw,
	EFFECT_SLOT(&FireWorkRender),
	&FireWorkShutdown
};
// GLOBAL: LEGORACERS2 0x00532d28
extern const EffectSystemDispatch g_effectSmokeDispatch = {
	&EffectSmokeInitialize,
	EFFECT_SLOT(&EffectSmokeUpdate),
	&EffectSmokeDraw,
	EFFECT_SLOT(&EffectSmokeRender),
	&EffectSmokeShutdown
};
// GLOBAL: LEGORACERS2 0x00532d14
extern const EffectSystemDispatch g_effectSparklesDispatch = {
	&EffectSparklesInitialize,
	EFFECT_SLOT(&EffectSparklesUpdate),
	&EffectSparklesDraw,
	EFFECT_SLOT(&EffectSparklesRender),
	&EffectSparklesShutdown
};
// GLOBAL: LEGORACERS2 0x00533100
extern const EffectSystemDispatch g_effectSkidmarksDispatch = {
	&EffectSkidmarksInitialize,
	EFFECT_SLOT(&EffectSkidmarksUpdate),
	&EffectSkidmarksDraw,
	EFFECT_SLOT(&EffectSkidmarksRender),
	&EffectSkidmarksShutdown
};
// Retail gives the two derived kinds their own tables with the same five
// targets as the base table.
// GLOBAL: LEGORACERS2 0x00532d00
extern const EffectSystemDispatch g_effectSkidmarks1Dispatch = {
	&EffectSkidmarksInitialize,
	EFFECT_SLOT(&EffectSkidmarksUpdate),
	&EffectSkidmarksDraw,
	EFFECT_SLOT(&EffectSkidmarksRender),
	&EffectSkidmarksShutdown
};
// GLOBAL: LEGORACERS2 0x00532cec
extern const EffectSystemDispatch g_effectSkidmarks2Dispatch = {
	&EffectSkidmarksInitialize,
	EFFECT_SLOT(&EffectSkidmarksUpdate),
	&EffectSkidmarksDraw,
	EFFECT_SLOT(&EffectSkidmarksRender),
	&EffectSkidmarksShutdown
};
// GLOBAL: LEGORACERS2 0x00532c68
extern const EffectSystemDispatch g_effectDustPuffsDispatch = {
	&EffectDustPuffsInitialize,
	EFFECT_SLOT(&EffectDustPuffsUpdate),
	&EffectDustPuffsDraw,
	EFFECT_SLOT(&EffectDustPuffsRender),
	&EffectDustPuffsShutdown
};
static void __fastcall EffectSystemNoOpOneArgument(void*, void*, LegoU32)
{
}
// GLOBAL: LEGORACERS2 0x00532cd8
extern const EffectSystemDispatch g_effectFlaresDispatch = {
	&EffectFlaresInitialize,
	EFFECT_SLOT(&EffectFlaresUpdate),
	&EffectFlaresDraw,
	EFFECT_SLOT(&EffectSystemNoOpOneArgument),
	&EffectFlaresShutdown
};

// The next value of the second float stream of the game's random state, in
// [1, 2). Retail writes this out in line at every use.
inline LegoFloat NextEffectRandom()
{
	GameFloatRandom* stream = &GetGameRandomState()->m_floatStreams[1];
	stream->m_frame = stream->m_frame * stream->m_multiplier + stream->m_increment;
	LegoU32 bits = (stream->m_frame & stream->m_mantissaMask) | stream->m_state;
	return *(LegoFloat*) &bits;
}

// The draw slots do not draw: they queue the system on the renderer's first
// sorted draw list (DisplayRenderer +0x7c) through that list's slot 0, with
// kind 4 and a sort key. The list later calls the system's slot +0x0c. A
// single particle record is queued with kind 2 instead.
struct EffectDrawQueueDispatch {
	void(__fastcall* m_insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
};

inline void QueueEffectDrawOfKind(LegoU32 p_kind, void* p_object, LegoS32 p_sortKey)
{
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	DecompThiscallVoid(
		&((const EffectDrawQueueDispatch*) queue->m_vtable)->m_insert,
		queue,
		p_kind,
		0,
		(LegoU32) p_object,
		p_sortKey
	);
}

inline void QueueEffectDraw(void* p_object, LegoS32 p_sortKey)
{
	QueueEffectDrawOfKind(4, p_object, p_sortKey);
}

// Starts a sprite batch from a particle record's own settings: words +0x20
// and +0x48 and the floats at +0x38 and +0x34. Their meaning belongs to the
// particle pool, which is not recovered far enough to name them.
inline void BeginEffectSpriteBatch(const RendererMainDispatch* p_renderer, void* p_record)
{
	LegoU8* record = (LegoU8*) p_record;
	DecompThiscallVoid(
		&p_renderer->m_beginSpriteBatch,
		g_displayRenderer,
		*(LegoS32*) (record + 0x20), // m_frame.m_texture
		*(LegoU32*) (record + 0x48),
		*(LegoFloat*) (record + 0x38),
		*(LegoFloat*) (record + 0x34)
	);
}


// Random offset in -p_range..p_range from the game's second float stream.
static inline LegoFloat EffectCameraShakeJitter(LegoFloat p_range)
{
	return GetFoyerSceneRandomUnit(&GetGameRandomState()->m_floatStreams[1], NULL) * p_range * 2.0f - p_range;
}

// Ages the shakes (dropping finished ones), moves each shake's random offset,
// then gives every racer's camera the summed offset of the shakes that reach
// it. A shake that starts this frame also starts the player's force feedback,
// scaled by how hard it shakes that racer.
// STUB: LEGORACERS2 0x0046fb50
void EffectUnk0x684::UpdateEffectUnk0x684(LegoU32 p_elapsed)
{
	typedef void(__fastcall * StartForceFeedback)(void*, void*, LegoFloat, LegoFloat, LegoFloat);
	LegoFloat elapsed = *(LegoFloat*) &p_elapsed;
	LegoS32 index;
	for (index = 0; index < m_count; index++) {
		m_shakes[index].m_timeLeft -= elapsed;
		if (m_shakes[index].m_timeLeft < 0.0f) {
			RemoveEffectCameraShake(index);
			index--;
		}
	}

	LegoS32 shakeIndex;
	for (shakeIndex = 0; shakeIndex < m_count; shakeIndex++) {
		EffectCameraShake* shake = &m_shakes[shakeIndex];
		if (shake->m_kind == 2 || shake->m_kind == 4) {
			shake->m_current = shake->m_strength;
		}
		else {
			shake->m_current = shake->m_timeLeft / shake->m_duration * shake->m_strength;
		}
		LegoFloat range = shake->m_current * 0.01f;
		shake->m_offset.m_x += EffectCameraShakeJitter(range);
		shake->m_offset.m_y += EffectCameraShakeJitter(range);
		shake->m_offset.m_z += EffectCameraShakeJitter(range);
		shake->m_offset.m_x *= 0.8f;
		shake->m_offset.m_y *= 0.8f;
		shake->m_offset.m_z *= 0.8f;
	}

	GameControllerSession* session = g_gameControllerSession;
	for (LegoS32 racerIndex = 0; racerIndex < (LegoS32) session->m_unk0x18; racerIndex++) {
		LegoRacer* racer = (LegoRacer*) session->m_unk0x28[racerIndex];
		if (racer == NULL || racer->m_camera == NULL) {
			continue;
		}
		GameObject* camera = racer->m_camera;
		Vector3 sum;
		sum.m_x = 0.0f;
		sum.m_y = 0.0f;
		sum.m_z = 0.0f;
		for (LegoS32 k = 0; k < m_count; k++) {
			EffectCameraShake* shake = &m_shakes[k];
			Vector3 contribution;
			if (shake->m_kind >= 3 && shake->m_kind <= 4) {
				PhysicalLifecycleState* state = (PhysicalLifecycleState*) ((LegoU8*) camera + 0x58);
				typedef const Vector3*(__fastcall * PositionSlot)(PhysicalLifecycleState*, void*);
				const Vector3* cameraPosition = (*(PositionSlot*) ((LegoU8*) *(void**) state + 0x14))(state, NULL);
				Vector3 delta;
				delta.m_x = shake->m_position.m_x - cameraPosition->m_x;
				delta.m_y = shake->m_position.m_y - cameraPosition->m_y;
				delta.m_z = shake->m_position.m_z - cameraPosition->m_z;
				LegoFloat distance =
					(LegoFloat) sqrt(delta.m_x * delta.m_x + delta.m_y * delta.m_y + delta.m_z * delta.m_z);
				if (!(distance < shake->m_radius)) {
					continue;
				}
				LegoFloat falloff = (shake->m_radius - distance) / shake->m_radius;
				contribution.m_x = shake->m_offset.m_x * shake->m_current * falloff;
				contribution.m_y = shake->m_offset.m_y * shake->m_current * falloff;
				contribution.m_z = shake->m_offset.m_z * shake->m_current * falloff;
			}
			else {
				contribution.m_x = shake->m_offset.m_x * shake->m_current;
				contribution.m_y = shake->m_offset.m_y * shake->m_current;
				contribution.m_z = shake->m_offset.m_z * shake->m_current;
			}
			sum.m_x += contribution.m_x;
			sum.m_y += contribution.m_y;
			sum.m_z += contribution.m_z;
			if (racer->m_control != 1) {
				continue;
			}
			InputController* controller = g_inputControllerManager->FindOrCreateController((LegoU32) racer, 0, 0, 1);
			if (controller == NULL) {
				continue;
			}
			InputDeviceRecord* device = controller->GetControllerInputDevice();
			if (device == NULL || !device->m_vtable->isActive(device, NULL)) {
				continue;
			}
			if (!(elapsed + shake->m_timeLeft == shake->m_duration)) {
				continue;
			}
			InputDeviceRecord* feedback = racer->m_forceFeedback;
			LegoFloat duration = shake->m_duration;
			if (feedback == NULL) {
				continue;
			}
			LegoFloat magnitude = (LegoFloat) sqrt(
				contribution.m_z * contribution.m_z + contribution.m_y * contribution.m_y +
				contribution.m_x * contribution.m_x
			);
			if (magnitude < 0.05f) {
				continue;
			}
			LegoFloat strength = (magnitude - 0.05f) * 1.0526316f;
			if (strength < 0.3f) {
				strength = 0.3f;
			}
			else if (strength > 1.0f) {
				strength = 1.0f;
			}
			(*(StartForceFeedback*) &feedback->m_vtable->VTable0x40)(feedback, NULL, 80.0f - strength * 40.0f, strength, duration);
		}
		*(Vector3*) ((LegoU8*) camera + 0x330) = sum;
	}
}


// Fills a new shake: the strength starts at p_strength and the time left at
// p_duration, with no offset yet.
// FUNCTION: LEGORACERS2 0x00470000
void EffectUnk0x684::AddEffectCameraShake(
	LegoS32 p_kind,
	const Vector3* p_position,
	LegoFloat p_duration,
	LegoFloat p_radius,
	LegoFloat p_strength,
	LegoU32 p_unk0x30
)
{
	EffectCameraShake* shake = AllocateEffectCameraShake();
	if (shake == NULL) {
		return;
	}
	Vector3 zero;
	zero.m_x = 0.0f;
	zero.m_y = 0.0f;
	zero.m_z = 0.0f;
	shake->m_kind = p_kind;
	shake->m_position = *p_position;
	shake->m_duration = p_duration;
	shake->m_timeLeft = p_duration;
	shake->m_radius = p_radius;
	shake->m_strength = p_strength;
	shake->m_current = p_strength;
	shake->m_offset = zero;
	shake->m_unk0x30 = p_unk0x30;
}

// The next free shake, or NULL when all 32 are in use.
// FUNCTION: LEGORACERS2 0x00470090
EffectCameraShake* EffectUnk0x684::AllocateEffectCameraShake()
{
	if (m_count == 32) {
		return NULL;
	}
	return &m_shakes[m_count++];
}

// Removes shake p_index by moving the last shake into its place.
// FUNCTION: LEGORACERS2 0x004700b0
void EffectUnk0x684::RemoveEffectCameraShake(LegoS32 p_index)
{
	m_count--;
	m_shakes[p_index] = m_shakes[m_count];
}

void __fastcall EffectSmokeInitialize(void* p_object, void*)
{
	((EffectSmoke*) p_object)->Initialize();
}

// FUNCTION: LEGORACERS2 0x00470110
void EffectSmoke::Initialize()
{
	m_texture = g_displayRenderer
					->CreateTextureResource("game data\\common\\effects\\common\\textures\\smoke1.tga", 0, -1, 1, 1);
	m_count = 0;
}

void __fastcall EffectSmokeShutdown(void* p_object, void*)
{
	((EffectSmoke*) p_object)->Shutdown();
}

// Retail 0x00470140. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void EffectSmoke::Shutdown()
{
	void** record = m_records;
	for (LegoS32 remaining = m_count; remaining > 0; remaining--) {
		g_foyerSceneCirclePool.FreeRecord(*record);
		*record = NULL;
		record++;
	}
	LegoS32 texture = m_texture;
	m_count = 0;
	g_displayRenderer->ReleaseTextureResourceReference(texture, 1);
}

// Retail 0x00470390. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall EffectSmokeDraw(void* p_object, void*)
{
	if (((EffectSmoke*) p_object)->m_count != 0) {
		QueueEffectDraw(p_object, 0);
	}
}

// Per particle: grow it, apply the change in wind to its velocity, run its
// wait-then-fade timer (freeing it when the fade ends) and move it. A freed
// particle is replaced by the last one, which this pass then skips; the loop
// counter still advances, as in retail.
// STUB: LEGORACERS2 0x00470190
LegoU32 __fastcall EffectSmokeUpdate(void* p_object, void*)
{
	EffectSmoke* smoke = (EffectSmoke*) p_object;
	LegoFloat scaled;
	EffectRandomVectors* wind = ((EffectsManager*) g_gameController.m_effectsManager)->m_randomVectors;
	Vector3 previous = wind->m_previous;
	Vector3 current = wind->m_current;
	void** slot = smoke->m_records;
	for (LegoS32 index = 0; index < smoke->m_count; ++index) {
		EffectParticle* particle = (EffectParticle*) *slot;
		particle->m_width += 0.005f;
		particle->m_height += 0.005f;
		Vector3 velocity = particle->m_velocity;
		velocity.m_y = velocity.m_y - previous.m_y + current.m_y;
		velocity.m_z = velocity.m_z - previous.m_z + current.m_z;
		velocity.m_x = velocity.m_x - previous.m_x + current.m_x;
		particle->m_velocity = velocity;

		if (particle->m_state == 1) {
			particle->m_time -= g_simulationStepSeconds;
			if (particle->m_time <= 0.0f) {
				particle->m_state = 2;
				particle->m_time = particle->m_duration;
			}
		}
		else if (particle->m_state == 2) {
			LegoFloat remaining = particle->m_time - g_simulationStepSeconds;
			particle->m_time = remaining;
			if (remaining <= 0.0f) {
				smoke->m_count--;
				*slot = smoke->m_records[smoke->m_count];
				g_foyerSceneCirclePool.FreeRecord(particle);
				continue;
			}
			scaled = remaining / particle->m_duration * 255.0f;
			LegoS32 fade = RoundFloatToInt(scaled);
			if (fade < 0) {
				fade = 0;
			}
			else if (fade > 0xff) {
				fade = 0xff;
			}
			particle->m_color = ScaleEffectColor(particle->m_baseColor, fade);
		}
		slot++;
		particle->m_position.m_x += particle->m_velocity.m_x;
		particle->m_position.m_y += particle->m_velocity.m_y;
		particle->m_position.m_z += particle->m_velocity.m_z;
	}
	return 1;
}

// Draws every particle record as one sprite batch between texture operations
// 5 and 6, using the first record's batch settings.
// STUB: LEGORACERS2 0x004703b0
void __fastcall EffectSmokeRender(void* p_object, void*, LegoU32)
{
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 5);
	EffectSmoke* system = (EffectSmoke*) p_object;
	void** record = system->m_records;
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	BeginEffectSpriteBatch(renderer, *record);
	LegoS32 index = 0;
	while (index < system->m_count) {
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		DecompThiscallVoid(&renderer->m_drawSpriteGeometry, g_displayRenderer, (RendererSpriteRecord*) *record);
		index++;
		record++;
	}
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 6);
}

// Used by the Nemesis tornado. Retail keeps the add's result in eax.
// FUNCTION: LEGORACERS2 0x004706d0
LegoU32 __fastcall AddEffectSmokePuff(
	EffectSmoke* p_smoke,
	void*,
	const Vector3* p_position,
	LegoFloat p_duration,
	LegoU32 p_color
)
{
	return DecompThiscallFunction(&AddFoyerSceneSecondaryFxCircle, p_smoke, p_position, p_duration, p_color);
}

// FUNCTION: LEGORACERS2 0x00470710
EffectDustPuffs::EffectDustPuffs()
{
	m_removedCount = 0;
	m_nextIndex = 0;
	m_texture = -1;
	m_vtable = &g_effectDustPuffsDispatch;
}

void __fastcall EffectDustPuffsInitialize(void* p_object, void*)
{
	((EffectDustPuffs*) p_object)->Initialize();
}

// Loads the smoke texture and registers the system with the particle pool,
// which then calls its other dispatch slots. PS2 EffectDustPuffs::Initialise.
// FUNCTION: LEGORACERS2 0x00470740
void EffectDustPuffs::Initialize()
{
	for (LegoS32 index = 0; index < 512; index++) {
		m_records[index] = NULL;
	}
	if (IsInitialized()) {
		ReportFatalError(
			"Line : %d\nFile : \"%s\"\nERROR : \"%s\"\n\n",
			0x2f,
			"C:\\Dev\\Lego Racers 2\\Game Code\\Effects\\Dust Puffs.cpp",
			"Object Already Initialised"
		);
	}
	m_texture =
		g_displayRenderer->CreateTextureResource("game data\\common\\textures\\Smoke\\smoke001.tga", 0, -1, 1, 1);
	m_removedCount = 0;
	m_nextIndex = 0;
	g_foyerSceneCirclePool.AddObject(this);
}

// FUNCTION: LEGORACERS2 0x004707b0
LegoBool32 EffectDustPuffs::IsInitialized()
{
	return m_texture != -1;
}

// Removes the system from the particle pool and releases its texture. Retail
// passes this object to the particle clear at 0x004707c0, which the rebuild
// declares with the character collision code's name for the same layout.
// STUB: LEGORACERS2 0x00470810
void __fastcall EffectDustPuffsShutdown(void* p_object, void*)
{
	EffectDustPuffs* puffs = (EffectDustPuffs*) p_object;
	DecompThiscallFunctionVoid(&ClearCharacterCollisionParticles, (CharacterCollisionParticleManager*) puffs);
	g_foyerSceneCirclePool.RemoveObject(puffs);
	g_displayRenderer->ReleaseTextureResourceReference(puffs->m_texture, 1);
	puffs->m_texture = -1;
}

// Retail 0x004709e0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall EffectDustPuffsDraw(void* p_object, void*)
{
	QueueEffectDraw(p_object, 0);
}

// Steps every record of the ring buffer and removes the ones whose fade has
// finished.
// Retail 0x00470850. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 __fastcall EffectDustPuffsUpdate(void* p_object, void*)
{
	EffectDustPuffs* puffs = (EffectDustPuffs*) p_object;
	LegoU32 index = puffs->m_removedCount;
	LegoU32 end = puffs->m_nextIndex;
	if (end - index >= 0x200) {
		end = index + 0x200;
	}
	for (; index < end; index++) {
		LegoU32 slot = index & 0x1ff;
		if (StepEffectDustPuff(puffs, NULL, puffs->m_records[slot]) == 0) {
			RemoveCharacterCollisionParticle((CharacterCollisionParticleManager*) puffs, NULL, slot);
		}
	}
	return 1;
}

// One dust puff lives fifteen updates: it fades in over the first five and
// out over the last ten. The record's +0x4c word is used as the update count
// here. Returns 0 when the puff is absent or finished. Retail keeps the two
// rates as function-local statics (0x00571c98 and 0x00571c90).
// STUB: LEGORACERS2 0x004708c0
LegoU32 __fastcall StepEffectDustPuff(void* p_object, void*, void* p_record)
{
	if (!DecompThiscallFunction(&IsCharacterCollisionParticleActive, (CharacterCollisionParticleManager*) p_object, p_record)) {
		return 0;
	}
	static LegoFloat fadeInRate = 0.2f;
	static LegoFloat fadeOutRate = 0.1f;
	EffectParticle* particle = (EffectParticle*) p_record;
	LegoS32 count = *(LegoS32*) &particle->m_time;
	if (count >= 0xf) {
		return 0;
	}
	LegoFloat level;
	if (count < 5) {
		level = count * fadeInRate;
	}
	else {
		level = 1.0f - (count - 5) * fadeOutRate;
	}
	// Retail rounds with fistp (round to nearest), not truncation.
	LegoFloat scaled = level * 255.0f;
	LegoS32 fade;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld scaled
		fistp fade
	}
#else
	fade = RoundToNearestEvenInt(scaled);
#endif
	if (fade < 0) {
		fade = 0;
	}
	else if (fade > 0xff) {
		fade = 0xff;
	}
	particle->m_color = ScaleEffectColor(particle->m_baseColor, fade);
	*(LegoS32*) &particle->m_time = *(LegoS32*) &particle->m_time + 1;
	return 1;
}

// Draws the live records of the ring buffer (at most the 512 before the next
// free index) as one sprite batch, using the first live record's settings.
// STUB: LEGORACERS2 0x00470a00
void __fastcall EffectDustPuffsRender(void* p_object, void*, LegoU32)
{
	EffectDustPuffs* puffs = (EffectDustPuffs*) p_object;
	CharacterCollisionParticleManager* manager = (CharacterCollisionParticleManager*) puffs;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 5);

	LegoU32 index = puffs->m_removedCount;
	LegoU32 end = puffs->m_nextIndex;
	if (end - index >= 0x200) {
		end = index + 0x200;
	}
	for (; index < end; index++) {
		void* record = puffs->m_records[index & 0x1ff];
		if (DecompThiscallFunction(&IsCharacterCollisionParticleActive, manager, record)) {
			renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
			BeginEffectSpriteBatch(renderer, record);
			for (index = puffs->m_removedCount; index < end; index++) {
				record = puffs->m_records[index & 0x1ff];
				if (DecompThiscallFunction(&IsCharacterCollisionParticleActive, manager, record)) {
					renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
					DecompThiscallVoid(&renderer->m_drawSpriteGeometry, g_displayRenderer, (RendererSpriteRecord*) record);
				}
			}
			break;
		}
	}
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 6);
}

// STUB: LEGORACERS2 0x00474330
FireWork::FireWork()
{
	m_ember.m_texture = 0;
	m_vtable = &g_fireWorkDispatch;
}

static inline AudioSourceTemplate MakeFireworkSound(const CharBuffer24& p_name, const CharBuffer128& p_path)
{
	AudioSourceTemplate source;
	source.m_ownerName = CharBuffer24("NON C OBJECT");
	source.m_sourceName = p_name;
	source.m_path = p_path;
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
	return source;
}

void __fastcall FireWorkInitialize(void* p_object, void*)
{
	((FireWork*) p_object)->Initialize();
}

// Registers the five firework sounds with the audio service, keeps their
// source records, and loads the ember texture. PS2 FireWork::Initialise.
//
// Retail keeps the five paths and five sound templates as function-local
// statics (0x00571e60..0x00572687, guard byte 0x00571ee1) and writes every
// field in line; this draft builds them through one helper.
// Retail 0x00474350. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void FireWork::Initialize()
{
	AudioService* audio = GetAudioService(1);
	CharBuffer24 names[5];
	names[0] = CharBuffer24("Launch");
	names[1] = CharBuffer24("Squeal");
	names[2] = CharBuffer24("Explode1");
	names[3] = CharBuffer24("Explode2");
	names[4] = CharBuffer24("Crackle");
	static CharBuffer128 launchPath("Game Data\\sounds\\Firework\\launch01.vag");
	static CharBuffer128 squealPath("Game Data\\sounds\\Firework\\squeal01.vag");
	static CharBuffer128 firstExplosionPath("Game Data\\sounds\\Firework\\bang04.vag");
	static CharBuffer128 secondExplosionPath("Game Data\\sounds\\Firework\\bang03.vag");
	static CharBuffer128 cracklePath("Game Data\\sounds\\Firework\\bang02.vag");
	static AudioSourceTemplate launch = MakeFireworkSound(names[0], launchPath);
	static AudioSourceTemplate squeal = MakeFireworkSound(names[1], squealPath);
	static AudioSourceTemplate firstExplosion = MakeFireworkSound(names[2], firstExplosionPath);
	static AudioSourceTemplate secondExplosion = MakeFireworkSound(names[3], secondExplosionPath);
	static AudioSourceTemplate crackle = MakeFireworkSound(names[4], cracklePath);

	DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &launch, (LegoU32) this, 0);
	DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &squeal, (LegoU32) this, 0);
	DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &firstExplosion, (LegoU32) this, 0);
	DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &secondExplosion, (LegoU32) this, 0);
	DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &crackle, (LegoU32) this, 0);

	for (LegoS32 index = 0; index < 5; index++) {
		AudioSourceRecord* sound =
			DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) this, (LPCSTR) names[index].m_data);
		m_sounds[index] = sound;
		DecompThiscallVoid(&sound->m_vtable->m_setPlaybackGains, sound, 1.0f, 1.0f);
		sound = m_sounds[index];
		DecompThiscallVoid(&sound->m_vtable->m_setMaximumGain, sound, 1.0f);
		sound = m_sounds[index];
		DecompThiscallVoid(&sound->m_vtable->m_setFlagsHigh, sound, 0x80);
		sound = m_sounds[index];
		DecompThiscallVoid(&sound->m_vtable->m_setSourceBounds, sound, 0x3f800000, 0, 0);
	}

	LegoS32 texture =
		g_displayRenderer->CreateTextureResource("game data\\common\\textures\\Firework_ember.tga", 0, -1, 1, 1);
	m_emberTexture = texture;
	m_ember.m_texture = texture;
	m_ember.m_uv[0][0] = 0.0f;
	m_ember.m_uv[0][1] = 1.0f;
	m_ember.m_uv[1][0] = 1.0f;
	m_ember.m_uv[1][1] = 0.0f;
	m_unk0x04.m_x = 0.0f;
	m_unk0x04.m_y = 0.0f;
	m_unk0x04.m_z = 0.0f;
	for (LegoS32 record = 0; record < 0x100; record++) {
		m_records[record] = NULL;
	}
	m_unk0x468 = 0;
}

// Releases the five sounds, the particle records and the ember texture.
// Retail 0x00474d20. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall FireWorkShutdown(void* p_object, void*)
{
	FireWork* firework = (FireWork*) p_object;
	AudioService* audio = GetAudioService(1);
	LegoS32 index;
	for (index = 4; index >= 0; index--) {
		DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, firework->m_sounds[index]);
	}
	for (index = 0; index < 0x100; index++) {
		g_foyerSceneCirclePool.FreeRecord(firework->m_records[index]);
		firework->m_records[index] = NULL;
	}
	g_displayRenderer->ReleaseTextureResourceReference(firework->m_emberTexture, 1);
}

// STUB: LEGORACERS2 0x004758d0
void __fastcall FireWorkDraw(void* p_object, void*)
{
	FireWork* firework = (FireWork*) p_object;
	if (firework->m_records[0] != NULL) {
		QueueEffectDraw(firework, DecompThiscallFunction(&GetModelPointSortKey, g_displayRenderer, &firework->m_unk0x04));
	}
}

// FUNCTION: LEGORACERS2 0x00475a50
EffectFireworks::EffectFireworks()
{
	for (LegoS32 index = 0; index < 4; index++) {
		m_fireworks[index] = (EffectSystemObject*) new (AllocateHeapMemory(sizeof(FireWork))) FireWork;
	}
}

// FUNCTION: LEGORACERS2 0x00475a90
void EffectFireworks::Free()
{
	for (LegoS32 index = 3; index >= 0; index--) {
		FreeHeapMemory(m_fireworks[index]);
	}
}

// STUB: LEGORACERS2 0x00475ab0
void EffectFireworks::Initialize()
{
	m_enabled = 0;
	for (LegoS32 index = 0; index < 4; index++) {
		EffectSystemObject* firework = m_fireworks[index];
		DecompThiscallVoid(&firework->m_vtable->m_initialize, firework);
	}
}

// FUNCTION: LEGORACERS2 0x00475ad0
void EffectFireworks::Shutdown()
{
	for (LegoS32 index = 0; index < 4; index++) {
		EffectSystemObject* firework = m_fireworks[index];
		DecompThiscallVoid(&firework->m_vtable->m_shutdown, firework);
	}
}

// Retail splits off the loop at 0x00475afd, which the function inventory
// lists as its own entry.
// FUNCTION: LEGORACERS2 0x00475af0
LegoU32 EffectFireworks::Update()
{
	if (m_enabled == 0) {
		return 1;
	}
	for (LegoS32 index = 0; index < 4; index++) {
		EffectSystemObject* firework = m_fireworks[index];
		DecompThiscall(EFFECT_UPDATE_SLOT(&firework->m_vtable->m_update), firework);
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x00475b20
void EffectFireworks::Draw()
{
	if (m_enabled != 0) {
		for (LegoS32 index = 0; index < 4; index++) {
			EffectSystemObject* firework = m_fireworks[index];
			DecompThiscallVoid(&firework->m_vtable->m_draw, firework);
		}
	}
}

// Retail also runs the empty constructor of the sixteen points of each trail
// through the compiler's array constructor helper (0x00401020).
// STUB: LEGORACERS2 0x00475c90
EffectFlameTrails::EffectFlameTrails()
{
	m_vtable = &g_effectSystemBaseDispatch;
	m_trailCount = 0;
	m_batch = NULL;
	m_vtable = &g_effectFlameTrailsDispatch;
}

void __fastcall EffectFlameTrailsInitialize(void* p_object, void*)
{
	((EffectFlameTrails*) p_object)->Initialize();
}

// Loads the material and the eight flame frames, then builds a draw packet of
// 0x30 vertices and 0xb4 indices: fifteen segments of three vertices, each
// joined to the next segment by four triangles. PS2
// EffectFlameTrails::Initialise.
// Retail 0x00475ce0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void EffectFlameTrails::Initialize()
{
	LegoChar path[43] = "game data\\common\\textures\\rageflame_01.tga";

	// Retail fills the record in line: zeroes through +0x2f, four 1.0f words
	// at +0x30, mode 4, no path and no callback.
	RendererAuxiliaryResourceRecord record;
	LegoS32 component;
	for (component = 0; component < 4; component++) {
		record.m_color0[component] = 0.0f;
		record.m_color1[component] = 0.0f;
		record.m_color2[component] = 0.0f;
		record.m_scaledColor1[component] = 1.0f;
	}
	record.m_mode = 4;
	record.m_callback = NULL;
	record.m_path[0] = 0;
	record.m_power = 0.0f;
	record.m_modeFactor = 0.0f;
	m_material = g_displayRenderer->AcquireAuxiliaryResource(&record, 0);

	for (LegoS32 frame = 0; frame < 8; frame++) {
		path[37] = (LegoChar) (frame + '1');
		m_textures[frame] = g_displayRenderer->CreateTextureResource(path, 0, -1, 1, 1);
	}

	RendererDrawPacketView* packet = (RendererDrawPacketView*) AllocateHeapMemory(sizeof(RendererDrawPacketView));
	if (packet != NULL) {
		packet->m_primitiveCount = 0;
		packet->m_vertexCount = 0;
		packet->m_auxiliaryRecord = 0;
		packet->m_flags = 0;
		packet->m_payload = NULL;
		packet->m_vertices = NULL;
		packet->m_indices = NULL;
		new (&packet->m_defaults) RendererDefaultRecord;
	}
	m_batch = packet;
	packet->m_vertexCount = 0x30;
	m_batch->m_primitiveCount = 0x3c;
	m_batch->m_auxiliaryRecord = (LegoS16) m_material;
	m_batch->m_flags |= 0x20;
	m_batch->m_flags |= 0x40;
	RendererDefaultRecord* defaults = &m_batch->m_defaults;
	defaults->m_unk0x00 = 0;
	defaults->m_unk0x04 = 0;
	defaults->m_unk0x07 = 1;

	defaults = &m_batch->m_defaults;
	LegoS32 texture = m_textures[0];
	if ((LegoS16) defaults->m_unk0x04 < 4) {
		RendererDefaultSlot* slot = &defaults->m_slots[(LegoS16) defaults->m_unk0x04];
		defaults->m_unk0x04++;
		slot->m_value = 0;
		slot->m_mask = (LegoU16) texture;
		slot->m_kind = 0;
		slot->m_flags = 3;
		defaults->m_unk0x00 |= 1;
	}

	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	m_batch->m_vertices = DecompThiscall(&renderer->m_createVertexBuffer, g_displayRenderer, 0xd, 0x30, 1, 1);
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	m_batch->m_indices = DecompThiscall(&renderer->m_createIndexBuffer, g_displayRenderer, 0, 0xb4);

	RendererIndexBuffer* indices = m_batch->m_indices;
	const RendererIndexBufferDispatch* indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
	if (DecompThiscall(&indexDispatch->m_lock, indices, 0, 0, 1) == 1) {
		LegoU16* output = (LegoU16*) m_batch->m_indices->m_data;
		LegoS32 base = 0;
		for (LegoS32 segment = 15; segment != 0; segment--) {
			*output++ = (LegoU16) base;
			*output++ = (LegoU16) (base + 2);
			*output++ = (LegoU16) (base + 5);
			*output++ = (LegoU16) base;
			*output++ = (LegoU16) (base + 5);
			*output++ = (LegoU16) (base + 3);
			*output++ = (LegoU16) base;
			*output++ = (LegoU16) (base + 1);
			*output++ = (LegoU16) (base + 4);
			*output++ = (LegoU16) base;
			*output++ = (LegoU16) (base + 4);
			*output++ = (LegoU16) (base + 3);
			base += 3;
		}
		indices = m_batch->m_indices;
		indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
		DecompThiscallVoid(&indexDispatch->m_unlock, indices, 1, 1);
	}

	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_prepareDrawPlan, g_displayRenderer, (RendererStagePlanRequest*) m_batch);
	Reset();
}

// Releases the draw packet, the eight frame textures and the material.
// Retail 0x00475fe0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall EffectFlameTrailsShutdown(void* p_object, void*)
{
	EffectFlameTrails* trails = (EffectFlameTrails*) p_object;
	RendererDrawPacketView* packet = trails->m_batch;
	if (packet != NULL) {
		packet->ReleaseRendererDrawPacket();
		FreeHeapMemory(packet);
	}
	trails->m_batch = NULL;
	for (LegoS32 frame = 7; frame >= 0; frame--) {
		g_displayRenderer->ReleaseTextureResourceReference(trails->m_textures[frame], 1);
	}
	g_displayRenderer->ReleaseAuxiliaryResource(trails->m_material);
}

// PS2 EffectFlameTrails::Reset (low confidence).
// STUB: LEGORACERS2 0x00476040
void EffectFlameTrails::Reset()
{
	m_trailCount = 0;
	m_frame = 0;
	// The parentheses are not redundant for VC6: they change the generated code.
	LegoFloat step = (g_simulationStepMilliseconds * 0.0125f) * 65536.0f;
	m_frameLimit = 0x80000;
	m_frameStep = RoundFloatToInt(step);
	m_fadesDirty = 0;
}

void __fastcall EffectFlaresInitialize(void* p_object, void*)
{
	((EffectFlares*) p_object)->Initialize();
}

// Advances the flame animation frame, ages every trail point, and removes
// trails whose points have all expired. A removed trail is overwritten by
// the last one; links to the removed trail are cleared and links to the
// moved one are redirected.
// Retail 0x00476090. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 __fastcall EffectFlameTrailsUpdate(void* p_object, void*)
{
	EffectFlameTrails* trails = (EffectFlameTrails*) p_object;
	LegoFloat step = g_simulationStepSeconds;
	trails->m_frame += trails->m_frameStep;
	if (trails->m_frame >= trails->m_frameLimit) {
		trails->m_frame -= trails->m_frameLimit;
	}
	trails->m_batch->m_defaults.m_slots[0].m_mask = (LegoU16) trails->m_textures[trails->m_frame >> 16];

	EffectFlameTrails::Trail* trail = trails->m_trails;
	for (LegoS32 index = 0; index < trails->m_trailCount; index++, trail++) {
		LegoU32 alive = 0;
		for (LegoS32 point = 0; point < trail->m_pointCount; point++) {
			LegoFloat* life = &trail->m_points[point].m_life;
			*life -= step;
			if (*(LegoU32*) life & 0x80000000) {
				*(LegoU32*) life = 0;
			}
			alive |= *(LegoU32*) life;
		}
		if (alive != 0) {
			continue;
		}
		LegoS32 count = trails->m_trailCount;
		if (count > 1) {
			EffectFlameTrails::Trail* last = &trails->m_trails[count - 1];
			EffectFlameTrails::Trail* other = trails->m_trails;
			for (LegoS32 scan = 0; scan < trails->m_trailCount; scan++, other++) {
				if (other == trail) {
					continue;
				}
				if (other->m_links[0] == trail) {
					other->m_links[0] = NULL;
				}
				else if (other->m_links[0] == last) {
					other->m_links[0] = trail;
				}
				if (other->m_links[1] == trail) {
					other->m_links[1] = NULL;
				}
				else if (other->m_links[1] == last) {
					other->m_links[1] = trail;
				}
			}
			memcpy(trail, last, sizeof(EffectFlameTrails::Trail));
		}
		trails->m_trailCount--;
		index--;
		trail--;
	}
	return 1;
}

// STUB: LEGORACERS2 0x004761e0
void __fastcall EffectFlameTrailsDraw(void* p_object, void*)
{
	EffectFlameTrails* trails = (EffectFlameTrails*) p_object;
	if (trails->m_trailCount > 0) {
		RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
		QueueEffectDraw(trails, ((queue->m_bucketCount - 1) << queue->m_bucketShift) - 1);
	}
}

// Trail points (flame trails and footsteps) live 3 s and are at most 3 units
// apart (defined at the end of the file, read from memory; the footstep
// trails in game/character/characterfootsteptrail.cpp read them too).
extern const LegoFloat g_characterTrailLifetime;
extern const LegoFloat g_characterTrailSegmentLength;

// Values derived at start-up (markers in core/runtime/staticinitializers.h).
// A flame trail point fades out over the last 0.9 s of its life (3 s, or
// 1.5 s for a fast car's streak); the other three are never read.
// GLOBAL: LEGORACERS2 0x00572688
static LegoFloat g_characterTrailFadeStart = g_characterTrailLifetime - g_characterTrailLifetime * 0.05f;
// GLOBAL: LEGORACERS2 0x0057268c
static LegoFloat g_flameTrailFadeTime = g_characterTrailLifetime * 0.3f;
// GLOBAL: LEGORACERS2 0x00572698
static LegoFloat g_characterTrailInverseSegment = 1.0f / g_characterTrailSegmentLength;
// GLOBAL: LEGORACERS2 0x00572694
static LegoFloat g_characterTrailSegmentSquared = g_characterTrailSegmentLength * g_characterTrailSegmentLength;

static inline LegoFloat MinimumEffectValue(LegoFloat p_first, LegoFloat p_second)
{
	return p_first < p_second ? p_first : p_second;
}

// Rounds like retail's fistp (round to nearest) and clamps to a colour level.
static inline LegoU32 RoundEffectLevel(LegoFloat p_value)
{
	LegoS32 level;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld p_value
		fistp level
	}
#else
	level = RoundToNearestEvenInt(p_value);
#endif
	if (level < 0) {
		return 0;
	}
	if (level > 0xff) {
		return 0xff;
	}
	return (LegoU32) level;
}

// Writes one vertex at the buffer's cursor and moves the cursor on.
inline static void WriteFlameTrailVertex(
	RendererVertexBuffer* p_vertices,
	const Vector3* p_position,
	LegoU32 p_color,
	const RendererTextureCoordinate* p_uv
)
{
	const RendererVertexBufferDispatch* buffer = (const RendererVertexBufferDispatch*) p_vertices->m_vtable;
	DecompThiscallVoid(&buffer->m_setCurrentPosition, p_vertices, p_position);
	DecompThiscallVoid(&buffer->m_setCurrentColor, p_vertices, (const LegoU32*) &p_color);
	DecompThiscallVoid(&buffer->m_setCurrentTextureCoordinate, p_vertices, 0, p_uv);
	DecompThiscallVoid(&buffer->m_advanceCursor, p_vertices);
}

// Slot +0x0c, called back by the draw list: draws every trail of two or more
// points as a white ribbon. Each point gives three vertices: the point itself
// on the ground (texture v 0) and two raised by the trail's height (style *
// 0.75) and pushed out sideways by the point's edge (v 0.9). The brightness
// fades with the point's remaining life and with the distance from either
// end of the trail chain (the start fade, and the head fade recomputed here
// when a point was added); the raised edge is lowered towards the ends the
// same way, but only down to half height at the head.
// STUB: LEGORACERS2 0x00476220
void __fastcall EffectFlameTrailsRender(void* p_object, void*, LegoU32)
{
	LegoFloat nextLength;
	EffectFlameTrails* trails = (EffectFlameTrails*) p_object;
	RendererVertexBuffer* vertices = trails->m_batch->m_vertices;
	RendererTextureCoordinate groundUv;
	groundUv.m_u = 0.0f;
	groundUv.m_v = 0.0f;
	RendererTextureCoordinate edgeUv;
	edgeUv.m_u = 0.0f;
	edgeUv.m_v = 0.9f;

	// Head fades: walk each chain from its newest trail back to its oldest,
	// adding 0.2 a unit of length.
	if (trails->m_fadesDirty == 1) {
		trails->m_fadesDirty = 0;
		EffectFlameTrails::Trail* newest = trails->m_trails;
		for (LegoS32 index = 0; index < trails->m_trailCount; index++, newest++) {
			if (newest->m_links[1] != NULL) {
				continue;
			}
			LegoFloat fade = 0.0f;
			EffectFlameTrails::Trail* trail = newest;
			while (trail != NULL) {
				LegoS32 point = trail->m_pointCount - 1;
				while (point > 0) {
					fade += trail->m_points[point].m_length * 0.2f;
					point -= 1;
				}
				trail->m_headFade = fade;
				trail = trail->m_links[0];
			}
		}
	}

	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	Vector3 noLight;
	noLight.m_x = 0.0f;
	noLight.m_y = 0.0f;
	noLight.m_z = 0.0f;
	LegoU32 lights[4] = {0, 0, 0, 0};
	DecompThiscallVoid(
		&renderer->m_selectLights,
		g_displayRenderer,
		(const Vector3*) &noLight,
		0.0f,
		(LegoU32) 0,
		lights
	);
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyDefaultWorldTransform, g_displayRenderer);

	EffectFlameTrails::Trail* trail = trails->m_trails;
	for (LegoS32 index = 0; index < trails->m_trailCount; index++, trail++) {
		LegoS32 count = trail->m_pointCount;
		if (count < 2) {
			continue;
		}
		const RendererVertexBufferDispatch* buffer = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		if (DecompThiscall(&buffer->m_lock, vertices, 0, count * 3, (LegoU32) 1, (LegoU32) 1) != 1) {
			continue;
		}
		groundUv.m_u = trail->m_textureOffset;
		edgeUv.m_u = trail->m_textureOffset;
		LegoFloat headFade = trail->m_headFade;
		LegoFloat startFade = trail->m_startFade;
		LegoFloat height = (LegoFloat) trail->m_style * 0.75f;
		DecompThiscallVoid(&buffer->m_setCursor, vertices, 0);

		const EffectFlameTrails::Point* point = trail->m_points;
		LegoS32 remaining = count - 1;
		while (remaining >= 0) {
			LegoFloat brightness = 1.0f;
			if (point->m_life < g_flameTrailFadeTime) {
				brightness = 1.0f / g_flameTrailFadeTime * point->m_life;
			}
			brightness *= MinimumEffectValue(MinimumEffectValue(startFade, headFade), 1.0f);
			LegoFloat headLift = headFade > 0.5f ? headFade : 0.5f;
			LegoFloat lift = MinimumEffectValue(MinimumEffectValue(startFade, headLift), 1.0f) * height;
			LegoU32 color = ScaleEffectColor(0xffffffff, RoundEffectLevel(brightness * 255.0f));

			WriteFlameTrailVertex(vertices, &point->m_position, color, &groundUv);
			Vector3 edge;
			edge.m_x = point->m_edge.m_x + point->m_position.m_x;
			edge.m_y = point->m_position.m_y + lift;
			edge.m_z = point->m_edge.m_z + point->m_position.m_z;
			WriteFlameTrailVertex(vertices, &edge, color, &edgeUv);
			edge.m_x = point->m_position.m_x - point->m_edge.m_x;
			edge.m_z = point->m_position.m_z - point->m_edge.m_z;
			WriteFlameTrailVertex(vertices, &edge, color, &edgeUv);

			// Step to the next point. Retail also advances the texture u after
			// the last point, reading one record past it; the value is unused.
			if (remaining > 0) {
				nextLength = point[1].m_length;
				groundUv.m_u += 0.25f * nextLength;
				edgeUv.m_u = groundUv.m_u;
				startFade += 0.05f * nextLength;
				headFade -= 0.2f * nextLength;
			}
			remaining--;
			point++;
		}
		DecompThiscallVoid(&buffer->m_unlock, vertices, (LegoU32) 1);
		trails->m_batch->m_vertexCount = (LegoU16) (3 * count);
		trails->m_batch->m_primitiveCount = (LegoU16) ((count - 1) * 4);
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		DecompThiscallVoid(&renderer->m_drawRendererPacket, g_displayRenderer, trails->m_batch);
	}
}

// STUB: LEGORACERS2 0x00476f30
void EffectFlares::Initialize()
{
	for (LegoS32 kind = 0; kind < 3; kind++) {
		SetTextureLoaded(kind, TRUE);
	}
	m_count = 0;
	m_unk0x1814 = 0;
	for (LegoS32 index = 0; index < 0x100; index++) {
		m_entries[index].m_record = NULL;
		m_entries[index].m_object = NULL;
	}
}

void __fastcall EffectFlaresShutdown(void* p_object, void*)
{
	((EffectFlares*) p_object)->Shutdown();
}

// Retail 0x00476f70. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void EffectFlares::Shutdown()
{
	for (LegoS32 index = 0; index < 0x100; index++) {
		g_foyerSceneCirclePool.FreeRecord(m_entries[index].m_record);
		m_entries[index].m_record = NULL;
	}
	m_count = 0;
	for (LegoS32 kind = 2; kind >= 0; kind--) {
		SetTextureLoaded(kind, FALSE);
	}
}

// Counts the entries that hold a record and discards the count.
// Retail 0x00476fc0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 __fastcall EffectFlaresUpdate(void* p_object, void*)
{
	EffectFlares* flares = (EffectFlares*) p_object;
	for (LegoS32 index = 0; index < flares->m_count; index++) {
		if (flares->m_entries[index].m_record == NULL) {
			break;
		}
	}
	return 1;
}

// Moves every attached flare to its object, gives each flare a rotation step
// (0..255) from its projected position, and queues its particle record for
// drawing (kind 2).
// STUB: LEGORACERS2 0x00476ff0
void __fastcall EffectFlaresDraw(void* p_object, void*)
{
	EffectFlares* flares = (EffectFlares*) p_object;
	LegoFloat turn;
	EffectParticle* record;
	if (flares->m_count == 0) {
		return;
	}
	EffectFlares::Entry* entry = flares->m_entries;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_updateTransformCache, g_displayRenderer);
	for (LegoS32 index = 0; index != flares->m_count; index++, entry++) {
		record = (EffectParticle*) entry->m_record;
		if (record == NULL) {
			continue;
		}
		if (entry->m_object) {
			flares->UpdateEntryPosition(entry);
		}
		Vector3 projected;
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		DecompThiscall(&renderer->m_transformProjectedPoint, g_displayRenderer, &record->m_position, &projected);
		turn = (projected.m_x + projected.m_y) * 3.14159274f * 0.5f * (256.0f / (3.14159274f + 3.14159274f));
		record->m_rotationStep = RoundFloatToInt(turn) & 0xff;
		QueueEffectDrawOfKind(2, record, DecompThiscallFunction(&GetModelPointSortKey, g_displayRenderer, &record->m_position));
	}
}

// Loads or releases one of the three flare textures.
// FUNCTION: LEGORACERS2 0x004770d0
void EffectFlares::SetTextureLoaded(LegoS32 p_kind, LegoBool32 p_load)
{
	if (p_load) {
		switch (p_kind) {
		case 0:
			m_textures[0] =
				g_displayRenderer->CreateTextureResource("game data\\common\\textures\\bh_flare.tga", 0, -1, 1, 1);
			break;
		case 1:
			m_textures[1] = g_displayRenderer->CreateTextureResource(
				"Game Data\\Common\\Effects\\Common\\Textures\\flares\\light_flare.tga",
				0,
				-1,
				1,
				1
			);
			break;
		case 2:
			m_textures[2] = g_displayRenderer->CreateTextureResource(
				"Game Data\\Common\\Effects\\Common\\Textures\\flares\\floaty_flare.tga",
				0,
				-1,
				1,
				1
			);
			break;
		}
	}
	else {
		g_displayRenderer->ReleaseTextureResourceReference(m_textures[p_kind], 1);
	}
}

// Places a flare at its object's position plus the entry's offset turned by
// the object's orientation. The orientation and position are read from the
// object's +0x48 pointer at +0x8c and +0x9c.
// STUB: LEGORACERS2 0x00477440
void EffectFlares::UpdateEntryPosition(Entry* p_entry)
{
	Vector3 offset = p_entry->m_offset;
	LegoU8* body = (LegoU8*) p_entry->m_object->m_unk0x48;
	Matrix3 orientation;
	orientation.FUN_004a4d30((const LegoFloat*) (body + 0x8c));
	offset.FUN_004a4e00(&orientation);
	body = (LegoU8*) p_entry->m_object->m_unk0x48;
	const Vector3* origin = (const Vector3*) (body + 0x9c);
	EffectParticle* record = (EffectParticle*) p_entry->m_record;
	Vector3 position;
	position.m_x = offset.m_x + origin->m_x;
	position.m_y = offset.m_y + origin->m_y;
	position.m_z = offset.m_z + origin->m_z;
	record->m_position = position;
}

// Retail sets the abstract base table first and calls the compiler's array
// constructor helper (0x00401020) for the UV pairs of each frame.
// STUB: LEGORACERS2 0x00477550
GeyserObject::GeyserObject()
{
	m_vtable = &g_effectSystemBaseDispatch;
	m_unk0x04 = 4.0f;
	for (LegoS32 frame = 0; frame < 4; frame++) {
		new (&m_frames[frame]) EffectSpriteFrame;
	}
	m_vtable = &g_geyserObjectDispatch;
}

void __fastcall GeyserObjectInitialize(void* p_object, void*)
{
	((GeyserObject*) p_object)->Initialize();
}

// Loads the four geyser textures and registers the geyser with the particle
// pool. PS2 GeyserObject::Initialise.
// Retail 0x004775a0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void GeyserObject::Initialize()
{
	static const LegoChar* const paths[4] = {
		"game data\\common\\textures\\geyser01.tga",
		"game data\\common\\textures\\geyser02.tga",
		"game data\\common\\textures\\geyser03.tga",
		"game data\\common\\textures\\geyser04.tga"
	};
	m_unk0x28 = 0;
	m_unk0x2c = 0;
	for (LegoS32 frame = 0; frame < 4; frame++) {
		LegoS32 texture = g_displayRenderer->CreateTextureResource(paths[frame], 0, -1, 1, 1);
		m_textures[frame] = texture;
		m_frames[frame].m_texture = texture;
		m_frames[frame].m_uv[0][0] = 0.0f;
		m_frames[frame].m_uv[0][1] = 1.0f;
		m_frames[frame].m_uv[1][0] = 1.0f;
		m_frames[frame].m_uv[1][1] = 0.0f;
	}
	for (LegoS32 index = 0; index < 0x80; index++) {
		m_unk0x38[index] = 0;
	}
	m_unk0x08 = 0;
	g_foyerSceneCirclePool.AddObject(this);
}

// Returns every particle record, releases the four textures and leaves the
// particle pool.
// STUB: LEGORACERS2 0x004777a0
void __fastcall GeyserObjectShutdown(void* p_object, void*)
{
	GeyserObject* geyser = (GeyserObject*) p_object;
	for (LegoS32 index = 0; index < 0x80; index++) {
		g_foyerSceneCirclePool.FreeRecord(geyser->m_unk0x38[index]);
		geyser->m_unk0x38[index] = NULL;
	}
	for (LegoS32 frame = 3; frame >= 0; frame--) {
		g_displayRenderer->ReleaseTextureResourceReference(geyser->m_textures[frame], 1);
	}
	g_foyerSceneCirclePool.RemoveObject(geyser);
}

// A geyser droplet: the shared particle record with the geyser's own fields
// from +0x50.
struct GeyserDroplet {
	Vector3 m_velocity;            // 0x00
	LegoU32 m_baseColor;           // 0x0c
	Vector3 m_position;            // 0x10
	LegoU32 m_color;               // 0x1c
	EffectSpriteFrame m_frame;     // 0x20
	LegoFloat m_unk0x34;           // 0x34
	LegoFloat m_width;             // 0x38, shrinks with age
	LegoFloat m_height;            // 0x3c, stretched by speed
	undefined m_unk0x40[0x4c - 0x40];
	LegoFloat m_age;               // 0x4c
	LegoFloat m_spread;            // 0x50, 0 when free; grows to 1 while falling
	LegoFloat m_spreadX;           // 0x54, sideways speed at full spread
	LegoFloat m_spreadZ;           // 0x58
	LegoFloat m_strength;          // 0x5c, the geyser's strength at launch
};
DECOMP_STATIC_ASSERT(offsetof(GeyserDroplet, m_age) == 0x4c);

// The geyser's animation step, counted on every update of any geyser.
// Retail 0x005726c4.
static LegoU32 g_geyserUpdateCount;

void __fastcall AddCharacterCollisionParticle(CharacterCollisionParticleManager*, void*, const Vector3*, const LegoU32*, LegoFloat, LegoU32); // 470ad0

// Queues a grey dust puff (colour 0x00404040) of a random size in
// [p_base + 0.5, p_base + 1).
inline void AddGeyserSpray(const Vector3* p_position, LegoFloat p_base)
{
	LegoU32 color = 0x00404040;
	LegoFloat random = (NextEffectRandom() - 1.0f) * 0.5f + 0.5f;
	CharacterCollisionParticleManager* puffs =
		*(CharacterCollisionParticleManager**) ((LegoU8*) g_gameController.m_effectsManager + 0x78);
	AddCharacterCollisionParticle(puffs, NULL, p_position, &color, random + p_base, *(LegoU32*) &random);
}

LegoU32 __fastcall GeyserObjectUpdate(void* p_object, void*)
{
	return ((GeyserObject*) p_object)->Update();
}

// Runs the geyser's cycle (rest, rise, erupt, die down) and moves its 128
// droplets. Live droplets fly under gravity and the wind and spray dust when
// they rise fast; at most one free droplet is relaunched from the vent each
// update while the geyser is not resting. Returns 0 when the geyser has no
// records. Retail 0x00477830. Not annotated: the address is missing from the
// tracked function inventory (see docs/fork-notes.md).
LegoU32 GeyserObject::Update()
{
	GameRandomState* random = GetGameRandomState();
	LegoFloat target = GetFoyerSceneRandomUnit(&random->m_floatStreams[1], NULL) * 0.3f + 0.7f;
	GameIntegerRandom* integers = &GetGameRandomState()->m_integerStreams[1];
	integers->m_state = integers->m_state * integers->m_multiplier + integers->m_increment;
	LegoU32 roll = integers->m_state & 0x7f;
	Vector3 launch;
	launch.m_x = 0.0f;
	launch.m_y = m_unk0x28 * m_unk0x2c;
	launch.m_z = 0.0f;
	if (m_unk0x38[0] == NULL) {
		return 0;
	}
	g_geyserUpdateCount++;

	switch (m_unk0x08) {
	case 2:
		m_unk0x30 -= g_simulationStepSeconds;
		if (roll > 0x78) {
			m_unk0x2c = m_unk0x2c > target ? target : m_unk0x2c;
		}
		if (m_unk0x30 <= 0.0f) {
			m_unk0x30 = 30.0f;
			m_unk0x34 = 10.0f;
			m_unk0x08 = 3;
			break;
		}
		// Still erupting: keep rising as in phase 1.
	case 1:
		if (m_unk0x2c < 1.0f) {
			m_unk0x2c += 0.01f;
		}
		else {
			m_unk0x08 = 2;
			m_unk0x2c = 1.0f;
		}
		break;
	case 3:
		if (m_unk0x2c > 0.0f) {
			m_unk0x2c -= 0.005f;
		}
		else {
			m_unk0x08 = 0;
			m_unk0x2c = 0.0f;
		}
		break;
	default:
		m_unk0x34 -= g_simulationStepSeconds;
		if (m_unk0x34 <= 0.0f) {
			m_unk0x08 = 1;
		}
		break;
	}

	LegoBool32 launched = FALSE;
	for (LegoS32 index = 0; index < 0x80; index++) {
		GeyserDroplet* droplet = (GeyserDroplet*) m_unk0x38[index];
		if (droplet->m_spread > 0.0f) {
			droplet->m_age += g_simulationStepSeconds;
			if (!(droplet->m_age < m_unk0x04)) {
				droplet->m_spread = 0.0f;
				continue;
			}
			LegoU8* color = (LegoU8*) &droplet->m_color;
			if (color[LR2_WORD_BYTE(2)] > 0) {
				color[LR2_WORD_BYTE(2)]--;
			}
			if (color[LR2_WORD_BYTE(1)] > 0) {
				color[LR2_WORD_BYTE(1)]--;
			}
			if (color[LR2_WORD_BYTE(0)] > 0) {
				color[LR2_WORD_BYTE(0)]--;
			}

			Vector3 previous = droplet->m_position;
			droplet->m_position.m_x += droplet->m_velocity.m_x;
			droplet->m_position.m_y += droplet->m_velocity.m_y;
			droplet->m_position.m_z += droplet->m_velocity.m_z;
			Vector3 moved;
			moved.m_x = droplet->m_position.m_x - previous.m_x;
			moved.m_y = droplet->m_position.m_y - previous.m_y;
			moved.m_z = droplet->m_position.m_z - previous.m_z;
			LegoFloat distanceSquared = moved.Dot(&moved);
			droplet->m_width = (4.0f - droplet->m_age) * 0.2857142984867096f;
			droplet->m_height = (LegoFloat) sqrt(distanceSquared) * 3.0f;

			EffectRandomVectors* wind = ((EffectsManager*) g_gameController.m_effectsManager)->m_randomVectors;
			droplet->m_velocity.m_x = droplet->m_velocity.m_x - wind->m_previous.m_x * 30.0f + wind->m_current.m_x * 30.0f;
			droplet->m_velocity.m_y = droplet->m_velocity.m_y - wind->m_previous.m_y * 30.0f + wind->m_current.m_y * 30.0f;
			droplet->m_velocity.m_z = droplet->m_velocity.m_z - wind->m_previous.m_z * 30.0f + wind->m_current.m_z * 30.0f;
			if (droplet->m_velocity.m_y > 0.5f) {
				integers = &GetGameRandomState()->m_integerStreams[1];
				integers->m_state = integers->m_state * integers->m_multiplier + integers->m_increment;
				if ((LegoU8) (integers->m_state & 0x7f) > 0x78) {
					AddGeyserSpray(&droplet->m_position, 1.0f);
				}
			}

			LegoFloat strength = m_unk0x08 == 3 ? 1.0f : droplet->m_strength;
			if (strength * 0.8f > droplet->m_velocity.m_y) {
				if (droplet->m_spread <= 1.0f) {
					droplet->m_spread += 0.05f;
				}
				droplet->m_velocity.m_x = droplet->m_spreadX * droplet->m_spread;
				droplet->m_velocity.m_z = droplet->m_spreadZ * droplet->m_spread;
			}
			droplet->m_velocity.m_y -= 0.0165f;
		}
		else if (!launched && m_unk0x08 != 0) {
			Vector3 vent = m_position;
			vent.m_y -= droplet->m_spreadZ;
			droplet->m_position = vent;
			integers = &GetGameRandomState()->m_integerStreams[1];
			integers->m_state = integers->m_state * integers->m_multiplier + integers->m_increment;
			LegoU32 color = droplet->m_baseColor;
			((LegoU8*) &color)[LR2_WORD_BYTE(0)] = (LegoU8) ((integers->m_state & 0x7f) + 0x80);
			droplet->m_color = color;
			if ((index & 0xf) == 0) {
				AddGeyserSpray(&vent, 2.0f);
			}
			droplet->m_velocity = launch;
			droplet->m_frame = m_frames[g_geyserUpdateCount & 3];
			droplet->m_age = 0.0f;
			droplet->m_spread = 0.1f;
			droplet->m_spreadX = (NextEffectRandom() - 1.0f) * 0.2f - 0.1f;
			droplet->m_spreadZ = (NextEffectRandom() - 1.0f) * 0.2f - 0.1f;
			launched = TRUE;
			droplet->m_strength = m_unk0x2c;
		}
	}
	return 1;
}

// STUB: LEGORACERS2 0x00477f20
void __fastcall GeyserObjectDraw(void* p_object, void*)
{
	GeyserObject* geyser = (GeyserObject*) p_object;
	if (geyser->m_unk0x38[0] != 0) {
		QueueEffectDraw(geyser, DecompThiscallFunction(&GetModelPointSortKey, g_displayRenderer, &geyser->m_position));
	}
}

// FUNCTION: LEGORACERS2 0x00477fd0
EffectGeysers::EffectGeysers()
{
	for (LegoS32 index = 0; index < 8; index++) {
		m_geysers[index] = (EffectSystemObject*) new (AllocateHeapMemory(sizeof(GeyserObject))) GeyserObject;
	}
}

// FUNCTION: LEGORACERS2 0x00478010
void EffectGeysers::Free()
{
	for (LegoS32 index = 7; index >= 0; index--) {
		FreeHeapMemory(m_geysers[index]);
	}
}

// STUB: LEGORACERS2 0x00478030
void EffectGeysers::Initialize()
{
	m_unk0x00 = 0;
	for (LegoS32 index = 0; index < 8; index++) {
		EffectSystemObject* geyser = m_geysers[index];
		DecompThiscallVoid(&geyser->m_vtable->m_initialize, geyser);
	}
}

// FUNCTION: LEGORACERS2 0x00478050
void EffectGeysers::Shutdown()
{
	for (LegoS32 index = 7; index >= 0; index--) {
		EffectSystemObject* geyser = m_geysers[index];
		DecompThiscallVoid(&geyser->m_vtable->m_shutdown, geyser);
	}
}

// FUNCTION: LEGORACERS2 0x00478070
LegoU32 EffectGeysers::Update()
{
	for (LegoS32 index = 0; index < 8; index++) {
		EffectSystemObject* geyser = m_geysers[index];
		DecompThiscall(EFFECT_UPDATE_SLOT(&geyser->m_vtable->m_update), geyser);
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x00478090
void EffectGeysers::Draw()
{
	for (LegoS32 index = 0; index < 8; index++) {
		EffectSystemObject* geyser = m_geysers[index];
		DecompThiscallVoid(&geyser->m_vtable->m_draw, geyser);
	}
}

// STUB: LEGORACERS2 0x00479e80
EffectSkidmarkQuad::EffectSkidmarkQuad()
{
	m_left.m_x = 0.0f;
	m_left.m_y = 0.0f;
	m_left.m_z = 0.0f;
	m_right.m_x = 0.0f;
	m_right.m_y = 0.0f;
	m_right.m_z = 0.0f;
	m_color = 0;
	m_width = 0.0f;
	m_center.m_x = 0.0f;
	m_center.m_y = 0.0f;
	m_center.m_z = 0.0f;
	m_active = 0;
	m_quad = 0;
	m_textureV = 0.0f;
	m_side.m_x = 0.0f;
	m_side.m_y = 0.0f;
	m_side.m_z = 0.0f;
	m_step.m_x = 0.0f;
	m_step.m_y = 0.0f;
	m_step.m_z = 0.0f;
}

// FUNCTION: LEGORACERS2 0x0047a2b0
LegoBool32 __cdecl IsEffectQuadCountPowerOfTwo(LegoS32 p_count)
{
	if (p_count == 0) {
		return TRUE;
	}
	while ((p_count & 1) == 0) {
		p_count >>= 1;
	}
	return (p_count & ~1) == 0;
}

// STUB: LEGORACERS2 0x0047a2d0
EffectSkidmarks::EffectSkidmarks(LegoS32 p_kind, LegoS32 p_maxQuads, LegoS32 p_unk0x14)
{
	m_kind = p_kind;
	m_unk0x14 = p_unk0x14;
	m_vtable = &g_effectSkidmarksDispatch;
	m_unk0x30 = 0;
	m_unk0x08 = 0;
	m_unk0x0c = 0;
	m_maxQuads = p_maxQuads;
	m_quadMask = p_maxQuads - 1;
	m_quads = NULL;
	m_batch = NULL;
	if (!IsEffectQuadCountPowerOfTwo(p_maxQuads)) {
		ReportFatalError("MaxQuads in Skidmark should be power of 2.");
	}
}

// Zeroes every vertex of the system's quad buffer.
// STUB: LEGORACERS2 0x0047a330
void EffectSkidmarks::Reset()
{
	m_unk0x08 = 0;
	m_unk0x0c = 0;
	RendererVertexBuffer* vertices = m_batch->m_vertices;
	const RendererVertexBufferDispatch* dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	LegoS32 count = m_maxQuads * 4;
	if (DecompThiscall(&dispatch->m_lock, vertices, 0, count, 1, 0) == 1) {
		dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		DecompThiscallVoid(&dispatch->m_setCursor, vertices, 0);
		for (; count > 0; count--) {
			Vector3 position;
			position.m_x = 0.0f;
			position.m_y = 0.0f;
			position.m_z = 0.0f;
			dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&dispatch->m_setCurrentPosition, vertices, &position);
			LegoU32 color = 0;
			dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&dispatch->m_setCurrentColor, vertices, &color);
			RendererTextureCoordinate coordinate;
			coordinate.m_u = 0.0f;
			coordinate.m_v = 0.0f;
			dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&dispatch->m_setCurrentTextureCoordinate, vertices, 0, &coordinate);
			dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&dispatch->m_advanceCursor, vertices);
		}
		dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		DecompThiscallVoid(&dispatch->m_unlock, vertices, 1);
	}
}

void __fastcall EffectSkidmarksInitialize(void* p_object, void*)
{
	((EffectSkidmarks*) p_object)->Initialize();
}

// Allocates the quad records, loads the material and the textures for the
// system's kind, and builds a draw packet with four vertices and six indices
// (two triangles: 0,1,2 and 2,1,3) per quad. PS2 EffectSkidmarks::Initialise.
// STUB: LEGORACERS2 0x0047a3f0
void EffectSkidmarks::Initialize()
{
	if (IsInitialized()) {
		ReportFatalError("Skidmark Effects already initialised.");
	}

	LegoS32 quadCount = m_unk0x14;
	EffectSkidmarkQuad* quads = (EffectSkidmarkQuad*) AllocateHeapMemory(quadCount * sizeof(EffectSkidmarkQuad));
	if (quads != NULL) {
		for (LegoS32 quad = 0; quad < quadCount; quad++) {
			new (&quads[quad]) EffectSkidmarkQuad;
		}
	}
	m_quads = quads;
	m_unk0x0c = 0;
	m_unk0x08 = 0;

	RendererMaterialProperties material;
	material.m_color0 = 0;
	material.m_color1 = 0;
	material.m_color2 = 0;
	material.m_color1Scale = 0.0f;
	material.m_modeFactor = 1.0f;
	material.m_mode = 6;
	material.m_powerScale = 0.0f;
	m_material = g_displayRenderer->LoadRendererMaterial(&material, 0);

	switch (m_kind) {
	case 0:
		m_texture = g_displayRenderer->CreateTextureResource(
			"Game Data\\Common\\Effects\\Common\\Textures\\Roadmarks\\Skidmark1.tga",
			0,
			-1,
			1,
			1
		);
		break;
	case 1:
		m_texture = g_displayRenderer
						->CreateTextureResource("Game Data\\Common\\Textures\\CorkScrew_Furrow_01.tga", 0, -1, 1, 1);
		m_secondTexture = g_displayRenderer
							  ->CreateTextureResource("Game Data\\Common\\Textures\\CorkScrew_Furrow_02.tga", 0, -1, 1, 1);
		break;
	case 2:
		m_texture = g_displayRenderer
						->CreateTextureResource("Game Data\\Common\\Textures\\Ice_Cracks\\IceCracks.tga", 0, -1, 1, 1);
		break;
	}

	RendererDrawPacketView* packet = (RendererDrawPacketView*) AllocateHeapMemory(sizeof(RendererDrawPacketView));
	if (packet != NULL) {
		packet->m_primitiveCount = 0;
		packet->m_vertexCount = 0;
		packet->m_auxiliaryRecord = 0;
		packet->m_flags = 0;
		packet->m_payload = NULL;
		packet->m_vertices = NULL;
		packet->m_indices = NULL;
		new (&packet->m_defaults) RendererDefaultRecord;
	}
	m_batch = packet;

	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	LegoS32 indexCount = m_maxQuads * 6;
	m_batch->m_vertices = DecompThiscall(&renderer->m_createVertexBuffer, g_displayRenderer, 0xd, m_maxQuads * 4, 1, 1);
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	m_batch->m_indices = DecompThiscall(&renderer->m_createIndexBuffer, g_displayRenderer, 0, indexCount);
	m_batch->m_auxiliaryRecord = (LegoS16) m_material;
	m_batch->m_flags |= 0x40;
	m_batch->m_flags |= 1;
	RendererDefaultRecord* defaults = &m_batch->m_defaults;
	defaults->m_unk0x00 = 0;
	defaults->m_unk0x04 = 0;
	defaults->m_unk0x07 = 1;

	defaults = &m_batch->m_defaults;
	LegoS32 texture = m_texture;
	if ((LegoS16) defaults->m_unk0x04 < 4) {
		RendererDefaultSlot* slot = &defaults->m_slots[(LegoS16) defaults->m_unk0x04];
		defaults->m_unk0x04++;
		slot->m_value = 0;
		slot->m_mask = (LegoU16) texture;
		slot->m_kind = 0;
		slot->m_flags = 3;
		defaults->m_unk0x00 |= 1;
	}

	LegoU16 pattern[6];
	pattern[5] = 3;
	RendererIndexBuffer* indices = m_batch->m_indices;
	pattern[0] = 0;
	pattern[1] = 1;
	pattern[2] = 2;
	pattern[3] = 2;
	pattern[4] = 1;
	const RendererIndexBufferDispatch* indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
	if (DecompThiscall(&indexDispatch->m_lock, indices, 0, 0, 1) == 1) {
		LegoU16* output = (LegoU16*) indices->m_data;
		for (LegoS32 quad = 0; quad < m_maxQuads; quad++) {
			for (LegoS32 corner = 0; corner < 6; corner++) {
				*output++ = (LegoU16) (quad * 4 + pattern[corner]);
			}
		}
		indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
		DecompThiscallVoid(&indexDispatch->m_unlock, indices, 1, 1);
	}

	Reset();
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_prepareDrawPlan, g_displayRenderer, (RendererStagePlanRequest*) m_batch);
}

// PS2 EffectSkidmarks::Shutdown.
// STUB: LEGORACERS2 0x0047a6d0
void __fastcall EffectSkidmarksShutdown(void* p_object, void*)
{
	EffectSkidmarks* marks = (EffectSkidmarks*) p_object;
	if (!marks->IsInitialized()) {
		ReportFatalError("Skidmark Effect already shut down.");
	}
	RendererDrawPacketView* packet = marks->m_batch;
	if (packet != NULL) {
		packet->ReleaseRendererDrawPacket();
		FreeHeapMemory(packet);
	}
	marks->m_batch = NULL;
	switch (marks->m_kind) {
	case 1:
		g_displayRenderer->ReleaseTextureResourceReference(marks->m_secondTexture, 1);
		g_displayRenderer->ReleaseTextureResourceReference(marks->m_texture, 1);
		break;
	case 0:
	case 2:
		g_displayRenderer->ReleaseTextureResourceReference(marks->m_texture, 1);
		break;
	}
	g_displayRenderer->ReleaseAuxiliaryResource(marks->m_material);
	FreeHeapMemory(marks->m_quads);
	marks->m_quads = NULL;
}

// Retail 0x0047a8d0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 __fastcall EffectSkidmarksUpdate(void* p_object, void*)
{
	((EffectSkidmarks*) p_object)->m_unk0x30++;
	return 1;
}

// STUB: LEGORACERS2 0x0047a8e0
void __fastcall EffectSkidmarksDraw(void* p_object, void*)
{
	EffectSkidmarks* marks = (EffectSkidmarks*) p_object;
	if (marks->m_batch->m_primitiveCount > 0) {
		RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
		QueueEffectDraw(marks, (queue->m_bucketCount - 1) << queue->m_bucketShift);
	}
}

// Draws the quad packet. Furrows (kind 1) are drawn a second time with the
// second texture and material mode 2, then restored to mode 6.
// STUB: LEGORACERS2 0x0047a920
void __fastcall EffectSkidmarksRender(void* p_object, void*, LegoU32)
{
	EffectSkidmarks* marks = (EffectSkidmarks*) p_object;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyDefaultWorldTransform, g_displayRenderer);
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_drawRendererPacket, g_displayRenderer, marks->m_batch);
	if (marks->m_kind == 1) {
		RendererAuxiliaryResourceRecord* material =
			g_displayRenderer->GetAuxiliaryResource(marks->m_batch->m_auxiliaryRecord);
		material->m_mode = 2;
		marks->m_batch->m_defaults.m_slots[0].m_mask = (LegoU16) marks->m_secondTexture;
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		DecompThiscallVoid(&renderer->m_drawRendererPacket, g_displayRenderer, marks->m_batch);
		material->m_mode = 6;
		marks->m_batch->m_defaults.m_slots[0].m_mask = (LegoU16) marks->m_texture;
	}
}

// FUNCTION: LEGORACERS2 0x0047a9b0
LegoBool32 EffectSkidmarks::IsInitialized()
{
	return m_quads != NULL;
}

void __fastcall EffectSparklesInitialize(void* p_object, void*)
{
	((EffectSparkles*) p_object)->Initialize();
}

// FUNCTION: LEGORACERS2 0x0047a9e0
void EffectSparkles::Initialize()
{
	m_texture =
		g_displayRenderer->CreateTextureResource("game data\\common\\effects\\common\\textures\\star.tga", 0, -1, 1, 1);
	m_count = 0;
}

// FUNCTION: LEGORACERS2 0x0047aa10
void __fastcall EffectSparklesShutdown(void* p_object, void*)
{
	EffectSparkles* sparkles = (EffectSparkles*) p_object;
	void** record = sparkles->m_records;
	for (LegoS32 remaining = sparkles->m_count; remaining > 0; remaining--) {
		g_foyerSceneCirclePool.FreeRecord(*record);
		record++;
	}
	LegoS32 texture = sparkles->m_texture;
	sparkles->m_count = 0;
	g_displayRenderer->ReleaseTextureResourceReference(texture, 1);
}

// Retail 0x0047aba0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall EffectSparklesDraw(void* p_object, void*)
{
	if (((EffectSparkles*) p_object)->m_count > 0) {
		QueueEffectDraw(p_object, 0);
	}
}

// Per sparkle: age it, free it after half a second, otherwise fade it in over
// the first tenth of a second and out over the rest (base colour
// 0xfffae01e) and move it. Freed sparkles are replaced as in the smoke update.
// STUB: LEGORACERS2 0x0047aa60
LegoU32 __fastcall EffectSparklesUpdate(void* p_object, void*)
{
	EffectSparkles* sparkles = (EffectSparkles*) p_object;
	void** slot = sparkles->m_records;
	for (LegoS32 index = 0; index < sparkles->m_count; index++) {
		EffectParticle* particle = (EffectParticle*) *slot;
		LegoFloat age = g_simulationStepSeconds + particle->m_time;
		particle->m_time = age;
		if (age > 0.5f) {
			sparkles->m_count--;
			*slot = sparkles->m_records[sparkles->m_count];
			g_foyerSceneCirclePool.FreeRecord(particle);
			continue;
		}
		LegoFloat level;
		if (age < 0.1f) {
			level = age * 10.0f;
		}
		else {
			level = (0.4f - (age - 0.1f)) * 2.5f;
		}
		LegoFloat scaled = level * 255.0f;
		LegoS32 fade = RoundFloatToInt(scaled);
		if (fade < 0) {
			fade = 0;
		}
		else if (fade > 0xff) {
			fade = 0xff;
		}
		particle->m_color = ScaleEffectColor(0xfffae01e, fade);
		slot++;
		particle->m_position.m_x += particle->m_velocity.m_x;
		particle->m_position.m_y += particle->m_velocity.m_y;
		particle->m_position.m_z += particle->m_velocity.m_z;
	}
	return 1;
}

// Draws every particle record as one sprite batch between texture operations
// 5 and 6, using the first record's batch settings.
// STUB: LEGORACERS2 0x0047abc0
void __fastcall EffectSparklesRender(void* p_object, void*, LegoU32)
{
	EffectSparkles* system = (EffectSparkles*) p_object;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 5);
	void** record = system->m_records;
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	BeginEffectSpriteBatch(renderer, *record);
	for (LegoS32 index = 0; index < system->m_count; index++) {
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		DecompThiscallVoid(&renderer->m_drawSpriteGeometry, g_displayRenderer, (RendererSpriteRecord*) *record);
		record++;
	}
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 6);
}

// Adds one sparkle where a car loses a brick: a small rising whole-texture
// sprite, skipped below detail level 4 or when all 500 slots are in use.
// STUB: LEGORACERS2 0x0047ac40
void __fastcall AddEffectsBrickSparkle(void* p_object, void*, const Vector3* p_position)
{
	EffectSparkles* system = (EffectSparkles*) p_object;
	if (g_displayRenderer->m_unk0x4d0 <= 3 || system->m_count == 500) {
		return;
	}
	EffectParticle* particle = (EffectParticle*) g_foyerSceneCirclePool.AllocateRecord();
	if (particle == NULL) {
		return;
	}
	system->m_records[system->m_count] = particle;
	system->m_count++;
	particle->m_color = 0xfffae01e;
	particle->m_unk0x48 = 2;
	particle->m_position = *p_position;
	particle->m_unk0x34 = 0.1f;
	particle->m_velocity.m_x = 0.0f;
	particle->m_velocity.m_y = 0.01f;
	particle->m_velocity.m_z = 0.0f;
	particle->m_width = 0.2f;
	particle->m_height = 0.2f;
	particle->m_frame.m_texture = system->m_texture;
	particle->m_frame.m_uv[0][0] = 0.0f;
	particle->m_frame.m_uv[0][1] = 1.0f;
	particle->m_frame.m_uv[1][0] = 1.0f;
	particle->m_frame.m_uv[1][1] = 0.0f;
	particle->m_time = 0.0f;
}

// FUNCTION: LEGORACERS2 0x0047b230
EffectRandomVectors::EffectRandomVectors()
{
	m_current.m_x = 0.0f;
	m_current.m_y = 0.0f;
	m_current.m_z = 0.0f;
	m_gust.m_x = 0.0f;
	m_gust.m_y = 0.0f;
	m_gust.m_z = 0.0f;
	m_strength = 5.0f;
	m_intervalScale = 0.5f;
	m_timer = 0.0f;
}

// Remembers the current wind, then either picks a new random gust and the
// time until the next one, or moves the wind a tenth of the way along the
// current gust.
// STUB: LEGORACERS2 0x0047b260
void EffectRandomVectors::Update()
{
	m_previous = m_current;
	LegoFloat second;
	m_timer -= g_simulationStepSeconds;
	if (m_timer <= 0.0f) {
		LegoFloat vertical = m_strength * 0.01f * g_simulationStepSeconds;
		LegoFloat first = NextEffectRandom();
		second = NextEffectRandom();
		LegoFloat horizontal = vertical;
		LegoFloat third = NextEffectRandom();
		horizontal += vertical;
		m_gust.m_x = (first - 1.0f) * horizontal * 2.0f - horizontal;
		m_gust.m_y = (second - 1.0f) * vertical * 2.0f - vertical;
		m_gust.m_z = (third - 1.0f) * horizontal * 2.0f - horizontal;
		m_timer = (NextEffectRandom() - 1.0f) * m_intervalScale + 0.3f;
	}
	else {
		m_current.m_x += m_gust.m_x * 0.1f;
		m_current.m_y += m_gust.m_y * 0.1f;
		m_current.m_z += m_gust.m_z * 0.1f;
	}
}

// GLOBAL: LEGORACERS2 0x00532f14
extern const LegoFloat g_characterTrailLifetime = 3.0f;

// GLOBAL: LEGORACERS2 0x00532f18
extern const LegoFloat g_characterTrailSegmentLength = 3.0f;
