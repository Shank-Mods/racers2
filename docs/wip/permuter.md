# Permuter: work log

Tool: `tools/fork/permuter/` (user guide: docs/permuter.md). Branch
`worktree-agent-ad45ce16a047f6139`, based on work/thiscall-windows 93cf67dc.

## Done (2026-12-03)

- Single-file scorer: compiles one .cpp with the project's VC6 flags, takes the
  function from the .obj (COMDAT section + CodeView length), resolves
  relocations to the baseline exe's addresses (link map, ICF-folded statics,
  PDB section contributions for file statics, string contents) and scores with
  reccmp's own FunctionComparator. Agrees with compare.py on every function
  checked (163 from baseline objects, 150 recompiled, `validate` 20/20, all to
  the hundredth of a percent).
- Parser (cparse.py): parses 609 of 637 candidate bodies, 99% of their
  expressions.
- Mutations (mutate.py, 25 kinds + inline toggles), search with plateau walk
  and mutation-only minimisation (search.py), parallel runner with state file,
  stop file, disk cap, below-normal/idle priority (permuter.py), apply.py with
  full-build verification.
- Safety fix during the trial: the first minimiser reverted single diff hunks;
  for a moved statement that can duplicate or drop it (EffectSmokeRender got
  a second `renderer = ...` load). Replaced by mutation-only polishing. All
  applied results were regenerated with the fixed version and reviewed.

## Trial run

`run --min 0.9 --max 0.999 --minutes 5`, 28 workers: 205 functions in 21.4
minutes, 95,073 compiles (4,450 per minute overall, about 175 per worker
minute; 250-450 per worker minute for small files when the PC is otherwise
idle). 16 improved, 13 of them to 100%. All 16 confirmed by apply.py (full
build + compare.py), nothing else changed score. Tidied by hand where a more
readable form kept the score, then 11 STUBs promoted (the other two exact ones
were already FUNCTION). Implemented 3047 -> 3058, exact 3016 -> 3029.

| Address | Function | Before | After |
| --- | --- | --- | --- |
| 0x0040abc0 | GameController::ResetGameControllerSession | 95.83 | 100 |
| 0x00463060 | SelectionGrid::AnimateSelectionGridPrevious | 92.59 | 100 |
| 0x004630c0 | SelectionGrid::AnimateSelectionGridNext | 92.31 | 100 |
| 0x00478890 | SetLaserSegmentQuads | 97.73 | 100 |
| 0x004c06f0 | DisplayRenderer::FindAuxiliaryResource | 98.25 | 100 |
| 0x004c5030 | GlobalOverlayGlyphReplacementManagerView::MeasureGlobalOverlayGlyphReplacement | 90.24 | 100 |
| 0x004d0940 | RenderSteamPoint | 97.56 | 100 |
| 0x004d5c30 | TerrainOcclusion::GetCellCorners | 92.73 | 100 |
| 0x004dd0b0 | DisplayRenderer::ApplyAuxiliaryMaterial | 92.68 | 100 |
| 0x004e1c30 | RendererTextureStageManager::MaskWithoutHighestPriorityStage | 96.97 | 100 |
| 0x004e8d60 | VizIsViewerInsideSphere | 95.56 | 100 |
| 0x004f8ab0 | ClipTerrainGridSegment | 95.04 | 100 |
| 0x004f90e0 | GetSpatialGridShift | 90.91 | 100 |
| 0x004f53e0 | CollisionSpatialIndex::QuerySegment | 94.74 | 98.25 |
| 0x004d0400 | RemoveSteamPoint | 91.89 | 94.59 |
| 0x004703b0 | EffectSmokeRender | 92.31 | 94.51 |

What the wins were (useful by hand too):

- `for` -> `while` with the counter declared before the loop, or a `do`/`while`
  when retail has no entry test: most of the loop wins.
