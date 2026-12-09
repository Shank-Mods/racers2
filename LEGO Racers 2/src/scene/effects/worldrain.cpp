#include "audio/reverb/reverbmanager.h"
#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "frontend/secondary/secondarymanager.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/state/gamerandom.h"
#include "math/floatround.h"
#include "math/matrix3.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "physics/dynamics/physicallifecycle.h"
#include "physics/timing/simulationtiming.h"
#include "render/buffers/rendererbuffer.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/draw/rendererdrawpacketview.h"
#include "render/resources/renderermaterialloading.h"
#include "scene/camera/gamecameraregistry.h"
#include "scene/effects/effectsystems.h"

#include <math.h>
#include <new.h>
#include <stddef.h>
#include <string.h>

// Rain ("cWorldRain", type 9; PS2 WorldRain). The object gives every active
// camera (at most four) its own rain system, sharing the record's drop count
// between them and scaling it with the detail level (renderer level 6 and
// below drops 15% per level, 8 and above adds 20% per level).
//
// A rain system keeps its drops in a 20-unit box ten units ahead of its
// camera, wrapping drops that leave the box to the other side, and draws each
// drop as a streak line (and, at high detail, four extra triangles around the
// streak's end) leaning with the camera's motion and the wind. The rain fades
// in while the camera is outdoors (outside every reverb area and not in a
// covered terrain region) and out while it is not. Drops also land on the
// camera lens as overlay sprites when it drives into the rain or looks up,
// and now and then lightning flashes the screen with a roll of thunder.

static const LegoS32 c_worldRainCameras = 4;
static const LegoS32 c_worldRainLensDrops = 32;

// The record of a rain object.
struct WorldRainTemplate {
	WorldRainTemplate() : m_base(0) {}
	GameObjectTemplate m_base; // 0x00
	LegoS32 m_dropCount;       // 0x34, drops in all; each camera gets a share
};
DECOMP_SIZE_ASSERT(WorldRainTemplate, 0x38);

// A raindrop on the camera lens: two overlay sprites (raindrop2 drawn in mode
// 2 under raindrop1 in mode 6) that slide down and outwards as the camera
// moves, swelling and shrinking at random, and fading with their life.
struct WorldRainLensDrop {
	void Start(LegoFloat p_aspect);

	GlobalOverlaySprite* m_sprites[2]; // 0x00
	LegoS32 m_age;                     // 0x08, updates since the size target was chosen
	LegoS32 m_size;                    // 0x0c, moves one step a frame towards m_targetSize
	LegoS32 m_targetSize;              // 0x10, 2..10
	LegoS32 m_life;                    // 0x14, updates left; also the sprites' brightness
	LegoU32 m_active;                  // 0x18
};
DECOMP_SIZE_ASSERT(WorldRainLensDrop, 0x1c);

// One camera's rain (table 0x00532a28, derived from the effect system base
// 0x00532a3c).
struct WorldRainSystem {
	WorldRainSystem(WorldRainTemplate* p_template, GameObject* p_camera);
	void ScatterDrops();

	const EffectSystemDispatch* m_vtable;            // 0x00
	GameObject* m_camera;                            // 0x04
	LegoS32 m_material;                              // 0x08
	LegoS32 m_streakTexture;                         // 0x0c, rain scale.tga
	LegoS32 m_dropTextures[2];                       // 0x10: raindrop1, raindrop2
	Vector3 m_center;                                // 0x18, middle of the box the drops fill
	Vector3 m_lastEye;                               // 0x24, camera position at the last update
	Vector3 m_fall;                                  // 0x30, added to every drop each update
	Vector3 m_fallStep;                              // 0x3c, added to m_fall while a gust lasts
	LegoS32 m_gustTimer;                             // 0x48, -300 when a new gust may start
	LegoFloat m_cameraSpeed;                         // 0x4c, distance moved in the last update
	WorldRainLensDrop m_lensDrops[c_worldRainLensDrops]; // 0x50
	Vector3* m_drops;                                // 0x3d0
	LegoS32 m_dropCount;                             // 0x3d4
	GlobalOverlaySprite* m_flash;                    // 0x3d8, full-screen lightning flash
	RendererDrawPacketView* m_linePacket;            // 0x3dc, one streak line per drop
	RendererDrawPacketView* m_quadPacket;            // 0x3e0, four triangles per drop (high detail)
	LegoS32 m_thunderTimer;                          // 0x3e4, updates until the next thunder
	LegoS32 m_thunderKind;                           // 0x3e8, 1 when the thunder has a flash
	AudioSourceRecord* m_thunder[3];                 // 0x3ec: Thunder1..Thunder3
	LegoU32 m_outdoors;                              // 0x3f8
	LegoU32 m_highDetail;                            // 0x3fc, renderer level above 6
	LegoU32 m_drawLines;                             // 0x400, always 1
	LegoFloat m_intensity;                           // 0x404, 0..1
	LegoFloat m_lensDropAspect;                      // 0x408, viewport height over width, times 1.3
};
DECOMP_SIZE_ASSERT(WorldRainSystem, 0x40c);
DECOMP_STATIC_ASSERT(offsetof(WorldRainSystem, m_center) == 0x18);
DECOMP_STATIC_ASSERT(offsetof(WorldRainSystem, m_lensDrops) == 0x50);
DECOMP_STATIC_ASSERT(offsetof(WorldRainSystem, m_drops) == 0x3d0);
DECOMP_STATIC_ASSERT(offsetof(WorldRainSystem, m_thunder) == 0x3ec);
DECOMP_STATIC_ASSERT(offsetof(WorldRainSystem, m_lensDropAspect) == 0x408);

struct WorldRain : GameObject {
	WorldRain(WorldRainTemplate* p_template);

	WorldRainSystem* m_systems[c_worldRainCameras]; // 0x58
	LegoS32 m_count;                                // 0x68, cameras with rain
	WorldRainTemplate m_data;                       // 0x6c, copy of the record; the drop count per camera after setup
};
DECOMP_SIZE_ASSERT(WorldRain, 0xa4);
DECOMP_STATIC_ASSERT(offsetof(WorldRain, m_count) == 0x68);
DECOMP_STATIC_ASSERT(offsetof(WorldRain, m_data) == 0x6c);

void __fastcall InitializeWorldRainSystem(void* p_object, void*);
LegoU32 __fastcall WorldRainUpdate(void* p_object, void*);
void __fastcall WorldRainRender(void* p_object, void*);
void __fastcall RenderWorldRainSystem(void* p_object, void*, LegoU32);
void __fastcall WorldRainShutdown(void* p_object, void*);

