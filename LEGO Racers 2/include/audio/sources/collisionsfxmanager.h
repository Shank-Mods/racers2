#ifndef LR2_COLLISIONSFXMANAGER_H
#define LR2_COLLISIONSFXMANAGER_H

#include "audio/service/audioservice.h"
#include "game/objects/gamemanager.h"

class Vector3;

// In-game owner of the fourteen impact sounds ("Col01".."Col14"). Created by
// CreateInGameManagers and stored in GameController +0xd0. The PS2 symbols call
// it CollisionSFXManager.
struct CollisionSfxManager : GameObject {
	CollisionSfxManager(GameObjectTemplate* p_template);
	void Initialize();
	void Remove();
	void PlayImpact(LegoS32 p_sound, const Vector3* p_position, LegoFloat p_speed);
	LegoFloat GetImpactVolume(LegoFloat p_speed);

	LegoS32 m_soundCount;             // 0x58
	AudioSourceRecord* m_sounds[14];  // 0x5c
	undefined m_unk0x94[0xdc - 0x94]; // 0x94
};
DECOMP_SIZE_ASSERT(CollisionSfxManager, 0xdc);

extern const GameObjectSizedDispatchView g_collisionSfxManagerDispatch;

#endif // LR2_COLLISIONSFXMANAGER_H
