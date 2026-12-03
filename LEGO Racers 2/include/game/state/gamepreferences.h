#ifndef LR2_GAMEPREFERENCES_H
#define LR2_GAMEPREFERENCES_H
#include "types.h"

#if LR2_PLATFORM_LAYER
#include "platform/host/hostwintypes.h"
#else
#include <windows.h>
#endif
#include "game/controller/gamecontroller.h"

// The language, media path and CD checks are GameController members; this
// form is for callers outside the controller.
inline LegoBool32 GetRegistryMediaPath(const LegoChar** p_path, LegoU32 p_useCdPath)
{
	return g_gameController.GetRegistryMediaPath(p_path, p_useCdPath);
}
#endif
