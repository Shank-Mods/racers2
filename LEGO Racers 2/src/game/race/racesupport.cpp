#include "game/race/racesupport.h"

#include "audio/service/audioservice.h"
#include "frontend/foyer/controllerfoyerlifecycle.h"
#include "frontend/secondary/secondarymanager.h"
#include "game/race/racemanager.h"
#include "game/recording/controllerrecordingservice.h"
#include "game/session/gamecontrollersession.h"
#include "game/session/storysession.h"
#include "game/state/gamerandom.h"
#include "game/weapons/weaponsmanager.h"
#include "game/world/checkpoints.h"
#include "input/controller/inputcontroller.h"
#include "memory/memoryheap.h"
#include "network/networkapplayer.h"
#include "network/networkdeferred.h"
#include "scene/camera/controllercamera.h"
#include "scene/effects/effectsmanager.h"

#include <stdio.h>

// Game controller, session and network routines used by the race manager
// (game/race/racemanager.cpp). They live in several retail units; they are
// kept together here, in address order.

struct ControllerSceneStack;
void __fastcall PopControllerSceneStack(ControllerSceneStack*, void*, const CharBuffer24*); // 49b2e0
void __fastcall RemoveControllerSceneStackObjects(ControllerSceneStack*, void*);           // 49b4d0
void __fastcall IgnoreAIObjectSleeping(void*, void*, LegoU32, LegoU32);                     // 489970

// Whether a person's racer holds one of p_mask's buttons (the high byte of
// its control word is the first byte), or the menu controls report button 1.
// PS2 BattleManager::CheckHumanRacersForButtonPress; the race manager calls
// it with itself in ECX, which is not used.
// STUB: LEGORACERS2 0x00406810
LegoU32 __fastcall IsAnyPlayerButtonPressed(void*, void*, LegoU32 p_mask)
{
	GameControllerSession* session = g_gameControllerSession;
	LegoS32 index;
	for (index = 0; index < (LegoS32) session->m_unk0x18; index++) {
		if (GetSessionPlayerKind(session, index) == 1) {
			const LegoU8* input = (const LegoU8*) GetCharacterControllerInput((void*) session->m_unk0x28[index], NULL, 1);
			LegoU32 buttons = (input[0] << 8) | input[1];
			if ((p_mask & buttons) != 0) {
				return 1;
			}
			session = g_gameControllerSession;
		}
	}
	return IsSecondaryButtonPressed(g_gameController.m_secondaryManager, NULL, 1);
}

// Sets every object up again for a race restart and rewinds the game's
// random streams to the race's start. PS2
// GameManager::ReinitialiseObjectsAndManagers.
// STUB: LEGORACERS2 0x004086e0
void __fastcall ReinitializeRaceObjects(GameController* p_controller, void*)
{
	GetGameManager()->ReinitializeAllObjects();
	ResetInGameManagers(p_controller, NULL);
	GameRandomState* random = GetGameRandomState();
	random->m_floatStreams[0].m_frame = random->m_checkpoint0;
	random->m_integerStreams[0].m_state = random->m_checkpoint1;
	random->m_unk0x48 = 1;
}

// PS2 GameManager::ResetInGameManagers.
// FUNCTION: LEGORACERS2 0x004091a0
void __fastcall ResetInGameManagers(GameController* p_controller, void*)
{
	GameObject* weapons = p_controller->m_weaponsManager;
	if (weapons != NULL) {
		DecompThiscallVoid(&weapons->m_vtable->m_initialize, weapons);
	}
	GameObject* effects = p_controller->m_effectsManager;
	if (effects != NULL) {
		DecompThiscallVoid(&effects->m_vtable->m_initialize, effects);
	}
	((EffectsManager*) p_controller->m_effectsManager)->m_flameTrails->Reset();
}

