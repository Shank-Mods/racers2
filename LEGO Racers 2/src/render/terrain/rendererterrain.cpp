#include "render/terrain/rendererterrain.h"

#include "core/application/application.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/runtime/gamerender.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/rendererconstructiondispatch.h"
#include "scene/terrain/terrain.h"
#include "math/matrix3.h"
#include "render/core/renderer.h"
#include "scene/terrain/terrainvertexgrid.h"
#include "math/floatround.h"

#include <math.h>
#include <string.h>

namespace
{

struct TerrainStreamScaleState {
	LegoFloat m_worldScaleX;   // 0x00
	LegoFloat m_worldScaleY;   // 0x04
	LegoFloat m_worldScaleZ;   // 0x08
	LegoFloat m_unk0x0c;       // 0x0c
	LegoFloat m_textureScaleX; // 0x10
	LegoFloat m_textureScaleZ; // 0x14
	LegoFloat m_unk0x18;       // 0x18
	LegoFloat m_unk0x1c;       // 0x1c
	LegoFloat m_normalScaleX;  // 0x20
	LegoFloat m_normalScaleY;  // 0x24
	LegoFloat m_normalScaleZ;  // 0x28
	LegoFloat m_unk0x2c;       // 0x2c
	LegoFloat m_vertexOffsetX; // 0x30
	LegoFloat m_vertexOffsetZ; // 0x34
};

DECOMP_SIZE_ASSERT(TerrainStreamScaleState, 0x38);

// The caller fills the per-terrain scales and per-tile offsets before it
// streams a grid. Retail stores these as a zero-initialized BSS block.
// GLOBAL: LEGORACERS2 0x006e4518
static TerrainStreamScaleState g_terrainStreamScaleState;

// The vertex colour of each 4-bit layer weight, for the layers after the
// first (the same values as g_terrainColorByFlags).
// GLOBAL: LEGORACERS2 0x0054b07c
static const LegoU32 g_terrainLayerColors[16] = {
	0xff000000,
	0xff101010,
	0xff202020,
	0xff303030,
	0xff404040,
	0xff505050,
	0xff606060,
	0xff707070,
	0xff808080,
	0xff909090,
	0xffa0a0a0,
	0xffb0b0b0,
	0xffc0c0c0,
	0xffd0d0d0,
	0xffe0e0e0,
	0xfff0f0f0
};

// Sixteen grayscale terrain colors selected by the low four flag bits.
// GLOBAL: LEGORACERS2 0x0054b0bc
static const LegoU32 g_terrainColorByFlags[16] = {
	0xff000000,
	0xff101010,
	0xff202020,
	0xff303030,
	0xff404040,
	0xff505050,
	0xff606060,
	0xff707070,
	0xff808080,
	0xff909090,
	0xffa0a0a0,
	0xffb0b0b0,
	0xffc0c0c0,
	0xffd0d0d0,
	0xffe0e0e0,
	0xfff0f0f0
};

struct TerrainStreamVertex {
	LegoFloat m_x;
	LegoFloat m_y;
	LegoFloat m_z;
	LegoFloat m_normalX;
	LegoFloat m_normalY;
	LegoFloat m_normalZ;
	LegoU32 m_diffuse;
	LegoFloat m_textureU;
	LegoFloat m_textureV;
};

DECOMP_SIZE_ASSERT(TerrainStreamVertex, 0x24);

// Terrain 0x178..0x1bb (Terrain::m_placement). Named here rather than in
// terrain.h: declaring these members there changes VC6's register choice in
// LoadSecondaryNpcPortraits, an unrelated function in a file that includes
// terrain.h (round 18 in docs/wip/matching.md).
struct TerrainPlacement {
	Vector3 m_origin;           // 0x00 (0x178), subtracted from every world point
	Vector3 m_tileGridOrigin;   // 0x0c (0x184), the tile corners are relative to it (x and z)
	Matrix3 m_frameOrientation; // 0x18 (0x190), applied when the terrain follows its frame source
	LegoFloat m_tilesPerUnitX;  // 0x3c (0x1b4)
	LegoFloat m_tilesPerUnitZ;  // 0x40 (0x1b8)
};

DECOMP_SIZE_ASSERT(TerrainPlacement, 0x44);

static inline TerrainPlacement* GetTerrainPlacement(Terrain* p_terrain)
{
	return (TerrainPlacement*) p_terrain->m_placement;
}

static inline TerrainVertexGrid* GetTerrainGrid(TerrainTile* p_tile, LegoS32 p_level)
{
	return (TerrainVertexGrid*) ((LegoU8*) p_tile + 0x90 + p_level * 0x20);
}

static inline LegoS32 RoundToNearestEven(LegoFloat p_value)
{
	return RoundFloatToInt(p_value);
}

static inline LegoS32 ShiftTerrainCoordinate(LegoS32 p_coordinate, LegoS32 p_shift)
{
	return p_coordinate >> (p_shift & 0x1f);
}

static inline LegoS32 ComposeTerrainGridIndex(LegoS32 p_row, LegoS32 p_column, LegoS32 p_shift, LegoS32 p_rowShift)
{
	LegoU32 shiftedRow = (LegoU32) ShiftTerrainCoordinate(p_row, p_shift) << (p_rowShift & 0x1f);
	return (LegoS32) shiftedRow + ShiftTerrainCoordinate(p_column, p_shift);
}

static inline LegoU32 ReadTerrainCellCode(const LegoU8* p_descriptor, LegoS32 p_row, LegoS32 p_column, LegoS32 p_level)
{
	const LegoU8* data = *(const LegoU8**) p_descriptor;
	LegoS32 index = ComposeTerrainGridIndex(p_row, p_column, p_level, p_descriptor[5]);
	LegoS32 byteIndex = index >> 2;
	LegoU32 bitShift = ((LegoU32) index & 3) << 1;
	return (data[byteIndex] >> bitShift) & 3;
}

} // namespace

// STUB: LEGORACERS2 0x004bf860
LegoFloat DisplayRenderer::GetMaximumDirectionalLightIntensity()
{
	LegoFloat red = 0.0f;
	LegoFloat green = 0.0f;
	LegoFloat blue = 0.0f;

	for (LegoS32 i = 0; i < m_lightCount; i++) {
		RendererLightRecord* light = &m_lights[i];
		if ((light->m_flags & 4) != 0 && light->m_light.Type == D3DLIGHT_DIRECTIONAL) {
			red += light->m_light.Diffuse.r;
			green += light->m_light.Diffuse.g;
			blue += light->m_light.Diffuse.b;
		}
	}

	LegoFloat maximum = red;
	if (green > maximum) {
		maximum = green;
	}
	if (blue > maximum) {
		maximum = blue;
	}
	return maximum;
}

