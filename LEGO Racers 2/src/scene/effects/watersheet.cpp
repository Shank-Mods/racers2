#include "core/debug/diagnostics.h"
#include "core/strings/charbuffer128.h"
#include "game/objects/gameobjectcontrol.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/state/gamerandom.h"
#include "math/floatround.h"
#include "math/vector3.h"
#include "memory/memoryblock.h"
#include "memory/memoryheap.h"
#include "physics/timing/simulationtiming.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/draw/rendererdrawpacketview.h"
#include "render/models/modelresource.h"
#include "render/resources/rendererrecords.h"

#include <math.h>
#include <new.h>
#include <string.h>

__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_address);
LegoBool32 __fastcall IsPointWithinGameObjectView(void* p_volume, void*, const Vector3* p_point, LegoFloat p_radius);

// A rippling water surface ("cWaterSheet", type 9). The water is a grid of
// cells, each a height and a vertical speed, that wraps at its edges in both
// directions. Every frame each cell's speed is pulled toward the average of
// its four neighbours and damped, then all heights move by their speed less
// the grid's mean (so the water level stays put). Every few frames a ripple
// pushes a 3 x 3 patch down at a random spot near one edge. The surface is
// drawn at one of four levels of detail picked by camera distance, with
// normals, vertex colours and texture coordinates rebuilt when the level
// changes or the water moved.

struct WaterCell {
	LegoFloat m_height;
	LegoFloat m_speed;
};

// The saved record, kept whole at +0xd4 of the object.
struct WaterSheetTemplate {
	WaterSheetTemplate() : m_base(GameObjectControl().m_value) {}
	GameObjectTemplate m_base;       // 0x000
	CharBuffer128 m_texturePath;     // 0x034
	CharBuffer128 m_environmentPath; // 0x0b4, empty or a cube texture
	Vector3 m_position;              // 0x134
	LegoFloat m_rotation[4];         // 0x140, quaternion
	LegoS32 m_columns;               // 0x150, saved as an exponent; the constructor stores the count
	LegoS32 m_rows;                  // 0x154, saved as an exponent; the constructor stores the count
	LegoFloat m_sizeX;               // 0x158
	LegoFloat m_sizeZ;               // 0x15c
	LegoFloat m_textureSizeX;        // 0x160
	LegoFloat m_textureSizeZ;        // 0x164
	LegoFloat m_rippleStrength;      // 0x168
	LegoS32 m_rippleInterval;        // 0x16c, frames between ripples; 0 for none
	LegoFloat m_damping;             // 0x170
	LegoU8 m_material[0x58];         // 0x174, a RendererAuxiliaryResourceRecord prefix
	LegoFloat m_reflectivity;        // 0x1cc
	LegoFloat m_stiffness;           // 0x1d0
};
DECOMP_SIZE_ASSERT(WaterSheetTemplate, 0x1d4);

struct WaterSheet : GameObject {
	WaterSheet(WaterSheetTemplate* p_template);
	~WaterSheet();

	LegoFloat m_sizeX;                          // 0x58
	LegoFloat m_sizeZ;                          // 0x5c
	LegoFloat m_textureScaleX;                  // 0x60
	LegoFloat m_textureScaleZ;                  // 0x64
	LegoFloat m_radius;                         // 0x68, bounding radius for culling and detail
	LegoFloat m_aspect;                         // 0x6c, columns / rows
	LegoFloat m_meanHeight;                     // 0x70
	LegoS32 m_cellCount;                        // 0x74
	LegoS32 m_columnMask;                       // 0x78, columns - 1
	LegoS32 m_rowShift;                         // 0x7c, log2(columns)
	LegoS32 m_rippleTimer;                      // 0x80
	LegoS32 m_indexCounts[4];                   // 0x84, per detail level
	LegoS32 m_vertexCounts[4];                  // 0x94, per detail level
	LegoS32 m_detail;                           // 0xa4, -1 forces a vertex rebuild
	LegoS32 m_material;                         // 0xa8
	LegoS32 m_texture;                          // 0xac
	LegoS32 m_environmentTexture;               // 0xb0
	LegoU32 m_needsUpdate;                      // 0xb4, set when seen; the update clears it
	WaterCell* m_cells;                         // 0xb8
	RendererIndexBuffer* m_indexBuffers[4];     // 0xbc
	RendererVertexBuffer* m_vertices;           // 0xcc
	ModelPrimitiveTextureRecord* m_packet;      // 0xd0
	WaterSheetTemplate m_data;                  // 0xd4
	LegoU8 m_alphaTable[256];                   // 0x2a8, vertex alpha by normal steepness

