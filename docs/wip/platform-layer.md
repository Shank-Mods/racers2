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

## Stage 4: audio (done 2026-12-03)

Branch `worktree-agent-a334cfbbcd62b98c7`, based on stage 3
(`worktree-agent-a3829097928400914`, 90fe054b). Design notes and the
DirectSound-to-mixer mapping: `docs/platform-layer.md`, "Audio (stage 4)".
Commits:

1. New interface `platform/host/hostaudio.h` (DirectSound 8's subset on
   opaque handles, the MCI CD player, the CD line volume) and
   `hostaudiotypes.h` (`<dsound.h>`/`<mmsystem.h>` on Windows; the records
   and numbers elsewhere); `hostaudiomixer.h` (the mixer's render entry,
   output-driver hooks, its laws). Backends: `hostaudiodsound.cpp`
   (retail's DirectSound, MCI and mixer calls), `hostaudiomixer.cpp` (the
   software mixer), output drivers `hostaudiosdl.cpp` (SDL2) and
   `hostaudionull.cpp` (none; real-time WAV capture with
   `LR2_AUDIO_CAPTURE`). `hostconfig.h`: `LR2_HOST_AUDIO_DSOUND`.
   `hostwintypes.h` gains `GUID`, `S_OK`/`E_*`, `ZeroMemory` (moved from
   `hostinputtypes.h` / new); `hostapp.h` gains `HostDebugBreak`. The game's
   audio on the interface (below), `audio/output/audiohandles.h`. SDL2 stub:
   the audio API (`SDL_OpenAudioDevice` ..., real signatures and
   `SDL_AudioSpec` layout). `portable_check.py`: 6 new variants.
   `hostselftest.cpp`: `/DHOSTSELFTEST_AUDIO`, 60 mixer checks.
2. Documentation, `tools/fork/audiocheck.py` (measures a mixer capture
   against the music files).

