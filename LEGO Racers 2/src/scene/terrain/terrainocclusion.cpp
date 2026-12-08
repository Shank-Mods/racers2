#include "memory/memoryblock.h"
#include "scene/terrain/terrainocclusion.h"

#include "core/application/application.h"
#include "core/application/applicationdispatch.h"
#include "core/application/commandline.h"
#include "game/objects/gameobjectrenderprep.h"
#include "io/files/winfile.h"
#include "math/scalarutil.h"
#include "memory/memoryheap.h"
#include "physics/dynamics/physicallifecycle.h"
#include "platform/timing/systemclock.h"
#include "render/buffers/sourcevertexbuffer.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/draw/rendererdrawpacketview.h"
#include "render/models/modelresource.h"
#include "scene/terrain/terrain.h"

#include <math.h>
#include <new.h>
#include <stdlib.h>
#include <string.h>
#if LR2_SWAP_ON_LOAD
#include "io/files/assetbyteorder.h"
#endif

// The terrain's occlusion determiner (PS2 OcclusionDeterminer). The ground
// is divided into square cells of m_tilesPerCell x m_tilesPerCell tiles (at
// most 32 x 32 cells); a quad tree of boxes covers them, and for every cell
// the "Occlusion Data" file stores which boxes can be seen from it (two bits
// per box and level). The renderer and the game objects read the map of the
// camera's cell each frame.
//
// "Occlusion Data" (version 3), written by the generator:
//   u32 version (3), u32 width, u32 depth (cells, must match the terrain),
//   the visibility maps (m_visibilityBytes: m_mapCount maps of every level's
//   ((width >> level) * (depth >> level) + 3) / 4 bytes),
//   then for each level the (width >> level) * (depth >> level) boxes
//   (TerrainOcclusionNode, 0x20 bytes each).
//
// The generator (CreateStaticInformation, 0x004d4a50, and its helpers) is
// never run by the shipped game: both of cTerrain2's constructor calls pass
// p_generate = 0. The fork's "/generateocclusion" option turns it on; see
// docs/wip/dev-tools-occlusion.md.

static const LegoU32 g_terrainOcclusionVersion = 3;

// A hole tile (a tile whose ground is not drawn, flags at +0x11e not 0x0e or
// 0x0f) crossed by one of the generator's rays, in tile units.
struct TerrainOcclusionRayHole {
	LegoS32 m_column;     // 0x00
	LegoS32 m_row;        // 0x04
	LegoBool32 m_isFirst; // 0x08, no earlier hole next to it
	LegoU32 m_unk0x0c;    // 0x0c
};

DECOMP_SIZE_ASSERT(TerrainOcclusionRayHole, 0x10);

extern Terrain* g_activeTerrainObject;

// GLOBAL: LEGORACERS2 0x0067b868
static TerrainOcclusionRayHole g_occlusionRayHoles[32];

// GLOBAL: LEGORACERS2 0x0067ba6c
static LegoS32 g_occlusionRayHoleCount;

// The application's status line (dispatch slot +0x10, printf-like; retail's
// is a no-op).
typedef void(__cdecl* OcclusionStatusMessage)(Application*, const LegoChar*, ...);

LegoU32 __cdecl TraverseTerrainGridRay(
	LegoFloat p_startX,
	LegoFloat p_startY,
	LegoFloat p_deltaX,
	LegoFloat p_deltaY,
	LegoS32 p_width,
	LegoS32 p_height,
	LegoBool32(__cdecl* p_testCell)(LegoS32, LegoS32)
);

// PS2 Terrain2 (no symbol): writes the positions of one tile's height
// samples at detail level p_level into p_buffer, row by row, and returns the
// sample counts. Level -1 writes only the four corners of the finest level.
// Only occlusion generation calls it.
// STUB: LEGORACERS2 0x004ca880
void Terrain::AddTileVertexPositions(
	SourceVertexBuffer* p_buffer,
	LegoS32 p_level,
	LegoS32 p_tileColumn,
	LegoS32 p_tileRow,
	LegoS32* p_columns,
	LegoS32* p_rows
) const
{
	TerrainTile* tile = GetGridTile(p_tileColumn, p_tileRow);
	LegoS32 level = p_level < 0 ? 0 : p_level;
	const TerrainVertexGrid* grid = &tile->m_vertexGrids[level];
	const TerrainVertex* vertex = grid->m_vertices;
	LegoS32 originColumn = tile->m_column - (m_columns >> 1);
	LegoS32 originRow = tile->m_row - (m_rows >> 1);
	*p_columns = grid->m_columns;
	*p_rows = grid->m_rows;
	p_buffer->Rewind();

	Vector3 position;
	if (p_level == -1) {
		position.m_x = (LegoFloat) originColumn * m_scale.m_x;
		position.m_y = (LegoFloat) grid->m_vertices[0].m_height * m_scale.m_y;
		position.m_z = (LegoFloat) originRow * m_scale.m_z;
		p_buffer->AddPosition(&position);
		position.m_x = (LegoFloat) (originColumn + *p_columns - 1) * m_scale.m_x;
		position.m_y = (LegoFloat) grid->m_vertices[*p_columns - 1].m_height * m_scale.m_y;
		position.m_z = (LegoFloat) originRow * m_scale.m_z;
		p_buffer->AddPosition(&position);
		position.m_x = (LegoFloat) originColumn * m_scale.m_x;
		position.m_y = (LegoFloat) grid->m_vertices[(*p_rows - 1) * *p_columns].m_height * m_scale.m_y;
		position.m_z = (LegoFloat) (*p_rows + originRow - 1) * m_scale.m_z;
		p_buffer->AddPosition(&position);
		position.m_x = (LegoFloat) (*p_columns + originColumn - 1) * m_scale.m_x;
		position.m_y = (LegoFloat) grid->m_vertices[*p_rows * *p_columns - 1].m_height * m_scale.m_y;
		position.m_z = (LegoFloat) (*p_rows + originRow - 1) * m_scale.m_z;
		p_buffer->WritePosition(&position);
		return;
	}

	LegoS32 row = 0;
	while (row < *p_rows) {
		LegoS32 column = 0;
		while (column < *p_columns) {
			position.m_x = (LegoFloat) ((column << level) + originColumn) * m_scale.m_x;
			position.m_y = (LegoFloat) vertex->m_height * m_scale.m_y;
			position.m_z = (LegoFloat) (originRow + (row << level)) * m_scale.m_z;
			vertex += 1;
			p_buffer->AddPosition(&position);
			column += 1;
		}
		row++;
	}
}

