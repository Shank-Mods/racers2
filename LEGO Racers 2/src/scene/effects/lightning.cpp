#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/state/gamerandom.h"
#include "math/floatabs.h"
#include "math/floatround.h"
#include "math/matrix3.h"
#include "math/scalarutil.h"
#include "math/vector3.h"
#include "memory/memoryblock.h"
#include "memory/memoryheap.h"
#include "physics/timing/simulationtiming.h"
#include "render/buffers/rendererbuffer.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/draw/rendererdrawpacketview.h"
#include "render/models/modelrendering.h"
#include "render/resources/rendererrecords.h"
#include "scene/effects/effectsystems.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <math.h>
#include <new.h>
#include <string.h>

extern LegoFloat g_spriteSineTable[256];
extern LegoU32 g_spriteSineTableInitialized;

// Lightning between two points ("cLightning", type 9; PS2 Lightning). Up to
// four bolts share the record. Each bolt is a ribbon of m_pointCount points
// drawn as two crossed strips (four vertices per point) with the lightning
// texture; a big flare sits at each end. Every update a bolt:
//  - eases its wander shape (a Bezier curve through eight random control
//    points in the bolt's X/Z plane) towards a new random shape, picked every
//    m_changeSeconds;
//  - places its points evenly from the start to the end with random jitter;
//  - adds a swirl: the wander shape plus m_swirlRadius, scaled by a sine
//    envelope (zero at both ends) and by the sine of a turning angle, and
//    turned into the frame of the start-to-end direction.
// The flares change size randomly each update; with m_flickerChance below 1
// the whole effect switches on and off at random.

struct LightningData {
	GameObjectTemplate m_base;  // 0x00
	Vector3 m_start;            // 0x34
	Vector3 m_end;              // 0x40
	LegoS32 m_boltCount;        // 0x4c, at most 4
	LegoS32 m_pointCount;       // 0x50, per bolt, at most 32
	LegoFloat m_width;          // 0x54, half width of each strip
	LegoFloat m_swirlRadius;    // 0x58
	LegoFloat m_wander;         // 0x5c, range of the wander control points
	LegoFloat m_changeSeconds;  // 0x60, time to ease to a new wander shape
	LegoFloat m_jitter;         // 0x64, range of the per-point random offset
	LegoFloat m_flickerChance;  // 0x68, per update; 1 never flickers
	LegoFloat m_flareSize;      // 0x6c
};
DECOMP_SIZE_ASSERT(LightningData, 0x70);

// PS2 LightningBolt.
struct LightningBolt {
	void Initialize(const LightningData* p_data, LegoS32 p_material, LegoS32 p_texture);
	void UpdateWander(LegoBool32 p_restart);
	LegoU32 Update();
	void FillVertices();
	void Render();
	void Release();

	Vector3 m_wanderTargets[2][32];  // 0x000, the shape eased from and the one eased to
	Vector3 m_wander[32];            // 0x300
	Vector3 m_wanderSteps[32];       // 0x480, per update
	LegoS32 m_framesLeft;            // 0x600, until a new wander target
	LegoS32 m_framesPerChange;       // 0x604
	LegoU32 m_targetIndex;           // 0x608, the wander target eased to
	const LightningData* m_data;     // 0x60c, the owner's record
	Vector3 m_points[32];            // 0x610
	Vector3 m_side;                  // 0x790, unit, then scaled by the width
	Vector3 m_normal;                // 0x79c, unit, then scaled by the width
	Vector3 m_center;                // 0x7a8, of the bounding sphere
	LegoFloat m_radius;              // 0x7b4, of the bounding sphere
	LegoFloat m_swirlAngle;          // 0x7b8
	LegoFloat m_swirlStep;           // 0x7bc, per update (3 degrees)
	LegoFloat m_swirlTwist;          // 0x7c0, added per point
	LegoBool32 m_verticesValid;      // 0x7c4
	RendererDrawPacketView* m_packet; // 0x7c8
	LegoS32 m_primitiveCount;        // 0x7cc
	LegoS32 m_vertexCount;           // 0x7d0
	Matrix3 m_frame;                 // 0x7d4, columns: side, direction, normal
};
DECOMP_SIZE_ASSERT(LightningBolt, 0x7f8);
DECOMP_STATIC_ASSERT(offsetof(LightningBolt, m_data) == 0x60c);
DECOMP_STATIC_ASSERT(offsetof(LightningBolt, m_side) == 0x790);
DECOMP_STATIC_ASSERT(offsetof(LightningBolt, m_frame) == 0x7d4);

