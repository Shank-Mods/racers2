#ifndef LR2_NETWORKDEFERRED_H
#define LR2_NETWORKDEFERRED_H
#include "network/networkapplayer.h"

// NetworkControl (PS2 cNetworkControl) operations used outside the class's
// own unit, network/networkapplayer.cpp. PS2 names in the comments.
void __fastcall NetworkControlGetMyDataFromGameManager(NetworkControl*, void*); // GetMyDataFromGameManager
void __fastcall CompleteNetworkLoading(NetworkControl*, void*);                 // LoadingComplete
// p_target: a player id, or -1 for everyone.
void __fastcall SetNetworkRacerState(void*, void*, LegoU32);
#endif
