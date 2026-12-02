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
retail file that included the header (276 files):

| Group | Per file | Files |
| --- | --- | --- |
| `pi`, `2 pi` (`fld pi; fadd st0, st0`) | 1 initialiser | 274 |
| `CharBuffer24("noname")`, 0.5 and 1 / 0.5, 0.25 and 1 / 0.25 | 3 | 67 |
| start light 0.8 and `0.8 * 3 - 0.8`, power window 0.25 and 1 / 0.25 | 2 | 38 |

Each file had its own `const` source value in .rdata and its own result in
.bss. In the original's initialiser table the copies of one file are
consecutive, at the start of that file's code; the second and third group
appear in either order.

Our source declares them the same way, as `const` objects in headers:
`g_pi`/`g_twoPi` in `util/types.h` (included by almost every file) and the
other two groups in `game/objects/gamemanager.h` (`g_defaultBodypartName`,
`g_animationBlendTime`/`Rate`, `g_animationShortBlendTime`/`Rate`,
`g_raceStartLightInterval`, `g_raceStartLightBestTime`,
`g_raceStartPowerWindow`, `g_raceStartPowerScale`; the names are working
names, see the header comment). So every object file of ours has its own
copies too, about 520 and 300 of them (our files are split more finely than
retail's; the extra copies cost about 50 KB of start-up code in our build).

reccmp cannot pair them by itself: every copy has the same name, so neither a
`GLOBAL` marker nor a line marker can tell the files apart. Two pieces fill the
gap:

- `reccmp/shared-constants.csv` lists, for each original copy, the object file
  of ours whose copy stands for it (`address,object,symbol,initializer`). It is
  generated by `python tools/shared_constants.py`: each original file gets the
  object holding most of its matched functions (the next one when that object
  is already taken), so the pairing follows where the file's code went.
  Copies at original addresses that a source annotation already covers are
  left out. 884 variables, 473 initialisers.
- `tools/reccmp_asmcmp.py` runs reccmp's asmcmp (compare.py now calls it)
  and, just before reccmp's initialiser pass, pairs those variables using the
  PDB's per-module symbols. reccmp then pairs the initialisers by the
  variables they write and compares them as usual. (Plain
  `python -m reccmp.tools.asmcmp`/`datacmp` do not have this step.)

Retail code that reads a file's copy (for example `BuildSineTable` and
`BlendStealthAlpha` read pi) must read `g_pi` in our source too; with a
literal the paired variable shows as a difference. Drafts in other agents'
files that read a copy dropped slightly for this reason
(StartCharacterIdleAnimation, SetCharacterVisualBodyPreviewAngle,
GetWheelSteeringRotation, LightningBolt::Initialize, BuildRendererShellPacket,
all non-exact); they should use the header constants.

The header copies renumber VC6's `$S`/`$E` symbols in every file, so the
compiler-generated guard in `reccmp/compiler-globals.csv` is now
`?$S4@?4??GetFileManager@@...` (was `$S1`).

## Done

Exact FUNCTION claims at the start: 1156 (work/thiscall-windows 8f4bb546).

| Batch | What | Exact claims |
| --- | --- | --- |
| 0 | CRT table labels; reccmp pairs 183 more functions (96 exact, unclaimed) | 1156 |
| 1 | 44 factory registrations outside the avoid-list files | 1200 |
| 2 | 455 shared header-constant copies (473 paired, 18 skipped) | 1655 |
| 3 | bonuspickup.cpp (bob/flight rates from named constants, event-name string); markers for 5 already-exact ones (racemanager, screenshot, visualisation) | 1663 |

Result (initialisers of at most 32 bytes, scope.py --initialisers): 555 of
798 matched (13.2 KB of 18.9 KB), up from 81 (all hand-written drafts). All
sizes: 591 (18.1 KB). reccmp now compares 2323 original functions (was 1194).

## Left

- About 150 file-specific initialisers, mostly tuning vectors and colours of
  drafts that are not recovered yet (menupanel.cpp 17, characterselection-
  position.cpp 12, weaponclasses.cpp 13, racehud.cpp 9, trackpickups.cpp 10,
  ...): each needs its variable defined (with a `GLOBAL` marker) in its file,
  replacing the hand-written `Initialize...()` + start-up struct pattern
  where a draft uses it.
- Shared header copies not paired: about 80 (files whose code went to the
  same object as another file's, files with no matched function, and 16
  already covered by a draft's own annotation, e.g. tuning arrays).
- Factory registrations in files other agents are editing: awarddisplay,
  foyerstartposition, foyerhotspot (foyer), bergaiobject, bonusaiobject,
  caraiobject, mechaiobject, aisupervisor (3), cardisplay (3),
  foyermodelrender, foyertemplateinstance, splineobject, foyersceneeventstate,
  foyersceneaudiotarget, cinematictarget, scripttrigger, shootingstars,
  worldrain, watercourse, watersheet, sea, lightning, terrainobject (2),
  wheelobject, weaponcorkscrew, skybox, secondaryrenderowner (32 in all).

## Round 8 (docs/wip/matching.md, eighth pass)

Matched initialisers (scope.py --initialisers): 721 of 798 (was 555 after
batch 3). shared_constants.py now pairs files by the code that reads their
copies and by a maximum matching; 65 copies remain unpaired (no recovered
code in their files). The file-specific ones left are listed in matching.md
("What is left after round 8"); most are in avoid-list files.
