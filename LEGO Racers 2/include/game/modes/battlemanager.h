#ifndef LR2_BATTLEMANAGER_H
#define LR2_BATTLEMANAGER_H

#include "game/objects/gamemanager.h"

#include "decomp.h"
#include "types.h"

// The battle arena mode (PS2 BattleManager), stored in GameController +0x80:
// the racers start at full health; a racer whose car is wrecked is knocked
// out, and the last one left wins.

// One racer's standing, in session order.
struct BattleRacerRecord {
	LegoFloat m_score;    // 0x00, health fraction while in, then the knock-out order
	LegoU32 m_knockedOut; // 0x04
	LegoS32 m_place;      // 0x08, 1 for the leader; the race HUD shows it
};
DECOMP_SIZE_ASSERT(BattleRacerRecord, 0x0c);

class BattleManager : public GameObject {
public:
	BattleManager(GameObjectTemplate*);
	~BattleManager();
	void UpdateBattleInfo();
	GameObject* FindOpponent(GameObject* p_racer);
	void EndBattle(LegoU32 p_destroyTrack);
	void RestartBattle();
	void QuitBattle();
	LegoS32 GetRacerPlace(GameObject* p_racer);

	// m_state values.
	enum {
		e_stateSetUp = 0,       // resets the world, then "get ready"
		e_stateGetReady = 1,    // "get ready" for five seconds
		e_stateFight = 2,       // "fight" for a second
		e_stateFighting = 3,    // knocks out the wrecked racers
		e_stateOver = 4,        // the result for five seconds
		e_stateNetworkWait = 5, // network: waits for every machine
		e_stateResults = 6,     // any button opens the results menu
		e_stateLeft = 7,        // the results menu is open
		e_stateIdle = 8         // outside a battle
	};

	LegoS32 m_state;               // 0x58
	LegoFloat m_elapsed;           // 0x5c, seconds in the state
	BattleRacerRecord m_racers[8]; // 0x60
	LegoFloat m_nextKnockoutScore; // 0xc0, -1000 for the first racer out, then +100 each
};
DECOMP_SIZE_ASSERT(BattleManager, 0xc4);

#endif // LR2_BATTLEMANAGER_H
