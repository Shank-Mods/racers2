#include "network/networkapplayer.h"

#include "core/debug/diagnostics.h"
#include "frontend/foyer/foyermanager.h"
#include "frontend/secondary/secondarydeferred.h"
#include "frontend/secondary/secondarymanager.h"
#include "frontend/secondary/secondarymenuinteraction.h"
#include "game/controller/gamecontrollerconfig.h"
#include "game/modes/controllerdeferred.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/race/legoracer.h"
#include "game/recording/controllerrecordingservice.h"
#include "game/session/gamecontrollersession.h"
#include "input/controller/inputcontrollermanager.h"
#include "memory/memoryheap.h"
#include "network/networkdeferred.h"
#include "network/networkfork.h"
#include "platform/timing/systemclock.h"
#include "game/state/gamerandom.h"

#include <new.h>
#include <string.h>

static GameObject* __fastcall DestroyNetworkAppLayer(GameObject*, void*, LegoU32);
static LegoU32 __fastcall GetNetworkAppLayerAllocationSize(GameObject*, void*);
static LegoU32 __fastcall UpdateNetworkAppLayer(GameObject*, void*, LegoFloat);
static void __fastcall RemoveNetworkAppLayer(GameObject* p_object, void*)
{
	p_object->Remove();
}
static void __fastcall ResetNetworkPlayers(NetworkAppLayer*, void*);
static void __cdecl OnNetworkPeerDeparture(LegoU32, LegoU32);
static void __fastcall ScheduleNetworkPeerDeparture(NetworkAppLayer*, void*, LegoU32, LegoU32);
static NetworkChatState* __fastcall InitializeNetworkChat(NetworkChatState*, void*);
static void __fastcall ClearNetworkChatInput(NetworkChatState*, void*);
static void __fastcall ClearNetworkChatHistory(NetworkChatState*, void*);
static LegoU32* __fastcall AllocateNetworkPayloadKey(NetworkPayloadTracker*, void*);
static void __fastcall PruneNetworkPayloadKeys(NetworkPayloadTracker*, void*);
static NetworkTextInputQueue* __fastcall InitializeNetworkTextQueue(NetworkTextInputQueue*, void*);
static void __fastcall ClearNetworkTextQueue(NetworkTextInputQueue*, void*);
void __fastcall UpdateNetworkHost(NetworkAppLayer*, void*, LegoFloat);
void __fastcall UpdateNetworkClient(NetworkAppLayer*, void*, LegoFloat);

void __fastcall InitializeSecondaryMessage(void*, void*, LegoU32, const LegoFloat*, LegoFloat);
void __fastcall RefreshMenuDiscoveredNetworkSessions(GameObject*, void*);
void __fastcall PopSecondaryMenuActions(MenuManager*, void*, LegoU32, LegoS32);
void __fastcall UpdateNetworkChat(NetworkChatState*, void*);

static LegoU16 __fastcall DequeueNetworkTextCharacter(NetworkTextInputQueue*, void*);
static void __fastcall AdvanceNetworkChatHistory(NetworkChatState*, void*);
static void __fastcall SendNetworkChatInput(NetworkChatState*, void*);

// Retail ABI dispatch table: 0x005342bc, 21 slots through the size callback.
const NetworkAppLayerDispatch g_networkAppLayerDispatch = {
	&DestroyNetworkAppLayer,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeNetworkAppLayer, // fork: retail has FoyerManagerInitialize here, see networkfork.cpp
	&GameObjectBaseZero,
	&UpdateNetworkAppLayer,
	&RemoveNetworkAppLayer,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&GameObjectBaseDrawChild,
	&GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument,
	&GetNetworkAppLayerAllocationSize
};

// GLOBAL: LEGORACERS2 0x00578070
static LegoFloat g_networkElapsedTime;

GameObject* __fastcall ConstructNetworkAppLayer(void* p_storage, void*, GameObjectTemplate* p_template)
{
	return new (p_storage) NetworkAppLayer(p_template);
}

// STUB: LEGORACERS2 0x004935b0
NetworkAppLayer::NetworkAppLayer(GameObjectTemplate* p_template)
	: GameObject(0x900, p_template, NULL), m_serverName("TEST SERVER")
{
	m_state = 0;
	m_menuState = 3;
	m_sessionState = 11;
	m_discoveryState = 13;
	InitializeNetworkChat(&m_chat, NULL);
	m_discoveryTime = 0.0f;
	for (LegoS32 player = 0; player < 8; ++player) {
		NetworkPlayerRecord& record = m_players[player];
		record.m_name.Initialize();
		for (LegoS32 word = 0; word < 4; ++word) {
			record.m_characterParts[word] = 0;
		}
		for (LegoS32 item = 0; item < 36; ++item) {
			record.m_items[item].Initialize();
		}
	}
	m_chatActive = 0;
	m_raceMode = m_raceWorld = m_raceTrack = -1;
	m_vtable = (const GameObjectDispatchView*) &g_networkAppLayerDispatch;
	m_state = 1;
}

// FUNCTION: LEGORACERS2 0x00493680
static LegoU32 __fastcall GetNetworkAppLayerAllocationSize(GameObject*, void*)
{
	return 0x2b0c;
}

