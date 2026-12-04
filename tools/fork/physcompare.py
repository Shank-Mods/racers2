"""Compare two phystrace.py traces (retail and rebuild) of the same race.

    python tools/fork/physcompare.py RETAIL REBUILD [--car N] [--start FRAME]

Prints, for the car whose racer +0x58 is N (0: the player), the first
simulation step at which the car's physical state (orientation, position,
rotation, momenta, velocities, forces) differs at all, then the distance
between the two cars and both speeds at whole seconds after --start (the
step the race starts: 269 on Sandy Bay track 1). Uses the UpdateLegoCar
records (breakpoint index 0).
"""
import argparse
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from phystrace import records  # noqa: E402


def load(path, car):
    out = {}
    for r in records(path):
        if r["bp"] == 0 and struct.unpack_from("<i", r["racer"], 0x58)[0] == car:
            out.setdefault(r["frame"], r)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("retail")
    ap.add_argument("rebuild")
    ap.add_argument("--car", type=int, default=0)
    ap.add_argument("--start", type=int, default=269)
    a = ap.parse_args()
    A, B = load(a.retail, a.car), load(a.rebuild, a.car)
    first = None
    for frame in sorted(set(A) & set(B)):
        ca, cb = A[frame]["car"], B[frame]["car"]
        # Physical state +0x10..+0x58 and +0xa8..+0x114 (the car's state is at +0x58).
        if ca[0x68:0xb0] != cb[0x68:0xb0] or ca[0x100:0x16c] != cb[0x100:0x16c]:
            first = frame
            break
    print("first step with a different physical state: %s" % first)
    for second in range(0, 61):
        frame = a.start + second * 30
        if frame not in A or frame not in B:
            continue
        pa = struct.unpack_from("<3f", A[frame]["car"], 0x78)
        pb = struct.unpack_from("<3f", B[frame]["car"], 0x78)
        va = struct.unpack_from("<3f", A[frame]["car"], 0x118)
        vb = struct.unpack_from("<3f", B[frame]["car"], 0x118)
        print("%2d s  apart %8.3f  retail %5.1f mph  rebuild %5.1f mph" % (
            second, math.dist(pa, pb), math.hypot(*va) * 2.23741, math.hypot(*vb) * 2.23741))


if __name__ == "__main__":
    main()
