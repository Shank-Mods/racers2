#include "core/application/application.h"
#include "core/debug/diagnostics.h"
#include "core/strings/charbuffer128.h"
#include "frontend/preview/cardisplay.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "io/files/winfile.h"
#include "math/matrix3.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "memory/memoryblock.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisionproxy.h"
#include "physics/collision/collisionresource.h"
#include "physics/collision/collisionservice.h"
#include "physics/dynamics/physicallifecycle.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/draw/rendererdrawpacketview.h"
#include "render/models/modelresource.h"
#include "render/models/modelresourcechunks.h"
#include "render/resources/renderermaterialloading.h"
#include "render/terrain/rendererterrain.h"
#include "game/session/gamecontrollersession.h"
#include "scene/terrain/terrain.h"
#include "scene/terrain/terrainocclusion.h"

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

struct CarDisplayIndexedRecordOwner;
extern CarDisplayIndexedRecordOwner* g_carDisplayIndexedRecordOwner;

extern LegoFloat g_modelClipNear;
extern LegoFloat g_modelClipFar;

// The track's ground ("cLegoTerrain", built on the general "cTerrain2").
// The ground is split into tiles, each holding a grid of height points at up
// to four detail levels. The shipped game loads it ready-made from the
// track's "TerrData.tdf"; building it from "HeightMap.tga" is the editor's
// path. The renderer draws it (DisplayRenderer::DrawTerrain) through a model
// binding whose update queues the terrain.
//
// Recovered: construction, setup on the cached path (data file, the 256
// distant-view draw records, textures, collision, placement), the surface
// lookup, shutdown and destruction. The occlusion determiner is in
// terrainocclusion.cpp. Still guarded: the editor path.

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

struct TerrainObject : GameObject {
	TerrainObject(GameObjectTemplate* p_template);
	~TerrainObject();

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
	void* m_heightData;                 // 0x4a78
	TerrainTile** m_tileOrder;          // 0x4a7c
	void* m_collisionModel;             // 0x4a80
	TerrainOcclusion* m_occlusion;      // 0x4a84
	LegoU32 m_unk0x4a88;                // 0x4a88
	LegoU32 m_unk0x4a8c;                // 0x4a8c
	LegoU32 m_surfaceTypes[16];         // 0x4a90, surface record index of each texture layer
	LegoU32 m_unk0x4ad0;                // 0x4ad0
	LegoU32 m_unk0x4ad4;                // 0x4ad4
	LegoU32 m_unk0x4ad8;                // 0x4ad8
	LegoU32 m_unk0x4adc;                // 0x4adc
	LegoU32 m_unk0x4ae0;                // 0x4ae0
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
	void CreateMip4Accels(WinFile* p_file);
	void GetVertexPosition(LegoS32 p_column, LegoS32 p_row, LegoU16 p_height, Vector3* p_result);
	void BlendSurfaceMaterials(
		LegoS32 p_minColumn,
		LegoS32 p_minRow,
		LegoS32 p_maxColumn,
		LegoS32 p_maxRow,
		TerrainSurfaceMaterial* p_result
	);
	BOOL HasTerrainDataFile();
	void ReadTerrainData();
};
DECOMP_SIZE_ASSERT(TerrainObject, 0x4af0);
DECOMP_STATIC_ASSERT(offsetof(TerrainObject, m_tiles) == 0x1d0);
DECOMP_STATIC_ASSERT(offsetof(TerrainObject, m_unk0x49f8) == 0x49f8);
DECOMP_STATIC_ASSERT(offsetof(TerrainObject, m_materialRecord) == 0x4a5c);
DECOMP_STATIC_ASSERT(offsetof(TerrainObject, m_surfaceTypes) == 0x4a90);

// Template fields read by the constructor, by offset (the record is 0x164
// bytes; only these are used).
static const LegoU32 g_terrainDirectoryOffset = 0x5c;
static const LegoU32 g_terrainGridScaleOffset = 0xe0;
static const LegoU32 g_terrainTileColumnsOffset = 0xec;
static const LegoU32 g_terrainTileRowsOffset = 0xf0;
static const LegoU32 g_terrainUnk0xf4Offset = 0xf4;
static const LegoU32 g_terrainMaterialOffset = 0x104;
static const LegoU32 g_terrainFlagsOffset = 0x120;
static const LegoU32 g_terrainSurfaceTypesOffset = 0x124;

