#include "audio/service/audioservice.h"
#include "frontend/foyer/foyermanager.h"
#include "frontend/secondary/secondarydeferred.h"
#include "frontend/secondary/secondarymanager.h"
#include "game/controller/gamecontrollerinitialization.h"
#include "game/modes/controllerdeferred.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/race/racesupport.h"
#include "game/recording/controllerrecordingservice.h"
#include "game/runtime/gameframe.h"
#include "game/session/gamecontrollersession.h"
#include "input/service/inputdeviceservice.h"
#include "memory/memoryheap.h"
#include "network/networkapplayer.h"
#include "network/networkdeferred.h"

#include <new>
#include "game/weapons/weaponsmanager.h"

// The battle arena mode (PS2 BattleManager): the racers start at full
// health; a racer whose car is wrecked is knocked out, and the last one left
// wins.

// One racer's standing, in session order.
struct BattleRacerRecord {
	LegoFloat m_score;    // 0x00, health fraction while in, then the knock-out order
	LegoU32 m_knockedOut; // 0x04
	LegoS32 m_place;      // 0x08, 1 for the leader; the race HUD shows it
};
DECOMP_SIZE_ASSERT(BattleRacerRecord, 0x0c);

struct BattleManager : GameObject {
	LegoU32 m_state;                // 0x58: 0 setup, 1 get ready, 2 fight, 3 fighting, 4 over,
	                                // 5 network wait, 6 results, 7 left, 8 idle
	LegoFloat m_elapsed;            // 0x5c, seconds in the state
	BattleRacerRecord m_racers[8];  // 0x60
	LegoFloat m_nextKnockoutScore;  // 0xc0, -1000 for the first racer out, then +100 each
	BattleManager(GameObjectTemplate*);
	~BattleManager();
	void UpdateBattleInfo();
	void EndBattle(LegoU32 p_destroyTrack);
};
DECOMP_SIZE_ASSERT(BattleManager, 0xc4);
static LegoU32 __fastcall GetBattleManagerSize(GameObject*, void*);
static GameObject* __fastcall DestroyBattleManager(GameObject*, void*, LegoU32);
static LegoU32 __fastcall UpdateBattleManager(GameObject*, void*, LegoU32);
                       // 4095b0
void __fastcall StopControllerCdTrack(GameController*, void*);                                // 40a3b0
void __fastcall ReleaseSecondaryObject8c(void*, void*);                                       // 423a00
void __fastcall InitializeSecondaryMessage(void*, void*, LegoU32, const LegoFloat*, LegoFloat); // 423a30
void __fastcall EnterSecondaryManagerMode(GameObject*, void*, LegoU32);                       // 427d90
void __fastcall PrepareFoyerSceneSelection(void*, void*, GameObject*);                        // 433050
void __fastcall ResetFoyerSceneStateObjects(GameObject*, void*);                              // 433090
void __fastcall ApplyFoyerSceneStateMode(GameObject*, void*, LegoU32);                        // 4496a0
struct BattleManagerDispatch {
	GameObjectDispatchView m_object;
	GameObjectDispatchView::Value m_size;
};
// Retail52f444, complete21-slotinterface.
// GLOBAL: LEGORACERS2 0x0052f444
extern const BattleManagerDispatch g_battleManagerDispatch = {
	{&DestroyBattleManager,       &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,         &GameObjectBaseNoOp,
	 &FoyerManagerInitialize,     &GameObjectBaseTrue,
	 &UpdateBattleManager,        &GameObjectBaseRemove,
	 &GameObjectBaseZero,         &GameObjectBaseZero,
	 &GameObjectBaseNoOp,         &GameObjectBaseNoOp,
	 &GameObjectBaseDrawChild,    &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,         &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,         &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion, &GameObjectBaseNoOpOneArgument},
	&GetBattleManagerSize
};

static inline RaceRacer* GetBattleRacer(LegoS32 p_index)
{
	return (RaceRacer*) g_gameControllerSession->m_unk0x28[p_index];
}

static inline LegoS32 GetBattleRacerCount()
{
	return (LegoS32) g_gameControllerSession->m_unk0x18;
}

static inline void* GetBattleMessageBox()
{
	return ((SecondaryManager*) g_gameController.m_secondaryManager)->m_unk0x8c;
}

// Shows message p_message at (0.5, p_y), scale 0.8.
static inline void ShowBattleMessage(LegoU32 p_message, LegoFloat p_y)
{
	LegoFloat position[2];
	position[0] = 0.5f;
	position[1] = p_y;
	InitializeSecondaryMessage(GetBattleMessageBox(), NULL, p_message, position, 0.8f);
}

