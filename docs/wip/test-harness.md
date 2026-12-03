# In-game test harness (status)

Goal: test hooks inside the rebuild, so tests need no window capture, no
SendInput and no focus, and several copies (also key-driven ones) can run at
once in the background. User guide: `docs/testing.md`; reference:
`docs/fork-notes.md` "In-game test hooks".

Branch `worktree-agent-a88349b04473a840e`, based on work/thiscall-windows
29132dbe. Build and compare as in `docs/wip/matching.md` (worktree setup).

## Done (2026-12-03)

- Game side: `src/core/debug/forktesthooks.cpp` + header (fork-only, no
  addresses). Options `/testlog`, `/capture`, `/inputscript`, `/exitafter`.
  Hooked from the WinMain adapter (`bootstrap.cpp`), the BeginScene/Present
  dispatch bridges (`rendererconstructiondispatch.cpp`), the keyboard read
  bridge (`inputruntime.cpp`), the fork guard (`controllerdeferred.cpp`) and
  `/warp`'s F-keys (`foyerdebugwarp.cpp`).
- compare.py exit 0: 2236 exact / 25 near, no function's score changed
  (diffed against the base report). portable_check.py: clang-cl 550/553 (the
  3 DirectShow units as before), avr32 0 failures in game code.
- Tools: `tools/fork/testhooks.py` (log/BMP helpers), quick_test.py and
  parallel_regression.py use the hooks when the exe has them (`--no-hooks`
  for the old path), PID from the test log, key-script cases
  (`/inputscript FILE`), `/nomusic` for parallel copies.
  `tools/fork/keys/menu-arcade.keys`.
- Tests: `tests/test_testhooks.py`, `tests/hooked_standin.py`,
  `HookedRunnerTests` in `tests/test_parallel_regression.py`. The two older
  `ProcessHandlingTests` fail on this PC while the tester's fullscreen copy
  has the primary monitor at 1024 x 768 (DPI scale check; also fails on the
  base commit) and the queue test is timing-sensitive under load (passed 4
  of 5 runs).
- Real runs (own build, windowed, saves checked unchanged every time):
  - `/race 0 /autodrive` with captures: log, BMPs of the race, clean exit.
  - Menu path to an Arcade race from a key script with the window in the
    background from 9 s (menus 1, 2, 27-34, race).
  - quick_test hooked: race, demo, key script; `stalled`/`timeout` outcomes.
  - parallel_regression hooked: 8 cases (4 Sandy Bay tracks, 3 demos, the
    menu key case) at 4 at once, 40 s each: 1.5 min, all ok, pictures
    changing.
- Found: windowed copies draw nothing while another program holds a
  fullscreen display (device lost); two copies that open the same music file
  hang (retail `StopAndReleasePlaybackBuffer` spin) - the old "black demo
  copies" in parallel runs; `/timescale` changed race results and was removed
  (measurements in fork-notes).

## Left / ideas

- A full 29-case hooked regression with no fullscreen copy running (not run:
  the tester's fullscreen copy was up most of the time).
- Fullscreen `/capture` not run (only windowed; the code path is the same
  back-buffer copy).
- Mouse scripting, joystick scripting: not done (menus work with keys).
- A fatal error dialog (`ReportFatalError`) is not in the log (that function
  is an exact match); runners still detect the dialog window.
- The duplicate "drawn at N physical pixels" warnings in the parallel report
  come from re-measuring after each display change; harmless noise.

## How to test

```powershell
.venv\Scripts\python.exe tools\fork\quick_test.py --race 0 --game-args "/autodrive" --seconds 30
.venv\Scripts\python.exe tools\fork\quick_test.py --keys-file tools\fork\keys\menu-arcade.keys --seconds 40
.venv\Scripts\python.exe tools\fork\parallel_regression.py --only race-0 --seconds 40
.venv\Scripts\python.exe -m unittest tests.test_testhooks tests.test_parallel_regression.HookedRunnerTests
```