// The terrain object's lifecycle (TerrainObject +0x54).
inline PhysicalLifecycleState* GetOcclusionTerrainLifecycle(Terrain* p_terrain)
{
	return *(PhysicalLifecycleState**) ((LegoU8*) p_terrain + 0x54);
}

// Retail clears the sign bit through memory.
inline LegoFloat AbsoluteOcclusionValue(LegoFloat p_value)
{
	*(LegoU32*) &p_value &= 0x7fffffff;
	return p_value;
}

inline LegoU8 GetOcclusionTileFlags(const TerrainTile* p_tile)
{
	return *((const LegoU8*) p_tile + 0x11e);
}

// Fork option, not in retail: "/generateocclusion" on the command line makes
// every terrain compute its visibility maps and write "Occlusion Data" again,
// as p_generate would.
static LegoBool32 IsOcclusionGenerationRequested()
{
	return FUN_004b4a60((LegoChar*) "/generateocclusion");
}

// PS2 OcclusionDeterminer::OcclusionDeterminer. With p_generate the
// visibility maps are computed and written to p_path instead of loaded;
// retail's two callers (in cTerrain2's setup) always pass 0.
// STUB: LEGORACERS2 0x004d2cb0
TerrainOcclusion::TerrainOcclusion(const LegoChar* p_path, Terrain* p_terrain, LegoS32 p_maxCells, LegoS32 p_generate)
{
	m_planeCount = 6;
	m_planes = m_cullingPlanes + (0x150 - 0x108);
	m_packet = NULL;
	m_tileVertices = NULL;
	m_quadVertices = NULL;
	Application* application = GetApplication();
	if (DecompThiscall(&application->m_vtable->m_developmentMode, application) == 0) {
		g_unk0x0067bafc = this;
	}
	m_raise = 10.0f;
	m_terrain = p_terrain;
	m_unk0x0c = 0;
	m_viewerRaise = 5.0f;
	PhysicalLifecycleState* lifecycle = GetOcclusionTerrainLifecycle(p_terrain);
	m_position = *DecompThiscall(&lifecycle->GetTransformDispatch()->m_position, lifecycle);
	lifecycle = GetOcclusionTerrainLifecycle(p_terrain);
	m_orientation.FromMatrix(DecompThiscall(&lifecycle->GetTransformDispatch()->m_rotation, lifecycle));

	m_width = p_terrain->m_tileColumns;
	m_depth = p_terrain->m_tileRows;
	LegoS32 largest = m_depth;
	if (m_width > largest) {
		largest = m_width;
	}
	if (largest > p_maxCells) {
		LegoS32 excess = largest - p_maxCells;
		m_width -= excess;
		m_depth -= excess;
	}
	m_tileRowMask = p_terrain->m_tileRows - 1;
	m_tileRowShift = CountTrailingZeroBits(p_terrain->m_tileRows);
	m_tileShift = CountTrailingZeroBits(p_terrain->m_tileColumns) - CountTrailingZeroBits(m_width);
	m_hiddenTileMaps = NULL;
	m_hiddenTiles = NULL;
	m_hiddenTileCount = 0;
	m_hiddenTileMapCount = 0;

	LegoS32 tileIndex;
	for (tileIndex = 0; tileIndex < p_terrain->m_tileCount; tileIndex++) {
		if ((GetOcclusionTileFlags(&p_terrain->m_tiles[tileIndex]) & 0xfe) != 0xe) {
			m_hiddenTileCount++;
		}
	}
	if (m_hiddenTileCount > 0) {
		m_hiddenTiles = (TerrainOcclusionHiddenTile*) GetMemoryHeap()->Allocate(
			m_hiddenTileCount * sizeof(TerrainOcclusionHiddenTile),
			"List of invisible terrain grids"
		);
		m_hiddenTileMaps = (TerrainOcclusionMap**) GetMemoryHeap()->Allocate(
			m_hiddenTileCount * sizeof(TerrainOcclusionMap*),
			"List of invisible terrain grids"
		);
		LegoS32 hidden = 0;
		LegoS32 tileRow;
		for (tileRow = 0; tileRow < p_terrain->m_tileRows; tileRow++) {
			for (LegoS32 tileColumn = 0; tileColumn < p_terrain->m_tileColumns; tileColumn++) {
				TerrainTile* tile = p_terrain->GetGridTile(tileColumn, tileRow);
				if ((GetOcclusionTileFlags(tile) & 0xfe) != 0xe) {
					m_hiddenTiles[hidden].m_column = tileColumn >> m_tileShift;
					m_hiddenTiles[hidden].m_row = tileRow >> m_tileShift;
					hidden++;
				}
			}
		}

		// Each tile links to the first earlier tile next to it; tiles that
		// link to themselves start a group.
		LegoS32 groupCount = 0;
		LegoS32 entry;
		for (entry = 0; entry < m_hiddenTileCount; entry++) {
			TerrainOcclusionHiddenTile* current = &m_hiddenTiles[entry];
			LegoS32 earlier;
			for (earlier = 0; earlier < entry; earlier++) {
				TerrainOcclusionHiddenTile* other = &m_hiddenTiles[earlier];
				if (abs(other->m_column - current->m_column) < 2 && abs(other->m_row - current->m_row) < 2) {
					break;
				}
			}
			current->m_link = earlier;
			if (entry == earlier) {
				current->m_group = groupCount;
				groupCount++;
			}
		}
		for (LegoS32 member = 0; member < m_hiddenTileCount; member++) {
			LegoS32 root = member;
			LegoS32 next = m_hiddenTiles[member].m_link;
			while (next != root) {
				root = next;
				next = m_hiddenTiles[next].m_link;
			}
			m_hiddenTiles[member].m_group = m_hiddenTiles[root].m_group;
		}
	}

	LegoS32 smallest = m_width;
	if (m_width >= m_depth) {
		smallest = m_depth;
	}
	if (smallest < 2) {
		return;
	}

	m_tilesPerCell = p_terrain->m_tileColumns / m_width;
	m_cellWidth = (LegoFloat) ((p_terrain->m_tileColumnSpan - 1) * m_tilesPerCell) * p_terrain->m_scale.m_x;
	m_cellDepth = (LegoFloat) ((p_terrain->m_tileRowSpan - 1) * m_tilesPerCell) * p_terrain->m_scale.m_z;
	m_inverseCellWidth = 1.0f / m_cellWidth;
	m_inverseCellDepth = 1.0f / m_cellDepth;
	Matrix3 rotation;
	rotation.FUN_004a4d30(&m_orientation.m_x);
	m_inverseRotation.FUN_004a5040(&rotation);

	LegoBool32 unrotated;
	if (m_orientation.m_w == 1.0f && AbsoluteOcclusionValue(-m_orientation.m_x) <= 0.0001f &&
		AbsoluteOcclusionValue(-m_orientation.m_y) <= 0.0001f &&
		AbsoluteOcclusionValue(-m_orientation.m_z) <= 0.0001f) {
		unrotated = TRUE;
	}
	else {
		unrotated = FALSE;
	}
	m_rotated = unrotated == FALSE;
	m_halfSize.m_x = (LegoFloat) m_width * m_cellWidth * 0.5f;
	m_halfSize.m_y = 0.0f;
	m_halfSize.m_z = (LegoFloat) m_depth * m_cellDepth * 0.5f;
	if (m_rotated == 1) {
		// A turned ground is tested in its own space.
		m_origin.m_x = m_halfSize.m_x;
		m_origin.m_y = 0.0f;
		m_origin.m_z = m_halfSize.m_z;
	}
	else {
		m_origin = m_position;
		m_origin.m_x -= m_halfSize.m_x;
		m_origin.m_y -= m_halfSize.m_y;
		m_origin.m_z -= m_halfSize.m_z;
	}

	m_levelCount = CountTrailingZeroBits(smallest) + 1;
	m_mapCount = m_depth * m_width + 1;
	m_visibilityBytes = 0;
	LegoS32 level;
	for (level = 0; level < m_levelCount; level++) {
		LegoS32 levelWidth = m_width >> (LegoS8) level;
		LegoS32 levelDepth = m_depth;
		// Retail computes the level's row shift here and discards it.
		CountTrailingZeroBits(levelWidth);
		m_levelBytes[level] = ((levelDepth >> (LegoS8) level) * levelWidth + 3) >> 2;
		m_visibilityBytes += m_levelBytes[level];
	}
	m_visibilityBytes *= m_mapCount;

	m_maps = (TerrainOcclusionMap*) GetMemoryHeap()->Allocate(
		m_levelCount * m_mapCount * sizeof(TerrainOcclusionMap),
		"Occlusion quad trees"
	);
	MemoryHeap* heap = GetMemoryHeap();
	m_visibilityData = (LegoU8*) heap->Allocate(m_visibilityBytes, "Occlusion quad tree visibility data");
	FillMemoryBlock(m_visibilityData, 0, m_visibilityBytes);
	TerrainOcclusionMap* map = m_maps;
	LegoU8* bits = m_visibilityData;
	for (LegoS32 mapIndex = 0; mapIndex < m_mapCount; mapIndex++) {
		for (LegoS32 mapLevel = 0; mapLevel < m_levelCount; mapLevel++) {
			map->m_bits = bits;
			map->m_level = (LegoU8) mapLevel;
			map->m_rowShift = (LegoU8) CountTrailingZeroBits(m_width >> mapLevel);
			map++;
			bits += m_levelBytes[mapLevel];
		}
	}
	// The last map (no cell) is the starting one.
	m_currentMap = m_maps + m_width * m_depth * m_levelCount;
	m_nextMap = m_currentMap;
	m_gridShift = CountTrailingZeroBits(m_width);

	LegoS32 nodeWidth = m_width;
	LegoS32 nodeDepth = m_depth;
	for (LegoS32 nodeLevel = 0; nodeLevel < m_levelCount; nodeLevel++) {
		m_levelNodes[nodeLevel] = (TerrainOcclusionNode*) GetMemoryHeap()->Allocate(
			nodeDepth * nodeWidth * sizeof(TerrainOcclusionNode),
			"Occlusion grid info"
		);
		nodeWidth >>= 1;
		nodeDepth >>= 1;
	}

	if (IsOcclusionGenerationRequested()) {
		p_generate = 1; // fork only
	}
	if (p_generate == 0) {
		m_loaded = Load(p_path);
		if (m_loaded == 0) {
			// Without the file nothing is hidden; retail makes no packet.
			ComputeNodeBounds(p_terrain);
			return;
		}
	}
	else {
		ComputeNodeBounds(p_terrain);
		CreateStaticInformation(p_terrain);
		Save(p_path);
		m_loaded = 1;
	}

	void* storage = AllocateHeapMemory(sizeof(ModelPrimitiveTextureRecord));
	m_packet = storage != NULL ? new (storage) ModelPrimitiveTextureRecord() : NULL;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	m_packet->m_vertexBuffer = DecompThiscall(&renderer->m_createVertexBuffer, g_displayRenderer, 1, 0x10, 0, 1);
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	m_packet->m_indexBuffer = DecompThiscall(&renderer->m_createIndexBuffer, g_displayRenderer, 0, 0x60);
}