// GLOBAL: LEGORACERS2 0x00532a28
static const EffectSystemDispatch g_worldRainSystemDispatch = {
	&InitializeWorldRainSystem,
	EFFECT_SLOT(&WorldRainUpdate),
	&WorldRainRender,
	EFFECT_SLOT(&RenderWorldRainSystem),
	&WorldRainShutdown
};

void __fastcall InitializeWorldRain(GameObject* p_object, void*);
LegoU32 __fastcall UpdateWorldRain(GameObject* p_object, void*, LegoU32);
void __fastcall RemoveWorldRain(GameObject* p_object, void*);
void __fastcall DrawWorldRain(GameObject* p_object, void*);

// Retail table 0x00532a6c. cWorldSnow (worldsnow.cpp) reuses this object's
// update (0x0046d6f0) and draw (0x0046ead0) bodies in its own table, so both
// stay non-static.
// GLOBAL: LEGORACERS2 0x00532a6c
static const GameObjectDispatchView g_worldRainDispatch = {
	&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeWorldRain,
	&GameObjectBaseZero,
	&UpdateWorldRain,
	&RemoveWorldRain,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&DrawWorldRain,
	&GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

// Retail converts through the x87 FPU in its current rounding mode.
static inline LegoS32 RoundWorldRainValue(LegoFloat p_value)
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

// A value in [0, 1) from the second float stream; retail writes this out in
// line at every use.
static inline LegoFloat NextWorldRainRandom()
{
	GameFloatRandom* stream = &GetGameRandomState()->m_floatStreams[1];
	stream->m_frame = stream->m_multiplier * stream->m_frame + stream->m_increment;
	LegoU32 bits = (stream->m_mantissaMask & stream->m_frame) | stream->m_state;
	return *(LegoFloat*) &bits - 1.0f;
}

static inline PhysicalLifecycleState* WorldRainCameraState(GameObject* p_camera)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_camera + 0x58);
}

static inline const Vector3* GetWorldRainCameraPosition(GameObject* p_camera)
{
	PhysicalLifecycleState* state = WorldRainCameraState(p_camera);
	return DecompThiscall(&WorldRainCameraState(p_camera)->GetTransformDispatch()->m_position, state);
}

static inline const Matrix3* GetWorldRainCameraRotation(GameObject* p_camera)
{
	PhysicalLifecycleState* state = WorldRainCameraState(p_camera);
	return DecompThiscall(&WorldRainCameraState(p_camera)->GetTransformDispatch()->m_rotation, state);
}

// Rain falls only while the camera is outdoors: not in a covered terrain
// region (terrain +0x0c is 1 there) and outside every reverb area.
static inline void RefreshWorldRainOutdoors(WorldRainSystem* p_rain)
{
	void* terrain = g_unk0x0067bafc;
	if (terrain != NULL) {
		p_rain->m_outdoors = *(LegoU32*) ((LegoU8*) terrain + 0x0c) != 1;
	}
	if (p_rain->m_outdoors == 1) {
		p_rain->m_outdoors =
			((ReverbManager*) g_gameController.m_reverbManager)->CameraHasNoVolume(p_rain->m_camera);
	}
}

// Four equal colour bytes.
static LegoU32 WorldRainGrey(LegoU8 p_value)
{
	LegoU32 color;
	LegoU8* bytes = (LegoU8*) &color;
	bytes[3] = p_value;
	bytes[0] = p_value;
	bytes[1] = p_value;
	bytes[2] = p_value;
	return color;
}

// Puts the drop on the lens at a random place, 0.015 to 0.025 of the screen
// wide (and p_aspect times that high), with a life of 100 to 200 updates.
// STUB: LEGORACERS2 0x0046b310
void WorldRainLensDrop::Start(LegoFloat p_aspect)
{
	LegoFloat size = NextWorldRainRandom() * 0.01f + 0.015f;
	LegoFloat first = NextWorldRainRandom();
	LegoFloat second = NextWorldRainRandom();
	LegoFloat position[2];
	position[0] = (second - 0.1f) * 1.2f;
	position[1] = (first - 0.1f) * 1.2f;
	m_sprites[0]->SetPosition(position);
	LegoFloat extent[2];
	extent[0] = size;
	extent[1] = size * p_aspect;
	m_sprites[0]->SetSize(extent);
	m_sprites[1]->SetPosition(position);
	m_sprites[1]->SetSize(extent);
	m_life = RoundWorldRainValue(NextWorldRainRandom() * 100.0f + 100.0f);
	m_size = 0;
	m_age = 0;
	m_targetSize = 0;
}

// FUNCTION: LEGORACERS2 0x0046b470
WorldRainSystem::WorldRainSystem(WorldRainTemplate* p_template, GameObject* p_camera)
{
	m_vtable = &g_effectSystemBaseDispatch;
	WorldRainLensDrop* lens = m_lensDrops;
	for (LegoS32 count = c_worldRainLensDrops; count != 0; count--) {
		lens->m_sprites[0] = NULL;
		lens->m_sprites[1] = NULL;
		lens++;
	}
	m_drops = NULL;
	m_flash = NULL;
	m_linePacket = NULL;
	m_quadPacket = NULL;
	m_vtable = &g_worldRainSystemDispatch;
	m_dropCount = p_template->m_dropCount;
	m_camera = p_camera;
}

// Starts a draw packet the way retail writes it in line: an empty packet
// whose defaults record is constructed in place.
static inline RendererDrawPacketView* CreateWorldRainPacket()
{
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
	return packet;
}

// Gives a packet the rain material and the streak texture in its first
// texture slot.
static inline void SetWorldRainPacketMaterial(RendererDrawPacketView* p_packet, LegoS32 p_material, LegoS32 p_texture)
{
	p_packet->m_auxiliaryRecord = (LegoS16) p_material;
	p_packet->m_flags |= 0x20;
	RendererDefaultRecord* defaults = &p_packet->m_defaults;
	defaults->m_unk0x00 = 0;
	defaults->m_unk0x04 = 0;
	defaults->m_unk0x07 = 1;
	if ((LegoS16) defaults->m_unk0x04 < 4) {
		RendererDefaultSlot* slot = &defaults->m_slots[(LegoS16) defaults->m_unk0x04];
		defaults->m_unk0x04++;
		slot->m_value = 0;
		slot->m_mask = (LegoU16) p_texture;
		slot->m_kind = 0;
		slot->m_flags = 0;
		defaults->m_unk0x00 |= 1;
	}
}

