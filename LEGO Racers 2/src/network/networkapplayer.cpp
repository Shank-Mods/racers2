#include "network/networkapplayer.h"

#include "core/debug/diagnostics.h"
#include "decompthiscalltable.h"
#include "frontend/foyer/foyermanager.h"
#include "frontend/secondary/secondarydeferred.h"
#include "frontend/secondary/secondarymanager.h"
#include "frontend/secondary/secondarymenuinteraction.h"
#include "frontend/secondary/secondarymessagebox.h"
#include "game/controller/gamecontrollerconfig.h"
#include "game/modes/battlemanager.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/race/legoracer.h"
#include "game/race/racemanager.h"
#include "game/recording/controllerrecordingservice.h"
#include "game/session/gamecontrollersession.h"
#include "game/state/gamerandom.h"
#include "input/controller/inputcontrollermanager.h"
#include "math/floatround.h"
#include "memory/memoryheap.h"
#include "network/networkdeferred.h"
#include "network/networkfork.h"
#include "platform/timing/systemclock.h"

#include <new.h>
#include <string.h>

static GameObject* __fastcall DestroyNetworkAppLayer(GameObject*, void*, LegoU32);
static LegoU32 __fastcall NetworkControlGetObjectSize(GameObject*, void*);
static LegoU32 __fastcall UpdateNetworkAppLayer(GameObject*, void*, LegoFloat);
static void __fastcall RemoveNetworkAppLayer(GameObject* p_object, void*)
{
	p_object->Remove();
}
static void __cdecl OnNetworkPeerDeparture(LegoU32, LegoU32);
static NetworkTextInputQueue* __fastcall InitializeNetworkTextQueue(NetworkTextInputQueue*, void*);
static void __fastcall ClearNetworkTextQueue(NetworkTextInputQueue*, void*);

void __fastcall RefreshMenuDiscoveredNetworkSessions(GameObject*, void*);

static LegoU16 __fastcall DequeueNetworkTextCharacter(NetworkTextInputQueue*, void*);

// Retail ABI dispatch table: 0x005342bc, 21 slots through the size callback.
// GLOBAL: LEGORACERS2 0x005342bc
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
	&NetworkControlGetObjectSize
};

// GLOBAL: LEGORACERS2 0x00578070
static LegoFloat g_networkElapsedTime;

GameObject* __fastcall ConstructNetworkAppLayer(void* p_storage, void*, GameObjectTemplate* p_template)
{
	return new (p_storage) NetworkAppLayer(p_template);
}

