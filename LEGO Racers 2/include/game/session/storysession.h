#ifndef LR2_STORYSESSION_H
#define LR2_STORYSESSION_H

#include "decomp.h"
#include "game/controller/gamecontroller.h"
#include "types.h"

#include <stddef.h>

// Two cleared DWORDs at StorySession +0x1df4; their types and consumers are not
// recovered. Retail's clear uses a zeroed register, which neither integer nor
// float members at these offsets reproduce.
struct StorySessionPair {
	void Clear();

	LegoU32 m_first;  // +0x00
	LegoU32 m_second; // +0x04
};
DECOMP_SIZE_ASSERT(StorySessionPair, 0x08);

// The single-player adventure state owned through GameController +0x8c. Two of
// these (0x1e34 bytes each) form the saved-game record built at 0x00410fc0.
// The PS2 symbols call this data StoryData / StoryManager; names here are
// working names. Many callers still address it through raw offsets.
struct StorySession {
	void Reset();
	void ResetForNewGame();
	void UpdateSessionScale();
	void StartNewGame();
	LegoBool32 IsCreditsDue();
	LegoBool32 PlayStoryContinuationScript(LegoS32 p_story);
	void RecordRaceResult(GameObject* p_winner);

	LegoU32 m_active;                   // +0x0000, Reset sets 1
	LegoS32 m_playerCount;              // +0x0004
	GameControllerName m_names[2];      // +0x0008
	LegoU32 m_characters[2][4];         // +0x0030
	LegoU32 m_characterKinds[2];        // +0x0050
	GameControllerItemBlock m_cars[10]; // +0x0058, five per player
	LegoU32 m_unk0x1de0;                // Reset sets 0
	LegoS32 m_unk0x1de4;                // Reset sets -1
	LegoS32 m_mode;                     // +0x1de8, Reset sets 1
	LegoU32 m_unk0x1dec;                // Reset sets 10
	LegoU32 m_unk0x1df0;                // Reset sets 8
	StorySessionPair m_unk0x1df4;
	LegoU32 m_unk0x1dfc;
	LegoU32 m_unk0x1e00;
	GameControllerSelection m_trackLocks; // +0x1e04, PS2: TrackLockData
	LegoU32 m_unk0x1e24;
	LegoFloat m_unk0x1e28; // added to the session scale at 0x00411110
	LegoU32 m_magic;       // +0x1e2c, 0xb00bface
	LegoU32 m_unk0x1e30;
};
DECOMP_STATIC_ASSERT(offsetof(StorySession, m_names) == 0x08);
DECOMP_STATIC_ASSERT(offsetof(StorySession, m_characters) == 0x30);
DECOMP_STATIC_ASSERT(offsetof(StorySession, m_characterKinds) == 0x50);
DECOMP_STATIC_ASSERT(offsetof(StorySession, m_cars) == 0x58);
DECOMP_STATIC_ASSERT(offsetof(StorySession, m_unk0x1de0) == 0x1de0);
DECOMP_STATIC_ASSERT(offsetof(StorySession, m_mode) == 0x1de8);
DECOMP_STATIC_ASSERT(offsetof(StorySession, m_unk0x1df4) == 0x1df4);
DECOMP_STATIC_ASSERT(offsetof(StorySession, m_trackLocks) == 0x1e04);
DECOMP_STATIC_ASSERT(offsetof(StorySession, m_unk0x1e28) == 0x1e28);
DECOMP_STATIC_ASSERT(offsetof(StorySession, m_magic) == 0x1e2c);
DECOMP_SIZE_ASSERT(StorySession, 0x1e34);

#endif
