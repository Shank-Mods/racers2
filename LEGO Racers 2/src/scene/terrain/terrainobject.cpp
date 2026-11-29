#include "core/application/application.h"
#include "core/debug/diagnostics.h"
#include "core/strings/charbuffer128.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "io/files/winfile.h"
#include "math/matrix3.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "render/core/renderer.h"
#include "render/draw/rendererdrawpacketview.h"
#include "render/models/modelresource.h"
#include "render/resources/renderermaterialloading.h"
#include "render/terrain/rendererterrain.h"
#include "game/session/gamecontrollersession.h"
#include "scene/terrain/terrain.h"

#include <math.h>
#include <new.h>
#include <stdio.h>
#include <string.h>

__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_address);
void __fastcall CarDisplayLifecycleSetPosition(void* p_target, void*, const Vector3* p_position);
void __fastcall CarDisplayLifecycleSetRotation(void* p_target, void*, const LegoFloat* p_rotation);
const Vector3* __fastcall CarDisplayLifecycleGetPosition(void* p_target, void*);
const LegoFloat* __fastcall CarDisplayLifecycleGetAuxiliaryVector(void* p_target, void*);
const LegoFloat* __fastcall CarDisplayLifecycleGetRotation(void* p_target, void*);
void InitializeCollisionServices();

extern LegoFloat g_modelClipNear;
extern LegoFloat g_modelClipFar;

// The track's ground ("cLegoTerrain", built on the general "cTerrain2").
// The ground is split into tiles, each holding a grid of height points at up
// to four detail levels. The shipped game loads it ready-made from the
// track's "TerrData.tdf"; building it from "HeightMap.tga" is the editor's
// path. The renderer draws it (DisplayRenderer::DrawTerrain) through a model
// binding whose update queues the terrain.
//
// Stage one of the recovery: construction, setup, the cached-data reader and
// the renderable. The lookup-table builder (0x004c9fa0), the occlusion data
// (0x004d2cb0), the collision hookup (0x004f4d30), the height query
// (0x004cb6d0), shutdown (0x004c8fe0) and destruction (0x004c9210) are
// still guards.

struct TerrainTransform {
	const void* m_dispatch;      // 0x00
	GameObject* m_owner;         // 0x04
	CollisionProxy* m_collisionProxy; // 0x08
	LegoU32 m_stateFlags;        // 0x0c
	LegoFloat m_rotation[4];     // 0x10
	Vector3 m_position;          // 0x20
	LegoFloat m_rotationMatrix[9]; // 0x2c
	LegoFloat m_scale[3];        // 0x50
};
DECOMP_SIZE_ASSERT(TerrainTransform, 0x5c);

struct TerrainObject : GameObject {
	TerrainObject(GameObjectTemplate* p_template);

	TerrainTransform m_transform;       // 0x058
	CharBuffer128 m_directory;          // 0x0b4
	LegoS32 m_textureLayerCount;        // 0x134
	Vector3 m_scale;                    // 0x138
	Vector3 m_inverseScale;             // 0x144
	Vector3 m_baseScale;                // 0x150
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
	LegoS32 m_unk0x1d8;                 // 0x1d8
	undefined m_unk0x1dc[0x1ec - 0x1dc];
	LegoFloat m_boundsBottom;           // 0x1ec, -half the largest tile size
	LegoFloat m_widestTile;             // 0x1f0, largest tile bounding-box diagonal
	LegoFloat m_largestTileRadius;      // 0x1f4, largest tile footprint diagonal (x, z)
	undefined m_unk0x1f8[0x200 - 0x1f8];
	undefined m_drawRecords[0x49f8 - 0x200]; // 256 records, 0x48 apart
	LegoFloat m_unk0x49f8[4];           // 0x49f8
	ModelPrimitiveTextureRecord* m_packet; // 0x4a08
	LegoS32 m_material;                 // 0x4a0c
	LegoS32 m_unk0x4a10;                // 0x4a10
	LegoS32 m_unk0x4a14;                // 0x4a14
	LegoS32 m_layerTextures[16];        // 0x4a18
	LegoS32 m_rockTexture;              // 0x4a58
	LegoU32 m_materialRecord[7];        // 0x4a5c
	void* m_heightData;                 // 0x4a78
	TerrainTile** m_tileOrder;          // 0x4a7c
	void* m_collisionModel;             // 0x4a80
	void* m_occlusion;                  // 0x4a84
	LegoU32 m_unk0x4a88;                // 0x4a88
	LegoU32 m_unk0x4a8c;                // 0x4a8c
	LegoU32 m_unk0x4a90[16];            // 0x4a90
	LegoU32 m_unk0x4ad0;                // 0x4ad0
	LegoU32 m_unk0x4ad4;                // 0x4ad4
	LegoU32 m_unk0x4ad8;                // 0x4ad8
	LegoU32 m_unk0x4adc;                // 0x4adc
	LegoU32 m_unk0x4ae0;                // 0x4ae0
	void* m_mip0Data;                   // 0x4ae4
	LegoU32 m_unk0x4ae8;                // 0x4ae8
	LegoS32 m_mipLevels;                // 0x4aec

