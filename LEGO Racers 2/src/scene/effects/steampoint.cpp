#include "math/floatround.h"
#include "scene/effects/steampoint.h"

#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/state/gamerandom.h"
#include "math/matrix3.h"
#include "memory/memoryheap.h"
#include "physics/dynamics/physicallifecycle.h"
#include "physics/timing/simulationtiming.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/models/modelrendering.h"
#include "scene/effects/effectsystems.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <math.h>
#include <new.h>
#include <string.h>

GameObject* __cdecl FindGameObjectByName(const LegoChar* p_name, LegoU32 p_unused, const LegoU32* p_typeMask);

// A steam point ("cSteamPoint", type 9; PS2 SteamPoint): a column of smoke
// puffs taken from the shared particle pool. Each puff starts somewhere within
// m_radius of the point, rises, grows, fades in, holds and fades out, and is
// replaced when it ends. The point can follow a named object, or the object
// that created it (the thruster mobile), at an offset in its axes.

// One puff: a particle pool record as the steam point uses it.
struct SteamPointParticle {
	Vector3 m_velocity;               // 0x00, added every update while the point has a speed
	LegoU32 m_baseColor;              // 0x0c, unused here
	Vector3 m_position;               // 0x10
	LegoU32 m_color;                  // 0x1c
	EffectSpriteFrame m_frame;        // 0x20
	LegoFloat m_unk0x34;              // 0x34
	LegoFloat m_width;                // 0x38
	LegoFloat m_height;               // 0x3c
	LegoS32 m_rotationStep;           // 0x40, 0..255
	undefined m_unk0x44[0x4c - 0x44]; // 0x44
	LegoFloat m_age;                  // 0x4c
	LegoFloat m_ageStep;              // 0x50, added to the age every update
	LegoFloat m_rise;                 // 0x54, added to the height every update
};
DECOMP_STATIC_ASSERT(offsetof(SteamPointParticle, m_age) == 0x4c);

// Retail converts through the x87 FPU in its current rounding mode.
static inline LegoS32 RoundSteamPointValue(LegoFloat p_value)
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

static inline LegoFloat NextSteamPointRandomUnit()
{
	return GetGameRandomState()->m_floatStreams[1].NextUnit();
}

void __fastcall InitializeSteamPoint(GameObject* p_object, void*);
LegoU32 __fastcall UpdateSteamPoint(GameObject* p_object, void*, LegoU32);
void __fastcall RemoveSteamPoint(GameObject* p_object, void*);
static void __fastcall DrawSteamPoint(GameObject* p_object, void*);
void __fastcall RenderSteamPoint(GameObject* p_object, void*, LegoU32);

