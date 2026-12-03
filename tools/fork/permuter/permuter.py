#!/usr/bin/env python3
"""Permuter: automatically raise the instruction match of non-exact functions.

    python tools/fork/permuter/permuter.py score 0x0041abf0
    python tools/fork/permuter/permuter.py validate --count 20
    python tools/fork/permuter/permuter.py one 0x0041abf0 --minutes 5
    python tools/fork/permuter/permuter.py run [--workers N] [--minutes 10] [--min 0.75] [--max 0.999]
    python tools/fork/permuter/permuter.py status

It needs a full build of this checkout first (tools/build.py, tools/compare.py):
the baseline is build/msvc (exe, pdb, map, report). Scratch builds and results
go to D:\\lr2-work\\permuter (LR2_PERMUTER_WORK). See docs/permuter.md.
"""
import argparse
import csv
import ctypes
import json
import multiprocessing
import os
import random
import subprocess
import sys
import time
import traceback

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))


def _preset_env(argv):
    """--results DIR / --state FILE become environment variables before config is
    imported, so the spawned workers (and search.write_result) see them as well."""
    for opt, var in (("--results", "LR2_PERMUTER_RESULTS"), ("--state", "LR2_PERMUTER_STATE")):
        for i, a in enumerate(argv):
            if a == opt and i + 1 < len(argv):
                os.environ[var] = os.path.abspath(argv[i + 1])
            elif a.startswith(opt + "="):
                os.environ[var] = os.path.abspath(a[len(opt) + 1:])


if __name__ == "__main__":
    _preset_env(sys.argv[1:])

import config  # noqa: E402

STATE = config.STATE
STOP = os.path.join(config.WORK, "STOP")
LOG = os.path.join(config.WORK, "permuter.log")
SUMMARY = os.path.join(config.RESULTS, "summary.csv")
DEFAULT_AVOID = os.path.join(config.WORK, "avoid.txt")

PRIORITY = {"idle": 0x40, "below": 0x4000, "normal": 0x20}


def log(msg):
    line = time.strftime("%H:%M:%S ") + msg
    print(line, flush=True)
    try:
        with open(LOG, "a", encoding="utf-8") as f:
            f.write(line + "\n")
    except OSError:
        pass


def set_priority(name):
    if os.name == "nt":
        k = ctypes.windll.kernel32
        k.SetPriorityClass(k.GetCurrentProcess(), PRIORITY[name])


def head_commit():
    try:
        return subprocess.run(["git", "rev-parse", "--short", "HEAD"], cwd=config.ROOT, capture_output=True,
                              text=True).stdout.strip()
    except OSError:
        return None


def parse_address(text, report):
    try:
        return int(text, 16)
    except ValueError:
        hits = [a for a, e in report.items() if e.get("name") == text or e.get("name", "").endswith("::" + text)]
        if len(hits) != 1:
            sys.exit("%s: %d matches" % (text, len(hits)))
        return hits[0]


def read_avoid(path):
    out = []
    if path and os.path.exists(path):
        with open(path) as f:
            for line in f:
                line = line.split("#", 1)[0].strip().replace("\\", "/")
                if line:
                    out.append(line.lower())
    return out


def is_avoided(path, avoid):
    rel = os.path.relpath(path, config.ROOT).replace("\\", "/").lower()
    return any(rel.startswith(a) or ("/" + a) in ("/" + rel) for a in avoid)


def candidates(report, lo, hi, avoid):
    import source

    idx = source.annotation_index()
    out = []
    for a, e in report.items():
        m = e.get("matching")
        if m is None or "recomp" not in e or e.get("library") or not (lo <= m < hi):
            continue
        if a not in idx or is_avoided(idx[a], avoid):
            continue
        out.append((m, a))
    out.sort(reverse=True)
    return [a for _, a in out]


def load_state():
    if os.path.exists(STATE):
        with open(STATE) as f:
            return json.load(f)
    return {"done": {}}


