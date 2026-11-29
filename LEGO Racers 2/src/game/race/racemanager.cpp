#include "game/race/racemanager.h"

#include "audio/service/audioservice.h"
#include "core/application/commandline.h"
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
#include "game/modes/controllerdeferred.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/race/racesupport.h"
#include "game/recording/controllerrecordingservice.h"
#include "game/runtime/gameframe.h"
#include "game/session/gamecontrollersession.h"
#include "game/session/gamecontrollersessionqueries.h"
#include "game/session/storysession.h"
#include "game/state/gamerandom.h"
#include "game/world/checkpoints.h"
#include "input/controller/inputcontrollermanager.h"
#include "input/service/inputdeviceservice.h"
#include "memory/memoryheap.h"
#include "network/networkdeferred.h"
#include "render/core/renderer.h"
#include "scene/effects/secondaryfxmanager.h"
#include "scene/lighting/gamelight.h"
#include "scene/scripts/foyerscene.h"
#include "scene/scripts/foyerscenecirclepool.h"
#include "scene/scripts/foyerscenecontrolleractions.h"

#include <new.h>

// The race manager's setup chain: the race manager creates "Start of Race
// Manager" (PS2 StartOfRace), which creates "Start Lights Manager" (PS2
// StartLightsManager), which creates its point light "Start Light Source".
// Retail builds each type word (9 << 8) with the helper at 0x00401410. Their
// per-frame routines are not recovered yet and stop the game when reached.

__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_originalAddress);
GameObject* __fastcall DestroySecondaryDirectionalLight(GameObject*, void*, LegoU32); // 42a330
void __fastcall AllocateSecondaryLightProperties(GameLightProperties*, void*);        // 4bece0
void __fastcall PrepareFoyerSceneSelection(void*, void*, GameObject*);                // 433050
void __fastcall ResetFoyerSceneStateObjects(GameObject*, void*);                      // 433090
void __fastcall EnterSecondaryManagerMode(GameObject*, void*, LegoU32);               // 427d90
void __fastcall ApplyFoyerSceneStateMode(GameObject*, void*, LegoU32);                // 4496a0
void __fastcall LoadFoyerScene(FoyerSceneResourceView*, void*, GameObject*, LegoU32); // 47fa00
LegoU32 __fastcall IsFoyerTrackProgressSet(const LegoU32*, void*, LegoU32, LegoU32);  // 410d70
void __fastcall SetSelectionGridTextVisible(GlobalOverlayRecord*, void*, LegoU32);    // 4b3950
void __fastcall StopControllerCdTrack(GameController*, void*);                        // 40a3b0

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

	void FreeSounds();
	void Reset();
	void SetLight(LegoS32 p_index, LegoS32 p_colour);

	LegoU32 m_unk0x58;               // 0x58
	const void* m_listenerVtable;    // 0x5c, second base, table 0x0052f900
	void* m_particles[6];            // 0x60, particle pool records
	LegoS32 m_particleCount;         // 0x78
	LegoU32 m_unk0x7c;               // 0x7c
	LegoU32 m_unk0x80;               // 0x80
	LegoU32 m_unk0x84;               // 0x84
	StartLightsManager* m_owner;     // 0x88, this object
	LegoU8* m_flares[3];             // 0x8c, colour (4 floats) at +0x30
	LegoS32 m_currentLight;          // 0x98, -1 when all are off
	LegoU32 m_unk0x9c;               // 0x9c
	AudioSourceRecord* m_soundA0;    // 0xa0
	AudioSourceRecord* m_soundA4;    // 0xa4
	LegoU32 m_unk0xa8;               // 0xa8
	GamePointLight* m_light;         // 0xac, "Start Light Source"
	LegoS32 m_flareTexture;          // 0xb0
	LegoFloat m_flareBrightness;     // 0xb4, 1.0f after setup
};
DECOMP_SIZE_ASSERT(StartLightsManager, 0xb8);

