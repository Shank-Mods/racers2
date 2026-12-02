#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/state/gamerandom.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "memory/memoryblock.h"
#include "memory/memoryheap.h"
#include "physics/timing/simulationtiming.h"
#include "render/buffers/rendererbuffer.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/draw/rendererdrawpacketview.h"
#include "render/resources/rendererrecords.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <math.h>
#include <new.h>
#include <stddef.h>
#include <string.h>

// Shooting stars ("cShootingStars", type 9; PS2 ShootingStars), used on the
// Mars tracks. The object keeps a pool of streaks in the sky around the
// camera. Each update a free streak may start (with a chance set by the
// record's frequency) at a random point on a ring 3072 to 4608 units out and
// 1536 up; its head then races along +X for a quarter of a second while the
// tail stays put, and the streak fades out over the following second.
//
// Every live streak is one quad (two triangles) four units across in total,
// orange (red ff, green b0) with the streak's alpha, its points pulled down
// with the square of their distance from the camera so the sky looks curved.
// The geometry is in camera-relative space: the render slot draws it with
// the camera's position as the world origin.

// Retail .rdata 0x00533074.
static const LegoFloat c_shootingStarsPi = 3.14159274f;

// How long a streak lives (milliseconds): the head moves for the first
// quarter second and the streak fades out until 1250.
static const LegoFloat c_shootingStarsMoveTime = 250.0f;
static const LegoFloat c_shootingStarsLifeTime = 1250.0f;

// Retail .rdata 0x005330d8: the drop per squared unit of distance.
static const LegoFloat c_shootingStarsCurve = -8.13802e-06f;

// The record of a shooting-stars object.
struct ShootingStarsTemplate {
	GameObjectTemplate m_base; // 0x00
	LegoS32 m_starCount;       // 0x34, streaks in the pool
	LegoFloat m_frequency;     // 0x38, a quarter of the streaks started per second
};
DECOMP_SIZE_ASSERT(ShootingStarsTemplate, 0x3c);

// One streak. Free streaks have a negative age.
struct ShootingStar {
	ShootingStar() { m_age = -1.0f; }

	Vector3 m_tail;    // 0x00, where the streak started
	LegoFloat m_speed; // 0x0c, units per update along the drift
	Vector3 m_head;    // 0x10
	LegoFloat m_age;   // 0x1c, milliseconds; -1 when free
};
DECOMP_SIZE_ASSERT(ShootingStar, 0x20);
DECOMP_STATIC_ASSERT(offsetof(ShootingStar, m_head) == 0x10);
DECOMP_STATIC_ASSERT(offsetof(ShootingStar, m_age) == 0x1c);

struct ShootingStars : GameObject {
	ShootingStars(ShootingStarsTemplate* p_template);

	ShootingStarsTemplate m_data;    // 0x58, copy of the record
	RendererDrawPacketView* m_packet; // 0x94, one quad per live streak
	ShootingStar* m_stars;           // 0x98, m_data.m_starCount streaks
	Vector3 m_drift;                 // 0x9c, direction the heads move in, (1, 0, 0)
	LegoS32 m_material;              // 0xa8
	LegoU32 m_color;                 // 0xac, vertex colour; the alpha byte is set per streak
	LegoFloat m_startThreshold;      // 0xb0, a free streak starts when a random value is above this
};
DECOMP_SIZE_ASSERT(ShootingStars, 0xb4);
DECOMP_STATIC_ASSERT(offsetof(ShootingStars, m_data) == 0x58);
DECOMP_STATIC_ASSERT(offsetof(ShootingStars, m_packet) == 0x94);
DECOMP_STATIC_ASSERT(offsetof(ShootingStars, m_drift) == 0x9c);
DECOMP_STATIC_ASSERT(offsetof(ShootingStars, m_startThreshold) == 0xb0);

void __fastcall InitializeShootingStars(GameObject* p_object, void*);
LegoU32 __fastcall UpdateShootingStars(GameObject* p_object, void*, LegoU32);
void __fastcall RemoveShootingStars(GameObject* p_object, void*);
void __fastcall DrawShootingStars(GameObject* p_object, void*);
void __fastcall RenderShootingStars(GameObject* p_object, void*, LegoU32);