// STUB: LEGORACERS2 0x004d34d0
TerrainOcclusion::~TerrainOcclusion()
{
	ModelPrimitiveTextureRecord* packet = m_packet;
	if (packet != NULL) {
		((RendererDrawPacketView*) packet)->ReleaseRendererDrawPacket();
		FreeHeapMemory(packet);
		m_packet = NULL;
	}
	for (LegoS32 level = m_levelCount - 1; level >= 0; level--) {
		MemoryHeap* heap = GetMemoryHeap();
		heap->Free(m_levelNodes[level]);
	}
	MemoryHeap* heap = GetMemoryHeap();
	heap->Free(m_visibilityData);
	GetMemoryHeap()->Free(m_maps);
	if (m_hiddenTileMaps != NULL) {
		MemoryHeap* heap = GetMemoryHeap();
		heap->Free(m_hiddenTileMaps);
	}
	if (m_hiddenTiles != NULL) {
		MemoryHeap* heap = GetMemoryHeap();
		heap->Free(m_hiddenTiles);
	}
	g_unk0x0067bafc = NULL;
}

// Fits each level-0 box around the corners of its cell's tiles, each coarser
// box around its four children, then turns them into centre, radius and
// half extents.
// STUB: LEGORACERS2 0x004d3590
void TerrainOcclusion::ComputeNodeBounds(Terrain* p_terrain)
{
	TerrainOcclusionNode* node = m_levelNodes[0];
	LegoS32 row;
	for (row = 0; row < m_depth; row++) {
		for (LegoS32 column = 0; column < m_width; column++, node++) {
			Vector3* minimum = &node->m_center;
			Vector3* maximum = &node->m_halfExtent;
			minimum->m_x = 2147483648.0f;
			minimum->m_z = 2147483648.0f;
			minimum->m_y = 2147483648.0f;
			maximum->m_x = -2147483648.0f;
			maximum->m_y = -2147483648.0f;
			maximum->m_z = -2147483648.0f;
			for (LegoS32 tileRow = 0; tileRow < m_tilesPerCell; tileRow++) {
				for (LegoS32 tileColumn = 0; tileColumn < m_tilesPerCell; tileColumn++) {
					TerrainTile* tile =
						p_terrain->GetGridTile(m_tilesPerCell * column + tileColumn, m_tilesPerCell * row + tileRow);
					for (LegoS32 corner = 0; corner < 8; corner++) {
						const LegoFloat* point = tile->m_corners[corner];
						if (!(minimum->m_x <= point[0])) {
							minimum->m_x = point[0];
						}
						if (!(minimum->m_y <= point[1])) {
							minimum->m_y = point[1];
						}
						if (!(minimum->m_z <= point[2])) {
							minimum->m_z = point[2];
						}
						if (maximum->m_x < point[0]) {
							maximum->m_x = point[0];
						}
						if (maximum->m_y < point[1]) {
							maximum->m_y = point[1];
						}
						if (maximum->m_z < point[2]) {
							maximum->m_z = point[2];
						}
					}
				}
			}
		}
	}

	LegoS32 level;
	for (level = 1; level < m_levelCount; level++) {
		TerrainOcclusionNode* parent = m_levelNodes[level];
		const TerrainOcclusionNode* children = m_levelNodes[level - 1];
		LegoS32 childShift = m_gridShift - (level - 1);
		for (LegoS32 parentRow = 0; parentRow < m_depth >> level; parentRow++) {
			for (LegoS32 parentColumn = 0; parentColumn < m_width >> level; parentColumn++, parent++) {
				Vector3* minimum = &parent->m_center;
				Vector3* maximum = &parent->m_halfExtent;
				minimum->m_x = 2147483648.0f;
				minimum->m_y = 2147483648.0f;
				minimum->m_z = 2147483648.0f;
				maximum->m_x = -2147483648.0f;
				maximum->m_y = -2147483648.0f;
				maximum->m_z = -2147483648.0f;
				for (LegoS32 childRow = 0; childRow < 2; childRow++) {
					for (LegoS32 childColumn = 0; childColumn < 2; childColumn++) {
						const TerrainOcclusionNode* child =
							&children[((childRow + parentRow * 2) << childShift) + parentColumn * 2 + childColumn];
						if (!(minimum->m_x <= child->m_center.m_x)) {
							minimum->m_x = child->m_center.m_x;
						}
						if (!(minimum->m_y <= child->m_center.m_y)) {
							minimum->m_y = child->m_center.m_y;
						}
						if (!(minimum->m_z <= child->m_center.m_z)) {
							minimum->m_z = child->m_center.m_z;
						}
						if (maximum->m_x < child->m_halfExtent.m_x) {
							maximum->m_x = child->m_halfExtent.m_x;
						}
						if (maximum->m_y < child->m_halfExtent.m_y) {
							maximum->m_y = child->m_halfExtent.m_y;
						}
						if (maximum->m_z < child->m_halfExtent.m_z) {
							maximum->m_z = child->m_halfExtent.m_z;
						}
					}
				}
			}
		}
	}

	for (LegoS32 boxLevel = 0; boxLevel < m_levelCount; boxLevel++) {
		TerrainOcclusionNode* box = m_levelNodes[boxLevel];
		for (LegoS32 boxRow = 0; boxRow < m_depth >> boxLevel; boxRow++) {
			for (LegoS32 boxColumn = 0; boxColumn < m_width >> boxLevel; boxColumn++, box++) {
				Vector3 half;
				half.m_x = (box->m_halfExtent.m_x - box->m_center.m_x) * 0.5f;
				half.m_y = (box->m_halfExtent.m_y - box->m_center.m_y) * 0.5f;
				half.m_z = (box->m_halfExtent.m_z - box->m_center.m_z) * 0.5f;
				box->m_center.m_x += half.m_x;
				box->m_center.m_y += half.m_y;
				box->m_center.m_z += half.m_z;
				box->m_halfExtent = half;
				box->m_radius = (LegoFloat) sqrt(half.m_y * half.m_y + half.m_z * half.m_z + half.m_x * half.m_x);
			}
		}
	}
}

