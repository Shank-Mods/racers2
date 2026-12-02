#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "memory/memoryheap.h"
#include "scene/lighting/gamelight.h"

#include <new.h>
#include <string.h>

__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_address);
GameObject* __fastcall DestroySecondaryDirectionalLight(GameObject*, void*, LegoU32);

// Track light classes. Each saved record is a GameObjectTemplate followed by
// the light's colours and placement. The ambient, directional and point
// lights reuse the tables of the menu's lights and the race start light
// (retail 0x00530584, 0x00530534 and 0x0052f914); the spot light has its own.
extern const GameObjectDispatchView g_secondaryAmbientLightDispatch;
extern const GameObjectDispatchView g_secondaryDirectionalLightDispatch;
extern const GameObjectDispatchView g_startLightDispatch;

struct GameLightTemplate {
	GameObjectTemplate m_base;  // 0x00
	D3DCOLORVALUE m_colors[3];  // 0x34, ambient, diffuse, specular
};
DECOMP_SIZE_ASSERT(GameLightTemplate, 0x64);

struct DirectionalLightTemplate : GameLightTemplate {
	Vector3 m_direction; // 0x64
};

struct PointLightTemplate : GameLightTemplate {
	Vector3 m_position;    // 0x64
	LegoFloat m_range;     // 0x70
	LegoU32 m_unk0x74;     // 0x74
	LegoFloat m_attenuation; // 0x78
	LegoU32 m_unk0x7c;     // 0x7c
};
DECOMP_SIZE_ASSERT(PointLightTemplate, 0x80);

struct SpotLightTemplate : PointLightTemplate {
	Vector3 m_direction; // 0x80
	LegoFloat m_theta;   // 0x8c
	LegoFloat m_phi;     // 0x90
	LegoFloat m_falloff; // 0x94
};
DECOMP_SIZE_ASSERT(SpotLightTemplate, 0x98);

static inline void CopyLightColors(GameLightProperties* p_properties, const GameLightTemplate* p_template)
{
	p_properties->m_ambient = p_template->m_colors[0];
	p_properties->m_diffuse = p_template->m_colors[1];
	p_properties->m_specular = p_template->m_colors[2];
	p_properties->m_enabled = 0;
	p_properties->m_lightIndex = -1;
}

static void __fastcall InitializeSpotLight(GameObject* p_object, void*);

// Retail 0x004ffd40 (slot +0x50; inside the inventory entry at 0x004ffc10):
// sets the direction. The spot light linker turns a light through it.
static void __fastcall SetSpotLightDirection(GameObject* p_object, void*, const Vector3* p_direction)
{
	((GameSpotLight*) p_object)->m_direction = *p_direction;
}

struct SpotLightDispatch {
	GameObjectDispatchView m_base;
	void(__fastcall* m_setDirection)(GameObject*, void*, const Vector3*);
};

