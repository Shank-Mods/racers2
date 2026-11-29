#include "game/modes/controllerdeferred.h"

#include "audio/service/audioservice.h"
#include "core/debug/diagnostics.h"
#include "game/controller/gamecontroller.h"
#include "game/controller/gamecontrollerinitialization.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/session/gamecontrollersession.h"
#include "render/device/displayconfig.h"
#include "render/core/renderer.h"
#include "render/draw/rendererdrawpacketview.h"
#include "scene/camera/secondaryrenderowner.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

// Deliberately unfinished post-menu boundary. GameController::Initialize leaves
// m_state=0. Its first-menu Update case0 calls only SecondaryManager::BeginStartup.
// The functions below are used after a menu action requests a scene/race, or by
// the battle state machine after its constructor's idle state8 is changed.
// They must never be reported as recovered behavior or promoted to FUNCTION.
// Project scaffolding with no retail counterpart: the address is also appended
// to %TEMP%\lr2-unfinished.log, because the fullscreen game can hide or lose
// the error dialog.
static __declspec(noreturn) void UnfinishedControllerFunction(LegoU32 p_originalAddress)
{
	LegoChar path[MAX_PATH + 32];
	DWORD length = GetTempPath(MAX_PATH, path);
	if (length != 0 && length < MAX_PATH) {
		strcat(path, "lr2-unfinished.log");
		FILE* log = fopen(path, "a");
		if (log != NULL) {
			fprintf(log, "Unfinished post-menu controller function at original VA 0x%08x\n", p_originalAddress);
			// Stack words that point into this executable's code: mostly the
			// return addresses of the callers (stale words can appear too).
			// tools/fork/resolve_stack.py names them from the linker map.
			IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*) GetModuleHandle(NULL);
			IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*) ((LegoU8*) dos + dos->e_lfanew);
			LegoU32 codeStart = (LegoU32) dos + nt->OptionalHeader.BaseOfCode;
			LegoU32 codeEnd = codeStart + nt->OptionalHeader.SizeOfCode;
			MEMORY_BASIC_INFORMATION region;
			LegoU32* word = (LegoU32*) &region;
			if (VirtualQuery(word, &region, sizeof(region)) != 0) {
				LegoU32* end = (LegoU32*) ((LegoU8*) region.BaseAddress + region.RegionSize);
				LegoS32 found = 0;
				fprintf(log, "stack:");
				for (; word < end && found < 48; ++word) {
					if (*word >= codeStart && *word < codeEnd) {
						fprintf(log, " %08x", *word);
						++found;
					}
				}
				fprintf(log, "\n");
			}
			fclose(log);
		}
	}
	ReportFatalError("Unfinished post-menu controller function at original VA 0x%08x", p_originalAddress);
	abort();
}
// The same stop for code outside this file (generated tables, class files).
__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_originalAddress)
{
	UnfinishedControllerFunction(p_originalAddress);
}
void __fastcall RunDeferredBattleState(GameObject*, void*, LegoU32)
{
	UnfinishedControllerFunction(0x004060b0);
}

// STUB: LEGORACERS2 0x00406960
void __fastcall FinishSecondaryBattle(void*, void*)
{
	UnfinishedControllerFunction(0x00406960);
}
// Removes and deletes one of the controller's in-game objects and clears its
// slot (retail writes this out at each use).
static void DestroyControllerObject(GameObject** p_slot)
{
	if (*p_slot == NULL) {
		return;
	}
	(*p_slot)->m_vtable->m_remove(*p_slot, NULL);
	if (*p_slot != NULL) {
		(*p_slot)->m_vtable->m_destroy(*p_slot, NULL, 1);
	}
	*p_slot = NULL;
}

void __fastcall ReleaseSecondaryControllerPreview(void*, void*, LegoU32);
void __fastcall ReleaseSecondaryVoiceResources(void*, void*, LegoS32);

