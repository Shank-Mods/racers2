#include "core/application/application.h"
#include "core/strings/charbuffer128.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectrenderprep.h"
#include "math/floatround.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "memory/memoryblock.h"
#include "memory/memoryheap.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/draw/rendererdrawpacketview.h"
#include "math/scalarutil.h"
#include "render/models/modelresource.h"
#include "render/resources/rendererrecords.h"

#include <math.h>
#include <new.h>
#include <stddef.h>
#include <string.h>

// A flowing stream or river ("cWaterCourse", type 9; PS2 WaterCourse). The
// record holds up to 32 control points of a Bezier curve, each with a width
// and a texture length. The water is drawn as one grid of n x n vertices per
// control point (n = 2^(detail + 2) + 1), laid along the curve between the
// points' parameter values and spanning the curve's width. Every frame the
// rows of each visible grid bob on a sine wave and both texture layers
// scroll along the stream. Nothing here touches the cars; the water is only
// drawn. In development builds the curve itself is drawn as a line.

struct GameObjectRegion;
struct GameObjectRegionKey;

LegoBool32 __fastcall IsPointWithinGameObjectView(void* p_volume, void*, const Vector3* p_point, LegoFloat p_radius);
LegoBool32 __fastcall TestGameObjectRegion(
	GameObjectRegion* p_region,
	void*,
	const Vector3* p_position,
	LegoFloat p_radius,
	GameObjectRegionKey* p_key
);
LegoFloat __cdecl ComputeFactorial(LegoS32 p_value);

extern LegoFloat g_spriteSineTable[256];
extern LegoU32 g_spriteSineTableInitialized;

// Fixed-point wave numbers (16.16) for the four columns of each repeating
// group of four; retail .data 0x0054ba4c.
// GLOBAL: LEGORACERS2 0x0054ba4c
LegoS32 g_waterCourseWaveNumbers[4] = {0x10000, 0x8000, 0x4000, 0xc350};

// One control point of the curve.
struct WaterCoursePoint {
	Vector3 m_position;        // 0x00
	LegoFloat m_textureLength; // 0x0c, texture repeats along this point's grid
	LegoFloat m_width;         // 0x10
};
DECOMP_SIZE_ASSERT(WaterCoursePoint, 0x14);

// A material colour (PS2 sColour). Retail assigns the template's colours
// from temporaries built by this in-line constructor.
struct WaterCourseColor {
	WaterCourseColor() {}
	WaterCourseColor(LegoFloat p_red, LegoFloat p_green, LegoFloat p_blue, LegoFloat p_alpha)
	{
		m_red = p_red;
		m_green = p_green;
		m_blue = p_blue;
		m_alpha = p_alpha;
	}

	LegoFloat m_red;
	LegoFloat m_green;
	LegoFloat m_blue;
	LegoFloat m_alpha;
};

// The material settings saved with the record (PS2 cMaterialProps): the
// first 0x58 bytes of a RendererAuxiliaryResourceRecord.
struct WaterCourseMaterial {
	WaterCourseMaterial()
	{
		m_mode = 0;
		m_callback = NULL;
		m_path[0] = '\0';
	}

	WaterCourseColor m_color0;                    // 0x00
	WaterCourseColor m_color1;                    // 0x10
	WaterCourseColor m_color2;                    // 0x20
	WaterCourseColor m_scaledColor1;              // 0x30
	LegoFloat m_power;                            // 0x40
	LegoFloat m_modeFactor;                       // 0x44
	LegoU32 m_mode;                               // 0x48, 0 = sorted drawing
	LegoChar m_path[8];                           // 0x4c
	RendererAuxiliaryResourceCallback m_callback; // 0x54
};
DECOMP_SIZE_ASSERT(WaterCourseMaterial, 0x58);

// The saved record, kept whole at +0x58 of the object.
struct WaterCourseTemplate {
	WaterCourseTemplate();
	RendererAuxiliaryResourceRecord* Material() { return (RendererAuxiliaryResourceRecord*) &m_material; }

	GameObjectTemplate m_base;      // 0x000
	CharBuffer128 m_texturePath;    // 0x034, the water texture (stage 0)
	CharBuffer128 m_overlayPath;    // 0x0b4, empty or a second texture (stage 1)
	Vector3Value m_position;        // 0x134, the curve's origin
	WaterCourseMaterial m_material; // 0x140
	LegoFloat m_scrollSpeed;        // 0x198, first texture layer, per thousand frames
	LegoFloat m_overlayScrollSpeed; // 0x19c, second texture layer
	LegoFloat m_waveHeight;         // 0x1a0, tenths of a unit
	LegoFloat m_textureWobble;      // 0x1a4, twentieths
	LegoS32 m_detail;               // 0x1a8, unused by the game code
	LegoS32 m_gridDetail;           // 0x1ac, n = 2^(m_gridDetail + 2) + 1
	LegoU32 m_reverse;              // 0x1b0, scroll the textures the other way
	LegoS32 m_pointCount;           // 0x1b4
	WaterCoursePoint m_points[32];  // 0x1b8
};
DECOMP_SIZE_ASSERT(WaterCourseTemplate, 0x438);
DECOMP_STATIC_ASSERT(offsetof(WaterCourseTemplate, m_material) == 0x140);
DECOMP_STATIC_ASSERT(offsetof(WaterCourseTemplate, m_scrollSpeed) == 0x198);
DECOMP_STATIC_ASSERT(offsetof(WaterCourseTemplate, m_pointCount) == 0x1b4);

