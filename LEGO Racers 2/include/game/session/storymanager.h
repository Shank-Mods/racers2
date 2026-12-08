#ifndef LR2_STORYMANAGER_H
#define LR2_STORYMANAGER_H

#include "decomp.h"
#include "game/session/storysession.h"
#include "types.h"

#include <stddef.h>

struct GameObject;

// The Adventure manager owned through GameController +0x8c (PS2 StoryManager),
// built at 0x00410fc0 in a 0x3c74-byte allocation. It holds the running story
// and a second copy that is exchanged with the saved game: saving copies the
// running story into it (0x00411740), loading fills it from the save file
// (0x00411700) and starting the loaded adventure copies it back (0x00411690).
struct StoryManager {
	GameControllerItemBlock* GetPlayerCar(LegoU32 p_player, LegoU32 p_carSet); // 0x00410bf0
	LegoBool32 RegisterGoldenBrick(GameObject* p_brick);                       // 0x004111b0
	void UnregisterGoldenBrick(GameObject* p_brick);                           // 0x00411230
	void CollectGoldenBrick(GameObject* p_brick);                              // 0x00411260
	LegoS32 GetBonusVortexState(GameObject* p_vortex);                         // 0x004112b0
	void ActivateBonusVortex(GameObject* p_vortex);                            // 0x004113e0
	LegoU32 NotifyBonusGameWon();                                              // 0x004114a0
	void IncrementModeProgress(LegoU32 p_mode);                                // 0x004114f0
	void RefreshProgressUnlocks();                                             // 0x00411520
	void StartLoadedAdventure();                                               // 0x00411690
	LegoBool32 LoadSavedAdventure(const void* p_data);                         // 0x00411700
	void CaptureAdventureForSave();                                            // 0x00411740
	LegoBool32 IsControllerBodyInputEnabled();                                 // 0x00411760
	void FinishSecondarySelection();                                           // 0x004117f0
	void SetExitAction(LegoU32 p_action);                                      // 0x00411e90
	LegoBool32 ActivateCheat(LegoU32 p_cheat);                                 // 0x00411eb0
	void GetFoyerTarget(LegoS32* p_sceneNameIndex, LegoS32* p_objectStateIndex); // 0x00411d40
	void CompleteFoyerSessionTransition();     // 0x00411e50, PS2 AtJumpPointNotTeleporting
	void ResetFoyerSceneState(LegoU32 p_mode); // 0x00411db0, PS2 TeleportToWorld

	StorySession m_current;        // +0x0000, the running adventure
	StorySession m_saved;          // +0x1e34, the copy exchanged with the saved game
	GameObject* m_goldenBricks[3]; // +0x3c68, the track's uncollected golden bricks
};
DECOMP_STATIC_ASSERT(offsetof(StoryManager, m_saved) == 0x1e34);
DECOMP_STATIC_ASSERT(offsetof(StoryManager, m_goldenBricks) == 0x3c68);
DECOMP_SIZE_ASSERT(StoryManager, 0x3c74);

#endif
