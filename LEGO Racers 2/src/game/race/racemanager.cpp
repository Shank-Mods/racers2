#include "game/race/racemanager.h"

#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "core/application/commandline.h"
#include "core/debug/diagnostics.h"
#include "core/strings/charbuffer128.h"
#include "frontend/foyer/controllerfoyertaskmanager.h"
#include "frontend/foyer/foyerselectionhelpers.h"
#include "frontend/foyer/foyerselectionquery.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "frontend/secondary/secondarydeferred.h"
#include "frontend/secondary/secondarymenuactions.h"
#include "game/character/charactervisualbehavior.h"
#include "game/controller/gamecontroller.h"
#include "game/controller/gamecontrollerconfig.h"
#include "game/controller/gamecontrollerinitialization.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/race/legoracer.h"
#include "game/race/racesupport.h"
#include "game/recording/controllerrecordingservice.h"
#include "game/runtime/gameframe.h"
#include "game/session/gamecontrollersession.h"
#include "game/session/gamecontrollersessionqueries.h"
#include "game/session/storymanager.h"
#include "game/session/storysession.h"
#include "game/state/gamerandom.h"
#include "game/world/checkpoints.h"
#include "input/controller/inputcontrollermanager.h"
#include "input/service/inputdeviceservice.h"
#include "math/floatround.h"
#include "memory/memoryheap.h"
#include "network/networkdeferred.h"
#include "physics/dynamics/physicallifecycle.h"
#include "physics/timing/simulationtiming.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/fonts/bitmapfontset.h"
#include "render/models/modelrendering.h"
#include "render/resources/rendererrecords.h"
#include "scene/camera/controllercamera.h"
#include "scene/effects/effectsystems.h"
#include "scene/effects/secondaryfxmanager.h"
#include "scene/lighting/gamelight.h"
#include "scene/scripts/foyerscene.h"
#include "scene/scripts/foyerscenecirclepool.h"
#include "scene/scripts/foyerscenecontrolleractions.h"

#include <math.h>
#include <new.h>
#include "frontend/secondary/secondarymanager.h"
#include "game/weapons/weaponsmanager.h"

// The race manager's setup chain: the race manager creates "Start of Race
// Manager" (PS2 StartOfRace), which creates "Start Lights Manager" (PS2
// StartLightsManager), which creates its point light "Start Light Source".
// Retail builds each type word (9 << 8) with GameObjectType's constructor (0x00401410).

__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_originalAddress);
               // 4095b0
GameObject* __fastcall DestroySecondaryDirectionalLight(GameObject*, void*, LegoU32); // 42a330
        // 4bece0
void __fastcall PrepareFoyerSceneSelection(void*, void*, GameObject*);                // 433050
void __fastcall ResetFoyerSceneStateObjects(GameObject*, void*);                      // 433090
void __fastcall EnterSecondaryManagerMode(GameObject*, void*, LegoU32);               // 427d90
void __fastcall ApplyFoyerSceneStateMode(GameObject*, void*, LegoU32);                // 4496a0
void __fastcall LoadFoyerScene(FoyerSceneResourceView*, void*, GameObject*, LegoU32); // 47fa00
LegoU32 __fastcall IsFoyerTrackProgressSet(const LegoU32*, void*, LegoU32, LegoU32);  // 410d70
    // 4b3950
void __fastcall StopControllerCdTrack(GameController*, void*);                        // 40a3b0

// A game object table with the size slot (+0x50) that retail appends.
struct SizedGameObjectDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getAllocationSize)(GameObject*, void*);
};

static inline GameObjectTemplate MakeRaceTemplate(LegoU32 p_flags, const LegoChar* p_name)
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
// GLOBAL: LEGORACERS2 0x0052f914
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
	new (light) GameObject(e_gameObjectClass9, (GameObjectTemplate*) &p_template->m_base, NULL);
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
		light->m_properties.AllocateSecondaryLightProperties();
	}
	light->GameObject::Initialize();
	light->UpdateRendererLight();
	light->m_properties.SetEnabled((light->m_flags & 0x18) == 0);
}

// ---------------------------------------------------------------------------
// Start Lights Manager: the countdown lights before a race.

// The second base (+0x5c, table 0x0052f900) owns the six countdown particles
// (two per light) from the shared particle pool. Its slots receive the
// address of that base, 0x5c bytes into the manager.
struct StartLightsListenerDispatch {
	void(__fastcall* m_allocateParticles)(void*, void*);              // 0x00
	LegoU32(__fastcall* m_updateParticles)(void*, void*);             // 0x04
	void(__fastcall* m_queueParticles)(void*, void*);                 // 0x08
	void(__fastcall* m_drawParticles)(void*, void*, LegoU32);         // 0x0c, called by the draw list
	void(__fastcall* m_freeParticles)(void*, void*);                  // 0x10
};

struct StartLightsManager : GameObject {
	StartLightsManager(GameObjectTemplate* p_template);

	void LoadSounds();
	void FreeSounds();
	void Begin(LegoU32 p_countdown);
	void Reset();
	void SetLight(LegoS32 p_index, LegoS32 p_colour);
	LegoFloat GetStartPower();

	GameObject* m_startCheckPoint;                  // 0x58, the race's start gate
	const StartLightsListenerDispatch* m_listenerVtable; // 0x5c, second base
	EffectParticle* m_particles[6];                 // 0x60, particle pool records
	LegoS32 m_particleCount;                        // 0x78
	LegoU32 m_unk0x7c;                              // 0x7c
	LegoU32 m_particlesPlaced;                      // 0x80, 1 once placed at the start gate
	LegoFloat m_particleFade;                       // 0x84, the particles' colour scale
	StartLightsManager* m_owner;                    // 0x88, this object
	LegoU8* m_flares[3];                            // 0x8c, materials "LIGHT1".."LIGHT3"; colour at +0x30
	LegoS32 m_currentLight;                         // 0x98, -1 off, 1-3 red, 4 green, 6 done
	LegoFloat m_lightTimer;                         // 0x9c, seconds until the next step
	AudioSourceRecord* m_countSound;                // 0xa0, "321"
	AudioSourceRecord* m_goSound;                   // 0xa4, "Go"
	LegoU32 m_ready;                                // 0xa8, set by the first update
	GamePointLight* m_light;                        // 0xac, "Start Light Source"
	LegoS32 m_flareTexture;                         // 0xb0
	LegoFloat m_flareBrightness;                    // 0xb4, 1.0f after setup
};
DECOMP_SIZE_ASSERT(StartLightsManager, 0xb8);

static inline StartLightsManager* GetStartLightsFromListener(void* p_listener)
{
	return (StartLightsManager*) ((LegoU8*) p_listener - 0x5c);
}

void __fastcall AllocateStartLightParticles(void* p_listener, void*);
LegoU32 __fastcall UpdateStartLightParticles(void* p_listener, void*);
void __fastcall QueueStartLightParticles(void* p_listener, void*);
void __fastcall DrawStartLightParticles(void* p_listener, void*, LegoU32);
void __fastcall FreeStartLightParticles(void* p_listener, void*);
void __fastcall PlaceStartLightParticles(void* p_listener, void*);

// GLOBAL: LEGORACERS2 0x0052f900
static const StartLightsListenerDispatch g_startLightsListenerDispatch = {
	&AllocateStartLightParticles, // 0x0040ed60
	&UpdateStartLightParticles,   // 0x0040edb0
	&QueueStartLightParticles,    // 0x0040ef50
	&DrawStartLightParticles,     // 0x0040f010
	&FreeStartLightParticles      // 0x0040f0a0
};

GameObject* __fastcall DestroyStartLightsManager(GameObject*, void*, LegoU32);
void __fastcall InitializeStartLightsManager(GameObject*, void*);
LegoU32 __fastcall UpdateStartLightsManager(GameObject*, void*, LegoU32);
void __fastcall StartLightsManagerShutDownObject(GameObject*, void*);
void __fastcall DrawStartLightsManager(GameObject*, void*);
static LegoU32 __fastcall GetStartLightsManagerSize(GameObject*, void*)
{
	return sizeof(StartLightsManager);
}

// The table repeats the second base's first three slots after the size slot.
struct StartLightsManagerDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getAllocationSize)(GameObject*, void*);
	void(__fastcall* m_allocateParticles)(void*, void*);
	LegoU32(__fastcall* m_updateParticles)(void*, void*);
	void(__fastcall* m_queueParticles)(void*, void*);
};

// GLOBAL: LEGORACERS2 0x0052f8ac
static const StartLightsManagerDispatch g_startLightsManagerDispatch = {
	{&DestroyStartLightsManager,    &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,           &GameObjectBaseNoOp,
	 &InitializeStartLightsManager, &GameObjectBaseTrue,
	 &UpdateStartLightsManager,     &StartLightsManagerShutDownObject,
	 &GameObjectBaseZero,           &GameObjectBaseZero,
	 &GameObjectBaseNoOp,           &GameObjectBaseNoOp,
	 &DrawStartLightsManager,       &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,           &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,           &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,   &GameObjectBaseNoOpOneArgument},
	&GetStartLightsManagerSize,
	&AllocateStartLightParticles,
	&UpdateStartLightParticles,
	&QueueStartLightParticles
};

// ---------------------------------------------------------------------------
// Start of Race Manager: runs the countdown before a race. Its update is a
// seven-state machine:
//    0 set the racers up and prepare the lights
//    1 cameras on, then play the intro scene (2) or go straight to 3
//    2 wait for the intro scene to finish
//    3 wait 5 s, then start the lights
//    4 countdown: record each player's start power, until green
//    5 racing, for 2 s; 6 idle (6 after construction and after a reset)
// The race manager waits for state 5.

struct StartOfRace : GameObject {
	StartOfRace(GameObjectTemplate* p_template);

	void RestartTimersAndObjects();
	FoyerSceneResourceView* GetStartScript();

	LegoU32 m_state;                    // 0x58, 6 after construction
	LegoFloat m_timer;                  // 0x5c
	StartLightsManager* m_startLights;  // 0x60
	FoyerSceneResourceView* m_script;   // 0x64, the start-of-race scene script
};
DECOMP_SIZE_ASSERT(StartOfRace, 0x68);

GameObject* __fastcall DestroyStartOfRace(GameObject*, void*, LegoU32);
void __fastcall InitializeStartOfRace(GameObject*, void*);
void __fastcall StartOfRaceShutDownObject(GameObject*, void*);
LegoU32 __fastcall UpdateStartOfRace(GameObject*, void*, LegoU32);
static LegoU32 __fastcall GetStartOfRaceSize(GameObject*, void*)
{
	return sizeof(StartOfRace);
}

// GLOBAL: LEGORACERS2 0x0052f964
static const SizedGameObjectDispatch g_startOfRaceDispatch = {
	{&DestroyStartOfRace,         &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,         &GameObjectBaseNoOp,
	 &InitializeStartOfRace,      &GameObjectBaseTrue,
	 &UpdateStartOfRace,          &StartOfRaceShutDownObject,
	 &GameObjectBaseZero,         &GameObjectBaseZero,
	 &GameObjectBaseNoOp,         &GameObjectBaseNoOp,
	 &GameObjectBaseDrawChild,    &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,         &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,         &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion, &GameObjectBaseNoOpOneArgument},
	&GetStartOfRaceSize
};

// ---------------------------------------------------------------------------
// Race Manager.

GameObject* __fastcall DestroyRaceManager(GameObject*, void*, LegoU32);
void __fastcall InitializeRaceManager(GameObject*, void*);
void __fastcall RemoveRaceManager(GameObject*, void*);
static LegoU32 __fastcall UpdateRaceManager(GameObject*, void*, LegoU32);
static LegoU32 __fastcall GetRaceManagerSize(GameObject*, void*)
{
	return sizeof(RaceManager);
}

// GLOBAL: LEGORACERS2 0x0052f740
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

// FUNCTION: LEGORACERS2 0x0040b9c0
RaceManager::RaceManager(GameObjectTemplate* p_template) : GameObject(e_gameObjectClass9, p_template, NULL)
{
	m_time = 0.0f;
	m_replay = 0;
	m_checkPoints = NULL;
	m_startOfRace = NULL;
	m_state = 10;
	m_vtable = &g_raceManagerDispatch.m_base;
}

static void __fastcall DestructRaceManager(GameObject*, void*);