def save_state(state):
    tmp = STATE + ".tmp"
    with open(tmp, "w") as f:
        json.dump(state, f, indent=1)
    os.replace(tmp, STATE)


def append_summary(meta, seconds):
    os.makedirs(config.RESULTS, exist_ok=True)
    new = not os.path.exists(SUMMARY)
    with open(SUMMARY, "a", newline="") as f:
        w = csv.writer(f)
        if new:
            w.writerow(["time", "address", "name", "file", "old", "new", "gain", "cost", "attempts", "seconds",
                        "steps"])
        w.writerow([meta["time"], meta["address"], meta["name"], meta["file"], "%.4f" % meta["old"],
                    "%.4f" % meta["new"], "%.4f" % (meta["new"] - meta["old"]), "%.1f" % meta["cost"],
                    meta["attempts"], "%.0f" % seconds, meta["steps"]])


# ------------------------------------------------------------------ worker

_W = {}


def init_worker(priority, max_cost, work_root):
    set_priority(priority)
    import scorer

    _W["baseline"] = scorer.Baseline()
    _W["max_cost"] = max_cost
    _W["work"] = os.path.join(work_root, "w%d" % os.getpid())
    _W["commit"] = head_commit()
    os.makedirs(_W["work"], exist_ok=True)
    _W["disk_checked"] = 0
    _W["exe_mtime"] = baseline_mtime()


def baseline_mtime():
    try:
        return os.path.getmtime(os.path.join(config.BUILD_DIR, "LEGO Racers 2.exe"))
    except OSError:
        return None


def _should_stop():
    if os.path.exists(STOP):
        return True
    now = time.time()
    if now - _W.get("disk_checked", 0) > 60:
        _W["disk_checked"] = now
        if baseline_mtime() != _W["exe_mtime"]:
            log("the baseline build in %s changed (rebuilt?); stopping: scores would be wrong. "
                "Rebuild, run compare.py, then run the permuter again." % config.BUILD_DIR)
            open(STOP, "w").close()
            return True
        while not config.disk_ok():
            log("disk cap reached or D: nearly full; worker %d paused" % os.getpid())
            for _ in range(60):
                if os.path.exists(STOP):
                    return True
                time.sleep(1)
    return False


def run_one(task):
    address, seconds, seed = task
    import search

    if os.path.exists(STOP):
        return dict(address=address, status="stopped")
    t0 = time.time()
    try:
        s = search.FunctionSearch(_W["baseline"], address, _W["work"], seed=seed, max_cost=_W["max_cost"], log=log)
        last = {}

        def on_best(srch, best):
            last["meta"] = search.write_result(srch, best, base_commit=_W["commit"])

        best = s.run(seconds=seconds, should_stop=_should_stop, on_best=on_best)
        return dict(address=address, status="ok", old=s.base_score, new=best["score"], cost=best["cost"],
                    attempts=s.attempts, failures=s.compile_failures, seconds=time.time() - t0,
                    meta=last.get("meta"))
    except search.Stopped:
        return dict(address=address, status="stopped")
    except KeyboardInterrupt:
        return dict(address=address, status="stopped")
    except Exception as e:  # keep the run going
        return dict(address=address, status="error", error="%s: %s" % (type(e).__name__, e),
                    trace=traceback.format_exc()[-1500:], seconds=time.time() - t0)


# ------------------------------------------------------------------ commands

def cmd_score(args):
    import compiler
    import scorer
    import source

    b = scorer.Baseline()
    for text in args.functions:
        a = parse_address(text, b.report)
        fs = source.FunctionSource(a)
        work = os.path.join(config.WORK, "score%d" % os.getpid())
        obj, out = compiler.compile_tu(fs.unit(), fs.path, work)
        if not obj:
            print(out)
            continue
        s, res = b.score_obj(obj, a, want_diff=True)
        print("0x%08x %-50s report %.2f%%  single-file %.2f%%  (%s)" % (
            a, b.report[a]["name"], b.report[a]["matching"] * 100, s * 100, os.path.relpath(fs.path, config.ROOT)))


