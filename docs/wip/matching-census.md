# Matching census (2026-12-08)

Where the remaining match is, by bytes, so that the next rounds work on
shared causes. Measured on 25b3f60f plus one trial commit (501008d5, see
"Building blocks"): 2603 exact of 3412 implemented, exact code bytes
144,251 (17.2%). No game behaviour was changed.

Scripts (scratch, not committed) are in `E:\lr2-work\analysis\scr`:
`census.py` (sizes, gap), `census2.py` (gap split by normalisation level
on reccmp's diff hunks), `census3.py` (whole-body features of both
executables with capstone, and the final cause), `groups.py` (shared
roots), `report.py` (building blocks, big functions, permuter pool,
per-file flag signals), `net.py` / `best.py` (trial deltas).

**Gap** = retail size x (1 - match), the bytes still to win. 2044
annotated functions are not exact (2023 STUBs, 21 reviewed FUNCTIONs);
their gap is **365.5 KB**.

## Where the gap is, by match band

| Band | Functions | Size | Gap | Largest causes (gap) |
| --- | --- | --- | --- | --- |
| >= 90% | 165 | 37.4 KB | 1.7 KB | scheduling 0.7, constants/offsets 0.3 |
| 70-90% | 441 | 94.5 KB | 19.6 KB | NULL-EDX marker 2.6, stack frame 2.3, logic 2.2, registers 1.9 |
| 50-70% | 507 | 147.1 KB | 59.9 KB | missing inline 10.2, logic 9.2, NULL-EDX 9.1, temporaries 8.8 |
| < 50% | 931 | 416.7 KB | 284.4 KB | missing inline 83.9, logic 66.1, temporaries 45.5, extra inline 22.7 |

78% of the gap is in the 931 functions below 50%. The >= 90% band holds
most of the future exact functions but only 1.7 KB of bytes.

## 1. Cause census

One dominant cause per function, decided from whole-body evidence (call
counts per callee, instruction, branch and x87 counts, frame size, stack
stores) rather than from reccmp's diff alignment, which is unreliable
below about 60% (a whole function of register changes reads as 30%).

| # | Cause | Functions | Gap | How it is detected | Confidence |
| --- | --- | --- | --- | --- | --- |
| 1 | logic / control flow differs | 438 | 97.6 KB | instruction count differs > 12% or branch count > 15%, no call explains it | medium: includes unrolled-vs-loop and code that is simply missing |
| 2 | missing inline (ours calls, retail has the body) | 248 | 95.9 KB | ours calls X more often and retail is longer | medium-high for the named roots below |
| 3 | struct temporaries (copy to stack, then operate) | 184 | 55.2 KB | integer stores to stack slots differ by >= 3 (123 retail-side, 61 ours) | medium (2 of 2 spot checks) |
| 4 | NULL-EDX / `ret n` marker, otherwise same budget | 270 | 28.2 KB | extra `xor edx, edx` (198) or a different `ret n` (112) | low as a *cause*: the marker is real but explains a few bytes; the rest is register/stack shape |
| 5 | extra inline / missing call (retail calls, ours inline or skips) | 61 | 24.4 KB | retail calls X more often and ours is longer | medium |
| 6 | stack frame / local layout | 124 | 21.8 KB | frame size differs, budget otherwise equal | high |
| 7 | register allocation only | 246 | 16.4 KB | same budget, gap is register names | high |
| 8 | placeholder body (< 25% of retail) | 16 | 15.4 KB | size | high |
| 9 | x87 / float constants | 39 | 8.6 KB | x87 count differs > 15% | medium |
| 10 | call set differs (wrong callee) | 96 | 6.7 KB | different callees, same length | medium |
| 11 | block order (if/else, case order) | 79 | 6.6 KB | same multiset, different order, < 85% | medium |
| 12 | minor (loads/stores) | 115 | 3.5 KB | small residual | - |
| 13 | constants / field offsets / jump distances | 84 | 2.4 KB | same after number normalisation | high |
| 14 | scheduling only | 84 | 1.4 KB | same multiset, >= 85% | high |
| 15 | x87 order only | 28 | 1.3 KB | | high |

