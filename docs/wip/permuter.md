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

## Run 4 (2026-12-05, paused at the user's request)

Worktree `agent-ac3950658d3819c59` on work/thiscall-windows f787b793 (2276
exact, 23 near, 3085 implemented; full build + compare.py there gives exactly
that). `build/msvc` is a junction to `D:\lr2-work\permuter-build\run4\msvc`;
baseline report copied to `D:\lr2-work\permuter\run4\base.json`. Work folder
`LR2_PERMUTER_WORK=D:\lr2-work\permuter\run4\work` (own STOP file and log),
results `D:\lr2-work\permuter\results-run4`, state
`D:\lr2-work\permuter\state-run4.json`.

Queue (`run4\select.py`, `run4\cands.tsv`): STUBs never searched by the
trial or runs 2-3 (now including those below 50%), plus the run-1..3 results
that improved but stayed below 100%. Skipped: apply-avoid files, src/video,
platform, and every physics/collision/car/AI/race file (file names containing
carwheel, legocar, legobergracer, legomechracer, legonormalracer, legoracer,
collision, contact, terrain, checkpoints, aisupervisor, aiobject, quaternion,
and src/game/race/), which are being matched against retail step by step.
Functions over 600 instructions dropped. Pass A (`run4\passA.txt`, 107: the
retries and the two new ones at 50%+, 6 min each); pass B (`run4\passB.txt`,
716 new ones below 50%, best first, 3.5 min each). Runner: `run4\run.sh`
(28 workers, idle priority).

Status at the pause (04:08): pass A finished (107/107, 24 min, 92,385
attempts); pass B stopped cleanly with the STOP file after 138 of 716
(54,379 attempts). 74 functions improved so far, none to 100%. Nothing
applied yet; the worktree source is unchanged.

To resume: delete `run4\work\STOP` if it is still there and rerun
`sh D:/lr2-work/permuter/run4/run.sh` (finished functions are skipped; pass
A is already complete, so it moves straight on to pass B's remaining 578).
Then apply with `apply.py --results ...\results-run4 --promote`, but first
drop results in physics files that the filter missed:
WheelObject::UpdateSpin (0x004cd3e0) and IntegratePhysicalLifecycleMotion
(0x004a67b0) came in through the run-3 retry list; check their paths.