// STUB: LEGORACERS2 0x004cb530
void UpdateTerrainLodMetrics(Terrain* p_terrain)
{
	LegoU8* terrainBytes = (LegoU8*) p_terrain;
	LegoFloat maximumScale = *(LegoFloat*) (terrainBytes + 0x138);
	LegoFloat zScale = *(LegoFloat*) (terrainBytes + 0x140);
	if (maximumScale < zScale) {
		maximumScale = zScale;
	}

	LegoFloat projectedScale =
		g_displayRenderer->m_vtable->m_scaleProjectionCoordinate(g_displayRenderer, NULL, maximumScale, 1.0f);
	LegoS32 detailLevel = g_displayRenderer->m_unk0x4d0;
	LegoFloat detailScale;
	if (detailLevel < 8) {
		detailScale = 68.0f - (LegoFloat) (8 - detailLevel) * 8.0f;
	}
	else {
		detailScale = (LegoFloat) (detailLevel - 8) * 30.0f + 68.0f;
	}
	projectedScale /= 2.0f / detailScale;

	LegoFloat minimumScale = *(LegoFloat*) (terrainBytes + 0x1f0) * 0.5f * 1.1f;
	if (projectedScale < minimumScale) {
		projectedScale = minimumScale;
	}
	LegoFloat* thresholds = (LegoFloat*) (terrainBytes + 0x1dc);
	thresholds[0] = projectedScale;
	for (LegoS32 doubledIndex = 1; doubledIndex < 4; doubledIndex++) {
		thresholds[doubledIndex] = thresholds[doubledIndex - 1] + thresholds[doubledIndex - 1];
	}
	for (LegoS32 squaredIndex = 0; squaredIndex < 4; squaredIndex++) {
		thresholds[squaredIndex] *= thresholds[squaredIndex];
	}
}

// STUB: LEGORACERS2 0x004d42e0
LegoU32 TerrainVisibilityContext::GetCellState(LegoU32 p_column, LegoS32 p_row)
{
	LegoU8* context = (LegoU8*) this;
	LegoS32 baseShift = *(LegoS32*) (context + 0xf4);
	LegoS32 scaledRow = ShiftTerrainCoordinate(p_row, baseShift);
	LegoS32 scaledColumn = ShiftTerrainCoordinate((LegoS32) p_column, baseShift);
	LegoS32 level = *(LegoS32*) (context + 0xc0) - 1;
	LegoU32 cellState = p_column;

	if (level >= 0) {
		LegoU32* levelNodes = (LegoU32*) (context + 0x68) + level;
		LegoS32 nodeShift = *(LegoS32*) (context + 0xa8) - level;
		while (level >= 0) {
			LegoS32 cellIndex = ComposeTerrainGridIndex(scaledRow, scaledColumn, level, nodeShift);
			cellState = *(LegoU32*) (*(LegoU32*) levelNodes + cellIndex * 0x20 + 0x1c);
			if (cellState != 8) {
				break;
			}
			level--;
			levelNodes--;
			nodeShift++;
		}
		if (level < 0) {
			level = 0;
		}
	}

	if (cellState == 4) {
		return 4;
	}

	if (*(LegoU32*) (context + 0xb0) == *(LegoU32*) (context + 0xb4)) {
		LegoS32 descriptorCount = *(LegoS32*) (context + 0x104);
		if (descriptorCount < 1) {
			return cellState;
		}

		LegoU32 aggregate = 0;
		LegoU32** descriptors = *(LegoU32***) (context + 0x100);
		for (LegoS32 descriptorIndex = 0; descriptorIndex < descriptorCount; descriptorIndex++) {
			LegoS32 sampleLevel = level;
			const LegoU8* descriptor = (const LegoU8*) descriptors[descriptorIndex] + sampleLevel * 8;
			LegoU32 code = ReadTerrainCellCode(descriptor, scaledRow, scaledColumn, sampleLevel);
			while (code == 3) {
				sampleLevel--;
				descriptor -= 8;
				code = ReadTerrainCellCode(descriptor, scaledRow, scaledColumn, sampleLevel);
			}
			if ((code & 3) == 0) {
				return cellState;
			}
			aggregate |= code & 3;
		}
		if (aggregate == 3) {
			return cellState | 1;
		}
		return aggregate | cellState;
	}

	const LegoU8* descriptor = *(const LegoU8**) (context + 0xb0) + level * 8;
	LegoU32 code = ReadTerrainCellCode(descriptor, scaledRow, scaledColumn, level);
	while (code == 3) {
		level--;
		descriptor -= 8;
		code = ReadTerrainCellCode(descriptor, scaledRow, scaledColumn, level);
	}
	return code | cellState;
}

// FUNCTION: LEGORACERS2 0x004dd0b0
void DisplayRenderer::ApplyAuxiliaryMaterial(LegoS32 p_index)
{
	RendererAuxiliaryResourceRecord* auxiliary = GetAuxiliaryResource(p_index);
	D3DMATERIAL8* material = (D3DMATERIAL8*) ((LegoU8*) this + 0x24528);
	LegoU8* rendererBytes;
	auxiliary->CopyToDeviceMaterial(material);
	m_device->SetMaterial(material);

	rendererBytes = (LegoU8*) this;
	LegoU32 specularEnabled = *(LegoU32*) (rendererBytes + 0x24568) == 0 ? 0 : *(LegoU32*) (rendererBytes + 0xc6270);
	LegoU32* cachedSpecular = (LegoU32*) (rendererBytes + 0xc73c0);
	if (*cachedSpecular != specularEnabled) {
		*cachedSpecular = specularEnabled;
		m_device->SetRenderState((D3DRENDERSTATETYPE) 0x1d, specularEnabled);
	}
	DecompThiscallVoid(&m_vtable->m_action0xc8, this, auxiliary->m_mode);
}

// STUB: LEGORACERS2 0x004dfec0
void DisplayRenderer::SetAmbientColorFloats(const LegoFloat* p_color)
{
	m_ambientColorFloats[0] = p_color[0];
	m_ambientColorFloats[1] = p_color[1];
	m_ambientColorFloats[2] = p_color[2];
	m_ambientColorFloats[3] = p_color[3];

	LegoU8* ambientBytes = (LegoU8*) &m_ambientColor;
	volatile LegoFloat scaledChannel = p_color[0] * 255.0f;
	LegoS32 roundedChannel;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld scaledChannel
		fistp roundedChannel
	}
#else
	roundedChannel = RoundToNearestEvenInt(scaledChannel);
#endif
	ambientBytes[LR2_WORD_BYTE(2)] = (LegoU8) roundedChannel;
	scaledChannel = p_color[1] * 255.0f;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld scaledChannel
		fistp roundedChannel
	}
#else
	roundedChannel = RoundToNearestEvenInt(scaledChannel);
#endif
	ambientBytes[LR2_WORD_BYTE(1)] = (LegoU8) roundedChannel;
	scaledChannel = p_color[2] * 255.0f;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld scaledChannel
		fistp roundedChannel
	}
#else
	roundedChannel = RoundToNearestEvenInt(scaledChannel);
#endif
	ambientBytes[LR2_WORD_BYTE(0)] = (LegoU8) roundedChannel;
	scaledChannel = p_color[3] * 255.0f;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld scaledChannel
		fistp roundedChannel
	}
#else
	roundedChannel = RoundToNearestEvenInt(scaledChannel);
#endif
	ambientBytes[3] = (LegoU8) roundedChannel;

	LegoU32* cachedAmbient = (LegoU32*) ((LegoU8*) this + 0xc7578);
	if (*cachedAmbient != m_ambientColor) {
		*cachedAmbient = m_ambientColor;
		m_device->SetRenderState(D3DRS_AMBIENT, m_ambientColor);
	}
}