// Retail table 0x00533080.
static const GameObjectDispatchView g_shootingStarsDispatch = {
	&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeShootingStars,
	&GameObjectBaseZero,
	&UpdateShootingStars,
	&RemoveShootingStars,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&DrawShootingStars,
	&RenderShootingStars,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

// Retail converts with fistp in the FPU's default rounding mode: to nearest,
// ties to even. This does the same without touching the FPU state.
static LegoS32 RoundShootingStarsValue(LegoFloat p_value)
{
	LegoFloat whole = (LegoFloat) floor(p_value);
	LegoFloat fraction = p_value - whole;
	LegoS32 result = (LegoS32) whole;
	if (fraction > 0.5f || (fraction == 0.5f && (result & 1) != 0)) {
		result++;
	}
	return result;
}

static inline GameFloatRandom* ShootingStarsRandomStream()
{
	return &GetGameRandomState()->m_floatStreams[1];
}

// A value in [0, 1) from the second float stream; retail writes this out in
// line.
static inline LegoFloat NextShootingStarsRandom()
{
	GameFloatRandom* stream = ShootingStarsRandomStream();
	stream->m_frame = stream->m_multiplier * stream->m_frame + stream->m_increment;
	LegoU32 bits = (stream->m_mantissaMask & stream->m_frame) | stream->m_state;
	LegoFloat value;
	memcpy(&value, &bits, sizeof(value));
	return value - 1.0f;
}

// The camera being drawn keeps its world position at +0x188 (see
// RenderableGameObjectView in gameobjectrenderprep.cpp).
static inline const Vector3* GetShootingStarsCameraPosition()
{
	return (const Vector3*) ((const LegoU8*) g_unk0x00679ef0 + 0x188);
}

// Retail first default-constructs the record copy (flags 0, the empty name
// and "NoName"), then overwrites all of it. It builds the type word with
// GameObjectType's constructor (0x00401410).
// STUB: LEGORACERS2 0x00479060
ShootingStars::ShootingStars(ShootingStarsTemplate* p_template)
	: GameObject(e_gameObjectClass9, &p_template->m_base, NULL)
{
	m_vtable = &g_shootingStarsDispatch;
	memcpy(&m_data, p_template, sizeof(m_data));
	m_packet = NULL;
	m_stars = NULL;
}

// Allocates the streaks (all free), loads an untextured material, builds the
// draw packet (four vertices and two triangles per streak, the indices
// written once here), sets the colour and the drift, and works out the start
// threshold so that about 4 * m_frequency streaks start per second.
// STUB: LEGORACERS2 0x00479100
void __fastcall InitializeShootingStars(GameObject* p_object, void*)
{
	ShootingStars* stars = (ShootingStars*) p_object;
	stars->Initialize();

	LegoS32 count = stars->m_data.m_starCount;
	void* storage = AllocateHeapMemory(count * sizeof(ShootingStar));
	ShootingStar* pool = NULL;
	if (storage != NULL) {
		pool = (ShootingStar*) storage;
		for (LegoS32 star = 0; star < count; star++) {
			new (&pool[star]) ShootingStar;
		}
	}
	stars->m_stars = pool;

	// Retail leaves m_modeFactor and the bytes after m_callback unset; the
	// renderer's InitializeFrom sets the bookkeeping fields itself.
	RendererAuxiliaryResourceRecord material;
	LegoS32 component;
	for (component = 0; component < 4; component++) {
		material.m_color0[component] = 0.0f;
		material.m_color1[component] = 0.0f;
		material.m_color2[component] = 0.0f;
		material.m_scaledColor1[component] = 0.0f;
	}
	material.m_power = 0.0f;
	material.m_modeFactor = 0.0f;
	material.m_mode = 1;
	material.m_path[0] = '\0';
	material.m_callback = NULL;
	stars->m_material = g_displayRenderer->AcquireAuxiliaryResource(&material, 1);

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
	stars->m_packet = packet;
	packet->m_auxiliaryRecord = (LegoS16) stars->m_material;
	packet->m_primitiveCount = 0;
	packet->m_vertexCount = 0;

	count = stars->m_data.m_starCount;
	LegoS32 indexCount = count * 6;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	stars->m_packet->m_vertices =
		DecompThiscall(&renderer->m_createVertexBuffer, g_displayRenderer, 0xd, count * 4, 1, 1);
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	stars->m_packet->m_indices = DecompThiscall(&renderer->m_createIndexBuffer, g_displayRenderer, 0, indexCount);

	// No texture: one default slot with the "none" mask.
	RendererDefaultRecord* defaults = &stars->m_packet->m_defaults;
	defaults->m_unk0x00 = 0;
	defaults->m_unk0x04 = 0;
	defaults->m_unk0x07 = 1;
	defaults = &stars->m_packet->m_defaults;
	if ((LegoS16) defaults->m_unk0x04 < 4) {
		RendererDefaultSlot* slot = &defaults->m_slots[(LegoS16) defaults->m_unk0x04];
		defaults->m_unk0x04++;
		slot->m_value = 0;
		slot->m_mask = 0xffff;
		slot->m_kind = 0;
		slot->m_flags = 0;
		defaults->m_unk0x00 |= 1;
	}
	stars->m_packet->m_flags |= 0x20;
	stars->m_packet->m_flags |= 0x40;

	// Two triangles per streak: 0 1 2 and 1 3 2 over its four vertices,
	// built in scratch memory from the end of the heap and appended to the
	// index buffer.
	RendererIndexBuffer* indices = stars->m_packet->m_indices;
	const RendererIndexBufferDispatch* indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
	if (DecompThiscall(&indexDispatch->m_lock, indices, 0, indexCount, 1) == 1) {
		LegoU32 bytes = indexCount * sizeof(LegoU16);
		LegoU16* scratch = (LegoU16*) GetMemoryHeap()->AllocateFromEnd(bytes, "Temp indices");
		LegoU16* output = scratch;
		LegoS32 base = 0;
		for (LegoS32 star = 0; star < stars->m_data.m_starCount; star++) {
			*output++ = (LegoU16) base;
			*output++ = (LegoU16) (base + 1);
			*output++ = (LegoU16) (base + 2);
			*output++ = (LegoU16) (base + 1);
			*output++ = (LegoU16) (base + 3);
			*output++ = (LegoU16) (base + 2);
			base += 4;
		}
		CopyMemoryBlock(indices->m_writtenEnd, scratch, bytes);
		indices->m_writtenEnd += bytes;
		GetMemoryHeap()->Free(scratch);
		DecompThiscallVoid(&indexDispatch->m_unlock, indices, 1, 1);
	}

	// Blue 0, green 0xb0, red 0xff; the alpha is filled in per streak.
	stars->m_color = 0x00ffb000;
	stars->m_drift.m_x = 1.0f;
	stars->m_drift.m_y = 0.0f;
	stars->m_drift.m_z = 0.0f;
	stars->m_startThreshold =
		1.0f - stars->m_data.m_frequency / ((LegoFloat) (LegoS32) g_simulationFrameRate * 0.25f);
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_prepareDrawPlan, g_displayRenderer, (RendererStagePlanRequest*) stars->m_packet);
}

