#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectgeometry.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "math/quaternion.h"
#include "math/spline.h"
#include "memory/memoryheap.h"
#include "scene/lighting/gamelight.h"

#include <new.h>
#include <string.h>

            // 4bece0
GameObject* __fastcall DestroySecondaryDirectionalLight(GameObject*, void*, LegoU32);     // 42a330
GameObject* __cdecl FindGameObjectByName(const LegoChar* p_name, LegoU32 p_unused, const LegoU32* p_typeMask);

// Two track classes that move spot lights.
//
// "cModelAndSpotLight" (type 9) is a spot light (the same record and the
// same renderer light as cSpotLight) that also carries a model, turned to
// face along the light. Its table adds slot +0x50, which points the light in
// a new direction (cSpotLight's table has the same slot at 0x004ffd40).
//
// "cSpotLightLinker" (type 9) is placed as the child of a spline (cSpline).
// Every update it advances a distance along the spline at a fixed speed,
// wrapping at the end, and points the named spot light at that point of the
// spline through the light's slot +0x50.

struct ModelAndSpotLightTemplate {
	undefined m_spotLight[0x98]; // 0x00, the cSpotLight record (gamelightobjects.cpp)
	LegoChar m_modelPath[1];     // 0x98
};

// The record is laid out as GameSpotLight; see gamelight.h.
struct ModelAndSpotLight : GameSpotLight {
	Quaternion m_rotation; // 0xc8, of the model, from the direction
	Vector3 m_up;          // 0xd8, the reference axis for the rotation
};
DECOMP_SIZE_ASSERT(ModelAndSpotLight, 0xe4);

// Tables of the spot light classes: the GameObject slots and slot +0x50.
struct SpotLightDispatch {
	typedef void(__fastcall* SetDirection)(GameObject*, void*, const Vector3*);
	GameObjectDispatchView m_base;
	SetDirection m_setDirection; // 0x50
};
DECOMP_SIZE_ASSERT(SpotLightDispatch, 0x54);

struct SpotLightLinkerTemplate {
	GameObjectTemplate m_base;  // 0x00
	CharBuffer24 m_lightName;   // 0x34
	LegoFloat m_speed;          // 0x4c, distance per unit of the update value
	LegoFloat m_startPercent;   // 0x50, starting point as a percentage of the spline length
};
DECOMP_SIZE_ASSERT(SpotLightLinkerTemplate, 0x54);

struct SpotLightLinker : GameObject {
	SpotLightLinker(SpotLightLinkerTemplate* p_template);

	CharBuffer24 m_lightName; // 0x58
	SplinePath* m_spline;     // 0x70, the parent
	GameSpotLight* m_light;   // 0x74
	LegoFloat m_length;       // 0x78, of the spline
	LegoFloat m_speed;        // 0x7c
	LegoFloat m_distance;     // 0x80, along the spline
	LegoFloat m_startPercent; // 0x84
	LegoU32 m_linkFlags;      // 0x88, 0x80: no light named

	void FollowSpline(SplinePath* p_spline, GameSpotLight* p_light, LegoFloat p_elapsed);
};
DECOMP_SIZE_ASSERT(SpotLightLinker, 0x8c);

struct SpotLightLinkerDispatch {
	GameObjectDispatchView m_base;
	const void*(__fastcall* m_getTypeAddress)(GameObject*, void*); // 0x50
};
DECOMP_SIZE_ASSERT(SpotLightLinkerDispatch, 0x54);

void __fastcall SetModelAndSpotLightDirection(GameObject* p_object, void*, const Vector3* p_direction);
static void __fastcall InitializeModelAndSpotLight(GameObject* p_object, void*);
// Shutdown is retail 0x005000c0, byte-identical to CarDisplayModelRemove
// (0x004bcef0); the linker folds the two, so the table uses that one.
void __fastcall CarDisplayModelRemove(GameObject*, void*);
GameObject* __fastcall DestroyModelAndSpotLight(GameObject* p_object, void*, LegoU32 p_flags);

