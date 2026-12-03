# The platform layer: design for the source port

Written 2026-12-03. Status and next steps: `docs/wip/platform-layer.md`.
Background: `docs/porting.md` (the `LR2_PORTABLE` / `LR2_MSVC_X86_TRICKS`
scheme for compiler tricks), `docs/roadmap.md`.

The end goal is a portable, moddable source port: first target in mind the
Wii (PowerPC, devkitPPC), also Linux, macOS and the Steam Deck. The game
code is already plain C++98 that compiles with other compilers
(`docs/porting.md`). What still ties it to Windows is the operating system and
DirectX: this page lists every such place, groups them, and describes the
layer that replaces them, one subsystem at a time, without changing the
retail-matching Windows build.

## 1. Inventory: where the game touches the OS and hardware

Counted on 2026-12-03 (branch work/thiscall-windows at 93cf67dc) with a
scanner over `LEGO Racers 2/src` (calls of Win32 functions and of DirectX
COM methods, per file and per enclosing function; numbers are call sites,
approximate where a method name is shared, e.g. `Release`, `Lock`).

| Subsystem | Call sites | Files | Where | Seam (the game class everything goes through) |
| --- | ---: | ---: | --- | --- |
| Direct3D 8 + D3DX | ~300 | 51 (45 in `render/`) | device, textures, vertex/index buffers, render and texture-stage states, transforms, lights, draw calls, present | `DisplayRenderer` (`render/core/renderer.h`); states through `SetCachedRenderState` / `SetCachedTextureStageState` (`render/resources/renderercache.cpp`); buffers through `RendererVertexBuffer` / `RendererIndexBuffer` dispatch tables |
| DirectSound 8 | ~116 | 14, all in `audio/` | device, mono/stereo/3D buffers, 3D listener, streamed music (MS-ADPCM) and commentary (Ogg Vorbis) | `AudioService` plus three output-provider dispatch tables (mono, stereo, 3D: `audio/output/audiooutputdispatch.cpp`) |
| DirectInput 8 | ~66 | 9, all in `input/` | keyboard, mouse, joysticks, force feedback effects | `InputDeviceService` and `KeyboardInputDevice` / `MouseInputDevice` / `JoystickInputDevice`; polled by `InputControllerManager` on a timer |
| DirectShow | ~34 + `STRMBASE.LIB` | 3 in `video/` | intro movies (MPEG-1) drawn into a texture | `PlayMpegMovie`, `MovieTextureRenderer` |
| DirectPlay 8 | ~25 | 2 | the cut network mode | `ControllerRecordingService` behind a 34-slot service table |
| Win32 window, messages, dialogs | ~68 | 17 | window class and creation, message loop, focus, cursor, the settings dialog, display-mode changes | `RunGameInstance` (`core/runtime/gameentry.cpp`), `GameWindow` / `NativeWindow` (`platform/window/`), `ApplicationSettingsDialogProc` |
| Win32 files | ~75 (46 in game code; the rest in fork test/debug logging) | 17 | game data, saves, config, music/commentary streams, screenshots, debug logs | `WinFile` / `FileManager` (`io/files/`), `PathExists`, `GetPathDriveKind` |
| User folder | 2 | 1 | `SHGetFolderPath(CSIDL_PERSONAL)` + `Games\LEGO Racers 2` | `GameController::BuildUserDataPath` |
| Registry | 12 | 3 | language, media path, hidden rendering options | `GameController::AccessGameLanguagePreference`, `GetRegistryMediaPath`, the settings dialog |
| Clock and timers | ~36 | 9 | `timeGetTime`, `QueryPerformanceCounter`, `rdtsc`, `Sleep`, multimedia timer (input polling), timer resolution | `SystemClock` (`platform/timing/systemclock.cpp`), `MultimediaTimerService` |
| Threads and locks | ~26 | 5 | music streaming thread and its event, the input poll mutex, interlocked flags | `DigitalMusicController`, `MultimediaTimerService`, `SystemClock` |
| Message boxes | 2 | 2 | error dialogs | `ShowDiagnosticDialog` (`core/debug/diagnostics.cpp`) |
| Process and system | ~28 | 9 | COM start-up, memory status, command line, `IsBadReadPtr` | `RunGameInstance`, the game's own diagnostics |