static void SetWorldRainVertex(
	RendererVertexBuffer* p_vertices,
	const RendererVertexBufferDispatch* p_dispatch,
	LegoFloat p_u,
	LegoFloat p_v
)
{
	Vector3 position;
	position.m_x = 0.0f;
	position.m_y = 0.0f;
	position.m_z = 0.0f;
	DecompThiscallVoid(&p_dispatch->m_setCurrentPosition, p_vertices, &position);
	RendererTextureCoordinate coordinate;
	coordinate.m_u = p_u;
	coordinate.m_v = p_v;
	DecompThiscallVoid(&p_dispatch->m_setCurrentTextureCoordinate, p_vertices, 0, &coordinate);
	DecompThiscallVoid(&p_dispatch->m_advanceCursor, p_vertices);
}

// Retail 0x0046b4d0 (slot 0; inside the inventory entry at 0x0046b470).
// Scatters the drops, builds the two draw packets over one shared vertex
// buffer of six vertices per drop (the streak line uses the first two, the
// high-detail triangles join the first two to each of the other four), loads
// the textures, creates the lens drop and flash sprites (all hidden) and
// registers the three thunder sounds.
//
// Retail keeps the thunder names (0x005719a8), paths (0x00571a18) and sound
// templates (0x00571660) as function-local statics behind guard byte
// 0x00571a0c and writes the templates in line.
void __fastcall InitializeWorldRainSystem(void* p_object, void*)
{
	WorldRainSystem* rain = (WorldRainSystem*) p_object;

	// The sprite parameters (GlobalOverlaySprite from +0x04): rectangle,
	// clip rectangle, tile size (left unset), colour, texture, UV rectangle,
	// type, mode, alignment, two more words.
	LegoU32 parameters[21];
	LegoFloat* values = (LegoFloat*) parameters;
	values[0] = 0.0f;
	values[1] = 0.0f;
	values[2] = 0.0f;
	values[3] = 0.0f;
	values[4] = 0.0f;
	values[5] = 0.0f;
	values[6] = 1.0f;
	values[7] = 1.0f;
	parameters[10] = 0xffffffff;
	parameters[11] = 0;
	parameters[16] = 0;
	parameters[17] = 0;
	parameters[18] = 0;
	parameters[19] = 0;
	parameters[20] = 0;

	rain->m_gustTimer = -300;
	rain->m_center.m_x = 0.0f;
	rain->m_center.m_y = 0.0f;
	rain->m_center.m_z = 0.0f;
	rain->m_lastEye.m_x = 0.0f;
	rain->m_lastEye.m_y = 0.0f;
	rain->m_lastEye.m_z = 0.0f;
	rain->m_fall.m_x = 0.0f;
	rain->m_fall.m_y = -0.3f;
	rain->m_fall.m_z = 0.0f;
	rain->m_outdoors = 1;
	rain->m_intensity = 1.0f;
	rain->m_thunderTimer = g_simulationFrameRate * 7;
	rain->m_highDetail = 1;
	rain->m_drawLines = 1;
	LegoU8* camera = (LegoU8*) rain->m_camera;
	rain->m_lensDropAspect = (LegoFloat) *(LegoS32*) (camera + 0x1b8) / *(LegoS32*) (camera + 0x1bc) * 1.3f;
	rain->m_highDetail = g_displayRenderer->m_unk0x4d0 > 6;
	rain->m_drops = (Vector3*) GetMemoryHeap()->Allocate(rain->m_dropCount * sizeof(Vector3), "Rain drops");
	rain->ScatterDrops();

	RendererMaterialProperties material;
	material.m_color0 = 0;
	material.m_color1 = 0;
	material.m_color2 = 0;
	material.m_color1Scale = 0.0f;
	material.m_powerScale = 0.0f;
	material.m_modeFactor = 0.0f;
	material.m_mode = 2;
	rain->m_material = g_displayRenderer->LoadRendererMaterial(&material, 0);
	rain->m_streakTexture = g_displayRenderer->CreateTextureResource(
		"game data\\common\\effects\\common\\textures\\rain scale.tga",
		0,
		-1,
		1,
		1
	);

	// The streak lines.
	rain->m_linePacket = CreateWorldRainPacket();
	rain->m_linePacket->m_primitiveCount = (LegoU16) rain->m_dropCount;
	rain->m_linePacket->m_vertexCount = (LegoU16) (rain->m_dropCount * 2);
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	rain->m_linePacket->m_vertices =
		DecompThiscall(&renderer->m_createVertexBuffer, g_displayRenderer, 9, rain->m_dropCount * 6, 1, 1);
	SetWorldRainPacketMaterial(rain->m_linePacket, rain->m_material, rain->m_streakTexture);
	RendererVertexBuffer* vertices = rain->m_linePacket->m_vertices;
	const RendererVertexBufferDispatch* vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	LegoS32 index;
	if (DecompThiscall(&vertexDispatch->m_lock, vertices, 0, 0, 1, 0) == 1) {
		DecompThiscallVoid(&vertexDispatch->m_setCursor, vertices, 0);
		for (index = 0; index < rain->m_dropCount; index++) {
			SetWorldRainVertex(vertices, vertexDispatch, 0.5f, 1.0f);
			SetWorldRainVertex(vertices, vertexDispatch, 0.5f, 0.0f);
			SetWorldRainVertex(vertices, vertexDispatch, 1.0f, 0.2f);
			SetWorldRainVertex(vertices, vertexDispatch, 1.0f, 0.2f);
			SetWorldRainVertex(vertices, vertexDispatch, 1.0f, 0.2f);
			SetWorldRainVertex(vertices, vertexDispatch, 1.0f, 0.2f);
		}
		DecompThiscallVoid(&vertexDispatch->m_unlock, vertices, 1);
	}
	RendererIndexBuffer* indices;
	const RendererIndexBufferDispatch* indexDispatch;
	LegoU16* output;
	LegoS32 base;
	if (rain->m_drawLines == 1) {
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		rain->m_linePacket->m_indices =
			DecompThiscall(&renderer->m_createIndexBuffer, g_displayRenderer, 3, rain->m_dropCount * 2);
		indices = rain->m_linePacket->m_indices;
		indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
		if (DecompThiscall(&indexDispatch->m_lock, indices, 0, 0, 1) == 1) {
			output = (LegoU16*) indices->m_data;
			base = 0;
			for (index = 0; index < rain->m_dropCount; index++) {
				*output++ = (LegoU16) base;
				*output++ = (LegoU16) (base + 1);
				base += 6;
			}
			DecompThiscallVoid(&indexDispatch->m_unlock, indices, 1, 1);
		}
	}
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_prepareDrawPlan, g_displayRenderer, (RendererStagePlanRequest*) rain->m_linePacket);

	// The triangles around each streak's end, over the same vertices.
	if (rain->m_highDetail != 0) {
		rain->m_quadPacket = CreateWorldRainPacket();
		rain->m_quadPacket->m_primitiveCount = (LegoU16) (rain->m_dropCount * 4);
		rain->m_quadPacket->m_vertexCount = (LegoU16) (rain->m_dropCount * 6);
		rain->m_quadPacket->m_vertices = vertices;
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		rain->m_quadPacket->m_indices =
			DecompThiscall(&renderer->m_createIndexBuffer, g_displayRenderer, 0, rain->m_dropCount * 12);
		SetWorldRainPacketMaterial(rain->m_quadPacket, rain->m_material, rain->m_streakTexture);
		indices = rain->m_quadPacket->m_indices;
		indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
		if (DecompThiscall(&indexDispatch->m_lock, indices, 0, 0, 1) == 1) {
			output = (LegoU16*) indices->m_data;
			base = 0;
			for (index = 0; index < rain->m_dropCount; index++) {
				*output++ = (LegoU16) base;
				*output++ = (LegoU16) (base + 1);
				*output++ = (LegoU16) (base + 2);
				*output++ = (LegoU16) base;
				*output++ = (LegoU16) (base + 1);
				*output++ = (LegoU16) (base + 3);
				*output++ = (LegoU16) base;
				*output++ = (LegoU16) (base + 1);
				*output++ = (LegoU16) (base + 4);
				*output++ = (LegoU16) base;
				*output++ = (LegoU16) (base + 1);
				*output++ = (LegoU16) (base + 5);
				base += 6;
			}
			DecompThiscallVoid(&indexDispatch->m_unlock, indices, 1, 1);
		}
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		DecompThiscallVoid(&renderer->m_prepareDrawPlan, g_displayRenderer, (RendererStagePlanRequest*) rain->m_quadPacket);
	}

	rain->m_dropTextures[0] = g_displayRenderer->CreateTextureResource(
		"game data\\common\\effects\\common\\textures\\raindrop1.tga",
		0,
		-1,
		1,
		1
	);
	rain->m_dropTextures[1] = g_displayRenderer->CreateTextureResource(
		"game data\\common\\effects\\common\\textures\\raindrop2.tga",
		0,
		-1,
		1,
		1
	);

	// The lens drops: whole-texture sprites, alignment 3.
	parameters[11] = (LegoU32) rain->m_dropTextures[0];
	values[12] = 0.0f;
	values[13] = 1.0f;
	values[14] = 1.0f;
	values[15] = 0.0f;
	parameters[10] = 0xffffffff;
	parameters[18] = 0;
	parameters[19] = 3;
	parameters[16] = 0;
	WorldRainLensDrop* lens = rain->m_lensDrops;
	for (index = 0; index < c_worldRainLensDrops; index++, lens++) {
		values[0] = 0.0f;
		values[1] = 0.0f;
		values[2] = 0.05f;
		values[3] = 0.0f + 0.05f;
		parameters[11] = (LegoU32) rain->m_dropTextures[1];
		parameters[17] = 2;
		lens->m_sprites[0] = g_globalOverlayManager.AllocateSprite(parameters);
		lens->m_sprites[0]->SetVisible(0);
		parameters[11] = (LegoU32) rain->m_dropTextures[0];
		parameters[17] = 6;
		lens->m_sprites[1] = g_globalOverlayManager.AllocateSprite(parameters);
		lens->m_sprites[1]->SetVisible(0);
		lens->m_active = 0;
	}

	// The lightning flash: an untextured full-screen sprite, pale blue.
	LegoU8* flashColor = (LegoU8*) &parameters[10];
	flashColor[0] = 0xff;
	flashColor[1] = 0xc0;
	flashColor[2] = 0xc0;
	flashColor[3] = 0;
	values[0] = 0.0f;
	values[1] = 0.0f;
	values[2] = 1.0f;
	values[3] = 1.0f;
	parameters[11] = 0xffffffff;
	parameters[19] = 3;
	parameters[17] = 3;
	rain->m_flash = g_globalOverlayManager.AllocateSprite(parameters);
	rain->m_flash->SetVisible(0);

	static CharBuffer24 thunderNames[3] = {CharBuffer24("Thunder1"), CharBuffer24("Thunder2"), CharBuffer24("Thunder3")};
	static CharBuffer128 thunderPaths[3] = {
		CharBuffer128("Game Data\\sounds\\common\\weather\\thund_02.vag"),
		CharBuffer128("Game Data\\sounds\\common\\weather\\thund_03.vag"),
		CharBuffer128("Game Data\\sounds\\common\\weather\\thund_04.vag")
	};
	static AudioSourceTemplate thunderSounds[3] = {
		AudioSourceTemplate(thunderNames[0], thunderPaths[0], CharBuffer24("NON C OBJECT")),
		AudioSourceTemplate(thunderNames[1], thunderPaths[1], CharBuffer24("NON C OBJECT")),
		AudioSourceTemplate(thunderNames[2], thunderPaths[2], CharBuffer24("NON C OBJECT"))
	};
	AudioService* audio = GetAudioService(1);
	for (index = 0; index < 3; index++) {
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &thunderSounds[index], (LegoU32) rain, 0);
		AudioSourceRecord* sound =
			DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) rain, (LPCSTR) thunderNames[index].m_data);
		rain->m_thunder[index] = sound;
		DecompThiscallVoid(&sound->m_vtable->m_setFlagsHigh, sound, 0x100);
	}
}