def cmd_validate(args):
    import compiler
    import scorer
    import source

    b = scorer.Baseline()
    cands = candidates(b.report, 0.0, 1.0001, [])
    rng = random.Random(args.seed)
    rng.shuffle(cands)
    n = bad = 0
    work = os.path.join(config.WORK, "validate%d" % os.getpid())
    t0 = time.time()
    for a in cands:
        if n >= args.count:
            break
        try:
            fs = source.FunctionSource(a)
        except KeyError:
            continue
        obj, out = compiler.compile_tu(fs.unit(), fs.path, work)
        if not obj:
            print("compile failed:", fs.path)
            continue
        s = b.score_obj(obj, a)
        r = b.report[a]["matching"]
        n += 1
        ok = s is not None and abs(s - r) * 100 <= args.tolerance
        bad += not ok
        print("%s 0x%08x report %6.2f%% single-file %s  %s" % (
            "ok  " if ok else "DIFF", a, r * 100, "%6.2f%%" % (s * 100) if s is not None else "missing",
            b.report[a]["name"]))
    print("%d functions, %d outside %.1f points, %.1f s" % (n, bad, args.tolerance, time.time() - t0))
    return 1 if bad else 0


def cmd_one(args):
    import scorer
    import search

    set_priority(args.priority)
    b = scorer.Baseline()
    a = parse_address(args.function, b.report)
    work = os.path.join(config.WORK, "one%d" % os.getpid())
    s = search.FunctionSearch(b, a, work, seed=args.seed, max_cost=args.max_cost, log=log)

    def on_best(srch, best):
        search.write_result(srch, best, base_commit=head_commit())

    best = s.run(seconds=args.minutes * 60, should_stop=lambda: os.path.exists(STOP), on_best=on_best)
    log("0x%08x %s: %.2f%% -> %.2f%%, %d attempts (%d did not compile) in %.0f s (%.0f/min)" % (
        a, s.name, s.base_score * 100, best["score"] * 100, s.attempts, s.compile_failures, s.seconds,
        s.attempts / max(s.seconds, 1) * 60))
    if best["body"] != s.fs.body:
        print(s.unified_diff(best["body"]))


def cmd_run(args):
    import scorer

    os.makedirs(config.WORK, exist_ok=True)
    if os.path.exists(STOP):
        os.remove(STOP)
    set_priority(args.priority)
    b = scorer.Baseline(load_reccmp=False)
    avoid = read_avoid(args.avoid)
    if args.functions:
        queue = [parse_address(t, b.report) for t in args.functions]
    else:
        queue = candidates(b.report, args.min, args.max, avoid)
    state = {"done": {}} if args.fresh else load_state()
    done = state["done"]
    queue = [a for a in queue if "0x%08x" % a not in done]
    if args.limit:
        queue = queue[:args.limit]
    workers = args.workers or max(1, (os.cpu_count() or 8) - 4)
    log("permuter: %d functions queued, %d workers, %.1f min each, work folder %s, results %s, state %s" % (
        len(queue), workers, args.minutes, config.WORK, config.RESULTS, STATE))
    if not queue:
        return
    rng = random.Random(args.seed)
    tasks = [(a, args.minutes * 60, rng.randrange(1 << 30)) for a in queue]
    ctx = multiprocessing.get_context("spawn")
    pool = ctx.Pool(workers, initializer=init_worker, initargs=(args.priority, args.max_cost, config.WORK))
    total_attempts = 0
    t0 = time.time()
    try:
        for r in pool.imap_unordered(run_one, tasks):
            key = "0x%08x" % r["address"]
            if r["status"] == "stopped":
                continue
            done[key] = {k: v for k, v in r.items() if k not in ("meta", "trace")}
            save_state(state)
            if r["status"] == "error":
                log("%s error: %s" % (key, r["error"]))
                continue
            total_attempts += r["attempts"]
            name = b.report.get(r["address"], {}).get("name", "")
            if r["new"] > r["old"] + 1e-9 and r.get("meta"):
                append_summary(r["meta"], r["seconds"])
                log("DONE %s %s: %.2f%% -> %.2f%% (%d attempts)" % (key, name, r["old"] * 100, r["new"] * 100,
                                                                     r["attempts"]))
            else:
                log("done %s %s: %.2f%%, no gain (%d attempts)" % (key, name, r["old"] * 100, r["attempts"]))
            if os.path.exists(STOP):
                log("stop file found; finishing")
                break
    except KeyboardInterrupt:
        log("interrupted; state saved, rerun the same command to resume")
    finally:
        pool.terminate()
        pool.join()
    minutes = (time.time() - t0) / 60
    log("finished: %d attempts in %.1f min (%.0f attempts/min overall)" % (
        total_attempts, minutes, total_attempts / max(minutes, 0.01)))