// The inventory entry at 0x00479490 is RendererDefaultRecord's constructor,
// recovered with the renderer records and used above through placement new.

// Releases the packet, the material and the streaks.
// FUNCTION: LEGORACERS2 0x004794d0
void __fastcall RemoveShootingStars(GameObject* p_object, void*)
{
	ShootingStars* stars = (ShootingStars*) p_object;
	RendererDrawPacketView* packet = stars->m_packet;
	if (packet != NULL) {
		packet->ReleaseRendererDrawPacket();
		FreeHeapMemory(packet);
		stars->m_packet = NULL;
	}
	g_displayRenderer->ReleaseAuxiliaryResource(stars->m_material);
	if (stars->m_stars != NULL) {
		FreeHeapMemory(stars->m_stars);
		stars->m_stars = NULL;
	}
	stars->Remove();
}

// The curved-sky drop: points sink with the square of their ground distance
// from the camera.
static inline LegoFloat GetShootingStarsCurvedHeight(const Vector3* p_point)
{
	return p_point->m_z * p_point->m_z * c_shootingStarsCurve + p_point->m_x * p_point->m_x * c_shootingStarsCurve +
		   p_point->m_y;
}

static void WriteShootingStarsVertex(
	RendererVertexBuffer* p_vertices,
	const RendererVertexBufferDispatch* p_dispatch,
	const Vector3* p_position,
	const LegoU32* p_color,
	const RendererTextureCoordinate* p_coordinate
)
{
	DecompThiscallVoid(&p_dispatch->m_setCurrentPosition, p_vertices, p_position);
	DecompThiscallVoid(&p_dispatch->m_setCurrentColor, p_vertices, p_color);
	DecompThiscallVoid(&p_dispatch->m_setCurrentTextureCoordinate, p_vertices, 0, p_coordinate);
	DecompThiscallVoid(&p_dispatch->m_advanceCursor, p_vertices);
}