// Fades the rain towards full while outdoors (over 120 updates at 30 per
// second) and out otherwise (over 15), moves the wind towards a random new
// direction now and then (over 400 updates), wraps the drops into the box and
// lets them fall, starts lens drops while the camera drives into the rain or
// faces up into it, ages the lens drops, and runs the thunder: a random wait
// of up to 30 seconds, a near (with a flash) or far roll, and a third roll
// 120 updates after either.
// PS2 cWorldRain::Update.
// STUB: LEGORACERS2 0x0046c360
LegoU32 __fastcall WorldRainUpdate(void* p_object, void*)
{
	WorldRainSystem* rain = (WorldRainSystem*) p_object;
	LegoU32 startLensDrop = 0;
	Vector3 high = rain->m_center;
	Vector3 low = rain->m_center;
	RefreshWorldRainOutdoors(rain);
	if (rain->m_outdoors == 1) {
		if (rain->m_intensity < 1.0f) {
			rain->m_intensity = (1.0f / 120.0f) * g_simulationFrameRateScale + rain->m_intensity;
		}
		if (rain->m_intensity > 1.0f) {
			rain->m_intensity = 1.0f;
		}
	}
	else {
		if (rain->m_intensity > 0.0f) {
			rain->m_intensity = rain->m_intensity - g_simulationFrameRateScale * (1.0f / 15.0f);
		}
		if (rain->m_intensity < 0.0f) {
			rain->m_intensity = 0.0f;
		}
	}
	high.m_x = high.m_x + 10.0f;
	low.m_x = low.m_x - 10.0f;
	high.m_y = high.m_y + 10.0f;
	high.m_z = high.m_z + 10.0f;
	low.m_y = low.m_y - 10.0f;
	low.m_z = low.m_z - 10.0f;

	if (rain->m_gustTimer == -300) {
		if (NextWorldRainRandom() > 0.995f) {
			LegoFloat first = NextWorldRainRandom();
			LegoFloat second = NextWorldRainRandom();
			rain->m_fallStep.m_x = (second - 0.5f) * 0.15f;
			rain->m_fallStep.m_y = -0.3f;
			rain->m_fallStep.m_z = (first - 0.5f) * 0.15f;
			rain->m_fallStep.m_x = rain->m_fallStep.m_x - rain->m_fall.m_x;
			rain->m_fallStep.m_y = rain->m_fallStep.m_y - rain->m_fall.m_y;
			rain->m_fallStep.m_z = rain->m_fallStep.m_z - rain->m_fall.m_z;
			rain->m_gustTimer = 400;
			rain->m_fallStep.m_x = rain->m_fallStep.m_x * 0.0025f;
			rain->m_fallStep.m_y = rain->m_fallStep.m_y * 0.0025f;
			rain->m_fallStep.m_z = rain->m_fallStep.m_z * 0.0025f;
		}
	}
	else {
		rain->m_gustTimer--;
		if (rain->m_gustTimer > 0) {
			rain->m_fall.m_x = rain->m_fallStep.m_x + rain->m_fall.m_x;
			rain->m_fall.m_y = rain->m_fallStep.m_y + rain->m_fall.m_y;
			rain->m_fall.m_z = rain->m_fallStep.m_z + rain->m_fall.m_z;
		}
	}

	Vector3* drop = rain->m_drops;
	LegoS32 index = 0;
	while (index < rain->m_dropCount) {
		if (drop->m_x > high.m_x) {
			drop->m_x = drop->m_x - 20.0f;
		}
		else if (drop->m_x < low.m_x) {
			drop->m_x = drop->m_x + 20.0f;
		}
		if (drop->m_y > high.m_y) {
			drop->m_y = drop->m_y - 20.0f;
		}
		else if (drop->m_y < low.m_y) {
			drop->m_y = drop->m_y + 20.0f;
		}
		if (drop->m_z > high.m_z) {
			drop->m_z = drop->m_z - 20.0f;
		}
		else if (drop->m_z < low.m_z) {
			drop->m_z = drop->m_z + 20.0f;
		}
		drop->m_x = drop->m_x + rain->m_fall.m_x;
		drop->m_y = drop->m_y + rain->m_fall.m_y;
		drop->m_z = rain->m_fall.m_z + drop->m_z;
		++index;
		drop++;
	}

	if (rain->m_camera != NULL) {
		const Vector3* eye = GetWorldRainCameraPosition(rain->m_camera);
		Vector3 moved;
		moved.m_x = eye->m_x - rain->m_lastEye.m_x;
		moved.m_y = eye->m_y - rain->m_lastEye.m_y;
		moved.m_z = eye->m_z - rain->m_lastEye.m_z;
		rain->m_lastEye = *GetWorldRainCameraPosition(rain->m_camera);
		rain->m_cameraSpeed = (LegoFloat) sqrt(moved.Dot(&moved));
		Matrix3 rotation = *GetWorldRainCameraRotation(rain->m_camera);
		Vector3 forward;
		forward.m_x = rotation.m_values[0][2];
		forward.m_y = rotation.m_values[1][2];
		forward.m_z = rotation.m_values[2][2];
		if (rain->m_cameraSpeed > 0.005f) {
			if (moved.m_z * forward.m_z + moved.m_y * forward.m_y + moved.m_x * forward.m_x > 0.0f) {
				LegoFloat chance = NextWorldRainRandom();
				LegoFloat speed = rain->m_cameraSpeed < 1.0f ? rain->m_cameraSpeed : 1.0f;
				if (chance > 1.0f - speed * 0.5f) {
					startLensDrop = 1;
				}
			}
		}
		else if (forward.m_z * rain->m_fall.m_z + forward.m_y * rain->m_fall.m_y + forward.m_x * rain->m_fall.m_x < 0.0f) {
			if (NextWorldRainRandom() > 0.95f) {
				startLensDrop = 1;
			}
		}
	}

	WorldRainLensDrop* lens = rain->m_lensDrops;
	index = 0;
	while (index < c_worldRainLensDrops) {
		if (lens->m_active == 1) {
			LegoS32 age = lens->m_age;
			lens->m_age = age + 1;
			if (age >= 30) {
				lens->m_targetSize = RoundWorldRainValue(NextWorldRainRandom() * 8.0f) + 2;
				lens->m_age = 0;
			}
			if (lens->m_size < lens->m_targetSize) {
				++lens->m_size;
			}
			else if (lens->m_size > lens->m_targetSize) {
				lens->m_size--;
			}
			LegoFloat growth = lens->m_size * 0.000125f;
			GlobalOverlaySprite* sprite = lens->m_sprites[0];
			LegoFloat left = sprite->m_left;
			LegoFloat top = sprite->m_top;
			LegoFloat offset[2];
			offset[0] = rain->m_cameraSpeed * 0.012f * (left - 0.5f);
			offset[1] = (top + 1.0f) * (rain->m_cameraSpeed * 0.005f) + growth;
			sprite->Translate(offset);
			lens->m_sprites[1]->Translate(offset);
			lens->m_life--;
			if (lens->m_life <= 0) {
				lens->m_active = 0;
			}
		}
		else if (startLensDrop == 1) {
			startLensDrop = 0;
			if (rain->m_outdoors == 1) {
				lens->Start(rain->m_lensDropAspect);
				lens->m_active = 1;
			}
		}
		LegoU32 color = WorldRainGrey((LegoU8) lens->m_life);
		lens->m_sprites[0]->SetColor(&color);
		lens->m_sprites[1]->SetColor(&color);
		index++;
		lens++;
	}

	rain->m_thunderTimer--;
	if (rain->m_thunderTimer < -120 && rain->m_outdoors == 1) {
		rain->m_thunderTimer = RoundWorldRainValue(NextWorldRainRandom() * (LegoS32) g_simulationFrameRate * 30.0f);
	}
	if (rain->m_thunderTimer == 0) {
		rain->m_thunderKind = RoundWorldRainValue(NextWorldRainRandom());
		AudioSourceRecord* sound = rain->m_thunder[rain->m_thunderKind];
		DecompThiscallVoid(&sound->m_vtable->m_resetPlaybackState, sound);
		if (rain->m_thunderKind == 1 && !(NextWorldRainRandom() * 4.0f > 2.5f)) {
			rain->m_thunderKind = 0;
		}
	}
	if (rain->m_thunderTimer == -120) {
		AudioSourceRecord* sound = rain->m_thunder[2];
		DecompThiscallVoid(&sound->m_vtable->m_resetPlaybackState, sound);
	}
	return 1;
}