// FUNCTION: LEGORACERS2 0x0040ba10
GameObject* __fastcall DestroyRaceManager(GameObject* p_object, void*, LegoU32 p_flags)
{
	DecompThiscallFunctionVoid(&DestructRaceManager, p_object);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// The destructor proper: restores the table and runs the base destructor.
// FUNCTION: LEGORACERS2 0x0040ba30
static void __fastcall DestructRaceManager(GameObject* p_object, void*)
{
	p_object->m_vtable = &g_raceManagerDispatch.m_base;
	p_object->GameObject::~GameObject();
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

// ---------------------------------------------------------------------------
// The race manager's per-frame update and its helpers.

// One of the three text styles of the credits: the 13 words
// GlobalOverlayRecord::InitializeFromParameters copies to the record's +0x208.
struct CreditsTextStyle {
	BitmapFont* m_font;       // 0x00
	LegoU32 m_color;          // 0x04
	LegoFloat m_position[2];  // 0x08
	LegoFloat m_clip[4];      // 0x10, two corners (retail runs their empty constructor)
	LegoU32 m_animationFlags; // 0x20
	LegoS32 m_listId;         // 0x24
	LegoFloat m_scale;        // 0x28
	LegoFloat m_elapsed;      // 0x2c
	LegoU32 m_type;           // 0x30
};
DECOMP_SIZE_ASSERT(CreditsTextStyle, 0x34);

// One line of the credits: a text record, hidden until it scrolls on screen.
struct CreditsLine {
	GlobalOverlayRecord* m_record;

	void Create(LegoS32 p_string, const CreditsTextStyle* p_style, LegoFloat p_gap, LegoBool32 p_first);
	LegoFloat GetBottom();
	void FitWidth();
};
DECOMP_SIZE_ASSERT(CreditsLine, 0x04);

// The credits roll at GameController +0xd8 (also seen as
// GameControllerTimedEvents in gamecontrollerupdate.cpp, whose state 4
// scrolls it by m_scrollStep every update and shows only the lines inside
// the visible area): the text lines of the story's ending.
struct RaceCreditsRoll {
	LegoS32 m_count;              // 0x000
	CreditsLine m_lines[180];     // 0x004
	LegoFloat m_start;            // 0x2d4, the first line's distance below the title style's position
	LegoFloat m_visibleTop[2];    // 0x2d8, top left of the visible area (0, 0)
	LegoFloat m_visibleBottom[2]; // 0x2e0, bottom right of the visible area (1, 1)
	LegoFloat m_scrollStep;       // 0x2e8, vertical move per update (negative: up)
	LegoU32 m_active;             // 0x2ec
};
DECOMP_STATIC_ASSERT(offsetof(RaceCreditsRoll, m_start) == 0x2d4);
DECOMP_STATIC_ASSERT(offsetof(RaceCreditsRoll, m_scrollStep) == 0x2e8);
DECOMP_STATIC_ASSERT(offsetof(RaceCreditsRoll, m_active) == 0x2ec);
DECOMP_SIZE_ASSERT(RaceCreditsRoll, 0x2f0);

static inline RaceRacer* GetRaceRacer(LegoS32 p_index)
{
	return (RaceRacer*) g_gameControllerSession->m_unk0x28[p_index];
}

static inline LegoS32 GetRaceRacerCount()
{
	return (LegoS32) g_gameControllerSession->m_unk0x18;
}

static inline SecondaryFxState* GetRaceScreenFade()
{
	return ((SecondaryFxManager*) g_gameController.m_secondaryFxManager)->m_state;
}

static inline GameControllerScore* GetRaceTrackScores()
{
	return (GameControllerScore*) ((LegoU8*) g_gameControllerSettings + 0x244);
}

// Leaves the race for the results menu.
static inline void ShowRaceResults(RaceManager* p_race)
{
	EnterSecondaryManagerMode(g_gameController.m_secondaryManager, NULL, 0x29);
	p_race->SetCinematicsEnabled(0);
	p_race->m_state = 8;
}

// Fork test option, not in retail: with "/credits" on the command line the
// first race (started by the same option in controllerstartupscene.cpp)
// builds the credits roll first, through the race manager's own state 12,
// as the story does after the Xalax boss. The roll then scrolls over the
// race. It fires once; without "/credits" nothing changes.
static LegoBool32 g_testCreditsShown = FALSE;

static LegoBool32 StartTestCredits(RaceManager* p_race)
{
	if (g_testCreditsShown != FALSE || FUN_004b4a60("/credits") == FALSE) {
		return FALSE;
	}
	g_testCreditsShown = TRUE;
	RaceCreditsRoll* credits = (RaceCreditsRoll*) g_gameController.m_unk0xd8;
	if (credits == NULL || credits->m_active != 0) {
		return FALSE;
	}
	p_race->m_state = 12;
	return TRUE;
}

// PS2 RaceManager::UpdateObject. The argument is the frame time in seconds.
// Retail 0x0040bb20 (slot +0x18; inside the inventory entry at 0x0040baf0).
static LegoU32 __fastcall UpdateRaceManager(GameObject* p_object, void*, LegoU32 p_frame)
{
	RaceManager* race = (RaceManager*) p_object;
	LegoFloat time = *(LegoFloat*) &p_frame + race->m_time;
	race->m_time = time;
	switch (race->m_state) {
	case 0: {
		if (StartTestCredits(race) != FALSE) {
			return 1; // fork test option "/credits", see above
		}
		// Set up: fade in, reset the world, give the racers to their
		// controllers and start the countdown.
		GetRaceScreenFade()->SetMode(2, 1.0f);
		race->m_checkPoints->m_lapCount = g_gameControllerSession->m_unk0x14;
		race->m_checkPoints->m_endless = g_gameControllerSession->m_mode == 5;
		race->m_winner = NULL;
		// Retail calls the no-op 0x004ef550 (ret 4) on the object at
		// 0x0067a090 with 2 for a replay and 1 otherwise.
		LegoU32 replayMode = (race->m_replay != 0) + 1;
		UpdateCharacterPassiveAnimation(NULL, NULL, *(LegoFloat*) &replayMode);
		if (FUN_004b4a60("/loadcontroldata")) {
			CharBuffer128 path("ControlData.dat");
			g_inputControllerManager->LoadControlData(0, &path);
			race->m_replay = 1;
		}
		if (race->m_replay == 0 && g_gameControllerSession->m_mode == 6) {
			g_gameController.m_unk0x8c->m_current.UpdateSessionScale();
		}
		GetInitializedSimulationScheduler()->Reset(race->m_replay);
		g_gameController.ReinitializeRaceObjects();
		race->SetCinematicsEnabled(race->m_replay != 0 || g_gameControllerSession->m_mode == 8);
		if (g_gameControllerSession->m_unk0x00 == 2) {
			g_controllerRecordingService->m_vtable->m_clearOrSetMode(g_controllerRecordingService, NULL, 1);
		}
		LegoS32 index;
		for (index = 0; index < GetRaceRacerCount(); index++) {
			g_gameController.SetRacerInputRecorded(GetRaceRacer(index), race->m_replay == 0);
			SetFoyerControllerActive(GetRaceRacer(index), NULL, 0);
		}
		LegoS32 hud;
		for (hud = 0; hud < GetRaceRacerCount(); hud++) {
			RaceRacer* racer = GetRaceRacer(hud);
			if (racer->m_control == 1) {
				PrepareFoyerSceneSelection(g_gameController.m_unk0x88, NULL, racer);
			}
		}
		AudioService* audio = GetAudioService(TRUE);
		audio->m_vtable->m_setMusicEnabled(audio, NULL, 0);
		StartControllerMusic(&g_gameController, NULL, 1, g_gameControllerSession->m_track != 5 ? 1 : 3);
		StartOfRace* start = (StartOfRace*) race->m_startOfRace;
		start->m_state = 0;
		start->m_timer = 0.0f;
		race->m_state = 1;
		race->m_time = 0.0f;
		race->m_checkPoints->StopTimers();
		GetInitializedSimulationScheduler()->Reset(race->m_replay);
		return 1;
	}
	case 1:
		// Countdown: wait for the start of race manager's "go".
		if (((StartOfRace*) race->m_startOfRace)->m_state != 5) {
			break;
		}
		if (race->m_replay == 0 && g_gameControllerSession->m_mode != 8) {
			g_inputService->m_vtable->poll(g_inputService, NULL, 1);
		}
		race->m_checkPoints->StopTimers();
		race->m_checkPoints->StartTimers();
		race->m_time = 0.0f;
		race->m_state = (g_gameControllerSession->m_mode == 8) + 2;
		StartControllerMusic(&g_gameController, NULL, 1, g_gameControllerSession->m_track != 5 ? 2 : 4);
		return 1;
	case 2: {
		// Racing, until every local player (and every suspended racer) is
		// through the last lap.
		race->UpdateCatchUp();
		GameControllerSession* session = g_gameControllerSession;
		if (session->m_mode == 5) {
			// Time trial: keep the best lap per track.
			CheckPointRacer* progress = GetRaceRacer(0)->m_progress;
			if ((progress->m_events & 4) != 0) {
				LegoFloat lap = progress->m_timer->m_lastLap;
				GameControllerScore* best =
					GetControllerTrackScore(GetRaceTrackScores(), NULL, session->m_selectedMode, session->m_track);
				if (best->m_value < 0.0f || lap < best->m_value) {
					GameControllerScore score;
					score.m_name = g_gameControllerSettings->m_names[0];
					score.m_value = lap;
					SetControllerTrackScore(
						GetRaceTrackScores(),
						NULL,
						g_gameControllerSession->m_selectedMode,
						g_gameControllerSession->m_track,
						&score
					);
				}
			}
		}
		LegoS32 racing = 0;
		LegoS32 index;
		for (index = 0; index < GetRaceRacerCount(); index++) {
			RaceRacer* racer = GetRaceRacer(index);
			if (racer->m_control == 1 || racer->m_control == 3) {
				CheckPointRacer* progress = racer->m_progress;
				if (progress->m_lap <= progress->m_lapLimit) {
					racing++;
				}
				else {
					// Finished: hand the racer to the computer.
					NetworkAppLayer* network = (NetworkAppLayer*) g_gameController.m_networkApp;
					if ((network->m_sessionState >= 7 && network->m_sessionState < 10) ||
						(network->m_discoveryState >= 9 && network->m_discoveryState < 12)) {
						network->MarkNetworkRacerFinished(racer->m_networkId);
					}
					else {
						g_gameController.SetRacerInputRecorded(racer, 0);
						SetNetworkRacerState(racer, NULL, 2);
					}
				}
			}
			else if (racer->m_action == 5) {
				racing++;
			}
		}
		if (racing != 0) {
			// A replay can be ended with a button.
			if (race->m_replay == 0) {
				break;
			}
			if (((SecondaryManager*) g_gameController.m_secondaryManager)->IsSecondaryButtonPressed(0xffffffff) == 0) {
				break;
			}
			RaceCreditsRoll* credits = (RaceCreditsRoll*) g_gameController.m_unk0xd8;
			if (credits != NULL && credits->m_active != 0) {
				break;
			}
		}
		race->m_state = 4;
		race->SetCinematicsEnabled(1);
		g_inputService->m_vtable->poll(g_inputService, NULL, 0);
		LegoS32 recorded;
		for (recorded = 0; recorded < GetRaceRacerCount(); recorded++) {
			g_gameController.SetRacerInputRecorded(GetRaceRacer(recorded), 0);
		}
		if (FUN_004b4a60("/savecontroldata")) {
			CharBuffer128 path("ControlData.dat");
			g_inputControllerManager->SaveControlData(0, &path);
		}
		if (race->m_replay != 0) {
			EnterSecondaryManagerMode(g_gameController.m_secondaryManager, NULL, 0x29);
			race->m_state = 8;
			race->m_time = 5.0f;
		}
		else {
			race->m_time = 0.0f;
			race->m_bossSceneAllowed = race->IsBossSceneAllowed();
			race->m_winner = RecordRaceWinner(g_gameController.m_secondaryManager, NULL);
		}
		if (g_gameControllerSession->m_unk0x00 == 2) {
			LegoS32 network;
			for (network = 0; network < GetRaceRacerCount(); network++) {
				SetNetworkRacerState(GetRaceRacer(network), NULL, 2);
				if (((NetworkAppLayer*) g_gameController.m_networkApp)->m_menuState == 1) {
					race->m_state = 5;
				}
			}
		}
		return 1;
	}
	case 3: {
		// Attract mode: a minute, one lap of the first racer, or a button.
		race->UpdateCatchUp();
		LegoU32 pressed = ((SecondaryManager*) g_gameController.m_secondaryManager)->IsSecondaryButtonPressed(0xffffffff);
		CheckPointRacer* progress = GetRaceRacer(0)->m_progress;
		LegoBool32 done = progress->m_lap > progress->m_lapLimit;
		if (race->m_time > 60.0f) {
			done = TRUE;
		}
		if (pressed == 0 && done == 0) {
			break;
		}
		race->m_time = 0.0f;
		race->m_state = 9;
		GetRaceScreenFade()->SetMode(3, 3.0f);
		DisableSecondaryInactivityTimer(g_gameController.m_unk0xc8, NULL);
		return 1;
	}
	case 4:
		race->UpdateCatchUp();
		if (race->m_time < 5.0f) {
			break;
		}
		if (g_gameControllerSession->m_unk0x00 == 2 &&
			((NetworkAppLayer*) g_gameController.m_networkApp)->m_menuState == 2) {
			race->m_state = 8;
			race->m_replay = 0;
			race->m_time = 0.0f;
			return 1;
		}
		race->m_state = 6;
		race->m_replay = 0;
		race->m_time = 0.0f;
		return 1;
	case 5:
		race->UpdateCatchUp();
		if (((NetworkAppLayer*) g_gameController.m_networkApp)->CanEndNetworkRace() != 0) {
			race->m_time = 0.0f;
			race->m_state = 4;
			return 1;
		}
		break;
	case 6:
		// Wait for a player's button, then run the end-of-race scene or
		// show the results.
		race->UpdateCatchUp();
		if (IsAnyPlayerButtonPressed(race, NULL, 0xffffffff) == 0) {
			break;
		}
		if (race->m_replay == 0) {
			race->AdjustStoryDifficulty();
		}
		race->m_endScript = NULL;
		if (race->m_winner != NULL) {
			race->m_endScript = race->GetEndOfRaceScript(((RaceRacer*) race->m_winner)->m_player == 1);
		}
		ResetFoyerSceneStateObjects((GameObject*) g_gameController.m_unk0x88, NULL);
		if (race->m_endScript != NULL) {
			race->StopRacersAndWeapons();
			LoadFoyerScene(race->m_endScript, NULL, GetRaceRacer(0), 1);
			race->m_state = 7;
			return 1;
		}
		ShowRaceResults(race);
		return 1;
	case 7: {
		if (IsFoyerSceneRunning(race->m_endScript, NULL) != 0) {
			break;
		}
		ResetFoyerSceneStateObjects((GameObject*) g_gameController.m_unk0x88, NULL);
		LegoS32 index;
		for (index = 0; index < GetRaceRacerCount(); index++) {
			RaceRacer* racer = GetRaceRacer(index);
			ApplyFoyerSceneStateMode(racer, NULL, 1);
			SetFoyerControllerActive(racer, NULL, 1);
		}
		if (g_gameController.m_unk0x8c->m_current.IsCreditsDue() == 0) {
			ShowRaceResults(race);
			return 1;
		}
		RestartSecondaryRace(race, NULL, 1);
		return 1;
	}
	case 8:
		race->UpdateCatchUp();
		return 1;
	case 9:
		if (time > 3.0f) {
			race->FinishSecondaryRace(1);
		}
		break;
	case 12: {
		// Builds the credits roll below the screen, hidden, then sets up.
		RaceCreditsRoll* credits = (RaceCreditsRoll*) g_gameController.m_unk0xd8;
		if (credits != NULL && credits->m_active == 0) {
			CreditsInitText(credits, NULL);
			LegoFloat start = credits->m_start + 1.0f - credits->m_lines[0].m_record->m_positionY;
			credits->m_active = 1;
			LegoS32 line;
			for (line = 0; line < credits->m_count; line++) {
				LegoFloat offset[2];
				offset[1] = start;
				offset[0] = 0.0f;
				credits->m_lines[line].m_record->Translate(offset);
				(credits->m_lines[line].m_record)->SetSelectionGridTextVisible(0);
			}
		}
		race->m_state = 0;
		return 1;
	}
	}
	return 1;
}

// The three text styles of the credits, built in line by retail.
struct CreditsStyles {
	CreditsTextStyle m_title; // section titles (company names): red, scale 1.3
	CreditsTextStyle m_name;  // people: pale blue, scale 1.0
	CreditsTextStyle m_role;  // job titles: orange, scale 1.2
};

// A centred style at the top of the screen (x 0.5, y 0), unclipped, with the
// text flags 9. Retail inline code (inside the inventory entry at 0x0040c460).
static void InitializeCreditsStyle(
	CreditsTextStyle* p_style,
	BitmapFont* p_font,
	LegoU32 p_color,
	LegoFloat p_scale,
	LegoFloat p_elapsed
)
{
	p_style->m_font = p_font;
	p_style->m_color = p_color;
	p_style->m_position[0] = 0.5f;
	p_style->m_position[1] = 0.0f;
	p_style->m_clip[0] = 0.0f;
	p_style->m_clip[1] = 0.0f;
	p_style->m_clip[2] = 1.0f;
	p_style->m_clip[3] = 1.0f;
	p_style->m_animationFlags = 9;
	p_style->m_listId = 0;
	p_style->m_scale = p_scale;
	p_style->m_elapsed = p_elapsed;
	p_style->m_type = 0;
}

// Retail inline code (inside the inventory entry at 0x0040c460).
static inline void InitializeCreditsStyles(CreditsStyles* p_styles)
{
	BitmapFont* font = g_gameController.m_fontSet->m_fonts[3];
	InitializeCreditsStyle(&p_styles->m_title, font, 0xffff5a5a, 1.3f, 1.0f);
	InitializeCreditsStyle(&p_styles->m_name, font, 0xffc3c3ff, 1.0f, 1.0f);
	InitializeCreditsStyle(&p_styles->m_role, font, 0xffffa000, 1.2f, 0.0f);
}

// The 159 lines below are retail's, in order. Each comment gives the string's
// tag and its English text from "GAME DATA\TEXT\LEGO STRINGS.TXT" in
// GAMEDATA.GTC (the game shows the selected language's LEGO STRINGS file).
// Section titles and job titles start 0.1 below the line above; names follow
// directly. Retail expands the first 43 lines in place and calls
// CreditsLine::Create (0x0040e360) for the remaining 116.
// The developer, Attention to Detail (its title is the first line). Retail inline code (inside the inventory entry at 0x0040c460).
static CreditsLine* AddAttentionToDetailCredits(CreditsLine* p_line, const CreditsStyles* p_styles, LegoFloat p_start)
{
	p_line->Create(0x248, &p_styles->m_title, p_start, TRUE); // CRDH_ATD: ATTENTION TO DETAIL
	(++p_line)->Create(0x249, &p_styles->m_role, 0.1f, FALSE); // CRDH_LPROG: Lead Programmer
	(++p_line)->Create(0x21d, &p_styles->m_name, 0.0f, FALSE); // CRD_TIMS: Tim Swan
	(++p_line)->Create(0x24a, &p_styles->m_role, 0.1f, FALSE); // CRDH_PSPROG: Engine Programmer
	(++p_line)->Create(0x21c, &p_styles->m_name, 0.0f, FALSE); // CRD_STEVEB: Steve Bennett
	(++p_line)->Create(0x295, &p_styles->m_role, 0.1f, FALSE); // CRDHPCPROG: PC Renderer Programmer
	(++p_line)->Create(0x224, &p_styles->m_name, 0.0f, FALSE); // CRD_ROBB: Rob Baker
	(++p_line)->Create(0x24b, &p_styles->m_role, 0.1f, FALSE); // CRDH_PROG: Programmers
	(++p_line)->Create(0x220, &p_styles->m_name, 0.0f, FALSE); // CRD_NOD: Lyndon Sharp
	(++p_line)->Create(0x22c, &p_styles->m_name, 0.0f, FALSE); // CRD_JAY: Jay Bell
	(++p_line)->Create(0x223, &p_styles->m_name, 0.0f, FALSE); // CRD_DAVEC: David Christie
	(++p_line)->Create(0x21e, &p_styles->m_name, 0.0f, FALSE); // CRD_OLIVIER: Olivier Renault
	(++p_line)->Create(0x21f, &p_styles->m_name, 0.0f, FALSE); // CRD_GEOFFB: Geoff Browitt
	(++p_line)->Create(0x225, &p_styles->m_name, 0.0f, FALSE); // CRD_GLENW: Glen Watts
	(++p_line)->Create(0x24e, &p_styles->m_role, 0.1f, FALSE); // CRDH_SDPROG: Sound And Installer
	(++p_line)->Create(0x22d, &p_styles->m_name, 0.0f, FALSE); // CRD_JON: Jon Brightwell
	(++p_line)->Create(0x24f, &p_styles->m_role, 0.1f, FALSE); // CRDH_DES: Designers
	(++p_line)->Create(0x221, &p_styles->m_name, 0.0f, FALSE); // CRD_MIKEM: Mike McCurdy
	(++p_line)->Create(0x222, &p_styles->m_name, 0.0f, FALSE); // CRD_NEILW: Neil Wigfield
	(++p_line)->Create(0x250, &p_styles->m_role, 0.1f, FALSE); // CRDH_LARTS: Lead Artist
	(++p_line)->Create(0x22a, &p_styles->m_name, 0.0f, FALSE); // CRD_CHADP: Richard Priest
	(++p_line)->Create(0x251, &p_styles->m_role, 0.1f, FALSE); // CRDH_ARTS: Artists
	(++p_line)->Create(0x229, &p_styles->m_name, 0.0f, FALSE); // CRD_ROBJ: Rob James
	(++p_line)->Create(0x22b, &p_styles->m_name, 0.0f, FALSE); // CRD_TONE: Tony Heap
	(++p_line)->Create(0x228, &p_styles->m_name, 0.0f, FALSE); // CRD_JIMMY: Jimmy O'Ready
	(++p_line)->Create(0x226, &p_styles->m_name, 0.0f, FALSE); // CRD_OKSE: Chris Oxenbury
	(++p_line)->Create(0x330, &p_styles->m_name, 0.0f, FALSE); // CRD_JOHNDUN: John Dunn
	(++p_line)->Create(0x3a9, &p_styles->m_name, 0.0f, FALSE); // CRD_MATTALD: Matt Aldrich
	(++p_line)->Create(0x252, &p_styles->m_role, 0.1f, FALSE); // CRDH_2DARTS: 2D artist
	(++p_line)->Create(0x227, &p_styles->m_name, 0.0f, FALSE); // CRD_BENB: Ben Blethyn
	(++p_line)->Create(0x253, &p_styles->m_role, 0.1f, FALSE); // CRDH_ANIM: Animation
	(++p_line)->Create(0x26e, &p_styles->m_name, 0.0f, FALSE); // CRD_ALANP: Alan Paul
	(++p_line)->Create(0x293, &p_styles->m_name, 0.0f, FALSE); // CRD_BENB2: Ben Blethyn
	(++p_line)->Create(0x254, &p_styles->m_role, 0.1f, FALSE); // CRDH_JPFMV: Jump Point FMV
	(++p_line)->Create(0x331, &p_styles->m_name, 0.0f, FALSE); // CRD_JOHNDU2: John Dunn
	(++p_line)->Create(0x255, &p_styles->m_role, 0.1f, FALSE); // CRDH_INTFMV: Intro FMV
	(++p_line)->Create(0x26f, &p_styles->m_name, 0.0f, FALSE); // CRD_ROBD: Rob Dorney - Artworld UK Ltd.
	(++p_line)->Create(0x256, &p_styles->m_role, 0.1f, FALSE); // CRDH_SNDFX: Sound FX
	(++p_line)->Create(0x332, &p_styles->m_name, 0.0f, FALSE); // CRD_JOHNDAV: John Davies
	(++p_line)->Create(0x25a, &p_styles->m_role, 0.1f, FALSE); // CRDH_PROD: Producer
	(++p_line)->Create(0x22e, &p_styles->m_name, 0.0f, FALSE); // CRD_STU: Stu Tilley
	(++p_line)->Create(0x25b, &p_styles->m_role, 0.1f, FALSE); // CRDH_ASPROD: Assistant Producer
	(++p_line)->Create(0x22f, &p_styles->m_name, 0.0f, FALSE); // CRD_GAV: Gavin Cooper
	(++p_line)->Create(0x25c, &p_styles->m_role, 0.1f, FALSE); // CRDH_MAND: Managing Director
	(++p_line)->Create(0x274, &p_styles->m_name, 0.0f, FALSE); // CRD_CHRISG: Chris Gibbs
	return p_line;
}

// Kaboom. Retail inline code (inside the inventory entry at 0x0040c460).
static inline CreditsLine* AddKaboomCredits(CreditsLine* p_line, const CreditsStyles* p_styles)
{
	(++p_line)->Create(0x374, &p_styles->m_title, 0.1f, FALSE); // CRDH_KABOOM: KABOOM
	(++p_line)->Create(0x25d, &p_styles->m_role, 0.1f, FALSE); // CRDH_TDIR: Technical Director
	(++p_line)->Create(0x275, &p_styles->m_name, 0.0f, FALSE); // CRD_FREDG: Fred Gill
	(++p_line)->Create(0x25e, &p_styles->m_role, 0.1f, FALSE); // CRDH_PR: PR Guru
	(++p_line)->Create(0x276, &p_styles->m_name, 0.0f, FALSE); // CRD_DENEL: Dene Landucci
	return p_line;
}

// Silicon Dreams (audio). Retail inline code (inside the inventory entry at 0x0040c460).
static CreditsLine* AddSiliconDreamsCredits(CreditsLine* p_line, const CreditsStyles* p_styles)
{
	(++p_line)->Create(0x373, &p_styles->m_title, 0.1f, FALSE); // CRDH_SILLY: SILICON DREAMS
	(++p_line)->Create(0x257, &p_styles->m_role, 0.1f, FALSE); // CRDH_AUDIO: Audio Manager / Musician
	(++p_line)->Create(0x271, &p_styles->m_name, 0.0f, FALSE); // CRD_JOHNH: John Hancock
	(++p_line)->Create(0x258, &p_styles->m_role, 0.1f, FALSE); // CRDH_LMUS: Lead Musician
	(++p_line)->Create(0x272, &p_styles->m_name, 0.0f, FALSE); // CRD_STAFFB: Stafford Bawler
	(++p_line)->Create(0x259, &p_styles->m_role, 0.1f, FALSE); // CRDH_MUS: Musician
	(++p_line)->Create(0x273, &p_styles->m_name, 0.0f, FALSE); // CRD_STEVEM: Steve Maloney
	return p_line;
}

// LEGO product development. Retail inline code (inside the inventory entry at 0x0040c460).
static CreditsLine* AddLegoDevelopmentCredits(CreditsLine* p_line, const CreditsStyles* p_styles)
{
	(++p_line)->Create(0x25f, &p_styles->m_title, 0.1f, FALSE); // CRDH_LEGO: LEGO PRODUCT  DEVELOPMENT
	(++p_line)->Create(0x267, &p_styles->m_role, 0.1f, FALSE); // CRDH_WWMD: Worldwide Managing Director
	(++p_line)->Create(0x27f, &p_styles->m_name, 0.0f, FALSE); // CRD_MARKL: Mark Livingstone
	(++p_line)->Create(0x3b7, &p_styles->m_role, 0.1f, FALSE); // CRDH_SENPRO: Senior Producer
	(++p_line)->Create(0x3b8, &p_styles->m_name, 0.0f, FALSE); // CRD_ALEXCAM: Alex Camilleri
	(++p_line)->Create(0x32e, &p_styles->m_role, 0.1f, FALSE); // CRDH_PROD2: Producer
	(++p_line)->Create(0x277, &p_styles->m_name, 0.0f, FALSE); // CRD_DAVIDW: David Williams
	(++p_line)->Create(0x32f, &p_styles->m_role, 0.1f, FALSE); // CRDH_ASPRO2: Assistant Producer
	(++p_line)->Create(0x27b, &p_styles->m_name, 0.0f, FALSE); // CRD_WAYNEG: Wayne Gardner
	(++p_line)->Create(0x278, &p_styles->m_name, 0.0f, FALSE); // CRD_GARYS: Gary Simmons
	return p_line;
}

// LEGO QA. Retail inline code (inside the inventory entry at 0x0040c460).
static CreditsLine* AddLegoQaCredits(CreditsLine* p_line, const CreditsStyles* p_styles)
{
	(++p_line)->Create(0x262, &p_styles->m_title, 0.1f, FALSE); // CRDH_LEGOQA: LEGO QA
	(++p_line)->Create(0x263, &p_styles->m_role, 0.1f, FALSE); // CRDH_GHEAD: Head Of Software Operations
	(++p_line)->Create(0x279, &p_styles->m_name, 0.0f, FALSE); // CRD_KEVINT: Kevin Turner
	(++p_line)->Create(0x264, &p_styles->m_role, 0.1f, FALSE); // CRDH_GLEAD: Group Lead
	(++p_line)->Create(0x27a, &p_styles->m_name, 0.0f, FALSE); // CRD_NICOLAS: Nicolas Doucet
	(++p_line)->Create(0x3ad, &p_styles->m_name, 0.0f, FALSE); // CRD_NICKBOD: Nick Bodenham
	(++p_line)->Create(0x3ba, &p_styles->m_role, 0.1f, FALSE); // CRD_TGLEAD: Technical Group Lead
	(++p_line)->Create(0x380, &p_styles->m_name, 0.0f, FALSE); // CRD_ANDREWD: Andrew Donnelly
	(++p_line)->Create(0x265, &p_styles->m_role, 0.1f, FALSE); // CRDH_LTESTS: Lead Tester
	(++p_line)->Create(0x27d, &p_styles->m_name, 0.0f, FALSE); // CRD_NEILD: Neil Delderfield
	(++p_line)->Create(0x381, &p_styles->m_name, 0.0f, FALSE); // CRD_STEPHM: Stephen Manners
	(++p_line)->Create(0x382, &p_styles->m_name, 0.0f, FALSE); // CRD_WARRENL: Warren Leigh
	(++p_line)->Create(0x3ae, &p_styles->m_name, 0.0f, FALSE); // CRD_DAVIDLA: David Lane
	(++p_line)->Create(0x3af, &p_styles->m_name, 0.0f, FALSE); // CRD_GARYMEL: Gary Mellish
	(++p_line)->Create(0x266, &p_styles->m_role, 0.1f, FALSE); // CRDH_TESTS: Testers
	(++p_line)->Create(0x3b9, &p_styles->m_name, 0.0f, FALSE); // CRD_DWAYNEB: Dwayne Buck
	(++p_line)->Create(0x27c, &p_styles->m_name, 0.0f, FALSE); // CRD_MATM: Matthew Marriner
	(++p_line)->Create(0x27e, &p_styles->m_name, 0.0f, FALSE); // CRD_MARKW: Mark Ward
	(++p_line)->Create(0x383, &p_styles->m_name, 0.0f, FALSE); // CRD_KARLF: Karl Fentiman
	(++p_line)->Create(0x384, &p_styles->m_name, 0.0f, FALSE); // CRD_KIERONC: Kieron Clarke
	(++p_line)->Create(0x385, &p_styles->m_name, 0.0f, FALSE); // CRD_EDDIEH: Eddie Hayden
	(++p_line)->Create(0x386, &p_styles->m_name, 0.0f, FALSE); // CRD_SALAMI: Daley Salami
	(++p_line)->Create(0x387, &p_styles->m_name, 0.0f, FALSE); // CRD_ALEXS: Alex Shepherd
	(++p_line)->Create(0x3b0, &p_styles->m_name, 0.0f, FALSE); // CRD_JONHUGH: Jon Hughes
	(++p_line)->Create(0x3b1, &p_styles->m_name, 0.0f, FALSE); // CRD_MATHEWI: Matthew Ibbs
	(++p_line)->Create(0x3b2, &p_styles->m_name, 0.0f, FALSE); // CRD_SEVANBA: Sevan Baghesian
	(++p_line)->Create(0x3b3, &p_styles->m_name, 0.0f, FALSE); // CRD_HUGOHIR: Hugo Hirsh
	(++p_line)->Create(0x3b4, &p_styles->m_name, 0.0f, FALSE); // CRD_WAYNEMA: Wayne Malcom Maddison
	(++p_line)->Create(0x388, &p_styles->m_role, 0.1f, FALSE); // CRDH_TECHS: Technician
	(++p_line)->Create(0x389, &p_styles->m_name, 0.0f, FALSE); // CRD_JAMESD: James Dobbs
	(++p_line)->Create(0x3ab, &p_styles->m_name, 0.0f, FALSE); // CRD_JASONRE: Jason-Reast Jones
	(++p_line)->Create(0x3ac, &p_styles->m_name, 0.0f, FALSE); // CRD_ALEXMUN: Alex Mundy
	(++p_line)->Create(0x38a, &p_styles->m_role, 0.1f, FALSE); // CRDH_CODESP: Code Supervisor
	(++p_line)->Create(0x38b, &p_styles->m_name, 0.0f, FALSE); // CRD_DESMOND: Desmond Gayle
	(++p_line)->Create(0x38c, &p_styles->m_name, 0.0f, FALSE); // CRD_THANKS5: Thanks also to the rest of QA
	(++p_line)->Create(0x38d, &p_styles->m_name, 0.0f, FALSE); // CRD_THANKS6: for their valuable input
	(++p_line)->Create(0x38e, &p_styles->m_name, 0.0f, FALSE); // CRD_THANKS7 (empty)
	return p_line;
}

// LEGO localisation. Retail inline code (inside the inventory entry at 0x0040c460).
static CreditsLine* AddLegoLocalisationCredits(CreditsLine* p_line, const CreditsStyles* p_styles)
{
	(++p_line)->Create(0x268, &p_styles->m_title, 0.1f, FALSE); // CRDH_LOC: LEGO LOCALISATION
	(++p_line)->Create(0x37e, &p_styles->m_role, 0.1f, FALSE); // CRDH_LOCMAN: Localisation Manager
	(++p_line)->Create(0x280, &p_styles->m_name, 0.0f, FALSE); // CRD_ISABM: Isabelle Martin
	(++p_line)->Create(0x37f, &p_styles->m_role, 0.1f, FALSE); // CRDH_LOCTM: Localisation Test Manager
	(++p_line)->Create(0x341, &p_styles->m_name, 0.0f, FALSE); // CRD_NEILM: Neil McKenna
	(++p_line)->Create(0x376, &p_styles->m_role, 0.1f, FALSE); // CRDH_LOCCO: Localisation Co-ordinator
	(++p_line)->Create(0x281, &p_styles->m_name, 0.0f, FALSE); // CRD_GARYM: Garry Mullett
	(++p_line)->Create(0x3b5, &p_styles->m_name, 0.0f, FALSE); // CRD_EMMASUS: Emma Susan Timms
	(++p_line)->Create(0x342, &p_styles->m_role, 0.1f, FALSE); // CRDH_LOCTST: Localisation Testers
	(++p_line)->Create(0x343, &p_styles->m_name, 0.0f, FALSE); // CRD_FRITZE: Fritz Ehlers
	(++p_line)->Create(0x344, &p_styles->m_name, 0.0f, FALSE); // CRD_NOAMH: Noam Halby
	(++p_line)->Create(0x345, &p_styles->m_name, 0.0f, FALSE); // CRD_PASCO: Pasquale Stacchiotti
	(++p_line)->Create(0x346, &p_styles->m_name, 0.0f, FALSE); // CRD_HICHAM: Hicham Rakim
	(++p_line)->Create(0x3a6, &p_styles->m_name, 0.0f, FALSE); // CRD_CONRADD: Conrad Dorado
	return p_line;
}

// LEGO logistics. Retail inline code (inside the inventory entry at 0x0040c460).
static inline CreditsLine* AddLegoLogisticsCredits(CreditsLine* p_line, const CreditsStyles* p_styles)
{
	(++p_line)->Create(0x269, &p_styles->m_title, 0.1f, FALSE); // CRDH_LOGICS: LEGO LOGISTICS
	(++p_line)->Create(0x377, &p_styles->m_role, 0.1f, FALSE); // CRDH_HLOG: Head of Logistics
	(++p_line)->Create(0x282, &p_styles->m_name, 0.0f, FALSE); // CRD_NICA: Nic Ashford
	(++p_line)->Create(0x378, &p_styles->m_role, 0.1f, FALSE); // CRDH_LOGCTL: Logistics Controller
	(++p_line)->Create(0x283, &p_styles->m_name, 0.0f, FALSE); // CRD_ROBBOY: Robert Boyle
	return p_line;
}

// LEGO international marketing. Retail inline code (inside the inventory entry at 0x0040c460).
static CreditsLine* AddLegoMarketingCredits(CreditsLine* p_line, const CreditsStyles* p_styles)
{
	(++p_line)->Create(0x26a, &p_styles->m_title, 0.1f, FALSE); // CRDH_INTMK: LEGO INTERNATIONAL MARKETING
	(++p_line)->Create(0x379, &p_styles->m_role, 0.1f, FALSE); // CRDH_MARKM: Marketing Manager
	(++p_line)->Create(0x284, &p_styles->m_name, 0.0f, FALSE); // CRD_SARAHR: Sarah Radford
	(++p_line)->Create(0x37a, &p_styles->m_role, 0.1f, FALSE); // CRDH_PRODM1: Product Manager
	(++p_line)->Create(0x285, &p_styles->m_name, 0.0f, FALSE); // CRD_MARTINW: Martin Williams
	(++p_line)->Create(0x37b, &p_styles->m_role, 0.1f, FALSE); // CRDH_PRODM2: Production Manager
	(++p_line)->Create(0x286, &p_styles->m_name, 0.0f, FALSE); // CRD_MARYJ: Mary Jane Brett
	(++p_line)->Create(0x37c, &p_styles->m_role, 0.1f, FALSE); // CRDH_MARKRM: Market Research Manager
	(++p_line)->Create(0x287, &p_styles->m_name, 0.0f, FALSE); // CRD_TIMP: Tim Price
	(++p_line)->Create(0x3a0, &p_styles->m_role, 0.1f, FALSE); // CRDH_MARKAS: Marketing Assistant
	(++p_line)->Create(0x3a1, &p_styles->m_name, 0.0f, FALSE); // CRD_NICOLA: Nicola Sunshine
	return p_line;
}

// LEGO international sales. Retail inline code (inside the inventory entry at 0x0040c460).
static inline CreditsLine* AddLegoSalesCredits(CreditsLine* p_line, const CreditsStyles* p_styles)
{
	(++p_line)->Create(0x26b, &p_styles->m_title, 0.1f, FALSE); // CRDH_INTSAL: LEGO INTERNATIONAL SALES
	(++p_line)->Create(0x37d, &p_styles->m_role, 0.1f, FALSE); // CRDH_GLOSAL: Global Sales Director
	(++p_line)->Create(0x291, &p_styles->m_name, 0.0f, FALSE); // CRD_LEAHK: Leah Kalboussi
	(++p_line)->Create(0x3a4, &p_styles->m_role, 0.1f, FALSE); // CRDH_GLOBVP: Global VP of Lego Software
	(++p_line)->Create(0x3a5, &p_styles->m_name, 0.0f, FALSE); // CRD_TOMSTON: Tom Stone
	return p_line;
}

// Additional thanks. Retail inline code (inside the inventory entry at 0x0040c460).
static CreditsLine* AddAdditionalThanksCredits(CreditsLine* p_line, const CreditsStyles* p_styles)
{
	(++p_line)->Create(0x26c, &p_styles->m_title, 0.1f, FALSE); // CRDH_ADDTHK: ADDITIONAL THANKS
	(++p_line)->Create(0x28f, &p_styles->m_name, 0.0f, FALSE); // CRD_THANKS1: Special thanks go to all the children who
	(++p_line)->Create(0x290, &p_styles->m_name, 0.0f, FALSE); // CRD_THANKS2: gave their valuable input throughout
	(++p_line)->Create(0x339, &p_styles->m_name, 0.0f, FALSE); // CRD_THANKS3: the development of this title.
	(++p_line)->Create(0x38f, &p_styles->m_name, 0.0f, FALSE); // CRD_THANKS4 (empty)
	(++p_line)->Create(0x288, &p_styles->m_name, 0.0f, FALSE); // CRD_MARKP: Mark Parry
	(++p_line)->Create(0x289, &p_styles->m_name, 0.0f, FALSE); // CRD_PETEL: Pete Long
	(++p_line)->Create(0x28a, &p_styles->m_name, 0.0f, FALSE); // CRD_MATTR: Matt Ryder
	(++p_line)->Create(0x28b, &p_styles->m_name, 0.0f, FALSE); // CRD_GRAEMEW: Graeme Wilson
	(++p_line)->Create(0x28c, &p_styles->m_name, 0.0f, FALSE); // CRD_SOREN: Soren
	(++p_line)->Create(0x28d, &p_styles->m_name, 0.0f, FALSE); // CRD_MORAT: Morat
	(++p_line)->Create(0x28e, &p_styles->m_name, 0.0f, FALSE); // CRD_NICKC: Nick Clarke
	(++p_line)->Create(0x33a, &p_styles->m_name, 0.0f, FALSE); // CRD_GILLIAN: Gillian Rourke
	(++p_line)->Create(0x3a7, &p_styles->m_name, 0.0f, FALSE); // CRD_DAVIDMA: David Maltby
	(++p_line)->Create(0x3a8, &p_styles->m_name, 0.0f, FALSE); // CRD_POCKETS: Pocket Studios
	return p_line;
}

// Two empty lines, then the fictional-work disclaimer. Retail inline code (inside the inventory entry at 0x0040c460).
static inline CreditsLine* AddDisclaimerCredits(CreditsLine* p_line, const CreditsStyles* p_styles)
{
	(++p_line)->Create(0x3c0, &p_styles->m_name, 0.0f, FALSE); // CRD_DISC4 (empty)
	(++p_line)->Create(0x3c1, &p_styles->m_name, 0.0f, FALSE); // CRD_DISC5 (empty)
	(++p_line)->Create(0x3bd, &p_styles->m_name, 0.0f, FALSE); // CRD_DISC1: This is a fictional work. Any similarity to an
	(++p_line)->Create(0x3be, &p_styles->m_name, 0.0f, FALSE); // CRD_DISC2: actual person(s) or name(s), either real or imagined,
	(++p_line)->Create(0x3bf, &p_styles->m_name, 0.0f, FALSE); // CRD_DISC3: is completely unintentional and coincidental.
	return p_line;
}

// Builds the credits roll (PS2 name not mapped): 159 hidden text lines one
// under the other, starting 0.55 below the top, and a scroll step that moves
// the last line half a screen above its starting point in 120 seconds. The
// race manager's state 12 then moves the whole roll one screen down, and the
// game controller scrolls it up while the race is replayed. Called with the
// roll in ECX.
// PS2 cCredits::InitText.
// STUB: LEGORACERS2 0x0040c460
void __fastcall CreditsInitText(void* p_credits, void*)
{
	RaceCreditsRoll* credits = (RaceCreditsRoll*) p_credits;
	credits->m_visibleTop[0] = 0.0f;
	credits->m_visibleTop[1] = 0.0f;
	credits->m_visibleBottom[0] = 1.0f;
	credits->m_visibleBottom[1] = 1.0f;
	credits->m_start = 0.55f;
	CreditsStyles styles;
	InitializeCreditsStyles(&styles);

	CreditsLine* line = AddAttentionToDetailCredits(credits->m_lines, &styles, credits->m_start);
	line = AddKaboomCredits(line, &styles);
	line = AddSiliconDreamsCredits(line, &styles);
	line = AddLegoDevelopmentCredits(line, &styles);
	line = AddLegoQaCredits(line, &styles);
	line = AddLegoLocalisationCredits(line, &styles);
	line = AddLegoLogisticsCredits(line, &styles);
	line = AddLegoMarketingCredits(line, &styles);
	line = AddLegoSalesCredits(line, &styles);
	line = AddAdditionalThanksCredits(line, &styles);
	line = AddDisclaimerCredits(line, &styles);

	// Retail checks only after writing every line.
	credits->m_count = (line + 1) - credits->m_lines;
	if (credits->m_count > 180) {
		ReportFatalError("Too Many Strings in credits.");
	}
	LegoFloat frameRate = (LegoFloat) (LegoS32) g_simulationFrameRate;
	LegoFloat distance = credits->m_lines[credits->m_count - 1].GetBottom() + 0.5f;
	credits->m_scrollStep = -(distance / (frameRate * 120.0f));
}

// Creates the line's text record for string p_string in p_style, hidden,
// p_gap below the line before it (or below the style's position for the
// first line) and shrunk to fit 0.9 of the screen width.
// STUB: LEGORACERS2 0x0040e360
void CreditsLine::Create(LegoS32 p_string, const CreditsTextStyle* p_style, LegoFloat p_gap, LegoBool32 p_first)
{
	LegoFloat position[2];
	position[0] = p_style->m_position[0];
	position[1] = p_style->m_position[1];
	position[1] = (p_first == FALSE ? this[-1].GetBottom() : position[1]) + p_gap;
	m_record = g_globalOverlayManager.AllocateRecord((const LegoU32*) p_style, p_string);
	FitWidth();
	m_record->InitializeTextByIndex(p_string, 9, 0.0f);
	if (m_record != NULL) {
		m_record->SetSelectionGridTextVisible(0);
		m_record->SetPosition(position, (LegoU32) -1);
	}
}

// The bottom of the line's text (0 without a record).
// FUNCTION: LEGORACERS2 0x0040e430
LegoFloat CreditsLine::GetBottom()
{
	if (m_record == NULL) {
		return 0.0f;
	}
	return m_record->GetLineHeight() + m_record->m_positionY;
}

// Scales a line wider than 0.9 of the screen down to 0.9.
// FUNCTION: LEGORACERS2 0x0040e450
void CreditsLine::FitWidth()
{
	if (m_record != NULL) {
		LegoFloat width = m_record->m_measuredWidth;
		if (width > 0.9f) {
			m_record->SetScale(m_record->GetEffectiveScale() / width * 0.9f);
		}
	}
}
// Story mode, after the results: if the best player's average lap is faster
// than the computer racers' average fastest lap the game gets 3% harder; if
// slower than their average slowest lap, 3% easier.
// STUB: LEGORACERS2 0x0040e490
void RaceManager::AdjustStoryDifficulty()
{
	LegoFloat fastest;
	LegoFloat slowest;
	GameControllerSession* session = g_gameControllerSession;
	LegoFloat fastestTotal = 0.0f;
	LegoFloat slowestTotal = 0.0f;
	LegoS32 count = (LegoS32) session->m_unk0x18;
	LegoS32 lap;
	LegoS32 computers = 0;
	LegoFloat bestRace = 1e11f;
	LegoS32 index = 0;
	LegoS32 best = -1;
	if (index < count) {
		do {
			LapTimer* timer = ((RaceRacer*) session->m_unk0x28[index])->m_progress->m_timer;
			if (GetSessionPlayerKind(session, index) == 1) {
				if (timer->m_raceFraction + timer->m_raceSeconds < bestRace) {
					best = index;
					bestRace = timer->m_raceFraction + timer->m_raceSeconds;
				}
			}
			else {
				slowest = 0.0f;
				fastest = 1e11f;
				if (timer->m_lapTimeCount > 0) {
					++computers;
					lap = 0;
					while (lap < timer->m_lapTimeCount) {
						if (timer->m_lapTimes[lap] > slowest) {
							slowest = timer->m_lapTimes[lap];
						}
						if (fastest > timer->m_lapTimes[lap]) {
							fastest = timer->m_lapTimes[lap];
						}
						lap += 1;
					}
					slowestTotal += slowest;
					fastestTotal += fastest;
				}
			}
			++index;
		} while (count > index);
	}
	if (computers == 0) {
		return;
	}
	LapTimer* player = ((RaceRacer*) session->m_unk0x28[best])->m_progress->m_timer;
	LegoS32 laps = player->m_lapTimeCount;
	if (laps == 0) {
		return;
	}
	LegoFloat divisor = (LegoFloat) computers;
	LegoFloat fastestAverage = fastestTotal / divisor;
	LegoFloat sum = 0.0f;
	LegoFloat slowestAverage = slowestTotal / divisor;
	LegoS32 playerLap = 0;
	while (laps > playerLap) {
		sum += player->m_lapTimes[playerLap];
		++playerLap;
	}
	LegoFloat average = sum / (LegoFloat) laps;
	LegoFloat change = 0.0f;
	if (average < fastestAverage) {
		change = 0.03f;
	}
	else if (average > slowestAverage) {
		change = -0.03f;
	}
	g_gameController.m_unk0x8c->m_current.m_unk0x1e28 += change;
}

// When the session's catch-up rule is on, each racer's speed scale is 1.1
// plus 0.8 times its distance (in laps, clamped to a quarter) behind the
// midpoint between the leader and the last racer.
// STUB: LEGORACERS2 0x0040e640
void RaceManager::UpdateCatchUp()
{
	GameControllerSession* session = g_gameControllerSession;
	if (session->m_unk0x24 == 0) {
		return;
	}
	LegoFloat highest = -1.0f;
	LegoFloat lowest = 99999.9f;
	LegoS32 count = (LegoS32) session->m_unk0x18;
	LegoS32 index;
	for (index = 0; index < count; index++) {
		CheckPointRacer* progress = ((RaceRacer*) session->m_unk0x28[index])->m_progress;
		LegoFloat position = (LegoFloat) progress->m_lap + progress->m_progress;
		if (position > highest) {
			highest = position;
		}
		if (position < lowest) {
			lowest = position;
		}
	}
	LegoFloat middle = (lowest + highest) * 0.5f;
	LegoS32 racer;
	for (racer = 0; racer < (LegoS32) g_gameControllerSession->m_unk0x18; racer++) {
		RaceRacer* object = (RaceRacer*) g_gameControllerSession->m_unk0x28[racer];
		CheckPointRacer* progress = object->m_progress;
		LegoFloat behind = middle - ((LegoFloat) progress->m_lap + progress->m_progress);
		if (behind < -0.25f) {
			behind = -0.25f;
		}
		else if (behind > 0.25f) {
			behind = 0.25f;
		}
		object->m_catchUp = behind * 0.8f + 1.1f;
	}
}

// PS2 RaceManager::EndRace: clears the credits, resets the checkpoints, the
// countdown, the racers and the weapons, and optionally unloads the track.
// STUB: LEGORACERS2 0x0040e730
void RaceManager::EndRace(LegoU32 p_destroyTrack)
{
	RaceCreditsRoll* credits = (RaceCreditsRoll*) g_gameController.m_unk0xd8;
	if (credits != NULL && credits->m_active != 0) {
		LegoS32 line;
		for (line = 0; line < credits->m_count; line++) {
			credits->m_lines[line].m_record->Release();
		}
		credits->m_active = 0;
		credits->m_count = 0;
	}
	GetGameRandomState()->m_unk0x48 = 0;
	DecompThiscallFunctionVoid(&ResetFoyerSceneStateObjects, (GameObject*) g_gameController.m_unk0x88);
	m_checkPoints->Restart();
	DecompThiscallFunctionVoid(&ResetStartOfRace, m_startOfRace);
	if (g_gameControllerSession->m_unk0x00 == 2) {
		DecompThiscallVoid(&g_controllerRecordingService->m_vtable->m_clearOrSetMode, g_controllerRecordingService, 0);
	}
	LegoS32 index;
	for (index = 0; index < GetRaceRacerCount(); index++) {
		RaceRacer* racer = GetRaceRacer(index);
		DecompThiscallVoid(&((const RaceRacerDispatch*) racer->m_vtable)->m_enterCar, racer);
		DecompThiscallFunctionVoid(&ApplyFoyerSceneStateMode, GetRaceRacer(index), 1);
	}
	m_state = 10;
	((WeaponsManager*) g_gameController.m_weaponsManager)->DeactivateAllWeapons();
	GameObject* effects = g_gameController.m_effectsManager;
	DecompThiscallVoid(&effects->m_vtable->m_initialize, effects);
	if (p_destroyTrack != 0) {
		g_gameController.DestroyTrack();
	}
	DecompThiscallFunctionVoid(&StopControllerCdTrack, &g_gameController);
}

// PS2 RaceManager::RestartRace. p_replay replays the recorded controls.
// FUNCTION: LEGORACERS2 0x0040e830
void __fastcall RestartSecondaryRace(void* p_race, void*, LegoU32 p_replay)
{
	RaceManager* race = (RaceManager*) p_race;
	race->m_replay = p_replay;
	race->EndRace(0);
	AudioService* audio = GetAudioService(TRUE);
	DecompThiscallVoid(&audio->m_vtable->m_unk0x50, audio, 2);
	race->m_state = g_gameController.m_unk0x8c->m_current.IsCreditsDue() ? 12 : 0;
}

// PS2 RaceManager::NextRace (the network host's "next race"): takes the lap
// count unless it is -1; the same mode and track only restart the race,
// otherwise the race ends, the track is unloaded and the game controller
// goes back to state 2 to load the new one.
// FUNCTION: LEGORACERS2 0x0040e870
void __fastcall StartSecondarySessionRace(void* p_race, void*, LegoU32 p_mode, LegoU32 p_track, LegoU32 p_laps)
{
	if (p_laps != 0xffffffff) {
		g_gameControllerSession->m_unk0x14 = p_laps;
	}
	if ((LegoS32) p_mode == g_gameControllerSession->m_selectedMode &&
		(LegoS32) p_track == g_gameControllerSession->m_track) {
		DecompThiscallFunctionVoid(&RestartSecondaryRace, p_race, 0);
		return;
	}
	((RaceManager*) p_race)->EndRace(1);
	g_gameControllerSession->m_selectedMode = p_mode;
	g_gameControllerSession->m_track = p_track;
	g_gameController.m_requestedState = p_mode;
	g_gameController.m_state = 2;
	g_gameController.m_stateStarted = 0;
}

// PS2 RaceManager::QuitRace: ends the race, unloads the track and returns
// the game controller to its menu state (2). In story mode, unless leaving
// from the results with p_continue set, the story moves on (mode 7) and the
// menu reopens at the selected world.
// STUB: LEGORACERS2 0x0040e8e0
void RaceManager::FinishSecondaryRace(LegoU32 p_continue)
{
	LegoBool32 results = m_state == 8;
	EndRace(1);
	GameControllerSession* session = g_gameControllerSession;
	if (session->m_mode == 6) {
		if (results && p_continue != 0) {
			g_gameController.m_state = 2;
			g_gameController.m_stateStarted = 0;
			return;
		}
		session->m_mode = 7;
		g_gameController.m_state = 2;
		g_gameController.m_stateStarted = 0;
		g_gameController.m_requestedState = g_gameControllerSession->m_selectedMode;
		return;
	}
	g_gameController.m_state = 2;
	g_gameController.m_stateStarted = 0;
}

// PS2 RaceManager::QuitRaceToBonus: a bonus vortex touched during a story
// race. Ends the race, unloads the track and reloads the selected world as
// bonus game p_bonus (session mode 4, track p_bonus + 1).
// FUNCTION: LEGORACERS2 0x0040e970
void RaceManager::QuitToBonusGame(LegoU32 p_bonus)
{
	EndRace(1);
	g_gameControllerSession->m_track = p_bonus + 1;
	g_gameControllerSession->m_mode = 4;
	LegoS32 world = g_gameControllerSession->m_selectedMode;
	g_gameController.m_state = 2;
	g_gameController.m_stateStarted = 0;
	g_gameController.m_requestedState = world;
}

// Story mode only: "standard_win" after an ordinary story race won by a
// player; "boss_win" / "boss_lose" after a boss race (world 0, or track 5).
// STUB: LEGORACERS2 0x0040e9c0
FoyerSceneResourceView* RaceManager::GetEndOfRaceScript(LegoU32 p_won)
{
	GameControllerSession* session = g_gameControllerSession;
	if (session->m_mode != 6) {
		return NULL;
	}
	if (session->m_selectedMode != 0 && session->m_track != 5) {
		if (p_won == 0) {
			return NULL;
		}
		return FindFoyerSceneResource("standard_win");
	}
	if (m_bossSceneAllowed == 0) {
		return NULL;
	}
	return FindFoyerSceneResource(p_won != 0 ? "boss_win" : "boss_lose");
}

// Whether the boss scene may play: always outside the story; in world 0 only
// until the track is completed; elsewhere not for a fifth track whose mode
// is already selected (world 4 excepted).
// FUNCTION: LEGORACERS2 0x0040ea20
LegoU32 RaceManager::IsBossSceneAllowed()
{
	GameControllerSession* session = g_gameControllerSession;
	StorySession* story = &g_gameController.m_unk0x8c->m_current;
	if (session->m_unk0x04 == 0) {
		return 1;
	}
	if (session->m_selectedMode == 0) {
		return IsFoyerTrackProgressSet((const LegoU32*) &story->m_unk0x1df4, NULL, 0, session->m_track) == 0;
	}
	if (session->m_track == 5 && DecompThiscallFunction(&IsFoyerModeSelected, story, session->m_selectedMode) != 0 &&
		g_gameControllerSession->m_selectedMode != 4) {
		return 0;
	}
	return 1;
}

// PS2 RaceManager::StopRacersAndWeapons.
// STUB: LEGORACERS2 0x0040ea80
void RaceManager::StopRacersAndWeapons()
{
	((WeaponsManager*) g_gameController.m_weaponsManager)->DeactivateAllWeapons();
	LegoS32 index;
	for (index = 0; index < GetRaceRacerCount(); index++) {
		RaceRacer* racer = GetRaceRacer(index);
		DecompThiscallVoid(&((const RaceRacerDispatch*) racer->m_vtable)->m_repair, racer);
		DecompThiscallFunctionVoid(&ApplyFoyerSceneStateMode, racer, 1);
		Vector3 zero;
		zero.m_x = 0.0f;
		zero.m_y = 0.0f;
		zero.m_z = 0.0f;
		DecompThiscallVoid(&((const RaceRacerDispatch*) racer->m_vtable)->m_setPosition, racer, &zero, 1);
	}
}

// PS2 RaceManager::SetCinematicsEnabled: the camera director's first
// viewport, and the second in a two-player session.
// FUNCTION: LEGORACERS2 0x0040eb00
void RaceManager::SetCinematicsEnabled(LegoU32 p_enabled)
{
	LegoU32 enabled = p_enabled != 0;
	void* director = GetControllerTaskManager();
	DecompThiscallFunctionVoid(&SetControllerTaskActionStatus, director, 0, enabled);
	if (g_gameControllerSession->m_unk0x00 == 1) {
		DecompThiscallFunctionVoid(&SetControllerTaskActionStatus, director, 1, enabled);
	}
}

// PS2 StartLightsManager::LoadStartSounds through the race manager; the game
// controller calls it while a race is loading.
// FUNCTION: LEGORACERS2 0x0040eb40
void RaceManager::LoadRaceStartSounds()
{
	((StartOfRace*) m_startOfRace)->m_startLights->LoadSounds();
}

// PS2 StartLightsManager::FreeSounds through the race manager.
// FUNCTION: LEGORACERS2 0x0040eb50
void RaceManager::StopRaceStartSounds()
{
	((StartOfRace*) m_startOfRace)->m_startLights->FreeSounds();
}

// The start lights' second base, slot 0: takes up to six records from the
// particle pool and clears the rest of the list.
// Retail 0x0040ed60 (inside the inventory entry at 0x0040ed50).
void __fastcall AllocateStartLightParticles(void* p_listener, void*)
{
	StartLightsManager* lights = GetStartLightsFromListener(p_listener);
	LegoS32 count = 0;
	EffectParticle** particle = lights->m_particles;
	for (; count < 6; count++, particle++) {
		if (*particle == NULL) {
			*particle = (EffectParticle*) g_foyerSceneCirclePool.AllocateRecord();
			if (*particle == NULL) {
				break;
			}
		}
	}
	lights->m_particleCount = count;
	for (; count < 6; count++) {
		lights->m_particles[count] = NULL;
	}
	lights->m_particlesPlaced = 0;
}

// Converts with the current FPU rounding mode, as retail does, and clamps to
// a colour byte.
static inline LegoU32 GetStartLightColorLevel(LegoFloat p_value)
{
	LegoS32 level;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld p_value
		fistp level
	}
#else
	level = RoundToNearestEvenInt(p_value);
#endif
	if ((level & 0x80000000) != 0) {
		return 0;
	}
	if ((LegoU32) level > 0xff) {
		return 0xff;
	}
	return (LegoU32) level;
}

// Slot +0x04: colours the particles of the lit lights by the fade, red for
// the three red steps (two particles each) and green for all six afterwards.
// STUB: LEGORACERS2 0x0040edb0
LegoU32 __fastcall UpdateStartLightParticles(void* p_listener, void*)
{
	StartLightsManager* lights = GetStartLightsFromListener(p_listener);
	if (lights->m_particleCount < 6) {
		return 1;
	}
	LegoU32 red = ScaleEffectColor(0xffff0000, GetStartLightColorLevel(lights->m_particleFade * 255.0f));
	LegoU32 green = ScaleEffectColor(0xff00ff00, GetStartLightColorLevel(lights->m_particleFade * 255.0f));
	EffectParticle** particles = lights->m_particles;
	switch (lights->m_owner->m_currentLight) {
	case 1:
		particles[0]->m_color = red;
		particles[1]->m_color = red;
		return 1;
	case 2:
		particles[2]->m_color = red;
		particles[3]->m_color = red;
		return 1;
	case 3:
		particles[4]->m_color = red;
		particles[5]->m_color = red;
		return 1;
	case 4:
	case 5:
	case 6:
		particles[0]->m_color = green;
		particles[1]->m_color = green;
		particles[2]->m_color = green;
		particles[3]->m_color = green;
		particles[4]->m_color = green;
		particles[5]->m_color = green;
		break;
	}
	return 1;
}

// Slot +0x08: once placed, queues the particles on the renderer's first
// sorted draw list (kind 4: the list calls slot +0x0c) when the first one is
// in front of the camera and within 10 units of every view plane.
// Retail 0x0040ef50 (inside the inventory entry at 0x0040edb0).
void __fastcall QueueStartLightParticles(void* p_listener, void*)
{
	StartLightsManager* lights = GetStartLightsFromListener(p_listener);
	if (lights->m_particlesPlaced != 1 || lights->m_particles[0] == NULL) {
		return;
	}
	const Vector3* position = &lights->m_particles[0]->m_position;
	LegoS32 sortKey = GetModelPointSortKey(g_displayRenderer, NULL, position);
	if (lights->m_particleCount != 6) {
		return;
	}
	if (!((LegoFloat) sortKey + 10.0f > 0.1f)) {
		return;
	}
	LegoU8* camera = (LegoU8*) g_unk0x00679ef0;
	LegoU8* end = *(LegoU8**) (camera + 0x300);
	for (LegoU8* normal = camera + 0x270; normal < end; normal += 0x0c) {
		const LegoFloat* direction = (const LegoFloat*) normal;
		const LegoFloat* point = (const LegoFloat*) (normal + 0x48);
		LegoFloat distance = (position->m_x - point[0]) * direction[0];
		distance += (position->m_y - point[1]) * direction[1];
		distance += (position->m_z - point[2]) * direction[2];
		if (!(distance > -10.0f)) {
			return;
		}
	}
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
	DecompThiscallVoid((const Insert*) queue->m_vtable, queue, 4, 0, (LegoU32) p_listener, sortKey);
}

// Slot +0x0c, called back by the draw list: the particles as one sprite
// batch between texture operations 5 and 6.
// Retail 0x0040f010 (inside the inventory entry at 0x0040edb0).
void __fastcall DrawStartLightParticles(void* p_listener, void*, LegoU32)
{
	StartLightsManager* lights = GetStartLightsFromListener(p_listener);
	EffectParticle** particle = lights->m_particles;
	if (*particle == NULL) {
		return;
	}
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 5);
	EffectParticle* first = *particle;
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(
		&renderer->m_beginSpriteBatch,
		g_displayRenderer,
		first->m_frame.m_texture,
		first->m_unk0x48,
		first->m_width,
		first->m_unk0x34
	);
	LegoS32 index;
	for (index = 0; index < lights->m_particleCount; index++, particle++) {
		if (*particle != NULL) {
			renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
			DecompThiscallVoid(&renderer->m_drawSpriteGeometry, g_displayRenderer, (RendererSpriteRecord*) *particle);
		}
	}
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 6);
}

