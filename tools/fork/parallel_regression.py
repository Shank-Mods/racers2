"""Run the standard automated regression with several copies of the game at once.

    python tools/fork/parallel_regression.py [--jobs 4] [--seconds 65] [--shots 10,30,60]
                                             [--cases-file FILE] [--no-default] [--only TEXT]
                                             [--extra-args ARGS] [--out DIR] [--exe rebuild|PATH]
                                             [--client-width 640] [--allow-frozen] [--list]
                                             [--window-timeout 45] [--capture-timeout 5]
                                             [--no-debugger] [--map FILE]

The default case list is the regression used since 2026-11-29: the 24 real
tracks (/race 0 /track 1-4 and /race 1-4 /track 1-5, each with /autodrive)
and the 5 attract demos (/demo 0-4), 29 cases of --seconds (65) each.
--cases-file adds cases, one per line: "name | game arguments" or just the
arguments ('#' starts a comment). --no-default runs only the file's cases;
--only TEXT keeps the cases whose name contains TEXT (repeatable).

Each copy is started as quick_test.py starts one (through Explorer, from the
installation folder) with these options added:

  /allowmultiple    the rebuild's fork option: the single-instance mutex is
                    named after the process id, so copies do not refuse
  /nomovies         the rebuild's fork option: no startup movies
  /renderinactive   the rebuild's fork option: a copy keeps drawing while
                    another window is active (retail draws nothing then;
                    only one copy is ever the active window)
  /windowed /width W /height H /windowx X /windowy Y
                    retail's own options: a window of W x H client pixels at
                    X, Y. The windows are tiled inside the primary monitor's
                    work area (4 copies: a 2 x 2 grid; when they do not fit
                    they overlap but stay inside it).

and its own TMP/TEMP folder (<out>/<case>/temp), so every lr2-*.log the
fork writes (lr2-unfinished.log, lr2-network.log, lr2-editorview.log,
lr2-foyer.log: all found through GetTempPath) is kept per copy. No game
change is needed for that.

Threads (why: the first version ran the debugger loop and the window work
on one thread; a window call such as SetWindowPos waits for the target's
thread, and a copy is frozen while one of its debug events waits to be
continued, so the runner blocked forever with every copy frozen):

- One debugger thread per copy. It attaches (DebugActiveProcess: Windows
  delivers a process's debug events only to the thread that attached), runs
  that copy's WaitForDebugEvent/ContinueDebugEvent loop, records a crash
  with registers and stack, and detaches from the same thread. It never
  touches a window. --no-debugger skips it (a crash is then only seen as an
  exit code of 0xC0000000 or above, without a stack).
- The main thread never waits on a copy: it enumerates windows (calls that
  send no message to the copy), moves windows with SWP_ASYNCWINDOWPOS and
  ShowWindowAsync, starts every screenshot on a helper thread and gives up
  on it after --capture-timeout seconds (a warning: the window is not
  answering), and ends copies with TerminateProcess, which works on a frozen
  copy.

At most --jobs copies run at once; when one ends the next case starts.
Each case stops at the first of: guard (lr2-unfinished.log written), crash
(access violation, as quick_test), dialog (an error message box), exit
(the game ended by itself, which a race or demo should not), no-window (no
game window --window-timeout seconds after the launch: the copy is stuck
in start-up), or the --seconds limit counted from the launch (outcome
"ok"). Whatever the copy does, it is closed at most a few seconds after
the limit, and the whole run stops at --max-minutes.

The window is screenshotted at the --shots times and at the end, one copy
at a time, as quick_test.py does: the copy is made the active window and
raised (a copy draws nothing while it is not the active window), and the
screen area under its client area is copied. Only when that is impossible
(the copy could not be made active, another window still covers it) or
blank are PrintWindow and the window's DC tried, and kept only when they
show a varied picture. "Blank" looks at the client area only, ignoring
frame and border lines. A blank shot does not count for "picture changed".
Each step, the method and the duration are in the timeline.

Display scaling: the runner makes itself per-monitor DPI aware, so the
monitors, window rectangles and the screen are all physical pixels. The
game has no DPI manifest; it is DPI-unaware (Windows stretches it by the
monitor's scale, and its /windowx /width ... are logical) unless its
compatibility layers say HIGHDPIAWARE (system aware: physical pixels). The
runner reads the layers for the executable's path, plans the tiles in the
game's units so that the stretched windows fit, records DPI, scale and the
measured scale of every window in the report, and warns when a window's
measured scale differs from the plan (--game-scale overrides it).

A case fails when its outcome is not "ok" or its picture did not change
between shots (--allow-frozen accepts that). DebugBreak calls seen after
the attach are reported as warnings (the game opens music and commentary
files without sharing: a copy that hits a file another copy holds open
breaks there; see the limits below).

Report: printed at the end and written to <out>/report.txt and
<out>/report.json (rewritten after every case, so a run that is killed
still leaves one; per case: outcome, detail, seconds, picture changing,
screenshots, guard/crash stack, capture method, warnings, debug event
counts and the timeline). Each case folder also gets timeline.txt: launched,
process found, debugger attached, first window and its position,
screenshots with method and duration, stop reason, TerminateProcess. The
timeline of a failed case is in report.txt too. The work area and monitors
used for the layout are in the report. Exit status 0 when every case
passed, 1 when any failed, 2 when refused.

Saves: a /race or /demo run with /autodrive never reaches the save code.
The only GameSave writer is SecondaryManager::UpdateSpecialMode (reached
from the Save menu); settings go to the registry only from the /options
dialog and the first-start language menu, and F10 photos need a key. No
keys are ever sent in parallel mode. As a check, the runner lists
Documents\\Games\\LEGO Racers 2 before and after and fails the run if
anything there changed. Cases whose options could write files or need
keys are refused (/options, /savecontroldata, /generateocclusion,
/network, /devmode, /foyer, /warp, /explore, a /race or /bonus without
/autodrive, a case without /race, /demo, /credits or /bonus) as are the
options the runner sets itself.

Speed: the sequential regression is 29 x (65 s + about 5 s start and stop),
about 34 minutes. With 4 copies it should take about 9-10 minutes if the
PC keeps up; the copies share the CPU and GPU, so frame rates drop and a
copy covers less of its race in 65 s than alone. Use --jobs 2 or 3 on a
slower PC, and confirm a suspicious case alone with quick_test.py.

In-game test hooks (docs/testing.md, docs/fork-notes.md): with an executable
that has them (unless --no-hooks), each copy also gets /testlog test.log
/capture shots <--shots> /exitafter <--seconds>. The runner then finds it by
the pid in its test log (never by image name), takes no screenshots and
activates no window: the copy saves its own frames (converted to PNG beside
the case) and ends itself (outcome "ok"; "stalled" when it has not 30 s
later). Guards, crashes and progress (race states, lap, place, key events)
come from the log; a lost Direct3D device (another program fullscreen) is a
warning. Cases may then play a key script: "name | args /inputscript FILE"
(copied into the copy's TEMP folder); such a case needs no /race or /demo.
Every copy gets /nomusic unless --music (two copies that want the same
music file hang at the next track change).

Limits:
- Windowed mode, not the fullscreen mode the sequential runs use. A bug
  that only shows in one of the two modes shows in only one of the runs.
- The copies share the save, the settings and the installation folder (read
  only). Music (DigitalMusicController::OpenWaveFile) and commentary
  (CommentaryAudioStream) files are opened without sharing; if two copies
  want the same file at the same moment the second gets no music, or its
  commentary stream hits DebugBreak (reported as a warning; the debugger
  continues it). The starts are staggered (one launch at a time), which
  makes that rare. --extra-args "/nomusic" removes the music half.
- Only the game windows are positioned; a window put on top of them by the
  user only matters for the last-resort screen capture.
- Needs 64-bit Python on Windows; the game runs under WOW64. Nothing else
  may run the game at the same time (the runner refuses if a copy exists).
"""
import argparse
import collections
import json
import math
import os
import queue
import re
import shutil
import struct
import subprocess
import sys
import threading
import time
import traceback

import testhooks

DEFAULT_SECONDS = 65.0
DEFAULT_SHOTS = "10,30,60"
COMMAND_LINE_LIMIT = 200  # the game copies 256 bytes of its command line when searching it
HOOKED_LINE_LIMIT = 250    # the same with the test hooks' options at the end
HOOK_GRACE = 30.0          # hooks: seconds past --seconds before a copy counts as stalled
STALL_WARNING = 30.0       # hooks: real seconds without a new test log line
LAUNCH_TIMEOUT = 30.0      # launch to game process found
WINDOW_TIMEOUT = 45.0      # launch to first game window (--window-timeout)
CAPTURE_TIMEOUT = 5.0      # one screenshot (--capture-timeout), from its turn
LOCK_WAIT = 10.0           # a screenshot waiting for the other copies' (one at a time)
ATTACH_WARNING = 15.0      # the debugger thread has not attached yet
DEBUGGER_STOP_WAIT = 5.0   # stop requested to detach without an exit event
END_WAIT = 15.0            # TerminateProcess to the process and its debugger thread gone
CRASH_END_WAIT = 40.0      # the same after a crash (the stack is being named)
TICK = 0.1
STATUS_EVERY = 20.0

# Options the runner adds itself, and options a parallel case must not use:
# they write files, wait for keys, or would break the other copies.
RUNNER_OPTIONS = ("/allowmultiple", "/renderinactive", "/nomovies", "/windowed", "/width", "/height", "windowx", "windowy",
                  "/testlog", "/capture", "/exitafter")
REFUSED_OPTIONS = {
    "/options": "opens the display dialog and writes its settings to the registry",
    "/savecontroldata": "writes a control data file",
    "/generateocclusion": "rewrites the terrains' occlusion data",
    "/network": "starts DirectPlay; copies would find each other",
    "/devmode": "development mode rebuilds terrains",
    "/foyer": "story mode; needs keys and can save",
    "/warp": "story mode; needs keys and can save",
    "/explore": "story mode; needs keys and can save",
}
START_OPTIONS = ("/race", "/demo", "/credits", "/bonus")

DEBUG_EVENT_NAMES = {1: "exception", 2: "create-thread", 3: "create-process", 4: "exit-thread",
                     5: "exit-process", 6: "load-dll", 7: "unload-dll", 8: "output-string", 9: "rip"}
BREAKPOINT, WX86_BREAKPOINT, ACCESS_VIOLATION = 0x80000003, 0x4000001F, 0xC0000005


# ---------------------------------------------------------------------------
# Pure parts (unit tested in tests/test_parallel_regression.py)


def default_cases():
    """The standard regression: 24 real tracks with /autodrive, then 5 demos."""
    cases = []
    for world in range(5):
        for track in range(1, 5 if world == 0 else 6):
            cases.append(("race-%d-track-%d" % (world, track), "/race %d /track %d /autodrive" % (world, track)))
    for scene in range(5):
        cases.append(("demo-%d" % scene, "/demo %d" % scene))
    return cases


def case_name(arguments):
    """A file-name-safe name made from a case's game arguments."""
    name = "".join(c if c.isalnum() else "-" for c in arguments.lower().replace("/", " "))
    name = "-".join(part for part in name.split("-") if part)
    return name or "case"


def parse_case_file(text):
    """Cases from a case file: "name | arguments" or "arguments" per line."""
    cases = []
    for number, line in enumerate(text.splitlines(), 1):
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        parts = [part.strip() for part in line.split("|")]
        if len(parts) == 1:
            name, arguments = case_name(parts[0]), parts[0]
        elif len(parts) == 2 and parts[0] and parts[1]:
            name, arguments = parts
        else:
            raise ValueError("line %d: expected 'name | arguments' (key scripts are not allowed): %r"
                             % (number, line))
        if any(not (c.isalnum() or c in "-_.") for c in name):
            raise ValueError("line %d: case name may only use letters, digits, '-', '_' and '.': %r" % (number, name))
        cases.append((name, " ".join(arguments.split())))
    return cases


def has_option(arguments, option):
    """Whether the game would see the option: the game searches its command
    line for the text, ignoring case, so "/race" also finds "/racers"; this
    checks for the option followed by a space or the end."""
    words = arguments.lower().split()
    return option.lower() in words


def split_input_script(arguments):
    """(arguments without "/inputscript FILE", FILE or None). A case may name
    a key script (tools/fork/keyscript.py format) this way; the runner copies
    it into the copy's TMP/TEMP folder and passes the game /inputscript."""
    words = arguments.split()
    lower = [word.lower() for word in words]
    if "/inputscript" not in lower:
        return arguments, None
    index = lower.index("/inputscript")
    if index + 1 >= len(words):
        return " ".join(words[:index]), ""
    return " ".join(words[:index] + words[index + 2:]), words[index + 1]


def check_case(arguments, extra_args="", hooks=False):
    """Why a case cannot run in parallel mode, or None when it can. With the
    in-game test hooks (hooks=True) a case may play a key script
    ("/inputscript FILE"): then it needs no /race, /demo... and no /autodrive."""
    arguments, script = split_input_script(arguments)
    full = (arguments + " " + extra_args).strip()
    lower = full.lower()
    for option in RUNNER_OPTIONS:
        if option in lower:
            return "%s is set by the runner" % option.lstrip("/")
    for option, reason in REFUSED_OPTIONS.items():
        if option in lower:
            return "%s refused: %s" % (option, reason)
    if script is not None:
        if not hooks:
            return "/inputscript needs an executable with the in-game test hooks"
        if not script:
            return "/inputscript needs a file name"
        return None
    if not any(has_option(full, option) for option in START_OPTIONS):
        return "needs /race, /demo, /credits or /bonus (otherwise it waits on the menu for keys)"
    if (has_option(full, "/race") or has_option(full, "/bonus") or has_option(full, "/credits")) \
            and not has_option(full, "/autodrive"):
        return "a race needs /autodrive (no keys are sent in parallel mode)"
    return None


