#include "game/race/racemanager.h"

#include "game/objects/gameobjectdispatch.h"
#include "memory/memoryheap.h"
#include "render/core/renderer.h"
#include "scene/lighting/gamelight.h"

#include <new.h>

// The race manager's setup chain: the race manager creates "Start of Race
// Manager" (PS2 StartOfRace), which creates "Start Lights Manager" (PS2
// StartLightsManager), which creates its point light "Start Light Source".
// Retail builds each type word (9 << 8) with the helper at 0x00401410. Their
// per-frame routines are not recovered yet and stop the game when reached.

__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_originalAddress);
GameObject* __fastcall DestroySecondaryDirectionalLight(GameObject*, void*, LegoU32); // 42a330
void __fastcall AllocateSecondaryLightProperties(GameLightProperties*, void*);        // 4bece0

// A game object table with the size slot (+0x50) that retail appends.
struct SizedGameObjectDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getAllocationSize)(GameObject*, void*);
};

static GameObjectTemplate MakeRaceTemplate(LegoU32 p_flags, const LegoChar* p_name)
{
	GameObjectTemplate result;
	result.m_flags = p_flags;
	result.m_first = CharBuffer24(p_name);
	result.m_second = CharBuffer24("");
	return result;
}

// ---------------------------------------------------------------------------
// Start Light Source: a point light with no colour, range 30 and linear
// attenuation 1. Retail builds it in line in the lights manager's setup.

struct StartLightTemplate {
	GameObjectTemplate m_base;      // 0x00
	D3DCOLORVALUE m_colors[3];      // 0x34: ambient, diffuse, specular
	Vector3 m_position;             // 0x64
	LegoFloat m_range;              // 0x70
	LegoU32 m_unk0x74;              // 0x74
	LegoFloat m_attenuation;        // 0x78
	LegoU32 m_unk0x7c;              // 0x7c
};
DECOMP_SIZE_ASSERT(StartLightTemplate, 0x80);

void __fastcall InitializeStartLight(GameObject*, void*);

// Retail table 0x0052f914: the plain table apart from destruction (shared with
// the menu's directional light) and setup.
extern const GameObjectDispatchView g_startLightDispatch;
const GameObjectDispatchView g_startLightDispatch = {
	&DestroySecondaryDirectionalLight,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeStartLight,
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
	&GameObjectBaseNoOpOneArgument
};

static GamePointLight* ConstructStartLight(void* p_storage, const StartLightTemplate* p_template)
{
	GamePointLight* light = (GamePointLight*) p_storage;
	new (light) GameObject(0x900, (GameObjectTemplate*) &p_template->m_base, NULL);
	light->m_properties.m_ambient = p_template->m_colors[0];
	light->m_properties.m_diffuse = p_template->m_colors[1];
	light->m_properties.m_specular = p_template->m_colors[2];
	light->m_properties.m_enabled = 0;
	light->m_properties.m_lightIndex = -1;
	light->m_position = p_template->m_position;
	light->m_range = p_template->m_range;
	light->m_unk0xa4 = p_template->m_unk0x74;
	light->m_attenuation = p_template->m_attenuation;
	light->m_unk0xac = p_template->m_unk0x7c;
	light->m_vtable = &g_startLightDispatch;
	return light;
}

// Takes a renderer light, places it, and switches it on only when neither
// flag 0x08 nor 0x10 is set. Retail 0x0040f740. Not annotated: the address is
// missing from the tracked function inventory (see docs/fork-notes.md).
void __fastcall InitializeStartLight(GameObject* p_object, void*)
{
	GamePointLight* light = (GamePointLight*) p_object;
	if ((light->m_flags & 0x800000) == 0) {
		AllocateSecondaryLightProperties(&light->m_properties, NULL);
	}
	light->GameObject::Initialize();
	light->UpdateRendererLight();
	light->m_properties.SetEnabled((light->m_flags & 0x18) == 0);
}

// ---------------------------------------------------------------------------
// Start Lights Manager: the countdown lights before a race.

struct StartLightsManager : GameObject {
	StartLightsManager(GameObjectTemplate* p_template);

