# Permuter: automatic match improvement

`tools/fork/permuter/` tries small, behaviour-preserving rewrites of one
function's source, compiles each with the project's exact VC6 flags, scores
the result against the original exe the same way `tools/compare.py` does, and
keeps the best. It runs many functions in parallel, in the background, and
writes every improvement as a ready-to-apply diff. `apply.py` then applies
chosen results to a checkout, rebuilds fully and keeps only what the full
build confirms.

It is a helper for the last few percent (register allocation, instruction
order, stack layout), not a substitute for understanding a function: a result
is a suggestion to review like any other change.

## How it works

1. **Baseline.** The permuter reads this checkout's last full build
   (`build/msvc`: exe, pdb, map and the compare.py report) and loads reccmp's
   comparison database from it once per worker, with the repository's patches
   (`tools/reccmp_asmcmp.py`), exactly as compare.py does.
2. **One attempt.** It finds the function's annotation (`// FUNCTION:` or
   `// STUB:` + address) in `LEGO Racers 2/src`, mutates only the body, and
   compiles **only that .cpp** with the flags in `build/msvc/incremental-flags.txt`
   (0.1-0.5 s). The `.obj` has one COMDAT section per function; the function's
   bytes and length come from its section and CodeView record, and every
   relocation is resolved to the address the same symbol has in the baseline
   exe (link map, PDB statics and section contributions, string contents).
   The bytes are placed at the function's baseline address and scored with
   reccmp's own sanitizer and diff (`FunctionComparator`), so calls, globals,
   strings and floats compare by name as in the full report.
3. **Agreement.** `permuter.py validate` compiles unchanged sources and
   compares: 20 of 20 (and about 290 in development, all score ranges) agree
   with compare.py to the hundredth of a percent.
4. **Search.** Random mutations (1-3 per attempt) from the current candidate;
   anything that scores better becomes the best and is written to the results
   folder at once; equal scores are accepted as the current point (plateau
   walk), occasionally a slightly worse one, and the walk returns to the best
   after 80 attempts without progress. Duplicate sources are never compiled
   twice. At the end, `minimize` switches unneeded inline toggles back and
   applies further single mutations that keep the score while lowering the
   readability cost or the number of changed lines. It never splices diff
   hunks: reverting half of a moved statement would duplicate or drop it.

Speed: a compile takes 0.1-0.5 s, so one worker makes 250-450 attempts a
minute on small files with the PC otherwise idle; the trial run averaged
175 per worker-minute and 4,450 per minute overall with 28 workers.

### Mutations (tools/fork/permuter/mutate.py)

All of them are meant to keep behaviour; each one checks its own conditions and
does nothing when it cannot prove them.

| Mutation | What | Guard |
| --- | --- | --- |
| swap_stmts | swap two adjacent statements/declarations | read/write sets do not interact: locals by name, fields by base type and member name, any call or pointer/array access is a memory barrier; scalar declarations only (no constructors) |
| swap_operands | `a + b` -> `b + a` (`* & \| ^ == !=`), `a < b` -> `b > a` | both sides free of side effects |
| flip_if | `if (c) A else B` -> `if (!c) B else A` | `==`/`!=` inverted exactly; anything else becomes `!(...)` |
| cond_style | `x != 0` <-> `x`, `x == 0` <-> `!x` | only where the truth value is used |
| incdec | `i++` <-> `++i` <-> `i += 1` | statement or for-step only, pure target |
| for_to_while / while_to_for / while_to_do | loop forms | no `continue` for for->while; pure condition for the do-while guard |
| index_to_pointer / pointer_to_index | `a[i]` <-> `*(a + i)` | |
| inline_temp | `T t = e; ... f(t)` -> `f(e)` | one use, nothing in between writes what `e` reads, scalar `T` (a cast keeps the conversion when the types differ) |
| return_temp | `return e;` -> `T result = e; return result;` | scalar return type |
| remove_cast / add_cast | `(T)x` where x is declared `T` | no conversion either way |
| split_decl / split_init / merge_init | `T a, b;`, `T a = e;` <-> `T a; a = e;` | scalar types |
| sink_decl / hoist_decl | move an uninitialised declaration into the only block using it, or to the top | not into a loop body; no other use of the name |
| split_assign / merge_assign | `x = a + b;` <-> `x = a; x += b;` | local `x`, `a` of x's type, `b` does not mention `x` |
| ternary_to_if / if_to_ternary | `x = c ? a : b;` <-> if/else | pure target; local scalar for the reverse |
| split_chain | `a = b = c;` -> `b = c; a = b;` | pure locals |
| signedness | `LegoS32` <-> `LegoU32` (and int/unsigned) for a local | every use is `++`, `--`, `+= n`, `-= n`, `== n`, `!= n` or `= n` |
| inline_toggle (search.py) | a helper called by the function and defined above it in the same file: plain / `inline` / `LR2_FORCEINLINE` | only `static` helpers (any of the three) or helpers that are already inline (inline <-> force), so linkage never changes; the attempt is rejected if any other annotated function of the file scores lower |