def select_cases(cases, only):
    """Cases whose name contains one of the texts in only (all when empty)."""
    if not only:
        return list(cases)
    return [case for case in cases if any(text.lower() in case[0].lower() for text in only)]


def unique_names(cases):
    """Cases with duplicate names made unique by a -2, -3... suffix."""
    seen = collections.Counter()
    result = []
    for name, arguments in cases:
        seen[name] += 1
        result.append((name if seen[name] == 1 else "%s-%d" % (name, seen[name]), arguments))
    return result


def tile_layout(count, work_area, frame=(16, 39), max_client=(640, 480), min_client=(320, 240)):
    """Window positions for count copies over work_area (left, top, right,
    bottom): a grid of columns x rows cells, each holding one 4:3 client area
    as large as fits (at most max_client) plus the window frame (extra width,
    extra height). Every window is kept inside the work area: when they do
    not fit side by side they overlap instead of running off the screen.
    Returns [(x, y, client_width, client_height)] and whether the windows
    fit without overlapping."""
    left, top, right, bottom = work_area
    columns = max(1, int(math.ceil(math.sqrt(count))))
    rows = max(1, int(math.ceil(count / float(columns))))
    cell_width = (right - left) // columns
    cell_height = (bottom - top) // rows
    # One unit spare per cell: a tile at 0 moves to 1 (below).
    width = min(max_client[0], cell_width - frame[0] - 1, (cell_height - frame[1] - 1) * 4 // 3)
    width -= width % 8
    fits = width >= min_client[0]
    if not fits:
        width = min_client[0]
    height = width * 3 // 4
    if height > max_client[1]:
        height = max_client[1]
    tiles = []
    for index in range(count):
        column, row = index % columns, index // columns
        x = min(left + column * cell_width, right - (width + frame[0]))
        y = min(top + row * cell_height, bottom - (height + frame[1]))
        x, y = max(left, x), max(top, y)
        # The game treats /windowx 0 as "let Windows choose" (CW_USEDEFAULT).
        tiles.append((1 if x == 0 else x, 1 if y == 0 else y, width, height))
    return tiles, fits


def window_box(tile, frame):
    """The screen rectangle (left, top, right, bottom) a tile's window covers."""
    x, y, width, height = tile
    return x, y, x + width + frame[0], y + height + frame[1]


def visible_fraction(rect, areas):
    """How much of rect (left, top, right, bottom) lies on the given
    non-overlapping areas (monitor rectangles), from 0.0 to 1.0."""
    left, top, right, bottom = rect
    total = max(0, right - left) * max(0, bottom - top)
    if total == 0:
        return 0.0
    covered = 0
    for a_left, a_top, a_right, a_bottom in areas:
        width = min(right, a_right) - max(left, a_left)
        height = min(bottom, a_bottom) - max(top, a_top)
        if width > 0 and height > 0:
            covered += width * height
    return min(1.0, covered / float(total))


def tiles_off_screen(tiles, frame, work_areas):
    """Indexes of the tiles whose window is not wholly on the work areas."""
    return [index for index, tile in enumerate(tiles)
            if visible_fraction(window_box(tile, frame), work_areas) < 0.999]


def game_arguments(case_arguments, tile, extra_args="", hooks=None):
    """The copy's command line. hooks: None (the old way), or a dict with
    shot_times and seconds for the in-game test hooks, which go
    at the end (the game reads its own options from the first 255
    characters; the hooks read the whole line)."""
    x, y, width, height = tile
    case_arguments, script = split_input_script(case_arguments)
    line = ("%s %s /allowmultiple /renderinactive /nomovies /windowed /width %d /height %d /windowx %d /windowy %d"
            % (case_arguments, extra_args, width, height, x, y)).replace("  ", " ").strip()
    if hooks is not None:
        line += " " + testhooks.hook_arguments(hooks["shot_times"], exit_after=hooks["seconds"],
                                               script=bool(script))
        if hooks.get("savedir"):
            line += " " + testhooks.savedir_argument(hooks["savedir"])  # the copy's own user folder
    return line


# Display scaling. The runner is per-monitor DPI aware, so everything it
# reads (monitors, window and client rectangles, the screen) is in physical
# pixels. The game has no DPI manifest: unless its compatibility settings say
# otherwise it is DPI-unaware, works in logical units (physical / scale on
# the primary monitor) and Windows stretches its window by the monitor's
# scale. With the compatibility layer HIGHDPIAWARE ("override high DPI
# scaling: application", set on this PC's builds) it is system aware and
# works in physical pixels. "Game units" below are the game's own units:
# its /windowx /windowy /width /height.


def dpi_mode_from_layers(layers):
    """The DPI awareness an AppCompatFlags\\Layers value gives a program
    without a manifest: "system" (HIGHDPIAWARE), "unaware" (DPIUNAWARE or
    GDIDPISCALING, Windows scales it) or None (no DPI setting)."""
    tokens = set((layers or "").upper().split())
    if "DPIUNAWARE" in tokens or "GDIDPISCALING" in tokens:
        return "unaware"
    if "HIGHDPIAWARE" in tokens:
        return "system"
    return None


def game_scale(mode, monitor_dpi, system_dpi):
    """Physical pixels per game unit on a monitor: an unaware program is
    stretched by the monitor's scale, a system-aware one by the monitor's
    DPI over the system DPI (1.0 on the monitor that sets the system DPI)."""
    if mode == "unaware":
        return monitor_dpi / 96.0
    if mode == "system":
        return monitor_dpi / float(system_dpi or 96)
    return 1.0


def to_game_units(rect, scale):
    """A physical rectangle (left, top, right, bottom) in game units, rounded
    inwards so that anything inside the result is inside the rectangle."""
    left, top, right, bottom = rect
    return (int(math.ceil(left / scale - 1e-9)), int(math.ceil(top / scale - 1e-9)),
            int(math.floor(right / scale + 1e-9)), int(math.floor(bottom / scale + 1e-9)))


def to_physical(rect, scale):
    """A rectangle in game units in physical pixels."""
    return tuple(int(round(value * scale)) for value in rect)


def plan_layout(count, work_area, frame, max_client=(640, 480), scale=1.0, min_client=(320, 240)):
    """tile_layout for a game drawn at scale physical pixels per game unit.
    work_area is physical; frame, max_client and the tiles are in game units.
    Returns (tiles, fits, boxes): boxes are the physical screen rectangles
    the windows should cover."""
    tiles, fits = tile_layout(count, to_game_units(work_area, scale), frame, max_client, min_client)
    return tiles, fits, [to_physical(window_box(tile, frame), scale) for tile in tiles]


def is_blank(raw, width, height, level=24, share=0.01, client=None, min_colours=2, grid=64):
    """True when 32-bit BGRX pixels look like a failed capture rather than a
    game picture. Only the client area counts: client (left, top, right,
    bottom) inside the picture (default all of it), less a 2% margin, and
    without straight lines: a grid row or column whose samples are mostly
    one bright colour (a window's frame or border line, as a window-DC copy
    of a Direct3D window gives: black with a white line at its right and
    bottom edge) is left out. Blank: fewer than share of the remaining
    samples brighter than level (black), or fewer than min_colours colours
    (one colour; the fallback methods ask for more, see Desktop.capture)."""
    if width <= 0 or height <= 0 or len(raw) < width * height * 4:
        return True
    left, top, right, bottom = client or (0, 0, width, height)
    left, top = max(0, left), max(0, top)
    right, bottom = min(width, right), min(height, bottom)
    inset_x, inset_y = (right - left) // 50, (bottom - top) // 50
    left, top, right, bottom = left + inset_x, top + inset_y, right - inset_x, bottom - inset_y
    if right <= left or bottom <= top:
        return True
    columns = sorted(set(left + gx * (right - left) // grid for gx in range(grid)))
    rows = sorted(set(top + gy * (bottom - top) // grid for gy in range(grid)))
    samples = [[bytes(raw[(y * width + x) * 4:(y * width + x) * 4 + 3]) for x in columns] for y in rows]

    def line(values):
        """Mostly (3/4) one colour that is not dark: a drawn line."""
        top_colour = max(set(values), key=values.count)
        return max(top_colour) > level and values.count(top_colour) * 4 >= len(values) * 3

    def without_lines(count, values_of):
        """Indexes to keep; more than 4 lines are bands of the picture."""
        lines = [i for i in range(count) if line(values_of(i))]
        return [i for i in range(count) if len(lines) > 4 or i not in lines]

    keep_rows = without_lines(len(rows), lambda i: samples[i])
    keep_columns = without_lines(len(columns), lambda j: [values[j] for values in samples])
    kept = [samples[i][j] for i in keep_rows for j in keep_columns]
    if not kept or len(set(kept)) < min_colours:
        return True
    bright = sum(1 for sample in kept if max(sample) > level)
    return bright < share * len(kept)


def overlaps(rect, others):
    """Whether rect (left, top, right, bottom) shares any area with others."""
    left, top, right, bottom = rect
    return any(min(right, o_right) > max(left, o_left) and min(bottom, o_bottom) > max(top, o_top)
               for o_left, o_top, o_right, o_bottom in others)


class Timeline:
    """What happened to one copy, in seconds since its launch. Several
    threads may add to it."""

    def __init__(self, origin=None):
        self.origin = time.time() if origin is None else origin
        self.events = []
        self.lock = threading.Lock()

    def add(self, text, when=None):
        seconds = round((time.time() if when is None else when) - self.origin, 2)
        with self.lock:
            self.events.append((seconds, text))
            self.events.sort(key=lambda event: event[0])
        return seconds

    def items(self):
        with self.lock:
            return list(self.events)


def format_timeline(events):
    return ["%7.1f s  %s" % (seconds, text) for seconds, text in events]


def hooked_progress(summary):
    """A short description of how far a copy got, from its test log."""
    parts = []
    last = summary.get("last") or {}
    if summary.get("race_states"):
        parts.append("race states %s" % "-".join(summary["race_states"]))
    if summary.get("max_lap"):
        parts.append("lap %d" % summary["max_lap"])
    if "place" in last:
        parts.append("place %s" % last["place"])
    if "story" in last and last.get("adventure") == "1":
        parts.append("story %s" % last["story"])
    if "menu" in last and not summary.get("race_states"):
        parts.append("menu %s" % last["menu"])
    if summary.get("keys"):
        parts.append("%d key events" % summary["keys"])
    parts.append("%.0f test s" % summary.get("last_time", 0.0))
    return ", ".join(parts)


def picture_changing(fingerprints, threshold=256):
    """'yes' when two consecutive usable shots differ, 'no' when they all
    match, 'unknown' with fewer than two usable (captured, not black) shots."""
    usable = [f for f in fingerprints if f and max(f) > 8]
    if len(usable) < 2:
        return "unknown"
    moving = any(sum(abs(a - b) for a, b in zip(usable[i], usable[i + 1])) > threshold
                 for i in range(len(usable) - 1))
    return "yes" if moving else "no"


ERROR_ACCESS_DENIED = 5
# Outcomes the runner decides from watching the window and the clock; with
# the hooks the copy's own exit and test log can still overrule them.
WATCH_OUTCOMES = ("no-window", "stalled")


def window_missing(window_seen, elapsed, timeout):
    """'no-window' (stuck in start-up): no game window was ever seen by the
    timeout. A window that goes away later is not that: a copy closes it
    while it exits (at /exitafter the window went 0.1 s before the
    exit-process event, 65 s after the launch, and race-0-track-4 was
    reported 'no-window' though its log showed the whole race); how such a
    copy ended is decided by its exit."""
    return not window_seen and elapsed >= timeout


def exit_outcome(code, summary, hooks):
    """(outcome, detail) for a copy that ended by itself with exit code code.
    With the hooks the test log decides first: an 'exit reason=exitafter'
    line and code 0 is a pass ('ok'), a crash line a crash (detail None: the
    caller names it from the log). Otherwise the code: 0xC0000000 or above
    is a crash, anything else an early exit. The runner's TerminateProcess
    uses code 1, so a copy it killed never counts as ended at /exitafter."""
    if hooks and summary:
        if code == 0 and summary.get("exit") == "exitafter":
            return "ok", ""
        if summary.get("crash"):
            return "crash", None
    if code >= 0xC0000000:
        return "crash", "ended with exception code 0x%08x" % code
    return "exit", "the game ended by itself, code %d" % code


def settled_outcome(outcome, code, summary, hooks):
    """The final outcome of a copy the runner was stopping for a watch reason
    (WATCH_OUTCOMES) when it ended: if it ended itself at /exitafter (exit
    code 0 and the log's exit line) in the meantime, the test log wins and
    the case is 'ok'. code is None when the process has not ended (or is
    unknown). Every other outcome stays."""
    if outcome in WATCH_OUTCOMES and code is not None and exit_outcome(code, summary, hooks)[0] == "ok":
        return "ok"
    return outcome


def describe_terminate(done, error, exited):
    """Timeline text for a TerminateProcess call, or None when there is
    nothing worth noting. Access denied (5) is what Windows answers for a
    process that is already ending (its exit-process event not yet
    continued), so it is normal there, not a failure."""
    if done:
        return "TerminateProcess called"
    if exited:
        return None
    if error == ERROR_ACCESS_DENIED:
        return "TerminateProcess: access denied (normal for a copy that is already ending)"
    return "TerminateProcess failed: error %d" % error


def case_failures(result, allow_frozen=False):
    """Why a finished case counts as failed (empty when it passed)."""
    reasons = []
    if result["outcome"] != "ok":
        reasons.append(result["outcome"])
    if result.get("picture") == "no" and not allow_frozen:
        reasons.append("picture frozen")
    return reasons


def snapshot_difference(before, after):
    """Files added, removed or changed between two {path: (size, mtime)} maps."""
    changes = []
    for path in sorted(set(before) | set(after)):
        if path not in before:
            changes.append("added " + path)
        elif path not in after:
            changes.append("removed " + path)
        elif before[path] != after[path]:
            changes.append("changed " + path)
    return changes


def describe_dpi(dpi):
    """One line for the report from the layout's "dpi" entry."""
    monitor = dpi.get("monitor_dpi") or 96
    return ("runner %s; primary monitor %d dpi (%d%%), system %d dpi; game %s (%s): %.2f physical pixels "
            "per game pixel; work area in game units %s"
            % (dpi.get("runner", "?"), monitor, int(round(monitor * 100 / 96.0)), dpi.get("system_dpi") or 96,
               dpi.get("game", "?"), dpi.get("game_source", "?"), dpi.get("scale", 1.0),
               dpi.get("game_work_area")))


def build_report(results, jobs, elapsed, seconds, allow_frozen=False, save_changes=(), out="", layout=None,
                 runner_error=None, complete=True, total_cases=None):
    """The combined report as (text, data, exit status)."""
    failed = []
    for result in results:
        result["failed"] = case_failures(result, allow_frozen)
        if result["failed"]:
            failed.append(result)
    total = len(results) if total_cases is None else total_cases
    sequential = total * (seconds + 5)
    lines = ["LEGO Racers 2 parallel regression: %d cases, %d at once, %.1f min (one at a time: about %.0f min)"
             % (total, jobs, elapsed / 60.0, sequential / 60.0)]
    if not complete:
        lines.append("RUN NOT FINISHED: %d of %d cases so far (this report is rewritten after every case)"
                     % (len(results), total))
    if runner_error:
        lines.append("RUNNER ERROR (every copy was closed):")
        lines.extend("  " + line for line in runner_error.rstrip().splitlines())
    if layout:
        lines.append("layout: work area %s, window frame %s, %s" % (
            layout.get("work_area"), layout.get("frame"),
            "tiles fit" if layout.get("fits") else "tiles OVERLAP (too many for the work area)"))
        if layout.get("dpi"):
            lines.append("display scaling: " + describe_dpi(layout["dpi"]))
        for warning in layout.get("warnings", []):
            lines.append("layout warning: " + warning)
    lines.append("")
    width = max([len(r["name"]) for r in results] + [4])
    lines.append("%-*s  %-9s  %5s  %-7s  %s" % (width, "case", "outcome", "time", "picture", "detail"))
    for result in results:
        detail = result.get("detail", "")
        if result.get("progress"):
            detail = (result["progress"] + "; " + detail) if detail else result["progress"]
        if result.get("warnings"):
            detail = (detail + "; " if detail else "") + "; ".join(result["warnings"])
        lines.append("%-*s  %-9s  %4.0fs  %-7s  %s" % (width, result["name"], result["outcome"],
                                                       result.get("seconds", 0.0), result.get("picture", "unknown"),
                                                       detail))
    lines.append("")
    if save_changes:
        lines.append("SAVE FOLDER CHANGED during the run (a case saved; this must not happen):")
        lines.extend("  " + change for change in save_changes)
        lines.append("")
    for result in failed:
        lines.append("FAILED %s (%s): %s" % (result["name"], result["arguments"], ", ".join(result["failed"])))
        lines.extend("  " + line for line in result.get("stack", []))
        if result.get("timeline"):
            lines.append("  timeline:")
            lines.extend("  " + line for line in format_timeline(result["timeline"]))
    if failed or save_changes:
        lines.append("")
    lines.append("failed: %d of %d" % (len(failed), len(results)))
    lines.append("")
    lines.append("screenshots:")
    for result in results:
        method = result.get("capture_method")
        lines.append("  %s%s" % (result["name"], " (captured by %s)" % method if method else ""))
        lines.extend("    " + path for path in result.get("screenshots", []))
    if out:
        lines.append("")
        lines.append("output folder: " + out)
    data = {"jobs": jobs, "elapsed_seconds": round(elapsed, 1), "seconds_per_case": seconds,
            "complete": complete, "total_cases": total, "runner_error": runner_error,
            "layout": layout or {}, "save_changes": list(save_changes), "failed": len(failed), "cases": results}
    status = 1 if failed or save_changes or runner_error or not complete else 0
    return "\n".join(lines) + "\n", data, status


# ---------------------------------------------------------------------------
# Windows parts


def _windows():
    """Load the Windows-only helpers (kept out of import for the unit tests)."""
    import ctypes
    from ctypes import wintypes

    import quick_test

    user32 = ctypes.WinDLL("user32", use_last_error=True)
    gdi32 = ctypes.WinDLL("gdi32", use_last_error=True)
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    HANDLE, HWND, HDC, DWORD, BOOL = wintypes.HANDLE, wintypes.HWND, wintypes.HDC, wintypes.DWORD, wintypes.BOOL
    user32.GetDC.restype = HDC
    user32.GetDC.argtypes = [HWND]
    user32.ReleaseDC.argtypes = [HWND, HDC]
    user32.PrintWindow.argtypes = [HWND, HDC, wintypes.UINT]
    user32.GetClientRect.argtypes = [HWND, ctypes.POINTER(wintypes.RECT)]
    user32.GetWindowRect.argtypes = [HWND, ctypes.POINTER(wintypes.RECT)]
    user32.ClientToScreen.argtypes = [HWND, ctypes.POINTER(wintypes.POINT)]
    user32.SetWindowPos.argtypes = [HWND, HWND, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int,
                                    wintypes.UINT]
    user32.ShowWindowAsync.argtypes = [HWND, ctypes.c_int]
    user32.IsWindow.argtypes = [HWND]
    user32.IsWindowVisible.argtypes = [HWND]
    user32.GetWindowThreadProcessId.argtypes = [HWND, ctypes.POINTER(DWORD)]
    user32.GetClassNameW.argtypes = [HWND, wintypes.LPWSTR, ctypes.c_int]
    user32.InternalGetWindowText.argtypes = [HWND, wintypes.LPWSTR, ctypes.c_int]
    user32.EnumWindows.argtypes = [quick_test.WNDENUMPROC, wintypes.LPARAM]
    user32.EnumChildWindows.argtypes = [HWND, quick_test.WNDENUMPROC, wintypes.LPARAM]
    gdi32.CreateCompatibleDC.restype = HDC
    gdi32.CreateCompatibleDC.argtypes = [HDC]
    gdi32.CreateCompatibleBitmap.restype = wintypes.HBITMAP
    gdi32.CreateCompatibleBitmap.argtypes = [HDC, ctypes.c_int, ctypes.c_int]
    gdi32.SelectObject.restype = wintypes.HGDIOBJ
    gdi32.SelectObject.argtypes = [HDC, wintypes.HGDIOBJ]
    gdi32.DeleteObject.argtypes = [wintypes.HGDIOBJ]
    gdi32.DeleteDC.argtypes = [HDC]
    gdi32.BitBlt.argtypes = [HDC, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int, HDC, ctypes.c_int,
                             ctypes.c_int, wintypes.DWORD]
    gdi32.GetDIBits.argtypes = [HDC, wintypes.HBITMAP, wintypes.UINT, wintypes.UINT, ctypes.c_void_p,
                                ctypes.c_void_p, wintypes.UINT]
    kernel32.OpenProcess.restype = HANDLE
    kernel32.OpenProcess.argtypes = [DWORD, BOOL, DWORD]
    kernel32.WaitForSingleObject.argtypes = [HANDLE, DWORD]
    kernel32.TerminateProcess.argtypes = [HANDLE, wintypes.UINT]
    kernel32.CloseHandle.argtypes = [HANDLE]
    kernel32.GetExitCodeProcess.argtypes = [HANDLE, ctypes.POINTER(DWORD)]
    kernel32.DebugActiveProcess.argtypes = [DWORD]
    kernel32.DebugActiveProcessStop.argtypes = [DWORD]
    kernel32.DebugSetProcessKillOnExit.argtypes = [BOOL]
    kernel32.WaitForDebugEvent.argtypes = [ctypes.c_void_p, DWORD]
    kernel32.ContinueDebugEvent.argtypes = [DWORD, DWORD, DWORD]
    user32.GetWindow.restype = HWND
    user32.GetWindow.argtypes = [HWND, wintypes.UINT]
    user32.GetForegroundWindow.restype = HWND
    user32.SetForegroundWindow.argtypes = [HWND]
    user32.IsIconic.argtypes = [HWND]
    user32.MonitorFromPoint.restype = wintypes.HMONITOR
    user32.MonitorFromPoint.argtypes = [wintypes.POINT, DWORD]
    user32.AdjustWindowRectEx.argtypes = [ctypes.POINTER(wintypes.RECT), DWORD, BOOL, DWORD]
    gdi32.GetDeviceCaps.argtypes = [HDC, ctypes.c_int]
    return ctypes, wintypes, user32, gdi32, kernel32, quick_test


def make_dpi_aware():
    """Make this process per-monitor DPI aware (before it reads any window
    or monitor), so that rectangles and the screen are in physical pixels.
    A DPI-unaware runner on a 125% display got scaled-down rectangles
    (a 640 x 480 game window read as 512 x 384) and its screen-area
    screenshots were black. Returns what was obtained."""
    import ctypes
    user32 = ctypes.WinDLL("user32", use_last_error=True)
    try:
        user32.SetProcessDpiAwarenessContext.argtypes = [ctypes.c_void_p]
        if user32.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4)):  # PER_MONITOR_AWARE_V2
            return "per-monitor aware v2"
        if ctypes.get_last_error() == 5:  # ERROR_ACCESS_DENIED: already set (an earlier call)
            return current_dpi_awareness(user32)
    except AttributeError:
        pass
    try:
        result = ctypes.windll.shcore.SetProcessDpiAwareness(2)  # PROCESS_PER_MONITOR_DPI_AWARE
        if result in (0, -2147024891):  # S_OK, E_ACCESSDENIED (already set)
            return "per-monitor aware" if result == 0 else current_dpi_awareness(user32)
    except (AttributeError, OSError):
        pass
    if user32.SetProcessDPIAware():
        return "system aware (SetProcessDPIAware)"
    return "unaware (no DPI call worked)"


def current_dpi_awareness(user32):
    """The process's DPI awareness as text, from its thread's context."""
    import ctypes
    try:
        user32.GetThreadDpiAwarenessContext.restype = ctypes.c_void_p
        user32.GetAwarenessFromDpiAwarenessContext.argtypes = [ctypes.c_void_p]
        user32.AreDpiAwarenessContextsEqual.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
        context = user32.GetThreadDpiAwarenessContext()
        if user32.AreDpiAwarenessContextsEqual(context, ctypes.c_void_p(-4)):
            return "per-monitor aware v2"
        return {0: "unaware", 1: "system aware", 2: "per-monitor aware"}.get(
            user32.GetAwarenessFromDpiAwarenessContext(context), "unknown")
    except AttributeError:
        return "unknown"


class Desktop:
    """Window, capture and process helpers on the Windows API. Every window
    call here used from the main thread sends no message to the window's
    thread (or is asynchronous), so a frozen copy cannot block it; only
    capture() may wait, and it runs on a CaptureJob thread."""

    SWP_NOSIZE, SWP_NOZORDER, SWP_NOACTIVATE, SWP_ASYNCWINDOWPOS = 0x0001, 0x0004, 0x0010, 0x4000
    SW_SHOWMINNOACTIVE = 7

    SWP_NOMOVE = 0x0002
    # Screenshots: how long to wait for a copy to become the active window,
    # then for it to draw (it draws nothing while inactive), and once more
    # when its first picture was blank.
    ACTIVATE_WAIT, DRAW_WAIT, BLANK_RETRY_WAIT = 1.0, 0.5, 0.5

    def __init__(self):
        self.dpi_awareness = make_dpi_aware()
        (self.ctypes, self.wintypes, self.user32, self.gdi32,
         self.kernel32, self.qt) = _windows()
        # One screenshot at a time: each makes its copy the active window.
        self.capture_lock = threading.Lock()

    # Display scaling -------------------------------------------------------

    def monitor_dpi(self):
        """(primary monitor's effective DPI, system DPI)."""
        ctypes, user32 = self.ctypes, self.user32
        system = 0
        try:
            system = user32.GetDpiForSystem()
        except AttributeError:
            pass
        if not system:
            screen = user32.GetDC(None)
            system = self.gdi32.GetDeviceCaps(screen, 88) or 96  # LOGPIXELSX
            user32.ReleaseDC(None, screen)
        monitor = system
        try:
            handle = user32.MonitorFromPoint(self.wintypes.POINT(0, 0), 1)  # MONITOR_DEFAULTTOPRIMARY
            x, y = self.wintypes.UINT(), self.wintypes.UINT()
            if ctypes.windll.shcore.GetDpiForMonitor(self.wintypes.HMONITOR(handle), 0, ctypes.byref(x),
                                                     ctypes.byref(y)) == 0 and x.value:
                monitor = x.value  # MDT_EFFECTIVE_DPI
        except (AttributeError, OSError):
            pass
        return monitor, system

    def game_dpi_mode(self, exe):
        """(mode, source): the game's DPI awareness from its compatibility
        layers (HKCU, then HKLM AppCompatFlags\\Layers, keyed by the
        executable's full path); the game has no DPI manifest, so without a
        layer it is DPI-unaware."""
        import winreg
        key_path = r"Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers"
        wanted = os.path.normcase(os.path.abspath(exe))
        for root, root_name in ((winreg.HKEY_CURRENT_USER, "HKCU"), (winreg.HKEY_LOCAL_MACHINE, "HKLM")):
            try:
                key = winreg.OpenKey(root, key_path)
            except OSError:
                continue
            with key:
                index = 0
                while True:
                    try:
                        name, value, _ = winreg.EnumValue(key, index)
                    except OSError:
                        break
                    index += 1
                    if os.path.normcase(name) == wanted:
                        mode = dpi_mode_from_layers(str(value))
                        if mode:
                            return mode, "%s compatibility layer %s" % (root_name, str(value).strip())
        return "unaware", "no DPI compatibility layer, no manifest"

    def dpi_info(self, exe, scale=None):
        """What the layout needs: the runner's awareness, the DPIs, the
        game's mode and its scale (physical pixels per game unit; scale
        overrides the prediction)."""
        monitor, system = self.monitor_dpi()
        mode, source = self.game_dpi_mode(exe)
        predicted = game_scale(mode, monitor, system)
        info = {"runner": self.dpi_awareness, "monitor_dpi": monitor, "system_dpi": system, "game": mode,
                "game_source": source, "predicted_scale": round(predicted, 4),
                "scale": round(predicted if scale is None else scale, 4)}
        if scale is not None:
            info["game_source"] += "; --game-scale %.2f" % scale
        return info

    # Screen layout ---------------------------------------------------------

    def monitors(self):
        """[{"monitor": rect, "work": rect, "primary": bool}] for every
        monitor (EnumDisplayMonitors / GetMonitorInfo), rects as
        (left, top, right, bottom)."""
        ctypes, wintypes = self.ctypes, self.wintypes

        class MonitorInfo(ctypes.Structure):
            _fields_ = [("cbSize", wintypes.DWORD), ("rcMonitor", wintypes.RECT), ("rcWork", wintypes.RECT),
                        ("dwFlags", wintypes.DWORD)]

        procedure = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HMONITOR, wintypes.HDC,
                                       ctypes.POINTER(wintypes.RECT), wintypes.LPARAM)
        found = []

        def callback(monitor, _dc, _rect, _data):
            info = MonitorInfo()
            info.cbSize = ctypes.sizeof(MonitorInfo)
            if self.user32.GetMonitorInfoW(monitor, ctypes.byref(info)):
                whole, work = info.rcMonitor, info.rcWork
                found.append({"monitor": (whole.left, whole.top, whole.right, whole.bottom),
                              "work": (work.left, work.top, work.right, work.bottom),
                              "primary": bool(info.dwFlags & 1)})
            return True

        self.user32.EnumDisplayMonitors(None, None, procedure(callback), 0)
        return found

    def work_area(self, monitors=None):
        """The primary monitor's work area (the screen minus the taskbar)."""
        for monitor in monitors if monitors is not None else self.monitors():
            if monitor["primary"]:
                return monitor["work"]
        rect = self.wintypes.RECT()
        if self.user32.SystemParametersInfoW(0x30, 0, self.ctypes.byref(rect), 0):  # SPI_GETWORKAREA
            return rect.left, rect.top, rect.right, rect.bottom
        return 0, 0, self.user32.GetSystemMetrics(0), self.user32.GetSystemMetrics(1)

    def frame_size(self, dpi=96):
        """Extra width and height of the game's windowed frame in game units:
        CreateNativeWindowEx sizes the window with AdjustWindowRectEx for
        WS_OVERLAPPEDWINDOW, extended style 0x300, no menu, at the DPI the
        game sees (96 when unaware, the system DPI when system aware)."""
        rect = self.wintypes.RECT(0, 0, 640, 480)
        try:
            adjust = self.user32.AdjustWindowRectExForDpi
            adjust.argtypes = [self.ctypes.POINTER(self.wintypes.RECT), self.wintypes.DWORD, self.wintypes.BOOL,
                               self.wintypes.DWORD, self.wintypes.UINT]
            done = adjust(self.ctypes.byref(rect), 0x00CF0000, False, 0x300, dpi)
        except AttributeError:
            done = self.user32.AdjustWindowRectEx(self.ctypes.byref(rect), 0x00CF0000, False, 0x300)
        if done:
            return rect.right - rect.left - 640, rect.bottom - rect.top - 480
        return 16, 39

    # Processes -------------------------------------------------------------

    def game_pids(self, image):
        """Process ids running image, or None when tasklist did not answer."""
        try:
            output = subprocess.run(["tasklist", "/FI", "IMAGENAME eq %s" % image, "/FO", "CSV", "/NH"],
                                    capture_output=True, text=True, timeout=15).stdout
        except (OSError, subprocess.SubprocessError):
            return None
        pids = set()
        for line in output.splitlines():
            fields = [field.strip('"') for field in line.split('","')]
            if len(fields) > 1 and fields[1].isdigit():
                pids.add(int(fields[1]))
        return pids

    def open_process(self, pid):
        return self.kernel32.OpenProcess(0x1F0FFF, False, pid)  # PROCESS_ALL_ACCESS

    def terminate(self, process):
        """TerminateProcess: (True, 0) or (False, error). Never waits."""
        if not process:
            return False, 0
        if self.kernel32.TerminateProcess(process, 1):
            return True, 0
        return False, self.ctypes.get_last_error()

    def has_exited(self, process):
        return bool(process) and self.kernel32.WaitForSingleObject(process, 0) == 0

    def exit_code(self, process):
        code = self.wintypes.DWORD()
        self.kernel32.GetExitCodeProcess(process, self.ctypes.byref(code))
        return code.value

    def close(self, process):
        if process:
            self.kernel32.CloseHandle(process)

    # Windows (no messages sent) ---------------------------------------------

    def class_name(self, hwnd):
        buffer = self.ctypes.create_unicode_buffer(256)
        self.user32.GetClassNameW(hwnd, buffer, 256)
        return buffer.value

    def text(self, hwnd):
        """The window's text without sending WM_GETTEXT (InternalGetWindowText)."""
        buffer = self.ctypes.create_unicode_buffer(1024)
        self.user32.InternalGetWindowText(hwnd, buffer, 1024)
        return buffer.value

    def windows(self):
        """Visible top-level windows: ({pid: [hwnd]}, [(console hwnd, title)])."""
        by_pid, consoles = collections.defaultdict(list), []

        def callback(hwnd, _):
            if self.user32.IsWindowVisible(hwnd):
                owner = self.wintypes.DWORD()
                self.user32.GetWindowThreadProcessId(hwnd, self.ctypes.byref(owner))
                by_pid[owner.value].append(hwnd)
                if self.class_name(hwnd) == "ConsoleWindowClass":
                    consoles.append((hwnd, self.text(hwnd)))
            return True

        self.user32.EnumWindows(self.qt.WNDENUMPROC(callback), 0)
        return by_pid, consoles

    def window_rect(self, hwnd):
        rect = self.wintypes.RECT()
        if not hwnd or not self.user32.GetWindowRect(hwnd, self.ctypes.byref(rect)):
            return None
        return rect.left, rect.top, rect.right, rect.bottom

    def client_rect(self, hwnd):
        """The client area on the screen (left, top, right, bottom), physical
        pixels (GetClientRect and ClientToScreen send no message)."""
        rect, point = self.wintypes.RECT(), self.wintypes.POINT(0, 0)
        if not hwnd or not self.user32.GetClientRect(hwnd, self.ctypes.byref(rect)) \
                or not self.user32.ClientToScreen(hwnd, self.ctypes.byref(point)):
            return None
        return point.x, point.y, point.x + rect.right, point.y + rect.bottom

    def cloaked(self, hwnd):
        value = self.wintypes.DWORD()
        try:
            dwmapi = self.ctypes.windll.dwmapi
            if dwmapi.DwmGetWindowAttribute(self.wintypes.HWND(hwnd), 14, self.ctypes.byref(value), 4) == 0:
                return value.value != 0  # DWMWA_CLOAKED
        except (AttributeError, OSError):
            pass
        return False

    def visible_rect(self, hwnd):
        """The window's rectangle without DWM's invisible resize borders
        (DWMWA_EXTENDED_FRAME_BOUNDS), else GetWindowRect."""
        rect = self.wintypes.RECT()
        try:
            if self.ctypes.windll.dwmapi.DwmGetWindowAttribute(self.wintypes.HWND(hwnd), 9, self.ctypes.byref(rect),
                                                                 self.ctypes.sizeof(rect)) == 0:
                return rect.left, rect.top, rect.right, rect.bottom
        except (AttributeError, OSError):
            pass
        return self.window_rect(hwnd)

    def covering(self, hwnd, rect):
        """The visible windows above hwnd in the z-order that overlap rect
        (so that a copy of the screen area would show them), as
        "class 'title'" texts."""
        found, current = [], hwnd
        for _ in range(2000):
            current = self.user32.GetWindow(current, 3)  # GW_HWNDPREV
            if not current:
                break
            if self.user32.IsWindowVisible(current) and not self.user32.IsIconic(current) \
                    and not self.cloaked(current):
                box = self.visible_rect(current)
                if box and overlaps(rect, [box]):
                    found.append("%s '%s'" % (self.class_name(current), self.text(current)[:40]))
        return found

    def covered(self, hwnd, rect):
        return bool(self.covering(hwnd, rect))

    def main_window(self, hwnds):
        """The largest of the windows that is not a dialog."""
        best, area = None, 0
        for hwnd in hwnds:
            if self.class_name(hwnd) == "#32770":
                continue
            rect = self.window_rect(hwnd)
            size = (rect[2] - rect[0]) * (rect[3] - rect[1]) if rect else 0
            if size > area:
                best, area = hwnd, size
        return best

    def dialog_text(self, hwnds):
        """Title and message of a message box among the windows, if any."""
        for hwnd in hwnds:
            if self.class_name(hwnd) != "#32770":
                continue
            texts = []

            def child(child_hwnd, _):
                if self.class_name(child_hwnd).lower() == "static":
                    text = self.text(child_hwnd).strip()
                    if text:
                        texts.append(text)
                return True

            self.user32.EnumChildWindows(hwnd, self.qt.WNDENUMPROC(child), 0)
            return "%s: %s" % (self.text(hwnd), " | ".join(texts))
        return None

    def is_window(self, hwnd):
        return bool(hwnd) and bool(self.user32.IsWindow(hwnd))

    def move_async(self, hwnd, x, y):
        """Queue a move to x, y (no resize, no activation); never waits."""
        return bool(self.user32.SetWindowPos(hwnd, None, x, y, 0, 0, self.SWP_NOSIZE | self.SWP_NOZORDER
                                             | self.SWP_NOACTIVATE | self.SWP_ASYNCWINDOWPOS))

    def minimize_async(self, hwnd):
        return bool(self.user32.ShowWindowAsync(hwnd, self.SW_SHOWMINNOACTIVE))

    # Screenshots (CaptureJob thread only) ------------------------------------

    def activate(self, hwnd, wait):
        """Make hwnd the active (foreground) window and raise it, as
        quick_test.py does before its screenshots: a copy draws nothing
        while it is not the active window (DisplayRenderer::BeginScene,
        0x004dd130, returns FALSE unless GetActiveWindow() is the game's
        window). The raise is asynchronous (SWP_ASYNCWINDOWPOS |
        SWP_NOACTIVATE); SetForegroundWindow on another thread's window
        does not wait for it. Windows allows the change because the
        foreground process is a copy being debugged, or the runner was
        started from the foreground console. Returns whether hwnd became
        the foreground window within wait seconds."""
        user32 = self.user32
        if user32.IsIconic(hwnd):
            user32.ShowWindowAsync(hwnd, 9)  # SW_RESTORE
        user32.SetWindowPos(hwnd, None, 0, 0, 0, 0, self.SWP_NOSIZE | self.SWP_NOMOVE | self.SWP_NOACTIVATE
                            | self.SWP_ASYNCWINDOWPOS)  # HWND_TOP
        user32.SetForegroundWindow(hwnd)
        until = time.time() + wait
        while user32.GetForegroundWindow() != hwnd:
            if time.time() >= until:
                return False
            time.sleep(0.05)
        return True

    def capture(self, hwnd, path, cancelled=lambda: False, scale=1.0, note=lambda text: None,
                began=lambda: None):
        """Screenshot the window's client area. Returns (fingerprint or None,
        method or None); the fingerprint is None for a blank picture.
        note(text) records each step for the timeline; began() is called
        once this screenshot has its turn (one copy at a time).

        - "screen area" (always first): quick_test.py's method. The copy is
          made the active window and raised (activate), and after
          DRAW_WAIT the screen under its client area is copied (BitBlt with
          SRCCOPY | CAPTUREBLT from the screen DC, physical pixels). A
          blank picture is taken once more after BLANK_RETRY_WAIT. This
          part never waits for the copy's thread and runs under
          capture_lock (or without it after waiting LOCK_WAIT).
        - Only when that is impossible (no screen DC, the copy did not
          become the active window, another window still covers it) or
          blank: "PrintWindow" (PW_CLIENTONLY | PW_RENDERFULLCONTENT) and
          "window DC" (BitBlt from the window's DC), drawn at the client
          size in the game's own units (physical / scale). A Direct3D
          window usually gives black here (with a window-DC copy, black
          and a white line along two edges), so these are kept only when
          is_blank, with at least 16 colours, says they are a picture.

        The blank check looks at the client area only (is_blank). When no
        method gives a picture the screen-area one is kept as
        "<method>, blank". The fallbacks may wait on the window's thread:
        run this on a CaptureJob. Nothing is written once cancelled() is
        true (the runner gave up on this shot)."""
        ctypes, user32, gdi32 = self.ctypes, self.user32, self.gdi32
        if not self.is_window(hwnd):
            began()
            return None, None
        client = self.client_rect(hwnd)
        if client is None or client[2] <= client[0] or client[3] <= client[1]:
            began()
            note("no client area")
            return None, None
        screen_size = (client[2] - client[0], client[3] - client[1])
        drawn_size = (max(1, int(round(screen_size[0] / scale))), max(1, int(round(screen_size[1] / scale))))

        def grab(size, source, draw):
            """Draw into a bitmap of size, compatible with the source DC;
            the pixels (top-down BGRX) or None."""
            width, height = size
            memory = gdi32.CreateCompatibleDC(source)
            bitmap = gdi32.CreateCompatibleBitmap(source, width, height)
            old = gdi32.SelectObject(memory, bitmap)
            try:
                drawn = bool(draw(memory, width, height))
            finally:
                gdi32.SelectObject(memory, old)
            header = struct.pack("<IiiHHIIiiII", 40, width, -height, 1, 32, 0, 0, 0, 0, 0, 0)
            info = ctypes.create_string_buffer(header + b"\0" * 16)
            pixels = ctypes.create_string_buffer(width * height * 4)
            read = drawn and gdi32.GetDIBits(memory, bitmap, 0, height, pixels, info, 0) == height
            gdi32.DeleteObject(bitmap)
            gdi32.DeleteDC(memory)
            return pixels.raw if read else None

        def screen_area(area):
            screen = user32.GetDC(None)
            if not screen:
                return None
            try:
                return grab(screen_size, screen, lambda memory, width, height: gdi32.BitBlt(
                    memory, 0, 0, width, height, screen, area[0], area[1], 0x00CC0020 | 0x40000000))
            finally:
                user32.ReleaseDC(None, screen)

        def from_window(draw):
            window_dc = user32.GetDC(hwnd)
            if not window_dc:
                return None
            try:
                return grab(drawn_size, window_dc, lambda memory, width, height: draw(memory, window_dc, width,
                                                                                    height))
            finally:
                user32.ReleaseDC(hwnd, window_dc)

        first_blank = covered_shot = None
        locked = self.capture_lock.acquire(timeout=LOCK_WAIT)
        began()
        try:
            if not locked:
                note("another copy's screenshot still had its turn after %.0f s; going ahead" % LOCK_WAIT)
            if cancelled() or not self.is_window(hwnd):
                return None, None
            active = self.activate(hwnd, self.ACTIVATE_WAIT)
            if not active:
                note("the window did not become the active window in %.1f s (Windows refused the change); "
                     "the copy draws only while active" % self.ACTIVATE_WAIT)
            time.sleep(self.DRAW_WAIT)
            for attempt in range(2):
                client = self.client_rect(hwnd) or client
                if (client[2] - client[0], client[3] - client[1]) != screen_size:
                    note("the client area changed size during the screenshot")
                    break
                covers = self.covering(hwnd, client)
                raw = screen_area(client)
                if raw is None:
                    note("screen area: copying the screen failed")
                    break
                if covers:
                    note("screen area: covered by %s" % ", ".join(covers[:3]))
                    name = "screen area (covered by %s)" % covers[0]
                    if is_blank(raw, screen_size[0], screen_size[1]):
                        first_blank = first_blank or (name + ", blank", raw, screen_size)
                    else:
                        covered_shot = (name, raw, screen_size)
                    break
                if not is_blank(raw, screen_size[0], screen_size[1]):
                    # An inactive copy shows an old frame: kept, not compared.
                    return self.keep(path, raw, screen_size,
                                     "screen area" if active else "screen area (not the active window)",
                                     cancelled, active)
                if first_blank is None:
                    first_blank = ("screen area, blank", raw, screen_size)
                if attempt == 0:
                    note("screen area: blank, again in %.1f s" % self.BLANK_RETRY_WAIT)
                    time.sleep(self.BLANK_RETRY_WAIT)
                    if cancelled() or not self.is_window(hwnd):
                        return None, None
                else:
                    note("screen area: blank")
        finally:
            if locked:
                self.capture_lock.release()

        fallbacks = [("PrintWindow", lambda: from_window(
                         lambda memory, _dc, _width, _height: user32.PrintWindow(hwnd, memory, 0x1 | 0x2))),
                     ("window DC", lambda: from_window(
                         lambda memory, dc, width, height: gdi32.BitBlt(memory, 0, 0, width, height, dc, 0, 0,
                                                                        0x00CC0020)))]
        for name, method in fallbacks:
            if cancelled() or not self.is_window(hwnd):
                return None, None
            raw = method()
            if raw is None:
                note("%s: failed" % name)
                continue
            if not is_blank(raw, drawn_size[0], drawn_size[1], min_colours=16):
                return self.keep(path, raw, drawn_size, name, cancelled, True)
            note("%s: blank" % name)
            if first_blank is None:
                first_blank = (name + ", blank", raw, drawn_size)
        # A covered screen area is kept as the picture but not compared:
        # it may show the covering window.
        last = covered_shot or first_blank
        if last is None:
            return None, None
        name, raw, size = last
        return self.keep(path, raw, size, name, cancelled, False)

    def keep(self, path, raw, size, name, cancelled, usable):
        """Write the picture; (fingerprint, method), the fingerprint None
        for a blank picture, so that picture_changing ignores it."""
        if cancelled():
            return None, None
        width, height = size
        self.qt.write_png(path, raw, width, height)
        return (self.qt.fingerprint(raw, width, height) if usable else None), name


def user_data_folder():
    """Documents\\Games\\LEGO Racers 2, where the game keeps its save and photos
    (BuildUserDataPath: CSIDL_PERSONAL)."""
    import ctypes

    buffer = ctypes.create_unicode_buffer(260)
    ctypes.windll.shell32.SHGetFolderPathW(None, 5, None, 0, buffer)
    return os.path.join(buffer.value, "Games", "LEGO Racers 2")


def snapshot(folder):
    files = {}
    for directory, _, names in os.walk(folder):
        for name in names:
            path = os.path.join(directory, name)
            try:
                stat = os.stat(path)
            except OSError:
                continue
            files[os.path.relpath(path, folder)] = (stat.st_size, stat.st_mtime_ns)
    return files


def resolve_stack(log, map_file=None, limit=14):
    """resolve_stack.py's named stack for a guard or crash log (the log's own
    lines when that fails), with a time limit."""
    command = [sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), "resolve_stack.py"), log]
    if map_file:
        command += ["--map", map_file]
    try:
        lines = subprocess.run(command, capture_output=True, text=True, errors="replace",
                               timeout=60).stdout.rstrip().splitlines()
    except (OSError, subprocess.SubprocessError):
        lines = []
    if not lines:
        try:
            with open(log, errors="replace") as f:
                lines = [line.rstrip() for line in f]
        except OSError:
            lines = []
    return lines[:limit]


