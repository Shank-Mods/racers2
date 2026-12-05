"""Helpers for the rebuild's in-game test hooks (docs/testing.md).

The rebuild (fork code, src/core/debug/forktesthooks.cpp) accepts:

    /testlog FILE             key=value lines: one per test second, plus events
    /capture DIR TIMES        BMP frames at test times ("10,30,60" or "every:5")
    /inputscript FILE         a keyscript.py script, fed to its keyboard reads
    /exitafter SECONDS        the copy ends itself (exit code 0) at that time

Relative paths are taken inside the copy's TMP/TEMP folder (keep the command
line under 256 characters: retail's option search reads no further).

This module is pure Python and platform-independent: it builds those
arguments, reads the test log and the captured BMP files and judges a run.
"""
import os
import re
import shutil
import struct
import tempfile
import zlib

HOOK_OPTIONS = ("/testlog", "/capture", "/inputscript", "/exitafter")
LOG_NAME = "test.log"
SHOT_DIR = "shots"
SCRIPT_NAME = "keys.txt"

_PAIR = re.compile(r'(\w+)=("[^"]*"|\S*)')


def exe_supports_hooks(exe):
    """True when the executable contains the hook option names (fork builds
    from 2026-12-03 on)."""
    try:
        with open(exe, "rb") as f:
            data = f.read()
    except OSError:
        return False
    return b"/inputscript" in data and b"/testlog" in data


# The copy's own user folder (fork option /savedir): the game builds
# Games\LEGO Racers 2 (saves, LR2.cfg, photos) inside it instead of the
# user's Documents, so no test can change the user's saves. A name without a
# drive or leading slash is a folder under %LR2_SAVEDIR_BASE%: the game
# keeps those paths in 128-character buffers, so the folder must stay short
# (the hook refuses more than SAVEDIR_ROOT_LIMIT characters; a copy's TEMP
# folder is too deep for it).
SAVEDIR_ROOT_LIMIT = 64


# The folder that holds the user folders, passed to the copy in this
# environment variable (the launch wrappers set it). It is under the tools'
# own TEMP: a sandboxed tool's writes to %LOCALAPPDATA% can be redirected to
# a private store the game (started through Explorer) does not see.
SAVEDIR_BASE_VARIABLE = "LR2_SAVEDIR_BASE"


# Where test output goes (run folders, shots, logs, user folders): the
# folder named by %LR2_WORK_DIR%, else E:\lr2-work when it exists (C: is
# short of space on the test PC), else the TEMP folder. Keep it short: the
# user folders below it must stay within SAVEDIR_ROOT_LIMIT characters.
WORK_DIR_VARIABLE = "LR2_WORK_DIR"
DEFAULT_WORK_DIR = r"E:\lr2-work"


def work_dir():
    chosen = os.environ.get(WORK_DIR_VARIABLE)
    if chosen:
        return chosen
    if os.path.isdir(DEFAULT_WORK_DIR):
        return DEFAULT_WORK_DIR
    return tempfile.gettempdir()


def savedir_base():
    """The user folders: <work>/u, or TEMP/lr2u when the work folder is TEMP."""
    base = work_dir()
    if os.path.normcase(os.path.abspath(base)) == os.path.normcase(os.path.abspath(tempfile.gettempdir())):
        return os.path.join(base, "lr2u")
    return os.path.join(base, "u")


def savedir_root(name):
    return os.path.join(savedir_base(), name)


def savedir_name(key):
    """A short, stable folder name for one run folder (its path as key)."""
    return "u%08x" % (zlib.crc32(os.path.normcase(os.path.abspath(key)).encode("utf-8")) & 0xffffffff)


def savedir_argument(name):
    return "/savedir " + name


def real_saved_games():
    """The user's own Saved Games folder (read only by the test tools)."""
    return os.path.join(os.path.expanduser("~"), "Documents", "Games", "LEGO Racers 2", "Saved Games")


def prepare_user_folder(name, save=None):
    """Creates the user folder for /savedir `name` afresh, with copies of the
    user's GameSave and LR2.cfg (or `save` as GameSave) in its Saved Games
    folder, and returns that Saved Games folder."""
    root = savedir_root(name)
    if len(root) > SAVEDIR_ROOT_LIMIT:
        raise ValueError("user folder %s is longer than %d characters" % (root, SAVEDIR_ROOT_LIMIT))
    if os.path.isdir(root):
        shutil.rmtree(root)
    saved_games = os.path.join(root, "Games", "LEGO Racers 2", "Saved Games")
    os.makedirs(saved_games)
    for file_name in ("LR2.cfg", "GameSave"):
        source = os.path.join(real_saved_games(), file_name)
        if os.path.exists(source):
            shutil.copyfile(source, os.path.join(saved_games, file_name))
    if save:
        shutil.copyfile(save, os.path.join(saved_games, "GameSave"))
    write_settings_file(os.path.join(root, "Games", "LEGO Racers 2", "settings.ini"))
    return saved_games