static inline NetworkAppLayer* GetBattleNetwork()
{
	return (NetworkAppLayer*) g_gameController.m_networkApp;
}

// FUNCTION: LEGORACERS2 0x00406040
BattleManager::BattleManager(GameObjectTemplate* p_template) : GameObject(e_gameObjectClass9, p_template, NULL)
{
	m_state = 8;
	m_vtable = &g_battleManagerDispatch.m_object;
}
GameObject* __fastcall ConstructBattleManager(void* p_storage, void*, GameObjectTemplate* p_template)
{
	return new (p_storage) BattleManager(p_template);
}
// FUNCTION: LEGORACERS2 0x00406070
static LegoU32 __fastcall GetBattleManagerSize(GameObject*, void*)
{
	return 0xc4;
}
// FUNCTION: LEGORACERS2 0x00406080
static GameObject* __fastcall DestroyBattleManager(GameObject* p_object, void*, LegoU32 p_flags)
{
	((BattleManager*) p_object)->~BattleManager();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}
// FUNCTION: LEGORACERS2 0x004060a0
BattleManager::~BattleManager()
{
	m_vtable = &g_battleManagerDispatch.m_object;
}

// Slot +0x18; the argument is the frame time in seconds. PS2
// BattleManager::UpdateObject. Construction leaves it idle (state 8) until
// the menu restarts the battle (state 0).
// STUB: LEGORACERS2 0x004060b0
static LegoU32 __fastcall UpdateBattleManager(GameObject* p_object, void*, LegoU32 p_frame)
{
	BattleManager* manager = (BattleManager*) p_object;
	LegoFloat elapsed = *(LegoFloat*) &p_frame + manager->m_elapsed;
	manager->m_elapsed = elapsed;
	switch (manager->m_state) {
	case 0: {
		// Set up: reset the world, freeze the racers at full health, show
		// "get ready" (0x153) and start the music.
		GetInitializedSimulationScheduler()->Reset(0);
		g_gameController.ReinitializeRaceObjects();
		if (g_gameControllerSession->m_unk0x00 == 2) {
			DecompThiscallVoid(&g_controllerRecordingService->m_vtable->m_clearOrSetMode, g_controllerRecordingService, 1);
		}
		BattleRacerRecord* record = manager->m_racers;
		LegoS32 index;
		for (index = 0; index < GetBattleRacerCount(); index++, record++) {
			g_gameController.SetRacerInputRecorded(GetBattleRacer(index), 1);
			DecompThiscallFunctionVoid(&ApplyFoyerSceneStateMode, GetBattleRacer(index), 1);
			record->m_score = 100.0f;
			record->m_knockedOut = 0;
			record->m_place = 1;
		}
		manager->m_nextKnockoutScore = -1000.0f;
		for (index = 0; index < GetBattleRacerCount(); index++) {
			RaceRacer* racer = GetBattleRacer(index);
			if (racer->m_control == 1) {
				DecompThiscallFunctionVoid(&PrepareFoyerSceneSelection, g_gameController.m_unk0x88, racer);
			}
		}
		AudioService* audio = GetAudioService(TRUE);
		DecompThiscallVoid(&audio->m_vtable->m_setMusicEnabled, audio, 0);
		g_gameController.PrepareControllerSceneChildren();
		manager->m_state = 1;
		manager->m_elapsed = 0.0f;
		ShowBattleMessage(0x153, 0.5f);
		DecompThiscallFunctionVoid(&StartControllerMusic, &g_gameController, 1, 1);
		GetInitializedSimulationScheduler()->Reset(0);
		return 1;
	}
	case 1: {
		// "Get ready" for five seconds, then release the racers ("fight",
		// 0x154; retail shows it once per racer).
		manager->UpdateBattleInfo();
		if (manager->m_elapsed < 5.0f) {
			break;
		}
		manager->m_elapsed = 0.0f;
		manager->m_state = 2;
		LegoS32 index;
		for (index = 0; index < GetBattleRacerCount(); index++) {
			DecompThiscallFunctionVoid(&ApplyFoyerSceneStateMode, GetBattleRacer(index), 0);
			ShowBattleMessage(0x154, 0.5f);
		}
		DecompThiscallFunctionVoid(&StartControllerMusic, &g_gameController, 1, 2);
		g_inputService->m_vtable->poll(g_inputService, NULL, 1);
		return 1;
	}
	case 2:
		// The "fight" message stays up for a second.
		if (elapsed >= 1.0f) {
			manager->m_elapsed = 0.0f;
			manager->m_state = 3;
			DecompThiscallFunctionVoid(&ReleaseSecondaryObject8c, GetBattleMessageBox());
		}
		// fall through
	case 3: {
		// Knock out the racers whose action is no longer 1 (driving); when
		// one or none is left the battle is over.
		LegoS32 out = 0;
		BattleRacerRecord* record = manager->m_racers;
		LegoS32 index;
		for (index = 0; index < GetBattleRacerCount(); index++, record++) {
			if (GetBattleRacer(index)->m_action == 1) {
				continue;
			}
			if (record->m_knockedOut == 0) {
				record->m_knockedOut = 1;
				record->m_score = manager->m_nextKnockoutScore;
				manager->m_nextKnockoutScore += 100.0f;
				DecompThiscallFunctionVoid(&SetNetworkRacerState, GetBattleRacer(index), 2);
				g_gameController.SetRacerInputRecorded(GetBattleRacer(index), 0);
				NetworkAppLayer* network = GetBattleNetwork();
				if ((network->m_sessionState >= 7 && network->m_sessionState < 10) ||
					(network->m_discoveryState >= 9 && network->m_discoveryState < 12)) {
					network->MarkNetworkRacerFinished(GetBattleRacer(index)->m_networkId);
				}
			}
			out++;
		}
		manager->UpdateBattleInfo();
		if (out < GetBattleRacerCount() - 1) {
			break;
		}
		manager->m_state = 4;
		manager->m_elapsed = 0.0f;
		g_inputService->m_vtable->poll(g_inputService, NULL, 0);
		record = manager->m_racers;
		for (index = 0; index < GetBattleRacerCount(); index++, record++) {
			if (record->m_knockedOut == 0) {
				DecompThiscallFunctionVoid(&SetNetworkRacerState, GetBattleRacer(index), 2);
				g_gameController.SetRacerInputRecorded(GetBattleRacer(index), 0);
			}
		}
		if (g_gameControllerSession->m_unk0x00 != 2) {
			// Split screen: message 0x210 over the bottom half when the first
			// player was knocked out, otherwise over the top half.
			ShowBattleMessage(0x210, manager->m_racers[0].m_knockedOut != 0 ? 0.75f : 0.25f);
			return 1;
		}
		// Network: this machine's player (m_player 1) lost (0x211) or won
		// (0x210).
		LegoS32 local = out;
		for (index = 0; index < GetBattleRacerCount(); index++) {
			if (GetBattleRacer(index)->m_player == 1) {
				local = index;
			}
		}
		(GetBattleNetwork())->MarkNetworkRacerFinished(GetBattleRacer(local)->m_networkId);
		if (manager->m_racers[local].m_knockedOut != 0) {
			ShowBattleMessage(0x211, 0.5f);
		}
		else {
			ShowBattleMessage(0x210, 0.5f);
		}
		if (GetBattleNetwork()->m_menuState == 1) {
			manager->m_state = 5;
			return 1;
		}
		break;
	}
	case 4:
		// The result stays up for five seconds.
		if (elapsed < 5.0f) {
			break;
		}
		if (g_gameControllerSession->m_unk0x00 == 2 && GetBattleNetwork()->m_menuState == 2) {
			manager->m_state = 7;
			manager->m_elapsed = 0.0f;
			return 1;
		}
		manager->m_state = 6;
		manager->m_elapsed = 0.0f;
		return 1;
	case 5:
		// Network: wait until every machine has finished.
		if ((GetBattleNetwork())->CanEndNetworkRace() == 0) {
			break;
		}
		manager->m_elapsed = 0.0f;
		manager->m_state = 4;
		g_inputService->m_vtable->poll(g_inputService, NULL, 0);
		return 1;
	case 6: {
		// Any button: the results menu.
		if (DecompThiscallFunction(&IsAnyPlayerButtonPressed, manager, 0xffffffff) == 0) {
			break;
		}
		DecompThiscallFunctionVoid(&ReleaseSecondaryObject8c, GetBattleMessageBox());
		DecompThiscallFunctionVoid(&ResetFoyerSceneStateObjects, (GameObject*) g_gameController.m_unk0x88);
		DecompThiscallFunctionVoid(&EnterSecondaryManagerMode, g_gameController.m_secondaryManager, 0x29);
		manager->m_state = 7;
		LegoS32 index;
		for (index = 0; index < GetBattleRacerCount(); index++) {
			DecompThiscallFunctionVoid(&ApplyFoyerSceneStateMode, GetBattleRacer(index), 1);
		}
		break;
	}
	}
	return 1;
}