// STUB: LEGORACERS2 0x004ea550
void UpdateTerrainGridEdgeSelections(Terrain* p_terrain)
{
	LegoS32 tileColumns = p_terrain->m_tileColumns;
	LegoS32 tileRows = p_terrain->m_tileRows;
	LegoS32 maximumLevel = *(LegoS32*) ((LegoU8*) p_terrain + 0x1d4);
	TerrainTile* nextTile = p_terrain->m_tiles;

	for (LegoS32 tileColumn = 0; tileColumn < tileColumns; tileColumn++) {
		for (LegoS32 tileRow = 0; tileRow < tileRows; tileRow++) {
			TerrainTile* tile = nextTile++;
			LegoS32 level = (LegoS8) * ((LegoU8*) tile + 0x11c);
			if (level == -1 || level >= maximumLevel - 1) {
				continue;
			}

			TerrainEdgeSelection selection = {0};
			if (tileColumn > 0) {
				TerrainTile* neighbor = tile - tileRows;
				LegoS32 neighborLevel = (LegoS8) * ((LegoU8*) neighbor + 0x11c);
				if (neighborLevel != -1 && level < neighborLevel) {
					selection.m_edges[0] = 1;
				}
			}
			if (tileColumn < tileColumns - 1) {
				TerrainTile* neighbor = tile + tileRows;
				LegoS32 neighborLevel = (LegoS8) * ((LegoU8*) neighbor + 0x11c);
				if (neighborLevel != -1 && level < neighborLevel) {
					selection.m_edges[2] = 1;
				}
			}
			if (tileRow > 0) {
				TerrainTile* neighbor = tile - 1;
				LegoS32 neighborLevel = (LegoS8) * ((LegoU8*) neighbor + 0x11c);
				if (neighborLevel != -1 && level < neighborLevel) {
					selection.m_edges[1] = 1;
				}
			}
			if (tileRow < tileRows - 1) {
				TerrainTile* neighbor = tile + 1;
				LegoS32 neighborLevel = (LegoS8) * ((LegoU8*) neighbor + 0x11c);
				if (neighborLevel != -1 && level < neighborLevel) {
					selection.m_edges[3] = 1;
				}
			}

			TerrainVertexGrid* grid = (TerrainVertexGrid*) ((LegoU8*) tile + 0x90 + level * 0x20);
			grid->SelectEdges(&selection);
		}
	}
}

// Selects a terrain vertex stream and its vertex shader (retail writes this
// out at each use; the shader is only checked when the stream changes).
static LR2_FORCEINLINE void SelectTerrainStream(
	DisplayRenderer* p_renderer,
	RenderVertexBufferHandle p_buffer,
	LegoU32 p_stride,
	LegoU32 p_shader
)
{
	if (p_buffer == NULL) {
		p_renderer->m_cachedStreamBuffer = NULL;
	}
	else if (p_renderer->m_cachedStreamBuffer != p_buffer) {
		p_renderer->m_cachedStreamBuffer = p_buffer;
		p_renderer->m_device->SetStreamSource(0, p_buffer, p_stride);
	}
	else {
		return;
	}
	if (p_renderer->m_cachedVertexShader != p_shader) {
		p_renderer->m_cachedVertexShader = p_shader;
		p_renderer->m_device->SetVertexShader(p_shader);
	}
}

// Sets texture stage 0 to a terrain layer's texture (retail writes this out
// at each use).
static LR2_FORCEINLINE void BindTerrainLayerTexture(DisplayRenderer* p_renderer, LegoS32 p_texture)
{
	LegoU32 textureIndex = p_renderer->m_textureIndexMap[p_texture];
	if (p_renderer->m_cachedTextureHandles[0] != textureIndex) {
		p_renderer->m_cachedTextureHandles[0] = textureIndex;
		p_renderer->m_device->SetTexture(0, p_renderer->m_textureRecords[textureIndex].m_texture);
	}
}

// The streaming index buffer's slots (retail calls them through its table).
static LR2_FORCEINLINE const RendererIndexBufferDispatch* IndexBufferSlots(RendererIndexBuffer* p_buffer)
{
	return (const RendererIndexBufferDispatch*) p_buffer->m_vtable;
}