// Ages the live streaks (moving their heads during the first quarter second
// and fading them afterwards, half alpha until then), writes one quad per
// streak across its tail-to-head line, then perhaps starts the last free
// streak seen at a random point of the sky ring.
// STUB: LEGORACERS2 0x00479540
LegoU32 __fastcall UpdateShootingStars(GameObject* p_object, void*, LegoU32)
{
	ShootingStars* stars = (ShootingStars*) p_object;
	RendererVertexBuffer* vertices = stars->m_packet->m_vertices;
	const RendererVertexBufferDispatch* dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	RendererTextureCoordinate coordinate;
	coordinate.m_u = 0.0f;
	coordinate.m_v = 0.0f;
	LegoS32 vertexCount = 0;
	ShootingStar* freeStar = NULL;

	DecompThiscallVoid(&dispatch->m_setBufferPolicy, vertices, 1);
	if (DecompThiscall(&dispatch->m_lock, vertices, 0, 0, 1, 0) == 1) {
		DecompThiscallVoid(&dispatch->m_setCursor, vertices, 0);
		ShootingStar* star = stars->m_stars;
		for (LegoS32 index = 0; index < stars->m_data.m_starCount; index++, star++) {
			// Retail tests the age's sign bit.
			if (star->m_age < 0.0f) {
				freeStar = star;
				continue;
			}
			star->m_age = g_simulationStepMilliseconds + star->m_age;
			Vector3 drift = stars->m_drift;
			if (star->m_age < c_shootingStarsMoveTime) {
				star->m_head.m_x = drift.m_x * star->m_speed + star->m_head.m_x;
				star->m_head.m_y = drift.m_y * star->m_speed + star->m_head.m_y;
				star->m_head.m_z = drift.m_z * star->m_speed + star->m_head.m_z;
			}
			if (!(star->m_age < c_shootingStarsLifeTime)) {
				star->m_age = -1.0f;
				continue;
			}
			LegoFloat brightness = star->m_age < c_shootingStarsMoveTime
									   ? 0.5f
									   : (c_shootingStarsLifeTime - star->m_age) * 0.0005f;
			LegoU8 alpha = (LegoU8) RoundShootingStarsValue(brightness * 255.0f);
			stars->m_color = (stars->m_color & 0x00ffffff) | ((LegoU32) alpha << 24);

			// The quad's half width: five units across the plane of the
			// streak and the camera (the origin), i.e. (head - tail) x -tail.
			Vector3 away;
			away.m_x = star->m_tail.m_x * -1.0f;
			away.m_y = star->m_tail.m_y * -1.0f;
			away.m_z = star->m_tail.m_z * -1.0f;
			Vector3 along;
			along.m_x = star->m_head.m_x - star->m_tail.m_x;
			along.m_y = star->m_head.m_y - star->m_tail.m_y;
			along.m_z = star->m_head.m_z - star->m_tail.m_z;
			Vector3 side;
			side.m_z = away.m_y * along.m_x - away.m_x * along.m_y;
			side.m_x = away.m_z * along.m_y - away.m_y * along.m_z;
			side.m_y = away.m_x * along.m_z - away.m_z * along.m_x;
			side.Normalize();
			side.m_x = side.m_x * 5.0f;
			side.m_y = side.m_y * 5.0f;
			side.m_z = side.m_z * 5.0f;

			Vector3 point = star->m_tail;
			LegoFloat height = GetShootingStarsCurvedHeight(&point);
			point.m_x = point.m_x - side.m_x;
			point.m_y = height - side.m_y;
			point.m_z = point.m_z - side.m_z;
			WriteShootingStarsVertex(vertices, dispatch, &point, &stars->m_color, &coordinate);

			point = star->m_tail;
			height = GetShootingStarsCurvedHeight(&point);
			point.m_x = side.m_x + point.m_x;
			point.m_y = side.m_y + height;
			point.m_z = side.m_z + point.m_z;
			WriteShootingStarsVertex(vertices, dispatch, &point, &stars->m_color, &coordinate);

			point = star->m_head;
			height = GetShootingStarsCurvedHeight(&point);
			point.m_x = point.m_x - side.m_x;
			point.m_y = height - side.m_y;
			point.m_z = point.m_z - side.m_z;
			WriteShootingStarsVertex(vertices, dispatch, &point, &stars->m_color, &coordinate);

			point = star->m_head;
			height = GetShootingStarsCurvedHeight(&point);
			point.m_x = side.m_x + point.m_x;
			point.m_y = side.m_y + height;
			point.m_z = side.m_z + point.m_z;
			WriteShootingStarsVertex(vertices, dispatch, &point, &stars->m_color, &coordinate);

			vertexCount += 4;
		}
		DecompThiscallVoid(&dispatch->m_unlock, vertices, 1);
	}
	DecompThiscallVoid(&dispatch->m_setBufferPolicy, vertices, 0);

	// Start a streak: speed 0.75 to 1 times 6144 units per second, on the
	// ring at a random angle, 3072 to 4608 units out and 1536 up.
	if (NextShootingStarsRandom() > stars->m_startThreshold && freeStar != NULL) {
		freeStar->m_age = 0.0f;
		LegoFloat fastest = 1.0f / (LegoFloat) (LegoS32) g_simulationFrameRate * 1536.0f * 4.0f;
		LegoFloat slowest = fastest * 0.75f;
		freeStar->m_speed = GetFoyerSceneRandomUnit(ShootingStarsRandomStream(), NULL) * (fastest - slowest) + slowest;
		LegoFloat twoPi = c_shootingStarsPi + c_shootingStarsPi;
		LegoFloat angle = GetFoyerSceneRandomUnit(ShootingStarsRandomStream(), NULL) * twoPi;
		LegoFloat radius = NextShootingStarsRandom() * 1536.0f + 3072.0f;
		freeStar->m_tail.m_y = 1536.0f;
		freeStar->m_tail.m_x = (LegoFloat) sin(angle) * radius;
		freeStar->m_tail.m_z = (LegoFloat) cos(angle) * radius;
		freeStar->m_head = freeStar->m_tail;
	}

	stars->m_packet->m_vertexCount = (LegoU16) vertexCount;
	stars->m_packet->m_primitiveCount = (LegoU16) (vertexCount >> 1);
	return 0;
}

