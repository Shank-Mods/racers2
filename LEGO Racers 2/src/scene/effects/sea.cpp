#include "core/strings/charbuffer128.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "math/matrix3.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "physics/dynamics/physicallifecycle.h"
#include "physics/timing/simulationtiming.h"
#include "render/buffers/rendererbuffer.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/draw/rendererdrawpacketview.h"
#include "render/models/modelresource.h"
#include "render/resources/rendererrecords.h"
#include "render/terrain/rendererterrain.h"
#include "scene/terrain/terrain.h"

#include <math.h>
#include <new.h>
#include <string.h>

GameObject* __cdecl FindGameObjectByName(const LegoChar* p_name, LegoU32 p_unused, const LegoU32* p_typeMask);

// The sea around a terrain ("cSea", type 9; PS2 Sea). At setup the sea finds
// its terrain by name and covers it with square patches, each the size of a
// 2 x 2 block of terrain tiles:
//  - kind 0, one per block whose bounds reach below the top of the waves,
//    drawn as a fine grid (9 x 9 vertices, 3 x 3 at the lowest detail).
//    Blocks with a corner of shallow water fade the vertex alpha with the
//    water depth over the terrain's height samples (flag 0x10); blocks that
//    the terrain may hide are tested against the terrain's visibility data
//    when drawn (flag 0x20);
//  - kind 1, a two-block ring around the terrain, drawn 3 x 3;
//  - kind 2, a horizon strip of m_horizonSize around that ring, 3 x 3, its
//    vertex alpha interpolated from the four corner alphas (opaque inside,
//    clear at the outer edge).
// The patches are batched into one vertex and index buffer (triangle strips
// joined by repeated indices) drawn in the terrain's frame. The water bobs
// with a sine of a phase that the update advances, and its texture drifts.

struct SeaTemplate {
	GameObjectTemplate m_base;      // 0x000
	CharBuffer24 m_terrainName;     // 0x034
	CharBuffer128 m_texturePath;    // 0x04c
	CharBuffer128 m_environmentPath; // 0x0cc, optional
	LegoFloat m_seaLevel;           // 0x14c, in the terrain's frame
	LegoFloat m_waveHeight;         // 0x150
	LegoFloat m_horizonSize;        // 0x154
	LegoU8 m_color[4];              // 0x158, R, G, B, A (the alpha is replaced)
};
DECOMP_SIZE_ASSERT(SeaTemplate, 0x15c);

// One grid shape: vertex and index counts of one patch.
struct SeaGrid {
	LegoS32 m_columns;      // 0x00
	LegoS32 m_rows;         // 0x04
	LegoS32 m_vertexCount;  // 0x08
	LegoS32 m_indexCount;   // 0x0c
	LegoFloat m_columnStep; // 0x10, 1 / (columns - 1)
	LegoFloat m_rowStep;    // 0x14, 1 / (rows - 1)
};
DECOMP_SIZE_ASSERT(SeaGrid, 0x18);

struct SeaPatch {
	LegoFloat m_x;     // 0x00, corner, in the terrain's frame
	LegoFloat m_z;     // 0x04
	LegoFloat m_sizeX; // 0x08
	LegoFloat m_sizeZ; // 0x0c
	LegoFloat m_u;     // 0x10, texture coordinate of the corner, wrapped
	LegoFloat m_v;     // 0x14
	LegoS8 m_column;   // 0x18, terrain tile of a kind 0 patch; -1 for the others
	LegoS8 m_row;      // 0x19
	LegoS8 m_kind;     // 0x1a, 0 fine, 1 coarse, 2 horizon
	LegoU8 m_flags;    // 0x1b, 0x10 shallows (kind 0) or horizon corner, 0x20 test visibility; low bits name the side
	LegoU8 m_alpha[4]; // 0x1c, horizon corner alphas
};
DECOMP_SIZE_ASSERT(SeaPatch, 0x20);

// A terrain tile as the sea reads it (TerrainTile, 0x120 bytes).
struct SeaTerrainTile {
	undefined m_unk0x00[0x10];          // 0x00
	LegoFloat m_corners[8][4];          // 0x10, bounding box corners (x, y, z, unused); 0 is the minimum, 6 the maximum
	undefined m_unk0x90[0xd0 - 0x90];   // 0x90
	LegoU8* m_heights;                  // 0xd0, eight-byte height samples (a 16-bit height first)
	LegoS16 m_heightStride;             // 0xd4, samples per row
	undefined m_unk0xd6[0x120 - 0xd6];  // 0xd6
};
DECOMP_SIZE_ASSERT(SeaTerrainTile, 0x120);

struct Sea : GameObject {
	Sea(SeaTemplate* p_template);

	SeaTemplate m_data;                  // 0x058
	SeaPatch* m_patches;                 // 0x1b4
	LegoU32 m_unk0x1b8;                  // 0x1b8
	ModelPrimitiveTextureRecord* m_packet; // 0x1bc
	RendererVertexBuffer* m_vertices;    // 0x1c0
	RendererIndexBuffer* m_indices;      // 0x1c4
	LegoS32 m_patchCount;                // 0x1c8
	LegoS32 m_waterPatchCount;           // 0x1cc, kind 0
	LegoS32 m_ringPatchCount;            // 0x1d0, kind 1
	LegoS32 m_horizonPatchCount;         // 0x1d4, kind 2
	LegoS32 m_material;                  // 0x1d8
	LegoS32 m_texture;                   // 0x1dc
	LegoS32 m_environmentTexture;        // 0x1e0
	SeaGrid m_coarseGrid;                // 0x1e4
	SeaGrid m_fineGrid;                  // 0x1fc
	LegoS32 m_vertexCount;               // 0x214, in the current batch
	LegoS32 m_vertexCapacity;            // 0x218
	LegoS32 m_indexCount;                // 0x21c, in the current batch
	LegoS32 m_indexCapacity;             // 0x220
	LegoFloat m_textureScale;            // 0x224, 1 / 64
	LegoFloat m_heightScale;             // 0x228, the terrain's height sample scale
	LegoFloat m_phase;                   // 0x22c, radians
	LegoFloat m_waveOffset;              // 0x230
	LegoFloat m_shallowDepth;            // 0x234, 2.0
	LegoFloat m_uOffset;                 // 0x238
	LegoFloat m_vOffset;                 // 0x23c
	LegoU32 m_color;                     // 0x240, device colour; the alpha byte is set per vertex
	LegoU16* m_indexCursor;              // 0x244
	Terrain* m_terrain;                  // 0x248
	LegoU32 m_fadeShallows;              // 0x24c, 0 at the lowest detail
	LegoU32 m_colorOffset;               // 0x250, from the vertex position
	LegoU32 m_textureOffset;             // 0x254, from the vertex position
	LegoU32 m_stride;                    // 0x258
	LegoU8* m_vertexCursor;              // 0x25c, at the position of the next vertex