	ModelPrimitiveTextureRecord* DrawRecord(LegoS32 p_index)
	{
		return (ModelPrimitiveTextureRecord*) ((LegoU8*) this + 0x200 + p_index * 0x48);
	}
	Terrain* AsTerrain() { return (Terrain*) this; }
	BOOL HasTerrainDataFile();
	void ReadTerrainData();
};
DECOMP_SIZE_ASSERT(TerrainObject, 0x4af0);
DECOMP_STATIC_ASSERT(offsetof(TerrainObject, m_tiles) == 0x1d0);
DECOMP_STATIC_ASSERT(offsetof(TerrainObject, m_unk0x49f8) == 0x49f8);
DECOMP_STATIC_ASSERT(offsetof(TerrainObject, m_materialRecord) == 0x4a5c);

// Template fields read by the constructor, by offset (the record is 0x164
// bytes; only these are used).
static const LegoU32 g_terrainDirectoryOffset = 0x5c;
static const LegoU32 g_terrainGridScaleOffset = 0xe0;
static const LegoU32 g_terrainTileColumnsOffset = 0xec;
static const LegoU32 g_terrainTileRowsOffset = 0xf0;
static const LegoU32 g_terrainUnk0xf4Offset = 0xf4;
static const LegoU32 g_terrainMaterialOffset = 0x104;
static const LegoU32 g_terrainFlagsOffset = 0x120;
static const LegoU32 g_terrainUnk0x124Offset = 0x124;

static void InitializeTerrain(TerrainObject* p_terrain);
static void ShutDownTerrain(TerrainObject*);
static void* AddTerrainToCollision(TerrainObject*);
void __fastcall RegisterRendererTerrain(DisplayRenderer* p_renderer, void*, void* p_terrain);
static void __fastcall ConstructTerrainModelBinding(GameObjectModelBinding*, void*, GameObject*, const LegoChar*, const LegoFloat*, const LegoFloat*, LegoU32);
void ComputeTerrainTileBounds(TerrainObject* p_terrain);
static void AddTerrainTextureSlot(ModelPrimitiveTextureRecord* p_packet, LegoS32 p_texture);

GameObject* __fastcall DestroyLegoTerrain(GameObject* p_object, void*, LegoU32 p_flags);
void __fastcall InitializeLegoTerrain(GameObject* p_object, void*);
void __fastcall RemoveLegoTerrain(GameObject* p_object, void*);

struct TerrainObjectDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_unk0x50)(GameObject*, void*);
};

// Retail table 0x005319c0 (cLegoTerrain).
static const TerrainObjectDispatch g_legoTerrainDispatch = {
	{&DestroyLegoTerrain,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeLegoTerrain,
	 &GameObjectBaseTrue,
	 &GameObjectBaseZeroOneArgument,
	 &RemoveLegoTerrain,
	 &GameObjectBaseZero,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseDrawChild,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 &GameObjectBaseNoOpOneArgument},
	&GameObjectBaseZero
};

typedef void(__cdecl* TerrainTransformSlot)();
#define TERRAIN_SLOT(p_function) ((TerrainTransformSlot) (p_function))

static LegoU32 __fastcall QueryTerrainHeight(void* p_target, void*, LegoU32, LegoU32);
static GameObject* __fastcall DestroyLegoTerrainFromTransform(void* p_target, void*, LegoU32 p_flags);

