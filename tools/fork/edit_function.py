"""Replace text inside one STUB function body and promote it.

Usage: edit_function.py <file> <0xaddress> <old text> <new text>
The replacement is limited to that function, so identical text elsewhere in
the file is untouched. Re-run compare.py afterwards and revert if it got worse.
"""
import sys

path, addr, old, new = sys.argv[1:5]
lines = open(path).read().split("\n")
i = next(k for k, l in enumerate(lines) if l.strip() == "// STUB: LEGORACERS2 " + addr)
j = i
while lines[j] != "}":
    j += 1
block = "\n".join(lines[i:j + 1])
assert old in block, (path, addr, old)
block = block.replace(old, new).replace("// STUB:", "// FUNCTION:", 1)
lines[i:j + 1] = block.split("\n")
open(path, "w", newline="\n").write("\n".join(lines))
print("ok", addr)