struct Lightning : GameObject {
	Lightning(GameObjectTemplate* p_template);

	LightningBolt m_bolts[4];    // 0x0058
	LightningData m_data;        // 0x2038
	LegoS32 m_material;          // 0x20a8
	LegoS32 m_texture;           // 0x20ac, lightning.tga
	LegoS32 m_flareTexture;      // 0x20b0, big_flare.tga
	LegoBool32 m_visible;        // 0x20b4
	EffectParticle* m_flares[2]; // 0x20b8, at the start and the end
};
DECOMP_SIZE_ASSERT(Lightning, 0x20c0);
DECOMP_STATIC_ASSERT(offsetof(Lightning, m_data) == 0x2038);

struct LightningDispatch {
	GameObjectDispatchView m_base;
	const void*(__fastcall* m_getTypeAddress)(GameObject*, void*); // 0x50
};
DECOMP_SIZE_ASSERT(LightningDispatch, 0x54);

LegoFloat __cdecl ComputeFactorial(LegoS32 p_value);
void __cdecl EvaluateBezierCurve(const Vector3* p_points, LegoS32 p_count, LegoFloat p_t, Vector3* p_result);

static void __fastcall InitializeLightning(GameObject* p_object, void*);
static LegoU32 __fastcall UpdateLightning(GameObject* p_object, void*, LegoU32);
void __fastcall RemoveLightning(GameObject* p_object, void*);
void __fastcall DrawLightning(GameObject* p_object, void*);
static void __fastcall RenderLightning(GameObject* p_object, void*, LegoU32);

static const void* __fastcall GetLightningTypeAddress(GameObject* p_object, void*)
{
	// Retail 0x0040ec90 is the shared LEA EAX,[ECX+4]; RET body.
	return &p_object->m_type;
}

// Retail table 0x00537244.
static const LightningDispatch g_lightningDispatch = {
	{&GameObjectBaseDestroy,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeLightning,
	 &GameObjectBaseZero,
	 &UpdateLightning,
	 &RemoveLightning,
	 &GameObjectBaseZero,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &DrawLightning,
	 &RenderLightning,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 &GameObjectBaseNoOpOneArgument},
	&GetLightningTypeAddress
};

// A value in [0, 1) from the shared float stream.
static inline LegoFloat NextLightningRandom()
{
	GameFloatRandom* stream = &GetGameRandomState()->m_floatStreams[1];
	stream->m_frame = stream->m_multiplier * stream->m_frame + stream->m_increment;
	LegoU32 bits = (stream->m_mantissaMask & stream->m_frame) | stream->m_state;
	return *(LegoFloat*) &bits - 1.0f;
}

// Retail rounds with the current FPU rounding mode.
static inline LegoS32 RoundLightningValue(LegoFloat p_value)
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

static inline LegoFloat GetLightningSine(LegoS32 p_index)
{
	if (g_spriteSineTableInitialized == 0) {
		BuildSineTable(g_spriteSineTable, 0x100);
		g_spriteSineTableInitialized = 1;
	}
	return g_spriteSineTable[p_index];
}