// For the camera being drawn: shows the live lens drops and queues the rain
// on the renderer's first sorted draw list (kind 4, sort key 1); the list
// later calls slot +0x0c. Other cameras hide the lens drops. Then shows the
// lightning flash for the 50 updates after a near thunder, fading from alpha
// 200.
// PS2 cWorldRain::Render.
// STUB: LEGORACERS2 0x0046cad0
void __fastcall WorldRainRender(void* p_object, void*)
{
	WorldRainSystem* rain = (WorldRainSystem*) p_object;
	WorldRainLensDrop* lens;
	LegoS32 index;
	if (rain->m_camera != g_unk0x00679ef0) {
		lens = rain->m_lensDrops;
		for (index = 0; index < c_worldRainLensDrops; index++, lens++) {
			lens->m_sprites[0]->SetVisible(0);
			lens->m_sprites[1]->SetVisible(0);
		}
	}
	else {
		lens = rain->m_lensDrops;
		for (index = 0; index < c_worldRainLensDrops; index++, lens++) {
			lens->m_sprites[0]->SetVisible(lens->m_active);
			lens->m_sprites[1]->SetVisible(lens->m_active);
		}
		RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
		typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
		DecompThiscallVoid((const Insert*) queue->m_vtable, queue, 4, 0, (LegoU32) rain, 1);
	}
	LegoS32 timer = rain->m_thunderTimer;
	if (timer <= 0 && timer > -50 && rain->m_thunderKind == 1) {
		LegoS32 alpha = timer * 4 + 200;
		if (alpha >= 0xff) {
			alpha = 0xff;
		}
		rain->m_flash->SetAlpha((LegoU8) alpha);
		rain->m_flash->SetVisible(1);
		return;
	}
	rain->m_flash->SetVisible(0);
}

