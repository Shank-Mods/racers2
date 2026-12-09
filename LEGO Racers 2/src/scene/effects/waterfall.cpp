#include "core/application/application.h"
#include "game/objects/gameobjectcontrol.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/state/gamerandom.h"
#include "math/floatround.h"
#include "math/matrix3.h"
#include "math/scalarutil.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "physics/timing/simulationtiming.h"
#include "render/buffers/rendererbuffer.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/models/modelrendering.h"
#include "render/models/modelresource.h"
#include "scene/effects/effectsystems.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <math.h>
#include <new.h>
#include <string.h>

__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_address);
GameObject* __cdecl FindGameObjectByName(const LegoChar* p_name, LegoU32 p_unused, const LegoU32* p_typeMask);
void __fastcall FUN_0048b0c0(void* p_this, void*, LegoU32 p_value);
LegoS32 __fastcall GetWaterSheetBackSortKey(GameObject* p_sheet, void*);

extern LegoFloat g_spriteSineTable[256];
extern LegoU32 g_spriteSineTableInitialized;

// A waterfall ("cWaterFall", type 9; PS2 WaterFall). It follows a named
// model object (the falling water, whose texture coordinates it scrolls) and
// a named water sheet (the pool below; only its draw order is used). The
// bottom edge of the model is traced as a chain of up to 16 points, and three
// sets of particles from the shared particle pool are spread along it:
// splashes (pairs, one rising), mist puffs that pulse in size, and drops
// thrown outward that fall back under gravity.

// One point of the bottom edge.
struct WaterFallEdge {
	Vector3 m_position;  // 0x00, world space once FindEdges finishes
	Vector3 m_direction; // 0x0c, the vertex normal flattened onto the ground
	LegoFloat m_length;  // 0x18, distance from the previous point (0 for the first)
};
DECOMP_SIZE_ASSERT(WaterFallEdge, 0x1c);

// A particle pool record as the waterfall uses it.
struct WaterFallParticle {
	Vector3 m_velocity;               // 0x00, drops only
	LegoU32 m_baseColor;              // 0x0c, unused here
	Vector3 m_position;               // 0x10
	LegoU32 m_color;                  // 0x1c
	EffectSpriteFrame m_frame;        // 0x20
	LegoFloat m_unk0x34;              // 0x34, drops set 0.005
	LegoFloat m_width;                // 0x38
	LegoFloat m_height;               // 0x3c
	undefined m_unk0x40[0x4c - 0x40]; // 0x40
	LegoS32 m_age;                    // 0x4c, 16.16 fixed point
	LegoS32 m_ageStep;                // 0x50, added to the age every update
	LegoFloat m_rise;                 // 0x54, splashes: height step; mist: base size
	LegoFloat m_floorHeight;          // 0x58, drops are freed below this
};
DECOMP_STATIC_ASSERT(offsetof(WaterFallParticle, m_frame) == 0x20);
DECOMP_STATIC_ASSERT(offsetof(WaterFallParticle, m_age) == 0x4c);
DECOMP_STATIC_ASSERT(offsetof(WaterFallParticle, m_floorHeight) == 0x58);

struct WaterFallTemplate {
	WaterFallTemplate() : m_base(GameObjectControl().m_value) {}
	GameObjectTemplate m_base;   // 0x00
	CharBuffer24 m_modelName;    // 0x34, the water model object
	LegoS32 m_scrollDirection;   // 0x4c, 0/1 scroll U/V, 2/3 the same reversed
	LegoU8 m_color[4];           // 0x50
	LegoFloat m_density;         // 0x54, particle amount, clamped to 0..1
	LegoFloat m_scrollSpeeds[2]; // 0x58, per texture layer
	CharBuffer24 m_sheetName;    // 0x60, the water sheet below
	LegoFloat m_splashScale;     // 0x78, particle size and speed
};
DECOMP_SIZE_ASSERT(WaterFallTemplate, 0x7c);
DECOMP_STATIC_ASSERT(offsetof(WaterFallTemplate, m_scrollSpeeds) == 0x58);
DECOMP_STATIC_ASSERT(offsetof(WaterFallTemplate, m_splashScale) == 0x78);

struct WaterFall : GameObject {
	WaterFall(WaterFallTemplate* p_template);

	WaterFallTemplate m_data;     // 0x058
	GameObject* m_model;          // 0x0d4
	GameObject* m_sheet;          // 0x0d8
	void* m_splashes[32];         // 0x0dc
	void* m_mist[32];             // 0x15c
	void* m_drops[64];            // 0x1dc
	WaterFallEdge m_edges[16];    // 0x2dc
	LegoS32 m_edgeCount;          // 0x49c
	LegoS32 m_dropletTexture;     // 0x4a0
	LegoS32 m_smokeTexture;       // 0x4a4
	LegoFloat m_bottomHeight;     // 0x4a8, lowest model vertex
	LegoFloat m_edgeLength;       // 0x4ac, length of the edge chain
	LegoFloat m_scroll[2];        // 0x4b0, texture scroll per layer, kept within 8
	LegoFloat m_cullRadius;       // 0x4b8
	LegoS32 m_splashCount;        // 0x4bc
	LegoS32 m_mistCount;          // 0x4c0
	LegoS32 m_dropCount;          // 0x4c4
	LegoU8 m_color[4];            // 0x4c8, the record colour as B, G, R with alpha 0xff
	Vector3 m_center;             // 0x4cc, centre of the edge points' bounds
	LegoBool32 m_developmentMode; // 0x4d8

