#ifndef LR2_GAMEENTRY_H
#define LR2_GAMEENTRY_H

#include "portable.h"

#if LR2_PLATFORM_LAYER
#include "platform/host/hostwintypes.h"
#else
#include <windows.h>
#endif

int WINAPI RunGameInstance(HINSTANCE p_instance, HINSTANCE p_previous, LPSTR p_commandLine, int p_showCommand);

#endif // LR2_GAMEENTRY_H
