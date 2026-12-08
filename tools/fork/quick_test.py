"""Run the rebuilt game once and report how the run ended, as fast as possible.

    python tools/fork/quick_test.py [--seconds 85] [--shots 10,30,60] [--name run]
                                    [--isolate DIR] [--keep] [--demo N | --race N] [--game-args ARGS]
                                    [--keys SCRIPT | --keys-file FILE] [--exe rebuild|retail|PATH] [--no-attach]
                                    [--fullscreen] [--no-hooks]

IN-GAME TEST HOOKS (docs/testing.md): when the executable has them (fork
builds from 2026-12-03), the run is a windowed copy in the background
(/windowed /renderinactive /allowmultiple) with its own TEMP folder
(--isolate, default <out>/<name>-temp) and /testlog test.log /capture shots
<--shots> /exitafter <--seconds>: the game logs its state every second,
saves its own frames (converted to PNG in --out), plays --keys itself
(/inputscript, works in the background) and ends itself at --seconds
(outcome "timeout", status 0). No window is activated or screenshotted and no
key is sent; other copies may run (a second one gets /nomusic). It is found
by the pid in its test log. Outcome "stalled": it did not end itself within
--seconds + 30 s. --fullscreen keeps the hooks but runs fullscreen (changes
the display mode; one copy only). --no-hooks (or an executable without the
hooks, e.g. --exe retail) gives the old behaviour described below.

Launches the rebuilt game the way tools/fork/run_game.ps1 does (through
Explorer, from the installation folder), attaches as a debugger and watches,
stopping at the FIRST of:

  guard    an unfinished-function guard wrote its log (address + named stack)
  crash    an access violation, divide by zero or other fatal exception in the
           game's code (registers + named stack)
  dialog   an error message box (its text is printed, e.g. "Unknown object
           class name 'cFoo'")
  exit     the game exited (exit code)
  timeout  --seconds passed with none of the above

Screenshots of the game window are taken at the --shots times (seconds after
launch) and when the run ends, saved as PNG under the output folder, and
compared: the summary says whether the picture changed between shots (a frozen
frame shows as "no"). The game is closed at the end unless --keep is given.

--keys plays timed key presses into the game window, e.g.
"5:hold UP 20; 8:tap SPACE; 30:tap ESCAPE" (see keyscript.py for the format
and key names); --keys-file reads the same script from a file. Keys still held
when the run ends are released.

The rebuild is started with the fork option /nomovies (no startup movies, so
key scripts reach the menu at once); --movies plays them as retail does
(about 110 s before the menu).

--exe retail starts the original game from the installation folder instead of
the rebuild (--exe PATH starts any executable). The original is never
modified; it has no /demo, /race or /autodrive and no guard log. --no-attach
skips the debugger (no crash detection; the exit is still seen) for a program
that should not be debugged; screenshots, keys and dialogs work as before.

--isolate DIR points the game's TMP/TEMP at DIR, so its logs
(lr2-unfinished.log and the other lr2-*.log files: the game finds them all
with GetTempPath, which reads TMP/TEMP) do not collide with another run.
quick_test runs one copy and refuses while any copy is running; to run several
side by side use parallel_regression.py (/allowmultiple, windowed, one TMP/TEMP
folder per copy).

Exit status: 0 for timeout or exit 0 (ran without stopping), 1 otherwise.
Needs a 64-bit Python; the game runs under WOW64. Windows only.
"""
import argparse
import ctypes
import os
import re
import shutil
import struct
import subprocess
import sys
import time
import zlib
from ctypes import wintypes

import _common
import keyscript
import testhooks

kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
user32 = ctypes.WinDLL("user32", use_last_error=True)
gdi32 = ctypes.WinDLL("gdi32", use_last_error=True)
kernel32.OpenThread.restype = wintypes.HANDLE
kernel32.OpenProcess.restype = wintypes.HANDLE
user32.GetDC.restype = wintypes.HDC
gdi32.CreateCompatibleDC.restype = wintypes.HDC
gdi32.CreateCompatibleBitmap.restype = wintypes.HBITMAP
gdi32.SelectObject.restype = wintypes.HGDIOBJ
# Without argument types ctypes passes the 64-bit handles as C ints and
# capture() fails with "int too long to convert" (the --no-hooks path).
user32.ReleaseDC.argtypes = [wintypes.HWND, wintypes.HDC]
gdi32.CreateCompatibleDC.argtypes = [wintypes.HDC]
gdi32.CreateCompatibleBitmap.argtypes = [wintypes.HDC, ctypes.c_int, ctypes.c_int]
gdi32.SelectObject.argtypes = [wintypes.HDC, wintypes.HGDIOBJ]
gdi32.BitBlt.argtypes = [wintypes.HDC, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int,
                         wintypes.HDC, ctypes.c_int, ctypes.c_int, wintypes.DWORD]