Converted call sites (each keeps retail's call in its `#else`):

| File | What |
| --- | --- |
| `audio/output/audioprovider.cpp` | mono/stereo setup (`DirectSoundCreate8`, `SetCooperativeLevel`, primary buffer, `SetFormat`, `Release` checks), `Stop`, `Play`, `GetStatus`, `GetFrequency`/`SetFrequency` (both slots), `SetCurrentPosition`, interface releases |
| `audio/output/audiooutputproviders.cpp` | 3D provider setup (listener `QueryInterface`, `SetDopplerFactor`), its releases (the three never-set `IUnknown` slots are not released in portable builds) |
| `audio/output/audiooutputdispatch.cpp` | buffer releases, `DuplicateSoundBuffer` + `Compact` (three providers) |
| `audio/output/audiooutputcallbacks.cpp` | `CreateSoundBuffer`, `Lock`/`Unlock` of loaded sounds, 3D source release (`m_unk0xc8` is never set), stereo `Stop` |
| `audio/output/audiooutputupdates.cpp` | 3D buffer `QueryInterface`, `SetMin/MaxDistance`, `SetPosition`/`SetVelocity` (7), listener position/velocity/orientation/commit, `SetVolume` (5), `SetPan` |
| `audio/music/audiomusiccontroller.cpp` | worker thread (`CreateThread` + priority -> `HostCreateThread`), event, `MsgWaitForMultipleObjects`/`PeekMessage` -> `HostWaitEvent` + quit flag, `PostThreadMessage`/`WaitForSingleObject`/`CloseHandle` -> quit + `HostJoinThread`, `CreateFile`/`ReadFile`/`SetFilePointer`/`CloseHandle` -> `hostfile.h`, `GlobalAlloc`/`GlobalFree` -> `malloc`/`free`, `Interlocked*` -> `HostAtomic*`, buffer `Play`/`Stop`/`SetCurrentPosition`/`GetCurrentPosition`/`Lock`/`Unlock`/`Release` |
| `audio/music/audiomusicoutput.cpp` | the music buffer, its notification positions, `SetVolume`; the commentary buffer restore |
| `audio/streaming/audiocommentarystream.cpp`, `audiocommentarydecode.cpp`, `audiocommentary.cpp`, `audioreadrequests.cpp` | commentary file (`e_hostFileReadExclusive`), buffer calls, `DebugBreak` -> `HostDebugBreak`; PCM stream buffer; the read requests (`ReadFile`; `GetOverlappedResult` never reached: reads are never overlapped) |
| `audio/sources/audiosourceservice.cpp`, `audio/streaming/audioframes.cpp` | `GetStatus`, `SetVolume(-8000)` |
| `audio/service/audioservice.cpp`, `audioservicemedia.cpp` | MCI (`mciSendCommandA` -> `HostCdAudioCommand`), `MultiByteToWideChar` (the unused wide music path) |
| `audio/service/audioservicemixer.cpp` | the CD line volume (`mixerOpen` ... `mixerClose` -> `HostCdAudioVolume`, failures reported with retail's messages) |
| `game/race/legobergracer.cpp`, `legomechracer.cpp` | explicit `LegoRacer` constructor calls: placement new off MSVC (GCC) |
| headers | `audioservice.h`, `audioprovider.h`, `stereoaudioprovider.h`, `threedimensionalaudioprovider.h`, `audiomusiccontroller.h`, `audiocommentary.h`, `audioreadrequests.h`, `audioformat.h`, `audiochannelreload.h` (handle names; Windows headers only in the matching build) |

Verification:

- VC6 matching build: `objcmp.py` 563 objects, 0 with different code or
  data (`.bss` sizes only: `cardisplay.obj`, `joystickperiodic.obj`,
  `simulationtiming.obj`, none edited); the 4 new backend objects are
  empty. `compare.py`: 2236 exact, 25 near, all 5406 report entries' scores
  identical to the stage-3 baseline. A first version with typedefs in
  `audiohandles.h` changed `effectexplosions.obj` (two loads swapped);
  macros fixed it (design page).
- Portable build (VC6 `/DLR2_PORTABLE`): builds; 18 objects differ from the
  stage-3 portable build (the converted files, `hostappwin32.obj`, and
  `audioservicecontrol.obj` / `effectexplosions.obj`, which only include
  the converted headers). Also built with `/DLR2_HOST_AUDIO_DSOUND=0`
  (the mixer on Windows).
- `portable_check.py`: clang-cl 564/567 (the 3 DirectShow SDK-header units
  as before), avr32 GCC 285/567 (was 233/563: the whole `audio/` folder
  but `audioservice.cpp`, which reaches `<windows.h>` through
  `core/application/application.h`, the mixer and null backends, and the
  units that included `audioservice.h` only for the service), 0 game-code
  failures (two were new: the explicit constructor calls, fixed);
  backend variants 17 of 17 (the mixer with SDL2 output as a generic and a
  POSIX host and with clang-cl; the mixer without output with clang-cl).
- `hostselftest.cpp` (VC6, Win32 backend + settings file + input helpers +
  the mixer with the null output, `/DHOSTSELFTEST_INPUT /DHOSTSELFTEST_AUDIO
  /DLR2_HOST_AUDIO_DSOUND=0`): every check passes, the 60 new audio checks
  included: the laws (volume, pan, distance with rolloff and clamping,
  side, Doppler), two voices summed, -6 dB, pan, saturation, refused
  controls and ranges, half-speed pitch and the write cursor, a one-shot
  stopping at its end with its stop notification, duplicates sharing
  samples, a stream of 4 chunks refilled behind the cursor on each
  notification playing 20 chunks as one unbroken ramp, two-region and
  whole-buffer locks, 3D (deferred until commit, half level at twice the
  minimum distance, right/left side, listener turned round, held at the
  maximum distance, Doppler 9% slower), reference counts.
- In game, portable exe (DirectSound backend), windowed in the background,
  **music on** (`parallel_regression.py --music`, one case, the round-24
  `cycle.keys` without `/autodrive`, 150 s): 1 Player > Arcade > race >
  pause > Quit Race > main menu, three times (gc 0 > 4 > 0 at 24, 43, 72,
  91, 120, 139 s; menus 1-2-27-34, race menus 35/40), so the music
  changed track menu > race > menu three times with no hang; picture
  changing. (With `/autodrive` added the same script ended in the
  character builder: the case timing, not audio; `menu-arcade.keys` alone
  with music reached the race, race states 0-1-2.)
- In game, the **software mixer** (portable exe with
  `/DLR2_HOST_AUDIO_DSOUND=0`, null output capturing to WAV), same script
  and length, started as the runner does (an Explorer-launched `.cmd`):
  three menu > race > menu cycles, race states 0 1 0 1 0 1 2, picture
  changing. The capture (148 s): menu music at -22..-25 dBFS, the race at
  -6..-12 with the left and right levels apart (panned sounds), 1 s of
  silence at each race-to-menu load. `tools/fork/audiocheck.py`: the
  loudness envelope of `menu.1` (decoded independently in Python) matches
  the capture with r = 1.000, i.e. the streamed music (worker woken by the
  mixer's notifications, ADPCM decode, refills, resampling) plays as the
  file. (A copy started directly from Python instead, which then had the
  foreground, never left the start screen and captured silence; the
  DirectSound exe started that way stops there too: the launch, not the
  mixer.)
- Parallel regression of the portable exe: see below.

Not done in stage 4:

- The SDL2 output has not been built against the real SDL2 or heard (no
  SDL2 on this PC); the mixer behind it is tested (self-test, in game with
  the capture driver).
- 3D in game: the runs used the configured sound quality (the stereo
  provider: panned sounds seen in the capture). The 3D provider
  (`/highqualitysound`) on the mixer is covered by the self-test only.
- Whether the 3D velocities are velocities: the game passes the listener's
  and sources' `+0xc0` vector, named `m_worldPosition` in the draft, to
  `SetVelocity`. If it is a position, DirectSound and the mixer both shift
  the pitch by the Doppler formula from it (the mixer limits the shift to
  0.5..2). To check against retail with the 3D provider.
- The CD player and its mixer volume have no portable backend (the game
  uses its digital music).
- Byte order: WAVE sounds are copied as they are; a big-endian host needs
  the swap in the loader (byte-order stage).

Finding (fixed after the merge, see below; a fork bug left by round
24's fix): when the music's first open fails (`OpenWaveFile` returns
through `FailWaveFileOpen` before `RestoreDigitalMusicOutput`), the
controller's `m_device` stays NULL (the constructor's value), and the next
track change, `Reopen`, passes that NULL to `OpenWaveFile`; if the new file
opens, `RestoreDigitalMusicOutput` calls `CreateSoundBuffer` on NULL: an
access violation (seen once in this stage's testing, portable exe, music
on, while another program held a music file: stack `HostAudioCreateBuffer`
< `RestoreDigitalMusicOutput` < `OpenWaveFile` < `Reopen` <
`StartDigitalMusicTrack` < `PlayCdTrack` < `StartControllerMusic`; the
matching build makes the same call on NULL). Retail hung at that point
instead (round 24). Fix: `FailWaveFileOpen` (or `OpenWaveFile` on entry)
keeps the device, `m_device = p_device`, so a later track still has it.
Fixed that way in the matching build (`FailWaveFileOpen` takes the
device; `OpenWaveFile` is a STUB, 59.57% -> 55.94%; compare 2251 exact
unchanged; objcmp: only `audiomusiccontroller.obj` differs).

## Regression of the portable build (stage 4)

`parallel_regression.py --jobs 4 --exe <copy of the stage-4 portable exe>`
(2026-12-03, evening): **29 of 29 ok** (24 tracks with /autodrive, 5
attract demos, 65 s each), in three passes. While it ran another program
kept taking a fullscreen display, and copies started then got no Direct3D
device (test log `event=exit reason=process device=0` at about 2 s, the
game's own start-up failure; the stage-3 exe did the same at the same
time). Those cases were rerun after a short probe race started normally
(`regloop.py` in the session's work folder): pass 1 race-0 tracks 1-4 ok
(picture "unknown": the display was taken during the run, which the runner
does not count as a failure), pass 2 race-1 tracks 1-4 ok, pass 3 the
other 21 ok, picture changing in every case of passes 2 and 3. No crash,
guard or hang in any pass. The user's `Documents\Games\LEGO Racers 2`
saves were unchanged (md5 before and after).

## Stage 5: render, part 1 (seam and design, done 2026-12-03)

Branch `worktree-agent-a6aee28e0fc5b2524`, based on stage 4
(`worktree-agent-a334cfbbcd62b98c7`, 6855fa94). Inventory, design of the
interface and of the GL and GX backends: `docs/renderer-port.md`.
Commits:

1. `platform/host/hostrender.h` (Direct3D 8's subset as functions on
   opaque handles, plus a facade of inline methods with Direct3D's names on
   each handle class), `hostrendertypes.h` (`<d3d8.h>` on Windows; the
   non-Windows records are part 2), `hostrenderd3d8.cpp` (retail's calls;
   the render trace), `render/core/rendererhandles.h` (portable builds) and
   the matching build's handle macros in `util/directx8.h`; the renderer on
   the interface.
2. `hostrendergl.cpp` (GL 2.1 / ES 2 skeleton), `hostgl.h` (GL loader
   subset), `hostappsdl.cpp` (OpenGL window), SDL2 stub (`SDL_GL_*`),
   `portable_check.py` variants.
3. Documentation (`docs/renderer-port.md`, this section, the design page).

How the renderer moved: its ~290 calls are COM method calls, so instead of
an `#if` per call site, the handle classes carry the same methods
(non-virtual, inline, forwarding to the functions) and only the types of
the records and locals change, through the handle names:

| File | What |
| --- | --- |
| `render/core/renderer.h`, `render/buffers/rendererbufferobjects.h`, `rendererbufferdispatch.h`, `render/resources/rendererrecords.h` | `m_direct3D`, `m_device`, the stream and vertex-buffer members, the device buffers of vertex/index records and their dispatch slots, the texture records' two textures: handle names |
| `render/**.cpp` (14 files) | local and parameter types and casts (`IDirect3DSurface8*` -> `RenderSurfaceHandle`, ...): the same tokens in the matching build |
| `render/core/rendererinitialize.cpp` | `Direct3DCreate8` -> `HostRenderCreate` (`#if`) |
| `render/resources/renderertextureupload.cpp` | `D3DXLoadSurfaceFromSurface` -> `HostRenderLoadSurfaceFromSurface` (`#if`) |
| `video/moviefilter.cpp` | the movie player keeps Direct3D 8 through `HostRenderD3D8Device` (`#if`, stage 6) |
| `util/directx8.h` | the matching build's handle macros |

So every device-level call (creation, adapters and modes, caps, reset and
lost-device handling, present, clear, viewport, transforms, lights,
material, the two state caches, textures and surfaces, buffers and their
locks, draws, render targets, captures) goes through `hostrender.h` in
portable builds; the facade has only the methods the game calls, and
every render unit also compiles through it without the Direct3D 8
backend (clang-cl, `LR2_HOST_SDL=1`: all 98 render units).

Header trap (new this stage): the first version included
`rendererhandles.h` (macros only, in the matching build) from `renderer.h`;
that alone changed `controllernpcportraits.obj` and `effectexplosions.obj`
(same sizes, other register choices), even with the header emptied to its
include guard. The same macros written into `util/directx8.h`, which every
renderer unit already includes, leave every object identical. So: in a
header the matching build shares, do not add even an `#include` of a new
file; `rendererhandles.h` is included under `#if LR2_PLATFORM_LAYER` only.

Test hooks: `forktesthooks.cpp` (not edited) passes `m_device` to its own
`CaptureBackBuffer(IDirect3DDevice8*, ...)` in its unnamed namespace;
`rendererhandles.h` declares an overload for `HostRenderDevice*` in the
unnamed namespace that hands it `HostRenderD3D8Device(...)`. Its
`TestCooperativeLevel` and `m_device != NULL` work through the facade.
The BeginScene/Present dispatch bridges are untouched.

Verification:

- VC6 matching build: `objcmp.py` 567 objects, 0 with different code or
  data (`.bss` sizes only: `cardisplay.obj`, `joystickperiodic.obj`, the
  known noise); the two new backend objects are empty. `compare.py`: 2236
  exact, 25 near, all 5406 report entries' scores identical to the stage-4
  baseline.
- Portable build (VC6 `/DLR2_PORTABLE`, Direct3D 8 backend): builds.
- `portable_check.py`: clang-cl 566/569 (the 3 DirectShow SDK-header units
  as before), avr32 GCC 287/569 (the two render backends compile empty;
  `render/` itself still needs the non-Windows Direct3D records, part 2),
  0 game-code failures; backend variants 20 of 20 (new: the GL backend and
  two renderer units through the facade without Direct3D 8, clang-cl).
- In game, portable exe, windowed in the background with the test hooks:
  the start screen at 8 s is **pixel-identical** to the matching exe's
  (`pixdiff.py` in the work folder: 100.00% of pixels); later menu frames
  and race frames (race 2, both exes at once) show the same scene and
  differ only where things animate (rain, start lights, the menu's 3D
  figures), as two runs of one exe do. Traced runs (`/race 0..4
  /autodrive`, the `menu-arcade.keys` walk) all reached race state 2.
- Render trace (`LR2_RENDER_TRACE` / `%TEMP%\lr2-render-trace.txt`): 6
  runs, 9.0 million draws; summary in `docs/renderer-port.md` section 1.
- Parallel regression of the portable exe: 29 of 29 ok (below).

Not done in stage 5 part 1 (next agent: part 2):

- `hostrendertypes.h` off Windows (the Direct3D 8 records and constants),
  so `render/` compiles with GCC; then the renderer headers can include it
  instead of `directx8.h` in portable builds.
- The GL backend beyond the skeleton (generated programs for the texture
  stages, lighting, alpha test and fog; GL textures; render targets; modes)
  and a first run (needs a real SDL2 build: none on this PC).
- The test hooks' frame capture through the backend (portable form).
- The movie player (stage 6) still uses Direct3D 8 directly.

## Stage 5: render, part 2 (types off Windows, GL backend, done 2026-12-03)

Branch `worktree-agent-a1a00ebfb98f05947`, based on part 1
(`worktree-agent-a6aee28e0fc5b2524`, 574f0b9e). Details:
`docs/renderer-port.md` 3.9. Commits:

1. `hostrendertypes.h`: Direct3D 8's records (SDK layout, pack 4) and the
   fixed-function enums and constants (values generated from the SDK) when
   `LR2_HOST_RENDER_OWN_TYPES` is 1 (default off Windows). The renderer
   headers and `gamelight.h` include it instead of `directx8.h` in portable
   builds; `util/d3dx8.h` is empty off Windows; BMP headers in
   `hostwintypes.h` (non-Windows part). Portability fixes the switch
   exposed: `visualisation.cpp` (explicit constructor call, `#if
   LR2_MSVC_X86_TRICKS`), `clouds.cpp`/`laser.cpp`/`controllersceneobject.cpp`
   (`this->GameObject::~GameObject()`), `editormodels.h` (array new for GCC),
   `renderershadowshared.h` and `secondaryselectionvisuals.h` (`portable.h`
   for `__fastcall`), `_strupr` declarations, `editorview.cpp`
   (`<windows.h>` only in the matching build). `tests/test_render_types.py`;
   `portable_check.py`: render without the DirectX SDK (clang-cl), the GL
   backend with GCC, a deferred list (one unit).
2. `hostrenderglprogram.cpp/.h`: the GL backend's pure logic (program key,
   generated GLSL, default states, state tables, FVF layouts, texture formats
   and conversions, read-back, caps) and `tests/test_render_gl.py` with
   `tests/render/glprogram_test.cpp` and the trace extract.
3. `hostrendergl.cpp` on that logic: program cache with versioned uniform
   groups, GL textures/cube maps/uploads, buffer objects, render targets
   (FBOs, flipped), viewport clears, modes and vsync through SDL, captures,
   caps from the context; `hostgl.h` (textures, buffers, FBOs, optional
   entry points), SDL2 stub (display modes, fullscreen, `SDL_Log`);
   `tests/render/glbackend_test.cpp` (the backend against recording SDL2/GL
   stand-ins).
4. Documentation.

Header trap: obeyed (no new include in a header the matching build reads;
`#if LR2_PLATFORM_LAYER` around the switched includes; `renderershadowshared.h`
and `secondaryselectionvisuals.h` gained `#include "portable.h"`, a header
their units already include later, and objcmp shows no change).

Verification:

- VC6 matching build: `objcmp.py` 569 objects, 0 with different code or
  data after each commit (`.bss` sizes only, the known noise in
  `rendererterrain.obj`, `cardisplay.obj`, `joystickperiodic.obj`,
  `simulationtiming.obj`, which vary between builds of the same source).
  `compare.py`: 2236 exact, 25 near; all 5406 report entries' scores
  identical to the part-1 baseline.
- Portable build (VC6 `/DLR2_PORTABLE`, Direct3D 8 backend): builds.
- `portable_check.py`: clang-cl 567/570 (the 3 DirectShow units), avr32 GCC
  500/570 (was 287/569: `render/` and everything that only needed the
  Direct3D records), 69 platform, 1 deferred (`game/race/legonormalracer.cpp`,
  explicit constructor call; `game/race` belongs to other work), 0 failures;
  backend variants 22/22; render without the DirectX SDK 104/104.
- `tests/test_render_types.py`: every size, offset and ~700 constants equal
  to the SDK's. `tests/test_render_gl.py`: 282 logic checks, 114 backend
  call checks, the trace replay (4059 cases, 541 programs); all 541 programs
  compile and link in WebGL 1 (ANGLE, GLSL ES 1.00).
- Not run in game (no SDL2/GL build possible on this PC); the D3D8 path is
  unchanged in code (the portable exe builds; no regression run this
  part).

Not done (next):

- A real SDL2 + GL build and run (`docs/renderer-port.md` 3.8, 3.9 "needs a
  real run"): Windows SDL2 build first, picture comparison with the D3D8
  exe.
- The test hooks' frame capture through the backend (portable form).
- `core/application/applicationdispatch.h` off `<windows.h>` (12 render
  units wait on it for GCC; it exposes 9 portability bugs elsewhere, one in
  `game/race`), and `legonormalracer.cpp`'s explicit constructor call.
- Movies (stage 6).

## Regression of the portable build (stage 5 part 1)

`parallel_regression.py --jobs 4 --exe <copy of the stage-5 portable exe>`
(2026-12-03, evening): **29 of 29 ok** (24 tracks with /autodrive, 5
attract demos, 65 s each, picture changing in every case), 8.8 min. The
user's `Documents\Games\LEGO Racers 2` saves were unchanged (md5 before and
after).

## Stage 6: movies (done 2026-12-03, except the pl_mpeg library)

Branch `worktree-agent-a76350e0d6548955c`, based on work/thiscall-windows
3e24f56e (stage 5 part 1 merged). Findings, design, decoder choice and the
measurements: `docs/movie-port.md`. Commits:

1. `platform/host/hostmovie.h` (pull decoder: open, info, next picture,
   sound, close), `hostconfig.h` switches (`LR2_HOST_MOVIE_DSHOW`, default
   on Windows without SDL; `LR2_HOST_MOVIE_PLMPEG`, `LR2_HOST_MOVIE_RAW`),
   `hostmovienull.cpp`, the portable player `video/movieportable.cpp`
   (`PlayMpegMovie` when DirectShow is off); the three DirectShow units
   wrapped in `#if !LR2_PLATFORM_LAYER || LR2_HOST_MOVIE_DSHOW`.
2. `hostmovieraw.cpp` (pre-decoded test files) and
   `tools/fork/movietool.py` (`probe`: the headers, read by itself;
   `decode`: test files with an installed ffmpeg); the player pumps window
   messages; SDL2 `HostGetAsyncKeyState(VK_ESCAPE)`; the null audio
   output's capture writes one file per device (`<name>-n.wav`).
3. `hostmovieplmpeg.cpp` and `port/plmpeg-stub/pl_mpeg.h`;
   `portable_check.py` variants.
4. Documentation.

Found: the movies are MPEG-1 system streams, MPEG-1 video 512x384 25/30
fps, MPEG-1 Layer II stereo 128 kbit/s 44.1/48 kHz, on the CD
(`moviespath`), not in GAMEDATA.GTC. Retail's renderer shows each picture
one picture late (it uploads after presenting); the main thread pumps no
messages while a movie plays (the window turns "not responding" after 5 s).

Converted call sites: none in retail code (the seam is the whole
`PlayMpegMovie`); the DirectShow units only gained the `#if`.

Verification:

- VC6 matching build: `objcmp.py` 569 objects, 0 with different code or
  data after each commit (`.bss` sizes only: `simulationtiming.obj`,
  `cardisplay.obj`, the known noise); `compare.py` 2267 exact, 23 near, all
  5428 report entries' scores identical to the baseline (3e24f56e).
- Portable builds (VC6 `/DLR2_PORTABLE`): the default (DirectShow; movies
  play as before, checked by window grabs), `/DLR2_HOST_MOVIE_DSHOW=0`
  (null decoder), `... /DLR2_HOST_MOVIE_RAW=1`, and the same with
  `/DLR2_HOST_AUDIO_DSOUND=0`.
- `portable_check.py`: clang-cl 570/573 (the 3 DirectShow SDK-header units
  as before), avr32 GCC 293/573, 0 game-code failures; backend variants 27
  of 27 (new: the player with Direct3D 8 and through the GL facade, pl_mpeg
  as a generic and a POSIX host and with clang-cl, the raw decoder).
- In game, raw decoder, three splashes (LR2 splash cut to 20 s): pictures
  right way up, right colours, at the movie's speed (window grabs matched
  against every decoded picture); sound (mixer capture) equal to the
  decoded tracks (envelope r 0.98-0.998, 0.00 dB, no lag); menu at 48 s as
  predicted. Null decoder with movies on: menu at 7 s, as `/nomovies`.
  Every run used `/savedir` (a private user folder under `E:\lr2-work\u`);
  the user's saves were not touched.

Not done in stage 6:

- **pl_mpeg is not in the tree**: `pl_mpeg.h` (one file, MIT) has to be
  downloaded; the user must approve. Then: build with
  `LR2_HOST_MOVIE_PLMPEG=1`, run the movies in game as above, and add the
  unit test that compares its pictures and sound with ffmpeg's and with
  DirectShow's grabs (`docs/movie-port.md` section 5).
- Escape skipping not tested in game (needs real key presses in the
  foreground); the world movies not played in a test (same path).
- Wii: a YCbCr-planes picture call and a GX path for the conversion
  (`docs/movie-port.md` section 4), speed on real hardware.
- No regression run of the default portable build: its movie path is
  retail's DirectShow code, unchanged (only wrapped in an `#if`).

## Stage 7a: first run of the SDL2 + OpenGL build on Windows (2026-12-05)

The dress rehearsal for Linux: every portable backend at once (SDL2 window,
events and input, the software mixer through SDL2 audio, the OpenGL
renderer, pl_mpeg movies, `settings.ini` instead of the registry, no
network), built with a modern compiler and run in game on Windows.
Branch `worktree-agent-a46bf1337172c317f`, based on work/thiscall-windows
cd0c1cea. SDL2 is the official 2.32.10 Visual C++ development package
(`SDL2-devel-2.32.10-VC.zip`), outside the repository.

### How to build and run

```sh
python tools/fork/build_modern.py --sdl2 <SDL2-2.32.10 folder> \
    --build-dir E:/lr2-work/platform7/sdl --jobs 12 [--incremental]
python tools/fork/quick_test.py --exe "E:/lr2-work/platform7/sdl/LEGO Racers 2.exe" \
    --race 0 --game-args "/autodrive" --seconds 40
python tools/fork/parallel_regression.py --exe "<copy of that folder>/LEGO Racers 2.exe"
```

`build_modern.py` uses Visual Studio 2022 Build Tools' x86 `cl.exe`/`link.exe`
and the Windows 10 SDK (VC6 cannot read the SDL2 2.x headers or pl_mpeg's
C99), reads `sources.txt`, writes only into `--build-dir`, and copies
`SDL2.dll` next to the exe. Defines: `LR2_PORTABLE`, `LR2_HOST_SDL=1`,
`LR2_HOST_RENDER_D3D8=0` with `LR2_HOST_RENDER_OWN_TYPES=1`,
`LR2_HOST_AUDIO_DSOUND=0`, `LR2_HOST_MOVIE_DSHOW=0`,
`LR2_HOST_MOVIE_PLMPEG=1`, `LR2_HOST_SETTINGS_FILE=1`, `SDL_MAIN_HANDLED`
(WinMain stays). `--variant d3d8` builds the portable Windows-backend game
with the same compiler (needs `--directx8-config`; not run this stage). The
exe is linked at 0x00400000 without ASLR: the test hooks recognise game
objects by vtable addresses in the image range. A full build takes about
2 minutes with 12 jobs; the exe imports only KERNEL32, USER32, WINMM,
SHELL32 and SDL2 (GL through `SDL_GL_GetProcAddress`).

The settings file: the test tools now write `settings.ini` into each
copy's private user folder with the installation's registry values
(Language, CDpath, moviespath; `testhooks.write_settings_file`). Without
it the SDL build stops at "Insert LEGO Racers 2 CD" (no CD path).

### Commits

1. `931384de` Test hooks: `CaptureBackBuffer` in `forktesthooks.cpp` takes
   `RenderDeviceHandle`/`RenderSurfaceHandle` (separate commit, avoid-listed
   file: 3 lines; the Direct3D 8 interface pointers in the matching build,
   so its object is unchanged); the D3D-only bridge overload in
   `rendererhandles.h` removed. The hooks' frame capture now goes through
   the render interface, so it works with the GL backend.
2. `357da1ef` `tools/fork/build_modern.py` and the fixes the build exposed:
   `util/directx8.h` skips `<d3d8.h>` with `LR2_HOST_RENDER_OWN_TYPES`;
   `hostrendertypes.h` defines `D3DVECTOR` under the SDK's
   `D3DVECTOR_DEFINED` guard (`<dsound.h>` has it too); new
   `platform/host/hostnetworktypes.h` (DirectPlay 8 with
   `LR2_HOST_NETWORK_DPLAY`, the Windows default without SDL; otherwise the
   records and methods the game uses and a `HostNetworkCreate` that fails,
   so no network sessions and no DirectPlay SDK); the four
   `CoCreateInstance` calls of `controllerrecordingservice.cpp` go through
   it in portable builds.
3. `77aa3d84` Test tools: `settings.ini` per copy (separate commit,
   avoid-listed `testhooks.py`).
4. `476db00c` GL backend: `LR2_GL_DUMP` draw log (below).
5. `b25124f0` `build_modern.py`: fixed base 0x00400000.
6. After the tester's merge check: `bc328563` (`SDL_GetTicks` stand-in in
   `tests/render/glbackend_test.cpp`, needed by the draw log) and
   `2c085dbd` (new `platform/host/hosttext.h`: `HostAnsiToWide` /
   `HostWideToAnsi`, Win32's `MultiByteToWideChar` / `WideCharToMultiByte`
   with `CP_ACP` on Windows, Latin-1 elsewhere; `controllerrecordingservice.cpp`
   uses them in portable builds, and converts its twelve provider option
   names through them instead of `wcscpy` of wide literals, which are not
   UTF-16 where `wchar_t` is 32 bits). Then merged with work/thiscall-windows
   58c4272a.

### What runs (all in the background, windowed 640 x 480, private `/savedir`)

| Area | Result |
| --- | --- |
| Build | 574 of 574 units with MSVC 19.44 at `/W1`; links |
| Window, GL context, present | yes (desktop GL 2.1 context through SDL2) |
| Menus | the start screen and main menu render; the `menu-arcade.keys` script walks 1 Player > Arcade > race (menus 1, 2, 27-34, race states 1-2, 20 scripted keys) |
| Races | all 24 tracks with `/autodrive` and the 5 attract demos: regression 29 of 29 ok |
| Shaders, textures, render states, depth, fog, alpha test | right in every track and menu looked at (no draw visibly missing) |
| Sky, cube-map reflections | sky boxes on every world; the player car's reflection program (stage 1 `BLENDCURRENTALPHA` over a cube map with the reflection vector) is drawn each frame |
| Stencil shadows | detail 10 / quality 10 (the user's settings): 80 volume draws (INCR/DECR) and the darkening quad per frame; the darkening is faint by design (alpha 0x30) |
| HUD | positions and text as Direct3D's |
| Frame capture (hooks) | through the backend (`CopyRects` read-back) |
| Movies (pl_mpeg) | the three splashes play: window grabs match the ffmpeg-decoded pictures (right way up, colours within 1-2 levels, timing within a frame or two); sound through the SDL audio device (SDL's disk driver): LEGO splash envelope r = 0.998 / 0.997, -0.28 dB; LR2 splash r = 0.980 / 0.981, -0.90 dB |
| Music and effects in a race | heard through the SDL device (disk driver capture: -6..-16 dBFS with the channels apart) |
| Input | SDL keyboard backend in use; keys came from the `/inputscript` hook (it merges after the backend's read). Real key presses, mouse and pads not tried (no foreground runs) |

### Picture comparison with Direct3D 8 (the VC6 matching exe)

- Same size first: retail's windowed `/width 640 /height 480` is the outer
  window (client 630 x 447); SDL makes the client 640 x 480. Started with
  `/width 650 /height 513` the Direct3D client is 640 x 480 too.
- "Insert CD" screen (static, 2D): 99.97% of pixels identical, the rest in
  the Enter-key glyph (max 29 levels).
- Main menu at 8 s (both started through Explorer): the same picture,
  geometry and text positions identical; 8.5% of pixels identical, 79% within
  3-8 levels, GL slightly darker in red (mean -3). Cause: the GL backend
  reports no DXT formats (its `D3DXLoadSurfaceFromSurface` cannot compress),
  so the game keeps textures uncompressed where Direct3D compresses them at
  load. Checked: a build that answers DXT from the context gives exactly
  Direct3D's colour on the background (22, 50, 255 against 16, 49, 255),
  but then the textures the game compresses through D3DX stay empty (panel,
  button icons), so that change was not kept. The GL picture is the
  closer one to the source art.
- Races and demos (regression shots at 10/30/60 s, both exes): the same
  scenes, effects (snow, rain, stealth translucency, lens flares, water,
  sky) and HUD; frames are at different race times (the GL build loads a
  race about 2-3 s faster), so no pixel comparison.

### Found and not fixed

- **High frame rates**: the GL build runs the menus at about 2400 frames
  per second (Direct3D 8: about 300; neither waits for vsync windowed). In
  some runs the highlighted menu item's flash then stayed at its dimmest
  phase for the whole run (draw log: alpha 0x46 at 6 and 8 s); in another
  it flashed normally. The flash is `sin(3 pi t)` of the record's animation
  time; the frame delta at those rates is the suspect. A port wants a frame
  cap or vsync in windowed mode (not added: the D3D path never waits).
- DXT: see above (a CPU DXT encoder in `HostRenderLoadSurfaceFromSurface`
  would let the GL backend offer it).
- Render to texture not reached in the runs (as with Direct3D's traces).
- Networking: no backend (`hostnetworktypes.h`).
- The `/exitafter` hook does not end the game while a movie plays (the
  movie loop runs no game frames; retail's DirectShow path is the same).

### Regression

`parallel_regression.py --jobs 4` with the GL exe: **29 of 29 ok**
(24 tracks with `/autodrive`, 5 attract demos, 65 s each, picture changing
in every case; race states 1-2 reached in every track, the demos 1-3),
8.8 min, run twice: the first run (exe with the linker's default dynamic
base) also passed but its test log had no race fields, which led to the
fixed-base commit; the second run is the one quoted. The matching exe on
the same day: 29 of 29 ok. The user's saves were unchanged
(md5 before and after).

### Verification of the matching build

`objcmp.py` 574 objects, 0 with different code or data (after each
commit, against a build of cd0c1cea; after the merge, against a build of
58c4272a); `compare.py` exit 0: 2267 exact, 23 near before the merge,
2276 exact, 23 near, 3085 implemented after it. `portable_check.py`:
clang-cl 571/574 (the 3 DirectShow units), avr32 GCC 508/574, 0 game-code
failures; backend variants 29/29; render without the SDK 104/104. Unit
tests: 130 OK. The GL regression after the two fixes (before the merge):
29 of 29 ok; after the merge a quick race run ok.

## Stage 7b: the SDL2 + GL build behaving like a port (2026-12-05)

Branch `worktree-agent-ad50a78ccaceda165`, based on stage 7a (f818c346).
Built and run as in stage 7a (`build_modern.py`, SDL2 2.32.10), every run
windowed in the background with a private `/savedir` under `E:\lr2-work\u`.

### Commits

1. `0cce8c41` GL backend: the `FrameCap` setting, vsync in a window, a
   sleeping frame limiter (below; `docs/renderer-port.md` 3.11).
2. `f4c8ad3a` Portable movie player: reports each picture to the test hooks
   (`ForkTestHooksSceneBegun`), so `/capture` saves movie pictures and
   `/exitafter` ends at once during a movie.
3. `d8c8aef8` SDL input tested against the real SDL2 with injected events
   (`tests/test_input_sdl.py`); rumble detection fixed;
   `LR2_SDL_VIRTUAL_PADS`.
4. `f8b9596d` Command line: retail's option search overran its 256-byte copy
   with a longer command line (portable branch fixed).
5. `9ec762b6` Portable movie player: closing the window during a movie
   corrupted the heap (fixed).
6. `f5772de9`, `3e175b6a` SDL app backend: `LR2_SDL_EVENTS`, a script of real
   SDL events (keys, focus, close, quit, virtual pad buttons and axes).

No change to `forktesthooks.cpp` or the test tools was needed.

### 1. Frame pacing and the "stuck" menu flash

**The flash was not stuck.** The highlighted item's alpha is
`160 + 95 sin(3 pi t)` (`DrawGlobalOverlayText`), `t` the record's
animation time, which `AdvanceGlobalOverlayText` adds up from the overlay
manager's update slot. That slot runs once per 30 Hz logic step with the
fixed step (`AdvanceGameFrame` -> `UpdateObjects(1/30)`), so the frame rate
cannot change it; a log of every advance (a local build, not committed)
showed `t` growing by exactly 1/30 per step, 30 steps a second, at 2400 fps.
The period of the flash is 2/3 s, so pictures taken 2 s apart (the 7a draw
log at 6 and 8 s; regression shots at 10, 30, 60 s) all see the same
phase. Captures at 8.00, 8.11 ... 8.55 s of one run: the highlight's red
mean 28, 50, 78, 94, 78, 41 (one full swing), and 28 again at 10.00 and
12.00 s. Not a bug, so nothing changed in game code.

Fast-PC timing checked while there: the in-race pause menu's overlays
advance by real time instead
(`GlobalPauseController::Update`, `ReadSignedClockSeconds`), a float of
seconds since the clock's reset; its deltas telescope (each frame's time
replaces the last), so high frame rates do not lose time. Two limits, both
unreachable in practice: a record's float animation time stops growing
once its ulp/2 exceeds the frame time (at 2400 fps after about 2 hours of
one pause screen, at 60 fps after about 6 days), and the signed microsecond
count wraps after 35.8 minutes without a clock reset (a one-frame jump).
The vsync default keeps menus at the display rate anyway.

**Frame cap.** New settings key `FrameCap` in the user group
(`[HKCU\Software\LEGO media\games\LEGO Racers 2]` in `settings.ini`, or the
same registry key): `vsync` (default; also when missing) sets swap interval
1 in a window too (Direct3D 8 never waits there), with a sleeping limiter
behind it at 5% above the display's refresh rate (`SDL_GetCurrentDisplayMode`)
when vsync was set, at the refresh rate when it could not be; a number caps
at that many frames a second without vsync; `off` (or `0`) is the old
uncapped behaviour. Fullscreen keeps the game's own VSync option
(`Rendering Options`), with the limiter behind it in `vsync` mode. The
limiter sleeps in whole milliseconds (`SDL_Delay`; SDL sets a 1 ms timer
resolution on Windows) and yields for the last 2 ms; it keeps an even
cadence and restarts it after a frame later than one period (no burst).
Measured in the menu (test log `fps`): default 60.0 (this PC's display is
60 Hz), `FrameCap=100` 100.0, `off` 2350-2430. Unit tests: the parsing,
swap intervals, rates and the pacer's arithmetic (`glprogram_test.cpp`);
the backend's swap interval and the limiter against a fake counter
(`glbackend_test.cpp`: 63 frames a second with vsync set but a swap that
does not wait, 100 with `FrameCap=100`, no sleep with `off`). Not tested:
a display other than 60 Hz, a driver that ignores the swap interval (only
the stand-in), fullscreen.

### 2. `/exitafter` during movies; closing the window during a movie

The movie pictures were already presented through the renderer's present
slot, where the hooks run, but drawn without its BeginScene slot, so the
hooks saw no drawn frame: `/capture` saved nothing during movies, and
`/exitafter` waited two more seconds for a game frame and then ended
without its end capture (the 7a note "does not end the game" was this
delay). The player now calls `ForkTestHooksSceneBegun` for each picture
(movieportable.cpp only; the hooks are unchanged). Checked: shots at 4 and
7 s show the LEGO splash, the end capture at 8 s, exit at 8.05 s; the test
log's `fps` reads 25 during the splash.

Found with the SDL event script (section 3): **closing the window (or
SDL_QUIT) during a movie ended the game with 0xc0000374 (heap
corruption)**. The player pumps the window's messages (stage 6) and
dispatched WM_CLOSE, whose handler (`GameWindowProc`) shuts the platform
services down and destroys the window under the playing movie. Retail never
gets there (its main thread pumps nothing during DirectShow movies). Now
WM_CLOSE and WM_QUIT end the movie and stay queued for the main loop (later
movies end at once). Close and quit at 6 s during the splash: exit 0 at
6.7 s; close in the menu: exit 0 (it was already clean).

### 3. Real input through SDL

**Unit test with the real SDL2** (`tests/test_input_sdl.py`, which builds
`tests/input/sdlinput_test.cpp` with VS 2022 and the SDL2 VC package named
by `LR2_SDL2_DIR`, and skips without them): events go into SDL's own queue
(`SDL_PushEvent`; SDL virtual joysticks, SDL 2.24+) and through
`HostSdlInputEvent` as the app backend's pump hands them over; SDL's real
joystick drivers are switched off by hints so a pad on the machine cannot
change the result. 158 checks: 20 keys by scancode to DIK (arrows, Return,
Escape, Space, both Ctrls, Shift, Alt, letters, digits, F1, F10, keypad 8
and Enter, Tab, Backspace), two keys at once, focus loss releasing the keys
and unacquiring (foreground devices), mouse motion summed and read once,
wheel (120 a notch), buttons; a virtual Xbox-layout pad plugged in while
running (listed with its name, `DI8DEVTYPE_GAMEPAD`, 5 axes, 14 buttons, 1
POV, force feedback), `DIPROP_RANGE` -1000..1000, the left stick, the
triggers on the shared Z axis (right = minimum, left = maximum), A, Start,
the D-pad as buttons 10-13 and POV 0 (4500 for up+right), rumble from a
constant force (low motor at half) and its stop; unplugged (reads
`DIERR_INPUTLOST`, not listed, an effect on it does not crash), plugged
back (same slot and GUID, works after re-acquiring, range kept), a second
pad in the next slot with independent state and no force feedback; a plain
joystick not listed until a mapping (`SDL_GameControllerAddMapping`) names
it a controller, then read through the mapping.

Fixed by it: **every pad claimed force feedback**. The backend probed with
`SDL_GameControllerRumble(c, 0, 0, 0)`, which SDL answers with 0 without
asking the driver when the motors are already off. Now
`SDL_GameControllerHasRumble` (SDL 2.0.18+; older SDL: a 1 ms pulse at
the lowest strength).

Found: SDL2 sends no `SDL_CONTROLLERDEVICEADDED` when a mapping is added
for a joystick that is already attached, so mappings must be there before
the pad appears: `SDL_GAMECONTROLLERCONFIG` (Steam sets it for Steam
Input) or a file named by `SDL_GAMECONTROLLERCONFIG_FILE`, which SDL reads
at start-up by itself. The backend needs no mapping file of its own.

**In game: `LR2_SDL_EVENTS`** (hostappsdl.cpp, a test aid read from the
environment, no effect without it): `"<seconds>:<what>; ..."` pushes real
SDL events at those times (seconds since SDL started): `focus`, `blur`,
`down`/`up`/`tap <key>` by SDL scancode name (`Return`, `Down`, `Escape`),
`close`, `quit`, and for the first virtual pad `paddown`/`padup`/`padtap
<button>` and `padaxis <axis> <value>` (SDL's names: `a`, `dpdown`, `lefty`).
From a scripted `focus` until a scripted `blur` the system's own focus
changes are ignored: a background copy gains and loses the real focus as
other windows come and go, and that had unacquired the keyboard in the
middle of the first script. `LR2_SDL_VIRTUAL_PADS=<n>` (hostinputsdl.cpp)
attaches n SDL virtual pads before the game enumerates controllers (this
PC has no pad).

Results (all via `E:\lr2-work\platform7b\run.py`, `/nomovies` unless said):

| Check | Result |
| --- | --- |
| Keyboard: Down x3, Return, Down, Return, Return | menus 1 > 5 > 9 > 17 (Controls, Player 1), as `menu-controls.keys` through `/inputscript` |
| Pad: left stick down x3, A, stick down, A | menus 1 > 5 > 9, as the keyboard |
| Pad: D-pad down x3, A | the highlight does not move; A enters 1 Player (menu 2) |
| Escape every 4 s during the startup movies | menu at 29 s (without skipping: about 110 s) |
| `close` / `quit` during the LEGO splash | exit 0 at 6.7 s (before the fix: 0xc0000374) |
| `close` in the main menu | exit 0 at 6.1 s |
| 2 virtual pads at start, Controls > Player 1 | the device row cycles JOYSTICK 1, JOYSTICK 2, KEYBOARD, the pad's default buttons listed (BUTTON 1/4/5/7/8/2/3, the second axis for the targets) |

**The Controls menu** never names devices: the device row is always
JOYSTICK 1, JOYSTICK 2 and KEYBOARD (strings 0xe4 + number, 0xe5;
`menuinputbindings.cpp`), with or without pads (also without any, the same
on retail); JOYSTICK n is the n-th enumerated controller, which on SDL is
the n-th slot (a re-plugged pad keeps its slot). Sensible as it is; a port
could show the SDL name (`tszProductName`) in a later change of that
widget.

**The D-pad does not move the menus**, and is not bound in races: the game
binds axes and `rgbButtons` and never reads the POV, and its default pad
column binds no button 10-13 (`docs/platform-layer.md`, Input). On Windows
with DirectInput an Xbox pad's D-pad is a POV only, so retail behaves the
same. For the Steam Deck the port wants the D-pad on the menus: either the
console backends' plan (pad 1 also fed into the keyboard state: D-pad =
arrows, A = Return, B = Escape) or default bindings with buttons 10-13;
not done here.

### 4. A long command line stopped the modern build (fixed)

With `/inputscript` naming a key file in this worktree (a 300-character
command line) the SDL exe ended at start with 0xc0000409. Retail's option
search (`FUN_004b49e0`, 0x004b49e0) copies the command line into 256 bytes
with `strncpy` (no terminator when longer) and lower-cases and searches
past the copy; the modern build's stack check caught it, VC6's build just
reads and lower-cases the stack beyond. The portable branch copies the
whole texts; the matching build keeps retail's code (objcmp: 0 changes).

### 5. Linux on this PC

Checked read-only, nothing installed or enabled:

- **WSL: not installed.** `wsl.exe` is the inbox stub (it prints only the
  `--install` help; `wsl -l -v` lists nothing), no `LxssManager`/WSL
  service, no Lxss registry key. `C:\Windows\System32\lxss\lib` exists
  but only holds the NVIDIA driver's libraries for WSL (`libcuda.so` ...).
  Windows 10 Home 19045: WSL 2 would need the "Virtual Machine Platform"
  and WSL features and a distro (the user's decision).
- No Docker or Podman, no MSYS2, Cygwin, MinGW-w64, no VirtualBox, QEMU,
  Vagrant or Multipass, no `gcc`/`clang`/`cmake`/`make`/`ninja` on the PATH.
  Git for Windows' bash (an MSYS2 runtime without a compiler) is there.
- Present: Visual Studio 2022 Build Tools' LLVM (`clang.exe`, `clang++`,
  `ld.lld`, `llvm-ar`, 32 and 64 bit), which can target
  `i686-linux-gnu`, but there is no Linux sysroot (glibc and libstdc++
  headers and libraries, a Linux SDL2) to compile or link against; and
  WinAVR's avr32 GCC (used by `portable_check.py`).

What a native Linux build would need (Debian/Ubuntu names; the game is
32-bit only for now, `docs/porting.md`: pointer size): `build-essential`,
`gcc-multilib`, `g++-multilib`, `libsdl2-dev:i386` (2.24 or later for the
input tests' virtual pads; 2.0.18 at least), `libgl-dev:i386` (or
`libgl1-mesa-dev:i386`; GLES: `libgles-dev:i386`), `pkg-config`,
`python3`, and the 32-bit architecture enabled (`dpkg
--add-architecture i386`). A build script for GCC (the counterpart of
`build_modern.py`) does not exist yet; ffmpeg only for `movietool.py
decode`. On a 64-bit distro without i386 packages (Steam Deck's SteamOS
is Arch-based): the Steam Runtime's 32-bit SDL2 and GL, or a 64-bit port
first.

### Regression

- **Explorer launches were hung on this PC** during the regression (from
  2:25 on 2026-12-05, every `explorer.exe <file>.cmd`, also other sessions'
  runs, waited forever without starting the wrapper), so
  `parallel_regression.py` and `quick_test.py`, which start the game
  through Explorer, reported "no game process" for every case. Nothing was
  killed or accepted; the processes were not this session's.
- GL exe (HEAD 3e175b6a code, `FrameCap` default, so 60 fps): the same 29
  cases (24 tracks with `/autodrive`, 5 attract demos, 65 s, shots at 10,
  30, 60 s) started directly, 4 at a time, by a local driver
  (`E:\lr2-work\platform7b\direct_regression.py` over `run.py`; possible
  for the SDL build only, as it reads `settings.ini` and needs no registry
  virtualisation): **29 of 29 ok** (exit 0 at `/exitafter`, race state 4
  reached, three different pictures).
- Matching exe: not run as a game this time (it needs the Explorer
  launch for its CD check). Its code is unchanged: `objcmp.py` 574 objects,
  0 with different code or data (final build of d742ea45 against the build
  of f818c346); `compare.py` exit 0, 2276 exact, 23 near, 3085
  implemented, as before.
- `portable_check.py`: clang-cl 571/574 (the 3 DirectShow units), avr32
  GCC 508/574, 0 game-code failures; backend variants 29/29; render without
  the SDK 104/104. Unit tests: 131 OK (130 + `test_input_sdl`).
- The user's saves (`Documents\Games\LEGO Racers 2`): md5 unchanged.

## Next

Stage 7b done (above). Next: the same build on Linux (POSIX host, GCC
with `-m32`, the Linux SDL2; needs a Linux environment), the D-pad on
menus for pads, DXT through a CPU encoder or off.
Also pending: a first real SDL2 build on Linux to check the stage-2, 3 and
4 SDL2 backends (window, events, keyboard, pads, rumble, and sound through
the mixer). Stage 6: add pl_mpeg once the user approves the download
(`docs/movie-port.md` section 4). (The `JoystickAxis::SetRange` fix of stage 3 and the music
`m_device` fix of stage 4 are both in the matching build now.)
