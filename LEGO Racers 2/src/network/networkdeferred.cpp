#include "network/networkdeferred.h"

#include "core/debug/diagnostics.h"
#include "game/recording/controllerrecordingservice.h"

#include <windows.h>

// Deliberate first-menu milestone scaffolding. None of these bodies recovers
// the original behavior. Keep this unit separate so actual implementations can
// replace each entry without altering the implemented startup path.
static void FailDeferredNetworkPath(const LegoChar* p_name)
{
	ReportFatalError("Unfinished post-menu network operation: %s", p_name);
	ExitProcess(1);
}

// STUB: LEGORACERS2 0x004940c0
void __fastcall SendNetworkPlayerCar(NetworkAppLayer*, void*, LegoS32)
{
	FailDeferredNetworkPath("SendNetworkPlayerCar (original 004940c0)");
}

// STUB: LEGORACERS2 0x00494170
void __fastcall SendNetworkPlayerCharacter(NetworkAppLayer*, void*, LegoS32)
{
	FailDeferredNetworkPath("SendNetworkPlayerCharacter (original 00494170)");
}

// STUB: LEGORACERS2 0x00494220
void __fastcall SendNetworkPlayerState(NetworkAppLayer*, void*, LegoS32)
{
	FailDeferredNetworkPath("SendNetworkPlayerState (original 00494220)");
}

// STUB: LEGORACERS2 0x00494420
void __fastcall BeginNetworkGame(NetworkAppLayer*, void*)
{
	FailDeferredNetworkPath("BeginNetworkGame (original 00494420)");
}

// STUB: LEGORACERS2 0x00494670
void __fastcall ProcessNetworkMessages(NetworkAppLayer*, void*, LegoFloat)
{
	FailDeferredNetworkPath("ProcessNetworkMessages (original 00494670)");
}

// Every two seconds, asks each remote player for the parts (bits 1 car,
// 2 character, 4 state of the record's word +0x20) not yet received.
// Returns TRUE once a check finds nothing missing.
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
		LegoU32 received = *(LegoU32*) ((LegoU8*) player + 0x20);
		if ((received & 1) == 0) {
			RequestNetworkPlayerCar(p_network, NULL, key);
			ready = FALSE;
		}
		if ((received & 2) == 0) {
			RequestNetworkPlayerCharacter(p_network, NULL, key);
			ready = FALSE;
		}
		if ((received & 4) == 0) {
			RequestNetworkPlayerState(p_network, NULL, key);
			ready = FALSE;
		}
	}
	return ready;
}

// STUB: LEGORACERS2 0x00494a50
void __fastcall ConfigureNetworkGame(NetworkAppLayer*, void*)
{
	FailDeferredNetworkPath("ConfigureNetworkGame (original 00494a50)");
}

// STUB: LEGORACERS2 0x00494ae0
void __fastcall FinishNetworkGame(NetworkAppLayer*, void*)
{
	FailDeferredNetworkPath("FinishNetworkGame (original 00494ae0)");
}

// STUB: LEGORACERS2 0x00494b20
void __fastcall InitializeNetworkLocalPlayer(NetworkAppLayer*, void*)
{
	FailDeferredNetworkPath("InitializeNetworkLocalPlayer (original 00494b20)");
}
