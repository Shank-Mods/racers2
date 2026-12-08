# Fork notes

Working notes for this continuation of
[leadpogrommer/racers2](https://github.com/leadpogrommer/racers2). They cover
what the fork changed, how to set it up, and what was learned along the way.
They do not replace `AGENTS.md`, `CONTRIBUTING.md` or `docs/compiler.md`; read
those first.

## History

Upstream stopped at `b06809c` (2026-10-20): 833 implemented, 784 exact. The
fork's `master` is that commit plus the following, merged without conflicts:

| Work | Result |
| --- | --- |
| Two exact matches, then two near-match batches | Mechanical code-generation fixes (statement order, signedness, redundant masks) |
| Overlay manager and game controller storage | The globals are now addressed directly, as the original does, instead of through a reference |
| String and float sweep | 111 strings and 73 floats verified byte for byte in both executables |
| Callback tables | Nine tables labelled, unlocking their constructors and destructors |
| Brick entry layout | `m_nameId` (0x84) and `m_category` (0x88) were swapped |
| 29 small helpers, 19 empty functions | Exact matches; empty bodies recorded as folded |
| Draft fixes | `ResetTextureStageMipFilters` (was setting the wrong stage state), saved-game copy length, `AttachCollisionProxy`, `AllocateRecord` and others |
| North American executable | `tools/originals.py`; see `docs/compiler.md#supported-executables` |
| PS2 name map | `research/ps2-symbols/`, `tools/ps2/`, `docs/ps2-symbols.md` |

Result: 959 implemented, 911 exact, 48 reviewed near matches. Datacmp's
baseline is **29** issues (18 before the nine callback tables were
labelled; the collision sound and effects manager tables added one each).
Treat any change from 29 as something to explain.

The branch `experimental-thiscall` was merged on 2026-11-27 and its
convention adopted: **971 implemented, 923 exact, 48 near**, datacmp still 27.
It adds `DecompThiscall` / `DecompThiscallVoid` to `util/decomp.h`. Only the
calls needed for those twelve functions were converted; the remaining
`(object, NULL, ...)` calls still build and are converted as functions are
touched. See "The extra `xor edx, edx`" below.

## Setup on Windows (native)

Verified on Windows 10 with the North American executable:

- Use Python 3.12 and clone with `git config core.autocrlf false`. CRLF
  conversion changes `reccmp/function-inventory.csv` and fails its checksum.
- `--mode sdk` works with the DirectX 8.0 SDK mirror named in
  `docs/work-directshow.md`, used for both `--sdk-root` and
  `--directshow-sdk-root`. `util/directx8.h` supplies `DIDFT_OPTIONAL`, which
  the 8.0 `dinput.h` lacks.
- Pass `--shfolder-lib` the x86 `ShFolder.Lib` from a Windows SDK
  (`Windows Kits\10\Lib\<version>\um\x86`).
- To run the rebuild, start `build\msvc\LEGO Racers 2.exe` with the
  installation folder as the working directory and the disc mounted at the
  registry's `CDpath`. The main menu rendered and took keyboard input on
  2026-11-28. The CD gate opens its `HKLM` key with full access, which relies
  on UAC registry virtualization: a process started from a restricted or
  sandboxed shell gets access denied and shows "insert CD". Launch through
  Explorer (a shortcut or `.cmd`) instead.
- Scores of about a dozen unfinished drafts differ slightly from
  `docs/progress.md`, which was generated from a Wine-header build. The cause
  has not been traced. Implemented functions are unaffected.

## Setup on Linux (Wine)

The README commands work, with these additions that were needed on a fresh
Debian/Ubuntu machine:

- Wine crashed with `free(): invalid pointer` until a runtime directory
  existed: `mkdir -p /run/user/$(id -u)` and export `XDG_RUNTIME_DIR` to it.
  `WINEDEBUG=-all` keeps the output readable.
- DirectX 8 `--mode sdk` failed on Linux (case-sensitive `Include`/`Lib`
  folders, then a missing `DIDFT_OPTIONAL`). `--mode wine` works. It needs
  `libwine-dev` for **both** i386 and amd64:

  ```sh
  python tools/directx8.py --mode wine --output-dir build/config/directx8 \
    --wine-include /usr/include/wine/wine/windows \
    --wine-lib /usr/lib/i386-linux-gnu/wine/i386-windows \
    --d3dx8-library <sdk>/lib/d3dx8.lib --directshow-sdk-root <sdk>
  python tools/build.py --directx8-config build/config/directx8/directx8-config.json \
    --shfolder-lib /usr/lib/i386-linux-gnu/wine/i386-windows/libshfolder.a
  ```

On Windows none of this applies; use the README's native CMake path.

## Which executable

Either release works; setup reports which one it found. The European build
is upstream's reference and the one `function-inventory.csv` was generated
from. The North American build has identical code except one function: the
region flag at `0x00486a70` returns 1 (EU `0x00473140` returns 0). It is
reached through application dispatch slot `+0x7c` (table `0x00534994`) and
selects `BASLUS-20042` vs `BESLES-50443` and 1 vs 8 languages. Every
documented score is the same against both.

## Helper scripts (`tools/fork/`)

Small, unpolished tools used for the batches above. They find the repository
and the configured executable themselves, so run them from anywhere.

| Script | Use |
| --- | --- |
| `compare_progress.py` | After `compare.py`: which documented functions dropped or rose, and whether all "Verified exact" rows are still 100%. Run before every commit. |
| `update_progress.py` | Rewrite the score column of `docs/progress.md` from the last report. |
| `promote.py 0x...` | `// STUB:` → `// FUNCTION:` by address. |
| `edit_function.py file 0x... old new` | Replace text inside one STUB only, and promote it. |
| `revert_function.py file 0x...` | Put one function back to its committed version. |
| `place.py` | Library function: insert blocks in address order (decomplint requires it). |
| `find_tiny.py [out.json]` | List unannotated getters, setters, bare `ret` and tail jumps, with the likely source file and PS2 name. |
| `sweep_constants.py [out.json]` | Find unmapped strings and floats used by drafts, verified in both executables. |
| `catch_crash.py [seconds]` | Attach to the running game and log the first access violation in its code (`%TEMP%\lr2-crash.log`, read with `resolve_stack.py`). |
| `quick_test.py [--seconds 85] [--shots 10,30,60]` | One test run in one command: launches the game, stops at the first guard, crash, error dialog or exit (no fixed wait), prints the outcome with the named stack or the dialog's text, takes shots at the given times and says whether the picture changed between shots. With a build that has the in-game test hooks (below) it runs a windowed background copy that logs, captures and plays `--keys` itself (no focus, no SendInput; `--fullscreen`, `--no-hooks` for the old way). `--isolate DIR` gives the run its own TMP/TEMP for logs. |
| `parallel_regression.py [--jobs 4] [--cases-file FILE]` | The standard regression (24 tracks with `/autodrive`, 5 demos, 65 s each) with several windowed copies at once, one combined report; with the in-game test hooks also key-driven cases (`/inputscript FILE`); see "Parallel regression" and "In-game test hooks" below. |
| `d3dlog/` | Proxy `d3d8.dll` (VC6, `build.cmd`) that logs whole frames of Direct3D 8 calls with the back buffer, per-draw pixel probes and vertex/index dumps, for the rebuild or an unchanged copy of the original in `build
etail-copy`. `d3dlog_state.py` summarises each draw's state. See `tools/fork/d3dlog/README.md`. |

### Fast test loop

A full `tools/build.py` compiles all ~518 units one after another (about 80 s
plus the link). For iteration use the opt-in options; the defaults are
unchanged:

```powershell
.venv\Scripts\python.exe tools\build.py --jobs 0 --incremental --directx8-config build\config\directx8\directx8-config.json --shfolder-lib "C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um\x86\ShFolder.Lib"
.venv\Scripts\python.exe tools\fork\quick_test.py --name xalax
```

`--jobs 0` compiles one unit per CPU at once; `--incremental` recompiles only
units whose source or any project header they include changed (it tracks
quoted and angled includes that resolve inside the project), and skips the
link when nothing changed. It compares file contents, not timestamps
(`build/msvc/incremental-signatures.json`), so a file restored from an old
copy or edited during a build is still recompiled; a plain build clears the
record. A change in the compiler flags or toolchain forces
a full rebuild. Run a plain full build (no `--incremental`) before compare.py
when in doubt. Normally only one copy of the game can run at a time: it holds the
"Saracen II" mutex (`gameentry.cpp`; `/allowmultiple` lifts that, see the
parallel regression below), and quick_test refuses to start while one
is running. The attract demo only starts after about 45 s idle on the main
menu, so give quick_test at least `--seconds 70` to see a race, or use the
fork test option below.

The rebuild accepts `/demo` on its command line (fork scaffolding in
`controllerstartupscene.cpp`, not retail): the attract demo starts after about
1 s on the main menu, and `/demo N` picks attract scene N (0 Sandy Bay,
1 Arctic, 2 Adventurers, 3 Mars, 4 Xalax). `quick_test.py --demo 4` passes it;
the Xalax race is on screen about 15 s after launch. Without `/demo` the game
behaves as retail (random scene, 45 s idle). The hook in
CountDownControllerAttractMode (`0x00406b80`) costs that draft some similarity.

`/race` (same file, also fork scaffolding) skips the menus and starts a
1-player single race for the keyboard player about 1 s after the main menu
appears; `/race N` picks world N, numbered as for `/demo` (default 0, Sandy
Bay), and the race is on the world's first track. `quick_test.py --race 4`
passes it. It fires once: after the race the menus behave as retail. Retail's
own options still apply: `/track T` (track 1-5; Sandy Bay has 4), `/racers N`
(any count) and `/cars N` (4, 6 or 8). The option finds `/race` followed by
a space or the end of the line, so retail's `/racers` does not trigger it.

`/bonus W N` (same file, fork scaffolding) starts bonus game N (1 or 2,
default 1) of world W (numbered as for `/demo`, default 0) about 1 s after
the main menu appears, as the 1 Player menu's bonus option (option 4, mode 4)
would: `m_unk0x04` 0 (not Adventure), `m_unk0x00` 0, `m_mode` 4,
`m_selectedMode` W, `m_track` N, then `ReturnToController(1)` and
`BeginMenuTransition(1)` as for `/race`. `/bonus` alone is `/bonus 0 1`;
`/bonus W` keeps game 1. It fires once. Not yet run: see
`docs/wip/bonus-games.md` for what to expect.

`/race W /track 5` with W = 1-4 runs that world's boss race instead
(`ApplyTestBossRaceOption`): the session gets `m_mode` 6, as the foyer
manager's state 4 sets it for a boss race, and `m_track` 5 before the players
are prepared, so PrepareSecondarySessionPlayers gives the one computer racer
the world's boss type (1 Arctic: 4, LegoBergRacer; 2 Adventurers: 5, a car
that fires weapon kind 8; 3 Mars: 2, LegoMechRacer; 4 Xalax: 6, a car). Test
with `tools\fork\quick_test.py --race W --game-args "/track 5"`. See
`docs/wip/boss-races.md`.

It leaves the session as the menus do for 1 Player > Single Race > world >
first track (`ApplyMenuConfirmAction` `0x00420d30`; the 1 Player menu's
options are 0 Adventure, 1 mode 0, 2 mode -1, 3 mode 5, 4 mode 4):
`m_unk0x04` 0 (not Adventure), `m_unk0x00` 0 (one player), `m_mode` 0,
`m_selectedMode` the world, `m_track` 1. Then it hands over exactly as the
attract demo does (`ReturnToController(1)`, `BeginMenuTransition(1)`). The
menus' own route ends with menu result 1, which calls `ReturnToController(0)`
(menu background left on). The attract demo differs only in `m_mode` 8:
PrepareSecondarySessionPlayers (`0x00428650`) then makes 8 racers and no
human, one lap; the race manager turns the cinematic cameras on and runs its
attract state (3) instead of the race (2); the pause detector ignores it.
For mode 0 the same routine makes player 0 the human (`m_unk0x0c` 1, binds the
first saved control set to controller 0), takes the racer count from the
settings (4/6/8) and the laps from the settings' per-track table. The player
keeps the start-up default (`0x0040ac30`): police car, character parts
0/0/0/0, camera 0; the menus' driver and car screens are skipped.

`/credits` (fork scaffolding, `racemanager.cpp` and `controllerstartupscene.cpp`)
starts the `/race` race on Xalax (world 4) and makes the race manager build
the credits roll (`0x0040c460`) before its first race, through its own
state 12, as the story does after the Xalax boss. The roll then scrolls over
the race (the story scrolls it over a replay). It fires once. With `/race N`
the race is on world N instead. `quick_test.py --game-args "/credits /autodrive"`
lets the race run on its own while the credits scroll. See `docs/wip/credits.md`.

`/network` (fork code, `network/networkfork.cpp`) switches on the cut LAN
network play: it starts the DirectPlay service with TCP/IP, so 2 PLAYER
offers the network entry (host / join, lobby with chat, race), and adds the
message receiver and host state changes the PC build never had.
`/allowmultiple` (`core/runtime/gameentry.cpp`) lets a second copy start
despite the "Saracen II" mutex, for host + join on one PC. Both drafted,
not yet run; test steps and the log file (`%TEMP%\lr2-network.log`) in
`docs/wip/network.md`.

`/nomovies` (fork code in `GameController::PlayStartupMovies`,
`game/controller/gamecontrollermovies.cpp`) skips the three startup movies
(LEGO Software, ATD, the LR2 intro: about 110 s before the menu, and the first
cannot be skipped with ESC). The audio restart and scheduler reset after them
still run; the world-jump movies are unaffected. `quick_test.py` and
`parallel_regression.py` pass it to the rebuild unless `quick_test.py
--movies` is given, so the timed key scripts keep their timing. Until
2026-12-03 the movies never played in the rebuild: `PlayMpegMovie`
(`0x00499500`) looked up the MPEG splitter's Audio and Video pins before
connecting its input, but the splitter only creates them once its input is
connected (retail connects source -> splitter first, `0x00499733`), so
`FindPin` failed and the graph was dropped. Fixed; the movies now play with
their tile rows the right way up (helper images 94-96).

