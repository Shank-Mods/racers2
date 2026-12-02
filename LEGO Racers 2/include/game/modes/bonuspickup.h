#ifndef LR2_BONUSPICKUP_H
#define LR2_BONUSPICKUP_H

#include "game/objects/gamemanager.h"
#include "math/vector3.h"

#include <stddef.h>

// A pickup of the bonus games ("cBonusPickup", type 10; PS2 BonusPickup): a
// physical model object (0x180 bytes, scene/objects/foyermodelrender.h) that
// the weapons manager's BonusPickupRenderer draws as a spinning sphere, with
// the world's bonus model (the bonus game manager's +0xdc path) bobbing above
// it. A racer touching it gets the "HIT A BONUS PICKUP" event, which the racer
// passes on to the bonus game manager. The manager moves it through its
// states with SetBonusPickupState.
struct BonusPickup : GameObject {
	void Destruct();

	// m_state values (SetBonusPickupState).
	enum {
		e_stateOff = 0,       // hidden, no collisions (2 does the same)
		e_stateShown = 1,     // shown, touchable, the model bobs
		e_stateCollected = 3, // the model flies from one point to another, then the pickup is off
		e_stateReturning = 4  // the model bobs, touchable but the sphere is hidden; shown after 2 s
	};

	undefined m_model[0x180 - 0x58]; // 0x058, the physical model object's state (lifecycle at 0x58)
	LegoS32 m_state;                 // 0x180
	GameObject* m_bonusModel;        // 0x184, the bobbing model, a "NoName" physical model object
	LegoFloat m_timer;               // 0x188, wraps at 0.05 s while shown; the flight time when collected
	LegoFloat m_bobTime;             // 0x18c, wraps at 0.75 s
	LegoFloat m_returnTime;          // 0x190, left in state 4
	Vector3 m_flightStart;           // 0x194
	Vector3 m_flightOffset;          // 0x1a0, end minus start
	Vector3 m_terrainMinimum;        // 0x1ac, the pickup is kept 3 inside the terrain
	Vector3 m_terrainMaximum;        // 0x1b8
};
DECOMP_SIZE_ASSERT(BonusPickup, 0x1c4);
DECOMP_STATIC_ASSERT(offsetof(BonusPickup, m_state) == 0x180);
DECOMP_STATIC_ASSERT(offsetof(BonusPickup, m_returnTime) == 0x190);
DECOMP_STATIC_ASSERT(offsetof(BonusPickup, m_terrainMaximum) == 0x1b8);

void __fastcall SetBonusPickupState(
	BonusPickup* p_pickup,
	void*,
	LegoS32 p_state,
	const Vector3* p_flightStart,
	const Vector3* p_flightEnd
); // 496250
LegoBool32 __fastcall IsBonusPickupReturning(BonusPickup* p_pickup, void*); // 496430

#endif // LR2_BONUSPICKUP_H
