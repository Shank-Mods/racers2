#ifndef LR2_NETWORKAPPLAYER_H
#define LR2_NETWORKAPPLAYER_H

#include "core/application/applicationmessages.h"
#include "game/controller/gamecontroller.h"
#include "game/session/gamecontrollerplayers.h"
#include "game/session/gamecontrollersession.h"

typedef ApplicationCharacterQueue NetworkTextInputQueue;
DECOMP_SIZE_ASSERT(NetworkTextInputQueue, 0x8c);

struct NetworkChatState {
	void SendNetworkChatInput();
	void AdvanceNetworkChatHistory();
	NetworkChatState* InitializeNetworkChat();
	void ClearNetworkChatHistory();
	void ClearInput(); // 0x00495060
	void UpdateNetworkChat();
	LegoU16 m_input[24];
	LegoS32 m_inputLength;
	LegoU16 m_history[10][26];
	LegoU32 m_historyIndex;
	LegoU32 m_sender;
	LegoU32 m_changed;
	LegoU8 m_unk0x248[4];
	NetworkTextInputQueue m_queue;
};
DECOMP_SIZE_ASSERT(NetworkChatState, 0x2d8);
DECOMP_STATIC_ASSERT(offsetof(NetworkChatState, m_queue) == 0x24c);

// One network player (PS2 cNetworkControl's player data). m_key is the
// player's id (the DirectPlay service's record value), -1 for a free record.
// The car (0x2f4 bytes, a session player's m_carConfiguration) is stored from
// +0x40; GetCar() returns it.
struct NetworkPlayerRecord {
	LegoS32 m_key;                // +0x00
	GameControllerName m_name;    // +0x04
	LegoFloat m_absentTime;       // +0x18 seconds missing from the service's player list
	LegoU32 m_ready;              // +0x1c "loaded / ready" (host) or "finished" (race end)
	LegoU32 m_received;           // +0x20 bits: 1 name, 2 car, 4 character
	LegoFloat m_waitTime;         // +0x24 host: seconds from "start" until this player was ready
	LegoU32 m_waiting;            // +0x28 host: m_waitTime is running
	LegoU32 m_departureFrame;     // +0x2c input frame at which the player left, -1 if none
	LegoU32 m_characterParts[4];  // +0x30
	undefined m_unk0x40[0x64 - 0x40];
	GameControllerItem m_items[36];

	LegoU8* GetCar() { return (LegoU8*) this + 0x40; }
};
DECOMP_SIZE_ASSERT(NetworkPlayerRecord, 0x334);
DECOMP_STATIC_ASSERT(offsetof(NetworkPlayerRecord, m_ready) == 0x1c);
DECOMP_STATIC_ASSERT(offsetof(NetworkPlayerRecord, m_departureFrame) == 0x2c);
DECOMP_STATIC_ASSERT(offsetof(NetworkPlayerRecord, m_characterParts) == 0x30);
const LegoU32 g_networkCarBytes = 0x2f4;

// Game message ids (the first word of a message; the DirectPlay service's own
// messages are negative and never reach the game). See docs/wip/network.md.
enum NetworkMessageId {
	e_networkChat = 0x01,
	e_networkPlayerCar = 0x02,
	e_networkPlayerCharacter = 0x03,
	e_networkPlayerName = 0x04,
	e_networkReady = 0x0c,
	e_networkAllFinished = 0x0e,
	e_networkStartPressed = 0x15,
	e_networkRaceSetup = 0x16,
	e_networkGo = 0x17,
	e_networkPlayerLeft = 0x19,
	e_networkQuit = 0x1b,
	e_networkNextRace = 0x1c,
	e_networkRaceAgain = 0x1e,
	e_networkRequestPart = 0x29
};