// The start lights' second base, slot +0x10: returns the countdown particles
// to the particle pool.
// STUB: LEGORACERS2 0x0040f0a0
void __fastcall FreeStartLightParticles(void* p_listener, void*)
{
	StartLightsManager* lights = (StartLightsManager*) ((LegoU8*) p_listener - 0x5c);
	LegoS32 index;
	for (index = 0; index < lights->m_particleCount; index++) {
		g_foyerSceneCirclePool.FreeRecord(lights->m_particles[index]);
		lights->m_particles[index] = NULL;
	}
	lights->m_particleCount = 0;
}

// Places the particles in two rows of three pairs above and behind the start
// gate (higher and nearer on the fifth track of world 3) and gives them the
// flare texture, unlit.
// STUB: LEGORACERS2 0x0040f0e0
void __fastcall PlaceStartLightParticles(void* p_listener, void*)
{
	StartLightsManager* lights = GetStartLightsFromListener(p_listener);
	Vector3 base;
	base.m_x = 0.0f;
	base.m_y = 0.3f;
	base.m_z = -2.6f;
	LegoS32 texture = lights->m_owner->m_flareTexture;
	if (g_gameControllerSession->m_selectedMode == 3 && g_gameControllerSession->m_track == 5) {
		base.m_x = 0.0f;
		base.m_y = 2.4f;
		base.m_z = -1.3f;
	}
	GameObject* gate = lights->m_owner->m_startCheckPoint;
	Vector3 centre = *(const Vector3*) ((LegoU8*) gate + 0x168);
	PhysicalLifecycleState* body = (PhysicalLifecycleState*) gate->m_lifecycle0x54;
	Matrix3 rotation = *DecompThiscall(&body->GetTransformDispatch()->m_rotation, body);
	LegoS32 index;
	for (index = 0; index < lights->m_particleCount; index++) {
		Vector3 offset = base;
		if ((index & 1) != 0) {
			offset.m_y = base.m_y - 0.6f;
		}
		else {
			offset.m_y = base.m_y + 0.6f;
		}
		if (index < 2) {
			offset.m_x -= 2.0f;
		}
		if (index > 3) {
			offset.m_x += 2.0f;
		}
		offset.FUN_004a4e00(&rotation);
		offset.m_x = centre.m_x + offset.m_x;
		offset.m_y = centre.m_y + offset.m_y;
		offset.m_z = offset.m_z + centre.m_z;
		EffectParticle* particle = lights->m_particles[index];
		if (particle != NULL) {
			particle->m_color = 0;
			particle->m_position = offset;
			particle->m_width = 1.2f;
			particle->m_height = 1.2f;
			EffectSpriteFrame frame;
			frame.m_texture = texture;
			frame.m_uv[0][0] = 0.0f;
			frame.m_uv[0][1] = 1.0f;
			frame.m_uv[1][0] = 1.0f;
			frame.m_uv[1][1] = 0.0f;
			particle->m_frame = frame;
			particle->m_unk0x48 = 4;
			*(LegoFloat*) particle->m_unk0x44 = -0.001f;
		}
	}
	lights->m_particlesPlaced = 1;
}