`/renderinactive` (fork code beside the BeginScene dispatch bridge in
`render/core/rendererconstructiondispatch.cpp`) lets a windowed copy keep
drawing while another window is active. Retail `DisplayRenderer::BeginScene`
(`0x004dd130`) returns FALSE, so nothing is drawn or presented, while
`GetActiveWindow()` is not the game window or the window is minimised,
unless application dispatch slot 0x94 answers nonzero (the primary table's
slot is `0x00403910`, return 0; only the exit table answers TRUE). With the
option the bridge gives the application a copy of its current table whose
slot 0x94 answers "not minimised" (copied from whatever table it has, so
`/devmode`'s copy keeps its slot 0x14 and the other way round); BeginScene
itself is unchanged (70.37%, as before). A minimised window still draws
nothing. Everything else already runs while inactive in retail: the message
loop polls (`PeekMessage`, slot 0x24 TRUE), `AdvanceGameFrame` moves and
updates every object and only `GameManager::RenderFrame`'s drawing depends
on BeginScene (its `UpdateComponents` runs either way), so menu timers, the
attract countdown, loading and races go on. The loading screen and movie
frames use the same dispatch slot. Nothing handles `WM_ACTIVATE`/
`WM_ACTIVATEAPP` (`GameWindowProc`, `FilterApplicationWindowMessage`). Input
is foreground-only: keyboard and mice are `DISCL_FOREGROUND |
DISCL_NONEXCLUSIVE`, joysticks `DISCL_FOREGROUND | DISCL_EXCLUSIVE`, so an
inactive copy reads no keys (the keyboard state is cleared when reading
fails; the mouse keeps its last state), which is what side-by-side test
copies want; the option does not change that. Whether an inactive copy
is heard depends on DirectSound focus flags, not checked (the source
names no `DSBCAPS_GLOBALFOCUS`; the flags may be written as numbers).

Black `/demo` copies in the parallel runner (2026-12-02, static reading
only): nothing on the demo's path depends on the window being active except
BeginScene. The 1 s `/demo` countdown (`CountDownControllerAttractMode`)
runs in the object updates; `AdvanceControllerAttractMode` sets mode 8, the
loading screen draws through the same BeginScene slot, and in the race mode 8
only turns on the camera director's cinematics (`SetCinematicsEnabled`,
also used by replays) and skips the input poll. A windowed `/demo 0` that is
the active window draws (tester, 2026-12-02), so the demo's cameras work
windowed. So an inactive demo copy should be running its race undrawn, and
`/renderinactive` should show it. Not explained statically: that a demo
copy stayed black even after being activated. Things to check: whether it
really became the active window (`GetActiveWindow` is per thread; another
process's `SetForegroundWindow` may only flash the taskbar button), and
whether the race copies, which did show pictures, were active when shot.
One way the demo could fail to start: `SecondaryManager::Update` resets the
idle timer to 45 s on every frame a menu input slot is active
(`HasActiveSlot`); `/demo` clamps it back to 1 s, but a slot active on
every frame would keep it from ever reaching 0. While inactive the keyboard
reads as empty; the mouse keeps its last state (`MouseInputDevice::ReadState`
does not clear it when reading fails). Unlikely, but a demo copy still on
the main menu at 65 s would point there.

Developer tools (roadmap step 2, drafted but not yet run; user guide in
`docs/modding-tools.md`, status in `docs/wip/dev-tools.md`). Six fork
options switch them on; without them nothing differs from retail:

- `/devmode` (`controllerstartupscene.cpp`): from the first main menu on,
  the application uses a copy of its dispatch table whose development-mode
  slot (+0x14, retail `0x00403910` = return 0) is `ApplicationTruePolicy`.
  Every `IsDevelopmentMode()` check then takes the original editor build's
  path: terrains rebuilt from `HeightMap.tga` (shipped tracks then stop
  with "NumTexLayers < 1"), AI quad and spline editor models, kill-zone
  debug shapes, and cars without wheels, no lap timers.
- `/editorview` (`render/debug/editorview.cpp`, fork-only unit): only the
  viewing part of development mode, for retail tracks. The AI quad and
  spline editor models are built (their gates in `InitializeAIQuad`,
  `RemoveAIQuad`, the `SplineObject` constructor/destructor call
  `ShouldBuildEditorModels` instead of `IsDevelopmentMode`), and kill
  zones and checkpoint links are drawn. Everything else stays retail
  (terrain, wheels, lap timers, kill zones still reset cars). Splines with
  fewer than 2 control points get no model instead of the fatal "Not
  enough control points". Missing `AI.tga`/`Arrow.tga` (and `.MIP`) give
  texture -1 (`CreateEditorModelTexture`), an untextured model.
- `/showkillzones`, `/showcheckpoints` (same unit): only the kill zone
  shapes or only the checkpoint links (`g_checkPointDebugDraw` 0x0067a068,
  which nothing in retail sets; `CheckPointSupervisor::DrawDebug` now
  accepts these options as well as development mode).

The visualisation model (`g_vizModel` 0x006844d4) is never created by
retail. With `/devmode` or any of the three options above, the fork creates
it on the first rendered frame (`PrepareDebugVisualisationFrame`, called
from `GameManager::RenderFrame` after `UpdateComponents`): one draw packet
with a 16384-vertex buffer (format 0xd) and a 16384-triangle index buffer,
untextured, unlit and not culled (packet flags 0x20 and 0x40, as the
shooting stars), alpha-blended material (mode 1). `DrawDebugVisualisation`
draws it with an identity world transform for every camera that draws the
world, after its last lookup-table flush; retail's `VizFinishFrame` empties
it after the frame is presented. Outside development mode kill zones carry
flag 4 (never updated), so `AddKillZoneShapes` (killspheresupervisor.cpp)
adds them once per frame from the object list.
- `/generateocclusion` (`terrainocclusion.cpp`): every terrain that loads
  regenerates and overwrites its "Occlusion Data".
- `/profiler` (`profiler.cpp`): the on-screen time bars, read once on the
  first `GetProfilerConfiguration` call so a range is never ended after
  the bars were switched on half-way through it.

The terrain builder also runs without any option when a terrain directory
has no `TerrData.tdf` (retail behaviour).

Code only a human race reaches, all drafted (STUB with bodies) but never run:
the racer's controller hand-over and input (`0x00409fc0`, `0x00448fc0`,
`0x0044a4f0`), the race HUD attached to the player (`0x00433050`,
`0x0042f490`, the `racehud.cpp` updates), the car's follow camera
(`0x00449750` through LegoCar slot +0x44) with cinematics off, the pause
detector (`0x0040b4e0`) and pause controller, and the end of race (states
4, 6, 8; results menu 0x29; `FinishSecondaryRace` `0x0040e8e0`). No
unfinished-function guard sits on it: the golden brick and bonus vortex
guards in `LegoRacer::ProcessMessage` are story only (those objects do not
register outside Adventure), as are the Mech/Berg racer types. The credits
roll is drafted and reachable with `/credits` (above).

### Scripted keys and the keyboard bindings

`quick_test.py --keys "18:hold W 30; 25:hold A 1; 40:tap ESCAPE"` (or
`--keys-file FILE`) presses keys at given times after launch: `tap KEY [s]`,
`hold KEY s`, `press KEY`, `release KEY`, steps separated by `;` or new lines
(`tools/fork/keyscript.py`, tested by `tests/test_keyscript.py`). It brings the
game window to the front and sends hardware scan codes with SendInput
(`KEYEVENTF_SCANCODE`, extended flag for the arrow keys), which DirectInput
sees. Keys still held at the end are released.

The race reads player 1's keys from the first saved control set
(`GameControllerPairGroups` at settings +0xb4, bound to the input controller
by `ConfigureControllerInputBindings` `0x0040ad60` and handed to the racer by
`GiveControllerToRacer` `0x00409fc0`). A fresh profile
(`InitializeControllerBindingProfile` `0x0040a000`, keyboard set 0) is:

| Action (bit) | Fresh default | This PC's saved set | Player 2 (fresh = this PC's) | Used for |
| --- | --- | --- | --- | --- |
| steer left / right | LEFT / RIGHT | A / D | NUMPAD4 / NUMPAD6 (0x4b / 0x4d) | axis 0 |
| 0 | UP | W | NUMPAD8 (0x48) | accelerate (LegoCar pedal, bit 0) |
| 1 | SPACE | S | NUMPAD5 (0x4c) | brake (Options > Controls: BRAKE) |
| 2 | DOWN | X | NUMPAD2 (0x50) | reverse (pedal, bit 2; Controls: REVERSE) |
| 3 | 1 | SPACE | INSERT (0xd2) | FIRE WEAPON (LegoNormalRacer, pressed bit 3) |
| 4 | 2 | LSHIFT | HOME (0xc7) | BRICK BOOST: power / turbo (raw input bit 0x1000) |
| 5, 6 | 3, 4 | E, Q | PGUP, DELETE (0xc9, 0xd3) | TALK (E is the Adventure talk key), LOOK BEHIND (the slizer reads bit 6) |
| 7, 8 | 5, 6 | UP, DOWN | END, PGDN (0xcf, 0xd1) | NEXT / PREV TARGET: weapon targeting (bloodhound pressed 0x80 / 0x100) |
| 9 | ESCAPE (always) | ESCAPE | ESCAPE | pause (PauseDetectorUpdate, pressed 0x200) |

Player 2's set is the second record (`GameSave` +0x160, 0xac bytes after
player 1's at +0xb4; `InitializeControllerBindingProfile` `0x0040a000`
with index 1). On this PC it is still the fresh default, decoded from the
file without changing it (2026-12-02). Key scripts can send the numpad keys
by scan code, e.g. `tap 0x48`. The names come from Options > Controls >
Player 1 (helper-92 in the tester's notes, 2026-12-02: A, D, W, S, X, SPACE,
LEFT SHIFT, E, Q, UP CURSOR, DOWN CURSOR, all labelled right after round 14).

The saved set comes from `Documents\Games\LEGO Racers 2\Saved Games\GameSave`;
on this PC it is a WASD layout, so scripts must use W/A/D/SPACE here. F10 saves a
photo to `Documents\Games\LEGO Racers 2\Photos`.

`/autodrive` (fork scaffolding in `LegoRacer::Update`, `legoracer.cpp`): while
the human player presses nothing, the racer drives with its own AI object's
control word (every racer gets a cCarAIObject in its setup). Any key takes over.
It lets a scripted test finish a race.

`/autowin` (fork test option, same function, 2026-12-03): the computer racers
get no controls, so they stay on the grid and a racer driven by `/autodrive`
wins. Used for Adventure tests that must win story and boss races (the
autodriver alone lost the Dino boss race, 2nd, even with cheat 13).

Driven on Xalax (2026-11-29): the car accelerates and steers, weapons are
picked up and fired (held, armed, fired: weapon state 2, 3, 5), ESC opens the
pause menu, and the race ends with the results screen, then the End of Race
menu (Play Again restarts; Quit returns to the main menu). Bug fixed on the
way: `0x00679fe0` is `g_globalPauseController.m_paused` (the controller is at
`0x00679f88`, flag at +0x58), not a separate variable. The rebuild had a
stand-in that was always 0, so the pause menu could never resume or quit.

The real menu path (no `/race`) also runs end to end. The keys are RETURN
(1 Player), DOWN and RETURN (Arcade), then RETURN through world, track,
laps, name, racer, car and "happy with your choices". After the race come the
results, End of Race and Quit, which returns to the main menu. Two fixes made
it work:
- The world, track and reward menus read the settings' unlock record
  (settings +0x220, the game controller's `m_selection`), not the story
  session's.
- `IsStoreRecord` (inside `0x0044cd00`) tests for a trailing "store" on a head
  name. Without the fix no head model was loaded and Choose Racer crashed.
On this PC's save, Arcade offers Sandy Bay, Dino Island, Mars and Arctic.
Xalax is locked by the save, not by a bug.

### Parallel regression

```powershell
.venv\Scripts\python.exe tools\fork\parallel_regression.py            # 29 cases, 4 at once
.venv\Scripts\python.exe tools\fork\parallel_regression.py --list     # cases and full command lines only
.venv\Scripts\python.exe tools\fork\parallel_regression.py --jobs 2 --only demo --cases-file my-cases.txt
```

`tools/fork/parallel_regression.py` runs the regression used since
2026-11-29 (`/race 0 /track 1-4` and `/race 1-4 /track 1-5`, all with
`/autodrive`, then `/demo 0-4`; 65 s each) with `--jobs` copies of the rebuild
at once (default 4). `--cases-file` adds cases, one `name | game arguments`
(or just the arguments) per line; `--no-default` drops the standard 29;
`--only TEXT` keeps matching names. It writes `report.txt` and `report.json`
in the output folder (default `%TEMP%\lr2-parallel\<date-time>`; per case:
outcome, detail, time, picture changing, screenshots, named guard/crash stack,
capture method, warnings), prints the report, and exits 1 when any case
failed (2 when it refused to start).

How each copy runs (as quick_test.py, through Explorer from the installation
folder, attached as a debugger):

- `/renderinactive` (fork option, see above): every copy keeps drawing
  while it is not the active window. Without it only the one active copy
  (usually the last one started) draws; the others keep running but their
  windows show whatever was last presented, often black, so their shots
  look frozen or blank. A case may not pass it itself.
- `/allowmultiple` (fork option, `gameentry.cpp`): the mutex is named after
  the process id. So is the input poll mutex (retail
  "ATDControlInterfacePollMutex", created at `0x004b9500` and opened before
  every poll at `0x004b94c0`): `forktesthooks.cpp` redirects the
  executable's CreateMutexA/OpenMutexA imports and renames only that mutex
  (both imports or neither), so the retail-matching callers are unchanged.
  With one name for all copies a copy's poll found the mutex held by another
  copy's poll and was skipped. The test log says `event=pollmutex`. Retail's `/windowed /width W /height H /windowx X /windowy Y`
  (`rendererinitialize.cpp`, `nativewindow.cpp`) give a 4:3 window tiled
  inside the primary monitor's work area (EnumDisplayMonitors; 4 copies:
  2 x 2, 640 x 480 at most, 424 x 318 when the primary is 1024 x 768; too
  many copies overlap rather than leave the work area). The game reads
  `windowx 0` as "let Windows choose", so tiles start at 1. The runner moves
  a window that is elsewhere (position only, `SWP_ASYNCWINDOWPOS`). The work
  area, monitors and tiles are in the report; a window not wholly on a
  monitor is a warning, and so is a change of the monitors during the run.
  The copies still share one other named object: the input poll mutex
  `ATDControlInterfacePollMutex` (`inputcontrollerpolling.cpp`). A poll that
  finds it taken by another copy is skipped (the next one catches up), but
  at start-up it let the main thread be the clock's first reader, which
  crashed about one start in 100 with an integer divide by zero until
  round 23's fork fix in `GetSystemClock` (`docs/wip/matching.md`).
- Its own TMP/TEMP folder (`<out>\<case>\temp`). Every log the fork writes
  (`lr2-unfinished.log`, `lr2-network.log`, `lr2-editorview.log`,
  `lr2-foyer.log`) is found with `GetTempPath`, which reads TMP/TEMP, so they
  are per copy without a game change; quick_test's `--isolate` uses the same.