	void FindEdges(LegoU32 p_unused);
	void FreeParticles();
	void FindNamedObjects();
	void UpdateModel();
	void FindEdgePosition(LegoFloat p_distance, LegoS32* p_edge, LegoFloat* p_fraction);
	void CreateWaterSplashes();
	void UpdateWaterSplashes();
	void CreateWaterDrops();
	void UpdateWaterDrops();
};
DECOMP_SIZE_ASSERT(WaterFall, 0x4dc);
DECOMP_STATIC_ASSERT(offsetof(WaterFall, m_edges) == 0x2dc);
DECOMP_STATIC_ASSERT(offsetof(WaterFall, m_edgeCount) == 0x49c);
DECOMP_STATIC_ASSERT(offsetof(WaterFall, m_scroll) == 0x4b0);
DECOMP_STATIC_ASSERT(offsetof(WaterFall, m_center) == 0x4cc);

// Retail clears the sign bit through memory.
inline LegoFloat AbsoluteWaterFallValue(LegoFloat p_value)
{
	*(LegoU32*) &p_value &= 0x7fffffff;
	return p_value;
}

// Retail converts through the x87 FPU in its current rounding mode.
inline LegoS32 RoundWaterFallValue(LegoFloat p_value)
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

inline LegoFloat NextWaterFallRandomUnit()
{
	return GetGameRandomState()->m_floatStreams[1].NextUnit();
}

// The same stream stepped in line, as retail does in some places.
inline LegoFloat StepWaterFallRandom()
{
	GameFloatRandom* stream = &GetGameRandomState()->m_floatStreams[1];
	stream->m_frame = stream->m_multiplier * stream->m_frame + stream->m_increment;
	union {
		LegoU32 m_bits;
		LegoFloat m_float;
	} value;
	value.m_bits = (stream->m_mantissaMask & stream->m_frame) | stream->m_state;
	return value.m_float - 1.0f;
}

inline const RendererVertexBufferDispatch* WaterFallVertexDispatch(RendererVertexBuffer* p_buffer)
{
	return (const RendererVertexBufferDispatch*) p_buffer->m_vtable;
}

inline ModelResource* GetWaterFallModel(GameObject* p_object)
{
	return (ModelResource*) ((GameObjectModelBinding*) p_object->m_unk0x48)->m_model;
}

void __fastcall WaterFallInitialiseObject(GameObject* p_object, void*);
LegoU32 __fastcall UpdateWaterFall(GameObject* p_object, void*, LegoU32);
void __fastcall WaterFallShutDownObject(GameObject* p_object, void*);
static void __fastcall DrawWaterFall(GameObject* p_object, void*);
void __fastcall WaterFallRenderDirectly(GameObject* p_object, void*, LegoU32);

// Retail table 0x005368fc.
// GLOBAL: LEGORACERS2 0x005368fc
static const GameObjectDispatchView g_waterFallDispatch = {
	&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&WaterFallInitialiseObject,
	&GameObjectBaseZero,
	&UpdateWaterFall,
	&WaterFallShutDownObject,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&DrawWaterFall,
	&WaterFallRenderDirectly,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

// STUB: LEGORACERS2 0x004ce3c0
WaterFall::WaterFall(WaterFallTemplate* p_template) : GameObject(e_gameObjectClass9, &p_template->m_base, NULL)
{
	m_vtable = &g_waterFallDispatch;
	memcpy(&m_data, p_template, sizeof(m_data));
	m_model = NULL;
	m_sheet = NULL;
	m_scroll[0] = 0.0f;
	m_scroll[1] = 0.0f;
	m_color[2] = m_data.m_color[0];
	m_color[1] = m_data.m_color[1];
	m_color[0] = m_data.m_color[2];
	m_color[3] = m_data.m_color[3];
	m_center.m_x = 0.0f;
	m_center.m_y = 0.0f;
	m_cullRadius = 0.0f;
	m_dropCount = 0;
	m_mistCount = 0;
	m_splashCount = 0;
	m_edgeCount = 0;
	m_color[3] = 0xff;
	m_center.m_z = 0.0f;
}

inline void WaterFall::FindNamedObjects()
{
	m_model = m_data.m_modelName.m_data[0] != '\0' ? FindGameObjectByName(m_data.m_modelName.m_data, 1, NULL) : NULL;
	m_sheet = m_data.m_sheetName.m_data[0] != '\0' ? FindGameObjectByName(m_data.m_sheetName.m_data, 1, NULL) : NULL;
}

// PS2 WaterFall::InitialiseObject.
// PS2 cWaterFall::InitialiseObject.
// STUB: LEGORACERS2 0x004ce500
void __fastcall WaterFallInitialiseObject(GameObject* p_object, void*)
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
	memset(water->m_mist, 0, sizeof(water->m_mist));
	memset(water->m_drops, 0, sizeof(water->m_drops));
	water->FindNamedObjects();
	water->FindEdges(water->m_data.m_scrollDirection);
	water->m_developmentMode = GetApplication()->IsDevelopmentMode();
}