// STUB: LEGORACERS2 0x0040f320
StartLightsManager::StartLightsManager(GameObjectTemplate* p_template)
	: GameObject(e_gameObjectClass9, p_template, NULL)
{
	m_startCheckPoint = NULL;
	m_particleCount = 0;
	m_unk0x7c = 0;
	m_particlesPlaced = 0;
	m_owner = this;
	m_listenerVtable = &g_startLightsListenerDispatch;
	for (LegoS32 index = 0; index < 6; index++) {
		m_particles[index] = NULL;
	}
	m_currentLight = -1;
	m_countSound = NULL;
	m_goSound = NULL;
	m_ready = 0;
	m_vtable = &g_startLightsManagerDispatch.m_base;
}

static void __fastcall DestructStartLightsManager(GameObject*, void*);

// FUNCTION: LEGORACERS2 0x0040f3a0
GameObject* __fastcall DestroyStartLightsManager(GameObject* p_object, void*, LegoU32 p_flags)
{
	DecompThiscallFunctionVoid(&DestructStartLightsManager, p_object);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// The destructor proper: restores the table and runs the base destructor.
// FUNCTION: LEGORACERS2 0x0040f3c0
static void __fastcall DestructStartLightsManager(GameObject* p_object, void*)
{
	p_object->m_vtable = &g_startLightsManagerDispatch.m_base;
	p_object->GameObject::~GameObject();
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
	lights->m_flares[0] = NULL;
	lights->m_flares[1] = NULL;
	lights->m_flares[2] = NULL;
	lights->m_flareBrightness = 1.0f;
}

// Destroys the start light and releases the flare texture. PS2
// StartLightsManager::ShutDownObject.
// PS2 cStartLightsManager::ShutDownObject.
// FUNCTION: LEGORACERS2 0x0040f790
void __fastcall StartLightsManagerShutDownObject(GameObject* p_object, void*)
{
	StartLightsManager* lights = (StartLightsManager*) p_object;
	lights->GameObject::Remove();
	GamePointLight* light = lights->m_light;
	if (light != NULL) {
		DecompThiscallVoid(&light->m_vtable->m_remove, light);
		light = lights->m_light;
		if (light != NULL) {
			DecompThiscall(&light->m_vtable->m_destroy, light, (LegoU32) 1);
		}
		lights->m_light = NULL;
	}
	g_displayRenderer->ReleaseTextureResourceReference(lights->m_flareTexture, 1);
}

// The countdown sounds take the usual in-game template, but are not
// positional (+0xd8 is 0 in retail's two templates): they are heard at full
// volume wherever the racer is, not from the start gate's position.
inline static AudioSourceTemplate MakeStartLightSoundTemplate(
	const CharBuffer24& p_ownerName,
	const CharBuffer24& p_sourceName,
	const CharBuffer128& p_path
)
{
	AudioSourceTemplate source = MakeAudioSourceTemplate(p_ownerName, p_sourceName, p_path);
	source.m_flags[1] = 0;
	return source;
}

// Registers the countdown sounds ("321" and "Go") once and keeps their
// source records. PS2 StartLightsManager::LoadStartSounds. Retail keeps the
// paths and templates as function-local statics (guard byte 0x0055e400).
// STUB: LEGORACERS2 0x0040f7e0
void StartLightsManager::LoadSounds()
{
	if (m_countSound != NULL || m_goSound != NULL) {
		return;
	}
	AudioService* audio = GetAudioService(1);
	CharBuffer24 countName("321");
	CharBuffer24 goName("Go");
	static CharBuffer128 countPath("Game Data\\sounds\\common\\321.vag");
	static CharBuffer128 goPath("Game Data\\sounds\\common\\Go.vag");
	static AudioSourceTemplate count = MakeStartLightSoundTemplate(m_first, countName, countPath);
	static AudioSourceTemplate go = MakeStartLightSoundTemplate(m_first, goName, goPath);
	DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &count, (LegoU32) this, 0);
	DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &go, (LegoU32) this, 0);
	m_countSound = DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) this, (LPCSTR) countName.m_data);
	m_goSound = DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) this, (LPCSTR) goName.m_data);
}

