#include "core/application/application.h"
#include "core/application/commandline.h"
#include "core/runtime/startup.h"
#include "frontend/foyer/foyermanager.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "frontend/secondary/secondarymanager.h"
#include "frontend/secondary/secondarymenuactions.h"
#include "game/controller/gamecontrollerconfig.h"
#include "game/controller/gamecontrollerinitialization.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/session/gamecontrollersession.h"
#include "memory/memoryheap.h"
#include "platform/timing/systemclock.h"
#include "render/fonts/bitmapfontset.h"
#include "scene/camera/secondaryrenderowner.h"

#include <new>

void __fastcall BeginMenuTransition(GameObject*, void*, LegoU32);

struct ControllerStartupScene : GameObject {
	LegoU32 UpdateControllerAttractNotice(LegoFloat);
	LegoU32 CountDownControllerAttractMode(LegoFloat p_delta);
	LegoS32 AdvanceControllerAttractMode();
	LegoU32 m_state;
	LegoS32 m_demoIndex;
	LegoFloat m_countdown;
	GlobalOverlayRecord* m_notice;
	LegoU32 m_unk0x68;
	ControllerStartupScene();
	~ControllerStartupScene();
};
DECOMP_SIZE_ASSERT(ControllerStartupScene, 0x6c);
static GameObject* __fastcall DestroyControllerStartupScene(GameObject*, void*, LegoU32);
static LegoU32 __fastcall UpdateControllerStartupScene(GameObject*, void*, LegoFloat);
LegoBool32 __stdcall IsMenuPlayerAvailable(LegoU32);

// Fork test option, not in retail: "/demo" starts the attract demo after
// about a second on the main menu instead of 45, and "/demo N" also picks
// attract scene N (0 Sandy Bay, 1 Arctic, 2 Adventurers, 3 Mars, 4 Xalax)
// instead of a random one. Without "/demo" nothing changes.
static LegoBool32 g_testDemoImmediate = FALSE;
static const LegoFloat g_testDemoDelaySeconds = 1.0f;

static void ApplyTestDemoOption(ControllerStartupScene* p_scene)
{
	if (FUN_004b4a60((LegoChar*) "/demo") == FALSE) {
		return;
	}
	g_testDemoImmediate = TRUE;
	LegoChar value[16];
	if (FUN_004b4a80((LegoChar*) "/demo", value, sizeof(value)) != FALSE && value[0] >= '0' && value[0] <= '4' &&
		value[1] == '\0') {
		p_scene->m_demoIndex = value[0] - '0';
	}
}

// Fork test option, not in retail: "/race" starts a one-player single race
// for the keyboard player about a second after the main menu appears, and
// "/race N" picks world N (numbered as for "/demo"; default 0, Sandy Bay).
// Retail's own "/track T", "/racers N" and "/cars N" options still apply.
// It fires once: back on the main menu the game behaves as retail. Without
// "/race" nothing changes.
static LegoBool32 g_testRacePending = FALSE;
static LegoS32 g_testRaceWorld = 0;

// The command line search matches substrings, so skip retail's "/racers".
static LegoChar* FindTestRaceOption()
{
	LegoChar* text = g_commandLine;
	for (;;) {
		LegoChar* found = FUN_004b49e0(text, (LegoChar*) "/race");
		if (found == NULL) {
			return NULL;
		}
		if (found[5] == '\0' || found[5] == ' ') {
			return found;
		}
		text = found + 5;
	}
}

static void ApplyTestRaceOption()
{
	LegoChar* option = FindTestRaceOption();
	if (option == NULL) {
		// "/credits" alone: the race on Xalax, which builds the credits roll
		// first (see StartTestCredits in racemanager.cpp).
		if (FUN_004b4a60((LegoChar*) "/credits") != FALSE) {
			g_testRacePending = TRUE;
			g_testRaceWorld = 4;
		}
		return;
	}
	g_testRacePending = TRUE;
	if (option[5] == ' ' && option[6] >= '0' && option[6] <= '4' && (option[7] == '\0' || option[7] == ' ')) {
		g_testRaceWorld = option[6] - '0';
	}
}

// Fork test option, not in retail: "/race W /track 5" with world W 1-4 runs
// that world's boss race (docs/wip/boss-races.md): session mode 6 (as the
// foyer manager's state 4 sets it) and track 5, so that
// PrepareSecondarySessionPlayers (0x00428650) makes it a two-racer race
// against the world's boss (Arctic: the Berg, Adventurers: a bonus car, Mars:
// the mech, Xalax: a car). Retail's later "/track" override comes after the
// players are prepared, too late for that choice.
static inline void ApplyTestBossRaceOption(GameControllerSession* p_session)
{
	if (g_testRaceWorld >= 1 && g_testRaceWorld <= 4 && FUN_004b4a60((LegoChar*) "/track") != FALSE &&
		FUN_004b4b30((LegoChar*) "/track") == 5) {
		p_session->m_mode = 6;
		p_session->m_track = 5;
	}
}

