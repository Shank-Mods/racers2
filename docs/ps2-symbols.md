# PS2 symbol name map

The North American PlayStation 2 release of LEGO Racers 2 (`SLUS_200.42`,
SHA-256 `4525f89a6a07c4c4a4af996cd279b1719b7179c679fd474f22b61f032a5bb810`)
shipped unstripped. It was built with Metrowerks CodeWarrior for PS2
(`MW MIPS C Compiler 2.4.1.01`) from the same codebase as the PC game; the PC
executable even contains the PS2 product codes (see the region flag at
application dispatch slot `0x7c`).

The ELF contains:

| Content | Count |
| --- | ---: |
| Named functions (`FUNC` symbols) | 5,367 |
| ...of which C++ methods (mangled, with parameter types) | 3,335 in 399 classes |
| Named global objects (`OBJECT` symbols) | 4,419 |
| Source files named by static-initialiser symbols | ~100 |
| Files with full debug info (`.debug`) | 2 (`Overlay\Font.cpp`, `Overlay\Loading Screens.cpp`) |

Original source paths have the form `E:\Dev\Lego Racers 2\Game Code\...`.
The executable itself is not part of this repository.

## Name map

[`research/ps2-symbols/ps2-name-map.csv`](../research/ps2-symbols/ps2-name-map.csv)
pairs **1,989 PC functions** with PS2 symbols (methods of 298 classes). Each
row gives the PC address, the name currently used in this repository, the PS2
address and symbol, a readable `Class::Method`, a confidence grade and the
evidence.

Coverage worth noting:

- 230 of the PC functions have no descriptive name yet (91 of them graded high).
- 198 of the PC functions are not in `reccmp/function-inventory.csv`: they are
  reached only through a vtable slot, a direct call or after the final return
  of the preceding entry, and the inventory folds them into that entry. About
  40 are `InitialiseObject` methods that sit directly behind the class
  constructor or destructor (for example
  `cLapTimerManager::InitialiseObject` at `0x004c1a60`, inside the entry at
  `0x004c1a10`).

### Applied names

122 functions in the source were renamed to their PS2 names (119 high pairs
and 3 medium pairs checked by reading the code), in separate commits for
`frontend`, `game` and the remaining areas. Rules:

- The PS2 `cClass::Method` becomes `Class::Method` (no `c` prefix) when the PC
  class is the same; otherwise the method name is kept as a free function or
  member of the existing PC class, and a `// PS2 cClass::Method.` comment
  above the annotation records the original.
- Skipped: constructors and destructors, bodies the PC linker folded, slots
  shared by several tables, names that would collide, and anything not graded
  high unless the code was read. One medium pair was found wrong this way (a
  command-line parser paired with `cCheckPointSupervisor::RegisterObject`).
- Class names were not changed.

Every batch rebuilt to the same exact-match count (2,505) and passed the
portable checks; renames change no code. The `pc_current_name` column above
reflects the renamed source.

## Method

1. **References.** Every PS2 game function is decoded (a minimal MIPS decoder
   tracks `lui`/`addiu`/`ori` register values, loads and `mtc1`, since
   Capstone stops at EE-specific opcodes) and every PC function is
   disassembled. Each function's referenced strings and float constants are
   recorded. SDK/C-library names (`sce*`, `_*`, all-lowercase) are excluded.
   (`tools/ps2/xref_extract.py`; the ELF is read by `elfsyms.py`, no binutils.)
2. **Anchors.** Pairs are scored by shared strings and constants weighted by
   rarity (anything used by more than four functions on either side is
   ignored). A pair is kept only if it is each side's best candidate, at least
   1.5x the runner-up, and shares a string or at least three rare constants.
   This gives 184 anchors. (`namematch.py`)
3. **Call graph.** From matched pairs, unmatched callees are aligned when both
   sides have the same number of unmatched callees and every already-matched
   callee agrees; single unmatched callers are paired the same way. A pair needs
   an unambiguous vote, a free target and a loose size ratio (0.2–3.0).
   Iterated to convergence. (`namematch.py`)