// Releases the two countdown sounds.
// FUNCTION: LEGORACERS2 0x0040fb70
void StartLightsManager::FreeSounds()
{
	AudioService* audio = GetAudioService(TRUE);
	if (m_goSound != NULL) {
		DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, m_goSound);
		m_goSound = NULL;
	}
	if (m_countSound != NULL) {
		DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, m_countSound);
		m_countSound = NULL;
	}
}

static inline GameObject* GetRaceStartCheckPoint(CheckPointSupervisor* p_checkPoints)
{
	return (GameObject*) p_checkPoints->GetCheckPoint(p_checkPoints->m_startCheckPoint);
}

// p_countdown 0 finds the three light materials of the start-line model and
// dims them. Otherwise places the start light above the start gate, starts
// the countdown (the first red light after 0.8 s) and places the particles.
// PS2 StartLightsManager::Begin.
// STUB: LEGORACERS2 0x0040fbc0
void StartLightsManager::Begin(LegoU32 p_countdown)
{
	if (p_countdown == 0) {
		m_flares[0] = (LegoU8*) g_displayRenderer->FindAuxiliaryResource("LIGHT1");
		m_flares[1] = (LegoU8*) g_displayRenderer->FindAuxiliaryResource("LIGHT2");
		m_flares[2] = (LegoU8*) g_displayRenderer->FindAuxiliaryResource("LIGHT3");
		LegoU8** flare = m_flares;
		for (LegoS32 count = 3; count != 0; count--, flare++) {
			RendererAuxiliaryResourceRecord* material = (RendererAuxiliaryResourceRecord*) *flare;
			if (material == NULL) {
				continue;
			}
			D3DCOLORVALUE black;
			black.r = 0.0f;
			black.g = 0.0f;
			black.b = 0.0f;
			black.a = 0.0f;
			*(D3DCOLORVALUE*) material->m_color0 = black;
			D3DCOLORVALUE none;
			none.r = 0.0f;
			none.g = 0.0f;
			none.b = 0.0f;
			none.a = 0.0f;
			*(D3DCOLORVALUE*) material->m_color1 = none;
			D3DCOLORVALUE dim;
			dim.r = 0.1f;
			dim.g = 0.1f;
			dim.b = 0.1f;
			dim.a = 0.0f;
			*(D3DCOLORVALUE*) material->m_scaledColor1 = dim;
		}
		return;
	}
	RaceManager* race = (RaceManager*) g_gameController.m_raceManager;
	m_startCheckPoint = GetRaceStartCheckPoint(race->m_checkPoints);
	PhysicalLifecycleState* body = (PhysicalLifecycleState*) m_startCheckPoint->m_lifecycle0x54;
	Matrix3 rotation = *DecompThiscall(&body->GetTransformDispatch()->m_rotation, body);
	Vector3 offset;
	offset.m_x = 0.0f;
	offset.m_y = 0.1f;
	offset.m_z = -2.0f;
	offset.FUN_004a4e00(&rotation);
	const Vector3* centre = (const Vector3*) ((LegoU8*) m_startCheckPoint + 0x168);
	offset.m_x = offset.m_x + centre->m_x;
	offset.m_y = offset.m_y + centre->m_y;
	offset.m_z = offset.m_z + centre->m_z;
	m_light->m_position = offset;
	m_light->UpdateRendererLight();
	m_currentLight = 0;
	m_lightTimer = 0.8f;
	DecompThiscallVoid(&m_listenerVtable->m_allocateParticles, &m_listenerVtable);
	DecompThiscallFunctionVoid(&PlaceStartLightParticles, &m_listenerVtable);
}

