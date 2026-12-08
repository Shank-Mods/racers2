#include "core/application/application.h"
#include "core/debug/diagnostics.h"
#include "core/strings/charbuffer128.h"
#include "frontend/preview/cardisplay.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "io/files/winfile.h"
#include "math/floatabs.h"
#include "math/floatround.h"
#include "math/matrix3.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "memory/memoryblock.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisionproxy.h"
#include "physics/collision/collisionresource.h"
#include "physics/collision/collisionservice.h"
#include "physics/dynamics/physicallifecycle.h"
#include "render/bitmap/bitmapimage.h"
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
#include "scene/terrain/terrainobject.h"
#include "scene/terrain/terrainocclusion.h"

#include <math.h>
#include <new.h>
#include <stdio.h>
#include <string.h>
#if LR2_SWAP_ON_LOAD
#include "io/files/assetbyteorder.h"
#endif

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
// track's "TerrData.tdf"; in development mode, or without that file, it is
// built from "HeightMap.tga" and the layer images and the file is written
// (docs/wip/dev-tools-terrain.md). The renderer draws it
// (DisplayRenderer::DrawTerrain) through a model binding whose update queues
// the terrain.
//
// Drafted: construction, setup on both paths (data file or height map, the
// 256 distant-view draw records, textures, collision, placement), the
// surface lookup, shutdown and destruction. The occlusion determiner is in
// terrainocclusion.cpp; the editor data in terraineditor.cpp.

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
void __fastcall Terrain2ShutDownObject(GameObject* p_object, void*);
CollisionResource* AddTerrainToCollision(TerrainObject* p_terrain);
void ComputeTerrainTileBounds(TerrainObject* p_terrain);
static void AddTerrainTextureSlot(ModelPrimitiveTextureRecord* p_packet, LegoS32 p_texture);
static void CreateMipVertex(TerrainVertexGrid* p_grid, TerrainVertexGrid* p_finer, LegoS32 p_column, LegoS32 p_row);
static void InterpolateHMapPoints(
	TerrainVertex* p_result,
	TerrainVertex** p_points,
	const LegoS32* p_weights,
	LegoS32 p_count,
	LegoS32 p_center
);

// fistp in the current rounding mode (round to nearest). Retail has it
// inline in each caller.
static inline LegoS32 RoundToNearest(LegoFloat p_value)
{
	LegoS32 result;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld p_value
		fistp result
	}
#else
	result = RoundToNearestEvenInt(p_value);
#endif
	return result;
}

GameObject* __fastcall DestroyLegoTerrain(GameObject* p_object, void*, LegoU32 p_flags);
void __fastcall InitializeLegoTerrain(GameObject* p_object, void*);
void __fastcall RemoveLegoTerrain(GameObject* p_object, void*);

struct TerrainObjectDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_unk0x50)(GameObject*, void*);
};

// Retail table 0x005319c0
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
	 &Terrain2ShutDownObject,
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
// Retail table 0x00531970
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

// Retail table 0x00536744 (the transform at +0x58; 0x00536794 is the object
// table above).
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

// FUNCTION: LEGORACERS2 0x0044b1b0
void __fastcall InitializeLegoTerrain(GameObject* p_object, void*)
{
	DecompThiscallFunctionVoid(&InitializeTerrain, p_object);
	*(GameObject**) ((LegoU8*) g_gameControllerSession + 0x48) = p_object;
}

// Retail 0x0044b1d0 (slot +0x1c; inside the inventory entry at 0x0044b1b0).
void __fastcall RemoveLegoTerrain(GameObject* p_object, void*)
{
	Terrain2ShutDownObject(p_object, NULL);
	*(GameObject**) ((LegoU8*) g_gameControllerSession + 0x48) = NULL;
}

// Builds the ground's collision resource (a single terrain shape).
// FUNCTION: LEGORACERS2 0x004b98b0
CollisionResource* AddTerrainToCollision(TerrainObject* p_terrain)
{
	InitializeCollisionServices();
	return g_collisionProxyService->AddTerrainInternal(p_terrain->AsTerrain());
}

// Adds a terrain to the renderer's terrain list.
// FUNCTION: LEGORACERS2 0x004be5b0
void DisplayRenderer::RegisterRendererTerrain(void* p_terrain)
{
	RendererResourceWorkList* list = m_resourceWorkList;
	void** slot = (void**) ((LegoU8*) list->m_elements + list->m_stride * list->m_count);
	list->m_count++;
	*slot = p_terrain;
}