	WaterCell* Cell(LegoS32 p_column, LegoS32 p_row) { return &m_cells[(p_row << m_rowShift) + p_column]; }
	void UpdateCell(LegoS32 p_column, LegoS32 p_row, LegoS32 p_left, LegoS32 p_right, LegoS32 p_up, LegoS32 p_down);
	void AddRipple();
	void BuildVertices();
};
DECOMP_SIZE_ASSERT(WaterSheet, 0x3a8);
DECOMP_STATIC_ASSERT(offsetof(WaterSheet, m_detail) == 0xa4);
DECOMP_STATIC_ASSERT(offsetof(WaterSheet, m_packet) == 0xd0);

GameObject* __fastcall DestroyWaterSheet(GameObject* p_object, void*, LegoU32 p_flags);
void __fastcall InitializeWaterSheet(GameObject* p_object, void*);
LegoU32 __fastcall UpdateWaterSheet(GameObject* p_object, void*, LegoU32);
void __fastcall RemoveWaterSheet(GameObject* p_object, void*);
void __fastcall DrawWaterSheet(GameObject* p_object, void*);
void __fastcall RenderWaterSheet(GameObject* p_object, void*, LegoU32);

// GLOBAL: LEGORACERS2 0x005370f4
static const GameObjectDispatchView g_waterSheetDispatch = {
	&DestroyWaterSheet,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeWaterSheet,
	&GameObjectBaseZero,
	&UpdateWaterSheet,
	&RemoveWaterSheet,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&DrawWaterSheet,
	&RenderWaterSheet,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

static inline const RendererMainDispatch* RendererDispatch()
{
	return (const RendererMainDispatch*) g_displayRenderer->m_vtable;
}

static inline const RendererVertexBufferDispatch* VertexDispatch(RendererVertexBuffer* p_buffer)
{
	return (const RendererVertexBufferDispatch*) p_buffer->m_vtable;
}

// Writes a triangle strip over a grid p_columns wide and p_rows tall: down
// one row pair, back along the next, with a repeated index at each turn.
// Also used by the water course (watercourse.cpp).
// STUB: LEGORACERS2 0x004bdf80
void RendererIndexBuffer::FillGridStripIndices(LegoS32 p_columns, LegoS32 p_rows)
{
	LegoS32 needed = (p_columns * 2 + 1) * (p_rows - 1);
	LegoU16* write = (LegoU16*) m_data;
	if ((m_writtenEnd - m_data) / 2 < needed) {
		m_writtenEnd = m_data + needed * 2;
	}
	LegoU16 top = 0;
	LegoU16 bottom = (LegoU16) p_columns;
	for (LegoS32 pair = (p_rows - 1) >> 1; pair > 0; pair--) {
		for (LegoS32 column = 0; column < p_columns; column++) {
			*write++ = top++;
			*write++ = bottom++;
		}
		*write = write[-1];
		write++;
		LegoU16 back = (LegoU16) (bottom - 1);
		LegoU16 below = (LegoU16) (p_columns + back);
		for (LegoS32 backColumn = 0; backColumn < p_columns; backColumn++) {
			*write++ = back--;
			*write++ = below--;
		}
		*write = write[-1];
		write++;
		top = (LegoU16) (below + 1);
		bottom = (LegoU16) (p_columns + top);
	}
}

// The renderer's texture quality setting (0x4d0) moves the grid one size step
// down (at 3 or less) or up (above 9), with the wave stiffness to match.
// STUB: LEGORACERS2 0x004f6f70
WaterSheet::WaterSheet(WaterSheetTemplate* p_template) : GameObject(e_gameObjectClass9, &p_template->m_base, NULL)
{
	m_vtable = &g_waterSheetDispatch;
	memcpy(&m_data, p_template, sizeof(m_data));

	LegoS32 quality = g_displayRenderer->m_unk0x4d0;
	if (quality <= 3) {
		if (m_data.m_columns > 1 && m_data.m_rows > 1) {
			m_data.m_columns--;
			m_data.m_rows--;
			m_data.m_stiffness *= 0.5f;
		}
	}
	else if (quality > 9) {
		if (m_data.m_columns < 4 && m_data.m_rows < 4) {
			m_data.m_columns++;
			m_data.m_rows++;
			m_data.m_stiffness += m_data.m_stiffness;
		}
	}

	LegoS32 columns = 1 << (m_data.m_columns + 3);
	LegoS32 rows = (1 << (m_data.m_rows + 3)) + 1;
	m_rowShift = 0;
	m_data.m_columns = columns;
	m_data.m_rows = rows;
	m_aspect = (LegoFloat) columns / rows;
	m_cellCount = rows * columns;
	m_rippleTimer = m_data.m_rippleInterval;
	m_columnMask = columns - 1;
	while ((columns & 1) == 0) {
		columns >>= 1;
		m_rowShift++;
	}

	m_sizeX = p_template->m_sizeX;
	m_textureScaleX = p_template->m_textureSizeX / p_template->m_sizeX;
	m_sizeZ = p_template->m_sizeZ;
	m_textureScaleZ = p_template->m_textureSizeZ / p_template->m_sizeZ;
	LegoFloat half = (m_sizeZ < m_sizeX ? m_sizeX : m_sizeZ) * 0.5f;
	m_radius = (LegoFloat) sqrt((half * half) + (half * half));

	for (LegoS32 level = 0; level < 4; level++) {
		m_indexCounts[level] = 0;
		m_vertexCounts[level] = 0;
		m_indexBuffers[level] = NULL;
	}
	m_cells = NULL;
	m_vertices = NULL;
	m_packet = NULL;
	m_detail = -1;
}

// FUNCTION: LEGORACERS2 0x004f71c0
GameObject* __fastcall DestroyWaterSheet(GameObject* p_object, void*, LegoU32 p_flags)
{
	((WaterSheet*) p_object)->~WaterSheet();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// Restores the water sheet's own table before the base destructor runs.
// FUNCTION: LEGORACERS2 0x004f71e0
WaterSheet::~WaterSheet()
{
	m_vtable = &g_waterSheetDispatch;
}

inline static void AddWaterTextureSlot(
	ModelPrimitiveTextureRecord* p_packet,
	LegoU32 p_kind,
	LegoS32 p_texture,
	LegoU8 p_kindByte,
	LegoU8 p_flags,
	LegoU32 p_stageFlag
)
{
	RendererDefaultRecord* defaults = &((RendererDrawPacketView*) p_packet)->m_defaults;
	LegoS16 count = (LegoS16) defaults->m_unk0x04;
	if (count < 4) {
		defaults->m_unk0x04 = count + 1;
		RendererDefaultSlot* slot = &defaults->m_slots[count];
		slot->m_value = p_kind;
		slot->m_mask = (LegoU16) p_texture;
		slot->m_kind = p_kindByte;
		slot->m_flags = p_flags;
		defaults->m_unk0x00 |= p_stageFlag;
	}
}

// STUB: LEGORACERS2 0x004f71f0
void __fastcall InitializeWaterSheet(GameObject* p_object, void*)
{
	WaterSheet* water = (WaterSheet*) p_object;
	water->Initialize();

	// One strip index buffer per detail level; level n uses every 2^n-th cell.
	for (LegoS32 level = 0; level < 4; level++) {
		LegoS32 columns = water->m_data.m_columns >> level;
		LegoS32 rows = (water->m_data.m_rows - 1) >> level;
		water->m_indexCounts[level] = (columns * 2 + 1) * rows;
		water->m_vertexCounts[level] = (rows + 1) * columns;
		RendererIndexBuffer* indices =
			DecompThiscall(&RendererDispatch()->m_createIndexBuffer, g_displayRenderer, 1, water->m_indexCounts[level]);
		water->m_indexBuffers[level] = indices;
		if (indices != NULL && indices->Lock(0, 0, 1) == 1) {
			indices->FillGridStripIndices(water->m_data.m_columns >> level, ((water->m_data.m_rows - 1) >> level) + 1);
			indices->Unlock(1, 1);
		}
	}

	water->m_cells = (WaterCell*) AllocateHeapMemory(water->m_cellCount * sizeof(WaterCell));
	FillMemoryBlock(water->m_cells, 0, water->m_cellCount * sizeof(WaterCell));

	RendererAuxiliaryResourceRecord* material = (RendererAuxiliaryResourceRecord*) water->m_data.m_material;
	material->m_mode = material->m_modeFactor < 0.01f ? 0 : 1;
	water->m_material = g_displayRenderer->AcquireAuxiliaryResource(material, 1);

	void* storage = AllocateHeapMemory(sizeof(ModelPrimitiveTextureRecord));
	ModelPrimitiveTextureRecord* packet = storage != NULL ? new (storage) ModelPrimitiveTextureRecord() : NULL;
	water->m_packet = packet;
	water->m_environmentTexture = -1;
	water->m_texture = -1;

	water->m_vertices = DecompThiscall(&RendererDispatch()->m_createVertexBuffer, g_displayRenderer, 0xf, water->m_vertexCounts[0], 1, 1);
	DecompThiscallVoid(&VertexDispatch(water->m_vertices)->m_setBufferPolicy, water->m_vertices, 1);
	packet = water->m_packet;
	packet->m_vertexBuffer = water->m_vertices;
	packet->m_indexBuffer = water->m_indexBuffers[0];
	packet->m_primitiveCount = (LegoU16) (water->m_indexCounts[0] - 2);
	packet->m_vertexCount = (LegoU16) water->m_vertexCounts[0];
	water->m_texture = g_displayRenderer->CreateTextureResource(water->m_data.m_texturePath.m_data, 0, -1, 1, 1);
	packet->m_material = (LegoS16) water->m_material;

	RendererDefaultRecord* defaults = &((RendererDrawPacketView*) packet)->m_defaults;
	defaults->m_unk0x00 = 0;
	defaults->m_unk0x04 = 0;
	defaults->m_unk0x07 = 1;
	AddWaterTextureSlot(packet, 0, water->m_texture, 0, 3, 1);

	if (water->m_data.m_reflectivity < 0.05f) {
		water->m_data.m_environmentPath.m_data[0] = '\0';
	}
	if (water->m_data.m_environmentPath.m_data[0] != '\0') {
		water->m_environmentTexture =
			g_displayRenderer->CreateTextureResource(water->m_data.m_environmentPath.m_data, 9, water->m_texture, 1, 1);
		AddWaterTextureSlot(packet, 9, water->m_environmentTexture, 1, 0, 0x200);
		AddWaterTextureSlot(packet, 6, -1, 0, 0, 0x40);
	}
	else {
		water->m_data.m_reflectivity = 1.0f;
	}
	DecompThiscallVoid(&RendererDispatch()->m_prepareDrawPlan, g_displayRenderer, (RendererStagePlanRequest*) water->m_packet);

	for (LegoS32 index = 0; index < 0x100; index++) {
		LegoFloat value = (LegoFloat) ((index * index) >> 8) * water->m_data.m_reflectivity;
		water->m_alphaTable[index] = (LegoU8) RoundFloatToInt(value);
	}

	// Settle the waves with one second of updates.
	for (LegoS32 frame = 0; frame < g_simulationFrameRate; frame++) {
		water->m_needsUpdate = 1;
		DecompThiscall(&water->m_vtable->m_update, water, 0);
	}
}

// STUB: LEGORACERS2 0x004f75c0
void __fastcall RemoveWaterSheet(GameObject* p_object, void*)
{
	WaterSheet* water = (WaterSheet*) p_object;
	if ((water->m_flags & 1) == 0) {
		g_displayRenderer->ReleaseTextureResourceReference(water->m_environmentTexture, 1);
		g_displayRenderer->ReleaseTextureResourceReference(water->m_texture, 1);
		water->m_packet->m_indexBuffer = NULL;
		ModelPrimitiveTextureRecord* packet = water->m_packet;
		if (packet != NULL) {
			((RendererDrawPacketView*) packet)->ReleaseRendererDrawPacket();
			FreeHeapMemory(packet);
		}
		water->m_packet = NULL;
		g_displayRenderer->ReleaseAuxiliaryResource(water->m_material);
		if (water->m_cells != NULL) {
			FreeHeapMemory(water->m_cells);
		}
		water->m_cells = NULL;
		for (LegoS32 level = 3; level >= 0; level--) {
			if (water->m_indexBuffers[level] != NULL) {
				water->m_indexBuffers[level]->Release();
				water->m_indexBuffers[level] = NULL;
			}
		}
	}
	water->Remove();
}

// Retail 0x004f7690: pushes a 3 x 3 patch of cells down, two cells in from
// the short edge, at a random place along it.
// STUB: LEGORACERS2 0x004f7690
void WaterSheet::AddRipple()
{
	LegoU32 alongColumns;
	if (m_aspect > 2.0f) {
		alongColumns = 1;
	}
	else if (m_aspect < 0.5f) {
		alongColumns = 0;
	}
	else {
		GameIntegerRandom* stream = &GetGameRandomState()->m_integerStreams[1];
		stream->m_state = stream->m_multiplier * stream->m_state + stream->m_increment;
		alongColumns = stream->m_state;
	}

	GameFloatRandom* stream = &GetGameRandomState()->m_floatStreams[1];
	stream->m_frame = stream->m_multiplier * stream->m_frame + stream->m_increment;
	union {
		LegoU32 m_bits;
		LegoFloat m_float;
	} random;
	random.m_bits = (stream->m_mantissaMask & stream->m_frame) | stream->m_state;

	LegoS32 column;
	LegoS32 row;
	if ((alongColumns & 1) != 0) {
		column = RoundFloatToInt((random.m_float - 1.0f) * ((LegoFloat) m_data.m_columns - 3.1f) + 1.1f);
		row = 2;
	}
	else {
		column = 2;
		row = RoundFloatToInt((random.m_float - 1.0f) * ((LegoFloat) m_data.m_rows - 3.1f) + 1.1f);
	}

	for (LegoS32 patchRow = row - 1; patchRow <= row + 1; patchRow++) {
		for (LegoS32 patchColumn = column - 1; patchColumn <= column + 1; patchColumn++) {
			Cell(patchColumn, patchRow)->m_speed -= m_data.m_rippleStrength;
		}
	}
}

// Retail 0x004f7c90 (ret 0x18): one cell's speed update; the height is only
// summed here and moved after the whole grid is done.
// STUB: LEGORACERS2 0x004f7c90
void WaterSheet::UpdateCell(LegoS32 p_column, LegoS32 p_row, LegoS32 p_left, LegoS32 p_right, LegoS32 p_up, LegoS32 p_down)
{
	WaterCell* cell = Cell(p_column, p_row);
	LegoFloat neighbours =
		Cell(p_column, p_up)->m_height + Cell(p_column, p_down)->m_height + Cell(p_left, p_row)->m_height +
		Cell(p_right, p_row)->m_height;
	cell->m_speed = (neighbours * 0.25f - cell->m_height) * m_data.m_stiffness + cell->m_speed;
	cell->m_speed = cell->m_speed * m_data.m_damping;
	m_meanHeight = m_meanHeight + (cell->m_height + cell->m_speed);
}

// Retail 0x004f78b0 (slot +0x18; inside the inventory entry at 0x004f7690).
// Runs only when the water was seen since the last update, and not at the
// lowest texture qualities.
LegoU32 __fastcall UpdateWaterSheet(GameObject* p_object, void*, LegoU32)
{
	WaterSheet* water = (WaterSheet*) p_object;
	if (water->m_needsUpdate == 0) {
		return 0;
	}
	water->m_needsUpdate = 0;
	if (g_displayRenderer->m_unk0x4d0 <= 2) {
		return 0;
	}
	if (water->m_data.m_rippleInterval != 0) {
		water->m_rippleTimer++;
		if (water->m_rippleTimer >= water->m_data.m_rippleInterval) {
			water->m_rippleTimer = 0;
			water->AddRipple();
		}
	}

	water->m_meanHeight = 0.0f;
	LegoS32 columns = water->m_data.m_columns;
	LegoS32 rows = water->m_data.m_rows;
	for (LegoS32 row = 0; row < rows; row++) {
		LegoS32 up = row == 0 ? rows - 1 : row - 1;
		LegoS32 down = row == rows - 1 ? 0 : row + 1;
		for (LegoS32 column = 0; column < columns; column++) {
			LegoS32 left = column == 0 ? columns - 1 : column - 1;
			LegoS32 right = column == columns - 1 ? 0 : column + 1;
			water->UpdateCell(column, row, left, right, up, down);
		}
	}

	LegoS32 count = water->m_vertexCounts[0];
	water->m_meanHeight = water->m_meanHeight / (LegoFloat) count;
	WaterCell* cell = water->m_cells;
	for (; count > 0; count--, cell++) {
		cell->m_height = (cell->m_speed - water->m_meanHeight) + cell->m_height;
	}
	water->m_detail = -1;
	return 0;
}

// Retail 0x004f7d10: fills the vertex buffer for the current detail level.
// Each vertex takes its cell's height; its normal comes from the height
// differences to the next cell along each axis (wrapping), its alpha from
// the steepness through the alpha table, and its texture coordinates are
// nudged by the normal for a refraction look.
// STUB: LEGORACERS2 0x004f7d10
void WaterSheet::BuildVertices()
{
	LegoS32 level = m_detail;
	LegoS32 step = 1 << level;
	LegoS32 rowStride = m_data.m_columns << level;
	LegoS32 columns = m_data.m_columns >> level;
	LegoS32 rows = ((m_data.m_rows - 1) >> level) + 1;
	LegoFloat startX = m_sizeX * -0.5f;
	LegoFloat columnStep = 1.0f / (LegoFloat) (columns - 1);
	LegoFloat rowStep = 1.0f / (LegoFloat) (rows - 1);
	LegoFloat stepX = columnStep * m_sizeX;
	LegoFloat stepZ = rowStep * m_sizeZ;
	LegoFloat stepU = columnStep * m_data.m_textureSizeX;
	LegoFloat stepV = rowStep * m_data.m_textureSizeZ;

	const RendererVertexBufferDispatch* dispatch = VertexDispatch(m_vertices);
	if (DecompThiscall(&dispatch->m_lock, m_vertices, 0, rows * columns, 1, 0) != 1) {
		return;
	}
	LegoU32 stride = DecompThiscall(&dispatch->m_getStride, m_vertices);
	LegoU8* position = (LegoU8*) DecompThiscall(&dispatch->m_getPosition, m_vertices, 0);
	LegoU32 normalOffset = DecompThiscall(&dispatch->m_getNormalOffset, m_vertices);
	LegoU32 colorOffset = DecompThiscall(&dispatch->m_getColorOffset, m_vertices);
	LegoU32 textureOffset = DecompThiscall(&dispatch->m_getTextureOffset, m_vertices);

	RendererAuxiliaryResourceRecord* material = (RendererAuxiliaryResourceRecord*) m_data.m_material;
	LegoU8 red = (LegoU8) RoundFloatToInt((material->m_color1[0] > 1.0f ? 1.0f : material->m_color1[0]) * 255.0f);
	LegoU8 green = (LegoU8) RoundFloatToInt((material->m_color1[1] > 1.0f ? 1.0f : material->m_color1[1]) * 255.0f);
	LegoU8 blue = (LegoU8) RoundFloatToInt((material->m_color1[2] > 1.0f ? 1.0f : material->m_color1[2]) * 255.0f);

	LegoFloat z = m_sizeZ * -0.5f;
	LegoFloat v = 0.0f;
	LegoS32 rowStart = 0;
	LegoS32 nextRow = rowStride;
	do {
		LegoFloat x = startX;
		LegoFloat u = 0.0f;
		LegoS32 column = step;
		LegoFloat height = m_cells[rowStart].m_height;
		do {
			LegoFloat nextHeight = m_cells[rowStart + column].m_height;
			LegoFloat slopeX = height - nextHeight;
			LegoFloat slopeZ = height - m_cells[nextRow + column].m_height;
			LegoFloat length = 1.0f / (LegoFloat) sqrt(slopeZ * slopeZ + slopeX * slopeX + 1.0f);
			LegoFloat normalX = length * slopeX;
			LegoFloat normalY = length;
			LegoFloat normalZ = length * slopeZ;
			LegoU8 alpha = m_alphaTable[RoundFloatToInt(length * 255.0f)];

			LegoFloat* vertex = (LegoFloat*) position;
			vertex[0] = x;
			vertex[1] = height;
			vertex[2] = z;
			LegoFloat* normal = (LegoFloat*) (position + normalOffset);
			normal[0] = normalX;
			normal[1] = normalY;
			normal[2] = normalZ;
			*(LegoU32*) (position + colorOffset) = ((LegoU32) alpha << 24) | ((LegoU32) red << 16) | ((LegoU32) green << 8) | blue;
			LegoFloat* texture = (LegoFloat*) (position + textureOffset);
			texture[0] = normalX * -0.05f + u;
			texture[1] = normalZ * -0.05f + v;

			position += stride;
			x += stepX;
			u += stepU;
			height = nextHeight;
			column = (column + step) & m_columnMask;
		} while (column != step);

		z += stepZ;
		rowStart = nextRow;
		nextRow += rowStride;
		if (nextRow >= m_cellCount) {
			nextRow -= m_cellCount;
		}
		v += stepV;
	} while (rowStart != 0);

	DecompThiscallVoid(&dispatch->m_unlock, m_vertices, 1);
}

// Retail 0x004f8050 (slot +0x30; inside the inventory entry at 0x004f7d10).
// When the water is in view: marks it for the next update, picks the detail
// level from the camera distance in radii (under 2, 4, 8, else the
// coarsest), and either draws it now or queues it on the sorted list when its
// material is translucent.
void __fastcall DrawWaterSheet(GameObject* p_object, void*)
{
	WaterSheet* water = (WaterSheet*) p_object;
	void* camera = g_unk0x00679ef0;
	if (IsPointWithinGameObjectView((LegoU8*) camera + 0x270, NULL, &water->m_data.m_position, water->m_radius) != 1) {
		return;
	}
	water->m_needsUpdate = 1;
	Vector3 position = water->m_data.m_position;
	void* positionOwner = (LegoU8*) camera + 0x58;
	typedef const Vector3*(__fastcall * GetPosition)(void*, void*);
	const Vector3* cameraPosition = (*(GetPosition**) positionOwner)[5](positionOwner, NULL);
	LegoFloat dx = position.m_x - cameraPosition->m_x;
	LegoFloat dy = position.m_y - cameraPosition->m_y;
	LegoFloat dz = position.m_z - cameraPosition->m_z;
	LegoFloat distance = (LegoFloat) sqrt(dx * dx + dy * dy + dz * dz) / water->m_radius;

	LegoS32 level = 3;
	LegoFloat threshold = 2.0f;
	for (LegoS32 candidate = 0; candidate < 4; candidate++) {
		if (distance < threshold) {
			level = candidate;
			break;
		}
		threshold += threshold;
	}

	if (water->m_detail != level) {
		water->m_detail = level;
		water->BuildVertices();
		water->m_packet->m_primitiveCount = (LegoU16) (water->m_indexCounts[water->m_detail] - 2);
		water->m_packet->m_vertexCount = (LegoU16) water->m_vertexCounts[water->m_detail];
		water->m_packet->m_indexBuffer = water->m_indexBuffers[water->m_detail];
	}

	RendererAuxiliaryResourceRecord* material = (RendererAuxiliaryResourceRecord*) water->m_data.m_material;
	if (material->m_mode == 0) {
		DecompThiscallVoid(&water->m_vtable->m_action0x34, water, 0);
		return;
	}
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
	LegoS32 sortKey = (LegoS32) ((queue->m_bucketCount - 1) << queue->m_bucketShift);
	(*(const Insert*) queue->m_vtable)(queue, NULL, 5, 0, (LegoU32) water, sortKey);
}

// Retail 0x004f81d0 (slot +0x34; also called back by the sorted draw list).
void __fastcall RenderWaterSheet(GameObject* p_object, void*, LegoU32)
{
	WaterSheet* water = (WaterSheet*) p_object;
	LegoU32 lights[4] = {0xffffffff, 0, 0, 0};
	const RendererMainDispatch* dispatch = RendererDispatch();
	dispatch->m_setWorldQuaternion(g_displayRenderer, NULL, (const Quaternion*) water->m_data.m_rotation, &water->m_data.m_position);
	dispatch->m_selectLights(g_displayRenderer, NULL, &water->m_data.m_position, water->m_radius, 0, lights);
	dispatch->m_setStageBlend(g_displayRenderer, NULL, 1.0f - water->m_data.m_reflectivity);
	dispatch->m_drawRendererPacket(g_displayRenderer, NULL, (RendererDrawPacketView*) water->m_packet);
}

static const LegoChar* __fastcall GetWaterSheetFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004f8290 (inside the inventory entry at 0x004f8270).
static GameObject* __fastcall ConstructWaterSheet(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(WaterSheet));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) WaterSheet((WaterSheetTemplate*) p_template);
}