Not counted above, but Windows-only too: the fork's in-game test hooks
(`core/debug/forktesthooks.cpp`: about 50 Win32 calls: import patching, log
files, back-buffer capture), which the tests rely on (section 7).

The seams are good: DirectX never leaks far. Direct3D types appear outside
`render/` in only 9 game files (light colour structures in `scene/lighting`,
the menu previews, `racemanager.cpp`); DirectSound and DirectInput not at all
outside `audio/` and `input/`. The game talks to `DisplayRenderer`,
`AudioService` and `InputDeviceService`, not to DirectX.

What else a port must handle, beyond these calls:

- **Byte order.** Every data file (models, textures, tracks, saves) is read
  by casting a buffer to a structure, little-endian. A big-endian target
  (the Wii) swaps on load: in the readers (`io/files`, model/texture/terrain
  loaders), never by changing the structures. Formats and loaders:
  `docs/data-formats.md`.
- **Paths.** The game writes `Data\Menus\...` with backslashes and the data
  files' names do not always have the case the game asks for. The host layer
  converts (section 3).
- **Pointer size** (64-bit desktop only; the Wii is 32-bit): pointers kept in
  `LegoU32` fields and table words; see `docs/porting.md`.
- **Floating point:** x87 at 24-bit precision; SSE/PowerPC single precision
  gives the same results in practice (`docs/porting.md`).

## 2. The design

One small interface per subsystem, with one backend per system. The game
classes listed as seams above call the interface; nothing else does.

| Interface | Header | Replaces | Backends |
| --- | --- | --- | --- |
| Clock | `platform/host/hostclock.h` | `timeGetTime`, `QueryPerformance*`, `rdtsc`, `Sleep`, `SetPriorityClass`, timer resolution | Win32 / POSIX / generic (done) |
| Threads | `platform/host/hostthread.h` | threads, recursive and named locks, auto-reset events, atomics, periodic timers | Win32 / POSIX / generic (done) |
| Files | `platform/host/hostfile.h` | `CreateFile`..., `FindFirstFile`, `CreateDirectory`, `GetDriveType`, `GetTempPath`, `SHGetFolderPath` | Win32 / C stdio (done) |
| Window and app | `platform/host/hostapp.h` | window, message loop, focus/activation, cursor, message boxes, the options dialog, single instance, COM and crash filter, current folder, memory size | Win32 (done), SDL2 (skeleton, compile-checked) |
| Settings | `platform/host/hostsettings.h` | the registry (`RegCreateKeyEx`, `RegQueryValueEx`, `RegSetValueEx`) | registry on Windows, `settings.ini` elsewhere (done) |
| Input | `platform/host/hostinput.h` (stage 3) | DirectInput devices and force feedback | DirectInput, SDL2 (keyboard, game controller, rumble), WPAD/PAD on the Wii |
| Audio | `platform/host/hostaudio.h` (stage 4) | DirectSound buffers, 3D, streaming | DirectSound, SDL2 audio + a small mixer, AX on the Wii |
| Render device | `platform/host/hostrender.h` (stage 5) | Direct3D 8 | Direct3D 8, OpenGL 2.1 / GLES 2, GX on the Wii |
| Movies | `platform/host/hostmovie.h` (stage 6) | DirectShow | DirectShow, a portable MPEG-1 decoder (pl_mpeg) |
| Network transport | (stage 7, with the network mode) | DirectPlay 8 | DirectPlay, plain UDP sockets |

Style: plain functions and opaque handles (`HostFile*`, `HostMutex*`), C++98,
no exceptions, no STL, no virtual interfaces. A backend is chosen when
compiling (`platform/host/hostconfig.h`: `LR2_HOST_WIN32`, `LR2_HOST_POSIX`,
`LR2_HOST_GENERIC`; `LR2_HOST_SDL` for the window and app, `LR2_HOST_SETTINGS_FILE`
for the settings; later `LR2_HOST_WII`), not at run time:
there is only ever one, and the console toolchains strip what is not used.

