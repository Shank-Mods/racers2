#ifndef LR2_LEGOBERGRACER_H
#define LR2_LEGOBERGRACER_H

#include "game/race/legomechracer.h"

// The Arctic boss: the walking ice giant (PS2 LegoBergRacer; racer type 4,
// table 0x005313c4, 0x228 bytes). Laid out and built like LegoMechRacer with
// a cBergAIObject, a RUN_LOOP between 0.3 and 1.1, m_action 9 standing and 10
// walking, one "Thud" footstep and no shield; weapon hits do nothing.
struct LegoBergRacer : LegoMechRacer {
	void SetAction(LegoS32 p_action);
	void UpdateStanding(LegoFloat p_elapsed);
	void UpdateWalking(LegoFloat p_elapsed);
	void SetupFootsteps();
};
DECOMP_SIZE_ASSERT(LegoBergRacer, 0x228);

// 0x0043e0e0: the LegoRacer constructor, then the table above. The racer
// builder allocates 0x228 bytes for racer type 4.
LegoBergRacer* __fastcall ConstructLegoBergRacer(LegoBergRacer* p_this, void*, GameObjectTemplate* p_template);

#endif // LR2_LEGOBERGRACER_H