// Plays a countdown sound from the start.
static inline void PlayStartLightSound(AudioSourceRecord* p_sound)
{
	if (p_sound != NULL) {
		DecompThiscallVoid(&p_sound->m_vtable->m_resetPlaybackState, p_sound);
	}
}

// Slot +0x18; the argument is the frame time in seconds. Steps the lights
// every 0.8 s: three red lights with the "321" sound, then all three green
// with "Go" for 4 s, then a 2 s fade, then off. Returns 0 while idle.
// PS2 StartLightsManager::UpdateObject.
// Retail 0x0040fdd0 (slot +0x18; inside the inventory entry at 0x0040fbc0).
LegoU32 __fastcall UpdateStartLightsManager(GameObject* p_object, void*, LegoU32 p_frame)
{
	StartLightsManager* lights = (StartLightsManager*) p_object;
	lights->m_flareBrightness = 1.0f;
	if (lights->m_ready == 0) {
		CheckPointSupervisor* checkPoints = ((RaceManager*) g_gameController.m_raceManager)->m_checkPoints;
		if (checkPoints == NULL) {
			return 0;
		}
		lights->m_startCheckPoint = GetRaceStartCheckPoint(checkPoints);
		lights->SetLight(0, 0);
		lights->SetLight(1, 0);
		lights->SetLight(2, 0);
		lights->m_ready = 1;
	}
	LegoS32 current = lights->m_currentLight;
	if (current == -1 || current == 6) {
		lights->m_flareBrightness = 0.0f;
		lights->m_particleFade = 0.0f;
		DecompThiscall(&lights->m_listenerVtable->m_updateParticles, &lights->m_listenerVtable);
		return 0;
	}
	LegoFloat timer = lights->m_lightTimer - *(LegoFloat*) &p_frame;
	lights->m_lightTimer = timer;
	if (timer <= 0.0f) {
		lights->m_currentLight = current + 1;
		lights->m_lightTimer = 0.8f;
		AudioSourceRecord* sound;
		switch (current + 1) {
		case 1:
			sound = lights->m_countSound;
			lights->SetLight(0, 1);
			PlayStartLightSound(sound);
			break;
		case 2:
			sound = lights->m_countSound;
			lights->SetLight(1, 1);
			PlayStartLightSound(sound);
			break;
		case 3:
			sound = lights->m_countSound;
			lights->SetLight(2, 1);
			PlayStartLightSound(sound);
			break;
		case 4:
			sound = lights->m_goSound;
			lights->SetLight(0, 2);
			lights->SetLight(1, 2);
			lights->SetLight(2, 2);
			lights->m_lightTimer = 4.0f;
			PlayStartLightSound(sound);
			break;
		case 5:
			lights->m_lightTimer = 2.0f;
			break;
		case 6:
			lights->m_flareBrightness = 0.0f;
			lights->m_light->m_properties.SetEnabled(0);
			break;
		}
	}
	else if (current == 5) {
		// Fade the green out over the last two seconds.
		LegoFloat brightness = 1.0f / 2.0f * timer * 5.0f;
		lights->m_flareBrightness = brightness;
		D3DCOLORVALUE green;
		green.r = 0.0f;
		green.g = brightness;
		green.b = 0.0f;
		green.a = 0.0f;
		lights->m_light->m_properties.m_diffuse = green;
		lights->m_light->UpdateRendererLight();
		lights->m_flareBrightness = lights->m_flareBrightness / 5.0f;
		lights->SetLight(0, 2);
		lights->SetLight(1, 2);
		lights->SetLight(2, 2);
	}
	lights->m_particleFade = lights->m_flareBrightness;
	DecompThiscall(&lights->m_listenerVtable->m_updateParticles, &lights->m_listenerVtable);
	return 1;
}