### How the matching build stays matching

`util/portable.h` defines `LR2_PLATFORM_LAYER`: 0 in the retail-matching VC6
build, 1 in every portable build (VC6 with `/DLR2_PORTABLE`, any other
compiler or CPU), overridable on the command line. Each call site keeps
retail's Win32/DirectX call in the `#else` branch, untouched:

```cpp
#if LR2_PLATFORM_LAYER
	DWORD now = HostReadMilliseconds();
#else
	DWORD now = timeGetTime();
#endif
```

The rules that keep VC6's output identical:

- Retail's code stays in the `#else` branch character for character; the
  `#if` branch is new code, never a "cleaned up" copy of the `#else`.
- Header types that change go through a typedef that is retail's type in the
  matching build (`WinFileHandle` = `HANDLE`, `MultimediaMutex` = `HANDLE`,
  `MultimediaTimerId` = `MMRESULT`, `SystemClockU64` = `unsigned __int64`):
  same layout, same mangled names, same code.
- The backends (`src/platform/host/*.cpp`) are wrapped whole in
  `#if LR2_PLATFORM_LAYER && LR2_HOST_...`; in the matching build they are
  empty objects at the end of `sources.txt`.
- Every step is checked with `tools/fork/objcmp.py` (every object's code and
  data unchanged) and `tools/compare.py` (exact count and every function's
  score unchanged).

The Windows backend of each interface makes exactly retail's calls with
retail's arguments (same share modes, the same `SHGetFolderPathA` and
`CreateMutexA`/`OpenMutexA` imports), so a portable Windows build behaves
like the matching one and the test hooks, which patch those imports, keep
working.

### Why not route the matching build through the layer too

It would change retail's instructions (every `call [__imp__timeGetTime]`
would become a call of a game function), lose the byte match and the
evidence it gives. Keeping both paths costs one `#if` per call site; the
call sites are few (section 1) because the seams are narrow.

### Headers: `hostwintypes.h`

The game's own interfaces use Win32 scalar types (`BOOL`, `DWORD`, `LPCSTR`,
`HANDLE`). `platform/host/hostwintypes.h` is `<windows.h>` on Windows and
defines just those names elsewhere (no functions, so a missed Win32 call is a
compile error, not a silent stand-in). Headers that only need the types
include it instead of `<windows.h>` in portable builds; each converted header
lets more units compile on a non-Windows compiler (the avr32 check went from
176 to 193 units in stage 1).

### Window and app (stage 2)

The game's window procedure (`GameWindowProc`), its application dispatch
slots (`m_windowMessage`, `m_dispatchMessage`) and the loop in
`RunGameInstance` keep Win32's vocabulary: `HWND`, `MSG`, `WM_*`. Rather
than invent a new event type that every one of those would translate,
`hostapp.h` keeps it, and `hostwintypes.h` defines those types and the
handful of message numbers on non-Windows compilers. A backend:

- hands out the main window as an opaque `HWND` (Win32: the real one; SDL2:
  the `SDL_Window` pointer), which the game stores in `g_mainWindow`;
- delivers its own events as the few messages the game reads: `WM_CLOSE`,
  `WM_DESTROY` (sent by `HostDestroyWindow`), `WM_ACTIVATEAPP` and
  `WM_ACTIVATE` (focus), `WM_SIZE` (minimise/restore), `WM_CHAR` (the
  name entry), `WM_QUIT`;
- answers the state queries the game makes each frame: active window and
  minimised (BeginScene draws nothing otherwise; `/renderinactive`).

The Win32 backend (`hostappwin32.cpp`) is the original calls with the
original arguments (window class, styles `0x00cb0000`/`0x300` or a topmost
popup, `AdjustWindowRectEx`, the editor's "static" child, the hide /
foreground / focus / show sequence, the "Saracen II" mutex and `FindWindow`,
the quiet crash filter, `CoInitializeEx`), so the portable Windows build
behaves as the matching one and the fork's test hooks keep working.