- Store order of independent field writes and declaration order of locals.
- Operand order of commutative float operations (`a * b` vs `b * a`).
- Explicit parentheses around float products: `((a * b) * c) * d` is not the
  same code as `a * b * c * d` in VC6 (MeasureGlobalOverlayGlyphReplacement);
  `8 > corner` vs `corner < 8` also changed GetCellCorners.

## Left

- Run it on everything (about 630 functions at 75-99.9%; overnight, see
  docs/permuter.md). The trial covered only 90-99.9% for 5 minutes each.
- Temporaries for arbitrary sub-expressions (needs expression types).
- Functions defined in headers (no .cpp annotation) are not searched.
- No differential runtime test; behaviour rests on the mutation guards plus
  review.

## Resume

Results and state live in `D:\lr2-work\permuter` (state.json, results/,
results-trial1/ = the first trial's raw results before the minimiser fix,
not to be applied). Rerun `permuter.py run ...` to continue (finished
functions are skipped); `status` for a summary; `apply.py --dry-run` to see
what would be applied.

## Run 2 (prepared 2026-12-03)

Checkout: worktree `agent-ac35d56a645f678a1` on work/thiscall-windows acb4ccfa,
`build/msvc` a junction to `D:\lr2-work\permuter-build\msvc` (2251 exact, as
the main checkout). `--results D:\lr2-work\permuter\results-run2`, `--state
D:\lr2-work\permuter\state-run2.json` (seeded with the trial's 205 finished
functions, so they are skipped). Queue: 417 functions at 75-89.9% (everything
at 90%+ was in the trial; functions now at 100% are outside the window).
42 of them are in apply-avoid.txt files: searched, left as diffs.

## Run 2 results (2026-12-03)

`run --results D:\lr2-work\permuter\results-run2 --state ...\state-run2.json`
over the 417 functions at 75-89.9%: 578,717 attempts in 137 minutes (4,240 per
minute), 58 functions improved, 16 of them to 100%.

Applied with `apply.py --root <worktree> --results ...\results-run2 --promote`:
56 tried (2 on the apply-avoid list), 55 kept, 1 rejected. Then every change
was read; noise the search left (`&m_next[m_bricks]` for `&m_bricks[m_next]`,
redundant casts and parentheses, a `scale = scale;` self-assignment, a comma
statement, `for (; 1;)`, constants on the left, an empty do/while spin) was
tidied wherever `permuter.py score` kept the score. Three forms are
load-bearing and stay: `-0.001f > p_delta` (ClipTerrainGridBoundary, 82.05
without), `candidate = distance; candidate += *target;`
(AdvanceControllerLoadingEqualizer) and the inverted interval test in
RacerGhost::Replay (now `m_index >= m_count - 1 ? m_interval : 3`). The
parentheses in EffectFlameTrails::Reset are the whole gain (81.08 -> 89.47)
and carry a comment. Float changes are commutations only (`a + b` -> `b + a`),
never reassociations, so results are bit-identical.

Full build + compare.py: exact 2251 -> 2267, implemented 3060 -> 3076, no
function or vtable score dropped (55 functions up, two vtables up as a side
effect).

New exact matches (all promoted from STUB):

| Address | Function | Before |
| --- | --- | --- |
| 0x0041abf0 | MenuRangeSlider::SnapValue | 81.82 |
| 0x0041ae70 | MenuToggle::HandleInput | 84.62 |
| 0x0041be30 | MenuLabelSelector::HandleInput | 77.42 |
| 0x00422fa0 | MenuManager::SetMenuManagerWaitForInput | 78.57 |
| 0x004241a0 | MenuNavigationState::IsRecordUnderPointer | 80.00 |
| 0x00424220 | MenuNavigationState::IsSpriteUnderPointer | 80.00 |
| 0x0042dcb0 | RaceHudPositions::ParseRaceHudPositionNumber | 80.85 |
| 0x004338f0 | ControllerLoadingProgress::InitializeControllerSelectionProgress | 81.82 |
| 0x0043eb10 | LooseBrickRing::Remove | 78.79 |
| 0x004447f0 | LegoCar::Damage | 84.66 |
| 0x0046d7f0 | WorldSnowLensFlake::RandomPosition | 85.71 |
| 0x0046d9e0 | WorldSnowSystem::RandomOffset | 85.71 |
| 0x004a5310 | Quaternion::Normalize | 85.37 |
| 0x004c4bf0 | Terrain::FillCollisionCells | 89.47 |
| 0x004ce6c0 | UpdateWaterFall | 80.99 |
| 0x004fd580 | LightningBolt::Render | 85.37 |