- Outcomes as quick_test: `guard`, `crash` (access violation in the game's
  code, or any second-chance one), `dialog` (error box), `exit` (the game ended
  by itself: a failure here, a race or demo should not), `ok` (ran the full
  65 s), `no-window` (no game window `--window-timeout`, default 45 s, after
  the launch: stuck in start-up; the copy is killed), plus
  `no-start`/`no-attach`/`aborted`/`not-run`. A case also fails if its
  picture never changed between shots (`--allow-frozen` accepts that).
  `no-window` means no window was ever found: a copy closes its window as
  it exits, and in the first full hooked run (2026-12-03) race-0-track-4
  was reported `no-window` at 65.6 s although its test log showed the whole
  race and `event=exit reason=exitafter` (the window went 0.1 s before the
  exit-process event; the old check only asked "no window now, 45 s past
  the launch"). With the hooks, a copy that ended itself at `/exitafter`
  (exit code 0 and the log's exit line) is `ok` even when the runner was
  already stopping it as `no-window` or `stalled`; the runner's own
  TerminateProcess leaves code 1, so a killed copy never passes that way.
  TerminateProcess on a copy that is already ending answers "access
  denied" (error 5); that is logged as normal, not as a failure.
  (`window_missing`, `exit_outcome`, `settled_outcome`; tests in
  `OutcomeDecisionTests` and `EndOfRunReplayTests`.)
- Display scaling. The runner makes itself per-monitor DPI aware
  (`SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2)`, falling back to
  `SetProcessDpiAwareness` and `SetProcessDPIAware`), so monitors, window
  rectangles and the screen are all physical pixels. The game has no DPI
  manifest: it is DPI-unaware, and Windows stretches its window by the
  monitor's scale (its `/windowx /width ...` are logical, physical / scale),
  unless its compatibility layers (`HKCU`/`HKLM ...\AppCompatFlags\Layers`,
  keyed by the exe's full path) say `HIGHDPIAWARE`, which makes it system
  aware (physical pixels). On this PC the main checkout's
  `build\msvc\LEGO Racers 2.exe` has `HIGHDPIAWARE`; a worktree's build has
  no layer. The runner reads the layer for the exe it starts, plans the
  tiles in the game's own units so that the scaled windows fit
  (`plan_layout`), prints and reports the DPIs and the scale ("display
  scaling" line, `layout.dpi` in `report.json`), measures every window's
  client area and warns when its scale differs from the plan; `--game-scale`
  overrides the prediction.
- Screenshots, as quick_test does them. A copy draws nothing while it is
  not the active window: `DisplayRenderer::BeginScene` (`0x004dd130`)
  returns FALSE unless `GetActiveWindow()` is the game's window (outside
  development mode). quick_test calls `SetForegroundWindow`, so its pictures
  show the race; the runner did not, and on 2026-12-02 (2 copies, 30 s)
  every screen-area copy was black, `PrintWindow` too, and the window-DC
  copy (black, 640 x 480, with a white line along the client area's right
  and bottom edges) was accepted because those lines lit 1.6% of the blank
  check's samples: "window DC x3", picture "unknown". Now, one copy at a
  time (a lock; a shot waits at most 10 s for its turn, and
  `--capture-timeout` counts from its turn), the runner raises the copy
  (`SetWindowPos` `SWP_ASYNCWINDOWPOS | SWP_NOACTIVATE`) and makes it the
  foreground window (`SetForegroundWindow`, which does not wait for the
  copy; Windows allows it because the foreground process is a copy being
  debugged, or the runner's console was in front), waits up to 1 s for it
  to be active and 0.5 s for it to draw, and copies the screen under its
  client area (BitBlt `SRCCOPY | CAPTUREBLT` from the screen DC, physical
  pixels); a blank one is taken again 0.5 s later. Only when that is
  impossible (another window still covers the client area: "screen area
  (covered by ...)") or blank are `PrintWindow` (`PW_CLIENTONLY |
  PW_RENDERFULLCONTENT`) and a copy from the window's DC tried, at the
  client size in the game's units, and kept only when they show at least
  16 colours. Blank (`is_blank`) looks at the client area only, less a 2%
  margin and without up to four straight bright one-colour rows or columns
  (frame and border lines): fewer than 1% of 64 x 64 samples brighter than
  24, or one colour. When nothing gives a picture the screen-area copy is
  kept as "screen area, blank". Blank, covered and "not the active window"
  shots do not count for "picture changed"; when every shot is one of
  those the case gets a warning. Each step is in the timeline
  ("screenshot 010s: screen area: blank, again in 0.5 s", "... covered by
  ConsoleWindowClass 'cmd.exe'", "... did not become the active window").
  The copy last screenshotted stays the active window, so between shots
  only that copy draws; the others show their last frame (whether their
  game goes on while they draw nothing is not established; compare the
  shots' race positions). Checked 2026-12-02 (2 copies, 30 s, main
  checkout's build): `race-0-track-1` "screen area x3", the race at 10 s
  (start line) and 20 s (lap 1, race clock 6.87 s), picture "yes";
  `demo-0` (at 1920, 1) became the active window at each shot but stayed
  black on the screen, in `PrintWindow` and in the window DC for over 1 s
  each time ("screen area, blank x3", picture "unknown", the warning
  above). That is the game's picture, not the capture; a windowed
  `/demo 0` alone is the next thing to check. Each shot runs on its own thread; one that has
  not returned after `--capture-timeout` (5 s) is a warning ("the window is
  not answering") and the next shots of that copy are skipped until it does.
- Threads. One debugger thread per copy calls `DebugActiveProcess` itself
  (Windows delivers a process's debug events only to the attaching thread,
  and only that thread may continue them or `DebugActiveProcessStop`), runs
  that copy's event loop, records a crash with registers and the named stack,
  and never touches a window. The main thread only uses window calls that
  send nothing to the copy (`EnumWindows`, `GetWindowRect`,
  `InternalGetWindowText`) or are asynchronous (`SWP_ASYNCWINDOWPOS`,
  `ShowWindowAsync`), and ends copies with `TerminateProcess`, which works on
  a frozen copy. Every case is closed a few seconds after its 65 s whatever
  the copy does, and the whole run at `--max-minutes`. `--no-debugger`
  runs without attaching (a crash is then only an exit code of 0xC0000000 or
  above, without a stack).
- Timeline: each case folder gets `timeline.txt` (launched, process found,
  debugger attached, first window and its position, screenshots with method
  and duration, stop reason, `TerminateProcess`, debug-event counts); the same
  list is in `report.json`, and in `report.txt` for failed cases. The main
  events are printed live, with a status line every 20 s. The report is
  rewritten after every case (marked unfinished until the end), so a run
  that is killed still leaves one.
- No key is ever sent. Cases that need keys or could write files are refused
  (`/options`, `/savecontroldata`, `/generateocclusion`, `/network`,
  `/devmode`, `/foyer`, `/warp`, `/explore`; a race without `/autodrive`; a
  case without `/race`, `/demo`, `/credits` or `/bonus`), as are the options the
  runner sets itself. Saves: the GameSave file is written only by
  `SecondaryManager::UpdateSpecialMode` (`0x00428270`, Save menu); the registry
  only by the `/options` dialog and the first-start language menu; photos need
  F10. None is reachable without keys. As a check the runner compares
  `Documents\Games\LEGO Racers 2` before and after and fails the run if
  anything there changed.

Expected time: one at a time the 29 cases take about 34 minutes (65 s plus
about 5 s each); with 4 copies about 9-10 minutes if the PC keeps up. The
copies share CPU and GPU, so each runs at a lower frame rate and covers less
of its race in 65 s; use `--jobs 2` on a slow PC.

Limits: windowed, not fullscreen as the sequential runs (a mode-specific bug
shows in only one of them). The copies share the save and settings (read only
here) and the installation folder. The game opens music
(`DigitalMusicController::OpenWaveFile`) and commentary
(`CommentaryAudioStream`) files without sharing, as retail (music: shared
reading since round 24): when two copies
want the same file at once the second gets no music, or its commentary hits
`DebugBreak`, which the runner continues and reports as a warning. Launches
are one at a time, which makes it rare; `--extra-args "/nomusic"` (retail
option) removes the music half. Confirm any failure alone with quick_test.py.
Do not run a fullscreen copy (quick_test, another session) during a parallel
run: it switches the display mode (this PC's primary monitor goes from
3072 x 1728 to 1024 x 768), which moves or hides the tiled windows, and the
runner finds copies by image name while launching, so it could take that copy
for its own.

The first version (2026-12-01) hung: after 19 minutes only 3 of 29 case
folders existed, two copies sat at 0 s CPU, one ran 16 minutes past its
65 s, and no report was written. It ran the debug-event loop and the window
work on one thread. A copy is frozen while one of its debug events waits to
be continued, and `SetWindowPos` (moving a new window to its tile) waits for
the window's thread, so the runner waited on a frozen copy forever and never
continued its events, checked a time limit or wrote the report. Checked with
a suspended Tk window: `SetWindowPos` and a plain `PrintWindow` never return,
`SWP_ASYNCWINDOWPOS` returns at once, and `PrintWindow` with
`PW_RENDERFULLCONTENT` fails at once. The tile at `/windowy 844` was right for
the 3072 x 1688 work area of the time; the primary monitor later became
1024 x 768. `tests/test_parallel_regression.py` runs stand-ins
(`tests/parallel_standin.py`) created suspended, suspended once their window
is up, crashing and exiting beside a normal one, and checks that every case
ends at its limit and the report is written (about 25 s).

The second version (2026-12-02) no longer hung, but both cases of a 2-copy
test failed as "picture frozen": every screenshot (method "screen area") was
black and the game window read as (1, 1, 513, 385). Windows was at 125%
(3840 x 2160, 3072 x 1728 logical) and the runner was DPI-unaware, so it saw
the system-aware game's 640 x 480 window scaled down to 512 x 384 and its
screen copies did not show the game. Since then the runner is per-monitor
aware as above; the stand-in test (Tk windows, DPI-unaware like a game
without the layer) checks at 125% that the copy is "screen area", the
picture is 400 x 300 for a 320 x 240 window, and the measured scale is 1.25.
A fullscreen copy switches the display to 1024 x 768 at 100%, so the scale
read at the start of a run is only right if nothing fullscreen runs during it.

### In-game test hooks

Since 2026-12-03 the rebuild can test itself: fork-only command-line options
(all off by default; without them nothing differs from retail) make the game
write its own test log, save its own frames and read a key script, so a test
needs no window screenshots, no `SendInput` and no focus changes, and several
copies (key-driven ones too) run side by side in the background. User guide:
`docs/testing.md`.

| Option | What it does |
| --- | --- |
| `/testlog FILE` | One `key=value` line per second (and one per event): see the fields below. |
| `/capture DIR TIMES` | Saves the rendered frame as a 24-bit BMP (`DIR\shot-0010.00s.bmp`) at the given test times (`10,30,60`) or every N seconds (`every:5`), plus `DIR\end.bmp` at `/exitafter`. |
| `/inputscript FILE` | Plays a key script (the `tools/fork/keyscript.py` format: `5:tap RETURN; 7:hold W 20; 9:press NUMPAD8; ...`, `#` comments) into the game's own keyboard reads. |
| `/inputlive FILE` | (2026-12-03) Steps appended to FILE while the game runs are played too, their times counted from when they are read (`0:tap DOWN`, `2:tap RETURN`), so a tester can answer what the game shows. A line `shot` captures the next drawn frame as `shot-live-<seconds>.bmp` (needs `/capture`); `burst N [S]` captures the next N drawn frames, or one every S seconds (`shot-burst-<seconds>.bmp`, 2026-12-08). Read on the main thread every quarter second, whole lines only; the keyboard reads of the poll thread take the same lock. Steps are logged as `event=inputlive`. |
| `/exitafter SECONDS` | At that test time: last frame (`end.bmp`), a last state line and `event=exit reason=exitafter`, then the process ends with exit code 0 (no shutdown, nothing saved: as when a runner kills it). |
| `/autobonus [K]` | (2026-12-03) A test driver for the bonus games: while a bonus game is played (manager state 2) it presses player 1's keys (this PC's WASD set) to drive to the nearest shown pickup and on to the target, stopping there until the load is delivered; in the Sandy taxi game it drives to a waiting passenger (chosen by the whole trip), presses E, and drives to his drop-off. Real driving with the game's physics: it steers by the car's orientation, backs off when stuck, takes a detour when it makes no progress for 8 s, swerves from the chasers (a hit drops the load), gives up on a pickup after 30 s; on Arctic it delivers at three balloons (the fifth floats the car away). It taps W at "press a button", in the award menu takes option K (0 GRIP, 1 SHIELD, 2 POWER) and in the Adventure's End of Bonus Game menu CONTINUE. Every key change is logged (`event=autokey`), every manager state change too (`event=bonus-state`) with a frame saved 1.2 s later (`shot-live-*`). Not a guaranteed win: its success depends on the map (see `docs/wip/bonus-games.md`). |

"Test time" is real seconds since the process started (the WinMain adapter
starts the clock before anything else). A path that is not absolute is taken
inside the TMP/TEMP folder (`GetTempPath`), so a runner that gives each copy
its own TEMP passes `/testlog test.log /capture shots ...`. Keep the whole
command line under 256 characters: retail's option search (`0x004b49e0`)
copies the first 256 characters without a terminator when the line is longer
(retail bug); the hooks read the whole line themselves (`GetCommandLineA`), so
put them at the end.

Where the hooks sit (no retail function changes shape; `compare.py` exit 0,
2236 exact / 25 near, no score changed; `portable_check.py` clean):

- `src/core/debug/forktesthooks.cpp` (fork-only unit, no addresses) and its
  header. Startup from `bootstrap.cpp` (the WinMain adapter, which has no
  retail address).
- Frame tick in `RendererDispatchPresent` (the Present dispatch bridge,
  `rendererconstructiondispatch.cpp`): `GameManager::RenderFrame` calls it
  once per main-loop frame whether or not a scene was drawn, after EndScene,
  so the back buffer holds the finished frame. The capture copies it with
  `GetBackBuffer` + `CreateImageSurface` (same format) + `CopyRects` +
  `LockRect` (32-, 24- and 16-bit formats; a multisampled back buffer would
  fail `CopyRects` and is logged as `capture-failed`). This works windowed or
  fullscreen, active or not. A capture waits for a frame that was actually
  drawn (`RendererDispatchBeginScene` records BeginScene's result), so a shot
  due during loading or while nothing is drawn is taken with the next drawn
  frame and logged with its real time. `/capture` also turns on the
  `/renderinactive` table copy.
- Keys in `InvokeKeyboardReadState` (the keyboard device's read bridge,
  `inputruntime.cpp`): after `KeyboardInputDevice::ReadState` the scripted
  keys are ORed (0x80) into the 256-byte DirectInput state. The read runs in
  `InputControllerManager::PollInput` (multimedia timer thread and main
  thread) whether or not the window is active; an inactive copy's own read
  fails and clears the state, so it sees only the script. A press is held at
  least until one read has seen it, so a 0.15 s tap is never lost between
  polls. Player 2's keys are keyboard keys too (NUMPAD8 = 0x48 etc.). Menus
  read the same state: the 1 Player > Arcade menu path to a race ran from
  `tools/fork/keys/menu-arcade.keys` with the window in the background.
  `/warp`'s F6/F7/F8 (`GetAsyncKeyState`) also accept scripted F6/F7/F8.
  The mouse is not scripted.
- Guard marker in `UnfinishedControllerFunction` (fork code,
  `controllerdeferred.cpp`): `event=guard addr=0x...` before the dialog.
- Crash marker: an unhandled-exception filter writes `event=crash code=
  addr= access= target= stack=` (stack words pointing into the exe, as the
  guard log). Only reached without a debugger; under quick_test's debugger
  the debugger sees the crash first.
- `atexit`: `event=exit reason=process device=0|1` when the game ends by
  itself (`device=0`: it ended in start-up before it had a Direct3D device).

State line fields (absent when the object does not exist): `t` test time,
`real`, `fps` (frames drawn per second), `loops` (main-loop frames per
second), `sim` (`g_simulationScheduler.m_frame`), `simrate` (steps per
second, 30), `paused` (`g_globalPauseController.m_paused`), `gc` / `req`
(`GameController` `m_state` / `m_requestedState`; 4 = in a race), `window`
(foreground/background/minimised), `scenes=drawn/calls` (BeginScene),
`storage` (renderer buffer policy), `device` (`TestCooperativeLevel`: `ok`,
`lost`: another program holds a fullscreen display), `menu` / `menudepth`
(MenuManager +0x19c current action, +0x198 stack depth), `adventure`,
`players`, `mode`, `world`, `track` (`GameControllerSession` +0x04, +0x00 + 1,
`m_mode`, `m_selectedMode`, `m_track`), `story` (StorySession +0x1de4),
`foyer` (FoyerManager `m_state`), `race` / `racetime` (RaceManager `m_state`
and seconds in that state: 0 setup, 1 countdown, 2 race, 3 demo race, 4-8
end), for the session's first racer (player 1): `control`, `pos`, `speed`
(units per second between two lines), `lap`, `laps`, `place`, `progress`,
`checkpoint` (its `CheckPointRacer`), and `keys` (scripted keys down); `awards` (the three award levels, StorySession +0x1dfc: grip, shield, power) and `rewards` (the story's reward word with the won bonus games, bit world * 2 + game + 15); in a bonus game `bonus` (manager state), `delivered`, `carried`, `left`, `won`, `awarded`, Sandy's `taxi`/`passenger`/`marked`, and with `/autobonus` its goal.
Events: `start` (with `pid`), `inputscript` (events, bad steps), `key`,
`capture`, `capture-failed`, `guard`, `crash`, `exit`, `error`.

Measured on this PC (2026-12-03, one windowed 640 x 480 copy): a race draws
50-95 frames per second with the hooks on (the capture's own cost was not
measured separately).

#### Found with the hooks

- **Windowed copies draw nothing while another program holds a fullscreen
  display** (for example a fullscreen copy of the game): `BeginScene` fails
  because `TestCooperativeLevel` says the device is lost; the game itself
  goes on (the log shows `device=lost scenes=0/N`, the race keeps moving).
  Captures wait for the next drawn frame; runners report it as a warning.
  This explains black parallel shots taken while the tester ran fullscreen.
  Starting a windowed copy at the moment a fullscreen one switches the
  display mode sometimes ended it in start-up (exit code 0, about 1 s).
- **Options > Controls > CHOOSE BUTTONS: the key names ran past the
  panel.** `MenuInputBindingWidget::RefreshRows` (`0x00416210`) placed the
  action names at `m_positionX - [+0x54]` and the inputs at
  `+ [+0x50]`; retail uses `- [+0x50]` and `+ [+0x54]` (the two column
  centres from `UpdateBounds`, now `m_leftColumnCentre` /
  `m_rightColumnCentre`). The inputs being wider than the actions, the right
  column sat (input - action) / 2 too far right (about 19 px in a 640 x 480
  window) and "DOWN CURSOR" was cut at the panel's edge. Also,
  `GetMenuInputLabelTextWidth` (`0x004167e0`) measured the numbered
  controller buttons ("BUTTON 16") for the keyboard too; retail numbers
  them only when the widget shows a controller (`m_bindingData[1] == 3`).
  Checked 2026-12-03 with `quick_test.py --keys-file
  tools/fork/keys/menu-controls.keys --seconds 15 --shots 14` (windowed,
  in the background): "DOWN CURSOR" and the selector's right arrow now fit
  inside the panel (before the fix both were cut).
- **Two copies hang when they want the same music file.** Retail's
  `DigitalMusicController::OpenWaveFile` opens the file without sharing; the
  constructor sets `m_workerState = 1` and only a successful open clears it,
  so the next track change waits for ever in `StopAndReleasePlaybackBuffer`
  (`0x004f1bc0`, exact match, `while (m_workerState == 1) {}`). Two Sandy Bay
  `/demo 0` copies both stalled while loading the race (thread dump of the
  main thread: `StartControllerMusic` > `Reopen` > `CloseWaveFile` >
  `StopAndReleasePlaybackBuffer`). Retail runs one copy, so it never shows.
  The runners now pass retail's `/nomusic` to parallel copies (quick_test when
  another copy is running); `parallel_regression.py --music` keeps music.
  **Fixed in the fork (round 24, 2026-12-03):** the music is opened with
  `FILE_SHARE_READ`, a failed open clears the worker state
  (`FailWaveFileOpen` in `audiomusiccontroller.cpp`), and
  `RestoreDigitalMusicOutput` skips a missing file, buffer or notification
  interface. Reproduced with one copy while another process held the music
  files open: the old build hung in `Reopen` at the menu-to-race track change;
  the fixed build ran and closed normally with the files held shared (music
  opens) and exclusively (music silent). The runners still add `/nomusic`
  (their file; harmless now).
- **`/timescale` (a faster game clock) was tried and dropped.** The game is
  fixed-step: `AdvanceGameFrame` runs `NeedsSimulationStep` until the step
  counter (`m_frame`, 30 steps per second) catches up with
  `InputControllerManager::GetElapsedTime`, which reads `SystemClock`'s query
  slot; rendering then interpolates. A copy of the clock's table answering N
  times the elapsed time made the game run N times faster (90 test seconds of
  `/race 0 /autodrive` in 24 s at 4x). But results changed: two 1x runs had
  the player's car at the same place at the same race time within about 2
  steps after a lap (one drew frames, one had a lost device and drew none,
  so drawing does not matter), while at 4x the car was 38 steps (1.27 s)
  behind. Not traced; candidates: the input poll runs on a real-time
  multimedia timer (each poll then covers 4 times as many steps), and audio
  plays in real time. Not added, as the goal required unchanged results.
  Speed comes from running copies in parallel instead.

## Lessons learned

**Check the whole report, not just your function.** The linker runs with
`/opt:noref,icf`. Identical code folding means changing one function can make
another one start or stop being merged with a neighbour, so unrelated scores
move. `compare_progress.py` catches this. A function that only reaches 100%
because the linker folded it into something else (for example
`FoyerManagerInitialize`, `0x43a3c0`) is not a real match; leave it a STUB.

**Folded functions.** When the original linker merged identical bodies, the
match is recorded in `reccmp/folded-functions.csv` with a
`// FUNCTION: ... FOLDED` annotation. The check requires the body length to
equal the size in `function-sizes.csv` and the bytes to match exactly.

**The extra `xor edx, edx`.** Drafts call dispatch-table slots through a
fastcall bridge that stands in for `__thiscall`, passing `NULL` as the second
argument. The original passes nothing, so the rebuild has one extra
instruction per call. 836 drafts contain it; 97 differ *only* by it; 380
drafts have 1,024 such calls. Forwarding EDX made eight functions worse, and
leaving EDX uninitialised added stack use, so both were abandoned. The
`experimental-thiscall` branch calls the slot through a pointer to member
function instead, which VC6 compiles to a true thiscall. This is now the
project convention (see `AGENTS.md`).

**Other recurring differences**, in rough order of how often they fixed a
near match: statement order; signed vs unsigned comparisons; redundant `& 31`
masks on shift counts; addressing a global directly vs through a reference;
volatile reads; and constants at unmapped addresses (the sweep). Several
attempts made things worse and were reverted; when that happens, revert and
move on.

**Data labels.** Adding a string that has a duplicate elsewhere in the
executable can move a datacmp alias (`0x5446f8 blue_peg_tile` did). Check for
duplicates before adding.

**decomplint.** Comments must go *above* the annotation, not between it and
the function, and functions in a file must be in ascending address order.

**PS2 names are hints.** The map is graded high/medium/low. High means a
shared constant or string, or a well-confirmed vtable slot, ties the two
functions together; low is call-graph voting only. Use the names to understand
code, and check behaviour against the PC binary before renaming anything.

## Open directions

Roughly from smallest to largest:

- LAN network play (2026-12-02) is a cut feature of the PC release: the
  DirectPlay service is never initialised (nothing calls slot +0x00,
  `0x004b1550`), the network object's `m_state` never becomes 7 so the
  2 PLAYER menu never offers its network entry, and the handler for the
  game's own messages is not in the executable. Eleven network guards
  remain (`0x004940c0`-`0x00494b20`, `0x00494de0`-`0x00494e60`); none is
  reachable. Inventory, message formats and how a port could re-enable it:
  `docs/wip/network.md`.
- Remaining near matches and drafts within a few instructions of exact.
- About 500 dynamic initializers generated from header constants, plus about
  60 others.
- Converting the remaining old-style dispatch calls to `DecompThiscall`.
- New Game progress (2026-11-28): `StorySession` (`game/session/storysession.cpp`)
  covers the adventure reset and start (`0x00410a30`, `0x004110e0`,
  `0x00411110`, `0x00411670`), and `game/controller/gamecontrollercameras.cpp`
  creates the in-game cameras (`0x00408a10`, `0x004092d0`: one full-screen
  view, or two split views plus a full-screen one). Both camera functions run
  but are unreviewed STUBs (43% and 66%).
- In-game managers (2026-11-28): `game/controller/gamecontrollermanagers.cpp`
  holds `CreateInGameManagers` (`0x00408bf0`, 42%, unreviewed STUB). It
  creates the effects manager (`scene/effects/effectsmanager.cpp`), weapons
  manager (`game/weapons/weaponsmanager.cpp`), the brick pool the menu already
  uses, the bonus game manager and the collision sound manager
  (`audio/sources/collisionsfxmanager.cpp`, complete apart from its
  constructor's type-word helper). The effects and weapons managers are shells:
  constructor, destructor and a dispatch table whose unrecovered slots are
  guards. The game now stops at `0x00470ce0`, PS2
  `EffectsManager::InitialiseObject` (624 bytes), which allocates thirteen
  effect systems; the range `0x0046fb00`-`0x0047b400` holds 237 function
  entries of which 28 exist here. After it come `0x0048fea0` (weapons setup,
  calls `WeaponsManager::CreateAllWeaponsForThisGame` at `0x00490290`) and
  `0x00496760` (`BonusGameManager::InitialiseObject`, 1,712 bytes).
- Effects setup (2026-11-28): `EffectsManager::Initialize` (`0x00470ce0`,
  73%, unreviewed STUB) and the systems it allocates are in
  `scene/effects/effectsystems.cpp`. Recovered and run: smoke and sparkle
  setup (texture loads), the three skid mark systems (constructor, quad
  record, reset and `EffectSkidmarks::Initialise` at `0x0047a3f0`, which
  builds a vertex and index buffer through the renderer), the dust puff
  setup, and `Renderer::LoadMaterial` (`0x004be050`,
  `render/resources/renderermaterialloading.cpp`). Every other slot of the
  five-slot effect tables is one shared guard that reports `0x00532a3c`.
  Also recovered and run: the geyser objects (constructor and
  `GeyserObject::Initialise`, four textures), the firework objects
  (constructor and `FireWork::Initialise`, which registers five sounds and
  loads the ember texture), the flare system (`0x00476f30`, `0x004770d0`,
  three textures), the flame trail system (constructor,
  `EffectFlameTrails::Initialise` at `0x00475ce0` and `Reset`), and the
  explosion manager (`scene/effects/effectexplosions.cpp`:
  `ExplosionManager::Initialise` at `0x00473250`, its seven element pools, the
  flash overlay sprite, fifteen ring textures and 32 boulder model objects
  with their "Lava Fire" sound). The effects manager setup now runs to
  completion and the game stops at `0x0048fea0`, the weapons manager setup
  (calls `WeaponsManager::CreateAllWeaponsForThisGame` at `0x00490290`).
- Effects per-frame layer (2026-11-28): the effects manager's remove, update
  and draw (`0x00470f50`, `0x00471080`, `0x00471100`), the geyser and firework
  group helpers (free, shutdown, update, draw) and the explosion manager's
  update, draw and shutdown (`0x00473bf0`, `0x00473c60`, `0x00473c80`,
  `0x00473ec0`) are recovered; eleven of them are exact. None has been run:
  the game stops at the weapons setup before the first frame. In the effect
  tables slot +0x04 is update, +0x08 draw and +0x10 shutdown.
  `EffectsManager::Remove` is a reviewed near match (98%): the one difference
  is the extra `xor edx, edx` before the call to the shared empty function,
  which the rebuild reaches through a bridge.
- Effect draw path: a system's draw slot (+0x08) only queues it on the
  renderer's first sorted draw list (`DisplayRenderer` +0x7c, list slot 0,
  kind 4, with a sort key); the list later calls the system's slot +0x0c with
  one argument, which does the drawing. Recovered so far: every system's draw
  slot except the explosion elements', the skid mark update and render
  (`0x0047a920`), the flare update and the explosion flash update.
- Particle systems (smoke, sparkles, dust puffs) are complete as far as their
  tables go: setup, update, draw, render and shutdown. Their records belong
  to the particle pool (`FoyerSceneCirclePool`, PS2 ParticleManager);
  `EffectParticle` in `effectsystems.h` names the fields the effect code
  touches. The dust puff step (`0x004708c0`) uses the record's +0x4c word as
  an update counter where smoke and sparkles use it as a float timer.
  `EffectRandomVectors` holds a shared wind (current at +0x00, previous at
  +0x0c) that the smoke update applies to every particle.
- Effect slots still guarded (2026-11-28): flame trail render
  (`0x00476220`, 1,184 bytes); geyser update (`0x00477830`), +0x0c
  (`0x00477f50`) and shutdown (`0x004777a0`); firework update (`0x00474e70`)
  and +0x0c (`0x00475900`); burst update (`0x004714d0`), draw (`0x004715d0`)
  and +0x0c (`0x004716e0`); quad set update (`0x00471bc0`) and draw
  (`0x00471c30`); boulder update (`0x004721b0`), draw (`0x00472490`) and
  +0x0c (`0x004724d0`); flash draw (`0x00472ff0`); the boulder model object's
  three slots; and the 0x684-byte effect's update (`0x0046fb50`). Smoke,
  sparkles, dust puffs, skid marks and flares have every table slot
  recovered, and the flame trails lack only the render. The routines other
  code calls to start an effect (add smoke, add a skid mark, start an
  explosion and so on) are not table slots and none is recovered here.
  (2026-11-29: every explosion element slot listed here is now drafted, and
  so are the explosion spawners; see "Weapon explosions" below.)
- Weapons manager (2026-11-28): `game/weapons/weaponsmanager.cpp` has the
  setup (`0x0048fea0`), remove (`0x0048ff30`),
  `CreateAllWeaponsForThisGame` (`0x00490290`) and the two embedded
  renderers: `WeaponPickupBandRenderer` (+0x220, setup `0x00490830`, update
  `0x00490e50`) and the bonus pickup renderer (+0x2f8, setup `0x00491220`,
  update `0x004914b0`). Both renderers build their meshes at run time; the
  sphere comes from the renderer routine at `0x004be8d0`
  (`render/resources/rendererspherepacket.cpp`). All of this runs. The game
  now stops at `0x00486b90`, the constructor of the first weapon class.
- Weapon classes (2026-11-28): `game/weapons/weaponclasses.cpp` has the base
  weapon constructor (`0x004813c0`) and the nine class constructors; all 42
  weapon objects are created at run time. Their tables are generated:
  `tools/fork/gen_weapon_tables.py` reads each class's 26-slot object table
  and 20-slot physical-state table from the original and writes
  `weapontables.cpp`, which builds them at start-up as the foyer model
  tables plus per-slot overrides (103 guards, each reporting the retail
  address of the missing function). To replace a guard, add the recovered
  function to `RECOVERED` in the script and regenerate. The game now stops
  at `0x00486c60`, slot +0x10 (setup) of the first weapon class.
- Weapon templates and first two classes (2026-11-28): the five template
  initialisers are recovered in `weaponsmanager.cpp` (all five are
  `FoyerModelRenderTemplate`s named "Weapon slizer"). `weaponclasses.cpp`
  has the shared weapon behaviour (setup `0x00481410`, collision sleep,
  timed update, fire `0x004814b0`, stop `0x00481500`), the Nemesis setup
  (`0x00486c60`, PS2 `WeaponNemesis::InitialiseObject`) and the shockwave
  setup (`0x00489b60`) with its ring part (`0x0048a7a0`, `0x0048ab80`).
  Both run. The thunder ball setup (`0x0048e570`, PS2
  `WeaponThunderBall::InitialiseObject`, in `weaponthunderball.cpp`) and the
  default path of its sphere vertex routine (`0x0048f850`) are recovered and
  run too; that routine's other path (from `0x0048fa92`) is a guard. The
  game now stops at `0x00483b20`, the corkscrew setup.
  The manager's active-weapon list is at +0x19c (count) and +0x1a0 (sixteen
  weapon/owner pairs).
- Weapons setup complete (2026-11-28): every weapon class's setup (+0x10)
  is recovered and runs: Nemesis (`0x00486c60`), shockwave (`0x00489b60`),
  thunder ball (`0x0048e570`), corkscrew (`0x00483b20`), slizer
  (`0x0048b8d0`), bloodhound (`0x004819f0`), stealth (`0x0048dbf0`), oil
  slick (`0x004889f0`) and ice spikes (`0x00485d40`). Files:
  `weaponclasses.cpp` (shared behaviour, Nemesis, shockwave, bloodhound,
  stealth, oil slick, ice spikes), `weaponthunderball.cpp`,
  `weaponcorkscrew.cpp` (with the scene spinner and the disk sensor),
  `weaponslizer.cpp`. The corkscrew needed the collision beam routine
  `0x004d8460` and its bounds helpers (`physics/collision/collisionshapes.cpp`);
  the shape set's +0x04 object (bounds through `0x004faf20`/`0x004faf40`) is a
  guard there. The weapons manager setup now finishes and
  `CreateInGameManagers` moves on to the bonus game manager, `0x00496760`
  (PS2 `BonusGameManager::InitialiseObject`, 1,712 bytes), where the game
  stops.
- Bonus game manager (2026-11-28): `game/modes/bonusgamemanager.cpp` has
  `CreateBonusGameManager` (`0x00496760`, picks one of five world classes),
  the base constructor (`0x00496700`), its template (`0x004966a0`), the five
  world constructors and the shared setup (`0x00496860`: a centred score text
  record and the BONUS_SCORE, BONUS_GUARD and TIMER_WARN sounds; state +0xf8
  becomes 8). Their tables come from the same generator, which now also
  handles plain GameObject classes (`gen_weapon_tables.py`, entries with no
  physical-state table). With this, `CreateInGameManagers` runs to the end.
  `BuildControllerModeTemplate` (`0x00408910`, PS2 `GameManager::GetWorldName`)
  then builds the saved world path (`Game Data\Saved Worlds\<world>.wrl`).
- The world object is recovered: `LegoWorld` (`src/game/world/legoworld.cpp`,
  constructor `0x0049ae10`, setup `0x0049ae80`, removal `0x0049b120`). Its
  setup reads the saved world file, keeps its records (dropping AI quads, and
  records flagged `0x0c000000` unless the renderer's +0x4d0 value is above
  one) and creates only one object directly: the record named
  `ceLayerManager`, class `cLayerManager` (`src/game/world/layermanager.cpp`,
  constructor `0x004e6540`). The layer manager only holds ten layer paths and
  names and has no setup of its own. The world's base class (table
  `0x00534b18`, setup `0x004e63b0`, PS2 `World::InitialiseObject`) reads a
  simpler layer file and is not used on this path.
- Object classes are created by name through `GameObjectFactoryRegistry`:
  retail registers 76 classes from static initializers (each calls
  `0x004bd200` with the class name); the rebuild registers only
  `cSurfaceManager` and `cLayerManager` so far. Retail's binary search has an
  unsigned bound, so with a short list a name sorting before every entry reads
  past the array and crashes instead of reporting an unknown class; the
  rebuild keeps that.
- Bug fixed: `BuildControllerModeTemplate` had single backslashes in its
  format string, so the path lost them and the world file never opened.
- With the world loaded, the idle demo finishes loading and runs the
  per-frame update for the first time.
- The guard reporting `0x00532a3c` was the shared stand-in for unrecovered
  effect slots, not the abstract table itself: the particle pool updates
  every registered system through slot +0x04, and the geysers register
  themselves. Recovered the geyser update (`0x00477830`, a rest / rise /
  erupt / die-down cycle over 128 droplets, returning 0 when the geyser has
  no records) and its shutdown (`0x004777a0`); the draw-list slot
  `0x00477f50` is still guarded. The dust puff adder `0x00470ad0` is now
  shared with the geysers.
- The weapons manager's update (`0x0048ff80`) only updates its two pickup
  renderers. With it, the first frame's update completes.
- Race setup chain (`src/game/race/racemanager.cpp`): the race manager
  (`0x0040b9c0`, table `0x0052f740`) creates "Start of Race Manager" (PS2
  StartOfRace, `0x00410340`, table `0x0052f964`), which creates "Start Lights
  Manager" (`0x0040f320`, table `0x0052f8ac`, a second base at +0x5c with
  table `0x0052f900`), which creates its point light "Start Light Source"
  (table `0x0052f914`; `GamePointLight::UpdateRendererLight`, `0x004bee30`).
  Setups, removals and destruction are recovered; the per-frame updates
  (`0x0040bb20` race, a thirteen-state machine; `0x004104a0` countdown;
  `0x0040fdd0` lights), the lights' draw and removal, and the five listener
  slots are guarded.
- World layers: `LoadWorldLayer` (`0x0049b190`) adds a named layer ("Static",
  then the mode's: "Race", "Battle", ...) and creates, by class name, every
  kept record whose template layer (flags bits 5..12) is in the layer's
  256-bit mask from the layer manager; `InitializeWorldObjects`
  (`0x0049b340`) sorts the objects by type and runs their setups layer by
  layer while moving the loading bar. The layer manager's ten "paths" were
  these masks. The foyer code's `ControllerSceneStack` view
  (controllerfoyerlifecycle.cpp) is the same world object.
- Sky box (`src/game/world/skybox.cpp`, class "cSkyBox", type 2, table
  `0x00536dd8`): construction, destruction, setup (`0x004e8fc0`, inside the
  `0x004e8f80` entry: scales the model so its largest coordinate is 3932.16,
  then loads the cube texture named after the first "_RT/_LF/_DN/_UP/_BK/_FR"
  face texture) and removal. `DisplayRenderer::SetSkyBoxTextures`
  (`0x004c1540`) records the six face textures that the renderer's existing
  sky code reads. Setup has not run yet in the rebuild.
- Class lookup flaw (retail too): `GameObjectFactoryRegistry::Find`
  (`0x004bd150`) searches with unsigned bounds, so a name that sorts before
  every registered class wraps the upper bound and reads far outside the
  table. Retail registers all 76 classes and never hits it. In the rebuild,
  any unregistered class sorting before the lowest registered name
  ("cLayerManager") crashes in `GameObjectFactoryEntry::GetClassName` instead
  of showing "Unknown object class name". Read such a crash as "next class
  missing".
- The Xalax race track (the idle demo's track) asks for 36 classes and 318
  objects. Count per class, from a one-off logging build: cAISection 62,
  cGeneralStatic 52, cCinematicCamera 28, cGeneralMobile 21, cSpline 19,
  cWeaponPickup 18, cSpinner 14, cSplineLinker 14, cThrusterMobile 14,
  cKillBox 8, cRaceStartPos 8, cCheckPoint 6, cFoyerStartPos 5, cKillSphere 5,
  cSpotLightLinker 5, cModelAndSpotLight 4, cThePits 4, Sound 4, cGoldenBrick 3,
  cMapMarker 3, cBonusVortex 2, cDirectionalLight 2, cFlareCircle 2,
  cScriptTrigger 2, cSteamPoint 2, and one each of cAISupervisor,
  cAmbientLight, cCheckPointSupervisor, cLayerManager, cLegoTerrain,
  cLightning, cPointLight, cSkyBox, cSurfaceManager, cWaterSheet,
  cWorldProperties. Seven are registered (layer manager, race start position,
  sky box, surface manager; the three reverb classes are not used here).
- AI route data (`src/game/ai/aisupervisor.cpp`): "cAISupervisor" (type 8,
  0x90c bytes, table `0x00535e14`) and "cAISection" (type 9, 0x1c8 bytes,
  table `0x00535d6c`). Both only load data; neither has its own update. A
  section's setup finds its supervisor by name on its layer and stores itself
  at the supervisor's slot for its index (`0x004b60c0`). The supervisor's
  `0x004b60d0` (creates AI objects for cars) and `0x004b61b0` / `0x004b61f0`
  are not recovered yet. cAIQuad (`0x004b57f0`) is registered in retail but
  not used by Xalax or Sandy Bay.
- The AI supervisor's factory table uses the shared "returns 3" body at
  `0x004ba110`. Its rebuild twin `GetSecondaryRenderOwnerCategory` and
  `GetFileStorageMode` (`0x0049ada0`) fold into one body, and the report keeps
  only one of the two names. Any change in who references them flips which
  name survives; marking `GetFileStorageMode` as `FOLDED` cost
  `FileManager::FileManager` its exact match (its call target lost the name).
  The table therefore points at `GetFileStorageMode`, with the
  secondary-render-owner routine left static, as before.
- Track scenery: "cGeneralStatic" and "cMergedGeneralStatic" share one
  factory (`0x004a3e60`, tables `0x0053533c` / `0x0053534c`) that builds the
  existing car-display model object (`0x004a3cd0`) with type 9, so the plain
  scenery reuses that code.
- The idle demo picks its track at random: Xalax and Sandy Bay have both
  appeared.
- Water surface (`src/scene/effects/watersheet.cpp`, "cWaterSheet", type 9,
  0x3a8 bytes, table `0x005370f4`): a grid of cells (height, speed) that wraps
  at its edges. Columns and rows are saved as exponents (2^(n+3), rows + 1),
  moved one step by the renderer's texture quality (`+0x4d0`: 3 or less
  smaller, above 9 larger). The update (`0x004f78b0`) pulls each cell's speed
  toward its four neighbours, damps it, and moves all heights by speed less
  the mean; a ripple (`0x004f7690`) pushes a 3 x 3 patch down near one edge
  every `m_rippleInterval` frames. Setup builds strip index buffers for four
  detail levels (`0x004bdf80`), the vertex buffer and draw packet, the
  textures (an optional cube texture for reflections), then runs the update
  once per simulation frame for one second. Draw (`0x004f8050`) picks the
  detail level by camera distance in radii and draws now or queues on the
  sorted list (translucent material); `0x004f81d0` renders. The factory's
  record converter (`0x004f82c0`, editor path) is a guard. Everything is a
  behavioural draft (20-87%); none of it has been seen on screen yet.
- `IsPointWithinGameObjectView` (`0x004aa730`) is no longer static.
- Moving scenery: "cGeneralMobile" (factory `0x004bd040`, table
  `0x00536304`) builds the existing physical foyer model object
  (`0x004bce10`, 0x180 bytes) with type 9.
- Track lights (`src/scene/lighting/gamelightobjects.cpp`): cAmbientLight,
  cDirectionalLight and cPointLight reuse the menu ambient and directional
  light tables and the start light table (`0x00530584`, `0x00530534`,
  `0x0052f914`); cSpotLight has table `0x00537364`, setup `0x004ffd60` and
  `GameSpotLight::UpdateRendererLight` (`0x004befe0`). The ambient light
  factory's record converter (`0x005001a0`, editor path) is a guard.
  cModelAndSpotLight and cSpotLightLinker are not done.
- Track ground, stage one (`src/scene/terrain/terrainobject.cpp`,
  "cLegoTerrain" over "cTerrain2", 0x4af0 bytes, tables `0x005319c0` and
  `0x00531970` at +0x58): construction, the cached-data check and reader
  ("TerrData.tdf": header, height points per tile and detail level, edge
  data, tiles, texture order, offsets turned into pointers), the setup's
  shipped path (renderable binding whose update calls
  `DisplayRenderer::DrawTerrain`, material, draw packet, rock and layer
  textures), tile bounds (`0x004cb470`) and the renderer's terrain list
  (`0x004be5b0`, exact). Guards: the reader's last step `CreateMip4Accels`
  (`0x004c9fa0`), collision (`0x004f4d30` via `0x004b98b0`), occlusion data
  (`0x004d2cb0`, 2 KB) and the rest of setup, the editor height-map path,
  the height query (`0x004cb6d0`), shutdown (`0x004c8fe0`) and destruction
  (`0x004c9210`). The ground is created during loading but its setup has not
  run yet: objects are all created before any is set up.
- The car display's five transform routines (`0x00403940`-`0x00403960`,
  `0x004a63b0`, `0x004a63f0`) are no longer static; the ground's transform
  table uses them.
- `UpdateControllerStartupScene` (`0x00406b30`, an unfinished draft) dropped
  from 41% to 15% with no change to its file: the compiler laid out its
  switch differently. Another build-to-build flip.
- "Sound" (`src/audio/sources/worldsound.cpp`, factory `0x004ff930`, table
  `0x00537320`) creates no object: the record after the GameObjectTemplate is
  an AudioSourceTemplate handed to the audio service's add-source slot with
  no owner, and the factory returns 1, which `LoadWorldLayer` skips.
- "cWorldProperties" (`0x004a7190`, appended to
  physicallifecycletransforms.cpp) is a plain object whose construction sets
  the physics time step from its record (+0x34).
- Kill zones (appended to `killspheresupervisor.cpp`): "cKillSphere"
  (0x70 bytes, table `0x00535ea8`) and "cKillBox" (0x84, table
  `0x00535f0c`) register with the "KillSphereSupervisor" the game controller
  creates (`AddSphere` / `AddBox` / `RemoveSphere` / `RemoveBox`,
  `0x004b5510`-`0x004b5590`, all exact). "cKillSphereSupervisor" is also
  registered. Their per-frame slots draw debug shapes only in development
  mode (guards there).
- Bug fixed in earlier work: `CarDisplayLifecycleSetPosition` /
  `SetRotation` (`0x004a63b0` / `0x004a63f0`) call the owner's child
  transform only when the owner has a model binding (`+0x48`), as retail
  does. Without the check the Xalax ground crashed in its constructor. The
  fix was checked on Sandy Bay only (the demo picks its track at random).
- Waterfall, stage one (`src/scene/effects/waterfall.cpp`, "cWaterFall",
  0x4dc bytes, table `0x005368fc`, PS2 WaterFall): construction, setup
  (smoke and droplet textures, the named model and edge objects), shutdown,
  `FreeParticles` (`0x004ce640`, exact) and the update's outline. Guards:
  `FindWaterfallEdges` (`0x004ce7a0`, 2 KB, called by setup), the model
  update and particle routines (`0x004cef80`-`0x004cfb80`) and the draw
  slots (`0x004cfc00`, `0x004cfcf0`).
- Approach for big track classes: register them with construction and
  setup outlines and leave the heavy internals as guards. All objects are
  created before any is set up, so the guards only stop the game once every
  class on the track is registered; then they come up one at a time.
- "cPatch" (factory `0x004c2f80`, table `0x005365c0`) is the car-display
  model object with type 9 again, without the keep flag.
- "cMiniFig" (`src/game/character/minifigobject.cpp`, `0x0043c470`): fills a
  shared CharacterVisualTemplate (retail `0x0056cc30`, mode 6) with the head,
  torso and legs of one of 55 named characters (table `0x00541f10`) and
  builds a CharacterVisual at the record's position and orientation. The
  table first had only 23 names; a Mars minifigure past the end crashed in
  `FindHeadModel` (the 56th word is the next global). Mars now loads past it.
- "cSpline" (`src/game/world/splineobject.cpp`, type 7, 0x17c bytes, table
  `0x005369e8`): the object behind the existing `SplinePath` math. Built
  from the record's control points (0x20 bytes each from +0x44), a
  `SplineBasis` and the total length; setup copies the points again. The
  development-mode control point diamonds are guards.
- The Xalax ground constructor now runs without crashing (the transform
  child check fix, confirmed).
- "cFoyerStartPos" (`src/frontend/foyer/foyerstartposition.cpp`, type 9,
  0x78 bytes, table `0x00530dac`): the race start position plus a slot
  number; setup and shutdown put it in and take it out of the foyer
  manager's `m_sceneObjects` (FoyerManager helpers `0x0043a440` /
  `0x0043a460`). `0x0055447c` is `g_gameController.m_foyerManager`.
- "cWheel" (`src/physics/dynamics/wheelobject.cpp`, type 9, 0x294 bytes,
  tables `0x00536864` / lifecycle `0x00536814` / constraint `0x00536810`):
  the character-head model base with a contact constraint at 0x18c (only the
  0x68-byte base part of CachedConstraint fits there). Construction, setup,
  the parent and contact callbacks and destruction (`0x0044b360`) are
  drafted; moving the wheel (`0x004ccc40`) and its forces (`0x004ccb10`) are
  guards, so they will stop the first race that has wheels.
- "cSplineLinker": the existing GameTemplateInstance; its create and record
  routines were already drafted, only the registration (`0x0067bb20`, table
  `0x00536b10`) was missing. They are `__stdcall`, which takes the same
  stack arguments as the factory's thiscall slots.
- "cSpinner": the corkscrew's SceneSpinner. Its update (`0x004d7680`, was a
  guard) is now recovered: it turns the parent by the step rotation, slides
  it between 0 and the record limit, and gives an active body the matching
  spin and slide velocities. Registration `0x0067bb40`.
