// Fork code, not in retail: LAN network play, behind the "/network" option.
// No retail address; without "/network" nothing here changes the game.
//
// The PC release carries most of the network game (PS2 cNetworkControl,
// network/networkapplayer.cpp, and the DirectPlay 8 service in
// game/recording/controllerrecordingservice.cpp) but never switches it on:
// nothing initialises the service, nothing sets NetworkAppLayer::m_state to
// 7 (which the 2 PLAYER menu needs before it offers "network"), the receiver
// for the game's own messages was not linked into the PC executable, and the
// host's state stops after sending the race setup and "go". This file adds
// those parts. Message ids and layouts: docs/wip/network.md.
//
// State flow (host m_sessionState / client m_discoveryState):
//   lobby           host 2              client 4
//   start pressed   0x15 -> host 3      0x15 -> client 5 (exchange data)
//   data ready      host 4 (waits for every 0x0c)   client 6
//   race setup      0x16 -> host 5      0x16 -> client 7 (load the track)
//   track loaded    host 6 (waits for every 0x0c)   client 8
//   go              host 7 (fork)       0x17 -> client 9 (race)
//   own racer done  host 8              client 10, then 11 (sent 0x0e)
//   quit / next / again (0x1b / 0x1c / 0x1e) from the results menu

#include "core/application/commandline.h"
#include "frontend/secondary/secondarydeferred.h"
#include "frontend/secondary/secondarymanager.h"
#include "game/modes/battlemanager.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/recording/controllerrecordingservice.h"
#include "input/controller/inputcontrollermanager.h"
#include "network/networkdeferred.h"
#include "network/networkfork.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "game/race/racemanager.h"

void __fastcall BeginMenuTransition(GameObject*, void*, LegoU32);

// A line for the tester in %TEMP%\lr2-network.log, prefixed with the process
// id (two copies on one PC share the file). The game's own diagnostics
// (PrintDiagnostic) go nowhere in the PC build.
static void LogNetwork(const LegoChar* p_format, ...)
{
	LegoChar line[512];
	sprintf(line, "[%lu] ", GetCurrentProcessId());
	LegoU32 prefix = strlen(line);
	va_list arguments;
	va_start(arguments, p_format);
	_vsnprintf(line + prefix, sizeof(line) - prefix - 2, p_format, arguments);
	va_end(arguments);
	line[sizeof(line) - 2] = '\0';
	strcat(line, "\n");
	LegoChar path[MAX_PATH];
	DWORD length = GetTempPathA(sizeof(path), path);
	if (length == 0 || length + 16 >= sizeof(path)) {
		return;
	}
	strcat(path, "lr2-network.log");
	FILE* file = fopen(path, "a");
	if (file == NULL) {
		return;
	}
	fputs(line, file);
	fclose(file);
}

// Sizes for ControllerRecordingService::Initialize (0x004b1550). The packet
// pool has a quarter of small (medium / 2), half medium and a quarter of
// large packets; the largest game message is the 0x2fc-byte car.
static const ControllerRecordingServiceSettings g_networkServiceSettings = {
	8,       // players (the menus and records allow eight)
	5,       // sessions in the join list (the menu shows five)
	16,      // devices
	16,      // service providers
	128,     // packets in the send pool
	256,     // send tracking entries
	0x400,   // large packet payload bytes
	0x100,   // medium packet payload bytes
	0,       // unused by Initialize
	0x20000, // receive queue bytes
};

// The game state object a race or battle runs in (+0x58, 0 starts it).
struct NetworkStateObject : GameObject {
	LegoU32 m_state;
};

static inline NetworkAppLayer* GetNetwork()
{
	return (NetworkAppLayer*) g_gameController.m_networkApp;
}

static inline LegoS32 FindPlayerRecord(NetworkAppLayer* p_network, LegoS32 p_key)
{
	for (LegoS32 index = 0; index < 8; ++index) {
		if (p_network->m_players[index].m_key == p_key) {
			return index;
		}
	}
	return -1;
}

static inline LegoU32 GetMyPlayerId()
{
	ControllerRecordingService* service = g_controllerRecordingService;
	return service->m_vtable->m_getCurrentRecordValue(service, NULL);
}