// The draw slots queue on the renderer's first sorted draw list (see
// effectsystems.cpp): kind 5 calls the object's slot +0x34, kind 2 draws a
// particle record as a sprite.
struct LightningDrawQueueDispatch {
	void(__fastcall* m_insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
};

static inline void QueueLightningDraw(LegoU32 p_kind, void* p_object, LegoS32 p_sortKey)
{
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	DecompThiscallVoid(
		&((const LightningDrawQueueDispatch*) queue->m_vtable)->m_insert,
		queue,
		p_kind,
		0,
		(LegoU32) p_object,
		p_sortKey
	);
}

// Builds the bolt's draw packet: four vertices per point (texture corners
// 0,0 / 1,0 / 0,1 / 1,1) and four triangles between each pair of points, two
// per strip. Then starts the swirl and the wander (twice, so both wander
// targets start equal).
// STUB: LEGORACERS2 0x004fc770
void LightningBolt::Initialize(const LightningData* p_data, LegoS32 p_material, LegoS32 p_texture)
{
	m_data = p_data;
	m_swirlAngle = NextLightningRandom() * (3.14159274f + 3.14159274f);
	m_swirlStep = 3.14159274f * 0.0166666675f;
	m_swirlTwist = (NextLightningRandom() * 2.0f + 1.0f) * 3.14159274f / (LegoFloat) m_data->m_pointCount;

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
	m_packet = packet;
	m_vertexCount = m_data->m_pointCount * 4;
	m_primitiveCount = m_data->m_pointCount * 4 - 4;
	LegoS32 indexCount = m_primitiveCount * 3;
	packet->m_auxiliaryRecord = (LegoS16) p_material;
	m_packet->m_primitiveCount = (LegoU16) m_primitiveCount;
	m_packet->m_vertexCount = (LegoU16) m_vertexCount;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	m_packet->m_vertices = DecompThiscall(&renderer->m_createVertexBuffer, g_displayRenderer, 9, m_vertexCount, 1, 1);
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	m_packet->m_indices = DecompThiscall(&renderer->m_createIndexBuffer, g_displayRenderer, 0, indexCount);
	m_packet->m_flags |= 0x20;
	RendererDefaultRecord* defaults = &m_packet->m_defaults;
	defaults->m_unk0x00 = 0;
	defaults->m_unk0x04 = 0;
	defaults->m_unk0x07 = 1;
	defaults = &m_packet->m_defaults;
	if ((LegoS16) defaults->m_unk0x04 < 4) {
		RendererDefaultSlot* slot = &defaults->m_slots[(LegoS16) defaults->m_unk0x04];
		defaults->m_unk0x04++;
		slot->m_value = 0;
		slot->m_mask = (LegoU16) p_texture;
		slot->m_kind = 0;
		slot->m_flags = 3;
		defaults->m_unk0x00 |= 1;
	}

	RendererIndexBuffer* indices = m_packet->m_indices;
	const RendererIndexBufferDispatch* indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
	if (DecompThiscall(&indexDispatch->m_lock, indices, 0, 0, 1) == 1) {
		LegoU32 bytes = indexCount * 2;
		LegoU16* scratch = (LegoU16*) GetMemoryHeap()->AllocateFromEnd(bytes, "Temp indices");
		LegoS32 point = 0;
		LegoU16* cursor = scratch;
		while (m_primitiveCount >> 2 > point) {
			LegoS32 base = point * 4;
			*cursor++ = (LegoU16) base;
			*cursor++ = (LegoU16) (base + 1);
			*cursor++ = (LegoU16) (base + 5);
			*cursor++ = (LegoU16) base;
			*cursor++ = (LegoU16) (base + 5);
			*cursor++ = (LegoU16) (base + 4);
			*cursor++ = (LegoU16) (base + 3);
			*cursor++ = (LegoU16) (base + 2);
			*cursor++ = (LegoU16) (base + 6);
			*cursor++ = (LegoU16) (base + 3);
			*cursor++ = (LegoU16) (base + 6);
			point++;
			*cursor++ = (LegoU16) (base + 7);
		}
		CopyMemoryBlock(indices->m_writtenEnd, scratch, bytes);
		indices->m_writtenEnd += bytes;
		GetMemoryHeap()->Free(scratch);
		indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
		DecompThiscallVoid(&indexDispatch->m_unlock, indices, 1, 1);
	}

	RendererVertexBuffer* vertices = m_packet->m_vertices;
	const RendererVertexBufferDispatch* vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	if (DecompThiscall(&vertexDispatch->m_lock, vertices, 0, 0, 1, 0) == 1) {
		vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		LegoS32 vertex = 0;
		DecompThiscallVoid(&vertexDispatch->m_setCursor, vertices, 0);
		while (vertex < m_vertexCount >> 2) {
			RendererTextureCoordinate coordinate;
			coordinate.m_u = 0.0f;
			coordinate.m_v = 0.0f;
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_setCurrentTextureCoordinate, vertices, 0, &coordinate);
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_advanceCursor, vertices);
			coordinate.m_u = 1.0f;
			coordinate.m_v = 0.0f;
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_setCurrentTextureCoordinate, vertices, 0, &coordinate);
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_advanceCursor, vertices);
			coordinate.m_u = 0.0f;
			coordinate.m_v = 1.0f;
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_setCurrentTextureCoordinate, vertices, 0, &coordinate);
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_advanceCursor, vertices);
			coordinate.m_u = 1.0f;
			coordinate.m_v = 1.0f;
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_setCurrentTextureCoordinate, vertices, 0, &coordinate);
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_advanceCursor, vertices);
			vertex++;
		}
		vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		DecompThiscallVoid(&vertexDispatch->m_unlock, vertices, 1);
	}
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_prepareDrawPlan, g_displayRenderer, (RendererStagePlanRequest*) m_packet);

	m_verticesValid = FALSE;
	m_framesPerChange = RoundLightningValue((LegoFloat) (LegoS32) g_simulationFrameRate * m_data->m_changeSeconds);
	m_targetIndex = 0;
	m_framesLeft = 0;
	for (LegoS32 pass = 2; pass != 0; pass--) {
		UpdateWander(TRUE);
	}
}