// PS2 OcclusionDeterminer::CreateStaticInformation: computes every cell's
// visibility from every other cell (level 0), then each coarser level from
// its four finer cells, including the last map (no cell), whose level 0 stays
// all visible. Reports its progress on the application's status line.
// STUB: LEGORACERS2 0x004d4a50
void TerrainOcclusion::CreateStaticInformation(Terrain* p_terrain)
{
	Application* application = GetApplication();
	((OcclusionStatusMessage
	) application->m_vtable->m_action0x10)(application, "Generating occlusion information, please wait ...");
	SystemClock* clock = GetSystemClock();
	LegoFloat startTime = (LegoFloat) (LegoS32) clock->m_vtable->m_readMilliseconds();

	SourceVertexBuffer* buffer = (SourceVertexBuffer*) AllocateHeapMemory(sizeof(SourceVertexBuffer));
	m_quadVertices = buffer != NULL ? buffer->Create(1, 0x1000, 0, 4) : NULL;
	buffer = (SourceVertexBuffer*) AllocateHeapMemory(sizeof(SourceVertexBuffer));
	m_tileVertices = buffer != NULL ? buffer->Create(1, 0x121, 0, 4) : NULL;

	LegoS32 cellCount = m_width * m_depth;
	LegoS32 cellsDone = 0;
	for (LegoS32 viewRow = 0; viewRow < m_depth; viewRow++) {
		for (LegoS32 viewColumn = 0; viewColumn < m_width; viewColumn++) {
			for (LegoS32 row = 0; row < m_depth; row++) {
				for (LegoS32 column = 0; column < m_width; column++) {
					DetermineCellVisibility(p_terrain, column, row, viewColumn, viewRow);
				}
			}

			clock = GetSystemClock();
			LegoFloat fraction = (LegoFloat) cellsDone / cellCount;
			LegoFloat minutes =
				((LegoFloat) (LegoS32) clock->m_vtable->m_readMilliseconds() - startTime) * (1.0f / 60000.0f);
			if (minutes > 5.0f && fraction > 0.0f) {
				LegoFloat totalMinutes = 1.0f / fraction * minutes;
				application = GetApplication();
				((OcclusionStatusMessage) application->m_vtable->m_action0x10)(
					application,
					"Generating occlusion information, %0.1f%% complete, %0.0f minutes left",
					(double) (fraction * 100.0f),
					(double) (totalMinutes - totalMinutes * fraction)
				);
			}
			else {
				application = GetApplication();
				((OcclusionStatusMessage) application->m_vtable->m_action0x10)(
					application,
					"Generating occlusion information, %0.1f%% complete",
					(double) (fraction * 100.0f)
				);
			}
			cellsDone++;
		}
	}

	for (LegoS32 mapIndex = 0; mapIndex < m_mapCount; mapIndex++) {
		for (LegoS32 level = 1; level < m_levelCount; level++) {
			TerrainOcclusionMap* map = &m_maps[mapIndex * m_levelCount + level];
			const TerrainOcclusionMap* finer = map - 1;
			for (LegoS32 row = 0; row < m_depth >> level; row++) {
				for (LegoS32 column = 0; column < m_width >> level; column++) {
					LegoU32 state = finer->GetState(column * 2, row * 2);
					LegoBool32 uniform = TRUE;
					for (LegoS32 childRow = 0; childRow < 2; childRow++) {
						for (LegoS32 childColumn = 0; childColumn < 2; childColumn++) {
							if (finer->GetState(column * 2 + childColumn, row * 2 + childRow) != state) {
								uniform = FALSE;
							}
						}
					}
					if (uniform != TRUE) {
						state = e_occlusionMixed;
					}
					map->SetState(column, row, (LegoU8) state);
				}
			}
		}
	}

	buffer = m_tileVertices;
	if (buffer != NULL) {
		buffer->Destroy();
	}
	buffer = m_quadVertices;
	if (buffer != NULL) {
		buffer->Destroy();
	}
}