SDL2 skeleton (`hostappsdl.cpp`, `LR2_HOST_SDL=1`), not yet built against
the real SDL2 (none on the development PC):

- one window, created hidden and shown by `HostShowMainWindow`; fullscreen
  is `SDL_WINDOW_FULLSCREEN_DESKTOP` for now. The render stage adds
  `SDL_WINDOW_OPENGL` and the mode switch.
- events: quit / window close -> `WM_CLOSE` (once), focus gained/lost ->
  `WM_ACTIVATE` + `WM_ACTIVATEAPP`, minimised/restored -> `WM_SIZE`, text
  input (UTF-8, Latin-1 characters only) -> `WM_CHAR`; F10 (screenshot)
  through `HostGetAsyncKeyState`. Keyboard, mouse and controllers: stage 3.
- no single-instance lock, no child view (development mode draws into the
  main window), no options dialog (`/options` returns at once; the values
  stay as the settings store has them), message boxes through
  `SDL_ShowMessageBox`.
- on Windows an SDL2 build would still render through Direct3D 8, which
  needs the real `HWND` (`SDL_GetWindowWMInfo`) and SDL2's `SDL_main`;
  neither is done: SDL2 is meant for the non-Windows builds.
- building: `-DLR2_HOST_SDL=1`, SDL2's include folder (`SDL.h` is included
  as `<SDL.h>`, as `sdl2-config --cflags` sets it up) and `-lSDL2`; off
  Windows `bootstrap.cpp` provides `main`, which joins the arguments into
  the command line the game parses.

Settings (`hostsettings.h`): retail keeps the language (user), the CD and
movie paths and the hidden rendering options (machine) in the registry.
The Windows backend keeps the registry (same keys, `KEY_ALL_ACCESS`, so a
machine key still fails without administrator rights, as in retail);
`hostsettingsfile.cpp` keeps them in `settings.ini` in the user folder
(`[HKCU\...]` / `[HKLM\...]` sections named after the keys, decimal
numbers, case-insensitive names; `LR2_SETTINGS_FILE` names another file).
It goes through `hostfile.h`, so it works on every file backend.

## 3. First portable backend: SDL2 + OpenGL (desktop), then the Wii

Recommended: **SDL2** for window, input, audio output and threads where it
helps, and an **OpenGL 2.1 / OpenGL ES 2.0** renderer (one code path, GLES 2
for the Steam Deck's and handhelds' drivers and as the closest model to
fixed-function hardware). Reasons: SDL2 runs on Linux, macOS, Windows and
the Steam Deck (Steam ships it), has game-controller mappings and rumble, and
there is a devkitPro port for the Wii too (useful for bring-up, not the final
backend). A GL 2.1 renderer can reproduce Direct3D 8's fixed-function
pipeline with a handful of generated shaders (below) and needs no other
library.

The base services (clock, threads, files) do not use SDL: they are the
host layer's own POSIX backend (and the generic/Wii backends), so tools and
a future headless test build need no SDL.

### Wii notes