// PS2 GameManager::DestroyInGameManagers: the managers CreateInGameManagers
// (0x00408bf0) made, the players' face textures and the session's NPCs.
// STUB: LEGORACERS2 0x004091e0
void __fastcall RefreshControllerSelection(GameController* p_controller, void*)
{
	DestroyControllerObject(&p_controller->m_collisionSfxManager);
	DestroyControllerObject(&p_controller->m_bonusGameManager);
	ReleaseSecondaryControllerPreview(
		g_gameController.m_unk0x90,
		NULL,
		(LegoU32) ((LegoU8*) g_gameControllerSession + 0x370)
	);
	ReleaseSecondaryVoiceResources(p_controller->m_npcTextManager, NULL, p_controller->m_unk0xe0);
	DestroyControllerObject(&p_controller->m_brickPool);
	DestroyControllerObject(&p_controller->m_weaponsManager);
	DestroyControllerObject(&p_controller->m_effectsManager);
}
// Lays the race cameras out for the session's screen split (session +0x1c):
// 0 one full-screen camera; 1 two cameras one above the other; 2 two cameras
// side by side. In both split layouts the third camera covers the whole
// screen. Other values leave the cameras alone.
// STUB: LEGORACERS2 0x00409440
void __fastcall UpdateControllerScene(GameController* p_controller, void*)
{
	LegoS32 width = (LegoS32) g_displayConfiguration->m_width;
	LegoS32 height = (LegoS32) g_displayConfiguration->m_height;
	switch (GetGameControllerSession()->m_unk0x1c) {
	case 0:
		SetGameObjectViewport(p_controller->m_cameras[0], NULL, 0, 0, width, height);
		return;
	case 1:
		SetGameObjectViewport(p_controller->m_cameras[0], NULL, 0, 0, width, height >> 1);
		SetGameObjectViewport(p_controller->m_cameras[1], NULL, 0, height >> 1, width, height >> 1);
		break;
	case 2:
		SetGameObjectViewport(p_controller->m_cameras[0], NULL, 0, 0, width >> 1, height);
		SetGameObjectViewport(p_controller->m_cameras[1], NULL, width >> 1, 0, width >> 1, height);
		break;
	default:
		return;
	}
	SetGameObjectViewport(
		p_controller->m_cameras[2],
		NULL,
		0,
		0,
		(LegoS32) g_displayConfiguration->m_width,
		(LegoS32) g_displayConfiguration->m_height
	);
}
// PS2 GameManager::DestroyCameras: the three in-game cameras, last first; a
// camera that is an audio listener is taken off the listener list.
// STUB: LEGORACERS2 0x00409550
void __fastcall ResetControllerSelectionWidgets(GameController* p_controller, void*)
{
	for (LegoS32 index = 2; index >= 0; index--) {
		SecondaryRenderOwner* camera = (SecondaryRenderOwner*) p_controller->m_cameras[index];
		if (camera == NULL) {
			continue;
		}
		if (camera->m_unk0x34c != 0) {
			AudioService* audio = GetAudioService(1);
			audio->m_vtable->m_removeListener(audio, NULL, (LegoU32) p_controller->m_cameras[index]);
			camera->m_unk0x34c = 0;
		}
		DestroyControllerObject(&p_controller->m_cameras[index]);
	}
}
// The in-game managers created at 0x00408bf0. Their constructors and tables are
// in effectsmanager.cpp and weaponsmanager.cpp; these are the unrecovered slots.
// Effect systems the effects manager sets up; see effectsystems.cpp.
// Stand-in for every unrecovered slot of the five-slot effect tables.
void __fastcall UnfinishedEffectSystemSlot(void*, void*)
{
	UnfinishedControllerFunction(0x00532a3c);
}
// Explosion elements and the boulder model object; see effectexplosions.cpp.
// Stand-in for every unrecovered slot of the six-slot explosion element tables.
void __fastcall UnfinishedExplosionElementSlot(void*, void*)
{
	UnfinishedControllerFunction(0x00532db0);
}
// Boulder model object slots +0x30 and +0x34 (table 0x00532e48). The addresses
// are missing from the function inventory.
void __fastcall DrawExplosionBoulderObject(GameObject*, void*)
{
	UnfinishedControllerFunction(0x00472d60);
}
void __fastcall ExplosionBoulderObjectSlot0x34(GameObject*, void*, LegoU32)
{
	UnfinishedControllerFunction(0x00472e20);
}
// Boulder physical-state slot +0x3c (table 0x00532df8).
// STUB: LEGORACERS2 0x00473ae0
void __cdecl ExplosionBoulderLifecycleSlot0x3c()
{
	UnfinishedControllerFunction(0x00473ae0);
}










