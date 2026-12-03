"""Compare every function-pointer table of the original with the rebuild's.

    python tools/fork/vtscan.py [--json FILE] [--all]

Finds the original's tables as runs of code pointers in .rdata/.data that
code takes the address of (an immediate or lea) or data points at; a table
ends at the next such label or the first word that is not a code pointer.
Each is matched to the rebuild table referenced by the counterpart of the
function that installs it (from the last compare.py report), or else to the
best-scoring rebuild table of similar length, and compared slot by slot:
same function by mapping, an identical copy (folded constants), a forwarding
bridge, or a small wrapper with the same calls and constants. Prints the
tables with a different length or a differing slot ("WEAK": the match itself
is doubtful). Known noise: constructor-transient and abstract (_purecall)
tables, runtime-filled tables, library (STRMBASE, Vorbis) tables. See
docs/wip/matching.md, "vtscan".

Needs a build and a compare.py report; nothing is executed.
"""
import bisect
import csv
import json
import os
import re
import struct
import sys
from collections import Counter, defaultdict

import capstone
from capstone import x86_const as X

import _common
import disasm

WT = _common.ROOT
OUT = sys.argv[sys.argv.index("--json") + 1] if "--json" in sys.argv else None
orig = disasm.Image(_common.original_exe())
reb = disasm.Image(os.path.join(WT, "build", "msvc", "LEGO Racers 2.exe"))


def sec(img, name):
    for n, s, z, r, q in img.sections:
        if n == name:
            return s, z
    raise KeyError(name)


def u32(img, va):
    b = img.read(va, 4)
    if not b or len(b) < 4:
        return None
    return struct.unpack("<I", b)[0]


# ---------------- names / mapping
report = json.load(open(os.path.join(WT, "build", "msvc", "reports", "LEGORACERS2.json")))
o2r = {}
o2name = {}
for e in report["data"]:
    a = int(e["address"], 16)
    o2name[a] = e["name"]
    if e.get("recomp"):
        o2r[a] = int(e["recomp"], 16)
r2o = defaultdict(set)
for a, b in o2r.items():
    r2o[b].add(a)

inv = []
for row in csv.DictReader(open(os.path.join(WT, "reccmp", "function-inventory.csv"))):
    inv.append(int(row["address"], 16))
    o2name.setdefault(int(row["address"], 16), row["name"])
inv.sort()
osizes = {}
for row in csv.DictReader(open(os.path.join(WT, "reccmp", "function-sizes.csv"))):
    if row["type"] == "function":
        osizes[int(row["address"], 16)] = int(row["size"])
folded = {}
for row in csv.DictReader(open(os.path.join(WT, "reccmp", "folded-functions.csv"))):
    folded[int(row["address"], 16)] = row["symbol"]

rsym = {}
for line in open(os.path.join(WT, "build", "msvc", "legoracers2.map"), errors="replace"):
    m = re.match(r"\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s", line)
    if m:
        a = int(m.group(2), 16)
        if a:
            rsym.setdefault(a, m.group(1))
rtext = sec(reb, ".text")
otext = sec(orig, ".text")
rfuncs = sorted(a for a in rsym if rtext[0] <= a < rtext[0] + rtext[1])


def in_text(img, v):
    s, z = sec(img, ".text")
    return v is not None and s <= v < s + z


def oend(a):
    if a in osizes:
        return a + osizes[a]
    i = bisect.bisect_right(inv, a)
    return inv[i] if i < len(inv) else otext[0] + otext[1]


def rend(a):
    i = bisect.bisect_right(rfuncs, a)
    return rfuncs[i] if i < len(rfuncs) else rtext[0] + rtext[1]


def runs(img):
    slots = {}
    for name in (".rdata", ".data"):
        s, z = sec(img, name)
        for va in range(s, s + z, 4):
            v = u32(img, va)
            if in_text(img, v):
                slots[va] = v
    return slots


md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
md.detail = True


