# Platform layer: status (stages, done, next)

Design and inventory: `docs/platform-layer.md`. This page tracks progress.

## Stage 1: clock, threads, files, user folders (done 2026-12-03)

Branch `worktree-agent-a46e53cda14cef43b`, based on work/thiscall-windows
93cf67dc. Commits:

1. `util/portable.h`: `LR2_PLATFORM_LAYER` (1 in portable builds). New
   `include/platform/host/` (`hostconfig.h`, `hostwintypes.h`, `hostclock.h`,
   `hostthread.h`, `hostfile.h`) and `src/platform/host/` (`hostwin32.cpp`,
   `hostposix.cpp`, `hostgeneric.cpp`, `hoststdiofile.cpp`, appended to
   `sources.txt`). First users: `SystemClock`, two `timeGetTime` calls in
   `controllerrecordingservice.cpp`, the renderer statistics
   (`renderertransformqueries.cpp`), the `/editorview` log. Also fixed: three
   `'\0'` literals in `util/portable.h` were raw NUL bytes (only seen by
   non-Windows compilers).
2. `MultimediaTimerService` (input poll timer, timer resolution, the named
   poll lock) on the host layer; `InputControllerManager` uses the new
   typedefs `MultimediaTimerId` / `MultimediaMutex`.
3. `WinFile` (all game data, saves, `LR2.cfg`), `PathExists`,
   `GetPathDriveKind`, `BuildUserDataPath`, the three `CreateDirectory`
   callers (saved games folder in `application.cpp` and
   `secondarymanagerlifecycle.cpp`, screenshots), the CD-drive check in
   `gamecontrollerinitialization.cpp`; `tools/fork/hostselftest.cpp`.

