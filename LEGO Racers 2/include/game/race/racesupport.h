#ifndef LR2_RACESUPPORT_H
#define LR2_RACESUPPORT_H

#include "game/controller/gamecontroller.h"
#include "math/vector3.h"

struct CheckPointRacer;
struct GameControllerSession;
struct NetworkAppLayer;

// The racer fields read by the race code (PS2 LegoRacer; the racer class
// itself is not recovered). The session lists the racers at +0x28.
struct RaceRacer : GameObject {
	LegoS32 m_controllerIndex;      // 0x058, GameController::m_controllers index (< 8)
	LegoU32 m_networkId;            // 0x05c
	undefined m_unk0x60[0x68 - 0x60];
	LegoS32 m_control;              // 0x068, 1 player, 2 computer; 3 is also counted as a player
	LegoS32 m_player;               // 0x06c, 1 for a player's racer
	undefined m_unk0x70[0x88 - 0x70];
	void* m_aiSupervisor;           // 0x088
	undefined m_unk0x8c[0xdc - 0x8c];
	LegoS32 m_action;               // 0x0dc, 5 while suspended (0x0044a4c0)
	undefined m_unk0xe0[0x11c - 0xe0];
	void* m_unk0x11c;               // 0x11c, heap block freed with the track
	CheckPointRacer* m_progress;    // 0x120, its checkpoint supervisor record
	undefined m_unk0x124[0x128 - 0x124];
	LegoFloat m_catchUp;            // 0x128, speed scale set by the catch-up rule
	undefined m_unk0x12c[0x1e8 - 0x12c];
	GameObject* m_mobile;           // 0x1e8, the object the AI supervisor drives
};
DECOMP_STATIC_ASSERT(offsetof(RaceRacer, m_control) == 0x68);
DECOMP_STATIC_ASSERT(offsetof(RaceRacer, m_aiSupervisor) == 0x88);
DECOMP_STATIC_ASSERT(offsetof(RaceRacer, m_action) == 0xdc);
DECOMP_STATIC_ASSERT(offsetof(RaceRacer, m_progress) == 0x120);
DECOMP_STATIC_ASSERT(offsetof(RaceRacer, m_catchUp) == 0x128);
DECOMP_STATIC_ASSERT(offsetof(RaceRacer, m_mobile) == 0x1e8);

// The racer table's slots past the game object base that the race code uses.
struct RaceRacerDispatch {
	GameObjectDispatchView m_base;
	void* m_unk0x50[3];
	void(__fastcall* m_setVelocity)(GameObject*, void*, const Vector3*, LegoU32); // 0x5c
	void* m_unk0x60;
	void(__fastcall* m_stop)(GameObject*, void*);                                 // 0x64
	void* m_unk0x68[2];
	void(__fastcall* m_unk0x70)(GameObject*, void*);                              // 0x70, at the end of a race
};
DECOMP_STATIC_ASSERT(offsetof(RaceRacerDispatch, m_setVelocity) == 0x5c);
DECOMP_STATIC_ASSERT(offsetof(RaceRacerDispatch, m_unk0x70) == 0x70);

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