// Whether my own record holds name, car and character (NetworkControlGetMyDataFromGameManager).
static LegoBool32 IsMyDataReady(NetworkAppLayer* p_network)
{
	LegoS32 index = FindPlayerRecord(p_network, (LegoS32) GetMyPlayerId());
	return index >= 0 && p_network->m_players[index].m_received == 7;
}

static inline void ClearPlayerReadyFlags(NetworkAppLayer* p_network)
{
	for (LegoS32 index = 0; index < 8; ++index) {
		p_network->m_players[index].m_ready = 0;
	}
}

// Starts the loaded race or battle: what GameController's update does for
// a local game (race / battle manager state 0), which it skips in network
// play so that every machine starts on "go".
static inline void StartNetworkRace()
{
	GameObject* manager =
		g_gameControllerSession->m_mode == 3 ? g_gameController.m_battleManager : g_gameController.m_raceManager;
	((NetworkStateObject*) manager)->m_state = 0;
}

// Back to the race on every machine after "again" / "next race".
static inline void ResumeNetworkRacing(NetworkAppLayer* p_network)
{
	ClearPlayerReadyFlags(p_network);
	if (p_network->m_menuState == 1) {
		p_network->m_sessionState = 7;
	}
	else {
		p_network->m_discoveryState = 9;
	}
}

static inline void ReceiveChat(NetworkAppLayer* p_network, const LegoU32* p_message)
{
	// {1, WCHAR text[24]}: "ABC: text", already formatted by the sender.
	NetworkChatState* chat = &p_network->m_chat;
	if (++chat->m_historyIndex == 10) {
		chat->m_historyIndex = 0;
	}
	memcpy(chat->m_history[chat->m_historyIndex], p_message + 1, 24 * sizeof(LegoU16));
	chat->m_changed = 1;
}

// Name (4), car (2) or character (3) of player p_sender. A broadcast copy
// (sent when a client joins) is answered with my own part, sent to that
// player alone, so that the lobby shows everybody without waiting for the
// requests of PrepareNetworkGame.
static void ReceivePlayerPart(NetworkAppLayer* p_network, const LegoU32* p_message, LegoU32 p_sender)
{
	LegoS32 index = FindPlayerRecord(p_network, (LegoS32) p_sender);
	if (index < 0) {
		return; // not in the player list yet; PrepareNetworkGame asks again
	}
	NetworkPlayerRecord* record = &p_network->m_players[index];
	LegoU32 directed;
	switch (p_message[0]) {
	case e_networkPlayerName:
		record->m_name = *(const GameControllerName*) (p_message + 1);
		record->m_received |= 1;
		directed = p_message[1 + sizeof(GameControllerName) / 4];
		if (directed == 0 && IsMyDataReady(p_network)) {
			p_network->SendNetworkPlayerName(p_sender);
		}
		break;
	case e_networkPlayerCar:
		memcpy(record->GetCar(), p_message + 1, g_networkCarBytes);
		record->m_received |= 2;
		directed = p_message[1 + g_networkCarBytes / 4];
		if (directed == 0 && IsMyDataReady(p_network)) {
			p_network->SendNetworkPlayerCar(p_sender);
		}
		break;
	case e_networkPlayerCharacter:
		for (LegoS32 part = 0; part < 4; ++part) {
			record->m_characterParts[part] = p_message[1 + part];
		}
		record->m_received |= 4;
		directed = p_message[5];
		if (directed == 0 && IsMyDataReady(p_network)) {
			p_network->SendNetworkPlayerCharacter(p_sender);
		}
		break;
	}
}

// {0x29, part}: part 1 name, 2 car, 4 character (RequestNetworkPlayer*).
static inline void AnswerPartRequest(NetworkAppLayer* p_network, LegoU32 p_part, LegoU32 p_sender)
{
	if (!IsMyDataReady(p_network)) {
		return;
	}
	switch (p_part) {
	case 1:
		p_network->SendNetworkPlayerName(p_sender);
		break;
	case 2:
		p_network->SendNetworkPlayerCar(p_sender);
		break;
	case 4:
		p_network->SendNetworkPlayerCharacter(p_sender);
		break;
	}
}