// PS2 WaterFall::ShutDownObject.
// PS2 cWaterFall::ShutDownObject.
// STUB: LEGORACERS2 0x004ce5f0
void __fastcall WaterFallShutDownObject(GameObject* p_object, void*)
{
	WaterFall* water = (WaterFall*) p_object;
	water->FreeParticles();
	water->m_dropCount = 0;
	water->m_mistCount = 0;
	water->m_splashCount = 0;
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
		g_foyerSceneCirclePool.FreeRecord(m_mist[index]);
		m_mist[index] = NULL;
	}
	for (index = 0; index < 64; index++) {
		g_foyerSceneCirclePool.FreeRecord(m_drops[index]);
		m_drops[index] = NULL;
	}
}

// PS2 WaterFall::UpdateObject. The model and sheet are looked up again while
// missing (or always in development mode); a new model rebuilds the edges.
// While there is a model its texture scrolls and the particles move, expire
// and are replaced.
// FUNCTION: LEGORACERS2 0x004ce6c0
LegoU32 __fastcall UpdateWaterFall(GameObject* p_object, void*, LegoU32)
{
	GameObject* previousModel;
	WaterFall* water = (WaterFall*) p_object;
	previousModel = water->m_model;
	if (previousModel == NULL || water->m_developmentMode != FALSE) {
		if (water->m_data.m_modelName.m_data[0] != '\0') {
			water->m_model = FindGameObjectByName(water->m_data.m_modelName.m_data, 1, NULL);
		}
		else {
			water->m_model = NULL;
		}
	}
	if (water->m_sheet == NULL || water->m_developmentMode) {
		if (water->m_data.m_sheetName.m_data[0] != '\0') {
			water->m_sheet = FindGameObjectByName(water->m_data.m_sheetName.m_data, 1, NULL);
		}
		else {
			water->m_sheet = NULL;
		}
	}
	if (previousModel != water->m_model) {
		water->FreeParticles();
		water->FindEdges(water->m_data.m_scrollDirection);
	}
	if (water->m_model) {
		water->UpdateModel();
		water->UpdateWaterSplashes();
		water->CreateWaterSplashes();
		water->UpdateWaterDrops();
		water->CreateWaterDrops();
	}
	return 0;
}

