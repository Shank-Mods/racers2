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

Finding (not fixed: it changes the matching build; a fork bug left by
round 24's fix): when the music's first open fails (`OpenWaveFile` returns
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

## Next

Stage 5 part 2 is done without a GL run (above); next a first SDL2 + GL
build and run (`docs/renderer-port.md` 3.8 and 3.9).
Also pending: a first real SDL2 build on Linux to check the stage-2, 3 and
4 SDL2 backends; the `JoystickAxis::SetRange` fix (stage 3) and the music
`m_device` fix (stage 4), both of which change the matching build.