// STUB: LEGORACERS2 0x00493690
static GameObject* __fastcall DestroyNetworkAppLayer(GameObject* p_object, void*, LegoU32 p_flags)
{
	p_object->m_vtable = (const GameObjectDispatchView*) &g_networkAppLayerDispatch;
	// The embedded queue destructor at 479030 is a bare RET.
	p_object->GameObject::~GameObject();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// STUB: LEGORACERS2 0x004936d0
static void __fastcall ResetNetworkPlayers(NetworkAppLayer* p_network, void*)
{
	for (LegoS32 player = 0; player < 8; ++player) {
		NetworkPlayerRecord& record = p_network->m_players[player];
		memset(&record, 0, sizeof(record));
		record.m_key = -1;
		record.m_ready = 0;
		record.m_departureFrame = -1;
	}
}

// STUB: LEGORACERS2 0x00493740
static void __cdecl OnNetworkPeerDeparture(LegoU32 p_key, LegoU32 p_delay)
{
	if (g_gameController.m_networkApp != NULL) {
		ScheduleNetworkPeerDeparture((NetworkAppLayer*) g_gameController.m_networkApp, NULL, p_key, p_delay);
	}
}

// STUB: LEGORACERS2 0x00493760
static void __fastcall ScheduleNetworkPeerDeparture(NetworkAppLayer* p_network, void*, LegoU32 p_key, LegoU32 p_delay)
{
	LegoS32 index;
	for (index = 0; index < 8 && p_network->m_players[index].m_key != (LegoS32) p_key; ++index) {
	}
	if (index == 8) {
		index = -1;
	}
	LegoU32 frame = g_inputControllerManager->m_unk0x1c + p_delay;
	p_network->m_players[index].m_departureFrame = frame;
	LegoU32 message[3] = {0x19, p_key, g_inputControllerManager->m_unk0x1c + p_delay};
	LegoU32* payloadKey = AllocateNetworkPayloadKey(&p_network->m_payloads, NULL);
	g_controllerRecordingService->m_vtable
		->m_processValue(g_controllerRecordingService, NULL, message, sizeof(message), 0x4b, 0, payloadKey);
}

// STUB: LEGORACERS2 0x004937f0
LegoBool32 __fastcall HostMenuNetworkSession(void* p_object, void*)
{
	NetworkAppLayer* network = (NetworkAppLayer*) p_object;
	ControllerRecordingService* service = g_controllerRecordingService;
	service->m_vtable->m_setUnknownWord0xd8(service, NULL, 0);
	network->m_serverName = CharBuffer24("xxx's Game");
	for (LegoS32 index = 0; index < 3; ++index) {
		network->m_serverName.m_data[index] = (LegoChar) g_gameControllerSettings->m_names[0].m_text[index];
	}
	LegoBool32 result = service->m_vtable->m_hostSession(service, NULL, network->m_serverName.m_data);
	if (result != 0) {
		network->m_sessionState = 1;
		service->m_vtable->m_setCurrentRecordName(service, NULL, "TESTNAME");
		ClearNetworkChatHistory(&network->m_chat, NULL);
		ClearNetworkChatInput(&network->m_chat, NULL);
		service->m_vtable->m_setUnknownWord0x2c(service, NULL, (LegoU32) &OnNetworkPeerDeparture);
	}
	return result;
}

// STUB: LEGORACERS2 0x004938b0
void __fastcall LeaveMenuNetworkHost(void* p_object, void*)
{
	NetworkAppLayer* network = (NetworkAppLayer*) p_object;
	ControllerRecordingService* service = g_controllerRecordingService;
	service->m_vtable->m_restartPeerSession(service, NULL);
	service->m_vtable->m_setUnknownWord0x2c(service, NULL, 0);
	ResetNetworkPlayers(network, NULL);
	network->m_sessionState = 0;
	service->m_vtable->m_setUnknownWord0xd8(service, NULL, 0);
}

// STUB: LEGORACERS2 0x00493930
void __fastcall LeaveMenuNetworkBrowser(void* p_object, void*)
{
	NetworkAppLayer* network = (NetworkAppLayer*) p_object;
	ControllerRecordingService* service = g_controllerRecordingService;
	if (network->m_discoveryState == 1) {
		service->m_vtable->m_cancelPeerOperation(service, NULL);
	}
	service->m_vtable->m_setUnknownWord0x2c(service, NULL, 0);
	service->m_vtable->m_initializePeer(service, NULL);
	ResetNetworkPlayers(network, NULL);
	network->m_discoveryState = 0;
}

// STUB: LEGORACERS2 0x004939c0
LegoBool32 __fastcall JoinMenuNetworkSession(void* p_object, void*, LegoS32 p_selected)
{
	NetworkAppLayer* network = (NetworkAppLayer*) p_object;
	if (p_selected >= network->m_discoveredSessionCount) {
		return FALSE;
	}
	ControllerRecordingService* service = g_controllerRecordingService;
	service->m_vtable->m_cancelPeerOperation(service, NULL);
	service->m_vtable->m_connectToSession(service, NULL, p_selected);
	network->m_discoveryState = 2;
	LegoFloat center[2] = {0.5f, 0.5f};
	InitializeSecondaryMessage(
		((SecondaryManager*) g_gameController.m_secondaryManager)->m_unk0x8c,
		NULL,
		0x10e,
		center,
		0.8f
	);
	network->m_messageTime = 10000.0f;
	return TRUE;
}

// STUB: LEGORACERS2 0x00493a40
static LegoU32 __fastcall UpdateNetworkAppLayer(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	NetworkAppLayer* network = (NetworkAppLayer*) p_object;
	g_networkElapsedTime += p_elapsed;
	if (network->m_state == 7 && (network->m_menuState == 1 || network->m_menuState == 2)) {
		g_controllerRecordingService->m_vtable->m_waitForInput(g_controllerRecordingService, NULL);
		PruneNetworkPayloadKeys(&network->m_payloads, NULL);
	}
	if (network->m_messageTime >= 0.0f) {
		network->m_messageTime -= p_elapsed;
		if (network->m_messageTime <= 0.0f) {
			ReleaseSecondaryObject8c(((SecondaryManager*) g_gameController.m_secondaryManager)->m_unk0x8c, NULL);
		}
	}
	if (((LegoS32) network->m_sessionState >= 7 && (LegoS32) network->m_sessionState < 10) ||
		((LegoS32) network->m_discoveryState >= 9 && (LegoS32) network->m_discoveryState < 12)) {
		for (LegoS32 player = 0; player < (LegoS32) g_gameControllerSession->m_unk0x18; ++player) {
			void* racer = (void*) g_gameControllerSession->m_unk0x28[player];
			LegoS32 key = *(LegoS32*) ((LegoU8*) racer + 0x5c), index;
			for (index = 0; index < 8 && network->m_players[index].m_key != key; ++index) {
			}
			if (index == 8) {
				index = -1;
			}
			NetworkPlayerRecord& record = network->m_players[index];
			LegoU32& deadline = record.m_departureFrame;
			if (deadline != (LegoU32) -1) {
				LegoU32 offset = g_inputControllerManager->m_unk0x1c;
				if (deadline <= g_inputControllerManager->GetCurrentFrame() - offset) {
					SetNetworkRacerState(racer, NULL, 2);
					deadline = -1;
					memset(&record, 0, sizeof(record));
					record.m_key = -1;
					record.m_waiting = 0;
					deadline = -1;
				}
			}
		}
	}
	if (network->m_menuState == 1) {
		UpdateNetworkHost(network, NULL, p_elapsed);
	}
	else if (network->m_menuState == 2) {
		UpdateNetworkClient(network, NULL, p_elapsed);
	}
	return 1;
}

// STUB: LEGORACERS2 0x00493c40
void __fastcall UpdateNetworkHost(NetworkAppLayer* p_network, void*, LegoFloat p_elapsed)
{
	if ((LegoS32) p_network->m_sessionState >= 0) {
		MaintainNetworkPlayers(p_network, NULL, p_elapsed);
	}
	for (LegoS32 index = 0; index < 8; ++index) {
		NetworkPlayerRecord& record = p_network->m_players[index];
		if (record.m_waiting != 0) {
			record.m_waitTime += p_elapsed;
		}
	}
	ControllerRecordingService* service = g_controllerRecordingService;
	switch (p_network->m_sessionState) {
	case 1: {
		LegoU32 key = service->m_vtable->m_getCurrentRecordValue(service, NULL);
		LegoS32 index;
		for (index = 0; index < 8 && p_network->m_players[index].m_key != (LegoS32) key; ++index) {
		}
		if (index == 8) {
			return;
		}
		InitializeNetworkLocalPlayer(p_network, NULL);
		service->m_vtable->m_setUnknownWord0xd8(service, NULL, 1);
		p_network->m_sessionState = 2;
		p_network->m_chat.m_sender = service->m_vtable->m_getCurrentRecordValue(service, NULL);
		return;
	}
	case 2:
		UpdateNetworkChat(&p_network->m_chat, NULL);
		return;
	case 3:
		if (PrepareNetworkGame(p_network, NULL, p_elapsed) != 0) {
			CompleteNetworkLoading(p_network, NULL);
			p_network->m_sessionState = 4;
			p_network->m_discoveryTime = 0.0f;
		}
		return;
	case 4:
	case 6: {
		LegoS32 count = 0;
		for (LegoS32 index = 0; index < 8; ++index) {
			if (p_network->m_players[index].m_ready != 0) {
				++count;
			}
		}
		if (count == p_network->m_playerCount) {
			p_network->m_discoveryTime -= p_elapsed;
		}
		if (p_network->m_discoveryTime < 0.0f) {
			if (p_network->m_sessionState == 6) {
				BroadcastNetworkGo(p_network, NULL);
			}
			else {
				BroadcastNetworkRaceSetup(p_network, NULL);
			}
			for (LegoS32 index = 0; index < 8; ++index) {
				p_network->m_players[index].m_ready = 0;
			}
			AdvanceNetworkHostAfterBroadcast(p_network); // fork: retail never leaves states 4 and 6
		}
		return;
	}
	}
}

// STUB: LEGORACERS2 0x00493dd0
void __fastcall UpdateNetworkClient(NetworkAppLayer* p_network, void*, LegoFloat p_elapsed)
{
	if ((LegoS32) p_network->m_discoveryState > 2) {
		MaintainNetworkPlayers(p_network, NULL, p_elapsed);
	}
	ControllerRecordingService* service = g_controllerRecordingService;
	switch (p_network->m_discoveryState) {
	case 1:
		p_network->m_discoveryTime -= p_elapsed;
		if (p_network->m_discoveryTime < 0.0f) {
			service->m_vtable->m_enumerateHosts(service, NULL);
			p_network->m_discoveryTime = 5.0f;
		}
		RefreshMenuDiscoveredNetworkSessions(p_network, NULL);
		return;
	case 2: {
		LegoU32 state = service->m_vtable->m_getUnknownWord0x20(service, NULL);
		if (state == 2) {
			p_network->m_discoveryState = 3;
			p_network->m_discoveryTime = 0.0f;
			ClearNetworkChatHistory(&p_network->m_chat, NULL);
			ClearNetworkChatInput(&p_network->m_chat, NULL);
		}
		else if (state == 0) {
			LegoFloat center[2] = {0.5f, 0.5f};
			InitializeSecondaryMessage(
				((SecondaryManager*) g_gameController.m_secondaryManager)->m_unk0x8c,
				NULL,
				0x10d,
				center,
				0.8f
			);
			p_network->m_messageTime = 5.0f;
			LeaveMenuNetworkBrowser(p_network, NULL);
			PopSecondaryMenuActions((MenuManager*) g_gameController.m_menuManager, NULL, 1, 1);
		}
		return;
	}
	case 3:
		p_network->m_discoveryTime += p_elapsed;
		if (p_network->m_discoveryTime > 3.0f) {
			LegoU32 key = service->m_vtable->m_getCurrentRecordValue(service, NULL);
			LegoS32 index;
			for (index = 0; index < 8 && p_network->m_players[index].m_key != (LegoS32) key; ++index) {
			}
			if (index == 8) {
				return;
			}
			p_network->m_discoveryTime = 0.0f;
			InitializeNetworkLocalPlayer(p_network, NULL);
			SendNetworkPlayerName(p_network, NULL, -1);
			SendNetworkPlayerCar(p_network, NULL, -1);
			SendNetworkPlayerCharacter(p_network, NULL, -1);
			p_network->m_discoveryState = 4;
			p_network->m_messageTime = 0.0f;
			p_network->m_chat.m_sender = service->m_vtable->m_getCurrentRecordValue(service, NULL);
		}
		return;
	case 4:
		UpdateNetworkChat(&p_network->m_chat, NULL);
		return;
	case 5:
		if (PrepareNetworkGame(p_network, NULL, p_elapsed) != 0) {
			CompleteNetworkLoading(p_network, NULL);
			p_network->m_discoveryState = 6;
		}
		return;
	case 10: {
		if (p_network->m_hostLost != 0) {
			if (g_gameControllerSession->m_mode == 3) {
				FinishSecondaryBattle(g_gameController.m_battleManager, NULL);
			}
			else {
				FinishSecondaryRace(g_gameController.m_raceManager, NULL, 1);
			}
			LeaveMenuNetworkBrowser(p_network, NULL);
			PopSecondaryMenuActions((MenuManager*) g_gameController.m_menuManager, NULL, 1, 1);
			return;
		}
		LegoS32 count = 0;
		for (LegoS32 index = 0; index < 8; ++index) {
			if (p_network->m_players[index].m_ready != 0) {
				++count;
			}
		}
		LegoS32 expected = p_network->m_playerCount;
		if ((g_gameControllerSession->m_mode == 3 && count == expected - 1) || count == expected) {
			LegoU32 message[2] = {0xe, 0};
			service->m_vtable->m_processValue(
				service,
				NULL,
				message,
				sizeof(message),
				0x13,
				0,
				AllocateNetworkPayloadKey(&p_network->m_payloads, NULL)
			);
			p_network->m_discoveryState = 11;
			for (LegoS32 index = 0; index < 8; ++index) {
				p_network->m_players[index].m_ready = 0;
			}
		}
		return;
	}
	}
}

// The three "my data" messages. p_target is a player id, or -1 to send to
// everyone else; the last word tells the receiver whether the message was
// addressed to it alone (flags 3: guaranteed, sequential, to p_target) or
// broadcast (0x4b: also to all, not to myself).
static inline LegoU8 GetNetworkPlayerDataFlags(LegoS32 p_target)
{
	return p_target != -1 ? 3 : 0x4b;
}

// Index of player p_key's record, -1 if it has none.
static inline LegoS32 FindNetworkPlayer(NetworkAppLayer* p_network, LegoS32 p_key)
{
	LegoS32 index;
	for (index = 0; index < 8; ++index) {
		if (p_network->m_players[index].m_key == p_key) {
			return index;
		}
	}
	return -1;
}

static inline NetworkPlayerRecord* GetLocalNetworkPlayer(NetworkAppLayer* p_network)
{
	ControllerRecordingService* service = g_controllerRecordingService;
	LegoS32 key = (LegoS32) service->m_vtable->m_getCurrentRecordValue(service, NULL);
	return &p_network->m_players[FindNetworkPlayer(p_network, key)];
}

// Message 4: my name (my record's +0x04).
// STUB: LEGORACERS2 0x004940c0
void __fastcall SendNetworkPlayerName(NetworkAppLayer* p_network, void*, LegoS32 p_target)
{
	struct {
		LegoU32 m_id;
		GameControllerName m_name;
		LegoU32 m_directed;
	} message;
	message.m_id = e_networkPlayerName;
	message.m_name.Initialize();
	message.m_name = GetLocalNetworkPlayer(p_network)->m_name;
	message.m_directed = p_target != -1;
	ControllerRecordingService* service = g_controllerRecordingService;
	service->m_vtable->m_processValue(
		service,
		NULL,
		(const LegoU32*) &message,
		sizeof(message),
		GetNetworkPlayerDataFlags(p_target),
		p_target,
		AllocateNetworkPayloadKey(&p_network->m_payloads, NULL)
	);
}

// Message 2: my car (0x2f4 bytes from my record's +0x40).
// STUB: LEGORACERS2 0x00494170
void __fastcall SendNetworkPlayerCar(NetworkAppLayer* p_network, void*, LegoS32 p_target)
{
	struct {
		LegoU32 m_id;
		LegoU8 m_car[g_networkCarBytes];
		LegoU32 m_directed;
	} message;
	message.m_id = e_networkPlayerCar;
	memcpy(message.m_car, GetLocalNetworkPlayer(p_network)->GetCar(), g_networkCarBytes);
	message.m_directed = p_target != -1;
	ControllerRecordingService* service = g_controllerRecordingService;
	service->m_vtable->m_processValue(
		service,
		NULL,
		(const LegoU32*) &message,
		sizeof(message),
		GetNetworkPlayerDataFlags(p_target),
		p_target,
		AllocateNetworkPayloadKey(&p_network->m_payloads, NULL)
	);
}

// Message 3: my character's four body parts (my record's +0x30).
// STUB: LEGORACERS2 0x00494220
void __fastcall SendNetworkPlayerCharacter(NetworkAppLayer* p_network, void*, LegoS32 p_target)
{
	struct {
		LegoU32 m_id;
		LegoU32 m_parts[4];
		LegoU32 m_directed;
	} message;
	message.m_id = e_networkPlayerCharacter;
	message.m_parts[0] = message.m_parts[1] = message.m_parts[2] = message.m_parts[3] = 0;
	NetworkPlayerRecord* record = GetLocalNetworkPlayer(p_network);
	message.m_directed = p_target != -1;
	for (LegoS32 part = 0; part < 4; ++part) {
		message.m_parts[part] = record->m_characterParts[part];
	}
	ControllerRecordingService* service = g_controllerRecordingService;
	service->m_vtable->m_processValue(
		service,
		NULL,
		(const LegoU32*) &message,
		sizeof(message),
		GetNetworkPlayerDataFlags(p_target),
		p_target,
		AllocateNetworkPayloadKey(&p_network->m_payloads, NULL)
	);
}

// Asks player p_key for its name (message 0x29, part 1).
// STUB: LEGORACERS2 0x004942f0
void __fastcall RequestNetworkPlayerName(NetworkAppLayer*, void*, LegoU32 p_key)
{
	LegoU32 message[2];
	message[0] = 0x29;
	message[1] = 1;
	g_controllerRecordingService->m_vtable->m_processValue(
		g_controllerRecordingService,
		NULL,
		message,
		sizeof(message),
		2,
		p_key,
		&p_key
	);
}

// Asks player p_key for its car (message 0x29, part 2).
// STUB: LEGORACERS2 0x00494330
void __fastcall RequestNetworkPlayerCar(NetworkAppLayer*, void*, LegoU32 p_key)
{
	LegoU32 message[2];
	message[0] = 0x29;
	message[1] = 2;
	g_controllerRecordingService->m_vtable->m_processValue(
		g_controllerRecordingService,
		NULL,
		message,
		sizeof(message),
		2,
		p_key,
		&p_key
	);
}

// Asks player p_key for its character parts (message 0x29, part 4).
// STUB: LEGORACERS2 0x00494370
void __fastcall RequestNetworkPlayerCharacter(NetworkAppLayer*, void*, LegoU32 p_key)
{
	LegoU32 message[2];
	message[0] = 0x29;
	message[1] = 4;
	g_controllerRecordingService->m_vtable->m_processValue(
		g_controllerRecordingService,
		NULL,
		message,
		sizeof(message),
		2,
		p_key,
		&p_key
	);
}

// STUB: LEGORACERS2 0x004943b0
void __fastcall StartMenuNetworkGame(void* p_object, void*)
{
	NetworkAppLayer* network = (NetworkAppLayer*) p_object;
	if (network->m_sessionState == 2) {
		LegoU32 message[2] = {0x15, 0};
		g_controllerRecordingService->m_vtable->m_processValue(
			g_controllerRecordingService,
			NULL,
			message,
			sizeof(message),
			0xb,
			0,
			AllocateNetworkPayloadKey(&network->m_payloads, NULL)
		);
		for (LegoS32 index = 0; index < 8; ++index) {
			network->m_players[index].m_waiting = 1;
			network->m_players[index].m_waitTime = 0.0f;
		}
	}
}

// A value in [1, 2) from the game's second float stream (inlined in retail).
static inline LegoFloat NextNetworkShuffleRandom()
{
	GameFloatRandom* random = &GetGameRandomState()->m_floatStreams[1];
	random->m_frame = random->m_multiplier * random->m_frame + random->m_increment;
	LegoU32 bits = (random->m_mantissaMask & random->m_frame) | random->m_state;
	return *(LegoFloat*) &bits;
}

// Retail converts with fistp in the default rounding mode (to nearest).
static inline LegoS32 RoundNetworkValue(LegoFloat p_value)
{
	LegoS32 result;
	__asm {
		fld p_value
		fistp result
	}
	return result;
}

// Host: shuffles the grid (up to ten passes of random neighbour swaps),
// derives the lock-step input delay from the slowest player's answer time
// since "start", and sends the race setup (message 0x16) to everyone,
// itself included. PS2 NetworkControl::ServerStartingRace.
// STUB: LEGORACERS2 0x00494420
void __fastcall BroadcastNetworkRaceSetup(NetworkAppLayer* p_network, void*)
{
	ControllerRecordingService* service = g_controllerRecordingService;
	LegoU32 ids[8];
	LegoS32 count;
	service->m_vtable->m_copyRecordValues(service, NULL, ids, (LegoU32*) &count);

	LegoS32 passes = RoundNetworkValue((NextNetworkShuffleRandom() - 1.0f) * 10.0f);
	for (; passes > 0; --passes) {
		for (LegoS32 index = 0; index < count - 1; ++index) {
			if (NextNetworkShuffleRandom() - 1.0f > 0.5f) {
				LegoU32 swap = ids[index];
				ids[index] = ids[index + 1];
				ids[index + 1] = swap;
			}
		}
	}

	LegoU32 seed = GetSystemClock()->m_vtable->m_readMilliseconds();
	LegoFloat slowest = 0.0f;
	for (LegoS32 player = 0; player < count; ++player) {
		NetworkPlayerRecord* record = &p_network->m_players[FindNetworkPlayer(p_network, ids[player])];
		if (slowest < record->m_waitTime) {
			slowest = record->m_waitTime;
		}
	}
	LegoS32 frameTime =
		(LegoS32) (g_inputControllerManager->m_pollMultiplier * 1000 / g_inputControllerManager->m_frequency) - 5;

	NetworkRaceSetupMessage message;
	message.m_id = e_networkRaceSetup;
	message.m_inputDelay = RoundNetworkValue(slowest / (LegoFloat) frameTime) + 5;
	message.m_track = p_network->m_raceTrack;
	message.m_laps = p_network->m_raceLaps;
	message.m_mode = p_network->m_raceMode;
	message.m_world = p_network->m_raceWorld;
	message.m_playerCount = count;
	if (message.m_mode == 2) {
		message.m_circuitCount = p_network->m_circuitCount;
		for (LegoS32 race = 0; race < message.m_circuitCount; ++race) {
			message.m_circuitWorlds[race] = p_network->m_circuitWorlds[race];
			message.m_circuitTracks[race] = p_network->m_circuitTracks[race];
			message.m_circuitLaps[race] = p_network->m_circuitLaps[race];
		}
		message.m_laps = p_network->m_circuitLaps[0];
	}
	if (count > 0) {
		memcpy(message.m_playerIds, ids, count * sizeof(LegoU32));
	}
	message.m_seed = seed;
	service->m_vtable->m_processValue(
		service,
		NULL,
		(const LegoU32*) &message,
		sizeof(message),
		0x0b,
		ids[0],
		AllocateNetworkPayloadKey(&p_network->m_payloads, NULL)
	);
}

static inline void ShowNetworkMessage(LegoU32 p_text)
{
	LegoFloat center[2] = {0.5f, 0.5f};
	InitializeSecondaryMessage(
		((SecondaryManager*) g_gameController.m_secondaryManager)->m_unk0x8c,
		NULL,
		p_text,
		center,
		0.8f
	);
}

// Keeps the player records in step with the service's player list: a
// record missing for more than two seconds is dropped (outside a race), or,
// if it was the host, the client leaves the lobby or hands the remote
// racers to the computer; new players get a free record. Not while a track
// loads. PS2 NetworkControl::MaintainPlayerData.
// STUB: LEGORACERS2 0x00494670
void __fastcall MaintainNetworkPlayers(NetworkAppLayer* p_network, void*, LegoFloat p_elapsed)
{
	if (p_network->m_discoveryState == 7 || p_network->m_sessionState == 5 || p_network->m_discoveryState == 8 ||
		p_network->m_sessionState == 6) {
		return;
	}
	ControllerRecordingService* service = g_controllerRecordingService;
	LegoU32 ids[8];
	service->m_vtable->m_copyRecordValues(service, NULL, ids, (LegoU32*) &p_network->m_playerCount);

	if ((LegoS32) p_network->m_discoveryState >= 4 || (LegoS32) p_network->m_sessionState >= 2) {
		NetworkPlayerRecord* record = p_network->m_players;
		for (LegoS32 remaining = 8; remaining != 0; --remaining, ++record) {
			LegoS32 key = record->m_key;
			if (key < 0) {
				continue;
			}
			LegoBool32 present = FALSE;
			for (LegoS32 index = 0; index < p_network->m_playerCount; ++index) {
				if ((LegoS32) ids[index] == key) {
					present = TRUE;
				}
			}
			if (present) {
				record->m_absentTime = 0.0f;
				continue;
			}
			record->m_absentTime += p_elapsed;
			if (!(record->m_absentTime > 2.0f)) {
				continue;
			}
			if (key == (LegoS32) service->m_vtable->m_findOccupiedRecordValue(service, NULL) &&
				p_network->m_menuState == 2) {
				// The host has gone.
				if (p_network->m_discoveryState == 4) {
					LeaveMenuNetworkBrowser(p_network, NULL);
					PopSecondaryMenuActions((MenuManager*) g_gameController.m_menuManager, NULL, 1, 1);
				}
				else {
					for (LegoS32 racer = 0; racer < (LegoS32) g_gameControllerSession->m_unk0x18; ++racer) {
						LegoRacer* object = (LegoRacer*) g_gameControllerSession->m_unk0x28[racer];
						if (object->m_control == 3) {
							SetNetworkRacerState(object, NULL, 2);
						}
					}
					p_network->m_hostLost = 1;
				}
				ShowNetworkMessage(0x10c);
				p_network->m_messageTime = 5.0f;
			}
			else if (!((LegoS32) p_network->m_sessionState >= 7 && (LegoS32) p_network->m_sessionState < 10) &&
					 !((LegoS32) p_network->m_discoveryState >= 9 && (LegoS32) p_network->m_discoveryState < 12)) {
				memset(record, 0, sizeof(*record));
				record->m_key = -1;
				record->m_waiting = 0;
				record->m_departureFrame = -1;
			}
		}
	}

	for (LegoS32 index = 0; index < p_network->m_playerCount; ++index) {
		if (FindNetworkPlayer(p_network, ids[index]) != -1) {
			continue;
		}
		for (LegoS32 slot = 0; slot < 8; ++slot) {
			NetworkPlayerRecord* record = &p_network->m_players[slot];
			if (record->m_key == -1) {
				memset(record, 0, sizeof(*record));
				record->m_key = ids[index];
				record->m_waiting = 0;
				// Retail clears the departure frame of record `index`, not of
				// the new record (whose frame stays 0). Kept as in retail; the
				// fork's race setup handler resets every departure frame.
				p_network->m_players[index].m_departureFrame = -1;
				break;
			}
		}
	}
}

// Every two seconds, asks each remote player for the parts (bits 1 name,
// 2 car, 4 character of the record's m_received) not yet received.
// Returns TRUE once a check finds nothing missing. PS2
// NetworkControl::CheckDataIsPresent.
// STUB: LEGORACERS2 0x004949a0
LegoBool32 __fastcall PrepareNetworkGame(NetworkAppLayer* p_network, void*, LegoFloat p_elapsed)
{
	p_network->m_discoveryTime -= p_elapsed;
	if (!(p_network->m_discoveryTime < 0.0f)) {
		return FALSE;
	}

	p_network->m_discoveryTime = 2.0f;
	LegoBool32 ready = TRUE;
	NetworkPlayerRecord* player = p_network->m_players;
	for (LegoS32 count = 8; count != 0; --count, ++player) {
		LegoS32 key = player->m_key;
		if (key == -1 ||
			key == (LegoS32) DecompThiscall(
					   &g_controllerRecordingService->m_vtable->m_getCurrentRecordValue,
					   g_controllerRecordingService
				   )) {
			continue;
		}
		LegoU32 received = player->m_received;
		if ((received & 1) == 0) {
			RequestNetworkPlayerName(p_network, NULL, key);
			ready = FALSE;
		}
		if ((received & 2) == 0) {
			RequestNetworkPlayerCar(p_network, NULL, key);
			ready = FALSE;
		}
		if ((received & 4) == 0) {
			RequestNetworkPlayerCharacter(p_network, NULL, key);
			ready = FALSE;
		}
	}
	return ready;
}

// Tells the host "my data / my track is ready" (message 0x0c) and seeds the
// random generators' restart points with the race's seed. Host state 6 /
// client state 8 ("loaded"), 5 s timer. Called when the lobby data is
// complete and again when a track has loaded. PS2
// NetworkControl::LoadingComplete.
// STUB: LEGORACERS2 0x00494a50
void __fastcall CompleteNetworkLoading(NetworkAppLayer* p_network, void*)
{
	LegoU32 message[2] = {e_networkReady, 0};
	GameRandomState* random = GetGameRandomState();
	random->m_checkpoint0 = p_network->m_seed;
	random->m_checkpoint1 = p_network->m_seed;
	ControllerRecordingService* service = g_controllerRecordingService;
	service->m_vtable->m_processValue(
		service,
		NULL,
		message,
		sizeof(message),
		0x13,
		0,
		AllocateNetworkPayloadKey(&p_network->m_payloads, NULL)
	);
	if (p_network->m_menuState == 1) {
		p_network->m_sessionState = 6;
		p_network->m_discoveryTime = 5.0f;
		return;
	}
	p_network->m_discoveryState = 8;
	p_network->m_discoveryTime = 5.0f;
}

// Host: everyone has loaded the track, go (message 0x17, not to myself).
// PS2 NetworkControl::BroadcastSyncPulse.
// STUB: LEGORACERS2 0x00494ae0
void __fastcall BroadcastNetworkGo(NetworkAppLayer* p_network, void*)
{
	LegoU32 message[2] = {e_networkGo, 0};
	ControllerRecordingService* service = g_controllerRecordingService;
	service->m_vtable->m_processValue(
		service,
		NULL,
		message,
		sizeof(message),
		0x4b,
		0,
		AllocateNetworkPayloadKey(&p_network->m_payloads, NULL)
	);
}

// Copies the local player's character, car and name (session player 0,
// settings name 0) into my record; the host also keeps the race choice
// (mode, world, track, laps, and the circuit for mode 2). PS2
// NetworkControl::GetMyDataFromGameManager.
// STUB: LEGORACERS2 0x00494b20
void __fastcall InitializeNetworkLocalPlayer(NetworkAppLayer* p_network, void*)
{
	NetworkPlayerRecord* record = GetLocalNetworkPlayer(p_network);
	StartupPlayerSettings* player = GetNetworkSessionPlayer(0);
	for (LegoS32 part = 0; part < 4; ++part) {
		record->m_characterParts[part] = player->m_unk0x324[part];
	}
	memcpy(record->GetCar(), &player->m_carConfiguration, g_networkCarBytes);
	record->m_name = g_gameControllerSettings->m_names[0];
	if (p_network->m_menuState == 1) {
		GameControllerSession* session = g_gameControllerSession;
		p_network->m_raceMode = session->m_mode;
		p_network->m_raceTrack = session->m_track;
		p_network->m_raceWorld = session->m_selectedMode;
		// The settings' lap table, as PrepareSecondarySessionPlayers reads it.
		p_network->m_raceLaps =
			((const LegoS32*) g_gameControllerSettings)[(session->m_selectedMode + 2) * 5 + session->m_track];
		PrintDiagnostic("Server thinks there are %d laps", p_network->m_raceLaps);
		if (p_network->m_raceMode == 2) {
			NetworkSessionCircuit* circuit = GetNetworkSessionCircuit();
			p_network->m_circuitCount = circuit->m_count;
			for (LegoS32 race = 0; race < p_network->m_circuitCount; ++race) {
				p_network->m_circuitLaps[race] = circuit->m_laps[race];
				p_network->m_circuitWorlds[race] = circuit->m_worlds[race];
				p_network->m_circuitTracks[race] = circuit->m_tracks[race];
			}
			p_network->m_raceLaps = circuit->m_laps[0];
		}
	}
	record->m_received = 7;
}

// The three end-of-race requests a network client sends to the host from the
// menus (SecondaryManager menu actions): an 8-byte message {type, value} on
// channel 0xb, like StartMenuNetworkGame above.

// Message 0x1b: leave the game (the menu's quit while not the host). PS2
// NetworkControl::ThatsItManGameOverManGameOver; the working name predates
// that reading.
// STUB: LEGORACERS2 0x00494de0
void __fastcall SendSecondaryNetworkRestart(void* p_object, void*)
{
	NetworkAppLayer* network = (NetworkAppLayer*) p_object;
	LegoU32 message[2] = {0x1b, 0};
	g_controllerRecordingService->m_vtable->m_processValue(
		g_controllerRecordingService,
		NULL,
		message,
		sizeof(message),
		0xb,
		0,
		AllocateNetworkPayloadKey(&network->m_payloads, NULL)
	);
}

// Message 0x1c: go on to the next race of the session. PS2
// NetworkControl::LetsGoNextRaceDriverTypePeople.
// STUB: LEGORACERS2 0x00494e20
void __fastcall SendSecondaryNetworkNextRace(void* p_object, void*)
{
	NetworkAppLayer* network = (NetworkAppLayer*) p_object;
	LegoU32 message[2] = {0x1c, 1};
	g_controllerRecordingService->m_vtable->m_processValue(
		g_controllerRecordingService,
		NULL,
		message,
		sizeof(message),
		0xb,
		0,
		AllocateNetworkPayloadKey(&network->m_payloads, NULL)
	);
}

// Message 0x1e: play the same race again. PS2
// NetworkControl::IQuiteEnjoyedThatSoLetsDoItAgain.
// STUB: LEGORACERS2 0x00494e60
void __fastcall SendSecondaryNetworkContinue(void* p_object, void*)
{
	NetworkAppLayer* network = (NetworkAppLayer*) p_object;
	LegoU32 message[2] = {0x1e, 1};
	g_controllerRecordingService->m_vtable->m_processValue(
		g_controllerRecordingService,
		NULL,
		message,
		sizeof(message),
		0xb,
		0,
		AllocateNetworkPayloadKey(&network->m_payloads, NULL)
	);
}
// STUB: LEGORACERS2 0x00494f20
static NetworkTextInputQueue* __fastcall InitializeNetworkTextQueue(NetworkTextInputQueue* p_queue, void*)
{
	p_queue->m_writeIndex = p_queue->m_readIndex = p_queue->m_busy = 0;
	ClearNetworkTextQueue(p_queue, NULL);
	return p_queue;
}

// STUB: LEGORACERS2 0x00494fb0
static LegoU16 __fastcall DequeueNetworkTextCharacter(NetworkTextInputQueue* p_queue, void*)
{
	if (p_queue->m_writeIndex == p_queue->m_readIndex || p_queue->m_busy != 0) {
		return 0;
	}
	p_queue->m_busy = 1;
	LegoU16 character = p_queue->m_characters[p_queue->m_readIndex];
	if (++p_queue->m_readIndex == 64) {
		p_queue->m_readIndex = 0;
	}
	p_queue->m_busy = 0;
	return character;
}

// FUNCTION: LEGORACERS2 0x00495010
static void __fastcall ClearNetworkTextQueue(NetworkTextInputQueue* p_queue, void*)
{
	memset(p_queue->m_characters, 0, sizeof(p_queue->m_characters));
}

// STUB: LEGORACERS2 0x00495020
static NetworkChatState* __fastcall InitializeNetworkChat(NetworkChatState* p_chat, void*)
{
	p_chat->m_historyIndex = 0;
	p_chat->m_changed = 1;
	InitializeNetworkTextQueue(&p_chat->m_queue, NULL);
	ClearNetworkChatInput(p_chat, NULL);
	ClearNetworkChatHistory(p_chat, NULL);
	return p_chat;
}

// FUNCTION: LEGORACERS2 0x00495060
static void __fastcall ClearNetworkChatInput(NetworkChatState* p_chat, void*)
{
	memset(p_chat->m_input, 0, sizeof(p_chat->m_input));
	p_chat->m_inputLength = 0;
	p_chat->m_changed = 1;
}

// FUNCTION: LEGORACERS2 0x00495080
static void __fastcall ClearNetworkChatHistory(NetworkChatState* p_chat, void*)
{
	for (LegoS32 index = 0; index < 10; ++index) {
		// The last two WCHARs in each history record remain untouched.
		memset(p_chat->m_history[index], 0, 24 * sizeof(LegoU16));
	}
	p_chat->m_historyIndex = 9;
	p_chat->m_changed = 1;
}

// STUB: LEGORACERS2 0x004950c0
static void __fastcall AdvanceNetworkChatHistory(NetworkChatState* p_chat, void*)
{
	if (++p_chat->m_historyIndex == 10) {
		p_chat->m_historyIndex = 0;
	}
	memset(p_chat->m_history[p_chat->m_historyIndex], 0, 24 * sizeof(LegoU16));
}

// STUB: LEGORACERS2 0x00495150
static void __fastcall SendNetworkChatInput(NetworkChatState* p_chat, void*)
{
	NetworkAppLayer* network = (NetworkAppLayer*) g_gameController.m_networkApp;
	network->m_chatActive = 0;
	if (p_chat->m_input[0] != 0) {
		struct ChatMessage {
			LegoU32 m_type;
			LegoU16 m_text[24];
		} message;
		message.m_type = 1;
		const GameControllerName* name = NULL;
		for (LegoS32 index = 0; index < 8; ++index) {
			if (network->m_players[index].m_key == (LegoS32) p_chat->m_sender) {
				name = &network->m_players[index].m_name;
				break;
			}
		}
		AdvanceNetworkChatHistory(p_chat, NULL);
		LegoU16* history = p_chat->m_history[p_chat->m_historyIndex];
		for (LegoS32 initial = 0; initial < 3; ++initial) {
			history[initial] = message.m_text[initial] = name->m_text[initial];
		}
		history[3] = message.m_text[3] = ':';
		history[4] = message.m_text[4] = ' ';
		for (LegoS32 character = 0; character < 19; ++character) {
			history[5 + character] = message.m_text[5 + character] = p_chat->m_input[character];
		}
		LegoU32 payloadKey;
		g_controllerRecordingService->m_vtable->m_processValue(
			g_controllerRecordingService,
			NULL,
			(const LegoU32*) &message,
			sizeof(message),
			0x4a,
			p_chat->m_sender,
			&payloadKey
		);
		ClearNetworkChatInput(p_chat, NULL);
		p_chat->m_changed = 1;
	}
}

// STUB: LEGORACERS2 0x004952b0
void __fastcall UpdateNetworkChat(NetworkChatState* p_chat, void*)
{
	while (p_chat->m_queue.m_writeIndex != p_chat->m_queue.m_readIndex) {
		LegoU16 character = DequeueNetworkTextCharacter(&p_chat->m_queue, NULL);
		switch (character) {
		case 0:
			break;
		case 8:
			if (p_chat->m_inputLength > 0) {
				p_chat->m_input[--p_chat->m_inputLength] = 0;
				p_chat->m_changed = 1;
			}
			break;
		case 10:
		case 13:
			SendNetworkChatInput(p_chat, NULL);
			break;
		default:
			if (p_chat->m_inputLength < 18) {
				p_chat->m_input[p_chat->m_inputLength++] = character;
				p_chat->m_changed = 1;
			}
			break;
		}
	}
}
// FUNCTION: LEGORACERS2 0x00495360
static LegoU32* __fastcall AllocateNetworkPayloadKey(NetworkPayloadTracker* p_tracker, void*)
{
	for (LegoS32 index = 0; index < 128; ++index) {
		if (p_tracker->m_active[index] == 0) {
			p_tracker->m_active[index] = 1;
			return &p_tracker->m_keys[index];
		}
	}
	return NULL;
}

// STUB: LEGORACERS2 0x00495390
static void __fastcall PruneNetworkPayloadKeys(NetworkPayloadTracker* p_tracker, void*)
{
	ControllerRecordingService* service = g_controllerRecordingService;
	for (LegoS32 index = 0; index < 128; ++index) {
		if (p_tracker->m_active[index] != 0 &&
			(LegoS32) service->m_vtable->m_getProviderKeyValue(service, NULL, p_tracker->m_keys[index]) > 1) {
			service->m_vtable->m_removeProviderKey(service, NULL, p_tracker->m_keys[index]);
			p_tracker->m_active[index] = 0;
		}
	}
}
