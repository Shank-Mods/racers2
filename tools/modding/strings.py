"""Language strings: Game Data\\Text\\Lego Strings.<ame,bri,dan,dut,fre,ger,ita,spa,swe>.

Binary layout (LocalizedStringTable::Load / SelectLanguage):

    u32 N                       characters the language's font has
    u32 lowest, u32 highest     first and last character code of the table
    N x {u16 char, u16 glyph}   sorted by char; glyph = font cell (0, 1, 2 ...)
    u32 C                       string count (964 in retail)
    C x {char[12] key, u32 offset of the text, counted from this field}
    C UTF-16 texts, NUL-terminated, back to back, in entry order

The text form written by to_text() is UTF-8, one entry per two lines:

    [KEY]
    the text, with \\n (line feed), \\r (carriage return), \\t (tab) and \\\\ (a backslash)

Lines before the first entry starting with ';' are comments; the '@font' line
keeps the character table. A character missing from that table has no
glyph in the font; from_text() refuses such text unless allowed (the game
would show a wrong glyph or nothing).
"""
import struct

KEY_SIZE = 12
ENTRY_SIZE = 16

_ESCAPES = {"\\": "\\\\", "\n": "\\n", "\r": "\\r", "\t": "\\t"}
_UNESCAPES = {"\\": "\\", "n": "\n", "r": "\r", "t": "\t"}


class StringFile:
    def __init__(self, charmap, entries, lowest=None, highest=None):
        self.charmap = charmap  # list of (char code, glyph)
        self.entries = entries  # list of (key str, text str)
        self.lowest = lowest if lowest is not None else min(c for c, _ in charmap)
        self.highest = highest if highest is not None else max(c for c, _ in charmap)

    def get(self, key):
        for k, text in self.entries:
            if k == key:
                return text
        raise KeyError(key)

    def set(self, key, text):
        for i, (k, _) in enumerate(self.entries):
            if k == key:
                self.entries[i] = (k, text)
                return
        raise KeyError(key)


def parse(data):
    n, lowest, highest = struct.unpack_from("<III", data, 0)
    charmap = [struct.unpack_from("<HH", data, 12 + 4 * i) for i in range(n)]
    table = 4 * (n + 3)
    count = struct.unpack_from("<I", data, table)[0]
    base = table + 4
    entries = []
    for i in range(count):
        at = base + ENTRY_SIZE * i
        raw = data[at:at + KEY_SIZE]
        if raw.split(b"\0", 1)[-1].strip(b"\0") if b"\0" in raw else False:
            raise ValueError("bytes after a key's end: %r" % raw)
        key = raw.split(b"\0", 1)[0].decode("latin-1")
        offset = struct.unpack_from("<I", data, at + KEY_SIZE)[0]
        start = at + KEY_SIZE + offset
        end = start
        while data[end:end + 2] != b"\0\0":
            end += 2
        entries.append((key, data[start:end].decode("utf-16-le")))
    return StringFile([tuple(c) for c in charmap], entries, lowest, highest)


def build(sf):
    out = bytearray(struct.pack("<III", len(sf.charmap), sf.lowest, sf.highest))
    for char, glyph in sf.charmap:
        out += struct.pack("<HH", char, glyph)
    count = len(sf.entries)
    out += struct.pack("<I", count)
    texts = [text.encode("utf-16-le") + b"\0\0" for _, text in sf.entries]
    base = len(out)
    text_at = base + ENTRY_SIZE * count
    for i, (key, _) in enumerate(sf.entries):
        raw = key.encode("latin-1")
        if len(raw) > KEY_SIZE - 1:
            raise ValueError("key longer than 11 characters: %s" % key)
        field = base + ENTRY_SIZE * i + KEY_SIZE
        out += raw.ljust(KEY_SIZE, b"\0") + struct.pack("<I", text_at - field)
        text_at += len(texts[i])
    for t in texts:
        out += t
    return bytes(out)


def escape(text):
    return "".join(_ESCAPES.get(ch, ch) for ch in text)


def unescape(line):
    out = []
    i = 0
    while i < len(line):
        ch = line[i]
        if ch == "\\" and i + 1 < len(line) and line[i + 1] in _UNESCAPES:
            out.append(_UNESCAPES[line[i + 1]])
            i += 2
        else:
            out.append(ch)
            i += 1
    return "".join(out)


def to_text(sf, source_name=""):
    lines = [
        "; LEGO Racers 2 language strings%s, written by tools/modding/lr2mod.py strings-to-text." %
        (" (" + source_name + ")" if source_name else ""),
        "; Edit the line under each [KEY]; keep the keys. Escapes: \\n line feed, \\r carriage return,",
        "; \\t tab, \\\\ backslash. ~~X, ~~T ... are controller button pictures. Convert back with text-to-strings.",
        "; The @font line lists the characters the font can draw (code:glyph, hexadecimal code).",
        "@font %x %x %s" % (sf.lowest, sf.highest, " ".join("%x:%d" % cg for cg in sf.charmap)),
    ]
    for key, text in sf.entries:
        lines.append("[%s]" % key)
        lines.append(escape(text))
    return "\n".join(lines) + "\n"


def from_text(text, allow_missing_glyphs=False):
    lines = text.split("\n")
    if lines and lines[-1] == "":
        lines.pop()
    charmap = None
    lowest = highest = None
    entries = []
    i = 0
    while i < len(lines):
        line = lines[i].rstrip("\r") if not entries and not lines[i].startswith("[") else lines[i]
        if line.startswith("﻿"):
            line = line[1:]
        if line.startswith("[") and line.rstrip("\r").endswith("]"):
            key = line.rstrip("\r")[1:-1]
            if i + 1 >= len(lines):
                raise ValueError("no text line after [%s]" % key)
            value = lines[i + 1]
            if value.endswith("\r"):
                value = value[:-1]  # a file saved with Windows line ends
            entries.append((key, unescape(value)))
            i += 2
            continue
        if entries:
            raise ValueError("line %d: expected [KEY], found %r" % (i + 1, line))
        if line.startswith("@font "):
            parts = line.split()
            lowest, highest = int(parts[1], 16), int(parts[2], 16)
            charmap = []
            for item in parts[3:]:
                c, g = item.split(":")
                charmap.append((int(c, 16), int(g)))
        elif line.strip() and not line.startswith(";"):
            raise ValueError("line %d: unexpected %r" % (i + 1, line))
        i += 1
    if charmap is None:
        raise ValueError("no @font line")
    keys = [k for k, _ in entries]
    if len(set(keys)) != len(keys):
        raise ValueError("a key appears twice")
    if not allow_missing_glyphs:
        known = {c for c, _ in charmap}
        for key, value in entries:
            missing = sorted({ch for ch in value if ord(ch) not in known and ord(ch) >= 0x20})
            if missing:
                raise ValueError("[%s] uses characters the font does not have: %s" % (key, " ".join(repr(m) for m in missing)))
    return StringFile(charmap, entries, lowest, highest)
