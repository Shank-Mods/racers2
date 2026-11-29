#include "core/application/application.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "memory/memoryheap.h"
#include "render/core/renderer.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <new.h>
#include <string.h>

__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_address);
GameObject* __cdecl FindGameObjectByName(const LegoChar* p_name, LegoU32 p_unused, const LegoU32* p_typeMask);

// A waterfall ("cWaterFall", type 9; PS2 WaterFall). It follows a named
// model object (the falling water) and a named edge object, and keeps three
// sets of particles from the shared particle pool: 32 splashes, 32 more and
// 64 drops. Stage one: construction, setup, shutdown and the update's
// outline. Finding the edges (0x004ce7a0), updating the model (0x004cef80),
// the splash and drop particles (0x004cf2b0 / 0x004cf740 / 0x004cf900 /
// 0x004cfb80) and drawing (0x004cfc00 / 0x004cfcf0) are guards.

struct WaterFallTemplate {
	GameObjectTemplate m_base; // 0x00
	CharBuffer24 m_modelName;  // 0x34, the water model object
	LegoU32 m_unk0x4c;         // 0x4c, passed to the edge finder
	LegoU8 m_color[4];         // 0x50
	undefined m_unk0x54[0x60 - 0x54];
	CharBuffer24 m_edgeName;   // 0x60
	undefined m_unk0x78[0x7c - 0x78];
};
DECOMP_SIZE_ASSERT(WaterFallTemplate, 0x7c);

struct WaterFall : GameObject {
	WaterFall(WaterFallTemplate* p_template);

	WaterFallTemplate m_data;     // 0x058
	GameObject* m_model;          // 0x0d4
	GameObject* m_edge;           // 0x0d8
	void* m_splashes[32];         // 0x0dc
	void* m_secondSplashes[32];   // 0x15c
	void* m_drops[64];            // 0x1dc
	undefined m_unk0x2dc[0x49c - 0x2dc];
	LegoU32 m_unk0x49c;           // 0x49c
	LegoS32 m_dropletTexture;     // 0x4a0
	LegoS32 m_smokeTexture;       // 0x4a4
	undefined m_unk0x4a8[0x4b0 - 0x4a8];
	LegoU32 m_unk0x4b0;           // 0x4b0
	LegoU32 m_unk0x4b4;           // 0x4b4
	LegoU32 m_unk0x4b8;           // 0x4b8
	LegoU32 m_unk0x4bc;           // 0x4bc
	LegoU32 m_unk0x4c0;           // 0x4c0
	LegoU32 m_unk0x4c4;           // 0x4c4
	LegoU8 m_color[4];            // 0x4c8, the record colour as B, G, R with alpha 0xff
	LegoU32 m_unk0x4cc[3];        // 0x4cc
	LegoBool32 m_developmentMode; // 0x4d8

	void FindEdges(LegoU32 p_value);
	void FreeParticles();
	void FindNamedObjects();
};
DECOMP_SIZE_ASSERT(WaterFall, 0x4dc);

void __fastcall InitializeWaterFall(GameObject* p_object, void*);
LegoU32 __fastcall UpdateWaterFall(GameObject* p_object, void*, LegoU32);
void __fastcall RemoveWaterFall(GameObject* p_object, void*);
static void __fastcall DrawWaterFall(GameObject* p_object, void*);
static void __fastcall RenderWaterFall(GameObject* p_object, void*, LegoU32);

