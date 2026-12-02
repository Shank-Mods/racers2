#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "render/core/renderer.h"
#include "render/models/modelrendering.h"
#include "scene/effects/waveform.h"

#include <new.h>
#include <stddef.h>

// A laser beam ("cLaser", type 9): an untextured tube from m_start to m_end
// made of m_segmentCount segments, each a ring of eight quads (sorted draws of
// kind 3, the cloud quad layout). The rings are pushed m_wobble off the
// beam's axis in a direction that turns m_turns times along the beam, so the
// beam can spiral. A waveform drives it: either the brightness (alpha) of the
// whole beam, or, with a trail length set, the segment at the head of a pulse
// that runs along the beam with a fading trail behind it.

// Retail .rdata 0x00532f9c.
static const LegoFloat c_laserPi = 3.14159274f;

// The record of a laser.
struct LaserTemplate {
	GameObjectTemplate m_base; // 0x00
	Vector3 m_start;           // 0x34
	Vector3 m_end;             // 0x40
	LegoS32 m_waveType;        // 0x4c, WaveformParameters type
	LegoU8 m_color[4];         // 0x50, R, G, B, A
	LegoFloat m_waveBase;      // 0x54
	LegoFloat m_waveAmplitude; // 0x58
	LegoFloat m_wavePhase;     // 0x5c
	LegoFloat m_waveFrequency; // 0x60
	LegoFloat m_trailLength;   // 0x64, share of the beam the pulse's trail covers; 0: no pulse
	LegoS32 m_segmentCount;    // 0x68
	LegoFloat m_radius;        // 0x6c, of the tube
	LegoFloat m_wobble;        // 0x70, distance of the rings from the axis
	LegoFloat m_turns;         // 0x74, turns of the wobble along the beam
};
DECOMP_SIZE_ASSERT(LaserTemplate, 0x78);

// One corner of a quad, as the renderer's kind-3 sorted draw reads it.
struct LaserCorner {
	Vector3 m_position; // 0x00
	LegoU8 m_color[4];  // 0x0c, B, G, R, A
	LegoFloat m_u;      // 0x10
	LegoFloat m_v;      // 0x14
};
DECOMP_SIZE_ASSERT(LaserCorner, 0x18);

// The cloud quad layout (scene/effects/clouds.cpp); retail runs the cloud
// quad constructor (0x0046ae60) over them.
struct LaserQuad {
	LegoU32 m_unk0x00;        // 0x00, 2
	LegoU32 m_mode;           // 0x04, 1
	LegoU16 m_unk0x08;        // 0x08, 0
	undefined m_unk0x0a[2];   // 0x0a
	LegoS32 m_texture;        // 0x0c, -1: untextured
	LaserCorner m_corners[4]; // 0x10: this ring at k, next ring at k, this ring at k-1, next ring at k-1
};
DECOMP_SIZE_ASSERT(LaserQuad, 0x70);

// One length of the tube: the eight quads between two rings of eight points.
struct LaserSegment {
	LaserQuad m_quads[8];  // 0x000
	LegoU8 m_alpha;        // 0x380
	undefined m_unk0x381[3];
};
DECOMP_SIZE_ASSERT(LaserSegment, 0x384);

// The texture and texture coordinates of every laser quad.
struct LaserQuadFrame {
	LegoS32 m_texture;     // 0x00
	LegoFloat m_uv[2][2];  // 0x04: (u0, v0), (u1, v1)
};

struct Laser : GameObject {
	undefined m_unk0x58[0x68 - 0x58];
	Vector3 m_start;                   // 0x68
	Vector3 m_end;                     // 0x74
	Vector3 m_direction;               // 0x80, unit, start to end
	LegoS32 m_waveType;                // 0x8c
	LegoU8 m_color[4];                 // 0x90, B, G, R, A
	WaveformParameters m_waveParameters; // 0x94
	Waveform* m_waveform;              // 0xa8
	LegoS32 m_trailFade;               // 0xac, alpha lost per segment of the trail; 0: no pulse
	LegoS32 m_segmentCount;            // 0xb0
	LegoFloat m_radius;                // 0xb4
	LegoFloat m_wobble;                // 0xb8
	LegoFloat m_turns;                 // 0xbc
	LaserSegment* m_segments;          // 0xc0
	LegoFloat m_time;                  // 0xc4
};
DECOMP_SIZE_ASSERT(Laser, 0xc8);
DECOMP_STATIC_ASSERT(offsetof(Laser, m_start) == 0x68);
DECOMP_STATIC_ASSERT(offsetof(Laser, m_waveParameters) == 0x94);
DECOMP_STATIC_ASSERT(offsetof(Laser, m_segments) == 0xc0);