class DebuggerThread(threading.Thread):
    """Attaches to one copy, runs its debug-event loop and detaches, all on
    this thread (Windows sends a process's debug events to the thread that
    called DebugActiveProcess, and only that thread may continue them or
    detach). Never touches a window. Reports to the main thread through
    messages: (time, kind, ...)."""

    EXCEPTION, CREATE_PROCESS, EXIT_PROCESS, LOAD_DLL = 1, 3, 5, 6
    DBG_CONTINUE, DBG_EXCEPTION_NOT_HANDLED = 0x00010002, 0x80010001

    def __init__(self, desktop, pid, process, crash_log, map_file=None):
        super().__init__(name="debugger-%d" % pid, daemon=True)
        self.d, self.pid, self.process, self.crash_log, self.map_file = desktop, pid, process, crash_log, map_file
        self.messages = queue.Queue()
        self.stop_requested = threading.Event()
        self.counts = collections.Counter()
        self.breakpoints = collections.Counter()

    def post(self, kind, *values):
        self.messages.put((time.time(), kind) + values)

    def run(self):
        try:
            self.loop()
        except Exception:
            self.post("error", traceback.format_exc().strip().splitlines()[-1])

    def loop(self):
        kernel32 = self.d.kernel32
        if not kernel32.DebugActiveProcess(self.pid):
            self.post("attach-failed", self.d.ctypes.get_last_error())
            return
        kernel32.DebugSetProcessKillOnExit(True)  # the copy dies if the runner does
        self.post("attached")
        event = self.d.ctypes.create_string_buffer(256)
        exited, stop_at = False, None
        try:
            while True:
                if stop_at is None and self.stop_requested.is_set():
                    stop_at = time.time() + DEBUGGER_STOP_WAIT
                if stop_at is not None and time.time() > stop_at:
                    break
                if not kernel32.WaitForDebugEvent(event, 100):
                    continue
                code, pid, tid = struct.unpack_from("<III", event, 0)
                self.counts[DEBUG_EVENT_NAMES.get(code, str(code))] += 1
                status = self.DBG_CONTINUE
                if code in (self.CREATE_PROCESS, self.LOAD_DLL):
                    handle = struct.unpack_from("<Q", event, 16)[0]
                    if handle:
                        kernel32.CloseHandle(handle)
                elif code == self.EXCEPTION:
                    exception, _, _, address = struct.unpack_from("<IIQQ", event, 16)
                    first_chance = struct.unpack_from("<I", event, 168)[0]
                    if self.d.qt.is_fatal(exception, address, first_chance):
                        self.crash(pid, tid, event, first_chance, address, exception)
                        continue
                    if exception in (BREAKPOINT, WX86_BREAKPOINT):
                        self.breakpoints[exception] += 1
                    else:
                        status = self.DBG_EXCEPTION_NOT_HANDLED
                elif code == self.EXIT_PROCESS:
                    exit_code = struct.unpack_from("<I", event, 16)[0]
                    kernel32.ContinueDebugEvent(pid, tid, status)
                    exited = True
                    self.post("exit", exit_code)
                    break
                kernel32.ContinueDebugEvent(pid, tid, status)
        finally:
            if not exited:
                self.post("detached", bool(kernel32.DebugActiveProcessStop(self.pid)))

    def crash(self, pid, tid, event, first_chance, address, exception=ACCESS_VIOLATION):
        """Record registers and stack, tell the main thread, end the copy,
        then name the stack (the copy is already gone by then)."""
        info = struct.unpack_from("<QQ", event, 48)
        try:
            self.d.qt.record_crash(self.process, tid, info, first_chance, address, self.crash_log, exception)
        except Exception as error:
            self.post("note", "crash record failed: %s" % error)
        self.post("crash", address, first_chance, self.d.qt.exception_name(exception))  # before the copy ends: see Runner.step_running
        self.d.terminate(self.process)
        self.d.kernel32.ContinueDebugEvent(pid, tid, self.DBG_CONTINUE)
        self.post("crash-stack", resolve_stack(self.crash_log, self.map_file))