// PS2 WaterFall::FindWaterfallEdges. Marks every primitive of the model
// (flag 0x20), then collects up to 16 distinct vertices of the first
// primitive's buffer that lie within 0.05 of its lowest height, each with its
// normal flattened (straight up when nearly vertical). The chain starts at
// the point farthest from the model origin and then always steps to the
// nearest remaining point. The points are moved into world space, measured
// and boxed; the box gives the cull sphere, and the chain length (10..50)
// times the density sets the particle counts. The argument is unused.
// STUB: LEGORACERS2 0x004ce7a0
void WaterFall::FindEdges(LegoU32)
{
	if (m_model == NULL) {
		return;
	}
	GameObjectModelBinding* binding = (GameObjectModelBinding*) m_model->m_unk0x48;
	ModelResource* model = (ModelResource*) binding->m_model;
	if (model == NULL) {
		m_model = NULL;
		return;
	}
	LegoS32 farthest = 0;
	RendererVertexBuffer* vertices = model->m_groups[0].m_primitives[0].m_vertexBuffer;
	Matrix3 rotation;
	rotation.FUN_004a4d30(binding->m_rotation);
	LegoFloat farthestDistance = 0.0f;
	Vector3 origin = *(const Vector3*) binding->m_position;
	LegoS32 vertexCount = (LegoS32) DecompThiscall(&WaterFallVertexDispatch(vertices)->m_getCount, vertices);
	m_edgeCount = 0;
	m_bottomHeight = 2147483648.0f;

	LegoS32 index;
	for (index = 0; index < model->m_groupCount; index++) {
		ModelTextureGroup* group = &model->m_groups[index];
		for (LegoS32 primitive = 0; primitive < group->m_primitiveCount; primitive++) {
			group->m_primitives[primitive].m_flags |= 0x20;
		}
	}

	if (DecompThiscall(&WaterFallVertexDispatch(vertices)->m_lock, vertices, 0, 0, 1, 0) == 1) {
		for (index = 0; index < vertexCount; index++) {
			Vector3* position = DecompThiscall(&WaterFallVertexDispatch(vertices)->m_getPosition, vertices, index);
			if (position->m_y < m_bottomHeight) {
				m_bottomHeight = position->m_y;
			}
		}

		// Collect the distinct bottom vertices.
		for (index = 0; index < vertexCount; index++) {
			if (m_edgeCount >= 16) {
				continue;
			}
			Vector3* position = DecompThiscall(&WaterFallVertexDispatch(vertices)->m_getPosition, vertices, index);
			if (!(AbsoluteWaterFallValue(m_bottomHeight - position->m_y) < 0.05f)) {
				continue;
			}
			LegoS32 existing;
			for (existing = 0; existing < m_edgeCount; existing++) {
				Vector3* point = DecompThiscall(&WaterFallVertexDispatch(vertices)->m_getPosition, vertices, index);
				if (AbsoluteWaterFallValue(point->m_x - m_edges[existing].m_position.m_x) <= 0.0001f &&
					AbsoluteWaterFallValue(point->m_y - m_edges[existing].m_position.m_y) <= 0.0001f &&
					AbsoluteWaterFallValue(point->m_z - m_edges[existing].m_position.m_z) <= 0.0001f) {
					break;
				}
			}
			if (existing != m_edgeCount) {
				continue;
			}
			m_edges[m_edgeCount].m_position =
				*DecompThiscall(&WaterFallVertexDispatch(vertices)->m_getPosition, vertices, index);
			Vector3 direction = *DecompThiscall(&WaterFallVertexDispatch(vertices)->m_getNormal, vertices, index);
			direction.m_y = 0.0f;
			if (direction.m_x * direction.m_x + direction.m_z * direction.m_z > 0.01f) {
				direction.Normalize();
			}
			else {
				Vector3 up;
				up.m_x = 0.0f;
				up.m_y = 1.0f;
				up.m_z = 0.0f;
				direction = up;
			}
			m_edges[m_edgeCount].m_direction = direction;
			m_edgeCount++;
		}

		// Start the chain at the point farthest from the model origin.
		for (index = 0; index < m_edgeCount; index++) {
			const Vector3* position = &m_edges[index].m_position;
			LegoFloat distance =
				position->m_x * position->m_x + position->m_z * position->m_z + position->m_y * position->m_y;
			if (farthestDistance < distance) {
				farthestDistance = distance;
				farthest = index;
			}
		}
		WaterFallEdge swap = m_edges[0];
		m_edges[0] = m_edges[farthest];
		m_edges[farthest] = swap;

		// Then always continue with the nearest remaining point.
		for (index = 0; index < m_edgeCount - 1; index++) {
			LegoS32 nearest = 0;
			LegoFloat nearestDistance = 2147483648.0f;
			for (LegoS32 candidate = index + 1; candidate < m_edgeCount; candidate++) {
				Vector3 delta = m_edges[index].m_position;
				LegoFloat dx = delta.m_x - m_edges[candidate].m_position.m_x;
				LegoFloat dy = delta.m_y - m_edges[candidate].m_position.m_y;
				LegoFloat dz = delta.m_z - m_edges[candidate].m_position.m_z;
				LegoFloat distance = dx * dx + dy * dy + dz * dz;
				if (nearestDistance > distance) {
					nearestDistance = distance;
					nearest = candidate;
				}
			}
			swap = m_edges[index + 1];
			m_edges[index + 1] = m_edges[nearest];
			m_edges[nearest] = swap;
		}

		// Move the chain into world space, measure it and box it.
		m_edgeLength = 0.0f;
		Vector3 minimum;
		minimum.m_x = 2147483648.0f;
		minimum.m_y = 2147483648.0f;
		minimum.m_z = 2147483648.0f;
		Vector3 maximum;
		maximum.m_x = -2147483648.0f;
		maximum.m_y = -2147483648.0f;
		maximum.m_z = -2147483648.0f;
		for (index = 0; index < m_edgeCount; index++) {
			WaterFallEdge* edge = &m_edges[index];
			edge->m_position.FUN_004a4e00(&rotation);
			edge->m_direction.FUN_004a4e00(&rotation);
			edge->m_position.m_x = origin.m_x + edge->m_position.m_x;
			edge->m_position.m_y = origin.m_y + edge->m_position.m_y;
			edge->m_position.m_z = origin.m_z + edge->m_position.m_z;
			edge->m_length = 0.0f;
			if (index > 0) {
				Vector3 delta = edge->m_position;
				delta.m_x -= edge[-1].m_position.m_x;
				delta.m_y -= edge[-1].m_position.m_y;
				delta.m_z -= edge[-1].m_position.m_z;
				LegoFloat length = (LegoFloat) sqrt(delta.m_z * delta.m_z + delta.m_y * delta.m_y + delta.m_x * delta.m_x);
				edge->m_length = length;
				m_edgeLength = length + m_edgeLength;
			}
			if (minimum.m_x > edge->m_position.m_x) {
				minimum.m_x = edge->m_position.m_x;
			}
			if (minimum.m_y > edge->m_position.m_y) {
				minimum.m_y = edge->m_position.m_y;
			}
			if (minimum.m_z > edge->m_position.m_z) {
				minimum.m_z = edge->m_position.m_z;
			}
			if (maximum.m_x < edge->m_position.m_x) {
				maximum.m_x = edge->m_position.m_x;
			}
			if (maximum.m_y < edge->m_position.m_y) {
				maximum.m_y = edge->m_position.m_y;
			}
			if (maximum.m_z < edge->m_position.m_z) {
				maximum.m_z = edge->m_position.m_z;
			}
		}
		m_edgeLength = m_edgeLength * 0.999f;

		// Half the box, padded by 2 / 4 / 2, is the cull radius.
		Vector3 halfSize;
		halfSize.m_x = (maximum.m_x - minimum.m_x) * 0.5f;
		halfSize.m_y = (maximum.m_y - minimum.m_y) * 0.5f;
		halfSize.m_z = (maximum.m_z - minimum.m_z) * 0.5f;
		Vector3 padded = halfSize;
		padded.m_x += 2.0f;
		padded.m_y += 4.0f;
		padded.m_z += 2.0f;
		m_center = minimum;
		m_cullRadius = (LegoFloat) sqrt(padded.m_x * padded.m_x + padded.m_z * padded.m_z + padded.m_y * padded.m_y);
		m_center.m_x = halfSize.m_x + m_center.m_x;
		m_center.m_y = halfSize.m_y + m_center.m_y;
		m_center.m_z = halfSize.m_z + m_center.m_z;
		DecompThiscallVoid(&WaterFallVertexDispatch(vertices)->m_unlock, vertices, 0);
	}

	LegoFloat length = m_edgeLength < 50.0f ? m_edgeLength : 50.0f;
	if (!(length > 10.0f)) {
		length = 10.0f;
	}
	LegoFloat density = m_data.m_density < 1.0f ? m_data.m_density : 1.0f;
	if (!(density > 0.0f)) {
		density = 0.0f;
	}
	LegoFloat amount = density * length * 0.02f;
	m_splashCount = RoundWaterFallValue(amount * 32.0f) & ~1;
	m_mistCount = RoundWaterFallValue(amount * 32.0f);
	m_dropCount = RoundWaterFallValue(amount * 64.0f);
}

