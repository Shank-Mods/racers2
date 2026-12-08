#ifndef LR2_LEGOMECHRACER_H
#define LR2_LEGOMECHRACER_H

#include "game/race/legoracer.h"
#include "math/vector3.h"

struct BossWalkerBody;
struct FoyerAnimationControllerView;

// The Mars boss: a walking mech (PS2 LegoMechRacer; racer type 2, table
// 0x0053175c, 0x228 bytes). There is no car: the racer's mobile is its own
// walker body (BossWalkerBody, tables 0x00531708 / 0x005316b8), driven by a
// cMechAIObject. The body blends an idle loop (layer 0) with a run loop
// (layer 1) whose speed (m_runSpeed) the accelerator raises and the brake
// lowers; below 0.6 the mech stops. m_action is 6 standing, 7 walking, 8
// (unused) a third state. Hits by a corkscrew, slizer or bloodhound reach the
// racer's slot +0x80 through the body's event slot, which raises a shield.
//
// LegoBergRacer (the Arctic boss) derives from it with other constants.
struct GameObjectTemplate;
struct LegoMechRacer : LegoRacer {
	void SetAction8();
	void SetAction(LegoS32 p_action);
	void UpdateStanding(LegoFloat p_elapsed);
	void UpdateWalking(LegoFloat p_elapsed);
	void LoadSounds();
	void ReleaseSounds();
	LegoMechRacer* ConstructLegoMechRacer(GameObjectTemplate* p_template);
	BossWalkerBody* m_body;                     // 0x1f4
	FoyerAnimationControllerView* m_animation;  // 0x1f8, the body's animation (+0x1e4)
	LegoS32 m_idleTrack;                        // 0x1fc, IDLE_LOOP
	undefined m_unk0x200[0x204 - 0x200];
	LegoS32 m_runTrack;                         // 0x204, SUPERRUN_LOOP (RUN_LOOP for the Berg)
	undefined m_unk0x208[0x214 - 0x208];
	Vector3 m_unk0x214;                         // 0x214, cleared by Initialize
	LegoFloat m_runSpeed;                       // 0x220, the run loop's rate
	LegoFloat m_runBlend;                       // 0x224, 0 standing .. 1 walking
};
DECOMP_SIZE_ASSERT(LegoMechRacer, 0x228);
DECOMP_STATIC_ASSERT(offsetof(LegoMechRacer, m_body) == 0x1f4);
DECOMP_STATIC_ASSERT(offsetof(LegoMechRacer, m_runSpeed) == 0x220);

// 0x00445ef0: the LegoRacer constructor, then the table above. The racer
// builder allocates 0x228 bytes for racer type 2.

// Slots shared with LegoBergRacer's table.
LegoU32 __fastcall GetLegoMechRacerSize(GameObject*, void*);                                       // 445f30
void __fastcall SetLegoWalkerRacerPosition(GameObject*, void*, const Vector3*, LegoU32);           // 446640
void __fastcall SetLegoWalkerRacerOrientation(GameObject*, void*, const Quaternion*, LegoU32);     // 43e710
void __fastcall SetLegoWalkerRacerIgnoreControllerInputs(GameObject*, void*, LegoU32);             // 446630

#endif // LR2_LEGOMECHRACER_H