// Two pi, set by the static initializer at 0x00478100.
// GLOBAL: LEGORACERS2 0x005726fc
LegoFloat g_laserTwoPi = c_laserPi * 2.0f;

// Untextured, the whole texture across each quad. Set by the static
// initializer at 0x00478830.
// GLOBAL: LEGORACERS2 0x005726e8
LaserQuadFrame g_laserQuadFrame = {-1, {{0.0f, 1.0f}, {1.0f, 0.0f}}};

GameObject* __fastcall DestroyLaser(GameObject* p_object, void*, LegoU32 p_flags);
void __fastcall DestructLaser(GameObject* p_object, void*);
static void __fastcall InitializeLaser(GameObject* p_object, void*);
void __fastcall RemoveLaser(GameObject* p_object, void*);
LegoU32 __fastcall UpdateLaser(GameObject* p_object, void*, LegoFloat p_elapsed);
static void __fastcall DrawLaser(GameObject* p_object, void*);

// Retail table 0x00532fa8. Its slot +0x50 is the first word of the factory
// table that follows it (0x00532ff8).
static const GameObjectDispatchView g_laserDispatch = {
	&DestroyLaser,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeLaser,
	&GameObjectBaseTrue,
	(GameObjectDispatchView::ValueArgument) &UpdateLaser,
	&RemoveLaser,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&DrawLaser,
	&GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

// Retail converts through the x87 FPU in its current rounding mode.
static LegoS32 RoundLaserValue(LegoFloat p_value)
{
	LegoS32 result;
	__asm {
		fld p_value
		fistp result
	}
	return result;
}

static void __cdecl MakeLaserPerpendicular(Vector3* p_result, const Vector3* p_axis);
void __fastcall SetLaserSegmentQuads(LaserSegment* p_segment, void*, const Vector3* p_ring, const Vector3* p_nextRing, const LegoU8* p_color);
void __fastcall BuildLaserRing(Vector3* p_ring, void*, const Vector3* p_center, const Vector3* p_axis, LegoFloat p_radius);

// STUB: LEGORACERS2 0x00478110
Laser* __fastcall ConstructLaser(Laser* p_object, void*, LaserTemplate* p_template)
{
	new (p_object) GameObject(0x900, &p_template->m_base, NULL);
	p_object->m_start = p_template->m_start;
	p_object->m_end = p_template->m_end;
	p_object->m_waveType = p_template->m_waveType;
	p_object->m_color[2] = p_template->m_color[0];
	p_object->m_color[1] = p_template->m_color[1];
	p_object->m_color[0] = p_template->m_color[2];
	p_object->m_color[3] = p_template->m_color[3];
	p_object->m_segmentCount = p_template->m_segmentCount;
	p_object->m_radius = p_template->m_radius;
	p_object->m_wobble = p_template->m_wobble;
	p_object->m_turns = p_template->m_turns;
	p_object->m_vtable = &g_laserDispatch;
	p_object->m_direction = p_object->m_end;
	p_object->m_direction.m_x -= p_object->m_start.m_x;
	p_object->m_direction.m_y -= p_object->m_start.m_y;
	p_object->m_direction.m_z -= p_object->m_start.m_z;
	p_object->m_direction.Normalize();
	p_object->m_waveParameters.m_type = p_template->m_waveType;
	p_object->m_waveParameters.m_base = p_template->m_waveBase;
	p_object->m_waveParameters.m_amplitude = p_template->m_waveAmplitude;
	p_object->m_waveParameters.m_phase = p_template->m_wavePhase;
	p_object->m_waveParameters.m_frequency = p_template->m_waveFrequency;
	if (p_template->m_trailLength == 0.0f) {
		p_object->m_trailFade = 0;
	}
	else {
		p_object->m_trailFade =
			RoundLaserValue(255.0f / ((LegoFloat) p_object->m_segmentCount * p_template->m_trailLength));
	}
	return p_object;
}

// STUB: LEGORACERS2 0x00478270
GameObject* __fastcall DestroyLaser(GameObject* p_object, void*, LegoU32 p_flags)
{
	DestructLaser(p_object, NULL);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// STUB: LEGORACERS2 0x00478290
void __fastcall DestructLaser(GameObject* p_object, void*)
{
	p_object->m_vtable = &g_laserDispatch;
	p_object->GameObject::~GameObject();
}

// Slot +0x10. On the first setup builds the segments: segment i runs from
// i/n to (i+1)/n of the way along the beam, its two rings pushed m_wobble
// off the axis along a perpendicular turned by the turn angle so far. Then
// builds the waveform: with a pulse it runs over the segment numbers (base
// and amplitude n/2).
// Retail 0x004782a0 (inside the inventory entry at 0x00478290).
static void __fastcall InitializeLaser(GameObject* p_object, void*)
{
	Laser* laser = (Laser*) p_object;
	if ((laser->m_flags & 0x800000) == 0) {
		LegoS32 count = laser->m_segmentCount;
		LaserSegment* segments = (LaserSegment*) AllocateHeapMemory(count * sizeof(LaserSegment));
		if (segments != NULL) {
			LaserSegment* built = segments;
			for (LegoS32 remaining = count; remaining > 0; remaining--) {
				// What the cloud quad constructor sets.
				LaserQuad* quad = built->m_quads;
				for (LegoS32 corner = 8; corner > 0; corner--) {
					quad->m_unk0x00 = 2;
					quad->m_unk0x08 = 0;
					quad++;
				}
				built++;
			}
		}
		laser->m_segments = segments;

		Vector3 span;
		span.m_x = laser->m_end.m_x - laser->m_start.m_x;
		span.m_y = laser->m_end.m_y - laser->m_start.m_y;
		span.m_z = laser->m_end.m_z - laser->m_start.m_z;
		LegoFloat turnStep = g_laserTwoPi * laser->m_turns / laser->m_segmentCount;
		Vector3 side;
		MakeLaserPerpendicular(&side, &laser->m_direction);

		LegoFloat angle = 0.0f;
		LaserSegment* segment = laser->m_segments;
		for (LegoS32 index = 0; index < laser->m_segmentCount; index++) {
			LegoFloat from = (LegoFloat) index / (LegoFloat) laser->m_segmentCount;
			LegoFloat to = (LegoFloat) (index + 1) / (LegoFloat) laser->m_segmentCount;

			Vector3 center = span;
			center.m_x = center.m_x * from + laser->m_start.m_x;
			center.m_y = center.m_y * from + laser->m_start.m_y;
			center.m_z = center.m_z * from + laser->m_start.m_z;
			Vector3 offset = side;
			RotateVectorAboutAxis(&offset, &laser->m_direction, angle, 0);
			center.m_x += offset.m_x * laser->m_wobble;
			center.m_y += offset.m_y * laser->m_wobble;
			center.m_z += offset.m_z * laser->m_wobble;

			Vector3 nextCenter = span;
			nextCenter.m_x = nextCenter.m_x * to + laser->m_start.m_x;
			nextCenter.m_y = nextCenter.m_y * to + laser->m_start.m_y;
			nextCenter.m_z = nextCenter.m_z * to + laser->m_start.m_z;
			LegoFloat nextAngle = angle + turnStep;
			Vector3 nextOffset = side;
			RotateVectorAboutAxis(&nextOffset, &laser->m_direction, nextAngle, 0);
			nextCenter.m_x += nextOffset.m_x * laser->m_wobble;
			nextCenter.m_y += nextOffset.m_y * laser->m_wobble;
			nextCenter.m_z += nextOffset.m_z * laser->m_wobble;

			Vector3 ring[8];
			Vector3 nextRing[8];
			BuildLaserRing(ring, NULL, &center, &laser->m_direction, laser->m_radius);
			BuildLaserRing(nextRing, NULL, &nextCenter, &laser->m_direction, laser->m_radius);
			SetLaserSegmentQuads(segment, NULL, ring, nextRing, laser->m_color);
			angle = nextAngle;
			segment++;
		}

		if (laser->m_trailFade != 0) {
			LegoFloat half = laser->m_segmentCount * 0.5f;
			laser->m_waveParameters.m_base = half;
			laser->m_waveParameters.m_amplitude = half;
		}
		laser->m_waveform = CreateWaveform(&laser->m_waveParameters);
	}
	laser->Initialize();
	laser->m_time = 0.0f;
}

// Slot +0x1c.
// STUB: LEGORACERS2 0x00478620
void __fastcall RemoveLaser(GameObject* p_object, void*)
{
	Laser* laser = (Laser*) p_object;
	laser->Remove();
	if (laser->m_waveform != NULL) {
		laser->m_waveform->Destroy();
	}
	FreeHeapMemory(laser->m_segments);
}

void __fastcall SetLaserSegmentAlpha(LaserSegment* p_segment, void*, LegoU8 p_alpha);
void __fastcall DrawLaserSegment(LaserSegment* p_segment, void*);

// Slot +0x18. Without a pulse the waveform is the alpha of every segment
// (0 to 255). With a pulse it is the head segment; the segments behind it
// (wrapping round from the start to the end) get 255, then m_trailFade less
// each, down to 15. The head keeps its alpha.
// STUB: LEGORACERS2 0x00478650
LegoU32 __fastcall UpdateLaser(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	Laser* laser = (Laser*) p_object;
	laser->m_time += p_elapsed;
	LegoS32 value = RoundLaserValue(laser->m_waveform->Evaluate(laser->m_time));
	if (laser->m_trailFade == 0) {
		if (value < 0) {
			value = 0;
		}
		else if (value > 0xff) {
			value = 0xff;
		}
		LaserSegment* segment = laser->m_segments;
		for (LegoS32 index = 0; index < laser->m_segmentCount; index++) {
			SetLaserSegmentAlpha(segment, NULL, (LegoU8) value);
			segment++;
		}
		return 1;
	}

	if (value < 0) {
		value = 0;
	}
	else if (value > laser->m_segmentCount - 1) {
		value = laser->m_segmentCount - 1;
	}
	LegoS32 alpha = 0xff;
	for (LegoS32 remaining = laser->m_segmentCount - 1; remaining != 0; remaining--) {
		value--;
		if (value < 0) {
			value = laser->m_segmentCount - 1;
		}
		SetLaserSegmentAlpha(&laser->m_segments[value], NULL, (LegoU8) alpha);
		alpha -= laser->m_trailFade;
		if (alpha < 15) {
			alpha = 15;
		}
	}
	return 1;
}

// Slot +0x30.
// Retail 0x00478770 (inside the inventory entry at 0x00478650).
static void __fastcall DrawLaser(GameObject* p_object, void*)
{
	Laser* laser = (Laser*) p_object;
	LaserSegment* segment = laser->m_segments;
	for (LegoS32 index = 0; index < laser->m_segmentCount; index++) {
		DrawLaserSegment(segment, NULL);
		segment++;
	}
}

// FUNCTION: LEGORACERS2 0x004787b0
void __fastcall SetLaserSegmentAlpha(LaserSegment* p_segment, void*, LegoU8 p_alpha)
{
	LaserQuad* quad = p_segment->m_quads;
	for (LegoS32 remaining = 8; remaining > 0; remaining--) {
		quad->m_corners[0].m_color[3] = p_alpha;
		quad->m_corners[1].m_color[3] = p_alpha;
		quad->m_corners[2].m_color[3] = p_alpha;
		quad->m_corners[3].m_color[3] = p_alpha;
		quad++;
	}
	p_segment->m_alpha = p_alpha;
}

// Queues the segment's eight quads as sorted draws of kind 3, each sorted by
// its first corner.
// STUB: LEGORACERS2 0x004787e0
void __fastcall DrawLaserSegment(LaserSegment* p_segment, void*)
{
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
	LaserQuad* quad = p_segment->m_quads;
	for (LegoS32 remaining = 8; remaining > 0; remaining--) {
		LegoS32 sortKey = GetModelPointSortKey(g_displayRenderer, NULL, &quad->m_corners[0].m_position);
		RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
		(*(const Insert*) queue->m_vtable)(queue, NULL, 3, 0, (LegoU32) quad, sortKey);
		quad++;
	}
}

// Quad k joins point k and the point before it (wrapping round) on both
// rings, fully opaque in the laser's colour.
// STUB: LEGORACERS2 0x00478890
void __fastcall SetLaserSegmentQuads(
	LaserSegment* p_segment,
	void*,
	const Vector3* p_ring,
	const Vector3* p_nextRing,
	const LegoU8* p_color
)
{
	LaserQuad* quad = p_segment->m_quads;
	for (LegoS32 point = 0; point < 8; point++) {
		LegoS32 previous = point - 1;
		if (point == 0) {
			previous = 7;
		}
		quad->m_corners[0].m_position = p_ring[point];
		quad->m_corners[1].m_position = p_nextRing[point];
		quad->m_corners[2].m_position = p_ring[previous];
		quad->m_corners[3].m_position = p_nextRing[previous];
		LegoU32 color = *(const LegoU32*) p_color;
		*(LegoU32*) quad->m_corners[0].m_color = color;
		*(LegoU32*) quad->m_corners[1].m_color = color;
		*(LegoU32*) quad->m_corners[2].m_color = color;
		*(LegoU32*) quad->m_corners[3].m_color = color;
		quad->m_corners[0].m_color[3] = 0xff;
		quad->m_corners[1].m_color[3] = 0xff;
		quad->m_corners[2].m_color[3] = 0xff;
		quad->m_corners[3].m_color[3] = 0xff;
		quad->m_texture = g_laserQuadFrame.m_texture;
		quad->m_corners[0].m_u = g_laserQuadFrame.m_uv[0][0];
		quad->m_corners[1].m_u = g_laserQuadFrame.m_uv[1][0];
		quad->m_corners[2].m_u = g_laserQuadFrame.m_uv[0][0];
		quad->m_corners[3].m_u = g_laserQuadFrame.m_uv[1][0];
		quad->m_corners[0].m_v = g_laserQuadFrame.m_uv[0][1];
		quad->m_corners[1].m_v = g_laserQuadFrame.m_uv[0][1];
		quad->m_corners[2].m_v = g_laserQuadFrame.m_uv[1][1];
		quad->m_corners[3].m_v = g_laserQuadFrame.m_uv[1][1];
		quad->m_mode = 1;
		quad++;
	}
}

// Eight points p_radius from p_center round p_axis, an eighth of a turn apart.
// STUB: LEGORACERS2 0x004789b0
void __fastcall BuildLaserRing(Vector3* p_ring, void*, const Vector3* p_center, const Vector3* p_axis, LegoFloat p_radius)
{
	LegoFloat step = g_laserTwoPi * 0.125f;
	Vector3 side;
	MakeLaserPerpendicular(&side, p_axis);
	Vector3* point = p_ring;
	for (LegoS32 index = 0; index < 8; index++) {
		*point = side;
		RotateVectorAboutAxis(point, p_axis, (LegoFloat) index * step, 0);
		point->m_x = p_radius * point->m_x;
		point->m_y = p_radius * point->m_y;
		point->m_z = p_radius * point->m_z;
		point->m_x = p_center->m_x + point->m_x;
		point->m_y = point->m_y + p_center->m_y;
		point->m_z = p_center->m_z + point->m_z;
		point++;
	}
}

// A unit vector perpendicular to p_axis: the unit axis vector of p_axis's
// smallest (signed) component, minus its projection on p_axis. Retail
// divides the projection by the squared length twice; the beam axis is a
// unit vector, so that does not matter.
// STUB: LEGORACERS2 0x00478a70
static void __cdecl MakeLaserPerpendicular(Vector3* p_result, const Vector3* p_axis)
{
	Vector3 unit;
	unit.m_x = 0.0f;
	unit.m_y = 0.0f;
	unit.m_z = 0.0f;
	LegoFloat* smallest = &unit.m_x;
	LegoFloat smallestValue = p_axis->m_x;
	if (smallestValue > p_axis->m_y) {
		smallestValue = p_axis->m_y;
		smallest = &unit.m_y;
	}
	if (smallestValue > p_axis->m_z) {
		smallest = &unit.m_z;
	}
	*smallest = 1.0f;
	LegoFloat inverse =
		1.0f / (p_axis->m_z * p_axis->m_z + p_axis->m_y * p_axis->m_y + p_axis->m_x * p_axis->m_x);
	LegoFloat dot = unit.m_y * p_axis->m_y + unit.m_z * p_axis->m_z + unit.m_x * p_axis->m_x;
	LegoFloat scale = dot * inverse * inverse;
	*p_result = unit;
	p_result->m_x -= scale * p_axis->m_x;
	p_result->m_y -= scale * p_axis->m_y;
	p_result->m_z -= p_axis->m_z * scale;
	p_result->Normalize();
}

// Retail 0x00478b60 (factory slot +0x04; inside the inventory entry at 0x00478a70).
static GameObject* __fastcall ConstructLaserFromFactory(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(Laser));
	if (storage == NULL) {
		return NULL;
	}
	return ConstructLaser((Laser*) storage, NULL, (LaserTemplate*) p_template);
}

static const LegoChar* __fastcall GetLaserFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail table 0x00532ff8.
static const GameObjectFactoryDispatch g_laserFactoryDispatch = {
	&GetLaserFactoryClassName,
	&ConstructLaserFromFactory,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct LaserFactoryRegistration : GameObjectFactoryEntry {
	LaserFactoryRegistration() : GameObjectFactoryEntry("cLaser") { m_vtable = &g_laserFactoryDispatch; }
};

// Registered by the static initializer at 0x00478ba0.
// GLOBAL: LEGORACERS2 0x005726c8
static LaserFactoryRegistration g_laserFactoryRegistration;