// Message 0x16, sent by the host to everyone (itself included).
struct NetworkRaceSetupMessage {
	LegoU32 m_id;                // +0x00 0x16
	LegoS32 m_mode;              // +0x04 session m_mode
	LegoS32 m_world;             // +0x08 session m_selectedMode
	LegoS32 m_track;             // +0x0c
	LegoS32 m_laps;              // +0x10
	LegoU32 m_playerCount;       // +0x14
	LegoU32 m_playerIds[8];      // +0x18 in grid order
	LegoS32 m_circuitCount;      // +0x38 mode 2 only
	LegoS32 m_circuitWorlds[10]; // +0x3c
	LegoS32 m_circuitTracks[10]; // +0x64
	LegoS32 m_circuitLaps[10];   // +0x8c
	LegoS32 m_inputDelay;        // +0xb4 lock-step delay in input frames
	LegoU32 m_seed;              // +0xb8 the host's millisecond clock
};
DECOMP_SIZE_ASSERT(NetworkRaceSetupMessage, 0xbc);

// The session's player settings (GameControllerSession +0x4c, 0x344 each).
inline StartupPlayerSettings* GetNetworkSessionPlayer(LegoS32 p_index)
{
	return (StartupPlayerSettings*) ((LegoU8*) g_gameControllerSession + 0x4c + p_index * 0x344);
}

// The session's circuit (mode 2) list at GameControllerSession +0x1a6c, as
// the menus fill it (secondarymenuactions.cpp) and the next-race branch of
// SecondaryManager reads it.
struct NetworkSessionCircuit {
	LegoS32 m_count;      // +0x1a6c
	LegoS32 m_current;    // +0x1a70
	LegoU32 m_unk0x08;    // +0x1a74
	LegoS32 m_worlds[10]; // +0x1a78
	LegoS32 m_tracks[10]; // +0x1aa0
	LegoS32 m_laps[10];   // +0x1ac8
};
inline NetworkSessionCircuit* GetNetworkSessionCircuit()
{
	return (NetworkSessionCircuit*) ((LegoU8*) g_gameControllerSession + 0x1a6c);
}

struct NetworkPayloadTracker {
	void PruneNetworkPayloadKeys();
	LegoU32* AllocateNetworkPayloadKey();
	LegoU32 m_keys[128];
	LegoU8 m_active[128];
};
DECOMP_SIZE_ASSERT(NetworkPayloadTracker, 0x280);