// One grid of the water, built along the curve from one control point to the
// next.
struct WaterCourseSegment {
	WaterCourseSegment();
	void BuildVertices(LegoU32 p_textures, LegoS32 p_index, LegoS32 p_frame, LegoFloat p_amplitude);
	void ComputeBounds(const Vector3* p_origin);

	RendererVertexBuffer* m_vertices; // 0x00, n x n vertices with two texture layers
	LegoFloat* m_heights;             // 0x04, the resting height of each row
	LegoU8 m_regionLevel;             // 0x08, terrain region key; 0xff until worked out
	LegoU8 m_regionShift;             // 0x09
	LegoS16 m_regionIndex;            // 0x0a
	LegoFloat m_u;                    // 0x0c, first layer start
	LegoFloat m_v;                    // 0x10
	LegoFloat m_overlayU;             // 0x14, second layer start
	LegoFloat m_overlayV;             // 0x18
	LegoFloat m_uLength;              // 0x1c, always 0
	LegoFloat m_vLength;              // 0x20, the point's texture length
	LegoS32 m_gridSize;               // 0x24, n
	Vector3 m_center;                 // 0x28, world centre; the vertices are relative to it
	LegoFloat m_radius;               // 0x34, culling radius
	LegoU32 m_built;                  // 0x38, rows already moved this frame
};
DECOMP_SIZE_ASSERT(WaterCourseSegment, 0x3c);

// The left and right banks of the water at one place on the curve.
struct WaterCourseEdge {
	Vector3 m_left;  // 0x00
	Vector3 m_right; // 0x0c
};

struct WaterCourse : GameObject {
	WaterCourse(WaterCourseTemplate* p_template);
	void EvaluateCurve(WaterCourseTemplate* p_data, Vector3* p_position, LegoFloat* p_width, LegoFloat p_t);
	void SampleEdge(LegoFloat p_t, WaterCourseEdge* p_edge);

	WaterCourseTemplate m_data;                 // 0x058
	ModelPrimitiveTextureRecord* m_linePacket;  // 0x490, the curve as a line (development builds)
	ModelPrimitiveTextureRecord* m_waterPacket; // 0x494, shared by all segments
	WaterCourseSegment* m_segments;             // 0x498, one per control point
	LegoS32 m_gridSize;                         // 0x49c
	LegoS32 m_frame;                            // 0x4a0, update count, drives the waves
	LegoS32 m_material;                         // 0x4a4
	LegoS32 m_texture;                          // 0x4a8
	LegoS32 m_overlayTexture;                   // 0x4ac, -1 without one
};
DECOMP_SIZE_ASSERT(WaterCourse, 0x4b0);
DECOMP_STATIC_ASSERT(offsetof(WaterCourse, m_data) == 0x58);
DECOMP_STATIC_ASSERT(offsetof(WaterCourse, m_linePacket) == 0x490);
DECOMP_STATIC_ASSERT(offsetof(WaterCourse, m_overlayTexture) == 0x4ac);

void __fastcall WaterCourseInitialiseObject(GameObject* p_object, void*);
LegoU32 __fastcall UpdateWaterCourse(GameObject* p_object, void*, LegoU32);
void __fastcall RemoveWaterCourse(GameObject* p_object, void*);
void __fastcall DrawWaterCourse(GameObject* p_object, void*);
void __fastcall RenderWaterCourse(GameObject* p_object, void*, LegoU32);

