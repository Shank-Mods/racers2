#ifndef LR2_NETWORKDEFERRED_H
#define LR2_NETWORKDEFERRED_H
#include "network/networkapplayer.h"

// NetworkAppLayer (PS2 cNetworkControl) operations used outside the class's
// own unit, network/networkapplayer.cpp. PS2 names in the comments.
void __fastcall MaintainNetworkPlayers(NetworkAppLayer*, void*, LegoFloat); // MaintainPlayerData
void __fastcall InitializeNetworkLocalPlayer(NetworkAppLayer*, void*);     // GetMyDataFromGameManager
LegoBool32 __fastcall PrepareNetworkGame(NetworkAppLayer*, void*, LegoFloat); // CheckDataIsPresent
void __fastcall CompleteNetworkLoading(NetworkAppLayer*, void*);           // LoadingComplete
void __fastcall BroadcastNetworkGo(NetworkAppLayer*, void*);               // BroadcastSyncPulse
void __fastcall BroadcastNetworkRaceSetup(NetworkAppLayer*, void*);        // ServerStartingRace
// p_target: a player id, or -1 for everyone.
void __fastcall SendNetworkPlayerName(NetworkAppLayer*, void*, LegoS32);
void __fastcall SendNetworkPlayerCar(NetworkAppLayer*, void*, LegoS32);
void __fastcall SendNetworkPlayerCharacter(NetworkAppLayer*, void*, LegoS32);
void __fastcall RequestNetworkPlayerName(NetworkAppLayer*, void*, LegoU32);
void __fastcall RequestNetworkPlayerCar(NetworkAppLayer*, void*, LegoU32);
void __fastcall RequestNetworkPlayerCharacter(NetworkAppLayer*, void*, LegoU32);
void __fastcall SetNetworkRacerState(void*, void*, LegoU32);
#endif