// PS2 cNetworkControl. m_state 7 means "network play available" (retail
// never sets it; see docs/wip/network.md). m_menuState: 1 host, 2 client,
// 3 local game. m_sessionState is the host's state, m_discoveryState the
// client's (numbers in docs/wip/network.md).
// PS2 NetworkControl; called NetworkAppLayer before round 10.
struct NetworkControl : GameObject {
	LegoBool32 StartServer();
	LegoBool32 JoinMenuNetworkSession(LegoS32 p_selected);
	void LeaveMenuNetworkHost();
	void SendSecondaryNetworkContinue();
	void SendSecondaryNetworkNextRace();
	void SendSecondaryNetworkRestart();
	void StartMenuNetworkGame();
	void LeaveMenuNetworkBrowser();
	void RequestNetworkPlayerCharacter(LegoU32 p_key);
	void RequestNetworkPlayerCar(LegoU32 p_key);
	void RequestNetworkPlayerName(LegoU32 p_key);
	void SendNetworkPlayerCharacter(LegoS32 p_target);
	void SendNetworkPlayerCar(LegoS32 p_target);
	void SendNetworkPlayerName(LegoS32 p_target);
	void BroadcastNetworkRaceSetup();
	void BroadcastNetworkGo();
	void ScheduleNetworkPeerDeparture(LegoU32 p_key, LegoU32 p_delay);
	LegoBool32 PrepareNetworkGame(LegoFloat p_elapsed);
	void MaintainNetworkPlayers(LegoFloat p_elapsed);
	void ResetNetworkPlayers();
	void UpdateNetworkClient(LegoFloat p_elapsed);
	void UpdateNetworkHost(LegoFloat p_elapsed);
	LegoU32 CanEndNetworkRace();
	void MarkNetworkRacerFinished(LegoU32 p_networkId);
	NetworkControl(GameObjectTemplate* p_template);
	LegoU32 m_state; // 0x58
	LegoU32 m_menuState;
	LegoU32 m_sessionState;
	LegoU32 m_discoveryState;
	LegoFloat m_messageTime;
	undefined m_unk0x6c[0xb58 - 0x6c];
	LegoS32 m_discoveredSessionCount;
	CharBuffer24 m_serverName;
	NetworkChatState m_chat;
	LegoFloat m_discoveryTime;        // 0xe4c, also the general state timer
	NetworkPlayerRecord m_players[8]; // 0xe50
	LegoS32 m_raceMode;               // 0x27f0, host only
	LegoS32 m_raceWorld;              // 0x27f4
	LegoS32 m_raceTrack;              // 0x27f8
	LegoS32 m_raceLaps;               // 0x27fc
	LegoS32 m_playerCount;            // 0x2800, from the service's player list
	NetworkPayloadTracker m_payloads; // 0x2804
	LegoU32 m_chatActive;             // 0x2a84, the lobby's chat line is being typed
	LegoU32 m_hostLost;               // 0x2a88
	LegoS32 m_circuitCount;           // 0x2a8c
	LegoS32 m_circuitWorlds[10];      // 0x2a90
	LegoS32 m_circuitTracks[10];      // 0x2ab8
	LegoS32 m_circuitLaps[10];        // 0x2ae0
	LegoU32 m_seed;                   // 0x2b08, the race's random seed
};
DECOMP_SIZE_ASSERT(NetworkControl, 0x2b0c);
DECOMP_STATIC_ASSERT(offsetof(NetworkControl, m_raceMode) == 0x27f0);
DECOMP_STATIC_ASSERT(offsetof(NetworkControl, m_playerCount) == 0x2800);
DECOMP_STATIC_ASSERT(offsetof(NetworkControl, m_chatActive) == 0x2a84);
DECOMP_STATIC_ASSERT(offsetof(NetworkControl, m_circuitLaps) == 0x2ae0);
DECOMP_STATIC_ASSERT(offsetof(NetworkControl, m_seed) == 0x2b08);
DECOMP_STATIC_ASSERT(offsetof(NetworkControl, m_serverName) == 0xb5c);
DECOMP_STATIC_ASSERT(offsetof(NetworkControl, m_chat) == 0xb74);
DECOMP_STATIC_ASSERT(offsetof(NetworkControl, m_discoveryTime) == 0xe4c);
DECOMP_STATIC_ASSERT(offsetof(NetworkControl, m_players) == 0xe50);

struct NetworkAppLayerDispatch {
	GameObjectDispatchView::Destroy m_destroy;
	GameObjectDispatchView::TwoArguments m_applyChildTransform;
	GameObjectDispatchView::Action m_action0x08, m_action0x0c, m_initialize;
	GameObjectDispatchView::Value m_isActive;
	LegoU32(__fastcall* m_update)(GameObject*, void*, LegoFloat);
	GameObjectDispatchView::Action m_remove;
	GameObjectDispatchView::Value m_value0x20, m_value0x24;
	GameObjectDispatchView::Action m_action0x28, m_action0x2c, m_drawChild;
	GameObjectDispatchView::Update m_action0x34;
	GameObjectDispatchView::Value m_value0x38;
	GameObjectDispatchView::TwoArguments m_action0x3c;
	GameObjectDispatchView::Value m_value0x40;
	GameObjectDispatchView::ValueTwoArguments m_value0x44;
	GameObjectDispatchView::Update m_updateRegion, m_action0x4c;
	LegoU32(__fastcall* m_allocationSize)(GameObject*, void*);
};
DECOMP_SIZE_ASSERT(NetworkAppLayerDispatch, 0x54);
extern const NetworkAppLayerDispatch g_networkAppLayerDispatch;
GameObject* __fastcall ConstructNetworkAppLayer(void*, void*, GameObjectTemplate*);
#endif