Field-offset differences are rare: only 288 aligned offset pairs across all
diffs (largest: bonuspickup.cpp 0x78/0x80 vs 0x20/0x28, worldrain.cpp,
lightning.cpp). **Struct layout is not a major cause.** Switch / jump-table
shape is under 3 KB.

### Shared roots (functions where the root is dominant)

| Root | Kind | Fns | Gap | Notes |
| --- | --- | --- | --- | --- |
| `CharBuffer24::CharBuffer24()` | extra calls in ours | 20 | 7.4 KB | ours calls the default constructor 78 times more (31 fns), the `const char*` one ~140 more; retail constructs *fewer* buffers. Inlining the constructors was tried: **-102 exact** (retail's are real out-of-line calls). The cause is our template / temporary shape (default-construct then assign), not inlining |
| `GameFloatRandom::NextUnit` | missing inline | 11 | 3.6 KB | 26 extra calls |
| `Vector3::Cross` | missing inline | 7 | 3.2 KB | 22 extra calls in 10 fns; inlining measured negative (below) |
| `Vector3::Dot` | missing inline | 9 | 2.5 KB | 14 extra calls in 11 fns; inlining measured negative |
| `ModelPrimitiveTextureRecord` ctor, `RendererDefaultRecord` ctor, `BitmapImage` ctor | missing inline | 11 | 6.4 KB | constructors retail expands |
| `RendererAuxiliaryResourceRecord::InitializeHeader` | missing inline | 1 | 2.4 KB | ModelReadModel |
| `ApplyCachedRenderState` / render-state cache | missing inline | 1 | 2.6 KB | DrawTerrain (budget switch point) |
| `IsMenuPlayerAvailable` | retail calls, ours inline | 2 | 4.4 KB | ApplyMenuConfirmAction, UpdateControllerStartupScene (14 calls) |
| `GlobalOverlayRecord::InitializeTextByIndex`, `SetPosition`, `AllocateRecord` | retail calls more | 13 | ~10 KB (any cause) | 143 + 56 + 52 calls retail makes that ours does not (overlay/menu builders) |
| `vector constructor iterator` | retail calls more | 39 | 18.3 KB (any cause) | 55 calls: arrays of objects with out-of-line element constructors (round 6 pattern) not yet applied |
| `operator new` | retail calls more | 28 | 6.4 KB (any cause) | 41 calls: `new T` where ours uses the heap or placement |
| `GameObjectType(LegoU32)` | ours calls a non-retail ctor | 14 | 1.6 KB | the inline `LegoU32` overload in gamemanager.h is emitted out of line; retail calls only the `GameObjectClass` one (gamemanager.h is avoid-listed) |
| inline-asm helpers (EBP frame) | missing `__asm` | 47 | 20.0 KB | retail keeps an EBP frame in 47 functions where ours has none (0 the other way); spot checks show `fstp qword; fld qword; fistp` (math/floatround.h style) and `rep movsd` blocks |

Spot checks:
- CarShellManager::UpdateRadius (6.7%): retail copies the two corner
  vectors into stack temporaries with integer moves and then subtracts and
  adds in place (an inline Vector3 copy + Subtract/Add); ours computes from
  memory. Label "temporaries" is right.
- MenuNetworkStatusWidget::UpdateProviderBounds (43%): retail builds two
  point temporaries (1.0, 1.0 / 0, 1.0) and copies them out; ours skips
  that step. Temporaries plus a probable missing store (logic).
- InitializeFoyerSceneEventStateObject (15.5%): retail compares two names
  with an inline byte loop; ours calls `_strncmp`. Missing inline, though
  the level split had called it "order": the reason the final census uses
  whole-body evidence.
- TextBoxManager::Initialize, CarDisplay::Initialize, AddAISupervisorObject:
  each has exactly two extra `CharBuffer24()` calls (a template's two name
  fields default-constructed before assignment).
- DisplayRenderer::BuildBumpMapVectors, CommentaryAudioStream::DecodePcm:
  retail EBP frame with `fistp` through a double stack slot (inline asm).

## 2. Building blocks

Non-exact functions whose retail or our body calls the block:

| Block | Fns | Gap | Calls retail / ours | Verdict |
| --- | --- | --- | --- | --- |
| vector / matrix maths | 219 | 82.7 KB | 500 / 486 | Add, Subtract, Scale are inline members in retail (retail calls the copies 0 / 7 / 2 times vs our 25 / 17 / 19). **Now inline (501008d5).** Dot and Cross: inlining them as well lost 1,330 matched bytes; they stay out of line. Bigger lever: retail's copy-to-temporary idiom (`Vector3 d = a; d.Subtract(&b)`), 184 fns |
| memory heap / new | 220 | 55.0 KB | 754 / 689 | helper looks right; 38 fns where retail calls more (`operator new`, `vector constructor iterator`) |
| arrays / lists / pools | 112 | 44.1 KB | 162 / 110 | 44 fns where retail calls more: out-of-line element constructors not modelled |
| game object / type | 166 | 30.8 KB | 287 / 262 | `GameObjectType(LegoU32)` overload is a non-retail function called from 14 fns |
| strings (CharBuffer, CRT) | 163 | 52.3 KB | 592 / 542 | the constructors are right as out-of-line calls (inline trial -102 exact); callers default-construct extra buffers |
| overlay / menu records | 170 | 57.6 KB | 1334 / 956 | ours calls the record helpers 378 times less: menu builders hand-write what retail does through `InitializeTextByIndex` / `SetPosition` |
| random / float helpers | 86 | 29.3 KB | 261 / 259 | `GameFloatRandom::NextUnit` is inline in retail in 11 fns (not trialled) |
| render-state cache | 4 | 4.0 KB | 30 / 43 | per-function budget switch (round 12 pattern) |

Trials (whole compare, against the tip report):

| Trial | Exact fns | Exact bytes | Matched bytes | Kept |
| --- | --- | --- | --- | --- |
| Dot, Scale, Add, Subtract, Cross inline | +1 | +142 | -1,330 (gains 1,311, losses 2,641) | no |
| Scale, Add, Subtract inline | **+1** | **+142** | **+78** (gains 1,015, losses 937) | **yes, 501008d5** |
| Scale, Add inline | 0 | 0 | -116 | no |
| CharBuffer24 constructors inline | -102 | -10,625 | -11,133 | no |

The Vector3 block is worth about 1 KB of matched bytes even with a
per-caller choice: the vector-heavy functions are low drafts whose other
causes dominate. The remaining drops (ConstructReverbGateway 44 -> 21,
ExtendCharacterFootstepTrail 41 -> 21, AddTriangleSphereContact 69 -> 52)
are callers where retail calls the copy; VC6 cannot be told to call an
inline member per site except through its budget.

## 3. The 30 largest non-exact functions

| Function | Size | Match | Cause | Why / approach |
| --- | --- | --- | --- | --- |
| MenuManager::BuildMenuManagerAction | 11276 | 25.7% | logic | retail 114 calls ours lacks (overlay record helpers), 400 more insns: finish logic, use the record helpers |
| Static initializer for g_menuInputMode1Names | 6104 | 99.1% | extra inline | 3 calls where budget ran out; find switch point |
| ApplyMenuConfirmAction | 5877 | 26.2% | extra inline | retail calls IsMenuPlayerAvailable 14x; ours inlines FUN_004c32b0 13x: make it an out-of-line call |
| DisplayRenderer::DrawTerrain | 3741 | 30.3% | missing inline | render-state cache inline + 5 calls; budget switch points |
| ModelResource::GenerateModelShadowData | 3535 | 36.9% | temporaries | same insn budget: struct temporaries and stack layout |
| RendererTextureStageManager::BuildProfileStages | 3509 | 10.4% | missing inline | ours 315 insns vs 823: largely unfinished; split helpers retail expanded |
| ModelReadModel | 3324 | 28.4% | missing inline | InitializeHeader inline; x87 differs |
| GameController::Initialize | 3247 | 44.5% | missing inline | 140 insns shorter; template constructors expanded in retail |
| RaceHud::UpdateRaceHudArrow | 3183 | 26.3% | logic | 66 more x87 ops in retail: missing maths (inlined vector ops) |
| DisplayRenderer::Initialize | 3013 | 37.9% | extra inline | GetApplication calls; ordering |
| SecondaryManager::LoadMenuResources | 2821 | 46.2% | missing inline | 11 extra CharBuffer24(): template shape |
| CarBuilderManager::UpdateSecondaryCarSelection | 2784 | 29.4% | missing inline | ShowSecondaryCarHelp inline 14x |
| Static initializer for g_carSelectorSpriteDefinitions | 2759 | 62.5% | registers | same budget: register / order only |
| DisplayRenderer::DrawQuadPacket | 2732 | 35.6% | missing inline | ours half the size, no x87: unfinished |
| CollisionBoxRecord::TestOrientedBoxAxes | 2705 | 42.4% | stack | 57 more x87 in ours: temporaries / operand order |
| OverlayTextureManager::LoadMenuBoxTextures | 2589 | 84.6% | extra inline | inline budget (known, round 11) |
| LegoRacerProcessNormalRacerCamera | 2569 | 42.7% | logic | 44 more x87 in retail |
| InitializeTerrain | 2512 | 60.5% | missing inline | ModelPrimitiveTextureRecord ctor and file helpers |
| MoveCarWheel | 2511 | 48.8% | NULL-EDX | same budget; x87 order (playtest file, careful) |
| CollisionTriangleRecord::TestBoxTriangleAxes | 2437 | 34.7% | temporaries | ours 35 more x87 |
| TerrainObject::CreateGridInfo | 2416 | 62.5% | missing inline | BitmapImage ctor |
| GenerateBitmapMipLevel | 2300 | 17.2% | logic | ours 396 insns vs 732: unfinished |
| RaceHud::ShowRaceHudDisplay | 2286 | 56.5% | missing inline | retail 37 record-helper calls ours lacks |
| BuildTerrainGeometry | 2285 | 30.8% | extra inline | AddScaled / Subtract budget |
| WeaponNemesisInitialiseObject | 2277 | 39.2% | logic | ours 229 insns shorter: unfinished (template setup) |
| GameManager::RenderAllObjects | 2264 | 27.1% | missing inline | 92 insns shorter; Application::GetUnknownFlag inline |
| Static initializer for g_menuInputTranslations | 2245 | 98.9% | minor | one constant |
| Sea::CreateGrids | 2167 | 27.2% | missing inline | GetGridTile inline, 78 more x87 in retail |
| OverlayTextureManagerLoadHUDTextures | 2136 | 89.5% | scheduling | push order (known) |
| EffectExplosions::Initialize | 2118 | 49.2% | missing inline | ExplosionPool::Get inline |

About a third of these are unfinished (ours 30-60% shorter): they need the
logic finished, not polishing. Most of the rest need helpers that retail
expands (constructors, record helpers, vector maths) and their temporaries.

## 4. Permuter feasibility

`tools/fork/permuter/` already exists (docs/permuter.md), so nothing new
was built. Pool: **125 functions >= 90% whose difference is shape only**
(scheduling 61, constants 27, minor 16, registers 15, stack 4, x87 2):
24.8 KB of code but **1.3 KB of gap**; 252 functions / 4.7 KB at >= 80%.

Trial (5 workers, 4 minutes each, 4,740 attempts) on Terrain2ShutDownObject
(99.39), RestartBonusGame (98.81), ConfigureCharacterShadowBounds (98.80),
BitmapFont::GetTextAdvance (98.28), GetTriangleLowestVertex (97.96):
**no gain on any**. Round 12 found the same on AddTileVertexPositions. The
2026-12-03 run already took the easy wins (13 exact); what is left needs
rewrites the mutation set does not have (temporaries, inline helpers,
member vs bridge). Verdict: the permuter can at best add a few exact
functions per overnight run; it does not move bytes. Worth one idle
overnight run on the >= 90% list after each round, not development time.

## 5. Compiler flags

No file shows a whole-file systematic difference:
- **Frame pointer:** 47 non-exact functions have an EBP frame in retail and
  none in ours (0 the other way), spread 1-4 per file. Spot checks show
  inline `__asm` (`fistp` through a double slot, `rep movsd`), which forces
  the frame under /Oy. These are missing inline-asm helpers, not /Oy-.
- **Intrinsics (/Oi):** `repne scasb` 96 retail vs 107 ours, no CRT
  `strlen`/`memcpy`/`memset` calls on either side: consistent.
- **Float consistency (/Op):** store-reload pairs 24 retail vs 12 ours
  across all non-exact functions: no file-level signal.
- **Inlining level:** the inline differences are per helper and per budget
  (above), not per file.
Files whose non-exact functions mostly share one cause (n >= 4):
foyersceneparserblocks.cpp (10 of 13 missing inline),
menuwidgetinitialization.cpp (5 of 5 missing inline), sea.cpp,
legomechracer.cpp / legobergracer.cpp / waveform.cpp (logic),
overlayrecords.cpp (registers), foyerselectionquery.cpp (call set).

## Recommended next rounds

1. **Template / temporary shape** (CharBuffer24 extra defaults, struct
   temporaries, `vector constructor iterator`, `operator new`): about 250
   functions, 60-80 KB gap. Fix the shared template helpers and object
   constructors first; expect 5-10 KB matched bytes and a dozen exact.
2. **Missing inline helpers by name** (NextUnit, record constructors,
   InitializeHeader, ShowSecondaryCarHelp, inline-asm float round /
   block copy in the 47 EBP-frame functions): measure each with net.py
   as done for Vector3; expect 5-10 KB.
3. **Finish the big unfinished drafts** (BuildMenuManagerAction with the
   overlay record helpers, BuildProfileStages, DrawQuadPacket,
   GenerateBitmapMipLevel, WeaponNemesisInitialiseObject): 30-40 KB of gap
   in five functions; logic work, few exact functions.
Keep the >= 90% band for an idle permuter night and hand edits of the
remaining constant / NULL-EDX cases.

### Round 14 yield (recommendations 1 and 2)

Measured with `net.py` over the whole compare: +9 exact, +3.2 KB exact
bytes, +3.2 KB matched bytes, nothing lost (below the 5-10 KB forecast).

| Cause | Yield | Notes |
| --- | --- | --- |
| CharBuffer24 extra calls | +9 exact, about +3.1 KB | templates through GameObjectTemplate's constructor, derived templates copied from a base temporary, default effect templates via GameObjectControl. Many remaining callerdiff entries are calls in unannotated code (static initialisers, factories) attributed to the preceding function: noise. |
| struct temporaries | included above | the 13-dword template copies were the shared part; the rest is per-function. |
| `vector constructor iterator` | 0 | VC6 expands the iterator in line except when nested in another array's element constructor; the sprite-settings sites (18) could not be reproduced. |
| `operator new` | 0 | the gap is almost all misattribution (factories and static initialisers missing from the inventory). |
| overlay record helpers | 0 | concentrated in two unfinished drafts (BuildMenuManagerAction, CreditsInitText); inlining CreditsLine::Create alone lowers CreditsInitText. Logic work (recommendation 3). |
| NextUnit, InitializeHeader, ShowSecondaryCarHelp inline | 0 (all net negative) | retail keeps the out-of-line copies for some callers; inlining loses the exact copy or lowers the callers. |
| record constructors | +9 matched bytes | WaterSheet's template paths as CharBuffer128. |
