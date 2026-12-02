import csv, glob, json, re, sys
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
marked = set(); func = set(); guards = set()
for p in glob.glob(root + "/LEGO Racers 2/**/*.cpp", recursive=True) + glob.glob(root + "/LEGO Racers 2/**/*.h", recursive=True):
    t = open(p, encoding="utf-8", errors="replace").read()
    for m in re.finditer(r"//\s*(FUNCTION|STUB|SYNTHETIC|LIBRARY):\s*LEGORACERS2\s+0x([0-9a-fA-F]+)", t):
        a = int(m.group(2), 16); marked.add(a)
        if m.group(1) == "FUNCTION": func.add(a)
    for m in re.finditer(r"0x00([0-9a-fA-F]{6})\b", t):
        marked.add(int(m.group(1), 16))
    for m in re.finditer(r"ReportUnfinishedFunction\(0x([0-9a-fA-F]+)", t):
        guards.add(int(m.group(1), 16))
    for m in re.finditer(r"WEAPON_GUARD\(([0-9a-fA-F]{8})\)", t):
        guards.add(int(m.group(1), 16))
tot = {"untouched": 0, "drafted": 0, "matched": 0}
for i, (a, th) in enumerate(inv):
    if th or a in xiph or a >= 0x50D8B0: continue
    size = (inv[i + 1][0] if i + 1 < len(inv) else a) - a
    e = report.get(a)
    if a in func and e is not None and not e.get("stub") and e.get("matching", 0) >= 1.0: k = "matched"
    elif a in guards: k = "untouched"
    elif a in marked: k = "drafted"
    else: k = "untouched"
    tot[k] += size
all_ = sum(tot.values())
for k in tot: print("%-10s %7.1f KB %5.1f%%" % (k, tot[k] / 1024, 100.0 * tot[k] / all_))