// Retail table 0x0053696c (21 slots; the last is the shared type-address getter).
static const GameObjectDispatchView g_steamPointDispatch = {
	&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeSteamPoint,
	&GameObjectBaseZero,
	&UpdateSteamPoint,
	&RemoveSteamPoint,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&DrawSteamPoint,
	&RenderSteamPoint,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

// The fade times are 20%, 40% and 40% of the lifetime; the record position
// and orientation give the drift. Retail first default-constructs the copy
// of the record (flags 0, "NoName", ""), then overwrites all of it.
// STUB: LEGORACERS2 0x004cfe60
SteamPoint::SteamPoint(SteamPointTemplate* p_template) : GameObject(e_gameObjectClass9, &p_template->m_base, NULL)
{
	memcpy(&m_data, p_template, sizeof(m_data));
	m_vtable = &g_steamPointDispatch;
	LegoU8* color = (LegoU8*) &m_color;
	color[LR2_WORD_BYTE(2)] = m_data.m_color[0];
	LegoS32 alpha;
	color[LR2_WORD_BYTE(1)] = m_data.m_color[1];
	color[LR2_WORD_BYTE(0)] = m_data.m_color[2];
	color[LR2_WORD_BYTE(3)] = m_data.m_color[3];
	color[LR2_WORD_BYTE(3)] = 0xff;
	m_fullColor = m_color;
	alpha = RoundSteamPointValue(m_data.m_alpha * 255.0f);
	if (alpha < 0) {
		alpha = 0;
	}
	else if ((LegoU32) alpha > 0xff) {
		alpha = 0xff;
	}
	LegoU8* fullColor = (LegoU8*) &m_fullColor;
	fullColor[2] = (LegoU8) ((fullColor[2] * alpha) >> 8);
	fullColor[1] = (LegoU8) ((fullColor[1] * alpha) >> 8);
	fullColor[0] = (LegoU8) ((fullColor[0] * alpha) >> 8);
	fullColor[3] = (LegoU8) ((fullColor[3] * alpha) >> 8);
	m_particleCount = RoundSteamPointValue(m_data.m_density * 16.0f);
	m_riseStep = m_data.m_height / ((LegoS32) g_simulationFrameRate * m_data.m_lifetime);
	m_fadeInEnd = RoundSteamPointValue((m_data.m_lifetime * 0.2f) * 256.0f);
	m_holdEnd = m_fadeInEnd + RoundSteamPointValue(m_data.m_lifetime * 0.4f * 256.0f);
	m_fadeOutEnd = m_holdEnd + RoundSteamPointValue(0.4f * m_data.m_lifetime * 256.0f);
	m_fadeInScale = RoundSteamPointValue(1.0f / (m_data.m_lifetime * 0.2f) * 255.0f * m_data.m_alpha * 256.0f);
	m_fadeOutScale = RoundSteamPointValue((1.0f / (m_data.m_lifetime * 0.4f) * 255.0f) * m_data.m_alpha * 256.0f);
	m_velocity.m_x = 0.0f;
	m_velocity.m_y = 0.0f;
	m_velocity.m_z = 0.0f;
	m_baseVelocity.m_x = 0.0f;
	m_baseVelocity.m_y = 0.0f;
	m_baseVelocity.m_z = 0.0f;
	m_center = m_data.m_position;
	m_center.m_y += m_data.m_height * 0.5f;
	Vector3 position = m_data.m_position;
	LegoFloat dx = (m_data.m_growth * m_riseStep + (m_data.m_size + (m_data.m_radius + position.m_x))) * 1.25f - m_center.m_x;
	LegoFloat dy = position.m_y - m_center.m_y;
	LegoFloat dz = position.m_z - m_center.m_z;
	m_cullRadius = (LegoFloat) sqrt(dy * dy + dx * dx + dz * dz);
	if (m_data.m_speed != 0) {
		const Quaternion* orientation = &m_data.m_orientation;
		if (orientation->m_w != 1.0f || fabs(orientation->m_x) > 0.0001f || fabs(orientation->m_y) > 0.0001f ||
			fabs(orientation->m_z) > 0.0001f) {
			Matrix3 matrix;
			matrix.FUN_004a4d30(&orientation->m_x);
			m_velocity.m_x = matrix.m_values[0][2];
			m_velocity.m_y = matrix.m_values[1][2];
			m_velocity.m_z = matrix.m_values[2][2];
			m_velocity.Scale(m_data.m_speed);
			m_baseVelocity = m_velocity;
		}
	}
	m_followed = NULL;
}

// Retail 0x004d02e0 (slot +0x10; inside the inventory entry at 0x004cfe60).
// Loads the smoke texture, allocates the puff slots and finds the followed
// object. Retail reads the found object's lifecycle without a NULL check.
void __fastcall InitializeSteamPoint(GameObject* p_object, void*)
{
	SteamPoint* steam = (SteamPoint*) p_object;
	steam->Initialize();
	steam->m_texture = g_displayRenderer->CreateTextureResource(
		"game data\\common\\effects\\common\\textures\\smoke1.tga",
		0,
		-1,
		1,
		1
	);
	steam->m_particles =
		(void**) GetMemoryHeap()->Allocate(steam->m_particleCount * sizeof(void*), "Steam point particles");
	LegoS32 index;
	for (index = 0; index < steam->m_particleCount; index++) {
		steam->m_particles[index] = NULL;
	}
	if (steam->m_data.m_parentName.m_data[0] != '\0') {
		GameObject* parent = FindGameObjectByName(steam->m_data.m_parentName.m_data, 1, NULL);
		if (parent != NULL) {
			steam->m_followed = (PhysicalLifecycleState*) parent->m_lifecycle0x54;
		}
	}
	LegoU32 dormant = steam->m_data.m_dormant != 0;
	if (((steam->m_flags >> 3) & 1) != dormant) {
		steam->m_flags = (steam->m_flags & ~8u) | ((dormant & 1) << 3);
		if ((steam->m_flags & 8) == 0) {
			steam->m_flags |= 0x2000000;
		}
	}
	if (((steam->m_flags >> 2) & 1) != dormant) {
		steam->m_flags = (steam->m_flags & ~4u) | ((dormant & 1) << 2);
	}
}

// PS2 SteamPoint::ShutDownObject.
// FUNCTION: LEGORACERS2 0x004d0400
void __fastcall RemoveSteamPoint(GameObject* p_object, void*)
{
	SteamPoint* steam = (SteamPoint*) p_object;
	void** particle = steam->m_particles;
	LegoS32 index = 0;
	if (index < steam->m_particleCount) {
		do {
			g_foyerSceneCirclePool.FreeRecord(*particle);
			index++;
			*particle = NULL;
			particle++;
		} while (index < steam->m_particleCount);
	}
	steam->m_particleCount = 0;
	MemoryHeap* heap = GetMemoryHeap();
	heap->Free(steam->m_particles);
	steam->m_particles = NULL;
	g_displayRenderer->ReleaseTextureResourceReference(steam->m_texture, 1);
	steam->Remove();
}

// PS2 SteamPoint::UpdateObject. Empty slots get a new puff; every puff ages,
// takes its fade colour and size and rises, and is freed when it has faded
// out (or shrunk below zero).
// STUB: LEGORACERS2 0x004d0480
LegoU32 __fastcall UpdateSteamPoint(GameObject* p_object, void*, LegoU32)
{
	SteamPoint* steam = (SteamPoint*) p_object;
	LegoBool32 moving = FALSE;
	if (steam->m_data.m_speed != 0.0f) {
		moving = TRUE;
	}
	if (steam->m_followed != NULL) {
		steam->FollowParent();
	}
	void** slot = steam->m_particles;
	for (LegoS32 index = 0; index < steam->m_particleCount; index++, slot++) {
		if (*slot == NULL) {
			SteamPointParticle* created = (SteamPointParticle*) g_foyerSceneCirclePool.AllocateRecord();
			*slot = created;
			if (created != NULL) {
				Vector3 position = steam->m_data.m_position;
				LegoFloat angle = 3.14159274f + 3.14159274f;
				angle = NextSteamPointRandomUnit() * angle;
				LegoFloat distance = NextSteamPointRandomUnit() * steam->m_data.m_radius;
				EffectSpriteFrame frame;
				frame.m_texture = steam->m_texture;
				frame.m_uv[0][0] = 0.0f;
				frame.m_uv[0][1] = 0.0f;
				frame.m_uv[1][0] = 1.0f;
				frame.m_uv[1][1] = 1.0f;
				created->m_frame = frame;
				position.m_x += (LegoFloat) sin(angle) * distance;
				position.m_z += (LegoFloat) cos(angle) * distance;
				created->m_position = position;
				created->m_velocity = steam->m_velocity;
				created->m_color = 0;
				LegoFloat ageStep = 1000.0f / g_simulationStepMilliseconds * 0.001f;
				created->m_age = 0.0f;
				created->m_ageStep = NextSteamPointRandomUnit() * ageStep * 0.25f + ageStep;
				created->m_rise =
					NextSteamPointRandomUnit() * (steam->m_riseStep * 0.5f) + steam->m_riseStep * 0.75f;
				created->m_ageStep = (distance / steam->m_data.m_radius * 0.5f + 0.5f) * created->m_ageStep;
			}
		}
		SteamPointParticle* particle = (SteamPointParticle*) *slot;
		if (particle == NULL) {
			continue;
		}
		LegoFloat age = particle->m_ageStep + particle->m_age;
		particle->m_age = age;
		LegoFloat size = age * steam->m_data.m_growth + steam->m_data.m_size;
		LegoS32 fixedAge = RoundSteamPointValue(age * 256.0f);
		LegoU32 color = 0;
		if (fixedAge < steam->m_fadeInEnd) {
			color = ScaleEffectColor(steam->m_color, (LegoU32) ((steam->m_fadeInScale * fixedAge) >> 16));
		}
		else if (fixedAge < steam->m_holdEnd) {
			color = steam->m_fullColor;
		}
		else if (fixedAge < steam->m_fadeOutEnd) {
			color = ScaleEffectColor(
				steam->m_color,
				(LegoU32) (((steam->m_fadeOutEnd - fixedAge) * steam->m_fadeOutScale) >> 16)
			);
		}
		if ((*(LegoU32*) &size & 0x80000000) == 0 && fixedAge < steam->m_fadeOutEnd) {
			if (moving == TRUE) {
				particle->m_position.m_x = particle->m_velocity.m_x + particle->m_position.m_x;
				particle->m_position.m_y = particle->m_velocity.m_y + particle->m_position.m_y;
				particle->m_position.m_z = particle->m_velocity.m_z + particle->m_position.m_z;
			}
			particle->m_color = color;
			particle->m_width = size;
			particle->m_height = size;
			particle->m_rotationStep =
				RoundSteamPointValue(steam->m_data.m_spin * particle->m_age * (256.0f / (3.14159274f + 3.14159274f))) &
				0xff;
			particle->m_position.m_y += particle->m_rise;
		}
		else {
			g_foyerSceneCirclePool.FreeRecord(particle);
			*slot = NULL;
		}
	}
	return 0;
}

// Retail 0x004d0890 (slot +0x30; inside the inventory entry at 0x004d0480).
// Queues the point for drawing (kind 5) when its culling sphere is in front
// of the camera and inside every view plane.
static void __fastcall DrawSteamPoint(GameObject* p_object, void*)
{
	SteamPoint* steam = (SteamPoint*) p_object;
	const Vector3* center = &steam->m_center;
	if (!(GetGameObjectViewDepth(g_unk0x00679ef0, NULL, center) + steam->m_cullRadius > 0.1f)) {
		return;
	}
	LegoU8* camera = (LegoU8*) g_unk0x00679ef0;
	LegoU8* end = *(LegoU8**) (camera + 0x300);
	LegoFloat limit = -steam->m_cullRadius;
	for (LegoU8* normal = camera + 0x270; normal < end; normal += 0x0c) {
		const LegoFloat* direction = (const LegoFloat*) normal;
		const LegoFloat* point = (const LegoFloat*) (normal + 0x48);
		LegoFloat distance = (center->m_x - point[0]) * direction[0];
		distance += (center->m_y - point[1]) * direction[1];
		distance += (center->m_z - point[2]) * direction[2];
		if (!(distance > limit)) {
			return;
		}
	}
	LegoS32 sortKey = GetModelPointSortKey(g_displayRenderer, NULL, &steam->m_data.m_position);
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
	DecompThiscallVoid((const Insert*) queue->m_vtable, queue, 5, 0, (LegoU32) steam, sortKey);
}

// Draws every live puff as one sprite batch between texture operations 5 and 6.
// FUNCTION: LEGORACERS2 0x004d0940
void __fastcall RenderSteamPoint(GameObject* p_object, void*, LegoU32)
{
	SteamPoint* steam;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 5);
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	steam = (SteamPoint*) p_object;
	DecompThiscallVoid(&renderer->m_beginSpriteBatch, g_displayRenderer, steam->m_texture, 2, 1.0f, 1.0f);
	void** particle = steam->m_particles;
	LegoS32 index = 0;
	while (index < steam->m_particleCount) {
		if (*particle != NULL) {
			renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
			DecompThiscallVoid(&renderer->m_drawSpriteGeometry, g_displayRenderer, (RendererSpriteRecord*) *particle);
		}
		++index;
		particle++;
	}
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 6);
}