def code_refs(img, funcs, endf, slots):
    refs = defaultdict(list)
    calls = []
    for f in funcs:
        e = endf(f)
        if e <= f or e - f > 0x20000:
            continue
        code = img.read(f, e - f)
        if not code:
            continue
        for ins in md.disasm(code, f):
            for op in ins.operands:
                v = None
                if op.type == X.X86_OP_IMM:
                    v = op.imm & 0xFFFFFFFF
                elif op.type == X.X86_OP_MEM and op.mem.base == 0 and op.mem.index == 0 and ins.mnemonic == "lea":
                    v = op.mem.disp & 0xFFFFFFFF
                if v is not None and v in slots:
                    refs[v].append((f, ins.address, ins.mnemonic, ins.op_str))
            if ins.mnemonic in ("call", "jmp") and ins.operands and ins.operands[0].type == X.X86_OP_MEM:
                mo = ins.operands[0].mem
                if mo.base != 0 and mo.index == 0:
                    calls.append((f, ins.address, ins.reg_name(mo.base), mo.disp))
    return refs, calls


def data_refs(img, slots):
    refs = set()
    for name in (".rdata", ".data"):
        s, z = sec(img, name)
        for va in range(s, s + z, 4):
            v = u32(img, va)
            if v in slots and va not in slots:
                refs.add(v)
    return refs


def tables(img, slots, crefs, drefs):
    labels = sorted(set(crefs) | drefs)
    out = {}
    lset = set(labels)
    for L in labels:
        n = 0
        va = L
        while va in slots and (va == L or va not in lset):
            n += 1
            va += 4
        out[L] = [slots[L + 4 * i] for i in range(n)]
    return out


ofuncs = [a for a in inv if otext[0] <= a < otext[0] + otext[1]]
oslots = runs(orig)
rslots = runs(reb)
ocrefs, ocalls = code_refs(orig, ofuncs, oend, oslots)
rcrefs, rcalls = code_refs(reb, rfuncs, rend, rslots)
odrefs = data_refs(orig, oslots)
rdrefs = data_refs(reb, rslots)
otabs = tables(orig, oslots, ocrefs, odrefs)
rtabs = tables(reb, rslots, rcrefs, rdrefs)

glob = {}
for root, _, files in os.walk(os.path.join(WT, "LEGO Racers 2")):
    for fn in files:
        if not fn.endswith((".cpp", ".h")):
            continue
        lines = open(os.path.join(root, fn), errors="replace").read().splitlines()
        for i, l in enumerate(lines):
            m = re.search(r"(GLOBAL|VTABLE): LEGORACERS2 (0x[0-9a-f]{8})", l)
            if m:
                glob[int(m.group(2), 16)] = (fn, i + 1)


def code_bytes(img, a, n=24):
    b = img.read(a, n) or b""
    out = b""
    for ins in md.disasm(b, a):
        out += bytes(ins.bytes)
        if ins.mnemonic in ("ret", "jmp"):
            return out
    return None


def forward(img, a, depth=0):
    """follow short forwarding bridges (pushes + one call/jmp + ret)."""
    if depth > 4:
        return a
    b = img.read(a, 48) or b""
    tgt = None
    n = 0
    for ins in md.disasm(b, a):
        n += 1
        if ins.mnemonic in ("call", "jmp") and ins.operands and ins.operands[0].type == X.X86_OP_IMM:
            if tgt is not None:
                return a
            tgt = ins.operands[0].imm & 0xFFFFFFFF
            if ins.mnemonic == "jmp":
                break
        elif ins.mnemonic == "ret":
            break
        elif ins.mnemonic in ("call", "jmp") or ins.mnemonic.startswith("j"):
            return a
        elif ins.mnemonic not in ("mov", "push", "pop", "lea", "xor"):
            return a
        if n > 10:
            return a
    if tgt is None:
        return a
    return forward(img, tgt, depth + 1)


def norm(img, a, endf):
    e = endf(a)
    if e - a > 0x4000 or e <= a:
        return None
    out = []
    for ins in md.disasm(img.read(a, e - a) or b"", a):
        if (ins.mnemonic == "call" or ins.mnemonic.startswith("j")) and ins.operands and ins.operands[0].type == X.X86_OP_IMM:
            t = ins.operands[0].imm & 0xFFFFFFFF
            if a <= t < e:
                out.append((ins.mnemonic, "L%x" % (t - a)))
            else:
                out.append((ins.mnemonic, t))
        else:
            out.append(bytes(ins.bytes))
    while out and out[-1] in (b"\x90", b"\xcc"):
        out.pop()
    return out