class CaptureJob(threading.Thread):
    """One screenshot on its own thread: PrintWindow can wait for the
    window's thread, which never answers while the copy is frozen."""

    def __init__(self, desktop, hwnd, path, label, scale=1.0, timeline=None):
        super().__init__(name="capture-%s" % label, daemon=True)
        self.d, self.hwnd, self.path, self.label = desktop, hwnd, path, label
        self.scale, self.timeline = scale, timeline
        self.done = threading.Event()
        self.abandoned = False
        self.result, self.error, self.duration = (None, None), None, None
        self.created_at = time.time()
        self.started_at = None  # its turn (after the other copies' screenshots)

    def overdue(self, timeout):
        """Running longer than timeout since its turn, or still waiting for
        its turn after LOCK_WAIT plus timeout."""
        if self.started_at is None:
            return time.time() - self.created_at >= LOCK_WAIT + timeout
        return time.time() - self.started_at >= timeout

    def note(self, text):
        if self.timeline is not None:
            self.timeline.add("screenshot %s: %s" % (self.label, text))

    def begin(self):
        if self.started_at is None:
            self.started_at = time.time()
            waited = self.started_at - self.created_at
            if waited >= 0.5:
                self.note("waited %.1f s for its turn" % waited)

    def run(self):
        try:
            self.result = self.d.capture(self.hwnd, self.path, lambda: self.abandoned, self.scale, self.note,
                                         self.begin)
        except Exception as error:  # a failed screenshot must not stop the other copies
            self.error = "%s: %s" % (type(error).__name__, error)
        finally:
            self.begin()
            self.duration = time.time() - self.started_at
            self.done.set()