Not implemented: changing `char`/`short`/`float`/`double` types (they change
results in general), introducing temporaries for arbitrary sub-expressions
(the type is unknown without a real front end), functions defined in headers.
These remain manual tricks (see docs/wip/matching.md, "Patterns").

A compile error simply rejects the attempt. There is no runtime test: the
guards above are the safety net, plus review when applying.

## Readability rule

Every candidate gets a readability cost (search.py `readability_cost`): pointer
arithmetic instead of indexing +2, a constant on the left of a comparison +1,
`!(...)` +1, an added cast +2, `for (;` / `do {` +1, `goto` +2, a
`result` temporary +0.5, each added line +0.25. A result below 100% is only
accepted with cost <= 3 (`--max-cost`); a result that reaches 100% is always
kept, but still read it before applying. When two candidates score the same,
the cheaper one wins, and `minimize` tidies the winner. Even so, read each
result: the trial's winners still carried noise such as `*(p + i)` or
`(LegoS32)i` that a hand edit removed while keeping 100% (check each edit with
`permuter.py score <address>`, a few seconds). Some odd-looking forms are
load-bearing: `8 > corner`, or explicit parentheses around float products.

## Portability rule

The permuter only produces standard C++ (no `__asm`, no MSVC-only constructs),
so its diffs need no `#if LR2_MSVC_X86_TRICKS` branch: the same source is the
portable source. It never edits inside `#if` blocks of a function whose body it
cannot parse, and opaque statements (preprocessor lines, `__asm`) are never
moved. If you hand-edit a result into a matching trick, the usual rule in
docs/porting.md applies.

## Running it

Prerequisites: a full build and compare of the checkout you run it in
(docs/wip/matching.md, "Building and comparing inside a worktree"), the
main checkout's `.tools` and `.venv` (the permuter finds them through
`LR2_MAIN_CHECKOUT`, default `C:\Users\lab2\Documents\Claude\LR2 Decomp\racers2`).
Use the main checkout's Python (`.venv\Scripts\python.exe`).

```sh
P="C:/Users/lab2/Documents/Claude/LR2 Decomp/racers2/.venv/Scripts/python.exe"
"$P" tools/fork/permuter/permuter.py validate --count 20      # scorer agrees with compare.py?
"$P" tools/fork/permuter/permuter.py score 0x0041abf0          # one function, single-file score
"$P" tools/fork/permuter/permuter.py one 0x0041abf0 --minutes 5
"$P" tools/fork/permuter/permuter.py run --minutes 10           # all 75..99.9% functions
"$P" tools/fork/permuter/permuter.py run --min 0.9 --limit 20 --minutes 3
"$P" tools/fork/permuter/permuter.py status
```

