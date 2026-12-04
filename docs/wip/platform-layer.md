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

## Next

Stage 2, window and app (`docs/platform-layer.md` section 5): a
`hostapp.h` with window creation, the message pump as "poll events",
activation/focus, display modes, message boxes and a settings store; move
`RunGameInstance`, `GameWindow`, `NativeWindow`, `windowutil` and the
registry readers onto it with the Win32 backend first (portable Windows build
must still pass the regression), then an SDL2 backend.