// Retail table 0x00531970: the car display transform table with the height
// query at +0x0c and destruction through the owner at +0x48.
static const TerrainTransformSlot g_legoTerrainTransformDispatch[20] = {
	TERRAIN_SLOT(&GameObjectBaseZeroOneArgument),
	TERRAIN_SLOT(&GameObjectBaseZero),
	TERRAIN_SLOT(&GameObjectBaseTrue),
	TERRAIN_SLOT(&QueryTerrainHeight),
	TERRAIN_SLOT(&GameObjectBaseNoOpOneArgument),
	TERRAIN_SLOT(&CarDisplayLifecycleGetPosition),
	TERRAIN_SLOT(&CarDisplayLifecycleGetAuxiliaryVector),
	TERRAIN_SLOT(&CarDisplayLifecycleGetRotation),
	TERRAIN_SLOT(&CarDisplayLifecycleSetPosition),
	TERRAIN_SLOT(&CarDisplayLifecycleSetRotation),
	TERRAIN_SLOT(&GameObjectBaseZero),
	TERRAIN_SLOT(&GameObjectBaseZero),
	TERRAIN_SLOT(&GameObjectBaseZero),
	TERRAIN_SLOT(&GameObjectBaseZeroOneArgument),
	TERRAIN_SLOT(&GameObjectBaseNoOpOneArgument),
	TERRAIN_SLOT(&GameObjectBaseNoOpTwoArguments),
	TERRAIN_SLOT(&GameObjectBaseNoOp),
	TERRAIN_SLOT(&GameObjectBaseZeroTwoArguments),
	TERRAIN_SLOT(&DestroyLegoTerrainFromTransform),
	TERRAIN_SLOT(&GameObjectBaseNoOp)
};

#undef TERRAIN_SLOT

// The terrain's renderable: a model binding with no model whose update has
// the renderer draw the terrain (retail table 0x005367f0, update 0x004c8f90).
struct TerrainModelBinding : GameObjectModelBinding {
	TerrainObject* m_terrain; // 0xe4
};
DECOMP_SIZE_ASSERT(TerrainModelBinding, 0xe8);

static void __fastcall DrawTerrainBinding(GameObjectModelBinding* p_binding, void*);

static const GameObjectModelBindingDispatch g_terrainModelBindingDispatch = {
	&DestroyGameObjectModelBinding,
	&DrawTerrainBinding
};

// Retail 0x004c8f90 (inside the inventory entry at 0x004c8e90), profiled
// under the terrain's name.
static void __fastcall DrawTerrainBinding(GameObjectModelBinding* p_binding, void*)
{
	TerrainModelBinding* binding = (TerrainModelBinding*) p_binding;
	g_displayRenderer->DrawTerrain(binding->m_terrain->AsTerrain());
}

// STUB: LEGORACERS2 0x0044b170
static GameObject* ConstructLegoTerrain(void* p_storage, GameObjectTemplate* p_template)
{
	TerrainObject* terrain = new (p_storage) TerrainObject(p_template);
	terrain->m_vtable = &g_legoTerrainDispatch.m_base;
	terrain->m_transform.m_dispatch = g_legoTerrainTransformDispatch;
	return terrain;
}

// Retail 0x0044b190 runs the cTerrain2 destructor (0x004c9210).
// STUB: LEGORACERS2 0x0044b190
GameObject* __fastcall DestroyLegoTerrain(GameObject*, void*, LegoU32)
{
	ReportUnfinishedFunction(0x004c9210);
}

// STUB: LEGORACERS2 0x0044b1b0
void __fastcall InitializeLegoTerrain(GameObject* p_object, void*)
{
	InitializeTerrain((TerrainObject*) p_object);
	*(GameObject**) ((LegoU8*) g_gameControllerSession + 0x48) = p_object;
}

// Retail 0x0044b1d0 (slot +0x1c; inside the inventory entry at 0x0044b1b0).
void __fastcall RemoveLegoTerrain(GameObject* p_object, void*)
{
	ShutDownTerrain((TerrainObject*) p_object);
	*(GameObject**) ((LegoU8*) g_gameControllerSession + 0x48) = NULL;
}

// STUB: LEGORACERS2 0x004b98b0
static void* AddTerrainToCollision(TerrainObject*)
{
	InitializeCollisionServices();
	ReportUnfinishedFunction(0x004f4d30);
}

