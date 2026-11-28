#ifndef LR2_EFFECTSMANAGER_H
#define LR2_EFFECTSMANAGER_H

#include "game/objects/gamemanager.h"

// In-game owner of the effect systems. Created by CreateInGameManagers and
// stored in GameController +0xa4. Its setup routine at 0x00470ce0 (PS2
// EffectsManager::InitialiseObject) allocates the thirteen systems below; the
// member names are working names taken from the recovered code that reads them
// and from the PS2 names of the routines that set them up.
struct EffectsManager : GameObject {
	EffectsManager(GameObjectTemplate* p_template);
	~EffectsManager();

	void* m_unk0x58;            // 0x58, 0x40c bytes, table 0x00532d28
	void* m_randomVectors;      // 0x5c, 0x3c bytes, built at 0x0047b230
	void* m_unk0x60;            // 0x60, 0x7dc bytes, table 0x00532d14
	void* m_explosions;         // 0x64, 0xd0 bytes, PS2 ExplosionManager
	void* m_unk0x68;            // 0x68, 0x684 bytes
	void* m_unk0x6c;            // 0x6c, 0x34 bytes, built at 0x0047a2d0
	void* m_unk0x70;            // 0x70, 0x34 bytes, table 0x00532d00
	void* m_unk0x74;            // 0x74, 0x34 bytes, table 0x00532cec
	void* m_collisionParticles; // 0x78, 0x810 bytes, built at 0x00470710
	void* m_unk0x7c;            // 0x7c, 0x24 bytes, built at 0x00477fd0
	void* m_bodyInputGroup;     // 0x80, 0x14 bytes, built at 0x00475a50
	void* m_unk0x84;            // 0x84, 0x1818 bytes, table 0x00532cd8
	void* m_flameTrails;        // 0x88, 0x4440 bytes, PS2 EffectFlameTrails
};
DECOMP_SIZE_ASSERT(EffectsManager, 0x8c);

extern const GameObjectDispatchView g_effectsManagerDispatch;

#endif // LR2_EFFECTSMANAGER_H
