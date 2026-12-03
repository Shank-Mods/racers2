"""How much of the game has rewritten code, and which functions have none.

    python tools/fork/scope.py <repo root> <report.json> [--list] [--gap N]

Without --list: totals of untouched / drafted / matched bytes. An inventory
entry (excluding thunks, the xiph/ogg candidates and the C runtime from
0x50d8b0) is untouched when no source file mentions its address as a marker
or a 0x00xxxxxx comment, or when it is only a ReportUnfinishedFunction /
WEAPON_GUARD guard. An entry is also drafted when a source comment names an address
inside it (an unsplit function). A STUB/FUNCTION body that reports its own address counts
as untouched only when the guard is all it does (at most two statements);
otherwise the guard stands for one unfinished path of a drafted function.
An entry is matched when its FUNCTION row is exact, or when it starts with a
LIBRARY row and every LIBRARY/FUNCTION marker inside it is exact (library rows
from compare.py's <report>-library.json, e.g. the DirectShow base classes).

With --list: the untouched functions with sizes, grouped by address range.
A group is a run of untouched entries; runs separated by at most N touched
entries (--gap, default 2) are merged. Each function shows its PS2 name map
suggestion, the strings it references, the dispatch tables holding it, and its
touched callers, to say what the group is.

    python tools/fork/scope.py <repo root> <report.json> --initialisers [--max-size N]

With --initialisers: the C++ static initialiser bodies (the targets of the
jump thunks in the CRT table 0x0053d004-0x0053dee4, called by _initterm at
start-up) of at most N bytes (default 32), in table order. Each line gives the
body, its size, its scope class, the report score (or "-" when reccmp has not
paired it), the addresses it writes, the file that owns it (the GLOBAL marker of
a written address, else the next marked function) and its instructions. A
"shared" tag marks the per-file copies of header constants (2 pi, 1 / 0.25,
1 / 0.5, the start-light timing and the "noname" CharBuffer24) that every
retail file including the header computed for itself.
"""
import bisect, csv, glob, json, os, re, struct, sys

root = sys.argv[1]
inv = []
for r in csv.DictReader(open(root + "/reccmp/function-inventory.csv")):
    inv.append((int(r["address"], 16), r["thunk"] == "true"))
inv.sort()
xiph = set()
try:
    for r in csv.DictReader(open(root + "/reccmp/xiph-library-candidates.csv")):
        xiph.add(int(list(r.values())[0], 16))
except Exception:
    pass
report = {int(e["address"], 16): e for e in json.load(open(sys.argv[2]))["data"]}
# compare.py writes the LIBRARY rows (CRT, Ogg/Vorbis, DirectShow base classes)
# to <report>-library.json. An entry counts as matched when it starts with
# exact library or FUNCTION rows and every marker inside it is exact.
library_exact = set()
library_report = os.path.splitext(sys.argv[2])[0] + "-library.json"
if os.path.exists(library_report):
    library_exact = {int(e["address"], 16) for e in json.load(open(library_report))["data"]
                     if e.get("matching") == 1.0 and not e.get("stub")}
marked = set(); func = set(); guards = set(); partial = set(); library = set()
marker_re = re.compile(r"//\s*(FUNCTION|STUB|SYNTHETIC|LIBRARY):\s*LEGORACERS2\s+0x([0-9a-fA-F]+)")
for p in glob.glob(root + "/LEGO Racers 2/**/*.cpp", recursive=True) + glob.glob(root + "/LEGO Racers 2/**/*.h", recursive=True):
    t = open(p, encoding="utf-8", errors="replace").read()
    found = list(marker_re.finditer(t))
    for n, m in enumerate(found):
        a = int(m.group(2), 16); marked.add(a)
        if m.group(1) == "FUNCTION": func.add(a)
        if m.group(1) == "LIBRARY": library.add(a)
        body = t[m.end(): found[n + 1].start() if n + 1 < len(found) else len(t)]
        if re.search(r"ReportUnfinishedFunction\(0x0*%x\b" % a, body, re.I):
            code = re.sub(r"//[^\n]*", "", body)
            if code.count(";") > 2: partial.add(a)
    for m in re.finditer(r"0x00([0-9a-fA-F]{6})\b", t):
        marked.add(int(m.group(1), 16))
    for m in re.finditer(r"ReportUnfinishedFunction\(0x([0-9a-fA-F]+)", t):
        guards.add(int(m.group(1), 16))
    for m in re.finditer(r"WEAPON_GUARD\(([0-9a-fA-F]{8})\)", t):
        guards.add(int(m.group(1), 16))
mentioned = sorted(marked)