// While easing, steps the wander shape. Otherwise picks eight new random
// control points (X and Z within m_wander of zero), makes the curve through
// them the new target (and, with p_restart, also the shape eased from), and
// sets the steps to reach it in m_framesPerChange updates.
// STUB: LEGORACERS2 0x004fcba0
void LightningBolt::UpdateWander(LegoBool32 p_restart)
{
	if (m_framesLeft != 0) {
		for (LegoS32 index = 0; index < m_data->m_pointCount; index++) {
			m_wander[index].m_x = m_wanderSteps[index].m_x + m_wander[index].m_x;
			m_wander[index].m_y = m_wanderSteps[index].m_y + m_wander[index].m_y;
			m_wander[index].m_z = m_wanderSteps[index].m_z + m_wander[index].m_z;
		}
		m_framesLeft--;
		return;
	}

	// Retail keeps the control points in a function-local static array.
	static Vector3 s_controlPoints[8];
	LegoFloat t = 0.0f;
	LegoFloat pointStep = 1.0f / (LegoFloat) (m_data->m_pointCount - 1);
	LegoFloat frameStep = 1.0f / (LegoFloat) m_framesPerChange;
	LegoFloat range = m_data->m_wander;
	LegoFloat halfRange = range * 0.5f;
	LegoS32 control;
	for (control = 0; control < 8; control++) {
		s_controlPoints[control].m_x = NextLightningRandom() * range - halfRange;
		s_controlPoints[control].m_y = 0.0f;
		s_controlPoints[control].m_z = NextLightningRandom() * range - halfRange;
	}
	m_targetIndex ^= 1;
	Vector3* next = m_wanderTargets[m_targetIndex];
	Vector3* previous = m_wanderTargets[m_targetIndex ^ 1];
	LegoS32 point;
	if (p_restart == TRUE) {
		for (point = 0; point < m_data->m_pointCount; point++) {
			EvaluateBezierCurve(s_controlPoints, 8, t, &previous[point]);
			t += pointStep;
		}
		previous = m_wanderTargets[m_targetIndex ^ 1];
		t = 0.0f;
	}
	for (point = 0; point < m_data->m_pointCount; point++) {
		EvaluateBezierCurve(s_controlPoints, 8, t, &next[point]);
		m_wander[point] = previous[point];
		m_wanderSteps[point].m_x = (next[point].m_x - previous[point].m_x) * frameStep;
		m_wanderSteps[point].m_y = 0.0f;
		m_wanderSteps[point].m_z = (next[point].m_z - previous[point].m_z) * frameStep;
		t += pointStep;
	}
	m_framesLeft = m_framesPerChange;
}