// PS2 WaterFall::UpdateModel. Scrolls the texture coordinates of the model's
// type-1 group: layer 0 by the first speed and layer 1 by the second, along U
// (directions 0 and 2) or V (1 and 3), reversed for 2 and 3. Whenever the
// running offset passes 8 the coordinates are pulled back by 8. Retail uses
// the group without a NULL check, and an unknown direction leaves the speeds
// and offset uninitialised.
// STUB: LEGORACERS2 0x004cef80
void WaterFall::UpdateModel()
{
	ModelResource* model = GetWaterFallModel(m_model);
	ModelTextureGroup* group = NULL;
	for (LegoS32 index = 0; index < model->m_groupCount; index++) {
		if (model->m_groups[index].m_type == 1) {
			group = &model->m_groups[index];
			break;
		}
	}
	ModelPrimitiveTextureRecord* primitive = group != NULL ? group->m_primitives : NULL;
	RendererVertexBuffer* vertices = primitive->m_vertexBuffer;

	LegoFloat speed[2];
	LegoU32 offset;
	switch (m_data.m_scrollDirection) {
	case 0:
		speed[0] = m_data.m_scrollSpeeds[0];
		speed[1] = m_data.m_scrollSpeeds[1];
		offset = DecompThiscall(&WaterFallVertexDispatch(vertices)->m_getTextureOffset, vertices);
		break;
	case 1:
		speed[0] = m_data.m_scrollSpeeds[0];
		speed[1] = m_data.m_scrollSpeeds[1];
		offset = DecompThiscall(&WaterFallVertexDispatch(vertices)->m_getTextureOffset, vertices) + 4;
		break;
	case 2:
		speed[0] = -m_data.m_scrollSpeeds[0];
		speed[1] = -m_data.m_scrollSpeeds[1];
		offset = DecompThiscall(&WaterFallVertexDispatch(vertices)->m_getTextureOffset, vertices);
		break;
	case 3:
		speed[0] = -m_data.m_scrollSpeeds[0];
		speed[1] = -m_data.m_scrollSpeeds[1];
		offset = DecompThiscall(&WaterFallVertexDispatch(vertices)->m_getTextureOffset, vertices) + 4;
		break;
	}

	LegoFloat wrap = 8.0f;
	LegoFloat scroll = speed[0] + m_scroll[0];
	m_scroll[0] = scroll;
	if (AbsoluteWaterFallValue(scroll) > 8.0f) {
		if (scroll < 0.0f) {
			wrap = -8.0f;
		}
		m_scroll[0] = scroll - wrap;
		speed[0] = speed[0] - wrap;
	}
	wrap = 8.0f;
	scroll = speed[1] + m_scroll[1];
	m_scroll[1] = scroll;
	if (AbsoluteWaterFallValue(scroll) > 8.0f) {
		if (scroll < 0.0f) {
			wrap = -8.0f;
		}
		m_scroll[1] = scroll - wrap;
		speed[1] = speed[1] - wrap;
	}

	if (DecompThiscall(&WaterFallVertexDispatch(vertices)->m_lock, vertices, 0, 0, 1, 0) != 1) {
		return;
	}
	LegoU8* coordinate = DecompThiscall(&WaterFallVertexDispatch(vertices)->m_getVertex, vertices, 0) + offset;
	LegoU32 stride = DecompThiscall(&WaterFallVertexDispatch(vertices)->m_getStride, vertices);
	LegoS32 count;
	if (DecompThiscall(&WaterFallVertexDispatch(vertices)->m_getTextureCount, vertices) > 1) {
		for (count = (LegoS32) DecompThiscall(&WaterFallVertexDispatch(vertices)->m_getCount, vertices); count > 0;
			 count--) {
			((LegoFloat*) coordinate)[0] = speed[0] + ((LegoFloat*) coordinate)[0];
			((LegoFloat*) coordinate)[2] = speed[1] + ((LegoFloat*) coordinate)[2];
			coordinate += stride;
		}
	}
	else {
		for (count = (LegoS32) DecompThiscall(&WaterFallVertexDispatch(vertices)->m_getCount, vertices); count > 0;
			 count--) {
			((LegoFloat*) coordinate)[0] = speed[0] + ((LegoFloat*) coordinate)[0];
			coordinate += stride;
		}
	}
	DecompThiscallVoid(&WaterFallVertexDispatch(vertices)->m_unlock, vertices, 1);
}