// Retail 0x0049a730 (mov eax, 2; ret).
static LegoU32 __fastcall GetWaterSheetFactoryCategory(GameObjectFactoryEntry*, void*)
{
	return 2;
}

// Retail 0x004f82c0 converts older saved records (editor path); not called
// by the game's loader.
static LegoU32 __fastcall ConvertWaterSheetRecord(GameObjectFactoryEntry*, void*, LegoU32, LegoU32, LegoU32, LegoU32)
{
	ReportUnfinishedFunction(0x004f82c0);
}

// GLOBAL: LEGORACERS2 0x00537148
static const GameObjectFactoryDispatch g_waterSheetFactoryDispatch = {
	&GetWaterSheetFactoryClassName,
	&ConstructWaterSheet,
	&GetWaterSheetFactoryCategory,
	&ConvertWaterSheetRecord
};

struct WaterSheetFactoryRegistration : GameObjectFactoryEntry {
	WaterSheetFactoryRegistration() : GameObjectFactoryEntry("cWaterSheet") { m_vtable = &g_waterSheetFactoryDispatch; }
};

// Registered by the static initializer at 0x004f8270.
// GLOBAL: LEGORACERS2 0x006e4eb0
static WaterSheetFactoryRegistration g_waterSheetFactoryRegistration;