// What the menus leave in the session for 1 Player > Single Race > world >
// first track > go (ApplyMenuConfirmAction 0x00420d30, menu actions 2, 0x1b
// and 0x1c). The racer count, laps, the human player's slot and keyboard
// bindings, the computer racers, their characters and cars are then filled
// in by PrepareSecondarySessionPlayers (0x00428650), as for a menu race; the
// player keeps the default driver and car set up at start-up (0x0040ac30).
// The hand-over to the race is the attract demo's (0x00406ce0).
static LegoBool32 StartTestRaceOption(ControllerStartupScene* p_scene)
{
	if (g_testRacePending == FALSE) {
		return FALSE;
	}
	g_testRacePending = FALSE;
	DisableSecondaryInactivityTimer(p_scene, NULL); // as when a menu key is pressed: no attract demo
	GameControllerSession* session = GetGameControllerSession();
	session->m_unk0x04 = 0;                    // not Adventure
	session->m_unk0x00 = 0;                    // one player (menu action 2)
	session->m_mode = 0;                       // single race (1 Player menu, option 1)
	session->m_selectedMode = g_testRaceWorld; // world (menu action 0x1b)
	session->m_track = 1;                      // first track (menu action 0x1c stores choice + 1)
	ApplyTestBossRaceOption(session);
	((SecondaryManager*) g_gameController.m_secondaryManager)->ReturnToController(1);
	BeginMenuTransition(g_gameController.m_menuManager, NULL, 1);
	return TRUE;
}
// Fork test option, not in retail: "/bonus W N" starts bonus game N (1 or
// 2; default 1) of world W (numbered as for "/demo"; default 0, Sandy Bay)
// for the keyboard player about a second after the main menu appears, as
// the 1 Player menu's bonus option would (session mode 4, not Adventure).
// It fires once. Without "/bonus" nothing changes.
static LegoBool32 g_testBonusPending = FALSE;
static LegoS32 g_testBonusWorld = 0;
static LegoS32 g_testBonusGame = 1;

static void ApplyTestBonusOption()
{
	LegoChar* option = FUN_004b49e0(g_commandLine, (LegoChar*) "/bonus");
	if (option == NULL || (option[6] != '\0' && option[6] != ' ')) {
		return;
	}
	g_testBonusPending = TRUE;
	if (option[6] == ' ' && option[7] >= '0' && option[7] <= '4' && (option[8] == '\0' || option[8] == ' ')) {
		g_testBonusWorld = option[7] - '0';
		if (option[8] == ' ' && option[9] >= '1' && option[9] <= '2' && (option[10] == '\0' || option[10] == ' ')) {
			g_testBonusGame = option[9] - '0';
		}
	}
}

static LegoBool32 StartTestBonusOption(ControllerStartupScene* p_scene)
{
	if (g_testBonusPending == FALSE) {
		return FALSE;
	}
	g_testBonusPending = FALSE;
	DisableSecondaryInactivityTimer(p_scene, NULL);
	GameControllerSession* session = GetGameControllerSession();
	session->m_unk0x04 = 0;                     // not Adventure
	session->m_unk0x00 = 0;                     // one player
	session->m_mode = 4;                        // bonus game
	session->m_selectedMode = g_testBonusWorld; // world
	session->m_track = g_testBonusGame;         // bonus game 1 or 2
	((SecondaryManager*) g_gameController.m_secondaryManager)->ReturnToController(1);
	BeginMenuTransition(g_gameController.m_menuManager, NULL, 1);
	return TRUE;
}
// Fork test option, not in retail: "/battle W" starts a two-player battle in
// world W's arena (numbered as for "/demo"; default 0) about a second after
// the main menu appears, as 2 PLAYER > BATTLE > world would (session mode 3,
// two players), skipping the second player's racer choice and name entry
// (keyboard player 2 needs its own key set there). The players keep the
// default drivers and cars set up at start-up. It fires once.
static LegoBool32 g_testBattlePending = FALSE;
static LegoS32 g_testBattleWorld = 0;

static void ApplyTestBattleOption()
{
	LegoChar* option = FUN_004b49e0(g_commandLine, (LegoChar*) "/battle");
	if (option == NULL || (option[7] != '\0' && option[7] != ' ')) {
		return;
	}
	g_testBattlePending = TRUE;
	if (option[7] == ' ' && option[8] >= '0' && option[8] <= '4' && (option[9] == '\0' || option[9] == ' ')) {
		g_testBattleWorld = option[8] - '0';
	}
}