	LegoU32 m_unk0x58;               // 0x58
	const void* m_listenerVtable;    // 0x5c, second base, table 0x0052f900
	LegoU32 m_unk0x60[6];            // 0x60
	LegoU32 m_unk0x78;               // 0x78
	LegoU32 m_unk0x7c;               // 0x7c
	LegoU32 m_unk0x80;               // 0x80
	LegoU32 m_unk0x84;               // 0x84
	StartLightsManager* m_owner;     // 0x88, this object
	LegoU32 m_unk0x8c;               // 0x8c
	LegoU32 m_unk0x90;               // 0x90
	LegoU32 m_unk0x94;               // 0x94
	LegoS32 m_unk0x98;               // 0x98, -1
	LegoU32 m_unk0x9c;               // 0x9c
	LegoU32 m_unk0xa0;               // 0xa0
	LegoU32 m_unk0xa4;               // 0xa4
	LegoU32 m_unk0xa8;               // 0xa8
	GamePointLight* m_light;         // 0xac, "Start Light Source"
	LegoS32 m_flareTexture;          // 0xb0
	LegoFloat m_unk0xb4;             // 0xb4, 1.0f after setup
};
DECOMP_SIZE_ASSERT(StartLightsManager, 0xb8);

// The second base's five slots and the three table slots that repeat them.
static void __fastcall UnfinishedStartLightsListenerSlot(void*, void*)
{
	ReportUnfinishedFunction(0x0052f900);
}
static const void* const g_startLightsListenerDispatch[5] = {
	(const void*) &UnfinishedStartLightsListenerSlot, // 0x0040ed60
	(const void*) &UnfinishedStartLightsListenerSlot, // 0x0040edb0
	(const void*) &UnfinishedStartLightsListenerSlot, // 0x0040ef50
	(const void*) &UnfinishedStartLightsListenerSlot, // 0x0040f010
	(const void*) &UnfinishedStartLightsListenerSlot  // 0x0040f0a0
};

GameObject* __fastcall DestroyStartLightsManager(GameObject*, void*, LegoU32);
void __fastcall InitializeStartLightsManager(GameObject*, void*);
static LegoU32 __fastcall UpdateStartLightsManager(GameObject*, void*, LegoU32)
{
	ReportUnfinishedFunction(0x0040fdd0);
}
static void __fastcall RemoveStartLightsManager(GameObject*, void*)
{
	ReportUnfinishedFunction(0x0040f790);
}
static void __fastcall DrawStartLightsManager(GameObject*, void*)
{
	ReportUnfinishedFunction(0x00410330);
}
static LegoU32 __fastcall GetStartLightsManagerSize(GameObject*, void*)
{
	return sizeof(StartLightsManager);
}

struct StartLightsManagerDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getAllocationSize)(GameObject*, void*);
	void(__fastcall* m_listener[3])(void*, void*);
};

// Retail table 0x0052f8ac.
static const StartLightsManagerDispatch g_startLightsManagerDispatch = {
	{&DestroyStartLightsManager,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeStartLightsManager,
	 &GameObjectBaseTrue,
	 &UpdateStartLightsManager,
	 &RemoveStartLightsManager,
	 &GameObjectBaseZero,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &DrawStartLightsManager,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 &GameObjectBaseNoOpOneArgument},
	&GetStartLightsManagerSize,
	{&UnfinishedStartLightsListenerSlot, &UnfinishedStartLightsListenerSlot, &UnfinishedStartLightsListenerSlot}
};

// ---------------------------------------------------------------------------
// Start of Race Manager: runs the countdown before a race.

struct StartOfRace : GameObject {
	StartOfRace(GameObjectTemplate* p_template);

	LegoU32 m_state;                    // 0x58, 6 after construction
	LegoFloat m_timer;                  // 0x5c
	StartLightsManager* m_startLights;  // 0x60
	void* m_script;                     // 0x64, the start-of-race scene script
};
DECOMP_SIZE_ASSERT(StartOfRace, 0x68);

GameObject* __fastcall DestroyStartOfRace(GameObject*, void*, LegoU32);
void __fastcall InitializeStartOfRace(GameObject*, void*);
void __fastcall RemoveStartOfRace(GameObject*, void*);
// Per-frame countdown: a seven-state machine.
static LegoU32 __fastcall UpdateStartOfRace(GameObject*, void*, LegoU32)
{
	ReportUnfinishedFunction(0x004104a0);
}
static LegoU32 __fastcall GetStartOfRaceSize(GameObject*, void*)
{
	return sizeof(StartOfRace);
}