// PS2 LightningBolt::Update. Places the points (see the file comment), the
// strip axes and the bounding sphere. Returns 1.
// STUB: LEGORACERS2 0x004fce60
LegoU32 LightningBolt::Update()
{
	LegoFloat swirl;
	LegoFloat halfJitter = m_data->m_jitter * 0.5f;
	UpdateWander(FALSE);

	// The points start at the start, end at the end and step 1/m_pointCount
	// of the way in between.
	Vector3 step;
	step.m_x = m_data->m_end.m_x - m_data->m_start.m_x;
	step.m_y = m_data->m_end.m_y - m_data->m_start.m_y;
	step.m_z = m_data->m_end.m_z - m_data->m_start.m_z;
	// The redundant cast is load-bearing in VC6 (24.59% without it).
	Vector3 direction = (Vector3) step;
	LegoFloat scale = 1.0f / (LegoFloat) m_data->m_pointCount;
	step.m_x = scale * step.m_x;
	step.m_y = step.m_y * scale;
	step.m_z = step.m_z * scale;
	direction.Normalize();
	Vector3 position = m_data->m_start;
	LegoS32 point = 1;
	m_points[0] = m_data->m_start;
	m_points[m_data->m_pointCount - 1] = m_data->m_end;
	while (point < m_data->m_pointCount - 1) {
		position.m_x = step.m_x + position.m_x;
		position.m_y = step.m_y + position.m_y;
		position.m_z = step.m_z + position.m_z;
		m_points[point].m_x = NextLightningRandom() * m_data->m_jitter + position.m_x - halfJitter;
		m_points[point].m_y = NextLightningRandom() * m_data->m_jitter + position.m_y - halfJitter;
		m_points[point].m_z = NextLightningRandom() * m_data->m_jitter + position.m_z - halfJitter;
		point += 1;
	}

	// The strips' axes: up is +Z, or +Y when the bolt is nearly vertical in Z.
	Vector3 up;
	up.m_z = 1.0f;
	up.m_x = 0.0f;
	up.m_y = 0.0f;
	if (AbsoluteFloat(direction.m_z) > 0.9f) {
		up.m_z = 0.0f;
		up.m_x = 0.0f;
		up.m_y = 1.0f;
	}
	m_side.m_z = direction.m_y * up.m_x - up.m_y * direction.m_x;
	m_side.m_x = up.m_y * direction.m_z - up.m_z * direction.m_y;
	m_side.m_y = up.m_z * direction.m_x - direction.m_z * up.m_x;
	m_side.Normalize();
	m_normal.m_x = direction.m_z * m_side.m_y - m_side.m_z * direction.m_y;
	m_normal.m_y = direction.m_x * m_side.m_z - direction.m_z * m_side.m_x;
	m_normal.m_z = direction.m_y * m_side.m_x - direction.m_x * m_side.m_y;
	m_normal.Normalize();
	m_frame.m_values[0][0] = m_side.m_x;
	m_frame.m_values[1][0] = m_side.m_y;
	m_frame.m_values[2][0] = m_side.m_z;
	m_frame.m_values[0][1] = direction.m_x;
	m_frame.m_values[1][1] = direction.m_y;
	m_frame.m_values[2][1] = direction.m_z;
	m_frame.m_values[0][2] = m_normal.m_x;
	m_frame.m_values[1][2] = m_normal.m_y;
	m_frame.m_values[2][2] = m_normal.m_z;

	// The swirl. The envelope index runs over half of the 256-entry sine
	// table in 16.16 fixed point.
	LegoS32 envelope = 0;
	LegoS32 envelopeStep = 0x800000 / (m_data->m_pointCount - 1);
	LegoFloat swirlRadius;
	LegoFloat angle = m_swirlAngle;
	swirlRadius = m_data->m_swirlRadius;
	point = 0;
	while (point < m_data->m_pointCount) {
		swirl = (LegoFloat) sin(angle) * GetLightningSine(envelope >> 16);
		envelope += envelopeStep;
		angle += m_swirlTwist;
		Vector3 offset;
		offset.m_x = (swirlRadius + m_wander[point].m_x) * swirl;
		offset.m_y = m_wander[point].m_y * swirl;
		offset.m_z = swirl * m_wander[point].m_z;
		offset.FUN_004a4e00(&m_frame);
		m_points[point].m_x = offset.m_x + m_points[point].m_x;
		m_points[point].m_y = offset.m_y + m_points[point].m_y;
		m_points[point].m_z = offset.m_z + m_points[point].m_z;
		point += 1;
	}
	m_swirlAngle = m_swirlStep + m_swirlAngle;

	// The bounding sphere: centred between the ends, with room for the
	// jitter, wander, swirl and the end flares.
	m_center = m_data->m_end;
	m_center.m_x -= m_data->m_start.m_x;
	m_center.m_y -= m_data->m_start.m_y;
	m_center.m_z -= m_data->m_start.m_z;
	m_center.m_x *= 0.5f;
	m_center.m_y *= 0.5f;
	LegoFloat spread;
	m_center.m_z *= 0.5f;
	spread = m_data->m_swirlRadius + (m_data->m_jitter * 0.5f + m_data->m_wander);
	LegoFloat halfLength =
		(LegoFloat) sqrt(m_center.m_z * m_center.m_z + (m_center.m_x * m_center.m_x + m_center.m_y * m_center.m_y));
	if (!(halfLength > spread)) {
		halfLength = spread;
	}
	m_radius = m_data->m_flareSize + m_data->m_flareSize + halfLength;
	m_center.m_x = m_center.m_x + m_data->m_start.m_x;
	m_center.m_y = m_data->m_start.m_y + m_center.m_y;
	m_center.m_z = m_data->m_start.m_z + m_center.m_z;
	m_verticesValid = FALSE;
	return 1;
}