// Finds the point p_distance along the edge chain (clamped to its length):
// the edge it starts from and the fraction of the way to the next one. Past
// the end (or with fewer than two points) it gives edge 0, fraction 0.
// FUNCTION: LEGORACERS2 0x004cf1f0
void WaterFall::FindEdgePosition(LegoFloat p_distance, LegoS32* p_edge, LegoFloat* p_fraction)
{
	if (p_distance < 0.0f) {
		p_distance = 0.0f;
	}
	if (p_distance > m_edgeLength) {
		p_distance = m_edgeLength;
	}
	LegoFloat end = 0.0f;
	for (LegoS32 index = 1; index < m_edgeCount; index++) {
		end += m_edges[index].m_length;
		if (!(end < p_distance)) {
			*p_edge = index - 1;
			LegoFloat start = end - m_edges[index].m_length;
			*p_fraction = (p_distance - start) / (end - start);
			return;
		}
	}
	*p_edge = 0;
	*p_fraction = 0.0f;
}

// PS2 WaterFall::CreateWaterSplashes. Refills empty splash and mist slots
// with smoke sprites spread evenly along the edge chain. Splashes come in
// pairs at the same spot; the odd one of each pair rises. Mist puffs start at
// a random phase of their size pulse.
// STUB: LEGORACERS2 0x004cf2b0
void WaterFall::CreateWaterSplashes()
{
	LegoFloat distance = 0.0f;
	LegoS32 index = 0;
	void** slot = m_splashes;
	LegoFloat spacing = m_edgeLength / (LegoFloat) (m_splashCount >> 1);
	LegoS32 edge;
	LegoFloat fraction;
	for (; index < m_splashCount; index++, slot++) {
		if (*slot == NULL) {
			WaterFallParticle* particle = (WaterFallParticle*) g_foyerSceneCirclePool.AllocateRecord();
			*slot = particle;
			if (particle != NULL) {
				FindEdgePosition(distance, &edge, &fraction);
				const Vector3* from = &m_edges[edge].m_position;
				Vector3 position = m_edges[edge + 1].m_position;
				EffectSpriteFrame frame;
				frame.m_texture = m_smokeTexture;
				frame.m_uv[0][0] = 0.0f;
				frame.m_uv[0][1] = 0.0f;
				frame.m_uv[1][0] = 1.0f;
				frame.m_uv[1][1] = 1.0f;
				position.m_x = (position.m_x - from->m_x) * fraction + from->m_x;
				position.m_y = (position.m_y - from->m_y) * fraction + from->m_y;
				position.m_z = (position.m_z - from->m_z) * fraction + from->m_z;
				particle->m_frame = frame;
				particle->m_position = position;
				DecompThiscallFunctionVoid(&FUN_0048b0c0, particle, 0);
				particle->m_age = 0;
				LegoFloat step = 1000.0f / g_simulationStepMilliseconds * 0.001f;
				particle->m_ageStep = RoundWaterFallValue((NextWaterFallRandomUnit() * step * 0.5f + step) * 65536.0f);
				particle->m_rise = (index & 1) ? (NextWaterFallRandomUnit() * 2.0f + 1.0f) * 0.04f : 0.0f;
				particle->m_rise = particle->m_rise * m_data.m_splashScale;
			}
		}
		if (index & 1) {
			distance = spacing + distance;
		}
	}

	spacing = m_edgeLength / (LegoFloat) m_mistCount;
	slot = m_mist;
	distance = 0.0f;
	for (index = 0; index < m_mistCount; index++, slot++) {
		if (*slot == NULL) {
			WaterFallParticle* particle = (WaterFallParticle*) g_foyerSceneCirclePool.AllocateRecord();
			*slot = particle;
			if (particle != NULL) {
				FindEdgePosition(distance, &edge, &fraction);
				const Vector3* from = &m_edges[edge].m_position;
				Vector3 position = m_edges[edge + 1].m_position;
				EffectSpriteFrame frame;
				frame.m_texture = m_smokeTexture;
				frame.m_uv[0][0] = 0.0f;
				frame.m_uv[0][1] = 0.0f;
				frame.m_uv[1][0] = 1.0f;
				frame.m_uv[1][1] = 1.0f;
				position.m_x = (position.m_x - from->m_x) * fraction + from->m_x;
				position.m_y = (position.m_y - from->m_y) * fraction + from->m_y;
				position.m_z = (position.m_z - from->m_z) * fraction + from->m_z;
				particle->m_frame = frame;
				particle->m_position = position;
				particle->m_color = LR2_LE_WORD(*(LegoU32*) m_color);
				particle->m_age = RoundWaterFallValue(StepWaterFallRandom() * 65536.0f);
				LegoFloat step = 1000.0f / g_simulationStepMilliseconds * 0.0025f;
				particle->m_ageStep =
					RoundWaterFallValue((StepWaterFallRandom() * step + step) * 65536.0f * (256.0f / (g_pi + g_pi)));
				particle->m_rise = StepWaterFallRandom() * 2.0f + 3.5f;
			}
		}
		distance = spacing + distance;
	}
}

