#ifndef LR2_GAMEEVENTNAMES_H
#define LR2_GAMEEVENTNAMES_H

#include "core/strings/charbuffer24.h"

// The event names game objects pass to each other's message slot (+0x3c):
// the receiver compares the name it gets with these buffers (strncmp over
// 24 bytes), so senders pass the buffers themselves. Retail builds them in
// one file's start-up code (0x00491830..0x004919b0, between that file's two
// pi copies); they are defined in game/character/charactervisualbodylifecycle.cpp.

extern CharBuffer24 g_pitSurfaceContactEventName;  // "PIT SURFACE CONTACT"
extern CharBuffer24 g_hitPickupEventName;          // "HIT A PICKUP"
extern CharBuffer24 g_hitGoldenBrickEventName;     // "HIT A GOLDEN BRICK"
extern CharBuffer24 g_hitBonusVortexEventName;     // "HIT A BONUS VORTEX"
extern CharBuffer24 g_playerWantsWeaponEventName;  // "PLAYER WANTS WEAPON"
extern CharBuffer24 g_playerDemandsWeaponEventName; // "PLAYER DEMANDS WEAPON"
extern CharBuffer24 g_playerFiresWeaponEventName;  // "PLAYER FIRES WEAPON"
extern CharBuffer24 g_hitByCorkScrewEventName;     // "HIT BY CORK SCREW"
extern CharBuffer24 g_hitBySlizerEventName;        // "HIT BY SLIZER"
extern CharBuffer24 g_hitByBloodhoundEventName;    // "HIT BY BLOODHOUND"
extern CharBuffer24 g_hitBonusPickupEventName;     // "HIT A BONUS PICKUP"
extern CharBuffer24 g_hitRacerEventName;           // "HIT A RACER"
extern CharBuffer24 g_hitIceSpikeEventName;        // "HIT AN ICE SPIKE"

#endif // LR2_GAMEEVENTNAMES_H
