"""Summarise a d3dlog frame: one line per draw call with the state it drew with.

    python d3dlog_state.py FRAME.txt [--all] [--from N] [--to N]

Each line shows the draw number and call, then the render states that matter
for visibility (Z, stencil, blend, cull, colour writes, alpha test, fog,
lighting), stage 0/1 colour and alpha ops, the textures on stages 0 and 1, the
vertex format and stride, and the world matrix's translation. Only states the
game has set are known; '?' means never set since the device was created.
By default only fields that changed since the previous draw are repeated in
full (others are shown as '.'); --all prints every field on every line.
"""
import argparse
import re

RS = {
    7: "Z", 8: "FILL", 9: "SHADE", 14: "ZW", 15: "AT", 19: "SRC", 20: "DST", 22: "CULL",
    23: "ZF", 24: "AREF", 25: "AF", 27: "AB", 28: "FOG", 52: "ST", 53: "SFAIL", 54: "SZFAIL",
    55: "SPASS", 56: "SF", 57: "SREF", 58: "SMASK", 59: "SWM", 137: "LIT", 168: "CWE",
    47: "ZBIAS", 29: "SPEC", 139: "AMB",
}
TSS = {1: "COP", 2: "CA1", 3: "CA2", 4: "AOP", 5: "AA1", 6: "AA2", 11: "TCI", 24: "TTF"}


def parse(path):
    rs, tss, tex, xf = {}, {}, {}, {}
    misc = {}
    draws = []
    for line in open(path):
        p = line.split()
        if not p or p[0].startswith("#"):
            continue
        tag = p[0]
        if tag == "RS":
            rs[int(p[1])] = int(p[2])
        elif tag == "TSS":
            tss[(int(p[1]), int(p[2]))] = int(p[3])
        elif tag == "TEX":
            tex[int(p[1])] = " ".join(p[2:4]) if p[2] != "null" else "null"
        elif tag == "XF":
            nums = [float(x) for x in re.findall(r"[-\d.e+]+", line.split("[", 1)[1])]
            xf[int(p[1])] = nums
        elif tag == "VS":
            misc["vs"] = p[1]
        elif tag == "SS":
            misc["stride"] = p[-1]
        elif tag in ("VP", "CLEAR", "BEGINSCENE", "ENDSCENE", "RT"):
            draws.append(("event", line.strip()))
        elif tag == "DRAW":
            state = {}
            for k, n in RS.items():
                state[n] = rs.get(k, "?")
            for st in (0, 1):
                for k, n in TSS.items():
                    state["%d%s" % (st, n)] = tss.get((st, k), "?")
                state["T%d" % st] = tex.get(st, "?")
            state["VS"] = misc.get("vs", "?")
            w = xf.get(256)
            state["W"] = "(%.1f %.1f %.1f)" % (w[12], w[13], w[14]) if w else "?"
            draws.append(("draw", " ".join(p[1:]), state))
        elif tag == "PROBE" or line.startswith("  PROBE"):
            draws.append(("event", line.strip()))
    return draws


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("frame")
    ap.add_argument("--all", action="store_true")
    ap.add_argument("--from", dest="start", type=int, default=0)
    ap.add_argument("--to", type=int, default=10 ** 9)
    args = ap.parse_args()
    prev = {}
    for item in parse(args.frame):
        if item[0] == "event":
            print("   ", item[1])
            continue
        _, call, state = item
        n = int(call.split()[0])
        if n < args.start or n > args.to:
            prev = state
            continue
        parts = []
        for k, v in state.items():
            if args.all or prev.get(k) != v:
                parts.append("%s=%s" % (k, v))
        print("DRAW %s | %s" % (call, " ".join(parts)))
        prev = state


if __name__ == "__main__":
    main()