- "cScriptTrigger" (`src/scene/scripts/scripttrigger.cpp`, type 0xb, 0x188
  bytes, table `0x00533260`): a foyer button-prompt sphere with two scripts.
  Construction, setup (loads both scripts) and shutdown are drafted; the
  update, Activate (`0x0047ec70`) and the prompt drawing (`0x0047ed20`)
  were guards; drafted 2026-11-30 (see the SPARKY entry below).
- The rest of the Xalax track types (2026-11-29), drafted from the
  disassembly:
  - `src/game/world/trackpickups.cpp`: "cGoldenBrick", "cBonusVortex",
    "cWeaponPickup", plus the story-manager and weapons-manager helpers they
    call (`0x004111b0`, `0x00411230`, `0x004112b0`, `0x004900a0`,
    `0x004911e0`). A drawn weapon pickup still reaches the pickup band
    renderer slot `0x00491040`, which is a guard. "HIT A PICKUP" has no
    receiver yet, so pickups are never taken.
  - `src/game/world/checkpoints.cpp`: "cCheckPoint", "cCheckPointSupervisor"
    (with the lap timer manager and timers it creates), "cMapMarker",
    "cThePits". Only the supervisor's debug draw (`0x004bc860`) is a guard.
    Laps only count once the race manager adds racers (`0x004bc5a0`, called
    from `0x00448e14`) and runs its update (`0x0040bb20`, still a guard).
    Factory slot +0x08 (`0x004ba110`) uses GetFileStorageMode: identical
    bytes, and pointing at the other copy makes the linker fold away
    `0x0049ada0`'s symbol.
  - `src/scene/scripts/foyersceneaudiotarget.cpp`: "cCinematicCamera" is the
    existing FoyerSceneAudioTarget; only the registration was missing.
  - `src/scene/objects/thrustermobile.cpp` ("cThrusterMobile", plus
    EffectFlares add `0x00477170`) and `src/scene/effects/steampoint.cpp`
    ("cSteamPoint").
  - `src/scene/effects/lightning.cpp` ("cLightning"),
    `src/scene/effects/flarecircle.cpp` ("cFlareCircle", plus EffectFlares
    remove `0x00477350`), `src/scene/lighting/spotlightobjects.cpp`
    ("cModelAndSpotLight", "cSpotLightLinker"). The plain spot light's table
    gained its 21st slot (`0x004ffd40`, set direction), which the linker
    calls.