// Racers still in score their car's health fraction (the mobile's +0x2bc
// over +0x2b0); then the places go by score, highest first, which puts the
// knocked-out racers last, the first one out last of all.
// STUB: LEGORACERS2 0x00406710
void BattleManager::UpdateBattleInfo()
{
	BattleRacerRecord* record = m_racers;
	LegoS32 index;
	for (index = 0; index < GetBattleRacerCount(); index++, record++) {
		record->m_place = -1;
		if (record->m_knockedOut == 0) {
			LegoU8* mobile = (LegoU8*) GetBattleRacer(index)->m_mobile;
			record->m_score = *(LegoFloat*) (mobile + 0x2bc) / *(LegoFloat*) (mobile + 0x2b0);
		}
	}
	LegoS32 place = 1;
	for (;;) {
		LegoFloat best = -1100.0f;
		LegoS32 chosen = 0;
		LegoBool32 found = FALSE;
		record = m_racers;
		for (index = 0; index < GetBattleRacerCount(); index++, record++) {
			if (record->m_place < 0 && best < record->m_score) {
				best = record->m_score;
				chosen = index;
				found = TRUE;
			}
		}
		if (!found) {
			break;
		}
		m_racers[chosen].m_place = place;
		place++;
	}
}

// The racer that is not p_racer (the last such in the session list): the
// two-player battle's opponent.
// STUB: LEGORACERS2 0x004067e0
GameObject* __fastcall FindBattleOpponent(GameObject*, void*, GameObject* p_racer)
{
	GameControllerSession* session = GetGameControllerSession();
	GameObject* opponent = NULL;
	for (LegoS32 index = 0; index < (LegoS32) session->m_unk0x18; ++index) {
		GameObject* racer = (GameObject*) session->m_unk0x28[index];
		if (racer != p_racer) {
			opponent = racer;
		}
	}
	return opponent;
}