// One batch of DrawTerrain (written out in line in retail): streams the
// tiles, then draws each texture layer.
// Retail 0x004eacec (inside the inventory entry at 0x004ea690).
LR2_FORCEINLINE void DisplayRenderer::DrawTerrainBatch(
	TerrainTile** p_batch,
	LegoS32 p_count,
	LegoS32 p_vertices,
	const LegoS32* p_textures,
	LegoS32 p_indexCapacity,
	LegoS32 p_halfColumns,
	LegoS32 p_halfRows,
	LegoU32* p_indexCount,
	LegoU32* p_vertexCount
)
{
	const RendererMainDispatch* dispatch = (const RendererMainDispatch*) m_vtable;
	TerrainTile** end = p_batch + p_count;
	TerrainTile** entry;
	LegoS32 layerCount = p_batch[0]->m_layerCount;
	RendererIndexBuffer* indexBuffer = m_streamingIndexBuffer;
	if (DecompThiscall(&IndexBufferSlots(indexBuffer)->m_lock, indexBuffer, 0, p_indexCapacity, 1) != 1) {
		return;
	}
	BindTerrainLayerTexture(this, p_textures[p_batch[0]->m_layerTextures[0]]);
	LegoU32 normalSize = p_vertices * sizeof(TerrainStreamVertex);
	LegoU8* vertices;
	if (m_normalVertexBuffer->Lock(0, normalSize, &vertices, D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK) == D3D_OK) {
		LegoU8* cursor = vertices;
		for (entry = p_batch; entry < end; entry++) {
			TerrainTile* tile = *entry;
			g_terrainStreamScaleState.m_vertexOffsetX = (LegoFloat) (tile->m_column - p_halfColumns);
			g_terrainStreamScaleState.m_vertexOffsetZ = (LegoFloat) (tile->m_row - p_halfRows);
			BuildTerrainGridStream(
				&cursor,
				&tile->m_vertexGrids[tile->m_level],
				tile->m_level,
				p_indexCount,
				p_vertexCount,
				tile->m_topology >> 1
			);
		}
		m_normalVertexBuffer->Unlock();
	}
	indexBuffer = m_streamingIndexBuffer;
	DecompThiscallVoid(&IndexBufferSlots(indexBuffer)->m_unlock, indexBuffer, 1, 1);
	LegoS32 primitives = (LegoS32) *p_indexCount - 3;
	if (primitives <= 0) {
		return;
	}

	LegoS32 layer;
	if (dispatch->m_usesHardwareVertexProcessing(this, NULL) == TRUE) {
		ApplyCachedRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		m_device->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, *p_vertexCount, 0, primitives);
		ApplyCachedRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
		for (layer = 1; layer < layerCount; layer++) {
			BindTerrainLayerTexture(this, p_textures[p_batch[0]->m_layerTextures[layer]]);
			if (m_normalVertexBuffer->Lock(0, normalSize, &vertices, D3DLOCK_NOSYSLOCK) != D3D_OK) {
				continue;
			}
			// Retail keeps the layer's nibble shift (layer * 4) in a local.
			LegoU32 shift = layer * 4;
			TerrainStreamVertex* vertex = (TerrainStreamVertex*) vertices;
			for (entry = p_batch; entry < end; entry++) {
				TerrainVertexGrid* grid = &(*entry)->m_vertexGrids[(*entry)->m_level];
				const TerrainVertex* source = grid->m_vertices;
				TerrainStreamVertex* gridEnd = vertex + grid->m_rows * grid->m_columns;
				for (; vertex < gridEnd; vertex++, source++) {
					vertex->m_diffuse =
						g_terrainLayerColors[(*(const LegoU16*) source->m_unk0x06 >> shift) & 0x0f];
				}
			}
			m_normalVertexBuffer->Unlock();
			m_device->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, *p_vertexCount, 0, primitives);
		}
	}
	else {
		// Software vertex processing: light the batch into the transformed
		// buffer once, then rewrite only its alphas per layer.
		m_device->ProcessVertices(0, 0, *p_vertexCount, m_transformedVertexBuffer, 0);
		SelectTerrainStream(this, m_transformedVertexBuffer, 0x1c, 0x144);
		ApplyCachedRenderState(D3DRS_DESTBLEND, D3DBLEND_ZERO);
		m_device->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, *p_vertexCount, 0, primitives);
		ApplyCachedRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
		for (layer = 1; layer < layerCount; layer++) {
			BindTerrainLayerTexture(this, p_textures[p_batch[0]->m_layerTextures[layer]]);
			if (m_transformedVertexBuffer->Lock(0, p_vertices * 0x1c, &vertices, D3DLOCK_NOSYSLOCK) != D3D_OK) {
				continue;
			}
			// Retail keeps the layer's nibble shift (layer * 4) in a local.
			LegoU32 shift = layer * 4;
			LegoU8* vertex = vertices;
			for (entry = p_batch; entry < end; entry++) {
				TerrainVertexGrid* grid = &(*entry)->m_vertexGrids[(*entry)->m_level];
				const TerrainVertex* source = grid->m_vertices;
				LegoU8* gridEnd = vertex + grid->m_rows * grid->m_columns * 0x1c;
				for (; vertex < gridEnd; vertex += 0x1c, source++) {
					vertex[0x13] = (LegoU8) ((*(const LegoU16*) source->m_unk0x06 >> shift) << 4);
				}
			}
			m_transformedVertexBuffer->Unlock();
			m_device->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, *p_vertexCount, 0, primitives);
		}
		SelectTerrainStream(this, m_normalVertexBuffer, sizeof(TerrainStreamVertex), 0x152);
	}

	// The development build's wireframe overlay.
	Application* application = GetApplication();
	if (DecompThiscall(&application->m_vtable->m_value0x30, application) == 0) {
		return;
	}
	ApplyCachedRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
	dispatch->m_setColorOverride(this, NULL, 0xff00ffff);
	ApplyAuxiliaryMaterial(m_streamResourceId);
	ApplyCachedRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	if (m_cachedTextureHandles[0] != m_defaultTextureIndex) {
		m_cachedTextureHandles[0] = m_defaultTextureIndex;
		m_device->SetTexture(0, m_textureRecords[m_defaultTextureIndex].m_texture);
	}
	dispatch->m_setDepthBias(this, NULL, 2);
	m_device->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, *p_vertexCount, 0, primitives);
	dispatch->m_setDepthBias(this, NULL, 0);
	dispatch->m_disableColorOverride(this, NULL);
	ApplyAuxiliaryMaterial(m_streamResourceId);
	ApplyCachedRenderState((D3DRENDERSTATETYPE) 0x8d, 1);
	dispatch->m_setDepthState(this, NULL, 1);
	ApplyCachedRenderState(D3DRS_FILLMODE, m_fillMode);
}