// Ray callback of DetermineCellVisibility (TraverseTerrainGridRay, tile
// units): remembers each hole tile the ray crosses, at most 32. Always goes on.
// Retail 0x004d4ec0 (inside the inventory entry at 0x004d4a50).
static LegoBool32 __cdecl CollectOcclusionRayHole(LegoS32 p_column, LegoS32 p_row)
{
	TerrainTile* tile = g_activeTerrainObject->GetGridTile(p_column, p_row);
	if ((GetOcclusionTileFlags(tile) & 0xfe) != 0xe && g_occlusionRayHoleCount < 32) {
		for (LegoS32 index = 0; index < g_occlusionRayHoleCount; index++) {
			if (g_occlusionRayHoles[index].m_column == p_column && g_occlusionRayHoles[index].m_row == p_row) {
				return TRUE;
			}
		}
		TerrainOcclusionRayHole* hole = &g_occlusionRayHoles[g_occlusionRayHoleCount++];
		hole->m_column = p_column;
		hole->m_row = p_row;
		hole->m_isFirst = FALSE;
	}
	return TRUE;
}

// The state of cell (p_column, p_row) seen from cell (p_viewColumn,
// p_viewRow), stored in the viewing cell's level-0 map. A cell sees itself.
// When the ground hides it, holes in the ground between the two cells (the
// 4 x 4 rays from the viewing cell's corners to the target's corners, on the
// tile grid) may let it through: a hole whose cell the viewer can see (one of
// the top-corner rays is clear) gives the target the state it has when seen
// from that hole's cell, if that is better.
// STUB: LEGORACERS2 0x004d4f40
void TerrainOcclusion::DetermineCellVisibility(
	Terrain* p_terrain,
	LegoS32 p_column,
	LegoS32 p_row,
	LegoS32 p_viewColumn,
	LegoS32 p_viewRow
)
{
	TerrainOcclusionMap* map = &m_maps[(m_width * p_viewRow + p_viewColumn) * m_levelCount];
	LegoS32 state;
	if (p_viewColumn == p_column && p_viewRow == p_row) {
		state = e_occlusionVisible;
	}
	else {
		g_activeTerrainObject = p_terrain;
		state = TestCellVisibility(p_terrain, p_column, p_row, p_viewColumn, p_viewRow);
		if (state != e_occlusionVisible) {
			g_occlusionRayHoleCount = 0;
			for (LegoS32 startCorner = 0; startCorner < 4; startCorner++) {
				for (LegoS32 endCorner = 0; endCorner < 4; endCorner++) {
					LegoFloat startX = (LegoFloat) ((p_viewColumn + (startCorner & 1)) << m_tileShift);
					LegoFloat startY = (LegoFloat) ((p_viewRow + (endCorner & 1)) << m_tileShift);
					LegoFloat endX = (LegoFloat) ((p_column + (startCorner >> 1)) << m_tileShift);
					LegoFloat endY = (LegoFloat) ((p_row + (endCorner >> 1)) << m_tileShift);
					TraverseTerrainGridRay(
						startX,
						startY,
						endX - startX,
						endY - startY,
						p_terrain->m_tileColumns,
						p_terrain->m_tileRows,
						CollectOcclusionRayHole
					);
				}
			}

			// Holes with no earlier hole next to them.
			LegoS32 firstCount = 0;
			for (LegoS32 hole = 0; hole < g_occlusionRayHoleCount; hole++) {
				LegoS32 earlier;
				for (earlier = 0; earlier < hole; earlier++) {
					if (abs(g_occlusionRayHoles[earlier].m_column - g_occlusionRayHoles[hole].m_column) < 2 &&
						abs(g_occlusionRayHoles[earlier].m_row - g_occlusionRayHoles[hole].m_row) < 2) {
						break;
					}
				}
				if (earlier == hole) {
					g_occlusionRayHoles[hole].m_isFirst = TRUE;
					firstCount++;
				}
			}

			if (firstCount > 0) {
				TerrainOcclusionNode* viewer = &m_levelNodes[0][(p_viewRow << m_gridShift) + p_viewColumn];
				for (LegoS32 index = 0; index < g_occlusionRayHoleCount; index++) {
					LegoS32 holeColumn = g_occlusionRayHoles[index].m_column >> m_tileShift;
					LegoS32 holeRow = g_occlusionRayHoles[index].m_row >> m_tileShift;
					TerrainOcclusionNode* holeNode = &m_levelNodes[0][(holeRow << m_gridShift) + holeColumn];
					Vector3 viewerCorners[8];
					Vector3 holeCorners[8];
					viewer->GetCorners(viewerCorners, m_viewerRaise);
					holeNode->GetCorners(holeCorners, 0.0f);
					LegoS32 from;
					for (from = 4; from < 8; from++) {
						LegoS32 to;
						for (to = 4; to < 8; to++) {
							LegoFloat fraction = 1.0f;
							Vector3 point;
							Vector3 normal;
							if (!p_terrain->IntersectSurfaceSegment(
									&viewerCorners[from],
									&holeCorners[to],
									&fraction,
									&point,
									&normal
								)) {
								break;
							}
						}
						if (to < 8) {
							break;
						}
					}
					if (from != 8) {
						LegoS32 throughHole = TestCellVisibility(p_terrain, p_column, p_row, holeColumn, holeRow);
						if (throughHole == e_occlusionVisible) {
							state = e_occlusionVisible;
							break;
						}
						if (throughHole == e_occlusionGroundHidden) {
							state = throughHole;
						}
					}
				}
			}
		}
	}
	map->SetState(p_column, p_row, (LegoU8) state);
}