class ExplorerLauncher:
    """Starts a copy as quick_test does (Explorer runs a .cmd that sets
    TMP/TEMP and starts the game from the installation folder) and finds its
    process by image name."""

    def __init__(self, desktop, install, exe):
        self.d, self.install, self.exe = desktop, install, exe
        self.image = os.path.basename(exe)

    def start(self, instance):
        wrapper = instance.write_wrapper(self.install, self.exe)
        known = self.d.game_pids(self.image)
        instance.known_pids = known if known is not None else (self.d.game_pids(self.image) or set())
        subprocess.Popen(["explorer.exe", wrapper])

    def poll(self, instance, claimed):
        """("pid", pid) once the copy is found, ("ended", detail) when the
        wrapper saw it end first, else (None, None)."""
        pids = self.d.game_pids(self.image)
        if pids:
            new = pids - instance.known_pids - claimed
            if new:
                return "pid", min(new)
        if os.path.exists(instance.exit_file):
            with open(instance.exit_file, errors="replace") as f:
                code = f.read().strip()
            if code:
                return "ended", "the game ended before it was found running, code %s" % code
        return None, None

    def abandon(self, instance, claimed):
        """Close a copy that started after all but was never found."""
        for pid in (self.d.game_pids(self.image) or set()) - instance.known_pids - claimed:
            process = self.d.open_process(pid)
            self.d.terminate(process)
            self.d.close(process)