// Retail 0x0046cba0 (slot +0x0c; inside the inventory entry at 0x0046cad0).
// Moves the box ten units ahead of the camera (scattering the drops again
// after a jump of more than five units) and, while the rain shows, writes the
// streak of every drop at least 1.5 units from the camera across the ground:
// from the drop along the wind (one and a half times the fall) plus a lean
// against the camera's motion, with four points around the streak's end at
// high detail. The material is lit pale blue, scaled by the intensity.
void __fastcall RenderWorldRainSystem(void* p_object, void*, LegoU32)
{
	WorldRainSystem* rain = (WorldRainSystem*) p_object;
	const Matrix3* rotation = GetWorldRainCameraRotation(rain->m_camera);
	Vector3 ahead;
	ahead.m_x = rotation->m_values[0][2] * 10.0f;
	ahead.m_y = rotation->m_values[1][2] * 10.0f;
	ahead.m_z = rotation->m_values[2][2] * 10.0f;
	Vector3 eye = *GetWorldRainCameraPosition(rain->m_camera);
	Vector3 previous = rain->m_center;
	rain->m_center.m_x = eye.m_x + ahead.m_x;
	rain->m_center.m_y = eye.m_y + ahead.m_y;
	rain->m_center.m_z = eye.m_z + ahead.m_z;
	Vector3 shift;
	shift.m_x = previous.m_x - rain->m_center.m_x;
	shift.m_y = previous.m_y - rain->m_center.m_y;
	shift.m_z = previous.m_z - rain->m_center.m_z;
	if ((LegoFloat) sqrt(shift.Dot(&shift)) > 5.0f) {
		rain->ScatterDrops();
	}
	if (!(rain->m_intensity > 0.0f)) {
		return;
	}

	RendererAuxiliaryResourceRecord* material = g_displayRenderer->GetAuxiliaryResource(rain->m_material);
	Quaternion orientation;
	orientation.m_x = 0.0f;
	orientation.m_y = 0.0f;
	orientation.m_z = 0.0f;
	orientation.m_w = 1.0f;
	Vector3 origin;
	origin.m_x = 0.0f;
	origin.m_y = 0.0f;
	origin.m_z = 0.0f;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_setWorldQuaternion, g_displayRenderer, &orientation, &origin);
	LegoFloat color[4];
	color[0] = 0.75f;
	color[1] = 0.75f;
	color[2] = 1.0f;
	color[3] = 1.0f;
	LegoU32 lightCount = 0;
	Vector3 lightPoint;
	lightPoint.m_x = 0.0f;
	lightPoint.m_y = 0.0f;
	lightPoint.m_z = 0.0f;
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_selectLights, g_displayRenderer, &lightPoint, 0.0f, 0, &lightCount);

	// The lean: away from the box across the ground (straight down with the
	// input-sequence flag 0x400), as far as the camera moved up to half a unit.
	Vector3 slant;
	slant.m_x = eye.m_x - rain->m_center.m_x;
	slant.m_y = 0.0f;
	slant.m_z = eye.m_z - rain->m_center.m_z;
	if (slant.m_z * slant.m_z + slant.m_x * slant.m_x == 0.0f) {
		slant.m_x = 1.0f;
		slant.m_y = 0.0f;
		slant.m_z = 1.0f;
	}
	LegoU8* sequenceState = (LegoU8*) ((SecondaryManager*) g_gameController.m_secondaryManager)->m_unk0x17c;
	if (*(LegoU32*) (sequenceState + 0x178) & 0x400) {
		slant.m_x = 0.0f;
		slant.m_y = -1.0f;
		slant.m_z = 0.0f;
	}
	slant.Normalize();
	LegoFloat lean = rain->m_cameraSpeed < 0.5f ? rain->m_cameraSpeed : 0.5f;
	Vector3 streak;
	streak.m_x = lean * slant.m_x + rain->m_fall.m_x * 1.5f;
	streak.m_y = lean * slant.m_y + rain->m_fall.m_y * 1.5f;
	streak.m_z = lean * slant.m_z + rain->m_fall.m_z * 1.5f;
	Vector3 tail;
	tail.m_x = streak.m_x * 0.8f;
	tail.m_y = streak.m_y * 0.8f;
	tail.m_z = streak.m_z * 0.8f;

	RendererVertexBuffer* vertices = rain->m_linePacket->m_vertices;
	const RendererVertexBufferDispatch* vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	DecompThiscallVoid(&vertexDispatch->m_setBufferPolicy, vertices, 1);
	LegoS32 visible = 0;
	if (DecompThiscall(&vertexDispatch->m_lock, vertices, 0, 0, 1, 1) == 1) {
		LegoU8* output = DecompThiscall(&vertexDispatch->m_getVertex, vertices, 0);
		output += DecompThiscall(&vertexDispatch->m_getPositionOffset, vertices);
		LegoS32 stride = DecompThiscall(&vertexDispatch->m_getStride, vertices);
		Vector3* drop = rain->m_drops;
		for (LegoS32 index = 0; index < rain->m_dropCount; index++, drop++) {
			Vector3 fromEye;
			fromEye.m_x = drop->m_x - eye.m_x;
			fromEye.m_y = 0.0f;
			fromEye.m_z = drop->m_z - eye.m_z;
			if (fromEye.m_z * fromEye.m_z + fromEye.m_x * fromEye.m_x + fromEye.m_y * fromEye.m_y < 2.25f) {
				continue;
			}
			Vector3* point = (Vector3*) output;
			*point = *drop;
			output += stride;
			point = (Vector3*) output;
			point->m_x = streak.m_x + drop->m_x;
			point->m_y = streak.m_y + drop->m_y;
			point->m_z = streak.m_z + drop->m_z;
			output += stride;
			if (rain->m_highDetail != 0) {
				LegoFloat endX = tail.m_x + drop->m_x;
				LegoFloat endY = tail.m_y + drop->m_y;
				LegoFloat endZ = tail.m_z + drop->m_z;
				point = (Vector3*) output;
				point->m_x = endX;
				point->m_y = endY;
				point->m_z = endZ - 0.015f;
				output += stride;
				point = (Vector3*) output;
				point->m_x = endX - 0.015f;
				point->m_y = endY;
				point->m_z = endZ;
				output += stride;
				point = (Vector3*) output;
				point->m_x = endX;
				point->m_y = endY;
				point->m_z = endZ - 0.015f + 0.03f;
				output += stride;
				point = (Vector3*) output;
				point->m_x = endX - 0.015f + 0.03f;
				point->m_y = endY;
				point->m_z = endZ;
				output += stride;
			}
			else {
				output += stride * 4;
			}
			visible++;
		}
		DecompThiscallVoid(&vertexDispatch->m_unlock, vertices, 1);
	}
	DecompThiscallVoid(&vertexDispatch->m_setBufferPolicy, vertices, 0);
	rain->m_linePacket->m_primitiveCount = (LegoU16) visible;
	rain->m_linePacket->m_vertexCount = (LegoU16) (visible * 6);
	if (visible <= 0) {
		return;
	}
	LegoS32 component;
	if (rain->m_drawLines != 0) {
		LegoFloat scale = rain->m_intensity * (rain->m_highDetail != 0 ? 0.125f : 0.25f);
		for (component = 0; component < 4; component++) {
			material->m_scaledColor1[component] = color[component] * scale;
		}
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		DecompThiscallVoid(&renderer->m_drawRendererPacket, g_displayRenderer, rain->m_linePacket);
	}
	if (rain->m_highDetail != 0) {
		rain->m_quadPacket->m_primitiveCount = (LegoU16) (visible * 4);
		rain->m_quadPacket->m_vertexCount = (LegoU16) (visible * 6);
		LegoFloat scale = rain->m_intensity * (rain->m_drawLines != 0 ? 0.125f : 0.25f);
		for (component = 0; component < 4; component++) {
			material->m_scaledColor1[component] = color[component] * scale;
		}
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		DecompThiscallVoid(&renderer->m_drawRendererPacket, g_displayRenderer, rain->m_quadPacket);
	}
}

