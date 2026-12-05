#!/usr/bin/env python3
"""Apply permuter results to a checkout, one function at a time, and keep only verified ones.

    python tools/fork/permuter/apply.py                       # every improvement in the results folder
    python tools/fork/permuter/apply.py 0x0041abf0 0x004b8f40   # chosen functions
    python tools/fork/permuter/apply.py --exact-only --promote   # only new 100% matches; promote STUBs

For each result: `git apply` its diff, incremental build, tools/compare.py, then
keep it only if the full build gives the single-file score (or better) and no
function that was exact before got worse; otherwise the diff is reverted.
Results whose file is listed in apply-avoid.txt (files other people are
editing) are skipped and stay as diffs. Nothing is committed.
"""
import argparse
import glob
import json
import os
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import config  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
APPLY_AVOID = os.path.join(HERE, "apply-avoid.txt")


def read_list(path):
    out = []
    if path and os.path.exists(path):
        with open(path) as f:
            for line in f:
                line = line.split("#", 1)[0].strip().replace("\\", "/").lower()
                if line:
                    out.append(line)
    return out


def avoided(rel, avoid):
    rel = rel.lower()
    return any(rel.startswith(a) for a in avoid)


def python():
    venv = os.path.join(config.MAIN, ".venv", "Scripts", "python.exe")
    return venv if os.path.exists(venv) else sys.executable


def build_and_compare(root, log_path):
    env = os.environ.copy()
    env["MSVC6_ROOT"] = config.TOOLCHAIN
    # A private TMP per apply process: VC6 builds sharing one TMP folder with another
    # build at the same time hit C1001 / "IL mismatch between P1 and P2" (run 2).
    tmp = os.path.join(config.WORK, "buildtmp-%d" % os.getpid())
    os.makedirs(tmp, exist_ok=True)
    env["TMP"] = env["TEMP"] = tmp
    m = config.MAIN
    build = [python(), "tools/build.py", "--jobs", "0", "--incremental",
             "--directx8-config", os.path.join(m, "build", "config", "directx8", "directx8-config.json"),
             "--resources", os.path.join(m, "build", "resources", "retail.res")]
    shfolder = os.environ.get("SHFOLDER_LIB") or \
        r"C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um\x86\ShFolder.Lib"
    if os.path.exists(shfolder):
        build += ["--shfolder-lib", shfolder]
    with open(log_path, "a", encoding="utf-8", errors="replace") as log:
        r = subprocess.run(build, cwd=root, env=env, stdout=log, stderr=subprocess.STDOUT)
        if r.returncode:
            return None
        subprocess.run([python(), "tools/compare.py"], cwd=root, env=env, stdout=log, stderr=subprocess.STDOUT)
    report = os.path.join(root, "build", "msvc", "reports", "LEGORACERS2.json")
    with open(report) as f:
        return {int(e["address"], 16): e.get("matching", 0) for e in json.load(f)["data"]}


def git(root, *args, input_text=None):
    return subprocess.run(["git"] + list(args), cwd=root, capture_output=True, text=True, input=input_text)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("addresses", nargs="*")
    p.add_argument("--root", default=config.ROOT, help="checkout to apply to (default: this one)")
    p.add_argument("--results", default=config.RESULTS)
    p.add_argument("--avoid", default=APPLY_AVOID)
    p.add_argument("--exact-only", action="store_true", help="only results that reached 100%%")
    p.add_argument("--max-cost", type=float, default=3.0, help="skip results below 100%% with a higher cost")
    p.add_argument("--min-gain", type=float, default=0.0, help="minimum gain in points")
    p.add_argument("--promote", action="store_true", help="turn STUB into FUNCTION for verified 100%% results")
    p.add_argument("--dry-run", action="store_true")
    args = p.parse_args()
    root = os.path.abspath(args.root)
    avoid = read_list(args.avoid)
    wanted = {int(a, 16) for a in args.addresses}

    results = []
    for path in glob.glob(os.path.join(args.results, "*.json")):
        with open(path) as f:
            meta = json.load(f)
        a = int(meta["address"], 16)
        if wanted and a not in wanted:
            continue
        if meta["new"] <= meta["old"] + args.min_gain / 100 + 1e-9:
            continue
        if args.exact_only and meta["new"] < 1.0:
            continue
        if meta["new"] < 1.0 and meta["cost"] > args.max_cost:
            print("skip 0x%08x %s: readability cost %.1f" % (a, meta["name"], meta["cost"]))
            continue
        if avoided(meta["file"], avoid):
            print("skip 0x%08x %s: %s is on the apply avoid list (diff left in %s)" % (
                a, meta["name"], meta["file"], args.results))
            continue
        results.append((meta, path[:-5] + ".diff"))
    results.sort(key=lambda r: (r[0]["file"], r[0]["address"]))
    print("%d results to try" % len(results))
    if args.dry_run or not results:
        for meta, _ in results:
            print("  %s %-50s %.2f%% -> %.2f%%  cost %.1f  %s" % (meta["address"], meta["name"], meta["old"] * 100,
                                                                 meta["new"] * 100, meta["cost"], meta["file"]))
        return 0

    log_path = os.path.join(config.WORK, "apply.log")
    print("building the starting point (log: %s)" % log_path)
    before = build_and_compare(root, log_path)
    if before is None:
        sys.exit("the starting build fails; see " + log_path)
    kept, rejected = [], []
    for meta, diff in results:
        a = int(meta["address"], 16)
        if git(root, "apply", "--check", diff).returncode:
            rejected.append((meta, "diff no longer applies"))
            print("REJECT %s %s: diff no longer applies" % (meta["address"], meta["name"]))
            continue
        git(root, "apply", diff)
        after = build_and_compare(root, log_path)
        reason = None
        if after is None:
            reason = "build failed"
        else:
            got = after.get(a, 0)
            if got < meta["new"] - 0.005:
                reason = "full build %.2f%%, single file %.2f%%" % (got * 100, meta["new"] * 100)
            worse = [x for x, v in before.items() if v >= 1.0 and after.get(x, 0) < 1.0]
            if worse:
                reason = "exact functions got worse: " + ", ".join("0x%08x" % x for x in worse[:5])
        if reason:
            git(root, "apply", "-R", diff)
            rejected.append((meta, reason))
            print("REJECT %s %s: %s" % (meta["address"], meta["name"], reason))
            after = build_and_compare(root, log_path)
            if after is not None:
                before = after
            continue
        drops = [(x, before[x], after.get(x, 0)) for x in before if after.get(x, 0) < before[x] - 0.005]
        kept.append((meta, after.get(a, 0)))
        print("KEEP   %s %s: %.2f%% -> %.2f%%%s" % (meta["address"], meta["name"], before.get(a, 0) * 100,
                                                  after.get(a, 0) * 100,
                                                  ("  (other drops: %s)" % ", ".join(
                                                      "0x%08x %.1f->%.1f" % (x, o * 100, n * 100)
                                                      for x, o, n in drops[:4])) if drops else ""))
        before = after
    if args.promote:
        exact = ["0x%08x" % int(m["address"], 16) for m, got in kept if got >= 1.0]
        for x in exact:
            r = subprocess.run([python(), os.path.join(root, "tools", "fork", "promote.py"), x], cwd=root,
                               capture_output=True, text=True)
            print((r.stdout + r.stderr).strip() or "promote " + x)
    print("\nkept %d, rejected %d. Nothing committed; review `git diff` in %s." % (len(kept), len(rejected), root))
    return 0


if __name__ == "__main__":
    sys.exit(main())