gdi32.GetDIBits.argtypes = [wintypes.HDC, wintypes.HBITMAP, wintypes.UINT, wintypes.UINT,
                            ctypes.c_void_p, ctypes.c_void_p, wintypes.UINT]
gdi32.DeleteObject.argtypes = [wintypes.HGDIOBJ]
gdi32.DeleteDC.argtypes = [wintypes.HDC]

EXCEPTION_DEBUG_EVENT = 1
EXIT_PROCESS_DEBUG_EVENT = 5
DBG_CONTINUE = 0x00010002
DBG_EXCEPTION_NOT_HANDLED = 0x80010001
ACCESS_VIOLATION = 0xC0000005
CODE_START, CODE_END = 0x00401000, 0x00600000
# Exceptions that end the game when nobody handles them: a run stops on the
# first one in the game's code (or on any second-chance one) and records the
# registers and the stack, as for an access violation.
FATAL_EXCEPTIONS = {
    ACCESS_VIOLATION: "access violation",
    0xC000001D: "illegal instruction",
    0xC000008C: "array bounds exceeded",
    0xC000008D: "float denormal operand",
    0xC000008E: "float divide by zero",
    0xC000008F: "float inexact result",
    0xC0000090: "float invalid operation",
    0xC0000091: "float overflow",
    0xC0000092: "float stack check",
    0xC0000093: "float underflow",
    0xC0000094: "integer divide by zero",
    0xC0000095: "integer overflow",
    0xC0000096: "privileged instruction",
    0xC00000FD: "stack overflow",
}


def is_fatal(exception, address, first_chance):
    """Whether a debug exception is one a run should stop on."""
    return exception in FATAL_EXCEPTIONS and (CODE_START <= address < CODE_END or first_chance == 0)


def exception_name(exception):
    return FATAL_EXCEPTIONS.get(exception, "exception 0x%08x" % exception)
WOW64_CONTEXT_FULL = 0x10003
WOW64_CONTEXT_SIZE = 0x2CC
REGISTERS_OFFSET = 0x9C  # Edi, Esi, Ebx, Edx, Ecx, Eax, Ebp, Eip, SegCs, EFlags, Esp

REBUILT_EXE = os.path.join(_common.ROOT, "build", "msvc", "LEGO Racers 2.exe")
WNDENUMPROC = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)


def install_folder():
    with open(os.path.join(_common.ROOT, "reccmp-user.yml"), encoding="utf-8") as f:
        match = re.search(r'path:\s*"([^"]+)"', f.read())
    if not match:
        raise SystemExit("reccmp-user.yml has no original path; run tools/setup.py")
    return os.path.dirname(match.group(1).replace("\\\\", "\\"))


def game_pids():
    """Process ids of every running "LEGO Racers 2.exe" (any build, any agent)."""
    output = subprocess.run(
        ["tasklist", "/FI", "IMAGENAME eq LEGO Racers 2.exe", "/FO", "CSV", "/NH"],
        capture_output=True, text=True,
    ).stdout
    pids = []
    for line in output.splitlines():
        fields = [field.strip('"') for field in line.split('","')]
        if len(fields) > 1 and fields[1].isdigit():
            pids.append(int(fields[1]))
    return pids


def find_game_pid(ignore=()):
    """A running copy of the game that is not in `ignore`. Pass the copies
    that ran before the launch, so that another agent's copy is never taken
    for ours (and never attached to or terminated)."""
    for pid in game_pids():
        if pid not in ignore:
            return pid
    return None


def resolve_exe(choice):
    """'rebuild' (default), 'retail' (the installed original) or a path."""
    if choice in (None, "", "rebuild"):
        return REBUILT_EXE
    if choice == "retail":
        return os.path.join(install_folder(), "LEGO Racers 2.exe")
    return os.path.abspath(choice)


