# Match-quality work on drafted functions

Raising the instruction match of already-drafted functions in rendering,
physics/collision, terrain, weapons, core and resources, by comparing them
with the original. Behaviour differences found this way are bugs and come
first; pure code-generation differences second.

## Building and comparing inside a worktree

A worktree (`.claude/worktrees/<name>`) has none of the git-ignored setup.
Nothing needs copying except one small file; everything else is referenced in
the main checkout by absolute path, read-only. Verified 2026-12-02:

1. Copy `reccmp-user.yml` (the path of the original executable) from the main
   checkout into the worktree root. It is ignored by git.
2. Point the build at the main checkout's toolchain, DirectX configuration and
   extracted resources (the DirectX JSON already names the main checkout's
   `.tools` folders by absolute path, so it works unchanged). Run from the
   worktree root, in Git Bash:

   ```sh
   M="C:/Users/lab2/Documents/Claude/LR2 Decomp/racers2"
   export MSVC6_ROOT="$M/.tools/msvc6-sp5"
   "$M/.venv/Scripts/python.exe" tools/build.py --jobs 0 \
     --directx8-config "$M/build/config/directx8/directx8-config.json" \
     --resources "$M/build/resources/retail.res" \
     --shfolder-lib "C:/Program Files (x86)/Windows Kits/10/Lib/10.0.26100.0/um/x86/ShFolder.Lib"
   "$M/.venv/Scripts/python.exe" tools/compare.py
   ```

   In PowerShell set `$env:MSVC6_ROOT` instead of `export`. `--toolchain`
   does the same as `MSVC6_ROOT`. Add `--incremental` for the edit loop.
3. Output goes to the worktree's own `build/msvc` (exe, pdb, map, reports), so
   the main checkout is never written. A full build took about 11 s with
   `--jobs 0`, compare.py about 12 s.

`tools/fork/compare_progress.py` compares against `docs/progress.md`, which
lags behind the branch, so its DROP/RISE lines include other agents' work. To
check your own changes, keep a copy of `build/msvc/reports/LEGORACERS2.json`
from the first compare and diff the `matching` values against it.

## Baseline (work/thiscall-windows at 5aaf435)

1013 implemented FUNCTION claims: 964 exact, 49 reviewed near matches.

## Functions improved

| Address | Function | Before | After | Notes |
| --- | --- | --- | --- | --- |

## Behaviour bugs found

None yet.