// Retail table 0x0052f964.
static const SizedGameObjectDispatch g_startOfRaceDispatch = {
	{&DestroyStartOfRace,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeStartOfRace,
	 &GameObjectBaseTrue,
	 &UpdateStartOfRace,
	 &RemoveStartOfRace,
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
	&GetStartOfRaceSize
};

// ---------------------------------------------------------------------------
// Race Manager.

GameObject* __fastcall DestroyRaceManager(GameObject*, void*, LegoU32);
void __fastcall InitializeRaceManager(GameObject*, void*);
void __fastcall RemoveRaceManager(GameObject*, void*);
// PS2 RaceManager::UpdateObject: the thirteen-state race machine.
static LegoU32 __fastcall UpdateRaceManager(GameObject*, void*, LegoU32)
{
	ReportUnfinishedFunction(0x0040bb20);
}
static LegoU32 __fastcall GetRaceManagerSize(GameObject*, void*)
{
	return sizeof(RaceManager);
}

// Retail table 0x0052f740. Unlike most tables, slot +0x14 returns 0.
static const SizedGameObjectDispatch g_raceManagerDispatch = {
	{&DestroyRaceManager,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeRaceManager,
	 &GameObjectBaseZero,
	 &UpdateRaceManager,
	 &RemoveRaceManager,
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
	&GetRaceManagerSize
};

// STUB: LEGORACERS2 0x0040b9c0
RaceManager::RaceManager(GameObjectTemplate* p_template) : GameObject(0x900, p_template, NULL)
{
	m_time = 0.0f;
	m_unk0x60 = 0;
	m_unk0x64 = NULL;
	m_startOfRace = NULL;
	m_state = 10;
	m_vtable = &g_raceManagerDispatch.m_base;
}

// STUB: LEGORACERS2 0x0040ba10
GameObject* __fastcall DestroyRaceManager(GameObject* p_object, void*, LegoU32 p_flags)
{
	p_object->m_vtable = &g_raceManagerDispatch.m_base;
	p_object->GameObject::~GameObject();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// Creates and sets up "Start of Race Manager". PS2
// RaceManager::InitialiseObject. Retail 0x0040ba40. Not annotated: the address
// is missing from the tracked function inventory (see docs/fork-notes.md).
void __fastcall InitializeRaceManager(GameObject* p_object, void*)
{
	RaceManager* race = (RaceManager*) p_object;
	race->GameObject::Initialize();
	GameObjectTemplate source = MakeRaceTemplate(2, "Start of Race Manager");
	void* storage = AllocateHeapMemory(sizeof(StartOfRace));
	race->m_startOfRace = storage != NULL ? new (storage) StartOfRace(&source) : NULL;
	GameObject* start = race->m_startOfRace;
	DecompThiscallVoid(&start->m_vtable->m_initialize, start);
	race->m_startOfRace->m_flags |= 0x400000;
}

// FUNCTION: LEGORACERS2 0x0040baf0
void __fastcall RemoveRaceManager(GameObject* p_object, void*)
{
	RaceManager* race = (RaceManager*) p_object;
	GameObject* start = race->m_startOfRace;
	if (start != NULL) {
		DecompThiscallVoid(&start->m_vtable->m_remove, start);
		start = race->m_startOfRace;
		if (start != NULL) {
			DecompThiscall(&start->m_vtable->m_destroy, start, (LegoU32) 1);
		}
		race->m_startOfRace = NULL;
	}
	race->GameObject::Remove();
}

// STUB: LEGORACERS2 0x0040f320
StartLightsManager::StartLightsManager(GameObjectTemplate* p_template) : GameObject(0x900, p_template, NULL)
{
	m_unk0x58 = 0;
	m_unk0x78 = 0;
	m_unk0x7c = 0;
	m_unk0x80 = 0;
	m_owner = this;
	m_listenerVtable = g_startLightsListenerDispatch;
	for (LegoS32 index = 0; index < 6; index++) {
		m_unk0x60[index] = 0;
	}
	m_unk0x98 = -1;
	m_unk0xa0 = 0;
	m_unk0xa4 = 0;
	m_unk0xa8 = 0;
	m_vtable = &g_startLightsManagerDispatch.m_base;
}

// STUB: LEGORACERS2 0x0040f3a0
GameObject* __fastcall DestroyStartLightsManager(GameObject* p_object, void*, LegoU32 p_flags)
{
	p_object->m_vtable = &g_startLightsManagerDispatch.m_base;
	p_object->GameObject::~GameObject();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// Loads the flare texture and creates the start light, then leaves the light
// switched off. PS2 StartLightsManager::InitialiseObject. Retail 0x0040f3d0.
// Not annotated: the address is missing from the tracked function inventory
// (see docs/fork-notes.md).
void __fastcall InitializeStartLightsManager(GameObject* p_object, void*)
{
	StartLightsManager* lights = (StartLightsManager*) p_object;
	if ((lights->m_flags & 0x800000) == 0) {
		lights->m_flareTexture = g_displayRenderer->CreateTextureResource(
			"Game Data\\Common\\Effects\\Common\\Textures\\flare01.tga",
			0,
			-1,
			1,
			1
		);
		StartLightTemplate source;
		source.m_base = MakeRaceTemplate(0, "Start Light Source");
		for (LegoS32 color = 0; color < 3; color++) {
			source.m_colors[color].r = 0.0f;
			source.m_colors[color].g = 0.0f;
			source.m_colors[color].b = 0.0f;
			source.m_colors[color].a = 0.0f;
		}
		source.m_position.m_x = 0.0f;
		source.m_position.m_y = 0.0f;
		source.m_position.m_z = 0.0f;
		source.m_range = 30.0f;
		source.m_unk0x74 = 0;
		source.m_attenuation = 1.0f;
		source.m_unk0x7c = 0;
		void* storage = AllocateHeapMemory(sizeof(GamePointLight));
		GamePointLight* light = storage != NULL ? ConstructStartLight(storage, &source) : NULL;
		lights->m_light = light;
		DecompThiscallVoid(&light->m_vtable->m_initialize, light);
	}
	lights->GameObject::Initialize();
	lights->m_light->m_properties.SetEnabled(0);
	lights->m_unk0x8c = 0;
	lights->m_unk0x90 = 0;
	lights->m_unk0x94 = 0;
	lights->m_unk0xb4 = 1.0f;
}

// STUB: LEGORACERS2 0x00410340
StartOfRace::StartOfRace(GameObjectTemplate* p_template) : GameObject(0x900, p_template, NULL)
{
	m_state = 6;
	m_timer = 0.0f;
	m_startLights = NULL;
	m_vtable = &g_startOfRaceDispatch.m_base;
}

// STUB: LEGORACERS2 0x00410390
GameObject* __fastcall DestroyStartOfRace(GameObject* p_object, void*, LegoU32 p_flags)
{
	p_object->m_vtable = &g_startOfRaceDispatch.m_base;
	p_object->GameObject::~GameObject();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// Creates the start lights, then runs their setup. PS2
// StartOfRace::InitialiseObject. Retail 0x004103c0. Not annotated: the address
// is missing from the tracked function inventory (see docs/fork-notes.md).
void __fastcall InitializeStartOfRace(GameObject* p_object, void*)
{
	StartOfRace* start = (StartOfRace*) p_object;
	if ((start->m_flags & 0x800000) == 0) {
		GameObjectTemplate source = MakeRaceTemplate(2, "Start Lights Manager");
		void* storage = AllocateHeapMemory(sizeof(StartLightsManager));
		start->m_startLights = storage != NULL ? new (storage) StartLightsManager(&source) : NULL;
	}
	start->GameObject::Initialize();
	GameObject* lights = start->m_startLights;
	DecompThiscallVoid(&lights->m_vtable->m_initialize, lights);
	start->m_startLights->m_flags |= 0x400000;
}

// FUNCTION: LEGORACERS2 0x00410470
void __fastcall RemoveStartOfRace(GameObject* p_object, void*)
{
	StartOfRace* start = (StartOfRace*) p_object;
	GameObject* lights = start->m_startLights;
	DecompThiscallVoid(&lights->m_vtable->m_remove, lights);
	lights = start->m_startLights;
	if (lights != NULL) {
		DecompThiscall(&lights->m_vtable->m_destroy, lights, (LegoU32) 1);
	}
	start->GameObject::Remove();
}
