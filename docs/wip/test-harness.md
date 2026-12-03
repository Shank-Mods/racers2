# In-game test harness (work in progress)

Goal: test hooks inside the rebuild, so tests need no window capture, no
SendInput and no focus, and several copies (also key-driven ones) can run at
once in the background. User guide: `docs/testing.md`; reference:
`docs/fork-notes.md` "In-game test hooks".

Branch `worktree-agent-a88349b04473a840e` (based on work/thiscall-windows
29132dbe). Build and compare as in `docs/wip/matching.md` (worktree setup).

## Done

- `src/core/debug/forktesthooks.cpp` (fork-only unit, no retail addresses),
  header `include/core/debug/forktesthooks.h`. Hooked from:
  - `bootstrap.cpp` (WinMain adapter): reads the options, starts the test clock.
  - `RendererDispatchBeginScene` / `RendererDispatchPresent` bridges
    (`rendererconstructiondispatch.cpp`): per-frame tick (log, captures,
    /exitafter), "was a scene drawn" flag. `/capture` turns on the
    `/renderinactive` table copy.
  - `InvokeKeyboardReadState` bridge (`inputruntime.cpp`): script keys merged
    into the 256-byte DirectInput keyboard state after every read.
  - `UnfinishedControllerFunction` (fork guard, `controllerdeferred.cpp`):
    `event=guard` line.
  - `/warp`'s F6/F7/F8 (`foyerdebugwarp.cpp`) also read the script.
- compare.py: exit 0, 2236 exact / 25 near, no function's score changed.
- Real runs (windowed, own build, 2026-12-03): `/race 0 /autodrive
  /capture shots every:3 /exitafter 20` gave a log line per second (race
  state, lap, place, position, speed), 7 BMP frames of the race (also while
  another window was in front) and a clean exit at 20 s. Saves unchanged.
  A run while another program had a fullscreen D3D display drew nothing
  from that moment (BeginScene fails: device lost); the log now says
  `device=lost`.

## Left

- Validate `/inputscript` in a real run (menu path, numpad keys).
- `/timescale`: implement-and-measure done? (see below), document effect.
- quick_test.py / parallel_regression.py: use the hooks when the exe has them.
- Unit tests for tools/fork/testhooks.py and the runner changes.
- docs/fork-notes.md section, docs/testing.md.
- portable_check.py.

## How to test

```sh
python tools/fork/quick_test.py --race 0 --game-args "/autodrive"   # uses the hooks
```