def launch(temp_dir, game_args="", exe=REBUILT_EXE):
    """Start the game through Explorer (needed for the CD check's registry
    virtualization) from the installation folder, with the given TMP/TEMP."""
    wrapper = os.path.join(temp_dir, "lr2-quick-run.cmd")
    exit_file = os.path.join(temp_dir, "lr2-exit.txt")
    lines = ["@echo off", 'set "TMP=%s"' % temp_dir, 'set "TEMP=%s"' % temp_dir,
             'set "%s=%s"' % (testhooks.SAVEDIR_BASE_VARIABLE, testhooks.savedir_base()),
             'cd /d "%s"' % install_folder(), ('start /wait "" "%s" %s' % (exe, game_args)).rstrip(),
             'echo %%errorlevel%% > "%s"' % exit_file]
    with open(wrapper, "w", encoding="ascii") as f:
        f.write("\r\n".join(lines) + "\r\n")
    subprocess.Popen(["explorer.exe", wrapper])


def windows_of(pid):
    found = []

    def callback(hwnd, _):
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(owner))
        if owner.value == pid and user32.IsWindowVisible(hwnd):
            found.append(hwnd)
        return True

    user32.EnumWindows(WNDENUMPROC(callback), 0)
    return found


def class_name(hwnd):
    buffer = ctypes.create_unicode_buffer(256)
    user32.GetClassNameW(hwnd, buffer, 256)
    return buffer.value


def window_text(hwnd):
    length = user32.GetWindowTextLengthW(hwnd)
    buffer = ctypes.create_unicode_buffer(length + 1)
    user32.GetWindowTextW(hwnd, buffer, length + 1)
    return buffer.value


def dialog_text(pid):
    """Title and message of a visible message box owned by the game, if any."""
    for hwnd in windows_of(pid):
        if class_name(hwnd) != "#32770":
            continue
        texts = []

        def child(child_hwnd, _):
            if class_name(child_hwnd).lower() == "static":
                text = window_text(child_hwnd).strip()
                if text:
                    texts.append(text)
            return True

        user32.EnumChildWindows(hwnd, WNDENUMPROC(child), 0)
        return "%s: %s" % (window_text(hwnd), " | ".join(texts))
    return None


def main_window(pid):
    best, area = None, 0
    for hwnd in windows_of(pid):
        if class_name(hwnd) == "#32770":
            continue
        rect = wintypes.RECT()
        user32.GetWindowRect(hwnd, ctypes.byref(rect))
        size = (rect.right - rect.left) * (rect.bottom - rect.top)
        if size > area:
            best, area = hwnd, size
    return best


def capture(hwnd, path):
    """Copy the window's screen area into a PNG. Returns a coarse fingerprint
    (a downsampled grey image) for motion checks, or None."""
    rect = wintypes.RECT()
    if hwnd is None or not user32.GetWindowRect(hwnd, ctypes.byref(rect)):
        return None
    x, y = rect.left, rect.top
    width, height = rect.right - rect.left, rect.bottom - rect.top
    if width <= 0 or height <= 0:
        return None
    screen = user32.GetDC(None)
    memory = gdi32.CreateCompatibleDC(screen)
    bitmap = gdi32.CreateCompatibleBitmap(screen, width, height)
    old = gdi32.SelectObject(memory, bitmap)
    gdi32.BitBlt(memory, 0, 0, width, height, screen, x, y, 0x00CC0020 | 0x40000000)  # SRCCOPY | CAPTUREBLT
    header = struct.pack("<IiiHHIIiiII", 40, width, -height, 1, 32, 0, 0, 0, 0, 0, 0)
    info = ctypes.create_string_buffer(header + b"\0" * 16)
    pixels = ctypes.create_string_buffer(width * height * 4)
    gdi32.GetDIBits(memory, bitmap, 0, height, pixels, info, 0)
    gdi32.SelectObject(memory, old)
    gdi32.DeleteObject(bitmap)
    gdi32.DeleteDC(memory)
    user32.ReleaseDC(None, screen)
    write_png(path, pixels.raw, width, height)
    return fingerprint(pixels.raw, width, height)


def write_png(path, raw, width, height):
    """Write top-down 32-bit BGRX pixels (GetDIBits output) as an RGB PNG."""
    rows = []
    for row in range(height):
        line = raw[row * width * 4:(row + 1) * width * 4]
        rgb = bytearray(width * 3)
        rgb[0::3] = line[2::4]
        rgb[1::3] = line[1::4]
        rgb[2::3] = line[0::4]
        rows.append(b"\0" + bytes(rgb))

    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(b"".join(rows), 6)))
        f.write(chunk(b"IEND", b""))