Largest partial gains: SecondaryCarSelector::LoadSecondaryWheelModels 76.92 ->
96.97, StaticSpatialGrid::Insert 82.47 -> 96.91, CarAIObject::UseWeaponInTraffic
86.17 -> 96.22, Quaternion::Decode 83.87 -> 95.93, ModelResource::ConfigureModelShadow
79.31 -> 94.92, MenuManager::MeasureMenuActionWidth 76.36 -> 92.59,
LocalizedStringTable::BuildSortedIndex 87.06 -> 97.65. These stay STUB (below
100%; promotion as reviewed near matches is a separate review).

Rejected:

- 0x00497b10 BonusGameManager::SetUpMap (82.26 -> 83.02 single-file): the
  change un-inlines the file-static helper GetBonusLayoutPosition, and in the
  full build the exact function 0x0049c460 (FUN_0049c460, application.cpp)
  stopped matching. Reverted by apply.py.

Left as diffs for the tester (files on apply-avoid.txt):

- 0x00411cb0 GetFoyerSelectedObjectIndex, 78.10 -> 80.77:
  `D:\lr2-work\permuter\results-run2\00411cb0_GetFoyerSelectedObjectIndex.diff`
- 0x0043aaf0 ApplyFoyerSceneSelection, 80.95 -> 90.48:
  `D:\lr2-work\permuter\results-run2\0043aaf0_ApplyFoyerSceneSelection.diff`

Both are against base a7313659; `git apply --check` them first.

Rebased onto work/thiscall-windows 1ef40346 without conflicts (the music
worker change sits in the retail `#else` branch of RunDigitalMusicWorker).
Full build + compare.py there: base 2251 exact, branch 2267 (+16, the same
16), 56 scores up. Two stubs moved, both an ICF artefact and not a code change:
BergAIObject::PassTarget (0x004544a0) and MechAIObject::PassTarget
(0x0045ab70) have identical bodies and fold into one; in this link the folded
body is attributed to the Mech address, so 0x004544a0 shows as missing and
0x0045ab70 appears with the same 38.07%, and BergAIObject::ChooseTarget
(0x00454070, which calls it) reads 44.05 instead of 44.93. Which address wins
depends on layout; neither file was touched.

Builds: VC6 hit internal compiler errors and "IL mismatch between P1 and P2"
when the build's TMP folder (D:\lr2-work\permuter\buildtmp) was shared with
another build running at the same time; a private TMP per build fixed it.
apply.py now uses a private `buildtmp-<pid>` folder (run 3).

## Run 3 (2026-12-03 to 12-05)

Worktree `agent-a4883cefb009e5593` on work/thiscall-windows b119c275 (2267
exact, 23 near, 3076 implemented), rebased before applying onto cd0c1cea
(pl_mpeg; same baseline). `build/msvc` is a junction to
`D:\lr2-work\permuter-build\run3\msvc`. Results `D:\lr2-work\permuter\results-run3`,
state `D:\lr2-work\permuter\state-run3.json` (started empty; the queue was
passed with `--functions`, so rerunning the same command resumes).

Queue (`D:\lr2-work\permuter\run3\select.py`, list in `run3\sel2.tsv`):
STUBs not searched by the trial or run 2, plus the 39 that improved there but
stayed below 100%. Everything at 75%+ had been searched, so the new ones are
50-75%, best score first: 614 functions (2 over 600 instructions dropped).
Skipped: the apply-avoid files, src/video, platform, and the handling
investigation's files (carwheel, legocar, collisionqueries, contactimpulse,
contactsolver, terrainsurface, aisupervisor, UpdateSpin, CarAIObject's
neighbour search in UpdateLane).