// Draws the ground. Each visible tile gets a detail level from its view
// distance; then the tiles are taken in the terrain's draw order and batched
// (up to 32 tiles that share their texture layers). A batch is streamed once
// and drawn once per texture layer: the first layer opaque, each further
// layer blended over it, its vertex colours (or, without hardware vertex
// processing, alphas) set from that layer's 4-bit weights.
// STUB: LEGORACERS2 0x004ea690
void DisplayRenderer::DrawTerrain(Terrain* p_terrain)
{
	const RendererMainDispatch* dispatch = (const RendererMainDispatch*) m_vtable;
	LegoU32 lights[4];
	lights[0] = 0xffffffff;
	lights[1] = 0;
	lights[2] = 0;
	lights[3] = 0;
	LegoFloat savedAmbient[4];
	memcpy(savedAmbient, m_ambientColorFloats, sizeof(savedAmbient));
	LegoFloat terrainColor[4];
	terrainColor[0] = p_terrain->m_ambientColor[0] * (1.0f / 255.0f);
	terrainColor[1] = p_terrain->m_ambientColor[1] * (1.0f / 255.0f);
	terrainColor[2] = p_terrain->m_ambientColor[2] * (1.0f / 255.0f);
	terrainColor[3] = 1.0f;

	// The terrain's own transform (its lifecycle's slots +0x14 and +0x18).
	LegoU8* terrainBytes = (LegoU8*) p_terrain;
	typedef void*(__fastcall * GetTransformValue)(void*, void*);
	void* transformObject = *(void**) (terrainBytes + 0x54);
	const Vector3* position = (const Vector3*) ((GetTransformValue) (*(void***) transformObject)[0x14 / 4])(transformObject, NULL);
	transformObject = *(void**) (terrainBytes + 0x54);
	const Matrix3* rotation = (const Matrix3*) ((GetTransformValue) (*(void***) transformObject)[0x18 / 4])(transformObject, NULL);
	DecompThiscallVoid(&dispatch->m_setWorldMatrix, this, rotation, position);
	DecompThiscallVoid(&dispatch->m_updateTransformCache, this);

	ApplyAuxiliaryMaterial(m_streamResourceId);
	SetAmbientColorFloats(terrainColor);
	DecompThiscallVoid(&dispatch->m_setDepthState, this, 1);
	ApplyCachedRenderState((D3DRENDERSTATETYPE) 0x93, 1);
	ApplyCachedRenderState((D3DRENDERSTATETYPE) 0x91, 1);
	ApplyCachedRenderState((D3DRENDERSTATETYPE) 0x8d, 1);

	SelectTerrainStream(this, m_normalVertexBuffer, sizeof(TerrainStreamVertex), 0x152);
	m_device->SetIndices(
		DecompThiscall(&IndexBufferSlots(m_streamingIndexBuffer)->m_getDeviceBuffer, m_streamingIndexBuffer),
		0
	);
	BindMappedTexture(-1);
	for (LegoU32 stage = 0; stage < 8; stage++) {
		ApplyCachedTextureStageState(stage, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		ApplyCachedTextureStageState(stage, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
	}

	// Lights within 1000 units of the camera.
	LegoU8* camera = (LegoU8*) g_unk0x00679ef0;
	void* cameraPosition = camera + 0x58;
	const Vector3* eye = (const Vector3*) ((GetTransformValue) (*(void***) cameraPosition)[0x14 / 4])(cameraPosition, NULL);
	DecompThiscallVoid(&dispatch->m_selectLights, this, eye, 1000.0f, 0, lights);

	if (DecompThiscall(&dispatch->m_usesHardwareVertexProcessing, this) == FALSE) {
		LegoFloat intensity = GetMaximumDirectionalLightIntensity();
		LegoFloat color[4];
		color[0] = 1.0f;
		color[1] = 1.0f;
		color[2] = 1.0f;
		color[3] = 1.0f;
		RendererAuxiliaryResourceRecord* auxiliary = GetAuxiliaryResource(m_streamResourceId);
		if (intensity > 1.0f) {
			color[0] = intensity;
			color[1] = intensity;
			color[2] = intensity;
			color[3] = intensity;
		}
		auxiliary->m_color1[0] = color[0];
		auxiliary->m_color1[1] = color[1];
		auxiliary->m_color1[2] = color[2];
		auxiliary->m_color1[3] = color[3];
	}

	TerrainStreamScaleState& stream = g_terrainStreamScaleState;
	stream.m_worldScaleX = p_terrain->m_scale.m_x;
	stream.m_unk0x0c = 0.0f;
	stream.m_worldScaleY = p_terrain->m_scale.m_y;
	stream.m_worldScaleZ = p_terrain->m_scale.m_z;
	stream.m_unk0x18 = 0.0f;
	stream.m_unk0x1c = 0.0f;
	stream.m_textureScaleX = 1.0f / (LegoFloat) (p_terrain->m_tileColumnSpan - 1);
	stream.m_textureScaleZ = 1.0f / (LegoFloat) (p_terrain->m_tileRowSpan - 1);
	stream.m_textureScaleX = (p_terrain->m_textureBounds[2] - p_terrain->m_textureBounds[0]) * stream.m_textureScaleX;
	stream.m_normalScaleX = 1.0f / 127.0f;
	stream.m_normalScaleY = 1.0f / 127.0f;
	stream.m_normalScaleZ = 1.0f / 127.0f;
	stream.m_unk0x2c = 0.0f;
	stream.m_textureScaleZ = (p_terrain->m_textureBounds[3] - p_terrain->m_textureBounds[1]) * stream.m_textureScaleZ;

	// Pick each tile's detail level. Tiles behind the camera or hidden by
	// the occlusion data are not drawn (level -1).
	LegoS32 indexCapacity = m_streamingIndexBuffer->m_count;
	TerrainTile* tile = p_terrain->m_tiles;
	LegoFloat depthBias = m_transform0x67c._43 - p_terrain->m_boundsBottom;
	LegoS32 topLevel = p_terrain->m_detailLevels - 1;
	TerrainVisibilityContext* visibility = p_terrain->m_occlusion;
	LegoS32 levelBias = 0;
	LegoS32 visibleTiles = 0;
	UpdateTerrainLodMetrics(p_terrain);
	if (m_unk0x4d0 <= 3) {
		// Low detail: one level coarser, and smaller index batches.
		topLevel--;
		indexCapacity >>= 3;
		levelBias = 1;
	}
	LegoS32 tileIndex;
	for (tileIndex = 0; tileIndex < p_terrain->m_tileCount; tileIndex++, tile++) {
		LegoFloat depth = tile->m_center.m_x * m_transform0x67c._13 + tile->m_center.m_y * m_transform0x67c._23 +
						  tile->m_center.m_z * m_transform0x67c._33 + depthBias;
		if ((*(LegoU32*) &depth & 0x80000000) != 0 ||
			(visibility->GetCellState(
				 tileIndex >> (*(LegoS32*) ((LegoU8*) visibility + 0xf0) & 0x1f),
				 tileIndex & *(LegoS32*) ((LegoU8*) visibility + 0xec)
			 ) &
			 7) != 0) {
			tile->m_level = -1;
			continue;
		}
		LegoS32 level = topLevel;
		const LegoFloat* distance = &p_terrain->m_detailDistances[topLevel];
		Vector3 projected;
		dispatch->m_transformStaticWorldView(&tile->m_center, &projected);
		LegoFloat distanceSquared =
			projected.m_y * projected.m_y + projected.m_z * projected.m_z + projected.m_x * projected.m_x;
		if (distanceSquared < *distance) {
			do {
				level--;
				distance--;
			} while (level > 0 && distanceSquared < *distance);
		}
		LegoS8 chosen = (LegoS8) (levelBias + level);
		LegoS8 finest = tile->m_topology >> 1;
		if (chosen >= finest) {
			chosen = finest;
		}
		tile->m_level = chosen;
		visibleTiles++;
	}
	if (visibleTiles > 0) {
		UpdateTerrainGridEdgeSelections(p_terrain);
		LegoS32 tileCount = p_terrain->m_tileCount;
		LegoS32 halfColumns = p_terrain->m_columns >> 1;
		LegoS32 halfRows = p_terrain->m_rows >> 1;
		LegoS32 vertexLimit = m_vertexBufferCapacity - 17 * 17;
		TerrainTile** order = p_terrain->m_tileOrder;
		LegoS32 textures[16];
		if (p_terrain->m_textureLayerCount > 0) {
			memcpy(textures, p_terrain->m_layerTextures, p_terrain->m_textureLayerCount * sizeof(LegoS32));
		}

		TerrainTile* batch[32];
		LegoS32 batchCount = 0;
		LegoS32 batchVertices = 0;
		LegoU32 indexCount = 0;
		LegoU32 vertexCount = 0;
		LegoS32 run = -1; // -1: open; 0: the next visible tile starts a new batch
		for (tileIndex = 0; tileIndex <= tileCount; tileIndex++, order++) {
			TerrainTile* current = NULL;
			if (tileIndex < tileCount) {
				current = *order;
				if (current->m_level < 0) {
					run &= (current->m_topology & 1) != 0 ? -1 : 0;
					continue;
				}
				if (run == -1) {
					run = (current->m_topology & 1) != 0 ? -1 : 0;
				}
				if (run != 0 && batchCount != 32 && batchVertices <= vertexLimit) {
					batch[batchCount++] = current;
					batchVertices += current->m_vertexGrids[current->m_level].m_rows *
									 current->m_vertexGrids[current->m_level].m_columns;
					continue;
				}
			}

			if (batchCount > 0) {
				DrawTerrainBatch(
					batch,
					batchCount,
					batchVertices,
					textures,
					indexCapacity,
					halfColumns,
					halfRows,
					&indexCount,
					&vertexCount
				);
				batchCount = 0;
				batchVertices = 0;
				vertexCount = 0;
				indexCount = 0;
			}
			run = -1;
			if (current != NULL) {
				batch[batchCount++] = current;
				batchVertices +=
					current->m_vertexGrids[current->m_level].m_rows * current->m_vertexGrids[current->m_level].m_columns;
			}
		}
	}

	DecompThiscallVoid(&dispatch->m_setAlphaBlendMode, this, 0);
	ApplyCachedRenderState((D3DRENDERSTATETYPE) 0x93, 0);
	ApplyCachedRenderState((D3DRENDERSTATETYPE) 0x91, 0);
	ApplyCachedRenderState((D3DRENDERSTATETYPE) 0x8d, 0);
	SetAmbientColorFloats(savedAmbient);
}

// STUB: LEGORACERS2 0x004eb530
void DisplayRenderer::BuildTerrainGridStream(
	LegoU8** p_vertexCursor,
	TerrainVertexGrid* p_grid,
	LegoS32 p_level,
	LegoU32* p_indexOffset,
	LegoU32* p_vertexBase,
	LegoS32 p_topology
)
{
	LegoS32 columns = p_grid->m_columns;
	LegoS32 rows = p_grid->m_rows;
	LegoS32 step = 1 << (p_level & 0x1f);
	LegoS32 scaledColumns = columns << (p_level & 0x1f);
	LegoS32 scaledRows = rows << (p_level & 0x1f);
	LegoU16 firstVertex = (LegoU16) *p_vertexBase;
	LegoU8* vertexCursor = *p_vertexCursor;
	TerrainVertex* sourceVertex = p_grid->m_vertices;

	LegoBool32 hardwareVertexProcessing = DecompThiscall(&m_vtable->m_usesHardwareVertexProcessing, this) == 1;
	for (LegoS32 streamRow = 0; streamRow < scaledRows; streamRow += step) {
		LegoFloat worldZ =
			(streamRow + g_terrainStreamScaleState.m_vertexOffsetZ) * g_terrainStreamScaleState.m_worldScaleZ;
		LegoFloat textureV = streamRow * g_terrainStreamScaleState.m_textureScaleZ;
		for (LegoS32 streamColumn = 0; streamColumn < scaledColumns; streamColumn += step) {
			LegoS32 normalX = (LegoS8) sourceVertex->m_unk0x02[0];
			LegoS32 normalY = (LegoS8) sourceVertex->m_unk0x02[1];
			LegoS32 normalZ = (LegoS8) sourceVertex->m_unk0x02[2];
			LegoU16 colorFlags = *(LegoU16*) ((LegoU8*) sourceVertex + 6);
			TerrainStreamVertex* output = (TerrainStreamVertex*) vertexCursor;
			// Retail scales x by the z scale as well.
			output->m_x =
				(streamColumn + g_terrainStreamScaleState.m_vertexOffsetX) * g_terrainStreamScaleState.m_worldScaleZ;
			output->m_y = (LegoS16) sourceVertex->m_height * g_terrainStreamScaleState.m_worldScaleY;
			output->m_z = worldZ;
			output->m_normalX = normalX * g_terrainStreamScaleState.m_normalScaleX;
			output->m_normalY = normalY * g_terrainStreamScaleState.m_normalScaleY;
			output->m_normalZ = normalZ * g_terrainStreamScaleState.m_normalScaleZ;
			if (hardwareVertexProcessing) {
				output->m_diffuse = g_terrainColorByFlags[colorFlags & 0x0f];
			}
			else {
				output->m_diffuse = ((LegoU32) colorFlags << 28) | 0x00ffffff;
			}
			output->m_textureU = streamColumn * g_terrainStreamScaleState.m_textureScaleX;
			output->m_textureV = textureV;
			vertexCursor += sizeof(TerrainStreamVertex);
			sourceVertex++;
		}
	}
	*p_vertexCursor = vertexCursor;

	RendererIndexBuffer* indexBuffer = m_streamingIndexBuffer;
	LegoU16* indices = (LegoU16*) (indexBuffer->m_data + *p_indexOffset * sizeof(LegoU16));
	LegoU16* firstNewIndex = indices;
	LegoU32 prefixCount = 0;
	if (*p_indexOffset != 0) {
		LegoU16 previousIndex = indices[-1];
		*indices++ = previousIndex;
		*indices++ = firstVertex;
		prefixCount = 2;
	}

	if (p_topology == 7) {
		for (LegoS32 indexRow = 0; indexRow < rows - 1; indexRow++) {
			if ((indexRow & 1) == 0) {
				for (LegoS32 indexColumn = 0; indexColumn < columns; indexColumn++) {
					*indices++ = firstVertex + indexRow * columns + indexColumn;
					*indices++ = firstVertex + (indexRow + 1) * columns + indexColumn;
				}
			}
			else {
				for (LegoS32 reverseColumn = columns - 1; reverseColumn >= 0; reverseColumn--) {
					*indices++ = firstVertex + indexRow * columns + reverseColumn;
					*indices++ = firstVertex + (indexRow + 1) * columns + reverseColumn;
				}
			}
			*indices = indices[-1];
			indices++;
		}
		*p_indexOffset += (LegoU32) (indices - firstNewIndex);
		*p_vertexBase += (LegoU32) (columns * rows);
		return;
	}

	LegoU16* segmentStart = indices - prefixCount;
	LegoU16* generatedStart = indices;
	LegoU32 nextTop = firstVertex;
	LegoU32 nextBottom = (LegoU16) (firstVertex + columns);
	LegoBool32 inHole = (p_grid->m_vertices[columns + 1].m_flags & 0x80) != 0;
	for (LegoS32 holeRow = 0; holeRow < rows - 1; holeRow++) {
		for (LegoS32 holeColumn = 0; holeColumn < columns - 1; holeColumn++) {
			LegoS32 flagIndex = (holeRow + 1) * columns + holeColumn + 1;
			LegoBool32 cellIsHole = (p_grid->m_vertices[flagIndex].m_flags & 0x80) != 0;
			if (cellIsHole != inHole) {
				inHole = cellIsHole;
				if (cellIsHole) {
					*indices++ = (LegoU16) nextTop;
					*indices++ = (LegoU16) nextBottom;
				}
				else if (indices > segmentStart) {
					LegoU16 previous = indices[-1];
					*indices++ = previous;
					*indices++ = (LegoU16) nextTop;
					*indices++ = (LegoU16) nextTop;
					*indices++ = (LegoU16) nextTop;
				}
			}
			if (!inHole) {
				*indices++ = (LegoU16) nextTop;
				*indices++ = (LegoU16) nextBottom;
			}
			nextTop++;
			nextBottom++;
		}
		if (!inHole) {
			*indices++ = (LegoU16) nextTop;
			*indices++ = (LegoU16) nextBottom;
		}
		nextTop++;
		nextBottom++;
		inHole = TRUE;
	}
	if (indices > generatedStart) {
		LegoU16 previousIndex = indices[-1];
		indices[0] = previousIndex;
		indices[1] = previousIndex;
		indices += 2;
		*p_indexOffset += (LegoU32) (indices - firstNewIndex);
	}
	*p_vertexBase += (LegoU32) (columns * rows);
}


static inline const RendererVertexBufferDispatch* VertexBufferSlots(RendererVertexBuffer* p_buffer)
{
	return (const RendererVertexBufferDispatch*) p_buffer->m_vtable;
}

// The terrain under a shadow: the tiles that the bounding box of the input
// points touches, cut down to the height samples inside the box, as a
// triangle list (two triangles per cell, split along the same diagonals as
// the drawn terrain, holes left out). p_outputPoint receives the terrain
// sample nearest to the box centre. p_mode 1 uses every tile's finest level;
// otherwise each tile's level drawn this frame, and hidden tiles are left out.
//
// Retail quirks kept: the 0.01 height offset is set per tile, so with every
// tile hidden the centre point reads an unset value; a tile whose clamped
// sample range is empty is not skipped (its vertex count goes negative).
// STUB: LEGORACERS2 0x004eb9d0
void __stdcall BuildTerrainGeometry(
	Terrain* p_terrain,
	Vector3* p_outputPoint,
	const Vector3* p_inputPoints,
	LegoS32 p_inputPointCount,
	RendererTerrainGeometryPacket* p_packet,
	LegoS32 p_mode
)
{
	LegoS32 vertexCount = 0;
	LegoS32 halfColumns = p_terrain->m_columns >> 1;
	LegoS32 halfRows = p_terrain->m_rows >> 1;
	Vector3Value minimum(2147483648.0f, 2147483648.0f, 2147483648.0f);
	Vector3 scale = p_terrain->m_scale;
	Vector3Value maximum(-2147483648.0f, -2147483648.0f, -2147483648.0f);
	RendererVertexBuffer* vertexBuffer = p_packet->m_vertexBuffer;
	RendererIndexBuffer* indexBuffer = p_packet->m_indexBuffer;
	LegoS32 maxVertices = DecompThiscall(&VertexBufferSlots(vertexBuffer)->m_getCount, vertexBuffer);
	LegoS32 vertexStride = DecompThiscall(&VertexBufferSlots(vertexBuffer)->m_getStride, vertexBuffer);
	p_packet->m_triangleCount = 0;
	p_packet->m_vertexCount = 0;
	LegoU16* indices = (LegoU16*) indexBuffer->m_data;
	LegoU16* firstIndex = indices;

	// Height samples per unit inside a tile (every tile has the same size).
	TerrainTile* firstTile = p_terrain->GetGridTile(0, 0);
	LegoFloat gridScaleX = 1.0f / (firstTile->m_corners[2][0] - firstTile->m_corners[0][0]);
	LegoFloat gridScaleZ = 1.0f / (firstTile->m_corners[4][2] - firstTile->m_corners[0][2]);

	// The bounds of the points in terrain space.
	for (LegoS32 i = 0; i < p_inputPointCount; i++) {
		Vector3 point = p_inputPoints[i];
		if (p_terrain->m_followsFrame == 1) {
			void* frame = p_terrain->m_frameSource;
			const Vector3* framePosition = (const Vector3*) DecompThiscallTable(
				*(const GameObjectComponentDispatch**) frame,
				&GameObjectComponentDispatch::m_getPosition,
				frame
			);
			point.m_x -= framePosition->m_x;
			point.m_y -= framePosition->m_y;
			point.m_z -= framePosition->m_z;
			point.FUN_004a4e00(&GetTerrainPlacement(p_terrain)->m_frameOrientation);
		}
		point.Subtract(&GetTerrainPlacement(p_terrain)->m_origin);
		if (minimum.m_x > point.m_x) {
			minimum.m_x = point.m_x;
		}
		if (minimum.m_y > point.m_y) {
			minimum.m_y = point.m_y;
		}
		if (minimum.m_z > point.m_z) {
			minimum.m_z = point.m_z;
		}
		if (maximum.m_x < point.m_x) {
			maximum.m_x = point.m_x;
		}
		if (maximum.m_y < point.m_y) {
			maximum.m_y = point.m_y;
		}
		if (maximum.m_z < point.m_z) {
			maximum.m_z = point.m_z;
		}
	}

	// The tiles under the corners, clamped to the grid; nothing is built
	// unless at least one corner lies on the terrain.
	LegoBool32 minimumInside = TRUE;
	LegoS32 minColumn = RoundFloatToInt(minimum.m_x * GetTerrainPlacement(p_terrain)->m_tilesPerUnitX - 0.5f);
	LegoS32 minRow = RoundFloatToInt(minimum.m_z * GetTerrainPlacement(p_terrain)->m_tilesPerUnitZ - 0.5f);
	if (minColumn < 0) {
		minColumn = 0;
		minimumInside = FALSE;
	}
	else if (minColumn >= p_terrain->m_tileColumns) {
		minColumn = p_terrain->m_tileColumns - 1;
		minimumInside = FALSE;
	}
	if (minRow < 0) {
		minRow = 0;
		minimumInside = FALSE;
	}
	else if (minRow >= p_terrain->m_tileRows) {
		minRow = p_terrain->m_tileRows - 1;
		minimumInside = FALSE;
	}
	LegoBool32 maximumInside = TRUE;
	LegoS32 maxColumn = RoundFloatToInt(maximum.m_x * GetTerrainPlacement(p_terrain)->m_tilesPerUnitX - 0.5f);
	LegoS32 maxRow = RoundFloatToInt(maximum.m_z * GetTerrainPlacement(p_terrain)->m_tilesPerUnitZ - 0.5f);
	if (maxColumn < 0) {
		maxColumn = 0;
		maximumInside = FALSE;
	}
	else if (maxColumn >= p_terrain->m_tileColumns) {
		maxColumn = p_terrain->m_tileColumns - 1;
		maximumInside = FALSE;
	}
	if (maxRow < 0) {
		maxRow = 0;
		maximumInside = FALSE;
	}
	else if (maxRow >= p_terrain->m_tileRows) {
		maxRow = p_terrain->m_tileRows - 1;
		maximumInside = FALSE;
	}
	if ((minimumInside | maximumInside) == FALSE) {
		return;
	}

	Vector3 center = minimum;
	center.m_x = (maximum.m_x + minimum.m_x) * 0.5f;
	center.m_z = (center.m_z + maximum.m_z) * 0.5f;
	minimum.m_x -= GetTerrainPlacement(p_terrain)->m_tileGridOrigin.m_x;
	minimum.m_z -= GetTerrainPlacement(p_terrain)->m_tileGridOrigin.m_z;
	maximum.m_x -= GetTerrainPlacement(p_terrain)->m_tileGridOrigin.m_x;
	maximum.m_z -= GetTerrainPlacement(p_terrain)->m_tileGridOrigin.m_z;

	LegoFloat heightOffset;
	for (LegoS32 tileRow = minRow; tileRow <= maxRow; tileRow++) {
		for (LegoS32 tileColumn = minColumn; tileColumn <= maxColumn; tileColumn++) {
			TerrainTile* tile = p_terrain->GetGridTile(tileColumn, tileRow);
			LegoS32 level;
			if (p_mode == 1) {
				level = 0;
			}
			else {
				level = tile->m_level;
				if (level <= -1) {
					continue; // hidden this frame
				}
			}

			// The tile's samples inside the box, widened by half a sample.
			TerrainVertexGrid* grid = &tile->m_vertexGrids[level];
			LegoS32 lastColumn = grid->m_columns - 1;
			LegoFloat columnScale = (LegoFloat) lastColumn;
			LegoS32 lastRow = grid->m_rows - 1;
			LegoFloat rowScale = (LegoFloat) lastRow;
			LegoS32 firstX = RoundFloatToInt((minimum.m_x - tile->m_corners[0][0]) * gridScaleX * columnScale - 0.5f);
			LegoS32 firstZ = RoundFloatToInt((minimum.m_z - tile->m_corners[0][2]) * gridScaleZ * rowScale - 0.5f);
			LegoS32 lastX = RoundFloatToInt((maximum.m_x - tile->m_corners[0][0]) * gridScaleX * columnScale + 0.5f);
			LegoS32 lastZ = RoundFloatToInt((maximum.m_z - tile->m_corners[0][2]) * gridScaleZ * rowScale + 0.5f);
			heightOffset = 0.01f;
			LegoFloat tileX = (LegoFloat) (tile->m_column - halfColumns);
			LegoFloat tileZ = (LegoFloat) (tile->m_row - halfRows);
			if (firstX < 0) {
				firstX = 0;
			}
			if (firstZ < 0) {
				firstZ = 0;
			}
			if (lastX > lastColumn) {
				lastX = lastColumn;
			}
			if (lastZ > lastRow) {
				lastZ = lastRow;
			}
			LegoS32 columnSpan = lastX - firstX;
			LegoS32 endVertex = vertexCount + (lastZ - firstZ + 1) * (columnSpan + 1);
			if (endVertex > maxVertices) {
				continue;
			}

			// The vertices, one per sample; a sample is 1 << level grid
			// steps of the finest level.
			Vector3* output =
				(Vector3*) DecompThiscall(&VertexBufferSlots(vertexBuffer)->m_getPosition, vertexBuffer, vertexCount);
			LegoS32 step = 1 << level;
			LegoS32 firstStep = firstX << level;
			LegoS32 lastStep = lastX << level;
			DecompThiscallVoid(&VertexBufferSlots(vertexBuffer)->m_setCursor, vertexBuffer, vertexCount);
			for (LegoS32 z = firstZ; z <= lastZ; z++) {
				TerrainVertex* source = &grid->m_vertices[grid->m_columns * z + firstX];
				LegoFloat worldZ = ((LegoFloat) (z << level) + tileZ) * scale.m_z;
				for (LegoS32 x = firstStep; x <= lastStep; x += step) {
					output->m_y = (LegoS16) source->m_height * scale.m_y + heightOffset;
					output->m_x = ((LegoFloat) x + tileX) * scale.m_x;
					output->m_z = worldZ;
					output = (Vector3*) ((LegoU8*) output + vertexStride);
					source++;
				}
			}

			// Each cell a (top left), b = a + 1, c (below a), d = c + 1.
			// Tiles with topology 0x0e/0x0f flip the diagonal on odd rows
			// and have no holes; the others skip cells whose lower-right
			// sample is flagged as a hole.
			if ((tile->m_topology & 0xfe) == 0x0e) {
				for (LegoS32 row = firstZ; row < lastZ; row++) {
					LegoS32 a = (row - firstZ) * (columnSpan + 1) + vertexCount;
					LegoS32 c = columnSpan + 1 + a;
					if ((row & 1) != 0) {
						for (LegoS32 x = firstX; x < lastX; x++) {
							*indices++ = (LegoU16) a;
							*indices++ = (LegoU16) c;
							c++;
							*indices++ = (LegoU16) c;
							*indices++ = (LegoU16) a;
							a++;
							*indices++ = (LegoU16) c;
							*indices++ = (LegoU16) a;
						}
					}
					else {
						for (LegoS32 x = firstX; x < lastX; x++) {
							*indices++ = (LegoU16) a;
							a++;
							*indices++ = (LegoU16) c;
							*indices++ = (LegoU16) a;
							*indices++ = (LegoU16) c;
							c++;
							*indices++ = (LegoU16) c;
							*indices++ = (LegoU16) a;
						}
					}
				}
			}
			else {
				for (LegoS32 row = firstZ; row < lastZ; row++) {
					LegoS32 a = (row - firstZ) * (columnSpan + 1) + vertexCount;
					LegoS32 c = columnSpan + 1 + a;
					TerrainVertex* lowerRight = &grid->m_vertices[grid->m_columns * (row + 1) + firstX + 1];
					for (LegoS32 x = firstX; x < lastX; x++) {
						if ((lowerRight->m_flags & 0x80) == 0) {
							*indices++ = (LegoU16) a;
							*indices++ = (LegoU16) c;
							*indices++ = (LegoU16) (a + 1);
							*indices++ = (LegoU16) c;
							*indices++ = (LegoU16) (c + 1);
							*indices++ = (LegoU16) (a + 1);
						}
						a++;
						c++;
						lowerRight++;
					}
				}
			}
			vertexCount = endVertex;
		}
	}
	p_packet->m_triangleCount = (LegoS16) ((indices - firstIndex) / 3);
	p_packet->m_vertexCount = (LegoS16) vertexCount;

	// The finest-level sample nearest to the centre of the box.
	LegoS32 centerColumn = RoundFloatToInt(center.m_x * GetTerrainPlacement(p_terrain)->m_tilesPerUnitX - 0.5f);
	LegoS32 centerRow = RoundFloatToInt(center.m_z * GetTerrainPlacement(p_terrain)->m_tilesPerUnitZ - 0.5f);
	if (centerColumn < 0) {
		centerColumn = 0;
	}
	else if (centerColumn >= p_terrain->m_tileColumns) {
		centerColumn = p_terrain->m_tileColumns - 1;
	}
	if (centerRow < 0) {
		centerRow = 0;
	}
	else if (centerRow >= p_terrain->m_tileRows) {
		centerRow = p_terrain->m_tileRows - 1;
	}
	TerrainTile* centerTile = p_terrain->GetGridTile(centerColumn, centerRow);
	center.m_x -= GetTerrainPlacement(p_terrain)->m_tileGridOrigin.m_x;
	center.m_z -= GetTerrainPlacement(p_terrain)->m_tileGridOrigin.m_z;
	TerrainVertexGrid* centerGrid = &centerTile->m_vertexGrids[0];
	LegoS32 lastColumn = centerGrid->m_columns - 1;
	LegoS32 lastRow = centerGrid->m_rows - 1;
	LegoS32 x = RoundFloatToInt((center.m_x - centerTile->m_corners[0][0]) * gridScaleX * lastColumn);
	LegoS32 z = RoundFloatToInt((center.m_z - centerTile->m_corners[0][2]) * gridScaleZ * lastRow);
	LegoFloat tileX = (LegoFloat) (centerTile->m_column - halfColumns);
	LegoFloat tileZ = (LegoFloat) (centerTile->m_row - halfRows);
	if (x < 0) {
		x = 0;
	}
	if (z < 0) {
		z = 0;
	}
	if (x > lastColumn) {
		x = lastColumn;
	}
	if (z > lastRow) {
		z = lastRow;
	}
	TerrainVertex* centerVertex = &centerGrid->m_vertices[centerGrid->m_columns * z + x];
	LegoFloat worldZ = ((LegoFloat) z + tileZ) * scale.m_z;
	p_outputPoint->m_y = (LegoS16) centerVertex->m_height * scale.m_y + heightOffset;
	p_outputPoint->m_x = ((LegoFloat) x + tileX) * scale.m_x;
	p_outputPoint->m_z = worldZ;
}