// Queues the object on the renderer's first sorted draw list (kind 5, which
// later calls slot +0x34) in its last bucket.
// STUB: LEGORACERS2 0x00479a90
void __fastcall DrawShootingStars(GameObject* p_object, void*)
{
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	LegoS32 sortKey = (LegoS32) ((queue->m_bucketCount - 1) << queue->m_bucketShift);
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
	DecompThiscallVoid((const Insert*) queue->m_vtable, queue, 5, 0, (LegoU32) p_object, sortKey);
}

// Retail 0x00479ac0 (slot +0x34, the sorted draw list's callback; inside the
// inventory entry at 0x00479a90). Draws the streaks, if any, with no rotation
// and the drawing camera's position as the origin.
void __fastcall RenderShootingStars(GameObject* p_object, void*, LegoU32)
{
	ShootingStars* stars = (ShootingStars*) p_object;
	if (stars->m_packet->m_primitiveCount == 0) {
		return;
	}
	Quaternion orientation;
	orientation.m_x = 0.0f;
	orientation.m_y = 0.0f;
	orientation.m_z = 0.0f;
	orientation.m_w = 1.0f;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_setWorldQuaternion, g_displayRenderer, &orientation, GetShootingStarsCameraPosition());
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_drawRendererPacket, g_displayRenderer, stars->m_packet);
}

static const LegoChar* __fastcall GetShootingStarsFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x00479b70 (factory slot +0x04; inside the inventory entry at 0x00479b50).
static GameObject* __fastcall ConstructShootingStars(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	void* storage = AllocateHeapMemory(sizeof(ShootingStars));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) ShootingStars((ShootingStarsTemplate*) p_template);
}

// Retail table 0x005330e4.
static const GameObjectFactoryDispatch g_shootingStarsFactoryDispatch = {
	&GetShootingStarsFactoryClassName,
	&ConstructShootingStars,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct ShootingStarsFactoryRegistration : GameObjectFactoryEntry {
	ShootingStarsFactoryRegistration() : GameObjectFactoryEntry("cShootingStars")
	{
		m_vtable = &g_shootingStarsFactoryDispatch;
	}
};

// Registered by the static initializer at 0x00479b50.
// GLOBAL: LEGORACERS2 0x00572710
static ShootingStarsFactoryRegistration g_shootingStarsFactoryRegistration;
