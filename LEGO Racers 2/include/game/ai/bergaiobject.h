#ifndef LR2_BERGAIOBJECT_H
#define LR2_BERGAIOBJECT_H

#include "game/ai/mechaiobject.h"

// The computer driver of the Arctic boss, the walking ice giant
// ("cBergAIObject", 0x2e8 bytes). LegoBergRacer asks for it by name before
// the racer is initialised. Retail's code is cMechAIObject's with other
// constants (a top speed of 21 plus 21 x the difficulty, a speed band up to
// 42, edge braking from a share of 0.6, a quick 0.8 s start and a restart
// only 2 above the route point); it keeps Mech's Initialize (slot +0x10) and
// ReturnToRoute. In addition it throws icicles (weapon kind 9), first after
// two seconds and then every interval, which shrinks by 0.05 s per throw down
// to one second.
//
// Registration 0x00453430, construct 0x00453450, constructor 0x00453480,
// object table 0x00531f30, factory table 0x00531f20.
struct BergAIObject : MechAIObject {
	BergAIObject(GameObjectTemplate* p_template);

	void Reset();
	void ResetStartTimer();
	LegoU32 Update(LegoFloat p_elapsed);
	void Steer(LegoFloat p_elapsed);
	void ChooseTarget();
	LegoBool32 SwerveAroundTarget();
	LegoBool32 PassTarget();
	void Restart();
	void CheckDirection(LegoFloat p_elapsed);
	void ThrowIcicles();

	LegoFloat m_weaponTime;     // 0x2e0, since the last throw
	LegoFloat m_weaponInterval; // 0x2e4
};
DECOMP_SIZE_ASSERT(BergAIObject, 0x2e8);
DECOMP_STATIC_ASSERT(offsetof(BergAIObject, m_weaponTime) == 0x2e0);

#endif // LR2_BERGAIOBJECT_H