void __fastcall InitializeTerrain(GameObject* p_object, void*);
void __fastcall ShutDownTerrain(GameObject* p_object, void*);
CollisionResource* AddTerrainToCollision(TerrainObject* p_terrain);
void __fastcall RegisterRendererTerrain(DisplayRenderer* p_renderer, void*, void* p_terrain);
void __fastcall UnregisterRendererTerrain(DisplayRenderer* p_renderer, void*, void* p_terrain);
void __fastcall ConstructTerrainModelBinding(GameObjectModelBinding*, void*, GameObject*, const LegoChar*, const LegoFloat*, const LegoFloat*, LegoU32);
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

// Retail table 0x00536794 (cTerrain2): setup and shutdown without the game
// controller session hookup.
static const TerrainObjectDispatch g_terrainDispatch = {
	{&DestroyLegoTerrain,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeTerrain,
	 &GameObjectBaseTrue,
	 &GameObjectBaseZeroOneArgument,
	 &ShutDownTerrain,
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

static void __fastcall GetTerrainSurfaceMaterial(
	void* p_target,
	void*,
	TerrainSurfaceMaterial* p_result,
	const Vector3* p_position,
	LegoFloat p_radius
);
static GameObject* __fastcall DestroyLegoTerrainFromTransform(void* p_target, void*, LegoU32 p_flags);

// Retail table 0x00531970: the car display transform table with the surface
// lookup at +0x0c and destruction through the owner at +0x48.
static const TerrainTransformSlot g_legoTerrainTransformDispatch[20] = {
	TERRAIN_SLOT(&GameObjectBaseZeroOneArgument),
	TERRAIN_SLOT(&GameObjectBaseZero),
	TERRAIN_SLOT(&GameObjectBaseTrue),
	TERRAIN_SLOT(&GetTerrainSurfaceMaterial),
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

// Retail table 0x00536744 (cTerrain2's transform): the same slots.
static const TerrainTransformSlot g_terrainTransformDispatch[20] = {
	TERRAIN_SLOT(&GameObjectBaseZeroOneArgument),
	TERRAIN_SLOT(&GameObjectBaseZero),
	TERRAIN_SLOT(&GameObjectBaseTrue),
	TERRAIN_SLOT(&GetTerrainSurfaceMaterial),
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
GameObject* ConstructLegoTerrain(void* p_storage, GameObjectTemplate* p_template)
{
	TerrainObject* terrain = new (p_storage) TerrainObject(p_template);
	terrain->m_vtable = &g_legoTerrainDispatch.m_base;
	terrain->m_transform.m_dispatch = g_legoTerrainTransformDispatch;
	return terrain;
}

// FUNCTION: LEGORACERS2 0x0044b190
GameObject* __fastcall DestroyLegoTerrain(GameObject* p_object, void*, LegoU32 p_flags)
{
	TerrainObject* terrain = (TerrainObject*) p_object;
	terrain->~TerrainObject();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(terrain);
	}
	return terrain;
}

// STUB: LEGORACERS2 0x0044b1b0
void __fastcall InitializeLegoTerrain(GameObject* p_object, void*)
{
	InitializeTerrain(p_object, NULL);
	*(GameObject**) ((LegoU8*) g_gameControllerSession + 0x48) = p_object;
}

// Retail 0x0044b1d0 (slot +0x1c; inside the inventory entry at 0x0044b1b0).
void __fastcall RemoveLegoTerrain(GameObject* p_object, void*)
{
	ShutDownTerrain(p_object, NULL);
	*(GameObject**) ((LegoU8*) g_gameControllerSession + 0x48) = NULL;
}

// Builds the ground's collision resource (a single terrain shape).
// STUB: LEGORACERS2 0x004b98b0
CollisionResource* AddTerrainToCollision(TerrainObject* p_terrain)
{
	InitializeCollisionServices();
	return AddTerrainToCollisionService(g_collisionProxyService, NULL, p_terrain->AsTerrain());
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

// Removes a terrain from the renderer's terrain list, closing the gap.
// STUB: LEGORACERS2 0x004be5e0
void __fastcall UnregisterRendererTerrain(DisplayRenderer* p_renderer, void*, void* p_terrain)
{
	RendererResourceWorkList* list = p_renderer->m_resourceWorkList;
	for (LegoS32 index = 0; index < (LegoS32) list->m_count; index++) {
		if (*(void**) ((LegoU8*) list->m_elements + list->m_stride * index) == p_terrain) {
			list->m_count--;
			LegoS32 count = (LegoS32) list->m_count;
			if (index < count) {
				LegoS32 bytes = (count - index) * list->m_stride;
				LegoU8* target = (LegoU8*) list->m_elements + list->m_stride * index;
				LegoU8* source = target + list->m_stride;
				for (; bytes > 0; bytes--) {
					*target++ = *source++;
				}
			}
			return;
		}
	}
}

// The general terrain ("cTerrain2", type 9; PS2 Terrain2), without the
// cLegoTerrain session hookup. Retail 0x004c81b0 (factory slot +0x04; inside
// the inventory entry at 0x004c8190).
static GameObject* __fastcall ConstructTerrainFromFactory(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(TerrainObject));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) TerrainObject(p_template);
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
	m_transform.m_dispatch = &g_carDisplayBaseTransformDispatch;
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
	m_mippedMaterial = -1;
	m_mippedTexture = -1;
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
	m_vtable = &g_terrainDispatch.m_base;
	m_transform.m_dispatch = g_terrainTransformDispatch;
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
	memcpy(m_surfaceTypes, source + g_terrainSurfaceTypesOffset, sizeof(m_surfaceTypes));
}

// cTerrain2's setup (PS2 Terrain2::InitialiseObject).
// STUB: LEGORACERS2 0x004c84c0
void __fastcall InitializeTerrain(GameObject* p_object, void*)
{
	TerrainObject* p_terrain = (TerrainObject*) p_object;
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
			// ground from "HeightMap.tga" (and the editor data) is the
			// editor's path.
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
		TerrainTransform* lifecycle = (TerrainTransform*) p_terrain->m_lifecycle0x54;
		lifecycle->m_collisionProxy =
			CreateCollisionProxy((CollisionModelView*) p_terrain->m_collisionModel, (LegoU32) lifecycle);
		p_terrain->RefreshCollisionState();
		CharBuffer128 occlusionPath;
		p_terrain->m_directory.CopyPathWithSeparatorTo(occlusionPath.m_data, "Occlusion Data");
		void* occlusionStorage = AllocateHeapMemory(0x1b4);
		p_terrain->m_occlusion =
			occlusionStorage != NULL
				? new (occlusionStorage) TerrainOcclusion(occlusionPath.m_data, p_terrain->AsTerrain(), 0x20, 0)
				: NULL;
		ComputeTerrainTileBounds(p_terrain);

		// Placement: the tile spans, the world rotation, and the offset that
		// takes a world point to the grid (unrotated ground) or the half
		// extent the rotated ground is centred on.
		p_terrain->m_inverseSpanX = 1.0f / ((LegoFloat) (p_terrain->m_tileColumnSpan - 1) * p_terrain->m_scale.m_x);
		p_terrain->m_inverseSpanZ = 1.0f / ((LegoFloat) (p_terrain->m_tileRowSpan - 1) * p_terrain->m_scale.m_z);
		p_terrain->m_rotationMatrix.FUN_004a5040(
			p_terrain->LifecycleDispatch()->m_rotation(p_terrain->Lifecycle(), NULL)
		);
		p_terrain->m_halfExtent.m_y = 0.0f;
		p_terrain->m_halfExtent.m_x = (LegoFloat) (p_terrain->m_tileColumnSpan - 1) * p_terrain->m_tileColumns *
									  p_terrain->m_scale.m_x * 0.5f;
		p_terrain->m_halfExtent.m_z = (LegoFloat) (p_terrain->m_tileRowSpan - 1) * p_terrain->m_tileRows *
									  p_terrain->m_scale.m_z * 0.5f;
		const Quaternion* orientation = p_terrain->LifecycleDispatch()->m_orientation(p_terrain->Lifecycle(), NULL);
		LegoBool32 identity = orientation->m_w == 1.0f && fabs(-orientation->m_x) <= 0.0001f &&
							  fabs(-orientation->m_y) <= 0.0001f && fabs(-orientation->m_z) <= 0.0001f;
		p_terrain->m_rotated = identity == FALSE;
		if (p_terrain->m_rotated == 1) {
			p_terrain->m_offset = p_terrain->m_halfExtent;
		}
		else {
			p_terrain->m_offset = *p_terrain->LifecycleDispatch()->m_position(p_terrain->Lifecycle(), NULL);
			p_terrain->m_offset.Subtract(&p_terrain->m_halfExtent);
		}
		RegisterRendererTerrain(g_displayRenderer, NULL, p_terrain);
	}

	p_terrain->Initialize();
	AttachCollisionProxy(p_terrain->m_transform.m_collisionProxy);
	p_terrain->m_minHeight = 10000000;
	p_terrain->m_maxHeight = -10000000;
	for (LegoS32 column = 0; column < p_terrain->m_columns; column++) {
		for (LegoS32 row = 0; row < p_terrain->m_rows; row++) {
			TerrainVertex* vertex = p_terrain->AsTerrain()->GetVertex(column, row);
			if (vertex->m_height < p_terrain->m_minHeight) {
				p_terrain->m_minHeight = vertex->m_height;
			}
			if (vertex->m_height > p_terrain->m_maxHeight) {
				p_terrain->m_maxHeight = vertex->m_height;
			}
		}
	}
}

// STUB: LEGORACERS2 0x004c8e90
void __fastcall ConstructTerrainModelBinding(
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

// cTerrain2's shutdown (PS2 Terrain2::ShutDownObject): leaves the renderer
// list, frees the occlusion data, the collision shell, the distant-view
// buffers, the height data, the textures and the material.
// STUB: LEGORACERS2 0x004c8fe0
void __fastcall ShutDownTerrain(GameObject* p_object, void*)
{
	TerrainObject* terrain = (TerrainObject*) p_object;
	terrain->Remove();
	if ((terrain->m_flags & 1) == 0) {
		UnregisterRendererTerrain(g_displayRenderer, NULL, terrain);
		TerrainOcclusion* occlusion = terrain->m_occlusion;
		if (occlusion != NULL) {
			occlusion->~TerrainOcclusion();
			FreeHeapMemory(occlusion);
			terrain->m_occlusion = NULL;
		}
		if (terrain->m_collisionModel == NULL) {
			ReportFatalError("Terrain should have a collision shell.");
		}
		DestroyCollisionProxy(&((TerrainTransform*) terrain->m_lifecycle0x54)->m_collisionProxy);
		ReleaseCollisionResource(&terrain->m_collisionModel);

		// The records share the first record's index buffer.
		LegoS32 shared;
		for (shared = 1; shared < 0x100; shared++) {
			terrain->DrawRecord(shared)->m_indexBuffer = NULL;
		}
		for (LegoS32 record = 0xff; record >= 0; record--) {
			RendererVertexBuffer* vertices = terrain->DrawRecord(record)->m_vertexBuffer;
			DecompThiscallVoid(&((const RendererVertexBufferDispatch*) vertices->m_vtable)->m_release, vertices);
			terrain->DrawRecord(record)->m_vertexBuffer = NULL;
		}
		g_displayRenderer->ReleaseAuxiliaryResource(terrain->m_mippedMaterial);
		RendererIndexBuffer* indices = terrain->DrawRecord(0)->m_indexBuffer;
		DecompThiscallVoid(&((const RendererIndexBufferDispatch*) indices->m_vtable)->m_release, indices);
		terrain->DrawRecord(0)->m_indexBuffer = NULL;

		// The first tile's pointers are the starts of the shared blocks.
		TerrainVertexGrid* grids = terrain->m_tiles->m_vertexGrids;
		for (LegoS32 edgeLevel = terrain->m_edgeLevels - 1; edgeLevel >= 0; edgeLevel--) {
			GetMemoryHeap()->Free((void*) grids[edgeLevel].m_edgeHeights);
		}
		for (LegoS32 mipLevel = terrain->m_mipLevels - 1; mipLevel >= 1; mipLevel--) {
			GetMemoryHeap()->Free(grids[mipLevel].m_vertices);
		}
		GetMemoryHeap()->Free(terrain->m_tileOrder);
		GetMemoryHeap()->Free(terrain->m_mip0Data);
		FreeHeapMemory(terrain->m_tiles);
		for (LegoS32 layer = terrain->m_textureLayerCount - 1; layer >= 0; layer--) {
			g_displayRenderer->ReleaseTextureResourceReference(terrain->m_layerTextures[layer], 1);
		}
		g_displayRenderer->ReleaseTextureResourceReference(terrain->m_rockTexture, 1);
		if (terrain->m_unk0x4a8c != 0) {
			if (terrain->m_unk0x4ad8 != 0) {
				ReportUnfinishedFunction(0x004f6eb0); // editor data
			}
			GetMemoryHeap()->Free((void*) terrain->m_unk0x4a8c);
			terrain->m_unk0x4a8c = 0;
		}
		if (terrain->m_unk0x4a88 != 0) {
			GetMemoryHeap()->Free((void*) terrain->m_unk0x4a88);
			terrain->m_unk0x4a88 = 0;
		}
		ModelPrimitiveTextureRecord* packet = terrain->m_packet;
		if (packet != NULL) {
			ReleaseRendererDrawPacket((RendererDrawPacketView*) packet, NULL);
			FreeHeapMemory(packet);
		}
		g_displayRenderer->ReleaseAuxiliaryResource(terrain->m_material);
	}
	DestroyGameObjectModelBindingForOwner(terrain, NULL);
}

// The cTerrain2 destructor: releases the 256 draw records.
// STUB: LEGORACERS2 0x004c9210
TerrainObject::~TerrainObject()
{
	m_vtable = &g_terrainDispatch.m_base;
	m_transform.m_dispatch = g_terrainTransformDispatch;
	for (LegoS32 record = 0xff; record >= 0; record--) {
		ReleaseRendererDrawPacket((RendererDrawPacketView*) DrawRecord(record), NULL);
	}
	m_transform.m_dispatch = &g_carDisplayBaseTransformDispatch;
}

// Builds the 256 distant-view draw records (PS2 Terrain2::CreateMip4Accels):
// the ground is cut into 16 x 16 regions, each drawn as one strip mesh of the
// detail level 3 points (every eighth height point). All records share one
// index buffer. The shipped game reads the vertices from TerrData.tdf
// (p_file); without a file they are made from the grids.
// STUB: LEGORACERS2 0x004c9fa0
void TerrainObject::CreateMip4Accels(WinFile* p_file)
{
	LegoS32 regionTileColumns = m_tileColumns / 16;
	LegoS32 regionTileRows = m_tileRows / 16;
	TerrainRegionBounds* bounds = RegionBounds(0);
	for (LegoS32 regionColumn = 0; regionColumn < 16; regionColumn++) {
		for (LegoS32 regionRow = 0; regionRow < 16; regionRow++) {
			bounds->m_firstTileColumn = (LegoS16) (regionTileColumns * regionColumn);
			bounds->m_firstTileRow = (LegoS16) (regionRow * regionTileRows);
			bounds->m_endTileColumn = (LegoS16) (regionTileColumns * regionColumn + regionTileColumns);
			bounds->m_endTileRow = (LegoS16) (regionRow * regionTileRows + regionTileRows);
			bounds = (TerrainRegionBounds*) ((LegoU8*) bounds + 0x48);
		}
	}

	LegoS32 columns = m_columns / 16 / 8 + 1;
	LegoS32 rows = m_rows / 16 / 8 + 1;
	LegoS32 indexCount = (columns * 2 + 1) * (rows - 1) - 1;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	RendererIndexBuffer* indexBuffer = DecompThiscall(&renderer->m_createIndexBuffer, g_displayRenderer, 1, indexCount);
	LegoU16* indices = (LegoU16*) GetMemoryHeap()->AllocateFromEnd(indexCount * 2, "Temp Mip4Accel PrimBuffer");

	// Strip pairs of rows: forwards along one pair, back along the next,
	// with repeated indices between them.
	LegoU16* cursor = indices;
	LegoS32 written = 0;
	LegoU16 top = 0;
	LegoU16 bottom = (LegoU16) columns;
	for (LegoS32 pairs = rows >> 1; pairs > 0; pairs--) {
		LegoS32 forward;
		LegoS32 backward;
		written += columns * 2;
		for (forward = columns; forward > 0; forward--) {
			*cursor++ = top++;
			*cursor++ = bottom++;
		}
		*cursor = cursor[-1];
		cursor++;
		written++;
		bottom--;
		top = (LegoU16) (columns + bottom);
		written += columns * 2;
		for (backward = columns; backward > 0; backward--) {
			*cursor++ = bottom--;
			*cursor++ = top--;
		}
		if (pairs == 1) {
			*cursor = cursor[-1];
			cursor++;
			written++;
		}
		top++;
		bottom = (LegoU16) (columns + top);
	}
	if (written != indexCount) {
		ReportFatalError("Wrong amount of indices allocated");
	}
	const RendererIndexBufferDispatch* indexDispatch = (const RendererIndexBufferDispatch*) indexBuffer->m_vtable;
	DecompThiscall(&indexDispatch->m_lock, indexBuffer, 0, 0, 1);
	CopyMemoryBlock(indexBuffer->m_writtenEnd, indices, indexCount * 2);
	indexBuffer->m_writtenEnd += indexCount * 2;
	DecompThiscallVoid(&indexDispatch->m_unlock, indexBuffer, 1, 1);
	GetMemoryHeap()->Free(indices);

	RendererMaterialProperties properties;
	properties.m_mode = 0;
	properties.m_color0 = 0;
	properties.m_color1 = 0x70707070;
	properties.m_color2 = 0;
	properties.m_color1Scale = 0.0f;
	properties.m_powerScale = 0.0f;
	properties.m_modeFactor = 0.0f;
	m_mippedMaterial = LoadRendererMaterial(g_displayRenderer, NULL, &properties, 0);

	// Retail builds this path but never loads the texture.
	LegoChar mippedName[0x80];
	strcpy(mippedName, "TerrainMipped.tga");
	CharBuffer128 mippedPath;
	m_directory.CopyPathWithSeparatorTo(mippedPath.m_data, mippedName);

	LegoU8* fileData = NULL;
	LegoU8* fileCursor = NULL;
	if (p_file != NULL) {
		// 0x20 bytes (position, normal, texture coordinate) for each vertex of
		// every region.
		LegoU32 bytes = (rows * columns) << 0xd;
		fileCursor = (LegoU8*) GetMemoryHeap()->AllocateFromEnd(bytes, "Temporary file Mip4 data");
		p_file->Read(fileCursor, bytes, 1);
		fileData = fileCursor;
	}

	LegoS32 vertexCount = rows * columns;
	for (LegoS32 region = 0; region < 0x100; region++) {
		ModelPrimitiveTextureRecord* record = DrawRecord(region);
		TerrainRegionBounds* regionBounds = RegionBounds(region);
		record->m_vertexCount = (LegoU16) vertexCount;
		record->m_primitiveCount = (LegoU16) (indexCount - 2);
		record->m_material = (LegoS16) m_mippedMaterial;
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		RendererVertexBuffer* vertices =
			DecompThiscall(&renderer->m_createVertexBuffer, g_displayRenderer, 0xb, record->m_vertexCount, 1, 0);
		record->m_vertexBuffer = vertices;
		record->m_indexBuffer = indexBuffer;
		record->m_unk0x14 = 0;
		record->m_slotCount = 0;
		record->m_coordinateSetCount = 1;
		AddTerrainTextureSlot(record, m_mippedTexture);

		const RendererVertexBufferDispatch* vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		DecompThiscall(&vertexDispatch->m_lock, vertices, 0, 0, 1, 0);
		DecompThiscallVoid(&vertexDispatch->m_setCursor, vertices, 0);
		for (LegoS32 column = 0; column < columns; column++) {
			for (LegoS32 row = 0; row < rows; row++) {
				RendererTextureCoordinate coordinate;
				if (p_file == NULL) {
					// Find the tile holding the point: a point past a tile's
					// last one is the next tile's first (tiles share edges).
					LegoS32 tileColumn = regionBounds->m_firstTileColumn;
					LegoS32 tileRow = regionBounds->m_firstTileRow;
					LegoS32 localColumn = column;
					LegoS32 localRow = row;
					TerrainTile* tile;
					TerrainVertexGrid* grid;
					for (;;) {
						tile = AsTerrain()->GetGridTile(tileColumn, tileRow);
						grid = &tile->m_vertexGrids[3];
						LegoBool32 settled = TRUE;
						if (localColumn >= grid->m_columns) {
							localColumn += 1 - grid->m_columns;
							tileColumn++;
							settled = FALSE;
						}
						if (localRow >= grid->m_rows) {
							tileRow++;
							localRow += 1 - grid->m_rows;
							continue;
						}
						if (settled != FALSE) {
							break;
						}
					}
					TerrainVertex* vertex = &grid->m_vertices[grid->m_columns * localRow + localColumn];
					LegoS32 gridColumn = tile->m_column + localColumn * 8;
					LegoS32 gridRow = tile->m_row + localRow * 8;
					Vector3 position;
					GetVertexPosition(gridColumn, gridRow, vertex->m_height, &position);
					DecompThiscallVoid(&vertexDispatch->m_setCurrentPosition, vertices, &position);
					Vector3 normal;
					normal.m_x = (LegoS8) vertex->m_unk0x02[0] * 127.0f;
					normal.m_y = (LegoS8) vertex->m_unk0x02[1] * 127.0f;
					normal.m_z = (LegoS8) vertex->m_unk0x02[2] * 127.0f;
					normal.Normalize();
					DecompThiscallVoid(&vertexDispatch->m_setCurrentNormal, vertices, &normal);
					coordinate.m_u = (LegoFloat) gridColumn / m_columns;
					coordinate.m_v = (LegoFloat) gridRow / m_rows;
				}
				else {
					Vector3 position;
					Vector3 normal;
					CopyMemoryBlock(&position, fileCursor, sizeof(position));
					fileCursor += sizeof(position);
					CopyMemoryBlock(&normal, fileCursor, sizeof(normal));
					fileCursor += sizeof(normal);
					CopyMemoryBlock(&coordinate, fileCursor, sizeof(coordinate));
					fileCursor += sizeof(coordinate);
					DecompThiscallVoid(&vertexDispatch->m_setCurrentPosition, vertices, &position);
					DecompThiscallVoid(&vertexDispatch->m_setCurrentNormal, vertices, &normal);
				}
				DecompThiscallVoid(&vertexDispatch->m_setCurrentTextureCoordinate, vertices, 0, &coordinate);
				DecompThiscallVoid(&vertexDispatch->m_advanceCursor, vertices);
			}
		}
		DecompThiscallVoid(&vertexDispatch->m_unlock, vertices, 1);
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		DecompThiscallVoid(&renderer->m_prepareDrawPlan, g_displayRenderer, (RendererStagePlanRequest*) record);
	}
	if (p_file != NULL) {
		GetMemoryHeap()->Free(fileData);
	}
}

// The local position of a height point (PS2 Terrain2::GetVertexPos).
// FUNCTION: LEGORACERS2 0x004ca630
void TerrainObject::GetVertexPosition(LegoS32 p_column, LegoS32 p_row, LegoU16 p_height, Vector3* p_result)
{
	p_result->m_x = (LegoFloat) (p_column - (m_columns >> 1));
	p_result->m_z = (LegoFloat) (p_row - (m_rows >> 1));
	p_result->m_y = (LegoFloat) p_height;
	p_result->m_x = m_scale.m_x * p_result->m_x;
	p_result->m_y = m_scale.m_y * p_result->m_y;
	p_result->m_z = m_scale.m_z * p_result->m_z;
}

// The tile at a tile position (PS2 Terrain2::GetGridInfo).
// FUNCTION: LEGORACERS2 0x004ca850
TerrainTile* Terrain::GetGridTile(LegoS32 p_tileColumn, LegoS32 p_tileRow) const
{
	return &m_tiles[m_tileRows * p_tileColumn + p_tileRow];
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

// Retail 0x004cb6d0 (slot +0x0c of the terrain's transform): the ground
// surface under a circle at p_position. The point is taken into the
// terrain's frame; nothing is written when the circle misses the grid.
static void __fastcall GetTerrainSurfaceMaterial(
	void* p_target,
	void*,
	TerrainSurfaceMaterial* p_result,
	const Vector3* p_position,
	LegoFloat p_radius
)
{
	TerrainObject* terrain = (TerrainObject*) ((LegoU8*) p_target - 0x58);
	Vector3 local = *p_position;
	const Vector3* origin = terrain->LifecycleDispatch()->m_position(terrain->Lifecycle(), NULL);
	local.m_x = local.m_x - origin->m_x;
	local.m_y = local.m_y - origin->m_y;
	local.m_z = local.m_z - origin->m_z;
	local.FUN_004a4e50(terrain->LifecycleDispatch()->m_rotation(terrain->Lifecycle(), NULL));
	LegoS32 minColumn;
	LegoS32 minRow;
	LegoS32 maxColumn;
	LegoS32 maxRow;
	if (terrain->AsTerrain()->GetCellRange(&local, p_radius, &minColumn, &minRow, &maxColumn, &maxRow)) {
		terrain->BlendSurfaceMaterials(minColumn, minRow, maxColumn, maxRow, p_result);
	}
}

// fistp in the current rounding mode (round to nearest).
static LegoS32 RoundSurfaceValue(LegoFloat p_value)
{
	LegoS32 result;
	__asm {
		fld p_value
		fistp result
	}
	return result;
}

// Blends the surface types of every texture layer over the points in a cell
// range, weighted by each point's 4-bit layer weights: the averaged values
// and colour, the heaviest single type, and flag bits 0 and 1 set by
// majority. With no weight at all the result is the default surface.
// STUB: LEGORACERS2 0x004cb780
void TerrainObject::BlendSurfaceMaterials(
	LegoS32 p_minColumn,
	LegoS32 p_minRow,
	LegoS32 p_maxColumn,
	LegoS32 p_maxRow,
	TerrainSurfaceMaterial* p_result
)
{
	typedef const TerrainSurfaceMaterial*(__fastcall * GetSurface)(CarDisplayIndexedRecordOwner*, void*, LegoU32);

	LegoFloat sumX = 0.0f;
	LegoFloat sumY = 0.0f;
	LegoFloat sumZ = 0.0f;
	LegoFloat sumRed = 0.0f;
	LegoFloat sumGreen = 0.0f;
	LegoFloat sumBlue = 0.0f;
	LegoS32 heaviestKind = 0;
	LegoFloat flag0Set = 0.0f;
	LegoFloat flag0Clear = 0.0f;
	LegoFloat flag1Set = 0.0f;
	LegoFloat flag1Clear = 0.0f;
	LegoFloat totalWeight = 0.0f;
	LegoFloat heaviestWeight = -1.0f;
	LegoS32 weight;
	for (LegoS32 column = p_minColumn; column <= p_maxColumn; column++) {
		for (LegoS32 row = p_minRow; row <= p_maxRow; row++) {
			TerrainVertex* vertex = AsTerrain()->GetVertex(column, row);
			TerrainTile* tile = AsTerrain()->GetTile(column, row);
			const LegoS8* layerTypes = (const LegoS8*) ((const LegoU8*) tile + 0x118);
			for (LegoS32 layer = 0; layer < 4; layer++) {
				LegoS32 type = layerTypes[layer];
				if (type == -1) {
					break;
				}
				switch (layer) {
				case 0:
					weight = vertex->m_unk0x06[0] & 0xf;
					break;
				case 1:
					weight = (vertex->m_unk0x06[0] >> 4) & 0xf;
					break;
				case 2:
					weight = (*(const LegoU16*) vertex->m_unk0x06 >> 8) & 0xf;
					break;
				case 3:
					weight = *(const LegoU16*) vertex->m_unk0x06 >> 12;
					break;
				}
				LegoFloat layerWeight = (LegoFloat) weight;
				totalWeight += layerWeight;
				GetSurface getSurface = *(GetSurface*) ((const LegoU8*) *(void**) g_carDisplayIndexedRecordOwner + 0x50);
				const TerrainSurfaceMaterial* surface = getSurface(g_carDisplayIndexedRecordOwner, NULL, m_surfaceTypes[type]);
				sumX += layerWeight * surface->m_values.m_x;
				sumY += layerWeight * surface->m_values.m_y;
				sumZ += layerWeight * surface->m_values.m_z;
				sumRed += (LegoFloat) surface->m_color[0] * layerWeight;
				sumGreen += (LegoFloat) surface->m_color[1] * layerWeight;
				sumBlue += (LegoFloat) surface->m_color[2] * layerWeight;
				if ((surface->m_flags & 1) != 0) {
					flag0Set += layerWeight;
				}
				else {
					flag0Clear += layerWeight;
				}
				if ((surface->m_flags & 2) != 0) {
					flag1Set += layerWeight;
				}
				else {
					flag1Clear += layerWeight;
				}
				if (layerWeight > heaviestWeight) {
					heaviestKind = surface->m_kind;
					heaviestWeight = layerWeight;
				}
			}
		}
	}

	if (p_minColumn > p_maxColumn || totalWeight < 0.0001f) {
		TerrainSurfaceMaterial fallback;
		fallback.m_values.m_x = 1.0f;
		fallback.m_values.m_y = 0.0f;
		fallback.m_values.m_z = 0.0f;
		fallback.m_color[0] = 0;
		fallback.m_color[1] = 0;
		fallback.m_color[2] = 0;
		fallback.m_color[3] = 0;
		fallback.m_kind = 0;
		fallback.m_flags = 2;
		*p_result = fallback;
		return;
	}

	LegoFloat scale = 1.0f / totalWeight;
	p_result->m_values.m_x = scale * sumX;
	p_result->m_values.m_y = scale * sumY;
	p_result->m_values.m_z = scale * sumZ;
	p_result->m_color[0] = (LegoU8) RoundSurfaceValue(scale * sumRed);
	p_result->m_color[1] = (LegoU8) RoundSurfaceValue(scale * sumGreen);
	p_result->m_color[2] = (LegoU8) RoundSurfaceValue(scale * sumBlue);
	p_result->m_kind = (LegoS16) heaviestKind;
	LegoU32 flags = p_result->m_flags;
	flags = (flags & ~1u) | (flag0Set > flag0Clear ? 1 : 0);
	flags = (flags & 0xfffd) | ((flag1Set > flag1Clear ? 1 : 0) << 1);
	p_result->m_flags = (LegoU16) flags;
}

// Reads the ready-made ground: header, height points for every tile at each
// detail level, edge data, the tiles themselves, the texture order and the
// distant-view vertices, then turns the stored offsets into pointers (PS2
// Terrain2::ReadTerrainData).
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
	file.Read(&m_edgeLevels, 4, 1);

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
	CreateMip4Accels(&file);
}

// FUNCTION: LEGORACERS2 0x004cc7b0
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

// Retail table 0x00536734. Every factory's class name slot is the same
// folded body (0x0040ec90), so the cLegoTerrain one serves.
static const GameObjectFactoryDispatch g_terrainFactoryDispatch = {
	&GetLegoTerrainFactoryClassName,
	&ConstructTerrainFromFactory,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct TerrainFactoryRegistration : GameObjectFactoryEntry {
	TerrainFactoryRegistration() : GameObjectFactoryEntry("cTerrain2") { m_vtable = &g_terrainFactoryDispatch; }
};

// Registered by the static initializer at 0x004c8190.
// GLOBAL: LEGORACERS2 0x0067b670
static TerrainFactoryRegistration g_terrainFactoryRegistration;