// Unregisters the thunder sounds and releases the sprites, the textures, the
// two packets (the triangle packet shares the line packet's vertex buffer,
// so it lets go of it first), the material and the drops.
// PS2 cWorldRain::Shutdown.
// FUNCTION: LEGORACERS2 0x0046d2d0
void __fastcall WorldRainShutdown(void* p_object, void*)
{
	WorldRainSystem* rain = (WorldRainSystem*) p_object;
	AudioService* audio = GetAudioService(1);
	DecompThiscallVoid(&audio->m_vtable->m_removeSource, audio, (LegoU32) rain);
	rain->m_flash->Release();
	for (LegoS32 index = 0; index < c_worldRainLensDrops; index++) {
		rain->m_lensDrops[index].m_sprites[0]->Release();
		rain->m_lensDrops[index].m_sprites[1]->Release();
	}
	g_displayRenderer->ReleaseTextureResourceReference(rain->m_dropTextures[1], 1);
	g_displayRenderer->ReleaseTextureResourceReference(rain->m_dropTextures[0], 1);
	RendererDrawPacketView* packet;
	if (rain->m_quadPacket != NULL) {
		rain->m_quadPacket->m_vertices = NULL;
		packet = rain->m_quadPacket;
		if (packet != NULL) {
			packet->ReleaseRendererDrawPacket();
			FreeHeapMemory(packet);
		}
		rain->m_quadPacket = NULL;
	}
	packet = rain->m_linePacket;
	if (packet != NULL) {
		packet->ReleaseRendererDrawPacket();
		FreeHeapMemory(packet);
		rain->m_linePacket = NULL;
	}
	g_displayRenderer->ReleaseTextureResourceReference(rain->m_streakTexture, 1);
	g_displayRenderer->ReleaseAuxiliaryResource(rain->m_material);
	if (rain->m_drops != NULL) {
		MemoryHeap* heap = GetMemoryHeap();
		heap->Free(rain->m_drops);
	}
}