`run --workers 28 --priority idle --minutes 7`: 495,300 attempts in 103
minutes (4,800 per minute), 150 functions improved, 9 of them to 100%.
Applied with `apply.py --results ...\results-run3 --min-gain 2 --promote`
(111 results; the 39 under 2 points stay as diffs): 109 kept, 2 rejected
because the diff no longer applied once a neighbour in the same file had been
applied (UpdateLegoBergRacerWalking, UpdateLegoMechRacerWalking, about +7
points each; rerun them against the new base).

Review (every hunk read):

- **Rejected, behaviour change:** 0x00485110 DrawWeaponCorkscrew (50 ->
  54.55). The search moved `quad = &weapon->m_trail[index];` below the call
  that reads `&quad->m_corners[0]`, so the sort key used the previous (the
  first time: uninitialised) quad. Cause: after index_to_pointer the argument
  was `&*(quad->m_corners + 0)`, and the effect analysis of swap_stmts took
  `&` of anything other than a member, index or name as reading nothing.
  Fixed in mutate.py (the operand of such a `&` is read now); the change
  was reverted. apply.py cannot catch this kind (the build still scores
  better), so the hand review stays necessary.
- Float changes are commutations only, checked one by one (`a + b` ->
  `b + a`, `(a + b) + c` -> `c + (a + b)`, `a * b` -> `b * a`); no sum or
  product was regrouped. Added parentheses around left-associative products
  spell out the same grouping.
- Tidied by hand where `permuter.py score` kept the score: index swaps
  (`m_unk0x6c[m_section->m_records]`, `index[...]`, `(10 + m_sprites)[digit]`),
  redundant parentheses and casts, `while (0 != TRUE)`, `steer = steer;`,
  comma statements, constants on the left where they were noise. Bodies of the
  touched functions re-indented by brace depth (no clang-format on this PC;
  `run3\reindent.py`), `} else` split as the repo style, and `else { if ... }`
  blocks that hold only that if chain written as `else if` (`run3\flatten.py`,
  same AST).
- Load-bearing forms kept (the score drops without them): the parentheses in
  GetGlobalOverlayGlyphReplacementAdvance (50% without), the `(LegoFloat)` cast
  of the first minor in Matrix3::FUN_004a5250 (the rounding the named
  temporary did before), `0 == (4 & flags)` in GameManager::UpdateObjects,
  `0 != (m_flags & 4)` in ReleaseGameObjectModelBindingResources,
  `0 == (8 & ...)` in ReleaseTextureRecord, `while (1)` (not `for (;;)`) in
  AdvanceGlobalOverlayText, the parentheses in SteamPoint's fade values.

Full build + compare.py (exit 0): exact 2267 -> 2276, implemented 3076 ->
3085; 119 function scores up, none down except the known ICF artefact (the
Berg/Mech PassTarget fold, MechAIObject::ChooseTarget 44.93 -> 44.05, as in
run 2). Libraries read 293/332 instead of 294/333: the fold group of empty
functions (ApplicationNoOp and about 40 other empty bodies) is now
represented by applicationruntime.obj's copy instead of analysis.obj's, so the
ApplicationNoOp library row is not matched. Another ICF attribution change;
no library or empty function was edited. compare_progress: no drop of ours
(its SolveContacts line is the contact-impulse work already on the branch).
Unit tests OK, portable_check clean.

New exact matches (promoted from STUB):

