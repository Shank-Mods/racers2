// Fork test option, not in retail: "/warp" helps scripted tests in the
// Adventure foyer. No retail address; nothing here runs without "/warp".
//
// - F8 (rising edge) puts the player's car 10 units short of the goal the
//   HUD arrow points at (FoyerManager +0xd0, valid while +0xdc is set; see
//   GetCharacterRaceLookTarget 0x0043abf0), facing it. Only while the foyer
//   is free to roam (manager state 1).
// - F7 (rising edge, manager state 1) points the HUD arrow at the current
//   story goal again (needed after a retail cheat code changed the step).
//   For story steps 3-6 it first skips the current Sandy Bay challenge: it
//   marks that challenge's track (step - 2) won, as
//   StorySession::RecordRaceResult does, and advances the step by one.
// - F6 (rising edge, manager state 1) puts the car on the next foyer hot spot
//   (the jump points to other worlds and the like), in slot order, and logs
//   its slot and position. F5 does the same downwards (the first F5 goes to
//   the highest slot), so a far slot is reached without passing the others.
// - F8, F6 and F5 do nothing while a jump point's question or the save menu
//   is open (the players are frozen then).
// - F4 (rising edge, manager state 1 or 9, i.e. on the island or in a story
//   race) puts the car next to the next bonus vortex of the level, in the
//   order they were set up (ForkFoyerDebugNoteBonusVortex below, called by
//   InitializeBonusVortex), and logs its position and story state (-2 hidden).
// - Every 2 seconds, and on each warp, a line with the car's position, the
//   goal and the story step goes to %TEMP%\lr2-foyer.log.

#include "core/application/commandline.h"
#include "core/debug/forktesthooks.h"
#include "frontend/foyer/foyermanager.h"
#include "game/controller/gamecontroller.h"
#include "game/race/legonormalracer.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "scene/effects/controllersceneobject.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#if LR2_PLATFORM_LAYER
#include "platform/host/hostapp.h"
#include "platform/host/hostclock.h"
#endif

// The keys and the clock of the warp (fork code): through the host layer in
// portable builds, the Win32 calls otherwise.
static LegoBool32 IsWarpKeyDown(LegoS32 p_virtualKey)
{
#if LR2_PLATFORM_LAYER
	return (HostGetAsyncKeyState(p_virtualKey) & 0x8000) != 0;
#else
	return (GetAsyncKeyState(p_virtualKey) & 0x8000) != 0;
#endif
}

static DWORD ReadWarpMilliseconds()
{
#if LR2_PLATFORM_LAYER
	return HostReadMilliseconds();
#else
	return GetTickCount();
#endif
}

static LegoS32 g_foyerWarpEnabled = -1;
static LegoBool32 g_foyerWarpKeyDown = FALSE;
static LegoBool32 g_foyerSkipKeyDown = FALSE;
static LegoBool32 g_foyerSpotKeyDown = FALSE;
static LegoBool32 g_foyerSpotBackKeyDown = FALSE;
static LegoS32 g_foyerSpotLast = -1;
static DWORD g_foyerWarpLastLog = 0;
static LegoBool32 g_foyerVortexKeyDown = FALSE;

// Bonus vortices of the current level (positions only, so nothing dangles
// when the level goes). A level sets all its vortices up within one load,
// so a note more than 5 s after the previous one starts a new list.
#define FORK_WARP_MAX_VORTICES 8
static Vector3 g_foyerVortexPositions[FORK_WARP_MAX_VORTICES];
static LegoS32 g_foyerVortexStates[FORK_WARP_MAX_VORTICES];
static LegoS32 g_foyerVortexCount = 0;
static LegoS32 g_foyerVortexNext = 0;
static DWORD g_foyerVortexNoted = 0;

void ForkFoyerDebugNoteBonusVortex(const Vector3* p_position, LegoS32 p_state)
{
	DWORD now = ReadWarpMilliseconds();
	if (now - g_foyerVortexNoted > 5000) {
		g_foyerVortexCount = 0;
		g_foyerVortexNext = 0;
	}
	g_foyerVortexNoted = now;
	if (g_foyerVortexCount < FORK_WARP_MAX_VORTICES) {
		g_foyerVortexPositions[g_foyerVortexCount] = *p_position;
		g_foyerVortexStates[g_foyerVortexCount] = p_state;
		++g_foyerVortexCount;
	}
}

void __fastcall ResetFoyerInputMode(GameObject* p_object, void*, LegoU32 p_mode);
void __fastcall SetSecondaryTrackProgress(LegoU32* p_progress, void*, LegoU32 p_world, LegoU32 p_track);

