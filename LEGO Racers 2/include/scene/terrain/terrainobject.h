#ifndef LR2_TERRAINOBJECT_H
#define LR2_TERRAINOBJECT_H

#include "core/strings/charbuffer128.h"
#include "decomp.h"
#include "game/objects/gamemanager.h"
#include "math/matrix3.h"
#include "math/vector3.h"
#include "physics/dynamics/physicallifecycle.h"
#include "scene/terrain/terrain.h"
#include "types.h"

#include <stddef.h>

class BitmapImage;
class TerrainOcclusion;
class WinFile;
struct ModelPrimitiveTextureRecord;

struct TerrainTransform {
	const void* m_dispatch;           // 0x00
	GameObject* m_owner;              // 0x04
	CollisionProxy* m_collisionProxy; // 0x08
	LegoU32 m_stateFlags;             // 0x0c
	LegoFloat m_rotation[4];          // 0x10
	Vector3 m_position;               // 0x20
	LegoFloat m_rotationMatrix[9];    // 0x2c
	LegoFloat m_scale[3];             // 0x50
};
DECOMP_SIZE_ASSERT(TerrainTransform, 0x5c);

// The tile range of one of the 256 distant-view regions (16 x 16). Each
// sits in the 8 bytes before its draw record, 0x48 apart from 0x1f8.
struct TerrainRegionBounds {
	LegoS16 m_firstTileColumn; // 0x00
	LegoS16 m_firstTileRow;    // 0x02
	LegoS16 m_endTileColumn;   // 0x04
	LegoS16 m_endTileRow;      // 0x06
};

// A ground surface type: what the cars read under their wheels (the record
// owner's slot +0x50 hands these out by index).
struct TerrainSurfaceMaterial {
	Vector3 m_values;  // 0x00
	LegoU8 m_color[4]; // 0x0c
	LegoS16 m_kind;    // 0x10
	LegoU16 m_flags;   // 0x12
};
DECOMP_SIZE_ASSERT(TerrainSurfaceMaterial, 0x14);

// Height point flag bits (TerrainVertex::m_flags) set from "newholes.tga":
// both mark a hole in the ground.
#define TERRAIN_POINT_HOLE 0x81
#define TERRAIN_POINT_HOLE_TILE 0x80

// The track's ground ("cTerrain2"; "cLegoTerrain" adds the game controller
// session hookup). See terrainobject.cpp.
struct TerrainObject : GameObject {
	TerrainObject(GameObjectTemplate* p_template);
	~TerrainObject();

	TerrainTransform m_transform;       // 0x058
	CharBuffer128 m_directory;          // 0x0b4
	LegoS32 m_textureLayerCount;        // 0x134
	Vector3 m_scale;                    // 0x138
	Vector3 m_inverseScale;             // 0x144
	Vector3 m_baseScale;                // 0x150, the template's scale before the height scale
	LegoS32 m_columns;                  // 0x15c
	LegoS32 m_rows;                     // 0x160
	LegoFloat m_columnOrigin;           // 0x164
	LegoFloat m_rowOrigin;              // 0x168
	LegoS32 m_minHeight;                // 0x16c
	LegoS32 m_maxHeight;                // 0x170
	LegoU32 m_rotated;                  // 0x174
	Vector3 m_offset;                   // 0x178
	Vector3 m_halfExtent;               // 0x184
	Matrix3 m_rotationMatrix;           // 0x190
	LegoFloat m_inverseSpanX;           // 0x1b4
	LegoFloat m_inverseSpanZ;           // 0x1b8
	LegoS32 m_tileColumns;              // 0x1bc
	LegoS32 m_tileRows;                 // 0x1c0
	LegoS32 m_tileCount;                // 0x1c4
	LegoS32 m_tileColumnSpan;           // 0x1c8
	LegoS32 m_tileRowSpan;              // 0x1cc
	TerrainTile* m_tiles;               // 0x1d0
	LegoS32 m_detailLevels;             // 0x1d4
	// 0x1d8: while the ground is built from the height map, the finest
	// detail level of a tile with holes (from the size of "newholes.tga";
	// -1 when there is none). The level metrics later reuse the field as
	// the first detail distance (Terrain::m_detailDistances).
	LegoS32 m_holeLevel;
	undefined m_unk0x1dc[0x1ec - 0x1dc];
	LegoFloat m_boundsBottom;           // 0x1ec, -half the largest tile size
	LegoFloat m_widestTile;             // 0x1f0, largest tile bounding-box diagonal
	LegoFloat m_largestTileRadius;      // 0x1f4, largest tile footprint diagonal (x, z)
	undefined m_unk0x1f8[0x200 - 0x1f8]; // first region's tile range
	undefined m_drawRecords[0x49f8 - 0x200]; // 256 records, 0x48 apart
	LegoFloat m_unk0x49f8[4];           // 0x49f8
	ModelPrimitiveTextureRecord* m_packet; // 0x4a08
	LegoS32 m_material;                 // 0x4a0c
	LegoS32 m_mippedMaterial;           // 0x4a10, material of the distant-view records
	LegoS32 m_mippedTexture;            // 0x4a14, never loaded (stays -1)
	LegoS32 m_layerTextures[16];        // 0x4a18
	LegoS32 m_rockTexture;              // 0x4a58
	LegoU32 m_materialRecord[7];        // 0x4a5c
	TerrainVertex* m_heightData;        // 0x4a78, the whole height map while the ground is built
	TerrainTile** m_tileOrder;          // 0x4a7c
	void* m_collisionModel;             // 0x4a80
	TerrainOcclusion* m_occlusion;      // 0x4a84
	LegoS16* m_offsetHeights;           // 0x4a88, "ModData.hmd" (kept in development mode)
	LegoU16* m_preOffsetHeights;        // 0x4a8c, heights before the offsets (development mode)
	LegoU32 m_surfaceTypes[16];         // 0x4a90, surface record index of each texture layer
	LegoU32 m_unk0x4ad0;                // 0x4ad0
	LegoU32 m_unk0x4ad4;                // 0x4ad4
	LegoU32 m_offsetHeightsChanged;     // 0x4ad8, an editor changed the offsets: saved at shutdown
	LegoU32 m_alternateOffsetHeights;   // 0x4adc, template flag bit 0: "ModData.hmd~"
	LegoU32 m_alternateHoles;           // 0x4ae0, template flag bit 2: "newholes.tga~"
	void* m_mip0Data;                   // 0x4ae4
	LegoS32 m_edgeLevels;               // 0x4ae8
	LegoS32 m_mipLevels;                // 0x4aec