// Unloads a race, battle or bonus track: the racers, the HUD, the track's
// scene layers and the race manager. PS2 GameManager::DestroyTrack.
// STUB: LEGORACERS2 0x00409e50
void __fastcall DestroyTrack(GameController* p_controller, void*)
{
	if (p_controller->m_raceManager != NULL) {
		StopRaceStartSounds(p_controller->m_raceManager, NULL);
	}
	SetControllerFaceTexturesLoaded(p_controller, NULL, 0);
	LegoS32 index;
	for (index = (LegoS32) g_gameControllerSession->m_unk0x18 - 1; index >= 0; index--) {
		GameObject* racer = (GameObject*) g_gameControllerSession->m_unk0x28[index];
		if (racer != NULL) {
			DecompThiscallVoid(&racer->m_vtable->m_remove, racer);
			void* block = ((RaceRacer*) g_gameControllerSession->m_unk0x28[index])->m_ghost;
			if (block != NULL) {
				FreeHeapMemory(block);
			}
			racer = (GameObject*) g_gameControllerSession->m_unk0x28[index];
			if (racer != NULL) {
				DecompThiscall(&racer->m_vtable->m_destroy, racer, (LegoU32) 1);
			}
			g_gameControllerSession->m_unk0x28[index] = 0;
		}
	}
	AudioService* audio = GetAudioService(TRUE);
	audio->m_vtable->m_update(audio, NULL, (LegoU32) -1);
	GameObject* hud = (GameObject*) p_controller->m_unk0x88;
	DecompThiscallVoid(&hud->m_vtable->m_remove, hud);
	hud = (GameObject*) p_controller->m_unk0x88;
	if (hud != NULL) {
		DecompThiscall(&hud->m_vtable->m_destroy, hud, (LegoU32) 1);
	}
	p_controller->m_unk0x88 = NULL;
	RemoveControllerSceneStackObjects((ControllerSceneStack*) p_controller->m_unk0xdc, NULL);
	LegoChar layer[0x14];
	if (p_controller->m_state == 4) {
		sprintf(layer, "Track %d", g_gameControllerSession->m_track);
	}
	else if (p_controller->m_state == 5) {
		sprintf(layer, "Battle");
	}
	else {
		sprintf(layer, "Bonus");
	}
	CharBuffer24 layerName(layer);
	PopControllerSceneStack((ControllerSceneStack*) p_controller->m_unk0xdc, NULL, &layerName);
	CharBuffer24 staticName("Static");
	PopControllerSceneStack((ControllerSceneStack*) p_controller->m_unk0xdc, NULL, &staticName);
	GameObject* race = p_controller->m_raceManager;
	if (race != NULL) {
		DecompThiscallVoid(&race->m_vtable->m_remove, race);
		race = p_controller->m_raceManager;
		if (race != NULL) {
			DecompThiscall(&race->m_vtable->m_destroy, race, (LegoU32) 1);
		}
		p_controller->m_raceManager = NULL;
	}
}

// Whether the racer's controller records its input (for the replay). PS2
// GameManager::SetHumanInputRecorded.
// FUNCTION: LEGORACERS2 0x0040a150
void __fastcall SetRacerInputRecorded(GameController* p_controller, void*, GameObject* p_racer, LegoU32 p_record)
{
	LegoS32 index = ((RaceRacer*) p_racer)->m_controllerIndex;
	if (index < 8) {
		p_controller->m_controllers[index]->m_recordInput = p_record;
	}
}

// The store matching GetControllerTrackScore (0x0040afc0).
// FUNCTION: LEGORACERS2 0x0040af60
void __fastcall SetControllerTrackScore(
	void* p_scores,
	void*,
	LegoU32 p_world,
	LegoU32 p_track,
	const GameControllerScore* p_score
)
{
	*(GameControllerScore*) ((LegoU8*) p_scores + (p_world * 5 + p_track) * 0x18 - 0x18) = *p_score;
}

// The store matching GetControllerWorldScore (0x0040afe0): the best bonus
// game times, two per world.
// FUNCTION: LEGORACERS2 0x0040af90
void __fastcall SetControllerWorldScore(
	void* p_scores,
	void*,
	LegoU32 p_world,
	LegoU32 p_index,
	const GameControllerScore* p_score
)
{
	*(GameControllerScore*) ((LegoU8*) p_scores + (p_index + p_world * 2 + 0x32) * 0x18) = *p_score;
}

// Whether any of the three menu controllers pressed one of p_mask's buttons
// this frame. PS2 SecondaryManager::GetButtonPressed.
// STUB: LEGORACERS2 0x00429060
LegoU32 __fastcall IsSecondaryButtonPressed(GameObject* p_manager, void*, LegoU32 p_mask)
{
	SecondaryManager* manager = (SecondaryManager*) p_manager;
	manager->m_unk0x78->Refresh(0xffffffff);
	LegoU32 slot;
	for (slot = 0; slot <= 2; slot++) {
		if (manager->m_unk0x78->IsSlotEnabled(slot) &&
			(manager->m_unk0x78->GetSlot(slot)->m_resourceChangeMask & p_mask) != 0) {
			return 1;
		}
	}
	return 0;
}