// Adds a terrain to the renderer's terrain list.
// FUNCTION: LEGORACERS2 0x004be5b0
void __fastcall RegisterRendererTerrain(DisplayRenderer* p_renderer, void*, void* p_terrain)
{
	RendererResourceWorkList* list = p_renderer->m_resourceWorkList;
	void** slot = (void**) ((LegoU8*) list->m_elements + list->m_stride * list->m_count);
	list->m_count++;
	*slot = p_terrain;
}

// The cTerrain2 base constructor: the transform from the record, 256 empty
// draw records, and the grid scale, tile layout, material and flags.
// STUB: LEGORACERS2 0x004c81e0
TerrainObject::TerrainObject(GameObjectTemplate* p_template) : GameObject(0x900, p_template, (LegoU8*) this + 0x58)
{
	const LegoU8* source = (const LegoU8*) p_template;
	m_transform.m_stateFlags = m_transform.m_stateFlags & ~1u;
	m_transform.m_owner = this;
	m_transform.m_collisionProxy = NULL;
	memcpy(m_transform.m_rotation, source + 0x40, sizeof(m_transform.m_rotation));
	memcpy(&m_transform.m_position, source + 0x34, sizeof(m_transform.m_position));
	memcpy(m_transform.m_scale, source + 0x50, sizeof(m_transform.m_scale));
	m_transform.m_stateFlags &= ~2u;
	((Quaternion*) m_transform.m_rotation)->Normalize();
	Matrix3 rotation;
	rotation.FUN_004a4d30(m_transform.m_rotation);
	memcpy(m_transform.m_rotationMatrix, rotation.m_values, sizeof(m_transform.m_rotationMatrix));

	m_unk0x1d8 = -1;
	m_maxHeight = -1;
	m_minHeight = -1;
	for (LegoS32 record = 0; record < 0x100; record++) {
		new (DrawRecord(record)) ModelPrimitiveTextureRecord();
	}
	m_material = -1;
	m_unk0x4a10 = -1;
	m_unk0x4a14 = -1;
	m_rockTexture = -1;
	m_packet = NULL;
	m_materialRecord[0] = 0;
	m_collisionModel = NULL;
	m_occlusion = NULL;
	m_unk0x4a88 = 0;
	m_unk0x4a8c = 0;
	m_unk0x4ad0 = 0;
	m_unk0x4ad4 = 0;
	m_unk0x4ad8 = 0;
	m_transform.m_dispatch = g_legoTerrainTransformDispatch;
	CarDisplayLifecycleSetPosition(&m_transform, NULL, (const Vector3*) (source + 0x34));
	CarDisplayLifecycleSetRotation(&m_transform, NULL, (const LegoFloat*) (source + 0x40));

	m_scale = *(const Vector3*) (source + g_terrainGridScaleOffset);
	m_inverseScale.m_x = 1.0f / m_scale.m_x;
	m_inverseScale.m_y = 1.0f / m_scale.m_y;
	m_inverseScale.m_z = 1.0f / m_scale.m_z;
	m_tileColumns = *(const LegoS32*) (source + g_terrainTileColumnsOffset);
	m_tileRows = *(const LegoS32*) (source + g_terrainTileRowsOffset);
	m_tileCount = m_tileRows * m_tileColumns;
	memcpy(m_unk0x49f8, source + g_terrainUnk0xf4Offset, sizeof(m_unk0x49f8));
	memcpy(&m_directory, source + g_terrainDirectoryOffset, 0x80);
	memcpy(m_materialRecord, source + g_terrainMaterialOffset, sizeof(m_materialRecord));
	m_materialRecord[0] = *(const LegoFloat*) &m_materialRecord[6] != 0.0f ? 1 : 0;
	LegoU32 flags = *(const LegoU32*) (source + g_terrainFlagsOffset);
	m_unk0x4adc = flags & 1;
	m_unk0x4ae0 = (flags >> 2) & 1;
	memcpy(m_unk0x4a90, source + g_terrainUnk0x124Offset, sizeof(m_unk0x4a90));
}