// GLOBAL: LEGORACERS2 0x00537438
static const GameObjectDispatchView g_waterCourseDispatch = {
	&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&WaterCourseInitialiseObject,
	&GameObjectBaseZero,
	&UpdateWaterCourse,
	&RemoveWaterCourse,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&DrawWaterCourse,
	&RenderWaterCourse,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

static inline const RendererMainDispatch* WaterCourseRenderer()
{
	return (const RendererMainDispatch*) g_displayRenderer->m_vtable;
}

static inline const RendererVertexBufferDispatch* WaterCourseVertices(RendererVertexBuffer* p_buffer)
{
	return (const RendererVertexBufferDispatch*) p_buffer->m_vtable;
}

static inline const RendererIndexBufferDispatch* WaterCourseIndices(RendererIndexBuffer* p_buffer)
{
	return (const RendererIndexBufferDispatch*) p_buffer->m_vtable;
}

// Retail converts with fistp in the current FPU mode (round to nearest).
static inline LegoS32 RoundWaterCourseAngle(LegoFloat p_value)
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

// Retail writes this out in line for each texture stage of a packet.
static inline void AddWaterCourseTextureStage(
	ModelPrimitiveTextureRecord* p_packet,
	LegoS32 p_kind,
	LegoS32 p_texture,
	LegoU8 p_coordinateSet,
	LegoU32 p_stageFlag
)
{
	LegoS16 count = p_packet->m_slotCount;
	if (count < 4) {
		p_packet->m_slotCount = count + 1;
		ModelPrimitiveTextureSlot* slot = &p_packet->m_slots[count];
		slot->m_unk0x00 = p_kind;
		slot->m_texture = (LegoS16) p_texture;
		slot->m_coordinateSet = p_coordinateSet;
		slot->m_flags = 3;
		p_packet->m_unk0x14 |= p_stageFlag;
	}
}

// The record's defaults: an eight-point straight line along x from -15, ten
// units apart, one texture length and five units wide; a grey material.
// STUB: LEGORACERS2 0x00500290
WaterCourseTemplate::WaterCourseTemplate() : m_base(0), m_position(0.0f, 0.0f, 0.0f)
{
	m_pointCount = 8;
	Vector3Value position(-15.0f, 0.0f, 0.0f);
	Vector3Value spacing(10.0f, 0.0f, 0.0f);
	for (LegoS32 index = 0; index < m_pointCount; index++) {
		m_points[index].m_position = position;
		m_points[index].m_textureLength = 1.0f;
		m_points[index].m_width = 5.0f;
		position.m_x += spacing.m_x;
		position.m_y += spacing.m_y;
		position.m_z += spacing.m_z;
	}
	m_material.m_color0 = WaterCourseColor(0.5f, 0.5f, 0.5f, 0.0f);
	m_material.m_color1 = WaterCourseColor(1.0f, 1.0f, 1.0f, 0.0f);
	m_material.m_color2 = WaterCourseColor(0.2f, 0.2f, 0.2f, 0.0f);
	m_material.m_scaledColor1 = WaterCourseColor(0.0f, 0.0f, 0.0f, 0.0f);
	m_material.m_power = 10.0f;
	m_material.m_modeFactor = 0.0f;
	m_material.m_mode = 0;
	m_texturePath.m_data[0] = '\0';
	m_scrollSpeed = 1.0f;
	m_overlayScrollSpeed = 1.0f;
	m_waveHeight = 1.0f;
	m_textureWobble = 1.0f;
	m_detail = 0;
	m_overlayPath.m_data[0] = '\0';
	m_gridDetail = 1;
	m_reverse = 0;
}

// Retail builds the type word with GameObjectType's constructor (0x00401410) and
// default-constructs the record copy before overwriting it. At the lowest
// renderer levels (4 or less) the grids are one size step smaller.
// FUNCTION: LEGORACERS2 0x005004e0
WaterCourse::WaterCourse(WaterCourseTemplate* p_template) : GameObject(e_gameObjectClass9, &p_template->m_base, NULL)
{
	m_vtable = &g_waterCourseDispatch;
	memcpy(&m_data, p_template, sizeof(m_data));
	m_linePacket = NULL;
	m_waterPacket = NULL;
	m_segments = NULL;
	if (g_displayRenderer->m_unk0x4d0 <= 4) {
		m_data.m_gridDetail--;
		if (m_data.m_gridDetail < 1) {
			m_data.m_gridDetail = 1;
		}
	}
	m_gridSize = (1 << (m_data.m_gridDetail + 2)) + 1;
}

// PS2 WaterCourse::InitialiseObject. Loads the material and textures, builds
// the curve's line packet and the shared water packet with its strip
// indices, then lays out each segment's grid along the curve.
// PS2 cWaterCourse::InitialiseObject.
// STUB: LEGORACERS2 0x00500580
void __fastcall WaterCourseInitialiseObject(GameObject* p_object, void*)
{
	WaterCourse* water = (WaterCourse*) p_object;
	water->Initialize();
	water->m_overlayTexture = -1;
	water->m_texture = -1;
	water->m_frame = 0;

	LegoS32 count = water->m_data.m_pointCount;
	WaterCourseSegment* segments = (WaterCourseSegment*) AllocateHeapMemory(count * sizeof(WaterCourseSegment));
	if (segments != NULL) {
		for (LegoS32 index = 0; index < count; index++) {
			new (&segments[index]) WaterCourseSegment();
		}
	}
	water->m_segments = segments;
	water->m_material = g_displayRenderer->AcquireAuxiliaryResource(water->m_data.Material(), 1);
	if (water->m_data.m_texturePath.m_data[0] != '\0') {
		water->m_texture = g_displayRenderer->CreateTextureResource(water->m_data.m_texturePath.m_data, 0, -1, 1, 1);
	}
	if (water->m_data.m_overlayPath.m_data[0] != '\0') {
		water->m_overlayTexture =
			g_displayRenderer->CreateTextureResource(water->m_data.m_overlayPath.m_data, 4, -1, 1, 1);
	}

	// The curve as a line strip of degenerate triangles through the points.
	void* storage = AllocateHeapMemory(sizeof(ModelPrimitiveTextureRecord));
	water->m_linePacket = storage != NULL ? new (storage) ModelPrimitiveTextureRecord() : NULL;
	LegoS32 lineCount = water->m_data.m_pointCount - 1;
	RendererVertexBuffer* lineVertices = DecompThiscall(
		&WaterCourseRenderer()->m_createVertexBuffer,
		g_displayRenderer,
		0xb,
		water->m_data.m_pointCount,
		1,
		1
	);
	RendererIndexBuffer* lineIndices =
		DecompThiscall(&WaterCourseRenderer()->m_createIndexBuffer, g_displayRenderer, 0, lineCount * 3);
	ModelPrimitiveTextureRecord* packet = water->m_linePacket;
	packet->m_vertexBuffer = lineVertices;
	packet->m_indexBuffer = lineIndices;
	packet->m_primitiveCount = (LegoU16) lineCount;
	packet->m_vertexCount = (LegoU16) water->m_data.m_pointCount;
	packet->m_material = (LegoS16) water->m_material;
	packet->m_unk0x14 = 0;
	packet->m_slotCount = 0;
	packet->m_coordinateSetCount = 1;
	AddWaterCourseTextureStage(packet, 0, water->m_texture, 0, 1);

	const RendererVertexBufferDispatch* vertexDispatch = WaterCourseVertices(lineVertices);
	if (DecompThiscall(&vertexDispatch->m_lock, lineVertices, 0, 0, 1, 0) == 1) {
		for (LegoS32 point = 0; point < water->m_data.m_pointCount; point++) {
			DecompThiscallVoid(&vertexDispatch->m_setPosition, lineVertices, point, &water->m_data.m_points[point].m_position);
			Vector3 normal;
			normal.m_x = 0.0f;
			normal.m_y = 0.0f;
			normal.m_z = -1.0f;
			DecompThiscallVoid(&vertexDispatch->m_setNormal, lineVertices, point, &normal);
			RendererTextureCoordinate coordinate;
			coordinate.m_u = 0.0f;
			coordinate.m_v = 0.0f;
			DecompThiscallVoid(&vertexDispatch->m_setTextureCoordinate, lineVertices, point, 0, &coordinate);
		}
		DecompThiscallVoid(&vertexDispatch->m_unlock, lineVertices, 1);
	}
	if (DecompThiscall(&WaterCourseIndices(lineIndices)->m_lock, lineIndices, 0, 0, 1) == 1) {
		LegoU32 bytes = lineCount * 3 * sizeof(LegoU16);
		MemoryHeap* heap = GetMemoryHeap();
		LegoU16* indices = (LegoU16*) heap->AllocateFromEnd(bytes, "Temp indices");
		LegoU16* write = indices;
		for (LegoS32 line = 0; line < lineCount; line++) {
			*write++ = (LegoU16) line;
			*write++ = (LegoU16) (line + 1);
			*write++ = (LegoU16) (line + 1);
		}
		CopyMemoryBlock(lineIndices->m_writtenEnd, indices, bytes);
		lineIndices->m_writtenEnd += bytes;
		GetMemoryHeap()->Free(indices);
		WaterCourseIndices(lineIndices)->m_unlock(lineIndices, NULL, 1, 1);
	}
	water->m_linePacket->m_flags |= 4;
	water->m_linePacket->m_flags |= 2;
	water->m_linePacket->m_flags |= 0x20;
	WaterCourseRenderer()->m_prepareDrawPlan(g_displayRenderer, NULL, (RendererStagePlanRequest*) water->m_linePacket);

	// The water packet: one strip index buffer over an n x n grid, shared by
	// every segment (each draw swaps the vertex buffer in).
	storage = AllocateHeapMemory(sizeof(ModelPrimitiveTextureRecord));
	water->m_waterPacket = storage != NULL ? new (storage) ModelPrimitiveTextureRecord() : NULL;
	LegoS32 gridSize = water->m_gridSize;
	LegoS32 indexCount = (gridSize + gridSize + 1) * (gridSize - 1);
	LegoS32 vertexCount = gridSize * gridSize;
	RendererIndexBuffer* gridIndices =
		DecompThiscall(&WaterCourseRenderer()->m_createIndexBuffer, g_displayRenderer, 1, indexCount);
	if (WaterCourseIndices(gridIndices)->m_lock(gridIndices, NULL, 0, 0, 1) == 1) {
		gridIndices->FillGridStripIndices(water->m_gridSize, water->m_gridSize);
		DecompThiscallVoid(&WaterCourseIndices(gridIndices)->m_unlock, gridIndices, 1, 1);
	}
	packet = water->m_waterPacket;
	packet->m_indexBuffer = gridIndices;
	packet->m_primitiveCount = (LegoU16) (indexCount - 2);
	packet->m_vertexCount = (LegoU16) vertexCount;
	packet->m_material = (LegoS16) water->m_material;
	packet->m_unk0x14 = 0;
	packet->m_slotCount = 0;
	packet->m_coordinateSetCount = 2;
	AddWaterCourseTextureStage(packet, 0, water->m_texture, 0, 1);
	if (water->m_overlayTexture != -1) {
		AddWaterCourseTextureStage(packet, 4, water->m_overlayTexture, 1, 0x10);
	}

	// Each segment covers the curve from t = i / count to (i + 1) / count,
	// one grid row per step; the texture starts carry on from the segment
	// before.
	LegoFloat u = 0.0f;
	LegoFloat v = 0.0f;
	LegoFloat t = 0.0f;
	for (LegoS32 index = 0; index < water->m_data.m_pointCount; index++) {
		WaterCourseSegment* segment = &water->m_segments[index];
		MemoryHeap* heap = GetMemoryHeap();
		segment->m_heights =
			(LegoFloat*) heap->Allocate(water->m_gridSize * sizeof(LegoFloat), "Water course grid heights");
		RendererVertexBuffer* vertices =
			WaterCourseRenderer()->m_createVertexBuffer(g_displayRenderer, NULL, 0xb, vertexCount, 2, 1);
		segment->m_vertices = vertices;
		segment->m_overlayU = u;
		segment->m_u = u;
		segment->m_overlayV = v;
		segment->m_v = v;
		segment->m_uLength = 0.0f;
		segment->m_vLength = water->m_data.m_points[index].m_textureLength;
		LegoFloat step =
			(1.0f / (LegoFloat) water->m_data.m_pointCount * (LegoFloat) (index + 1) - t) / (LegoFloat) (water->m_gridSize - 1);
		LegoFloat rowT = t;
		vertexDispatch = WaterCourseVertices(vertices);
		if (DecompThiscall(&vertexDispatch->m_lock, vertices, 0, 0, 1, 0) == 1) {
			DecompThiscallVoid(&vertexDispatch->m_setCursor, vertices, 0);
			for (LegoS32 row = 0; row < water->m_gridSize; row++) {
				WaterCourseEdge edge;
				water->SampleEdge(rowT, &edge);
				Vector3 across;
				across.m_x = edge.m_right.m_x - edge.m_left.m_x;
				across.m_y = edge.m_right.m_y - edge.m_left.m_y;
				across.m_z = edge.m_right.m_z - edge.m_left.m_z;
				LegoFloat scale = 1.0f / (LegoFloat) (water->m_gridSize - 1);
				across.m_x *= scale;
				across.m_y *= scale;
				across.m_z *= scale;
				for (LegoS32 column = 0; column < water->m_gridSize; column++) {
					DecompThiscallVoid(&vertexDispatch->m_setCurrentPosition, vertices, &edge.m_left);
					Vector3 up;
					up.m_x = 0.0f;
					up.m_y = 1.0f;
					up.m_z = 0.0f;
					DecompThiscallVoid(&vertexDispatch->m_setCurrentNormal, vertices, &up);
					DecompThiscallVoid(&vertexDispatch->m_advanceCursor, vertices);
					edge.m_left.m_x = across.m_x + edge.m_left.m_x;
					edge.m_left.m_y = across.m_y + edge.m_left.m_y;
					edge.m_left.m_z = across.m_z + edge.m_left.m_z;
				}
				t = rowT;
				rowT = step + rowT;
			}
			DecompThiscallVoid(&vertexDispatch->m_unlock, vertices, 1);
		}
		u = u + segment->m_uLength;
		v = v + segment->m_vLength;
		segment->m_gridSize = water->m_gridSize;
		segment->m_built = 0;
		segment->ComputeBounds(&water->m_data.m_position);
		segment->BuildVertices(1, index, 0, water->m_data.m_textureWobble * 0.05f);
	}
	water->m_waterPacket->m_vertexBuffer = water->m_segments[0].m_vertices;
	WaterCourseRenderer()->m_prepareDrawPlan(g_displayRenderer, NULL, (RendererStagePlanRequest*) water->m_waterPacket);
}

// FUNCTION: LEGORACERS2 0x00500d20
WaterCourseSegment::WaterCourseSegment()
{
	m_vertices = NULL;
	m_heights = NULL;
	m_regionLevel = 0xff;
	m_regionShift = 0;
	m_regionIndex = 0;
	m_radius = 0.0f;
	m_built = 0;
}

// PS2 WaterCourse::ShutDownObject. Retail releases each segment's vertex
// buffer without clearing the pointer.
// STUB: LEGORACERS2 0x00500d40
void __fastcall RemoveWaterCourse(GameObject* p_object, void*)
{
	WaterCourse* water = (WaterCourse*) p_object;
	if (water->m_segments != NULL) {
		for (LegoS32 index = water->m_data.m_pointCount - 1; index >= 0; index--) {
			WaterCourseSegment* segment = &water->m_segments[index];
			if (segment->m_vertices != NULL) {
				DecompThiscallVoid(&WaterCourseVertices(segment->m_vertices)->m_release, segment->m_vertices);
			}
			if (water->m_segments[index].m_heights != NULL) {
				MemoryHeap* heap = GetMemoryHeap();
				heap->Free(water->m_segments[index].m_heights);
				water->m_segments[index].m_heights = NULL;
			}
		}
	}
	if (water->m_waterPacket != NULL) {
		water->m_waterPacket->m_vertexBuffer = NULL;
		ModelPrimitiveTextureRecord* packet = water->m_waterPacket;
		if (packet != NULL) {
			((RendererDrawPacketView*) packet)->ReleaseRendererDrawPacket();
			FreeHeapMemory(packet);
		}
		water->m_waterPacket = NULL;
	}
	ModelPrimitiveTextureRecord* packet = water->m_linePacket;
	if (packet != NULL) {
		((RendererDrawPacketView*) packet)->ReleaseRendererDrawPacket();
		FreeHeapMemory(packet);
		water->m_linePacket = NULL;
	}
	g_displayRenderer->ReleaseTextureResourceReference(water->m_overlayTexture, 1);
	g_displayRenderer->ReleaseTextureResourceReference(water->m_texture, 1);
	g_displayRenderer->ReleaseAuxiliaryResource(water->m_material);
	if (water->m_segments != NULL) {
		FreeHeapMemory(water->m_segments);
		water->m_segments = NULL;
	}
	water->Remove();
}

// Retail 0x00500e60 (slot +0x18; inside the inventory entry at 0x00500d40).
// Counts the frame and scrolls both texture layers of every segment, by the
// speeds in thousandths, wrapping forward scrolling at 8. Reverse scrolling
// is not wrapped.
LegoU32 __fastcall UpdateWaterCourse(GameObject* p_object, void*, LegoU32)
{
	WaterCourse* water = (WaterCourse*) p_object;
	water->m_frame++;
	for (LegoS32 index = 0; index < water->m_data.m_pointCount; index++) {
		WaterCourseSegment* segment = &water->m_segments[index];
		LegoFloat speed = water->m_data.m_scrollSpeed * 0.001f;
		if (water->m_data.m_reverse == 0) {
			segment->m_v = speed + segment->m_v;
			segment->m_overlayV = water->m_data.m_overlayScrollSpeed * 0.001f + segment->m_overlayV;
		}
		else {
			segment->m_v = segment->m_v - speed;
			segment->m_overlayV = segment->m_overlayV - water->m_data.m_overlayScrollSpeed * 0.001f;
		}
		if (segment->m_v >= 8.0f) {
			segment->m_v = segment->m_v - 8.0f;
		}
		if (segment->m_overlayV >= 8.0f) {
			segment->m_overlayV = segment->m_overlayV - 8.0f;
		}
		segment->m_built = 0;
	}
	return 0;
}

// With p_textures set (at setup), writes both texture layers: u runs across
// the water with a small sine wobble per column, v runs down the rows from
// the segment's starts. Otherwise (when drawn, once per frame) moves each
// row's vertices up and down on a travelling sine wave of p_amplitude and
// rewrites the v coordinates for the scrolled starts.
// STUB: LEGORACERS2 0x00500f30
void WaterCourseSegment::BuildVertices(LegoU32 p_textures, LegoS32 p_index, LegoS32 p_frame, LegoFloat p_amplitude)
{
	const RendererVertexBufferDispatch* dispatch = WaterCourseVertices(m_vertices);
	if (p_textures == 1) {
		if (DecompThiscall(&dispatch->m_lock, m_vertices, 0, 0, 0, 0) != 1) {
			return;
		}
		LegoFloat v = m_v;
		LegoFloat overlayV = m_overlayV;
		LegoFloat uStep = 1.0f / (LegoFloat) (m_gridSize - 1);
		LegoFloat vStep = m_vLength / (LegoFloat) (m_gridSize - 1);
		dispatch->m_setCursor(m_vertices, NULL, 0);
		for (LegoS32 row = 0; row < m_gridSize; row++) {
			LegoFloat u = m_u;
			LegoFloat overlayU = m_overlayU;
			for (LegoS32 column = 0; column < m_gridSize;) {
				RendererTextureCoordinate coordinate;
				LegoS32 phase = (m_gridSize - 1) * p_index + row;
				coordinate.m_u =
					(LegoFloat) sin((LegoFloat) g_waterCourseWaveNumbers[column & 3] * (1.0f / 65536.0f) * phase) *
						p_amplitude +
					u;
				coordinate.m_v = v;
				dispatch->m_setCurrentTextureCoordinate(m_vertices, NULL, 0, &coordinate);
				column++;
				phase = (m_gridSize - 1) * p_index + row;
				coordinate.m_u =
					(LegoFloat) sin((LegoFloat) g_waterCourseWaveNumbers[column & 3] * (1.0f / 65536.0f) * phase) *
						p_amplitude +
					overlayU;
				coordinate.m_v = overlayV;
				dispatch->m_setCurrentTextureCoordinate(m_vertices, NULL, 1, &coordinate);
				dispatch->m_advanceCursor(m_vertices, NULL);
				u = uStep + u;
				overlayU = uStep + overlayU;
			}
			v = vStep + v;
			overlayV = vStep + overlayV;
		}
		dispatch->m_unlock(m_vertices, NULL, 1);
		return;
	}

	if (m_built != 0) {
		return;
	}
	if (dispatch->m_lock(m_vertices, NULL, 0, 0, 0, 0) == 1) {
		LegoFloat vStep = m_vLength / (LegoFloat) (m_gridSize - 1);
		LegoFloat v = m_v;
		LegoFloat overlayV = m_overlayV;
		LegoU8* position = dispatch->m_getVertex(m_vertices, NULL, 0);
		LegoU8* vertex = dispatch->m_getVertex(m_vertices, NULL, 0);
		LegoU8* texture = vertex + dispatch->m_getTextureOffset(m_vertices, NULL) + 4;
		LegoU32 stride = dispatch->m_getStride(m_vertices, NULL);
		LegoFloat start = (LegoFloat) ((m_gridSize - 1) * p_index) + (LegoFloat) p_frame * 0.05f;
		for (LegoS32 row = 0; row < m_gridSize; row++) {
			LegoFloat height = m_heights[row];
			LegoS32 angle = RoundWaterCourseAngle(((LegoFloat) row + start) * (256.0f / (g_pi + g_pi)));
			for (LegoS32 column = 0; column < m_gridSize; column++) {
				LegoS32 index = ((g_waterCourseWaveNumbers[column & 3] * angle) >> 16) & 0xff;
				if (g_spriteSineTableInitialized == 0) {
					BuildSineTable(g_spriteSineTable, 0x100);
					g_spriteSineTableInitialized = 1;
				}
				((LegoFloat*) position)[1] = g_spriteSineTable[index] * p_amplitude + height;
				((LegoFloat*) texture)[0] = v;
				((LegoFloat*) texture)[2] = overlayV;
				texture += stride;
				position += stride;
			}
			v = vStep + v;
			overlayV = vStep + overlayV;
		}
		dispatch->m_unlock(m_vertices, NULL, 1);
	}
	m_built = 1;
}

// PS2 WaterCourse::Render. Translucent water (material mode set) is queued
// on the sorted draw list, one bucket short of the farthest; otherwise it is
// drawn now.
// STUB: LEGORACERS2 0x00501230
void __fastcall DrawWaterCourse(GameObject* p_object, void*)
{
	WaterCourse* water = (WaterCourse*) p_object;
	if (water->m_data.Material()->m_mode == 0) {
		water->m_vtable->m_action0x34(water, NULL, 0);
		return;
	}
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	LegoS32 sortKey = (LegoS32) ((queue->m_bucketCount - 2) << queue->m_bucketShift);
	(*(const RendererLookupDispatch::Insert*) queue->m_vtable)(queue, NULL, 5, 0, (LegoU32) water, sortKey);
}

// Retail 0x00501270 (slot +0x34; inside the inventory entry at 0x00501230;
// also called back by the sorted draw list). Finds each segment's terrain
// region once, then draws every segment that is in view and not hidden by
// the terrain, moving its rows first.
void __fastcall RenderWaterCourse(GameObject* p_object, void*, LegoU32)
{
	WaterCourse* water = (WaterCourse*) p_object;
	LegoFloat amplitude = water->m_data.m_waveHeight * 0.1f;
	void* terrain = g_unk0x0067bafc;
	if (terrain != NULL && water->m_segments[0].m_regionLevel == 0xff) {
		WaterCourseSegment* segment = water->m_segments;
		for (LegoS32 index = 0; index < water->m_data.m_pointCount; index++, segment++) {
			TestGameObjectRegion(
				(GameObjectRegion*) terrain,
				NULL,
				&segment->m_center,
				segment->m_radius,
				(GameObjectRegionKey*) &segment->m_regionLevel
			);
		}
	}

	WaterCourseSegment* segment = water->m_segments;
	for (LegoS32 index = 0; index < water->m_data.m_pointCount; index++, segment++) {
		if (IsPointWithinGameObjectView((LegoU8*) g_unk0x00679ef0 + 0x270, NULL, &segment->m_center, segment->m_radius) ==
			FALSE) {
			continue;
		}
		if (terrain != NULL && (LegoS8) segment->m_regionLevel >= 0) {
			// The terrain's per-region visibility maps (+0xb0, eight-byte
			// records): two bits per entry, 2 meaning hidden.
			LegoU8* map = *(LegoU8**) (*(LegoU8**) ((LegoU8*) terrain + 0xb0) + (LegoS8) segment->m_regionLevel * 8);
			if (((LegoU8) (map[segment->m_regionIndex] >> segment->m_regionShift) & 3) == 2) {
				continue;
			}
		}
		segment->BuildVertices(0, index, water->m_frame, amplitude);
		water->m_waterPacket->m_vertexBuffer = segment->m_vertices;
		Quaternion identity;
		identity.m_x = 0.0f;
		identity.m_y = 0.0f;
		identity.m_z = 0.0f;
		identity.m_w = 1.0f;
		WaterCourseRenderer()->m_setWorldQuaternion(g_displayRenderer, NULL, &identity, &segment->m_center);
		WaterCourseRenderer()->m_drawRendererPacket(g_displayRenderer, NULL, (RendererDrawPacketView*) water->m_waterPacket);
	}
	water->m_waterPacket->m_vertexBuffer = NULL;

	if (GetApplication()->IsDevelopmentMode()) {
		Quaternion identity;
		identity.m_x = 0.0f;
		identity.m_y = 0.0f;
		identity.m_z = 0.0f;
		identity.m_w = 1.0f;
		WaterCourseRenderer()->m_setWorldQuaternion(g_displayRenderer, NULL, &identity, &water->m_data.m_position);
		WaterCourseRenderer()->m_drawRendererPacket(g_displayRenderer, NULL, (RendererDrawPacketView*) water->m_linePacket);
	}
}

// The point and width of the Bezier curve through the record's control
// points at p_t (0..1).
// STUB: LEGORACERS2 0x00501460
void WaterCourse::EvaluateCurve(WaterCourseTemplate* p_data, Vector3* p_position, LegoFloat* p_width, LegoFloat p_t)
{
	LegoS32 degree = p_data->m_pointCount - 1;
	p_position->m_x = 0.0f;
	p_position->m_y = 0.0f;
	p_position->m_z = 0.0f;
	*p_width = 0.0f;
	LegoFloat rest = 1.0f - p_t;
	LegoS32 remaining = degree;
	for (LegoS32 index = 0; index < degree + 1; index++, remaining--) {
		LegoFloat total = ComputeFactorial(degree);
		LegoFloat weight = total / ComputeFactorial(index);
		weight = weight / ComputeFactorial(remaining);
		weight = weight * (LegoFloat) pow(p_t, (double) index);
		weight = weight * (LegoFloat) pow(rest, (double) remaining);
		const WaterCoursePoint* point = &p_data->m_points[index];
		p_position->m_x = weight * point->m_position.m_x + p_position->m_x;
		p_position->m_y = weight * point->m_position.m_y + p_position->m_y;
		p_position->m_z = weight * point->m_position.m_z + p_position->m_z;
		*p_width = weight * point->m_width + *p_width;
	}
}

// The banks at p_t (clamped to 0..1): the curve point moved half its width
// to either side, at right angles to the curve's direction in the
// horizontal plane. The direction is taken from points 0.01 ahead and/or
// behind.
// STUB: LEGORACERS2 0x00501580
void WaterCourse::SampleEdge(LegoFloat p_t, WaterCourseEdge* p_edge)
{
	Vector3 point;
	Vector3 behind;
	Vector3 ahead;
	Vector3 direction;
	LegoFloat width;
	LegoFloat unusedWidth;
	if (!(p_t < 0.0f)) {
		if (!(p_t > 1.0f)) {
			if (!(p_t < 0.01f)) {
				if (p_t > 0.99f) {
					goto end;
				}
				EvaluateCurve(&m_data, &point, &width, p_t);
				EvaluateCurve(&m_data, &behind, &unusedWidth, p_t - 0.01f);
				EvaluateCurve(&m_data, &ahead, &unusedWidth, p_t + 0.01f);
				direction.m_x = point.m_x - behind.m_x;
				direction.m_y = point.m_y - behind.m_y;
				direction.m_z = point.m_z - behind.m_z;
				direction.m_x = (ahead.m_x - point.m_x) + direction.m_x;
				direction.m_y = direction.m_y + (ahead.m_y - point.m_y);
				direction.m_z = (ahead.m_z - point.m_z) + direction.m_z;
				goto side;
			}
		}
		else {
			p_t = 1.0f;
			goto end;
		}
	}
	else {
		p_t = 0.0f;
	}
	// The start: look ahead.
	EvaluateCurve(&m_data, &point, &width, p_t);
	EvaluateCurve(&m_data, &ahead, &unusedWidth, p_t + 0.01f);
	direction.m_x = ahead.m_x - point.m_x;
	direction.m_y = ahead.m_y - point.m_y;
	direction.m_z = ahead.m_z - point.m_z;
	goto side;

end:
	// The end: look behind.
	EvaluateCurve(&m_data, &point, &width, p_t);
	EvaluateCurve(&m_data, &behind, &unusedWidth, p_t - 0.01f);
	direction.m_x = point.m_x - behind.m_x;
	direction.m_y = point.m_y - behind.m_y;
	direction.m_z = point.m_z - behind.m_z;

side:
	direction.Normalize();
	LegoFloat half = width * 0.5f;
	Vector3 side;
	side.m_x = direction.m_z * half;
	side.m_y = 0.0f * half;
	side.m_z = -direction.m_x * half;
	p_edge->m_right = point;
	p_edge->m_left = point;
	p_edge->m_left.m_x = p_edge->m_left.m_x - side.m_x;
	p_edge->m_left.m_y = p_edge->m_left.m_y - side.m_y;
	p_edge->m_left.m_z = p_edge->m_left.m_z - side.m_z;
	p_edge->m_right.m_x = side.m_x + p_edge->m_right.m_x;
	p_edge->m_right.m_y = side.m_y + p_edge->m_right.m_y;
	p_edge->m_right.m_z = side.m_z + p_edge->m_right.m_z;
	// Retail stores the point's height into both banks afterwards.
	p_edge->m_right.m_y = point.m_y;
	p_edge->m_left.m_y = point.m_y;
}

// Finds the box around the vertices, moves the vertices to be relative to
// its centre, records each row's resting height (its first vertex) and sets
// the world centre (box centre plus p_origin) and a culling radius of 1.2
// times the half diagonal.
// STUB: LEGORACERS2 0x00501880
void WaterCourseSegment::ComputeBounds(const Vector3* p_origin)
{
	Vector3 maximum;
	Vector3 minimum;
	minimum.m_z = 2147483648.0f;
	minimum.m_x = 2147483648.0f;
	minimum.m_y = 2147483648.0f;
	maximum.m_x = -2147483648.0f;
	maximum.m_y = -2147483648.0f;
	maximum.m_z = -2147483648.0f;
	const RendererVertexBufferDispatch* dispatch = WaterCourseVertices(m_vertices);
	LegoS32 count = dispatch->m_getCount(m_vertices, NULL);
	if (dispatch->m_lock(m_vertices, NULL, 0, 0, 0, 0) != 1) {
		return;
	}
	LegoS32 remaining = count;
	dispatch->m_setCursor(m_vertices, NULL, 0);
	while (remaining > 0) {
		const Vector3* position = dispatch->m_getCurrentPosition(m_vertices, NULL);
		if (minimum.m_x > position->m_x) {
			minimum.m_x = position->m_x;
		}
		if (minimum.m_y > position->m_y) {
			minimum.m_y = position->m_y;
		}
		if (minimum.m_z > position->m_z) {
			minimum.m_z = position->m_z;
		}
		if (maximum.m_x < position->m_x) {
			maximum.m_x = position->m_x;
		}
		if (maximum.m_y < position->m_y) {
			maximum.m_y = position->m_y;
		}
		if (maximum.m_z < position->m_z) {
			maximum.m_z = position->m_z;
		}
		remaining -= 1;
		dispatch->m_advanceCursor(m_vertices, NULL);
	}
	Vector3 half;
	half.m_z = (maximum.m_z - minimum.m_z) * 0.5f;
	half.m_x = (maximum.m_x - minimum.m_x) * 0.5f;
	half.m_y = (maximum.m_y - minimum.m_y) * 0.5f;
	Vector3 center;
	center.m_z = minimum.m_z + half.m_z;
	center.m_x = half.m_x + minimum.m_x;
	center.m_y = half.m_y + minimum.m_y;
	LegoS32 left = count;
	dispatch->m_setCursor(m_vertices, NULL, 0);
	while (left > 0) {
		Vector3* position = dispatch->m_getCurrentPosition(m_vertices, NULL);
		position->m_x = position->m_x - center.m_x;
		position->m_y = position->m_y - center.m_y;
		position->m_z = position->m_z - center.m_z;
		left -= 1;
		dispatch->m_advanceCursor(m_vertices, NULL);
	}
	LegoS32 row = 0;
	while (row < m_gridSize) {
		m_heights[row] = dispatch->m_getPosition(m_vertices, NULL, m_gridSize * row)->m_y;
		row++;
	}
	m_center = center;
	m_center.m_x = p_origin->m_x + m_center.m_x;
	m_center.m_y = m_center.m_y + p_origin->m_y;
	m_center.m_z = p_origin->m_z + m_center.m_z;
	m_radius = (LegoFloat) sqrt(half.m_y * half.m_y + half.m_z * half.m_z + half.m_x * half.m_x) * 1.2f;
	dispatch->m_unlock(m_vertices, NULL, 1);
}

static const LegoChar* __fastcall GetWaterCourseFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x00501af0 (factory slot +0x04; inside the inventory entry at 0x00501ad0).
static GameObject* __fastcall ConstructWaterCourse(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(WaterCourse));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) WaterCourse((WaterCourseTemplate*) p_template);
}

// GLOBAL: LEGORACERS2 0x0053748c
static const GameObjectFactoryDispatch g_waterCourseFactoryDispatch = {
	&GetWaterCourseFactoryClassName,
	&ConstructWaterCourse,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct WaterCourseFactoryRegistration : GameObjectFactoryEntry {
	WaterCourseFactoryRegistration() : GameObjectFactoryEntry("cWaterCourse") { m_vtable = &g_waterCourseFactoryDispatch; }
};

// Registered by the static initializer at 0x00501ad0.
// GLOBAL: LEGORACERS2 0x006f9ba8
static WaterCourseFactoryRegistration g_waterCourseFactoryRegistration;