def same_retail(a, b):
    x = norm(orig, a, oend)
    return x is not None and x == norm(orig, b, oend)


def same_rebuild(a, b):
    x = norm(reb, a, rend)
    return x is not None and x == norm(reb, b, rend)


def sig(img, a, endf, mapping):
    e = min(endf(a), a + 0x60)
    out = []
    n = 0
    for ins in md.disasm(img.read(a, e - a) or b"", a):
        n += 1
        if n > 16:
            return None
        ops = ins.operands
        if ins.mnemonic in ("call", "jmp") and ops and ops[0].type == X.X86_OP_IMM:
            t = ops[0].imm & 0xFFFFFFFF
            out.append(("C", mapping(t)))
            if ins.mnemonic == "jmp":
                break
        elif ins.mnemonic.startswith("j") or ins.mnemonic in ("call", "jmp"):
            return None
        elif ins.mnemonic == "ret":
            out.append(("R", ins.op_str))
            break
        elif ins.mnemonic == "push" and ops[0].type == X.X86_OP_IMM:
            out.append(("P", ops[0].imm & 0xFFFFFFFF))
        elif ins.mnemonic in ("mov", "add", "sub") and len(ops) == 2 and ops[1].type == X.X86_OP_IMM and ops[0].type == X.X86_OP_REG:
            v = ops[1].imm & 0xFFFFFFFF
            r = ins.reg_name(ops[0].reg)
            if ins.mnemonic == "add" and v > 0x80000000:
                v = (-v) & 0xFFFFFFFF
                out.append(("sub", r, v))
            elif r != "edx":
                out.append((ins.mnemonic, r, v))
        elif ins.mnemonic == "mov" and len(ops) == 2 and ops[0].type == X.X86_OP_MEM and ops[1].type == X.X86_OP_IMM:
            out.append(("M", ops[0].mem.disp, ops[1].imm & 0xFFFFFFFF))
        elif ins.mnemonic == "mov" and len(ops) == 2 and ops[0].type == X.X86_OP_REG and ops[1].type == X.X86_OP_MEM and ops[1].mem.base == 0:
            out.append(("G", ops[1].mem.disp))
    return out


def resolve_r(t):
    return frozenset([t]) | frozenset(r2o.get(t, ()))


def same_sig(ot, rt):
    so = sig(orig, ot, oend, lambda t: o2r.get(t, ("o", t)))
    sr = sig(reb, rt, rend, lambda t: t)
    if not so or not sr or len(so) != len(sr):
        return False
    for x, y in zip(so, sr):
        if x[0] == "C" and y[0] == "C":
            if x[1] != y[1] and not (isinstance(x[1], tuple) and x[1][1] in r2o.get(y[1], ())):
                # allow identical rebuild copies
                if isinstance(x[1], tuple) or not same_rebuild(x[1], y[1]):
                    return False
        elif x[0] == "G":
            continue
        elif x != y:
            return False
    return True


def same_target(ot, rt):
    """returns ('ok'|'bad'|'unknown', detail)"""
    st, d = same_target1(ot, rt)
    if st != "ok" and same_sig(ot, rt):
        return "ok", "same small wrapper"
    return st, d


def same_target1(ot, rt):
    st, d = same_target0(ot, rt)
    if st != "ok":
        fr = forward(reb, rt)
        if fr != rt:
            st2, d2 = same_target0(ot, fr)
            if st2 == "ok":
                return "ok", "via bridge"
            if st2 == "unknown" or st == "unknown":
                return st2, d2
    return st, d


def same_target0(ot, rt):
    if ot in o2r and o2r[ot] == rt:
        return "ok", ""
    if rt in r2o and ot in r2o[rt]:
        return "ok", ""
    if ot in o2r and same_rebuild(o2r[ot], rt):
        return "ok", "identical rebuild copy"
    if rt in r2o and any(same_retail(ot, x) for x in r2o[rt]):
        return "ok", "identical retail copy"
    cb = code_bytes(orig, ot)
    if cb is not None and cb == code_bytes(reb, rt):
        return "ok", "equivalent copy"
    if ot in folded and rsym.get(rt) == folded[ot]:
        return "ok", "folded"
    if ot in o2r:
        return "bad", "expected %08x %s" % (o2r[ot], rsym.get(o2r[ot], "?"))
    if rt in r2o:
        return "bad", "rebuild slot is retail %s" % ",".join("%08x" % x for x in sorted(r2o[rt]))
    return "unknown", "retail %08x unrecovered" % ot


