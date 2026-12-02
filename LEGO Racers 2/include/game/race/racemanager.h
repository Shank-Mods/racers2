#ifndef LR2_RACEMANAGER_H
#define LR2_RACEMANAGER_H

#include "game/objects/gamemanager.h"

struct CheckPointSupervisor;
struct FoyerSceneResourceView;

// Runs a race (PS2 RaceManager). PrepareSelectedGameModeScene creates it as
// "Race Manager" when a race is selected and stores it in GameController
// +0x7c. Its update (retail 0x0040bb20) is a thirteen-state machine:
//    0 set the race up             1 wait for the start countdown
//    2 race                        3 attract-mode (demo) race
//    4 race over, wait 5 s         5 network: wait for every racer
//    6 wait for a button           7 run the end-of-race scene
//    8 results menu                9 demo fade-out, then quit
//   10, 11 idle (10 after construction and after the race ends)
//   12 build the credits roll, then set up again
struct RaceManager : GameObject {
	void LoadRaceStartSounds();
	void StopRaceStartSounds();
	void FinishSecondaryRace(LegoU32 p_continue);
	RaceManager(GameObjectTemplate* p_template);

	void AdjustStoryDifficulty();
	void UpdateCatchUp();
	void EndRace(LegoU32 p_destroyTrack);
	void QuitToBonusGame(LegoU32 p_bonus);
	FoyerSceneResourceView* GetEndOfRaceScript(LegoU32 p_won);
	LegoU32 IsBossSceneAllowed();
	void StopRacersAndWeapons();
	void SetCinematicsEnabled(LegoU32 p_enabled);

	LegoU32 m_state;                    // 0x58, 10 after construction
	LegoFloat m_time;                   // 0x5c, seconds in the current state
	LegoU32 m_replay;                   // 0x60, replays the recorded controls
	CheckPointSupervisor* m_checkPoints; // 0x64, "CP Supervisor Track %d"
	void* m_aiSupervisor;               // 0x68, "AI Supervisor Track %d"
	GameObject* m_startOfRace;          // 0x6c, "Start of Race Manager", created by the setup
	GameObject* m_winner;               // 0x70, the racer in first place
	FoyerSceneResourceView* m_endScript; // 0x74, the end-of-race scene, or NULL
	LegoU32 m_bossSceneAllowed;         // 0x78
};
DECOMP_SIZE_ASSERT(RaceManager, 0x7c);

#endif