// PS2 WaterFall::UpdateWaterSplashes. Splashes age (0..2.5 in 16.16): they
// fade in over the first half, hold, fade out over the last unit and are then
// freed; they grow from 3 to 6.75 times the scale and move up by their rise.
// Mist puffs take their size from the sine of their age as an angle.
// STUB: LEGORACERS2 0x004cf740
void WaterFall::UpdateWaterSplashes()
{
	LegoS32 index;
	void** slot = m_splashes;
	for (index = 0; index < m_splashCount; index++, slot++) {
		WaterFallParticle* particle = (WaterFallParticle*) *slot;
		if (particle == NULL) {
			continue;
		}
		LegoS32 age = particle->m_age + particle->m_ageStep;
		particle->m_age = age;
		LegoU32 color = LR2_LE_WORD(*(LegoU32*) m_color);
		if (age < 0x8000) {
			color = ScaleEffectColor(color, (LegoU32) ((age * 510) >> 16));
		}
		else if (age < 0x18000) {
		}
		else if (age < 0x28000) {
			color = ScaleEffectColor(color, (LegoU32) (((0x28000 - age) * 255) >> 16));
		}
		else {
			g_foyerSceneCirclePool.FreeRecord(particle);
			*slot = NULL;
			continue;
		}
		particle->m_color = color;
		LegoFloat size = (LegoFloat) (((age >> 1) + 0x10000) * 3) * (1.0f / 65536.0f) * m_data.m_splashScale;
		particle->m_width = size;
		particle->m_height = size;
		particle->m_position.m_y = particle->m_rise + particle->m_position.m_y;
	}

	slot = m_mist;
	for (index = 0; index < m_mistCount; index++, slot++) {
		WaterFallParticle* particle = (WaterFallParticle*) *slot;
		if (particle == NULL) {
			continue;
		}
		LegoS32 age = particle->m_age + particle->m_ageStep;
		particle->m_age = age;
		LegoU32 angle = ((LegoU8*) &age)[LR2_WORD_BYTE(2)];
		if (g_spriteSineTableInitialized == 0) {
			BuildSineTable(g_spriteSineTable, 0x100);
			g_spriteSineTableInitialized = 1;
		}
		LegoFloat size = (g_spriteSineTable[angle] + particle->m_rise) * m_data.m_splashScale;
		particle->m_width = size;
		particle->m_height = size;
	}
}

// PS2 WaterFall::CreateWaterDrops. Refills empty drop slots with droplet
// sprites at a random point of the chain (any edge but the last two), thrown
// up and outward along the edge direction with some random spread.
// STUB: LEGORACERS2 0x004cf900
void WaterFall::CreateWaterDrops()
{
	LegoS32 edge;
	LegoFloat fraction;
	WaterFallParticle* particle;
	LegoFloat edgeRange = (LegoFloat) (m_edgeCount - 2);
	void** slot = m_drops;
	LegoS32 index = 0;
	LegoFloat scale = m_data.m_splashScale * 0.5f + 0.5f;
	for (; index < m_dropCount; index++, slot++) {
		if (*slot != NULL) {
			continue;
		}
		particle = (WaterFallParticle*) g_foyerSceneCirclePool.AllocateRecord();
		*slot = particle;
		if (particle == NULL) {
			continue;
		}
		edge = RoundWaterFallValue(NextWaterFallRandomUnit() * edgeRange);
		fraction = NextWaterFallRandomUnit();
		const WaterFallEdge* from = &m_edges[edge];
		Vector3 position = m_edges[edge + 1].m_position;
		position.m_x = (position.m_x - from->m_position.m_x) * fraction + from->m_position.m_x;
		position.m_y = (position.m_y - from->m_position.m_y) * fraction + from->m_position.m_y;
		position.m_z = (position.m_z - from->m_position.m_z) * fraction + from->m_position.m_z;
		Vector3 velocity;
		velocity.m_x = NextWaterFallRandomUnit() * 0.05f - 0.025f + from->m_direction.m_x * 0.15f;
		velocity.m_y = NextWaterFallRandomUnit() * 0.25f + 0.2f;
		velocity.m_z = StepWaterFallRandom() * 0.05f - 0.025f + from->m_direction.m_z * 0.15f;
		EffectSpriteFrame frame;
		frame.m_texture = m_dropletTexture;
		frame.m_uv[0][0] = 0.0f;
		frame.m_uv[0][1] = 1.0f;
		frame.m_uv[1][0] = 1.0f;
		frame.m_uv[1][1] = 0.0f;
		velocity.m_x = velocity.m_x * scale;
		velocity.m_y = velocity.m_y * scale;
		velocity.m_z = velocity.m_z * scale;
		particle->m_frame = frame;
		particle->m_velocity = velocity;
		particle->m_position = position;
		particle->m_color = LR2_LE_WORD(*(LegoU32*) m_color);
		particle->m_unk0x34 = 0.005f;
		particle->m_width = 0.1f;
		particle->m_height = 0.1f;
		particle->m_floorHeight = position.m_y;
	}
}