static LegoBool32 StartTestBattleOption(ControllerStartupScene* p_scene)
{
	if (g_testBattlePending == FALSE) {
		return FALSE;
	}
	g_testBattlePending = FALSE;
	DisableSecondaryInactivityTimer(p_scene, NULL);
	GameControllerSession* session = GetGameControllerSession();
	session->m_unk0x04 = 0;                      // not Adventure
	session->m_unk0x00 = 1;                      // two players (2 PLAYER menu)
	session->m_mode = 3;                         // battle (controller state 5)
	session->m_selectedMode = g_testBattleWorld; // world
	session->m_track = 1;
	((SecondaryManager*) g_gameController.m_secondaryManager)->ReturnToController(1);
	BeginMenuTransition(g_gameController.m_menuManager, NULL, 1);
	return TRUE;
}
// Retail 0x0052f4c0, all 20 object slots; there is no allocation-size callback.
// GLOBAL: LEGORACERS2 0x0052f4c0
extern const GameObjectDispatchView g_controllerStartupSceneDispatch = {
	&DestroyControllerStartupScene,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&FoyerManagerInitialize,
	&GameObjectBaseTrue,
	(LegoU32(__fastcall*)(GameObject*, void*, LegoU32)) &UpdateControllerStartupScene,
	&ReleaseSecondaryRenderOwner,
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
// GLOBAL: LEGORACERS2 0x0053e390
static const LegoS32 g_controllerAttractScenes[5][2] = {{0, 1}, {1, 1}, {2, 1}, {3, 1}, {4, 1}};
// GLOBAL: LEGORACERS2 0x00554280
static GameObjectTemplate g_controllerStartupSceneTemplate;

// STUB: LEGORACERS2 0x00406a50
static void InitializeControllerStartupSceneTemplate()
{
	g_controllerStartupSceneTemplate.m_flags = 10;
	g_controllerStartupSceneTemplate.m_first = CharBuffer24("NoName");
	g_controllerStartupSceneTemplate.m_second = CharBuffer24("");
}
struct ControllerStartupSceneTemplateInitializer {
	ControllerStartupSceneTemplateInitializer() { InitializeControllerStartupSceneTemplate(); }
};
static ControllerStartupSceneTemplateInitializer g_controllerStartupSceneTemplateInitializer;

// Fork option, not in retail: "/devmode" turns on the developers' mode
// (application dispatch slot +0x14, which retail's 0x00403910 always answers
// with 0) from the first main menu on, so the development tools run: terrain
// rebuilt from HeightMap.tga, editor models and debug shapes (occlusion
// generation has its own option, "/generateocclusion"). It changes the game
// as the original development build did (e.g. every terrain is rebuilt);
// see docs/modding-tools.md. The application keeps a copy of its dispatch
// table with only that slot changed. Without "/devmode" nothing changes.
LegoU32 ApplicationTruePolicy();
static ApplicationDispatch g_testDevelopmentDispatch;

static void ApplyTestDevelopmentModeOption()
{
	Application* application = GetApplication();
	if (application->m_vtable == &g_testDevelopmentDispatch || FUN_004b4a60((LegoChar*) "/devmode") == FALSE) {
		return;
	}
	g_testDevelopmentDispatch = *application->m_vtable;
	g_testDevelopmentDispatch.m_developmentMode = reinterpret_cast<ApplicationDispatch::Value>(ApplicationTruePolicy);
	application->m_vtable = &g_testDevelopmentDispatch;
}

// STUB: LEGORACERS2 0x00406ab0
ControllerStartupScene::ControllerStartupScene()
	: GameObject(e_gameObjectClass9, &g_controllerStartupSceneTemplate, NULL)
{
	m_state = 0;
	m_notice = NULL;
	m_vtable = &g_controllerStartupSceneDispatch;
	SystemClock* clock = GetSystemClock();
	// Fork fix, not retail: retail takes the millisecond clock modulo 5 as a
	// signed number, so once the PC has been up for more than ~24.8 days
	// (timeGetTime past 2^31) the first demo index is -4..0 and the attract
	// demo reads before the demo table and crashes. Taken unsigned here.
	m_demoIndex = (LegoS32) ((LegoU32) clock->m_vtable->m_readMilliseconds() % 5);
	ApplyTestDemoOption(this);
	ApplyTestRaceOption();
	ApplyTestBonusOption();
	ApplyTestBattleOption();
	ApplyTestDevelopmentModeOption();
}
GameObject* __fastcall ConstructControllerStartupScene(void* p_storage, void*)
{
	return new (p_storage) ControllerStartupScene;
}
// FUNCTION: LEGORACERS2 0x00406b00
static GameObject* __fastcall DestroyControllerStartupScene(GameObject* p_object, void*, LegoU32 p_flags)
{
	((ControllerStartupScene*) p_object)->~ControllerStartupScene();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}
// FUNCTION: LEGORACERS2 0x00406b20
ControllerStartupScene::~ControllerStartupScene()
{
	m_vtable = &g_controllerStartupSceneDispatch;
}
// STUB: LEGORACERS2 0x00406b30
static LegoU32 __fastcall UpdateControllerStartupScene(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	ControllerStartupScene* scene = (ControllerStartupScene*) p_object;
	switch (scene->m_state) {
	case 1:
		return scene->CountDownControllerAttractMode(p_elapsed);
	case 3:
		// The always-true menu state shares its body with IsMenuPlayerAvailable
		// and receives the time's bits unchanged.
		return IsMenuPlayerAvailable(*(LegoU32*) &p_elapsed);
	case 2:
		return scene->UpdateControllerAttractNotice(p_elapsed);
	case 0:
		return 0;
	}
	return 0;
}
// STUB: LEGORACERS2 0x00406b80
LegoU32 ControllerStartupScene::CountDownControllerAttractMode(LegoFloat p_delta)
{
	if ((g_testDemoImmediate != FALSE || g_testRacePending != FALSE || g_testBonusPending != FALSE ||
		 g_testBattlePending != FALSE) &&
		m_countdown > g_testDemoDelaySeconds) {
		m_countdown = g_testDemoDelaySeconds; // fork test options "/demo", "/race" and "/bonus", see above
	}
	m_countdown -= p_delta;
	if (!(m_countdown >= 0.0f) && StartTestRaceOption(this) == FALSE &&
		StartTestBonusOption(this) == FALSE && StartTestBattleOption(this) == FALSE) {
		AdvanceControllerAttractMode();
	}
	return 1;
}
// STUB: LEGORACERS2 0x00406bb0
LegoU32 ControllerStartupScene::UpdateControllerAttractNotice(LegoFloat)
{
	if (g_gameController.m_state != 4) {
		return 0;
	}
	LegoBool32 raceOver = *(LegoU32*) ((LegoU8*) g_gameController.m_raceManager + 0x58) == 3;
	if (m_notice == NULL) {
		if (raceOver) {
			LegoU32 parameters[13] = {
				(LegoU32) g_gameController.m_fontSet->m_fonts[1],
				0xffffffff,
				0x3f000000,
				0x3f4ccccd,
				0,
				0,
				0x3f800000,
				0x3f800000,
				0,
				9,
				0x3f000000,
				0,
				0
			};
			m_notice = g_globalOverlayManager.AllocateRecord(parameters, -1);
			m_notice->InitializeTextByIndex(0x2b, 9, 0.0f);
			m_notice->m_flags |= 2;
		}
	}
	else if (!raceOver) {
		m_notice->m_flags &= ~2u;
	}
	return 1;
}
// FUNCTION: LEGORACERS2 0x00406cd0 FOLDED
LegoBool32 __stdcall IsMenuPlayerAvailable(LegoU32)
{
	return TRUE;
}
// STUB: LEGORACERS2 0x00406ce0
LegoS32 ControllerStartupScene::AdvanceControllerAttractMode()
{
	GameControllerSession* session = GetGameControllerSession();
	session->m_selectedMode = g_controllerAttractScenes[m_demoIndex][0];
	session->m_track = g_controllerAttractScenes[m_demoIndex][1];
	session->m_mode = 8;
	session->m_unk0x00 = 0;
	((SecondaryManager*) g_gameController.m_secondaryManager)->ReturnToController(1);
	DecompThiscallFunctionVoid(&BeginMenuTransition, g_gameController.m_menuManager, 1);
	LegoS32 next = m_demoIndex + 1;
	m_state = 2;
	m_countdown = 0.0f;
	m_demoIndex = next % 5;
	return next / 5;
}
// Retail reads this 45-second timeout from read-only data at 0x0052f4bc.
extern const LegoFloat g_secondaryInactivitySeconds;

// FUNCTION: LEGORACERS2 0x00406d60
void __fastcall DisableSecondaryInactivityTimer(void* p_object, void*)
{
	ControllerStartupScene* scene = (ControllerStartupScene*) p_object;
	scene->m_countdown = g_secondaryInactivitySeconds;
	if (scene->m_notice != NULL) {
		scene->m_notice->Release();
		scene->m_notice = NULL;
	}
	scene->m_state = 0;
}

// Defined after its users so the compiler reads it from memory, as retail does.
// GLOBAL: LEGORACERS2 0x0052f4bc
extern const LegoFloat g_secondaryInactivitySeconds = 45.0f;