// The state of cell (p_column, p_row) seen from cell (p_viewColumn,
// p_viewRow): hidden when the ground blocks every ray from the viewing box's
// top corners (raised by m_viewerRaise) to the target box's top corners
// raised by m_raise; ground hidden when it blocks every ray to the target
// box's own top corners, or when every viewing corner lies below every quad
// of the target's ground; visible otherwise.
// FUNCTION: LEGORACERS2 0x004d5310
LegoS32 TerrainOcclusion::TestCellVisibility(
	Terrain* p_terrain,
	LegoS32 p_column,
	LegoS32 p_row,
	LegoS32 p_viewColumn,
	LegoS32 p_viewRow
)
{
	TerrainOcclusionNode* viewer = &m_levelNodes[0][(p_viewRow << m_gridShift) + p_viewColumn];
	TerrainOcclusionNode* target = &m_levelNodes[0][(p_row << m_gridShift) + p_column];
	Vector3 viewerCorners[8];
	Vector3 targetCorners[8];
	viewer->GetCorners(viewerCorners, m_viewerRaise);
	target->GetCorners(targetCorners, m_raise);
	LegoFloat fraction;
	Vector3 point;
	Vector3 normal;
	LegoS32 from;
	for (from = 4; from < 8; from++) {
		LegoS32 to;
		for (to = 4; to < 8; to++) {
			fraction = 1.0f;
			if (!p_terrain
					 ->IntersectSurfaceSegment(&viewerCorners[from], &targetCorners[to], &fraction, &point, &normal)) {
				break;
			}
		}
		if (to < 8) {
			break;
		}
	}
	if (from == 8) {
		return e_occlusionHidden;
	}

	target->GetCorners(targetCorners, 0.001f);
	for (from = 4; from < 8; from++) {
		for (LegoS32 to = 4; to < 8; to++) {
			fraction = 1.0f;
			if (!p_terrain
					 ->IntersectSurfaceSegment(&viewerCorners[from], &targetCorners[to], &fraction, &point, &normal)) {
				goto groundRayClear;
			}
		}
	}
	return e_occlusionGroundHidden;

groundRayClear:
	LegoS32 quadCount;
	BuildCellQuads(p_terrain, p_column, p_row, &quadCount);
	for (LegoS32 quad = 0; quad < quadCount; quad++) {
		for (LegoS32 corner = 0; corner < 8; corner++) {
			if (!IsPointBehindQuad(quad, &viewerCorners[corner])) {
				return e_occlusionVisible;
			}
		}
	}
	return e_occlusionGroundHidden;
}