	void CreateGrids();
	void Flush();
	void DrawPatch(const SeaPatch* p_patch);

	void SetAlpha(LegoU8 p_alpha) { ((LegoU8*) &m_color)[3] = p_alpha; }
	void WriteVertex(LegoFloat p_x, LegoFloat p_y, LegoFloat p_z, LegoFloat p_u, LegoFloat p_v)
	{
		LegoFloat* position = (LegoFloat*) m_vertexCursor;
		position[0] = p_x;
		position[1] = p_y;
		position[2] = p_z;
		*(LegoU32*) (m_vertexCursor + m_colorOffset) = m_color;
		LegoFloat* texture = (LegoFloat*) (m_vertexCursor + m_textureOffset);
		texture[0] = p_u;
		texture[1] = p_v;
		m_vertexCursor += m_stride;
	}
};
DECOMP_SIZE_ASSERT(Sea, 0x260);
DECOMP_STATIC_ASSERT(offsetof(Sea, m_patches) == 0x1b4);
DECOMP_STATIC_ASSERT(offsetof(Sea, m_coarseGrid) == 0x1e4);
DECOMP_STATIC_ASSERT(offsetof(Sea, m_vertexCount) == 0x214);
DECOMP_STATIC_ASSERT(offsetof(Sea, m_color) == 0x240);
DECOMP_STATIC_ASSERT(offsetof(Sea, m_terrain) == 0x248);

void __fastcall InitializeSea(GameObject* p_object, void*);
LegoU32 __fastcall UpdateSea(GameObject* p_object, void*, LegoU32);
void __fastcall RemoveSea(GameObject* p_object, void*);
void __fastcall DrawSea(GameObject* p_object, void*);
void __fastcall RenderSea(GameObject* p_object, void*, LegoU32);

