#ifndef LR2_RACEMANAGER_H
#define LR2_RACEMANAGER_H

#include "game/objects/gamemanager.h"

// Runs a race (PS2 RaceManager). PrepareSelectedGameModeScene creates it as
// "Race Manager" when a race is selected and stores it in GameController
// +0x7c. Its update (0x0040bb20) is a thirteen-state machine that is not
// recovered yet.
struct RaceManager : GameObject {
	RaceManager(GameObjectTemplate* p_template);

	LegoU32 m_state;           // 0x58, 10 after construction
	LegoFloat m_time;          // 0x5c, the update adds its argument
	LegoU32 m_unk0x60;         // 0x60
	void* m_unk0x64;           // 0x64
	LegoU32 m_unk0x68;         // 0x68
	GameObject* m_startOfRace; // 0x6c, "Start of Race Manager", created by the setup
	LegoU32 m_unk0x70;         // 0x70
	LegoU32 m_unk0x74;         // 0x74
	LegoU32 m_unk0x78;         // 0x78
};
DECOMP_SIZE_ASSERT(RaceManager, 0x7c);

#endif
