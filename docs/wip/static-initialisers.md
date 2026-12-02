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
initialiser, in the file that owns it, with a `GLOBAL` marker:

```cpp
// GLOBAL: LEGORACERS2 0x0055e248
static RaceStartPositionFactoryRegistration g_raceStartPositionFactoryRegistration;
```

Its `FUNCTION`/`STUB` marker goes into
`include/core/runtime/staticinitializers.h` (an annotation-only header, in
address order, grouped by source file), as a name marker:

```cpp
// game/world/racestartposition.cpp
// FUNCTION: LEGORACERS2 0x0040ec70
// Static initializer for g_raceStartPositionFactoryRegistration
```

- The `GLOBAL` marker on the written variable is what lets reccmp pair it.
- The initialiser has no source line of its own (reccmp cannot find it by
  line: the marker would need a function body after it, and a variable line
  that ends in `;` breaks the parser), so the marker names it instead. reccmp
  only accepts name markers in headers (`byname_function_in_cpp`), hence the
  shared header. The name text never matches a real symbol, so reccmp finds
  nothing by name and the table pass pairs it.
- reccmp reads the variable name of a `GLOBAL` marker only from `T g_x;`,
  `T g_x = ...;` or `T g_x(word...)`. A constructor call whose first argument
  is a string, `T g_x("cName", &d);`, gives no name, so the variable is never
  matched; write it `T g_x = T("cName", &d);` (VC6 emits identical code).
- VC6 does not fold `const float` objects into constant expressions, so
  `const LegoFloat b = a + a;` is computed at start-up (`fld [a]; fadd st0,
  st0; fstp [b]`) just as in retail.

### Factory registrations

76 initialisers register a game-object class with the factory list
(`push "cName"; mov ecx, obj; call GameObjectFactoryEntry::GameObjectFactoryEntry;
mov [obj], dispatch`). Each needs: the class-name string in
`reccmp/strings.csv`, a `GLOBAL` marker on the factory dispatch table (the
tables are already verified by `reccmp/scene-dispatch.csv` /
`tools/check_scene_dispatch.py`; the old "Retail factory table VA" comments
become markers), and the `GLOBAL` marker on the registration object.

Side effect on `reccmp-datacmp`: every newly mapped factory table differs in
slot 0 only, because the original's `GetClassName` slots all point at the one
folded `lea eax, [ecx + 4]; ret` body that reccmp names
`Application::GetDisplaySettings`, while our identical getters fold into a
different copy. A few `m_construct` slots also differ because the original
side does not know those constructors yet. Datacmp issues went from 34 to 78;
none is a wrong value.

## Shared header constants (per-file copies)

553 of the 798 are copies of the same few header constants, one copy per
retail file that included the header: 2 pi (`pi + pi`, 274 files), 1 / 0.25
(two per file), 1 / 0.5, the start-light best time (0.8 * 3 - 0.8) and a
`CharBuffer24("noname")`. Each file had its own `const` source value in
.rdata and its own result in .bss. reccmp cannot pair them: every copy has
the same name, so neither a `GLOBAL` marker nor a line marker can tell the
files apart. See "Left" below.

## Done

Exact FUNCTION claims at the start: 1156 (work/thiscall-windows 8f4bb546).

| Batch | What | Exact claims |
| --- | --- | --- |
| 0 | CRT table labels; reccmp pairs 183 more functions (96 exact, unclaimed) | 1156 |
| 1 | 44 factory registrations outside the avoid-list files | 1200 |

## Left

- The shared header copies (553 functions, about 13 KB).
- Factory registrations in files other agents are editing: awarddisplay,
  foyerstartposition, foyerhotspot (foyer), bergaiobject, bonusaiobject,
  caraiobject, mechaiobject, aisupervisor (3), cardisplay (3),
  foyermodelrender, foyertemplateinstance, splineobject, foyersceneeventstate,
  foyersceneaudiotarget, cinematictarget, scripttrigger, shootingstars,
  worldrain, watercourse, watersheet, sea, lightning, terrainobject (2),
  wheelobject, weaponcorkscrew, skybox, secondaryrenderowner (32 in all).