// Retail table 0x005372b0.
static const GameObjectDispatchView g_seaDispatch = {
	&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeSea,
	&GameObjectBaseZero,
	&UpdateSea,
	&RemoveSea,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&DrawSea,
	&RenderSea,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

// Retail converts through the x87 FPU in its current rounding mode.
static LegoS32 RoundSeaValue(LegoFloat p_value)
{
	LegoS32 result;
	__asm {
		fld p_value
		fistp result
	}
	return result;
}

static const RendererMainDispatch* SeaRenderer()
{
	return (const RendererMainDispatch*) g_displayRenderer->m_vtable;
}

static const RendererVertexBufferDispatch* SeaVertexDispatch(RendererVertexBuffer* p_buffer)
{
	return (const RendererVertexBufferDispatch*) p_buffer->m_vtable;
}

// Retail 0x004ca850 (PS2 Terrain2::GetGridInfo), not recovered on its own.
static const SeaTerrainTile* GetSeaTerrainTile(const Terrain* p_terrain, LegoS32 p_column, LegoS32 p_row)
{
	return (const SeaTerrainTile*) p_terrain->m_tiles + (p_column * p_terrain->m_tileRows + p_row);
}

// The terrain object's own transform (its +0x58 member) and its lifecycle.
static const Vector3* GetSeaTerrainPosition(Terrain* p_terrain)
{
	PhysicalLifecycleState* transform = (PhysicalLifecycleState*) ((LegoU8*) p_terrain + 0x58);
	const LifecycleTransformDispatch* dispatch = *(const LifecycleTransformDispatch**) transform;
	return DecompThiscall(&dispatch->m_position, transform);
}

static const Matrix3* GetSeaTerrainRotation(Terrain* p_terrain)
{
	PhysicalLifecycleState* lifecycle = *(PhysicalLifecycleState**) ((LegoU8*) p_terrain + 0x54);
	const LifecycleTransformDispatch* dispatch = *(const LifecycleTransformDispatch**) lifecycle;
	return DecompThiscall(&dispatch->m_rotation, lifecycle);
}

static TerrainVisibilityContext* GetSeaTerrainVisibility(Terrain* p_terrain)
{
	return *(TerrainVisibilityContext**) ((LegoU8*) p_terrain + 0x4a84);
}

// Retail 0x004d5da0 (ret 8): the eight corners of a visibility node's box,
// a centre (+0x00) and half extents (+0x10), with p_raise added to the top.
static void GetSeaVisibilityNodeCorners(const LegoFloat* p_node, Vector3* p_corners, LegoFloat p_raise)
{
	LegoFloat minimumX = p_node[0] - p_node[4];
	LegoFloat minimumY = p_node[1] - p_node[5];
	LegoFloat minimumZ = p_node[2] - p_node[6];
	LegoFloat maximumX = p_node[4] + p_node[0];
	LegoFloat maximumY = p_node[1] + p_node[5] + p_raise;
	LegoFloat maximumZ = p_node[2] + p_node[6];
	LegoS32 index;
	for (index = 0; index < 8; index++) {
		p_corners[index].m_x = (index & 1) != 0 ? maximumX : minimumX;
		p_corners[index].m_y = (index & 4) != 0 ? maximumY : minimumY;
		p_corners[index].m_z = (index & 2) != 0 ? minimumZ : maximumZ;
	}
}

// Retail 0x004d5c30 (ret 0xc): the corners of the level-0 visibility node
// over a terrain tile, turned and moved into the world.
static void GetSeaVisibilityCellCorners(TerrainVisibilityContext* p_context, LegoS32 p_column, LegoS32 p_row, Vector3* p_corners)
{
	LegoU8* context = (LegoU8*) p_context;
	LegoS32 shift = *(LegoS32*) (context + 0xf4);
	LegoS32 index = ((p_row >> shift) << *(LegoS32*) (context + 0xa8)) + (p_column >> shift);
	const LegoFloat* node = (const LegoFloat*) (*(LegoU8**) (context + 0x68) + index * 0x20);
	GetSeaVisibilityNodeCorners(node, p_corners, *(LegoFloat*) (context + 0xcc));
	const LegoFloat* orientation = (const LegoFloat*) (context + 0x34);
	const LegoFloat* origin = (const LegoFloat*) (context + 0x10);
	for (LegoS32 corner = 0; corner < 8; corner++) {
		Matrix3 matrix;
		matrix.FUN_004a4d30(orientation);
		p_corners[corner].FUN_004a4e00(&matrix);
		p_corners[corner].m_x += origin[0];
		p_corners[corner].m_y += origin[1];
		p_corners[corner].m_z += origin[2];
	}
}

static void AddSeaTextureSlot(ModelPrimitiveTextureRecord* p_packet, LegoU32 p_kind, LegoS32 p_texture, LegoU32 p_stageFlag)
{
	RendererDefaultRecord* defaults = &((RendererDrawPacketView*) p_packet)->m_defaults;
	LegoS16 count = (LegoS16) defaults->m_unk0x04;
	if (count < 4) {
		defaults->m_unk0x04 = count + 1;
		RendererDefaultSlot* slot = &defaults->m_slots[count];
		slot->m_value = p_kind;
		slot->m_mask = (LegoU16) p_texture;
		slot->m_kind = 0;
		slot->m_flags = 3;
		defaults->m_unk0x00 |= p_stageFlag;
	}
}

static SeaPatch* AddSeaEdgePatch(SeaPatch* p_patch, LegoFloat p_x, LegoFloat p_z, LegoFloat p_sizeX, LegoFloat p_sizeZ, LegoU8 p_flags)
{
	p_patch->m_x = p_x;
	p_patch->m_z = p_z;
	p_patch->m_sizeX = p_sizeX;
	p_patch->m_sizeZ = p_sizeZ;
	p_patch->m_column = -1;
	p_patch->m_kind = 1;
	p_patch->m_flags = p_flags;
	return p_patch + 1;
}

static SeaPatch* AddSeaHorizonPatch(
	SeaPatch* p_patch,
	LegoFloat p_x,
	LegoFloat p_z,
	LegoFloat p_sizeX,
	LegoFloat p_sizeZ,
	LegoU8 p_flags,
	LegoU8 p_alpha0,
	LegoU8 p_alpha1,
	LegoU8 p_alpha2,
	LegoU8 p_alpha3
)
{
	p_patch->m_x = p_x;
	p_patch->m_z = p_z;
	p_patch->m_sizeX = p_sizeX;
	p_patch->m_sizeZ = p_sizeZ;
	p_patch->m_column = -1;
	p_patch->m_kind = 2;
	p_patch->m_flags = p_flags;
	p_patch->m_alpha[0] = p_alpha0;
	p_patch->m_alpha[1] = p_alpha1;
	p_patch->m_alpha[2] = p_alpha2;
	p_patch->m_alpha[3] = p_alpha3;
	return p_patch + 1;
}

// Retail first default-constructs the copy of the record (flags 0, "NoName",
// empty paths), then overwrites all of it.
// STUB: LEGORACERS2 0x004fdd30
Sea::Sea(SeaTemplate* p_template) : GameObject(0x900, &p_template->m_base, NULL)
{
	m_vtable = &g_seaDispatch;
	memcpy(&m_data, p_template, sizeof(m_data));
	m_patches = NULL;
	m_unk0x1b8 = 0;
	m_packet = NULL;
	m_terrain = NULL;
}

// Retail 0x004fde10 (slot +0x10; inside the inventory entry at 0x004fdd30).
// Sizes the two grids from the detail setting, builds the patches, loads the
// material and textures and creates the batch buffers, then runs one update.
void __fastcall InitializeSea(GameObject* p_object, void*)
{
	Sea* sea = (Sea*) p_object;
	sea->Initialize();
	sea->m_phase = 0.0f;
	sea->m_shallowDepth = 2.0f;
	LegoU8* color = (LegoU8*) &sea->m_color;
	color[2] = sea->m_data.m_color[0];
	color[1] = sea->m_data.m_color[1];
	color[0] = sea->m_data.m_color[2];
	color[3] = sea->m_data.m_color[3];
	color[3] = 0xff;
	sea->m_fadeShallows = 1;
	sea->m_coarseGrid.m_columns = 3;
	sea->m_coarseGrid.m_rows = 3;
	if (g_displayRenderer->m_unk0x4d0 <= 2) {
		sea->m_fineGrid.m_columns = 3;
		sea->m_fineGrid.m_rows = 3;
		sea->m_fadeShallows = 0;
	}
	else {
		sea->m_fineGrid.m_columns = 9;
		sea->m_fineGrid.m_rows = 9;
	}
	sea->m_coarseGrid.m_vertexCount = 9;
	sea->m_coarseGrid.m_indexCount = 14;
	sea->m_coarseGrid.m_columnStep = 0.5f;
	sea->m_coarseGrid.m_rowStep = 0.5f;
	LegoS32 columns = sea->m_fineGrid.m_columns;
	LegoS32 rows = sea->m_fineGrid.m_rows;
	sea->m_fineGrid.m_vertexCount = columns * rows;
	sea->m_fineGrid.m_indexCount = (columns * 2 + 1) * (rows - 1);
	sea->m_fineGrid.m_columnStep = 1.0f / (LegoFloat) (columns - 1);
	sea->m_fineGrid.m_rowStep = 1.0f / (LegoFloat) (rows - 1);
	sea->m_vertexCount = 0;
	sea->m_vertexCapacity = sea->m_fineGrid.m_vertexCount << 4;
	sea->m_indexCount = 0;
	sea->m_indexCapacity = sea->m_fineGrid.m_indexCount << 4;
	sea->m_textureScale = 0.015625f;
	sea->CreateGrids();

	// Retail fills the record in line: black colours, power 0, mode 1, no
	// path and no callback; the mode factor is left unset.
	RendererAuxiliaryResourceRecord material;
	memset(&material, 0, sizeof(material));
	material.m_mode = 1;
	sea->m_material = g_displayRenderer->AcquireAuxiliaryResource(&material, 1);
	sea->m_environmentTexture = -1;
	sea->m_texture = -1;
	sea->m_texture = g_displayRenderer->CreateTextureResource(sea->m_data.m_texturePath.m_data, 0, -1, 1, 1);
	if (sea->m_data.m_environmentPath.m_data[0] != '\0') {
		sea->m_environmentTexture =
			g_displayRenderer->CreateTextureResource(sea->m_data.m_environmentPath.m_data, 4, sea->m_texture, 1, 1);
	}

	void* storage = AllocateHeapMemory(sizeof(ModelPrimitiveTextureRecord));
	sea->m_packet = storage != NULL ? new (storage) ModelPrimitiveTextureRecord() : NULL;
	ModelPrimitiveTextureRecord* packet = sea->m_packet;
	packet->m_material = (LegoS16) sea->m_material;
	sea->m_packet->m_primitiveCount = 0;
	sea->m_packet->m_vertexCount = 0;
	sea->m_packet->m_vertexBuffer =
		DecompThiscall(&SeaRenderer()->m_createVertexBuffer, g_displayRenderer, 0xd, sea->m_vertexCapacity, 1, 1);
	sea->m_packet->m_indexBuffer = DecompThiscall(&SeaRenderer()->m_createIndexBuffer, g_displayRenderer, 1, sea->m_indexCapacity);
	RendererDefaultRecord* defaults = &((RendererDrawPacketView*) sea->m_packet)->m_defaults;
	defaults->m_unk0x00 = 0;
	defaults->m_unk0x04 = 0;
	defaults->m_unk0x07 = 1;
	AddSeaTextureSlot(sea->m_packet, 0, sea->m_texture, 1);
	if (sea->m_environmentTexture != -1) {
		AddSeaTextureSlot(sea->m_packet, 4, sea->m_environmentTexture, 0x10);
	}
	sea->m_packet->m_flags |= 0x40;
	DecompThiscallVoid(&SeaRenderer()->m_prepareDrawPlan, g_displayRenderer, (RendererStagePlanRequest*) sea->m_packet);

	sea->m_vertices = sea->m_packet->m_vertexBuffer;
	sea->m_indices = sea->m_packet->m_indexBuffer;
	RendererVertexBuffer* vertices = sea->m_vertices;
	const RendererVertexBufferDispatch* dispatch = SeaVertexDispatch(vertices);
	sea->m_colorOffset =
		DecompThiscall(&dispatch->m_getColorOffset, vertices) - DecompThiscall(&dispatch->m_getPositionOffset, vertices);
	sea->m_textureOffset =
		DecompThiscall(&dispatch->m_getTextureOffset, vertices) - DecompThiscall(&dispatch->m_getPositionOffset, vertices);
	sea->m_stride = DecompThiscall(&dispatch->m_getStride, vertices);

	// Converts the colour to the buffer's format by writing and reading it back.
	if (DecompThiscall(&dispatch->m_lock, vertices, 0, 1, 0, 0) == 1) {
		DecompThiscallVoid(&dispatch->m_setCursor, vertices, 0);
		DecompThiscallVoid(&dispatch->m_setCurrentColor, vertices, &sea->m_color);
		sea->m_color = *DecompThiscall(&dispatch->m_getCurrentColor, vertices);
		DecompThiscallVoid(&dispatch->m_unlock, vertices, 0);
	}
	sea->m_vtable->m_update(sea, NULL, 0);
}

// PS2 Sea::ShutDownObject.
// STUB: LEGORACERS2 0x004fe320
void __fastcall RemoveSea(GameObject* p_object, void*)
{
	Sea* sea = (Sea*) p_object;
	ModelPrimitiveTextureRecord* packet = sea->m_packet;
	if (packet != NULL) {
		ReleaseRendererDrawPacket((RendererDrawPacketView*) packet, NULL);
		FreeHeapMemory(packet);
		sea->m_packet = NULL;
	}
	g_displayRenderer->ReleaseTextureResourceReference(sea->m_environmentTexture, 1);
	g_displayRenderer->ReleaseTextureResourceReference(sea->m_texture, 1);
	g_displayRenderer->ReleaseAuxiliaryResource(sea->m_material);
	if (sea->m_patches != NULL) {
		FreeHeapMemory(sea->m_patches);
		sea->m_patches = NULL;
	}
	sea->Remove();
}

// Retail 0x004fe3b0 (slot +0x18; inside the inventory entry at 0x004fe320).
// Advances the wave phase (0.02 radians per frame at the base rate).
LegoU32 __fastcall UpdateSea(GameObject* p_object, void*, LegoU32)
{
	Sea* sea = (Sea*) p_object;
	sea->m_phase = g_simulationFrameRateScale * 0.02f + sea->m_phase;
	LegoFloat turn = 3.14159274f + 3.14159274f;
	if (sea->m_phase > turn) {
		sea->m_phase = sea->m_phase - turn;
	}
	sea->m_waveOffset = (LegoFloat) sin(sea->m_phase) * sea->m_data.m_waveHeight;
	sea->m_uOffset = (LegoFloat) sin(sea->m_phase) * 0.075f;
	sea->m_vOffset = (LegoFloat) sin(sea->m_phase + 1.0f) * 0.15f;
	return 0;
}

// Queues the sea on the sorted draw list (kind 5) once it has a terrain.
// STUB: LEGORACERS2 0x004fe440
void __fastcall DrawSea(GameObject* p_object, void*)
{
	Sea* sea = (Sea*) p_object;
	if (sea->m_terrain == NULL) {
		return;
	}
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	LegoS32 sortKey = (LegoS32) ((queue->m_bucketCount - 3) << queue->m_bucketShift);
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
	DecompThiscallVoid((const Insert*) queue->m_vtable, queue, 5, 0, (LegoU32) sea, sortKey);
}

// Retail 0x004fe480 (slot +0x34, the sorted draw list's callback; inside the
// inventory entry at 0x004fe440). Fills the buffers patch by patch, skipping
// marked patches whose four terrain cells are all hidden, and draws the rest.
void __fastcall RenderSea(GameObject* p_object, void*, LegoU32)
{
	Sea* sea = (Sea*) p_object;
	TerrainVisibilityContext* visibility = GetSeaTerrainVisibility(sea->m_terrain);
	sea->m_vertexCount = 0;
	sea->m_indexCount = 0;
	RendererVertexBuffer* vertices = sea->m_vertices;
	DecompThiscallVoid(&SeaVertexDispatch(vertices)->m_setBufferPolicy, vertices, 1);
	sea->m_indices->SetBufferPolicy(1);
	vertices = sea->m_vertices;
	DecompThiscall(&SeaVertexDispatch(vertices)->m_lock, vertices, 0, 0, 1, 0);
	sea->m_indices->Lock(0, 0, 1);
	vertices = sea->m_vertices;
	const RendererVertexBufferDispatch* dispatch = SeaVertexDispatch(vertices);
	LegoU8* first = DecompThiscall(&dispatch->m_getVertex, vertices, 0);
	sea->m_vertexCursor = first + DecompThiscall(&dispatch->m_getPositionOffset, vertices);
	sea->m_indexCursor = (LegoU16*) sea->m_indices->m_data;

	const SeaPatch* patch = sea->m_patches;
	LegoS32 index;
	if (visibility != NULL) {
		for (index = 0; index < sea->m_patchCount; index++, patch++) {
			if ((patch->m_flags & 0x20) != 0) {
				LegoU32 state = 0xffffffff;
				for (LegoS32 cell = 0; cell < 4; cell++) {
					state &= visibility->GetCellState((cell & 1) + patch->m_column, (cell >> 1) + patch->m_row);
				}
				if ((state & 6) != 0) {
					continue;
				}
			}
			sea->DrawPatch(patch);
		}
	}
	else {
		for (index = 0; index < sea->m_patchCount; index++, patch++) {
			sea->DrawPatch(patch);
		}
	}

	sea->Flush();
	sea->m_indices->Unlock(1, 0);
	vertices = sea->m_vertices;
	DecompThiscallVoid(&SeaVertexDispatch(vertices)->m_unlock, vertices, 1);
	sea->m_indices->SetBufferPolicy(0);
	vertices = sea->m_vertices;
	DecompThiscallVoid(&SeaVertexDispatch(vertices)->m_setBufferPolicy, vertices, 0);
}

// Draws the batch so far (when it has indices) in the terrain's frame and
// starts a new one.
// STUB: LEGORACERS2 0x004fe600
void Sea::Flush()
{
	RendererVertexBuffer* vertices;
	if (m_indexCount > 0) {
		m_indices->Unlock(1, 0);
		vertices = m_vertices;
		DecompThiscallVoid(&SeaVertexDispatch(vertices)->m_unlock, vertices, 1);
		m_packet->m_vertexCount = (LegoU16) m_vertexCount;
		m_packet->m_primitiveCount = (LegoU16) (m_indexCount - 3);
		const Matrix3* rotation = GetSeaTerrainRotation(m_terrain);
		const Vector3* position = GetSeaTerrainPosition(m_terrain);
		DecompThiscallVoid(&SeaRenderer()->m_setWorldMatrix, g_displayRenderer, rotation, position);
		DecompThiscallVoid(&SeaRenderer()->m_drawRendererPacket, g_displayRenderer, (RendererDrawPacketView*) m_packet);
		vertices = m_vertices;
		DecompThiscall(&SeaVertexDispatch(vertices)->m_lock, vertices, 0, 0, 1, 0);
		m_indices->Lock(0, 0, 1);
	}
	vertices = m_vertices;
	m_vertexCount = 0;
	m_indexCount = 0;
	const RendererVertexBufferDispatch* dispatch = SeaVertexDispatch(vertices);
	LegoU8* first = DecompThiscall(&dispatch->m_getVertex, vertices, 0);
	m_vertexCursor = first + DecompThiscall(&dispatch->m_getPositionOffset, vertices);
	m_indexCursor = (LegoU16*) m_indices->m_data;
}

// Adds one patch to the batch (flushing first when it would not fit): its
// grid of vertices at the current water height, then a triangle strip over
// them, joined to the batch so far by two repeated indices.
// STUB: LEGORACERS2 0x004fe700
void Sea::DrawPatch(const SeaPatch* p_patch)
{
	LegoS32 kind = p_patch->m_kind;
	const SeaGrid* grid = kind == 0 ? &m_fineGrid : &m_coarseGrid;
	if (m_vertexCount + grid->m_vertexCount > m_vertexCapacity || m_indexCount + grid->m_indexCount + 2 > m_indexCapacity) {
		Flush();
	}
	LegoFloat height = m_waveOffset + m_data.m_seaLevel;
	LegoS32 vertexCount = grid->m_vertexCount;
	LegoS32 indexCount = grid->m_indexCount;
	LegoFloat z = p_patch->m_z;
	LegoFloat stepX = p_patch->m_sizeX * grid->m_columnStep;
	LegoFloat stepZ = p_patch->m_sizeZ * grid->m_rowStep;
	LegoS32 columns = grid->m_columns;
	LegoFloat startU = p_patch->m_u + m_uOffset;
	LegoFloat v = p_patch->m_v + m_vOffset;
	LegoFloat stepU = stepX * m_textureScale;
	LegoFloat stepV = stepZ * m_textureScale;
	LegoFloat x;
	LegoFloat u;
	LegoS32 row;
	LegoS32 column;

	if (kind >= 2) {
		// Horizon: the alpha runs between the corner alphas in 16.16 fixed point.
		LegoS32 left = p_patch->m_alpha[0] << 16;
		LegoS32 right = p_patch->m_alpha[1] << 16;
		LegoS32 leftStep = RoundSeaValue((LegoFloat) ((p_patch->m_alpha[2] - p_patch->m_alpha[0]) << 16) * grid->m_rowStep);
		LegoS32 rightStep = RoundSeaValue((LegoFloat) ((p_patch->m_alpha[3] - p_patch->m_alpha[1]) << 16) * grid->m_rowStep);
		for (row = 0; row < grid->m_rows; row++) {
			x = p_patch->m_x;
			u = startU;
			LegoS32 alpha = left;
			LegoS32 alphaStep = RoundSeaValue((LegoFloat) (right - left) * grid->m_columnStep);
			for (column = 0; column < columns; column++) {
				SetAlpha((LegoU8) (alpha >> 16));
				WriteVertex(x, height, z, u, v);
				x += stepX;
				u += stepU;
				alpha += alphaStep;
			}
			z += stepZ;
			left += leftStep;
			right += rightStep;
			v += stepV;
		}
	}
	else if ((p_patch->m_flags & 0x10) != 0) {
		// Shallows: one vertex per terrain height sample of the 2 x 2 tiles;
		// the alpha runs from 0x40 on dry land to 0xff at m_shallowDepth.
		LegoS32 tileColumn = p_patch->m_column;
		LegoS32 tileRow = p_patch->m_row;
		LegoS32 sampleColumns = columns >> 1;
		LegoS32 sampleRows = grid->m_rows >> 1;
		LegoS32 stride = GetSeaTerrainTile(m_terrain, 0, 0)->m_heightStride;
		for (LegoS32 tile = 0; tile < 2; tile++, tileRow++, sampleRows++) {
			const LegoU8* heights[2];
			heights[0] = GetSeaTerrainTile(m_terrain, tileColumn, tileRow)->m_heights;
			heights[1] = GetSeaTerrainTile(m_terrain, tileColumn + 1, tileRow)->m_heights;
			LegoS32 offset = 0;
			for (row = 0; row < sampleRows; row++) {
				x = p_patch->m_x;
				u = startU;
				LegoS32 count = sampleColumns;
				for (LegoS32 side = 0; side < 2; side++, count++) {
					const LegoU8* sample = heights[side] + offset;
					for (column = 0; column < count; column++, sample += 8) {
						LegoFloat depth = height - (LegoFloat) (LegoS32) * (const LegoU16*) sample * m_heightScale;
						if ((*(LegoU32*) &depth & 0x80000000) != 0) {
							SetAlpha(0x40);
						}
						else if (depth > m_shallowDepth) {
							SetAlpha(0xff);
						}
						else {
							SetAlpha((LegoU8) (RoundSeaValue(depth * 95.0f) + 0x40));
						}
						WriteVertex(x, height, z, u, v);
						x += stepX;
						u += stepU;
					}
				}
				z += stepZ;
				offset += stride * 8;
				v += stepV;
			}
		}
	}
	else {
		SetAlpha(0xff);
		for (row = 0; row < grid->m_rows; row++) {
			x = p_patch->m_x;
			u = startU;
			for (column = 0; column < columns; column++) {
				WriteVertex(x, height, z, u, v);
				x += stepX;
				u += stepU;
			}
			z += stepZ;
			v += stepV;
		}
	}

	LegoU16 top = (LegoU16) m_vertexCount;
	LegoU16 bottom = (LegoU16) (columns + top);
	if (m_indexCount != 0) {
		m_indexCursor[0] = m_indexCursor[-1];
		m_indexCursor++;
		*m_indexCursor++ = top;
		indexCount += 2;
	}
	for (LegoS32 pair = (grid->m_rows - 1) >> 1; pair > 0; pair--) {
		for (column = 0; column < columns; column++) {
			*m_indexCursor++ = top++;
			*m_indexCursor++ = bottom++;
		}
		m_indexCursor[0] = m_indexCursor[-1];
		m_indexCursor++;
		LegoU16 back = (LegoU16) (bottom - 1);
		LegoU16 below = (LegoU16) (columns + back);
		for (column = 0; column < columns; column++) {
			*m_indexCursor++ = back--;
			*m_indexCursor++ = below--;
		}
		m_indexCursor[0] = m_indexCursor[-1];
		m_indexCursor++;
		top = (LegoU16) (below + 1);
		bottom = (LegoU16) (columns + top);
	}
	m_vertexCount += vertexCount;
	m_indexCount += indexCount;
}

// PS2 Sea::CreateRequiredGrids. Lists the 2 x 2 tile blocks that reach below
// the top of the waves, then builds every patch: the water blocks, the
// two-block ring (sides flagged 3, 0xc, 5 and 0xa) and the horizon strips
// (0x13, 0x1c, 0x15, 0x1a) and corners (0x10). The block size is taken from
// the last tile the listing read. Finally the texture coordinates of each
// patch corner are wrapped to 16 fractional bits.
// STUB: LEGORACERS2 0x004fed90
void Sea::CreateGrids()
{
	LegoFloat seaBottom = m_data.m_seaLevel - m_data.m_waveHeight;
	LegoFloat seaTop = m_data.m_waveHeight + m_data.m_seaLevel;
	m_horizonPatchCount = 0;
	m_ringPatchCount = 0;
	m_waterPatchCount = 0;
	m_patchCount = 0;
	if (m_data.m_terrainName.m_data[0] == '\0') {
		return;
	}
	m_terrain = (Terrain*) FindGameObjectByName(m_data.m_terrainName.m_data, 1, NULL);
	if (m_terrain == NULL) {
		return;
	}

	LegoS32 halfColumns = m_terrain->m_tileColumns >> 1;
	LegoS32 halfRows = m_terrain->m_tileRows >> 1;
	LegoU32* blocks = (LegoU32*) GetMemoryHeap()->AllocateFromEnd(halfRows * halfColumns * 4, "Sea level testing");
	TerrainVisibilityContext* visibility = GetSeaTerrainVisibility(m_terrain);
	LegoFloat worldTop = seaTop + GetSeaTerrainPosition(m_terrain)->m_y;
	m_heightScale = m_terrain->m_scale.m_y;

	const SeaTerrainTile* tile = GetSeaTerrainTile(m_terrain, 0, 0);
	LegoS32 row;
	LegoS32 column;
	LegoS32 index;
	for (row = 0; row < m_terrain->m_tileRows; row += 2) {
		for (column = 0; column < m_terrain->m_tileColumns; column += 2) {
			LegoBool32 wet = FALSE;
			for (LegoS32 blockRow = 0; blockRow < 2 && !wet; blockRow++) {
				for (LegoS32 blockColumn = 0; blockColumn < 2 && !wet; blockColumn++) {
					tile = GetSeaTerrainTile(m_terrain, column + blockColumn, row + blockRow);
					for (LegoS32 corner = 0; corner < 8; corner++) {
						if (tile->m_corners[corner][1] < seaTop) {
							wet = TRUE;
							break;
						}
					}
				}
			}
			if (wet) {
				blocks[m_waterPatchCount] = (row << 16) | column;
				m_waterPatchCount++;
			}
		}
	}

	LegoS32 ring = halfRows + 4 + halfColumns;
	m_ringPatchCount += ring * 4;
	m_horizonPatchCount += ring * 2 + 12;
	m_patchCount += m_horizonPatchCount + m_ringPatchCount + m_waterPatchCount;
	SeaPatch* patch = (SeaPatch*) AllocateHeapMemory(m_patchCount * sizeof(SeaPatch));
	m_patches = patch;

	LegoFloat blockSizeX = (tile->m_corners[6][0] - tile->m_corners[0][0]) + (tile->m_corners[6][0] - tile->m_corners[0][0]);
	LegoFloat blockSizeZ = (tile->m_corners[6][2] - tile->m_corners[0][2]) + (tile->m_corners[6][2] - tile->m_corners[0][2]);

	// The water blocks.
	for (index = 0; index < m_waterPatchCount; index++, patch++) {
		column = blocks[index] & 0xffff;
		row = (LegoS32) blocks[index] >> 16;
		tile = GetSeaTerrainTile(m_terrain, column, row);
		patch->m_x = tile->m_corners[0][0];
		patch->m_z = tile->m_corners[0][2];
		patch->m_sizeX = blockSizeX;
		patch->m_sizeZ = blockSizeZ;
		LegoU8 flags = 0;
		LegoS32 cell;
		for (cell = 0; cell < 4; cell++) {
			const SeaTerrainTile* cellTile = GetSeaTerrainTile(m_terrain, (cell & 1) + column, (cell >> 1) + row);
			if (seaBottom - cellTile->m_corners[1][1] < m_shallowDepth) {
				if (m_fadeShallows == 1) {
					flags = 0x10;
				}
				break;
			}
		}
		patch->m_flags = flags;
		if (visibility != NULL) {
			// Retail keeps the corners in a function-local static
			// (0x006f9a58, guard byte 0x006f9ab8).
			static Vector3 s_corners[8];
			LegoFloat highest = -2147483648.0f;
			for (cell = 0; cell < 4; cell++) {
				GetSeaVisibilityCellCorners(visibility, (cell & 1) + column, (cell >> 1) + row, s_corners);
				for (LegoS32 corner = 0; corner < 8; corner++) {
					if (highest < s_corners[corner].m_y) {
						highest = s_corners[corner].m_y;
					}
				}
			}
			if (worldTop < highest) {
				patch->m_flags |= 0x20;
			}
		}
		patch->m_column = (LegoS8) column;
		patch->m_row = (LegoS8) row;
		patch->m_kind = 0;
	}
	GetMemoryHeap()->Free(blocks);

	// The ring: two blocks deep below, above, left and right of the terrain.
	LegoS32 pass;
	LegoFloat x;
	LegoFloat z;
	tile = GetSeaTerrainTile(m_terrain, 0, 0);
	z = tile->m_corners[0][2] - blockSizeZ;
	for (pass = 0; pass < 2; pass++) {
		x = tile->m_corners[0][0];
		for (index = 0; index < halfColumns; index++) {
			patch = AddSeaEdgePatch(patch, x, z, blockSizeX, blockSizeZ, 3);
			x += blockSizeX;
		}
		z -= blockSizeZ;
	}
	tile = GetSeaTerrainTile(m_terrain, 0, halfRows * 2 - 2);
	z = tile->m_corners[0][2] + blockSizeZ;
	for (pass = 0; pass < 2; pass++) {
		x = tile->m_corners[0][0];
		for (index = 0; index < halfColumns; index++) {
			patch = AddSeaEdgePatch(patch, x, z, blockSizeX, blockSizeZ, 0xc);
			x += blockSizeX;
		}
		z += blockSizeZ;
	}
	LegoS32 sideRows = halfRows + 4;
	tile = GetSeaTerrainTile(m_terrain, 0, 0);
	x = tile->m_corners[0][0] - blockSizeX;
	for (pass = 0; pass < 2; pass++) {
		z = tile->m_corners[0][2] - blockSizeZ - blockSizeZ;
		for (index = 0; index < sideRows; index++) {
			patch = AddSeaEdgePatch(patch, x, z, blockSizeX, blockSizeZ, 5);
			z += blockSizeZ;
		}
		x -= blockSizeX;
	}
	tile = GetSeaTerrainTile(m_terrain, halfColumns * 2 - 2, 0);
	x = tile->m_corners[0][0] + blockSizeX;
	for (pass = 0; pass < 2; pass++) {
		z = tile->m_corners[0][2] - blockSizeZ - blockSizeZ;
		for (index = 0; index < sideRows; index++) {
			patch = AddSeaEdgePatch(patch, x, z, blockSizeX, blockSizeZ, 0xa);
			z += blockSizeZ;
		}
		x += blockSizeX;
	}

	// The horizon: one strip beyond each side of the ring and a square at
	// each corner, opaque towards the terrain and clear at the far edge.
	LegoFloat horizon = m_data.m_horizonSize;
	LegoS32 sideColumns = halfColumns + 4;
	tile = GetSeaTerrainTile(m_terrain, 0, 0);
	LegoFloat ringLeft = tile->m_corners[0][0] - (blockSizeX + blockSizeX);
	LegoFloat corner0X = ringLeft - horizon;
	LegoFloat corner0Z = tile->m_corners[0][2] - (blockSizeZ + blockSizeZ) - horizon;
	x = ringLeft;
	z = corner0Z;
	for (index = 0; index < sideColumns; index++) {
		patch = AddSeaHorizonPatch(patch, x, z, blockSizeX, horizon, 0x13, 0, 0, 0xff, 0xff);
		x += blockSizeX;
	}
	LegoFloat corner1X = x;
	LegoFloat corner1Z = z;

	tile = GetSeaTerrainTile(m_terrain, 0, m_terrain->m_tileRows - 2);
	ringLeft = tile->m_corners[0][0] - (blockSizeX + blockSizeX);
	LegoFloat corner2X = ringLeft - horizon;
	LegoFloat corner2Z = blockSizeZ * 3.0f + tile->m_corners[0][2];
	x = ringLeft;
	z = corner2Z;
	for (index = 0; index < sideColumns; index++) {
		patch = AddSeaHorizonPatch(patch, x, z, blockSizeX, horizon, 0x1c, 0xff, 0xff, 0, 0);
		x += blockSizeX;
	}
	LegoFloat corner3X = x;
	LegoFloat corner3Z = z;

	tile = GetSeaTerrainTile(m_terrain, 0, 0);
	x = tile->m_corners[0][0] - (blockSizeX + blockSizeX) - horizon;
	z = tile->m_corners[0][2] - (blockSizeZ + blockSizeZ);
	for (index = 0; index < sideRows; index++) {
		patch = AddSeaHorizonPatch(patch, x, z, horizon, blockSizeZ, 0x15, 0, 0xff, 0, 0xff);
		z += blockSizeZ;
	}
	tile = GetSeaTerrainTile(m_terrain, m_terrain->m_tileColumns - 2, 0);
	x = blockSizeX * 3.0f + tile->m_corners[0][0];
	z = tile->m_corners[0][2] - (blockSizeZ + blockSizeZ);
	for (index = 0; index < sideRows; index++) {
		patch = AddSeaHorizonPatch(patch, x, z, horizon, blockSizeZ, 0x1a, 0xff, 0, 0xff, 0);
		z += blockSizeZ;
	}

	patch = AddSeaHorizonPatch(patch, corner0X, corner0Z, horizon, horizon, 0x10, 0, 0, 0, 0xff);
	patch = AddSeaHorizonPatch(patch, corner1X, corner1Z, horizon, horizon, 0x10, 0, 0, 0xff, 0);
	patch = AddSeaHorizonPatch(patch, corner2X, corner2Z, horizon, horizon, 0x10, 0, 0xff, 0, 0);
	patch = AddSeaHorizonPatch(patch, corner3X, corner3Z, horizon, horizon, 0x10, 0xff, 0, 0, 0);

	patch = m_patches;
	for (index = 0; index < m_patchCount; index++, patch++) {
		LegoS32 fixedU = RoundSeaValue(m_textureScale * patch->m_x * 65536.0f);
		LegoS32 fixedV = RoundSeaValue(patch->m_z * m_textureScale * 65536.0f);
		patch->m_u = (LegoFloat) (LegoS16) fixedU * 1.52587891e-05f;
		patch->m_v = (LegoFloat) (LegoS16) fixedV * 1.52587891e-05f;
	}
}

static const LegoChar* __fastcall GetSeaFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004ff880 (factory slot +0x04; inside the inventory entry at 0x004ff860).
static GameObject* __fastcall ConstructSea(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(Sea));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) Sea((SeaTemplate*) p_template);
}

