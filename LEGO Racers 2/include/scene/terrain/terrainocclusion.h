#ifndef LR2_TERRAINOCCLUSION_H
#define LR2_TERRAINOCCLUSION_H

#include "math/matrix3.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "types.h"

class Terrain;
struct ModelPrimitiveTextureRecord;
struct SourceVertexBuffer;

// The visibility states the generator stores per cell (two bits).
enum TerrainOcclusionState {
	e_occlusionVisible = 0,       // the cell's ground can be seen
	e_occlusionGroundHidden = 1,  // only things standing on it can be seen
	e_occlusionHidden = 2,        // nothing on it can be seen
	e_occlusionMixed = 3          // coarser level: the four finer cells differ
};

// One box of the occlusion quad tree (0x20 bytes). While the bounds are being
// built the first vector holds the minimum and the second the maximum.
struct TerrainOcclusionNode {
	Vector3 m_center;     // 0x00
	LegoFloat m_radius;   // 0x0c
	Vector3 m_halfExtent; // 0x10
	LegoU32 m_state;      // 0x1c, set per frame (8: look at the finer level)

	void GetCorners(Vector3* p_corners, LegoFloat p_raise) const;
};

DECOMP_SIZE_ASSERT(TerrainOcclusionNode, 0x20);

// The precomputed visibility of one quad tree level as seen from one cell:
// two bits per cell, rows of (1 << m_rowShift) cells.
struct TerrainOcclusionMap {
	LegoU32 GetState(LegoS32 p_column, LegoS32 p_row) const
	{
		LegoS32 index = (p_row << (LegoS8) m_rowShift) + p_column;
		return (m_bits[index >> 2] >> ((index & 3) * 2)) & 3;
	}

	void SetState(LegoS32 p_column, LegoS32 p_row, LegoU8 p_state)
	{
		LegoU32 index = (p_row << m_rowShift) + p_column;
		LegoU8* bits = &m_bits[index >> 2];
		LegoS32 shift = (index & 3) * 2;
		*bits = (*bits & ~(3 << shift)) | ((p_state & 3) << shift);
	}

	LegoU8* m_bits;   // 0x00
	LegoU8 m_level;    // 0x04
	LegoU8 m_rowShift; // 0x05
	LegoU8 m_unk0x06[2];
};

DECOMP_SIZE_ASSERT(TerrainOcclusionMap, 0x08);

// A tile that is not a plain full-detail tile (flags at +0x11e), in cell
// units, joined with its neighbours into groups.
struct TerrainOcclusionHiddenTile {
	LegoS32 m_column; // 0x00
	LegoS32 m_row;    // 0x04
	LegoS32 m_link;   // 0x08, first earlier neighbour (itself if none)
	LegoS32 m_group;  // 0x0c
};

DECOMP_SIZE_ASSERT(TerrainOcclusionHiddenTile, 0x10);

// The terrain's occlusion determiner (PS2 OcclusionDeterminer, 0x1b4 bytes),
// at TerrainObject +0x4a84. The renderer's terrain pass reads its cell
// states through TerrainVisibilityContext::GetCellState (0x004d42e0); the
// per-frame update is UpdateTerrainRegionVisibility (0x004d3a60).
class TerrainOcclusion {
public:
	TerrainOcclusion(const LegoChar* p_path, Terrain* p_terrain, LegoS32 p_maxCells, LegoS32 p_generate);
	~TerrainOcclusion();
	void ComputeNodeBounds(Terrain* p_terrain);
	void CreateStaticInformation(Terrain* p_terrain);
	void DetermineCellVisibility(Terrain* p_terrain, LegoS32 p_column, LegoS32 p_row, LegoS32 p_viewColumn, LegoS32 p_viewRow);
	LegoS32 TestCellVisibility(Terrain* p_terrain, LegoS32 p_column, LegoS32 p_row, LegoS32 p_viewColumn, LegoS32 p_viewRow);
	void BuildCellQuads(Terrain* p_terrain, LegoS32 p_column, LegoS32 p_row, LegoS32* p_quadCount);
	LegoBool32 IsPointBehindQuad(LegoS32 p_quad, const Vector3* p_point);
	LegoBool32 GetCellCorners(LegoS32 p_column, LegoS32 p_row, Vector3* p_corners);
	void Save(const LegoChar* p_path);
	LegoBool32 Load(const LegoChar* p_path);

	Terrain* m_terrain;                   // 0x000
	LegoU32 m_loaded;                     // 0x004
	LegoU32 m_rotated;                    // 0x008
	LegoU32 m_unk0x0c;                    // 0x00c
	Vector3 m_position;                   // 0x010
	Vector3 m_origin;                     // 0x01c
	Vector3 m_halfSize;                   // 0x028
	Quaternion m_orientation;             // 0x034
	Matrix3 m_inverseRotation;            // 0x044
	TerrainOcclusionNode* m_levelNodes[8]; // 0x068
	LegoS32 m_levelBytes[8];              // 0x088, visibility bytes of one map level
	LegoS32 m_gridShift;                  // 0x0a8, log2 of the level-0 width
	TerrainOcclusionMap* m_maps;          // 0x0ac, m_mapCount x m_levelCount
	TerrainOcclusionMap* m_currentMap;    // 0x0b0
	TerrainOcclusionMap* m_nextMap;       // 0x0b4
	LegoU8* m_visibilityData;             // 0x0b8
	LegoS32 m_mapCount;                   // 0x0bc, one per cell plus a last empty one
	LegoS32 m_levelCount;                 // 0x0c0
	LegoS32 m_visibilityBytes;            // 0x0c4
	LegoFloat m_viewerRaise;              // 0x0c8, added to the top of the viewing box (generation)
	LegoFloat m_raise;                    // 0x0cc, added to the top of each box
	LegoS32 m_width;                      // 0x0d0, cells
	LegoS32 m_depth;                      // 0x0d4
	LegoFloat m_cellWidth;                // 0x0d8
	LegoFloat m_cellDepth;                // 0x0dc
	LegoFloat m_inverseCellWidth;         // 0x0e0
	LegoFloat m_inverseCellDepth;         // 0x0e4
	LegoS32 m_tilesPerCell;               // 0x0e8
	LegoS32 m_tileRowMask;                // 0x0ec
	LegoS32 m_tileRowShift;               // 0x0f0
	LegoS32 m_tileShift;                  // 0x0f4, tile to cell
	TerrainOcclusionHiddenTile* m_hiddenTiles; // 0x0f8
	LegoS32 m_hiddenTileCount;            // 0x0fc
	TerrainOcclusionMap** m_hiddenTileMaps; // 0x100
	LegoS32 m_hiddenTileMapCount;         // 0x104
	LegoU8 m_cullingPlanes[0x198 - 0x108]; // 0x108
	void* m_planes;                       // 0x198, this + 0x150
	LegoS32 m_planeCount;                 // 0x19c
	ModelPrimitiveTextureRecord* m_packet; // 0x1a0
	LegoU32 m_unk0x1a4;                   // 0x1a4
	LegoU32 m_unk0x1a8;                   // 0x1a8
	SourceVertexBuffer* m_tileVertices;   // 0x1ac, generation only: one tile's height samples
	SourceVertexBuffer* m_quadVertices;   // 0x1b0, generation only: one cell's ground quads
};

DECOMP_SIZE_ASSERT(TerrainOcclusion, 0x1b4);

#endif // LR2_TERRAINOCCLUSION_H
