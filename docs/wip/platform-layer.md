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

## Next

Stage 2, window and app (`docs/platform-layer.md` section 5): a
`hostapp.h` with window creation, the message pump as "poll events",
activation/focus, display modes, message boxes and a settings store; move
`RunGameInstance`, `GameWindow`, `NativeWindow`, `windowutil` and the
registry readers onto it with the Win32 backend first (portable Windows build
must still pass the regression), then an SDL2 backend.
