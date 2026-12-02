#ifndef LR2_CHARACTERWALKER_H
#define LR2_CHARACTERWALKER_H

#include "scene/objects/foyertemplateinstance.h"

struct LegoRacer;

// The walking body shared by the minifigure's body (CharacterVisualBodyInstance)
// and the two walking bosses' bodies (0x39c bytes; constructor 0x00452460,
// tables 0x00531e78 / 0x00531e28). A FoyerTemplateInstance with the walking
// state that ApplyCharacterBodyMotion, TurnCharacterBody and the footstep
// audio use; BindCharacterVisualBodyTemplate (0x004524c0) sets it up.
//   +0x2a4 the racer whose rage and hits the body follows (may be NULL)
//   +0x304 footstep audio on; +0x308 source count; +0x30c.. the sources
//   +0x338 footstep cue count; +0x33c.. cues of {frame, value, source}
struct CharacterWalker : FoyerTemplateInstance {
	undefined m_unk0x2a4[0x39c - 0x2a4];

	CharacterWalker(GameObjectTemplate* p_template);
};
DECOMP_SIZE_ASSERT(CharacterWalker, 0x39c);

// The body of a walking boss racer (0x3a0 bytes): the walker plus its racer.
// LegoMechRacer's (0x00445ec0) and LegoBergRacer's (0x0043e0c0) constructors
// differ only in their tables.
struct BossWalkerBody : CharacterWalker {
	LegoRacer* m_racer; // 0x39c, set by the racer's Initialize

	BossWalkerBody(GameObjectTemplate* p_template) : CharacterWalker(p_template) {}
};
DECOMP_SIZE_ASSERT(BossWalkerBody, 0x3a0);

// Retail tables (game/character/charactervisualbodylifecycle.cpp).
extern const FoyerTemplateInstanceDispatch g_characterWalkerDispatch;          // 0x00531e78
extern const PhysicalLifecycleDispatch g_characterWalkerLifecycleDispatch;     // 0x00531e28
extern const FoyerTemplateInstanceDispatch g_mechWalkerBodyDispatch;           // 0x00531708
extern const PhysicalLifecycleDispatch g_mechWalkerBodyLifecycleDispatch;      // 0x005316b8
extern const FoyerTemplateInstanceDispatch g_bergWalkerBodyDispatch;           // 0x00531370
extern const PhysicalLifecycleDispatch g_bergWalkerBodyLifecycleDispatch;      // 0x00531320

// The walker set-up (retail thiscall 0x004524c0): p_racer goes to +0x2a4,
// p_value to +0x2ec.
void __fastcall BindCharacterVisualBodyTemplate(GameObject* p_body, void*, LegoRacer* p_racer, LegoU32 p_value);

#endif // LR2_CHARACTERWALKER_H
