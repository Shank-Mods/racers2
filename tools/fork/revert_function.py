"""Restore one function to its committed (HEAD) version.

Usage: revert_function.py <file> <0xaddress>
Use when an experiment made a function worse but other edits in the file
should stay.
"""
import subprocess
import sys

path, addr = sys.argv[1:3]
head = subprocess.run(["git", "show", "HEAD:" + path], capture_output=True,
                      text=True, check=True).stdout.split("\n")
cur = open(path).read().split("\n")


def block(lines, tags):
    i = next(k for k, l in enumerate(lines) if l.strip() in tags)
    j = i
    while lines[j] != "}":
        j += 1
    return i, j


hi, hj = block(head, ["// STUB: LEGORACERS2 " + addr])
ci, cj = block(cur, ["// STUB: LEGORACERS2 " + addr, "// FUNCTION: LEGORACERS2 " + addr])
cur[ci:cj + 1] = head[hi:hj + 1]
open(path, "w", newline="\n").write("\n".join(cur))
print("reverted", addr)
