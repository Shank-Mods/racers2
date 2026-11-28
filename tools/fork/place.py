"""Insert annotated function blocks into a source file in address order.

decomplint requires functions in a file to appear in ascending address order.
Import and call place(path, [(address, text), ...]); each text starts with its
comment and annotation lines.
"""
import re

ANNOT = re.compile(r"\s*// (?:FUNCTION|STUB|LIBRARY): LEGORACERS2 0x([0-9a-f]+)")


def place(path, blocks):
    lines = open(path).read().rstrip("\n").split("\n")
    for addr, text in sorted(blocks, reverse=True):
        pos = None
        for i, line in enumerate(lines):
            m = ANNOT.match(line)
            if m and int(m.group(1), 16) > addr:
                j = i
                while j > 0 and lines[j - 1].startswith("//") and not re.match(
                        r"\s*// (?:FUNCTION|STUB|LIBRARY|GLOBAL)", lines[j - 1]):
                    j -= 1
                pos = j
                break
        blk = text.rstrip("\n").split("\n") + [""]
        if pos is None:
            lines += [""] + blk[:-1]
        else:
            lines[pos:pos] = blk
    open(path, "w", newline="\n").write("\n".join(lines) + "\n")
