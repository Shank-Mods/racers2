# Static initialisers (roadmap step 4)

The retail C++ initialiser table (`0x0053d004`-`0x0053dee4`, between the CRT
labels `___xc_a` 0x0053d000 and `___xc_z` 0x0053dee8) holds 953 entries. 942
are 16-byte `jmp` thunks to an initialiser body, the code VC6 generates for a
file-scope object or variable with a non-constant initialiser (`$E2: jmp $E1`,
`$E1: <stores>; ret`). 798 bodies are at most 32 bytes (18.9 KB).

List them with

    python tools/fork/scope.py . build/msvc/reports/LEGORACERS2.json --initialisers [--max-size N]

## How reccmp pairs them

reccmp has a built-in pass for this (`match_crt_startup`): it reads both
initialiser tables, follows the thunks and pairs the functions by the matched
entities they use (a write to a variable with a `GLOBAL` marker, a call to a
matched function), as long as that use is unique in both tables. It needs
the table labels on the original side; `reccmp/compiler-globals.csv` now names
`___xc_a` and `___xc_z`. That alone paired 183 more original functions (thunks
and bodies, 96 of them exact): every initialiser whose variable already had a
`GLOBAL` marker. Existing drafts that call or read them went up too; no
function went down.

reccmp names every paired initialiser `$CRT_CPP_Initializer`, overwriting the
marker's name; `tools/report_names.py` (run by `compare.py`) puts the source
names back into the report.

## Pattern

A static initialiser is the variable's own definition, with a non-constant
initialiser, in the file that owns it:

```cpp
// FUNCTION: LEGORACERS2 0x0040eb90
// Static initializer for g_startLightBestTime
// GLOBAL: LEGORACERS2 0x0055e240
static LegoFloat g_startLightBestTime = g_startLightInterval * 3.0f - g_startLightInterval;
```

- The `GLOBAL` marker on the written variable is what lets reccmp pair it.
- The `FUNCTION`/`STUB` marker is a name marker (a comment line follows it):
  the initialiser has no function of its own, so reccmp finds it through the
  table, not through the line. The comment becomes its name in the report.
- VC6 does not fold `const float` objects into constant expressions, so
  `const LegoFloat b = a + a;` is computed at start-up (`fld [a]; fadd st0,
  st0; fstp [b]`) just as in retail.

## Shared header constants (per-file copies)

553 of the 798 are copies of the same few header constants, one copy per
retail file that included the header: 2 pi (`pi + pi`, 274 files), 1 / 0.25
(two per file), 1 / 0.5, the start-light best time (0.8 * 3 - 0.8) and a
`CharBuffer24("noname")`. Each file had its own `const` source value in
.rdata and its own result in .bss. reccmp cannot pair them: every copy has
the same name, so neither a `GLOBAL` marker nor a line marker can tell the
files apart. See "Left" below.

## Done

(batches are added below as they land)

## Left

- The shared header copies (553 functions, about 13 KB).