// Fills m_quadVertices with the ground quads of cell (p_column, p_row), four
// corners each (left-top, right-top, left-bottom, right-bottom), from the
// full-detail height samples of each of its tiles.
// STUB: LEGORACERS2 0x004d54f0
void TerrainOcclusion::BuildCellQuads(Terrain* p_terrain, LegoS32 p_column, LegoS32 p_row, LegoS32* p_quadCount)
{
	*p_quadCount = 0;
	m_quadVertices->Rewind();
	p_column <<= m_tileShift;
	p_row <<= m_tileShift;
	for (LegoS32 tileRow = 0; tileRow < m_tilesPerCell; tileRow++) {
		for (LegoS32 tileColumn = 0; tileColumn < m_tilesPerCell; tileColumn++) {
			LegoS32 columns;
			LegoS32 rows;
			p_terrain
				->AddTileVertexPositions(m_tileVertices, 0, p_column + tileColumn, p_row + tileRow, &columns, &rows);
			for (LegoS32 row = 0; row < rows - 1; row++) {
				for (LegoS32 column = 0; column < columns - 1; column++) {
					m_quadVertices->AddPosition(m_tileVertices->GetPosition(row * columns + column));
					m_quadVertices->AddPosition(m_tileVertices->GetPosition(row * columns + column + 1));
					m_quadVertices->AddPosition(m_tileVertices->GetPosition((row + 1) * columns + column));
					m_quadVertices->AddPosition(m_tileVertices->GetPosition((row + 1) * columns + column + 1));
					(*p_quadCount)++;
				}
			}
		}
	}
}

// Whether p_point lies on the inner (lower) side of the plane through
// p_corner and its two neighbours on a ground quad.
inline LegoBool32 IsPointBelowOcclusionTriangle(
	const Vector3* p_corner,
	const Vector3* p_next,
	const Vector3* p_previous,
	const Vector3* p_point
)
{
	Vector3 origin = *p_corner;
	Vector3 first = *p_next;
	Vector3 second = *p_previous;
	Vector3 offset = *p_point;
	first.m_x -= origin.m_x;
	first.m_y -= origin.m_y;
	first.m_z -= origin.m_z;
	second.m_x -= origin.m_x;
	second.m_y -= origin.m_y;
	second.m_z -= origin.m_z;
	offset.m_x -= origin.m_x;
	offset.m_y -= origin.m_y;
	offset.m_z -= origin.m_z;
	Vector3 normal;
	normal.m_z = first.m_y * second.m_x - second.m_y * first.m_x;
	normal.m_x = first.m_z * second.m_y - first.m_y * second.m_z;
	normal.m_y = second.m_z * first.m_x - first.m_z * second.m_x;
	return normal.m_z * offset.m_z + normal.m_y * offset.m_y + normal.m_x * offset.m_x < 0.0f;
}

// Whether p_point lies below all four corner triangles of ground quad
// p_quad in m_quadVertices, so it sees only the quad's underside.
// STUB: LEGORACERS2 0x004d5720
LegoBool32 TerrainOcclusion::IsPointBehindQuad(LegoS32 p_quad, const Vector3* p_point)
{
	const Vector3* leftTop = m_quadVertices->GetPosition(p_quad * 4);
	const Vector3* rightTop = m_quadVertices->GetPosition(p_quad * 4 + 1);
	const Vector3* leftBottom = m_quadVertices->GetPosition(p_quad * 4 + 2);
	const Vector3* rightBottom = m_quadVertices->GetPosition(p_quad * 4 + 3);
	if (!IsPointBelowOcclusionTriangle(leftTop, rightTop, leftBottom, p_point)) {
		return FALSE;
	}
	if (!IsPointBelowOcclusionTriangle(rightTop, rightBottom, leftTop, p_point)) {
		return FALSE;
	}
	if (!IsPointBelowOcclusionTriangle(rightBottom, leftBottom, rightTop, p_point)) {
		return FALSE;
	}
	if (!IsPointBelowOcclusionTriangle(leftBottom, leftTop, rightBottom, p_point)) {
		return FALSE;
	}
	return TRUE;
}