class HookLauncher(ExplorerLauncher):
    """As ExplorerLauncher, but the copy is found by the process id in its
    own test log (/testlog), not by image name: other copies of the game,
    even a fullscreen one started elsewhere, are never taken for it."""

    def start(self, instance):
        wrapper = instance.write_wrapper(self.install, self.exe)
        instance.known_pids = set()
        subprocess.Popen(["explorer.exe", wrapper])

    def poll(self, instance, claimed):
        summary = testhooks.summarize(testhooks.read_log(instance.test_log))
        if summary["pid"] and summary["pid"] not in claimed:
            return "pid", summary["pid"]
        if os.path.exists(instance.exit_file):
            with open(instance.exit_file, errors="replace") as f:
                code = f.read().strip()
            if code:
                return "ended", "the game ended before it was found running, code %s" % code
        return None, None

    def abandon(self, instance, claimed):
        pid = testhooks.summarize(testhooks.read_log(instance.test_log))["pid"]
        if pid and pid not in claimed:
            process = self.d.open_process(pid)
            self.d.terminate(process)
            self.d.close(process)


class Instance:
    """One case: its launch, its process and what was seen."""

    def __init__(self, name, arguments, slot, tile, out, extra_args, hooks=None):
        self.name, self.arguments, self.slot, self.tile = name, arguments, slot, tile
        self.folder = os.path.join(out, name)
        self.temp = os.path.join(self.folder, "temp")
        self.guard_log = os.path.join(self.temp, "lr2-unfinished.log")
        self.crash_log = os.path.join(self.folder, "lr2-crash.log")
        self.exit_file = os.path.join(self.temp, "lr2-exit.txt")
        self.test_log = os.path.join(self.temp, testhooks.LOG_NAME)
        if hooks is not None:
            hooks = dict(hooks, savedir=testhooks.savedir_name(self.temp))
        self.hooks = hooks
        self.summary = None
        self.picture = None
        self.progress = ""
        self.next_log_read = 0.0
        self.last_log_size = -1
        self.last_log_change = None
        self.stall_warned = False
        self.game_args = game_arguments(arguments, tile, extra_args, hooks)
        self.tag = "lr2-parallel %s" % name
        self.timeline = None
        self.state = "waiting"
        self.started = None
        self.known_pids = set()
        self.next_poll = 0.0
        self.pid = None
        self.process = None
        self.debugger = None
        self.attached = False
        self.attach_warned = False
        self.hwnd = None
        self.window_seen = False  # a game window was found at some point
        self.box = window_box(tile, (0, 0))
        self.window_rect = self.client_rect = self.measured_scale = None
        self.screen_checked = False
        self.console_hidden = False
        self.shots_left = []
        self.shots, self.fingerprints = [], []
        self.methods = collections.Counter()
        self.capture = None
        self.hung_captures = []
        self.stop_started = self.end_started = None
        self.killed = False
        self.outcome, self.detail, self.stack, self.warnings = None, "", [], []
        self.stop_reason = None
        self.debug_events = {}
        os.makedirs(self.temp, exist_ok=True)
        for stale in (self.guard_log, self.crash_log, self.exit_file, self.test_log):
            if os.path.exists(stale):
                os.remove(stale)
        if hooks is not None:
            testhooks.prepare_user_folder(testhooks.savedir_name(self.temp))
            for old in testhooks.shot_files(self.temp):
                os.remove(old)
            _, script = split_input_script(arguments)
            if script:
                with open(script, encoding="utf-8") as source:
                    text = source.read()
                with open(os.path.join(self.temp, testhooks.SCRIPT_NAME), "w", encoding="ascii") as target:
                    target.write(text.replace(";", "\n") + "\n")

    def write_wrapper(self, install, exe):
        wrapper = os.path.join(self.temp, "lr2-parallel-run.cmd")
        lines = ["@echo off", "title %s" % self.tag, 'set "TMP=%s"' % self.temp, 'set "TEMP=%s"' % self.temp,
                 'set "%s=%s"' % (testhooks.SAVEDIR_BASE_VARIABLE, testhooks.savedir_base()),
                 'cd /d "%s"' % install, 'start /wait "" "%s" %s' % (exe, self.game_args),
                 'echo %%errorlevel%% > "%s"' % self.exit_file]
        with open(wrapper, "w", encoding="ascii") as f:
            f.write("\r\n".join(lines) + "\r\n")
        return wrapper

    def elapsed(self):
        return time.time() - self.started if self.started else 0.0

    def breakpoint_hits(self):
        """DebugBreak calls after the attach (the first native breakpoint is
        the attach itself); WOW64 reports a 32-bit int 3 as 0x4000001F."""
        if self.debugger is None:
            return 0
        return max(0, self.debugger.breakpoints[BREAKPOINT] - 1) + self.debugger.breakpoints[WX86_BREAKPOINT]

    def result(self):
        method = None
        if self.methods:
            method = ", ".join("%s x%d" % item for item in self.methods.most_common())
        warnings = list(self.warnings)
        hits = self.breakpoint_hits()
        if hits:
            warnings.append("DebugBreak hit %d time(s) (a file held by another copy?)" % hits)
        if self.methods and all("blank" in name or "covered" in name or "not the active" in name
                                for name in self.methods):
            warnings.append("no screenshot showed the game's picture (blank or covered; see the timeline)")
        return {
            "name": self.name, "arguments": self.arguments, "game_arguments": self.game_args,
            "outcome": self.outcome or "aborted", "detail": self.detail,
            "seconds": round(self.elapsed(), 1),
            "picture": self.picture if self.picture is not None else picture_changing(self.fingerprints),
            "progress": self.progress, "test_log": self.test_log if self.hooks is not None else None,
            "test_summary": {key: value for key, value in (self.summary or {}).items()
                             if key in ("pid", "last_time", "states", "guard", "exit", "keys", "max_lap",
                                        "race_states", "drawn_frames", "device_lost", "last")},
            "screenshots": [path for path in self.shots if os.path.exists(path)],
            "capture_method": method, "stack": self.stack, "warnings": warnings,
            "pid": self.pid, "temp_folder": self.temp, "tile": list(self.tile),
            "window_rect": list(self.window_rect) if self.window_rect else None,
            "expected_window_rect": list(self.box),
            "client_rect": list(self.client_rect) if self.client_rect else None,
            "measured_scale": self.measured_scale,
            "stop_reason": self.stop_reason, "killed": self.killed,
            "debug_events": dict(self.debug_events),
            "timeline": [list(event) for event in self.timeline.items()] if self.timeline else [],
        }

    def write_timeline(self):
        lines = ["case: %s" % self.name, "arguments: %s" % self.arguments, "game arguments: %s" % self.game_args,
                 "outcome: %s%s" % (self.outcome or "aborted", (" (%s)" % self.detail) if self.detail else ""), ""]
        lines += format_timeline(self.timeline.items() if self.timeline else [])
        with open(os.path.join(self.folder, "timeline.txt"), "w", encoding="utf-8") as f:
            f.write("\n".join(lines) + "\n")


