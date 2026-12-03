"""Timed key presses for quick_test.py.

A key script is a list of steps separated by ";" or new lines:

    5:hold UP 20; 8:tap SPACE; 12:hold LEFT 1.5; 30:tap ESCAPE; 33:press DOWN; 35:release DOWN

Each step is "<seconds after launch>:<action> <key> [duration]" (a step
starting with "#" is a comment). The rebuild's /inputscript option reads the
same format inside the game (src/core/debug/forktesthooks.cpp), timed by its
test clock: seconds since the process started, times /timescale.

    tap KEY [d]    press, then release d seconds later (default 0.15)
    hold KEY d     press, then release d seconds later
    press KEY      press only
    release KEY    release only

Keys are DirectInput (DIK_*) names without the prefix, matched case-insensitively:
UP, DOWN, LEFT, RIGHT, SPACE, ESCAPE (or ESC), RETURN (or ENTER), the digits 0-9,
letters A-Z, LSHIFT, RSHIFT, LCONTROL (or CTRL), LALT, TAB, BACK and F1-F10,
plus the numeric keypad NUMPAD0-NUMPAD9. A key may also be given as a DIK code
in hex (0xc8). The game reads the keyboard through DirectInput, which sees
hardware scan codes, so send() uses SendInput with KEYEVENTF_SCANCODE and sets
the extended flag for codes at 0x80 and above (the arrow keys and friends).

parse() is pure and platform-independent; send() is Windows-only.
"""
import re

DEFAULT_TAP = 0.15

KEYS = {
    "ESCAPE": 0x01, "ESC": 0x01, "MINUS": 0x0C, "EQUALS": 0x0D, "BACK": 0x0E, "TAB": 0x0F,
    "RETURN": 0x1C, "ENTER": 0x1C, "LCONTROL": 0x1D, "CTRL": 0x1D, "LSHIFT": 0x2A,
    "RSHIFT": 0x36, "LALT": 0x38, "SPACE": 0x39,
    "UP": 0xC8, "DOWN": 0xD0, "LEFT": 0xCB, "RIGHT": 0xCD,
    "HOME": 0xC7, "END": 0xCF, "PRIOR": 0xC9, "PGUP": 0xC9, "NEXT": 0xD1, "PGDN": 0xD1,
    "INSERT": 0xD2, "DELETE": 0xD3, "RCONTROL": 0x9D,
    "NUMPAD7": 0x47, "NUMPAD8": 0x48, "NUMPAD9": 0x49, "NUMPAD4": 0x4B, "NUMPAD5": 0x4C,
    "NUMPAD6": 0x4D, "NUMPAD1": 0x4F, "NUMPAD2": 0x50, "NUMPAD3": 0x51, "NUMPAD0": 0x52,
}
for _index, _digit in enumerate("1234567890"):
    KEYS[_digit] = 0x02 + _index
for _row, _start in (("QWERTYUIOP", 0x10), ("ASDFGHJKL", 0x1E), ("ZXCVBNM", 0x2C)):
    for _index, _letter in enumerate(_row):
        KEYS[_letter] = _start + _index
for _index in range(10):
    KEYS["F%d" % (_index + 1)] = 0x3B + _index

_STEP = re.compile(r"^\s*([0-9]*\.?[0-9]+)\s*:\s*(tap|hold|press|release)\s+(\S+)(?:\s+([0-9]*\.?[0-9]+))?\s*$",
                   re.IGNORECASE)


def key_code(name):
    """DIK code for a key name or a hex code such as 0xc8."""
    upper = name.upper()
    if upper in KEYS:
        return KEYS[upper]
    if upper.startswith("0X"):
        code = int(upper, 16)
        if 0 < code < 0x100:
            return code
    raise ValueError("unknown key %r" % name)


def parse(script):
    """Turn a key script into a time-sorted list of (seconds, code, is_down)."""
    events = []
    for step in re.split(r"[;\n]", script or ""):
        if not step.strip() or step.strip().startswith("#"):
            continue
        match = _STEP.match(step)
        if not match:
            raise ValueError("bad key step %r (want 'T:tap|hold|press|release KEY [SECONDS]')" % step.strip())
        when, action, key, duration = match.groups()
        when = float(when)
        code = key_code(key)
        action = action.lower()
        if action == "hold" and duration is None:
            raise ValueError("hold needs a duration: %r" % step.strip())
        if action in ("press", "release") and duration is not None:
            raise ValueError("%s takes no duration: %r" % (action, step.strip()))
        if action in ("tap", "hold"):
            length = float(duration) if duration is not None else DEFAULT_TAP
            events.append((when, code, True))
            events.append((when + length, code, False))
        else:
            events.append((when, code, action == "press"))
    # Stable sort: at equal times the script's order is kept.
    return sorted(events, key=lambda event: event[0])


def send(code, is_down):
    """Press or release one key by scan code (Windows only)."""
    import ctypes
    from ctypes import wintypes

    class KEYBDINPUT(ctypes.Structure):
        _fields_ = [("wVk", wintypes.WORD), ("wScan", wintypes.WORD), ("dwFlags", wintypes.DWORD),
                    ("time", wintypes.DWORD), ("dwExtraInfo", ctypes.c_size_t)]

    class MOUSEINPUT(ctypes.Structure):
        _fields_ = [("dx", wintypes.LONG), ("dy", wintypes.LONG), ("mouseData", wintypes.DWORD),
                    ("dwFlags", wintypes.DWORD), ("time", wintypes.DWORD), ("dwExtraInfo", ctypes.c_size_t)]

    class INPUTUNION(ctypes.Union):
        _fields_ = [("ki", KEYBDINPUT), ("mi", MOUSEINPUT)]

    class INPUT(ctypes.Structure):
        _fields_ = [("type", wintypes.DWORD), ("u", INPUTUNION)]

    KEYEVENTF_EXTENDEDKEY, KEYEVENTF_KEYUP, KEYEVENTF_SCANCODE = 0x1, 0x2, 0x8
    flags = KEYEVENTF_SCANCODE
    if code & 0x80:
        flags |= KEYEVENTF_EXTENDEDKEY
    if not is_down:
        flags |= KEYEVENTF_KEYUP
    item = INPUT(type=1)  # INPUT_KEYBOARD
    item.u.ki = KEYBDINPUT(0, code & 0x7F, flags, 0, 0)
    return ctypes.WinDLL("user32").SendInput(1, ctypes.byref(item), ctypes.sizeof(INPUT)) == 1