// FUNCTION: LEGORACERS2 0x004d09d0
void SteamPoint::Attach(PhysicalLifecycleState* p_lifecycle, const Vector3* p_offset)
{
	m_followed = p_lifecycle;
	m_data.m_offset = *p_offset;
}

// Places the point at the followed object's position plus the offset turned
// by its orientation, and turns the drift the same way. Retail scales the
// drift by the speed again here, on top of the speed already in it.
// STUB: LEGORACERS2 0x004d0a00
void SteamPoint::FollowParent()
{
	const LifecycleTransformDispatch* dispatch = m_followed->GetTransformDispatch();
	const Quaternion* orientation = DecompThiscall(&dispatch->m_orientation, m_followed);
	m_data.m_position = m_data.m_offset;
	Matrix3 matrix;
	matrix.FUN_004a4d30(&orientation->m_x);
	m_data.m_position.FUN_004a4e00(&matrix);
	const Vector3* origin = DecompThiscall(&m_followed->GetTransformDispatch()->m_position, m_followed);
	m_data.m_position.m_x = origin->m_x + m_data.m_position.m_x;
	m_data.m_position.m_y = origin->m_y + m_data.m_position.m_y;
	m_data.m_position.m_z = origin->m_z + m_data.m_position.m_z;
	m_center = m_data.m_position;
	m_velocity = m_baseVelocity;
	matrix.FUN_004a4d30(&orientation->m_x);
	m_velocity.FUN_004a4e00(&matrix);
	m_velocity.Scale(m_data.m_speed);
}

static const LegoChar* __fastcall GetSteamPointFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004d0b10 (factory slot +0x04; inside the inventory entry at 0x004d0af0).
static GameObject* __fastcall ConstructSteamPoint(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(SteamPoint));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) SteamPoint((SteamPointTemplate*) p_template);
}

// Retail table 0x005369bc.
// GLOBAL: LEGORACERS2 0x005369bc
static const GameObjectFactoryDispatch g_steamPointFactoryDispatch = {
	&GetSteamPointFactoryClassName,
	&ConstructSteamPoint,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct SteamPointFactoryRegistration : GameObjectFactoryEntry {
	SteamPointFactoryRegistration() : GameObjectFactoryEntry("cSteamPoint") { m_vtable = &g_steamPointFactoryDispatch; }
};

// Registered by the static initializer at 0x004d0af0.
// GLOBAL: LEGORACERS2 0x0067b6b8
static SteamPointFactoryRegistration g_steamPointFactoryRegistration;
