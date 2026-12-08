#ifndef LR2_TERRAIN_H
#define LR2_TERRAIN_H

#include "math/vector3.h"
#include "scene/terrain/terrainvertexgrid.h"
#include "types.h"

#include <stddef.h>

struct CollisionSimpleTriangles;
struct SourceVertexBuffer;
class TerrainVisibilityContext;

struct TerrainTile {
	Vector3 m_center;                  // 0x00
	LegoS16 m_column;                  // 0x0c
	LegoS16 m_row;                     // 0x0e
	LegoFloat m_corners[8][4];         // 0x10, bounding box corners (x, y, z, unused)
	TerrainVertexGrid m_vertexGrids[4]; // 0x90, one per detail level
	LegoU8 m_unk0x110[0x118 - 0x110];
	LegoS8 m_layerTextures[4]; // 0x118, indexes into the terrain's layer textures
	LegoS8 m_level;            // 0x11c, detail level drawn this frame (-1: hidden)
	LegoU8 m_unk0x11d;
	LegoS8 m_topology; // 0x11e, bit 0: same textures as the tile before it in the draw order; the rest: the finest level
	LegoS8 m_layerCount; // 0x11f
};

DECOMP_SIZE_ASSERT(TerrainTile, 0x120);
DECOMP_STATIC_ASSERT(offsetof(TerrainTile, m_layerTextures) == 0x118);

class Terrain {
public:
	LegoBool32 GetCellVertices(LegoS32 p_column, LegoS32 p_row, Vector3* p_vertices) const;
	Vector3* GetMinimumBounds(Vector3* p_result) const;
	Vector3* GetMaximumBounds(Vector3* p_result) const;
	TerrainVertex* GetVertex(LegoS32 p_column, LegoS32 p_row) const;
	TerrainTile* GetTile(LegoS32 p_column, LegoS32 p_row) const;
	TerrainTile* GetGridTile(LegoS32 p_tileColumn, LegoS32 p_tileRow) const;
	LegoBool32 GetCellRange(
		const Vector3* p_position,
		LegoFloat p_radius,
		LegoS32* p_minColumn,
		LegoS32* p_minRow,
		LegoS32* p_maxColumn,
		LegoS32* p_maxRow
	) const;
	LegoBool32 FillCollisionVertices(
		CollisionSimpleTriangles* p_shape,
		LegoS32 p_minColumn,
		LegoS32 p_minRow,
		LegoS32 p_maxColumn,
		LegoS32 p_maxRow,
		LegoFloat p_bottom
	); // 0x004c46e0
	void FillCollisionTriangles(CollisionSimpleTriangles* p_shape, LegoS32 p_columns, LegoS32 p_rows, LegoFloat p_bottom);
	void UpdateLodMetrics();
	void FillCollisionCells(
		CollisionSimpleTriangles* p_shape,
		LegoS32 p_minColumn,
		LegoS32 p_minRow,
		LegoS32 p_maxColumn,
		LegoS32 p_maxRow,
		LegoFloat p_bottom
	); // 0x004c4bf0
	void FillCollisionMesh(CollisionSimpleTriangles* p_shape, const Vector3* p_center, LegoFloat p_radius);
	LegoBool32 ProjectToSurface(
		const Vector3* p_worldPosition,
		Vector3* p_surfacePosition,
		Vector3* p_worldNormal
	) const;
	// The positions of one tile's height samples at a detail level (all four
	// corners only for level -1). Defined in terrainocclusion.cpp.
	void AddTileVertexPositions(
		SourceVertexBuffer* p_buffer,
		LegoS32 p_level,
		LegoS32 p_tileColumn,
		LegoS32 p_tileRow,
		LegoS32* p_columns,
		LegoS32* p_rows
	) const; // 0x004ca880
	LegoBool32 IntersectSurfaceSegment(
		const Vector3* p_start,
		const Vector3* p_end,
		LegoFloat* p_fraction,
		Vector3* p_point,
		Vector3* p_normal
	); // 0x004d6160

	LegoU8 m_unk0x00[0x54];
	// A game object component (GameObjectComponentDispatch: position at slot
	// 0x14) that the terrain follows when m_followsFrame is 1.
	void* m_frameSource; // 0x54
	LegoU8 m_unk0x58[0x134 - 0x58];
	LegoS32 m_textureLayerCount; // 0x134
	Vector3 m_scale;             // 0x138
	LegoFloat m_inverseScaleX; // 0x144
	LegoFloat m_unk0x148;
	LegoFloat m_inverseScaleZ; // 0x14c
	LegoU8 m_unk0x150[0x15c - 0x150];
	LegoS32 m_columns;        // 0x15c
	LegoS32 m_rows;           // 0x160
	LegoFloat m_columnOrigin; // 0x164
	LegoFloat m_rowOrigin;    // 0x168
	LegoS32 m_minHeight;      // 0x16c
	LegoS32 m_maxHeight;      // 0x170
	LegoS32 m_followsFrame;   // 0x174, 1: points are first made relative to m_frameSource
	// 0x178: the terrain's placement (see TerrainPlacement in rendererterrain.cpp).
	LegoU8 m_placement[0x1bc - 0x178];
	LegoS32 m_tileColumns; // 0x1bc
	LegoS32 m_tileRows;    // 0x1c0
	LegoS32 m_tileCount;  // 0x1c4
	LegoS32 m_tileColumnSpan; // 0x1c8
	LegoS32 m_tileRowSpan;    // 0x1cc
	TerrainTile* m_tiles;     // 0x1d0
	LegoS32 m_detailLevels;   // 0x1d4
	LegoFloat m_detailDistances[5]; // 0x1d8, squared view distance below which a tile drops to the next finer level
	LegoFloat m_boundsBottom;       // 0x1ec, -half the largest tile size
	LegoU8 m_unk0x1f0[0x49f8 - 0x1f0];
	LegoFloat m_textureBounds[4]; // 0x49f8, x and z minimum, then maximum
	LegoU8 m_unk0x4a08[0x4a18 - 0x4a08];
	LegoS32 m_layerTextures[16]; // 0x4a18
	LegoS32 m_rockTexture;       // 0x4a58
	LegoU8 m_unk0x4a5c[4];
	LegoU8 m_ambientColor[4]; // 0x4a60, red, green, blue
	LegoU8 m_unk0x4a64[0x4a7c - 0x4a64];
	TerrainTile** m_tileOrder; // 0x4a7c, the tiles in draw order
	void* m_collisionModel;    // 0x4a80
	TerrainVisibilityContext* m_occlusion;      // 0x4a84

	// Partial layout; no complete object size is claimed (see TerrainObject).
};

DECOMP_STATIC_ASSERT(offsetof(Terrain, m_detailLevels) == 0x1d4);
DECOMP_STATIC_ASSERT(offsetof(Terrain, m_textureBounds) == 0x49f8);
DECOMP_STATIC_ASSERT(offsetof(Terrain, m_ambientColor) == 0x4a60);
DECOMP_STATIC_ASSERT(offsetof(Terrain, m_occlusion) == 0x4a84);

#endif // LR2_TERRAIN_H
