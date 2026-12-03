#ifndef LR2_INPUTHANDLES_H
#define LR2_INPUTHANDLES_H

// DirectInput's types for the input code, and the handle types its records
// keep. The retail-matching build uses the DirectInput 8 interfaces
// directly; portable builds reach the same calls through the host layer
// (platform/host/hostinput.h, docs/platform-layer.md stage 3), whose handles
// take the interface pointers' place (same size, so the records keep
// retail's layout).

#include "portable.h"

#if LR2_PLATFORM_LAYER
#include "platform/host/hostinput.h"

typedef HostInput* InputSystemHandle;
typedef HostInputDevice* InputDeviceHandle;
typedef HostInputEffect* InputEffectHandle;
#else
#include "directx8.h"

typedef LPDIRECTINPUT8A InputSystemHandle;
typedef LPDIRECTINPUTDEVICE8A InputDeviceHandle;
typedef LPDIRECTINPUTEFFECT InputEffectHandle;
#endif

#endif // LR2_INPUTHANDLES_H