def inside(start, end):
    """A source comment names an address inside the entry (a function the
    inventory did not split off, written as "Retail 0x... (inside the
    inventory entry at 0x...)")."""
    i = bisect.bisect_right(mentioned, start)
    return i < len(mentioned) and mentioned[i] < end


def exact_marker(a):
    if a in library:
        return a in library_exact
    e = report.get(a)
    return a in func and e is not None and not e.get("stub") and e.get("matching", 0) >= 1.0


def library_matched(start, end):
    """The entry starts with a LIBRARY row and all markers inside are exact."""
    if start not in library:
        return False
    lo, hi = bisect.bisect_left(mentioned, start), bisect.bisect_left(mentioned, end)
    inner = [a for a in mentioned[lo:hi] if a in library or a in func]
    return all(exact_marker(a) for a in inner)


tot = {"untouched": 0, "drafted": 0, "matched": 0}
kind = {}
sizes = {}
for i, (a, th) in enumerate(inv):
    if th or a in xiph or a >= 0x50D8B0: continue
    size = (inv[i + 1][0] if i + 1 < len(inv) else a) - a
    e = report.get(a)
    if a in func and e is not None and not e.get("stub") and e.get("matching", 0) >= 1.0: k = "matched"
    elif library_matched(a, a + size): k = "matched"
    elif a in guards and a not in partial: k = "untouched"
    elif a in marked: k = "drafted"
    elif inside(a, a + size): k = "drafted"
    else: k = "untouched"
    tot[k] += size
    kind[a] = k
    sizes[a] = size
all_ = sum(tot.values())
for k in tot: print("%-10s %7.1f KB %5.1f%%" % (k, tot[k] / 1024, 100.0 * tot[k] / all_))


def list_initialisers():
    sys.path.insert(0, os.path.join(root, "tools", "fork"))
    import capstone
    import _common, disasm

    limit = int(sys.argv[sys.argv.index("--max-size") + 1]) if "--max-size" in sys.argv else 32
    image = disasm.Image(_common.original_exe())
    engine = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    owners = {}; global_files = {}
    any_marker = re.compile(r"//\s*(FUNCTION|STUB|SYNTHETIC|LIBRARY|GLOBAL):\s*LEGORACERS2\s+0x([0-9a-fA-F]+)")
    for p in glob.glob(root + "/LEGO Racers 2/**/*.cpp", recursive=True) + glob.glob(root + "/LEGO Racers 2/**/*.h", recursive=True):
        rel = os.path.relpath(p, root + "/LEGO Racers 2").replace("\\", "/")
        if rel.endswith("staticinitializers.h"): continue  # markers only, no owner
        for m in any_marker.finditer(open(p, encoding="utf-8", errors="replace").read()):
            (global_files if m.group(1) == "GLOBAL" else owners)[int(m.group(2), 16)] = rel
    owner_addrs = sorted(owners)

    def owner(body, writes):
        for w in writes:
            if w in global_files: return global_files[w]
        i = bisect.bisect_right(owner_addrs, body)
        return owners[owner_addrs[i]] + "?" if i < len(owner_addrs) else "?"

    def value(address):
        return round(struct.unpack("<f", image.read(address, 4))[0], 5)

    def shared(shape, reads, text):
        values = tuple(value(r) for r in reads)
        if shape == "fld [X] ; fadd st(0), st(0) ; fstp [X]" and values == (3.14159,): return True
        if shape == "fld [X] ; fdiv [X] ; fstp [X]" and values in ((1.0, 0.25), (1.0, 0.5)): return True
        if shape == "fld [X] ; fmul [X] ; fsub [X] ; fstp [X]" and values == (0.8, 3.0, 0.8): return True
        return shape == "push X ; mov ecx, X ; call X" and image.cstring(int(text.split()[1], 16), 16) == "noname"

    total = count = 0
    table = 0x0053D004
    while table < 0x0053DEE8:
        entry = struct.unpack("<I", image.read(table, 4))[0]
        table += 4
        head = image.read(entry, 5) if entry else b""
        if not head or head[0] != 0xE9: continue
        body = (entry + 5 + struct.unpack_from("<i", head, 1)[0]) & 0xFFFFFFFF
        size = sizes.get(body)
        if size is None or size > limit: continue
        lines, writes, reads = [], [], []
        for ins in engine.disasm(image.read(body, size), body):
            if ins.mnemonic == "nop": continue
            text = "%s %s" % (ins.mnemonic, ins.op_str)
            lines.append(text.strip())
            m = re.match(r"(mov|fstp)\s+\w+ ptr \[(0x[0-9a-f]+)\]", text)
            if m: writes.append(int(m.group(2), 16))
            m = re.match(r"mov ecx, (0x[0-9a-f]+)$", text)
            if m: writes.append(int(m.group(1), 16))
            reads += [int(x, 16) for x in re.findall(r"^f\w+ dword ptr \[(0x[0-9a-f]+)\]", text) if not text.startswith("fstp")]
            if ins.mnemonic in ("ret", "jmp"): break
        text = " ; ".join(l for l in lines if l != "ret")
        shape = re.sub(r"\w+ ptr ", "", re.sub(r"0x[0-9a-f]+", "X", text))
        e = report.get(body)
        score = "-" if e is None else ("stub" if e.get("stub") else "%.0f%%" % (100 * e.get("matching", 0)))
        tag = " shared" if shared(shape, reads, text) else ""
        print("%08x %3d %-9s %-5s %s%s | %s | %s" % (body, size, kind.get(body, "?"), score, owner(body, writes), tag,
                                               ",".join("%08x" % w for w in writes), text))
        total += size; count += 1
    print("\n%d initialisers of at most %d bytes, %.1f KB" % (count, limit, total / 1024.0))