// STUB: LEGORACERS2 0x004935b0
NetworkAppLayer::NetworkAppLayer(GameObjectTemplate* p_template)
	: GameObject(e_gameObjectClass9, p_template, NULL), m_serverName("TEST SERVER")
{
	m_state = 0;
	m_menuState = 3;
	m_sessionState = 11;
	m_discoveryState = 13;
	m_chat.InitializeNetworkChat();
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

// PS2 cNetworkControl::GetObjectSize.
// FUNCTION: LEGORACERS2 0x00493680
static LegoU32 __fastcall NetworkControlGetObjectSize(GameObject*, void*)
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
void NetworkAppLayer::ResetNetworkPlayers()
{
	LegoS32 player = 0;
	while (player < 8) {
		NetworkPlayerRecord& record = m_players[player];
		memset(&record, 0, sizeof(record));
		player++;
		record.m_key = -1;
		record.m_ready = 0;
		record.m_departureFrame = -1;
	}
}

// FUNCTION: LEGORACERS2 0x00493740
static void __cdecl OnNetworkPeerDeparture(LegoU32 p_key, LegoU32 p_delay)
{
	if (g_gameController.m_networkApp != NULL) {
		((NetworkAppLayer*) g_gameController.m_networkApp)->ScheduleNetworkPeerDeparture(p_key, p_delay);
	}
}

// STUB: LEGORACERS2 0x00493760
void NetworkAppLayer::ScheduleNetworkPeerDeparture(LegoU32 p_key, LegoU32 p_delay)
{
	LegoS32 index;
	for (index = 0; index < 8 && m_players[index].m_key != (LegoS32) p_key; ++index) {
	}
	if (index == 8) {
		index = -1;
	}
	LegoU32 frame = g_inputControllerManager->m_unk0x1c + p_delay;
	m_players[index].m_departureFrame = frame;
	LegoU32 message[3] = {0x19, p_key, g_inputControllerManager->m_unk0x1c + p_delay};
	LegoU32* payloadKey = m_payloads.AllocateNetworkPayloadKey();
	DecompThiscall(
		&g_controllerRecordingService->m_vtable->m_processValue,
		g_controllerRecordingService,
		message,
		sizeof(message),
		0x4b,
		0,
		payloadKey
	);
}

// PS2 cNetworkControl::StartServer.
// STUB: LEGORACERS2 0x004937f0
LegoBool32 NetworkAppLayer::StartServer()
{
	ControllerRecordingService* service = g_controllerRecordingService;
	DecompThiscallVoid(&service->m_vtable->m_setUnknownWord0xd8, service, 0);
	m_serverName = CharBuffer24("xxx's Game");
	for (LegoS32 index = 0; index < 3; ++index) {
		m_serverName.m_data[index] = (LegoChar) g_gameControllerSettings->m_names[0].m_text[index];
	}
	LegoBool32 result = DecompThiscall(&service->m_vtable->m_hostSession, service, m_serverName.m_data);
	if (result != 0) {
		m_sessionState = 1;
		DecompThiscallVoid(&service->m_vtable->m_setCurrentRecordName, service, "TESTNAME");
		m_chat.ClearNetworkChatHistory();
		m_chat.ClearInput();
		DecompThiscallVoid(&service->m_vtable->m_setUnknownWord0x2c, service, (LegoU32) &OnNetworkPeerDeparture);
	}
	return result;
}

// STUB: LEGORACERS2 0x004938b0
void NetworkAppLayer::LeaveMenuNetworkHost()
{
	ControllerRecordingService* service = g_controllerRecordingService;
	DecompThiscall(&service->m_vtable->m_restartPeerSession, service);
	service->m_vtable->m_setUnknownWord0x2c(service, NULL, 0);
	ResetNetworkPlayers();
	m_sessionState = 0;
	service->m_vtable->m_setUnknownWord0xd8(service, NULL, 0);
}

// STUB: LEGORACERS2 0x00493930
void NetworkAppLayer::LeaveMenuNetworkBrowser()
{
	ControllerRecordingService* service = g_controllerRecordingService;
	if (m_discoveryState == 1) {
		DecompThiscallVoid(&service->m_vtable->m_cancelPeerOperation, service);
	}
	DecompThiscallVoid(&service->m_vtable->m_setUnknownWord0x2c, service, 0);
	DecompThiscall(&service->m_vtable->m_initializePeer, service);
	ResetNetworkPlayers();
	m_discoveryState = 0;
}

// STUB: LEGORACERS2 0x004939c0
LegoBool32 NetworkAppLayer::JoinMenuNetworkSession(LegoS32 p_selected)
{
	if (p_selected >= m_discoveredSessionCount) {
		return FALSE;
	}
	ControllerRecordingService* service = g_controllerRecordingService;
	DecompThiscallVoid(&service->m_vtable->m_cancelPeerOperation, service);
	DecompThiscall(&service->m_vtable->m_connectToSession, service, p_selected);
	m_discoveryState = 2;
	LegoFloat center[2] = {0.5f, 0.5f};
	((SecondaryManager*) g_gameController.m_secondaryManager)->m_unk0x8c->Show(0x10e, center, 0.8f);
	m_messageTime = 10000.0f;
	return TRUE;
}

// STUB: LEGORACERS2 0x00493a40
static LegoU32 __fastcall UpdateNetworkAppLayer(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	NetworkAppLayer* network = (NetworkAppLayer*) p_object;
	g_networkElapsedTime += p_elapsed;
	if (network->m_state == 7 && (network->m_menuState == 1 || network->m_menuState == 2)) {
		DecompThiscall(&g_controllerRecordingService->m_vtable->m_waitForInput, g_controllerRecordingService);
		network->m_payloads.PruneNetworkPayloadKeys();
	}
	if (network->m_messageTime >= 0.0f) {
		network->m_messageTime -= p_elapsed;
		if (network->m_messageTime <= 0.0f) {
			((SecondaryManager*) g_gameController.m_secondaryManager)->m_unk0x8c->Close();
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
					DecompThiscallFunctionVoid(&SetNetworkRacerState, racer, 2);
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
		network->UpdateNetworkHost(p_elapsed);
	}
	else if (network->m_menuState == 2) {
		network->UpdateNetworkClient(p_elapsed);
	}
	return 1;
}

// STUB: LEGORACERS2 0x00493c40
void NetworkAppLayer::UpdateNetworkHost(LegoFloat p_elapsed)
{
	if ((LegoS32) m_sessionState >= 0) {
		this->MaintainNetworkPlayers(p_elapsed);
	}
	for (LegoS32 index = 0; index < 8; ++index) {
		NetworkPlayerRecord& record = m_players[index];
		if (record.m_waiting != 0) {
			record.m_waitTime += p_elapsed;
		}
	}
	ControllerRecordingService* service = g_controllerRecordingService;
	switch (m_sessionState) {
	case 1: {
		LegoU32 key = service->m_vtable->m_getCurrentRecordValue(service, NULL);
		LegoS32 index;
		for (index = 0; index < 8 && m_players[index].m_key != (LegoS32) key; ++index) {
		}
		if (index == 8) {
			return;
		}
		DecompThiscallFunctionVoid(&NetworkControlGetMyDataFromGameManager, this);
		DecompThiscallVoid(&service->m_vtable->m_setUnknownWord0xd8, service, 1);
		m_sessionState = 2;
		m_chat.m_sender = service->m_vtable->m_getCurrentRecordValue(service, NULL);
		return;
	}
	case 2:
		m_chat.UpdateNetworkChat();
		return;
	case 3:
		if (this->PrepareNetworkGame(p_elapsed) != 0) {
			DecompThiscallFunctionVoid(&CompleteNetworkLoading, this);
			m_sessionState = 4;
			m_discoveryTime = 0.0f;
		}
		return;
	case 4:
	case 6: {
		LegoS32 count = 0;
		for (LegoS32 index = 0; index < 8; ++index) {
			if (m_players[index].m_ready != 0) {
				++count;
			}
		}
		if (count == m_playerCount) {
			m_discoveryTime -= p_elapsed;
		}
		if (m_discoveryTime < 0.0f) {
			if (m_sessionState == 6) {
				this->BroadcastNetworkGo();
			}
			else {
				this->BroadcastNetworkRaceSetup();
			}
			for (LegoS32 index = 0; index < 8; ++index) {
				m_players[index].m_ready = 0;
			}
			AdvanceNetworkHostAfterBroadcast(this); // fork: retail never leaves states 4 and 6
		}
		return;
	}
	}
}

// STUB: LEGORACERS2 0x00493dd0
void NetworkAppLayer::UpdateNetworkClient(LegoFloat p_elapsed)
{
	if ((LegoS32) m_discoveryState > 2) {
		this->MaintainNetworkPlayers(p_elapsed);
	}
	ControllerRecordingService* service = g_controllerRecordingService;
	switch (m_discoveryState) {
	case 1:
		m_discoveryTime -= p_elapsed;
		if (m_discoveryTime < 0.0f) {
			DecompThiscallVoid(&service->m_vtable->m_enumerateHosts, service);
			m_discoveryTime = 5.0f;
		}
		DecompThiscallFunctionVoid(&RefreshMenuDiscoveredNetworkSessions, this);
		return;
	case 2: {
		LegoU32 state = service->m_vtable->m_getUnknownWord0x20(service, NULL);
		if (state == 2) {
			m_discoveryState = 3;
			m_discoveryTime = 0.0f;
			m_chat.ClearNetworkChatHistory();
			m_chat.ClearInput();
		}
		else if (state == 0) {
			LegoFloat center[2] = {0.5f, 0.5f};
			((SecondaryManager*) g_gameController.m_secondaryManager)->m_unk0x8c->Show(0x10d, center, 0.8f);
			m_messageTime = 5.0f;
			this->LeaveMenuNetworkBrowser();
			((MenuManager*) g_gameController.m_menuManager)->PopSecondaryMenuActions(1, 1);
		}
		return;
	}
	case 3:
		m_discoveryTime += p_elapsed;
		if (m_discoveryTime > 3.0f) {
			LegoU32 key = service->m_vtable->m_getCurrentRecordValue(service, NULL);
			LegoS32 index;
			for (index = 0; index < 8 && m_players[index].m_key != (LegoS32) key; ++index) {
			}
			if (index == 8) {
				return;
			}
			m_discoveryTime = 0.0f;
			DecompThiscallFunctionVoid(&NetworkControlGetMyDataFromGameManager, this);
			this->SendNetworkPlayerName(-1);
			this->SendNetworkPlayerCar(-1);
			this->SendNetworkPlayerCharacter(-1);
			m_discoveryState = 4;
			m_messageTime = 0.0f;
			m_chat.m_sender = service->m_vtable->m_getCurrentRecordValue(service, NULL);
		}
		return;
	case 4:
		m_chat.UpdateNetworkChat();
		return;
	case 5:
		if (this->PrepareNetworkGame(p_elapsed) != 0) {
			DecompThiscallFunctionVoid(&CompleteNetworkLoading, this);
			m_discoveryState = 6;
		}
		return;
	case 10: {
		if (m_hostLost != 0) {
			if (g_gameControllerSession->m_mode == 3) {
				((BattleManager*) g_gameController.m_battleManager)->QuitBattle();
			}
			else {
				((RaceManager*) g_gameController.m_raceManager)->FinishSecondaryRace(1);
			}
			this->LeaveMenuNetworkBrowser();
			((MenuManager*) g_gameController.m_menuManager)->PopSecondaryMenuActions(1, 1);
			return;
		}
		LegoS32 count = 0;
		for (LegoS32 index = 0; index < 8; ++index) {
			if (m_players[index].m_ready != 0) {
				++count;
			}
		}
		LegoS32 expected = m_playerCount;
		if ((g_gameControllerSession->m_mode == 3 && count == expected - 1) || count == expected) {
			LegoU32 message[2] = {0xe, 0};
			DecompThiscall(
				&service->m_vtable->m_processValue,
				service,
				message,
				sizeof(message),
				0x13,
				0,
				m_payloads.AllocateNetworkPayloadKey()
			);
			m_discoveryState = 11;
			for (LegoS32 index = 0; index < 8; ++index) {
				m_players[index].m_ready = 0;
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
void NetworkAppLayer::SendNetworkPlayerName(LegoS32 p_target)
{
	struct {
		LegoU32 m_id;
		GameControllerName m_name;
		LegoU32 m_directed;
	} message;
	message.m_id = e_networkPlayerName;
	message.m_name.Initialize();
	message.m_name = GetLocalNetworkPlayer(this)->m_name;
	message.m_directed = p_target != -1;
	ControllerRecordingService* service = g_controllerRecordingService;
	DecompThiscall(&service->m_vtable->m_processValue, service, (const LegoU32*) &message, sizeof(message), GetNetworkPlayerDataFlags(p_target), p_target, m_payloads.AllocateNetworkPayloadKey());
}

// Message 2: my car (0x2f4 bytes from my record's +0x40).
// STUB: LEGORACERS2 0x00494170
void NetworkAppLayer::SendNetworkPlayerCar(LegoS32 p_target)
{
	struct {
		LegoU32 m_id;
		LegoU8 m_car[g_networkCarBytes];
		LegoU32 m_directed;
	} message;
	message.m_id = e_networkPlayerCar;
	memcpy(message.m_car, GetLocalNetworkPlayer(this)->GetCar(), g_networkCarBytes);
	message.m_directed = p_target != -1;
	ControllerRecordingService* service = g_controllerRecordingService;
	service->m_vtable->m_processValue(
		service,
		NULL,
		(const LegoU32*) &message,
		sizeof(message),
		GetNetworkPlayerDataFlags(p_target),
		p_target,
		m_payloads.AllocateNetworkPayloadKey()
	);
}

// Message 3: my character's four body parts (my record's +0x30).
// STUB: LEGORACERS2 0x00494220
void NetworkAppLayer::SendNetworkPlayerCharacter(LegoS32 p_target)
{
	struct {
		LegoU32 m_id;
		LegoU32 m_parts[4];
		LegoU32 m_directed;
	} message;
	message.m_id = e_networkPlayerCharacter;
	message.m_parts[0] = message.m_parts[1] = message.m_parts[2] = message.m_parts[3] = 0;
	NetworkPlayerRecord* record = GetLocalNetworkPlayer(this);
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
		m_payloads.AllocateNetworkPayloadKey()
	);
}

// Asks player p_key for its name (message 0x29, part 1).
// FUNCTION: LEGORACERS2 0x004942f0
void NetworkAppLayer::RequestNetworkPlayerName(LegoU32 p_key)
{
	LegoU32 message[2];
	message[0] = 0x29;
	message[1] = 1;
	DecompThiscall(&g_controllerRecordingService->m_vtable->m_processValue, g_controllerRecordingService, message, sizeof(message), 2, p_key, &p_key);
}

// Asks player p_key for its car (message 0x29, part 2).
// FUNCTION: LEGORACERS2 0x00494330
void NetworkAppLayer::RequestNetworkPlayerCar(LegoU32 p_key)
{
	LegoU32 message[2];
	message[0] = 0x29;
	message[1] = 2;
	DecompThiscall(&g_controllerRecordingService->m_vtable->m_processValue, g_controllerRecordingService, message, sizeof(message), 2, p_key, &p_key);
}

// Asks player p_key for its character parts (message 0x29, part 4).
// FUNCTION: LEGORACERS2 0x00494370
void NetworkAppLayer::RequestNetworkPlayerCharacter(LegoU32 p_key)
{
	LegoU32 message[2];
	message[0] = 0x29;
	message[1] = 4;
	DecompThiscall(&g_controllerRecordingService->m_vtable->m_processValue, g_controllerRecordingService, message, sizeof(message), 2, p_key, &p_key);
}

// FUNCTION: LEGORACERS2 0x004943b0
void NetworkAppLayer::StartMenuNetworkGame()
{
	if (m_sessionState == 2) {
		LegoU32 message[2] = {0x15, 0};
		const ControllerRecordingServiceDispatchView* dispatch = g_controllerRecordingService->m_vtable;
		DecompThiscallTable(
			dispatch,
			&ControllerRecordingServiceDispatchView::m_processValue,
			g_controllerRecordingService,
			message,
			sizeof(message),
			0xb,
			0,
			m_payloads.AllocateNetworkPayloadKey()
		);
		for (LegoS32 index = 0; index < 8; ++index) {
			m_players[index].m_waiting = 1;
			m_players[index].m_waitTime = 0.0f;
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
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld p_value
		fistp result
	}
#else
	result = RoundToNearestEvenInt(p_value);
#endif
	return result;
}

// Host: shuffles the grid (up to ten passes of random neighbour swaps),
// derives the lock-step input delay from the slowest player's answer time
// since "start", and sends the race setup (message 0x16) to everyone,
// itself included. PS2 NetworkControl::ServerStartingRace.
// STUB: LEGORACERS2 0x00494420
void NetworkAppLayer::BroadcastNetworkRaceSetup()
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
		NetworkPlayerRecord* record = &m_players[FindNetworkPlayer(this, ids[player])];
		if (slowest < record->m_waitTime) {
			slowest = record->m_waitTime;
		}
	}
	LegoS32 frameTime =
		(LegoS32) (g_inputControllerManager->m_pollMultiplier * 1000 / g_inputControllerManager->m_frequency) - 5;

	NetworkRaceSetupMessage message;
	message.m_id = e_networkRaceSetup;
	message.m_inputDelay = RoundNetworkValue(slowest / (LegoFloat) frameTime) + 5;
	message.m_track = m_raceTrack;
	message.m_laps = m_raceLaps;
	message.m_mode = m_raceMode;
	message.m_world = m_raceWorld;
	message.m_playerCount = count;
	if (message.m_mode == 2) {
		message.m_circuitCount = m_circuitCount;
		for (LegoS32 race = 0; race < message.m_circuitCount; ++race) {
			message.m_circuitWorlds[race] = m_circuitWorlds[race];
			message.m_circuitTracks[race] = m_circuitTracks[race];
			message.m_circuitLaps[race] = m_circuitLaps[race];
		}
		message.m_laps = m_circuitLaps[0];
	}
	if (count > 0) {
		memcpy(message.m_playerIds, ids, count * sizeof(LegoU32));
	}
	message.m_seed = seed;
	DecompThiscall(
		&service->m_vtable->m_processValue,
		service,
		(const LegoU32*) &message,
		sizeof(message),
		0x0b,
		ids[0],
		m_payloads.AllocateNetworkPayloadKey()
	);
}

static inline void ShowNetworkMessage(LegoU32 p_text)
{
	LegoFloat center[2] = {0.5f, 0.5f};
	((SecondaryManager*) g_gameController.m_secondaryManager)->m_unk0x8c->Show(p_text, center, 0.8f);
}

// Keeps the player records in step with the service's player list: a
// record missing for more than two seconds is dropped (outside a race), or,
// if it was the host, the client leaves the lobby or hands the remote
// racers to the computer; new players get a free record. Not while a track
// loads. PS2 NetworkControl::MaintainPlayerData.
// STUB: LEGORACERS2 0x00494670
void NetworkAppLayer::MaintainNetworkPlayers(LegoFloat p_elapsed)
{
	if (m_discoveryState == 7 || m_sessionState == 5 || m_discoveryState == 8 ||
		m_sessionState == 6) {
		return;
	}
	ControllerRecordingService* service = g_controllerRecordingService;
	LegoU32 ids[8];
	DecompThiscallVoid(&service->m_vtable->m_copyRecordValues, service, ids, (LegoU32*) &m_playerCount);

	if ((LegoS32) m_discoveryState >= 4 || (LegoS32) m_sessionState >= 2) {
		NetworkPlayerRecord* record = m_players;
		for (LegoS32 remaining = 8; remaining != 0; --remaining, ++record) {
			LegoS32 key = record->m_key;
			if (key < 0) {
				continue;
			}
			LegoBool32 present = FALSE;
			for (LegoS32 index = 0; index < m_playerCount; ++index) {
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
			if (key == (LegoS32) DecompThiscall(&service->m_vtable->m_findOccupiedRecordValue, service) &&
				m_menuState == 2) {
				// The host has gone.
				if (m_discoveryState == 4) {
					this->LeaveMenuNetworkBrowser();
					((MenuManager*) g_gameController.m_menuManager)->PopSecondaryMenuActions(1, 1);
				}
				else {
					for (LegoS32 racer = 0; racer < (LegoS32) g_gameControllerSession->m_unk0x18; ++racer) {
						LegoRacer* object = (LegoRacer*) g_gameControllerSession->m_unk0x28[racer];
						if (object->m_control == 3) {
							DecompThiscallFunctionVoid(&SetNetworkRacerState, object, 2);
						}
					}
					m_hostLost = 1;
				}
				ShowNetworkMessage(0x10c);
				m_messageTime = 5.0f;
			}
			else if (!((LegoS32) m_sessionState >= 7 && (LegoS32) m_sessionState < 10) &&
					 !((LegoS32) m_discoveryState >= 9 && (LegoS32) m_discoveryState < 12)) {
				memset(record, 0, sizeof(*record));
				record->m_key = -1;
				record->m_waiting = 0;
				record->m_departureFrame = -1;
			}
		}
	}

	for (LegoS32 index = 0; index < m_playerCount; ++index) {
		if (FindNetworkPlayer(this, ids[index]) != -1) {
			continue;
		}
		for (LegoS32 slot = 0; slot < 8; ++slot) {
			NetworkPlayerRecord* record = &m_players[slot];
			if (record->m_key == -1) {
				memset(record, 0, sizeof(*record));
				record->m_key = ids[index];
				record->m_waiting = 0;
				// Retail clears the departure frame of record `index`, not of
				// the new record (whose frame stays 0). Kept as in retail; the
				// fork's race setup handler resets every departure frame.
				m_players[index].m_departureFrame = -1;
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
LegoBool32 NetworkAppLayer::PrepareNetworkGame(LegoFloat p_elapsed)
{
	m_discoveryTime -= p_elapsed;
	if (!(m_discoveryTime < 0.0f)) {
		return FALSE;
	}

	m_discoveryTime = 2.0f;
	LegoBool32 ready = TRUE;
	NetworkPlayerRecord* player = m_players;
	for (LegoS32 count = 8; count != 0; --count, ++player) {
		LegoS32 key = player->m_key;
		if (key == -1 ||
			key == (LegoS32) DecompThiscallTable(
					   g_controllerRecordingService->m_vtable,
					   &ControllerRecordingServiceDispatchView::m_getCurrentRecordValue,
					   g_controllerRecordingService
				   )) {
			continue;
		}
		LegoU32 received = player->m_received;
		if ((received & 1) == 0) {
			this->RequestNetworkPlayerName(key);
			ready = FALSE;
		}
		if ((received & 2) == 0) {
			this->RequestNetworkPlayerCar(key);
			ready = FALSE;
		}
		if ((received & 4) == 0) {
			this->RequestNetworkPlayerCharacter(key);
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
	DecompThiscall(&service->m_vtable->m_processValue, service, message, sizeof(message), 0x13, 0, p_network->m_payloads.AllocateNetworkPayloadKey());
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
void NetworkAppLayer::BroadcastNetworkGo()
{
	LegoU32 message[2] = {e_networkGo, 0};
	ControllerRecordingService* service = g_controllerRecordingService;
	DecompThiscall(&service->m_vtable->m_processValue, service, message, sizeof(message), 0x4b, 0, m_payloads.AllocateNetworkPayloadKey());
}

// Copies the local player's character, car and name (session player 0,
// settings name 0) into my record; the host also keeps the race choice
// (mode, world, track, laps, and the circuit for mode 2). PS2
// NetworkControl::GetMyDataFromGameManager.
// PS2 cNetworkControl::GetMyDataFromGameManager.
// STUB: LEGORACERS2 0x00494b20
void __fastcall NetworkControlGetMyDataFromGameManager(NetworkAppLayer* p_network, void*)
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
// FUNCTION: LEGORACERS2 0x00494de0
void NetworkAppLayer::SendSecondaryNetworkRestart()
{
	LegoU32 message[2] = {0x1b, 0};
	const ControllerRecordingServiceDispatchView* dispatch = g_controllerRecordingService->m_vtable;
	DecompThiscallTable(
		dispatch,
		&ControllerRecordingServiceDispatchView::m_processValue,
		g_controllerRecordingService,
		message,
		sizeof(message),
		0xb,
		0,
		m_payloads.AllocateNetworkPayloadKey()
	);
}

// Message 0x1c: go on to the next race of the session. PS2
// NetworkControl::LetsGoNextRaceDriverTypePeople.
// FUNCTION: LEGORACERS2 0x00494e20
void NetworkAppLayer::SendSecondaryNetworkNextRace()
{
	LegoU32 message[2] = {0x1c, 1};
	const ControllerRecordingServiceDispatchView* dispatch = g_controllerRecordingService->m_vtable;
	DecompThiscallTable(
		dispatch,
		&ControllerRecordingServiceDispatchView::m_processValue,
		g_controllerRecordingService,
		message,
		sizeof(message),
		0xb,
		0,
		m_payloads.AllocateNetworkPayloadKey()
	);
}

// Message 0x1e: play the same race again. PS2
// NetworkControl::IQuiteEnjoyedThatSoLetsDoItAgain.
// FUNCTION: LEGORACERS2 0x00494e60
void NetworkAppLayer::SendSecondaryNetworkContinue()
{
	LegoU32 message[2] = {0x1e, 1};
	const ControllerRecordingServiceDispatchView* dispatch = g_controllerRecordingService->m_vtable;
	DecompThiscallTable(
		dispatch,
		&ControllerRecordingServiceDispatchView::m_processValue,
		g_controllerRecordingService,
		message,
		sizeof(message),
		0xb,
		0,
		m_payloads.AllocateNetworkPayloadKey()
	);
}
// STUB: LEGORACERS2 0x00494f20
static NetworkTextInputQueue* __fastcall InitializeNetworkTextQueue(NetworkTextInputQueue* p_queue, void*)
{
	p_queue->m_writeIndex = p_queue->m_readIndex = p_queue->m_busy = 0;
	DecompThiscallFunctionVoid(&ClearNetworkTextQueue, p_queue);
	return p_queue;
}

// FUNCTION: LEGORACERS2 0x00494fb0
static LegoU16 __fastcall DequeueNetworkTextCharacter(NetworkTextInputQueue* p_queue, void*)
{
	if (p_queue->m_writeIndex == p_queue->m_readIndex) {
		return 0;
	}
	if (p_queue->m_busy != 0) {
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

// FUNCTION: LEGORACERS2 0x00495020
NetworkChatState* NetworkChatState::InitializeNetworkChat()
{
	m_historyIndex = 0;
	m_changed = 1;
	DecompThiscallFunction(&InitializeNetworkTextQueue, &m_queue);
	ClearInput();
	ClearNetworkChatHistory();
	return this;
}

// FUNCTION: LEGORACERS2 0x00495060
void NetworkChatState::ClearInput()
{
	memset(m_input, 0, sizeof(m_input));
	m_inputLength = 0;
	m_changed = 1;
}

// FUNCTION: LEGORACERS2 0x00495080
void NetworkChatState::ClearNetworkChatHistory()
{
	for (LegoS32 index = 0; index < 10; ++index) {
		// The last two WCHARs in each history record remain untouched.
		memset(m_history[index], 0, 24 * sizeof(LegoU16));
	}
	m_historyIndex = 9;
	m_changed = 1;
}

// STUB: LEGORACERS2 0x004950c0
void NetworkChatState::AdvanceNetworkChatHistory()
{
	if (++m_historyIndex == 10) {
		m_historyIndex = 0;
	}
	memset(m_history[m_historyIndex], 0, 24 * sizeof(LegoU16));
}

// STUB: LEGORACERS2 0x00495150
void NetworkChatState::SendNetworkChatInput()
{
	NetworkAppLayer* network = (NetworkAppLayer*) g_gameController.m_networkApp;
	network->m_chatActive = 0;
	if (m_input[0] != 0) {
		struct ChatMessage {
			LegoU32 m_type;
			LegoU16 m_text[24];
		} message;
		message.m_type = 1;
		const GameControllerName* name = NULL;
		for (LegoS32 index = 0; index < 8; ++index) {
			if (network->m_players[index].m_key == (LegoS32) m_sender) {
				name = &network->m_players[index].m_name;
				break;
			}
		}
		AdvanceNetworkChatHistory();
		LegoU16* history = m_history[m_historyIndex];
		for (LegoS32 initial = 0; initial < 3; ++initial) {
			history[initial] = message.m_text[initial] = name->m_text[initial];
		}
		history[3] = message.m_text[3] = ':';
		history[4] = message.m_text[4] = ' ';
		for (LegoS32 character = 0; character < 19; ++character) {
			history[5 + character] = message.m_text[5 + character] = m_input[character];
		}
		LegoU32 payloadKey;
		g_controllerRecordingService->m_vtable->m_processValue(
			g_controllerRecordingService,
			NULL,
			(const LegoU32*) &message,
			sizeof(message),
			0x4a,
			m_sender,
			&payloadKey
		);
		ClearInput();
		m_changed = 1;
	}
}

// STUB: LEGORACERS2 0x004952b0
void NetworkChatState::UpdateNetworkChat()
{
	while (m_queue.m_writeIndex != m_queue.m_readIndex) {
		LegoU16 character = DecompThiscallFunction(&DequeueNetworkTextCharacter, &m_queue);
		switch (character) {
		case 0:
			break;
		case 8:
			if (m_inputLength > 0) {
				m_input[--m_inputLength] = 0;
				m_changed = 1;
			}
			break;
		case 10:
		case 13:
			this->SendNetworkChatInput();
			break;
		default:
			if (m_inputLength < 18) {
				m_input[m_inputLength++] = character;
				m_changed = 1;
			}
			break;
		}
	}
}
// FUNCTION: LEGORACERS2 0x00495360
LegoU32* NetworkPayloadTracker::AllocateNetworkPayloadKey()
{
	for (LegoS32 index = 0; index < 128; ++index) {
		if (m_active[index] == 0) {
			m_active[index] = 1;
			return &m_keys[index];
		}
	}
	return NULL;
}

// STUB: LEGORACERS2 0x00495390
void NetworkPayloadTracker::PruneNetworkPayloadKeys()
{
	ControllerRecordingService* service = g_controllerRecordingService;
	for (LegoS32 index = 0; index < 128; ++index) {
		if (m_active[index] != 0 &&
			(LegoS32) service->m_vtable->m_getProviderKeyValue(service, NULL, m_keys[index]) > 1) {
			service->m_vtable->m_removeProviderKey(service, NULL, m_keys[index]);
			m_active[index] = 0;
		}
	}
}