// PS2 WaterFall::UpdateWaterDrops. Drops move by their velocity and fall
// (0.02 per update) until they drop below their starting height.
// FUNCTION: LEGORACERS2 0x004cfb80
void WaterFall::UpdateWaterDrops()
{
	void** slot = m_drops;
	for (LegoS32 index = 0; index < m_dropCount; index++, slot++) {
		WaterFallParticle* particle = (WaterFallParticle*) *slot;
		if (particle == NULL) {
			continue;
		}
		if (particle->m_position.m_y < particle->m_floorHeight) {
			g_foyerSceneCirclePool.FreeRecord(particle);
			*slot = NULL;
			continue;
		}
		particle->m_position.m_x = particle->m_position.m_x + particle->m_velocity.m_x;
		particle->m_position.m_y = particle->m_velocity.m_y + particle->m_position.m_y;
		particle->m_position.m_z = particle->m_velocity.m_z + particle->m_position.m_z;
		particle->m_velocity.m_y = particle->m_velocity.m_y - 0.02f;
	}
}

// Retail 0x004cfc00 (slot +0x30; inside the inventory entry at 0x004cfb80).
// Queues the waterfall for drawing (kind 5) when it has a model and its cull
// sphere is in front of the camera and inside every view plane. Its sort key
// is the model position's key less 2, kept below the water sheet's key and
// not under 0.
static void __fastcall DrawWaterFall(GameObject* p_object, void*)
{
	WaterFall* water = (WaterFall*) p_object;
	if (water->m_model == NULL) {
		return;
	}
	const Vector3* center = &water->m_center;
	if (!(GetGameObjectViewDepth(g_unk0x00679ef0, NULL, center) + water->m_cullRadius > 0.1f)) {
		return;
	}
	LegoU8* camera = (LegoU8*) g_unk0x00679ef0;
	LegoU8* end = *(LegoU8**) (camera + 0x300);
	LegoFloat limit = -water->m_cullRadius;
	for (LegoU8* normal = camera + 0x270; normal < end; normal += 0x0c) {
		const LegoFloat* direction = (const LegoFloat*) normal;
		const LegoFloat* point = (const LegoFloat*) (normal + 0x48);
		LegoFloat distance = (center->m_x - point[0]) * direction[0];
		distance += (center->m_y - point[1]) * direction[1];
		distance += (center->m_z - point[2]) * direction[2];
		if (!(distance > limit)) {
			return;
		}
	}
	GameObjectModelBinding* binding = (GameObjectModelBinding*) water->m_model->m_unk0x48;
	GameObject* sheet = water->m_sheet;
	LegoS32 sortKey = 1;
	if (binding != NULL) {
		sortKey = g_displayRenderer->GetZOrder((const Vector3*) binding->m_position) - 2;
	}
	if (sheet != NULL) {
		LegoS32 sheetKey = GetWaterSheetBackSortKey(sheet, NULL) - 1;
		if (sortKey > sheetKey) {
			sortKey = sheetKey;
		}
	}
	if (sortKey < 0) {
		sortKey = 0;
	}
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
	DecompThiscallVoid((const Insert*) queue->m_vtable, queue, 5, 0, (LegoU32) water, sortKey);
}

// Draws the mist and splashes as one smoke sprite batch and the drops as a
// droplet batch, between texture operations 5 and 6.
// PS2 cWaterFall::RenderDirectly.
// FUNCTION: LEGORACERS2 0x004cfcf0
void __fastcall WaterFallRenderDirectly(GameObject* p_object, void*, LegoU32)
{
	WaterFall* water = (WaterFall*) p_object;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 5);
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_beginSpriteBatch, g_displayRenderer, water->m_smokeTexture, 2, 1.0f, 1.0f);
	LegoS32 index;
	void** slot = water->m_mist;
	for (index = 0; index < water->m_mistCount; index++, slot++) {
		if (*slot != NULL) {
			renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
			DecompThiscallVoid(&renderer->m_drawSpriteGeometry, g_displayRenderer, (RendererSpriteRecord*) *slot);
		}
	}
	slot = water->m_splashes;
	for (index = 0; index < water->m_splashCount; index++, slot++) {
		if (*slot != NULL) {
			renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
			DecompThiscallVoid(&renderer->m_drawSpriteGeometry, g_displayRenderer, (RendererSpriteRecord*) *slot);
		}
	}
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_beginSpriteBatch, g_displayRenderer, water->m_dropletTexture, 2, 1.0f, 1.0f);
	slot = water->m_drops;
	for (index = 0; index < water->m_dropCount; index++, slot++) {
		if (*slot != NULL) {
			renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
			DecompThiscallVoid(&renderer->m_drawSpriteGeometry, g_displayRenderer, (RendererSpriteRecord*) *slot);
		}
	}
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 6);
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
// GLOBAL: LEGORACERS2 0x00536958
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

// A cWaterSheet method (it ignores the sheet): the sort key of the last bucket
// of the renderer's first sorted draw list, so the sheet draws after
// everything else there. Only the waterfall calls it, to keep itself in front
// of the sheet; it lives here until the water sheet code takes it.
// FUNCTION: LEGORACERS2 0x004f81b0
LegoS32 __fastcall GetWaterSheetBackSortKey(GameObject*, void*)
{
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	return (LegoS32) ((queue->m_bucketCount - 1) << queue->m_bucketShift);
}