// GLOBAL: LEGORACERS2 0x00537364
static const SpotLightDispatch g_spotLightDispatch = {
	{&DestroySecondaryDirectionalLight,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeSpotLight,
	&GameObjectBaseTrue,
	&GameObjectBaseZeroOneArgument,
	&GameObjectBaseRemove,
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
	&SetSpotLightDirection
};

static const LegoChar* __fastcall GetLightFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// STUB: LEGORACERS2 0x004ff9c0
static GameObject* __fastcall ConstructDirectionalLight(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	GameDirectionalLight* light = (GameDirectionalLight*) AllocateHeapMemory(0xa0);
	if (light == NULL) {
		return NULL;
	}
	const DirectionalLightTemplate* source = (const DirectionalLightTemplate*) p_template;
	new (light) GameObject(e_gameObjectClass9, p_template, NULL);
	CopyLightColors(&light->m_properties, source);
	light->m_direction = source->m_direction;
	light->m_vtable = &g_secondaryDirectionalLightDispatch;
	light->m_direction.Normalize();
	return light;
}

// Retail 0x004ffa90 (slot +0x0c; inside the inventory entry at 0x004ff9c0):
// shrinks an old 0x80-byte record header to 0x70 (editor conversion).
static LegoU32 __fastcall ConvertDirectionalLightRecord(
	GameObjectFactoryEntry*,
	void*,
	LegoU32 p_size,
	LegoU32 p_version,
	LegoU32,
	LegoU32
)
{
	if (p_version == 0 && *(LegoU32*) p_size == 0x80) {
		*(LegoU32*) p_size = 0x70;
		return 1;
	}
	return 0;
}

// STUB: LEGORACERS2 0x004ffaf0
static GameObject* __fastcall ConstructPointLight(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	GamePointLight* light = (GamePointLight*) AllocateHeapMemory(sizeof(GamePointLight));
	if (light == NULL) {
		return NULL;
	}
	const PointLightTemplate* source = (const PointLightTemplate*) p_template;
	new (light) GameObject(e_gameObjectClass9, p_template, NULL);
	CopyLightColors(&light->m_properties, source);
	light->m_position = source->m_position;
	light->m_range = source->m_range;
	light->m_unk0xa4 = source->m_unk0x74;
	light->m_attenuation = source->m_attenuation;
	light->m_unk0xac = source->m_unk0x7c;
	light->m_vtable = &g_startLightDispatch;
	return light;
}

// STUB: LEGORACERS2 0x004ffc10
static GameObject* __fastcall ConstructSpotLight(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	GameSpotLight* light = (GameSpotLight*) AllocateHeapMemory(sizeof(GameSpotLight));
	if (light == NULL) {
		return NULL;
	}
	const SpotLightTemplate* source = (const SpotLightTemplate*) p_template;
	new (light) GameObject(e_gameObjectClass9, p_template, NULL);
	CopyLightColors(&light->m_properties, source);
	light->m_position = source->m_position;
	light->m_direction = source->m_direction;
	light->m_range = source->m_range;
	light->m_unk0xb0 = source->m_unk0x74;
	light->m_attenuation = source->m_attenuation;
	light->m_unk0xb8 = source->m_unk0x7c;
	light->m_theta = source->m_theta;
	light->m_phi = source->m_phi;
	light->m_falloff = source->m_falloff;
	light->m_vtable = &g_spotLightDispatch.m_base;
	light->m_direction.Normalize();
	return light;
}

// Takes a renderer light, places it, and switches it on unless flag 0x08 or
// 0x10 is set (as the directional and point lights do).
// STUB: LEGORACERS2 0x004ffd60
static void __fastcall InitializeSpotLight(GameObject* p_object, void*)
{
	GameSpotLight* light = (GameSpotLight*) p_object;
	if ((light->m_flags & 0x800000) == 0) {
		light->m_properties.AllocateSecondaryLightProperties();
	}
	light->GameObject::Initialize();
	light->UpdateRendererLight();
	light->m_properties.SetEnabled((light->m_flags & 0x18) == 0);
}

// The record is a GameObjectTemplate and the colour (0x38 bytes), kept whole.
// STUB: LEGORACERS2 0x00500150
static GameObject* __fastcall ConstructAmbientLight(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	GameObject* light = (GameObject*) AllocateHeapMemory(0x90);
	if (light == NULL) {
		return NULL;
	}
	new (light) GameObject(e_gameObjectClass9, p_template, NULL);
	memcpy((LegoU8*) light + 0x58, p_template, 0x38);
	light->m_vtable = &g_secondaryAmbientLightDispatch;
	return light;
}

// Retail 0x005001a0 (slot +0x0c; inside the inventory entry at 0x00500150)
// rebuilds an old record as "Ambient Light" (editor conversion).
static LegoU32 __fastcall ConvertAmbientLightRecord(GameObjectFactoryEntry*, void*, LegoU32, LegoU32, LegoU32, LegoU32)
{
	ReportUnfinishedFunction(0x005001a0);
}

// Retail tables 0x00537334 (directional), 0x00537344 (point), 0x00537354
// (spot) and 0x0053741c (ambient).
// GLOBAL: LEGORACERS2 0x00537334
static const GameObjectFactoryDispatch g_directionalLightFactoryDispatch = {
	&GetLightFactoryClassName,
	&ConstructDirectionalLight,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&ConvertDirectionalLightRecord
};
// GLOBAL: LEGORACERS2 0x00537344
static const GameObjectFactoryDispatch g_pointLightFactoryDispatch = {
	&GetLightFactoryClassName,
	&ConstructPointLight,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};
// GLOBAL: LEGORACERS2 0x00537354
static const GameObjectFactoryDispatch g_spotLightFactoryDispatch = {
	&GetLightFactoryClassName,
	&ConstructSpotLight,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};
// GLOBAL: LEGORACERS2 0x0053741c
static const GameObjectFactoryDispatch g_ambientLightFactoryDispatch = {
	&GetLightFactoryClassName,
	&ConstructAmbientLight,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&ConvertAmbientLightRecord
};

struct LightFactoryRegistration : GameObjectFactoryEntry {
	LightFactoryRegistration(const LegoChar* p_className, const GameObjectFactoryDispatch* p_dispatch)
		: GameObjectFactoryEntry(p_className)
	{
		m_vtable = p_dispatch;
	}
};

// Registered by the static initializer at 0x004ff9a0.
// GLOBAL: LEGORACERS2 0x006f9b60
static LightFactoryRegistration g_directionalLightFactoryRegistration = LightFactoryRegistration("cDirectionalLight", &g_directionalLightFactoryDispatch);

// Registered by the static initializer at 0x004ffad0.
// GLOBAL: LEGORACERS2 0x006f9b00
static LightFactoryRegistration g_pointLightFactoryRegistration = LightFactoryRegistration("cPointLight", &g_pointLightFactoryDispatch);

// Registered by the static initializer at 0x004ffbf0.
// GLOBAL: LEGORACERS2 0x006f9b80
static LightFactoryRegistration g_spotLightFactoryRegistration = LightFactoryRegistration("cSpotLight", &g_spotLightFactoryDispatch);

// Registered by the static initializer at 0x00500130.
// GLOBAL: LEGORACERS2 0x006f9b20
static LightFactoryRegistration g_ambientLightFactoryRegistration = LightFactoryRegistration("cAmbientLight", &g_ambientLightFactoryDispatch);
