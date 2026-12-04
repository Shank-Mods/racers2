# Porting: the matching helpers and their portable branch

The end goal is a portable, moddable source port (for example to the Wii,
PowerPC with GCC). Matching the original instruction by instruction is a
secondary goal, but the matching work added helpers that only work with
32-bit x86 Visual C++. This page lists them, explains why they exist and how
the same source compiles elsewhere. Written 2026-12-02 (round 11).

## The switch

`util/portable.h` (included by `util/types.h` and `util/decomp.h`, so by
every game file) defines `LR2_MSVC_X86_TRICKS`:

| Build | `LR2_MSVC_X86_TRICKS` | Code used |
| --- | --- | --- |
| VC6 (or any 32-bit x86 MSVC), normal | 1 | the matching tricks: retail's exact instructions |
| VC6 with `/DLR2_PORTABLE` | 0 | the portable branch (to test it with the real toolchain) |
| any other compiler or CPU | 0 | the portable branch |

Every helper has an `#if LR2_MSVC_X86_TRICKS` branch and an `#else` branch
that does the same thing in standard C++98. Test it with `#if`, never
`#ifdef` (it is always defined). The normal VC6 build is unchanged: its
objects are identical before and after the portable branches were added
(`tools/fork/objcmp.py`, below).

A second switch, `LR2_PLATFORM_LAYER` (same file, follows
`LR2_MSVC_X86_TRICKS`), selects the operating-system layer: in portable
builds the game reaches the clock, threads, files and user folders through
`platform/host/*.h` instead of Win32. Design, inventory of every OS and
DirectX call, and the stages: `docs/platform-layer.md`; progress:
`docs/wip/platform-layer.md`.

## The helpers

