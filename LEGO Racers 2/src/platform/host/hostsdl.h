#ifndef LR2_HOSTSDL_H
#define LR2_HOSTSDL_H

// Private to the SDL2 backends (src/platform/host/hostappsdl.cpp and
// hostinputsdl.cpp): the application backend owns the event pump on the
// main thread and hands every event to the input backend, which keeps the
// keyboard, mouse and controller state the game's input thread reads.

#include <SDL.h>

// One event, as it comes off the queue (main thread).
void HostSdlInputEvent(const SDL_Event* p_event);
// After each pump (main thread): expires timed rumble and refreshes
// rumble that has no end.
void HostSdlInputUpdate();

#endif // LR2_HOSTSDL_H
