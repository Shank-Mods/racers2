"""Small helpers for scripted source edits (import from a throwaway script).

    insert_function(path, 0x00470810, text)   place a function block in address order
    set_slot(path, "g_effectSmokeDispatch", 1, "&EffectSmokeUpdate")
    replace(path, old, new)                   exact, single replacement
    remove(path, old)

insert_function keeps a file's annotated functions in ascending address order
(decomplint requires it): the block goes in front of the first annotated
function with a higher address, above that function's own comment lines, or at
the end of the file. It works for blocks without an annotation too; the address
only chooses the position. Files are written with LF line endings.
"""
import re

ANNOTATION = re.compile(r"^// (?:STUB|FUNCTION): LEGORACERS2 0x([0-9a-f]{8})")


def _read(path):
    with open(path, newline="") as f:
        return f.read()


def _write(path, text):
    with open(path, "w", newline="\n") as f:
        f.write(text)


def replace(path, old, new):
    text = _read(path)
    if text.count(old) != 1:
        raise SystemExit("%s: expected exactly one match for %r" % (path, old[:60]))
    _write(path, text.replace(old, new))


def remove(path, old):
    replace(path, old, "")


def insert_function(path, address, block):
    lines = _read(path).split("\n")
    target = None
    for index, line in enumerate(lines):
        match = ANNOTATION.match(line)
        if match and int(match.group(1), 16) > address:
            target = index
            break
    block_lines = block.strip("\n").split("\n") + [""]
    if target is None:
        while lines and lines[-1] == "":
            lines.pop()
        lines += [""] + block_lines
    else:
        while target > 0 and lines[target - 1].startswith("//"):
            target -= 1
        lines[target:target] = block_lines
    _write(path, "\n".join(lines))


def set_slot(path, table, index, expression):
    text = _read(path)
    start = text.index(table + " = {")
    open_brace = text.index("{", start)
    close = text.index("};", open_brace)
    body = text[open_brace + 1 : close]
    entries = body.split(",")
    if index >= len(entries):
        raise SystemExit("%s: %s has only %d entries" % (path, table, len(entries)))
    old = entries[index]
    leading = old[: len(old) - len(old.lstrip())]
    trailing = old[len(old.rstrip()) :]
    entries[index] = leading + expression + trailing
    _write(path, text[: open_brace + 1] + ",".join(entries) + text[close:])