// GLOBAL: LEGORACERS2 0x005373c8
static const SpotLightDispatch g_modelAndSpotLightDispatch = {
	{&DestroyModelAndSpotLight,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeModelAndSpotLight,
	 &GameObjectBaseTrue,
	 &GameObjectBaseZeroOneArgument,
	 &CarDisplayModelRemove,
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
	&SetModelAndSpotLightDirection
};

static void __fastcall InitializeSpotLightLinker(GameObject* p_object, void*);
static LegoU32 __fastcall UpdateSpotLightLinker(GameObject* p_object, void*, LegoU32 p_elapsed);

static const void* __fastcall GetSpotLightLinkerTypeAddress(GameObject* p_object, void*)
{
	// Retail 0x0040ec90 is the shared LEA EAX,[ECX+4]; RET body.
	return &p_object->m_type;
}

// GLOBAL: LEGORACERS2 0x005374a8
static const SpotLightLinkerDispatch g_spotLightLinkerDispatch = {
	{&GameObjectBaseDestroy,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeSpotLightLinker,
	 &GameObjectBaseTrue,
	 &UpdateSpotLightLinker,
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
	&GetSpotLightLinkerTypeAddress
};

static inline void CopyModelAndSpotLightColors(GameLightProperties* p_properties, const LegoU8* p_template)
{
	const D3DCOLORVALUE* colors = (const D3DCOLORVALUE*) (p_template + 0x34);
	p_properties->m_ambient = colors[0];
	p_properties->m_diffuse = colors[1];
	p_properties->m_specular = colors[2];
	p_properties->m_enabled = 0;
	p_properties->m_lightIndex = -1;
}

// The spot light part is built exactly like cSpotLight (0x004ffc10), then the
// model is bound at the light's position with no rotation until the setup.
// Retail 0x004ffde0 (inside the inventory entry at 0x004ffdc0).
static GameObject* __fastcall ConstructModelAndSpotLight(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	ModelAndSpotLight* light = (ModelAndSpotLight*) AllocateHeapMemory(sizeof(ModelAndSpotLight));
	if (light == NULL) {
		return NULL;
	}
	const LegoU8* source = (const LegoU8*) p_template;
	new (light) GameObject(e_gameObjectClass9, p_template, NULL);
	CopyModelAndSpotLightColors(&light->m_properties, source);
	light->m_position = *(const Vector3*) (source + 0x64);
	light->m_direction = *(const Vector3*) (source + 0x80);
	light->m_range = *(const LegoFloat*) (source + 0x70);
	light->m_unk0xb0 = *(const LegoU32*) (source + 0x74);
	light->m_attenuation = *(const LegoFloat*) (source + 0x78);
	light->m_unk0xb8 = *(const LegoU32*) (source + 0x7c);
	light->m_theta = *(const LegoFloat*) (source + 0x8c);
	light->m_phi = *(const LegoFloat*) (source + 0x90);
	light->m_falloff = *(const LegoFloat*) (source + 0x94);
	light->m_direction.Normalize();
	light->m_rotation.m_x = 0.0f;
	light->m_rotation.m_y = 0.0f;
	light->m_rotation.m_z = 0.0f;
	light->m_rotation.m_w = 1.0f;
	light->m_vtable = &g_modelAndSpotLightDispatch.m_base;
	ConstructGameObjectModelBinding(
		light,
		NULL,
		(const LegoU8*) ((const ModelAndSpotLightTemplate*) p_template)->m_modelPath,
		&light->m_position.m_x,
		&light->m_rotation.m_x,
		0
	);
	return light;
}

// Slot +0x50: points the light along p_direction (not normalized here) and
// turns the model to match.
// FUNCTION: LEGORACERS2 0x004fff70
void __fastcall SetModelAndSpotLightDirection(GameObject* p_object, void*, const Vector3* p_direction)
{
	ModelAndSpotLight* light = (ModelAndSpotLight*) p_object;
	light->m_direction = *p_direction;
	light->m_rotation.FromDirection(&light->m_direction, &light->m_up, 0);
	((GameObjectChildGeometry*) light->m_unk0x48)->SetRotation(&light->m_rotation.m_x);
}

// Picks the rotation's reference axis (Y, or X when the light points within
// 60 degrees of +X), places the model, then sets up the light as cSpotLight
// does (0x004ffd60).
// Retail 0x004fffc0 (slot +0x10; inside the inventory entry at 0x004fff70).
static void __fastcall InitializeModelAndSpotLight(GameObject* p_object, void*)
{
	ModelAndSpotLight* light = (ModelAndSpotLight*) p_object;
	if (light->m_direction.m_x > 0.5f) {
		light->m_up.m_x = 0.0f;
		light->m_up.m_y = 1.0f;
		light->m_up.m_z = 0.0f;
	}
	else {
		light->m_up.m_x = 1.0f;
		light->m_up.m_y = 0.0f;
		light->m_up.m_z = 0.0f;
	}
	light->m_rotation.FromDirection(&light->m_direction, &light->m_up, 0);
	((GameObjectChildGeometry*) light->m_unk0x48)->SetPosition(&light->m_position.m_x);
	((GameObjectChildGeometry*) light->m_unk0x48)->SetRotation(&light->m_rotation.m_x);
	((GameObjectModelBinding*) light->m_unk0x48)->InitializeGameObjectModelBinding();
	if ((light->m_flags & 0x800000) == 0) {
		light->m_properties.AllocateSecondaryLightProperties();
	}
	light->GameObject::Initialize();
	light->UpdateRendererLight();
	light->m_properties.SetEnabled((light->m_flags & 0x18) == 0);
}


// Retail frees the model binding, then (inline) releases the renderer light,
// runs ~GameObject and frees the object: the body of the shared light
// destroy at 0x0042a330, which this calls for that part.
// STUB: LEGORACERS2 0x005000e0
GameObject* __fastcall DestroyModelAndSpotLight(GameObject* p_object, void*, LegoU32 p_flags)
{
	p_object->m_vtable = &g_modelAndSpotLightDispatch.m_base;
	p_object->DestroyModelBinding();
	return DestroySecondaryDirectionalLight(p_object, NULL, p_flags);
}

// FUNCTION: LEGORACERS2 0x00501b40
SpotLightLinker::SpotLightLinker(SpotLightLinkerTemplate* p_template)
	: GameObject(e_gameObjectClass9, &p_template->m_base, NULL), m_lightName("")
{
	m_speed = p_template->m_speed;
	m_distance = 0.0f;
	m_startPercent = p_template->m_startPercent;
	m_linkFlags = 0;
	m_vtable = &g_spotLightLinkerDispatch.m_base;
}

// Finds the light by name and the spline (the parent), and starts at the
// record's percentage of the spline's length. Without a light name the
// linker stays idle (flag 0x80). Retail compares the name with an empty
// CharBuffer24 over its 24 characters.
// Retail 0x00501ba0 (slot +0x10; inside the inventory entry at 0x00501b40).
static void __fastcall InitializeSpotLightLinker(GameObject* p_object, void*)
{
	SpotLightLinker* linker = (SpotLightLinker*) p_object;
	linker->Initialize();
	linker->m_lightName = ((const SpotLightLinkerTemplate*) linker->m_template)->m_lightName;
	if (linker->m_lightName.m_data[0] == '\0') {
		linker->m_linkFlags |= 0x80;
		return;
	}
	linker->m_light = (GameSpotLight*) FindGameObjectByName(linker->m_lightName.m_data, 1, NULL);
	linker->m_spline = (SplinePath*) linker->m_parent;
	linker->m_length = linker->m_spline->m_totalLength;
	linker->m_distance = linker->m_length * linker->m_startPercent * 0.01f;
}

// The update value is a float (the frame step).
// Retail 0x00501c40 (slot +0x18; inside the inventory entry at 0x00501b40).
static LegoU32 __fastcall UpdateSpotLightLinker(GameObject* p_object, void*, LegoU32 p_elapsed)
{
	SpotLightLinker* linker = (SpotLightLinker*) p_object;
	if ((linker->m_linkFlags & 0x80) != 0) {
		return 0;
	}
	linker->FollowSpline(linker->m_spline, linker->m_light, *(LegoFloat*) &p_elapsed);
	return 1;
}

// Moves along the spline (wrapping once in either direction), then points
// the light at the new point unless the point is at the light. Retail is
// passed the light but reads it from m_light.
// FUNCTION: LEGORACERS2 0x00501c70
void SpotLightLinker::FollowSpline(SplinePath* p_spline, GameSpotLight*, LegoFloat p_elapsed)
{
	LegoFloat distance = p_elapsed * m_speed + m_distance;
	if (distance >= m_length) {
		distance -= m_length;
	}
	else if (distance < 0.0f) {
		distance += m_length;
	}
	Vector3 direction;
	LegoS32 segmentIndex;
	p_spline->FUN_004d1d90(&direction, distance, &segmentIndex);
	m_distance = distance;
	GameSpotLight* light = m_light;
	const Vector3* position = &light->m_position;
	direction.m_x -= position->m_x;
	direction.m_y -= position->m_y;
	direction.m_z -= position->m_z;
	if (direction.m_z * direction.m_z + direction.m_y * direction.m_y + direction.m_x * direction.m_x > 0.0f) {
		direction.Normalize();
		light = m_light;
		DecompThiscallVoid(&((const SpotLightDispatch*) light->m_vtable)->m_setDirection, light, &direction);
		m_light->UpdateRendererLight();
	}
}

static const LegoChar* __fastcall GetSpotLightFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x00501d80 (inside the inventory entry at 0x00501d60).
static GameObject* __fastcall ConstructSpotLightLinker(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	void* storage = AllocateHeapMemory(sizeof(SpotLightLinker));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) SpotLightLinker((SpotLightLinkerTemplate*) p_template);
}

// Retail tables 0x005373b8 (model and spot light) and 0x005374f8 (linker).
// GLOBAL: LEGORACERS2 0x005373b8
static const GameObjectFactoryDispatch g_modelAndSpotLightFactoryDispatch = {
	&GetSpotLightFactoryClassName,
	&ConstructModelAndSpotLight,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};
// GLOBAL: LEGORACERS2 0x005374f8
static const GameObjectFactoryDispatch g_spotLightLinkerFactoryDispatch = {
	&GetSpotLightFactoryClassName,
	&ConstructSpotLightLinker,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct SpotLightFactoryRegistration : GameObjectFactoryEntry {
	SpotLightFactoryRegistration(const LegoChar* p_className, const GameObjectFactoryDispatch* p_dispatch)
		: GameObjectFactoryEntry(p_className)
	{
		m_vtable = p_dispatch;
	}
};

// Registered by the static initializer at 0x004ffdc0.
// GLOBAL: LEGORACERS2 0x006f9b40
static SpotLightFactoryRegistration g_modelAndSpotLightFactoryRegistration = SpotLightFactoryRegistration("cModelAndSpotLight", &g_modelAndSpotLightFactoryDispatch);

// Registered by the static initializer at 0x00501d60.
// GLOBAL: LEGORACERS2 0x006f9bc8
static SpotLightFactoryRegistration g_spotLightLinkerFactoryRegistration = SpotLightFactoryRegistration("cSpotLightLinker", &g_spotLightLinkerFactoryDispatch);