// Retail table 0x005368fc.
static const GameObjectDispatchView g_waterFallDispatch = {
	&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeWaterFall,
	&GameObjectBaseZero,
	&UpdateWaterFall,
	&RemoveWaterFall,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&DrawWaterFall,
	&RenderWaterFall,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

// STUB: LEGORACERS2 0x004ce3c0
WaterFall::WaterFall(WaterFallTemplate* p_template) : GameObject(0x900, &p_template->m_base, NULL)
{
	m_vtable = &g_waterFallDispatch;
	memcpy(&m_data, p_template, sizeof(m_data));
	m_model = NULL;
	m_edge = NULL;
	m_unk0x4b0 = 0;
	m_unk0x4b4 = 0;
	m_color[2] = m_data.m_color[0];
	m_color[1] = m_data.m_color[1];
	m_color[0] = m_data.m_color[2];
	m_color[3] = m_data.m_color[3];
	m_unk0x4cc[0] = 0;
	m_unk0x4cc[1] = 0;
	m_unk0x4b8 = 0;
	m_unk0x4c4 = 0;
	m_unk0x4c0 = 0;
	m_unk0x4bc = 0;
	m_unk0x49c = 0;
	m_color[3] = 0xff;
	m_unk0x4cc[2] = 0;
}

void WaterFall::FindNamedObjects()
{
	m_model = m_data.m_modelName.m_data[0] != '\0' ? FindGameObjectByName(m_data.m_modelName.m_data, 1, NULL) : NULL;
	m_edge = m_data.m_edgeName.m_data[0] != '\0' ? FindGameObjectByName(m_data.m_edgeName.m_data, 1, NULL) : NULL;
}

// PS2 WaterFall::InitialiseObject.
// STUB: LEGORACERS2 0x004ce500
void __fastcall InitializeWaterFall(GameObject* p_object, void*)
{
	WaterFall* water = (WaterFall*) p_object;
	water->Initialize();
	water->m_smokeTexture = g_displayRenderer->CreateTextureResource(
		"game data\\common\\effects\\common\\textures\\smoke1.tga",
		0,
		-1,
		1,
		1
	);
	water->m_dropletTexture = g_displayRenderer->CreateTextureResource(
		"game data\\common\\effects\\common\\textures\\waterfall_effects\\water_droplet.tga",
		0,
		-1,
		1,
		1
	);
	memset(water->m_splashes, 0, sizeof(water->m_splashes));
	memset(water->m_secondSplashes, 0, sizeof(water->m_secondSplashes));
	memset(water->m_drops, 0, sizeof(water->m_drops));
	water->FindNamedObjects();
	water->FindEdges(water->m_data.m_unk0x4c);
	water->m_developmentMode = GetApplication()->IsDevelopmentMode();
}

// PS2 WaterFall::ShutDownObject.
// STUB: LEGORACERS2 0x004ce5f0
void __fastcall RemoveWaterFall(GameObject* p_object, void*)
{
	WaterFall* water = (WaterFall*) p_object;
	water->FreeParticles();
	water->m_unk0x4c4 = 0;
	water->m_unk0x4c0 = 0;
	water->m_unk0x4bc = 0;
	g_displayRenderer->ReleaseTextureResourceReference(water->m_dropletTexture, 1);
	g_displayRenderer->ReleaseTextureResourceReference(water->m_smokeTexture, 1);
	water->Remove();
}

// PS2 WaterFall::FreeParticles.
// FUNCTION: LEGORACERS2 0x004ce640
void WaterFall::FreeParticles()
{
	LegoS32 index;
	for (index = 0; index < 32; index++) {
		g_foyerSceneCirclePool.FreeRecord(m_splashes[index]);
		m_splashes[index] = NULL;
	}
	for (index = 0; index < 32; index++) {
		g_foyerSceneCirclePool.FreeRecord(m_secondSplashes[index]);
		m_secondSplashes[index] = NULL;
	}
	for (index = 0; index < 64; index++) {
		g_foyerSceneCirclePool.FreeRecord(m_drops[index]);
		m_drops[index] = NULL;
	}
}

// PS2 WaterFall::UpdateObject. The model and edge are looked up again while
// missing (or always in development mode); a new model rebuilds the edges.
// STUB: LEGORACERS2 0x004ce6c0
LegoU32 __fastcall UpdateWaterFall(GameObject* p_object, void*, LegoU32)
{
	WaterFall* water = (WaterFall*) p_object;
	GameObject* previousModel = water->m_model;
	if (previousModel == NULL || water->m_developmentMode != FALSE) {
		water->m_model = water->m_data.m_modelName.m_data[0] != '\0'
							 ? FindGameObjectByName(water->m_data.m_modelName.m_data, 1, NULL)
							 : NULL;
	}
	if (water->m_edge == NULL || water->m_developmentMode != FALSE) {
		water->m_edge = water->m_data.m_edgeName.m_data[0] != '\0'
							? FindGameObjectByName(water->m_data.m_edgeName.m_data, 1, NULL)
							: NULL;
	}
	if (previousModel != water->m_model) {
		water->FreeParticles();
		water->FindEdges(water->m_data.m_unk0x4c);
	}
	if (water->m_model != NULL) {
		ReportUnfinishedFunction(0x004cef80); // model, splashes and drops
	}
	return 0;
}

// PS2 WaterFall::FindWaterfallEdges.
void WaterFall::FindEdges(LegoU32)
{
	ReportUnfinishedFunction(0x004ce7a0);
}

// Retail 0x004cfc00 (slot +0x30; inside the inventory entry at 0x004cfb80).
static void __fastcall DrawWaterFall(GameObject*, void*)
{
	ReportUnfinishedFunction(0x004cfc00);
}

// Retail 0x004cfcf0 (slot +0x34).
static void __fastcall RenderWaterFall(GameObject*, void*, LegoU32)
{
	ReportUnfinishedFunction(0x004cfcf0);
}

static const LegoChar* __fastcall GetWaterFallFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004cfe30 (inside the inventory entry at 0x004cfe10).
static GameObject* __fastcall ConstructWaterFall(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(WaterFall));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) WaterFall((WaterFallTemplate*) p_template);
}

// Retail table 0x00536958.
static const GameObjectFactoryDispatch g_waterFallFactoryDispatch = {
	&GetWaterFallFactoryClassName,
	&ConstructWaterFall,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct WaterFallFactoryRegistration : GameObjectFactoryEntry {
	WaterFallFactoryRegistration() : GameObjectFactoryEntry("cWaterFall") { m_vtable = &g_waterFallFactoryDispatch; }
};

// Registered by the static initializer at 0x004cfe10.
// GLOBAL: LEGORACERS2 0x0067b6d8
static WaterFallFactoryRegistration g_waterFallFactoryRegistration;
