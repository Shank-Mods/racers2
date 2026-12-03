#ifndef LR2_USERDATAPATH_H
#define LR2_USERDATAPATH_H

#include "types.h"

#if !LR2_PLATFORM_LAYER
#include <windows.h>
#endif

// GameController::BuildUserDataPath builds the per-user "Games/LEGO Racers 2"
// directory path and, when requested, creates both appended directories.
#include "game/controller/gamecontroller.h"

#endif // LR2_USERDATAPATH_H