// Once per update: scales the strip axes by the width and writes the four
// vertex positions of each point (point +/- side, point +/- normal).
// STUB: LEGORACERS2 0x004fd400
void LightningBolt::FillVertices()
{
	if (m_verticesValid != FALSE) {
		return;
	}
	LegoFloat width = m_data->m_width;
	RendererVertexBuffer* vertices = m_packet->m_vertices;
	m_side.m_x = width * m_side.m_x;
	m_side.m_y = width * m_side.m_y;
	m_side.m_z = width * m_side.m_z;
	width = m_data->m_width;
	m_normal.m_x = width * m_normal.m_x;
	m_normal.m_y = width * m_normal.m_y;
	m_normal.m_z = width * m_normal.m_z;
	const RendererVertexBufferDispatch* dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	if (DecompThiscall(&dispatch->m_lock, vertices, 0, 0, 1, 0) == 1) {
		dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		LegoU8* cursor = DecompThiscall(&dispatch->m_getVertex, vertices, 0);
		dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		cursor += DecompThiscall(&dispatch->m_getPositionOffset, vertices);
		dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		LegoU32 stride = DecompThiscall(&dispatch->m_getStride, vertices);
		const Vector3* point = m_points;
		for (LegoS32 count = m_data->m_pointCount; count > 0; count--, point++) {
			Vector3* position = (Vector3*) cursor;
			position->m_x = point->m_x + m_side.m_x;
			position->m_y = m_side.m_y + point->m_y;
			position->m_z = point->m_z + m_side.m_z;
			cursor += stride;
			position = (Vector3*) cursor;
			position->m_x = point->m_x - m_side.m_x;
			position->m_y = point->m_y - m_side.m_y;
			position->m_z = point->m_z - m_side.m_z;
			cursor += stride;
			position = (Vector3*) cursor;
			position->m_x = point->m_x + m_normal.m_x;
			position->m_y = m_normal.m_y + point->m_y;
			position->m_z = m_normal.m_z + point->m_z;
			cursor += stride;
			position = (Vector3*) cursor;
			position->m_x = point->m_x - m_normal.m_x;
			position->m_y = point->m_y - m_normal.m_y;
			position->m_z = point->m_z - m_normal.m_z;
			cursor += stride;
		}
		dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		DecompThiscallVoid(&dispatch->m_unlock, vertices, 1);
	}
	m_verticesValid = TRUE;
}

// Skips the bolt when its bounding sphere is wholly outside one of the
// camera's view planes (camera +0x270: normals, then points at +0x48; the
// end of the normals is stored at +0x90), else draws its packet.
// FUNCTION: LEGORACERS2 0x004fd580
void LightningBolt::Render()
{
	LegoFloat distance;
	const LegoU8* planes = (const LegoU8*) g_unk0x00679ef0 + 0x270;
	const LegoU8* plane = planes;
	LegoFloat outside;
	const LegoU8* end = *(const LegoU8* const*) (planes + 0x90);
	outside = -m_radius;
	while (plane < end) {
		const LegoFloat* normal = (const LegoFloat*) plane;
		const LegoFloat* origin = (const LegoFloat*) (plane + 0x48);
		distance = (m_center.m_z - origin[2]) * normal[2] +
				   ((m_center.m_x - origin[0]) * normal[0] + (m_center.m_y - origin[1]) * normal[1]);
		if (!(distance > outside)) {
			return;
		}
		plane += 0x0c;
	}
	FillVertices();
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_drawRendererPacket, g_displayRenderer, m_packet);
}

// FUNCTION: LEGORACERS2 0x004fd600
void LightningBolt::Release()
{
	RendererDrawPacketView* packet = m_packet;
	if (packet != NULL) {
		packet->ReleaseRendererDrawPacket();
		FreeHeapMemory(packet);
		m_packet = NULL;
	}
}

// Retail first fills a default record (flags 0, names "NoName" and "") and
// then copies the whole 0x70-byte record over it.
// STUB: LEGORACERS2 0x004fd630
Lightning::Lightning(GameObjectTemplate* p_template) : GameObject(e_gameObjectClass9, p_template, NULL)
{
	for (LegoS32 bolt = 0; bolt < 4; bolt++) {
		m_bolts[bolt].m_packet = NULL;
	}
	memcpy(&m_data, p_template, sizeof(m_data));
	m_vtable = &g_lightningDispatch.m_base;
}