// Retail 0x0049a730 (mov eax, 2; ret).
static LegoU32 __fastcall GetSeaFactoryCategory(GameObjectFactoryEntry*, void*)
{
	return 2;
}

// Retail 0x004ff8b0 converts records older than version 2 (the editor path)
// by moving the six words at +0x34 to +0x1c.
static LegoU32 __fastcall ConvertSeaRecord(GameObjectFactoryEntry*, void*, LegoU32 p_record, LegoU32, LegoU32 p_version, LegoU32)
{
	if ((LegoS32) p_version < 2) {
		memcpy((LegoU8*) p_record + 0x1c, (LegoU8*) p_record + 0x34, 6 * sizeof(LegoU32));
		return 1;
	}
	return 0;
}

// Retail table 0x00537304.
static const GameObjectFactoryDispatch g_seaFactoryDispatch = {
	&GetSeaFactoryClassName,
	&ConstructSea,
	&GetSeaFactoryCategory,
	&ConvertSeaRecord
};

struct SeaFactoryRegistration : GameObjectFactoryEntry {
	SeaFactoryRegistration() : GameObjectFactoryEntry("cSea") { m_vtable = &g_seaFactoryDispatch; }
};

// Registered by the static initializer at 0x004ff860.
// GLOBAL: LEGORACERS2 0x006f9ac0
static SeaFactoryRegistration g_seaFactoryRegistration;