// Removes a terrain from the renderer's terrain list, closing the gap.
// STUB: LEGORACERS2 0x004be5e0
void DisplayRenderer::UnregisterRendererTerrain(void* p_terrain)
{
	RendererResourceWorkList* list = m_resourceWorkList;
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

	m_holeLevel = -1;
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
	m_offsetHeights = NULL;
	m_preOffsetHeights = NULL;
	m_unk0x4ad0 = 0;
	m_unk0x4ad4 = 0;
	m_offsetHeightsChanged = 0;
	m_vtable = &g_terrainDispatch.m_base;
	m_transform.m_dispatch = g_terrainTransformDispatch;
	DecompThiscallFunctionVoid(&CarDisplayLifecycleSetPosition, &m_transform, (const Vector3*) (source + 0x34));
	DecompThiscallFunctionVoid(&CarDisplayLifecycleSetRotation, &m_transform, (const LegoFloat*) (source + 0x40));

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
	m_alternateOffsetHeights = flags & 1;
	m_alternateHoles = (flags >> 2) & 1;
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
			binding->ConstructTerrainModelBinding(p_terrain, empty.m_data, position, rotation, 0);
			binding->m_terrain = p_terrain;
			binding->m_vtable = &g_terrainModelBindingDispatch;
		}
		p_terrain->m_unk0x48 = binding;
		p_terrain->m_material = g_displayRenderer->LoadRendererMaterial(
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
		LegoChar name[0x80];
		if (p_terrain->HasTerrainDataFile() != FALSE && useCache != FALSE) {
			p_terrain->ReadTerrainData();
		}
		else {
			// Building from the height map: count the texture layers, each a
			// "Texture%i.tga" with its "Alpha%i.tga" (numbered from 1).
			useCache = FALSE;
			BOOL exists = TRUE;
			p_terrain->m_textureLayerCount = 0;
			for (;;) {
				sprintf(name, "Texture%i.tga", p_terrain->m_textureLayerCount + 1);
				p_terrain->m_directory.CopyPathWithSeparatorTo(path.m_data, name);
				{
					WinFile texture(path.m_data, 0, &exists);
				}
				if (exists == FALSE) {
					break;
				}
				sprintf(name, "Alpha%i.tga", p_terrain->m_textureLayerCount + 1);
				p_terrain->m_directory.CopyPathWithSeparatorTo(path.m_data, name);
				{
					WinFile alpha(path.m_data, 0, &exists);
				}
				if (exists == FALSE) {
					break;
				}
				p_terrain->m_textureLayerCount++;
			}
			if (p_terrain->m_textureLayerCount < 1) {
				ReportFatalError("NumTexLayers < 1");
			}
		}

		p_terrain->m_directory.CopyPathWithSeparatorTo(path.m_data, "DRILLER_ROCK.TGA");
		p_terrain->m_rockTexture = g_displayRenderer->CreateTextureResource(path.m_data, 0, -1, 1, 1);
		for (LegoS32 layer = 0; layer < p_terrain->m_textureLayerCount; layer++) {
			sprintf(name, "Texture%i.tga", layer + 1);
			p_terrain->m_directory.CopyPathWithSeparatorTo(path.m_data, name);
			p_terrain->m_layerTextures[layer] = g_displayRenderer->CreateTextureResource(path.m_data, 0, -1, 1, 1);
		}
		AddTerrainTextureSlot(p_terrain->m_packet, p_terrain->m_layerTextures[0]);

		if (useCache != FALSE) {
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
		}
		else {
			// The heights are the 3 x 3 sum of the 8-bit height map's grey
			// levels, scaled to 0x1fff..0x5ffe (an average level times
			// 16383 / 255); the height scale (255 / 16383) then makes one grey
			// level one unit of the template's vertical scale.
			BitmapImage heightMap;
			CharBuffer128 heightMapPath;
			p_terrain->m_directory.CopyPathWithSeparatorTo(heightMapPath.m_data, "HeightMap.tga");
			heightMap.LoadFile(heightMapPath.m_data, 1);
			p_terrain->m_columns = heightMap.m_width;
			p_terrain->m_rows = heightMap.m_height;
			p_terrain->m_columnOrigin = (LegoFloat) (p_terrain->m_columns >> 1);
			p_terrain->m_rowOrigin = (LegoFloat) (p_terrain->m_rows >> 1);
			p_terrain->m_heightData = (TerrainVertex*) GetMemoryHeap()->AllocateFromEnd(
				p_terrain->m_columns * p_terrain->m_rows * sizeof(TerrainVertex),
				"Terrain Height Data"
			);
			const LegoU8* greyLevels = heightMap.m_pixels;
			LegoS32 column;
			LegoS32 row;
			for (column = 0; column < p_terrain->m_columns; column++) {
				for (row = 0; row < p_terrain->m_rows; row++) {
					LegoS32 sum = 0;
					for (LegoS32 columnOffset = -1; columnOffset < 2; columnOffset++) {
						LegoS32 sampleColumn = column + columnOffset;
						if (sampleColumn < 0) {
							sampleColumn = 0;
						}
						if (sampleColumn >= p_terrain->m_columns) {
							sampleColumn = p_terrain->m_columns - 1;
						}
						for (LegoS32 rowOffset = -1; rowOffset < 2; rowOffset++) {
							LegoS32 sampleRow = row + rowOffset;
							if (sampleRow < 0) {
								sampleRow = 0;
							}
							if (sampleRow >= p_terrain->m_rows) {
								sampleRow = p_terrain->m_rows - 1;
							}
							// Retail steps rows by the row count: only square
							// height maps are read correctly.
							sum += greyLevels[sampleRow * p_terrain->m_rows + sampleColumn];
						}
					}
					p_terrain->m_heightData[row * p_terrain->m_columns + column].m_height =
						(LegoU16) (RoundToNearest(sum * 7.1385622f) + 0x1fff);
				}
			}
			p_terrain->m_baseScale = p_terrain->m_scale;
			p_terrain->m_scale.m_y = p_terrain->m_scale.m_y * 0.0155649148f;
			p_terrain->m_inverseScale.m_y = 1.0f / p_terrain->m_scale.m_y;
			p_terrain->ApplyOffsetHeights();

			for (column = 0; column < p_terrain->m_columns; column++) {
				for (row = 0; row < p_terrain->m_rows; row++) {
					Vector3 normal;
					p_terrain->CalcSurfaceNormal(&normal, column, row);
					normal.m_x = normal.m_x * 127.0f;
					normal.m_y = normal.m_y * 127.0f;
					normal.m_z = normal.m_z * 127.0f;
					TerrainVertex* point = &p_terrain->m_heightData[row * p_terrain->m_columns + column];
					point->m_unk0x02[0] = (LegoU8) (LegoS32) normal.m_x;
					point->m_unk0x02[1] = (LegoU8) (LegoS32) normal.m_y;
					point->m_unk0x02[2] = (LegoU8) (LegoS32) normal.m_z;
				}
			}
			p_terrain->GetTerrainHoles();

			LegoU8* alphaLevels[16];
			LegoS32 level;
			for (level = 0; level < 16; level++) {
				alphaLevels[level] =
					(LegoU8*) GetMemoryHeap()->AllocateFromEnd(p_terrain->m_columns * p_terrain->m_rows, "Temp Alpha Levels");
			}
			p_terrain->LoadAlphaLevels(alphaLevels);
			p_terrain->CreateGridInfo(alphaLevels);
			p_terrain->m_detailLevels = 1;
			p_terrain->InitEditorData();
			for (level = 15; level >= 0; level--) {
				GetMemoryHeap()->Free(alphaLevels[level]);
			}
			GetMemoryHeap()->Free(p_terrain->m_heightData);
			p_terrain->m_heightData = NULL;

			ComputeTerrainTileBounds(p_terrain);
			p_terrain->CreateMipLevels();
			p_terrain->CreateMipEdges();
			p_terrain->CreateMip4Accels(NULL);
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
			p_terrain->WriteTerrainData();
			heightMap.Destroy();
		}

		// Placement: the tile spans, the world rotation, and the offset that
		// takes a world point to the grid (unrotated ground) or the half
		// extent the rotated ground is centred on.
		p_terrain->m_inverseSpanX = 1.0f / ((LegoFloat) (p_terrain->m_tileColumnSpan - 1) * p_terrain->m_scale.m_x);
		p_terrain->m_inverseSpanZ = 1.0f / ((LegoFloat) (p_terrain->m_tileRowSpan - 1) * p_terrain->m_scale.m_z);
		p_terrain->m_rotationMatrix.FUN_004a5040(
			DecompThiscall(&p_terrain->LifecycleDispatch()->m_rotation, p_terrain->Lifecycle())
		);
		p_terrain->m_halfExtent.m_y = 0.0f;
		p_terrain->m_halfExtent.m_x = (LegoFloat) (p_terrain->m_tileColumnSpan - 1) * p_terrain->m_tileColumns *
									  p_terrain->m_scale.m_x * 0.5f;
		p_terrain->m_halfExtent.m_z = (LegoFloat) (p_terrain->m_tileRowSpan - 1) * p_terrain->m_tileRows *
									  p_terrain->m_scale.m_z * 0.5f;
		const Quaternion* orientation = DecompThiscall(&p_terrain->LifecycleDispatch()->m_orientation, p_terrain->Lifecycle());
		LegoBool32 identity = orientation->m_w == 1.0f && AbsoluteFloat(-orientation->m_x) <= 0.0001f &&
							  AbsoluteFloat(-orientation->m_y) <= 0.0001f && AbsoluteFloat(-orientation->m_z) <= 0.0001f;
		p_terrain->m_rotated = identity == FALSE;
		if (p_terrain->m_rotated == 1) {
			p_terrain->m_offset = p_terrain->m_halfExtent;
		}
		else {
			p_terrain->m_offset = *DecompThiscall(&p_terrain->LifecycleDispatch()->m_position, p_terrain->Lifecycle());
			p_terrain->m_offset.Subtract(&p_terrain->m_halfExtent);
		}
		g_displayRenderer->RegisterRendererTerrain(p_terrain);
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
void GameObjectModelBinding::ConstructTerrainModelBinding(
	GameObject* p_owner,
	const LegoChar* p_path,
	const LegoFloat* p_position,
	const LegoFloat* p_rotation,
	LegoU32 p_flags
)
{
	m_owner = p_owner;
	m_model = NULL;
	memcpy(m_path, p_path, sizeof(m_path));
	memcpy(m_rotation, p_rotation, sizeof(m_rotation));
	memcpy(m_position, p_position, sizeof(m_position));
	m_boundMinimumX = -1;
	m_boundMinimumY = -1;
	m_boundMinimumZ = 0xffff;
	m_layer = 0xf;
	m_alpha = 3;
	m_unk0xC0 = 0;
	m_flags = ((m_flags & 0xffffffc8) ^ (p_flags & 1)) | 8;
	m_clipScale = 1.0f / (g_modelClipFar - g_modelClipNear);
	m_clipNear = g_modelClipNear;
	m_clipFar = g_modelClipFar;
	m_bounds = NULL;
	m_unk0xD4 = 0xffffffff;
	m_unk0xD8 = 0;
	m_unk0xDC = 0;
	m_unk0xE0 = 0;
	m_vtable = &g_gameObjectModelBindingDispatch;
}

// cTerrain2's shutdown (PS2 Terrain2::ShutDownObject): leaves the renderer
// list, frees the occlusion data, the collision shell, the distant-view
// buffers, the height data, the textures and the material.
// PS2 cTerrain2::ShutDownObject.
// STUB: LEGORACERS2 0x004c8fe0
void __fastcall Terrain2ShutDownObject(GameObject* p_object, void*)
{
	LegoS32 shared;
	TerrainObject* terrain = (TerrainObject*) p_object;
	terrain->Remove();
	if ((terrain->m_flags & 1) == 0) {
		g_displayRenderer->UnregisterRendererTerrain(terrain);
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
		LegoS32 edgeLevel = terrain->m_edgeLevels - 1;
		TerrainVertexGrid* grids = terrain->m_tiles->m_vertexGrids;
		while (edgeLevel >= 0) {
			GetMemoryHeap()->Free((void*) grids[edgeLevel].m_edgeHeights);
			edgeLevel -= 1;
		}
		for (LegoS32 mipLevel = terrain->m_mipLevels - 1; mipLevel >= 1; mipLevel--) {
			GetMemoryHeap()->Free(grids[mipLevel].m_vertices);
		}
		MemoryHeap* heap = GetMemoryHeap();
		heap->Free(terrain->m_tileOrder);
		GetMemoryHeap()->Free(terrain->m_mip0Data);
		FreeHeapMemory(terrain->m_tiles);
		LegoS32 layer = terrain->m_textureLayerCount - 1;
		while (layer >= 0) {
			g_displayRenderer->ReleaseTextureResourceReference(terrain->m_layerTextures[layer], 1);
			layer -= 1;
		}
		g_displayRenderer->ReleaseTextureResourceReference(terrain->m_rockTexture, 1);
		// The editor data exists only in development mode.
		if (terrain->m_preOffsetHeights) {
			if (terrain->m_offsetHeightsChanged != 0) {
				terrain->SaveOffsetHeights(FALSE);
			}
			MemoryHeap* heap = GetMemoryHeap();
			heap->Free(terrain->m_preOffsetHeights);
			terrain->m_preOffsetHeights = NULL;
		}
		if (terrain->m_offsetHeights != NULL) {
			MemoryHeap* heap = GetMemoryHeap();
			heap->Free(terrain->m_offsetHeights);
			terrain->m_offsetHeights = NULL;
		}
		ModelPrimitiveTextureRecord* packet = terrain->m_packet;
		if (packet != NULL) {
			((RendererDrawPacketView*) packet)->ReleaseRendererDrawPacket();
			FreeHeapMemory(packet);
		}
		g_displayRenderer->ReleaseAuxiliaryResource(terrain->m_material);
	}
	terrain->DestroyModelBinding();
}

// The cTerrain2 destructor: releases the 256 draw records.
// STUB: LEGORACERS2 0x004c9210
TerrainObject::~TerrainObject()
{
	m_vtable = &g_terrainDispatch.m_base;
	m_transform.m_dispatch = g_terrainTransformDispatch;
	for (LegoS32 record = 0xff; record >= 0; record--) {
		((RendererDrawPacketView*) DrawRecord(record))->ReleaseRendererDrawPacket();
	}
	m_transform.m_dispatch = &g_carDisplayBaseTransformDispatch;
}

// The surface normal at a height point from its four neighbours (a point on
// the edge uses its own height for the missing one). Retail steps a row by
// the row count, so only square height maps get the right normals.
// STUB: LEGORACERS2 0x004c9260
void TerrainObject::CalcSurfaceNormal(Vector3* p_result, LegoS32 p_column, LegoS32 p_row)
{
	TerrainVertex* point = &m_heightData[m_columns * p_row + p_column];
	LegoS32 height = point->m_height;
	LegoS32 left = p_column == 0 ? height : point[-1].m_height;
	LegoS32 up = p_row == 0 ? height : point[-m_rows].m_height;
	LegoS32 right = p_column == m_columns - 1 ? height : point[1].m_height;
	LegoS32 down = p_row == m_rows - 1 ? height : point[m_rows].m_height;
	LegoFloat spanX = m_scale.m_x + m_scale.m_x;
	LegoFloat riseX = (LegoFloat) (right - left) * m_scale.m_y;
	LegoFloat riseZ = (LegoFloat) (down - up) * m_scale.m_y;
	LegoFloat spanZ = m_scale.m_z + m_scale.m_z;
	p_result->m_z = -(riseZ * spanX);
	p_result->m_x = -(riseX * spanZ);
	p_result->m_y = spanZ * spanX;
	p_result->Normalize();
	if (p_result->m_y < 0.0f) {
		ReportFatalError("Negative y?");
	}
}

// Turns the layers' "Alpha%i.tga" images into a 4-bit weight per layer and
// height point. A layer's brightness is its coverage; each later layer
// covers the ones before it, so their weights shrink by (1 - coverage).
// Weights go from 0 to 15 (coverage * 15.5, truncated).
// STUB: LEGORACERS2 0x004c9370
void TerrainObject::LoadAlphaLevels(LegoU8** p_alphaLevels)
{
	BitmapImage images[16];
	LegoS32 layer;
	for (layer = 0; layer < m_textureLayerCount; layer++) {
		LegoChar name[0x80];
		sprintf(name, "Alpha%i.tga", layer + 1);
		CharBuffer128 path;
		m_directory.CopyPathWithSeparatorTo(path.m_data, name);
		images[layer].LoadFile(path.m_data, 1);
	}

	for (LegoS32 column = 0; column < m_columns; column++) {
		for (LegoS32 row = 0; row < m_rows; row++) {
			LegoFloat weights[16];
			memset(weights, 0, sizeof(weights));
			LegoS32 layerCount = m_textureLayerCount;
			for (layer = 0; layer < layerCount; layer++) {
				// Palettised images: the entry's three colour bytes.
				const LegoU8* entry =
					(const LegoU8*) images[layer].m_palette + images[layer].m_pixels[m_columns * row + column] * 4;
				LegoS32 sum = entry[2] + entry[1] + entry[0];
				LegoFloat coverage = (LegoFloat) sum * 0.333333343f * 0.00392156886f;
				weights[layer] = coverage;
				LegoFloat remaining = 1.0f - coverage;
				for (LegoS32 below = 0; below < layer; below++) {
					weights[below] = remaining * weights[below];
				}
			}
			for (LegoS32 level = 0; level < 16; level++) {
				p_alphaLevels[level][m_columns * row + column] = (LegoU8) (LegoS32) (weights[level] * 15.5f);
			}
		}
	}

	// The images are destroyed last to first.
	for (layer = 15; layer >= 0; layer--) {
		images[layer].Destroy();
	}
}

// Lays out the tiles over the height map and fills their detail level 0
// grids: the bounds and centre from the lowest and highest point, the hole
// level, the (up to four) texture layers used in the tile, and each point
// with its layer weights. Then orders the tiles so that tiles with the same
// textures are drawn one after another. Development leftovers: the per-tile
// layer counts are painted over "alpha1.tga" and saved as
// "terrain layers.tga" (grey 0-4 layers, blue for more).
// STUB: LEGORACERS2 0x004c95b0
void TerrainObject::CreateGridInfo(LegoU8** p_alphaLevels)
{
	LegoS32 overflowingTiles = 0;
	m_tiles = (TerrainTile*) AllocateHeapMemory(m_tileCount * sizeof(TerrainTile));
	LegoS32 lastColumn = m_columns - 1;
	LegoS32 lastRow = m_rows - 1;
	LegoS32 columnStep = lastColumn / m_tileColumns;
	LegoS32 rowStep = lastRow / m_tileRows;
	LegoU32 tileIndex = 0;

	BitmapImage layerImage;
	LegoChar layerImagePath[0x80];
	strcpy(layerImagePath, m_directory.m_data);
	strcat(layerImagePath, "\\alpha1.tga");
	layerImage.LoadFile(layerImagePath, 1);
	LegoU8 entry[4];
	entry[3] = 0xff;
	LegoU32 shade;
	for (shade = 0; shade <= 4; shade++) {
		entry[0] = (LegoU8) (shade * 30);
		entry[1] = (LegoU8) (shade * 30);
		entry[2] = (LegoU8) (shade * 30);
		((LegoU32*) layerImage.m_palette)[shade] = *(LegoU32*) entry;
	}
	for (; shade < 16; shade++) {
		entry[0] = 0;
		entry[1] = 0;
		entry[3] = 0xff;
		entry[2] = (LegoU8) (shade * 30);
		((LegoU32*) layerImage.m_palette)[shade] = *(LegoU32*) entry;
	}

	m_tileColumnSpan = columnStep + 1;
	m_tileRowSpan = rowStep + 1;
	LegoS32 column;
	LegoS32 row;
	for (column = 0; column < lastColumn; column += columnStep) {
		for (row = 0; row < lastRow; row += rowStep) {
			TerrainTile* tile = &m_tiles[tileIndex];
			tile->m_column = (LegoS16) column;
			tile->m_row = (LegoS16) row;
			tile->m_topology = (tile->m_topology & 1) | 0xe;
			tileIndex++;
		}
	}

	// Bounds, centre and holes.
	TerrainTile* tile = m_tiles;
	for (tileIndex = 0; tileIndex < (LegoU32) m_tileCount; tileIndex++, tile++) {
		LegoU16 highest = 0;
		LegoU16 lowest = 0xffff;
		for (column = tile->m_column; column < tile->m_column + m_tileColumnSpan; column++) {
			for (row = tile->m_row; row < tile->m_row + m_tileRowSpan; row++) {
				TerrainVertex* point = &m_heightData[row * m_columns + column];
				if (point->m_height > highest) {
					highest = point->m_height;
				}
				if (point->m_height < lowest) {
					lowest = point->m_height;
				}
				// A hole inside the tile (not on its first column or row)
				// limits the tile to the hole level.
				if (column != tile->m_column && row != tile->m_row && (point->m_flags & 0x80) != 0) {
					tile->m_topology = (LegoS8) ((m_holeLevel << 1) | (tile->m_topology & 1));
				}
			}
		}
		GetVertexPosition(tile->m_column, tile->m_row, lowest, (Vector3*) tile->m_corners[0]);
		GetVertexPosition(tile->m_column, tile->m_row, highest, (Vector3*) tile->m_corners[1]);
		GetVertexPosition(tile->m_column + columnStep, tile->m_row, lowest, (Vector3*) tile->m_corners[2]);
		GetVertexPosition(tile->m_column + columnStep, tile->m_row, highest, (Vector3*) tile->m_corners[3]);
		GetVertexPosition(tile->m_column, tile->m_row + rowStep, lowest, (Vector3*) tile->m_corners[4]);
		GetVertexPosition(tile->m_column, tile->m_row + rowStep, highest, (Vector3*) tile->m_corners[5]);
		GetVertexPosition(tile->m_column + columnStep, tile->m_row + rowStep, lowest, (Vector3*) tile->m_corners[6]);
		GetVertexPosition(tile->m_column + columnStep, tile->m_row + rowStep, highest, (Vector3*) tile->m_corners[7]);
		GetVertexPosition(
			tile->m_column + m_tileColumnSpan / 2,
			tile->m_row + m_tileRowSpan / 2,
			((LegoS32) lowest + (LegoS32) highest) / 2,
			&tile->m_center
		);
	}

	// The texture layers of each tile, and its points.
	LegoS32 pointsPerTile = m_tileColumnSpan * m_tileRowSpan;
	TerrainVertex* points = (TerrainVertex*) GetMemoryHeap()->Allocate(
		pointsPerTile * m_tileCount * sizeof(TerrainVertex),
		"Mip0 sHMapPoint Data"
	);
	m_mip0Data = points;
	LegoS32 totalLayers = 0;
	tile = m_tiles;
	for (tileIndex = 0; tileIndex < (LegoU32) m_tileCount; tileIndex++, tile++) {
		LegoS32 used[16];
		memset(used, 0, sizeof(used));
		for (column = tile->m_column; column < tile->m_column + m_tileColumnSpan; column++) {
			for (row = tile->m_row; row < tile->m_row + m_tileRowSpan; row++) {
				for (LegoS32 layer = 0; layer < m_textureLayerCount; layer++) {
					if (p_alphaLevels[layer][row * m_columns + column] > 1) {
						used[layer] = 1;
					}
				}
			}
		}
		*(LegoU32*) tile->m_layerTextures = 0xffffffff;
		LegoS32 layerCount = 0;
		LegoS32 layer;
		for (layer = 0; layer < m_textureLayerCount; layer++) {
			if (used[layer] != 0) {
				if (layerCount < 4) {
					tile->m_layerTextures[layerCount] = (LegoS8) layer;
				}
				else {
					overflowingTiles++;
				}
				layerCount++;
			}
		}
		if (layerCount > 4) {
			PrintDiagnostic("Too many layers in grid box %d:", tileIndex);
			for (layer = 0; layer < m_textureLayerCount; layer++) {
				if (used[layer] != 0) {
					PrintDiagnostic("\tlayer %d", layer);
				}
			}
		}
		FillLayerImageBlock(&layerImage, tileIndex, (LegoU8) layerCount);

		TerrainVertexGrid* grid = &tile->m_vertexGrids[0];
		grid->m_vertices = points;
		grid->m_columns = (LegoS16) m_tileColumnSpan;
		grid->m_rows = (LegoS16) m_tileRowSpan;
		totalLayers += layerCount;
		TerrainVertex* destination = points;
		for (row = tile->m_row; row < tile->m_row + m_tileRowSpan; row++) {
			for (column = tile->m_column; column < tile->m_column + m_tileColumnSpan; column++) {
				*destination = m_heightData[row * m_columns + column];
				for (LegoS32 slot = 0; slot < 4; slot++) {
					LegoS32 slotLayer = tile->m_layerTextures[slot];
					if (slotLayer == -1) {
						break;
					}
					LegoU8 weight = p_alphaLevels[slotLayer][row * m_columns + column];
					LegoU16* weights = (LegoU16*) destination->m_unk0x06;
					switch (slot) {
					case 0:
						*weights = (*weights & 0xfff0) | (weight & 0xf);
						break;
					case 1:
						*weights = (*weights & 0xff0f) | ((weight & 0xf) << 4);
						break;
					case 2:
						*weights = (*weights & 0xf0ff) | ((weight & 0xf) << 8);
						break;
					case 3:
						*weights = (*weights & 0x0fff) | ((weight & 0xf) << 12);
						break;
					}
				}
				destination++;
			}
		}
		points += pointsPerTile;
	}

	CharBuffer128 layerCountPath;
	strcpy(layerCountPath.m_data, m_directory.m_data);
	strcat(layerCountPath.m_data, "\\terrain layers.tga");
	layerImage.WriteBitmapTgaFile(layerCountPath.m_data);
	if (overflowingTiles > 0) {
		ShowDiagnosticDialog("Too many layers in a grid");
	}
	layerImage.ReleaseStorage();

	// Draw order: each tile is followed by the next one with the same
	// textures, if any.
	MemoryHeap* heap = GetMemoryHeap();
	m_tileOrder = (TerrainTile**) heap->Allocate(m_tileCount * sizeof(TerrainTile*), "Texture ordering for terrain");
	m_tileOrder[0] = m_tiles;
	LegoU32 order;
	for (order = 0; order < (LegoU32) m_tileCount; order++) {
		m_tileOrder[order] = &m_tiles[order];
	}
	for (order = 1; order - 1 < (LegoU32) m_tileCount - 1; order++) {
		TerrainTile* previous = m_tileOrder[order - 1];
		LegoU32 match;
		for (match = order; match < (LegoU32) m_tileCount; match++) {
			LegoU32 slot;
			for (slot = 0; slot < 4; slot++) {
				if (previous->m_layerTextures[slot] != m_tileOrder[match]->m_layerTextures[slot]) {
					break;
				}
			}
			if (slot == 4) {
				break;
			}
		}
		if (match < (LegoU32) m_tileCount && match != order) {
			TerrainTile* swap = m_tileOrder[order];
			m_tileOrder[order] = m_tileOrder[match];
			m_tileOrder[match] = swap;
		}
	}

	// Bit 0 of the topology: same textures as the tile drawn before.
	TerrainTile* first = m_tileOrder[0];
	first->m_topology &= ~1;
	LegoU32 count;
	for (count = 0; count < 4; count++) {
		if (first->m_layerTextures[count] == -1) {
			break;
		}
	}
	first->m_layerCount = (LegoS8) count;
	for (order = 1; order < (LegoU32) m_tileCount; order++) {
		TerrainTile* previous = m_tileOrder[order - 1];
		TerrainTile* current = m_tileOrder[order];
		LegoU32 slot;
		for (slot = 0; slot < 4; slot++) {
			if (previous->m_layerTextures[slot] != current->m_layerTextures[slot]) {
				break;
			}
		}
		current->m_topology = (current->m_topology & ~1) | (slot == 4 ? 1 : 0);
		for (count = 0; count < 4; count++) {
			if (current->m_layerTextures[count] == -1) {
				break;
			}
		}
		current->m_layerCount = (LegoS8) count;
	}
	// Retail calls 0x004f5a00 (a jump to ReleaseStorage) again here.
	layerImage.ReleaseStorage();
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
	m_mippedMaterial = g_displayRenderer->LoadRendererMaterial(&properties, 0);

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
#if LR2_SWAP_ON_LOAD
		SwapTerrainWords(fileCursor, bytes);
#endif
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

// Builds detail levels 1 to 3 of every tile, each grid half the points of
// the one before (every second point, blended with its neighbours), until a
// level would have 4 cells or fewer.
// STUB: LEGORACERS2 0x004ca6a0
void TerrainObject::CreateMipLevels()
{
	LegoS32 level;
	for (level = 1; level < 4; level++) {
		TerrainVertexGrid* finer = &m_tiles->m_vertexGrids[level - 1];
		if ((finer->m_rows - 1) * (finer->m_columns - 1) <= 4) {
			m_mipLevels = level;
			return;
		}
		if (level >= m_detailLevels) {
			m_detailLevels = level + 1;
		}
		LegoS32 columns = (finer->m_columns - 1) / 2 + 1;
		LegoS32 rows = (finer->m_rows - 1) / 2 + 1;
		TerrainVertex* points = (TerrainVertex*) GetMemoryHeap()->Allocate(
			rows * columns * m_tileCount * sizeof(TerrainVertex),
			"MipX sHMapPoint Data"
		);
		TerrainTile* tile = m_tiles;
		for (LegoS32 tileIndex = 0; tileIndex < m_tileCount; tileIndex++, tile++) {
			TerrainVertexGrid* grid = &tile->m_vertexGrids[level];
			grid->m_columns = (LegoS16) columns;
			grid->m_rows = (LegoS16) rows;
			grid->m_vertices = points;
			grid->m_edgeHeights = NULL;
			for (LegoS32 edge = 0; edge < 4; edge++) {
				grid->m_edgeOffsets[1][edge] = 0;
				grid->m_edgeOffsets[0][edge] = 0;
			}
			for (LegoS32 column = 0; column < columns; column++) {
				for (LegoS32 row = 0; row < rows; row++) {
					CreateMipVertex(grid, grid - 1, column, row);
				}
			}
			points += rows * columns;
		}
	}
	m_mipLevels = level;
}

// The tile at a tile position (PS2 Terrain2::GetGridInfo).
// FUNCTION: LEGORACERS2 0x004ca850
TerrainTile* Terrain::GetGridTile(LegoS32 p_tileColumn, LegoS32 p_tileRow) const
{
	return &m_tiles[m_tileRows * p_tileColumn + p_tileRow];
}

// One point of a coarser detail level: the finer level's point under it and
// its eight neighbours, weighted 4 (centre), 2 (sides) and 1 (corners). Along
// the grid's edges only the points on the edge line count, so neighbouring
// tiles agree.
// FUNCTION: LEGORACERS2 0x004cab90
static void CreateMipVertex(TerrainVertexGrid* p_grid, TerrainVertexGrid* p_finer, LegoS32 p_column, LegoS32 p_row)
{
	LegoS32 kernel[3][3] = {{1, 2, 1}, {2, 4, 2}, {1, 2, 1}};
	TerrainVertex* points[9];
	LegoS32 weights[9];
	LegoS32 count = 0;
	LegoS32 center = 1;
	for (LegoS32 columnOffset = 0; columnOffset < 3; columnOffset++) {
		for (LegoS32 rowOffset = 0; rowOffset < 3; rowOffset++) {
			LegoS32 finerColumn = p_column * 2 + columnOffset - 1;
			LegoS32 finerRow = p_row * 2 + rowOffset - 1;
			if (finerColumn < 0 || finerRow < 0 || finerColumn >= p_finer->m_columns || finerRow >= p_finer->m_rows) {
				continue;
			}
			if ((p_column == 0 || p_column == p_grid->m_columns - 1) && columnOffset != 1) {
				continue;
			}
			if ((p_row == 0 || p_row == p_grid->m_rows - 1) && rowOffset != 1) {
				continue;
			}
			if (columnOffset == 1 && rowOffset == 1) {
				center = count;
			}
			points[count] = &p_finer->m_vertices[p_finer->m_columns * finerRow + finerColumn];
			weights[count] = kernel[columnOffset][rowOffset];
			count++;
		}
	}
	InterpolateHMapPoints(
		&p_grid->m_vertices[p_grid->m_columns * p_row + p_column],
		points,
		weights,
		count,
		center
	);
}

// The weighted average of some height points: height, normal and layer
// weights. The hole bit comes from the centre point.
// STUB: LEGORACERS2 0x004cace0
static void InterpolateHMapPoints(
	TerrainVertex* p_result,
	TerrainVertex** p_points,
	const LegoS32* p_weights,
	LegoS32 p_count,
	LegoS32 p_center
)
{
	LegoS32 weight;
	LegoS32 normalX = 0;
	LegoS32 normalY = 0;
	LegoS32 height = 0;
	LegoS32 index = 0;
	LegoS32 normalZ = 0;
	LegoS32 layer0 = 0;
	LegoS32 layer2 = 0;
	LegoS32 layer1 = 0;
	LegoS32 layer3 = 0;
	LegoS32 total = 0;
	while (index < p_count) {
		weight = p_weights[index];
		const TerrainVertex* point = p_points[index];
		total += weight;
		height += point->m_height * weight;
		normalX += (LegoS8) point->m_unk0x02[0] * weight;
		normalY += (LegoS8) point->m_unk0x02[1] * weight;
		normalZ += (LegoS8) point->m_unk0x02[2] * weight;
		LegoU32 layers = *(const LegoU16*) point->m_unk0x06;
		layer0 += (layers & 0xf) * weight;
		layer1 += ((layers >> 4) & 0xf) * weight;
		layer2 += ((layers >> 8) & 0xf) * weight;
		layer3 += (layers >> 12) * weight;
		index += 1;
	}
	p_result->m_height = (LegoU16) (height / total);
	p_result->m_unk0x02[0] = (LegoU8) (normalX / total);
	p_result->m_unk0x02[1] = (LegoU8) (normalY / total);
	p_result->m_unk0x02[2] = (LegoU8) (normalZ / total);
	LegoS32 layers = layer3 / total;
	layers = (0xf & (layer2 / total)) | (layers << 4);
	layers = (0xf & (layer1 / total)) | (layers << 4);
	layers = (0xf & (layer0 / total)) | (layers << 4);
	*(LegoU16*) p_result->m_unk0x06 = (LegoU16) layers;
	p_result->m_flags = (p_points[p_center]->m_flags & 0x80) | (p_result->m_flags & 0x7f);
}

// The weighted average of some edge heights. The last argument is unused
// (callers pass the centre index, as for InterpolateHMapPoints).
// FUNCTION: LEGORACERS2 0x004cae70
static void InterpolateEdgeHeights(
	LegoU16* p_result,
	const LegoU16* p_heights,
	const LegoS32* p_weights,
	LegoS32 p_count,
	LegoS32
)
{
	LegoS32 height = 0;
	LegoS32 total = 0;
	for (LegoS32 index = 0; index < p_count; index++) {
		total += p_weights[index];
		height += p_heights[index] * p_weights[index];
	}
	*p_result = (LegoU16) (height / total);
}

// The edge heights every detail level but the coarsest draws along its tile
// edges: its own last column and row, and the same edges as the next
// coarser level sees them (so a tile drawn finer than its neighbour can
// match it without cracks). Each tile also points at its left and top
// neighbours' right and bottom edges.
// STUB: LEGORACERS2 0x004caeb0
void TerrainObject::CreateMipEdges()
{
	LegoS32 level;
	for (level = 0; level < 4; level++) {
		if (level + 1 >= m_detailLevels) {
			break;
		}
		LegoS32 columns = m_tiles->m_vertexGrids[level].m_columns;
		LegoS32 rows = m_tiles->m_vertexGrids[level].m_rows;
		LegoS32 edgeLength = (rows + columns) * 2;
		LegoU16* edges = (LegoU16*) GetMemoryHeap()->Allocate(
			m_tileCount * edgeLength * sizeof(LegoU16),
			"Terrain Edge Mip Data"
		);
		LegoS32 tileIndex = 0;
		for (LegoS32 tileColumn = 0; tileColumn < m_tileColumns; tileColumn++) {
			for (LegoS32 tileRow = 0; tileRow < m_tileRows; tileRow++) {
				TerrainTile* tile = &m_tiles[tileIndex];
				AsTerrain()->GetGridTile(tileColumn, tileRow);
				TerrainVertexGrid* left = NULL;
				TerrainVertexGrid* top = NULL;
				if (tileColumn > 0) {
					left = &AsTerrain()->GetGridTile(tileColumn - 1, tileRow)->m_vertexGrids[level];
				}
				if (tileRow > 0) {
					top = &AsTerrain()->GetGridTile(tileColumn, tileRow - 1)->m_vertexGrids[level];
				}
				TerrainVertexGrid* grid = &tile->m_vertexGrids[level];
				grid->m_edgeOffsets[0][3] = (LegoS16) rows;
				grid->m_edgeOffsets[1][3] = (LegoS16) (columns + rows * 2);
				grid->m_edgeOffsets[1][1] = -1;
				grid->m_edgeOffsets[1][0] = -1;
				grid->m_edgeOffsets[0][1] = -1;
				grid->m_edgeOffsets[0][0] = -1;
				grid->m_edgeOffsets[1][2] = (LegoS16) (columns + rows);
				grid->m_edgeHeights = &edges[tileIndex * edgeLength];
				grid->m_edgeOffsets[0][2] = 0;
				if (left != NULL) {
					grid->m_edgeOffsets[0][0] =
						(LegoS16) (&left->m_edgeHeights[left->m_edgeOffsets[0][2]] - grid->m_edgeHeights);
					grid->m_edgeOffsets[1][0] =
						(LegoS16) (&left->m_edgeHeights[left->m_edgeOffsets[1][2]] - grid->m_edgeHeights);
				}
				if (top != NULL) {
					grid->m_edgeOffsets[0][1] =
						(LegoS16) (&top->m_edgeHeights[top->m_edgeOffsets[0][3]] - grid->m_edgeHeights);
					grid->m_edgeOffsets[1][1] =
						(LegoS16) (&top->m_edgeHeights[top->m_edgeOffsets[1][3]] - grid->m_edgeHeights);
				}
				grid->CreateMipEdgeData(grid + 1);
				tileIndex++;
			}
		}
	}
	m_edgeLevels = level;
}

// Fills this grid's edge heights: offsets [0][2] and [0][3] its own last
// column and last row; [1][2] and [1][3] the same edges at the coarser level
// (shared points copied, the points between them averaged), raised by one so
// they sit just above the coarser surface.
// STUB: LEGORACERS2 0x004cb100
void TerrainVertexGrid::CreateMipEdgeData(const TerrainVertexGrid* p_coarser)
{
	LegoU16* edgeHeights = (LegoU16*) m_edgeHeights;
	m_selection.m_edges[3] = 0;
	m_selection.m_edges[2] = 0;
	m_selection.m_edges[1] = 0;
	m_selection.m_edges[0] = 0;
	LegoS32 index;
	for (index = 0; index < m_rows; index++) {
		edgeHeights[m_edgeOffsets[0][2] + index] = m_vertices[m_columns * (index + 1) - 1].m_height;
	}
	for (index = 0; index < m_columns; index++) {
		edgeHeights[m_edgeOffsets[0][3] + index] = m_vertices[(m_rows - 1) * m_columns + index].m_height;
	}

	LegoU16* edge = &edgeHeights[m_edgeOffsets[1][2]];
	for (index = 0; index < m_rows; index += 2) {
		LegoU16 height = p_coarser->m_vertices[p_coarser->m_columns * (index / 2 + 1) - 1].m_height;
		edge[index] = height;
		if (index != 0 && index + 2 < m_rows) {
			edge[index] = height + 1;
		}
	}
	for (index = 1; index < m_rows; index += 2) {
		LegoS32 weights[2];
		LegoU16 heights[2];
		weights[0] = 1;
		weights[1] = 1;
		heights[0] = p_coarser->m_vertices[p_coarser->m_columns * (index / 2 + 1) - 1].m_height;
		heights[1] = p_coarser->m_vertices[p_coarser->m_columns * ((index + 1) / 2 + 1) - 1].m_height;
		InterpolateEdgeHeights(&edge[index], heights, weights, 2, 1);
		edge[index]++;
	}

	edge = &edgeHeights[m_edgeOffsets[1][3]];
	for (index = 0; index < m_columns; index += 2) {
		LegoU16 height = p_coarser->m_vertices[(p_coarser->m_rows - 1) * p_coarser->m_columns + index / 2].m_height;
		edge[index] = height;
		if (index != 0 && index + 2 < m_columns) {
			edge[index] = height + 1;
		}
	}
	for (index = 1; index < m_columns; index += 2) {
		LegoS32 weights[2];
		LegoU16 heights[2];
		weights[0] = 1;
		weights[1] = 1;
		LegoS32 lastRow = (p_coarser->m_rows - 1) * p_coarser->m_columns;
		heights[0] = p_coarser->m_vertices[lastRow + index / 2].m_height;
		heights[1] = p_coarser->m_vertices[lastRow + (index + 1) / 2].m_height;
		InterpolateEdgeHeights(&edge[index], heights, weights, 2, 1);
		edge[index]++;
	}
}

// Finds the largest tile radius and the widest tile, then the detail metrics.
// STUB: LEGORACERS2 0x004cb470
void ComputeTerrainTileBounds(TerrainObject* p_terrain)
{
	LegoFloat largest = 0.0f;
	LegoU8* tile = (LegoU8*) p_terrain->m_tiles + 0x10;
	LegoFloat widest = 0.0f;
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
#if LR2_SWAP_ON_LOAD
				// Retail reads the low byte of the weights word as its first
				// byte; on a big-endian host that byte is the second.
				case 0:
					weight = *(const LegoU16*) vertex->m_unk0x06 & 0xf;
					break;
				case 1:
					weight = (*(const LegoU16*) vertex->m_unk0x06 >> 4) & 0xf;
					break;
#else
				case 0:
					weight = vertex->m_unk0x06[0] & 0xf;
					break;
				case 1:
					weight = (vertex->m_unk0x06[0] >> 4) & 0xf;
					break;
#endif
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
	p_result->m_color[0] = (LegoU8) RoundToNearest(scale * sumRed);
	p_result->m_color[1] = (LegoU8) RoundToNearest(scale * sumGreen);
	p_result->m_color[2] = (LegoU8) RoundToNearest(scale * sumBlue);
	p_result->m_kind = (LegoS16) heaviestKind;
	LegoU32 flags = p_result->m_flags;
	flags = (flags & ~1u) | (flag0Set > flag0Clear ? 1 : 0);
	flags = (flags & 0xfffd) | ((flag1Set > flag1Clear ? 1 : 0) << 1);
	p_result->m_flags = (LegoU16) flags;
}

// Paints one tile's block of the layer count image (8-bit, one byte per
// pixel) with p_value. Retail takes the block's row from the tile index
// modulo the tile columns, which is the tile's row on a square tile layout.
// STUB: LEGORACERS2 0x004cbaa0
void TerrainObject::FillLayerImageBlock(BitmapImage* p_image, LegoS32 p_tile, LegoU8 p_value)
{
	LegoS32 blockWidth = (p_image->m_width - 1) / m_tileColumns;
	LegoS32 blockHeight = (p_image->m_height - 1) / m_tileRows;
	LegoS32 blockRow = p_tile % m_tileColumns;
	LegoS32 blockColumn = p_tile / m_tileColumns;
	LegoU8* pixel = blockColumn * blockWidth + (p_image->m_pixels + blockRow * p_image->m_width * blockHeight);
	LegoS32 line = blockHeight;
	if (line > 0) {
		do {
			memset(pixel, p_value, blockWidth);
			pixel += p_image->m_width;
			line--;
		} while (line > 0);
	}
}

// A height point's height moved by p_offset, clamped to 0..0xffff.
// FUNCTION: LEGORACERS2 0x004cbb50
static LegoS32 OffsetHeight(const TerrainVertex* p_point, LegoS16 p_offset)
{
	LegoS32 height = p_point->m_height + p_offset;
	if (height < 0) {
		return 0;
	}
	if (height > 0xffff) {
		height = 0xffff;
	}
	return height;
}

// Adds the hand-made height offsets of "ModData.hmd" (or "ModData.hmd~"
// with template flag bit 0) to the heights: one signed 16-bit offset per
// height point, row after row. In development mode the offsets stay loaded
// (all zero without the file) for the editor; otherwise they are freed.
// STUB: LEGORACERS2 0x004cbb80
void TerrainObject::ApplyOffsetHeights()
{
	CharBuffer128 path;
	m_directory.CopyPathWithSeparatorTo(path.m_data, "ModData.hmd");
	if (m_alternateOffsetHeights != 0) {
		path.AppendTilde();
	}
	LegoU32 bytes = m_columns * m_rows * sizeof(LegoS16);
	m_offsetHeights = (LegoS16*) GetMemoryHeap()->Allocate(bytes, "Terrain Mod Data");
	BOOL opened = TRUE;
	WinFile file(path.m_data, 0, &opened);
	if (opened != FALSE) {
		file.Read(m_offsetHeights, bytes, 1);
#if LR2_SWAP_ON_LOAD
		SwapArray16(m_offsetHeights, bytes / sizeof(LegoS16)); // little-endian s16 in the file
#endif
		for (LegoS32 column = 0; column < m_columns; column++) {
			for (LegoS32 row = 0; row < m_rows; row++) {
				LegoS32 index = m_columns * row + column;
				TerrainVertex* point = &m_heightData[index];
				point->m_height = (LegoU16) OffsetHeight(point, m_offsetHeights[index]);
			}
		}
	}
	else if (GetApplication()->IsDevelopmentMode() != FALSE) {
		LegoS16* offset = m_offsetHeights;
		for (LegoS32 column = 0; column < m_columns; column++) {
			for (LegoS32 row = 0; row < m_rows; row++) {
				*offset++ = 0;
			}
		}
	}
	if (GetApplication()->IsDevelopmentMode() == FALSE) {
		MemoryHeap* heap = GetMemoryHeap();
		heap->Free(m_offsetHeights);
		m_offsetHeights = NULL;
	}
}

// Marks the holes in the ground from "newholes.tga" (or "newholes.tga~"
// with template flag bit 2): a pixel at least half bright (and opaque)
// makes a hole of the point below and right of it. The image may be smaller
// than the height map by 2, 4 or 8, which sets the hole level 1, 2 or 3.
// Without the image there are no holes.
// STUB: LEGORACERS2 0x004cbd10
void TerrainObject::GetTerrainHoles()
{
	CharBuffer128 path;
	m_directory.CopyPathWithSeparatorTo(path.m_data, "newholes.tga");
	if (m_alternateHoles != 0) {
		path.AppendTilde();
	}
	BitmapImage holes;
	LegoS32 column;
	LegoS32 row;
	if (holes.LoadFile(path.m_data, 0) == FALSE) {
		for (column = 0; column < m_columns; column++) {
			for (row = 0; row < m_rows; row++) {
				m_heightData[m_columns * row + column].m_flags &= 0x7e;
			}
		}
	}
	else {
		LegoS32 columnScale = (m_columns - 1) / holes.m_width;
		LegoS32 rowScale = (m_rows - 1) / holes.m_height;
		if (columnScale == 8) {
			m_holeLevel = 3;
		}
		else if (columnScale == 4) {
			m_holeLevel = 2;
		}
		else if (columnScale == 2) {
			m_holeLevel = 1;
		}
		for (column = 0; column < m_columns; column++) {
			for (row = 0; row < m_rows; row++) {
				TerrainVertex* point = &m_heightData[m_columns * row + column];
				if (column != 0 && row != 0) {
					BitmapPixel pixel = holes.GetPixelColor((column - 1) / columnScale, (row - 1) / rowScale);
					LegoS32 brightness = pixel.m_channels[2] + pixel.m_channels[1] + pixel.m_channels[0];
					if ((LegoFloat) brightness * 0.00130718958f * ((LegoFloat) pixel.m_channels[3] * 0.00392156886f) >=
						0.5f) {
						point->m_flags |= 0x81;
						continue;
					}
				}
				point->m_flags &= 0x7e;
			}
		}
	}
	holes.Destroy();
}

// Saves the ground built from the height map as "TerrData.tdf", the file
// ReadTerrainData loads: the header, the height points of every detail
// level, the edge heights, the tiles and draw order (pointers stored as
// offsets) and the distant-view vertices.
// STUB: LEGORACERS2 0x004cbf30
void TerrainObject::WriteTerrainData()
{
	CharBuffer128 path;
	m_directory.CopyPathWithSeparatorTo(path.m_data, "TerrData.tdf");
	WinFile file(path.m_data, 1, NULL);
	LegoU32 version = 0x31464454; // "TDF1"
#if LR2_SWAP_ON_LOAD
	// The file stays little-endian: the header from swapped copies, the
	// arrays swapped around their writes.
	{
		LegoU32 header[8];
		LegoFloat heightScale = m_scale.m_y / m_baseScale.m_y;
		header[0] = version;
		header[1] = (LegoU32) m_textureLayerCount;
		header[2] = (LegoU32) m_columns;
		header[3] = (LegoU32) m_rows;
		memcpy(&header[4], &heightScale, 4);
		header[5] = (LegoU32) m_mipLevels;
		header[6] = (LegoU32) m_detailLevels;
		header[7] = (LegoU32) m_edgeLevels;
		SwapTerrainWords(header, sizeof(header));
		file.WriteExact(header, sizeof(header));
	}
#else
	file.WriteExact(&version, 4);
	file.WriteExact(&m_textureLayerCount, 4);
	file.WriteExact(&m_columns, 4);
	file.WriteExact(&m_rows, 4);
	LegoFloat heightScale = m_scale.m_y / m_baseScale.m_y;
	file.WriteExact(&heightScale, 4);
	file.WriteExact(&m_mipLevels, 4);
	file.WriteExact(&m_detailLevels, 4);
	file.WriteExact(&m_edgeLevels, 4);
#endif

	void* levels[4] = {NULL, NULL, NULL, NULL};
	levels[0] = m_mip0Data;
#if LR2_SWAP_ON_LOAD
	{
		LegoU32 count = (m_rows / m_tileRows + 1) * (m_columns / m_tileColumns + 1) * m_tileCount;
		SwapTerrainVertices(m_mip0Data, count);
		file.WriteExact(m_mip0Data, count * sizeof(TerrainVertex));
		SwapTerrainVertices(m_mip0Data, count);
	}
#else
	file.WriteExact(
		m_mip0Data,
		(m_rows / m_tileRows + 1) * (m_columns / m_tileColumns + 1) * m_tileCount * sizeof(TerrainVertex)
	);
#endif
	LegoS32 level;
	for (level = 1; level < m_mipLevels; level++) {
		TerrainVertexGrid* grid = &m_tiles->m_vertexGrids[level];
		levels[level] = grid->m_vertices;
#if LR2_SWAP_ON_LOAD
		LegoU32 count = ((grid[-1].m_rows - 1) / 2 + 1) * ((grid[-1].m_columns - 1) / 2 + 1) * m_tileCount;
		SwapTerrainVertices(grid->m_vertices, count);
		file.WriteExact(grid->m_vertices, count * sizeof(TerrainVertex));
		SwapTerrainVertices(grid->m_vertices, count);
#else
		file.WriteExact(
			grid->m_vertices,
			((grid[-1].m_rows - 1) / 2 + 1) * ((grid[-1].m_columns - 1) / 2 + 1) * m_tileCount * sizeof(TerrainVertex)
		);
#endif
	}

	void* edges[4] = {NULL, NULL, NULL, NULL};
	for (level = 0; level + 1 < m_detailLevels && level < 4; level++) {
		TerrainVertexGrid* grid = &m_tiles->m_vertexGrids[level];
		edges[level] = (void*) grid->m_edgeHeights;
#if LR2_SWAP_ON_LOAD
		LegoU32 bytes = (grid->m_rows + grid->m_columns) * m_tileCount * 4;
		SwapTerrainEdgeHeights((void*) grid->m_edgeHeights, bytes);
		file.WriteExact(grid->m_edgeHeights, bytes);
		SwapTerrainEdgeHeights((void*) grid->m_edgeHeights, bytes);
#else
		file.WriteExact(grid->m_edgeHeights, (grid->m_rows + grid->m_columns) * m_tileCount * 4);
#endif
	}

	LegoS32 tile;
	for (level = 0; level < m_detailLevels; level++) {
		for (tile = 0; tile < m_tileCount; tile++) {
			TerrainVertexGrid* grid = &m_tiles[tile].m_vertexGrids[level];
			*(LegoU32*) &grid->m_vertices -= (LegoU32) levels[level];
			*(LegoU32*) &grid->m_edgeHeights -= (LegoU32) edges[level];
		}
	}
#if LR2_SWAP_ON_LOAD
	SwapTerrainTiles(m_tiles, m_tileCount);
	file.WriteExact(m_tiles, m_tileCount * sizeof(TerrainTile));
	SwapTerrainTiles(m_tiles, m_tileCount);
#else
	file.WriteExact(m_tiles, m_tileCount * sizeof(TerrainTile));
#endif
	for (level = 0; level < m_detailLevels; level++) {
		for (tile = 0; tile < m_tileCount; tile++) {
			TerrainVertexGrid* grid = &m_tiles[tile].m_vertexGrids[level];
			*(LegoU32*) &grid->m_vertices += (LegoU32) levels[level];
			*(LegoU32*) &grid->m_edgeHeights += (LegoU32) edges[level];
		}
	}

	LegoS32 order;
	for (order = 0; order < m_tileCount; order++) {
		*(LegoU32*) &m_tileOrder[order] -= (LegoU32) m_tiles;
	}
#if LR2_SWAP_ON_LOAD
	SwapTerrainWords(m_tileOrder, m_tileCount * sizeof(TerrainTile*));
	file.WriteExact(m_tileOrder, m_tileCount * sizeof(TerrainTile*));
	SwapTerrainWords(m_tileOrder, m_tileCount * sizeof(TerrainTile*));
#else
	file.WriteExact(m_tileOrder, m_tileCount * sizeof(TerrainTile*));
#endif
	for (order = 0; order < m_tileCount; order++) {
		*(LegoU32*) &m_tileOrder[order] += (LegoU32) m_tiles;
	}

	for (LegoS32 region = 0; region < 0x100; region++) {
		RendererVertexBuffer* vertices = DrawRecord(region)->m_vertexBuffer;
		const RendererVertexBufferDispatch* dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		DecompThiscallVoid(&dispatch->m_setCursor, vertices, 0);
		for (LegoS32 vertex = 0; vertex < (LegoS32) DecompThiscall(&dispatch->m_getCount, vertices); vertex++) {
#if LR2_SWAP_ON_LOAD
			LegoU8 record[0x20]; // position, normal, texture coordinate
			memcpy(record, DecompThiscall(&dispatch->m_getCurrentPosition, vertices), sizeof(Vector3));
			memcpy(record + 0x0c, DecompThiscall(&dispatch->m_getCurrentNormal, vertices), sizeof(Vector3));
			memcpy(
				record + 0x18,
				DecompThiscall(&dispatch->m_getCurrentTextureCoordinate, vertices, 0),
				sizeof(RendererTextureCoordinate)
			);
			SwapTerrainWords(record, sizeof(record));
			file.WriteExact(record, sizeof(record));
#else
			file.WriteExact(DecompThiscall(&dispatch->m_getCurrentPosition, vertices), sizeof(Vector3));
			file.WriteExact(DecompThiscall(&dispatch->m_getCurrentNormal, vertices), sizeof(Vector3));
			file.WriteExact(
				DecompThiscall(&dispatch->m_getCurrentTextureCoordinate, vertices, 0),
				sizeof(RendererTextureCoordinate)
			);
#endif
			DecompThiscallVoid(&dispatch->m_advanceCursor, vertices);
		}
	}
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
#if LR2_SWAP_ON_LOAD
	SwapInPlace32(&m_textureLayerCount);
	SwapInPlace32(&m_columns);
	SwapInPlace32(&m_rows);
#endif
	m_columnOrigin = (LegoFloat) (m_columns >> 1);
	m_rowOrigin = (LegoFloat) (m_rows >> 1);
	m_tileColumnSpan = (m_columns - 1) / m_tileColumns + 1;
	m_tileRowSpan = (m_rows - 1) / m_tileRows + 1;
	LegoFloat heightScale;
	file.Read(&heightScale, 4, 1);
#if LR2_SWAP_ON_LOAD
	heightScale = ByteSwapFloat(heightScale);
#endif
	m_baseScale = m_scale;
	m_scale.m_y = heightScale * m_scale.m_y;
	m_inverseScale.m_y = 1.0f / m_scale.m_y;
	file.Read(&m_mipLevels, 4, 1);
	file.Read(&m_detailLevels, 4, 1);
	file.Read(&m_edgeLevels, 4, 1);
#if LR2_SWAP_ON_LOAD
	SwapInPlace32(&m_mipLevels);
	SwapInPlace32(&m_detailLevels);
	SwapInPlace32(&m_edgeLevels);
#endif

	LegoU32 tileBytes = m_tileCount * 0x120;
	m_tiles = (TerrainTile*) AllocateHeapMemory(tileBytes);

	LegoS32 tileWidth = m_columns / m_tileColumns + 1;
	LegoS32 tileHeight = m_rows / m_tileRows + 1;
	LegoU32 mip0Bytes = tileHeight * tileWidth * m_tileCount * 8;
	m_mip0Data = GetMemoryHeap()->Allocate(mip0Bytes, "Mip0 sHMapPoint Data - loaded");
	MemoryHeap* heap = GetMemoryHeap();
	m_tileOrder = (TerrainTile**) heap->Allocate(m_tileCount * 4, "Texture ordering for terrain - loaded");

	void* levels[4] = {m_mip0Data, NULL, NULL, NULL};
	LegoS32 width = tileWidth;
	LegoS32 height = tileHeight;
	for (LegoS32 level = 1; level < m_mipLevels; level++) {
		width = (width - 1) / 2 + 1;
		height = (height - 1) / 2 + 1;
		levels[level] = GetMemoryHeap()->Allocate(m_tileCount * height * width * 8, "MipX sHMapPoint Data - loaded");
	}
	file.Read(m_mip0Data, mip0Bytes, 1);
#if LR2_SWAP_ON_LOAD
	SwapTerrainVertices(m_mip0Data, mip0Bytes / g_terrainVertexSize);
#endif
	width = tileWidth;
	height = tileHeight;
	for (LegoS32 readLevel = 1; readLevel < m_mipLevels; readLevel++) {
		width = (width - 1) / 2 + 1;
		height = (height - 1) / 2 + 1;
		file.Read(levels[readLevel], m_tileCount * height * width * 8, 1);
#if LR2_SWAP_ON_LOAD
		SwapTerrainVertices(levels[readLevel], m_tileCount * height * width);
#endif
	}

	void* edges[4] = {NULL, NULL, NULL, NULL};
	width = tileWidth;
	height = tileHeight;
	for (LegoS32 edgeLevel = 1; edgeLevel < m_detailLevels; edgeLevel++) {
		LegoU32 bytes = (width + height) * m_tileCount * 4;
		edges[edgeLevel - 1] = GetMemoryHeap()->Allocate(bytes, "Terrain Edge Mip Data - loaded");
		file.Read(edges[edgeLevel - 1], bytes, 1);
#if LR2_SWAP_ON_LOAD
		SwapTerrainEdgeHeights(edges[edgeLevel - 1], bytes);
#endif
		width = (width - 1) / 2 + 1;
		height = (height - 1) / 2 + 1;
		if (edgeLevel >= 4) {
			break;
		}
	}

	file.Read(m_tiles, tileBytes, 1);
#if LR2_SWAP_ON_LOAD
	SwapTerrainTiles(m_tiles, m_tileCount); // the offsets, before they become pointers
#endif
	for (LegoS32 fixLevel = 0; fixLevel < m_detailLevels; fixLevel++) {
		LegoU8* grid = (LegoU8*) m_tiles + 0x90 + fixLevel * 0x20;
		for (LegoS32 tile = 0; tile < m_tileCount; tile++, grid += 0x120) {
			*(LegoU32*) grid += (LegoU32) levels[fixLevel];
			*(LegoU32*) (grid + 8) += (LegoU32) edges[fixLevel];
		}
	}
	file.Read(m_tileOrder, m_tileCount * 4, 1);
#if LR2_SWAP_ON_LOAD
	SwapTerrainWords(m_tileOrder, m_tileCount * 4);
#endif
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

static inline void AddTerrainTextureSlot(ModelPrimitiveTextureRecord* p_packet, LegoS32 p_texture)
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

// GLOBAL: LEGORACERS2 0x00531a14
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