// PS2 Lightning::InitialiseObject. Loads the material and textures, starts
// the two end flares and the bolts, and runs one update. Ends closer than
// about 0.03 apart are moved one unit apart in X.
// Retail 0x004fd730 (slot +0x10; inside the inventory entry at 0x004fd630).
static void __fastcall InitializeLightning(GameObject* p_object, void*)
{
	Lightning* lightning = (Lightning*) p_object;
	lightning->Initialize();

	RendererAuxiliaryResourceRecord record;
	for (LegoS32 component = 0; component < 4; component++) {
		record.m_color0[component] = 0.0f;
		record.m_color1[component] = 0.0f;
		record.m_color2[component] = 0.0f;
		record.m_scaledColor1[component] = 1.0f;
	}
	record.m_power = 0.0f;
	record.m_modeFactor = 0.0f;
	record.m_mode = 4;
	record.m_path[0] = 0;
	record.m_callback = NULL;
	lightning->m_visible = TRUE;
	lightning->m_material = g_displayRenderer->AcquireAuxiliaryResource(&record, 0);
	lightning->m_texture =
		g_displayRenderer->CreateTextureResource("game data\\common\\textures\\lightning.tga", 0, -1, 1, 1);
	lightning->m_flareTexture = g_displayRenderer->CreateTextureResource(
		"game data\\common\\effects\\common\\textures\\flares\\big_flare.tga",
		0,
		-1,
		1,
		1
	);

	Vector3* start = &lightning->m_data.m_start;
	Vector3* end = &lightning->m_data.m_end;
	LegoFloat x = end->m_x - start->m_x;
	LegoFloat y = end->m_y - start->m_y;
	LegoFloat z = end->m_z - start->m_z;
	if (z * z + y * y + x * x < 0.001f) {
		*end = *start;
		end->m_x = end->m_x + 1.0f;
	}

	LegoS32 index;
	for (index = 0; index < 2; index++) {
		EffectParticle* flare = (EffectParticle*) g_foyerSceneCirclePool.AllocateRecord();
		lightning->m_flares[index] = flare;
		if (flare == NULL) {
			continue;
		}
		flare->m_position = index != 0 ? *end : *start;
		EffectSpriteFrame frame;
		frame.m_texture = lightning->m_flareTexture;
		frame.m_uv[0][0] = 0.0f;
		frame.m_uv[0][1] = 1.0f;
		frame.m_uv[1][0] = 1.0f;
		frame.m_uv[1][1] = 0.0f;
		lightning->m_flares[index]->m_frame = frame;
		lightning->m_flares[index]->m_width = lightning->m_data.m_flareSize;
		lightning->m_flares[index]->m_height = lightning->m_data.m_flareSize;
		lightning->m_flares[index]->m_unk0x48 = 4;
		*(LegoFloat*) lightning->m_flares[index]->m_unk0x44 = -0.01f;
	}

	for (index = 0; index < lightning->m_data.m_boltCount; index++) {
		lightning->m_bolts[index].Initialize(&lightning->m_data, lightning->m_material, lightning->m_texture);
	}
	DecompThiscall(&lightning->m_vtable->m_update, lightning, 0);
}

// PS2 Lightning::UpdateObject.
// Retail 0x004fda30 (slot +0x18; inside the inventory entry at 0x004fd630).
static LegoU32 __fastcall UpdateLightning(GameObject* p_object, void*, LegoU32)
{
	Lightning* lightning = (Lightning*) p_object;
	LegoFloat size = NextLightningRandom() * lightning->m_data.m_flareSize + lightning->m_data.m_flareSize;
	LegoS32 index;
	for (index = 0; index < lightning->m_data.m_boltCount; index++) {
		lightning->m_bolts[index].Update();
	}
	for (index = 0; index < 2; index++) {
		EffectParticle* flare = lightning->m_flares[index];
		if (flare != NULL) {
			flare->m_width = size;
			flare->m_height = size;
		}
	}
	if (*(const LegoU32*) &lightning->m_data.m_flickerChance != 0x3f800000) {
		if (NextLightningRandom() < lightning->m_data.m_flickerChance) {
			lightning->m_visible ^= 1;
		}
	}
	return 0;
}