| Address | Function | Before |
| --- | --- | --- |
| 0x0040a540 | GameController::AccessGameLanguagePreference | 53.12 |
| 0x0041ba30 | MenuIntegerSelector::HandleInput | 73.47 |
| 0x0042c6d0 | MenuCharacterPreviewSelector::HandleInput | 54.41 |
| 0x00435bc0 | ControllerEventRecordTable::ReleaseSecondaryControllerPreview | 50.00 |
| 0x004b0870 | AudioService::FindAvailableAudioChannel | 54.55 |
| 0x004b27d0 | ControllerRecordingService::GetCurrentRecordValue | 61.54 |
| 0x004c5090 | GetGlobalOverlayGlyphReplacementAdvance | 50.00 |
| 0x00507420 | SpatialSlotAllocator::AllocateBefore | 68.97 |
| 0x00507550 | SpatialSlotAllocator::AllocateAfter | 68.97 |

Largest partial gains (stay STUB): MenuTextEntry::SetKeyboardSelectionColor
51.76 -> 91.76, CollisionTriangleRecord::GetTriangleLowestVertex 59.18 ->
97.96, BitmapImage::GetPixel 50.00 -> 88.10, DisplayRenderer::ReleaseTextureRecord
56.25 -> 87.88, MenuCarPreviewSelector::HandleInput 50.38 -> 76.34,
ConfigureCharacterShadowBounds 69.88 -> 95.18, RendererVertexStorage::Initialize
66.02 -> 90.20, MenuManager::UpdateMenuInteractionWidgets 55.81 -> 79.77.

Many of the wins jump from about 50% to 100% with one `if` inversion:
reccmp's diff alignment rewards retail's block order heavily, so small
functions at 50-60% whose branches are the other way round are worth a
search (or a hand flip).

## Safety audit of applied results (2026-12-05)

After run 3's DrawWeaponCorkscrew finding (swap_stmts treated `&*(p + i)` as
reading nothing; fixed in c27edf21), every source change the trial (9923c8c8)
and run 2 (b1b7faab) applied was re-checked: 69 changed functions in 60 files.
All 43 statement pairs whose relative order changed were run through the fixed
`mutate.independent` (all independent; two flags in FillCollisionCells were a
script artefact matching an unchanged block against another block), and every
hunk was read for moved reads/writes, calls, loop forms (each new do/while is
either guarded by the same condition or starts from a constant that passes it;
no converted for-loop has a `continue`), flipped if/else and ternaries (exact
inversions, NaN cases included), `&&`/`||` order (never swapped) and float
expressions (commutations only; every regrouped sum, e.g. Quaternion::Normalize,
TestBoxAgainstBoxRecord, IntersectTerrainTriangle, LightningBolt::Render, is the
same left-to-right association with commuted operands). No behaviour change was
found, so no source was edited.

## Run 4 (2026-12-05)

Worktree `agent-ac3950658d3819c59`, searched on work/thiscall-windows f787b793
and rebased before applying onto 66209051 (same baseline: 2276 exact, 23
near, 3085 implemented, libraries 294/333). `build/msvc` is a junction to
`D:\lr2-work\permuter-build\run4\msvc`. Work folder
`LR2_PERMUTER_WORK=D:\lr2-work\permuter\run4\work` (own STOP file and log),
results `D:\lr2-work\permuter\results-run4`, state
`D:\lr2-work\permuter\state-run4.json`; scripts and logs in
`D:\lr2-work\permuter\run4`.

Queue (`run4\select.py`, `run4\cands.tsv`): STUBs never searched by the
trial or runs 2-3 (now including those below 50%), plus the results of runs
1-3 that improved but stayed below 100%. Skipped: apply-avoid files,
src/video, platform, and every physics/collision/car/AI/race file (file names
containing carwheel, legocar, legobergracer, legomechracer, legonormalracer,
legoracer, collision, contact, terrain, checkpoints, aisupervisor, aiobject,
quaternion, and src/game/race/), which are being matched against retail step
by step. UpdateLegoBergRacerWalking / UpdateLegoMechRacerWalking were left
out (the boss-handling work edits those files). Functions over 600
instructions dropped. Pass A (`run4\passA.txt`, 107: the retries and the two
new ones at 50%+, 6 min each), pass B (`run4\passB.txt`, 716 new ones below
50%, best first, 3.5 min each), 28 workers at idle priority (`run4\run.sh`).
Paused at the user's request after pass A and 138 of pass B (STOP file, state
consistent), resumed at 06:30 for the remaining 578.