// Race setup (0x16), on every machine including the host: fills the
// session as the menus would for a race (network session, mode, world,
// track, laps, the grid with my racer as the human player and the others as
// network racers with their own cars and characters), takes the input delay
// and the random seed, and starts loading the track as the "/race" option
// does. PrepareSecondarySessionPlayers (0x00428650) leaves the racer count,
// laps and player kinds of a network session alone.
static void ReceiveRaceSetup(NetworkAppLayer* p_network, const NetworkRaceSetupMessage* p_setup)
{
	if (p_setup->m_playerCount == 0 || p_setup->m_playerCount > 8) {
		return;
	}
	GameControllerSession* session = g_gameControllerSession;
	session->m_unk0x00 = 2; // network
	session->m_unk0x04 = 0; // not Adventure
	session->m_mode = p_setup->m_mode;
	session->m_selectedMode = p_setup->m_world;
	session->m_track = p_setup->m_track;
	session->m_unk0x14 = p_setup->m_laps;
	session->m_unk0x18 = p_setup->m_playerCount;
	// Catch-up (settings +0xa4) is a local preference that a network session
	// does not set; the same value everywhere keeps the simulations equal.
	session->m_unk0x24 = 0;
	if (p_setup->m_mode == 2 && p_setup->m_circuitCount > 0 && p_setup->m_circuitCount <= 10) {
		NetworkSessionCircuit* circuit = GetNetworkSessionCircuit();
		circuit->m_count = p_setup->m_circuitCount;
		circuit->m_current = 0;
		for (LegoS32 race = 0; race < p_setup->m_circuitCount; ++race) {
			circuit->m_worlds[race] = p_setup->m_circuitWorlds[race];
			circuit->m_tracks[race] = p_setup->m_circuitTracks[race];
			circuit->m_laps[race] = p_setup->m_circuitLaps[race];
		}
	}

	LegoU32 me = GetMyPlayerId();
	for (LegoU32 slot = 0; slot < p_setup->m_playerCount; ++slot) {
		StartupPlayerSettings* player = GetNetworkSessionPlayer(slot);
		LegoU32 key = p_setup->m_playerIds[slot];
		player->m_unk0x04 = key;                 // the racer's network id
		player->m_unk0x0c = key == me ? 1 : 3;   // human here, network racer elsewhere
		player->m_unk0x08 = 1;                   // ordinary racer
		player->m_unk0x18 = 0;                   // no ghost
		LegoS32 index = FindPlayerRecord(p_network, (LegoS32) key);
		if (index >= 0) {
			NetworkPlayerRecord* record = &p_network->m_players[index];
			memcpy(&player->m_carConfiguration, record->GetCar(), g_networkCarBytes);
			memcpy(player->m_unk0x324, record->m_characterParts, sizeof(player->m_unk0x324));
		}
	}

	p_network->m_seed = p_setup->m_seed;
	g_inputControllerManager->m_unk0x1c = p_setup->m_inputDelay;
	for (LegoS32 index = 0; index < 8; ++index) {
		p_network->m_players[index].m_ready = 0;
		// MaintainNetworkPlayers can leave 0 here (a retail slip); 0 would
		// hand that player's racer to the computer at frame 0.
		p_network->m_players[index].m_departureFrame = (LegoU32) -1;
	}
	p_network->m_hostLost = 0;
	if (p_network->m_menuState == 2) {
		p_network->m_discoveryState = 7;
	}
	LogNetwork(
		"Network: race setup mode %d world %d track %d laps %d, %d players, input delay %d, seed %u",
		p_setup->m_mode,
		p_setup->m_world,
		p_setup->m_track,
		p_setup->m_laps,
		p_setup->m_playerCount,
		p_setup->m_inputDelay,
		p_setup->m_seed
	);
	((SecondaryManager*) g_gameController.m_secondaryManager)->ReturnToController(1);
	BeginMenuTransition(g_gameController.m_menuManager, NULL, 1);
}