| Helper | Where | Why it exists (matching) | Portable branch |
| --- | --- | --- | --- |
| `DecompThiscall`, `DecompThiscallVoid` | `util/decomp.h` | Retail calls methods through tables with the object in ECX and EDX untouched. The rebuild's tables hold `__fastcall` "bridges" (object, unused, args...); calling one normally emits an `xor edx, edx` retail lacks. The helper reinterprets the function pointer as a member-function pointer, which only MSVC's x86 ABI allows (undefined behaviour in C++). | `(*slot)((O) object, NULL, args...)`: a plain call of the bridge |
| `DecompThiscallTable` | `util/decomp.h` | Same, but keeps retail's `call [eax + offset]` when the result also lands in EAX | `(table->*slot)((O) object, NULL, args...)` |
| `DecompThiscallFunction`, `...Void` | `util/decomp.h` | Same for a direct call of a known bridge (`call function`, no EDX clear) | `function(object, NULL, args...)` |
| `__fastcall`, `__cdecl`, `__stdcall`, `__thiscall` | everywhere (about 4,700 uses) | Retail's register conventions; most `__fastcall` functions are member functions in disguise (second parameter = EDX, unused) | `util/portable.h` defines them away on non-Windows targets; on Windows (MinGW, clang) the compiler handles them. Behaviour does not depend on the convention as long as every declaration agrees, which it does. |
| `LR2_FORCEINLINE` | `util/portable.h` (first use: `render/models/modelshadowgeneration.cpp`, round 16) | Retail compiled a few large functions as one body; VC6 stops expanding ordinary inline helpers once the caller is large, so the named helpers need `__forceinline` | plain `inline` |
| `__declspec(...)` | 11 uses (`noreturn` guard for unfinished code, one `dllimport`) | Microsoft syntax | defined away on non-Windows targets |
| `AbsoluteFloat` | `math/floatabs.h` | Retail clears the sign bit through memory (`and 0x7fffffff`) instead of `fabs` | `fabs` (same result for every value; the bit trick is also a strict-aliasing violation) |
| `RoundFloatToInt` | `math/floatround.h` | Retail converts with `fistp` (round to nearest, ties to even) where a C cast truncates | `RoundToNearestEvenInt`, below |
| `RoundToNearestEvenInt` | `math/floatround.h` (portable only) | | Round half to even in C; out-of-range values and NaN give `0x80000000` like `fistp`'s "integer indefinite". Tested against `fistp` on 20 million floats plus edge cases (halves, ±2^31), identical. |
| `CopyMemoryBlock`, `FillMemoryBlock`, `ZeroMemoryBlock` | `memory/memoryblock.h` | Retail inlines an assembly `rep movsd/stosd` copy/fill | `memcpy` / `memset` (callers never overlap) |
| 52 local `__asm { fld x; fistp y }` blocks | 43 game files | the same `fistp` rounding written in place (retail inlined it) | each wrapped in `#if LR2_MSVC_X86_TRICKS`; `#else y = RoundToNearestEvenInt(x);` |
| other inline x87 assembly | `globaloverlaytextdraw.cpp` (fsin), `charactervisualbody.cpp` (fsin/fcos), `gamecontrollerrendercallbacks.cpp` (crystal material sine), `bitmapfontloader.cpp` (fsqrt), `rendererresourcecache.cpp` (frame-rate scale), `foyeranimationcontroller.cpp`, `foyeranimationplayer.cpp` (fcomp status tests), `controllersceneobject.cpp` (pulse) | retail kept these values on the x87 stack | C with `sin`/`cos`/`sqrt` and ordinary comparisons; the comments next to each `#else` give the status-bit meaning (C0 = below, C3 = equal, all set = unordered/NaN) |
| `InitializeRendererFloatingPoint`, `Save/RestoreFloatingPointControl` | `platform/system/platformfpu.cpp` | set the x87 precision to 24 bits (rounding stays to nearest) | nothing to do: SSE and PowerPC do single-precision float arithmetic natively |
| `ReadSystemClockCycles` | `platform/timing/systemclock.cpp` | `rdtsc` | `QueryPerformanceCounter` (the clock measures the counter's rate at start-up, so any steady counter works) |
| `GameObjectType` / `GameObjectClass` | `game/objects/gamemanager.h` | makes VC6 build the type word in the argument slot like retail | plain C++, nothing to change |
| `DECOMP_SIZE_ASSERT`, `DECOMP_STATIC_ASSERT` | `util/decomp.h` | check class sizes against retail | portable, but only enabled by `ENABLE_DECOMP_ASSERTS`; the sizes assume 32-bit pointers and 4-byte alignment of doubles, so leave them off on other ABIs |
| `STUB(addr)`, `MATCHING(addr)` | `util/decomp.h` | stop VC6 folding placeholder bodies | portable (a store to a global) |
| `#pragma warning(...)` | `compat.h`, `editormodels.h`, `memoryblock.h` | silence VC6 warnings | now inside `#ifdef _MSC_VER` |

### Not done yet

- `src/frontend/foyer/foyermanagerstate.cpp` had one unwrapped `__asm` block (wrapped 2026-12-02)
  (`fptan`, a half-angle tangent) that is not wrapped: that folder was being
  edited by another branch. Its portable form is
  `result = 0.5f / (LegoFloat) tan(p_angle * 0.5f);` (`fdivr half` divides
  0.5 by the tangent).
- New code: wrap any new `__asm` the same way, and call bridges through the
  helpers above (or as real member functions), never with a hand-made
  member-pointer cast.

## Other non-standard C++ fixed for other compilers

- VC6 lets a `for (int i ...)` variable live after the loop. Nine loops that
  rely on it now declare the variable before the loop (same code from VC6).
- `GameObject::~GameObject();` inside a derived destructor is now
  `this->GameObject::~GameObject();` (GCC rejects the first form).
- Explicit constructor calls (`this->LegoRacer::LegoRacer(template)`, in the
  Berg and Mech racer constructors) are Microsoft C++; under `#if
  defined(_MSC_VER)` they stay, elsewhere they are the same construction in
  place (`new (this) LegoRacer(template)`). Found in stage 4, when the two
  units stopped needing `<windows.h>` and reached GCC's parser.
- Microsoft C runtime names (`_stricmp`, `_strnicmp`, `_vsnprintf`, `_strupr`,
  `_strlwr`, `_itoa`) are mapped to standard or inline equivalents in
  `util/portable.h` on non-Windows targets.
- `<new.h>` (pre-standard Microsoft name of `<new>`, about 100 files) is
  provided by `port/include/new.h`; put `port/include` on the include path
  of non-Microsoft builds only.
- `3rdparty/libogg/include/ogg/config_types.h` (used only off Windows) now
  includes `<stdint.h>`.

## Checking

| Check | Command | Result (2026-12-02) |
| --- | --- | --- |
| VC6 output unchanged | save `build/msvc/obj`, build, `python tools/fork/objcmp.py <saved obj> build/msvc/obj` | 551 objects, 0 with different code or data |
| Matching unchanged | `python tools/compare.py` | exit 0, 2162 exact, no function changed |
| VC6 compiles and links the portable branch | `python tools/build.py --define LR2_PORTABLE --build-dir build/portable ...` (same other options as the normal build) | builds `build/portable/LEGO Racers 2.exe`; 268 objects differ from the normal build, as expected. Not run in game yet. |
| Non-MSVC compilers | `python tools/fork/portable_check.py` | clang-cl 19 (Microsoft-compatible mode, VC6 and DirectX 8 headers, `LR2_PORTABLE`): 548 of 551 units; the other 3 (DirectShow movie code) fail only inside the SDK's base-class headers. avr32-g++ 4.3.2 (WinAVR; 32-bit, big-endian, non-x86, newlib, no Windows headers): 176 of 551 units compile, the other 375 stop at `windows.h` or DirectX headers. 0 failures in game code. |

The avr32 GCC is the closest stand-in on this PC for devkitPPC: same GCC
generation, big-endian, 32-bit pointers, newlib. Its 176 units include most
of physics, math, the race/world/AI logic, scene effects and 20 or so files
that use each kind of thiscall helper. The script finds the compilers at their
installed paths (`--clang`, `--gcc` to change them).

## Building a port

Defines: `LR2_PORTABLE` (only needed with an x86 MSVC; implied elsewhere),
`NDEBUG`. Do not define `ENABLE_DECOMP_ASSERTS` unless the target uses the
same 32-bit layout.

Include paths: `LEGO Racers 2/include`, `util`, `port/include` (non-Microsoft
compilers only), `3rdparty/libogg/include`, `3rdparty/libvorbis/include`.

GCC flags worth using:

- `-fno-strict-aliasing`: the recovered code reads floats as integers through
  pointer casts in many places.
- `-fsigned-char`: `LegoS8` is plain `char`, signed on x86 but unsigned on
  PowerPC and ARM.
- C++98 (`-std=gnu++98`) or later; `override` is defined away before C++11
  by `util/compat.h`.

What is still platform-specific (375 of 551 units include one of these,
mostly through about 30 headers such as `render/core/renderer.h`,
`audio/service/audioservice.h`, `input/devices/inputdevice.h`,
`io/files/winfile.h` and `platform/window/*.h`):

- **Direct3D 8** (`render/`): device, textures, vertex buffers, render states,
  D3DX helpers. Since stage 5 (part 1) portable builds reach it through
  `platform/host/hostrender.h` (Direct3D 8 on Windows; an OpenGL 2.1 / GLES
  2 skeleton for SDL2 builds; GX planned); inventory and design in
  `docs/renderer-port.md`. `render/` still needs the Direct3D 8 records off
  Windows (part 2).
- **DirectSound** (`audio/`): sound buffers, 3D sound, streaming. Since
  stage 4 portable builds reach it through `platform/host/hostaudio.h`
  (DirectSound on Windows, a software mixer with SDL2 output elsewhere;
  `docs/platform-layer.md`); the whole `audio/` folder but
  `audioservice.cpp` (through `core/application/application.h`) compiles
  without Windows headers. The Ogg Vorbis decoder (`3rdparty/`) is
  portable C.
- **DirectInput 8** (`input/`): keyboard, joysticks, force feedback. Since
  stage 3 portable builds reach it through `platform/host/hostinput.h`
  (DirectInput on Windows, SDL2 elsewhere; `docs/platform-layer.md`).
- **DirectPlay 8** (`network/`): the cut network mode; behind a 34-slot service
  table, so it can be replaced as a whole.
- **DirectShow** (`video/`, `STRMBASE.LIB`): intro movies; replace with a
  portable decoder rather than porting (see `docs/roadmap.md`).
- **Win32**: window and message loop (`platform/window`, `core/application`),
  registry and preferences, dialog resources, `MessageBox`. Since
  2026-12-03 the clock and timers, the input poll lock, game file access
  (`WinFile`) and the user-data folder go through the host layer in
  portable builds (`docs/platform-layer.md`, stage 1); so do the start-up
  and message loop, the game window, message boxes, the registry
  (`settings.ini` off Windows) and the remaining process calls (stage 2;
  Win32 and an SDL2 skeleton as backends).

Beyond compiling:

- **Byte order.** The game reads its data files (models, textures, tracks,
  save data) by casting buffers to structures. All files are little-endian;
  a big-endian port (Wii) must swap on load. `LR2_BIG_ENDIAN` /
  `LR2_SWAP_ON_LOAD` (`util/portable.h`) and `util/byteorder.h` do this; the
  formats and their status are in `docs/data-formats.md`. Data the game
  writes with one width and reads with another in memory (colour bytes of a
  `u32`, controller input words, bitfields read as masks) uses
  `LR2_WORD_BYTE` / `LR2_LE_WORD` from `util/portable.h` or reversed
  bitfields; list in `docs/data-formats.md`, "In-memory byte order".
- **Pointer size.** The code assumes 32-bit pointers in places (pointers
  stored in `LegoU32` fields and table words, structure sizes from retail).
  A 64-bit port needs those found and fixed; 32-bit targets (Wii) do not.
- **Floating point.** The game runs the x87 in 24-bit precision; float
  arithmetic on SSE or PowerPC (with `FLT_EVAL_METHOD` 0) gives the same
  results in almost all cases. Results that depend on extended range (for
  example a product that underflows a float but not the x87 register) can
  differ in the last bit. Lock-step network play would need deterministic
  maths across machines.