`run` options: `--workers` (default: logical CPUs - 4, so 28 here),
`--minutes` per function, `--min`/`--max` score window, `--functions` explicit
list, `--avoid FILE` (path prefixes not to search, default
`D:\lr2-work\permuter\avoid.txt`), `--priority below|idle`, `--max-cost`,
`--fresh` (ignore the state file), `--results DIR` / `--state FILE` (keep a
run's results and finished list apart from an earlier run's; also
`LR2_PERMUTER_RESULTS` / `LR2_PERMUTER_STATE`). To skip what an earlier run
already searched, start the new state file as a copy of the old one.

Workers run at below-normal priority (or idle), and so do their compilers, so
the PC stays usable.

Do not rebuild the checkout the permuter reads (its `build/msvc`) while it
runs: the baseline would no longer match. The workers notice a changed exe
within a minute and stop. Apply results after the run, or in another worktree
(`apply.py --root`).

**Unattended (overnight):** open a terminal in the checkout and run, e.g.

```sh
"$P" tools/fork/permuter/permuter.py run --minutes 15 --priority idle
```

It works through every candidate (about 630 functions at 75-99.9% on
2026-12-03: 15 min each with 28 workers is about 6 hours). **Stop** with
Ctrl+C or by creating the file `D:\lr2-work\permuter\STOP` (workers finish
their current attempt). **Resume** by running the same command again: finished
functions are recorded in `D:\lr2-work\permuter\state.json` and skipped
(`--fresh` starts over). Results already written stay. Pass the same
`--results`/`--state` again when resuming; `status` takes `--state` too.

The checkout's `build/msvc` may be a directory junction to another drive
(`mklink /J build\msvc D:\lr2-work\permuter-build\msvc`) to keep C: free;
build.py, compare.py and the permuter all go through it unchanged.

### Files (D:\lr2-work\permuter, `LR2_PERMUTER_WORK`)

- `w<pid>/`: each worker's scratch folder; every attempt's source and object
  are deleted right after scoring.
- `results/<address>_<name>.diff`: git-applicable diff of the .cpp for the best
  version found; `.cpp`: the improved function alone; `.json`: old/new score,
  readability cost, mutations used, attempts, base commit.
- `results/summary.csv`: one row per improved function.
- `state.json`, `permuter.log`, `apply.log`.

Disk guard: a worker pauses while the work folder exceeds 5 GB
(`LR2_PERMUTER_CAP_GB`) or the drive has less than 5 GB free
(`LR2_PERMUTER_MIN_FREE_GB`). In practice the folder stays at a few MB.

## Applying results

```sh
"$P" tools/fork/permuter/apply.py --dry-run          # what would be tried
"$P" tools/fork/permuter/apply.py                    # all improvements
"$P" tools/fork/permuter/apply.py 0x0041abf0          # chosen functions
"$P" tools/fork/permuter/apply.py --exact-only --promote
```

For each result, in file order: `git apply` the diff (skipped when the file
changed since), incremental build, compare.py; the change is kept only if the
full build gives at least the single-file score and no function that was 100%
before dropped; otherwise it is reverted (`git apply -R`) and rebuilt. Files in
`tools/fork/permuter/apply-avoid.txt` (files other people are editing) are
skipped: their results stay as diffs for their owners. `--promote` turns
`// STUB:` into `// FUNCTION:` for results that reached 100% (tools/fork/promote.py).
Nothing is committed: read `git diff`, reject anything that reads worse than
it should, run clang-format, and commit.

Post-apply check, after the commit: `python tools/fork/permuter/audit_swaps.py
<commit>` lists every pair of statements whose order the commit swapped and
runs each through the permuter's effect analysis (`OK` independent, `FLAG`
to read by hand; a moved declaration without initialiser is flagged but
harmless). apply.py cannot catch an order change that alters behaviour (the
build still scores better: run 3's DrawWeaponCorkscrew), so read every hunk
as well; flipped conditions and float regrouping are not covered by the script.

Results are diffs against the commit recorded in their .json (`base_commit`);
after the sources move on, rerun the permuter for stale ones.