class Runner:
    """Starts the cases, watches them and ends them. Only this (main) thread
    makes decisions; it never makes a call that can wait on a copy."""

    def __init__(self, desktop, args, cases, tiles, launcher, monitors=(), frame=(16, 39), scale=1.0):
        """tiles and frame are in game units; scale is the game's physical
        pixels per game unit (plan_layout); monitors are physical."""
        self.d, self.args, self.launcher = desktop, args, launcher
        self.pending = collections.deque(cases)
        self.total = len(cases)
        self.tiles = tiles
        self.frame = frame
        self.scale = scale
        self.screen = [monitor["monitor"] for monitor in monitors]
        self.free_slots = list(range(len(tiles)))
        self.active = []
        self.launching = None
        self.results = []
        self.shot_times = sorted(float(t) for t in args.shots.split(",") if t.strip())
        self.window_timeout = getattr(args, "window_timeout", WINDOW_TIMEOUT)
        self.capture_timeout = getattr(args, "capture_timeout", CAPTURE_TIMEOUT)
        self.use_debugger = not getattr(args, "no_debugger", False)
        self.hooks = None
        if getattr(args, "hooks", False):
            self.hooks = {"shot_times": self.shot_times, "seconds": args.seconds}
        self.map_file = getattr(args, "map", None)
        self.on_result = None
        self.error = None
        self.started = None
        self.last_status = self.last_display_check = 0.0
        self.display_changes = []
        self.by_pid, self.consoles = {}, []

    def log(self, instance, text, when=None, live=True):
        seconds = instance.timeline.add(text, when)
        if live:
            print("%-18s %6.1f s  %s" % (instance.name, seconds, text), flush=True)

    # Main loop ---------------------------------------------------------------

    def run(self, deadline):
        self.started = time.time()
        try:
            while self.pending or self.active:
                if time.time() > deadline:
                    self.kill_all("the whole run passed --max-minutes")
                    break
                if self.launching is None and self.pending and self.free_slots:
                    self.start_next()
                if any(instance.state != "launching" for instance in self.active):
                    self.by_pid, self.consoles = self.d.windows()
                for instance in list(self.active):
                    self.step(instance)
                self.status()
                time.sleep(TICK)
        except KeyboardInterrupt:
            self.kill_all("interrupted")
        except Exception:
            self.error = traceback.format_exc()
            print(self.error, flush=True)
            self.kill_all("runner error")
        finally:
            if self.active or self.pending:
                self.kill_all("runner stopped")
        order = {name: index for index, (name, _) in enumerate(self.args.case_order)}
        self.results.sort(key=lambda result: order.get(result["name"], len(order)))
        return self.results

    def check_display(self):
        """Warn when the monitors change during the run: a fullscreen copy of
        the game started elsewhere switches the display mode (the first
        parallel run tiled for a 3072 x 1688 work area, then the primary
        monitor became 1024 x 768 and a window at y 844 was off every
        monitor)."""
        try:
            monitors = self.d.monitors()
        except Exception:
            return
        screen = [monitor["monitor"] for monitor in monitors]
        if monitors and sorted(screen) != sorted(self.screen):
            primary = [monitor["monitor"] for monitor in monitors if monitor["primary"]]
            warning = ("%.0f s into the run the monitors changed from %s to %s (primary now %s; a fullscreen "
                       "game elsewhere?); windows may be off-screen"
                       % (time.time() - self.started, self.screen, screen, primary[0] if primary else "?"))
            print("warning: " + warning, flush=True)
            self.display_changes.append(warning)
            self.screen = screen
            for instance in self.active:
                instance.screen_checked = False

    def status(self):
        now = time.time()
        if now - self.last_display_check >= 2.0:
            self.last_display_check = now
            self.check_display()
        if now - self.last_status < STATUS_EVERY:
            return
        self.last_status = now
        running = ", ".join("%s %s %.0f s" % (instance.name, instance.state, instance.elapsed())
                            for instance in self.active)
        failed = sum(1 for result in self.results if case_failures(result, self.args.allow_frozen))
        print("[%5.0f s] running: %s | done %d (%d failed) | waiting %d" % (
            now - self.started, running or "-", len(self.results), failed, len(self.pending)), flush=True)

    def step(self, instance):
        if instance.state == "launching":
            self.step_launch(instance)
        elif instance.state == "running":
            self.step_running(instance)
        elif instance.state == "stopping":
            self.step_stopping(instance)
        elif instance.state == "ending":
            self.step_ending(instance)

    def claimed(self):
        return {instance.pid for instance in self.active if instance.pid}

    # Launching -------------------------------------------------------------

    def start_next(self):
        name, arguments = self.pending.popleft()
        slot = self.free_slots.pop(0)
        instance = Instance(name, arguments, slot, self.tiles[slot], self.args.out, self.args.extra_args,
                            self.hooks)
        instance.box = to_physical(window_box(instance.tile, self.frame), self.scale)
        instance.started = time.time()
        instance.timeline = Timeline(instance.started)
        instance.shots_left = list(self.shot_times) if self.hooks is None else []
        instance.state = "launching"
        self.active.append(instance)
        self.launching = instance
        self.log(instance, "launch: %s" % instance.game_args)
        try:
            self.launcher.start(instance)
        except Exception as error:
            instance.outcome, instance.detail = "no-start", "launch failed: %s" % error
            self.log(instance, instance.detail)
            self.launching = None
            self.finish(instance)

    def step_launch(self, instance):
        now = time.time()
        if now < instance.next_poll:
            return
        instance.next_poll = now + 0.3
        kind, value = self.launcher.poll(instance, self.claimed())
        if kind == "pid":
            self.launching = None
            instance.pid = value
            self.log(instance, "process found: pid %d" % value)
            instance.process = self.d.open_process(value)
            if not instance.process:
                instance.outcome = "no-start"
                instance.detail = "OpenProcess(%d) failed: %d" % (value, self.d.ctypes.get_last_error())
                self.log(instance, instance.detail)
                self.finish(instance)
                return
            instance.state = "running"
            if self.use_debugger:
                instance.debugger = DebuggerThread(self.d, value, instance.process, instance.crash_log, self.map_file)
                instance.debugger.start()
                self.log(instance, "debugger thread started", live=False)
        elif kind == "ended":
            self.launching = None
            instance.outcome, instance.detail = "exit", value
            self.log(instance, value)
            self.finish(instance)
        elif instance.elapsed() > LAUNCH_TIMEOUT:
            self.launching = None
            instance.outcome, instance.detail = "no-start", "no game process within %d s" % LAUNCH_TIMEOUT
            self.log(instance, instance.detail)
            self.launcher.abandon(instance, self.claimed())
            self.finish(instance)

    # Watching --------------------------------------------------------------

    def drain(self, instance):
        """Handle what the copy's debugger thread reported."""
        debugger = instance.debugger
        while debugger is not None:
            try:
                message = debugger.messages.get_nowait()
            except queue.Empty:
                return
            when, kind, values = message[0], message[1], message[2:]
            if kind == "attached":
                instance.attached = True
                self.log(instance, "debugger attached", when)
            elif kind == "attach-failed":
                self.log(instance, "debugger attach failed: error %d" % values[0], when)
                if instance.state == "running":
                    self.stop(instance, "no-attach", "debugger attach failed: %d" % values[0], shot=False)
            elif kind == "crash":
                address, first_chance, name = values
                self.log(instance, "%s at 0x%08x (first chance %d); the debugger thread ends the copy"
                         % (name, address, first_chance), when)
                if instance.state in ("running", "stopping"):
                    instance.outcome, instance.detail = "crash", "%s at 0x%08x" % (name, address)
                    instance.stop_reason = "crash"
                    instance.killed = True
                    self.end(instance)
            elif kind == "crash-stack":
                instance.stack = values[0]
                self.log(instance, "crash stack named", when, live=False)
            elif kind == "exit":
                self.log(instance, "exit-process debug event, code 0x%x" % values[0], when)
                if instance.state == "running":
                    self.ended_itself(instance, values[0], when)
            elif kind == "detached":
                self.log(instance, "debugger detached" if values[0] else "debugger detach failed", when, live=False)
            elif kind == "note":
                self.log(instance, values[0], when)
            elif kind == "error":
                instance.warnings.append("debugger thread error: %s" % values[0])
                self.log(instance, "debugger thread error: %s" % values[0], when)

    def step_running(self, instance):
        self.drain(instance)
        if instance.state != "running":
            return
        elapsed = instance.elapsed()
        if instance.debugger and not instance.attached and not instance.attach_warned \
                and elapsed > LAUNCH_TIMEOUT + ATTACH_WARNING:
            instance.attach_warned = True
            instance.warnings.append("the debugger had not attached after %.0f s" % elapsed)
            self.log(instance, "debugger not attached yet")
        if self.d.has_exited(instance.process):
            self.drain(instance)  # a crash is posted before the copy is ended
            if instance.state == "running":
                code = self.d.exit_code(instance.process)
                self.log(instance, "process ended: code 0x%x" % code)
                self.ended_itself(instance, code)
            return
        windows = self.by_pid.get(instance.pid, [])
        if instance.hwnd is not None and not self.d.is_window(instance.hwnd):
            self.log(instance, "window 0x%x gone" % instance.hwnd)
            instance.hwnd = None
        if instance.hwnd is None:
            hwnd = self.d.main_window(windows)
            if hwnd:
                self.window_found(instance, hwnd)
        if window_missing(instance.window_seen, elapsed, self.window_timeout):
            self.stop(instance, "no-window", "no game window %.0f s after the launch (stuck in start-up)"
                      % self.window_timeout, shot=False)
            return
        if instance.hwnd is not None and not instance.screen_checked and elapsed > 2.0:
            self.check_on_screen(instance)
        if not instance.console_hidden and elapsed < LAUNCH_TIMEOUT:
            for hwnd, title in self.consoles:
                if instance.tag in title:
                    instance.console_hidden = self.d.minimize_async(hwnd)
        self.poll_capture(instance)
        while instance.shots_left and elapsed >= instance.shots_left[0]:
            self.start_capture(instance, "%03ds" % instance.shots_left.pop(0))
        if os.path.exists(instance.guard_log) and os.path.getsize(instance.guard_log) > 0:
            self.stop(instance, "guard", "", shot=True)
            return
        text = self.d.dialog_text(windows)
        if text:
            self.stop(instance, "dialog", text, shot=True)
            return
        if self.hooks is not None:
            self.read_test_log(instance)
            summary = instance.summary
            if summary and summary["crash"] and not instance.attached:
                self.hooked_crash(instance)
                self.stop(instance, "crash", instance.detail, shot=False)
                return
            limit = self.args.seconds + HOOK_GRACE
            if elapsed >= limit:
                self.stop(instance, "stalled", "did not end itself at %g test seconds; the test log stopped at "
                          "%.1f" % (self.args.seconds, summary["last_time"] if summary else 0.0), shot=False)
            return
        if elapsed >= self.args.seconds:
            self.stop(instance, "ok", "", shot=True)

    def ended_itself(self, instance, code, when=None):
        """The copy ended without being stopped: judge it (exit_outcome)."""
        if self.hooks is not None:
            self.read_test_log(instance, force=True)
        outcome, detail = exit_outcome(code, instance.summary, self.hooks is not None)
        if outcome == "crash" and detail is None:
            self.hooked_crash(instance)
        else:
            instance.outcome, instance.detail = outcome, detail
            instance.stop_reason = "exitafter" if outcome == "ok" else outcome
            if outcome == "ok":
                self.log(instance, "the copy ended itself at %g test seconds (/exitafter)" % self.args.seconds, when)
        self.end(instance)

    def read_test_log(self, instance, force=False):
        """Hooks: re-read the copy's test log (at most once a second)."""
        now = time.time()
        if not force and now < instance.next_log_read:
            return
        instance.next_log_read = now + 1.0
        try:
            size = os.path.getsize(instance.test_log)
        except OSError:
            size = -1
        if size != instance.last_log_size:
            instance.last_log_size = size
            instance.last_log_change = now
            instance.summary = testhooks.summarize(testhooks.read_log(instance.test_log))
        elif instance.last_log_change and now - instance.last_log_change > STALL_WARNING \
                and not instance.stall_warned:
            instance.stall_warned = True
            warning = "no test log line for %.0f s (loading, a dialog, or hung)" % (now - instance.last_log_change)
            instance.warnings.append(warning)
            self.log(instance, warning)

    def hooked_crash(self, instance):
        crash = instance.summary["crash"]
        with open(instance.crash_log, "w") as f:
            f.write(testhooks.crash_log_text(crash))
        instance.outcome = "crash"
        instance.detail = "exception %s at %s (from the test log)" % (crash.get("code"), crash.get("addr"))
        instance.stop_reason = "crash"
        instance.stack = resolve_stack(instance.crash_log, self.map_file, 14)
        self.log(instance, instance.detail)

    def collect_hooked_results(self, instance):
        """Hooks: the shots the copy saved (as PNG beside the case), whether
        the picture changed, how far it got, and warnings from its log."""
        self.read_test_log(instance, force=True)
        summary = instance.summary or testhooks.summarize([])
        captures = summary["captures"]
        # Compared before the BMPs are converted (bmp_to_png deletes them).
        instance.picture = testhooks.picture_changed(testhooks.distinct_frames(captures))
        for _, path in captures:
            if not path or not os.path.exists(path):
                continue
            label = os.path.splitext(os.path.basename(path))[0].replace("shot-", "")
            png = os.path.join(instance.folder, "%s-%s.png" % (instance.name, label))
            try:
                testhooks.bmp_to_png(path, png)
                instance.shots.append(png)
                instance.methods["in-game capture"] += 1
            except (OSError, ValueError) as error:
                instance.warnings.append("could not convert %s: %s" % (path, error))
        instance.progress = hooked_progress(summary)
        if summary["device_lost"]:
            instance.warnings.append("Direct3D device lost (another program had a fullscreen display): frames "
                                     "were not drawn while it was")
        for failure in summary["capture_failures"]:
            instance.warnings.append("capture %s failed (%s)" % (failure.get("name", "?"), failure.get(
                "reason", failure.get("hr", "?"))))
        for error in summary["errors"]:
            instance.warnings.append("test hook error: %s" % " ".join("%s=%s" % item for item in error.items()))
        if summary["exit"] is None and instance.outcome == "ok":
            instance.warnings.append("the test log has no exit line")

    def window_found(self, instance, hwnd):
        instance.hwnd = hwnd
        instance.window_seen = True
        rect = self.d.window_rect(hwnd)
        instance.window_rect = rect
        self.log(instance, "game window 0x%x at %s (physical; expected %s)" % (hwnd, rect, instance.box))
        x, y = instance.box[0], instance.box[1]
        if rect and (abs(rect[0] - x) > 2 or abs(rect[1] - y) > 2):
            if self.d.move_async(hwnd, x, y):
                self.log(instance, "window move to %d, %d queued (SWP_ASYNCWINDOWPOS)" % (x, y))

    def check_on_screen(self, instance):
        instance.screen_checked = True
        rect = self.d.window_rect(instance.hwnd)
        if rect is None:
            return
        instance.window_rect = rect
        client = self.d.client_rect(instance.hwnd)
        if client and instance.tile[2] > 0:
            instance.client_rect = client
            instance.measured_scale = round((client[2] - client[0]) / float(instance.tile[2]), 3)
            self.log(instance, "window %s, client area %s (physical): %.2f physical pixels per game pixel"
                     % (rect, client, instance.measured_scale))
            if abs(instance.measured_scale - self.scale) > 0.03 * self.scale:
                warning = ("the game is drawn at %.2f physical pixels per game pixel, the layout assumed %.2f "
                           "(tiles may overlap; see --game-scale)" % (instance.measured_scale, self.scale))
                instance.warnings.append(warning)
                self.log(instance, warning)
        if self.screen:
            fraction = visible_fraction(rect, self.screen)
            if fraction < 0.999:
                warning = "window at %s is only %d%% on a monitor" % (rect, int(fraction * 100))
                instance.warnings.append(warning)
                self.log(instance, warning)

    # Screenshots -------------------------------------------------------------

    def start_capture(self, instance, label):
        if self.hooks is not None:
            return  # the copy saves its own frames (/capture)
        if instance.hwnd is None:
            self.log(instance, "screenshot %s skipped: no window" % label)
            instance.fingerprints.append(None)
            return
        if instance.capture is not None or any(job.is_alive() for job in instance.hung_captures):
            self.log(instance, "screenshot %s skipped: an earlier one has not returned" % label)
            instance.fingerprints.append(None)
            return
        path = os.path.join(instance.folder, "%s-%s.png" % (instance.name, label))
        instance.capture = CaptureJob(self.d, instance.hwnd, path, label, self.scale, instance.timeline)
        instance.capture.start()

    def poll_capture(self, instance, give_up=False):
        job = instance.capture
        if job is None:
            return
        if job.done.is_set():
            instance.capture = None
            fingerprint, method = job.result
            instance.fingerprints.append(fingerprint)
            if method:
                instance.methods[method] += 1
                instance.shots.append(job.path)
                self.log(instance, "screenshot %s: %s, %.2f s" % (job.label, method, job.duration), live=False)
            else:
                detail = job.error or "no method gave a picture"
                self.log(instance, "screenshot %s failed after %.2f s: %s" % (job.label, job.duration, detail))
                if job.error:
                    instance.warnings.append("screenshot %s failed: %s" % (job.label, job.error))
        elif give_up or job.overdue(self.capture_timeout):
            instance.capture = None
            job.abandoned = True
            instance.hung_captures.append(job)
            instance.fingerprints.append(None)
            warning = ("screenshot %s did not return in %.0f s (the window is not answering)"
                       % (job.label, time.time() - (job.started_at or job.created_at)))
            instance.warnings.append(warning)
            self.log(instance, warning)

    # Ending ----------------------------------------------------------------

    def stop(self, instance, outcome, detail, shot):
        """Start ending a running copy: a last screenshot (at most
        --capture-timeout), then TerminateProcess."""
        instance.outcome, instance.detail, instance.stop_reason = outcome, detail, outcome
        self.log(instance, "stop: %s%s" % (outcome, (" (%s)" % detail) if detail else ""))
        instance.state = "stopping"
        instance.stop_started = time.time()
        if shot:
            self.poll_capture(instance)
            self.start_capture(instance, "end")

    def step_stopping(self, instance):
        self.drain(instance)
        if instance.state != "stopping":
            return
        job = instance.capture
        if job is not None and not job.done.is_set() and not job.overdue(self.capture_timeout):
            return
        self.poll_capture(instance)
        self.kill(instance)

    def kill(self, instance):
        done, error = self.d.terminate(instance.process)
        if instance.process:
            text = describe_terminate(done, error, self.d.has_exited(instance.process))
            if text:
                self.log(instance, text)
        instance.killed = instance.killed or done
        self.end(instance)

    def end(self, instance):
        """The copy is ending (killed, crashed or exited): wait for the
        process and its debugger thread, at most END_WAIT."""
        instance.state = "ending"
        instance.end_started = time.time()
        if instance.debugger is not None:
            instance.debugger.stop_requested.set()

    def step_ending(self, instance, force=False):
        self.drain(instance)
        dead = not instance.process or self.d.has_exited(instance.process)
        debugger_done = instance.debugger is None or not instance.debugger.is_alive()
        limit = CRASH_END_WAIT if instance.outcome == "crash" else END_WAIT
        waited = time.time() - instance.end_started
        if not (dead and debugger_done) and waited < limit and not force:
            return
        self.drain(instance)
        if not dead:
            self.d.terminate(instance.process)
            instance.warnings.append("the process was still there %.0f s after TerminateProcess" % waited)
            self.log(instance, "process still there after %.0f s" % waited)
        if not debugger_done:
            instance.warnings.append("the debugger thread had not ended after %.0f s" % waited)
            self.log(instance, "debugger thread still running after %.0f s" % waited)
        if dead:
            self.log(instance, "process gone", live=False)
        self.finish(instance)

    def finish(self, instance):
        if instance.capture is not None:
            self.poll_capture(instance, give_up=not instance.capture.done.is_set())
        if self.hooks is not None and instance.started is not None:
            try:
                self.collect_hooked_results(instance)
            except Exception as error:  # a report must still be written
                instance.warnings.append("could not read the test log: %s" % error)
            if instance.outcome in WATCH_OUTCOMES:
                code = None
                if instance.process and self.d.has_exited(instance.process):
                    code = self.d.exit_code(instance.process)
                settled = settled_outcome(instance.outcome, code, instance.summary, True)
                if settled != instance.outcome:
                    self.log(instance, "the copy ended itself at /exitafter (exit code 0, test log exit line): "
                                       "%s overruled, outcome ok" % instance.outcome)
                    instance.warnings.append("the runner stopped it as %s (%s), but the copy had ended itself "
                                             "at /exitafter" % (instance.outcome, instance.detail))
                    instance.outcome, instance.detail, instance.stop_reason = "ok", "", "exitafter"
        if instance.outcome == "guard":
            try:
                with open(instance.guard_log, errors="replace") as f:
                    instance.detail = f.readline().strip()
            except OSError:
                pass
            instance.stack = resolve_stack(instance.guard_log, self.map_file, 12)
        if instance.debugger is not None:
            instance.debug_events = dict(instance.debugger.counts)
            if instance.debug_events:
                self.log(instance, "debug events: " + ", ".join(
                    "%s %d" % item for item in sorted(instance.debug_events.items())), live=False)
            breakpoints = instance.debugger.breakpoints
            if breakpoints:
                self.log(instance, "breakpoints: %d native (the first is the attach), %d WOW64" % (
                    breakpoints[BREAKPOINT], breakpoints[WX86_BREAKPOINT]), live=False)
        if instance.debugger is None or not instance.debugger.is_alive():
            self.d.close(instance.process)  # the debugger thread may still use it otherwise
        instance.process = None
        instance.state = "done"
        self.log(instance, "finished: %s%s" % (instance.outcome or "aborted",
                                               ", killed by the runner" if instance.killed else ""), live=False)
        if instance in self.active:
            self.active.remove(instance)
        if self.launching is instance:
            self.launching = None
        result = instance.result()
        self.results.append(result)
        if not case_failures(result, self.args.allow_frozen) and not getattr(self.args, "keep_files", False):
            # A passed case keeps its PNG shots and timeline; its TEMP folder
            # (test log, guard log, BMPs) and its user folder go, to save disk.
            shutil.rmtree(instance.temp, ignore_errors=True)
            if instance.hooks is not None and instance.hooks.get("savedir"):
                testhooks.remove_user_folder(instance.hooks["savedir"])
        self.free_slots.append(instance.slot)
        self.free_slots.sort()
        try:
            instance.write_timeline()
        except OSError as error:
            print("could not write the timeline of %s: %s" % (instance.name, error), flush=True)
        print("done   %-16s %-9s %4.0f s  picture %s%s" % (
            result["name"], result["outcome"], result["seconds"], result["picture"],
            ("  (" + result["detail"] + ")") if result["detail"] else ""), flush=True)
        if self.on_result is not None:
            try:
                self.on_result(self.results, False)
            except Exception as error:
                print("could not write the partial report: %s" % error, flush=True)

    def kill_all(self, reason):
        """End every copy now (TerminateProcess, no screenshots) and mark the
        cases that did not start. Waits at most END_WAIT for the copies."""
        print("stopping every copy: %s" % reason, flush=True)
        for instance in list(self.active):
            if instance.state == "launching":
                instance.outcome, instance.detail = "aborted", reason
                self.log(instance, "aborted while launching: %s" % reason)
                self.launcher.abandon(instance, self.claimed())
                self.finish(instance)
            elif instance.state in ("running", "stopping"):
                if instance.state == "running" or instance.outcome is None:
                    instance.outcome, instance.detail, instance.stop_reason = "aborted", reason, "aborted"
                self.log(instance, "aborted: %s" % reason)
                self.poll_capture(instance, give_up=True)
                self.kill(instance)
        until = time.time() + END_WAIT
        while self.active and time.time() < until:
            for instance in list(self.active):
                self.step_ending(instance)
            time.sleep(TICK)
        for instance in list(self.active):
            self.step_ending(instance, force=True)
        while self.pending:
            name, arguments = self.pending.popleft()
            self.results.append({"name": name, "arguments": arguments, "outcome": "not-run", "detail": reason,
                                 "seconds": 0.0, "picture": "unknown", "screenshots": [], "stack": [],
                                 "warnings": [], "timeline": []})


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--jobs", type=int, default=4, help="copies of the game at once (default 4)")
    parser.add_argument("--seconds", type=float, default=DEFAULT_SECONDS, help="length of each case (default 65)")
    parser.add_argument("--shots", default=DEFAULT_SHOTS, help="screenshot times in seconds (default 10,30,60)")
    parser.add_argument("--cases-file", help="extra cases, one 'name | game arguments' per line")
    parser.add_argument("--no-default", action="store_true", help="skip the standard 29 cases")
    parser.add_argument("--only", action="append", default=[], help="keep cases whose name contains this text")
    parser.add_argument("--extra-args", default="", help='added to every case (/nomusic is added unless --music)')
    parser.add_argument("--music", action="store_true",
                        help="do not add /nomusic (copies that want the same music file hang: see the notes)")
    parser.add_argument("--out", help="output folder (default <work>\\lr2-parallel\\<date-time>; <work> is "
                        "%%LR2_WORK_DIR%%, else E:\\lr2-work when it exists, else %%TEMP%%)")
    parser.add_argument("--keep-files", action="store_true",
                        help="keep every case's TEMP folder and user folder, and earlier runs in the default "
                             "output folder (normally only failed cases' files and the latest run are kept)")
    parser.add_argument("--exe", default="rebuild", help="'rebuild' (default) or a path to a rebuilt executable")
    parser.add_argument("--map", help="linker map for naming stacks (default: legoracers2.map beside the exe)")
    parser.add_argument("--client-width", type=int, default=640, help="largest window client width (default 640)")
    parser.add_argument("--game-scale", type=float,
                        help="physical pixels per game pixel, instead of the prediction from the DPI settings")
    parser.add_argument("--max-minutes", type=float, default=0.0,
                        help="stop everything after this long (default: from the case count)")
    parser.add_argument("--window-timeout", type=float, default=WINDOW_TIMEOUT,
                        help="end a copy with no game window this long after its launch (default 45)")
    parser.add_argument("--capture-timeout", type=float, default=CAPTURE_TIMEOUT,
                        help="give up on a screenshot after this long (default 5)")
    parser.add_argument("--no-debugger", action="store_true",
                        help="do not attach (crashes are seen only by their exit code, without a stack)")
    parser.add_argument("--allow-frozen", action="store_true", help="a picture that never changed is not a failure")
    parser.add_argument("--list", action="store_true", help="print the cases and the game arguments, then stop")
    parser.add_argument("--no-hooks", action="store_true",
                        help="screenshot the windows from outside as before, even when the executable has the "
                             "in-game test hooks")
    args = parser.parse_args()

    cases = [] if args.no_default else default_cases()
    if args.cases_file:
        try:
            with open(args.cases_file, encoding="utf-8") as f:
                cases += parse_case_file(f.read())
        except ValueError as error:
            parser.error("%s: %s" % (args.cases_file, error))
    cases = unique_names(select_cases(cases, args.only))
    if not cases:
        parser.error("no cases to run")
    if args.jobs < 1:
        parser.error("--jobs must be at least 1")
    jobs = min(args.jobs, len(cases))
    if not args.music and "/nomusic" not in args.extra_args.lower():
        # Retail DigitalMusicController opens its file without sharing; when a
        # second copy cannot open the same music, its worker state stays 1 and
        # the next track change spins for ever in StopAndReleasePlaybackBuffer
        # (0x004f1bc0, exact match): two Sandy Bay demos hung while loading.
        args.extra_args = (args.extra_args + " /nomusic").strip()

    if sys.platform != "win32" and not args.list:
        print("refused: Windows only")
        return 2
    if not args.list and struct.calcsize("P") != 8:
        print("refused: needs a 64-bit Python (the game runs under WOW64)")
        return 2
    desktop = Desktop() if sys.platform == "win32" else None  # makes this process per-monitor DPI aware
    exe = None
    if desktop is not None:
        exe = desktop.qt.resolve_exe(args.exe)
    args.hooks = bool(exe) and not args.no_hooks and testhooks.exe_supports_hooks(exe)
    hooks_plan = None
    if args.hooks:
        hooks_plan = {"shot_times": sorted(float(t) for t in args.shots.split(",") if t.strip()),
                      "seconds": args.seconds, "savedir": "u00000000"}  # length check only
    refused = []
    for name, arguments in cases:
        reason = check_case(arguments, args.extra_args, args.hooks)
        script = split_input_script(arguments)[1]
        if not reason and script and not os.path.exists(script):
            reason = "no such key script: %s" % script
        if reason:
            refused.append("%s (%s): %s" % (name, arguments, reason))
    if desktop is not None:
        monitors = desktop.monitors()
        work_area = desktop.work_area(monitors)
        dpi = desktop.dpi_info(exe, args.game_scale)
        frame = desktop.frame_size(dpi["system_dpi"] if dpi["game"] == "system" else 96)
    else:
        monitors, work_area, frame = [], (0, 0, 1920, 1040), (16, 39)
        dpi = {"runner": "-", "game": "-", "game_source": "not Windows", "scale": args.game_scale or 1.0}
    scale = dpi["scale"]
    dpi["game_work_area"] = list(to_game_units(work_area, scale))
    tiles, fits, boxes = plan_layout(jobs, work_area, frame, (args.client_width, args.client_width * 3 // 4),
                                     scale)
    layout = {"work_area": list(work_area), "frame": list(frame), "fits": fits, "dpi": dpi,
              "tiles": [list(tile) for tile in tiles], "windows": [list(box) for box in boxes],
              "monitors": monitors, "warnings": []}
    if not fits:
        layout["warnings"].append("%d windows do not fit the work area without overlapping; screenshots still "
                                  "work by window handle" % jobs)
    if monitors:
        work_areas = [monitor["work"] for monitor in monitors]
        for index, box in enumerate(boxes):
            if visible_fraction(box, work_areas) < 0.999:
                layout["warnings"].append("tile %d %s is not wholly on a monitor's work area" % (index, box))
    for name, arguments in cases:
        full = game_arguments(arguments, tiles[0], args.extra_args, hooks_plan)
        limit = HOOKED_LINE_LIMIT if hooks_plan else COMMAND_LINE_LIMIT
        if len(full) > limit:
            refused.append("%s: command line longer than %d characters" % (name, limit))
    if args.list:
        print("work area %s (physical), window frame %s (game units)" % (work_area, frame))
        print("display scaling: " + describe_dpi(dpi))
        for warning in layout["warnings"]:
            print("warning: " + warning)
        for index, (name, arguments) in enumerate(cases):
            print("%-20s %s" % (name, game_arguments(arguments, tiles[index % jobs], args.extra_args,
                                                     hooks_plan)))
        for line in refused:
            print("refused: " + line)
        return 2 if refused else 0
    if refused:
        for line in refused:
            print("refused: " + line)
        return 2
    for warning in layout["warnings"]:
        print("warning: " + warning)

    print("display scaling: " + describe_dpi(dpi))
    qt = desktop.qt
    if args.exe == "retail" or os.path.normcase(exe) == os.path.normcase(os.path.join(qt.install_folder(),
                                                                                      "LEGO Racers 2.exe")):
        print("refused: the original has no /allowmultiple, /race, /demo or /autodrive")
        return 2
    if not os.path.exists(exe):
        parser.error("no such executable: %s" % exe)
    if not args.map:
        beside = os.path.join(os.path.dirname(exe), "legoracers2.map")
        args.map = beside if os.path.exists(beside) else None
    install = qt.install_folder()
    image = os.path.basename(exe)
    if desktop.game_pids(image):
        if not args.hooks:
            print("refused: the game is already running; close it first (or wait for the other run)")
            return 2
        print("warning: another copy of the game is running; if it is fullscreen, the windowed copies draw "
              "nothing while it holds the display (reported as 'device lost')")
    if not args.out:
        runs = os.path.join(testhooks.work_dir(), "lr2-parallel")
        args.out = os.path.join(runs, time.strftime("%Y%m%d-%H%M%S"))
        if not args.keep_files and os.path.isdir(runs):
            # Only the latest run is kept in the default folder (disk space).
            for old_run in os.listdir(runs):
                if re.match(r"^\d{8}-\d{6}$", old_run):
                    shutil.rmtree(os.path.join(runs, old_run), ignore_errors=True)
    args.out = os.path.abspath(args.out)
    os.makedirs(args.out, exist_ok=True)
    args.case_order = cases

    save_folder = user_data_folder()
    before = snapshot(save_folder)
    rounds = int(math.ceil(len(cases) / float(jobs)))
    case_seconds = args.seconds + (HOOK_GRACE if args.hooks else 0)
    max_seconds = args.max_minutes * 60 if args.max_minutes > 0 else rounds * (case_seconds + 45) + 120
    print("%d cases, %d at once, %d s each, work area %s; output in %s"
          % (len(cases), jobs, args.seconds, work_area, args.out), flush=True)
    print("in-game test hooks: %s" % ("yes (test log, in-game capture, no focus changes)"
                                       if args.hooks else "no (window screenshots)"), flush=True)
    started = time.time()
    launcher = (HookLauncher if args.hooks else ExplorerLauncher)(desktop, install, exe)
    runner = Runner(desktop, args, cases, tiles, launcher, monitors, frame, scale)

    def write(results, complete, save_changes=()):
        layout_now = dict(layout, warnings=layout["warnings"] + runner.display_changes)
        text, data, status = build_report(list(results), jobs, time.time() - started, args.seconds,
                                          args.allow_frozen, save_changes, args.out, layout_now, runner.error,
                                          complete, len(cases))
        with open(os.path.join(args.out, "report.txt"), "w", encoding="utf-8") as f:
            f.write(text)
        with open(os.path.join(args.out, "report.json"), "w", encoding="utf-8") as f:
            json.dump(data, f, indent=1)
        return text, status

    runner.on_result = write
    results = []
    try:
        results = runner.run(started + max_seconds)
    finally:
        save_changes = ["%s (in %s)" % (change, save_folder)
                        for change in snapshot_difference(before, snapshot(save_folder))]
        text, status = write(results or runner.results, True, save_changes)
    print()
    print(text, end="")
    print("report: %s" % os.path.join(args.out, "report.txt"))
    return status


if __name__ == "__main__":
    sys.exit(main())