Totals: 823 functions, 408,335 attempts in 92 minutes of search, 266
improved, none to 100% (4 parse errors: functions cparse cannot read).

Applying (`apply.py --results ...\results-run4 --avoid run4\apply-avoid.txt
--min-gain 2 --promote`): `run4\apply-avoid.txt` is apply-avoid.txt plus
`src/physics/` and `src/math/`, so results in wheelobject (TakeWheelContact,
WheelObject::UpdateSpin), physicallifecycleintegration, constraintendpoint,
the spatial index, matrix3, vector3 and spline stay as diffs (UpdateSpin and
IntegratePhysicalLifecycleMotion came in through the run-3 retry list). 133
tried, 122 kept, 11 "diff no longer applies" (a neighbour in the same file had
been applied). A 5-minute rerun of those 11 on the new base
(`results-run4b`, `state-run4b.json`) found 4 more; 3 applied (the fourth,
TransformViewportPoint, already gained through the inline helper the third
made inline). The other 7 had no gain left to find because the applied
neighbours' inline toggles had already lifted them (FindAudioSource 26.19 ->
95.35 through IsSameSourceName, SelectNextGridEntry 0 -> 45.45 through
SelectNeighbourGridEntry).

Review (every hunk read; `run4\review.diff` is the applied state before
tidying):

- No behaviour change found. Every flipped if/else and else-if chain is an
  exact inversion, NaN cases included (`!(x >= 0)`, `!(t < 0.0f)` and so on
  where the original tested the other way); ternaries turned into if/else
  and back keep both arms; every converted loop was checked for `continue`
  (only the for-loops that keep their step contain one; script
  `run4\contcheck.py`), and each new do/while is guarded by the same
  condition. Moved statements are independent field stores, local
  declarations, pure loads, or counter increments moved past statements that
  no longer use the counter.
- Float changes are commutations only (`a * b` -> `b * a`, `(a + b) + c` ->
  `(b + a) + c` or `c + (a + b)`); every regrouped sum was checked to be the
  same association: UpdateShockwaveSnowCloud's rotation rows, LightningBolt
  spread and halfLength, the FoyerTemplate look dot product,
  TransformStaticWorldViewPoint, RenderInitializedResource's face depths,
  UpdateCharacterTrailEdge's length. `x = a; x *= b;` splits are the same
  single product.
- Tidied where `permuter.py score` kept the score (`run4\tidy.py`, 135 edits;
  `run4\greedy.sh` re-tested the functions that dropped one edit at a time):
  constants on the left, `(-1)[point]`, `corner[shard->m_corners]`,
  `(0x6c / 4)[(LegoU32*) object]`, `*(m_bounds + 0)`, offsets written
  `0xe8 + (LegoU8*) p`, doubled parentheses, `0` for NULL, comma statements,
  `if (1) { do { ... } while (1); }` (now `for (;;)`), a call-sized ternary
  in UpdateGpuTexture (if/else again, verified by the full build because the
  single-file scorer cannot score a function whose line numbers moved).
  Bodies re-indented and `else { if` chains flattened with run 3's
  reindent.py / flatten.py.
- Load-bearing forms kept (the score drops without them): `0 !=
  definition->m_unk0xf0` (AddAudioSource), `0 == (*flags & 4)`
  (MarkCarDisplayObjectForRemoval, 4.76 -> 0), `0 == (0x10 &
  other->m_state)` (UpdateSecondaryBricksBelow, 62.03 -> 41.08), `0 == (page
  & 1)`, the inverted legs test in SetUpSecondaryCarFigure, `0 >=
  m_recordCount` (HasInputFrame, 37.84 -> 18.42), `0 == (p_template->m_flags
  & 4)` (ConstructRaceStartPosition), `0 != (0x0c & flags)`
  (CreatePrimaryTexture, 21.11 -> 10.65), `while (1)` rather than `for (;;)`
  in PauseDetectorUpdate (44.00 -> 30.71), the redundant `(Vector3) step`
  copy in LightningBolt::Update (commented), the `index++, slot++;` comma
  statement in ExplosionParticleBurst::Start (two statements move the
  function far enough that the scorer cannot place it; not pursued).