def score(otab, rtab):
    return sum(same_target(ot, rt)[0] == "ok" for ot, rt in zip(otab, rtab))


rrefs_by_func = defaultdict(set)
for RL, lst in rcrefs.items():
    for f, *_ in lst:
        rrefs_by_func[f].add(RL)

out = []
for L, otab in sorted(otabs.items()):
    owners = set(f for f, *_ in ocrefs.get(L, []))
    cands = set()
    for f in owners:
        rf = o2r.get(f)
        if rf is not None:
            cands |= rrefs_by_func.get(rf, set())
    best = None
    for RL in cands:
        sc = score(otab, rtabs.get(RL, []))
        if best is None or sc > best[0]:
            best = (sc, RL)
    if best is None or best[0] < max(1, len(otab) // 2):
        for RL, rtab in rtabs.items():
            if rtab and otab and len(otab) > 3 and abs(len(rtab) - len(otab)) <= 3:
                sc = score(otab, rtab)
                if sc >= max(2, len(otab) // 2) and (best is None or sc > best[0]):
                    best = (sc, RL)
    rec = {
        "label": "%08x" % L,
        "n": len(otab),
        "owners": ["%08x %s" % (f, o2name.get(f, "?")) for f in sorted(owners)],
        "code_ref": L in ocrefs,
        "data_ref": L in odrefs,
        "global": glob.get(L),
    }
    if best is None:
        rec["status"] = "nomatch"
        rec["otargets"] = ["%08x %s" % (t, o2name.get(t, "")) for t in otab]
    else:
        RL = best[1]
        rtab = rtabs[RL]
        rec["rlabel"] = "%08x" % RL
        rec["rname"] = rsym.get(RL, "?")
        rec["rn"] = len(rtab)
        slots = []
        bad = unk = 0
        for i in range(max(len(otab), len(rtab))):
            ot = otab[i] if i < len(otab) else None
            rt = rtab[i] if i < len(rtab) else None
            if ot is None or rt is None:
                slots.append((i * 4, ot, rt, "missing" if rt is None else "extra", ""))
                continue
            st, d = same_target(ot, rt)
            bad += st == "bad"
            unk += st == "unknown"
            slots.append((i * 4, ot, rt, st, d))
        rec["bad"] = bad
        rec["unknown"] = unk
        rec["slots"] = [
            ("+%02x" % o, "%08x" % (a or 0), o2name.get(a, "") if a else "", "%08x" % (b or 0), rsym.get(b, "") if b else "", st, d)
            for o, a, b, st, d in slots
        ]
        rec["status"] = "ok" if len(otab) == len(rtab) and bad == 0 else "MISMATCH"
    out.append(rec)

if OUT:
    json.dump({"tables": out, "rcalls": rcalls, "ocalls": ocalls}, open(OUT, "w"), indent=1)
for r in out:
    if r["status"] == "nomatch" and "--all" in sys.argv:
        print("== %s n=%d no rebuild table found (owner %s)" % (r["label"], r["n"], (r["owners"] or ["-"])[0]))
    if r["status"] != "MISMATCH":
        continue
    sl = r["slots"]
    ok = sum(s[5] == "ok" for s in sl)
    weak = ok < len(sl) / 2
    print("== %s -> %s %s n=%d rn=%d ok=%d%s" % (r["label"], r["rlabel"], r["rname"][:60], r["n"], r["rn"], ok, " WEAK" if weak else ""))
    if weak and "--all" not in sys.argv:
        continue
    for s in sl:
        if s[5] in ("ok", "unknown"):
            continue
        print("    %s %s %-30s | %s %-40s %s %s" % (s[0], s[1], s[2][:30], s[3], s[4][:40], s[5], s[6][:70]))
print(Counter(r["status"] for r in out))