// cTerrain2's setup (PS2 Terrain2::InitialiseObject).
// STUB: LEGORACERS2 0x004c84c0
static void InitializeTerrain(TerrainObject* p_terrain)
{
	if ((p_terrain->m_flags & 0x800000) == 0) {
		CharBuffer128 path;
		void* storage = AllocateHeapMemory(sizeof(TerrainModelBinding));
		TerrainModelBinding* binding = NULL;
		if (storage != NULL) {
			LegoFloat position[3] = {0.0f, 0.0f, 0.0f};
			LegoFloat rotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};
			CharBuffer128 empty("");
			binding = (TerrainModelBinding*) storage;
			ConstructTerrainModelBinding(binding, NULL, p_terrain, empty.m_data, position, rotation, 0);
			binding->m_terrain = p_terrain;
			binding->m_vtable = &g_terrainModelBindingDispatch;
		}
		p_terrain->m_unk0x48 = binding;
		p_terrain->m_material = LoadRendererMaterial(
			g_displayRenderer,
			NULL,
			(const RendererMaterialProperties*) p_terrain->m_materialRecord,
			1
		);
		void* packetStorage = AllocateHeapMemory(sizeof(ModelPrimitiveTextureRecord));
		ModelPrimitiveTextureRecord* packet =
			packetStorage != NULL ? new (packetStorage) ModelPrimitiveTextureRecord() : NULL;
		p_terrain->m_packet = packet;
		packet->m_material = (LegoS16) p_terrain->m_material;

		LegoBool32 useCache = TRUE;
		if (GetApplication()->IsDevelopmentMode() != FALSE) {
			useCache = FALSE;
		}
		if (p_terrain->HasTerrainDataFile() == FALSE || useCache == FALSE) {
			// Counting "Texture%i.tga" / "Alpha%i.tga" layers and building the
			// ground from "HeightMap.tga" is the editor's path.
			ReportUnfinishedFunction(0x004c84c0);
		}
		p_terrain->ReadTerrainData();

		LegoChar name[0x80];
		p_terrain->m_directory.CopyPathWithSeparatorTo(path.m_data, "DRILLER_ROCK.TGA");
		p_terrain->m_rockTexture = g_displayRenderer->CreateTextureResource(path.m_data, 0, -1, 1, 1);
		for (LegoS32 layer = 0; layer < p_terrain->m_textureLayerCount; layer++) {
			sprintf(name, "Texture%i.tga", layer + 1);
			p_terrain->m_directory.CopyPathWithSeparatorTo(path.m_data, name);
			p_terrain->m_layerTextures[layer] = g_displayRenderer->CreateTextureResource(path.m_data, 0, -1, 1, 1);
		}
		AddTerrainTextureSlot(p_terrain->m_packet, p_terrain->m_layerTextures[0]);

		p_terrain->m_collisionModel = AddTerrainToCollision(p_terrain);
		ReportUnfinishedFunction(0x004d2cb0); // collision proxy, occlusion data, tile bounds
	}
	ReportUnfinishedFunction(0x004c84c0);
}

// STUB: LEGORACERS2 0x004c8e90
static void __fastcall ConstructTerrainModelBinding(
	GameObjectModelBinding* p_binding,
	void*,
	GameObject* p_owner,
	const LegoChar* p_path,
	const LegoFloat* p_position,
	const LegoFloat* p_rotation,
	LegoU32 p_flags
)
{
	p_binding->m_owner = p_owner;
	p_binding->m_model = NULL;
	memcpy(p_binding->m_path, p_path, sizeof(p_binding->m_path));
	memcpy(p_binding->m_rotation, p_rotation, sizeof(p_binding->m_rotation));
	memcpy(p_binding->m_position, p_position, sizeof(p_binding->m_position));
	p_binding->m_boundMinimumX = -1;
	p_binding->m_boundMinimumY = -1;
	p_binding->m_boundMinimumZ = 0xffff;
	p_binding->m_layer = 0xf;
	p_binding->m_alpha = 3;
	p_binding->m_unk0xC0 = 0;
	p_binding->m_flags = ((p_binding->m_flags & 0xffffffc8) ^ (p_flags & 1)) | 8;
	p_binding->m_clipScale = 1.0f / (g_modelClipFar - g_modelClipNear);
	p_binding->m_clipNear = g_modelClipNear;
	p_binding->m_clipFar = g_modelClipFar;
	p_binding->m_bounds = NULL;
	p_binding->m_unk0xD4 = 0xffffffff;
	p_binding->m_unk0xD8 = 0;
	p_binding->m_unk0xDC = 0;
	p_binding->m_unk0xE0 = 0;
	p_binding->m_vtable = &g_gameObjectModelBindingDispatch;
}

