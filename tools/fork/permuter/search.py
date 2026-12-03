"""Random search plus hill climbing over source mutations of one function."""
import difflib
import hashlib
import json
import os
import random
import re
import shutil
import time

import config
import compiler
import cparse
import mutate
import source

_PATTERNS = [
    (re.compile(r"\*\s*\("), 2.0),  # pointer arithmetic in place of indexing
    (re.compile(r"(?:[(!]|&&|\|\||\breturn)\s*(?:-?\d[\w.]*|NULL|FALSE|TRUE)\s*(?:==|!=|<=|>=|<|>)[^=]"), 1.0),  # 0 == x
    (re.compile(r"!\("), 1.0),
    (re.compile(r"\(\(\s*[A-Za-z_][\w: ]*\**\s*\)\s*\("), 2.0),  # ((T)(expr)) casts
    (re.compile(r"\bfor\s*\(\s*;"), 1.0),
    (re.compile(r"\bdo\s*\{"), 1.0),
    (re.compile(r"\bgoto\b"), 2.0),
    (re.compile(r"\bresult\d*\b"), 0.5),
]
_CAST = re.compile(r"\(\s*(?:const\s+)?[A-Za-z_]\w*\s*\*+\s*\)|\((?:LegoU32|LegoS32|LegoU16|LegoS16|LegoU8|LegoS8|"
                   r"LegoFloat|int|unsigned int|float|double|char|short)\)")


def readability_cost(orig, new):
    """Heuristic: how much harder the new body is to read (0 = no worse)."""
    cost = 0.0
    for pat, weight in _PATTERNS:
        grow = len(pat.findall(new)) - len(pat.findall(orig))
        if grow > 0:
            cost += grow * weight
    casts = len(_CAST.findall(new)) - len(_CAST.findall(orig))
    if casts > 0:
        cost += 2.0 * casts
    lines = new.count("\n") - orig.count("\n")
    if lines > 0:
        cost += 0.25 * lines
    return cost


def _hash(text):
    return hashlib.sha1(text.encode("latin-1", "replace")).hexdigest()


class Stopped(Exception):
    pass