// Leaves the battle: clears the message and the HUDs, stops recording, puts
// every racer back in its car and freezes it, goes idle (state 8), switches
// the weapons off, optionally unloads the track, and stops the CD music.
// PS2 BattleManager::EndBattle.
// FUNCTION: LEGORACERS2 0x00406880
void BattleManager::EndBattle(LegoU32 p_destroyTrack)
{
	DecompThiscallFunctionVoid(&ReleaseSecondaryObject8c, GetBattleMessageBox());
	DecompThiscallFunctionVoid(&ResetFoyerSceneStateObjects, (GameObject*) g_gameController.m_unk0x88);
	if (g_gameControllerSession->m_unk0x00 == 2) {
		DecompThiscallVoid(&g_controllerRecordingService->m_vtable->m_clearOrSetMode, g_controllerRecordingService, 0);
	}
	LegoS32 index;
	for (index = 0; index < GetBattleRacerCount(); index++) {
		RaceRacer* racer = GetBattleRacer(index);
		DecompThiscallVoid(&((const RaceRacerDispatch*) racer->m_vtable)->m_enterCar, racer);
		DecompThiscallFunctionVoid(&ApplyFoyerSceneStateMode, GetBattleRacer(index), 1);
	}
	m_state = 8;
	((WeaponsManager*) g_gameController.m_weaponsManager)->DeactivateAllWeapons();
	if (p_destroyTrack != 0) {
		g_gameController.DestroyTrack();
	}
	DecompThiscallFunctionVoid(&StopControllerCdTrack, &g_gameController);
}

// The menu's "restart": end the battle, keep the track, set up again, and
// call the audio service's slot +0x50 with 2. PS2 BattleManager::RestartBattle.
// STUB: LEGORACERS2 0x00406930
void __fastcall RestartSecondaryBattle(void* p_manager, void*)
{
	BattleManager* manager = (BattleManager*) p_manager;
	manager->EndBattle(0);
	manager->m_state = 0;
	AudioService* audio = GetAudioService(TRUE);
	DecompThiscallVoid(&audio->m_vtable->m_unk0x50, audio, 2);
}

// The menu's "quit": end the battle, unload the track and put the game
// controller in state 2 (back to the menus). PS2 BattleManager::QuitBattle.
// FUNCTION: LEGORACERS2 0x00406960
void __fastcall FinishSecondaryBattle(void* p_manager, void*)
{
	((BattleManager*) p_manager)->EndBattle(1);
	g_gameController.m_state = 2;
	g_gameController.m_stateStarted = 0;
}

// The battle's per-racer word at +0x68 (12 bytes per session racer), 0 for
// a racer not in the session. The race HUD shows it as the place.
// FUNCTION: LEGORACERS2 0x00406980
LegoS32 __fastcall GetBattleRacerPlace(GameObject* p_manager, void*, GameObject* p_racer)
{
	GameControllerSession* session = GetGameControllerSession();
	for (LegoS32 index = 0; index < (LegoS32) session->m_unk0x18; ++index) {
		if ((GameObject*) session->m_unk0x28[index] == p_racer) {
			return *(LegoS32*) ((LegoU8*) p_manager + 0x68 + index * 12);
		}
	}
	return 0;
}