// Sets the intensity to full outdoors or none indoors and scatters every
// drop at random over the 20-unit box around m_center.
// STUB: LEGORACERS2 0x0046d3c0
void WorldRainSystem::ScatterDrops()
{
	RefreshWorldRainOutdoors(this);
	LegoS32 index = 0;
	m_intensity = m_outdoors != 0 ? 1.0f : 0.0f;
	Vector3* drop = m_drops;
	if (m_dropCount > index) {
		LegoFloat second;
		do {
			LegoFloat first = NextWorldRainRandom();
			second = NextWorldRainRandom();
			LegoFloat third = NextWorldRainRandom();
			*drop = m_center;
			drop->m_x = (third - 0.5f) * 20.0f + drop->m_x;
			drop->m_y = (second - 0.5f) * 20.0f + drop->m_y;
			drop->m_z = (first - 0.5f) * 20.0f + drop->m_z;
			index++;
			drop++;
		} while (index < m_dropCount);
	}
}

// Retail first default-constructs the record copy (flags 0, the empty name
// and "NoName"), then overwrites all of it. It builds the type word with
// GameObjectType's constructor (0x00401410).
// FUNCTION: LEGORACERS2 0x0046d540
WorldRain::WorldRain(WorldRainTemplate* p_template)
	: GameObject(e_gameObjectClass9, &p_template->m_base, NULL), m_count(0)
{
	m_vtable = &g_worldRainDispatch;
	memcpy(&m_data, p_template, sizeof(m_data));
}

// Shares the drops between the active cameras (at most four), scales them
// with the detail level and creates and sets up one rain system per camera.
// FUNCTION: LEGORACERS2 0x0046d5d0
void __fastcall InitializeWorldRain(GameObject* p_object, void*)
{
	WorldRain* rain = (WorldRain*) p_object;
	LegoS32 level = g_displayRenderer->m_unk0x4d0;
	LegoFloat scale = 1.0f;
	GameManager* manager = GetGameManager();
	rain->Initialize();
	rain->m_count = CountActiveGameCameras(manager);
	if (rain->m_count > c_worldRainCameras) {
		rain->m_count = c_worldRainCameras;
	}
	if (rain->m_count == 0) {
		return;
	}
	LegoS32 perCamera = rain->m_data.m_dropCount / rain->m_count;
	rain->m_data.m_dropCount = perCamera;
	if (level <= 6) {
		scale = 1.0f - (LegoFloat) (6 - level) * 0.15f;
	}
	else if (level >= 8) {
		scale = (LegoFloat) (level - 8) * 0.2f + 1.0f;
	}
	rain->m_data.m_dropCount = RoundWorldRainValue(perCamera * scale);
	for (LegoS32 index = 0; index < rain->m_count; index++) {
		void* storage = AllocateHeapMemory(sizeof(WorldRainSystem));
		WorldRainSystem* system;
		if (storage != NULL) {
			system = new (storage) WorldRainSystem(&rain->m_data, manager->FindActiveGameCamera(index));
		}
		else {
			system = NULL;
		}
		rain->m_systems[index] = system;
		DecompThiscallVoid(&system->m_vtable->m_initialize, system);
	}
}

// Retail 0x0046d6f0 (slot +0x18; inside the inventory entry at 0x0046d5d0).
LegoU32 __fastcall UpdateWorldRain(GameObject* p_object, void*, LegoU32)
{
	WorldRain* rain = (WorldRain*) p_object;
	for (LegoS32 index = 0; index < rain->m_count; index++) {
		WorldRainSystem* system = rain->m_systems[index];
		DecompThiscall(EFFECT_UPDATE_SLOT(&system->m_vtable->m_update), system);
	}
	return 0;
}

// Shuts the rain systems down, last first, and frees them. Retail writes the
// systems' destructor in line: it only puts their own table back.
// Retail 0x0046d730 (slot +0x1c; inside the inventory entry at 0x0046d5d0).
void __fastcall RemoveWorldRain(GameObject* p_object, void*)
{
	WorldRain* rain = (WorldRain*) p_object;
	for (LegoS32 index = rain->m_count - 1; index >= 0; index--) {
		WorldRainSystem* system = rain->m_systems[index];
		DecompThiscallVoid(&system->m_vtable->m_shutdown, system);
		system = rain->m_systems[index];
		if (system != NULL) {
			system->m_vtable = &g_worldRainSystemDispatch;
			FreeHeapMemory(system);
		}
	}
	rain->Remove();
}

// Runs every rain system's draw slot.
// Retail 0x0046ead0 (slot +0x30; inside the inventory entry at 0x0046e9b0, in
// the cWorldSnow code, which shares this body).
void __fastcall DrawWorldRain(GameObject* p_object, void*)
{
	WorldRain* rain = (WorldRain*) p_object;
	for (LegoS32 index = 0; index < rain->m_count; index++) {
		WorldRainSystem* system = rain->m_systems[index];
		DecompThiscallVoid(&system->m_vtable->m_draw, system);
	}
}

static const LegoChar* __fastcall GetWorldRainFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x0046d7a0 (factory slot +0x04; inside the inventory entry at 0x0046d780).
static GameObject* __fastcall ConstructWorldRain(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(WorldRain));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) WorldRain((WorldRainTemplate*) p_template);
}

// GLOBAL: LEGORACERS2 0x00532abc
static const GameObjectFactoryDispatch g_worldRainFactoryDispatch = {
	&GetWorldRainFactoryClassName,
	&ConstructWorldRain,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct WorldRainFactoryRegistration : GameObjectFactoryEntry {
	WorldRainFactoryRegistration() : GameObjectFactoryEntry("cWorldRain") { m_vtable = &g_worldRainFactoryDispatch; }
};

// Registered by the static initializer at 0x0046d780.
// GLOBAL: LEGORACERS2 0x005719f0
static WorldRainFactoryRegistration g_worldRainFactoryRegistration;
