#ifndef LR2_NETWORKDEFERRED_H
#define LR2_NETWORKDEFERRED_H
#include "network/networkapplayer.h"

// NetworkAppLayer (PS2 cNetworkControl) operations used outside the class's
// own unit, network/networkapplayer.cpp. PS2 names in the comments.
 // MaintainPlayerData
void __fastcall InitializeNetworkLocalPlayer(NetworkAppLayer*, void*);     // GetMyDataFromGameManager
 // CheckDataIsPresent
void __fastcall CompleteNetworkLoading(NetworkAppLayer*, void*);           // LoadingComplete
               // BroadcastSyncPulse
        // ServerStartingRace
// p_target: a player id, or -1 for everyone.
void __fastcall SetNetworkRacerState(void*, void*, LegoU32);
#endif