# The registry values a portable build with the settings file
# (LR2_HOST_SETTINGS_FILE, e.g. the SDL2 build of tools/fork/build_modern.py)
# reads from settings.ini in the user folder instead: (scope, key, value).
REGISTRY_SETTINGS = (
    ("HKCU", r"Software\LEGO media\games\LEGO Racers 2", "Language"),
    ("HKLM", r"SOFTWARE\LEGO media\games\LEGO Racers 2", "CDpath"),
    ("HKLM", r"SOFTWARE\LEGO media\games\LEGO Racers 2", "moviespath"),
)


def read_registry_settings():
    """{section: [(name, text)]} of the game's registry values that exist
    (read only; the 32-bit view, where the installer wrote them). Empty off
    Windows."""
    try:
        import winreg
    except ImportError:
        return {}
    sections = {}
    for scope, key_path, name in REGISTRY_SETTINGS:
        root = winreg.HKEY_CURRENT_USER if scope == "HKCU" else winreg.HKEY_LOCAL_MACHINE
        try:
            with winreg.OpenKey(root, key_path, 0, winreg.KEY_READ | winreg.KEY_WOW64_32KEY) as key:
                value, kind = winreg.QueryValueEx(key, name)
        except OSError:
            continue
        text = str(value) if kind in (winreg.REG_DWORD, winreg.REG_SZ, winreg.REG_EXPAND_SZ) else None
        if text is not None:
            sections.setdefault(scope + "\\" + key_path, []).append((name, text))
    return sections


def write_settings_file(path):
    """Writes the copy's settings.ini (hostsettingsfile.cpp's format) with
    the installation's registry values, so a settings-file build finds the
    CD, the movies and the language as the registry build does."""
    sections = read_registry_settings()
    if not sections:
        return
    lines = []
    for section, values in sections.items():
        lines.append("[%s]" % section)
        lines.extend("%s=%s" % (name, text) for name, text in values)
    with open(path, "w", encoding="ascii", newline="\r\n") as f:
        f.write("\n".join(lines) + "\n")


def remove_user_folder(name):
    """Deletes the /savedir user folder `name` (after a run that passed)."""
    root = savedir_root(name)
    if os.path.isdir(root):
        shutil.rmtree(root, ignore_errors=True)


def hook_arguments(shot_times=None, every=None, exit_after=None, script=False):
    """The command-line text for a run whose TMP/TEMP folder will hold the
    log, the shots and (with script=True) the key script keys.txt."""
    parts = ["/testlog " + LOG_NAME]
    times = None
    if every:
        times = "every:%g" % every
    elif shot_times:
        times = ",".join("%g" % t for t in shot_times)
    if times or exit_after is not None:
        parts.append("/capture %s %s" % (SHOT_DIR, times or "every:0"))
    if script:
        parts.append("/inputscript " + SCRIPT_NAME)
    if exit_after is not None:
        parts.append("/exitafter %g" % exit_after)
    return " ".join(parts)


def parse_line(line):
    """One log line as a dict (quotes removed); numbers stay strings."""
    return {key: value[1:-1] if value.startswith('"') else value for key, value in _PAIR.findall(line)}


def read_log(path):
    """All lines of a test log as dicts; a missing file gives []."""
    try:
        with open(path, encoding="ascii", errors="replace") as f:
            return [parse_line(line) for line in f if line.strip()]
    except OSError:
        return []


def summarize(entries):
    """What a test log says about a run: last state, events and progress."""
    states = [e for e in entries if "event" not in e]
    events = [e for e in entries if "event" in e]
    summary = {
        "pid": None, "last_time": 0.0, "states": len(states), "guard": None, "crash": None,
        "exit": None, "captures": [], "capture_failures": [], "keys": 0, "errors": [],
        "last": states[-1] if states else {}, "max_lap": 0, "race_states": [], "drawn_frames": 0,
        "device_lost": False,
    }
    for entry in entries:
        try:
            summary["last_time"] = max(summary["last_time"], float(entry.get("t", 0)))
        except ValueError:
            pass
    for event in events:
        kind = event["event"]
        if kind == "start":
            summary["pid"] = int(event.get("pid", 0)) or None
        elif kind == "guard":
            summary["guard"] = event.get("addr")
        elif kind == "crash":
            summary["crash"] = event
        elif kind == "exit":
            summary["exit"] = event.get("reason")
        elif kind == "capture":
            summary["captures"].append((float(event.get("t", 0)), event.get("file")))
        elif kind == "capture-failed":
            summary["capture_failures"].append(event)
        elif kind == "key":
            summary["keys"] += 1
        elif kind == "error":
            summary["errors"].append(event)
    for state in states:
        try:
            summary["max_lap"] = max(summary["max_lap"], int(state.get("lap", 0)))
        except ValueError:
            pass
        race = state.get("race")
        if race is not None and (not summary["race_states"] or summary["race_states"][-1] != race):
            summary["race_states"].append(race)
        drawn = state.get("scenes", "0/0").split("/")[0]
        summary["drawn_frames"] += int(drawn) if drawn.isdigit() else 0
        if state.get("device") == "lost":
            summary["device_lost"] = True
    return summary