	ModelPrimitiveTextureRecord* DrawRecord(LegoS32 p_index)
	{
		return (ModelPrimitiveTextureRecord*) ((LegoU8*) this + 0x200 + p_index * 0x48);
	}
	TerrainRegionBounds* RegionBounds(LegoS32 p_index)
	{
		return (TerrainRegionBounds*) ((LegoU8*) this + 0x1f8 + p_index * 0x48);
	}
	Terrain* AsTerrain() { return (Terrain*) this; }
	PhysicalLifecycleState* Lifecycle() { return (PhysicalLifecycleState*) m_lifecycle0x54; }
	const LifecycleTransformDispatch* LifecycleDispatch() { return Lifecycle()->GetTransformDispatch(); }

	// Building the ground from "HeightMap.tga" (development mode, or no
	// "TerrData.tdf"). See docs/wip/dev-tools-terrain.md.
	void CalcSurfaceNormal(Vector3* p_result, LegoS32 p_column, LegoS32 p_row);
	void LoadAlphaLevels(LegoU8** p_alphaLevels);
	void CreateGridInfo(LegoU8** p_alphaLevels);
	void CreateMip4Accels(WinFile* p_file);
	void GetVertexPosition(LegoS32 p_column, LegoS32 p_row, LegoU16 p_height, Vector3* p_result);
	void CreateMipLevels();
	void CreateMipEdges();
	void ComputeTileBounds();
	void BlendSurfaceMaterials(
		LegoS32 p_minColumn,
		LegoS32 p_minRow,
		LegoS32 p_maxColumn,
		LegoS32 p_maxRow,
		TerrainSurfaceMaterial* p_result
	);
	void FillLayerImageBlock(BitmapImage* p_image, LegoS32 p_tile, LegoU8 p_value);
	void ApplyOffsetHeights();
	void GetTerrainHoles();
	void WriteTerrainData();
	void ReadTerrainData();
	BOOL HasTerrainDataFile();
	void InitEditorData();
	void SaveOffsetHeights(LegoBool32 p_usePrimaryFile);
};
DECOMP_SIZE_ASSERT(TerrainObject, 0x4af0);
DECOMP_STATIC_ASSERT(offsetof(TerrainObject, m_tiles) == 0x1d0);
DECOMP_STATIC_ASSERT(offsetof(TerrainObject, m_holeLevel) == 0x1d8);
DECOMP_STATIC_ASSERT(offsetof(TerrainObject, m_unk0x49f8) == 0x49f8);
DECOMP_STATIC_ASSERT(offsetof(TerrainObject, m_materialRecord) == 0x4a5c);
DECOMP_STATIC_ASSERT(offsetof(TerrainObject, m_offsetHeights) == 0x4a88);
DECOMP_STATIC_ASSERT(offsetof(TerrainObject, m_surfaceTypes) == 0x4a90);
DECOMP_STATIC_ASSERT(offsetof(TerrainObject, m_offsetHeightsChanged) == 0x4ad8);
DECOMP_STATIC_ASSERT(offsetof(TerrainObject, m_mipLevels) == 0x4aec);

#endif // LR2_TERRAINOBJECT_H