// Quit (0x1b): what SecondaryManager's results menu does locally for
// "quit" (result 13), then everyone is back in the lobby.
static inline void ReceiveQuit(NetworkAppLayer* p_network)
{
	if (g_gameController.m_state == 5) {
		((BattleManager*) g_gameController.m_battleManager)->QuitBattle();
	}
	else if (g_gameController.m_state == 4) {
		((RaceManager*) g_gameController.m_raceManager)->FinishSecondaryRace(1);
	}
	ClearPlayerReadyFlags(p_network);
	if (p_network->m_menuState == 1) {
		p_network->m_sessionState = 2;
	}
	else {
		p_network->m_discoveryState = 4;
	}
}

// Next race of a circuit (0x1c): SecondaryManager's local branch for
// result 9. The same track restarts at once; another track is loaded and
// goes through "track loaded" / "go" again (CompleteNetworkLoading).
static inline void ReceiveNextRace(NetworkAppLayer* p_network)
{
	if (g_gameControllerSession->m_unk0x04 != 0 || g_gameControllerSession->m_mode != 2) {
		return;
	}
	ResumeNetworkRacing(p_network);
	NetworkSessionCircuit* circuit = GetNetworkSessionCircuit();
	LegoS32 race = circuit->m_current;
	StartSecondarySessionRace(
		g_gameController.m_raceManager,
		NULL,
		circuit->m_worlds[race],
		circuit->m_tracks[race],
		circuit->m_laps[race]
	);
}

// Race again (0x1e): SecondaryManager's local branch for result 8.
static inline void ReceiveRaceAgain(NetworkAppLayer* p_network)
{
	ResumeNetworkRacing(p_network);
	if (g_gameControllerSession->m_mode == 3) {
		((BattleManager*) g_gameController.m_battleManager)->RestartBattle();
	}
	else {
		RestartSecondaryRace(g_gameController.m_raceManager, NULL, 0);
	}
}

// The service's receive callback (service +0x28): called on the game thread
// from WaitForInput (dispatch +0x54, pumped by UpdateNetworkAppLayer) for
// every game message, with the message without its packet header, its size
// and the sender's player id.
static void __cdecl ReceiveNetworkMessage(const LegoU32* p_message, LegoU32 p_bytes, LegoU32 p_sender)
{
	NetworkAppLayer* network = GetNetwork();
	if (network == NULL || p_bytes < 2 * sizeof(LegoU32)) {
		return;
	}
	LegoBool32 host = network->m_menuState == 1;
	LegoBool32 client = network->m_menuState == 2;
	LogNetwork(
		"received message 0x%02x (%u bytes) from player %u; host state %u, client state %u",
		p_message[0],
		p_bytes,
		p_sender,
		network->m_sessionState,
		network->m_discoveryState
	);
	switch (p_message[0]) {
	case e_networkChat:
		if (p_bytes >= sizeof(LegoU32) + 24 * sizeof(LegoU16)) {
			ReceiveChat(network, p_message);
		}
		break;
	case e_networkPlayerName:
		if (p_bytes >= 2 * sizeof(LegoU32) + sizeof(GameControllerName)) {
			ReceivePlayerPart(network, p_message, p_sender);
		}
		break;
	case e_networkPlayerCar:
		if (p_bytes >= 2 * sizeof(LegoU32) + g_networkCarBytes) {
			ReceivePlayerPart(network, p_message, p_sender);
		}
		break;
	case e_networkPlayerCharacter:
		if (p_bytes >= 6 * sizeof(LegoU32)) {
			ReceivePlayerPart(network, p_message, p_sender);
		}
		break;
	case e_networkRequestPart:
		AnswerPartRequest(network, p_message[1], p_sender);
		break;
	case e_networkStartPressed:
		// Sent by the host to everyone, itself included.
		if (host && network->m_sessionState == 2) {
			network->m_sessionState = 3;
			network->m_discoveryTime = 0.0f;
		}
		else if (client && network->m_discoveryState == 4) {
			network->m_discoveryState = 5;
			network->m_discoveryTime = 0.0f;
		}
		break;
	case e_networkReady: {
		// To the host: the sender's data (lobby) or track (loading) is ready.
		LegoS32 index = FindPlayerRecord(network, (LegoS32) p_sender);
		if (host && index >= 0) {
			network->m_players[index].m_ready = 1;
			network->m_players[index].m_waiting = 0;
		}
		break;
	}
	case e_networkAllFinished: {
		// To the host: every racer has finished on the sender's machine
		// (CanEndNetworkRace counts these).
		LegoS32 index = FindPlayerRecord(network, (LegoS32) p_sender);
		if (host && index >= 0) {
			network->m_players[index].m_ready = 1;
		}
		break;
	}
	case e_networkRaceSetup:
		if ((host || client) && p_bytes >= sizeof(NetworkRaceSetupMessage)) {
			ReceiveRaceSetup(network, (const NetworkRaceSetupMessage*) p_message);
		}
		break;
	case e_networkGo:
		if (client && network->m_discoveryState == 8) {
			network->m_discoveryState = 9;
			StartNetworkRace();
		}
		break;
	case e_networkPlayerLeft: {
		// {0x19, id, frame}: that player's racer becomes a computer racer at
		// the given input frame (UpdateNetworkAppLayer).
		if (p_bytes >= 3 * sizeof(LegoU32)) {
			LegoS32 index = FindPlayerRecord(network, (LegoS32) p_message[1]);
			if (index >= 0) {
				network->m_players[index].m_departureFrame = p_message[2];
			}
		}
		break;
	}
	case e_networkQuit:
		if (host || client) {
			ReceiveQuit(network);
		}
		break;
	case e_networkNextRace:
		if (host || client) {
			ReceiveNextRace(network);
		}
		break;
	case e_networkRaceAgain:
		if (host || client) {
			ReceiveRaceAgain(network);
		}
		break;
	}
}