// Switches the three lights off, frees the countdown particles and clears
// both sounds' flag (retail does not check the sounds for NULL).
// FUNCTION: LEGORACERS2 0x00410040
void StartLightsManager::Reset()
{
	m_currentLight = -1;
	SetLight(0, 0);
	SetLight(1, 0);
	SetLight(2, 0);
	DecompThiscallVoid(&m_listenerVtable->m_freeParticles, &m_listenerVtable);
	DecompThiscallVoid(&m_countSound->m_vtable->m_clearSourceFlag, m_countSound);
	DecompThiscallVoid(&m_goSound->m_vtable->m_clearSourceFlag, m_goSound);
}

// Colours light p_index: 0 off (dim grey flare), 2 green, otherwise red. A
// lit light also colours the start light source (five times as bright) and
// switches it on. The flare takes the colour times the flare brightness.
// STUB: LEGORACERS2 0x00410090
void StartLightsManager::SetLight(LegoS32 p_index, LegoS32 p_colour)
{
	D3DCOLORVALUE colour;
	if (p_colour == 0) {
		colour.r = 0.1f;
		colour.g = 0.1f;
		colour.b = 0.1f;
		colour.a = 0.0f;
		m_light->m_properties.SetEnabled(0);
	}
	else {
		if (p_colour == 2) {
			colour.r = 0.0f;
			colour.g = 1.0f;
			colour.b = 0.0f;
			colour.a = 0.0f;
			m_light->m_properties.m_diffuse.r = 0.0f;
			m_light->m_properties.m_diffuse.g = 5.0f;
			m_light->m_properties.m_diffuse.b = 0.0f;
			m_light->m_properties.m_diffuse.a = 0.0f;
		}
		else {
			colour.r = 1.0f;
			colour.g = 0.0f;
			colour.b = 0.0f;
			colour.a = 0.0f;
			m_light->m_properties.m_diffuse.r = 5.0f;
			m_light->m_properties.m_diffuse.g = 0.0f;
			m_light->m_properties.m_diffuse.b = 0.0f;
			m_light->m_properties.m_diffuse.a = 0.0f;
		}
		m_light->UpdateRendererLight();
		m_light->m_properties.SetEnabled(1);
	}
	LegoU8* flare = m_flares[p_index];
	if (flare != NULL) {
		LegoFloat brightness = m_flareBrightness;
		D3DCOLORVALUE* target = (D3DCOLORVALUE*) (flare + 0x30);
		colour.r = brightness * colour.r;
		target->r = colour.r;
		colour.g = colour.g * brightness;
		target->g = colour.g;
		colour.b = colour.b * brightness;
		target->b = colour.b;
		colour.a = colour.a * brightness;
		target->a = colour.a;
	}
}