// Finds the largest tile radius and the widest tile, then the detail metrics.
// STUB: LEGORACERS2 0x004cb470
void ComputeTerrainTileBounds(TerrainObject* p_terrain)
{
	LegoFloat largest = 0.0f;
	LegoFloat widest = 0.0f;
	LegoU8* tile = (LegoU8*) p_terrain->m_tiles + 0x10;
	for (LegoS32 count = p_terrain->m_tileCount; count > 0; count--, tile += 0x120) {
		const Vector3* minimum = (const Vector3*) tile;
		const Vector3* maximum = (const Vector3*) (tile + 0x70);
		LegoFloat dx = maximum->m_x - minimum->m_x;
		LegoFloat dy = maximum->m_y - minimum->m_y;
		LegoFloat dz = maximum->m_z - minimum->m_z;
		LegoFloat size = (LegoFloat) sqrt(dy * dy + dx * dx + dz * dz);
		if (widest < size) {
			widest = size;
		}
		LegoFloat footprint = (LegoFloat) sqrt(dx * dx + dz * dz);
		if (largest < footprint) {
			largest = footprint;
		}
	}
	p_terrain->m_largestTileRadius = largest;
	p_terrain->m_widestTile = widest;
	p_terrain->m_boundsBottom = -(widest * 0.5f);
	UpdateTerrainLodMetrics(p_terrain->AsTerrain());
}

// Reads the ready-made ground: header, height points for every tile at each
// detail level, edge data, the tiles themselves, and the texture order, then
// turns the stored offsets into pointers (PS2 Terrain2::ReadTerrainData).
// STUB: LEGORACERS2 0x004cc300
void TerrainObject::ReadTerrainData()
{
	CharBuffer128 path;
	m_directory.CopyPathWithSeparatorTo(path.m_data, "TerrData.tdf");
	WinFile file(path.m_data, 0, NULL);
	LegoU32 version = 0;
	file.Read(&version, 4, 1);
	file.Read(&m_textureLayerCount, 4, 1);
	file.Read(&m_columns, 4, 1);
	file.Read(&m_rows, 4, 1);
	m_columnOrigin = (LegoFloat) (m_columns >> 1);
	m_rowOrigin = (LegoFloat) (m_rows >> 1);
	m_tileColumnSpan = (m_columns - 1) / m_tileColumns + 1;
	m_tileRowSpan = (m_rows - 1) / m_tileRows + 1;
	LegoFloat heightScale;
	file.Read(&heightScale, 4, 1);
	m_baseScale = m_scale;
	m_scale.m_y = heightScale * m_scale.m_y;
	m_inverseScale.m_y = 1.0f / m_scale.m_y;
	file.Read(&m_mipLevels, 4, 1);
	file.Read(&m_detailLevels, 4, 1);
	file.Read(&m_unk0x4ae8, 4, 1);

	LegoU32 tileBytes = m_tileCount * 0x120;
	m_tiles = (TerrainTile*) AllocateHeapMemory(tileBytes);

	LegoS32 tileWidth = m_columns / m_tileColumns + 1;
	LegoS32 tileHeight = m_rows / m_tileRows + 1;
	LegoU32 mip0Bytes = tileHeight * tileWidth * m_tileCount * 8;
	m_mip0Data = GetMemoryHeap()->Allocate(mip0Bytes, "Mip0 sHMapPoint Data - loaded");
	m_tileOrder = (TerrainTile**) GetMemoryHeap()->Allocate(m_tileCount * 4, "Texture ordering for terrain - loaded");

	void* levels[4] = {m_mip0Data, NULL, NULL, NULL};
	LegoS32 width = tileWidth;
	LegoS32 height = tileHeight;
	for (LegoS32 level = 1; level < m_mipLevels; level++) {
		width = (width - 1) / 2 + 1;
		height = (height - 1) / 2 + 1;
		levels[level] = GetMemoryHeap()->Allocate(m_tileCount * height * width * 8, "MipX sHMapPoint Data - loaded");
	}
	file.Read(m_mip0Data, mip0Bytes, 1);
	width = tileWidth;
	height = tileHeight;
	for (LegoS32 readLevel = 1; readLevel < m_mipLevels; readLevel++) {
		width = (width - 1) / 2 + 1;
		height = (height - 1) / 2 + 1;
		file.Read(levels[readLevel], m_tileCount * height * width * 8, 1);
	}

	void* edges[4] = {NULL, NULL, NULL, NULL};
	width = tileWidth;
	height = tileHeight;
	for (LegoS32 edgeLevel = 1; edgeLevel < m_detailLevels; edgeLevel++) {
		LegoU32 bytes = (width + height) * m_tileCount * 4;
		edges[edgeLevel - 1] = GetMemoryHeap()->Allocate(bytes, "Terrain Edge Mip Data - loaded");
		file.Read(edges[edgeLevel - 1], bytes, 1);
		width = (width - 1) / 2 + 1;
		height = (height - 1) / 2 + 1;
		if (edgeLevel >= 4) {
			break;
		}
	}

	file.Read(m_tiles, tileBytes, 1);
	for (LegoS32 fixLevel = 0; fixLevel < m_detailLevels; fixLevel++) {
		LegoU8* grid = (LegoU8*) m_tiles + 0x90 + fixLevel * 0x20;
		for (LegoS32 tile = 0; tile < m_tileCount; tile++, grid += 0x120) {
			*(LegoU32*) grid += (LegoU32) levels[fixLevel];
			*(LegoU32*) (grid + 8) += (LegoU32) edges[fixLevel];
		}
	}
	file.Read(m_tileOrder, m_tileCount * 4, 1);
	for (LegoS32 order = 0; order < m_tileCount; order++) {
		m_tileOrder[order] = (TerrainTile*) ((LegoU8*) m_tileOrder[order] + (LegoU32) m_tiles);
	}
	ReportUnfinishedFunction(0x004c9fa0); // CreateMip4Accels reads the rest of the file
}