// Queues the bolts (kind 5, sorted at the start) and the end flares.
// STUB: LEGORACERS2 0x004fdb20
void __fastcall DrawLightning(GameObject* p_object, void*)
{
	Lightning* lightning = (Lightning*) p_object;
	if (lightning->m_visible == FALSE) {
		return;
	}
	if (lightning->m_flares[0] != NULL) {
		QueueLightningDraw(5, lightning, DecompThiscallFunction(&GetModelPointSortKey, g_displayRenderer, &lightning->m_data.m_start));
		if (lightning->m_flares[0] != NULL) {
			QueueLightningDraw(
				2,
				lightning->m_flares[0],
				DecompThiscallFunction(&GetModelPointSortKey, g_displayRenderer, &lightning->m_data.m_start)
			);
		}
	}
	if (lightning->m_flares[1] != NULL) {
		QueueLightningDraw(
			2,
			lightning->m_flares[1],
			DecompThiscallFunction(&GetModelPointSortKey, g_displayRenderer, &lightning->m_data.m_end)
		);
	}
}

// Called back by the draw list (kind 5): draws the bolts in world space.
// Retail 0x004fdbd0 (slot +0x34; inside the inventory entry at 0x004fdb20).
static void __fastcall RenderLightning(GameObject* p_object, void*, LegoU32)
{
	Lightning* lightning = (Lightning*) p_object;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyDefaultWorldTransform, g_displayRenderer);
	for (LegoS32 index = 0; index < lightning->m_data.m_boltCount; index++) {
		lightning->m_bolts[index].Render();
	}
}

// PS2 Lightning::ShutDownObject.
// FUNCTION: LEGORACERS2 0x004fdc10
void __fastcall RemoveLightning(GameObject* p_object, void*)
{
	Lightning* lightning = (Lightning*) p_object;
	for (LegoS32 index = lightning->m_data.m_boltCount - 1; index >= 0; index--) {
		lightning->m_bolts[index].Release();
	}
	if (lightning->m_flares[1] != NULL) {
		g_foyerSceneCirclePool.FreeRecord(lightning->m_flares[1]);
	}
	if (lightning->m_flares[0] != NULL) {
		g_foyerSceneCirclePool.FreeRecord(lightning->m_flares[0]);
	}
	g_displayRenderer->ReleaseTextureResourceReference(lightning->m_flareTexture, 1);
	g_displayRenderer->ReleaseTextureResourceReference(lightning->m_texture, 1);
	g_displayRenderer->ReleaseAuxiliaryResource(lightning->m_material);
	lightning->Remove();
}

static const LegoChar* __fastcall GetLightningFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004fdce0 (inside the inventory entry at 0x004fdcc0).
static GameObject* __fastcall ConstructLightning(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(Lightning));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) Lightning(p_template);
}

// n! as a float (1 for n < 1).
// FUNCTION: LEGORACERS2 0x0050d860
LegoFloat __cdecl ComputeFactorial(LegoS32 p_value)
{
	LegoFloat result = 1.0f;
	for (LegoS32 factor = 1; factor <= p_value; factor++) {
		result *= (LegoFloat) factor;
	}
	return result;
}

// The point at p_t (0..1) of the Bezier curve with p_count control points.
// STUB: LEGORACERS2 0x0050d890
void __cdecl EvaluateBezierCurve(const Vector3* p_points, LegoS32 p_count, LegoFloat p_t, Vector3* p_result)
{
	LegoS32 degree = p_count - 1;
	p_result->m_x = 0.0f;
	p_result->m_y = 0.0f;
	p_result->m_z = 0.0f;
	LegoFloat rest = 1.0f - p_t;
	for (LegoS32 index = 0; index < degree + 1; index++) {
		LegoFloat total = ComputeFactorial(degree);
		LegoFloat weight = total / ComputeFactorial(index);
		weight = weight / ComputeFactorial(degree - index);
		weight = weight * (LegoFloat) pow(p_t, (double) index);
		weight = weight * (LegoFloat) pow(rest, (double) (degree - index));
		p_result->m_x = weight * p_points[index].m_x + p_result->m_x;
		p_result->m_y = weight * p_points[index].m_y + p_result->m_y;
		p_result->m_z = weight * p_points[index].m_z + p_result->m_z;
	}
}

// GLOBAL: LEGORACERS2 0x00537294
static const GameObjectFactoryDispatch g_lightningFactoryDispatch = {
	&GetLightningFactoryClassName,
	&ConstructLightning,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct LightningFactoryRegistration : GameObjectFactoryEntry {
	LightningFactoryRegistration() : GameObjectFactoryEntry("cLightning") { m_vtable = &g_lightningFactoryDispatch; }
};

// Registered by the static initializer at 0x004fdcc0.
// GLOBAL: LEGORACERS2 0x006f99d0
static LightningFactoryRegistration g_lightningFactoryRegistration;
