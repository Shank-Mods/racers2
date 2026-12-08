# Testing the rebuilt game

How to run the rebuild for a test: one run, a key-driven run, and the full
regression. Since 2026-12-03 the rebuild has **in-game test hooks** (fork-only
options, off unless given): it writes its own test log, saves its own frames
and reads key scripts itself. The test scripts use them automatically when
the executable has them, so tests no longer need the game window in front,
screenshots of the screen or simulated key presses, and several copies can
run at once in the background. Details of the hooks: `docs/fork-notes.md`,
"In-game test hooks".

Commands below are run from the repository root on Windows, with a 64-bit
Python (the project's `.venv`). In Git Bash put `MSYS_NO_PATHCONV=1` in front
of commands that pass game options (otherwise `/autodrive` becomes a path).

## Where output goes

Run folders, shots, logs and the copies' user folders go under the **work
folder** `<work>`: `%LR2_WORK_DIR%` when set, else `E:\lr2-work` when that
folder exists (the test PC's C: drive is short of space), else `%TEMP%`
(`work_dir()` in `tools/fork/testhooks.py`). Keep it short: the user folders
(`<work>\u\u<8 hex digits>`) must stay within 64 characters.

## Before you start

- Build the game (`tools/build.py`, see `docs/fork-notes.md`).
- `reccmp-user.yml` must name the original executable: the scripts start the
  rebuild from the installation folder next to it.
- Saves and settings (`Documents\Games\LEGO Racers 2`) are never written by
  the standard tests. The parallel runner checks that and fails if they
  changed.
- `quick_test.py` and `parallel_regression.py` (with the hooks) give every
  copy its own user folder: the fork option `/savedir DIR` makes the game
  build `Games\LEGO Racers 2` (saves, `LR2.cfg`, photos) inside `DIR`
  instead of Documents, by pointing the executable's `SHGetFolderPathA`
  import at a stand-in (`core/debug/forktesthooks.cpp`; the retail-matching
  `BuildUserDataPath` is unchanged; the copy exits if the patch fails). A
  plain name is a folder under `%LR2_SAVEDIR_BASE%`, which the launch
  wrappers set to `<work>\u` (`%TEMP%\lr2u` when the work folder is TEMP; see "Where output goes") (a sandboxed tool's writes to
  `%LOCALAPPDATA%` can be redirected where the game cannot see them; without
  the variable the hook uses `%LOCALAPPDATA%\lr2u`). The folder must stay
  short (at most 64 characters): the game keeps save paths in 128-character
  buffers, and a deep folder overflowed one (a crash 2 s in with a long
  `--out`). The tools name it `u` + 8 hex digits from the run folder and
  seed its `Games\LEGO Racers 2\Saved Games` (printed by quick_test)
  with copies of the user's `GameSave` and `LR2.cfg`; `--save FILE` starts
  from another `GameSave` (an Adventure milestone from `tools/fork/saves/`),
  and whatever the run saves stays there. `--real-saves` turns this off.
  Never copy a test save over the user's own.
- A copy that runs **fullscreen** switches the display mode for the whole PC:
  every windowed copy then draws nothing until it ends (the test log says
  `device=lost`; the game itself goes on). Do not run fullscreen copies while
  a regression is running, or accept that its pictures are "unknown".

## One run: `quick_test.py`

```powershell
.venv\Scripts\python.exe tools\fork\quick_test.py --race 0 --game-args "/autodrive" --seconds 65
.venv\Scripts\python.exe tools\fork\quick_test.py --demo 4 --seconds 40 --shots 10,20,30
```

With a hooked build this starts a windowed 640 x 480 copy in the background
(`/windowed /renderinactive /allowmultiple /nomovies`), with its own TEMP
folder under `--out` (default `<work>\lr2-test\<name>-temp`), and the hooks
`/testlog test.log /capture shots <--shots> /exitafter <--seconds>`. It
stops at the first guard, crash, error dialog or exit, or when the copy ends
itself at `--seconds`. It prints:

- the outcome: `timeout` (ran the whole time: success, exit status 0),
  `guard`, `crash` (with the named stack), `dialog` (with its text), `exit`
  (the game ended by itself), `stalled` (no exit at `--seconds` + 30 s: hung,
  or stuck loading), `no-start`;
- the last state from the test log (game state, menu, race state, lap, place,
  speed, frame rate, device), the race states seen, the key events played;
- whether the picture changed between shots, and the shots as PNG files.

Expect `--seconds` plus 2-5 s. Other copies may run at the same time (a
second copy gets `/nomusic`, see below). Options:

- `--keys "5:tap RETURN; 7:hold W 10"` or `--keys-file FILE`: a key script
  (format: `tools/fork/keyscript.py`), played by the game itself.
- `--fullscreen`: the copy runs fullscreen (changes the display mode; then
  only one copy, and not during a regression). The hooks still log, capture
  and play keys.
- `--no-hooks`: the old way (window screenshots, keys sent with `SendInput`,
  the window brought to the front). Also used automatically for an
  executable without the hooks, e.g. `--exe retail`.
- `--keep`: leave the copy running. `--name`, `--out`, `--isolate DIR` as
  before.
- Disk space: each shot's BMP is deleted once its PNG is written; a passed
  run also loses its shots folder and its user folder (kept when the game
  saved into it). `--keep-files` keeps everything. `parallel_regression.py`
  likewise deletes a passed case's TEMP and user folders and keeps only the
  latest run under `<work>\lr2-parallel` (`--keep-files` there too).

## Key-driven tests

A key script is a list of `seconds:action KEY [duration]` steps (`tap`,
`hold`, `press`, `release`), separated by `;` or new lines, `#` for comments:

```text
# 1 Player > Arcade > ... > race (tools/fork/keys/menu-arcade.keys)
5:tap RETURN
7:tap DOWN
8:tap RETURN
```

Times are seconds since the game process started; with `/nomovies` the main
menu takes keys from about 3 s on. Key names: letters, digits, `F1`-`F10`,
`UP`, `DOWN`, `LEFT`, `RIGHT`, `SPACE`, `RETURN`, `ESCAPE`, `LSHIFT`,
`NUMPAD0`-`NUMPAD9`, `HOME`, `END`, `PGUP`, `PGDN`, `INSERT`, `DELETE`, or a
DirectInput code such as `0x48`. Player 2's keys are numpad keys (NUMPAD8
accelerate, NUMPAD4/6 steer, see the binding table in `docs/fork-notes.md`);
player 1's saved set on this PC is WASD. The game ORs the scripted keys into
its keyboard state on every read, so they work with the window in the
background, and a short tap is never lost between two reads. Real keys still
work when the window is in front. The mouse is not scripted.

Ready-made scripts are in `tools/fork/keys/` (Adventure ones were written
for the old SendInput timing, which measured from the launch; they still
work, as the process starts within a second of the launch).

Long Adventure tests can be driven by hand instead: start the copy with
`--game-args "/inputlive live.txt"` (and any `--shots`, so that captures are
on), then append steps to `<out>\<name>-temp\live.txt` while it runs, e.g.
`printf '0:tap DOWN\n1:tap RETURN\n' >> live.txt`; their times count from
when the game reads them (every quarter second). A line `shot` saves the next
frame as `shots\shot-live-<seconds>.bmp` (convert it with
`testhooks.bmp_to_png`); `burst N` saves the next N drawn frames and
`burst N S` one frame every S seconds, N times
(`shots\shot-burst-<seconds>.bmp`), e.g. to follow a fade. Together with the test log's state lines this
answers whatever menu or question the game shows, at its own pace.

The SDL2 build (`tools/fork/build_modern.py`) also takes real SDL
events from the environment variable `LR2_SDL_EVENTS` (the app backend
pushes them into SDL's queue, so they take a player's path rather than the
keyboard merge above): `"2:focus; 4:tap Down; 7:tap Return; 20:close"`;
`focus`, `blur`, `down`/`up`/`tap <SDL key name>`, `close`, `quit`, and with
`LR2_SDL_VIRTUAL_PADS=1` (an SDL virtual pad attached at start)
`paddown`/`padup`/`padtap <button>` and `padaxis <axis> <value>`. Start
with `focus`: the keyboard is a foreground device, and from a scripted
focus on the system's own focus changes are ignored. The variables reach
the game only when it is started directly (not through Explorer as
quick_test does); details in `docs/wip/platform-layer.md`, stage 7b.

Run one with quick_test (`--keys-file tools\fork\keys\menu-arcade.keys
--seconds 45`) or as a parallel case (next section). Watch the test log's
`menu` field (the menu shown), `gc` (4 in a race) and `story` (Adventure
step) to see how far a script got.

## The full regression: `parallel_regression.py`

```powershell
.venv\Scripts\python.exe tools\fork\parallel_regression.py                  # 29 cases, 4 at once
.venv\Scripts\python.exe tools\fork\parallel_regression.py --list           # cases and command lines only
.venv\Scripts\python.exe tools\fork\parallel_regression.py --only demo --jobs 2
.venv\Scripts\python.exe tools\fork\parallel_regression.py --cases-file my-cases.txt
```

The standard cases: the 24 real tracks (`/race W /track T /autodrive`) and
the 5 attract demos (`/demo N`), 65 s each, shots at 10, 30 and 60 s. Each
copy is windowed, tiled on the primary monitor, with its own TEMP folder
(`<out>\<case>\temp`: `test.log`, `shots\`, the guard log), `/nomusic`
(below) and, with a hooked build, the hooks. Nothing is brought to the front
and no key is sent from outside. Each case ends when its copy ends itself at
65 s; its report line gives the outcome, how far it got (race states, lap,
place, key events, test seconds), whether the picture changed, and warnings.
`report.txt` and `report.json` are in the output folder (default
`<work>\lr2-parallel\<date-time>`); exit status 0 when every case passed.

Key-driven cases: a case file line may name a key script:

```text
menu-arcade | /autodrive /inputscript tools/fork/keys/menu-arcade.keys
```

The script path is relative to where you start the runner. Such a case needs
no `/race` or `/demo`. The options that would write files (`/options`,
`/foyer`, ...) are still refused.

Outcomes: `ok`, `guard`, `crash`, `dialog`, `exit` (ended by itself before
the time: a failure), `stalled` (did not end itself 30 s after the time),
`no-window`, `no-start`; a case also fails when its picture did not change
(`--allow-frozen` accepts that). With a lost device (a fullscreen program
elsewhere) the picture is usually "unknown", which is not a failure.

`/nomusic` is added to every copy (`--music` turns that off): two copies
that want the same music file hang (the game opens it without sharing and
then waits for ever at the next track change; `docs/fork-notes.md`).

## Expected durations (this PC, 2026-12-03)

| Test | Before the hooks | With the hooks |
| --- | --- | --- |
| One race or demo, 65 s | about 70 s, window in front, one copy at a time | about 68 s, in the background, beside other runs |
| Standard regression, 29 cases one at a time | about 34 min (often 55 min with retries and focus problems) | not needed |
| Standard regression, 4 at once | 9-10 min when it worked; demo copies hung or were black | about 9 min (8 rounds of about 68 s; a sample of 8 cases at 40 s took 1.5 min, all passed) |
| Key-driven test (menus, Adventure) | only one at a time, in front, minutes to an hour | same length (keys are timed in real seconds), but in the background and several at once |

There is no fast-forward: a faster game clock changed race results, so it
was not added (`docs/fork-notes.md`). Long Adventure runs therefore take as
long as before, but no longer block the PC or each other.

## What the tester checks before switching over

1. Build this branch and run `quick_test.py --race 0 --game-args "/autodrive"
   --seconds 30`: outcome `timeout`, picture `yes`, the shots show the race.
2. Run `quick_test.py --keys-file tools\fork\keys\menu-arcade.keys --seconds 40`
   with another window in front: the log's last state shows `gc 4, race 2`.
3. Run the regression once with no fullscreen copy running and compare it with
   the last sequential results.
4. For a fullscreen check, `quick_test.py --fullscreen ...` (one copy, nothing
   else running).