// The corners of the level-0 box over a tile, turned and moved into the
// world. Retail returns 1.
// FUNCTION: LEGORACERS2 0x004d5c30
LegoBool32 TerrainOcclusion::GetCellCorners(LegoS32 p_column, LegoS32 p_row, Vector3* p_corners)
{
	LegoS32 index;
	LegoS32 corner = 0;
	index = (p_column >> m_tileShift) + ((p_row >> m_tileShift) << m_gridShift);
	m_levelNodes[0][index].GetCorners(p_corners, m_raise);
	while (8 > corner) {
		Matrix3 matrix;
		matrix.FUN_004a4d30(&m_orientation.m_x);
		p_corners[corner].FUN_004a4e00(&matrix);
		p_corners[corner].m_x += m_position.m_x;
		p_corners[corner].m_y += m_position.m_y;
		p_corners[corner].m_z += m_position.m_z;
		corner++;
	}
	return TRUE;
}

// The eight corners of the box, with p_raise added to the top: bit 0 picks
// the maximum x, bit 2 the top, bit 1 the minimum z.
// STUB: LEGORACERS2 0x004d5da0
void TerrainOcclusionNode::GetCorners(Vector3* p_corners, LegoFloat p_raise) const
{
	LegoFloat minimumX = m_center.m_x - m_halfExtent.m_x;
	LegoFloat minimumY = m_center.m_y - m_halfExtent.m_y;
	LegoFloat minimumZ = m_center.m_z - m_halfExtent.m_z;
	LegoFloat maximumX = m_halfExtent.m_x + m_center.m_x;
	LegoFloat maximumY = m_center.m_y + m_halfExtent.m_y + p_raise;
	LegoFloat maximumZ = m_center.m_z + m_halfExtent.m_z;
	for (LegoS32 index = 0; index < 8; index++) {
		p_corners[index].m_x = (index & 1) != 0 ? maximumX : minimumX;
		p_corners[index].m_y = (index & 4) != 0 ? maximumY : minimumY;
		p_corners[index].m_z = (index & 2) != 0 ? minimumZ : maximumZ;
	}
}

// Writes "Occlusion Data" (editor path). Retail does not check the open.
// FUNCTION: LEGORACERS2 0x004d5e50
void TerrainOcclusion::Save(const LegoChar* p_path)
{
	BOOL opened;
	WinFile file(p_path, 1, &opened);
	LegoS32 width = m_width;
	LegoS32 depth = m_depth;
	LegoU32 version = g_terrainOcclusionVersion;
#if LR2_SWAP_ON_LOAD
	// The file stays little-endian: the header from swapped copies, each
	// level's nodes swapped for the write and back.
	LegoU32 fileWidth = ByteSwap32((LegoU32) m_width);
	LegoU32 fileDepth = ByteSwap32((LegoU32) m_depth);
	version = ByteSwap32(version);
	file.WriteExact(&version, sizeof(version));
	file.WriteExact(&fileWidth, sizeof(fileWidth));
	file.WriteExact(&fileDepth, sizeof(fileDepth));
	file.WriteExact(m_visibilityData, m_visibilityBytes);
	for (LegoS32 level = 0; level < m_levelCount; level++) {
		SwapOcclusionNodes(m_levelNodes[level], depth * width);
		file.WriteExact(m_levelNodes[level], depth * width * sizeof(TerrainOcclusionNode));
		SwapOcclusionNodes(m_levelNodes[level], depth * width);
		width >>= 1;
		depth >>= 1;
	}
#else
	file.WriteExact(&version, sizeof(version));
	file.WriteExact(&m_width, sizeof(m_width));
	file.WriteExact(&m_depth, sizeof(m_depth));
	file.WriteExact(m_visibilityData, m_visibilityBytes);
	for (LegoS32 level = 0; level < m_levelCount; level++) {
		file.WriteExact(m_levelNodes[level], depth * width * sizeof(TerrainOcclusionNode));
		width >>= 1;
		depth >>= 1;
	}
#endif
}

// Reads "Occlusion Data"; fails on a missing file, another version or other
// cell counts.
// FUNCTION: LEGORACERS2 0x004d5f30
LegoBool32 TerrainOcclusion::Load(const LegoChar* p_path)
{
	BOOL opened;
	WinFile file(p_path, 0, &opened);
	if (opened == FALSE) {
		return FALSE;
	}
	LegoU32 version;
	file.Read(&version, sizeof(version), 1);
#if LR2_SWAP_ON_LOAD
	version = ByteSwap32(version);
#endif
	if (version != g_terrainOcclusionVersion) {
		return FALSE;
	}
	LegoS32 width;
	LegoS32 depth;
	file.Read(&width, sizeof(width), 1);
	file.Read(&depth, sizeof(depth), 1);
#if LR2_SWAP_ON_LOAD
	width = (LegoS32) ByteSwap32((LegoU32) width);
	depth = (LegoS32) ByteSwap32((LegoU32) depth);
#endif
	if (width != m_width || depth != m_depth) {
		return FALSE;
	}
	file.Read(m_visibilityData, m_visibilityBytes, 1);
	for (LegoS32 level = 0; level < m_levelCount; level++) {
		file.Read(m_levelNodes[level], depth * width * sizeof(TerrainOcclusionNode), 1);
#if LR2_SWAP_ON_LOAD
		SwapOcclusionNodes(m_levelNodes[level], depth * width);
#endif
		width >>= 1;
		depth >>= 1;
	}
	return TRUE;
}