def fingerprint(raw, width, height):
    """A coarse 16x16 grey sample of 32-bit BGRX pixels, for motion checks."""
    values = []
    for gy in range(16):
        for gx in range(16):
            offset = ((gy * height // 16) * width + gx * width // 16) * 4
            values.append(sum(raw[offset:offset + 3]) // 3)
    return values


def name_stack(log_path):
    """Run resolve_stack.py on a log file and return its lines."""
    result = subprocess.run([sys.executable, os.path.join(os.path.dirname(__file__), "resolve_stack.py"), log_path],
                            capture_output=True, text=True, errors="replace")
    return result.stdout.rstrip().splitlines()


def read(process, address, size):
    buffer = ctypes.create_string_buffer(size)
    done = ctypes.c_size_t()
    if not kernel32.ReadProcessMemory(process, ctypes.c_void_p(address), buffer, size, ctypes.byref(done)):
        return b""
    return buffer.raw[:done.value]


def record_crash(process, tid, info, first_chance, address, log, exception=ACCESS_VIOLATION):
    thread = kernel32.OpenThread(0x1FFFFF, False, tid)
    context = ctypes.create_string_buffer(WOW64_CONTEXT_SIZE)
    struct.pack_into("<I", context, 0, WOW64_CONTEXT_FULL)
    kernel32.Wow64GetThreadContext(thread, context)
    names = ["edi", "esi", "ebx", "edx", "ecx", "eax", "ebp", "eip", "cs", "eflags", "esp"]
    registers = dict(zip(names, struct.unpack_from("<11I", context, REGISTERS_OFFSET)))
    stack = read(process, registers["esp"], 0x400)
    words = [struct.unpack_from("<I", stack, i)[0] for i in range(0, len(stack) - 3, 4)]
    trail = [registers["eip"]] + [w for w in words if CODE_START <= w < CODE_END]
    with open(log, "w") as f:
        if exception == ACCESS_VIOLATION:
            f.write("Access violation (%s 0x%08x, first chance %d) at 0x%08x\n"
                    % ("write" if info[0] else "read", info[1], first_chance, address))
        else:
            f.write("%s (0x%08x, first chance %d) at 0x%08x\n"
                    % (exception_name(exception).capitalize(), exception, first_chance, address))
        f.write(" ".join("%s=%08x" % (n, registers[n]) for n in names if n not in ("cs", "eflags")) + "\n")
        f.write("stack: " + " ".join("%08x" % w for w in trail[:40]) + "\n")


def file_digest(path):
    """CRC of a file's bytes, or None when it is missing."""
    try:
        with open(path, "rb") as f:
            return zlib.crc32(f.read())
    except OSError:
        return None


def pid_from_log(log_path):
    for entry in testhooks.read_log(log_path)[:3]:
        if entry.get("event") == "start" and entry.get("pid", "").isdigit():
            return int(entry["pid"])
    return None


def run_hooked(args, script, game_args, exe):
    """One run driven by the game's own test hooks: no window capture, no
    SendInput, no focus. Returns the exit status."""
    temp_dir = os.path.abspath(args.isolate) if args.isolate else os.path.join(os.path.abspath(args.out),
                                                                               "%s-temp" % args.name)
    os.makedirs(temp_dir, exist_ok=True)
    os.makedirs(args.out, exist_ok=True)
    log_path = os.path.join(temp_dir, testhooks.LOG_NAME)
    guard_log = os.path.join(temp_dir, "lr2-unfinished.log")
    crash_log = os.path.join(args.out, "lr2-crash.log")
    exit_file = os.path.join(temp_dir, "lr2-exit.txt")
    for stale in (log_path, guard_log, crash_log, exit_file):
        if os.path.exists(stale):
            os.remove(stale)
    for old in testhooks.shot_files(temp_dir):
        os.remove(old)
    if script.strip():
        with open(os.path.join(temp_dir, testhooks.SCRIPT_NAME), "w", encoding="ascii") as f:
            f.write(script.replace(";", "\n") + "\n")
    shot_times = sorted(float(t) for t in args.shots.split(",") if t.strip())
    hooks = testhooks.hook_arguments(shot_times, exit_after=args.seconds, script=bool(script.strip()))
    saved_games = None
    user_folder = None
    seeded_save = None
    if not args.real_saves:
        # The copy gets its own user folder (fork option /savedir), seeded with
        # copies of the user's settings and save (or --save FILE).
        user_folder = testhooks.savedir_name(temp_dir)
        saved_games = testhooks.prepare_user_folder(user_folder, args.save)
        seeded_save = file_digest(os.path.join(saved_games, "GameSave"))
        hooks = (hooks + " " + testhooks.savedir_argument(user_folder)).strip()
    window = "" if args.fullscreen else "/windowed /width 640 /height 480 /renderinactive /allowmultiple"
    if not args.fullscreen and find_game_pid() is not None and "/nomusic" not in game_args.lower():
        # Two copies cannot open the same music file (retail opens it without
        # sharing) and the second then hangs at its next track change.
        print("another copy of the game is running: adding /nomusic")
        game_args = (game_args + " /nomusic").strip()
    full = " ".join(part for part in (game_args, window, hooks) if part)
    if len(full) > 250:
        print("outcome: refused (command line of %d characters; the game reads only 255)" % len(full))
        return 1
    if args.fullscreen and find_game_pid() is not None:
        print("outcome: refused (a copy is running and --fullscreen changes the display mode for it)")
        return 1
    started = time.time()
    launch(temp_dir, full, exe)
    print("launched: %s" % full, flush=True)
    pid = None
    while pid is None and time.time() - started < 30:
        time.sleep(0.2)
        pid = pid_from_log(log_path)
        if pid is None and os.path.exists(exit_file) and os.path.getsize(exit_file) > 0:
            break
    if pid is None:
        print("outcome: no-start (no test log with a process id within 30 s; %s)" % log_path)
        return 1
    attach = not args.no_attach
    if attach:
        if not kernel32.DebugActiveProcess(pid):
            print("outcome: no-attach (debugger attach failed: %d)" % ctypes.get_last_error())
            return 1
        kernel32.DebugSetProcessKillOnExit(False)
    process = kernel32.OpenProcess(0x1F0FFF, False, pid)

    # The copy ends itself at --seconds test seconds (/exitafter); give it
    # time to load and to wait for a drawn last frame.
    deadline = started + args.seconds + 30
    outcome, detail = None, ""
    event = ctypes.create_string_buffer(256)
    attached = attach
    next_check = next_status = 0.0
    while outcome is None:
        now = time.time()
        if now >= deadline:
            outcome = "stalled"
            break
        if now >= next_check:
            next_check = now + 0.5
            if os.path.exists(guard_log) and os.path.getsize(guard_log) > 0:
                time.sleep(0.3)
                outcome = "guard"
                break
            text = dialog_text(pid)
            if text:
                outcome, detail = "dialog", text
                break
            summary = testhooks.summarize(testhooks.read_log(log_path))
            if summary["crash"]:
                with open(crash_log, "w") as f:
                    f.write(testhooks.crash_log_text(summary["crash"]))
                outcome = "crash"
                break
            if now >= next_status:
                next_status = now + 10
                print("  %5.0f s  test %5.1f s  %s" % (now - started, summary["last_time"],
                                                       testhooks.describe_state(summary["last"])), flush=True)
        if not attach:
            if kernel32.WaitForSingleObject(process, 100) == 0:
                exit_code = wintypes.DWORD()
                kernel32.GetExitCodeProcess(process, ctypes.byref(exit_code))
                outcome, detail = "exit", "code %d" % exit_code.value
            continue
        if kernel32.WaitForDebugEvent(event, 100):
            code, event_pid, tid = struct.unpack_from("<III", event, 0)
            status = DBG_CONTINUE
            if code == EXCEPTION_DEBUG_EVENT:
                exception, _, _, address = struct.unpack_from("<IIQQ", event, 16)
                first_chance = struct.unpack_from("<I", event, 168)[0]
                info = struct.unpack_from("<QQ", event, 48)
                if is_fatal(exception, address, first_chance):
                    record_crash(process, tid, info, first_chance, address, crash_log, exception)
                    outcome = "crash"
                    kernel32.ContinueDebugEvent(event_pid, tid, DBG_CONTINUE)
                    break
                if exception not in (0x80000003, 0x4000001F):
                    status = DBG_EXCEPTION_NOT_HANDLED
            elif code == EXIT_PROCESS_DEBUG_EVENT:
                outcome, detail = "exit", "code %d" % struct.unpack_from("<I", event, 16)[0]
                kernel32.ContinueDebugEvent(event_pid, tid, status)
                attached = False
                break
            kernel32.ContinueDebugEvent(event_pid, tid, status)

    elapsed = time.time() - started
    summary = testhooks.summarize(testhooks.read_log(log_path))
    if outcome == "exit" and summary["exit"] == "exitafter" and detail == "code 0":
        outcome, detail = "timeout", "ran the full %g test seconds and ended itself (/exitafter)" % args.seconds
    if outcome == "exit" and summary["crash"]:
        with open(crash_log, "w") as f:
            f.write(testhooks.crash_log_text(summary["crash"]))
        outcome = "crash"
    if outcome == "stalled":
        detail = "no /exitafter exit; the test log stopped at %.1f test seconds" % summary["last_time"]
    if outcome != "exit" and outcome != "timeout" and not args.keep:
        kernel32.TerminateProcess(process, 1)
    if attached:
        if args.keep and outcome not in ("crash",):
            kernel32.DebugActiveProcessStop(pid)
        else:
            kernel32.TerminateProcess(process, 1)
            kernel32.DebugActiveProcessStop(pid)

    print("outcome: %s after %.0f s%s" % (outcome, elapsed, (" (" + detail + ")") if detail else ""))
    if outcome == "guard":
        with open(guard_log, errors="replace") as f:
            print("  " + f.readline().strip())
        for line in name_stack(guard_log)[:12]:
            print("  " + line)
    elif outcome == "crash":
        if os.path.exists(crash_log):
            with open(crash_log, errors="replace") as f:
                print("  " + f.readline().strip())
        for line in name_stack(crash_log)[:14]:
            print("  " + line)
    print("test log: %s (%d state lines, last at %.1f test seconds)" % (log_path, summary["states"],
                                                                       summary["last_time"]))
    if summary["last"]:
        print("last state: " + testhooks.describe_state(summary["last"]))
    if summary["race_states"]:
        print("race states seen: %s; highest lap %d" % (" ".join(summary["race_states"]), summary["max_lap"]))
    if summary["keys"]:
        print("scripted key events played: %d" % summary["keys"])
    for error in summary["errors"]:
        print("test hook error: %s" % error)
    if summary["device_lost"]:
        print("warning: the Direct3D device was lost (another program had a fullscreen display): "
              "frames were not drawn while it was")
    if saved_games is not None:
        print("saves of this run (not the user's): %s" % saved_games)
    # Compared before the BMPs are converted (bmp_to_png deletes them).
    picture = testhooks.picture_changed(testhooks.distinct_frames(summary["captures"]))
    bmps = testhooks.shot_files(temp_dir)
    pngs = []
    for bmp in bmps:
        label = os.path.splitext(os.path.basename(bmp))[0].replace("shot-", "")
        png = os.path.join(args.out, "%s-%s.png" % (args.name, label))
        try:
            testhooks.bmp_to_png(bmp, png)
            pngs.append(png)
        except (OSError, ValueError) as error:
            print("could not convert %s: %s" % (bmp, error))
    print("picture changing between shots: %s" % picture)
    for failure in summary["capture_failures"]:
        print("capture failed: %s" % " ".join("%s=%s" % item for item in sorted(failure.items())))
    for path in pngs:
        print("screenshot: " + path)
    passed = outcome == "timeout" or (outcome == "exit" and detail == "code 0")
    if passed and not args.keep_files:
        # Disk space: a passed run keeps its PNGs and test log; the shots
        # folder goes, and the user folder too unless the game saved into it.
        shutil.rmtree(os.path.join(temp_dir, testhooks.SHOT_DIR), ignore_errors=True)
        if saved_games is not None:
            if file_digest(os.path.join(saved_games, "GameSave")) == seeded_save:
                testhooks.remove_user_folder(user_folder)
            else:
                print("the game saved: its user folder is kept (%s)" % saved_games)
    return 0 if passed else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--seconds", type=float, default=85.0, help="give up after this long (default 85)")
    parser.add_argument("--shots", default="10,30,60", help="screenshot times in seconds, comma separated")
    parser.add_argument("--name", default="run", help="prefix for screenshot files")
    parser.add_argument("--out", default=os.path.join(testhooks.work_dir(), "lr2-test"),
                        help="folder for screenshots and the crash log (default <work>\\lr2-test; <work> is "
                             "%%LR2_WORK_DIR%%, else E:\\lr2-work when it exists, else %%TEMP%%)")
    parser.add_argument("--isolate", help="use this folder as the game's TMP/TEMP (default: the normal TEMP)")
    parser.add_argument("--keep", action="store_true", help="leave the game running at the end")
    parser.add_argument("--game-args", default="",
                        help='command line for the game, e.g. "/demo 4" (attract demo on Xalax after ~1 s)')
    parser.add_argument("--demo", type=int, choices=range(5), metavar="N",
                        help="shortcut for --game-args '/demo N' (0 Sandy Bay, 1 Arctic, 2 Adventurers, 3 Mars, 4 Xalax)")
    parser.add_argument("--race", type=int, choices=range(5), metavar="N",
                        help="shortcut for --game-args '/race N': a 1-player single race on world N, "
                             "track 1, for the keyboard player (numbered as --demo)")
    parser.add_argument("--keys", default="", help='timed key presses, e.g. "5:hold UP 20; 30:tap ESCAPE"')
    parser.add_argument("--keys-file", help="read the key script from this file")
    parser.add_argument("--exe", default="rebuild",
                        help="'rebuild' (default), 'retail' (the installed original) or a path to an executable")
    parser.add_argument("--no-attach", action="store_true",
                        help="do not attach as a debugger (no crash detection); for the original game")
    parser.add_argument("--movies", action="store_true",
                        help="play the startup movies (the rebuild otherwise gets /nomovies)")
    parser.add_argument("--no-hooks", action="store_true",
                        help="drive the game from outside (window screenshots, SendInput keys, focus) even when "
                             "the executable has the in-game test hooks")
    parser.add_argument("--fullscreen", action="store_true",
                        help="with the hooks: run fullscreen (changes the display mode; one copy only) instead "
                             "of a windowed background copy")
    parser.add_argument("--save",
                        help="with the hooks: start with this file as GameSave (in the run's own user folder)")
    parser.add_argument("--real-saves", action="store_true",
                        help="with the hooks: use the user's real Documents/Games/LEGO Racers 2 folder instead of "
                             "a private copy (/savedir); saving then changes the user's files")
    parser.add_argument("--keep-files", action="store_true",
                        help="with the hooks: keep the BMP shots folder and the run's user folder even when the "
                             "run passed (normally only the PNGs, the test log and a user folder the game "
                             "saved into are kept)")
    args = parser.parse_args()
    script = args.keys
    if args.keys_file:
        with open(args.keys_file, encoding="utf-8") as f:
            script = (script + "\n" + f.read()).strip()
    try:
        key_events = keyscript.parse(script)
    except ValueError as error:
        parser.error(str(error))
    if args.demo is not None and args.race is not None:
        parser.error("--demo and --race cannot be combined")
    try:
        ctypes.windll.shcore.SetProcessDpiAwareness(2)
    except OSError:
        pass

    game_args = args.game_args
    if args.demo is not None:
        game_args = (game_args + " /demo %d" % args.demo).strip()
    if args.race is not None:
        game_args = (game_args + " /race %d" % args.race).strip()
    exe = resolve_exe(args.exe)
    if args.exe != "retail" and not args.movies:
        game_args = (game_args + " /nomovies").strip()
    if not os.path.exists(exe):
        parser.error("no such executable: %s" % exe)
    if not args.no_hooks and testhooks.exe_supports_hooks(exe):
        return run_hooked(args, script, game_args, exe)
    if find_game_pid() is not None:
        print("outcome: refused (the game is already running; only one copy can run)")
        return 1
    temp_dir = os.path.abspath(args.isolate) if args.isolate else os.environ.get("TEMP", ".")
    os.makedirs(temp_dir, exist_ok=True)
    os.makedirs(args.out, exist_ok=True)
    guard_log = os.path.join(temp_dir, "lr2-unfinished.log")
    crash_log = os.path.join(args.out, "lr2-crash.log")
    for stale in (guard_log, crash_log, os.path.join(temp_dir, "lr2-exit.txt")):
        if os.path.exists(stale):
            os.remove(stale)
    shot_times = sorted(float(t) for t in args.shots.split(",") if t.strip())

    started = time.time()
    already_running = set(game_pids())
    launch(temp_dir, game_args, exe)
    pid = None
    while pid is None and time.time() - started < 30:
        time.sleep(0.2)
        pid = find_game_pid(already_running)
    if pid is None:
        print("outcome: no-start (the game process did not appear within 30 s)")
        return 1
    attach = not args.no_attach
    if attach:
        if not kernel32.DebugActiveProcess(pid):
            print("outcome: no-attach (debugger attach failed: %d)" % ctypes.get_last_error())
            return 1
        kernel32.DebugSetProcessKillOnExit(False)
    process = kernel32.OpenProcess(0x1F0FFF, False, pid)

    outcome, detail = "timeout", ""
    shots, fingerprints = [], []
    focused = False
    held = set()
    event = ctypes.create_string_buffer(256)
    attached = attach
    while True:
        elapsed = time.time() - started
        if elapsed >= args.seconds:
            break
        if not focused:
            hwnd = main_window(pid)
            if hwnd:
                user32.ShowWindow(hwnd, 9)
                focused = bool(user32.SetForegroundWindow(hwnd))
        if key_events and elapsed >= key_events[0][0]:
            hwnd = main_window(pid)
            if hwnd and user32.GetForegroundWindow() != hwnd:
                user32.ShowWindow(hwnd, 9)
                user32.SetForegroundWindow(hwnd)
            while key_events and elapsed >= key_events[0][0]:
                _, code, is_down = key_events.pop(0)
                keyscript.send(code, is_down)
                (held.add if is_down else held.discard)(code)
        while shot_times and elapsed >= shot_times[0]:
            when = shot_times.pop(0)
            path = os.path.join(args.out, "%s-%03ds.png" % (args.name, when))
            fingerprints.append(capture(main_window(pid), path))
            shots.append(path)
        if os.path.exists(guard_log) and os.path.getsize(guard_log) > 0:
            time.sleep(0.3)  # let the guard finish writing its stack line
            outcome = "guard"
            break
        text = dialog_text(pid)
        if text:
            outcome, detail = "dialog", text
            break
        if not attach:
            if kernel32.WaitForSingleObject(process, 50 if key_events else 250) == 0:
                exit_code = wintypes.DWORD()
                kernel32.GetExitCodeProcess(process, ctypes.byref(exit_code))
                outcome, detail = "exit", "code %d" % exit_code.value
                break
            continue
        if kernel32.WaitForDebugEvent(event, 50 if key_events else 250):
            code, event_pid, tid = struct.unpack_from("<III", event, 0)
            status = DBG_CONTINUE
            if code == EXCEPTION_DEBUG_EVENT:
                exception, _, _, address = struct.unpack_from("<IIQQ", event, 16)
                first_chance = struct.unpack_from("<I", event, 168)[0]
                info = struct.unpack_from("<QQ", event, 48)
                # In the game's code at once; anywhere else (a DLL, a bad jump) once
                # the game did not handle it (second chance).
                if is_fatal(exception, address, first_chance):
                    record_crash(process, tid, info, first_chance, address, crash_log, exception)
                    outcome = "crash"
                    kernel32.ContinueDebugEvent(event_pid, tid, DBG_CONTINUE)
                    break
                if exception not in (0x80000003, 0x4000001F):
                    status = DBG_EXCEPTION_NOT_HANDLED
            elif code == EXIT_PROCESS_DEBUG_EVENT:
                outcome = "exit"
                detail = "code %d" % struct.unpack_from("<I", event, 16)[0]
                kernel32.ContinueDebugEvent(event_pid, tid, status)
                attached = False
                break
            kernel32.ContinueDebugEvent(event_pid, tid, status)

    for code in held:
        keyscript.send(code, False)
    elapsed = time.time() - started
    if outcome != "exit":
        path = os.path.join(args.out, "%s-end.png" % args.name)
        fingerprints.append(capture(main_window(pid), path))
        shots.append(path)
    if not attach and outcome != "exit" and not args.keep:
        kernel32.TerminateProcess(process, 1)
    if attached:
        if args.keep and outcome not in ("crash",):
            kernel32.DebugActiveProcessStop(pid)
        else:
            kernel32.TerminateProcess(process, 1)
            kernel32.DebugActiveProcessStop(pid)

    print("outcome: %s after %.0f s%s" % (outcome, elapsed, (" (" + detail + ")") if detail else ""))
    if outcome == "guard":
        with open(guard_log, errors="replace") as f:
            print("  " + f.readline().strip())
        for line in name_stack(guard_log)[:12]:
            print("  " + line)
    elif outcome == "crash":
        if os.path.exists(crash_log):
            with open(crash_log, errors="replace") as f:
                print("  " + f.readline().strip())
        for line in name_stack(crash_log)[:14]:
            print("  " + line)
    valid = [f for f in fingerprints if f]
    if len(valid) >= 2:
        moving = any(sum(abs(a - b) for a, b in zip(valid[i], valid[i + 1])) > 256 for i in range(len(valid) - 1))
        print("picture changing between shots: %s" % ("yes" if moving else "no (possibly frozen)"))
    for path in shots:
        if os.path.exists(path):
            print("screenshot: " + path)
    return 0 if outcome in ("timeout",) or (outcome == "exit" and detail == "code 0") else 1


if __name__ == "__main__":
    sys.exit(main())