static void AppendFoyerWarpLog(const LegoChar* p_line)
{
	LegoChar path[MAX_PATH];
	DWORD length = GetTempPathA(sizeof(path), path);
	if (length == 0 || length + 16 >= sizeof(path)) {
		return;
	}
	strcat(path, "lr2-foyer.log");
	FILE* file = fopen(path, "a");
	if (file == NULL) {
		return;
	}
	fputs(p_line, file);
	fclose(file);
}

static GameObject* GetFoyerWarpPlayer()
{
	GameObject* scene = GetControllerSceneObject();
	if (scene == NULL || IsBadReadPtr(scene, 0x60)) {
		return NULL;
	}
	return *(GameObject**) ((LegoU8*) scene + 0x5c);
}

static void ForkFoyerDebugUpdateBody(FoyerManager* p_manager)
{
	if (g_foyerWarpEnabled < 0) {
		g_foyerWarpEnabled = FUN_004b4a60((LegoChar*) "/warp") != FALSE ? 1 : 0;
	}
	if (g_foyerWarpEnabled == 0) {
		return;
	}
	// Only while the island is up and driven (free roaming or a story race):
	// during a scene the island may be unloading (after Sparky's "yes").
	if (p_manager->m_state != 1 && p_manager->m_state != 9) {
		DWORD tick = ReadWarpMilliseconds();
		if (tick - g_foyerWarpLastLog >= 2000) {
			g_foyerWarpLastLog = tick;
			LegoChar stateLine[96];
			sprintf(
				stateLine,
				"t=%lu state=%lu story=%ld\n",
				tick / 1000,
				p_manager->m_state,
				*(LegoS32*) ((LegoU8*) g_gameController.m_unk0x8c + 0x1de4)
			);
			AppendFoyerWarpLog(stateLine);
		}
		return;
	}
	GameObject* player = GetFoyerWarpPlayer();
	// A player being torn down can be freed memory or hold a stale table
	// pointer (the tables live in the executable image). Checked without
	// touching it, so that a test run under a debugger sees no exception.
	if (player == NULL || IsBadReadPtr(player, sizeof(GameObject)) || (LegoU32) player->m_vtable < 0x00400000 ||
		(LegoU32) player->m_vtable >= 0x00800000) {
		return;
	}
	const LegoNormalRacerDispatch* dispatch = (const LegoNormalRacerDispatch*) player->m_vtable;
	const Vector3* position = dispatch->m_getPosition(player, NULL);
	Vector3 goal;
	goal.m_x = *(LegoFloat*) &p_manager->m_unk0xd0[0];
	goal.m_y = *(LegoFloat*) &p_manager->m_unk0xd0[1];
	goal.m_z = *(LegoFloat*) &p_manager->m_unk0xd0[2];
	LegoBool32 hasGoal = p_manager->m_unk0xd0[3] != 0;
	LegoS32 story = *(LegoS32*) ((LegoU8*) g_gameController.m_unk0x8c + 0x1de4);
	// The story session's selection mode (+0x1de8) is -1 while the island is
	// driven freely; otherwise a jump point's question or the save menu is up
	// and the players are frozen (CompleteFoyerSessionTransition 0x00411e50).
	// A warp then would drive a frozen car into a hot spot: a race started
	// under the open menu, and its RETURN crashed in FinishSecondarySelection.
	LegoBool32 menuOpen = *(LegoS32*) ((LegoU8*) g_gameController.m_unk0x8c + 0x1de8) != -1;

	LegoBool32 keyDown = IsWarpKeyDown(VK_F8) || ForkTestHooksScriptKeyDown(0x42);
	LegoBool32 pressed = keyDown && !g_foyerWarpKeyDown;
	g_foyerWarpKeyDown = keyDown;

	LegoBool32 skipDown = IsWarpKeyDown(VK_F7) || ForkTestHooksScriptKeyDown(0x41);
	LegoBool32 skipPressed = skipDown && !g_foyerSkipKeyDown;
	g_foyerSkipKeyDown = skipDown;

	DWORD now = ReadWarpMilliseconds();
	LegoChar line[256];
	if (skipPressed && p_manager->m_state == 1) {
		if (story >= 3 && story <= 6) {
			LegoU8* storySession = (LegoU8*) g_gameController.m_unk0x8c;
			SetSecondaryTrackProgress((LegoU32*) (storySession + 0x1df4), NULL, 0, story - 2);
			*(LegoS32*) (storySession + 0x1de4) = story + 1;
			sprintf(line, "skip challenge: story %ld -> %ld\n", story, story + 1);
			AppendFoyerWarpLog(line);
			story = story + 1;
		}
		ResetFoyerInputMode((GameObject*) p_manager, NULL, 1); // point the arrow at the next goal
	}

	LegoBool32 spotDown = IsWarpKeyDown(VK_F6) || ForkTestHooksScriptKeyDown(0x40);
	LegoBool32 spotPressed = spotDown && !g_foyerSpotKeyDown;
	g_foyerSpotKeyDown = spotDown;
	LegoBool32 backDown = IsWarpKeyDown(VK_F5) || ForkTestHooksScriptKeyDown(0x3f);
	LegoBool32 backPressed = backDown && !g_foyerSpotBackKeyDown;
	g_foyerSpotBackKeyDown = backDown;
	if ((spotPressed || backPressed) && p_manager->m_state == 1 && !menuOpen) {
		// The hot spots (cFoyerHotSpot, foyerhotspot.cpp) sit in m_objectStates
		// at their slot; their sphere centre is at +0x58. F6 goes up the slots,
		// F5 down (the first F5 starts from the highest slot).
		LegoS32 from = g_foyerSpotLast;
		if (!spotPressed && from < 0) {
			from = 0;
		}
		for (LegoS32 step = 1; step <= 13; ++step) {
			LegoS32 slot = spotPressed ? (from + step) % 13 : (from + 13 * 2 - step) % 13;
			GameObject* spot = (GameObject*) p_manager->m_objectStates[slot];
			if (spot == NULL) {
				continue;
			}
			g_foyerSpotLast = slot;
			Vector3 place = *(const Vector3*) ((const LegoU8*) spot + 0x58);
			sprintf(line, "hot spot %ld at %.1f %.1f %.1f\n", slot, place.m_x, place.m_y, place.m_z);
			AppendFoyerWarpLog(line);
			place.m_y += 2.0f;
			dispatch->m_setPosition(player, NULL, &place, 1);
			break;
		}
	}
	LegoBool32 vortexDown = IsWarpKeyDown(VK_F4) || ForkTestHooksScriptKeyDown(0x3e);
	LegoBool32 vortexPressed = vortexDown && !g_foyerVortexKeyDown;
	g_foyerVortexKeyDown = vortexDown;
	if (vortexPressed && !menuOpen && g_foyerVortexCount > 0) {
		LegoS32 index = g_foyerVortexNext % g_foyerVortexCount;
		g_foyerVortexNext = index + 1;
		Vector3 place = g_foyerVortexPositions[index];
		sprintf(
			line,
			"bonus vortex %ld of %ld at %.1f %.1f %.1f state %ld\n",
			index,
			g_foyerVortexCount,
			place.m_x,
			place.m_y,
			place.m_z,
			g_foyerVortexStates[index]
		);
		AppendFoyerWarpLog(line);
		place.m_y += 2.0f;
		dispatch->m_setPosition(player, NULL, &place, 1);
	}
	if (pressed && hasGoal && p_manager->m_state == 1 && !menuOpen) {
		Vector3 direction;
		direction.m_x = goal.m_x - position->m_x;
		direction.m_y = 0.0f;
		direction.m_z = goal.m_z - position->m_z;
		if (direction.Normalize() == 0.0f) {
			direction.SetValues(0.0f, 0.0f, 1.0f);
		}
		Vector3 place;
		place.m_x = goal.m_x - direction.m_x * 10.0f;
		place.m_y = goal.m_y + 2.0f;
		place.m_z = goal.m_z - direction.m_z * 10.0f;
		Vector3 up;
		up.SetValues(0.0f, 1.0f, 0.0f);
		Quaternion orientation;
		orientation.m_x = 0.0f;
		orientation.m_y = 0.0f;
		orientation.m_z = 0.0f;
		orientation.m_w = 1.0f;
		orientation.LookAt(&goal, &place, &up, 0);
		dispatch->m_setPosition(player, NULL, &place, 1);
		dispatch->m_setOrientation(player, NULL, &orientation, 1);
		sprintf(line, "warp to %.1f %.1f %.1f (goal %.1f %.1f %.1f)\n", place.m_x, place.m_y, place.m_z, goal.m_x, goal.m_y, goal.m_z);
		AppendFoyerWarpLog(line);
	}
	if (now - g_foyerWarpLastLog >= 2000) {
		g_foyerWarpLastLog = now;
		sprintf(
			line,
			"t=%lu state=%lu story=%ld car %.1f %.1f %.1f goal%s %.1f %.1f %.1f\n",
			now / 1000,
			p_manager->m_state,
			story,
			position->m_x,
			position->m_y,
			position->m_z,
			hasGoal ? "" : "(none)",
			goal.m_x,
			goal.m_y,
			goal.m_z
		);
		AppendFoyerWarpLog(line);
	}
}

// While the island is being torn down (after Sparky's "yes", for example) the
// player object can already be gone; a fault here must not stop the game.
void ForkFoyerDebugUpdate(FoyerManager* p_manager)
{
	__try {
		ForkFoyerDebugUpdateBody(p_manager);
	}
	__except (EXCEPTION_EXECUTE_HANDLER) {
	}
}
