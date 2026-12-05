#!/usr/bin/env python3
"""Post-apply safety check for permuter results (docs/permuter.md).

    python tools/fork/permuter/audit_swaps.py <commit> [<commit> ...]

For every annotated function whose body a commit changed, lists each pair of
statements in one block whose relative order the commit swapped, and runs the
pair through mutate.independent (the permuter's own effect analysis, with the
`&*(p + i)` fix of c27edf21). "OK" pairs are independent; "FLAG" pairs need a
hand look. Read every hunk as well: this catches moved statements only, not
flipped conditions or float regrouping. Read only; run from anywhere.
"""
import os, re, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.path.insert(0, os.path.join(ROOT, "tools", "fork", "permuter"))
import cparse, mutate, source

def git(*a):
    return subprocess.run(["git", *a], capture_output=True, cwd=ROOT).stdout.decode("latin-1")

norm = lambda s: re.sub(r"\s+", " ", s).strip()

def blocks(ctx):
    return [s for s in ctx.body.walk() if s.kind == "block"]

total_funcs = total_pairs = 0
for commit in sys.argv[1:]:
    files = [f for f in git("diff", "--name-only", commit + "^", commit).splitlines() if f.endswith(".cpp") and f.startswith("LEGO")]
    for f in files:
        old = git("show", "%s^:%s" % (commit, f)).replace("\r\n", "\n")
        new = git("show", "%s:%s" % (commit, f)).replace("\r\n", "\n")
        for m in cparse.ANNOTATION.finditer(new):
            addr = int(m.group(2), 16)
            try:
                ln = cparse.find_function(new, addr); lo = cparse.find_function(old, addr)
            except Exception:
                print('FINDFAIL 0x%08x' % addr); continue
            if not ln or not lo:
                continue
            nb = new[ln[1] + 1:ln[2]]; ob = old[lo[1] + 1:lo[2]]
            if norm(nb) == norm(ob):
                continue
            total_funcs += 1
            sig = new[ln[0]:ln[1]]
            try:
                params = cparse.parse_params(sig)
            except Exception:
                params = {}
            try:
                rt = cparse.return_type(sig)
            except Exception:
                rt = None
            try:
                cn = mutate.Ctx(nb, source.type_names(), params, rt)
                co = mutate.Ctx(ob, source.type_names(), params, rt)
            except Exception as e:
                print("PARSEFAIL 0x%08x %s %s" % (addr, f, e)); continue
            print("FUNC 0x%08x %s" % (addr, os.path.basename(f)))
            oldblocks = [[norm(co.text(c.a, c.b)) for c in b.children] for b in blocks(co)]
            for b in blocks(cn):
                kids = b.children
                texts = [norm(cn.text(c.a, c.b)) for c in kids]
                for i in range(len(kids)):
                    for j in range(i + 1, len(kids)):
                        for ot in oldblocks:
                            if texts.count(texts[i]) == 1 and texts.count(texts[j]) == 1 and ot.count(texts[i]) == 1 and ot.count(texts[j]) == 1 and ot.index(texts[i]) > ot.index(texts[j]):
                                total_pairs += 1
                                ok = mutate.independent(cn, kids[i], kids[j])
                                print("  %s now-first: %s\n       now-second: %s" % ("OK  " if ok else "FLAG", texts[i][:110], texts[j][:110]))
                                break
print("functions changed:", total_funcs, "reordered pairs:", total_pairs)
