#ifndef LR2_NETWORKFORK_H
#define LR2_NETWORKFORK_H

#include "network/networkapplayer.h"

// Fork code, not in retail: LAN network play behind "/network"
// (network/networkfork.cpp, docs/wip/network.md).

// NetworkAppLayer's setup slot (dispatch +0x10). Runs retail's
// GameObject::Initialize and, with "/network", starts the DirectPlay service.
void __fastcall InitializeNetworkAppLayer(GameObject*, void*);

// Called by UpdateNetworkHost right after it sent the race setup (state 4)
// or "go" (state 6); retail has no code for the next host state.
void AdvanceNetworkHostAfterBroadcast(NetworkAppLayer* p_network);

#endif