Audit (`audit_swaps.py a83f521d` and `5502c1ae`): 115 + 3 functions, 123
reordered pairs. 106 OK. The FLAG lines are artefacts of blocks matched
across a flipped chain (LayoutMenuOptionWidgets' label/MenuTimeText pairs,
ReconfigureDisplayMode's ReleaseDeviceResources / InitializeDefaultRenderStates,
WaterCourse::SampleEdge's EvaluateCurve / goto / direction pairs: each comes
in both orders, and the statements' order in the file is identical before and
after) plus one real swap of two declarations without side effects
(`LegoChar count[3] = {0}` / `LegoS32 stringIndex`). StartCharacterIdleAnimation's
`track` load moved above a store to `this + 0x138`: OK by the analysis and
the store is to the character, not the animation player. The three FINDFAILs
(0x004f06f0, 0x004eec50, 0x004b0290) are unchanged functions cparse cannot
parse; no hunk touches them.

Full build + compare.py (exit 0): 135 function scores up, none down, exact
2276 and implemented 3085 unchanged (no result reached 100%, so nothing was
promoted). The known Berg/Mech PassTarget ICF fold flipped back, so the
BergAIObject drop of runs 2-3 is gone in this link; libraries 294/333 as at
the base (after the first batch alone they read 292/332: the empty-function
fold moved and OnDirectRender showed 95.24% because a constant it stores
happened to equal a CRT initialiser's address in that layout; both returned
with the second batch). compare_progress: its 13 DROP lines are all
collision/quaternion/contact functions in files this run did not touch (the
handling work already on the branch). Unit tests OK, portable_check clean.

Largest gains (all stay STUB):

| Address | Function | Before | After |
| --- | --- | --- | --- |
| 0x004ddc00 | DisplayRenderer::TransformProjectedPoint | 2.82 | 87.10 |
| 0x004ddce0 | DisplayRenderer::TransformViewportPoint | 2.82 | 87.10 |
| 0x004b0220 | FindAudioSource | 26.19 | 95.35 |
| 0x004615a0 | SelectionGrid::SelectNextGridEntry | 0.00 | 45.45 |
| 0x00461410 | SelectionGrid::SelectPreviousGridEntry | 0.00 | 44.10 |
| 0x004a9ff0 | GameObjectChildGeometry::SetRotation | 2.93 | 45.00 |
| 0x004a9d90 | GameObjectChildGeometry::SetPosition | 2.99 | 40.45 |
| 0x00424d70 | MenuTextEntry::HandleInput | 16.51 | 50.47 |
| 0x00502f40 | ConvertBigEndianPcm | 31.58 | 63.16 |
| 0x004efb20 | CreateThreeDimensionalSourceBuffer | 3.23 | 32.87 |
| 0x004b8460 | InputControllerManager::GetTimingState | 34.85 | 62.12 |
| 0x00402b70 | SecondaryBrickBuilder::TestSecondaryBrickFit | 20.13 | 46.06 |

FindAudioSource (95.35%) is a candidate for a reviewed near-match promotion;
that is a separate review, it stays STUB.

Lesson: functions below 50% mostly gain from reccmp's alignment (one flipped
branch or an inline helper takes a 3% function to 40-87%), not from being
close to retail; none reached 100%. The single-file scorer locates functions
by PDB line numbers, so an edit that adds or removes lines makes later
functions in the same file unscorable until a full build ("no reccmp match");
verify such tidy edits with the full build.

Left as diffs: the physics/math results above (`results-run4`, for the
handling work's owners, 14 at 2+ points), and the 119 results under 2 points.