// Finds the racer in first place and counts the result: single races (mode
// 2) count races and, off the network, the first player's wins; the story
// (mode 6) records its progress.
// STUB: LEGORACERS2 0x0042a7e0
GameObject* __fastcall RecordRaceWinner(GameObject*, void*)
{
	GameControllerSession* session = g_gameControllerSession;
	GameObject* winner = NULL;
	LegoS32 index;
	for (index = 0; index < (LegoS32) session->m_unk0x18; index++) {
		RaceRacer* racer = (RaceRacer*) session->m_unk0x28[index];
		if (racer->m_progress->m_place == 1) {
			winner = racer;
			break;
		}
	}
	switch (session->m_mode) {
	case 2:
		if (session->m_unk0x00 != 2 && winner == (GameObject*) session->m_unk0x28[0]) {
			(*(LegoS32*) ((LegoU8*) session + 0x1a74))++;
			session = g_gameControllerSession;
		}
		(*(LegoS32*) ((LegoU8*) session + 0x1a70))++;
		break;
	case 6:
		((StorySession*) g_gameController.m_unk0x8c)->RecordRaceResult(winner);
		break;
	}
	return winner;
}

// Hands a racer to a controller kind (2 = the computer); a racer newly given
// to the computer wakes its AI object. PS2 LegoRacer::SetRacerControl.
// STUB: LEGORACERS2 0x00449640
void __fastcall SetNetworkRacerState(void* p_racer, void*, LegoU32 p_control)
{
	RaceRacer* racer = (RaceRacer*) p_racer;
	if (racer->m_control != 2 && p_control == 2) {
		GameObject* ai = GetAISupervisorObject(racer->m_aiSupervisor, NULL, racer->m_mobile);
		typedef void(__fastcall * AIObjectAction)(GameObject*, void*);
		DecompThiscallVoid((const AIObjectAction*) ((const LegoU8*) ai->m_vtable + 0x58), ai);
	}
	racer->m_control = p_control;
	if (g_gameController.m_state != 3) {
		IgnoreAIObjectSleeping(racer->m_aiSupervisor, NULL, (LegoU32) racer->m_mobile, 0);
	}
}

// Calls slot +0x60 of every weapon whose state is not 0. PS2
// WeaponsManager::DeActivateAllWeapons.
// FUNCTION: LEGORACERS2 0x004907f0
void __fastcall DeactivateAllWeapons(GameObject* p_manager, void*)
{
	WeaponsManager* manager = (WeaponsManager*) p_manager;
	LegoS32 index;
	for (index = 0; index < manager->m_weaponCount; index++) {
		GameObject* weapon = manager->m_weapons[index];
		if (*(LegoU32*) ((LegoU8*) weapon + 0x184) != 0) {
			typedef void(__fastcall * WeaponAction)(GameObject*, void*);
			DecompThiscallVoid((const WeaponAction*) ((const LegoU8*) weapon->m_vtable + 0x60), weapon);
		}
	}
}

// Marks a network racer finished (as host); when it is the local player the
// session moves on. PS2 NetworkControl::NetworkRacerFinished.
// STUB: LEGORACERS2 0x00494d10
void __fastcall MarkNetworkRacerFinished(NetworkAppLayer* p_network, void*, LegoU32 p_networkId)
{
	LegoS32 index;
	for (index = 0; index < 8; index++) {
		if ((LegoU32) p_network->m_players[index].m_key == p_networkId) {
			break;
		}
	}
	if (index == 8) {
		index = -1;
	}
	if (p_network->m_menuState == 2) {
		*(LegoU32*) ((LegoU8*) &p_network->m_players[index] + 0x1c) = 1;
	}
	if (p_networkId ==
		g_controllerRecordingService->m_vtable->m_getCurrentRecordValue(g_controllerRecordingService, NULL)) {
		if (p_network->m_menuState == 1) {
			p_network->m_sessionState = 8;
			return;
		}
		p_network->m_discoveryState = 10;
	}
}

// Whether every other network racer has finished (or the session ended);
// clears the finished marks when it returns 1. PS2 NetworkControl::CanEndRace.
// FUNCTION: LEGORACERS2 0x00494d80
LegoU32 __fastcall CanEndNetworkRace(NetworkAppLayer* p_network, void*)
{
	LegoS32 finished = 0;
	LegoS32 index;
	for (index = 0; index < 8; index++) {
		if (*(LegoU32*) ((LegoU8*) &p_network->m_players[index] + 0x1c) != 0) {
			finished++;
		}
	}
	if (finished != *(LegoS32*) ((LegoU8*) p_network + 0x2800) - 1 &&
		*(LegoU32*) ((LegoU8*) p_network + 0x2a88) == 0) {
		return 0;
	}
	LegoS32 player;
	for (player = 0; player < 8; player++) {
		*(LegoU32*) ((LegoU8*) &p_network->m_players[player] + 0x1c) = 0;
	}
	return 1;
}