def cmd_status(args):
    state = load_state()
    done = state.get("done", {})
    ok = [r for r in done.values() if r.get("status") == "ok"]
    gained = [r for r in ok if r["new"] > r["old"] + 1e-9]
    exact = [r for r in ok if r["new"] >= 1.0]
    att = sum(r.get("attempts", 0) for r in ok)
    secs = sum(r.get("seconds", 0) for r in ok)
    print("%d functions finished, %d improved, %d now exact, %d errors" % (
        len(ok), len(gained), len(exact), sum(1 for r in done.values() if r.get("status") == "error")))
    if secs:
        print("%d attempts, %.0f attempts per worker-minute" % (att, att / secs * 60))
    for r in sorted(gained, key=lambda r: r["new"] - r["old"], reverse=True)[:args.top]:
        print("  0x%08x %6.2f%% -> %6.2f%%  cost %.1f" % (r["address"], r["old"] * 100, r["new"] * 100, r["cost"]))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("score", help="single-file score of functions (address or name)")
    s.add_argument("functions", nargs="+")
    s = sub.add_parser("validate", help="check single-file scores against the compare.py report")
    s.add_argument("--count", type=int, default=20)
    s.add_argument("--seed", type=int, default=1)
    s.add_argument("--tolerance", type=float, default=1.0, help="allowed difference in points")
    s = sub.add_parser("one", help="search one function in the foreground")
    s.add_argument("function")
    s.add_argument("--minutes", type=float, default=5)
    s.add_argument("--seed", type=int, default=None)
    s.add_argument("--max-cost", type=float, default=3.0)
    s.add_argument("--priority", choices=PRIORITY, default="below")
    s = sub.add_parser("run", help="search many functions in parallel (resumable)")
    s.add_argument("--workers", type=int, default=0, help="default: logical CPUs - 4")
    s.add_argument("--minutes", type=float, default=10, help="time per function")
    s.add_argument("--min", type=float, default=0.75)
    s.add_argument("--max", type=float, default=0.999)
    s.add_argument("--limit", type=int, default=0)
    s.add_argument("--functions", nargs="*")
    s.add_argument("--avoid", default=DEFAULT_AVOID, help="file of path prefixes not to search")
    s.add_argument("--max-cost", type=float, default=3.0, help="readability cost allowed below 100%%")
    s.add_argument("--priority", choices=PRIORITY, default="below")
    s.add_argument("--seed", type=int, default=None)
    s.add_argument("--fresh", action="store_true", help="ignore the state file")
    s = sub.add_parser("status", help="summary of the state file")
    s.add_argument("--top", type=int, default=30)
    for s in sub.choices.values():
        s.add_argument("--results", default=config.RESULTS, help="results folder (LR2_PERMUTER_RESULTS)")
        s.add_argument("--state", default=STATE, help="state file of finished functions (LR2_PERMUTER_STATE)")
    args = p.parse_args()
    os.makedirs(config.WORK, exist_ok=True)
    return {"score": cmd_score, "validate": cmd_validate, "one": cmd_one, "run": cmd_run,
            "status": cmd_status}[args.cmd](args)


if __name__ == "__main__":
    sys.exit(main() or 0)