// The ideal moment to press accelerate: 1.6 s after the first red light.
// Named read-only constants of the start lights, defined after their users so
// the compiler reads them from memory as retail does (retail even computes
// `1.0 - 0.25` at run time).
extern const LegoFloat g_startLightInterval;
extern const LegoFloat g_startPowerWindow;
extern const LegoFloat g_startPowerFull;
extern const LegoFloat g_startPowerMinimum;

// Computed by the static initializer at 0x0040eb90.
// GLOBAL: LEGORACERS2 0x0055e240
static LegoFloat g_startLightBestTime = g_startLightInterval * 3.0f - g_startLightInterval;
// Computed by the static initializer at 0x0040ebc0.
// GLOBAL: LEGORACERS2 0x0055e1b8
static LegoFloat g_startPowerScale = 1.0f / g_startPowerWindow;

// The start boost for pressing accelerate now: -1 before the lights or more
// than 0.25 s early, 0 once green or more than 0.25 s late, else from 1.0 at
// the ideal moment down to 0.25 at either end of the window. PS2
// StartLightsManager::CalcCurrPossStartLinePower.
// FUNCTION: LEGORACERS2 0x00410280
LegoFloat StartLightsManager::GetStartPower()
{
	LegoS32 current = m_currentLight;
	if (current == -1) {
		return -1.0f;
	}
	if (current >= 4) {
		return 0.0f;
	}
	if (current == 0) {
		return -1.0f;
	}
	LegoFloat offset =
		(g_startLightInterval - m_lightTimer) + (LegoFloat) (current - 1) * g_startLightInterval - g_startLightBestTime;
	if (!(-g_startPowerWindow <= offset)) {
		return -1.0f;
	}
	if (!(offset <= g_startPowerWindow)) {
		return 0.0f;
	}
	return (g_startPowerWindow - (LegoFloat) fabs(offset)) * (g_startPowerFull - g_startPowerMinimum) * g_startPowerScale +
		   g_startPowerMinimum;
}

// GLOBAL: LEGORACERS2 0x0052f7c0
extern const LegoFloat g_startLightInterval = 0.8f;
// GLOBAL: LEGORACERS2 0x0052f7d0
extern const LegoFloat g_startPowerWindow = 0.25f;
// GLOBAL: LEGORACERS2 0x0052f7d4
extern const LegoFloat g_startPowerFull = 1.0f;
// GLOBAL: LEGORACERS2 0x0052f7d8
extern const LegoFloat g_startPowerMinimum = 0.25f;

// Slot +0x30: queues the countdown particles.
// Retail 0x00410330 (slot +0x30; inside the inventory entry at 0x00410280).
void __fastcall DrawStartLightsManager(GameObject* p_object, void*)
{
	StartLightsManager* lights = (StartLightsManager*) p_object;
	DecompThiscallVoid(&lights->m_listenerVtable->m_queueParticles, &lights->m_listenerVtable);
}

// FUNCTION: LEGORACERS2 0x00410340
StartOfRace::StartOfRace(GameObjectTemplate* p_template) : GameObject(e_gameObjectClass9, p_template, NULL)
{
	m_state = 6;
	m_timer = 0.0f;
	m_startLights = NULL;
	m_vtable = &g_startOfRaceDispatch.m_base;
}

static void __fastcall DestructStartOfRace(GameObject*, void*);

// FUNCTION: LEGORACERS2 0x00410390
GameObject* __fastcall DestroyStartOfRace(GameObject* p_object, void*, LegoU32 p_flags)
{
	DecompThiscallFunctionVoid(&DestructStartOfRace, p_object);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// The destructor proper: restores the table and runs the base destructor.
// FUNCTION: LEGORACERS2 0x004103b0
static void __fastcall DestructStartOfRace(GameObject* p_object, void*)
{
	p_object->m_vtable = &g_startOfRaceDispatch.m_base;
	p_object->GameObject::~GameObject();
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

// PS2 cStartOfRace::ShutDownObject.
// FUNCTION: LEGORACERS2 0x00410470
void __fastcall StartOfRaceShutDownObject(GameObject* p_object, void*)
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

// The racer fields and table slots the countdown uses (the racer class is
// not recovered).
struct StartRacerDispatch {
	GameObjectDispatchView m_base;
	void* m_unk0x50[7];
	void(__fastcall* m_applyStartPower)(GameObject*, void*, LegoFloat); // 0x6c
	void* m_unk0x70;
	void(__fastcall* m_unk0x74)(GameObject*, void*, LegoU32);           // 0x74, 1 before the countdown
	void* m_unk0x78;
	void(__fastcall* m_unk0x7c)(GameObject*, void*, LegoU32);           // 0x7c, 0 before the countdown
};
DECOMP_STATIC_ASSERT(offsetof(StartRacerDispatch, m_applyStartPower) == 0x6c);
DECOMP_STATIC_ASSERT(offsetof(StartRacerDispatch, m_unk0x7c) == 0x7c);

static inline const StartRacerDispatch* GetStartRacerDispatch(RaceRacer* p_racer)
{
	return (const StartRacerDispatch*) p_racer->m_vtable;
}

// The start power recorded while accelerate is held (0 when released).
static inline LegoFloat* GetRacerStartPower(RaceRacer* p_racer)
{
	return (LegoFloat*) ((LegoU8*) p_racer + 0x124);
}

void __fastcall NotifyRacerStartSequence(GameObject* p_racer, void*);

// Slot +0x18; the argument is the frame time in seconds. Returns 0 when idle
// (state 6). PS2 StartOfRace::UpdateObject.
// Retail 0x004104a0 (slot +0x18; inside the inventory entry at 0x00410470).
LegoU32 __fastcall UpdateStartOfRace(GameObject* p_object, void*, LegoU32 p_frame)
{
	StartOfRace* start = (StartOfRace*) p_object;
	LegoFloat frame = *(LegoFloat*) &p_frame;
	switch (start->m_state) {
	case 0: {
		LegoS32 index;
		for (index = 0; index < GetRaceRacerCount(); index++) {
			RaceRacer* racer = GetRaceRacer(index);
			DecompThiscallVoid(&GetStartRacerDispatch(racer)->m_unk0x7c, racer, 0);
			DecompThiscallVoid(&GetStartRacerDispatch(racer)->m_unk0x74, racer, 1);
		}
		start->m_startLights->Begin(0);
		start->m_state = 1;
		start->m_timer = 0.0f;
		return 1;
	}
	case 1:
		start->m_timer = frame + start->m_timer;
		if (start->m_timer < 0.0f) {
			break;
		}
		g_gameController.PrepareControllerSceneChildren();
		start->m_timer = 0.0f;
		if (((RaceManager*) g_gameController.m_raceManager)->m_replay == 0) {
			start->m_script = start->GetStartScript();
			if (start->m_script != NULL) {
				LoadFoyerScene(start->m_script, NULL, GetRaceRacer(0), 1);
				start->m_state = 2;
				return 1;
			}
		}
		start->m_state = 3;
		start->RestartTimersAndObjects();
		return 1;
	case 2: {
		if (IsFoyerSceneRunning(start->m_script, NULL) != 0) {
			break;
		}
		LegoS32 index;
		for (index = 0; index < GetRaceRacerCount(); index++) {
			LegoU8* racer = (LegoU8*) GetRaceRacer(index);
			if (*(void**) (racer + 0xa8) != NULL) {
				*(LegoU32*) (racer + 0xac) = 1;
			}
		}
		start->m_state = 3;
		start->RestartTimersAndObjects();
		return 1;
	}
	case 3: {
		start->m_timer = frame + start->m_timer;
		if (start->m_timer < 5.0f) {
			break;
		}
		start->m_startLights->Begin(1);
		start->m_state = 4;
		start->m_timer = 0.0f;
		LegoS32 index;
		for (index = 0; index < GetRaceRacerCount(); index++) {
			NotifyRacerStartSequence(GetRaceRacer(index), NULL);
		}
		return 1;
	}
	case 4: {
		// Accelerate (input bit 0x100) records the power of the moment it was
		// pressed; releasing it forfeits the boost.
		LegoS32 index;
		for (index = 0; index < GetRaceRacerCount(); index++) {
			RaceRacer* racer = GetRaceRacer(index);
			if (*GetRacerStartPower(racer) == 0.0f) {
				if ((LR2_LE_WORD(*((LegoRacer*) racer)->GetCharacterControllerInput(0)) & 0x100) != 0) {
					*GetRacerStartPower(racer) = start->m_startLights->GetStartPower();
				}
			}
			else if ((LR2_LE_WORD(*((LegoRacer*) racer)->GetCharacterControllerInput(0)) & 0x100) == 0) {
				*GetRacerStartPower(racer) = 0.0f;
			}
		}
		if (start->m_startLights->m_currentLight < 4) {
			break;
		}
		LegoS32 racer;
		for (racer = 0; racer < GetRaceRacerCount(); racer++) {
			ApplyFoyerSceneStateMode(GetRaceRacer(racer), NULL, 0);
			RaceRacer* object = GetRaceRacer(racer);
			LegoFloat power = *GetRacerStartPower(object);
			if (power > 0.0f) {
				DecompThiscallVoid(&GetStartRacerDispatch(object)->m_applyStartPower, object, power);
			}
		}
		start->m_timer = 0.0f;
		start->m_state = 5;
		return 1;
	}
	case 5:
		start->m_timer = frame + start->m_timer;
		if (start->m_timer <= 2.0f) {
			break;
		}
		start->m_state = 6;
		return 1;
	case 6:
		return 0;
	}
	return 1;
}

// Back to the pre-countdown state (6), with the lights reset.
// FUNCTION: LEGORACERS2 0x004107b0
void __fastcall ResetStartOfRace(GameObject* p_start, void*)
{
	StartOfRace* start = (StartOfRace*) p_start;
	start->m_state = 6;
	start->m_startLights->Reset();
}

// Resets the race objects and the simulation clock for the countdown. PS2
// StartOfRace::RestartTimersAndObjects.
// FUNCTION: LEGORACERS2 0x004107c0
void StartOfRace::RestartTimersAndObjects()
{
	g_gameController.ReinitializeRaceObjects();
	LegoU32 replay = ((RaceManager*) g_gameController.m_raceManager)->m_replay;
	GetInitializedSimulationScheduler()->Reset(replay);
}

// The intro scene: the one named by "/script" on the command line, else
// "demo_intro" in attract mode, and in the story "standard_intro", or
// "boss_intro" on a world's fifth track whose mode is not yet selected.
// PS2 StartOfRace::GetStartOfRaceScript.
// STUB: LEGORACERS2 0x00410810
FoyerSceneResourceView* StartOfRace::GetStartScript()
{
	if (FUN_004b4a60("/script")) {
		LegoChar name[16];
		FUN_004b4a80("/script", name, 15);
		return FindFoyerSceneResource(name);
	}
	GameControllerSession* session = g_gameControllerSession;
	switch (session->m_mode) {
	case 6:
		if (session->m_track != 5) {
			return FindFoyerSceneResource("standard_intro");
		}
		if (IsFoyerModeSelected(g_gameController.m_unk0x8c, NULL, session->m_selectedMode) != 0) {
			return NULL;
		}
		return FindFoyerSceneResource("boss_intro");
	case 8:
		return FindFoyerSceneResource("demo_intro");
	}
	return NULL;
}

// Wakes the racer's AI object for the countdown (its slot +0x5c). PS2
// LegoRacer::StartSequenceInitiated.
// FUNCTION: LEGORACERS2 0x00449730
void __fastcall NotifyRacerStartSequence(GameObject* p_racer, void*)
{
	RaceRacer* racer = (RaceRacer*) p_racer;
	GameObject* ai = DecompThiscallFunction(&GetAISupervisorObject, racer->m_aiSupervisor, racer->m_mobile);
	typedef void(__fastcall * Action)(GameObject*, void*);
	DecompThiscallVoid((const Action*) ((const LegoU8*) ai->m_vtable + 0x5c), ai);
}