// STUB: LEGORACERS2 0x004cc7b0
BOOL TerrainObject::HasTerrainDataFile()
{
	CharBuffer128 path;
	m_directory.CopyPathWithSeparatorTo(path.m_data, "TerrData.tdf");
	return ManagedPathExists(path.m_data);
}

static void AddTerrainTextureSlot(ModelPrimitiveTextureRecord* p_packet, LegoS32 p_texture)
{
	RendererDefaultRecord* defaults = &((RendererDrawPacketView*) p_packet)->m_defaults;
	LegoS16 count = (LegoS16) defaults->m_unk0x04;
	if (count < 4) {
		defaults->m_unk0x04 = count + 1;
		RendererDefaultSlot* slot = &defaults->m_slots[count];
		slot->m_value = 0;
		slot->m_mask = (LegoU16) p_texture;
		slot->m_kind = 0;
		slot->m_flags = 0;
		defaults->m_unk0x00 |= 1;
	}
}

// Retail 0x004c8fe0 (PS2 Terrain2::ShutDownObject).
static void ShutDownTerrain(TerrainObject*)
{
	ReportUnfinishedFunction(0x004c8fe0);
}

// Retail 0x004cb6d0: projects a point onto the ground for collision.
static LegoU32 __fastcall QueryTerrainHeight(void*, void*, LegoU32, LegoU32)
{
	ReportUnfinishedFunction(0x004cb6d0);
}

// Retail 0x004cc7f0: destruction through the transform (this - 0x58).
static GameObject* __fastcall DestroyLegoTerrainFromTransform(void* p_target, void*, LegoU32 p_flags)
{
	return DestroyLegoTerrain((GameObject*) ((LegoU8*) p_target - 0x58), NULL, p_flags);
}

static const LegoChar* __fastcall GetLegoTerrainFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x0044b220 (inside the inventory entry at 0x0044b200).
static GameObject* __fastcall ConstructLegoTerrainFromFactory(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(TerrainObject));
	if (storage == NULL) {
		return NULL;
	}
	return ConstructLegoTerrain(storage, p_template);
}

// Retail table 0x00531a14.
static const GameObjectFactoryDispatch g_legoTerrainFactoryDispatch = {
	&GetLegoTerrainFactoryClassName,
	&ConstructLegoTerrainFromFactory,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct LegoTerrainFactoryRegistration : GameObjectFactoryEntry {
	LegoTerrainFactoryRegistration() : GameObjectFactoryEntry("cLegoTerrain") { m_vtable = &g_legoTerrainFactoryDispatch; }
};

// Registered by the static initializer at 0x0044b200.
// GLOBAL: LEGORACERS2 0x0056ec50
static LegoTerrainFactoryRegistration g_legoTerrainFactoryRegistration;
