"""Run the standard automated regression with several copies of the game at once.

    python tools/fork/parallel_regression.py [--jobs 4] [--seconds 65] [--shots 10,30,60]
                                             [--cases-file FILE] [--no-default] [--only TEXT]
                                             [--extra-args ARGS] [--out DIR] [--exe rebuild|PATH]
                                             [--client-width 640] [--allow-frozen] [--list]

The default case list is the regression used since 2026-11-29: the 24 real
tracks (/race 0 /track 1-4 and /race 1-4 /track 1-5, each with /autodrive)
and the 5 attract demos (/demo 0-4), 29 cases of --seconds (65) each.
--cases-file adds cases, one per line: "name | game arguments" or just the
arguments ('#' starts a comment). --no-default runs only the file's cases;
--only TEXT keeps the cases whose name contains TEXT (repeatable).

Each copy is started as quick_test.py starts one (through Explorer, from the
installation folder, attached as a debugger) with these options added:

  /allowmultiple    the rebuild's fork option: the single-instance mutex is
                    named after the process id, so copies do not refuse
  /windowed /width W /height H /windowx X /windowy Y
                    retail's own options: a window of W x H client pixels at
                    X, Y. The windows are tiled over the primary monitor's
                    work area so they do not overlap (4 copies: a 2 x 2 grid).

and its own TMP/TEMP folder (<out>/<case>/temp), so every lr2-*.log the
fork writes (lr2-unfinished.log, lr2-network.log, lr2-editorview.log,
lr2-foyer.log: all found through GetTempPath) is kept per copy. No game
change is needed for that.

At most --jobs copies run at once; when one ends the next case starts.
Each case stops at the first of: guard (lr2-unfinished.log written), crash
(access violation, as quick_test), dialog (an error message box), exit
(the game ended by itself, which a race or demo should not), or the
--seconds limit (outcome "ok"). The window is screenshotted at the --shots
times and at the end, by window handle (PrintWindow with
PW_RENDERFULLCONTENT, then the window's DC, then the screen area as a last
resort), so windows behind others still come out. The method used is in
the report.

A case fails when its outcome is not "ok" or its picture did not change
between shots (--allow-frozen accepts that). DebugBreak calls seen after
the attach are reported as warnings (the game opens music and commentary
files without sharing: a copy that hits a file another copy holds open
breaks there; see the limits below).

Report: printed at the end and written to <out>/report.txt and
<out>/report.json (per case: outcome, detail, seconds, picture changing,
screenshot paths, guard/crash stack, capture method, warnings). Exit
status 0 when every case passed, 1 when any failed, 2 when refused.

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

Limits:
- Windowed mode, not the fullscreen mode the sequential runs use. A bug
  that only shows in one of the two modes shows in only one of the runs.
- The copies share the save, the settings and the installation folder (read
  only). Music (DigitalMusicController::OpenWaveFile) and commentary
  (CommentaryAudioStream) files are opened without sharing; if two copies
  want the same file at the same moment the second gets no music, or its
  commentary stream hits DebugBreak (reported as a warning; the debugger
  continues it). The starts are staggered (one launch at a time), which
  makes that rare. --extra-args "_nomusic" removes the music half.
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
import struct
import subprocess
import sys
import time

DEFAULT_SECONDS = 65.0
DEFAULT_SHOTS = "10,30,60"
COMMAND_LINE_LIMIT = 200  # the game copies 256 bytes of its command line when searching it
LAUNCH_TIMEOUT = 30.0

# Options the runner adds itself, and options a parallel case must not use:
# they write files, wait for keys, or would break the other copies.
RUNNER_OPTIONS = ("/allowmultiple", "/windowed", "/width", "/height", "windowx", "windowy")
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


def check_case(arguments, extra_args=""):
    """Why a case cannot run in parallel mode, or None when it can."""
    full = (arguments + " " + extra_args).strip()
    lower = full.lower()
    for option in RUNNER_OPTIONS:
        if option in lower:
            return "%s is set by the runner" % option.lstrip("/")
    for option, reason in REFUSED_OPTIONS.items():
        if option in lower:
            return "%s refused: %s" % (option, reason)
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
    extra height). Returns [(x, y, client_width, client_height)] and whether
    the windows fit without overlapping."""
    left, top, right, bottom = work_area
    columns = max(1, int(math.ceil(math.sqrt(count))))
    rows = max(1, int(math.ceil(count / float(columns))))
    cell_width = (right - left) // columns
    cell_height = (bottom - top) // rows
    width = min(max_client[0], cell_width - frame[0], (cell_height - frame[1]) * 4 // 3)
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
        x = left + column * cell_width
        y = top + row * cell_height
        # The game treats /windowx 0 as "let Windows choose" (CW_USEDEFAULT).
        tiles.append((max(1, x), max(1, y), width, height))
    return tiles, fits


def game_arguments(case_arguments, tile, extra_args=""):
    x, y, width, height = tile
    return ("%s %s /allowmultiple /windowed /width %d /height %d /windowx %d /windowy %d"
            % (case_arguments, extra_args, width, height, x, y)).replace("  ", " ").strip()


def picture_changing(fingerprints, threshold=256):
    """'yes' when two consecutive usable shots differ, 'no' when they all
    match, 'unknown' with fewer than two usable (captured, not black) shots."""
    usable = [f for f in fingerprints if f and max(f) > 8]
    if len(usable) < 2:
        return "unknown"
    moving = any(sum(abs(a - b) for a, b in zip(usable[i], usable[i + 1])) > threshold
                 for i in range(len(usable) - 1))
    return "yes" if moving else "no"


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


def build_report(results, jobs, elapsed, seconds, allow_frozen=False, save_changes=(), out=""):
    """The combined report as (text, data, exit status)."""
    failed = []
    for result in results:
        result["failed"] = case_failures(result, allow_frozen)
        if result["failed"]:
            failed.append(result)
    sequential = len(results) * (seconds + 5)
    lines = ["LEGO Racers 2 parallel regression: %d cases, %d at once, %.1f min (one at a time: about %.0f min)"
             % (len(results), jobs, elapsed / 60.0, sequential / 60.0), ""]
    width = max([len(r["name"]) for r in results] + [4])
    lines.append("%-*s  %-8s  %5s  %-7s  %s" % (width, "case", "outcome", "time", "picture", "detail"))
    for result in results:
        detail = result.get("detail", "")
        if result.get("warnings"):
            detail = (detail + "; " if detail else "") + "; ".join(result["warnings"])
        lines.append("%-*s  %-8s  %4.0fs  %-7s  %s" % (width, result["name"], result["outcome"],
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
            "save_changes": list(save_changes), "failed": len(failed), "cases": results}
    status = 1 if failed or save_changes else 0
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
    HANDLE, HWND, HDC = wintypes.HANDLE, wintypes.HWND, wintypes.HDC
    user32.GetDC.restype = HDC
    user32.GetDC.argtypes = [HWND]
    user32.ReleaseDC.argtypes = [HWND, HDC]
    user32.PrintWindow.argtypes = [HWND, HDC, wintypes.UINT]
    user32.GetClientRect.argtypes = [HWND, ctypes.POINTER(wintypes.RECT)]
    user32.GetWindowRect.argtypes = [HWND, ctypes.POINTER(wintypes.RECT)]
    user32.ClientToScreen.argtypes = [HWND, ctypes.POINTER(wintypes.POINT)]
    user32.SetWindowPos.argtypes = [HWND, HWND, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int,
                                    wintypes.UINT]
    user32.ShowWindow.argtypes = [HWND, ctypes.c_int]
    user32.IsWindow.argtypes = [HWND]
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
    kernel32.WaitForSingleObject.argtypes = [HANDLE, wintypes.DWORD]
    kernel32.TerminateProcess.argtypes = [HANDLE, wintypes.UINT]
    kernel32.CloseHandle.argtypes = [HANDLE]
    return ctypes, wintypes, user32, gdi32, kernel32, quick_test


class Desktop:
    """Window, capture and process helpers on the Windows API."""

    def __init__(self):
        (self.ctypes, self.wintypes, self.user32, self.gdi32,
         self.kernel32, self.qt) = _windows()

    def work_area(self):
        rect = self.wintypes.RECT()
        if self.user32.SystemParametersInfoW(0x30, 0, self.ctypes.byref(rect), 0):  # SPI_GETWORKAREA
            return rect.left, rect.top, rect.right, rect.bottom
        return 0, 0, self.user32.GetSystemMetrics(0), self.user32.GetSystemMetrics(1)

    def frame_size(self):
        """Extra width and height of the game's windowed frame (style
        0x00cb0000, extended style 0x300, no menu; CreateNativeWindowEx)."""
        rect = self.wintypes.RECT(0, 0, 640, 480)
        if self.user32.AdjustWindowRectEx(self.ctypes.byref(rect), 0x00CB0000, False, 0x300):
            return rect.right - rect.left - 640, rect.bottom - rect.top - 480
        return 16, 39

    def game_pids(self, image):
        output = subprocess.run(["tasklist", "/FI", "IMAGENAME eq %s" % image, "/FO", "CSV", "/NH"],
                                capture_output=True, text=True).stdout
        pids = set()
        for line in output.splitlines():
            fields = [field.strip('"') for field in line.split('","')]
            if len(fields) > 1 and fields[1].isdigit():
                pids.add(int(fields[1]))
        return pids

    def minimize_console(self, tag):
        """Minimize the launcher's console window (titled with tag), if shown."""
        found = []

        def callback(hwnd, _):
            if self.qt.class_name(hwnd) == "ConsoleWindowClass" and tag in self.qt.window_text(hwnd):
                found.append(hwnd)
            return True

        self.user32.EnumWindows(self.qt.WNDENUMPROC(callback), 0)
        for hwnd in found:
            self.user32.ShowWindow(hwnd, 7)  # SW_SHOWMINNOACTIVE
        return bool(found)

    def place(self, hwnd, x, y):
        """Move the window to x, y without resizing or activating it, if it is
        elsewhere (the game normally honours /windowx and /windowy itself)."""
        rect = self.wintypes.RECT()
        if not self.user32.GetWindowRect(hwnd, self.ctypes.byref(rect)):
            return False
        if abs(rect.left - x) <= 2 and abs(rect.top - y) <= 2:
            return False
        self.user32.SetWindowPos(hwnd, None, x, y, 0, 0, 0x0001 | 0x0004 | 0x0010)
        return True

    def capture(self, hwnd, path):
        """Screenshot the window's client area by handle. Returns
        (fingerprint or None, method or None). Tries PrintWindow with
        PW_CLIENTONLY | PW_RENDERFULLCONTENT (asks DWM for the Direct3D
        content, so a covered window works), then a copy from the window's
        DC, then the screen area (only right when the window is uncovered).
        A method that gives an all-black picture counts as failed."""
        ctypes, user32, gdi32 = self.ctypes, self.user32, self.gdi32
        if not hwnd:
            return None, None
        rect = self.wintypes.RECT()
        if not user32.GetClientRect(hwnd, ctypes.byref(rect)):
            return None, None
        width, height = rect.right, rect.bottom
        if width <= 0 or height <= 0:
            return None, None
        header = struct.pack("<IiiHHIIiiII", 40, width, -height, 1, 32, 0, 0, 0, 0, 0, 0)
        info = ctypes.create_string_buffer(header + b"\0" * 16)
        pixels = ctypes.create_string_buffer(width * height * 4)
        step = max(1, (width * height) // 4096) * 4

        def attempt(draw):
            """Draw into a fresh bitmap with draw(memory_dc); True when the
            result was read and is not all black."""
            window_dc = user32.GetDC(hwnd)
            memory = gdi32.CreateCompatibleDC(window_dc)
            bitmap = gdi32.CreateCompatibleBitmap(window_dc, width, height)
            old = gdi32.SelectObject(memory, bitmap)
            try:
                drawn = draw(memory, window_dc)
            finally:
                gdi32.SelectObject(memory, old)
            read = drawn and gdi32.GetDIBits(memory, bitmap, 0, height, pixels, info, 0) == height
            gdi32.DeleteObject(bitmap)
            gdi32.DeleteDC(memory)
            user32.ReleaseDC(hwnd, window_dc)
            if not read:
                return False
            raw = pixels.raw
            return any(raw[i] | raw[i + 1] | raw[i + 2] for i in range(0, len(raw) - 3, step))

        def print_window(memory, _):
            return bool(user32.PrintWindow(hwnd, memory, 0x1 | 0x2))

        def window_dc_copy(memory, window_dc):
            return bool(gdi32.BitBlt(memory, 0, 0, width, height, window_dc, 0, 0, 0x00CC0020))

        def screen_copy(memory, _):
            point = self.wintypes.POINT(0, 0)
            user32.ClientToScreen(hwnd, ctypes.byref(point))
            screen = user32.GetDC(None)
            done = gdi32.BitBlt(memory, 0, 0, width, height, screen, point.x, point.y, 0x00CC0020 | 0x40000000)
            user32.ReleaseDC(None, screen)
            return bool(done)

        method = None
        for name, draw in (("PrintWindow", print_window), ("window DC", window_dc_copy),
                           ("screen area", screen_copy)):
            if attempt(draw):
                method = name
                break
        if method is None:
            return None, None
        self.qt.write_png(path, pixels.raw, width, height)
        return self.qt.fingerprint(pixels.raw, width, height), method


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


class Instance:
    """One case: its launch, its process and what was seen."""

    def __init__(self, name, arguments, slot, tile, out, extra_args):
        self.name, self.arguments, self.slot, self.tile = name, arguments, slot, tile
        self.folder = os.path.join(out, name)
        self.temp = os.path.join(self.folder, "temp")
        self.guard_log = os.path.join(self.temp, "lr2-unfinished.log")
        self.crash_log = os.path.join(self.folder, "lr2-crash.log")
        self.exit_file = os.path.join(self.temp, "lr2-exit.txt")
        self.game_args = game_arguments(arguments, tile, extra_args)
        self.tag = "lr2-parallel %s" % name
        self.started = None
        self.pid = None
        self.process = None
        self.attached = False
        self.hwnd = None
        self.console_hidden = False
        self.placed = False
        self.shots_left = []
        self.shots, self.fingerprints = [], []
        self.methods = collections.Counter()
        self.breakpoints = 0
        self.next_poll = 0.0
        self.outcome, self.detail, self.stack, self.warnings = None, "", [], []

    def write_wrapper(self, install, exe):
        os.makedirs(self.temp, exist_ok=True)
        for stale in (self.guard_log, self.crash_log, self.exit_file):
            if os.path.exists(stale):
                os.remove(stale)
        wrapper = os.path.join(self.temp, "lr2-parallel-run.cmd")
        lines = ["@echo off", "title %s" % self.tag, 'set "TMP=%s"' % self.temp, 'set "TEMP=%s"' % self.temp,
                 'cd /d "%s"' % install, 'start /wait "" "%s" %s' % (exe, self.game_args),
                 'echo %%errorlevel%% > "%s"' % self.exit_file]
        with open(wrapper, "w", encoding="ascii") as f:
            f.write("\r\n".join(lines) + "\r\n")
        return wrapper

    def elapsed(self):
        return time.time() - self.started

    def result(self):
        method = None
        if self.methods:
            method = ", ".join("%s x%d" % item for item in self.methods.most_common())
        warnings = list(self.warnings)
        if self.breakpoints:
            warnings.append("DebugBreak hit %d time(s) (a file held by another copy?)" % self.breakpoints)
        return {
            "name": self.name, "arguments": self.arguments, "game_arguments": self.game_args,
            "outcome": self.outcome or "aborted", "detail": self.detail,
            "seconds": round(self.elapsed(), 1) if self.started else 0.0,
            "picture": picture_changing(self.fingerprints),
            "screenshots": [path for path in self.shots if os.path.exists(path)],
            "capture_method": method, "stack": self.stack, "warnings": warnings,
            "pid": self.pid, "temp_folder": self.temp,
        }


class Runner:
    EXCEPTION_DEBUG_EVENT, CREATE_PROCESS_DEBUG_EVENT, EXIT_PROCESS_DEBUG_EVENT, LOAD_DLL_DEBUG_EVENT = 1, 3, 5, 6
    DBG_CONTINUE, DBG_EXCEPTION_NOT_HANDLED = 0x00010002, 0x80010001

    def __init__(self, desktop, args, cases, tiles, exe, install):
        self.d, self.args, self.exe, self.install = desktop, args, exe, install
        self.pending = collections.deque(cases)
        self.tiles = tiles
        self.free_slots = list(range(len(tiles)))
        self.image = os.path.basename(exe)
        self.running = {}  # pid -> Instance
        self.launching = None
        self.known_pids = set()
        self.results = []
        self.shot_times = sorted(float(t) for t in args.shots.split(",") if t.strip())
        self.event = desktop.ctypes.create_string_buffer(256)

    # Launching -------------------------------------------------------------

    def start_next(self):
        name, arguments = self.pending.popleft()
        slot = self.free_slots.pop(0)
        instance = Instance(name, arguments, slot, self.tiles[slot], self.args.out, self.args.extra_args)
        wrapper = instance.write_wrapper(self.install, self.exe)
        self.known_pids = self.d.game_pids(self.image)
        instance.started = time.time()
        instance.shots_left = list(self.shot_times)
        subprocess.Popen(["explorer.exe", wrapper])
        print("start  %-16s %s" % (name, instance.game_args), flush=True)
        self.launching = instance

    def poll_launch(self):
        instance = self.launching
        if time.time() < instance.next_poll:
            return
        instance.next_poll = time.time() + 0.3
        new = self.d.game_pids(self.image) - self.known_pids - set(self.running)
        if not new:
            if os.path.exists(instance.exit_file):
                # The wrapper saw the game end before it was ever found running
                # (e.g. it refused to start).
                time.sleep(0.2)
                with open(instance.exit_file, errors="replace") as f:
                    code = f.read().strip()
                instance.outcome = "exit"
                instance.detail = "the game ended before the debugger attached, code %s" % code
                self.finish(instance)
                self.launching = None
            elif instance.elapsed() > LAUNCH_TIMEOUT:
                instance.outcome, instance.detail = "no-start", "no game process within %d s" % LAUNCH_TIMEOUT
                self.finish(instance)
                self.launching = None
            return
        instance.pid = min(new)
        kernel32 = self.d.kernel32
        instance.process = kernel32.OpenProcess(0x1F0FFF, False, instance.pid)
        if not kernel32.DebugActiveProcess(instance.pid):
            instance.outcome = "no-attach"
            instance.detail = "debugger attach failed: %d" % self.d.ctypes.get_last_error()
            if instance.process:
                kernel32.TerminateProcess(instance.process, 1)
                kernel32.CloseHandle(instance.process)
                instance.process = None
            self.finish(instance)
        else:
            instance.attached = True
            kernel32.DebugSetProcessKillOnExit(True)  # copies die with the runner
            self.running[instance.pid] = instance
        self.launching = None

    # Watching --------------------------------------------------------------

    def watch(self, instance):
        now = time.time()
        if now < instance.next_poll:
            return
        instance.next_poll = now + 0.25
        elapsed = instance.elapsed()
        if instance.hwnd is None or not self.d.user32.IsWindow(instance.hwnd):
            instance.hwnd = self.d.qt.main_window(instance.pid)
        if instance.hwnd and not instance.placed:
            instance.placed = True
            if self.d.place(instance.hwnd, instance.tile[0], instance.tile[1]):
                instance.warnings.append("window moved to its tile by the runner")
        if not instance.console_hidden and elapsed < LAUNCH_TIMEOUT:
            instance.console_hidden = self.d.minimize_console(instance.tag)
        while instance.shots_left and elapsed >= instance.shots_left[0]:
            self.shoot(instance, "%03ds" % instance.shots_left.pop(0))
        if os.path.exists(instance.guard_log) and os.path.getsize(instance.guard_log) > 0:
            time.sleep(0.3)  # let the guard finish writing its stack line
            instance.outcome = "guard"
            with open(instance.guard_log, errors="replace") as f:
                instance.detail = f.readline().strip()
            instance.stack = self.d.qt.name_stack(instance.guard_log)[:12]
            self.stop(instance)
            return
        text = self.d.qt.dialog_text(instance.pid)
        if text:
            instance.outcome, instance.detail = "dialog", text
            self.stop(instance)
            return
        if elapsed >= self.args.seconds:
            instance.outcome = "ok"
            self.stop(instance)

    def shoot(self, instance, label):
        path = os.path.join(instance.folder, "%s-%s.png" % (instance.name, label))
        hwnd = instance.hwnd or self.d.qt.main_window(instance.pid)
        try:
            fingerprint, method = self.d.capture(hwnd, path)
        except Exception as error:  # a failed screenshot must not stop the other copies
            fingerprint, method = None, None
            instance.warnings.append("screenshot %s failed: %s" % (label, error))
        instance.fingerprints.append(fingerprint)
        if method:
            instance.methods[method] += 1
            instance.shots.append(path)

    def debug_events(self, timeout_ms):
        kernel32 = self.d.kernel32
        while kernel32.WaitForDebugEvent(self.event, timeout_ms):
            timeout_ms = 0
            code, pid, tid = struct.unpack_from("<III", self.event, 0)
            status = self.DBG_CONTINUE
            instance = self.running.get(pid)
            if code in (self.CREATE_PROCESS_DEBUG_EVENT, self.LOAD_DLL_DEBUG_EVENT):
                handle = struct.unpack_from("<Q", self.event, 16)[0]
                if handle:
                    kernel32.CloseHandle(handle)
            elif code == self.EXCEPTION_DEBUG_EVENT and instance is not None:
                exception, _, _, address = struct.unpack_from("<IIQQ", self.event, 16)
                first_chance = struct.unpack_from("<I", self.event, 168)[0]
                info = struct.unpack_from("<QQ", self.event, 48)
                if exception == 0xC0000005 and (self.d.qt.CODE_START <= address < self.d.qt.CODE_END
                                                or first_chance == 0):
                    self.d.qt.record_crash(instance.process, tid, info, first_chance, address, instance.crash_log)
                    instance.outcome = "crash"
                    instance.detail = "access violation at 0x%08x" % address
                    instance.stack = self.d.qt.name_stack(instance.crash_log)[:14]
                    kernel32.TerminateProcess(instance.process, 1)
                    kernel32.ContinueDebugEvent(pid, tid, self.DBG_CONTINUE)
                    self.stop(instance)
                    continue
                if exception == 0x80000003:
                    instance.breakpoints += 1  # the first one is the attach breakpoint
                elif exception != 0x4000001F:
                    status = self.DBG_EXCEPTION_NOT_HANDLED
            elif code == self.EXCEPTION_DEBUG_EVENT:
                status = self.DBG_EXCEPTION_NOT_HANDLED
            elif code == self.EXIT_PROCESS_DEBUG_EVENT and instance is not None:
                instance.outcome = "exit"
                instance.detail = "the game ended by itself, code %d" % struct.unpack_from("<I", self.event, 16)[0]
                instance.attached = False
                kernel32.ContinueDebugEvent(pid, tid, status)
                self.stop(instance)
                continue
            kernel32.ContinueDebugEvent(pid, tid, status)

    # Ending ----------------------------------------------------------------

    def stop(self, instance):
        """End a running copy: last screenshot, close it, free its slot."""
        kernel32 = self.d.kernel32
        if instance.outcome not in ("exit", "crash"):
            self.shoot(instance, "end")
        if instance.process:
            kernel32.TerminateProcess(instance.process, 1)
        if instance.attached:
            kernel32.DebugActiveProcessStop(instance.pid)
            instance.attached = False
        if instance.process:
            kernel32.WaitForSingleObject(instance.process, 5000)
            kernel32.CloseHandle(instance.process)
            instance.process = None
        self.running.pop(instance.pid, None)
        self.finish(instance)

    def finish(self, instance):
        instance.breakpoints = max(0, instance.breakpoints - 1)
        result = instance.result()
        self.results.append(result)
        self.free_slots.append(instance.slot)
        self.free_slots.sort()
        print("done   %-16s %-8s %4.0f s  picture %s%s" % (
            result["name"], result["outcome"], result["seconds"], result["picture"],
            ("  (" + result["detail"] + ")") if result["detail"] else ""), flush=True)

    def kill_all(self, reason):
        for instance in list(self.running.values()):
            instance.outcome, instance.detail = "aborted", reason
            self.stop(instance)
        if self.launching is not None:
            instance = self.launching
            self.launching = None
            instance.outcome, instance.detail = "aborted", reason
            # It may have started after all: close any copy that is not ours yet.
            for pid in self.d.game_pids(self.image) - self.known_pids:
                process = self.d.kernel32.OpenProcess(0x1F0FFF, False, pid)
                if process:
                    self.d.kernel32.TerminateProcess(process, 1)
                    self.d.kernel32.CloseHandle(process)
            self.finish(instance)
        while self.pending:
            name, arguments = self.pending.popleft()
            self.results.append({"name": name, "arguments": arguments, "outcome": "not-run", "detail": reason,
                                 "seconds": 0.0, "picture": "unknown", "screenshots": [], "stack": [],
                                 "warnings": []})

    def run(self, deadline):
        try:
            while self.pending or self.running or self.launching:
                if time.time() > deadline:
                    self.kill_all("the whole run passed --max-minutes")
                    break
                if self.launching is None and self.pending and self.free_slots:
                    self.start_next()
                if self.launching is not None:
                    self.poll_launch()
                for instance in list(self.running.values()):
                    if instance.pid in self.running:
                        self.watch(instance)
                if self.running:
                    self.debug_events(50)
                else:
                    time.sleep(0.05)
        except KeyboardInterrupt:
            self.kill_all("interrupted")
        finally:
            if self.running or self.launching:
                self.kill_all("runner stopped")
        order = {name: index for index, (name, _) in enumerate(self.args.case_order)}
        self.results.sort(key=lambda result: order.get(result["name"], len(order)))
        return self.results


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--jobs", type=int, default=4, help="copies of the game at once (default 4)")
    parser.add_argument("--seconds", type=float, default=DEFAULT_SECONDS, help="length of each case (default 65)")
    parser.add_argument("--shots", default=DEFAULT_SHOTS, help="screenshot times in seconds (default 10,30,60)")
    parser.add_argument("--cases-file", help="extra cases, one 'name | game arguments' per line")
    parser.add_argument("--no-default", action="store_true", help="skip the standard 29 cases")
    parser.add_argument("--only", action="append", default=[], help="keep cases whose name contains this text")
    parser.add_argument("--extra-args", default="", help='added to every case, e.g. "_nomusic"')
    parser.add_argument("--out", help="output folder (default %%TEMP%%\\lr2-parallel\\<date-time>)")
    parser.add_argument("--exe", default="rebuild", help="'rebuild' (default) or a path to a rebuilt executable")
    parser.add_argument("--client-width", type=int, default=640, help="largest window client width (default 640)")
    parser.add_argument("--max-minutes", type=float, default=0.0,
                        help="stop everything after this long (default: from the case count)")
    parser.add_argument("--allow-frozen", action="store_true", help="a picture that never changed is not a failure")
    parser.add_argument("--list", action="store_true", help="print the cases and the game arguments, then stop")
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
    refused = []
    for name, arguments in cases:
        reason = check_case(arguments, args.extra_args)
        if reason:
            refused.append("%s (%s): %s" % (name, arguments, reason))
    jobs = min(args.jobs, len(cases))

    if sys.platform != "win32" and not args.list:
        print("refused: Windows only")
        return 2
    if not args.list and struct.calcsize("P") != 8:
        print("refused: needs a 64-bit Python (the game runs under WOW64)")
        return 2
    desktop = Desktop() if sys.platform == "win32" else None
    if desktop is not None:
        work_area, frame = desktop.work_area(), desktop.frame_size()
    else:
        work_area, frame = (0, 0, 1920, 1040), (16, 39)
    tiles, fits = tile_layout(jobs, work_area, frame, (args.client_width, args.client_width * 3 // 4))
    for name, arguments in cases:
        full = game_arguments(arguments, tiles[0], args.extra_args)
        if len(full) > COMMAND_LINE_LIMIT:
            refused.append("%s: command line longer than %d characters" % (name, COMMAND_LINE_LIMIT))
    if args.list:
        for index, (name, arguments) in enumerate(cases):
            print("%-20s %s" % (name, game_arguments(arguments, tiles[index % jobs], args.extra_args)))
        for line in refused:
            print("refused: " + line)
        return 2 if refused else 0
    if refused:
        for line in refused:
            print("refused: " + line)
        return 2
    if not fits:
        print("warning: %d windows do not fit the work area without overlapping; "
              "screenshots still work by window handle" % jobs)

    qt = desktop.qt
    exe = qt.resolve_exe(args.exe)
    if args.exe == "retail" or os.path.normcase(exe) == os.path.normcase(os.path.join(qt.install_folder(),
                                                                                      "LEGO Racers 2.exe")):
        print("refused: the original has no /allowmultiple, /race, /demo or /autodrive")
        return 2
    if not os.path.exists(exe):
        parser.error("no such executable: %s" % exe)
    install = qt.install_folder()
    image = os.path.basename(exe)
    if desktop.game_pids(image):
        print("refused: the game is already running; close it first (or wait for the other run)")
        return 2
    if not args.out:
        args.out = os.path.join(os.environ.get("TEMP", "."), "lr2-parallel", time.strftime("%Y%m%d-%H%M%S"))
    args.out = os.path.abspath(args.out)
    os.makedirs(args.out, exist_ok=True)
    args.case_order = cases

    save_folder = user_data_folder()
    before = snapshot(save_folder)
    rounds = int(math.ceil(len(cases) / float(jobs)))
    max_seconds = args.max_minutes * 60 if args.max_minutes > 0 else rounds * (args.seconds + 45) + 120
    print("%d cases, %d at once, %d s each; output in %s" % (len(cases), jobs, args.seconds, args.out), flush=True)
    started = time.time()
    runner = Runner(desktop, args, cases, tiles, exe, install)
    results = runner.run(started + max_seconds)
    elapsed = time.time() - started
    save_changes = snapshot_difference(before, snapshot(save_folder))
    text, data, status = build_report(results, jobs, elapsed, args.seconds, args.allow_frozen,
                                      ["%s (in %s)" % (change, save_folder) for change in save_changes], args.out)
    with open(os.path.join(args.out, "report.txt"), "w", encoding="utf-8") as f:
        f.write(text)
    with open(os.path.join(args.out, "report.json"), "w", encoding="utf-8") as f:
        json.dump(data, f, indent=1)
    print()
    print(text, end="")
    print("report: %s" % os.path.join(args.out, "report.txt"))
    return status


if __name__ == "__main__":
    sys.exit(main())