// The second base's five slots and the three table slots that repeat them.
static void __fastcall UnfinishedStartLightsListenerSlot(void*, void*)
{
	ReportUnfinishedFunction(0x0052f900);
}
void __fastcall FreeStartLightParticles(void* p_listener, void*);
static const void* const g_startLightsListenerDispatch[5] = {
	(const void*) &UnfinishedStartLightsListenerSlot, // 0x0040ed60
	(const void*) &UnfinishedStartLightsListenerSlot, // 0x0040edb0
	(const void*) &UnfinishedStartLightsListenerSlot, // 0x0040ef50
	(const void*) &UnfinishedStartLightsListenerSlot, // 0x0040f010
	(const void*) &FreeStartLightParticles            // 0x0040f0a0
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
static LegoU32 __fastcall UpdateRaceManager(GameObject*, void*, LegoU32);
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
	m_replay = 0;
	m_checkPoints = NULL;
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

// ---------------------------------------------------------------------------
// The race manager's per-frame update and its helpers.

// The credits roll at GameController +0xd8 (see GameControllerTimedEvents in
// gamecontrollerupdate.cpp): text records scrolled up the screen.
struct RaceCreditsRoll {
	LegoS32 m_count;                     // 0x000
	GlobalOverlayRecord* m_records[180]; // 0x004
	LegoFloat m_start;                   // 0x2d4, where the first line starts
	undefined m_unk0x2d8[0x2ec - 0x2d8];
	LegoU32 m_active;                    // 0x2ec
};
DECOMP_STATIC_ASSERT(offsetof(RaceCreditsRoll, m_start) == 0x2d4);
DECOMP_STATIC_ASSERT(offsetof(RaceCreditsRoll, m_active) == 0x2ec);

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

// PS2 RaceManager::UpdateObject. The argument is the frame time in seconds.
// Retail 0x0040bb20 (slot +0x18; inside the inventory entry at 0x0040baf0).
static LegoU32 __fastcall UpdateRaceManager(GameObject* p_object, void*, LegoU32 p_frame)
{
	RaceManager* race = (RaceManager*) p_object;
	LegoFloat time = *(LegoFloat*) &p_frame + race->m_time;
	race->m_time = time;
	switch (race->m_state) {
	case 0: {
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
			((StorySession*) g_gameController.m_unk0x8c)->UpdateSessionScale();
		}
		GetInitializedSimulationScheduler()->Reset(race->m_replay);
		ReinitializeRaceObjects(&g_gameController, NULL);
		race->SetCinematicsEnabled(race->m_replay != 0 || g_gameControllerSession->m_mode == 8);
		if (g_gameControllerSession->m_unk0x00 == 2) {
			g_controllerRecordingService->m_vtable->m_clearOrSetMode(g_controllerRecordingService, NULL, 1);
		}
		LegoS32 index;
		for (index = 0; index < GetRaceRacerCount(); index++) {
			SetRacerInputRecorded(&g_gameController, NULL, GetRaceRacer(index), race->m_replay == 0);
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
						MarkNetworkRacerFinished(network, NULL, racer->m_networkId);
					}
					else {
						SetRacerInputRecorded(&g_gameController, NULL, racer, 0);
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
			if (IsSecondaryButtonPressed(g_gameController.m_secondaryManager, NULL, 0xffffffff) == 0) {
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
			SetRacerInputRecorded(&g_gameController, NULL, GetRaceRacer(recorded), 0);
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
		LegoU32 pressed = IsSecondaryButtonPressed(g_gameController.m_secondaryManager, NULL, 0xffffffff);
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
		if (CanEndNetworkRace((NetworkAppLayer*) g_gameController.m_networkApp, NULL) != 0) {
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
		if (IsFoyerSceneTransitionComplete(race->m_endScript, NULL) != 0) {
			break;
		}
		ResetFoyerSceneStateObjects((GameObject*) g_gameController.m_unk0x88, NULL);
		LegoS32 index;
		for (index = 0; index < GetRaceRacerCount(); index++) {
			RaceRacer* racer = GetRaceRacer(index);
			ApplyFoyerSceneStateMode(racer, NULL, 1);
			SetFoyerControllerActive(racer, NULL, 1);
		}
		if (((StorySession*) g_gameController.m_unk0x8c)->IsCreditsDue() == 0) {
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
			FinishSecondaryRace(race, NULL, 1);
		}
		break;
	case 12: {
		// Builds the credits roll below the screen, hidden, then sets up.
		RaceCreditsRoll* credits = (RaceCreditsRoll*) g_gameController.m_unk0xd8;
		if (credits != NULL && credits->m_active == 0) {
			BuildCreditsRoll(credits, NULL);
			LegoFloat start = credits->m_start + 1.0f - credits->m_records[0]->m_positionY;
			credits->m_active = 1;
			LegoS32 line;
			for (line = 0; line < credits->m_count; line++) {
				LegoFloat offset[2];
				offset[1] = start;
				offset[0] = 0.0f;
				credits->m_records[line]->Translate(offset);
				SetSelectionGridTextVisible(credits->m_records[line], NULL, 0);
			}
		}
		race->m_state = 0;
		return 1;
	}
	}
	return 1;
}

// Builds the credits text (about 8 KB of retail code, reached only when the
// story's credits are due). Not recovered yet.
// STUB: LEGORACERS2 0x0040c460
void __fastcall BuildCreditsRoll(void*, void*)
{
	ReportUnfinishedFunction(0x0040c460);
}

// Story mode, after the results: if the best player's average lap is faster
// than the computer racers' average fastest lap the game gets 3% harder; if
// slower than their average slowest lap, 3% easier.
// STUB: LEGORACERS2 0x0040e490
void RaceManager::AdjustStoryDifficulty()
{
	GameControllerSession* session = g_gameControllerSession;
	LegoFloat slowestTotal = 0.0f;
	LegoFloat fastestTotal = 0.0f;
	LegoFloat bestRace = 1e11f;
	LegoS32 computers = 0;
	LegoS32 best = -1;
	LegoS32 count = (LegoS32) session->m_unk0x18;
	LegoS32 index;
	for (index = 0; index < count; index++) {
		LapTimer* timer = ((RaceRacer*) session->m_unk0x28[index])->m_progress->m_timer;
		if (GetSessionPlayerKind(session, index) == 1) {
			if (timer->m_raceFraction + timer->m_raceSeconds < bestRace) {
				best = index;
				bestRace = timer->m_raceFraction + timer->m_raceSeconds;
			}
		}
		else {
			LegoFloat slowest = 0.0f;
			LegoFloat fastest = 1e11f;
			if (timer->m_lapTimeCount > 0) {
				computers++;
				LegoS32 lap;
				for (lap = 0; lap < timer->m_lapTimeCount; lap++) {
					if (timer->m_lapTimes[lap] > slowest) {
						slowest = timer->m_lapTimes[lap];
					}
					if (fastest > timer->m_lapTimes[lap]) {
						fastest = timer->m_lapTimes[lap];
					}
				}
				fastestTotal += fastest;
				slowestTotal += slowest;
			}
		}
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
	LegoFloat slowestAverage = slowestTotal / divisor;
	LegoFloat sum = 0.0f;
	LegoS32 playerLap;
	for (playerLap = 0; playerLap < laps; playerLap++) {
		sum += player->m_lapTimes[playerLap];
	}
	LegoFloat average = sum / (LegoFloat) laps;
	LegoFloat change = 0.0f;
	if (average < fastestAverage) {
		change = 0.03f;
	}
	else if (average > slowestAverage) {
		change = -0.03f;
	}
	((StorySession*) g_gameController.m_unk0x8c)->m_unk0x1e28 += change;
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
	LegoFloat lowest = 99999.9f;
	LegoFloat highest = -1.0f;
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
			credits->m_records[line]->Release();
		}
		credits->m_active = 0;
		credits->m_count = 0;
	}
	GetGameRandomState()->m_unk0x48 = 0;
	ResetFoyerSceneStateObjects((GameObject*) g_gameController.m_unk0x88, NULL);
	m_checkPoints->Restart();
	ResetStartOfRace(m_startOfRace, NULL);
	if (g_gameControllerSession->m_unk0x00 == 2) {
		g_controllerRecordingService->m_vtable->m_clearOrSetMode(g_controllerRecordingService, NULL, 0);
	}
	LegoS32 index;
	for (index = 0; index < GetRaceRacerCount(); index++) {
		RaceRacer* racer = GetRaceRacer(index);
		DecompThiscallVoid(&((const RaceRacerDispatch*) racer->m_vtable)->m_unk0x70, racer);
		ApplyFoyerSceneStateMode(GetRaceRacer(index), NULL, 1);
	}
	m_state = 10;
	DeactivateAllWeapons(g_gameController.m_weaponsManager, NULL);
	GameObject* effects = g_gameController.m_effectsManager;
	DecompThiscallVoid(&effects->m_vtable->m_initialize, effects);
	if (p_destroyTrack != 0) {
		DestroyTrack(&g_gameController, NULL);
	}
	StopControllerCdTrack(&g_gameController, NULL);
}

// PS2 RaceManager::RestartRace. p_replay replays the recorded controls.
// STUB: LEGORACERS2 0x0040e830
void __fastcall RestartSecondaryRace(void* p_race, void*, LegoU32 p_replay)
{
	RaceManager* race = (RaceManager*) p_race;
	race->m_replay = p_replay;
	race->EndRace(0);
	AudioService* audio = GetAudioService(TRUE);
	audio->m_vtable->m_unk0x50(audio, NULL, 2);
	race->m_state = ((StorySession*) g_gameController.m_unk0x8c)->IsCreditsDue() ? 12 : 0;
}

// PS2 RaceManager::QuitRace: ends the race, unloads the track and returns
// the game controller to its menu state (2). In story mode, unless leaving
// from the results with p_continue set, the story moves on (mode 7) and the
// menu reopens at the selected world.
// STUB: LEGORACERS2 0x0040e8e0
void __fastcall FinishSecondaryRace(void* p_race, void*, LegoU32 p_continue)
{
	RaceManager* race = (RaceManager*) p_race;
	LegoBool32 results = race->m_state == 8;
	race->EndRace(1);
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
// STUB: LEGORACERS2 0x0040ea20
LegoU32 RaceManager::IsBossSceneAllowed()
{
	GameControllerSession* session = g_gameControllerSession;
	StorySession* story = (StorySession*) g_gameController.m_unk0x8c;
	if (session->m_unk0x04 == 0) {
		return 1;
	}
	if (session->m_selectedMode == 0) {
		return IsFoyerTrackProgressSet((const LegoU32*) &story->m_unk0x1df4, NULL, 0, session->m_track) == 0;
	}
	if (session->m_track == 5 && IsFoyerModeSelected(story, NULL, session->m_selectedMode) != 0 &&
		g_gameControllerSession->m_selectedMode != 4) {
		return 0;
	}
	return 1;
}

// PS2 RaceManager::StopRacersAndWeapons.
// STUB: LEGORACERS2 0x0040ea80
void RaceManager::StopRacersAndWeapons()
{
	DeactivateAllWeapons(g_gameController.m_weaponsManager, NULL);
	LegoS32 index;
	for (index = 0; index < GetRaceRacerCount(); index++) {
		RaceRacer* racer = GetRaceRacer(index);
		DecompThiscallVoid(&((const RaceRacerDispatch*) racer->m_vtable)->m_stop, racer);
		ApplyFoyerSceneStateMode(racer, NULL, 1);
		Vector3 zero;
		zero.m_x = 0.0f;
		zero.m_y = 0.0f;
		zero.m_z = 0.0f;
		DecompThiscallVoid(&((const RaceRacerDispatch*) racer->m_vtable)->m_setVelocity, racer, &zero, 1);
	}
}

// PS2 RaceManager::SetCinematicsEnabled: the camera director's first
// viewport, and the second in a two-player session.
// STUB: LEGORACERS2 0x0040eb00
void RaceManager::SetCinematicsEnabled(LegoU32 p_enabled)
{
	LegoU32 enabled = p_enabled != 0;
	void* director = GetControllerTaskManager();
	SetControllerTaskActionStatus(director, NULL, 0, enabled);
	if (g_gameControllerSession->m_unk0x00 == 1) {
		SetControllerTaskActionStatus(director, NULL, 1, enabled);
	}
}

// PS2 StartLightsManager::FreeSounds through the race manager.
// STUB: LEGORACERS2 0x0040eb50
void __fastcall StopRaceStartSounds(GameObject* p_race, void*)
{
	((StartOfRace*) ((RaceManager*) p_race)->m_startOfRace)->m_startLights->FreeSounds();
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

// STUB: LEGORACERS2 0x0040f320
StartLightsManager::StartLightsManager(GameObjectTemplate* p_template) : GameObject(0x900, p_template, NULL)
{
	m_unk0x58 = 0;
	m_particleCount = 0;
	m_unk0x7c = 0;
	m_unk0x80 = 0;
	m_owner = this;
	m_listenerVtable = g_startLightsListenerDispatch;
	for (LegoS32 index = 0; index < 6; index++) {
		m_particles[index] = NULL;
	}
	m_currentLight = -1;
	m_soundA0 = NULL;
	m_soundA4 = NULL;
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
	lights->m_flares[0] = NULL;
	lights->m_flares[1] = NULL;
	lights->m_flares[2] = NULL;
	lights->m_flareBrightness = 1.0f;
}

// Releases the two countdown sounds.
// STUB: LEGORACERS2 0x0040fb70
void StartLightsManager::FreeSounds()
{
	AudioService* audio = GetAudioService(TRUE);
	if (m_soundA4 != NULL) {
		audio->m_vtable->m_releaseSource(audio, NULL, m_soundA4);
		m_soundA4 = NULL;
	}
	if (m_soundA0 != NULL) {
		audio->m_vtable->m_releaseSource(audio, NULL, m_soundA0);
		m_soundA0 = NULL;
	}
}

// Switches the three lights off, frees the countdown particles and clears
// both sounds' flag (retail does not check the sounds for NULL).
// STUB: LEGORACERS2 0x00410040
void StartLightsManager::Reset()
{
	m_currentLight = -1;
	SetLight(0, 0);
	SetLight(1, 0);
	SetLight(2, 0);
	typedef void(__fastcall * ListenerAction)(void*, void*);
	((ListenerAction)((const void* const*) m_listenerVtable)[4])(&m_listenerVtable, NULL);
	m_soundA0->m_vtable->m_clearSourceFlag(m_soundA0, NULL);
	m_soundA4->m_vtable->m_clearSourceFlag(m_soundA4, NULL);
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

// Back to the pre-countdown state (6), with the lights reset.
// STUB: LEGORACERS2 0x004107b0
void __fastcall ResetStartOfRace(GameObject* p_start, void*)
{
	StartOfRace* start = (StartOfRace*) p_start;
	start->m_state = 6;
	start->m_startLights->Reset();
}