4. **Structure** (`structmatch.py`), iterated with call-graph propagation until
   nothing changes:
   - *Function boundaries.* Direct call targets, vtable slots and code that
     follows a final `ret`/`jmp` plus alignment padding (and is not reached by
     an earlier branch) are added as PC function starts when the inventory
     lacks them. An anchor whose strings
     turn out to live in such a split-off piece moves to it (43 anchors moved;
     before, these named the constructor or destructor in front).
   - *Vtables.* The 345 PS2 `__vt__` tables (two header words, then slots in
     declaration order; a zero slot is a pure virtual) are paired with the 399
     PC tables (`.rdata` runs of code pointers that some function stores into
     an object; zero slots are `_purecall`). A table pair is anchored by agreeing
     slots weighted by how few tables share the slot function, by a matching
     `GetObjectSize` constant, by a paired constructor or destructor that stores
     it, or by its override pattern: exactly one same-length PC table agrees
     with every known slot, or (tolerating up to two platform differences) the
     table's own functions sit within 4 KB of the class's other paired methods
     and no other candidate comes close. 129 PS2 tables are anchored. Every
     slot of every anchored table then votes; a slot pair is kept only if all
     votes agree in both directions, so bodies the PC linker folded (e.g. one
     `return 0` shared by many classes) are never named. A slot of a table
     with two or more independent confirmations overrides any other evidence.
   - *Constructors and destructors.* Both store their class's vtable. On PC the
     constructor stores it last; the destructor is either slot 0 itself (inlined
     into the deleting destructor) or the only storer that slot 0 calls.
   - *Source order.* 86% of consecutive pairs from the earlier stages keep
     their order on both platforms, so a run of one to three unpaired functions between two pairs
     that are adjacent on both sides is paired in order, when all of them are
     methods of the same class and sizes are plausible.
   - *Globals.* Rare global objects referenced by paired functions are mapped
     (PS2 symbol to PC address) and reused like strings; this adds little.

## Confidence and validation

| Grade | Pairs | Before | Rule |
| --- | ---: | ---: | --- |
| high | 322 | 174 | a shared string or three rare constants; a vtable slot of a table with two or more independent confirmations (or confirmed by two tables); a constructor/destructor of such a table |
| medium | 954 | 301 | other anchors and vtable slots; same-class source-order gaps; call-graph pairs with two or more votes or found in the first three rounds |
| low | 713 | 260 | later single-vote call-graph pairs, and any pair far from the rest of its class |

By evidence: 184 string/constant anchors, 326 vtable slots, 83
constructors/destructors, 288 source-order gaps, 1,107 call-graph pairs, 1 global.

Checks:

- **Hold-out.** Hiding 30% of the string anchors (three random draws, 52 each)
  and re-deriving them: vtable slots re-paired 24 of 24 correctly, source-order
  gaps 14 of 14, call-graph propagation 63 of 67 (the four misses are
  single-vote pairs, graded low). Run with `structmatch.py ... --holdout 0.3`.
- **Class locality.** Methods of one PS2 class should land close together on
  PC. 2.9% of matched methods fall more than 32 KB from their class median;
  those are graded low.
- **Name agreement.** Where the repository already has a descriptive name, the
  PS2 name shares a word with it in 86% of high, 79% of medium and 77% of low
  pairs. Disagreement mostly reflects differing names (`cFileCat` vs
  `FileManager`) rather than wrong pairs, but it also exposed real errors: of
  the 174 earlier high pairs, 43 named the constructor, destructor or other
  function in front of the true one (see *Function boundaries*), and four earlier pairs
  contradicted a vtable slot and were dropped (e.g. `cBonusGameManager::
  UpdateObject` had been given the `ShutDownObject` slot).

The PS2 build is a different ISA, compiler and platform layer (`cPS2Renderer`,
`cPS2SoundInterface`), so the map helps naming and structure, not instruction
matching. Struct layouts are only available for the two files with debug info.

## Reproducing

With your own copy of the PS2 disc, extract `SLUS_200.42`, then:

```sh
sh tools/ps2/run.sh /path/to/SLUS_200.42 "../LEGO Racers 2/LEGO Racers 2.exe"
```

The script checks the ELF hash and needs Capstone (installed with reccmp). It
was run against the North American PC executable
(`074899f5...a748f168`), whose code layout matches the supported European one.