Converted call sites (each keeps retail's call in its `#else`):

| File | What |
| --- | --- |
| `platform/timing/systemclock.cpp` | calibration (QPC/QPF/timeGetTime, priority), rdtsc stand-in, start-up lock (atomics, Sleep) |
| `platform/timing/multimediatimer.cpp` | timeGetDevCaps/BeginPeriod/EndPeriod, timeSetEvent/KillEvent, Create/Open/Release mutex |
| `input/controller/inputcontrollerpolling.cpp`, `inputcontrollermanager.cpp/.h` | typedefs only |
| `io/files/winfile.cpp/.h` | CreateFile (3 modes + lock retry), Read/WriteFile, SetFilePointer, GetFileSize, CloseHandle |
| `io/files/winfileutil.cpp` | FindFirstFile, GetDriveType |
| `io/files/userdatapath.cpp/.h` | SHGetFolderPathA, CreateDirectory |
| `core/application/application.cpp`, `frontend/secondary/secondarymanagerlifecycle.cpp`, `render/capture/screenshotcapture.cpp` | CreateDirectory |
| `game/controller/gamecontrollerinitialization.cpp` | GetDriveType(NULL) |
| `game/recording/controllerrecordingservice.cpp`, `render/transforms/renderertransformqueries.cpp` | timeGetTime |
| `render/debug/editorview.cpp` (fork code) | GetTickCount, GetTempPathA |

Verification:

- VC6 matching build: `objcmp.py` 553 objects, 0 with different code or data
  after each commit; `compare.py` 2236 exact, 25 near (as before), and the
  per-function scores of all 5406 report entries identical to the baseline.
- Portable build (VC6 `/DLR2_PORTABLE`): exactly the edited objects differ
  (13 at the end).
- `portable_check.py`: clang-cl 554/557 (the 3 DirectShow SDK-header units
  as before), avr32 GCC 193/557 (was 176/553: the 4 backends plus 13 units
  that no longer need `<windows.h>`), 0 game-code failures. The POSIX
  backend was syntax-checked with avr32 GCC and newlib's pthread headers
  (`-DLR2_HOST_POSIX=1 -D_POSIX_THREADS ...`): only newlib-2010 gaps remain
  (`sched_yield`, `PTHREAD_MUTEX_RECURSIVE`, `dirent.h`), which Linux and
  macOS have. It has not been compiled for or run on Linux yet.
- `hostselftest.cpp`, Win32 backend built with VC6: every check passes
  (clock, 15 timer ticks in 300 ms at 20 ms, threads, events, named locks,
  files with backslash paths, user and temp folders). Generic backend + stdio
  files on Windows: the file checks pass; threads, timers and folder checks
  fail as designed (that backend has none).
- In game, portable exe, windowed in the background with the test hooks:
  quick_test race 0 /autodrive 40 s, race 3 /autodrive 60 s, the
  `menu-arcade.keys` script 45 s, race 0 with an empty `/savedir` 25 s:
  all ran to the end, picture changing, races reached state 2. The test
  log shows the `/savedir` and `/allowmultiple` import patches applied (the
  Win32 backend still calls `SHGetFolderPathA`, `CreateMutexA`,
  `OpenMutexA`). The user's own saves were unchanged.
- Parallel regression of the portable exe: see below.

Not converted in stage 1 (they belong to later stages):

- Music and commentary streams (`audio/music/audiomusiccontroller.cpp`,
  `audio/streaming/audiocommentarystream.cpp`, `audioreadrequests.cpp`):
  their file handles, the music thread and its event are tied to
  DirectSound notifications and `OVERLAPPED` reads; they move with the audio
  stage (stage 4), onto `hostfile.h` / `hostthread.h`.
- `core/runtime/gameentry.cpp` (instance mutex, `SetCurrentDirectory`,
  message loop): stage 2 (window and app).
- `video/moviedirectshow.cpp` `Sleep(100)`: stage 6 (movies).
- Fork debug scaffolding: `game/modes/controllerdeferred.cpp`,
  `network/networkfork.cpp` (temp-folder logs mixed with Win32 stack walks
  and process ids), `core/debug/forktesthooks.cpp` (not to be edited by this
  work; Windows-only by nature for now).
- Registry (language, media path, rendering options dialog): stage 2.

## Regression of the portable build (stage 1)

`parallel_regression.py --jobs 4 --exe <copy of the stage-1 portable exe>`
(2026-12-03): **29 of 29 ok** (24 tracks with /autodrive, 5 attract demos,
65 s each, picture changing in every case), 8.8 min. The user's
`Documents\Games\LEGO Racers 2` saves were unchanged (md5 and times before
and after).

## Stage 8: byte order (first part, 2026-12-03)

Branch `worktree-agent-a8baa5e86decc4956`, based on stage 1 (09e33af8).
Format inventory and layouts: `docs/data-formats.md`.

- Switch: `LR2_BIG_ENDIAN` (detected from the compiler: `__BYTE_ORDER__`,
  `__BIG_ENDIAN__`, `_BIG_ENDIAN`, `__ARMEB__`, `__AVR32__`; or set on the
  command line) and `LR2_SWAP_ON_LOAD` (follows it; the host test sets it
  alone), both in `util/portable.h`, both 0 in the matching build.
- Helpers: `util/byteorder.h` (value swaps, byte-wise in-place swaps of
  fields and arrays, little-endian reads/writes, `ByteOrderRun` layout tables
  and `SwapRecords`). Layouts of converted formats:
  `include/io/files/filebyteorder.h` (header-only, depends on `util/` only).
- Converted (each call behind `#if LR2_SWAP_ON_LOAD`; the `#else` is
  retail's code):

| Format | Where |
| --- | --- |
| FILELIST.INF, COMPRESS.INF | `io/files/filemanager.cpp` (`FileManager::Initialize`, `GtcBlockCache`) |
| LR2.cfg (load, save from a converted copy) | `core/application/application.cpp` |
| default cars `.ccd` (load), `saved.ccd` (save from a copy) | `game/session/gamecontrollerplayers.cpp`, `frontend/preview/secondarycarselector.cpp` |
| GameSave (load: checksums checked on the file bytes, converted, re-summed for `ValidateSavedGame`; save: converted image with little-endian checksums) | `frontend/secondary/secondarymanagerlifecycle.cpp` |
| Lego Strings language files (before the offset relocation; both the file and the menus' raw store) | `io/localization/localizedstringloading.cpp` |

Verification:

- VC6 matching build: `objcmp.py` 557 objects, 0 with different code or data
  after each commit (one `.bss`-size-only difference in the untouched
  `rendererterrain.obj`, which varies between builds); `compare.py` 2236
  exact, 25 near, as before.
- VC6 `/DLR2_PORTABLE /DLR2_BIG_ENDIAN=1` builds and links (compile check of
  every swap branch; the exe is not runnable on x86, never run it).
- `portable_check.py`: clang-cl 554/557, avr32 GCC 193/557, 0 game-code
  failures (as in stage 1). With avr32-g++ (big-endian, so the swap branches
  are active) `filemanager.cpp`, `localizedstringloading.cpp` and
  `gamecontrollerplayers.cpp` compile; the other three converted units stop
  at `windows.h`/`d3d8.h` as before.
- `tests/test_endian_swap.py` (8 tests, about 4 s): builds
  `tests/endian/endianswaptest.cpp` with VC6 and `LR2_SWAP_ON_LOAD=1` and
  runs the game's conversion code on the real files: the swap of FILELIST,
  COMPRESS, the 46 default cars, the nine language files, LR2.cfg and the ten
  `tools/fork/saves` GameSaves equals the big-endian re-encoding from
  independent Python format descriptions; the archive end to end (index files
  pre-swapped as a big-endian CPU would see them, converted by the loader's
  code, files extracted with the game's decompressor equal `gtc_extract.py`);
  GameSave big-endian load accepts the saves and a big-endian save writes them
  back byte for byte, damaged ones are refused; avr32-g++ (big-endian) turns
  `LR2_BIG_ENDIAN` on by itself and compiles the conversions. A deliberately
  wrong layout (one field missed) makes the test fail.

What was left after the first part (items 1 to 5 done in the second part, 6 partly; see below):

1. `.BSB` / `.BSA` (header words, bones, an all-float body).
2. `Occlusion Data` (3 words, then 0x20-byte all-4-byte nodes).
3. `.MIP`/`.tga` (`AIF1` words, 16-bit pixels; fix the LE-only pixel code in
   `PrepareBitmapImageForTexture`, `GetPixel`, the palette test, the image
   flags byte read; disable or convert `WriteBitmapTgaFile`).
4. `TerrData.tdf` (header, vertices with the weights-byte trap, edge `u16`,
   tiles, offsets before the pointer fix-up, distant view floats).
5. `.MD2` (version compare after the swap, raw structures, vertex and index
   blobs before they reach the buffers, `SHA0`, `COLD` blob before
   `Relocate`, `SKN0` blobs of unknown layout).
6. `.wrl` (one layout per class, converted once in place before the keep
   pass; the in-code templates' `m_childFlags` bitfield).
7. Music (with the audio stage), `ControlData.dat`, `ModData.hmd`.

The game also runs on in-memory data with byte-order assumptions that are
not file formats (bitfields set through C bitfields and read as masks, `u32`
puns of colour bytes); they are listed with the formats they touch.

## Stage 2: window and app, settings (done 2026-12-03)

Branch `worktree-agent-a3fa56f336f4bce29`, based on stage 1
(`worktree-agent-a46e53cda14cef43b`, 09e33af8). Design notes:
`docs/platform-layer.md`, "Window and app (stage 2)". Commits:

1. New interfaces `platform/host/hostapp.h` (process, messages, windows,
   geometry, cursor, message boxes, the options dialog) and
   `platform/host/hostsettings.h` (the registry groups). Backends:
   `hostappwin32.cpp` (retail's Win32 calls and arguments; the registry),
   `hostappsdl.cpp` (SDL2 skeleton, `LR2_HOST_SDL=1`),
   `hostsettingsfile.cpp` (`settings.ini` in the user folder; default off
   Windows, `LR2_HOST_SETTINGS_FILE=1` on Windows). `hostwintypes.h` gains
   the window and message types and the few `WM_*` numbers for non-Windows
   compilers; `hostconfig.h` the two backend switches. `port/sdl2-stub/SDL.h`
   (the SDL2 declarations the backend uses) for compile checks;
   `portable_check.py` compiles the backend variants; `hostselftest.cpp`
   tests the settings file.
2. The game on `hostapp.h` (below).
3. The registry readers and the `/options` dialog on `hostsettings.h`.

Converted call sites (each keeps retail's call in its `#else`):

| File | What |
| --- | --- |
| `core/runtime/gameentry.cpp` | instance mutex + `FindWindow`/restore, crash filter + `CoInitializeEx`/`CoUninitialize`, `SetCurrentDirectory` (`/backlevel`), `PeekMessage`/`GetMessage`/`TranslateMessage`/`DispatchMessage`, `GetAsyncKeyState(VK_F10)`, `DestroyWindow`; the `/allowmultiple` name (`wsprintf`, `GetCurrentProcessId`) |
| `core/runtime/bootstrap.cpp` | `main` for non-Windows builds (WinMain unchanged) |
| `platform/window/gamewindow.cpp` | `PostQuitMessage`, `DestroyWindow`, `DefWindowProc` |
| `platform/window/nativewindow.cpp` | `GetStockObject`, `RegisterClassEx` (+ `LoadIcon`/`LoadCursor`), `GetSystemMetrics`, `AdjustWindowRectEx`, `CreateWindowEx` (main window and the editor's child), `ShowWindow`/`SetForegroundWindow`/`SetFocus`, `LoadAccelerators` |
| `platform/window/windowutil.cpp` | `GetWindowRect`, `GetWindowLong`, `MoveWindow`, `GetParent`, `EnumChildWindows`, `GetMenu` + `AdjustWindowRectEx`, `ScreenToClient` |
| `render/device/rendererframecontrol.cpp` | `GetActiveWindow`, `IsIconic` (BeginScene) |
| `render/core/rendererconstructiondispatch.cpp` (fork code) | `IsIconic` (`/renderinactive`) |
| `render/core/rendererinitialize.cpp`, `renderershutdown.cpp` | `GlobalMemoryStatus`, `ShowCursor`, `GetClientRect` |
| `render/capture/screenshotcapture.cpp` | `GetSystemMetrics`, `GetClientRect` |
| `core/debug/diagnostics.cpp`, `audio/service/audioservicemedia.cpp` | `MessageBox` |
| `frontend/secondary/secondarydeferred.cpp` (fork code) | `ExitProcess` |
| `game/state/gamepreferences.cpp`, `gamepreferencesmedia.cpp` | `RegCreateKeyEx`/`RegQueryValueEx`/`RegSetValueEx`/`RegCloseKey` (Language; CDpath, moviespath) |
| `core/application/applicationdialog.cpp` | the Rendering Options registry key, `DialogBoxParam`, `SendDlgItemMessage`, `EndDialog` |

Headers that only need the types now include `hostwintypes.h` in portable
builds (`gameentry.h`, `startup.h`, `gamewindow.h`, `nativewindow.h`,
`windowutil.h`, `applicationdialog.h`, `gamepreferences.h`); in the matching
build they include `portable.h` + `<windows.h>` (not `types.h`: that adds a
static initialiser to units that had none, which changed `windowutil.obj`).

Verification:

- VC6 matching build, after each of the three commits: `objcmp.py` 557
  objects, 0 with different code or data (one `.bss`-size-only difference,
  `joystickperiodic.obj`, the known build-to-build noise); `compare.py` on
  the final build: 2236 exact, 25 near, all 5406 report entries' scores
  identical to the stage-1 baseline.
- Portable build (VC6 `/DLR2_PORTABLE`): builds after each commit; 14
  objects differ from the stage-1 portable build (the converted files).
- `portable_check.py`: clang-cl 557/560 (the 3 DirectShow SDK-header units
  as before), avr32 GCC 204/560 (was 193/557: the settings-file backend and
  8 more game units: bootstrap, startup, windowutil, commandline,
  applicationdialog, gamepreferences, gamepreferencesmedia,
  secondarydeferred; gameentry, gamewindow, nativewindow and diagnostics
  still reach `<windows.h>` through other headers), 0 game-code
  failures; backend variants 6 of 6 (SDL2 backend against the stub with
  avr32 GCC as a generic and as a POSIX host and with clang-cl; the
  settings-file backend and the Win32 backend without the registry with
  clang-cl; `main` with avr32 GCC).
- `hostselftest.cpp` (VC6, Win32 backend + settings file,
  `LR2_SETTINGS_FILE` set to a scratch file): every check passes, the 12
  new settings checks included (new and existing groups, numbers replaced in
  place, two groups side by side, user and machine groups apart, a
  hand-written section with spaces and CRLF, a string that does not fit).
- In game, portable exe, windowed in the background with the test hooks:
  quick_test race 0 /autodrive 40 s ran to the end (race state 2, picture
  changing); the test log shows the `/savedir` and poll-mutex patches
  applied.
- Parallel regression of the portable exe: see below.

Not converted in stage 2:

- Avoid-listed files (another branch edits them): `core/debug/
  forktesthooks.cpp` (Windows-only test hooks: `IsIconic`/
  `GetForegroundWindow` on `g_mainWindow` for the log, its crash filter,
  import patching; nothing needed for the portable Windows build),
  `frontend/foyer/foyerdebugwarp.cpp` (fork debug keys: `GetAsyncKeyState`,
  `GetTickCount`, `IsBadReadPtr`), `frontend/menu/controllerstartupscene.cpp`
  (`timeGetTime`). Patch for later, when those branches are merged: replace
  the calls with `HostGetAsyncKeyState`, `HostReadMilliseconds` and
  `HostIsWindowMinimised`/`HostGetActiveWindow` under `#if LR2_PLATFORM_LAYER`.
- Input: `SetForegroundWindow` (`inputjoystick.cpp`) and `SetActiveWindow`
  (`inputservice.cpp`) sit next to the DirectInput calls: stage 3.
- Audio: the MCI CD-player calls and the music thread's `PeekMessage`/
  `PostThreadMessage`: stage 4.
- Movies (`GetAsyncKeyState`, `CoCreateInstance`, `Sleep`): stage 6;
  DirectPlay's `CoCreateInstance` (`controllerrecordingservice.cpp`): stage 7.
- Fork debug scaffolding: `controllerdeferred.cpp` (`GetModuleHandle`),
  `networkfork.cpp` (`GetCurrentProcessId`).
- Display modes: Direct3D 8 changes them itself (render stage).
- The SDL2 backend has not been built against the real SDL2 or run: no SDL2
  on this PC. Its known gaps are listed in `docs/platform-layer.md`.

## Regression of the portable build (stage 2)

`parallel_regression.py --jobs 4 --exe <copy of the stage-2 portable exe>`
(2026-12-03): **29 of 29 ok** (24 tracks with /autodrive, 5 attract demos,
65 s each, picture changing in every case), 8.8 min. The user's
`Documents\Games\LEGO Racers 2` saves were unchanged (md5 before and after).

## Stage 8: byte order (second part, 2026-12-03)

Branch `worktree-agent-af1347dba12f50be5`, based on the first part
(7b2250bf). New header `include/io/files/assetbyteorder.h` (asset formats;
depends on `util/` only, like `filebyteorder.h`). Each format has a test in
`tests/test_endian_swap.py` on every retail file of its kind from
GAMEDATA.GTC (the harness gained `batch` and per-format `swap` commands).

| Format | Where | Test |
| --- | --- | --- |
| `.BSB` skeletons | `scene/objects/foyertemplateinstance.cpp`, `scene/animation/foyeranimationcontroller.cpp` | 20 files |
| `.BSA` animations | `scene/animation/foyeranimationmaster.cpp` | 150 files |
| `Occlusion Data` (load and `/generateocclusion` save) | `scene/terrain/terrainocclusion.cpp` | 9 files |
| `.MIP`/`.tga` (load, `.MIP`/`_NM.TGA` writer, LE-only pixel code) | `render/bitmap/bitmapimage.cpp`, `render/resources/renderertextureloading.cpp`, `include/render/bitmap/bitmapimage.h` (bitfield order) | 3507 files |
| `TerrData.tdf` (load and save; weights-byte trap) | `scene/terrain/terrainobject.cpp` | 9 files |
| `.MD2` (header, materials, groups, primitives, vertices, indices, SHA0, SKN0, COLD) | `render/models/modelresourceparser.cpp`, `modelresourceloading.cpp`, `modelshadow.cpp`, `modelskin.cpp`, `render/resources/renderermaterialloading.cpp` (`ReadIndices`) | 1021 files |
| `.wrl` (framing, sizes, flags; bodies of 12 classes = 89% of records) | `game/world/legoworld.cpp` | 5 files |

Final check (2026-12-03): `objcmp.py` 557 objects, 0 changed; `compare.py`
2236 exact, 25 near (unchanged); `portable_check.py` clang-cl 554/557,
avr32 193/557, 0 game-code failures (unchanged; of the converted units the
animation/skeleton files and `modelskin.cpp` compile with avr32, the others
stop at `windows.h`/`d3d8.h`, and `tests/test_endian_swap.py` compiles all of
`assetbyteorder.h` with avr32); `tests/test_endian_swap.py` 15 tests, about
2 minutes (most of it extracting the archive in Python).

In-memory byte-order assumptions met (not file formats):

- `BitmapImage` flags: bitfields also read as a `u16` mask. Fixed (reversed
  bitfield order under `LR2_BIG_ENDIAN`, checked with avr32-g++).
- `UpdateTextureRecordFormatImpl` read the flags' high byte: fixed.
- 24/32-bit pixels: now B, G, R, A bytes on every host; the render backends
  must read them as bytes (the D3D upload path still reads `u32`s).
- Palette entries are copied as `u32` (`GetPixelColor`): a byte copy, fine.
- Terrain layer weights: `BlendSurfaceMaterials` byte read, fixed.
- `TerrainEdgeSelection` (`u8[4]` compared as a `u32`): equality only, fine.
- `FoyerModelRenderTemplate::m_childFlags` / `m_flagBits` (union of a `u32`
  and a bitfield) and other `...FlagBits` unions: to fix like `BitmapImage`.
- COLD triangles would be 2-byte aligned after an odd index-tree length
  (none in retail); PowerPC handles misaligned float loads slowly.

What was left after the second part (items 1 to 3 done in the third part,
below): `.wrl` bodies of 49 classes; bitfield/mask unions and other `u32`
puns; `ControlData.dat`, `ModData.hmd`; music (with the audio stage).

## Stage 8: byte order (third part, 2026-12-03)

Branch `worktree-agent-a74da6a61e9eae881`, based on the second part
(4d6b7610).

- `.wrl`: every one of the 61 retail classes has a body layout
  (`g_worldClassLayouts`, `io/files/assetbyteorder.h`; table in
  `docs/data-formats.md`), worked out from each class's template, constructor
  or loader, unread spans from the data. `cAIQuad` 0x70..0x95 is route
  linkage (`u32` index, `u32 next[8]`, `u16` marked). `test_worlds`: every
  record of the five worlds converted, none left, equal to the Python
  re-encoding.
- `ModData.hmd`: swapped after the read and around the editor's write
  (`terrainobject.cpp`, `terraineditor.cpp`).
- `ControlData.dat`: header and present flags only (the input words are
  byte images). `src/input` is owned by the input-stage branch, so this is a
  ready patch, `controldata-byte-order.patch`, in
  `C:\Users\lab2\AppData\Local\Temp\claude\dd7d975426a1a994\be3edf5c-1200-4e14-8370-2d51820ae852\scratchpad\endian3\patches\`
  (copy them somewhere durable before that folder is cleared).
- In-memory byte order: `LR2_WORD_BYTE`, `LR2_HALF_BYTE`, `LR2_LE_WORD` in
  `util/portable.h` (identity on little-endian); the bitfields of
  `FoyerModelRenderFlagBits`, `PackedQuaternion`, `ControllerCameraFlags`
  reversed under `LR2_BIG_ENDIAN` (bit positions checked in avr32-g++
  assembly); byte access to numeric colours and controller input words
  fixed. Full list, conventions, and what is fine as it is:
  `docs/data-formats.md`, "In-memory byte order". The script trigger's input
  test (`scene/scripts`, owned by another branch) is the ready patch
  `scripttrigger-input-word.patch` in the same folder.

Verification (2026-12-03, after the last commit): `objcmp.py` 557 objects,
0 with different code or data (2 with `.bss` sizes only, the known
`cardisplay.obj` / `joystickperiodic.obj` noise); `compare.py` 2236 exact,
25 near (unchanged); VC6 `/DLR2_PORTABLE /DLR2_BIG_ENDIAN=1` builds and
links (not runnable); `portable_check.py` clang-cl 554/557, avr32 193/557,
0 game-code failures (unchanged); `tests/test_endian_swap.py` 15 tests OK
(about 2.5 minutes).

What is left for stage 8:

1. Apply the two ready patches when their folders are free.
2. Music (with the audio stage).
3. The renderer back end must read vertex colours by kind (numeric `u32`
   or `B, G, R, A` bytes; `docs/data-formats.md`).
4. Not run on a big-endian machine yet: the tests run the conversions on a
   little-endian PC, and avr32-g++ only compiles.

## Stage 3: input (done 2026-12-03)

Branch `worktree-agent-a3829097928400914`, based on stage 2
(`worktree-agent-a3fa56f336f4bce29`, 2efc18fd). Design notes and the key and
button mapping: `docs/platform-layer.md`, "Input (stage 3)". Commits:

1. New interface `platform/host/hostinput.h` (DirectInput 8's subset on
   opaque handles) and `hostinputtypes.h` (`<dinput.h>` on Windows; the same
   records, constants, DIK codes and GUIDs elsewhere). Backends:
   `hostinputdinput.cpp` (retail's DirectInput calls), `hostinputsdl.cpp`
   (SDL2: keyboard by scancode, mouse, game controllers, rumble, hot-plug),
   `hostinputcommon.cpp` (scancode to DIK table, controller to `DIJOYSTATE`,
   GUIDs and formats off Windows); a private `hostsdl.h` through which the
   stage-2 pump hands events to the input backend. `hostapp.h` gains
   `HostSetForegroundWindow` / `HostSetActiveWindow`. The game's input
   files on the interface (below). `input/devices/inputhandles.h`: the handle
   typedefs (`InputSystemHandle`, `InputDeviceHandle`, `InputEffectHandle`:
   retail's interface pointers in the matching build). SDL2 stub
   (`port/sdl2-stub/SDL.h`: controllers, mouse events, rumble, subsystems),
   `portable_check.py` variants, `hostselftest.cpp` input checks.
2. Documentation.

Converted call sites (each keeps retail's call in its `#else`):

| File | What |
| --- | --- |
| `input/service/inputservice.cpp` | `SetActiveWindow`, `DirectInput8Create`, keyboard and mouse `CreateDevice`/`SetCooperativeLevel`/`SetDataFormat`, mouse `EnumObjects`, `EnumDevices` (game controllers) |
| `input/service/inputlifecycle.cpp` | `IDirectInput8::Release` |
| `input/service/inputsetup.cpp` | `GetForceFeedbackState` (result check), `GetCapabilities`, `GetDeviceInfo`, mouse `SetProperty(DIPROP_RANGE)` |
| `input/devices/inputdevice.cpp` | `Acquire` (all devices), mouse and keyboard `GetDeviceState`/`Acquire` |
| `input/devices/inputjoystick.cpp` | `SetForegroundWindow` (twice), `CreateDevice`, `SetDataFormat`, `SetCooperativeLevel`, `GetCapabilities`, `EnumObjects`, `Release` |
| `input/feedback/joystickaxis.cpp` | `SetProperty(DIPROP_RANGE)` |
| `input/feedback/joystickqueries.cpp` | `GetCapabilities`, `Poll`, `Acquire`, `GetDeviceState`, `Unacquire` |
| `input/feedback/joystickeffect.cpp` | `CreateEffect` (7 kinds), `SetParameters` (7), `Stop`, `Unload`, `Release` |
| `input/feedback/joystickfeedback.cpp` | `SendForceFeedbackCommand` (reset, stop all), `SetProperty(DIPROP_AUTOCENTER)` |
| headers | `inputdevice.h`, `inputdeviceservice.h`, `joystickaxis.h`, `joystickeffect.h`, `inputsetup.h` (handle typedefs); `inputformats.h`, `joystickparams.h`, `joystickperiodic.h` (types only); `core/application/applicationpolicy.h` (`hostwintypes.h` in portable builds) |

Not touched: the keyboard-read bridge with the `/inputscript` hook
(`inputruntime.cpp`, unchanged: it merges the script after
`KeyboardInputDevice::ReadState` whichever backend filled the state), the
controller manager and its poll timer (stage 1), the avoid-listed files.

Verification:

- VC6 matching build: `objcmp.py` 560 objects, 0 with different code or
  data (`.bss` sizes only: `cardisplay.obj`, `joystickperiodic.obj` (known)
  and `rendererterrain.obj`, none of them edited); the 3 new backend objects
  are empty (their headers are only included in portable builds, so they add
  no start-up code). `compare.py`: 2236 exact, 25 near, all 5406 report
  entries' scores identical to the stage-2 baseline.
- Portable build (VC6 `/DLR2_PORTABLE`): builds; the 9 converted input
  objects, `hostappwin32.obj` and `inputformats.obj` (types.h now included
  through the host headers: `g_pi`/`g_twoPi`) differ from the stage-2
  portable build.
- `portable_check.py`: clang-cl 560/563 (the 3 DirectShow SDK-header units
  as before), avr32 GCC 233/563 (was 204/560: the input subsystem now
  compiles without Windows or DirectX headers: all 22 `input/` units, the
  two input backends and `hostinputcommon.cpp`), 0 game-code failures;
  backend variants 9 of 9 (the SDL2 input backend against the stub with
  avr32 GCC as a generic and a POSIX host and with clang-cl).
- `hostselftest.cpp` (VC6, Win32 backend + settings file + input helpers,
  `/DHOSTSELFTEST_INPUT` and the DirectX SDK include folder): every check
  passes, the 22 new input checks included (letters, digits, F keys, arrows,
  modifiers, numpad, editing block, every key of a 105-key keyboard mapped,
  only the 3 deliberate aliases shared, 139 scancodes; pad centring in the
  default and the game's range, stick ends, both triggers on Z, buttons,
  POV directions).
- In game, portable exe, windowed in the background with the test hooks:
  `quick_test --keys-file tools/fork/keys/menu-arcade.keys --seconds 45`
  went 1 Player > Arcade through menus 1, 2, 27-34 into the race (gc 4,
  race states 0 1 2, lap 1), 20 scripted key events; the stage-2 exe on the
  same script: the same. (A first run of the new exe started 3 s late, cold
  disk, so the first keys came before the menu was up and it ended in the
  character builder: timing of the script, not the input path.) The test
  log shows the `/savedir` and poll-mutex patches applied.
- Parallel regression of the portable exe: 29 of 29 ok (below).

Finding (not fixed: it would change the matching build): the rebuild's
`JoystickAxis::SetRange` (`0x004edc50`, STUB, 53.7%) has its two branches
the wrong way round. Retail (`test eax, eax; je`) takes the success of
`SetProperty(DIPROP_RANGE)` as the software-range case: `m_softwareRange`
= 1 and min/max = the rounded integers; on failure it stores the float
limits and 0. The rebuild does the opposite, so with a joystick whose
range is accepted (DirectInput, and the SDL2 backend) `GetNormalizedValue`
returns 0 for every axis: joystick axes are dead in the rebuild, retail
and portable alike, until that function is fixed (swapping the branches
should also raise its match).

Not done in stage 3:

- The SDL2 backend has not been built against the real SDL2 or run (no
  SDL2 on this PC), nor tried with a pad. Rumble needs SDL 2.0.9.
- No mouse capture (relative mode) in SDL2; motion stops at the screen
  edge. Whether the game needs more than relative motion and buttons
  (it reads `DIMOUSESTATE` only) is not checked in game.
- A controller connected after start-up is opened but the game only
  enumerates at start-up (retail's behaviour); re-plugging into an
  existing slot works.
- Menus with only a pad (console): pad 1 into the keyboard state, planned
  for the Wii backend (see the design page).
- The port's own fresh controller bindings (proposed table on the design
  page) are game code (`gamecontrollerbindings.cpp`), not done.

## Regression of the portable build (stage 3)

`parallel_regression.py --jobs 4 --exe <copy of the stage-3 portable exe>`
(2026-12-03): **29 of 29 ok** (24 tracks with /autodrive, 5 attract demos,
65 s each, picture changing in every case), 8.9 min. The user's
`Documents\Games\LEGO Racers 2` saves were unchanged (md5 before and after).

## Next

Stage 4, audio (`docs/platform-layer.md` section 5): a buffer/voice
interface under the three output providers, DirectSound backend (retail's
calls) and SDL2 audio with a small mixer; the music thread, its event and
the streamed files on the host threads and files; the MCI CD calls. Before
or alongside: a first real SDL2 build on Linux to check the stage-2 and
stage-3 SDL2 backends (window, events, keyboard, pads, rumble) with the
game's Direct3D-free parts, and the `JoystickAxis::SetRange` fix above so
that joystick axes work at all.
