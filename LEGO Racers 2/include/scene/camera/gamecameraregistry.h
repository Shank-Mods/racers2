#ifndef LR2_GAMECAMERAREGISTRY_H
#define LR2_GAMECAMERAREGISTRY_H

#include "game/objects/gamemanager.h"

// The active-camera counter is a GameManager method in retail (callers pass
// the manager in ECX, though the body reads only the object registry). It is
// declared on this view rather than in gamemanager.h: one more GameManager
// member changes VC6's register choices in LoadCharacterFaceTextures, an
// unrelated exact function whose file includes that header (measured
// 2026-12-05: any extra declaration there gives 98.15%).
class GameCameraRegistry : public GameManager {
public:
	LegoS32 CountActiveGameCameras();
};

inline LegoS32 CountActiveGameCameras(GameManager* p_manager)
{
	return static_cast<GameCameraRegistry*>(p_manager)->CountActiveGameCameras();
}

#endif