- Sandy Bay (demo scene 0) asks for 37 classes; beyond Xalax's it needs
  "cFireWork" (4), "cSunFlare" (1) and "cSea" (1). Counted with a one-off
  logging build. The demo scenes are 0 Sandy Bay ... 4 Xalax
  (`controllerstartupscene.cpp`, `m_demoIndex`).
- Sandy Bay classes: `src/scene/effects/fireworks.cpp` ("cFireWork": no
  object, it places one of the effects manager's fireworks and returns 1),
  `sunflare.cpp` ("cSunFlare", type 0xd00) and `sea.cpp` ("cSea", type 9,
  with the grid builder CreateRequiredGrids `0x004fed90`, which runs at load).
  The firework update and render slots are still guards, reached only when
  fireworks are switched on.
- Terrain (2026-11-29): the shipped-data path of setup now runs through.
  CreateMip4Accels (`0x004c9fa0`) reads the distant-view vertices that end
  TerrData.tdf (256 regions of `(columns/128+1)*(rows/128+1)` vertices,
  0x20 bytes each: position, normal, uv) and builds the strip index buffer.
  The collision shell (`0x004f4d30` and the collision resource routines it
  needs), shutdown (`0x004c8fe0`) and the destructor (`0x004c9210`) are
  recovered. Transform slot +0x0c (`0x004cb6d0`) is a surface-material
  lookup (blends the layer records by each point's 4-bit weights), not a
  height query. Still guarded: the occlusion data constructor
  (`0x004d2cb0`, ~2 KB plus several 1 KB helpers; the renderer's terrain pass
  reads it, so it cannot stay NULL), its destructor (`0x004d34d0`) and the
  editor path.
- cModelAndSpotLight's shutdown (`0x005000c0`) is byte-identical to
  CarDisplayModelRemove and uses it, for the same linker-fold reason.
- Terrain occlusion (`src/scene/terrain/terrainocclusion.cpp`,
  `TerrainOcclusion`, 0x1b4 bytes): constructor `0x004d2cb0` loads
  "Occlusion Data" (version 3: width and depth in cells, `w*d+1` visibility
  maps of 2 bits per cell per level, then 0x20-byte nodes per level) and
  builds its draw packet; destructor `0x004d34d0`. Only the editor's
  generator (`0x004d4a50`) is a guard. BuildTerrainCellCorners (`0x004d5cd0`)
  had wrong corners (max Z where min X belongs); fixed against retail.
- Weapon pickups: the pickup band and bonus pickup renderers (`0x00491040`,
  `0x00491650`) and the weapons manager's message handler (`0x0048ffb0`:
  "PLAYER WANTS / DEMANDS / FIRES WEAPON") with the random-weapon tables are
  recovered. Pickups are still never taken: the car forwards "HIT A PICKUP"
  (`0x004439f0`) to the racer (`0x0044a280`), and neither is recovered.
- Race manager update (`0x0040bb20`, all 13 states) and its callees are
  recovered (`src/game/race/racemanager.cpp`, `racesupport.cpp`); it stops
  and starts the lap timers and restarts the checkpoint supervisor. Still
  guarded: story result recording
  (`0x00411b10`) and four start-light listener slots (the credits roll,
  `0x0040c460`, is drafted since 2026-12-02; see `docs/wip/credits.md`). Adding racers to the
  supervisor (`0x00448e14`) sits inside LegoRacer::InitialiseObject
  (`0x00448980`), not recovered.
- Race code (2026-11-29), drafted in parallel and integrated:
  start lights and countdown (`racemanager.cpp`), the race HUD
  (`src/game/race/racehud.cpp`, manager `0x00432e40` and per-screen HUD
  `0x0042dfa0`), LegoRacer (`legoracer.cpp`, CreateARacer `0x004487b0`,
  0x1f4 bytes), LegoNormalRacer (`legonormalracer.cpp`, 0x208), LegoCar and
  the car brick and shell managers (`legocar.cpp`, `carbrickmanager.cpp`),
  the cCar base and car wheels with suspension (`carbase.cpp`,
  `carwheel.cpp`; WheelObject's move and forces are no longer guards), skid
  marks (`skideffects.cpp`), the AI supervisor's route routines and the
  computer driver "cCarAIObject" (`src/game/ai/caraiobject.cpp`; it writes
  the racer control word at AI object +0x5c). "cCamera" is registered; the
  race camera itself comes from CreateControllerCamera.
- Fixes found at runtime: BodypartManager::FindHeadModel compares human
  heads with the bare name ("%s head" is only for aliens and ramas);
  SortObjectsByParent's forward search was miscompiled (now a pointer walk);
  UpdateGameTemplateInstancePath must pass the target's m_isActive argument
  (`ret 4`). GameObjectBaseInitialize was byte-identical to
  FoyerManagerInitialize (`0x0043a3c0`), which the base tables now use.
- Race now renders and runs (2026-11-29): the cars sit on the grid, start
  and race around Xalax, and the scene draws (track, stadium, gantry, cars).
  Root causes: GameObject::IsVisible's inverted far cull and wrong frustum
  test; sphere collision lacked the triangle-tree and terrain-mesh branch
  (cars fell through the track); grid candidates truncated instead of
  rounding; SetGameObjectLookAt's LookAt arguments swapped; the camera
  director's default action record copied one word off and its default
  scene target missing; the two sorted draw lists' insert/flush swapped.
- Cars draw while racing (2026-11-29): IsPointWithinGameObjectView
  (`0x004aa730`, now an exact match) read the plane normals 0x34 bytes early
  and stopped at the wrong end, so moving cars were culled by whatever bytes
  lay there (they flickered). The black boxes were the stencil shadow
  overlay: DrawStencilOverlay (`0x004e00d0`) used INVSRCCOLOR where retail
  uses INVSRCALPHA. RefreshControllerTaskRecord (`0x0045c160`) read its zoom
  curve from an absolute retail address; it now has the table
  (`g_controllerTaskZoomCurves`) and retail's type-8 branch.
- Edge culling (2026-11-29): UpdateGameObjectRenderGeometry (`0x004ba3b0`)
  built the left/right view planes from half the vertical field of view and
  the top/bottom planes from half the horizontal one (retail is the other way
  round), so on a wide screen objects near the left and right edges were
  culled while still visible. Also against retail: TestGameObjectRegion
  (`0x004d40a0`) truncated the cell instead of rounding (fistp) and read every
  level from the level-0 record grid; UpdateTerrainRegionVisibility
  (`0x004d3a60`) used record +0x0c for the cell's centre Y (retail +0x04);
  RebuildTerrainRegionVisibility (`0x004d46a0`) moved the region's plane
  points by the unrotated camera offset.
- Loop and box collision (2026-11-29): wheel +0x23c holds the movement-step
  counter `g_gameMovementSequence` (`0x00549bb8`, starts at 0x40000000, which
  the disassembler prints as "float 2"); the drafts compared it with a fixed
  2.0f, so after the first frame every wheel kept its start-line ground and
  cars drove through the Xalax loop. Now `m_contactSequence` is compared with
  the counter (wheel and car wheel contact/force routines); cars go round the
  loop (material kind 100 sets the racer's sticking flag 4).
  TestCollisionGeometryAgainstBox (`0x004f9d50`) has its tree and terrain
  branch with the box-triangle routines (`0x00509a90`, `0x0050c390`-
  `0x0050d770`, `0x004faea0`, `0x004fb240`, `0x004fb380`); a car body hitting
  a wall has not been confirmed on screen.
- Weapons (2026-11-29): every race weapon slot is drafted (base, Corkscrew
  and its DiskSensor, Bloodhound, Nemesis, Shockwave, Stealth, ThunderBall,
  Slizer, Oilslick, Icespikes) in `src/game/weapons/weapon*.cpp`, and
  `gen_weapon_tables.py` maps them; only the bonus-game managers keep guards.
  Explosion visuals were skipped here at first; see "Weapon explosions" below.
  The terrain draw (`DrawTerrain` 0x004ea690) now binds its own texture
  layers; before, Xalax's floor showed the sky texture.
- Next stop (2026-11-29): the attract race runs about 80 s, then on the way
  back to the menu the game stops at `0x004091e0` (ResetControllerSelection
  -> DestroyControllerTaskManager -> texture release). Also open: the TV
  cameras often frame the blue ramp; the road strip looks very bright
  (unconfirmed against retail). Names sorting before "cAISection" would
  still crash in the lookup instead.
- TV cameras (2026-11-29, not yet run): the cinematic director
  (`controllerfoyertaskmanager.cpp`, `controllertasktargetselection.cpp`,
  state typed in `frontend/foyer/controllertaskstate.h`) was checked against
  retail. Fixed: shots sorted lowest priority first (retail: highest first);
  SelectControllerTaskAction passed the frame time where retail passes the
  viewport index, so no racer got priority 8, and it accepted a shot with no
  camera at all; FindControllerTaskCandidateTarget predicted the car's
  position from body +0x30 instead of its velocity (+0xc0); the random shot
  length used the wrong stream's multiplier; the viewport count was 2 for any
  non-zero mode (retail: only mode 1). Camera placement: the bumper view
  (`0x0045d920`) had the up and forward axes swapped; the cine_track spline
  shot (`0x0045d280`) passed a distance as a fraction (camera parked at the
  spline's end) and eased the wrong way; `0x0045d160` moved the look point
  instead of the camera. `0x0045c6b0` initialised the shot one word early.
- Car shadow volumes (2026-11-29): checked line by line against retail and
  found no behavioural difference in GenerateModelShadowData (`0x004c5bb0`:
  read, weld, duplicate faces, edges, retry, coplanar edges, normals, output),
  ConfigureModelShadow, RenderInitializedResource (`0x004c6980`),
  FlushDeferredDrawResources, DrawStencilVolumes, DrawStencilOverlay,
  ApplyTextureOperation 3/4, the quad index buffer (0,1,2 1,3,2), the
  quaternion matrices (`0x004a4d30`, `0x004ddf30`), the quad buffer lock
  (DISCARD) and the per-model light direction (SelectLights `0x004bf150`,
  reset each frame by UpdateGameObjectModelBinding `0x004a9bd0`). Retail's
  volumes are uncapped z-pass volumes extruded a fixed 50 units along the
  light, with no height, upside-down or distance limit (only the blob shadow
  `0x004c6fe0` fades with tilt and height). Stretched shadows on the Xalax
  loop and flicker when the camera is inside a volume are retail behaviour.
- Adventure start (2026-11-30, drafted, not yet run): menu result 2 opens the
  character builder (secondary manager state 6), then the car builder (state
  7), then `FinishSecondarySessionSelection` sets session mode 7 and the
  controller loads the foyer (state 3, `PrepareFoyerControllerScene`,
  "Foyer" or "Explore" layer). Drafted: the builders' scrolling picker
  (`frontend/preview/selectiongrid.h`, `selectiongridmenu.cpp`, PS2
  cScrollingMenu), the character builder (`secondarycharacterselector.cpp`),
  the car builder's ready-made-car path (`secondarycarselector.cpp`) and the
  builders' NPC help line (`ShowNpcHelpText` `0x0045faf0`). Building a car
  from bricks stops at the brick builder guards (`0x00401490`-`0x004033c0`).
  Character builder rows: 0 face, 1 hat, 2 torso, 3 legs, 4 tick/cross; the
  finished figure is written to session player record +0x324 and to the
  settings' saved figure (+0x7f6c). Car builder rows: 0 top choices, 1
  ready-made cars, 2 brick categories, 3 chassis, 4-8 bricks, 9 tick/cross,
  10 keep in garage, 11 garage slots.
  Run in game (2026-11-30, keys from the main menu at 14 s: RETURN, RETURN
  (Adventure), RETURN (New Game), RETURN (name), then RIGHT+RETURN for each of
  the four builder rows, RETURN on the tick; car builder: RETURN past the
  help, RIGHT to the garage icon, RETURN, RIGHT twice, RETURN, RETURN): both
  builders work, and "Loading Sandy Bay" follows. Fixed on the way:
  `g_foyerSceneParserToken` is 0x5c bytes (a "$global" path in
  `scripts\sandy island\doctor.txt` overran the old 24 and overwrote the
  parser's end pointer), and object references go through a CharBuffer24 like
  retail. The Sandy Bay foyer load then crashed in
  `PrepareFoyerSceneTaskSourceAction` (`0x004805d0`): a cinematic block in
  `scripts\sandy island\intro1.txt` aims a camera at "SPARKY" and got -1.
- SPARKY (2026-11-30, static fix, not yet run): there is no world object of
  that name. `$setactor SPARKY CB_IDLE` makes scene actor 1 with type 1
  (table `0x00547ea8`: PLAYER 0, SPARKY 1, ...), and
  `InitializeFoyerSceneEventState` (`0x0047c090`, PS2 ScriptActor::Initialise)
  gives every actor with a non-zero type its character from the foyer asset
  cache (`AcquireFoyerAsset` `0x0047b610`, PS2 ActorFactory::NewActor; type 1
  builds the "sparky" minifig). `$shot OBJECT_STATIC SPARKY` stores the actor
  index (1). The rebuild's `FoyerSceneEventPrefix` had a stray last word
  (0x98 bytes, actors are 0x94 apart), so `FindFoyerSceneEventIndex` only
  ever matched actor 0: PLAYER resolved, SPARKY gave -1. Same stride bug in
  `ResetFoyerSceneSelection`'s view (0x80). Both now have size asserts.
  Fixed with it, from the disassembly: the cinematic block's record
  (`$zoom` value into word 4, `$length` 7, start marker 8, defaults from
  `0x00480440`, end position falls back to the start), `$setsound`
  (`0x0047d8e0`; the global block skipped it and ended at its `$end`, losing
  the rest of the block), the input state layout (+0xa4 is the sound,
  +0xa0 "looped"), "CB_IDLE" read as "IDLE_LOOP" in `$setactor`/`$animation`,
  `$expression` marking non-player actors ready, `$carposition` keeping the
  rotation's first column, and `AttachFoyerSceneEventTarget` copying the
  offset by value.
- cScriptTrigger's update (`0x0047eab0`), Activate (`0x0047ec70`) and prompt
  drawing (`0x0047ed20`) are drafted, with `GetFoyerSceneTriggerObject`
  (`0x004801e0`), `StorySession::PlayStoryContinuationScript` (`0x004119b0`)
  and `NotifyFoyerStorySceneStarted` (`0x0043afb0`). The trigger update was
  the next guard once the intro cutscene ends and the foyer is free to roam.
- Run after merging (2026-11-30, Adventure key path, 160 s and 260 s): no crash,
  no guard, no error box. "Loading Sandy Bay" appears at about 90 s, but the
  foyer never settles: the game alternates between the Loading screen and a
  few seconds of the foyer world (the player's car sitting out on the sea,
  island and distant land visible; once a camera inside some geometry) for
  the whole run. No Sparky cutscene, subtitles or NPC prompt were seen. Not
  traced yet; next step is to log what restarts the foyer load (story session
  / foyer manager state changes) during one cycle.
- Foyer load loop fixed (2026-11-30, traced with temporary state logging):
  the game controller's foyer state (3) called `0x0043aab0` (PS2
  FoyerManager::QuitFoyer, now `QuitFoyerManager`) where retail calls
  `0x0043a3d0` (StartFoyer, now `StartFoyerManager`: manager state 0, takes
  the pending flag +0xe8 into +0xe4, fades in). The manager faded out, its
  state 8 sent the controller back to 2, and the foyer reloaded every ~1.7 s.
  Fixed after it, all from the disassembly:
  - `FoyerSceneResourceUpdate` (`0x0047f420`) was one state off: state 1
    starts the script (`ActivateFoyerSceneEvents`, state 2, fade in), 2 plays
    it, 3 is a yes/no question, 4 Sparky's menu.
  - `ActivateFoyerSceneEvents` calls `StartFoyerSceneActor` (`0x0047c280`, PS2
    ScriptActor::StartScript; new) per actor, not `SetFoyerSceneEventReady`.
    It sets the idle animation and face state 10; without it the actor
    update called `SetFaceVariant` on a NULL figure. Its podium helper
    `0x0047ca00` is drafted too.
  - `DispatchDueFoyerSceneActions` called each action's dispatch table as a
    function instead of the table's first slot. The end of a script, a
    skip and a "no" answer call `CompleteFoyerSceneTransition` (`0x0047fb70`,
    PS2 EventList::DeActivate), not `ResetFoyerSceneSelection`.
  - Action 8's update is `StartFoyerSceneQuestion` (`0x00480060`, opens the
    yes/no choice, scene state 3); action inits 2 and 3 lost the actor
    pointer (+0x10) and 7 lost the offset's z.
  - `IsFoyerSceneRunning` (`0x004801c0`, was IsFoyerSceneTransitionComplete)
    returns 1 while a scene runs; the foyer manager's state 2 had the test
    inverted and left before the intro finished.
  - `IsAudioSourcePlaying` (`0x004b0290`, was ValidateAudioSource) is fatal
    only when the status query fails; it returns the playing bit. The
    rebuild raised "Invalid Parameter" whenever a subtitle's speech played.
  Run (Adventure key path, then W/A/D from 150 s): "Loading Sandy Bay", the
  Sparky intro with subtitles (about 75-105 s), then free roaming in Sandy
  Bay: the car drives, leaves the road and smashes brick piles, the HUD
  arrow points to the next goal. No crash or guard to 195 s. Not reached yet:
  an NPC prompt or challenge, entering a race from the foyer (needs a key
  script that drives to a hot spot), Sparky's menu and the yes/no question.
- `/warp` (2026-12-02, fork test option in `frontend/foyer/foyerdebugwarp.cpp`): in the
  Adventure foyer F8 puts the car next to the HUD arrow's goal (FoyerManager +0xd0/+0xdc)
  and a position/story log goes to `%TEMP%\lr2-foyer.log`. With it, Sparky's second scene
  (intro2, story 1 -> 2) ran from the trigger button. Status: `docs/wip/adventure.md`.
- Checked in game (2026-12-02, afternoon): audio, with temporary logging (removed again):
  the digital music opens `V:\install\game data\music\menu.1`, `sandybay.1`, `sandybay.2`
  and starts with Play returning DS_OK, switching between menu and race music; stereo
  `SetPan` values range about -2700..+5600 during a race, so sounds pan left and right.
  `/profiler` draws its time bars; `/editorview` draws the AI quads, spline ribbons and
  checkpoint rods (its log: 221 AI quads kept, 32 objects with a model, 8 kill zones).
  Battle: 2 PLAYER > BATTLE > world > CHOOSE RACER works with the keyboard. The fork
  option `/battle W` (in `controllerstartupscene.cpp`) starts a two-player battle
  directly (session mode 3, two players, world W). Correction (2026-12-02 evening): the
  2UP name entry and player 2's racer and car screens take the menu keys (RETURN) as
  in the original (checked against it), so the whole menu path runs:
  `tools/fork/keys/battle-menu.keys` (no game args, 100 s). In the battle player 2
  drives with the numpad (NUMPAD8 accelerate, NUMPAD4/6 steer, INSERT fire) and picks
  up a weapon and a brick (helper-93 in the tester's notes).
- NPC text box (subtitles, "press a button", Sparky's help; 2026-12-02): the box was drawn
  as a solid blue block left of a bare frame. `InitializeNestedNpcTextBox` (`0x00437dc0`) put
  7 in sprite parameter word 18 (sprite +0x4c, `m_alignment`, bit 0 = centre based) instead
  of word 17 (+0x48), so the edge and middle pieces were placed by their centres; and the
  edge pieces were assigned in the wrong order (retail: sprite 4 top, 6 bottom, 7 left,
  5 right, matching texture records 40-48); and it called `SetType` (`0x004b3060`, sprite +0x44)
  where retail calls `SetList` (`0x004b3070`, draw list 5 for the box, 6 for the portrait and
  the continue mark), so the speaker's portrait was drawn under the box. Fixed all three: the
  box, portrait, name and typed text now show (helper-74). The subtitle text itself was always found
  (`FindNpcTextStringByName` works) and types out; earlier screenshots caught it empty.
- Merged drafts checked in game (2026-12-02): bonus games (`/bonus W N`, all 10 load with
  the Bonus layer, "PRESS A BUTTON TO START!", the clock runs and the car drives with the
  keyboard's W; pickups and delivery not driven yet), boss races (`/race W /track 5`: the
  Berg throws ice spikes, the Mars mech walks, Adventurers/Xalax boss cars race; 150 s each
  without a stop), credits (`/credits`: the roll scrolls over the Xalax race), a race finish
  on Sandy Bay (results screen, no firework guard), the brick builder (see
  `docs/wip/brick-builder.md`). In batch scripts run from Git Bash set
  `MSYS_NO_PATHCONV=1`, or "/race 0" reaches the game as "C:/Program Files/Git/race 0"
  (the substring search still finds "/race", so those runs happened to work).
- Adventure story race (2026-12-02): E is the talk key. The town hall scene (intro3) and the
  workman challenge run, the challenge race loads (foyer manager state 9) and, won with
  `/autodrive`, reaches `StorySession::RecordRaceResult` (`0x00411b10`, now drafted from the
  disassembly: boss win bookkeeping in +0x1e00/+0x1dfc/+0x1dec and reward flags 0x0f/0x25 in
  the unlock word GameController +0x370, otherwise the track's won bit in +0x1df4; the
  matching challenge advances the story step 3..6). Results screen shows "YOU CAME 1ST".
  `FUN_00410e90` is `SetFoyerModeProgressMapped`; `SetSecondaryTrackProgress` is no longer
  static (story session uses it).
- `tools/fork/catch_crash.py` attaches to the running game as a debugger and
  writes `%TEMP%\lr2-crash.log` (fault address, registers, stack) on the
  first access violation in the game's code; `resolve_stack.py` names it. Use
  it when the game dies without reaching a guard.
- Still guarded in weapons: every weapon class's update, draw, fire and
  remove slots (94 generated guards), the spinner's update (`0x004d7680`),
  the thunder ball vertex routine's second path, the pickup renderers'
  draw/shutdown slots and the manager's slot +0x3c
  (`0x0048ffb0`). The weapon setups are behavioural drafts: retail keeps the
  sound templates as function-local statics filled in line.
- Process note: run `tools/compare.py` and check its exit code before every
  commit and before `sync_docs.py`. Twice a commit went in first and the
  comparison then failed (a fold flip, and an annotation on an address
  missing from the inventory); `sync_docs.py` run after a failed comparison
  rewrites the tables from a partial report.
- `KillSphereSupervisorAllocationSize` was claimed at `0x0048e510`, which is
  the ThunderBall weapon table's size slot (same bytes, 0x258). The rebuild
  folds the two, so the claim is now `FOLDED` and byte-verified; whether the
  kill sphere supervisor has its own copy elsewhere in retail is not checked.
- Fold flips: `RendererZeroPair::RendererZeroPair` (`0x004abe90`) vanished
  from the report when unrelated code was added, because the linker folded it
  with an identical body in another file and kept the other symbol. It is now
  a `FOLDED` claim verified by bytes. Expect the same for any small
  relocation-free exact match; the fix is a row in
  `reccmp/folded-functions.csv`.
- What "effects" still lacks: the update, draw and shutdown slots of each
  effect system and explosion element are guards, and so are the per-frame
  updates at `0x0046fb50` and `0x0047b260`, as are the boulder object's draw slot (`0x00472d60`),
  its slot +0x34 (`0x00472e20`) and its physical-state slot +0x3c
  (`0x00473ae0`). The boulder object's two tables are built at start-up by
  copying the foyer model tables and replacing those three slots; retail has
  them as constant data and also differs in two slots that hold `0x00403900`.
- `EffectExplosions::Initialize` (26%) is a behavioural draft like
  `FireWork::Initialize`: retail keeps the boulder template, sound name and
  sound path as function-local statics (`0x00571cb8`-`0x00571e3f`, guard byte
  `0x00571cac`) and writes the seven pool set-ups in line.
- `FireWork::Initialize` is a behavioural draft, not a match attempt: retail
  keeps five paths and five sound templates as function-local statics
  (`0x00571e60`-`0x00572687`) and fills them in line; the draft uses one
  helper. More addresses missing from the inventory turned up as slot-0
  targets: `0x00470140`, `0x00474350`, `0x00475ce0`, `0x00476f70`,
  `0x004775a0`, `0x00471b80`, `0x00472110`, `0x00472d60`, `0x00472e20`,
  `0x00472e30`.
- Datacmp is now **29**: `g_collisionSfxManagerDispatch` (`0x00531120`) and
  `g_effectsManagerDispatch` (`0x00532c88`) are newly labelled dispatch tables
  and differ the way every labelled dispatch table does (the rebuild's slots
  are bridge functions).
- A dozen unfinished drafts in untouched files (for example
  `SecondaryManager::Initialize`, `DestroySecondarySelectionGrid`,
  `ParseFoyerSceneMobileBlock`) flip between two scores from build to build as
  code is added elsewhere. No verified function is affected; the cause is not
  traced.
- The idle demo reaches the same code. Left at the menu with no input for
  about 20 seconds of wall time, the rebuild starts attract mode and runs into
  the same guard, so the New Game path can be checked without key presses.
  The documented trigger is 45 simulated idle seconds; whether the rebuild's
  clock runs fast or the menu takes that long to appear is not measured.
- Function entries missing from `reccmp/function-inventory.csv`, found as
  dispatch-table targets: `0x0043ca00`, `0x0043ca10`, `0x0048fe60`,
  `0x0048fea0`, `0x0048ff30`, `0x0048ffb0`, and in the weapons part tables
  `0x00490e50`, `0x00491040`, `0x00491220`, `0x004914b0`, `0x00491650`. Code
  for them cannot carry a `FUNCTION`/`STUB` annotation until the inventory is
  refreshed from a Ghidra export (`docs/research.md`); the recovered ones are
  marked with a plain comment instead.
- `0x00401410` builds a GameObject type word (`kind << 8`) into a by-value
  argument; every retail GameObject-derived constructor calls it. The rebuild
  passes the finished constant (`0x900`), which costs each such constructor a
  few instructions. Changing `GameObject::GameObject` to take that small class
  touches 41 call sites and three pass-through wrappers.
- `0x00401020` is the compiler's vector constructor iterator. Retail calls it
  for arrays of objects with constructors (the brick pool's 512 x 4 models);
  the rebuild uses hand-written loops.
  The guards append their address to `%TEMP%\lr2-unfinished.log`;
  `tools/fork/run_game.ps1` launches the rebuild correctly and records its
  exit code; `tools/fork/disasm.py` prints a named disassembly of any original
  function; `tools/fork/sync_docs.py` rewrites the progress table and headline
  counts from the last report; `tools/fork/vtable.py` lists a dispatch table's slots with their
  recovery status; the guard also logs the stack's code addresses, which
  `tools/fork/resolve_stack.py` names from the linker map.
- About 40 placeholders on the New Game path; the PS2 map identifies 28 of
  them (for example `RaceManager::RestartRace`, `NextRace`, `QuitRace`,
  `GameManager::CreateInGameManagers`).
- A playable race. This needs testing on a real machine with the game
  installed.
- Track sweep (2026-11-29): `/race N /track T` over every world and track.
  `/track` really selects the track (state 1 of the game controller update
  overwrites `m_track` after the players are prepared). Sandy Bay has four
  tracks; worlds 1-4 have five (track 5 is the boss track). Sandy Bay's data
  still has a "Track 5" layer, which asks for "cFoyerHotSpot" (not a race).
  With cFoyerHotSpot added (2026-11-30) that layer gets further and then runs
  the game's 25 MB heap (`GetApplicationHeapReserve`) out of memory: it holds
  14 water sheets, each a 4160-vertex dynamic buffer (64 x 65 grid at detail
  10) that needs its own 256 kB vertex store, and the 33rd store's
  "Local copy of vertex buffer" allocation returns NULL, so
  `RendererVertexBuffer::CopyFromVertexData` writes through NULL while loading
  Dumper.MD2. The original does the same: driven through the menus to a Sandy
  Bay race with `/track 5`, it exits with an access violation as the race
  loads. Not a rebuild bug; the layer is unused data.
  Missing classes found and added: "cWorldSnow" (`scene/effects/worldsnow.cpp`,
  Arctic 2 and 4; its update and draw slots are cWorldRain's bodies) and
  "cShootingStars" (`scene/effects/shootingstars.cpp`, Mars 2). With them all
  24 real tracks run 70 s as a 1-player race.
- Class registration sweep (2026-11-29): the retail exe registers 76 classes
  (every `call 0x004bd200`, GameObjectFactoryEntry's constructor, in a static
  initializer; the pushed string is the name). Added: "cFoyerHotSpot"
  (`frontend/foyer/foyerhotspot.cpp`, factory `0x0043c260`; the activation
  test `0x0043c330` moved there), "cAwardDisplay"
  (`frontend/foyer/awarddisplay.cpp`, `0x00439100`), "cFlare"
  (`scene/effects/flarecircle.cpp`, `0x0043c5e0`), "cTerrain2"
  (`scene/terrain/terrainobject.cpp`, `0x004c8190`), "cGeyser"
  (`scene/effects/geyser.cpp`, `0x00477500`; also the geyser render slot
  `0x00477f50`), and "cForceSpring" / "cForceUniJoint"
  (`physics/dynamics/forcejoints.cpp`; retail's construct slot returns 0).
  Then added (drafts, compile-checked only, not run): "cBonusAIObject"
  (`game/ai/bonusaiobject.cpp`, registration `0x00454c90`, table
  `0x00531fd4`; 0x2b4 bytes sharing the start of the cCarAIObject layout:
  follows the route, chases the player for up to 20 s when within 40 units
  in front, then returns to the route); "cBonusPickup"
  (`game/modes/bonuspickup.cpp`, constructor `0x00495b10`; drawn by the
  weapons manager's BonusPickupRenderer, sends "HIT A BONUS PICKUP"; the
  bonus game manager drives it through `SetBonusPickupState` `0x00496250`;
  the end of the collected flight adds 80 yellow sparks through
  `AddSparks` `0x00473fb0` at the model's position, as retail); "cLaser" (`scene/effects/laser.cpp`, constructor `0x00478110`)
  and the waveform family it uses (`scene/effects/waveform.cpp`,
  `CreateWaveform` `0x0047ad80`). Still missing: "cAIQuad" (editor-only
  route display; LegoWorld drops its records), "cBergAIObject"
  (`0x00453430`, table `0x00531f30`, code `0x00453500`-`0x00454c80`) and
  "cMechAIObject" (`0x004598c0`, code `0x00459950`-`0x0045b060`), the boss
  AI, each about 6 kB. Bonus games themselves still stop in the bonus game
  manager: its state routines (intro `0x004972a0` onwards) are guards.
  Retail starts a bonus game from the Adventure foyer (foyer manager state
  6 sets session mode 4 and the world in m_selectedMode).
- Wheel effects (2026-11-29): a racer's rear wheels leave white speed
  streaks through the "flame trail" system (EffectsManager +0x88; carwheel's
  MoveCarWheel -> AddCharacterFootstepTrail `0x004766c0`). Its draw-list
  render (slot +0x0c, `0x00476220`) was the shared guard, so any streak would
  have stopped the game; it is now drafted (`EffectFlameTrailsRender` in
  `effectsystems.cpp`): three vertices per point, white, faded by the
  point's life (last 0.9 s, retail `0x0057268c`) and by the distance from
  either end of the chain. The rebuild never reached that guard in 70-80 s
  races, so no streak is being added either: check the add condition
  (rear wheel; car +0x218 non-zero and faster than 50 mph, or racer +0x194
  non-zero; then the mobile rotation's [1][0] above 0.25). The dust puff path
  (wheel lifecycle slot +0x10 `0x0044c630` -> `0x004403f0` -> `0x00470ad0`,
  pool update/draw, render `0x00470a00`) matches retail; it only fires when
  the racer's surface (+0xe4) has m_values.z >= 0.1 and the car moves at 10
  or more. The dust fade now rounds like retail (fistp).
- The Nemesis tornado's smoke puff is on: `AddEffectSmokePuff` (`0x004706d0`)
  forwards to the smoke add `0x00470430`.
- Weapon explosions (2026-11-29, drafted, not yet run): `EffectExplosions::Spawn`
  (`0x004741d0`) and its parts are in `effectexplosions.cpp`. By flag bit:
  1 fireball `AddFireball` `0x00473f80` -> `ExplosionSprite::Start`
  `0x004712c0` (pool 0, explosion sheet, 16 cells at 80 ms); 2 sparks
  `AddSparks` `0x00473fb0` -> `ExplosionParticleBurst::Start` `0x004718d0`
  (pool 1, snowflake texture; update/draw/render `0x004714d0`/`0x004715d0`/
  `0x004716e0`); 4 ring `AddRing` `0x00474010` -> `ExplosionRing::Start`
  `0x00471f40` (pool 2, 24 quads queued as draw kind 3; update/draw
  `0x00471bc0`/`0x00471c30`); 0x10 boulders `AddBoulders` `0x00474070`;
  0x20 flash `AddFlash` `0x00474120` -> `ExplosionFlash::Start` `0x004730e0`
  (draw `0x00472ff0`). The earlier notes had pools 0-2 shifted: pool 0 is
  the fireball sprite, pool 1 the sparks, pool 2 the ring. Bloodhound,
  Corkscrew, Shockwave, Slizer and ThunderBall now start their explosions;
  the firework update (`0x004750eb`) is the one `AddSparks` caller not yet
  recovered (the bonus pickup's, `0x00496062`, is in `bonuspickup.cpp`).
- Original vs rebuild (2026-11-29, `quick_test.py --exe retail`). Fixed:
  - The start camera: `UpdateControllerFollowCamera` fell back to looking along world -z unless the
    car's forward axis equalled the up vector. Retail uses that fallback only when they are equal.
    The player's car itself was always placed correctly on "Track N Pos 1".
  - Choose Car (`MenuCarPreviewSelector::ConfigureViewport`) and EnableCollisions came from review branches.
  - Dust puffs now show, after the effects branch.
- Resolved with `tools/fork/d3dlog` (a proxy d3d8.dll call logger; see its README):
  - **Thin dark streaks under cars on Xalax's loop: fixed.** The shared quad index buffer
    (`DisplayRenderer::Initialize` `0x004ac130`, renderer +0xc7ef0) held 0,1,2,1,3,2 for every
    quad: VC6 miscompiled the old fill loop (a `vertex` local plus indexed stores) into constants.
    Each shadow volume therefore drew only its first side quad, a long thin strip. Written like
    retail (`*indices++ = quadIndex * 4 + k`) it is correct; the stream index buffer (+0xc7efc)
    had the same fault. Flat-ground shadows now have the car's outline too. The earlier review's
    "stretched loop shadows are retail behaviour" was wrong.
  - **Flat dark-navy areas on Xalax: retail behaviour.** They are the loop/ramp model (484-vertex
    part at (115.2, 132.4, 43.7)). The original draws the same part with the same world matrix,
    render and stage states, and its captured frames show the same navy (0x16293b vs 0x162939)
    in the same kinds of TV shots (a close-up on the snow, a full-screen ramp). The old
    side-by-side compared different moments of the two demos.
- Weapon bugs from play testing (2026-11-30, not yet checked in game):
  - **Drill (Corkscrew) exploding at once, Slizer disc flying off hills: the disk sensor never
    hit the ground.** Both steer by the disk sensor, a box collision proxy turned into a beam
    (`SetCollisionProxyBeam`). Beams are tested by `TestGeometryBoxContact` (`0x004fa2b0`), which
    in the rebuild cast the ray only at collision spheres; retail also casts it at the compound
    triangle tree (`CollectCompoundBoxTriangles` + `TestIndexedCollisionTriangles`) and at the
    ground (`FillTerrainSphereTriangles` + `TestCollisionTriangleArray`). With no hit the
    corkscrew marks itself exploded on its first drilling step, and the slizer keeps its
    velocity, so it leaves the ground at a crest.
    **Checked in game (2026-11-30): not fixed yet.** With the beam tests above, all 26
    corkscrews in a 29-run sweep still exploded at 0.53 s of flight (the first drilling step),
    every time through `GetDiskSensorHit` finding no hit, never through the body's contact
    slot. The sensor's contact slot (`DiskSensorLifecycleCollide`, retail `0x0048d6c0`) is
    never called at all, so no sensor/static pair reaches the contact stage. Retail's force
    step (`0x00485520`) has the same no-hit test, so the sensor must already have a contact
    there. Next suspects: the sensor never enters the collision broad phase (its flags
    `0xffe03fff | 0x2000`, set in its initialize), or the pair is filtered before the beam test.
    **Fixed (2026-11-30): the ray/triangle test rejected every hit.** Logging the sensor through
    the pipeline showed the broad phase was fine: the sensor's link is refreshed each frame
    (filter = the owner's group), paired with the terrain and static meshes, and the beam goes
    down the box path (`TryAppendBoxContact` -> `TestGeometryBoxContact`), which filled 72
    ground triangles per test, yet never reported a hit. `IntersectRayWithCollisionTriangle`
    (`0x0050bfd0`) computed its inside-the-edge cross product as edge x offset; retail computes
    offset x edge (`0x0050c117`-`0x0050c14d`), so with the same `< -1e-7` test the rebuild
    rejected every point inside a triangle and accepted only points outside. Swapped. After it,
    sensor contacts reach `DiskSensorLifecycleCollide` and in a 5-world `/race N /autodrive`
    sweep the 10 corkscrews drilled for 1.8 to 5.0 s (one ran the full 5 s) instead of 0.53 s.
    The same function serves segment queries against triangle trees
    (`IntersectCollisionTreeSegment` `0x0050ad20`), which were equally blind. The slizer's
    sensor now also reports ground hits (seen in the log); not watched on screen over a crest.
    With the fix all 24 tracks (`/race N /track T /autodrive`) and the 5 demos ran 65 s each
    with the picture moving and no stop.
  - **Stealth car too opaque.** A faded model (binding +0xc0; a car brick copies the racer's
    stealth alpha, racer +0x70, into its +0x180) is drawn with its material forced translucent.
    The rebuild set the material's factor only when the material was already translucent;
    retail sets it to the fade (or combines the two) in all three draw paths of
    `rendererlookupdraw.cpp` (`0x004a7510`, `0x004bda20`). In game: computer racers reach
    full stealth many times per sweep (38 times in 29 runs) without stops; not yet caught on
    screen.
- Mars spline mechs (2026-11-30, after `UpdateFoyerSceneEventStateObject`'s world-up fix):
  logged once a second on Mars track 2, the mech moves 7.8 units/s along its 289.6-unit
  looping spline (wrapping at the end), the position read back equals the one set, and its
  yaw follows the path. Not yet seen on screen (it is off the racing line).
- Second static review (2026-11-30), source and the rebuild's generated code against retail:
  - **Black start lights: no difference found.** Begin(0) (`0x0040fbc0`) sets the gantry
    materials "LIGHT1".."LIGHT3" to ambient 0, diffuse 0, emissive 0.1 grey; SetLight
    (`0x00410090`) only writes the emissive colour times the flare brightness. So the lamps are
    near black before the countdown, red/green while lit, and after the 2 s green fade (state 6)
    stay pure black for the rest of the race: retail never restores them. The lights update,
    FindAuxiliaryResource, material match/copy (`0x004c05e0`, `0x004fb7f0`), the draw-packet
    material upload (`0x004dcf30`), the flare sprites (additive blend mode 4, `0x004dccc0`
    table) and the point light all match. Not yet compared on screen with the original.
    **The user means the housing, not the lamps** (2026-11-30): the plate behind the three
    lamp spheres (seen dark olive-grey before, during and after the countdown). d3dlog of
    `/race 0` at 11 s with probe (643,291): it is painted by a 12-vertex, 6-triangle box at
    world (179.08, 91.59, -5.68) (the gantry), material d 0.94 a 0.38 e 0.47, stage 0
    MODULATE (texture x diffuse), lit. It issues **no SetTexture of its own** and inherits
    tex#2608 (32x32, set by the 4-vertex quads drawn just before it at about (190, 86, -5)),
    giving 0x57603e. The lamp spheres (64 vertices, material d 0 a 0 e 0.1, tex#3469) are
    near black as designed. Untextured slots read `m_textureIndexMap[-1]`, which is
    `m_defaultTextureIndex` (+0x22cd8), so a missing SetTexture means the plate's stage 0
    was skipped (`m_unk0x00[stage] == 0xffffffff` in `ExecuteTextureStageSubrecord`) or its
    texture maps to the cached handle. Next: dump that primitive's slots from
    start_lights.MD2 (or the gantry model) and capture the original at its race start (its
    menu route reaches the grid at about 160 s; the capture at 170 s was already past it).
    **Retail behaviour, nothing to fix (2026-11-30).** Captured the original on the Sandy Bay
    grid (no ESC taps: the menu comes up by itself at about 120 s, then RETURN at 125 s, DOWN,
    RETURN and RETURN every 6 s; race at about 185 s; `at=175..250`). Its draw list there is
    the rebuild's, draw for draw: the same 4-vertex quads set tex#2618 (the original's serials
    run 10 above the rebuild's: 2608/2618, 3469/3479, ...), and the 12-vertex plate at
    (179.08, 91.59, -5.68) with material d 0.94 e 0.47 sets no texture either and draws with
    that 32x32 texture under MODULATE. Cropped side by side, the plate is the same dark olive
    in both. (The tapped-ESC menu route is unreliable: depending on when the menu appears, ESC
    moves it to EXIT, and the 1 Player menu may land on Adventure.)
  - **Shadow volumes on steep ramps: no difference found.** SelectLights (`0x004bf150`),
    UpdateGameObjectModelBinding (`0x004a9bd0`), the quaternion matrices, FlushDeferredDrawResources,
    RenderInitializedResource and DrawStencilVolumes match retail, including the rebuild's
    compiled code for the last two (no VC6 miscompile like the quad index buffer's). With the
    light running nearly parallel to a vertical wall, the 50-unit uncapped extrusion lies along
    the wall, so a car's shadow there is drawn as a long streak in retail too.