- **Render: GX.** GX is fixed-function like Direct3D 8: TEV stages map to
  texture stages (`D3DTOP_MODULATE`, `SELECTARG`, `ADD`, `BLENDDIFFUSEALPHA`
  ... each is a TEV preset), 8 hardware lights per colour channel (the same
  number Direct3D 8 hardware offers), fog, alpha compare, z modes, culling, blend modes. Textures need
  converting to GX tile formats on load (RGBA8/RGB565/RGB5A3, CMPR for
  DXT1). Vertex data: GX reads indexed attributes straight from arrays, so
  `RendererVertexBuffer` can keep its layout (big-endian once swapped).
  Stencil shadows (detail 10) have no GX equivalent; the game's own
  fallback (flat shadows below detail 10) is the Wii path. Memory: 24 MB +
  64 MB; HighRes textures off, compression on (the game's own settings).
- **Audio: AX** (libogc/libaesnd or ASND): voices with volume and pan; 3D
  is done in software as the game's own 3D provider computes gain and pan
  anyway; music and commentary stream into a voice's ring buffer.
- **Input: WPAD** (Wii Remote, Nunchuk, Classic Controller) and **PAD**
  (GameCube pads), mapped onto the game's keyboard/joystick device records
  (`InputDeviceRecord`), so the binding menus keep working.
- **Files:** libfat (SD/USB) through the C library: the stdio file backend
  works as is; the user folder is a fixed `sd:/apps/lr2/save`.
- **Clock/threads:** libogc `gettime()`/`ticks_to_microsecs`, LWP threads,
  `LWP_Mutex*`, `LWP_Cond*`, `SYS_SetPeriodicAlarm` for the input poll
  timer. `hostgeneric.cpp` is the template.
- **Byte order:** the big one for the Wii (section 1).

## 4. Direct3D 8 fixed-function state on OpenGL / GX

The renderer already funnels states through two caches
(`SetCachedRenderState`, `SetCachedTextureStageState`) and draws through a
few functions (`DrawIndexedPacket`, `DrawQuadPacket`, `DrawTerrainBatch`,
`DrawLitTriangles`, immediate GUI rectangles). The render interface takes
the same vocabulary, so the game's renderer code does not change:

| Direct3D 8 | OpenGL 2.1 / ES 2 | GX |
| --- | --- | --- |
| `SetRenderState` blend, z, cull, alpha test, fog, stencil | the same GL state (alpha test and fog in the shader on ES 2) | `GX_SetBlendMode`, `GX_SetZMode`, `GX_SetCullMode`, `GX_SetAlphaCompare`, `GX_SetFog` |
| `SetTextureStageState` COLOROP/ALPHAOP/ARG per stage (2-4 stages) | a fragment shader generated per stage combination (cached by a key of the stage states) | one TEV stage per D3D stage |
| `SetTransform` world/view/projection, texture transforms | uniforms; texture matrices in the vertex shader | `GX_LoadPosMtxImm`, `GX_LoadProjectionMtx`, `GX_LoadTexMtxImm` |
| `SetLight`, `LightEnable`, `SetMaterial` (up to 8 lights) | per-vertex lighting in the vertex shader | GX light objects, channel control |
| FVF / `SetVertexShader(fvf)`, `SetStreamSource`, `SetIndices` | vertex attribute pointers from the FVF bits | `GX_SetVtxDesc` / `GX_SetVtxAttrFmt` |
| vertex / index buffers (`Lock`/`Unlock`) | GL buffer objects (or client arrays), updated on unlock | main-memory arrays, `DCFlushRange` on unlock |
| textures, `LockRect`, mip levels, cube maps | `glTexImage2D` per mip on unlock; DXT via `EXT_texture_compression_s3tc` or decoded | converted to GX tiles on unlock |
| render-to-texture (`SetRenderTarget`) | framebuffer object | `GX_CopyTex` from the EFB |
| `Clear`, `BeginScene`/`EndScene`, `Present` | `glClear`, swap through SDL | `GX_CopyDisp`, `VIDEO_Flush` |
| device lost / `Reset` | never lost (no-op) | never lost |
| caps (`GetDeviceCaps`), adapter/mode enumeration | fixed caps table (HW T&L, cube maps, DOT3, 4 stages, stencil); modes from SDL | fixed table (no stencil, 8 TEV stages) |

D3D8's coordinate conventions to keep in mind: left-handed, row vectors
(matrices transpose), depth range 0..1, half-pixel offset for 2D quads.

## 5. Order of stages

| Stage | What | Rough effort | Depends on |
| --- | --- | --- | --- |
| 1 (done) | Clock, threads/locks/timer, files and user folders; `LR2_PLATFORM_LAYER`; backends Win32/POSIX/generic; self-test | done | - |
| 2 (done) | Window and app: `RunGameInstance` loop, `GameWindow`/`NativeWindow`, focus and activation, settings (registry -> a small `settings.ini` on non-Windows), message boxes, command line; SDL2 backend (skeleton) | done | 1 |
| 3 | Input: device records fed from SDL2 (keyboard scancodes to DIK codes, game controllers to joystick records, rumble to the force-feedback calls) | 3-5 days | 2 |
| 4 | Audio: buffer/voice interface under the three output providers; SDL2 audio with a software mixer (mono/stereo/3D gain and pan), the music thread and commentary on the host threads/files | 1-2 weeks | 1, 2 |
| 5 | Render: the device interface under `DisplayRenderer`; GL 2.1/ES 2 backend with generated shaders; texture format conversion | 3-6 weeks (the big one) | 2 |
| 6 | Movies: pl_mpeg (single-header MPEG-1 decoder) into the existing movie texture; or skip movies at first (`/nomovies` already exists) | 2-4 days | 5 |
| 7 | First Linux build (CMake toolchain without the Windows bits); then the Steam Deck (same build) and macOS | 1 week of fixing | 2-5 |
| 8 (started) | Byte order: swap on load in the data readers; test by running the swapped readers on the PC first. Done: archive index, LR2.cfg, GameSave, `.ccd`, language strings (`docs/data-formats.md`) | 1-2 weeks | - (can run in parallel) |
| 9 | Wii backends: GX renderer, AX audio, WPAD/PAD, libogc clock/threads, libfat files | 4-8 weeks | 1-8 |
| 10 | Network transport (UDP) when the cut network mode works (`docs/roadmap.md` step 3) | 1-2 weeks | 1 |

Stage 8 (byte order) is independent and can start any time; it is the
largest unknown for the Wii.

## 6. Risks

- **Behaviour drift between the two paths.** Every converted call site has
  two branches. Mitigation: the Windows backend makes retail's exact calls;
  the portable Windows build runs the regression (section 7); converted
  sites are few and listed in `docs/wip/platform-layer.md`.
- **Timing.** The game's logic runs at a fixed 30 steps per second off
  `SystemClock`; input is polled on a separate timer thread. Any backend's
  periodic timer must keep its rate (the POSIX one sleeps to absolute due
  times) and the clock must be monotonic.
- **Threads where there were none.** On the generic backend (no threads)
  the input poll timer does not run; a console backend must provide a timer
  (Wii: alarms) or poll from the main loop.
- **Rendering fidelity.** D3D8 fixed function has many corners (texture
  stage arguments, specular, fog modes, the NVIDIA single-pass multitexture
  path, stencil volumes). Compare screenshots of the portable renderer with
  the D3D8 build for every regression case.
- **Byte order and structure packing** on the Wii (section 1).
- **Case-sensitive file systems.** Handled by the stdio backend's resolver;
  it costs a folder listing only for names that are not found as written.
- **Test hooks are Windows-only** (import patching, back-buffer capture). A
  portable equivalent is needed before the regression can run off Windows.

## 7. Testing

- **Matching build:** after every change, `objcmp.py` against the previous
  objects (0 different) and `compare.py` (exact count and per-function
  scores unchanged).
- **Compilers:** `tools/fork/portable_check.py` (clang-cl, avr32 GCC) must
  stay at 0 game-code failures; its unit counts show progress.
- **Backends on their own:** `tools/fork/hostselftest.cpp` (clock, threads,
  events, atomics, named locks, periodic timer, files, folders, the settings
  file); build and run it for each backend (Win32 with VC6; POSIX with
  GCC/Clang on Linux or macOS).
- **Backends without their library:** `portable_check.py` also compiles the
  SDL2 backend against `port/sdl2-stub/SDL.h` (the SDL2 declarations it
  uses, with SDL2's signatures) as a generic and a POSIX host and with
  clang-cl, and the settings-file backend on Windows.
- **In game:** the portable build (`tools/build.py --define LR2_PORTABLE
  --build-dir build/portable`) runs with the same in-game test hooks as the
  normal build: `quick_test.py --exe build/portable/"LEGO Racers 2.exe"`
  and `parallel_regression.py --exe ...`. Every stage ends with a full
  regression of the portable build.
- **Later, off Windows:** the hooks need a portable form: the test log and
  key scripts are plain C already; frame capture moves into the render
  backend (read back the frame), and `/savedir` becomes a host-layer
  override of `HostGetUserDocumentsPath` instead of an import patch. Then
  the same Python runners can start a Linux build.