if "--initialisers" in sys.argv:
    list_initialisers()
    sys.exit(0)

if "--list" not in sys.argv:
    sys.exit(0)

sys.path.insert(0, os.path.join(root, "tools", "fork"))
import capstone
from capstone import x86_const as x86
import _common, disasm

gap = int(sys.argv[sys.argv.index("--gap") + 1]) if "--gap" in sys.argv else 2
image = disasm.Image(_common.original_exe())
starts, names, ps2, _ = disasm.load_names()
startset = set(starts)
ps2short = {}
for r in csv.DictReader(open(_common.NAME_MAP, newline="")):
    ps2short[int(r["pc_address"], 16)] = "%s (%s)" % (r["ps2_name"], r["confidence"][0])

# Call graph from E8 rel32 calls inside every inventory entry.
code = {}
callers = {}
order = [a for a, _ in inv]
for i, a in enumerate(order):
    end = order[i + 1] if i + 1 < len(order) else a
    if a >= 0x50D8B0 or end <= a: continue
    blob = image.read(a, end - a) or b""
    code[a] = blob
    for j in range(len(blob) - 4):
        if blob[j] == 0xE8:
            target = (a + j + 5 + struct.unpack_from("<i", blob, j + 1)[0]) & 0xFFFFFFFF
            if target in startset:
                callers.setdefault(target, set()).add(a)

# Dispatch tables: aligned words in .rdata/.data pointing at untouched entries.
tables = {}
for name, start, size, raw, rsize in image.sections:
    if name not in (".rdata", ".data"): continue
    data = image.data[raw: raw + rsize]
    for off in range(0, len(data) - 3, 4):
        w = struct.unpack_from("<I", data, off)[0]
        if kind.get(w) == "untouched":
            tables.setdefault(w, []).append(start + off)

engine = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
engine.detail = True


def strings_of(a):
    found = []
    for ins in engine.disasm(code.get(a, b""), a):
        for op in ins.operands:
            v = None
            if op.type == x86.X86_OP_IMM: v = op.imm & 0xFFFFFFFF
            elif op.type == x86.X86_OP_MEM and op.mem.disp: v = op.mem.disp & 0xFFFFFFFF
            if v is None or v in startset: continue
            s = image.cstring(v, 48)
            if s and s not in found: found.append(s)
    return found


untouched = [a for a in order if kind.get(a) == "untouched"]
listed = [a for a in order if a in kind]
groups = []
current = []
touched_run = 0
for a in listed:
    if kind[a] == "untouched":
        if current and touched_run > gap:
            groups.append(current); current = []
        current.append(a); touched_run = 0
    else:
        touched_run += 1
if current: groups.append(current)
groups.sort(key=lambda g: -sum(sizes[a] for a in g))
for g in groups:
    total = sum(sizes[a] for a in g)
    print("\n## 0x%08x-0x%08x  %d bytes in %d functions" % (g[0], g[-1] + sizes[g[-1]], total, len(g)))
    for a in g:
        notes = []
        if a in ps2short: notes.append("PS2 " + ps2short[a])
        s = strings_of(a)
        if s: notes.append("strings " + ", ".join('"%s"' % x for x in s[:3]))
        if a in tables: notes.append("table " + ", ".join("%08x" % t for t in tables[a][:3]))
        cs = sorted(callers.get(a, ()))
        if cs:
            notes.append("called by " + ", ".join(
                "%08x%s" % (c, "" if kind.get(c) == "untouched" else " " + names.get(c, "?")) for c in cs[:4]))
        print("  %08x %6d  %s" % (a, sizes[a], "; ".join(notes)))
