# Permuter: work log

Tool: `tools/fork/permuter/` (user guide: docs/permuter.md). Branch
`worktree-agent-ad45ce16a047f6139`, based on work/thiscall-windows 93cf67dc.

## Done

- Single-file scorer: compiles one .cpp with the project's VC6 flags, takes the
  function from the .obj (COMDAT section + CodeView length), resolves
  relocations to the baseline exe's addresses (link map, ICF-folded statics,
  PDB section contributions for file statics, string contents) and scores with
  reccmp's own FunctionComparator. Agrees with compare.py on every function
  checked (163 from baseline objects, 150 recompiled, `validate` 20/20).
- Parser (cparse.py) for statements/expressions: parses 609 of 637 candidate
  bodies, 99% of their expressions.
- Mutations (mutate.py, 25 kinds), search with plateau walk, minimisation and
  readability polish (search.py), parallel runner with state file, stop file,
  disk cap, below-normal/idle priority (permuter.py), apply.py with full-build
  verification.

## Left

- Inline helper toggling (needs scoring of every function of the TU).
- Temporaries for arbitrary sub-expressions (needs expression types).
- Functions defined in headers (no .cpp annotation) are not searched.

## Resume

Results and state live in `D:\lr2-work\permuter` (state.json, results/).
Rerun `permuter.py run ...` with the same options to continue; `status` for a
summary; `apply.py --dry-run` to see what would be applied.
