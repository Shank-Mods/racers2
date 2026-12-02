#include "memory/memoryblock.h"
#include "scene/terrain/terrainocclusion.h"

#include "core/application/application.h"
#include "core/application/applicationdispatch.h"
#include "game/objects/gameobjectrenderprep.h"
#include "io/files/winfile.h"
#include "math/scalarutil.h"
#include "memory/memoryheap.h"
#include "physics/dynamics/physicallifecycle.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/draw/rendererdrawpacketview.h"
#include "render/models/modelresource.h"
#include "scene/terrain/terrain.h"

#include <math.h>
#include <new.h>
#include <stdlib.h>
#include <string.h>

__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_address);

// The terrain's occlusion determiner (PS2 OcclusionDeterminer). The ground
// is divided into square cells of m_tilesPerCell x m_tilesPerCell tiles (at
// most 32 x 32 cells); a quad tree of boxes covers them, and for every cell
// the "Occlusion Data" file stores which boxes can be seen from it (two bits
// per box and level). The renderer and the game objects read the map of the
// camera's cell each frame.
//
// "Occlusion Data" (version 3), written by the editor:
//   u32 version (3), u32 width, u32 depth (cells, must match the terrain),
//   the visibility maps (m_visibilityBytes: m_mapCount maps of every level's
//   ((width >> level) * (depth >> level) + 3) / 4 bytes),
//   then for each level the (width >> level) * (depth >> level) boxes
//   (TerrainOcclusionNode, 0x20 bytes each).
//
// Recovered: construction, destruction, the box bounds, the cell corners,
// loading and saving. CreateStaticInformation (0x004d4a50), which computes
// the visibility maps, is the editor's path and is still a guard.

static const LegoU32 g_terrainOcclusionVersion = 3;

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

// PS2 OcclusionDeterminer::OcclusionDeterminer. p_generate is non-zero only
// for the editor, which computes the visibility maps and writes the file.
// STUB: LEGORACERS2 0x004d2cb0
TerrainOcclusion::TerrainOcclusion(const LegoChar* p_path, Terrain* p_terrain, LegoS32 p_maxCells, LegoS32 p_generate)
{
	m_planeCount = 6;
	m_planes = m_cullingPlanes + (0x150 - 0x108);
	m_packet = NULL;
	m_unk0x1ac = 0;
	m_unk0x1b0 = 0;
	Application* application = GetApplication();
	if (application->m_vtable->m_developmentMode(application, NULL) == 0) {
		g_unk0x0067bafc = this;
	}
	m_raise = 10.0f;
	m_terrain = p_terrain;
	m_unk0x0c = 0;
	m_unk0xc8 = 5.0f;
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
	m_visibilityData = (LegoU8*) GetMemoryHeap()->Allocate(m_visibilityBytes, "Occlusion quad tree visibility data");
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
		ReleaseRendererDrawPacket((RendererDrawPacketView*) packet, NULL);
		FreeHeapMemory(packet);
		m_packet = NULL;
	}
	for (LegoS32 level = m_levelCount - 1; level >= 0; level--) {
		GetMemoryHeap()->Free(m_levelNodes[level]);
	}
	GetMemoryHeap()->Free(m_visibilityData);
	GetMemoryHeap()->Free(m_maps);
	if (m_hiddenTileMaps != NULL) {
		GetMemoryHeap()->Free(m_hiddenTileMaps);
	}
	if (m_hiddenTiles != NULL) {
		GetMemoryHeap()->Free(m_hiddenTiles);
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
					TerrainTile* tile = p_terrain->GetGridTile(
						m_tilesPerCell * column + tileColumn,
						m_tilesPerCell * row + tileRow
					);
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

// PS2 OcclusionDeterminer::CreateStaticInformation (retail 0x004d4a50,
// ~1.2 KB plus its own helpers): the editor's computation of the visibility
// maps ("Generating occlusion information, please wait ..."). The shipped
// game loads them from "Occlusion Data" instead, so this stays a guard.
void TerrainOcclusion::CreateStaticInformation(Terrain*)
{
	ReportUnfinishedFunction(0x004d4a50);
}

// The corners of the level-0 box over a tile, turned and moved into the
// world. Retail returns 1.
// STUB: LEGORACERS2 0x004d5c30
LegoBool32 TerrainOcclusion::GetCellCorners(LegoS32 p_column, LegoS32 p_row, Vector3* p_corners)
{
	LegoS32 index = ((p_row >> m_tileShift) << m_gridShift) + (p_column >> m_tileShift);
	m_levelNodes[0][index].GetCorners(p_corners, m_raise);
	for (LegoS32 corner = 0; corner < 8; corner++) {
		Matrix3 matrix;
		matrix.FUN_004a4d30(&m_orientation.m_x);
		p_corners[corner].FUN_004a4e00(&matrix);
		p_corners[corner].m_x += m_position.m_x;
		p_corners[corner].m_y += m_position.m_y;
		p_corners[corner].m_z += m_position.m_z;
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
// STUB: LEGORACERS2 0x004d5e50
void TerrainOcclusion::Save(const LegoChar* p_path)
{
	BOOL opened;
	WinFile file(p_path, 1, &opened);
	LegoS32 width = m_width;
	LegoS32 depth = m_depth;
	LegoU32 version = g_terrainOcclusionVersion;
	file.WriteExact(&version, sizeof(version));
	file.WriteExact(&m_width, sizeof(m_width));
	file.WriteExact(&m_depth, sizeof(m_depth));
	file.WriteExact(m_visibilityData, m_visibilityBytes);
	for (LegoS32 level = 0; level < m_levelCount; level++) {
		file.WriteExact(m_levelNodes[level], depth * width * sizeof(TerrainOcclusionNode));
		width >>= 1;
		depth >>= 1;
	}
}

// Reads "Occlusion Data"; fails on a missing file, another version or other
// cell counts.
// STUB: LEGORACERS2 0x004d5f30
LegoBool32 TerrainOcclusion::Load(const LegoChar* p_path)
{
	BOOL opened;
	WinFile file(p_path, 0, &opened);
	if (opened == FALSE) {
		return FALSE;
	}
	LegoU32 version;
	file.Read(&version, sizeof(version), 1);
	if (version != g_terrainOcclusionVersion) {
		return FALSE;
	}
	LegoS32 width;
	LegoS32 depth;
	file.Read(&width, sizeof(width), 1);
	file.Read(&depth, sizeof(depth), 1);
	if (width != m_width || depth != m_depth) {
		return FALSE;
	}
	file.Read(m_visibilityData, m_visibilityBytes, 1);
	for (LegoS32 level = 0; level < m_levelCount; level++) {
		file.Read(m_levelNodes[level], depth * width * sizeof(TerrainOcclusionNode), 1);
		width >>= 1;
		depth >>= 1;
	}
	return TRUE;
}
