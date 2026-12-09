#ifndef LR2_EFFECTSMANAGER_H
#define LR2_EFFECTSMANAGER_H

#include "game/objects/gamemanager.h"
#include "scene/effects/effectsystems.h"

// In-game owner of the effect systems. Created by CreateInGameManagers and
// stored in GameController +0xa4. Its setup routine at 0x00470ce0 (PS2
// EffectsManager::InitialiseObject) allocates the thirteen systems below; see
// effectsystems.h for what is known about each.
// Construction parameters of the effects manager (PS2 sInitEffectsManager):
// an object template copied from the base one.
struct EffectsManagerTemplate : GameObjectTemplate {
	EffectsManagerTemplate(const GameObjectTemplate& p_base) : GameObjectTemplate(p_base) {}
};

struct EffectsManager : GameObject {
	EffectsManager(GameObjectTemplate* p_template);
	~EffectsManager();
	void Initialize();
	void Remove();
	LegoU32 Update(LegoU32 p_elapsed);
	void Draw();

	EffectSmoke* m_smoke;                 // 0x58
	EffectRandomVectors* m_randomVectors; // 0x5c
	EffectSparkles* m_sparkles;           // 0x60
	EffectExplosions* m_explosions;       // 0x64
	EffectUnk0x684* m_unk0x68;            // 0x68
	EffectSkidmarks* m_skidmarks;         // 0x6c
	EffectSkidmarks* m_furrows;           // 0x70, skid mark kind 1
	EffectSkidmarks* m_iceCracks;         // 0x74, skid mark kind 2
	EffectDustPuffs* m_dustPuffs;         // 0x78
	EffectGeysers* m_geysers;             // 0x7c
	EffectFireworks* m_fireworks;         // 0x80
	EffectFlares* m_flares;           // 0x84
	EffectFlameTrails* m_flameTrails;     // 0x88
};
DECOMP_SIZE_ASSERT(EffectsManager, 0x8c);

extern const GameObjectDispatchView g_effectsManagerDispatch;

#endif // LR2_EFFECTSMANAGER_H