class FunctionSearch:
    def __init__(self, baseline, address, work_dir, seed=None, max_cost=3.0, log=None):
        self.baseline = baseline
        self.address = address
        self.work_dir = work_dir
        self.rng = random.Random(seed)
        self.max_cost = max_cost
        self.log = log or (lambda msg: None)
        self.fs = source.FunctionSource(address)
        info = baseline.function_symbol(address)
        if info is None:
            raise KeyError("0x%08x: no rebuilt symbol" % address)
        self.symbol, self.objname, self.recomp = info
        self.params = cparse.parse_params(self.fs.signature)
        self.ret_type = cparse.return_type(self.fs.signature)
        self.types = source.type_names()
        self.attempts = 0
        self.compile_failures = 0
        self.seen = {}
        self.name = baseline.report.get(address, {}).get("name", "0x%08x" % address)

    # --- one evaluation
    def evaluate(self, body):
        key = _hash(body)
        if key in self.seen:
            return self.seen[key]
        self.attempts += 1
        obj, out = compiler.compile_tu(self.fs.unit(body), self.fs.path, self.work_dir)
        score = None
        if obj:
            try:
                code = self.baseline.extract(obj, self.symbol, self.objname, self.recomp)
                if code is not None:
                    score = self.baseline.score(self.address, self.recomp, code)
            finally:
                _cleanup(self.work_dir)
        else:
            self.compile_failures += 1
            _cleanup(self.work_dir)
        self.seen[key] = score
        return score

    def run(self, seconds=600, max_attempts=None, should_stop=lambda: False, on_best=None):
        start = time.time()
        orig = self.fs.body
        base_score = self.evaluate(orig)
        if base_score is None:
            raise RuntimeError("0x%08x does not compile or is missing from the object" % self.address)
        self.base_score = base_score
        best = dict(body=orig, score=base_score, cost=0.0, steps=[])
        cur = dict(best)
        stale = 0
        while best["score"] < 1.0:
            if time.time() - start > seconds or (max_attempts and self.attempts >= max_attempts):
                break
            if should_stop():
                raise Stopped()
            body = cur["body"]
            steps = list(cur["steps"])
            n = 1 + (self.rng.random() < 0.35) + (self.rng.random() < 0.15)
            for _ in range(n):
                r = mutate.random_mutation(body, self.types, self.params, self.ret_type, self.rng)
                if r:
                    body, name, _ = r
                    steps.append(name)
            if body == cur["body"]:
                stale += 1
                if stale > 200:
                    break  # nothing applies
                continue
            if _hash(body) in self.seen:
                stale += 1
                if stale > 400:
                    break
                continue
            score = self.evaluate(body)
            if score is None:
                continue
            cost = readability_cost(orig, body)
            cand = dict(body=body, score=score, cost=cost, steps=steps)
            better = score > best["score"] + 1e-9 or (abs(score - best["score"]) < 1e-9 and cost < best["cost"]
                                                       and best["body"] != orig)
            if better and (cost <= self.max_cost or score >= 1.0):
                best = cand
                stale = 0
                self.log("0x%08x %s: %.2f%% -> %.2f%% (cost %.1f, %s) after %d attempts" % (
                    self.address, self.name, base_score * 100, score * 100, cost, summarize(steps), self.attempts))
                if on_best:
                    on_best(self, best)
            if score >= cur["score"] - 1e-9 and cost <= self.max_cost + 2:
                cur = cand
            elif self.rng.random() < 0.03 and score >= cur["score"] - 0.02 and cost <= self.max_cost + 2:
                cur = cand  # occasionally step down to leave a local optimum
            stale += 1
            if stale > 80:
                cur = dict(best)
                stale = 0
        if best["body"] != orig:
            best = self.minimize(best, should_stop)
            if on_best:
                on_best(self, best)
        self.best = best
        self.seconds = time.time() - start
        return best

    def minimize(self, best, should_stop):
        """Revert each changed hunk that is not needed for the score (keeps diffs small)."""
        orig_lines = self.fs.body.splitlines(True)
        changed = True
        while changed:
            changed = False
            new_lines = best["body"].splitlines(True)
            sm = difflib.SequenceMatcher(None, orig_lines, new_lines, autojunk=False)
            ops = [op for op in sm.get_opcodes() if op[0] != "equal"]
            if len(ops) <= 1:
                break
            for tag, i1, i2, j1, j2 in ops:
                if should_stop():
                    return best
                trial = "".join(new_lines[:j1] + orig_lines[i1:i2] + new_lines[j2:])
                score = self.evaluate(trial)
                if score is not None and score >= best["score"] - 1e-9:
                    best = dict(body=trial, score=score, cost=readability_cost(self.fs.body, trial),
                                steps=best["steps"] + ["minimize"])
                    changed = True
                    break
        # polish: single mutations that read better and score the same (e.g. `125 > i` back to `i < 125`)
        tries = 0
        while best["cost"] > 0 and tries < 40 and not should_stop():
            tries += 1
            r = mutate.random_mutation(best["body"], self.types, self.params, self.ret_type, self.rng)
            if not r:
                continue
            body = r[0]
            cost = readability_cost(self.fs.body, body)
            if cost >= best["cost"]:
                continue
            score = self.evaluate(body)
            if score is not None and score >= best["score"] - 1e-9:
                best = dict(body=body, score=score, cost=cost, steps=best["steps"] + ["polish"])
        return best

    # --- results
    def unified_diff(self, body):
        rel = os.path.relpath(self.fs.path, config.ROOT).replace("\\", "/")
        a = self.fs.text.splitlines(True)
        b = self.fs.unit(body).splitlines(True)
        return "".join(difflib.unified_diff(a, b, "a/" + rel, "b/" + rel, n=3))


def summarize(steps):
    counts = {}
    for st in steps:
        counts[st] = counts.get(st, 0) + 1
    return ", ".join("%s x%d" % (k, v) if v > 1 else k for k, v in sorted(counts.items()))


def _cleanup(work_dir):
    for fn in os.listdir(work_dir):
        p = os.path.join(work_dir, fn)
        if os.path.isfile(p):
            try:
                os.remove(p)
            except OSError:
                pass
        elif fn == "tmp":
            for f2 in os.listdir(p):
                try:
                    os.remove(os.path.join(p, f2))
                except OSError:
                    shutil.rmtree(os.path.join(p, f2), ignore_errors=True)


def safe_name(name):
    return re.sub(r"[^A-Za-z0-9_.-]+", "_", name)[:80]


def write_result(search, best, results_dir=config.RESULTS, base_commit=None):
    """results/<address>_<name>.diff (git-applicable), .cpp (the function) and .json (scores)."""
    os.makedirs(results_dir, exist_ok=True)
    stem = os.path.join(results_dir, "%08x_%s" % (search.address, safe_name(search.name)))
    with open(stem + ".diff", "w", encoding="latin-1", newline="\n") as f:
        f.write(search.unified_diff(best["body"]))
    with open(stem + ".cpp", "w", encoding="latin-1", newline="\n") as f:
        f.write(search.fs.full_function(best["body"]))
    meta = dict(address="0x%08x" % search.address, name=search.name,
                file=os.path.relpath(search.fs.path, config.ROOT).replace("\\", "/"),
                old=search.base_score, new=best["score"], cost=best["cost"], steps=summarize(best["steps"]),
                attempts=search.attempts, compile_failures=search.compile_failures, base_commit=base_commit,
                time=time.strftime("%Y-%m-%d %H:%M:%S"))
    with open(stem + ".json", "w") as f:
        json.dump(meta, f, indent=1)
    return meta
