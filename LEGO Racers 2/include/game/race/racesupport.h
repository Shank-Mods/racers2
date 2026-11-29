#ifndef LR2_RACESUPPORT_H
#define LR2_RACESUPPORT_H

#include "game/controller/gamecontroller.h"
#include "game/race/legoracer.h"
#include "math/vector3.h"

struct CheckPointRacer;
struct GameControllerSession;
struct NetworkAppLayer;

// The racers the session lists at +0x28 are LegoRacers (game/race/legoracer.h).
typedef LegoRacer RaceRacer;
typedef LegoRacerDispatch RaceRacerDispatch;

// The session's per-player kind (1 = a person), 0x344 bytes apart from +0x58.
inline LegoS32 GetSessionPlayerKind(GameControllerSession* p_session, LegoS32 p_index)
{
	return *(LegoS32*) ((LegoU8*) p_session + 0x58 + p_index * 0x344);
}

LegoU32 __fastcall IsAnyPlayerButtonPressed(void*, void*, LegoU32 p_mask);                  // 406810
void __fastcall ReinitializeRaceObjects(GameController*, void*);                            // 4086e0
void __fastcall ResetInGameManagers(GameController*, void*);                                // 4091a0
void __fastcall DestroyTrack(GameController*, void*);                                       // 409e50
void __fastcall SetRacerInputRecorded(GameController*, void*, GameObject* p_racer, LegoU32); // 40a150
void __fastcall SetControllerTrackScore(void*, void*, LegoU32, LegoU32, const GameControllerScore*); // 40af60
LegoU32 __fastcall IsSecondaryButtonPressed(GameObject*, void*, LegoU32 p_mask);            // 429060
GameObject* __fastcall RecordRaceWinner(GameObject*, void*);                                // 42a7e0
void __fastcall DeactivateAllWeapons(GameObject*, void*);                                   // 4907f0
void __fastcall MarkNetworkRacerFinished(NetworkAppLayer*, void*, LegoU32 p_networkId);     // 494d10
LegoU32 __fastcall CanEndNetworkRace(NetworkAppLayer*, void*);                              // 494d80

// In game/ai/aisupervisor.cpp: the supervisor's AI object driving p_mobile
// (PS2 AISupervisor::GetAIObject), and handing that object to another mobile
// (PS2 AISupervisor::ChangeRegisteredObject).
GameObject* __fastcall GetAISupervisorObject(void* p_supervisor, void*, GameObject* p_mobile);      // 4b61f0
void __fastcall ChangeAISupervisorObject(void* p_supervisor, void*, GameObject* p_old, GameObject* p_new); // 4b61b0

// In racemanager.cpp.
void __fastcall BuildCreditsRoll(void*, void*);           // 40c460
void __fastcall StopRaceStartSounds(GameObject*, void*);  // 40eb50
void __fastcall ResetStartOfRace(GameObject*, void*);     // 4107b0

#endif
