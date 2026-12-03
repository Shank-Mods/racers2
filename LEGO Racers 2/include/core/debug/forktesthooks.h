#ifndef LR2_FORKTESTHOOKS_H
#define LR2_FORKTESTHOOKS_H

#include "types.h"

// Fork test hooks, not in retail (src/core/debug/forktesthooks.cpp; user
// guide in docs/testing.md, details in docs/fork-notes.md "In-game test
// hooks"). Every hook does nothing unless its command-line option is given:
//
//   /capture <dir> <times>   save the rendered frame as BMP at test times
//                            ("10,30,60" or "every:5") and at /exitafter
//   /testlog <file>          one key=value line per test second, plus events
//   /inputscript <file>      timed keys merged into the DirectInput keyboard
//   /exitafter <seconds>     end the process (exit code 0) at that test time
//
// "Test time" is real seconds since the process started (a /timescale
// option was tried and dropped: it changed race results; docs/fork-notes.md).
// Relative paths are taken inside the TMP/TEMP folder.
// None of these functions has a retail address; they are called from dispatch
// bridges and fork code only, so no retail function changes shape.

class DisplayRenderer;

void ForkTestHooksStartup();                         // WinMain adapter
LegoBool32 ForkTestHooksWantRenderInactive();        // /capture draws while inactive
void ForkTestHooksSceneBegun(LegoBool32 p_began);    // BeginScene bridge
void ForkTestHooksBeforePresent(DisplayRenderer* p); // Present bridge
void ForkTestHooksMergeKeyboard(LegoU8* p_keyState); // keyboard read bridge, 256 DIK bytes
LegoBool32 ForkTestHooksScriptKeyDown(LegoU32 p_dik);
void ForkTestHooksGuard(LegoU32 p_originalAddress);  // unfinished-function guard
LegoFloat ForkTestHooksTime();

#endif // LR2_FORKTESTHOOKS_H