void __fastcall InitializeNetworkAppLayer(GameObject* p_object, void*)
{
	FoyerManagerInitialize(p_object, NULL); // retail's setup slot (GameObject::Initialize)
	if (FUN_004b4a60((LegoChar*) "/network") == FALSE) {
		return;
	}
	ControllerRecordingService* service = g_controllerRecordingService;
	if (service->m_vtable->m_initialize(service, NULL, &g_networkServiceSettings, (void*) &ReceiveNetworkMessage) ==
		FALSE) {
		// Usually DirectPlay is missing (Windows 10/11: "Legacy Components >
		// DirectPlay" under Windows features). The menu entry stays off.
		LogNetwork("Network: DirectPlay could not be initialised; network play stays off");
		return;
	}
	LegoS32 provider = FindControllerRecordingTcpProvider();
	// The TCP/IP provider has one option ("port"); retail's
	// SelectServiceProvider reads but ignores it, so DirectPlay's default
	// port is used.
	const LegoChar* options[1] = {"0"};
	if (provider < 0 || service->m_vtable->m_selectServiceProvider(service, NULL, provider, options, 1) == FALSE) {
		LogNetwork("Network: no DirectPlay TCP/IP service provider; network play stays off");
		return;
	}
	// Empty player slots have key -1 (MaintainNetworkPlayers fills only
	// those). Retail clears them only when leaving a session; the
	// constructor leaves key 0, so the first session's joiners never got a
	// slot (only the host, whose player number is 0, appeared).
	((NetworkAppLayer*) p_object)->ResetNetworkPlayers();
	((NetworkAppLayer*) p_object)->m_state = 7;
	LogNetwork("Network: DirectPlay TCP/IP ready, 2 PLAYER > NETWORK enabled");
}

void AdvanceNetworkHostAfterBroadcast(NetworkAppLayer* p_network)
{
	if (p_network->m_sessionState == 4) {
		// Race setup sent: loading (CompleteNetworkLoading moves on to 6).
		p_network->m_sessionState = 5;
	}
	else if (p_network->m_sessionState == 6) {
		// "Go" sent (not to myself): the host's race starts now.
		p_network->m_sessionState = 7;
		StartNetworkRace();
	}
	LogNetwork("host state now %u", p_network->m_sessionState);
}