def crash_log_text(event):
    """A crash event as a file resolve_stack.py reads (a "stack:" line)."""
    stack = " ".join(word for word in event.get("stack", "").split(",") if word)
    return "Crash %s at %s (%s %s)\nstack: %s\n" % (event.get("code", "?"), event.get("addr", "?"),
                                                    event.get("access", "-"), event.get("target", "-"), stack)


def describe_state(state):
    """A short human summary of one state line."""
    parts = []
    for key in ("gc", "menu", "race", "lap", "laps", "place", "story", "foyer", "speed", "fps", "device"):
        if key in state:
            parts.append("%s %s" % (key, state[key]))
    return ", ".join(parts)


def read_bmp(path):
    """(width, height, rows) of an uncompressed 24- or 32-bit BMP; rows are
    top-down bytes in B, G, R order (3 bytes a pixel)."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:2] != b"BM":
        raise ValueError("not a BMP: %s" % path)
    offset = struct.unpack_from("<I", data, 10)[0]
    width, height, _, bits = struct.unpack_from("<iiHH", data, 18)
    if bits not in (24, 32):
        raise ValueError("unsupported BMP depth %d" % bits)
    step = bits // 8
    stride = (width * step + 3) & ~3
    rows = []
    for y in range(abs(height)):
        source = y if height < 0 else abs(height) - 1 - y
        row = data[offset + source * stride:offset + source * stride + width * step]
        if step == 4:
            row = b"".join(row[i:i + 3] for i in range(0, len(row), 4))
        rows.append(row)
    return width, abs(height), rows


def fingerprint(path):
    """A coarse 16 x 16 grey sample of a BMP, for "did the picture change"."""
    width, height, rows = read_bmp(path)
    values = []
    for gy in range(16):
        row = rows[gy * height // 16]
        for gx in range(16):
            x = gx * width // 16 * 3
            values.append(sum(row[x:x + 3]) // 3)
    return values


def is_blank(path):
    """True when (almost) every sampled pixel is dark or one colour."""
    width, height, rows = read_bmp(path)
    samples = []
    for gy in range(32):
        row = rows[gy * height // 32]
        for gx in range(32):
            x = gx * width // 32 * 3
            samples.append(row[x:x + 3])
    bright = sum(1 for s in samples if max(s) > 24)
    return bright < len(samples) // 100 or len(set(samples)) == 1


def picture_changed(paths):
    """'yes' when two consecutive non-blank shots differ, 'no' when there are
    at least two and none differ, else 'unknown'."""
    prints = []
    for path in paths:
        try:
            if not is_blank(path):
                prints.append(fingerprint(path))
        except (OSError, ValueError):
            pass
    if len(prints) < 2:
        return "unknown"
    for a, b in zip(prints, prints[1:]):
        if sum(abs(x - y) for x, y in zip(a, b)) > 256:
            return "yes"
    return "no"


def distinct_frames(captures):
    """The files of captures [(time, file)] taken at different moments: a
    capture that was due while nothing was drawn (device lost, loading) is
    taken with the next drawn frame, possibly together with others."""
    seen, files = set(), []
    for when, path in captures:
        if when in seen or not path:
            continue
        seen.add(when)
        files.append(path)
    return files


def bmp_to_png(source, target, remove_source=True):
    """Convert a BMP written by /capture into a PNG (stdlib only). The BMP
    (about 1 MB a shot) is deleted once the PNG is written, unless
    remove_source is false: the disk filled up with them once."""
    width, height, rows = read_bmp(source)
    raw = bytearray()
    for row in rows:
        raw.append(0)
        rgb = bytearray(len(row))
        rgb[0::3] = row[2::3]
        rgb[1::3] = row[1::3]
        rgb[2::3] = row[0::3]
        raw += rgb

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)

    with open(target, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(bytes(raw), 6)))
        f.write(chunk(b"IEND", b""))
    if remove_source:
        try:
            os.remove(source)
        except OSError:
            pass


def shot_files(temp_dir):
    folder = os.path.join(temp_dir, SHOT_DIR)
    try:
        names = sorted(n for n in os.listdir(folder) if n.lower().endswith(".bmp"))
    except OSError:
        return []
    # shot-0010.00s.bmp ... sort by time, "end" last
    names.sort(key=lambda n: (n.startswith("end"), n))
    return [os.path.join(folder, n) for n in names]
