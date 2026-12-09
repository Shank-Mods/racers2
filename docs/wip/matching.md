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
from the first compare and diff the `matching` values against it. A few
unrelated drafts (UpdateControllerStartupScene, ApplyMenuConfirmAction) move
by themselves between builds: their code is unchanged, only reccmp's
alignment of the diff differs.

Keep scratch files in a folder of your own: subagents of one session share
the scratchpad directory, so a fixed name such as `cmp.log` gets overwritten
by another agent.

## Baseline (work/thiscall-windows at 5aaf435)

1013 implemented FUNCTION claims: 964 exact, 49 reviewed near matches.

Now (this branch): 1075 implemented, 1026 exact, 49 near. 55 of the new
exact claims are drafts in these areas that already matched at 100% but were
still STUB (physics, terrain, lighting, weapons, scene effects except
fireworks). About 80 more such 100% STUBs remain in other agents' areas
(game/race, game/world, frontend, ...); promote them with
`tools/fork/promote.py` once their owners agree.

## Second pass (race, world, frontend, input, recording, ...)

Branch `worktree-agent-aa3923ce8708b07cb`, based on the first pass
(d89214f). Baseline there: 1075 implemented, 1026 exact (1110 functions
at 100% including STUBs). Builds use a private `TMP`/`TEMP` folder:
parallel agents sharing the system temp folder made CL.EXE fail with
"Cannot open compiler intermediate file" and C1001.

Files left alone because other branches are changing them (the Adventure
agent, and work merged into work/thiscall-windows since 5aaf435 by others;
`git diff --name-only 5aaf435 72ee438`), plus everything under
`src/frontend/foyer`, `src/scene/scripts` and `storysession.cpp`. The six
listed worktree-agent branches had no changes left beyond their merge-base.

- audio: music/audiomusiccontroller, output/audiooutputcallbacks,
  audiooutputdispatch, audiooutputproviders, audiooutputupdates,
  audioprovider, directsounderror, service/audioservice,
  audioservicedispatch, audioservicemedia, sources/audiochannelcache,
  audiosourceservice (and their headers)
- frontend: foyer/foyerassetcache, menu/controllerstartupscene,
  secondary/secondarydeferred, secondary/secondarymanagerlifecycle,
  include/frontend/foyer/foyercachemodeltemplate.h
- game: ai/bergaiobject, bonusaiobject, mechaiobject,
  character/charactervisualaudio, charactervisualbodylifecycle,
  charactervisualconstructor, include/game/character/characterwalker.h,
  modes/battlemanager, controllerdeferred, race/legobergracer,
  legomechracer, legoracer, racemanager, world/legoworld, trackpickups
- network: networkapplayer, networkdeferred
- scene/effects: effectsystems, fireworks
- docs/fork-notes.md, docs/wip/{audio-gaps,boss-races,credits,network,
  untouched}.md, docs/work-xiph-decoder.md, reccmp/audio-dispatch.csv,
  reccmp/xiph-library-candidates.csv, sources.txt, tools/fork/scope.py

Results so far:

- 55 drafts already at 100% promoted (race, world, AI, frontend preview,
  checkpoints, car bricks/wheels).
- Asm block helpers in input, recording, movie and texture-transform drafts:
  InputDeviceRecord::LoadDeviceInfo 57->100 and
  DisplayRenderer::ApplyTextureTransform 25->100 (promoted; the latter now
  copies inside each cube/plain branch as retail does), RegisterDevice
  41->88, JoystickInputDevice::Initialize 68->92, ReadState 55->83,
  KeyboardInputDevice::ReadState 73->88, MessageQueue::Enqueue 30->64,
  EnumerateHosts 37->62, HostSession 43->62, MultiplyTextureMatrixInPlace
  48->86. A `strcpy` of a measured string is the copy helper with
  `strlen + 1` bytes (mip-sidecar loaders: EnsureMipSidecar 48->99,
  LoadMipSidecar 46->87).
- 104 strings and 95 floats recorded in reccmp/strings.csv and floats.csv
  (tools/fork/sweep_constants.py): 12 drafts became exact, 7 promoted.
  Leave 0x005446f8 (blue_peg_tile.tga) out: it has two retail copies and
  mapping it breaks datacmp for g_carSelectorSpriteDefinitions.
- Bugs fixed (see below): SetDepthBias (was SetAlphaTestReference) 79->100,
  SetPixelTextureRegion 83->100, CarBrick::GetOrientation constant;
  SupportsSharedMemoryMultitexturing 83->100. All three exact ones promoted.
- Force-feedback builders (input/feedback/joystickparams.cpp,
  joystickperiodic.cpp) rebuilt on retail's pointer globals
  (0x0054b104..0x0054b130, each followed by its first-use flag) with
  function-local static pointers and the new zero-only `ZeroMemoryBlock`
  helper: constant 3->63, spring/friction 6->92, enveloped constant 3->81,
  sine 10->87, enveloped sine 10->83. Datacmp: the 12 new globals match.
- InputControllerManager::SetPaused 37->80 (sign-bit loop; VC6 turns a
  signed `< 0` loop into a division), MenuPanel::QuerySelection 89->96.

End of this pass: 1142 implemented, **1093 exact** (was 1026), 49 near;
1125 functions at 100% including STUBs (was 1110). Datacmp 34 issues
(unchanged). No exact function got worse; six non-exact drafts moved down
by 1-4 points from alignment/folding noise (e.g. SetNetworkRacerState,
whose call to a folded no-op now resolves to a different symbol).

Tools used (kept in the agent's scratch folder, simple to recreate):
a report differ (per-function before/after), a STUB lister filtered by the
avoid-list, and two scanners over the report diff: paired instructions that
differ only in a numeric literal, and float constants loaded on one side
only. Both scanners are mostly noise (switch layouts, stack slots, constant
folding), but found the two constant bugs above.

Observations for later:
- Retail does not fold float constant expressions: `1.0f / 0.3f` is an
  `fld 1; fdiv 0.3` and `x * a * b` keeps both multiplies
  (ComputePenetrationCorrectionScale, CarDisplayNameUpdate,
  InitializeMenuRangeControl). Our VC6 build folds them. The source may have
  used named constants or different flags in those units; unresolved.
- Many 95-99% drafts differ only by an `xor edx, edx` before a direct call
  to a `__fastcall (object, void*)` bridge (ReinitializeRaceObjects,
  BeginSpriteBatch, EffectsManager::Update, InitializeCarBase, StopIceSpikes,
  CarShellManager::ShutDown). Retail calls a thiscall method there; fixing
  it means turning the callee into a member function.
- BodypartManager::FindHeadModel needed only its "%s head" string mapped.

## Third pass (thiscall callees, float folding, lowest drafts)

Branch `worktree-agent-a3465b148c78b8266`, based on the second pass
(c58c6a7, 1093 exact). Avoid-list: the second pass's list plus
`src/game/weapons/weaponclasses.cpp`, `weaponshockwave.cpp`,
`src/frontend/dialogue`, `include/frontend/foyer`, `include/scene/scripts`
(`git diff --name-only d89214f b77f11f`; work/thiscall-windows had only
docs/roadmap.md after b77f11f when checked).

**Lead 1 (xor edx before direct calls) confirmed and largely fixed.** The
callee was a `__fastcall (object, void*, ...)` bridge; retail calls a
thiscall member. Turning the callee into a member function of its real
class removes the `xor edx, edx` and leaves the callee's own code unchanged
(ECX is `this` either way). Done for about 70 callees (Destruct helpers,
collision service, spatial index, menu manager, selection grid, previews,
bonus manager, HUD, wheels, ...): 1093 -> 1140 exact, 37 wrappers promoted.
Not done where a caller lives in an avoid-list file (the old symbol would
disappear) or where the function is also stored in a dispatch table
(`&Function` in a fastcall table: RestartBonusGame, BonusGameManagerLoadTextures,
InitializeWheel, InitializeTerrain). `DecompThiscall` on a slot sometimes
compiles to `add eax, N; call [eax]` instead of `call [eax + N]`
(GetGameObjectViewDepth, ShouldUseHighResolutionTextures,
InputDeviceRecord::GetButtonValue): left as they were.
A last batch converted 96 more callees the same way (1141 -> 1150). Left
out because they need extra forward declarations or have table/extern
uses: RenderDeferredResource, ApplySpecialDrawPacketEffect,
BuildXAxisCollisionPairs, ProcessMenuWidgetsInput, GetSecondaryBrickVoxel,
ResetClock (in a table), ReleaseSharedShadowGeometry,
UploadFoyerMeshVertices, TestGameObjectRegion,
RegisterTrackTextureAnimation, and every callee whose class lives in an
avoid-list header (EffectSkidmarks, EffectFlares, GeyserObject,
AudioSourceRecord) or takes `void*`/`GameObject*` without a clear class.

**Lead 2 (float constants not folded) explained.** VC6 folds and even
reassociates literal float expressions with or without `/Op` (tested:
`(s - 5) * 0.0666667f * 0.4f` becomes one multiply in both modes), so the
flags are not the cause. Retail reads such factors from named `const`
objects whose value the compiler could not see: in
ComputePenetrationCorrectionScale the 0.4 is a separate .rdata constant at
0x00537234 with the bits of `1.0f - 0.6f` (0x3ecccccc, not 0.4f's
0x3ecccccd). Declaring it `extern const` before the function and defining
it after (as `g_secondaryInactivitySeconds` already does) reproduces the
memory operand: 53 -> 100. Apply this where retail has `fld [c1]; fop [c2]`
or two consecutive constant multiplies; check the constant's address with
`tools/fork/disasm.py` first: a shared literal-pool value (e.g. 1000.0 at
0x532c1c used everywhere) is more likely an inlined helper boundary than a
named constant (BuildSineDescription's `* 1000 * 10000` is still open).

**Pattern seen everywhere, not fixed:** every GameObject-derived
constructor in retail builds the type argument as a 4-byte object on the
stack (`push ecx; mov ecx, esp; push 9; call <ctor>`), i.e. GameObject's
first parameter is a small class passed by value whose constructor takes
the major type (9 -> 0x900). Ours passes the integer 0x900. Fixing it means
changing GameObject::GameObject's signature for every derived class,
including avoid-list files; worth doing in one integration step.

Scanners also run this pass without finding new behaviour bugs: immediate
arguments of D3D SetRenderState/SetTextureStageState calls and of direct
calls (retail vs ours), and runtime constant-expression pairs.

Scripts (scratch, easy to recreate): a scanner that lists functions whose
only differences are recomp-only `xor edx, edx` lines and names the next
call; a reference checker against the avoid-list; a converter that rewrites
`R __fastcall F(C* p, void*, args)` to `R C::M(args)` (body `p->` -> member
access), removes forward declarations and rewrites `F(obj, NULL, ...)` calls.

## Fourth pass (GameObject type, /GX, remaining thiscall callees)

Branch `worktree-agent-ae03a898fef9b86a7`, rebased onto work/thiscall-windows 4c276af (1188 implemented, 1150 exact); first based on
2257e60 (1188 implemented, 1150 exact). Avoid-list: `src/frontend/foyer`,
`src/scene/scripts`, `storysession.cpp`, `src/frontend/dialogue` (Adventure
agent); `src/scene/terrain` terrainobject/terrainocclusion,
`src/game/world` checkpoints/killspheresupervisor/splineobject, AI quad and
spline editor models, profiler and viz code (developer-tools agent).

**GameObject type argument: done.** Retail's GameObject constructor takes a
4-byte class by value (`GameObjectType`, constructor at 0x00401410:
`m_word = class << 8`). Derived constructors pass the bare class number and
let the *implicit* conversion build it in the argument slot
(`push ecx; mov ecx, esp; push 9; call 0x00401410`). Tested with VC6: an
explicit `GameObjectType(9)` builds a temporary and copies it
(`lea ecx, [esp+N]; ...; mov ecx, [eax]; push ecx`); a user copy constructor
makes the pass-through constructors (ConstructFoyerModelRenderObject,
ConstructExplosionBoulderObject, ...) call it out of line; a destructor makes
it worse everywhere. So: `GameObjectType(GameObjectClass)` non-explicit, no
copy constructor or destructor, callers write `e_gameObjectClass9`. The enum
(`include/game/objects/gamemanager.h`) only names the values (1, 2, 3, 7..14)
and lists their users; LegoWorld sorts its objects by it.
The files on the avoid-list still pass `0x900`; a transitional
`GameObjectType(LegoU32 word)` constructor keeps them compiling with the
right value (an int cannot convert to the enum, so there is no ambiguity).
Convert them and delete that constructor when their branches land.
Result: 101 constructors up (e.g. PauseDetector 61->90, BattleManager,
CollisionSfxManager, EffectsManager, SecondaryFxManager ~70->97,
ConstructDiskSensor 29->77, CarBase 15->27), 0x00401410 itself exact and
promoted; 1150 -> 1151 exact. The remaining difference in the small ones is the
lead below.

**New lead: retail game code is compiled without `/GX`.** In all constructors
above, ours adds `mov [esp+N], esp` after building the argument: VC6 with
`/GX` records the argument's address for unwinding whenever the base class
(GameObject) has a destructor. Retail never does this, and a byte scan of the
original for `mov eax, fs:[0]` finds only about 45 exception frames in one
module (0x0049c460..0x004a1c00, plus FileManager 0x004a2597..0x004a28c7) and
the CRT. Every other game function has none, while ours gets frames wherever
a reconstructed class has a destructor. Experiment (build.py without `/GX`,
everything else unchanged): 202 functions up, 34 down, 9 new exact
(BattleManager, CollisionSfxManager, EffectsManager, SecondaryFxManager,
ControllerSceneObject constructors, LoadDefaultPlayerCar, TerrainOcclusion
Save/Load, CollisionServiceObject::AddTerrainInternal). The downs are mostly identical
code folding (ICF) differences: without exception code more small functions
become byte-identical and fold, so reccmp resolves call targets to other names
(one exact loss: DestroyFoyerModelRenderObject, whose callee
FoyerModelRenderObject::Destruct folds with a copy in
foyertemplateinstance.cpp; the five `X::Destruct` tail-jump drafts drop to 0%
for the same reason). Not applied: it changes the build for every file
(tools/build.py and CMakeLists.txt) and needs per-file flags for the module
that does use exceptions (and for DirectShow helpers, if any). Worth one
integration step: drop `/GX` globally, add per-source flags for the exception
module, then fix the duplicate bodies that start folding.

**Thiscall bridges: 186 more converted** (285 drafts up, about 20 down by
1-12 points from register allocation, no exact change). A scanner over the
report lists every direct call preceded by a recomp-only `xor edx, edx`:
about 950 distinct callees remain, plus many dispatch-table slot calls
(`call [eax + N]`, which need `DecompThiscall` or typed member tables). A
script converted the safe ones: first parameter a typed class pointer (not
`void*`/`GameObject*`), address never taken, unnamed or unused EDX
parameter, every other parameter type already named in the class's header
(otherwise the header needs new forward declarations), no default arguments,
and no definition or caller in an avoid-list file. Excluded after compile
errors (callers see only a forward declaration of the class):
ReleaseDirectSoundOutputInterfaces, Clear/RemoveCharacterCollisionParticle(s),
Update/UploadFoyerMeshVertices, TestGameObjectRegion, SetWeaponPickupState,
GetSecondaryBrickPath, IntegratePhysicalLifecycleMotion,
ApplyPhysicalLifecycleDampingAndGravity. Still open: the ~180 bridges taking
`void*`/`GameObject*` (need the real class chosen by hand), ~100 `static`
ones (making them members changes linkage; check folding first), the ones
in avoid-list files (GetFoyerSceneRandomUnit, ApplyFoyerSceneStateMode,
StartFoyerAnimation, ... the largest counts), and slot calls.
No clang-format was available in this environment; long call lines produced
by the conversion were left as they are (signatures were wrapped).

**Named float constants (lead 2 of round 3) applied further.** VC6 merges
equal float literals across the whole program (one `__real@` per value), so
a second .rdata address holding the same value is a named constant.
Check: read the value and count the code references
to the address. Done: GetImpactVolume (5, 40), StartLightsManager
GetStartPower (0.8, 0.25 window, 1.0 and 0.25 power range; also the two
static initializers), CarAIObject straight-time unit (0x00532084), physics
limits (pi 0x00535370 shared with an unrecovered initializer at 0x004a5e70;
the 331 limit already defined as `g_physicalLifecycleStepDivisor`), oil
slick lifetime/fade/radius, selection grid layout (0x005326a4..0x005326bc,
also read by secondaryselectionvisuals.cpp, not converted there). Remove a
constant's line from reccmp/floats.csv when it gets a GLOBAL marker, or
reccmp labels the original side FLOAT and ours DATA (counts as a mismatch).
Static variables computed by start-up initializers need their GLOBAL marker
too. Result 1150 -> 1156 exact (GetStartPower, GetImpactVolume, three
start-up initializers, plus GameObjectType). The scanner output (orig-only
pairs of constant operations) still lists ~100 drafts; candidates with
`<OFFSETn>` operands are the named-constant ones.

Not reached this pass: lowest-scoring drafts / behaviour differences (goal 4).

## Fifth pass (/GX dropped, more thiscall callees and constants)

Branch `worktree-agent-af012535373d29bba`, based on round 4 (d3749f2 on
4c276af; 1194 implemented, 1156 exact). Avoid-list: `src/frontend/foyer`,
`src/scene/scripts`, `storysession.cpp`, `src/frontend/dialogue`, and the
files changed on work/thiscall-windows after 4c276af (the network merge).

**`/GX` removed from the whole build (tools/build.py and CMakeLists.txt).**
A byte scan of retail for the exception-frame instructions (`mov eax, fs:[0]`,
`mov fs:[0], esp`, `mov fs:[0], ecx`) finds them only in
0x0049b940..0x004a1cc0 and the CRT. That range is STRMBASE.LIB (see
docs/roadmap.md), which both builders link as the genuine library, so its
flags are not ours to choose. The round-4 "FileManager 0x004a2597.." hit was
a false positive: FileManager::Initialize has no frame. **So no source file
needs a per-file `/GX`**, and none was added. The one rebuild dependence on
exceptions was a fork-only `std::vector` in GetMenuInputName
(menuinputbindinglabels.cpp, C4530 without `/GX`); it is now a fixed static
buffer. No source uses `try`/`catch`/`throw`. Result: 191 drafts up, 32 down
(alignment noise in long drafts, e.g. CreateFrontendMenuWidgets 32->14,
TerrainObject::TerrainObject 26->15: the diff aligns differently, the code
did not change), 10 drafts became 100% (promoted).
Folding fallout and how it was resolved:
- DestroyWaterSheet became byte-identical to GameObjectBaseDestroy, so the
  exact GameObjectBaseDestroy (0x004534e0) vanished from the report. Retail's
  DestroyWaterSheet calls WaterSheet's own destructor (0x004f71e0: restore the
  sheet's table, tail-jump to ~GameObject); adding that destructor makes both
  exact (both promoted) and the table got its GLOBAL marker (0x005370f4).
- BergAIObject::CheckDirection and MechAIObject::CheckDirection became
  identical. Retail's differ only in the address of 1.5: each file has its own
  named constant (0x00531ef4 and 0x00532234, each read by that class's update
  and wrong-way check), now `g_bergAITurnDelay` / `g_mechAITurnDelay`.
- SpatialGridCell::Initialize (0x005084b0) is really a constructor
  (`mov eax, ecx` returns this), but its body is byte-identical to the exact
  FUN_0040b840 and retail keeps both, so under ICF one must lose: left as is.
- DestroyFoyerModelRenderObject (round 4's example) regressed only after the
  rebase (fold winner flipped): FoyerModelRenderObject::Destruct called the
  shared ReleaseFoyerModelRenderBase and was byte-identical to
  ~FoyerTemplateInstance. Retail (0x004bcea0) does the release in place, so
  Destruct now writes it out; both names stay distinct.

**Thiscall bridges: 137 more converted** (conv.py extended): 8 plain ones,
then 129 more after two extensions: missing parameter types get a forward
declaration (`struct X;`, keyword taken from X's definition, pointer and
reference parameters only) before the class in its header, and file-static
bridges become (non-static) members unless their body is trivial (three
lines or fewer, which could fold). Excluded after compile errors: callees
whose class is defined only in a .cpp (CharacterCollisionParticleManager,
FoyerMeshAttachment, GameObjectRegion, WeaponPickup,
DirectSoundOutputProviderPrefix, ModelShadowData users), StartSkidTrail /
ExtendSkidTrail (EffectSkidmarks declared after the quad), and
ConstructLegoBergRacer. Still open: the ~240 bridges taking `void*`,
`GameObject*` or an integer first (the real class must be chosen by hand),
21 trivial statics, and everything in avoid-list files (about 240).
Note: tools/build.py `--incremental` keeps objects from a failed build with
their old signatures, so after reverting a failed edit do a full build.

**Named float constants:** a scanner over the report (fscan.py: original
`f.. [<OFFSET>]` operands, value read from the exe, code-reference count of
that address and of other .rdata addresses holding the same value) lists
~140 candidate constants; a value stored at several addresses means all but
the heavily-referenced literal-pool copy are named constants. Done: the
display-name brick phase time (StartCarDisplayBrickDrop 68->85,
UpdateCarDisplayBrickDrop 76->93), the Berg/Mech walking limits, the bonus
game fade and end-pause times, the Berg/Mech AI steering constants (Steer
48->54; their swerve routines stopped folding), the secondary wheel icon
depth and pointer speed, the loading equalizer spread, the contact slop, the
selection label gap/margin and the collision dust factors. Left: racehud.cpp
(0x00530738..0x00530784 is a run of per-file constants with repeated values,
in large low-scoring drafts), menunetworkstatus/menutextentry/
menutrackselector, the secondary wheel initializers (a named 1.0 at
0x0052fa30 times named factors), constants shared across files (0x00533838 =
6, read by CarAIObject::UseWeaponKind1 and two weapon routines), and the
foyer/scripts ones (avoid-list). Helpers: namec.py replaces a literal by an
`extern const` declared before the first user and defined at the end with
its GLOBAL marker; nc.sh limits it to a range of functions by address.

Behaviour scan (bugscan.py: paired original/rebuild instructions differing
only in a literal) found no new bug: the float pairs checked
(UpdateRaceHudOpponentWeapons 200/20, UpdateScheduledPathControl 2/4) are
unfolded constant products (`2 * 10`), i.e. more named constants. The rest
of its ~440 hits are folding and register noise.

Score drops left (none exact): CreateFrontendMenuWidgets 32->14,
TerrainObject::TerrainObject 26->15 and similar long drafts are diff
alignment changes after /GX removal; ResetSecondaryMenuAction 96->89 and
EnterSecondaryManagerMode 93->89 call BeginMenuManagerMode, which now folds
with an identical static PushMenuManagerMode in foyerscenemenuactions.cpp
(avoid-list file; fix there by removing the duplicate).

Results: work/thiscall-windows 8f4bb546 measures 1194 implemented, 1156
exact; this branch rebased onto it: 1221 implemented, **1184 exact**, 37 near
(350 drafts up, 47 down, no exact lost).

## Sixth pass (untyped bridges, race HUD constants, behaviour scans)

Branch `worktree-agent-af012e2bbb90819f7`, round 5 rebased onto
work/thiscall-windows e2c0a320 (after the static-initialiser merge). That base
measures 1728 implemented, **1691 exact**. Avoid-list: `src/frontend/foyer`,
`src/scene/scripts`, `storysession.cpp`, `src/frontend/dialogue` (Adventure
tester); `src/render/debug`, checkpoints, killspheresupervisor, aisupervisor,
spline*, gamerenderorchestration, legoworld (editorview agent).

**100% STUBs promoted (84).** 74 drafts in race, AI, weapons, effects, audio,
menus and terrain had matched at 100% for one or more rounds but were left STUB
for their area owners; none had a caveat comment, so all are promoted. Ten more
reached 100% this pass. `stub100.py` (scratch) lists STUB markers at 100% in
the report outside the avoid-list.

**Bridges whose body casts its first parameter (97 converted).** conv.py
gained: unnamed typed first parameters (35, e.g. GameController,
DisplayRenderer, NetworkAppLayer members whose body does not read `this`), and
*class inference* for `void*`/`GameObject*` bridges (62): when every use of the
parameter in the body is a cast to one class `T` (typically
`T* x = (T*) p_object;`), the bridge becomes `T::F`, the local disappears, and
callers whose argument is not visibly a `T` get `((T*) arg)->F(...)` plus an
include of T's header. Refused: classes defined in a .cpp but called from other
files, classes in an anonymous namespace, placement-new constructors, and
callers in avoid-list files (GetSecondaryProgressLayoutPosition, the most-called
one, is used by npctextmanager.cpp). Still open: ~120 `void*`/`GameObject*`
bridges without a single cast (their bodies use raw offsets: the class must be
chosen by hand), ~45 in avoid-list files, and the integer-first ones.

**Race HUD constants.** 0x00530730..0x00530784 and 0x00530934 are racehud.cpp's
own named floats (speed to mph, best-lap time, arrow speed/time rate/bob, power
bar rate, weapon roulette and flash timings, opponent icon depth clamp, scale
and lift); now `extern const` defined after their users. Five of them were
listed in reccmp/floats.csv, which made reccmp label the original side FLOAT
and ours DATA (a mismatch even with the right address): removed. 1/6 at
0x00530380 is a shared literal (also read by LayoutMenuOptionWidgets) and was
missing from floats.csv: added. GetRaceHudWeaponFlashInterval and
GetRaceHudWeaponFlashPeriod became exact; UpdateRaceHudOpponentWeapons 40->51
(also clamps a copy of the depth, as retail keeps it in a register).
tools/fork/sweep_constants.py added 6 float literals with a unique value and 56
strings (left out: 0x005446f8 blue_peg_tile and the 2-byte "." at 0x0054b334).
Datacmp unchanged at 35 issues.

**Behaviour scans (goal 4).** Two new scanners over the report, both run on
all non-exact drafts:
- `callscan.py`: direct call/tail-jump targets per side. Almost all hits are
  inlining differences (retail inlines Vector3::Dot, random helpers,
  `CollisionModelTransform::ResetIdentity`; ours calls them, or the reverse),
  tail calls through fastcall bridges, and naming.
- `fvals.py` / `dd2.py`: the set of float values each side uses (memory
  operands and float immediates) and a float-annotated diff. Hits checked by
  hand: CarAIObject::UseWeaponKind1 (retail `6 - 1` from the shared named 6 at
  0x00533838, ours 5: same value), WeaponIcespikes::PlaceIceSpikes (retail
  `2 + 5` from named floats 0x00533750/0x0053374c; the field is the same,
  m_base.y), WeaponOilslick::PlaceOilslick (named 3.5 at 0x00533918),
  CarAIObject::Park (the unread second limit is documented), the slizer launch
  angle (`-pi` folded), UpdateCorkscrewTrail (retail unrolls), ice-crack colour
  (inlined random). Most remaining hits are `2*pi`, `pi/180` and similar
  products that VC6 folds in ours. **No behaviour bug found this pass.**

**Race HUD drafts worked up (goal 4).** HUDUpdateObject 24->43: retail's update
slot takes the elapsed time as a float (the dispatch entry is cast to the
slot type; the old union reinterpretation of a word cost a spill), reads the
session/race manager globals where used, and leaves every "handled" path
through one `result = 1; return result;` exit (state 5 and unknown states
return the 0 result). UpdateRaceHudArrow 16->24: the target choice is a
`switch` on the session mode (retail tests 3 and 7, default = checkpoint),
and the view transform is fetched again per use. The remaining differences
in both are register allocation and retail keeping `result` in memory.
The nemesis reach/grow/hold/fade times (0x00533830..0x0053383c) are named
data; the hold time is also read by CarAIObject::UseWeaponKind1 (`6 - 1`),
so it is declared in weaponsmanager.h (UseWeaponKind1 71->67 from diff
alignment around the inlined random; its constant operand now matches).

**Lead for later: elapsed-time unions.** Six other update slots
(UpdateControllerStartupScene, the secondary car/character selection updates,
three in secondarymanagerlifecycle.cpp) take a `LegoU32` and reinterpret it
as a float through a union; giving them a `LegoFloat` parameter (casting the
table entry) is likely to help as it did for HUDUpdateObject.

Not done this pass: the Weapon base helpers (StopWeapon, InitializeWeapon,
UpdateWeapon: their address is in dispatch tables; Wake/SleepWeaponCollision,
ConstructWeapon: weaponbloodhound.cpp has its own copies of the weaponhelpers.h
inlines, so it cannot include the header that declares LegoWeapon).

Results: 1814 implemented, **1777 exact** (base 1691), 37 near; about 145
drafts up, ten down by 1-5 points (register allocation after callee
conversion or diff alignment, e.g. ReadHUDPositionsFromFile 59->54), no exact
lost. Datacmp 35 issues, as on the base.

## Seventh pass (float frame time, named constants, start-up variables)

Branch `worktree-agent-ac852229b150309a3`, based on round 6
(`worktree-agent-af012e2bbb90819f7`, on work/thiscall-windows 609bb83f;
the base had not moved when checked). Baseline 1814 implemented, **1777
exact**. Avoid-list as in round 6 (Adventure tester: `src/frontend/foyer`,
`src/scene/scripts`, `storysession.cpp`, `src/frontend/dialogue`).
Scripts in the session scratchpad `r7/` (copies of round 6's, plus `xref.py`
code references to an address with the containing function, `dupval.py`
other .rdata addresses with the same bits, `addfloats.py` add/remove
floats.csv rows, `addinc.py` insert a project include).

**Float frame time (round 6 lead) done.** The startup scene, pause observer
and secondary manager update slots now take `LegoFloat` and the dispatch
tables cast the entry, as HUDUpdateObject. The change runs down the whole
chain that forwarded the word: SecondaryManager::Update, UpdateMenuMode,
UpdateSpecialMode, MenuPanelSet::UpdateSecondaryPanels,
SecondaryCategoryWheel::UpdateSecondaryAuxiliary, the car and character
selection updates, MenuManager::UpdateSecondaryMenuManager and
UpdateMenuTransition. Where the float reaches a slot still declared with a
word (network update, overlay update) the call casts the slot or passes
`*(LegoU32*) &time`. UpdateControllerStartupScene 16->62 (it also needed the
empty `case 0: return 0;` for VC6 to build retail's jump table),
UpdateGamePauseObserver 67->73; the long drafts moved 0.5-2 points.

**Named constants.** Ice spikes (0x0053373c..0x0053375c: rise/stand/sink/
shatter times, height, bury depth, shatter spreads; the height is read by
WeaponIcespikesInitialiseObject too), car AI fire delay 0.1 (0x005320b4, nine
readers; FireWeapon 60->100), car builder headings (0x00532900..0x00532918),
bloodhound lift (0x0053356c/70), rage duration, foyer blend time, input row
text scale (0x0052fa80), the category wheel's pi/0.5/1/0 and the car AI lane
distance 6. VC6 commutes `a + b` of two memory constants
(PlaceIceSpikes: retail `2 + 5` needs `height + depth` in the source). A
`static const LegoFloat` defined before its users is also read from memory
(no need for the extern trick). Remove a named constant's row from
reccmp/floats.csv (0x00532908, 0x005320ac); add the program-wide literals
(0x00530b9c 0.0625 with 13 readers, 0x00530c58 1/180 with 16, single-use
layout literals).

**Start-up variables instead of hand-written Initialize…() (goal 4).** New
helper types with inline constructors give the retail shapes:
`math/floatpair.h` (FloatPair, two stores), `Vector3Value` in
`math/vector3.h` (three stores), `render/core/colorbytes.h` (ColorBytes,
four byte stores, `GetWord()` for the overlay calls; `MakeColorWord()` for a
single 32-bit store). Converted: category wheel (10, the struct became ten
variables), loading screen layout (5 + its g_twoPi copy, added to
shared-constants.csv), input row spacing, disabled menu colour, preview
ambients (2), bonus map marker size/colours (4), bonus vortex colours and
point step (7, the palette is a switch as retail), car builder heading limit
and bricks-left position, rage rate, foyer tick scale, car AI lane distance
squared and ahead cosine (`cos(20 * (pi * (1/180)))`; other orders fold),
bloodhound (4). Markers go to `include/core/runtime/staticinitializers.h` as
STUB, promoted at 100%. Also fixed: the character fallback position
initializer (three separate stores), and SetCharacterVisualBodyPreviewAngle
(an `__asm` block, now plain C++ with the file's g_pi: 32->100).

Behaviour change found: the bonus map marker height is 0.02 / 0.75 =
0.026666665 in retail (the draft had 0.02667). Negligible.

**Untyped bridges and weapon base (goal 3).** LegoWeapon moved from
weaponhelpers.h to weaponcommon.h (which weaponbloodhound.cpp includes
alongside its own helper copies), so ConstructWeapon, SleepWeaponCollision
and WakeWeaponCollision are now LegoWeapon members (StopWeapon 87->100,
InitializeWeapon 79->92). StopWeapon/InitializeWeapon/UpdateWeapon/FireWeapon
stay fastcall: their addresses are slots of the run-time-built weapon tables
(weapontables.cpp), which have no GLOBAL markers because retail's are .rdata
and ours are filled at start-up. ControllerLoadingProgress gained
UpdateControllerSelectionProgress and SetControllerSelectionProgressValue
(the two most-called `void*` bridges, 78 callers; `conv.py` with an OVERRIDE
file naming the class). Left: UpdateGameObjectRenderGeometry,
SetGameObjectViewport and GetCharacterControllerInput (their view structs are
defined in .cpp files; a shared header is needed first), and the callees with
callers in avoid-list files (StartFoyerAnimation and the other foyer
animation setters, GetFoyerSceneRandomUnit, PushMenuManagerActionState,
GetSecondaryProgressLayoutPosition, EnterSecondaryManagerMode).

**Static helpers inlined (biggest win of the pass).** VC6 `/Ob1` inlines only
functions declared `inline`, and the drafts' small file-static accessors
(object state, transform and sound slots, record lookups, rounding) were
plain `static`, so ours called them where retail has the code in line.
`inl.py` (scratch) turns unmarked `static` helpers without a "Retail 0x"
note and never address-taken into `static inline`; applied per file and kept
only where the file's drafts went up overall (a file whose drafts went down
has real retail helpers; those were reverted). Two passes (bodies up to 6
and up to 20 lines): about 200 drafts up, e.g. CarShellManager destructor
and CheckInitialised 11->94, RegisterCarBrickTextures, CountMenuActionOptions,
MenuTimeText::SetSeconds, CharacterVisual::SetLegTexture, LegoCar::StopSounds
and DamageChassis to 100, LegoCar::DisableCollisions +72. Helpers in
anonymous namespaces were not handled yet (same idea).

**Behaviour scans (goal 5).** The literal-pair scanner over all drafts found
one real bug (below). `qscan.py` looks for double constants (qword operands)
whose value the rebuild never uses; nothing else found. The other float
pairs it lists are folding (`1536 * 4`, `0.0625 * 2`) and diff alignment.

26 STUBs at 100% promoted, including the visualisation, spline and AI quad
drafts round 6 had left for the editorview owner (merged since).

Results: 1881 implemented, **1844 exact** (base 1777), 37 near. No exact
function lost.

## Behaviour bugs found in round 7

- `CarDisplayNameUpdate` (0x00403a50): retail ends the name brick's drop
  when `|height - landing height| < 0.01` (a double compare with `0.01f` at
  0x0052f3c0); the draft used 2.0 (the constant's first word read as a
  float), so the brick stopped 2 units above its landing height. Fixed.
  **Needs an in-game check** of the car name display in the car builder.
- The bonus map marker height (above): 0.026666665, not 0.02667.

Noise seen this pass (no code change in these functions):
ConstructSecondarySelectionGrid / ConstructSecondaryCharacterSelection /
ConstructSecondaryCarSelection drop 3-4 points in some builds because the
fold winner of GameControllerItem::Initialize and ConstructFoyerSkeletonRecord
(identical bodies) flips; PhysicalLifecycleState::GetWorldOrientation 98->95
(still a reviewed near match) for the same reason with ShockwavePartNoOp.

## Eighth pass (start-up routines, event names, slot calls)

Branch `worktree-agent-adf209cbc3b613eae`, based on round 7
(`worktree-agent-ac852229b150309a3`, on work/thiscall-windows 3d0f3974; the
base had not moved when checked). Baseline 1881 implemented, **1844 exact**.
Avoid-list as before (`src/frontend/foyer`, `src/scene/scripts`,
`storysession.cpp`, `src/frontend/dialogue`). Scripts in the session
scratchpad `r8/` (round 7's plus: `cc.py` compiles one test file with the
project flags and prints the code, the fastest way to try VC6 shapes;
`addmark.py` inserts STUB name markers into staticinitializers.h in address
order; `regroup.py` regroups that header by the object holding our paired
copy; `mkmarks.py` lists the shared-constant initialisers paired but not
marked; `addstr.py` adds strings.csv rows; `unclaimed.py` lists 100%
report entries without a marker).

**Shared constant pairing (tools/shared_constants.py).** Code that reads a
file's pi / blend-time copy now decides which object of ours the copy goes
to (a reference weighs 1000 votes; nearby functions 1 each), and the
assignment is a maximum matching (augmenting paths): already-marked copies
first (they must stay paired), then copies read by code, then the rest. 16
more files pair, none is lost, 15 files moved to the object that holds the
code reading them. `--verbose` lists the ~40 files left unpaired (most have
no recovered code at all). The seven effect drafts with their own pi/two-pi
(clouds, rain, snow, boulder spitter, laser, waveform, water course, and the
shooting stars' pi) use util/types.h's, so their copies pair. Markers in
staticinitializers.h follow the paired object (`regroup.py`).

**Event names.** The thirteen CharBuffer24 messages objects send to each
other's slot +0x3c ("HIT A PICKUP", "PLAYER FIRES WEAPON", ...) are one
retail file's globals (start-up code 0x00491830..0x004919b0); every sender
and receiver passes or compares those buffers. They are now globals in
`game/objects/gameeventnames.h` (defined in charactervisualbodylifecycle.cpp)
instead of function-local copies in a dozen files. BergAIObject::ThrowIcicles
and CarAIObject::UseBonusWeapon became exact, ProcessLegoCarMessage 15->29.

**Other start-up routines.** `T x("text")` gives reccmp no variable name;
`T x = T("text")` (same code) does: path buffers, the localisation path,
the "noname" copy of the secondary manager. Factory tables whose "Retail
table" comment became a GLOBAL marker: AI section, spline, general mobile;
cGeneralStatic and cMergedGeneralStatic have one table each, as retail.
Visualisation state: transforms built by an explicit constructor call
(`this->VizTransform::VizTransform(...)`, VC6 accepts it; placement new adds
a null test), colours by a struct with a constructor, a byte zero held in a
variable for the asm fill (retail loads the fill value from a temporary).

**Slot calls returning a value.** When VC6 loads a table into EAX for a call
whose result is also EAX, `DecompThiscall(&obj->m_vtable->m_slot, obj)`
compiles to `add eax, N; call [eax]` (retail: `call [eax + N]`).
`DecompThiscallTable(obj->m_vtable, &Dispatch::m_slot, obj, ...)` (new in
util/decomp.h) keeps the retail form; so does copying the table pointer to a
local first (Application::GetFrameRate and friends).

**More start-up variables.** Race HUD (arrow offsets, rates, safe margin),
slizer, nemesis, shock wave, stealth and thunder ball values, golden brick
rates, character trail lifetime/spacing, selection grid scene and viewport,
car builder cameras, menu panel tuning (the `MenuPanelTuning` aggregate was
sixteen separate variables; its annotation had also hidden the file's two-pi
copy), physics gravity, simulation step, spline defaults (shared by splines
and AI quads), timer storage, loose brick ring, binding table, input service,
minifig template. Recipes: `Vector3Value`/`FloatPair`/`MakeColorWord` as in
round 7; a constructor called on the global without placement new's null
test: `this->Base::Base(...)` inside a derived struct's constructor; reccmp
cannot name `T x(-1.0f, ...)` (leading minus) either, use `T x = T(...)`; VC6
commutes `a * b` of two memory operands (write the product the other way
round to get retail's order); `extern const volatile` reads the volatile
operand first, define the constant after its users instead.

**Anonymous-namespace helpers inlined (goal 2).** `inl2.py` (scratch) marks
small unmarked helpers inside `namespace {` as `inline`; applied per file
and kept where the file's drafts went up (two passes, up to 20 and 60
lines; about 50 drafts up, e.g. SetNestedTextBoxFade +86, ReadBitmapInfoSettings
+63, the loading progress drafts +87 together). Reverted in seven files where
retail calls the helper.

**Untyped bridges (goal 3).** `GameObjectView` (game/objects/gameobjectview.h)
is the camera view layout that gameobjectview.cpp and gameobjectviewport.cpp
described privately; UpdateGameObjectRenderGeometry and SetGameObjectViewport
are its members (30 callers). GetCharacterControllerInput is a LegoRacer
member (25 callers).

**Absolute values.** Retail clears the float sign bit through memory almost
everywhere (`math/floatabs.h`, `AbsoluteFloat`, the `bits & 0x7fffffff` form
that gives retail's register shape); `fabs` also turned the following
compares into double compares. Used in 30 drafts; retail keeps real `fabs`
in only seven functions (CarDisplayNameUpdate, FindSecondaryPinAnchor,
MenuRangeSlider, RaceHud::ProjectRaceHudPoint, GlobalOverlayRecord::SetScale,
UpdateStereoAudioSource).

**Doubles read as floats (goal 4 scan).** `dblscan.py`/`dbl2.py` list every
original qword constant in a non-exact draft with the real double and what
the rebuild reads: no draft left uses a float where retail uses a double
(the round-7 case was the only one). The reverse is common: drafts use
double arithmetic (`fabs`, `0.0` literals, `double` locals) where retail
compares and multiplies with float constants (ProjectSecondaryWheelIcon,
the material callbacks, BuildConstantForceDescription); a code-shape issue,
not a behaviour one, partly fixed by AbsoluteFloat.

**Fold hazard.** Two identical bodies with a FUNCTION marker on only one
(GetAudioFrameDuration / ApplicationUpdateInterval; the loading-progress
setter / VizSource::SetBuffer) fold under the comparison link's /OPT:ICF,
and when the linker keeps the unannotated copy the annotation stops
resolving (check_matches "absent from report"). Retail keeps both copies of
the first pair; ApplicationUpdateInterval keeps a slightly different form,
and SetBuffer stays inline.

Results: 2035 implemented, **1998 exact** (base 1844), 37 near. No exact
function lost; 20 drafts lower by 0.1-7 points (register allocation and
fold-winner noise; ControllerStartupScene's two come from the upstream
change to that file).

## Behaviour differences found in round 8

- **Gravity before a world sets it** (physicallifecycletransforms.cpp):
  retail's start-up code sets the lifecycle gravity to -9.81 (named constant
  0x00535380) and its /331 copy; the rebuild left both at 0 until a world
  object called SetPhysicalLifecycleGravity. Anything simulated before that
  (or on a track without a world-properties object) had no gravity. Fixed.
  **Needs an in-game check** (cars, bricks and ice spike shards falling).
- **Minifig template body-part name**: retail sets up the minifig template
  with the file's "noname" name; the draft passed an empty string. The
  factory replaces the name per figure, so probably invisible. Fixed.
- The current simulation step starts at one frame (1/frame rate) in retail,
  0 in the rebuild until the first movement update. Fixed; no visible effect
  expected.

## What is left after round 8

- Start-up routines: 65 shared pi/blend copies stay unpaired (their retail
  files have no recovered code to vote for an object); about 14 file-specific
  ones, nearly all in avoid-list files (dialogue NPC text positions, award
  display, foyer scene actions/event state), plus the character render
  callbacks' 16-entry table (0x0045ec20), the secondary manager's character
  visual template (0x00463c40) and the spline segment default (0x004f49a0,
  a bit-field constructor). The golden brick unit would need its own source
  file (trackpickups.cpp holds three retail units) for its pi copy to pair.
- Draft-side double arithmetic where retail uses floats (list above), and
  the `fabs` uses inside unmarked helpers (MenuChoiceSelector, SelectLights,
  the box/triangle contact tests).
- ProjectSecondaryWheelIcon's -0.6896 factor is a named constant (OFFSET5)
  the draft folds into a double.
- RefreshSecondaryResolution: retail passes the viewport rectangle as a
  16-byte struct by value (SetGameObjectViewport probably takes a rectangle).
- Round 7's list otherwise stands (avoid-list callees, slot calls, the
  `void*` bridges without a single cast).

## Ninth pass (large gameplay drafts, float rounding)

Branch `worktree-agent-a4f1fa2549a1076e3`, based on round 8
(`worktree-agent-adf209cbc3b613eae`, on work/thiscall-windows 784fde9e; the
base had not moved when checked). Baseline 2035 implemented, **1998 exact**,
byte-identical 107.4 KB (10.2% by size, tools/fork/scope.py). Avoid-list as
before plus `src/frontend/menu/controllerstartupscene.cpp`. Scripts in the
session scratchpad `r9/` (round 8's plus: `gap.py` drafts by size x (1 -
score) with their file, `src.py ADDR` prints a draft's source, `lines.py
file.cpp:N-M`, `ftol.py`/`ftolsites.py` (below), `signscan.py`/`signfix.py`
(signed loop counters), `fabsscan.py`, `offscan.py` (member displacements used
by one side only; too noisy to be useful), `helpcalls.py` (unannotated helpers
the rebuild calls), `ed.py` (LF-preserving edits) and `lf.py`). Build with
`--jobs 6`: `--jobs 0` failed with C1001/C1900 (internal compiler errors)
while other agents were building.

**Reviewed against the disassembly, logic equivalent** (no change needed or
only shape changes): MoveCarWheel, LegoRacer::Update (apart from the fork's
/autodrive hook), CarAIObject::Steer, UpdateNormalRacerLean,
ComputeTwoBodyContactImpulse, CollisionBoxRecord::TestBoxAgainstSphereRecord
(retail compares with the sphere's stored squared radius; the draft squares
the radius: same value), TestOrientedBoxAxes (retail uses a box's own extent
on its own axes instead of projecting all three; same up to rounding).

**Float to integer conversions round, not truncate (biggest finding).**
Retail converts floats with an inline `__asm { fld x; fistp result }`
(`fstp [tmp]; fld [tmp]; fistp [result]` in the caller, with an EBP frame),
which rounds to nearest (ties to even). A C cast calls `__ftol` and truncates,
so drafts with `(LegoS32) f` gave values one lower whenever the fraction was
.5 or more; others approximated the rounding with `+ 0.5` (ties differ). New
`math/floatround.h` (`RoundFloatToInt`) inlines exactly like retail. `ftol.py`
lists drafts where the rebuild calls `__ftol` and the original has `fistp`;
`ftolsites.py ADDR` gives the source lines. Converted: weapon fades and
colours (RoundWeaponFloat, RoundWeaponValue, WeaponColorByte, the slizer's
rounding), effect smoke/sparkle fades, explosion flash alpha, flame trail frame
step, flare rotation step, normal-map bytes, water sheet ripples, colours and
alpha index, terrain geometry and region cell ranges, spatial grid cell ranges
(RoundGridCoordinate is now inline), car builder / character builder /
selection grid viewports, selection label repeat count, world snow, shooting
stars, shadow level, audio wait intervals, PackedQuaternion::Pack (now a
bit-field record: 34 -> 100, promoted). Constant conversions too (retail
rounds `255.0f` through the helper for white, `0.0f` for the racer's shade):
LegoRacer::Initialize 30 -> 62, WeaponBloodhoundInitialiseObject/Icespikes. Results
e.g. ExplosionFlashUpdate 68 -> 100 (promoted), InitializeWorldSnow 57 -> 96,
StaticSpatialGrid::Insert 28 -> 83, EffectFlameTrails::Reset 13 -> 81,
EffectSmokeUpdate 29 -> 82, UpdateWeaponSlizerTrail 21 -> 45. The reverse
(retail truncates where we round) was checked: none.

**Other changes.** The control edge decoder (0x004b92b0) is a member of the
edge record (43 -> 93); the normal racer's accessor statics are inline
(UpdateNormalRacerLean 43 -> 60, Set..Position/Orientation +20); a
`QuaternionValue` temporary (math/quaternion.h) gives retail's copy of a
constant quaternion; legocar.cpp's StateOrientation is inline. Loop counters
that retail compares signed are `LegoS32` (`signscan.py` lists drafts whose
original has signed jumps where ours has unsigned ones; `signfix.py` changes
`for (LegoU32` in their bodies; SetTextureQuality became exact). `fabs` in
MenuChoiceSelector::HandleInput, SelectLights and the button mapping is
AbsoluteFloat now (the first and last score lower only because reccmp aligns
the diff differently; the abs code itself now matches).

**Dispatch tables at their retail addresses (biggest win for exact
matches).** Constructors and destructors store their class's table; when the
table had no GLOBAL marker, reccmp compared retail's immediate address with
our unannotated symbol and the function stayed just short of 100%.
`tables.py` turns `// Retail table 0x...` comments directly above a table
definition into GLOBAL markers; `tabscan.py` pairs the original's immediate
address with our symbol in the same instruction of the report diff (it found
tables whose comment was missing or worded differently); `tabmark.py` marks
those (names ending in Dispatch/Registration/Callbacks, one definition, not in
an avoid-list file). `tabuse.py`/`tabrevert.py` keep only the markers that
raised a draft. 111 tables marked (two more for the Berg and Mech racers
below), 33 functions became exact and were promoted (e.g. RaceManager, ScreenPrinter, AISupervisor, AISection,
CharacterWalker, LegoStomperMech, AudioService constructors; RaceHud,
RaceHudManager, Laser, ThrusterMobile, BonusPickup destructors), about 100
drafts rose. Datacmp: 82 issues before, 191 after: each new marker is
compared entry by entry, and nearly all show slots that point at our
fastcall bridges or at folded twins (GameObjectBaseUpdateRegion for
GameObject::UpdateRegion, InitializeBonusAIObject folded with
CarAIObject::Initialize, GetStartOfRaceSize for GetScreenPrinterSize: both
return 0x68, ...); no slot pointed at a function with different behaviour.
`g_laserQuadFrame` (0x005726e8) is uninitialised in retail and filled at run
time, ours is initialised data. Retail has two identical base tables
(0x00535240 for GameObject, 0x00536bf0 for LayerManager); ours has one,
marked at the first. Not marked: the weapon tables (built at start-up), the
factory registrations (objects with constructors) and non-table data that
tabscan also lists (per-file copies such as the weapon empty names).

**Wrapper calls.** `bridgescan.py` lists places where the original calls an
annotated function X and the rebuild, at the same spot, calls another Y
(usually a fastcall wrapper of X). The derived racers now construct, update
and remove through the LegoRacer members (`this->LegoRacer::LegoRacer(...)`,
`LegoRacer::Update`, `LegoRacer::Remove`; the unused ConstructLegoRacer and
UpdateLegoRacer wrappers are gone): the three racer constructors and
RemoveLegoNormalRacer exact. GameController::Initialize constructs the screen
printer, kill sphere supervisor and secondary effects manager in place.
AIObject's inline constructor is still called out of line (retail calls
GameObject's constructor and an out-of-line control word constructor at
0x00427470 that has no inventory entry).

Also exact: FileManager::FindArchiveEntry (below), SetMixerVolume (store
order of the mixer line), ConstructPhysicalLifecycleState (inertia scaled
through a pointer).

Results: 2075 implemented, **2039 exact** (base 1998), 36 near;
byte-identical 129.9 KB = 12.3% by size (base 107.4 KB, 10.2%); 165 drafts
up. Eight drafts lower by 0.3-5 points, none exact: reccmp aligns the diff
differently (MenuChoiceSelector, PollController, UpdateTerrainRegionVisibility,
whose abs/rounding code itself now matches) or a fold winner flips
(GameController::GameController, StorySession::Reset: their code did not
change). Two STUBs that used to fold away appear again at ~0%
(DestroyPickupFromTransform, SpatialGridCell::Initialize).

Looked at and left: LegoCar::CreateALegoCar (logic matches; retail builds its
templates as five function-local statics with constructors and empty
destructors registered with atexit), TestOrientedBoxAxes (unrolled per axis in
retail), Quaternion::Decode (FPU register order).

Not done: the golden brick unit stays in trackpickups.cpp (moving it needs
the file's shared helpers copied and a manifest change, for one start-up
routine pairing). Direct calls to dispatch-table functions
(InitializeFoyerModelRenderObject, CarDisplayModelRemove, ...) still carry the
`xor edx, edx` (InitializeCarBase 96, RemoveBonusVortex 97): the tables need
plain function pointers, so these cannot simply become members.

## What is left after round 9

- The remaining 22 + 15 `Retail table` comments whose markers raised no
  draft (kept as comments to hold datacmp down), the weapon tables, factory
  registrations, and the non-table data pairs `tabscan.py` lists.
- Direct calls to table functions through fastcall bridges (the `xor edx,
  edx` drafts: InitializeCarBase, RemoveBonusVortex, EffectsManager, ...).
- Retail's function-local statics with constructors (CreateALegoCar,
  CarBrick::GetOrientation) and the out-of-line control word constructor
  0x00427470 used by the AI object constructors.
- Large drafts still low: TestOrientedBoxAxes, the box/triangle tests,
  CreditsInitText, the weapon nemesis/corkscrew/thunder ball routines,
  RaceHud arrow/weapon updates. Their reviewed logic matched; the gap is
  code shape.
- Round 8's list otherwise stands (double arithmetic in frontend drafts,
  golden brick unit, avoid-list callees).

## Behaviour differences found in round 9

- **Float to integer rounding** (above): every listed draft truncated where
  retail rounds to nearest. Visible effects are small but everywhere: weapon
  and effect fade levels one step darker, viewport and HUD pixel positions
  off by one, terrain/grid cell ranges one cell short at exact boundaries,
  water ripples placed one cell lower, packed (ghost/network) quaternions
  biased towards zero. **Needs an in-game check**: weapons (bloodhound, ice
  spikes, oil slick, shock wave, slizer, thunder ball), explosions, the car
  and character builder views, terrain draw near tile edges, ghost replay.
- **Car ground state** (LegoCar::UpdateGroundContact): retail uses state 1
  for two or three wheels down as for four; the draft used a separate state
  2, which reset the state's frame counter on every 4 <-> 3 wheel change.
  Only the counter differs (nothing recovered reads it).
- **Archive lookup** (FileManager::FindArchiveEntry): the draft compared
  names case-insensitively up to the terminator; retail compares the whole
  128-byte uppercased names word by word. Same result for the retail
  archive's zero-padded uppercase names; a name with different bytes after
  its terminator would be found by the draft but not by retail.

## Tenth pass (direct thiscall calls, slot calls, strings, controller members)

Branch `worktree-agent-abd7e8c40d2ac9907`, round 9 rebased onto
work/thiscall-windows 1ac9f373 (round 9 merged). Baseline 2075 implemented,
**2039 exact**, byte-identical 129.9 KB = 12.3%. Avoid-list as round 9.
Scripts in the session scratchpad `r10/` (round 9's plus the ones named
below; `cb.sh BASE` builds, compares and diffs against a saved report;
`near.py MIN` lists non-exact drafts above a score by size). Build with
`--jobs 4`.

**Direct calls of table functions (round 9 leftover 1, biggest win).**
`util/decomp.h` has `DecompThiscallFunction(&F, object, args...)` and
`DecompThiscallFunctionVoid(...)` (0 to 6 arguments): F is a `__fastcall
(object, void*, ...)` bridge that the project's dispatch tables need, but
retail calls it as a thiscall member. The helper reinterprets the constant
function pointer as a member pointer; VC6 folds it to a plain `call F` with
no `xor edx, edx`. The object converts implicitly to F's first parameter
type. `dcall.py` finds every rebuild-only `xor edx, edx` before a direct
call, rewrites `F(obj, NULL, ...)` / `F(obj)` in that caller's body, skips
NULL objects and callers listed in `dcall_skip.txt` (the 68 whose score
dropped on a first run: callees taking `GameObjectType` by value, whose
template copy costs a temporary, and a few reschedules). About 700 call
sites: 333 drafts up, 60 newly exact (InitializeCarBase, RemoveBonusVortex,
CollisionTriangleTree::IntersectCollisionTreeSegment, ...).

**Slot calls (`call [reg + N]`).** `slotconv.py` does the same for
`table->m_slot(obj, NULL, ...)` in functions whose rebuild clears EDX
before an indirect call: statement calls become `DecompThiscallVoid`,
`fixvoid.py` switches the ones that fail to compile (non-void slots) to
`DecompThiscall`. Five- and six-argument forms were added. 566 sites, 225
drafts up, none down after skipping 69 callers (`slot_skip.txt`) whose
value-returning slots compile to `add eax, N; call [eax]`
(DecompThiscallTable would fix them but needs the table type written out).
32 more exact.

**Strings.** `strscan.py` pairs original raw `.rdata` operands with the
rebuild's `(STRING)` operand at the same spot and checks the original C
string: 95 strings recorded (93 drafts up). Two values retail stores twice
(blue_peg_tile.tga, cBonusAIObject) left out, as before.

**GameController members.** Retail passes the controller in ECX to
BuildUserDataPath, ConfigureGameScreenshotDirectory,
AccessGameLanguagePreference, GetRegistryMediaPath, HasCdLanguageExport and
InitializeLocalizedPlayerNames (`ecxscan.py`: original-only `mov ecx, ...`
before a call both sides make). Now members; a `__stdcall` member would push
`this`, so they are plain thiscall (the stack cleanup is the same). An
inline free GetRegistryMediaPath keeps the foyer caller unchanged.

**Shared and jump-only functions.** `thunkscan.py` lists inventory "thunk"
entries that are a lone `jmp` and that drafted code calls. 0x00451be0 is the
pits' remove routine (a jump to the model removal); retail's weapons call it
and use it in their tables (their identical copy was folded), now
`RemoveThePits` in checkpoints.cpp. 0x004f5a00 is `BitmapImage::Destroy` (a
jump to ReleaseStorage, probably the destructor), called by terrain and
texture code. `thunkcallers.py THUNK TARGET` counts retail calls to each.

**Smaller.** WorldRainSystem and InputController construct their arrays by
walking a pointer (retail's strength-reduced pointer starts at the array;
`leascan.py` lists similar spots); GetDirectSoundErrorText's case order;
the AI wrong-way checks read the next checkpoint once (Car/Berg/Mech
CheckDirection 90 -> 97.5); menu widget bounds compare `value > bound`
(retail's operand order; `fswap.py` finds float compares loaded the other
way round and rewrites the source line from the rebuild's line annotation);
plain `/ 4` and `/ 8` instead of hand-written signed-division forms.
`dcall.py` and `slotconv.py` also follow tail jumps.

Tried and dropped: `DecompThiscallTable` for the skipped value-returning slot
calls (`slotconv2.py`, types from explicit casts or a unique owning struct):
as many drafts down as up. Converting the skipped callers' statement calls
lowered them again. `CountActiveGameCameras` takes `this` in retail but from
three unrelated classes; left free.

Results: 2190 implemented, **2162 exact** (base 2039), 28 near;
byte-identical 148.4 KB = **14.1%** by size (base 129.9 KB, 12.3%). 647
drafts up, 7 down by 0.1-4 points, no exact function lost. The downs are
fold-winner flips with no code change (the three selection constructors via
GameControllerItem::Initialize / ConstructFoyerSkeletonRecord,
StaticSpatialGrid, GetWorldPosition, BergAIObject::ChooseTarget) and
PrepareSplash (0.1, alignment).

Behaviour scans this pass: `signpair.py` (signed/unsigned jump, sar/shr,
movsx/movzx pairs) lists 93 drafts, nearly all loop counters or diff
mispairing; checked GetPixelColor (0..4 range), UpdateAutoRange,
CheckAudioMediaResult (a signed switch on HRESULT vs the draft's unsigned
one; same cases), the sar/shr colour extractions (masked to a byte
afterwards): no behaviour difference. `storescan.py` (member stores made by
one side only) mostly shows base-register differences; ModelResourceCache
::Release, EffectSkidmarks::Initialize (retail constructs the default slots
through `eh vector constructor iterator` with 0x0043b860), UpdateOilslick and
the input controller bindings were checked: same values stored.
`opcount.py cdq idiv div` (signed division counts per side) found the hue
bug below. `constscan.py` (immediates used by one side only) is too noisy
to be useful beyond pointing at the compare-order pattern (`0x41`).

## Behaviour differences found in round 10

- **Hue colours** (`BuildAnimationHueColor`, 0x004be460): retail uses the
  usual hue/saturation/value sectors. The draft swapped the rising and
  falling components for hues 0-59 (green), 60-119 (red) and 180-239
  (green), so colours jumped back and forth instead of cycling smoothly.
  Used by the character shield, the weapon band and shell colours and the
  render-cycle hue. Fixed. **Needs an in-game check**: the shield and
  weapon colour cycling should now sweep evenly through the rainbow.

## What is left after round 10

- 68 direct-call and 69 slot-call callers keep the old form (`dcall_skip.txt`,
  `slot_skip.txt`): callees taking `GameObjectType` by value (the template
  copy costs a temporary) and value-returning slots that compile to
  `add eax, N; call [eax]`.
- LegoCar::~LegoCar (retail: restore the head tables and jump to
  FoyerModelRenderObject::Destruct, which ends with ~GameObject) cannot be
  expressed while CarBase derives from GameObject with a destructor of its
  own; reccmp also shows no original instructions for it (the inventory
  entry runs 7200 bytes into an unlisted function at 0x004409a0).
- Round 9's list otherwise stands (function-local statics with constructors,
  the AI control-word constructor 0x00427470 without an inventory entry,
  large differently-shaped drafts).

## Round 11: portable branch of the matching helpers

Branch `worktree-agent-a8a592fb62ad0a379`, based on round 10 (58d78e8).
Every helper that only works with 32-bit x86 MSVC now has a standard C++
`#else` branch, selected by `LR2_MSVC_X86_TRICKS` from `util/portable.h`
(0 off x86 MSVC or with `/DLR2_PORTABLE`). Details and the list of helpers:
`docs/porting.md`. VC6's normal output is unchanged: all 551 objects have
the same code and data (`tools/fork/objcmp.py`), compare.py exit 0 with 2162
exact. New tools: `tools/build.py --define`, `tools/fork/portable_check.py`,
`tools/fork/objcmp.py`.

When adding matching tricks from now on, give them a portable branch (see
the C++ style section of AGENTS.md). A build is not byte-identical to the
previous build of the same source (data layout, .bss sizes vary), so
compare objects, not executables, to prove a no-op change.

### Round 11 matching: bridges turned into member functions

Preferring readable code at equal score: 29 `__fastcall` bridges that were
only ever called through `DecompThiscallFunction` became real member
functions, so their callers read `object->F(args)` (DecompThiscallFunction
uses 753 -> 713). VC6 emits the same code for a member call as for the
helper, and every score stayed the same (2162 exact). Converted:
BonusPickup::IsReturning, ModelResource::ReleaseShadowData,
CharacterTrailManager::IsDirectionTooSteep, CharacterVisual (Reset/Set
PreviewFrame, Reset/Set AnimationState), NetworkChatState::ClearInput,
SecondaryBrickBuilder (ClearGrid, FreeGrid, SettleBuiltCar),
SecondaryCarSelector (ClearPrebuiltCars, ReleaseWheelModels),
AudioSourceRecord::Dispose, GameController::UnregisterTrackTextureAnimation,
SelectionGrid (AllocateEntry, ReleaseCamera, AnimateLabelFade), AudioService
(CheckMediaResult, ReleaseDigitalMusic), CommentaryAudioStream::
RestorePlaybackBuffer, MenuManager::CanCancel, GlobalPauseController::
ClearEnterRequest, GamePauseObserver::SetMode, BodypartManager::
ReleaseCharacterVisualHeadModels, DisplayRenderer::ReleaseSharedShadowGeometry,
MovieTextureRenderer::ClearMovieTextures, SecondaryCarCollisionStore::Release,
LegoMechRacer::SetAction8.

Kept as bridges: SecondaryManager's fallback start (0x0042a6f0; 56% -> 52%
as a member), the network text-queue helpers (NetworkTextInputQueue is a
typedef of ApplicationCharacterQueue), FoyerMeshAttachment (only defined
inside foyermesh.cpp), ClearCharacterCollisionParticles (called on objects of
other types through casts). A bridge whose body forwards its EDX parameter
(AudioSourceRecord::Dispose -> ReleaseAudioSourceRecordResources) keeps that
inner call as DecompThiscallFunction.

How to find more: a callee is a candidate when its name appears only in its
declarations, its definition and DecompThiscallFunction calls (not in a
dispatch table), and its first parameter is a real class. About 130 such
callees remain, most with a `void*` or `GameObject*` first parameter, which
need their real class recovered first.

## Round 12: real classes behind untyped pointers, box collision

Branch `worktree-agent-a4a886d5f7dce657b`, based on round 11 (6ff6d09a).
Exact matches 2162 -> 2167 (promoted: StoryManager::UnregisterGoldenBrick,
CollectGoldenBrick, NotifyBonusGameWon, SecondaryCategoryWheel::Initialize,
DisplayRenderer::RegisterResourceCallback), compare.py exit 0, no exact
function lost. DecompThiscallFunction lines 713 -> 644.

### Classes recovered (PS2 names from research/ps2-symbols)

| Owner | Was | Now | PS2 |
| --- | --- | --- | --- |
| GameController +0x8c | `void*` | `StoryManager*` (game/session/storymanager.h): running StorySession, saved copy at +0x1e34, three golden-brick slots at +0x3c68 | StoryManager / StoryData |
| GameController +0x90 | `void*` | `ControllerEventRecordTable*` | - |
| SecondaryManager +0x6c / +0x70 | `void*` | `SecondaryCarSelector*` (moved to its header) / `SecondaryCharacterSelector*` | cCarBuilderManager / cCharacterBuilderManager |
| SecondaryManager +0x7c | `void*` | `MenuNavigationState*` (button words renamed m_heldButtons / m_pressedButtons) | MouseControl |
| SecondaryManager +0x88 | `void*` | `SecondaryCategoryWheel*` | CircularThing |
| SecondaryManager +0x8c | `void*` | `SecondaryMessageBox*` (frontend/secondary/secondarymessagebox.h) | MessageBox |
| NestedTextBoxManagerPrefix +0x70 | `LegoU32` | `AudioSourceRecord* m_voice` (union with the old name, still used by npctextsetup.cpp) | - |

Member names stay `m_unk0x..` where a file the Adventure tester owns uses
them (GameController +0x8c/+0x90, SecondaryManager +0x88); rename them
when those files are free. About 45 bridges were turned into members
(story manager 14, car/character builders 9, wheel 5, message box 3,
pointer 3, event-record textures 4, text box 3, and RegisterResourceCallback,
RegisterTrackTextureAnimation, MeasureLocalizedTrackLabelWidth,
GetCharacterSelectionPosition). Thiscall calls raised several drafts
(UpdateSecondaryCarSelection 20 -> 25, UpdateBattleManager 57 -> 60,
UpdateVoiceResource 40 -> 70). SecondaryManager::Update moved 74.6 -> 71.6
from register allocation only (the calls are identical).

### Box collision rewritten in the original's shape

- `CollisionBoxRecord::TestOrientedBoxAxes` (0x00505ae0, 2.7 KB) is
  Gottschalk's separating-axis test, unrolled, with the |a_i . b_j| table
  kept in nine locals and an early return per axis: 4.7% -> 60.9%. The edge
  pairs are ordered by the other box's axis first (index 6 + j * 3 + i,
  direction b_j x a_i).
- `TestBoxAgainstBoxRecord` (0x005066f0) follows retail's switch: 13% ->
  77%.

### Behaviour differences found in round 12 (need an in-game check)

- **Box-box edge contact** (0x005066f0): retail places the contact on this
  box's edge line where it crosses the plane through the other edge and the
  normal, i.e. on the box itself; the draft averaged the closest points of
  both edges (half the penetration away). For parallel edges retail records
  no contact and returns FALSE; the draft recorded the midpoint. Affects
  car-to-car and car-to-object box collisions.
- **Contact flag word** (0x00505630 box-sphere, 0x005066f0 box-box,
  0x00509600 sphere-sphere): retail clears bit 2 of the contact's second
  flag word (+0x4a, the triangle contact flags); the drafts cleared bit 2
  of m_flags (+0x48), which the contact solver and SeparateContactBodies
  read. A stale +0x4a bit from an earlier triangle contact in the same
  record could survive.
- **Resource callbacks** (0x004c10d0/0x004c1150): the drafts used a private
  copy of DisplayRenderer::FindAuxiliaryResource; same behaviour, removed.
- Checked equal: the text box voice code's private copy of the speakers'
  voice categories matched g_npcTextSpeakers[].m_voiceCategory; it now
  reads the real table.

### Tools (scratch, not committed)

`tomember.py` (round 11) now also accepts `void*`/`GameObject*` first
parameters and inserts after `public:`. A constant/call multiset diff of a
function's two sides (`consts.py` over a `reccmp_asmcmp --verbose` dump)
finds missing constants, globals and calls quickly; note that reccmp
clips the original side to roughly the recompiled length, so a missing
call near the end of a long function is not conclusive.

## Round 13: gameplay drafts, BattleManager class, in-line helpers

Branch `worktree-agent-a2706532a8b19faa4`, round 12 rebased onto
work/thiscall-windows 406c2d8b (round 12 merged). Baseline 2167 exact,
byte-identical 148.8 KB = 14.1% (tools/fork/scope.py). Avoid-list as round
12 plus the files the Adventure merge changed (foyerdebugwarp.cpp, docs).
Scripts in the session scratchpad `r13/`: round 12's `cb.sh`/`show.sh`/
`consts.py`, plus `rank2.py` (drafts by compared instructions x (1 -
score); `rank.py` uses the inventory gap, which is wrong for unsplit
entries such as StopWeaponNemesis, "4160 bytes" for a 70-byte function),
`side.py ADDR` (multiset of calls, float constants, immediates and member
displacements over the *whole* original function against the whole
rebuilt one, from the exe and the linker map; reccmp's diff clips the
original side) and `xref.py ADDR` (original instructions that use an
address, to tell a named constant from a shared literal).

### Changes

- **Weapon stop routines** (weaponslothelpers.h): Hide/ShowWeaponObject
  test the flag again after changing it, as retail's in-line visibility
  setter; base weapon calls are thiscall; the shockwave cloud and ring shut
  down through their tables' slot +0x10. Exact: StopWeaponNemesis,
  RemoveWeaponShockwave, StopWeaponShockwave, StopWeaponStealth,
  StopWeaponThunderBall.
- **BattleManager** has its own header (game/modes/battlemanager.h, named
  states). Bridges became members with the PS2 names: FindOpponent,
  RestartBattle, QuitBattle, GetRacerPlace; the race HUD, pause detector,
  follow camera and game controller read the state through the class.
  controllerdeferred.h is gone. Exact: RestartBattle, UpdateBattleInfo
  (indexed loops), FindOpponent.
- **Simulation scheduler set-up in line** (game/runtime/gameframe.h):
  retail repeats the guard, Reset and atexit at every use; 20 drafts up
  (StartOfRace::RestartTimersAndObjects 33 -> 100, GlobalPauseController::
  Update 67 -> 97). The atexit argument is retail's shared empty function
  0x004038d0, now ApplicationNoOp's **FOLDED** claim (byte-verified,
  reccmp/folded-functions.csv). Caveat: every empty function folds into one
  body in our build and the name that wins the fold can change with
  unrelated edits; when ApplicationNoOp loses, the in-line set-ups compare
  `push <other name>` and drop ~1 point each (StartOfRace drops to 95.5).
  Seen when legocar.cpp's out-of-line `SupportsExtendedTextureStages`
  became inline; that change was left out (RemoveLegoCar stays 89).
- **Named constants** (retail reads them from memory, so products are not
  folded): the follow camera's miles-per-hour factor (0x0053189c), the car
  AI speed band (0x00532090..0x005320a0: coast/brake floors, top speed).
- **Shape rewrites, logic checked against the disassembly**: ray/triangle
  test unrolled (7.6 -> 53.6), follow camera vector steps in line (30.5 ->
  40.7), oil slick placement (22.1 -> 56.7), RemoveLegoCar's nine sound
  releases written out and the preset kind signed (24.1 -> 89.2).

- **Weapon dispatch tables labelled** (weapontables.cpp and its
  generator): the tables are still built at start-up, but each carries its
  retail address, so constructors and destructors that store one compare
  it. DiskSensor's object table stays unlabelled (retail 20 slots, ours
  26; the overlap swallowed the next file constant and broke a static
  initialiser pairing). Exact: WeaponCorkscrew::Destruct,
  ConstructWeaponShockwave, ConstructWeapon0x1b0, DestructWeaponStealth,
  ConstructWeapon0x258, DestructWeaponThunderBall. Note: the generator had
  drifted from the file (it would put CarDisplayModelRemove back where the
  file has RemoveThePits), so the markers were added to both by hand.
- More shape rewrites: corkscrew trail corners written out (16.7 ->
  59.5), terrain grid ray walker on float cell centres (39.4 -> 76.2),
  CollisionBoxRecord::SelectMinimumBoxAxis (35.1 -> 96.7; stays STUB: the
  rest is a pointer and scheduling choice).

### Tried and reverted

- **AudioSourceTemplate as an inline constructor.** Retail builds the
  record in line (member copies with `rep movsd`, CharBuffer24() for
  m_empty, eleven separate zero stores, then "Empty" assigned), i.e. a
  constructor, not MakeAudioSourceTemplate's default-construct-and-assign.
  Converting all callers raised StartLightsManager::LoadSounds 34 -> 52 and
  the bloodhound/thunder ball set-ups a few points but lowered
  LegoRacer::LoadSounds 62 -> 46 (register choice) and the slizer
  start-up initialisers 28 -> 15-18 (retail constructs those globals in
  place in compiler-generated start-up functions; the draft assigns them
  lazily). Net negative, reverted. Worth redoing together with the slizer
  globals becoming constructed file-scope objects (staticinitializers.h).
- Reloading `m_arrow` at every use in RaceHud::UpdateRaceHudArrow (as
  retail does) lowered the score 25.7 -> 22.2 through reccmp's alignment.
- Making legocar.cpp's `SupportsExtendedTextureStages` inline (retail calls
  the renderer slot in line; RemoveLegoCar would be ~96) flips which empty
  function wins the fold, see the ApplicationNoOp caveat.

### Results

2167 -> **2183 exact** (2211 implemented, 28 near), compare.py exit 0, no
exact function lost; byte-identical 148.8 KB (14.1%) -> **161.0 KB
(15.3%)**. 48 drafts up, 6 down: UpdateRaceHudPlace 90.5 -> 72.3
(register choice after GetRacerPlace became a member call; same
instructions otherwise), GameController::GameController, StorySession::
Reset, MechAIObject::ChooseTarget, GetMemoryHeap, UpdateWeaponThunderBall
(fold winners / alignment noise, code unchanged).

### What is left after round 13

- RaceHud::UpdateRaceHudArrow (logic reviewed, shape only), the weapon
  set-up routines (WeaponNemesisInitialiseObject/ThunderBall: the function-local
  static templates need the AudioSourceTemplate constructor, above).
- LegoCar::~LegoCar (round 10's note stands).
- Bridges: about 120 remain (round 11's method); BattleManager's are done.
- Weapon tables: build them as constant data once every slot has a
  recovered function (the generator says none is guarded now), which
  would also fix datacmp for them.

### Reviewed, logic equivalent (no behaviour bug)

RaceHud::UpdateRaceHudArrow (whole function: modes, flags, bob, split
offsets; retail leaves the split offset unset for split modes other than
0..2, the draft uses zero), CollisionTriangleRecord::
IntersectRayWithCollisionTriangle, LegoRacerProcessNormalRacerCamera,
CarAIObject::Steer's speed band and button handling,
WeaponOilslick::PlaceOilslick, RemoveLegoCar, BattleManager::
UpdateBattleInfo. The stealth stop clears the owner's flag outside the
owner test as retail does (the draft kept it inside).

## Round 14: constant weapon tables, sound templates, folded copies

Branch `worktree-agent-ac3000f06d75dfa88`, based on round 13
(`worktree-agent-a2706532a8b19faa4`, b8ed5e55), rebased at the end onto
work/thiscall-windows e288f9d3. Baseline 2183 exact, byte-identical 161.0 KB
(15.3%). Avoid-list as round 13. Scratch scripts in the session scratchpad
`r14/`: round 13's (paths updated) plus `da.py START END [ours]` (plain
disassembly; not `dis.py`, which shadows the standard module), `find.py`
(report rows by name or address in two reports), `folds.py [BYTES]` (every
rebuilt address holding a body, with its map symbols and report rows),
`cfcheck.sh` (lines clang-format would change; most files already differ
from this clang-format, so format only the lines you touch).

### Changes

- **Weapon table generator** (tools/fork/gen_weapon_tables.py): its entry
  for 0x00451be0 now names `RemoveThePits`, so regenerating reproduces the
  committed file exactly.
- **Weapon tables are constant data**: the generator writes all 26 / 20
  slots of every class (foyer slots by name, from FOYER_OBJECT_NAMES /
  FOYER_LIFECYCLE_NAMES) instead of copying the foyer tables at start-up.
  One slot is still stored at start-up: the base weapon's +0x54
  (0x004ba130, static in secondaryrenderowner.cpp, exported as a pointer;
  making it non-static would let the linker fold it). The disk sensor's
  object table has its own 20-slot type and is labelled (0x00533cf4).
  `DestroyFoyerLifecycleOwner` is no longer static (it is a forwarder, not
  a trivial body). datacmp: the tables now hold values; their remaining
  DIFF lines are reccmp naming (unsplit inventory entries show as
  `StopWeaponNemesis+80`, shared trivial functions as `ApplicationNoOp+16`).
  DiskSensor::Destruct 66.7 -> 100 (promoted).
- **Folded copies compare equal whichever copy our linker keeps**
  (tools/reccmp_asmcmp.py, `name_folded_aliases`). Retail has several
  copies of tiny bodies; our linker folds them into one, reccmp pairs only
  one retail address with it (the one whose source line survives in the
  PDB, i.e. whichever object's copy the linker kept), and calls to the
  other retail copies showed as `<OFFSET>` against a named function. The
  step names every unpaired address of reccmp/folded-functions.csv after
  the function reccmp shows at the rebuilt symbol (marked `skip`, so it is
  not a report row; folded_functions.py still adds the verified rows).
  About 25 callers up; Application::SaveDisplayConfig, GetGameManager
  promoted; GetWorldRotation/GetWorldOrientation near -> exact. This is
  the fix for round 13's ApplicationNoOp caveat: it no longer matters
  which empty function wins. It only covers addresses listed in the csv:
  a retail copy that is only a STUB (not in the csv) can still lose its
  pairing when an edit changes the kept copy (seen: SpatialGridCell::
  Initialize). Remedy: once the body is exact, record the pair in the csv
  with `FUNCTION ... FOLDED` on both markers.
- **SpatialGridCell::Initialize** returns the cell (retail: `mov eax, ecx;
  mov [eax], 0; ret`, a constructor run over the allocated cells); exact
  and folded with FUN_0040b840 (both recorded in the csv).
- **RemoveLegoCar** calls the extended-stage slot in line (round 13 left
  this out because of the fold flip): 89.2 -> 95.6.
- **AudioSourceTemplate constructor** (audiosourcetemplate.h): retail
  builds the record in place; parameter order (sound name, path, owner)
  because retail callers construct the temporary owner name first, then
  the path, then the sound name (arguments are evaluated right to left).
  The slizer's four templates are constructed file-scope objects again
  (`T g_x = T(...)` so reccmp reads the GLOBAL name); their initialisers
  moved to staticinitializers.h: 28 -> 74-76. Function-local statics in
  the weapon set-ups use the constructor (bloodhound +4, thunder ball +4,
  WeaponSlizerLoadSounds +5). LegoRacer::LoadSounds keeps
  MakeAudioSourceTemplate (46 with the constructor, 62 without: register
  choice). Remaining difference in the initialisers: retail re-takes the
  temporaries' addresses (`lea esi, [esp + x]`) where VC6 here keeps the
  constructors' return values in registers.
- **Start-up initialisers written as constructed arrays** (a new pattern;
  `crtdrafts.py` in the scratchpad lists the drafted initialiser bodies).
  Several large "Initialize..." drafts are really VC6's start-up code for an
  array defined with constructor calls: VC6 in-lines the constructor for
  the first entries and calls an out-of-line copy (the inventory entry right
  after the initialiser) once its in-line budget is spent; elements without
  an initialiser are zero-filled and run through the default constructor
  with the array helper 0x00401020. Write the array with its initialiser
  list and an in-line constructor; put the out-of-line copy's marker in the
  header as a name marker (`// FUNCTION: ...` + `// Class::Class`), and
  the initialiser's marker in staticinitializers.h.
  - Controls menu names (menuinputbindinglabels): controller buttons
    3.4 -> 100, keyboard names 0.4 -> 97.8, layout translations 55 -> 98,
    direction fallbacks 3 -> 95, both constructors -> 100.
  - Character part presets: 1.5 -> 40.8 (we in-line 29 records, retail 20;
    retail's out-of-line Vector3 constructor is 0x00404100 =
    Vector3::SetValues, ours is Vector3Value's).
  - Car builder panel sprites (the dynamic entries of
    g_carSelectorSpriteDefinitions, named float constants labelled):
    0.4 -> 36.1 (retail's colour field is four bytes).

### Behaviour difference found in round 14 (needs an in-game check)

- **Key names in the controls menu** (GetMenuInputName, 0x004155b0): for a
  key with no label of its own (digits, Q/W/Y/A/Z/M, punctuation) the
  draft returned `translations + 4 + (language + row * 10) * 2`, half
  retail's offset, so every key but '1' showed a character from an earlier
  row or nothing (e.g. '2' showed '1' in English and an empty name in the
  next language). Retail returns the row's character in
  the menu language. Check: Options > Controls, redefine a key to a digit
  or Q/W/A/Z/M, in English and in French/German.

### Results

2183 -> **2192 exact** (2218 implemented, 26 near; compare.py exit 0, no
exact function lost; 47 drafts up, 2 down by alignment noise:
ParseFoyerSceneMobileBlock 25.5 -> 17.6, an avoid-list draft whose
call to an empty function is now named, and WeaponNemesisInitialiseObject 39.2
-> 39.1). Byte-identical 161.0 KB (15.3%) -> **162.8 KB (15.4%)**.
portable_check: clang-cl 548/551, avr32 176/551, 0 game-code failures.
Rebased onto work/thiscall-windows e288f9d3 (round 13 merged).

### What is left after round 14

- More initialisers of the same kind: the weapon, character-visual and
  foyer object templates (`Initialize...Template`, about 20 bodies of
  50-95 instructions at 2-25%) build a template on the stack from nested
  temporaries and copy it; InitializeSecondaryCarMenuItems (5.9).
- Character part presets: match VC6's in-line budget (Vector3 temporaries
  built by an in-line constructor whose out-of-line copy is 0x00404100).
- g_carSelectorSpriteDefinitions: give SecondarySelectionSpriteDefinition
  a four-byte colour (touches the character selector's and the selection
  grid's tables).
- GetMenuInputName 55: retail tests the table pointer and reads the entry
  before the table for code -1 (kept safe here).
- Weapon tables: the base weapon's +0x54 slot is the only one stored at
  start-up.

## Round 15: object templates from constructors, string and float tables

Branch `worktree-agent-a33d982ca7090bae2`, based on round 14
(`worktree-agent-ac3000f06d75dfa88`, 01cdeaee, on work/thiscall-windows
e288f9d3; the base had not moved when checked). Baseline 2192 exact,
byte-identical 162.8 KB (15.4%). Avoid-list as round 14. Scratch scripts in
the session scratchpad `r15/`: round 14's (paths updated) plus `vc.sh FILE`
(compiles one test file with VC6 /O2 /Ob1 into `tmp/out.asm`: the quickest
way to find the source shape of a retail sequence), `si.py AFTER NEW VAR
[GROUP]` (inserts an initialiser marker into staticinitializers.h),
`strscan.py` / `fltscan.py [--add]` (original strings / .rdata floats the
drafts use that reccmp does not know), `elfsyms.py` + `ps2da.py ADDR SIZE`
(PS2 ELF symbol list and MIPS disassembly with symbol names: the PS2
sinit functions show which constructors build each template), `oxref.py
VA` (where our exe uses an address), `genpreset.py` / `genvar.py` (VC6
in-line budget experiments).

### Object templates (sInitCObject / sInitGeneralMobile)

The PS2 symbols name the template types and their constructors:
`sInitCObject(const cObjectControl&, const String24*, const String24*)`,
`sInitAtomPhysics(const Vector&, const Quaternion&, float, float, int)`,
`sInitMobilePhysics(const sInitAtomPhysics&, float, const MatDiag&)`,
`sInitGeneralMobile` (object + mobile physics + file name + flag bits),
`sInitLegoWeapon` (a general mobile renamed "Weapon slizer").
Retail's template initialisers are file-scope objects built from nested
temporaries of these in-line constructors, so the source form is:

```cpp
static LegoWeaponTemplate g_weaponTemplate = FoyerModelRenderTemplate(
	GameObjectTemplate(0xa),
	PhysicalLifecycleParameters(
		AtomPhysicsParameters(Vector3Value(0, 0, 0),
			QuaternionValue(Vector3Value(0, 0, 0), 1.0f), 0.5f, 0.5f, 0),
		1.0f, Vector3Value(1, 1, 1)),
	CharBuffer128("game data\\common\\models\\pickups\\pickup.md2"));
```

- New in-line constructors: `GameObjectTemplate(flags, name = "NoName",
  type = "")`, `AtomPhysicsParameters` (new base of
  PhysicalLifecycleParameters: position, orientation, friction, response,
  property), `PhysicalLifecycleParameters(body, mass, inertia)`,
  `FoyerModelRenderTemplate(object, physics, path, sharedModel = TRUE)`,
  `QuaternionValue(const Vector3&, w)` (copies the vector part whole under
  LR2_MSVC_X86_TRICKS; component stores change the temporaries' layout),
  `SkinnedModelTemplate(model, skeleton, skin)` (character bodies, the
  Berg), `SceneSpinnerTemplate(...)`.
- **VC6's evaluation order** (found with `vc.sh`, it decides which form
  retail's source had): in-line temporaries (and default arguments, left
  to right) are expanded first; plain temporaries such as
  `CharBuffer128("...")` are then built right to left; a plain string
  converted to a `const CharBuffer128&` parameter is built before
  everything. So: names before path = `CharBuffer128("path")`; path first
  = the path passed as a string; "" before the name = both names explicit
  (`GameObjectTemplate(2, CharBuffer24("NoName"), CharBuffer24(""))`).
- A template copied whole into the global after construction is a derived
  type initialised from the base temporary (`LegoWeaponTemplate`); copying
  into a temporary of the same slot first = a base-type global initialised
  from a derived temporary (corkscrew, slizer).
- The template's last word is a union with bit fields: bit 0 = the object
  loads its own (uncached) copy of the model (ConstructGameObjectModelBinding
  / ModelRead); retail sets it from a negated argument
  (`and al, 0xfe; xor eax, 1`), so the constructor takes `p_sharedModel`.
- The old lazy set-ups (character model templates on first
  LegoMiniFigInitialiseObject, the Berg's body on first use) are start-up
  objects again, as retail.

Exact (21): the five weapon templates, drill, disk sensor, spinner, power-up
brick, bonus pickup model, the human/alien/rama bodies and the head, the
Berg's body, the camera's physical parameters, the controller scene
object's, bonus game's and secondary light's object templates, the
character part presets, NormalizeCarDisplayIndexedRecords.

### Other changes

- **reccmp/strings.csv +249, reccmp/floats.csv +211**: original string and
  .rdata float addresses the drafts use whose text/value the rebuilt side
  already names (strscan.py / fltscan.py). About 130 drafts up by a few
  points each; three small alignment drops.
- **Sprite colours are four bytes** (SecondarySpriteColor: blue, green,
  red, alpha), as retail's initialiser stores them: car builder panels 36
  -> 62 (the rest is a register swap).
- **GetLocalizedStringTable in line** (retail reads the overlay manager's
  pointer in place; reached through the manager's storage so the header
  stays DirectX-free): 9 callers up. GetMenuInputName in retail's shape 55
  -> 85 (code -1 still avoids reading before the table).
- **Character part presets exact**: the vectors are Vector3Value, retail's
  in-line Vector constructor, so VC6 expands the same 20 of 40 records.
  Retail folds that constructor's out-of-line copy into Vector3::SetValues
  (0x00404100); our linker cannot (SetValues is not in-line), so
  **reccmp/rebuilt-twins.csv** (new, read by tools/reccmp_asmcmp.py
  `name_rebuilt_twins`) shows our copy under its identical twin's name.
  The array helper 0x00401020 has a `SYNTHETIC` marker (`vector constructor
  iterator'`, library_msvc.h).

### Tried and left

- **The game manager's template** (0x00406ee0): the template is easy, but
  reccmp pairs the start-up function only through a unique cross reference,
  and retail's game controller is a real global object whose constructor
  call also references the template. Ours is storage plus a macro, used by
  the foyer scene code (avoid-list), so the initialiser was left as a draft.
- **The base weapon's +0x54 slot** (0x004ba130): filling it statically needs
  GetSecondaryRenderZero non-static, which the rules forbid (trivial body,
  linker folding). Still stored at start-up.
- **Vector3 constructors** (instead of Vector3Value): breaks about 40 brace
  initialisers, some in avoid-list files.

### Behaviour difference found in round 15 (needs an in-game check)

- **Stencil debug stripes** (GameManager::RenderAllObjects, application flag
  set): 32 stripes, each a 32nd of the screen high and 0.0235 wide; the
  draft used 0.0235 for the heights too, so the stripes covered only the
  top three quarters of the screen. Debug display only.

Float-constant scan of the 200 largest drafts (side.py over rank2's list,
`fltdiff.py`): the other differences are VC6 folding (0.07 * 3.5, 1536 * 4,
x * 0.0625 twice), immediates against loads, or sign-folded subtractions; no
other behaviour difference found that way.

### Results

2192 -> **2213 exact** (2239 implemented, 26 near; compare.py exit 0, no
exact function lost). 154 drafts up, 5 down by alignment noise (the
largest LegoMiniFigInitialiseObject 54.4 -> 51.5, code unchanged apart from
the removed lazy template set-up that retail does not have; StartOfRace::
GetStartScript 63.6 -> 61.7 from a newly named string). Byte-identical
162.8 KB (15.4%) -> **173.6 KB (16.5%)** (tools/fork/scope.py).
portable_check: clang-cl 548/551, avr32 176/551, 0 game-code failures;
tests OK. Rebased onto work/thiscall-windows 6b1fae2a (round 14 merged plus
docs and parallel-regression commits; no overlap).

### What is left after round 15

- **Templates still drafted**: the game manager's (above), the controller
  scene's sound template 0x0047e160 (sInitSoundEffect, PS2 signature
  `(String24, sFileName, String24, 6 ints, 5 floats, int, String24*, int,
  6 floats, int)`), WaterCourseTemplate::WaterCourseTemplate (explicit
  names, members built in place), the explosion boulder (a function-local
  static, path as a string; retail registers an empty destructor with
  atexit, so its template type has a user-declared destructor), the
  wheel and brick templates built inside LegoCar / CarBase / the brick
  manager (sInitWheel, sInitLegoCarBrick: same constructor pattern, inside
  large unsplit drafts), and the avoid-list foyer templates
  (InitializeDefaultSizeFoyerTemplate, InitializePlayerFoyerTemplate,
  ControllerStartupScene: SkinnedModelTemplate fits them).
- foyercachemodeltemplate.h duplicates SkinnedModelTemplate (used by the
  foyer asset cache, avoid-list).
- The car builder panel initialiser (62.5): a register swap (ecx/edx for 0
  and 5).
- GetMenuInputName 85: the safe read for code -1 and the unlabelled static
  buffer.

## Round 16: the last templates, in-line helpers, behaviour checks by call target

Branch `worktree-agent-ac6c210ab6551204d`, based on work/thiscall-windows
6040efb1 (round 15 merged), rebased onto 45f3a0ec (/renderinactive; no
overlap). Baseline 2213 exact, byte-identical 173.6 KB (16.5%). Avoid-list as
round 15 plus `src/render/device/rendererframecontrol.cpp` and the
application window/focus code. Scratch scripts in the session scratchpad
`r16/`: round 15's (paths updated; `vc.sh FILE [/DV=n]` now passes extra
flags, `tv.sh FILE N FROM TO` compiles variants V=1..N), plus `rd.py ADDR
[N] [s|d|f]` (strings, dwords or floats from the original), `sc.py ADDR...`
(score and size of report rows), `guardscan.py` (function-local static guard
bytes our side names and retail shows as `<OFFSET>`), `extracalls.py` (drafts
that call helpers retail wrote in line), `callswap.py` (change blocks where
retail calls function A and ours calls B: wrong-call candidates).

### Templates

- **Sound templates** (AudioSourceTemplate): the constructor takes plain
  strings (VC6 converts them to CharBuffer temporaries and re-takes their
  addresses with `lea`, as retail does; CharBuffer arguments keep the
  constructors' return values in registers instead) and stores the fields in
  declaration order (gains, flags 0..3, ...). Exact: the controller scene's
  template 0x0047e160 (now a constructed global; its path and the speech
  bubble texture are retail's `.data` pointers 0x00548620/0x00548624) and
  the slizer's four.
- **WaterCourseTemplate** (PS2 sInitWaterCourse): `m_base(0)`, an in-line
  position, a material member (PS2 cMaterialProps: mode, callback and name
  cleared by its constructor) whose colours are assigned from `sColour`
  temporaries, points stepped by a spacing vector. 24.6 -> 88.1.
- **Explosion boulder** (function-local static, 0x00571d50): a template type
  with an empty destructor (retail registers it with atexit), path passed as
  a string. EffectExplosions::Initialize 42.9 -> 49.1.
- **Car brick template** (sInitLegoCarBrick, 0x0056d148): function-local
  static of a type with a destructor; the model temporary's flag word folds
  to a single store of 0. Its code is inside the unsplit entry 0x0043eb40,
  so it is not measured.
- **LegoCar::CreateALegoCar**: five function-local statics (body, mobile
  physics, CarBaseTemplate with an in-line constructor, the three tuning
  floats, LegoCarTemplate), each type with an empty destructor. 11.4 -> 75.3.
  The rest is reccmp: VC6 writes no PDB symbol for a function-local static
  with a dynamic initialiser, so GLOBAL markers on them do not pair (they
  lowered the score; the addresses are in comments instead).
- **Guard bytes**: reccmp/compiler-globals.csv names 16 function-local
  static guards (`?$S<n>@...@4EA`, found with guardscan.py): 13 drafts up
  1-4 points. The names follow VC6's `$S` numbering, so an edit that adds a
  static before them in the same file renames them (rerun guardscan.py).
- Not done: the wheel templates in CarBase/LegoCar (inside unsplit, unmeasured
  entries), the car builder panel register swap (ecx/edx for 0 and 5; an
  unsigned list field changed nothing).

### In-line helpers (LR2_FORCEINLINE)

Some large retail functions are one body where the drafts use named helper
functions. Marking them `inline` is not enough: VC6 stops expanding inline
functions once the caller is large. `LR2_FORCEINLINE` (util/portable.h) is
`__forceinline` under LR2_MSVC_X86_TRICKS and plain `inline` elsewhere
(docs/porting.md). `extracalls.py` lists the candidates.

- GenerateModelShadowData 15.8 -> 36.9 (also: the texture group and shadow
  record are looked up on every use, ModelShadowData has an in-line
  constructor, AbsoluteFloat for the vector comparison). Reviewed against
  retail step by step: no behaviour difference.
- DrawTerrain 17.1 -> 28.0 (batch, stream selection and layer texture
  helpers; new in-line `ApplyCachedTextureStageState` in renderer.h; the
  streaming index buffer is locked, unlocked and read through its table).
- Sea::CreateGrids 25.7 -> 27.2 (patch helpers).
- ShootingStarsUpdateObject 23.4 -> 34.7 (vertex writer). Not kept: DisplayRenderer::
  SelectLights and IntersectTerrainTriangle got worse with their helpers in
  line (29.1 -> 23.3, 19.4 -> 10.2).
- ModelReadModel: the saved box is a ModelFileBox and the eight
  corners come from Vector3 temporaries in retail's order (21.1 -> 21.2;
  VC6 expands all eight constructors here, retail only the first).

### Movie renderer

MovieTextureRenderer's offset accessors (`MovieDword`) became members:
sizes, the eight system/device texture pairs, the screen quad's four
vertices (with retail's in-line vertex and colour constructors), the pixel
format, the back-buffer description (GetDesc writes straight into it). Its
five vtables (CUnknown, IBaseFilter, IAMovieSetup, IQualProp,
IQualityControl) and class GUID are annotated; the vtable rows show 0%
because the STRMBASE.LIB functions in them are not annotated. SetMediaType
11.4 -> 100 and ClearMovieTextures 43.1 -> 100 (promoted), constructor 97.8
and destructor 97.1 (only the unannotated CBaseVideoRenderer constructor and
destructor calls differ). DoRenderSample stays low (17): retail's pixel
copies are inline assembly.

### Behaviour differences found in round 16 (need an in-game check)

- **Intro movies split into texture rows** (MovieTextureRenderer::
  DoRenderSample): the frame is stored bottom row first; retail draws
  texture row (rows - 1 - y) at screen row y (the heights already used that
  order), the draft drew row y, so the halves of a video taller than the
  largest texture would appear swapped. Check: intro movies on a card or
  setting limited to 256-pixel textures.
- **Screenshots in development mode** (CaptureScreenshot): retail measures
  the view window (g_viewWindow), which in development mode is the editor's
  child window; the draft measured the main window.
- **Font page buffer** (BitmapFont::Load): retail takes the temporary page
  from the end of the heap (AllocateFromEnd), the draft from the start
  (heap layout only).
- **Font texture references** (BitmapFont::CopyFrom): retail skips id -1.

Checked and equivalent (no bug): the remaining call-target swaps
(callswap.py) are alignment noise or in-line copies of the called function;
InitializeTerrain's Texture/Alpha order; SetTextureRecordDimensions.

### Results

2213 -> **2222 exact** (2248 implemented, 26 near; compare.py exit 0, no
exact function lost; 39 drafts up, 3 down by alignment noise:
InitializeControllerSceneObject 26.3 -> 25.4, WeaponNemesisInitialiseObject 39.6
-> 38.6, whose guard bytes are now named, and MechAIObject::ChooseTarget
44.9 -> 44.1, which swaps with its Berg twin from build to build). Byte-identical 173.6 KB (16.5%)
-> **176.1 KB (16.7%)**. portable_check: clang-cl 548/551, avr32 176/551,
0 game-code failures. Unit tests: 72 of 73 pass; the failure is
test_parallel_regression's screen-capture method check (the desktop
capture path of tools/fork/parallel_regression.py, not touched here).

### What is left after round 16

- The large low drafts with retail-in-line helpers still listed by
  extracalls.py: ModelReadModel (index/vertex buffer calls),
  BuildTerrainGeometry, RaceHud::UpdateRaceHudArrow, CollisionTriangleRecord
  ::TestBoxTriangleAxes, ShootingStarsUpdateObject, DisplayRenderer::SelectLights,
  IntersectTerrainTriangle (DotZyx).
- DoRenderSample: retail's two pixel-copy loops are `__asm` blocks (would
  need the asm with a portable `#else`).
- InitializeControllerSceneObject builds its sprite parameters with
  constructors (two UV pairs through the array helper 0x00401020, a colour
  constructor 0x0040b840): a sprite-parameter type for AllocateSprite.
- The wheel templates and the car builder panel swap (above).
- STRMBASE LIBRARY markers (CBaseVideoRenderer's constructor 0x0049d070 and
  destructor 0x0049d130 have different sizes from the linked library's, so
  the versions need checking first).

## Round 17: VC6's inline budget, texture loaders, a model loader bug

Branch `worktree-agent-ab5ebb3c346228bdb`, based on round 16 (4c998f0b),
rebased onto work/thiscall-windows 91f2e8f6 (the round 16 merge, same
tree). Baseline 2222 exact, byte-identical 176.1 KB (16.7%). Avoid-list as
round 16. Scratch scripts in the session scratchpad `r17/`: round 16's
(paths updated) plus `callscan.py` / `callscan2.py` (per draft, named call
targets one side calls more often than the other, from the whole function
bodies rather than reccmp's diff), `callers.py ADDR...` (retail functions
with a direct call to an address), `addstr.py SWEEP LO HI` (append the
verified unique strings of a sweep_constants.py result in an address range
to reccmp/strings.csv) and `cfregion.py FILE ADDR...` (clang-format only
the given functions).

### VC6 stops inlining after a budget

Retail's texture loaders expand an inline helper for the first N calls and
call its out-of-line copy for the rest: LoadCharacterFaceTextures inlines
38 SetPixelTextureRegion calls and calls it 13 times, LoadSecondaryCircularThingTextures
inlines 17 SetFullTextureRegion calls and calls it twice. This is VC6's
inline budget (the same reason ModelReadModel builds its first
box corner in place and calls Vector3::SetValues for the other seven). The
source just calls the inline member every time; VC6 decides. So
SetPixelTextureRegion (0x00434d90) and SetFullTextureRegion (0x00434e00)
are now inline members in controllereventrecords.h, their FUNCTION markers
on the header definitions (as menuinputbindinglabels.h does). A helper
marked LR2_FORCEINLINE spends the same budget (a force-inlined
"set one portrait face" wrapper left 30 calls instead of 13), so write the
calls out.

The budget is not the same as retail's in every function: our build
inlined exactly retail's count in the portrait loader but one more in
LoadTextBoxTextures (82.0 -> 56.5, the only real loss this round), two more in
the menu wheel, seven more in the builder and all of OverlayTextureManagerLoadHUDTextures'
record helpers (so the record's own SetFullRegion, 0x00434b00, stays an
ordinary function and the race HUD uses the table's inline helper for the
records retail expands). Varying the helper's body, an inline wrapper
round CreateTextureResource or putting the loaders in one file did not
reproduce retail's counts in all four at once (scratch `npc.cpp`,
`hud.cpp`, `wheel.cpp`, `all.cpp`); unresolved.

### Texture loaders (ControllerEventRecordTable)

Each region constant is SetPixelTextureRegion's result for a pixel
rectangle; the rectangles and texture sizes were worked out from the
constants (scratch `rhtdecode.py` for the race HUD) and every value checked
against retail by the compare. The loaders are now written record by
record in retail's order instead of from tables:

- LoadCharacterFaceTextures 4.9 -> 100 (promoted), LoadSecondaryCircularThingTextures
  8.4 -> 95.5, LoadMenuBoxTextures 14.5 -> 84.6 (128-pixel
  menu box atlases), LoadMenuTextures 17.4 -> 97.3,
  OverlayTextureManagerLoadHUDTextures 8.1 -> 85.6 (256-pixel HUD sheet, 256x64 and
  128x64 digit fonts, each digit loading its font again as retail does),
  LoadLoadingScreenTextures 53.5 -> 93.4, LoadMouseCursorTextures 92.9 -> 100
  (promoted), LoadSecondaryPortraitTexture 44.6 -> 93.8 (its path
  formatter, 0x00435970, is a member: retail passes the table in ECX),
  LoadSecondaryControllerPreview 52.7 -> 76.9 (retail's branch order; the
  rest is GetNpcTextPlayerPortrait being a member in retail, but it lives
  in src/frontend/dialogue).
- 79 loader strings added to reccmp/strings.csv (each unique in retail).
- Left as loops: the matching Release functions (retail unrolls them
  too; a loop reads better).

### Other changes

- SetBoxTriangleRange forced in line: TestBoxTriangleAxes 26.5 -> 36.4
  (the rest is x87 scheduling).
- DestroyGameObjectModelBindingForOwner (0x004aa530) is now
  GameObject::DestroyModelBinding; its seven callers make a plain member
  call (Terrain2ShutDownObject moves 82.1 -> 81.7 by alignment only).
- GlobalOverlaySpriteSettings (globaloverlaymanager.h) names the 21 words
  AllocateSprite copies; InitializeControllerSceneObject fills one
  (25.4 -> 23.3). Retail builds it with constructors: the clip corners
  through the shared empty constructor 0x00409190 and the texture handle
  through 0x0040b840. Matching that needs new byte-identical trivial
  bodies, which the rules forbid, so it stays here. RaceHud's own
  RaceHudSpriteParameters could become this type.
- ModelReadModel 21.2 -> 23.0: the renderer's table is read
  again at every call, the vertex/index buffers are used through their
  tables, the index read is RendererIndexBuffer::ReadIndices (0x004be020,
  new, exact) and the material record is made fresh per material (the
  bug below).

### Behaviour differences found in round 17 (need an in-game check)

- **Model materials in older files** (ModelReadModel,
  0x004a8140): retail starts every material record with no mode, name or
  callback (the stores of the record's constructor) before filling it.
  The draft used one record for all materials and never set its name or
  callback for files older than MDL2 (packed colours only), so
  AcquireAuxiliaryResource compared, copied (strcpy) and looked up stack
  garbage as the material's name. Fixed. Check: models in MDL1/LDL1 files
  (if the game ships any) get the right materials and no crash.
- Not changed, edge cases noted: BuildTerrainGeometry (0x004eb9d0) skips a
  tile whose clamped patch has no vertices; retail has no such test and
  would add the negative count. Retail's shadow height offset (0.01) is a
  variable set inside the tile loop, so with every tile skipped the
  returned centre uses an unset value; the draft always adds 0.01.

Checked and equivalent: BuildTerrainGeometry's tile range, clamps, index
patterns for both diagonals and centre point; UpdateRaceHudArrow's call
differences (one extra position read in retail, no behaviour change);
callscan2.py's other count differences sampled (loops, tail calls).

### Parallel regression test on the base

tests/test_parallel_regression.py fails on the round 16 base as well, and
not always the same test: three runs gave test_queue_and_overall_deadline
('not-run' instead of 'aborted'), the same again, and
test_stuck_frozen_crashing_and_normal_copies (picture 'unknown' instead of
'yes'). The output showed the monitors changing during the run (another
program going full screen), so the capture and timing tests depend on the
desktop. Not touched.

### Results

2222 -> **2225 exact** (2251 implemented, 26 near; compare.py exit 0, no
exact function lost; 3 promoted: LoadCharacterFaceTextures,
LoadMouseCursorTextures, RendererIndexBuffer::ReadIndices). Byte-identical
176.1 KB (16.7%) -> **178.7 KB (17.0%)**. 12 drafts up, 3 down
(LoadTextBoxTextures, inline budget; InitializeControllerSceneObject and
Terrain2ShutDownObject, above; the Berg/Mech ChooseTarget pair swaps as before).
portable_check: clang-cl 548/551, avr32 176/551, 0 game-code failures.

### What is left after round 17

- The inline budget: find what makes retail stop earlier in
  LoadTextBoxTextures, the menu wheel, the builder and the race HUD (then
  SetFullRegion can be inline as well).
- Drafts that loop over tables where retail writes the calls out
  (callscan2.py lists helpers retail calls more often than the draft):
  CreditsInitText (CreditsLine::Create 116 calls in retail, 20 in the
  draft), MenuManager::BuildMenuManagerAction (InitializeTextByIndex 181 /
  87), RaceHud::ShowRaceHudDisplay, BodypartManagerInitialiseObject.
- BuildTerrainGeometry (11.4): retail is a different shape (points
  transformed and bounded in one loop, offsets subtracted once); behaviour
  matches except the edge cases above. ModelReadModel: retail's
  RendererVertexDataView has a constructor and a destructor (frees its data
  when a word at +0x1c is set); the corners need the budget.
- From round 16: UpdateRaceHudArrow, DisplayRenderer::SelectLights,
  IntersectTerrainTriangle, DoRenderSample's asm copies, the wheel templates.

## Round 18: the inline budget measured, strings, terrain and model drafts

Branch `worktree-agent-ac8da20593be4db63`, based on round 17 (7ef409f9),
rebased onto work/thiscall-windows be074647 (the round 17 merge and the
startup movie fix; the only overlap was the parallel regression runner's
example option, now `/nomovies` and `/nomusic` together).
Baseline 2225 exact, byte-identical 178.7 KB (17.0%). Avoid-list as round
17. Scratch scripts in the session scratchpad `r18/`: round 17's (paths
updated) plus `ib3.py`..`ib11.py` (inline budget experiments), `strdiff.py`
(string literals one side references and the other does not, per draft),
`underscore.py` and `nearstr.py` (source strings retail has only in a
slightly different spelling), `fltall.py` (float constants one side uses
only), `addaddr.py ADDR...` (map retail strings that occur once),
`share.py`, `da.sh ADDR` (retail disassembly).

### What controls VC6's inline budget

Measured with generated callers (scratch `ib3.py`, `ib5.py`, `ib8.py`)
compiled by the project's VC6 with /O2 /Ob1:

- The budget is per calling function; other functions in the file, their
  order and where the inline function is defined do not change it.
- A caller may grow by an amount proportional to its own size before
  inlining (about 3/8 of a 7-argument helper call per call site), with a
  floor: 64 calls of a 4-store helper -> 24 expanded, 128 -> 48, but any
  caller with up to about 20 calls still gets 8. Extra code in the caller
  raises the budget (64 calls plus 160 unrelated calls -> 41 expanded).
- The callee's size counts: the same caller expands 8 copies of the
  4-store region helper, 7 when the helper first computes the four values
  into locals, 13 of the 2-argument full-region helper. Inline calls left
  in the caller (an accessor, a record setter) count as caller size and
  so raise the budget.
- `__forceinline` ignores the budget completely (always expanded); its
  body's own inline calls still spend the caller's budget (round 17's
  "force-inlined wrapper" result).
- /O1 and /Os turn this inlining off entirely; /Ob2, /Ox and /Ot behave
  as /O2. `#pragma inline_depth` (2 or 255) and `#pragma inline_recursion`
  change nothing.
- VC6 emits the out-of-line copy of an inline member right after the first
  function that calls it out of line. That is why retail's copies sit where
  they do: SetPixelTextureRegion (0x00434d90) and SetFullTextureRegion
  (0x00434e00) after LoadTextBoxTextures, ControllerEventRecord::SetFullRegion
  (0x00434b00) after OverlayTextureManagerLoadHUDTextures, FUN_004f88c0 (Vector3::AddScaled)
  after IntersectTerrainTriangle, FUN_004bf680 (a light record's
  SetEnabled) after SelectLights. An address right after a large draft is
  a hint that the draft calls an inline helper there.

So retail's smaller counts mean retail's helper bodies were larger, or its
callers smaller, in VC6's internal measure. Replicas of the five loaders
from the real sources (scratch `ib8.py`) reproduce our build's counts
exactly. Retail's counts (HUD 7 of 9, NPC portraits 38 of 51, menu wheel
17 of 19 full regions, builder 14 full-region calls, race HUD 5 record
calls) were not all reproduced by any combination tried: region-helper
bodies (direct, via locals, via a record setter, reference/pointer
forms), full-region forms, record-level setters and texture-loading
wrappers. One finding points at the original shape: only when every
`CreateTextureResource(path, 0, -1, 1, 1)` goes through a small inline
"load texture" wrapper does the menu wheel stop at 17 of 19 as retail
does (with it: race HUD, wheel exact; HUD 8, NPC 37, builder 15 calls).
The helper with the values computed into locals first gives the HUD
loader 100% and the builder +5, but the NPC loader drops from exact to 71
(not kept).

### Header changes move LoadCharacterFaceTextures

LoadCharacterFaceTextures (0x00434ed0, in the very large
secondarymanagerlifecycle.cpp) is exact only for the current contents of
its translation unit: naming fields in terrain.h, renaming one member of
RendererVertexDataView, or adding one member declaration to
RendererLightRecord in renderer.h each made VC6 swap ECX and EDX for its
float constants (97.7 or 98.0), even though the function uses none of
them. Some edits leave it alone (one new member, a forward declaration of
an existing class). Check it after any header change; this round kept the
new names in the .cpp files that use them (TerrainPlacement in
rendererterrain.cpp, ModelVertexData in modelresourceparser.cpp) and
dropped the SelectLights change (31.6 with a light-record member, but it
needs renderer.h).

### Changes

- **BuildTerrainGeometry** 11.4 -> 32.3, rewritten in retail's shape: one
  loop transforms the input points (frame source and orientation when the
  terrain follows one, then its origin) and bounds them, the tile grid
  offset is subtracted once, tiles come from Terrain::GetGridTile, the
  vertex buffer is used through its table (count, stride, position,
  cursor) and the indices are written cell by cell. Terrain::m_frameSource
  (0x54) and m_followsFrame (0x174) are named in terrain.h, the rest of
  0x178..0x1bb is TerrainPlacement in rendererterrain.cpp (see above).
  The raw-offset helpers it used are gone.
- **ModelReadModel** 23.0 -> 31.6: the primitive's vertex data
  is a local type with retail's constructor (count and data cleared) and
  destructor (frees the data while it owns it, retail's check at the end
  of the primitive loop); the renderer-table accessor and the two
  index-count switches were plain functions in an unnamed namespace, which
  /Ob1 never inlines (retail has them in line); the box corners go through
  one temporary and Vector3::SetValues.
- **IntersectTerrainTriangle** 19.4 -> 76.2: the first two edge tests are
  an in-line helper, the third uses Vector3::Dot calls (budget), swaps
  exchange the floats' bits with three XORs (`SwapFloats`, portable
  branch a plain swap) and the hit point moves with Vector3::AddScaled,
  new in vector3.h with a STUB marker for retail's out-of-line copy
  0x004f88c0 (our build inlines every use, so it has no symbol yet).
- **UpdateRaceHudArrow** 25.7 -> 26.3: hides and shows the arrow through
  retail's helper shape. Reading m_arrow at each use as retail does made
  it worse (23.3).
- **Strings** (strdiff/underscore/nearstr scans, below): 15 strings mapped
  in reccmp/strings.csv; ApplySavedAudioQuality exact, CreateNativeWindow
  99.0 (only the trailing padding nop differs; size recorded).
- **Calls retail makes** (callscan): GameController::Update sets each
  credits line's visibility through GlobalOverlayRecord::
  SetSelectionGridTextVisible (51.0 -> 60.7); MenuManager::ClearDisplay
  resets the option labels through HighlightMenuOption and calls
  ApplySavedAudioLevels with the secondary manager in ECX (54.7 -> 100,
  promoted).
- **EDX left alone**: the effects manager's call to the empty
  SecondaryFxManagerDraw and the pause controller's input poll passed
  NULL in EDX: EffectsManager::Initialize/Remove and GlobalPauseController
  ::EnterPause/LeavePause exact (three promoted).

### Behaviour differences found in round 18 (need an in-game check)

- **Command-line switches** (StartControllerMusic, ApplySavedAudioQuality,
  GameController::Initialize, CreateNativeWindow): retail tests
  `/nomusic`, `/nosfx`, `/overdraw`, `/windowx` and `/windowy`; the drafts
  tested `_nomusic`, `_nosfx`, `_overdraw`, `windowx`, `windowy`. Check:
  `/nomusic` and `/nosfx` silence music and effects. The parallel
  regression runner's example option is now `/nomusic` (tool help, test,
  fork notes).
- **Per-folder texture settings** (ReadBitmapInfoSettings): retail looks
  for `ALL FILES.BIF` next to a texture without its own .BIF; the draft
  used `ALL_FILES.BIF`. The shipped game has no .BIF files, so this only
  matters for mods.
- **HUD manager name** (GameController's HUD template): retail names the
  object `HUD Manager`, the draft `HUD_Manager` (matters if anything finds
  it by name).
- Text only: the TGA loader's error messages and heap labels, the "Finish
  Rendering" profile range, the skeleton and scList32 heap labels.
- **BuildTerrainGeometry now follows retail** in two edge cases that the
  draft handled differently (recorded in round 17, kept as retail's quirks
  in the comment): a tile whose clamped sample range is empty is not
  skipped (negative vertex count added), and the 0.01 height offset is set
  per tile, so with every tile hidden the centre point reads an unset
  value. Check: shadows on terrain edges and on hidden tiles.

Checked and equivalent: the other strdiff entries (loop bounds at the next
global, tables, sprintf of "Text Box %d"), MenuNavigationState::Update's
pointer helper (0x004240e0, same arithmetic; not changed: it is in the
NPC loader's file), MenuCarPreviewSelector::HandleInput's in-line copy of
SelectChoice, the float-constant scan (fltall.py: folded expressions such
as 1/0.2, 2*pi, 180/pi, 0.85*12000).

### Tried and left

- Converting further `(object, NULL, ...)` slot calls to DecompThiscall
  (CanStopStereoAudioBuffer, GetGameObjectViewDepth, the three network
  sends, GetButtonValue, CreateVertexBuffers, RemoveCharacterCollision
  Particle, ShouldUseHighResolutionTextures, two battle/controller polls):
  every one got worse (network sends 97.4 -> 51.4). CanStopStereoAudio
  Buffer through DecompThiscallTable becomes an "effective match" but its
  COM call then uses EAX instead of ECX (97.9 -> 91.3).
- SelectLights with a RendererLightRecord::SetEnabled inline member: 29.1
  -> 31.6, but it needs renderer.h (NPC loader, above).

### Results

2225 -> **2231 exact** (2256 implemented, 25 near; compare.py exit 0, no
exact function lost; promoted ApplySavedAudioQuality, MenuManager::
ClearDisplay, EffectsManager::Initialize, GlobalPauseController::
EnterPause and LeavePause; EffectsManager::Remove was a reviewed near
match). Byte-identical 178.7 KB (17.0%) -> **180.0 KB (17.1%)**
(measured against a build of be074647). 17 drafts up, 3 down
(SplinePath::MakeModel 50.3 -> 49.4 after the vector3.h addition,
BitmapImage::LoadFile 17.5 -> 16.9 after its strings were mapped, and the
Berg/Mech ChooseTarget pair swapping as before). Datacmp unchanged (216 issues on this base). portable_check:
clang-cl 548/551, avr32 176/551, 0 game-code failures. Unit tests: 72 of
73; the failure is test_parallel_regression's desktop-dependent
test_stuck_frozen_crashing_and_normal_copies (as in round 17).

### What is left after round 18

- The inline budget: retail's exact counts in the five texture loaders
  (the texture-loading wrapper is the best lead); the NPC loader's
  register luck limits experiments in its file.
- Over a hundred drafts still pass NULL in EDX to a bridge or slot (scratch
  `xoredx.txt` lists the 90%+ ones), but the conversion only helps where
  retail really calls a member; check each with a build.
- SelectLights (light record member, blocked by renderer.h),
  UpdateRaceHudArrow (stack layout), BuildTerrainGeometry (x87
  scheduling, the height read as a signed word: retail `fild word`),
  ModelReadModel (retail's Vector3::SetValues is an inline
  member: the first corner in place, seven calls).
- From round 17: tables retail writes out (CreditsInitText,
  BuildMenuManagerAction, ShowRaceHudDisplay, BodypartManagerInitialiseObject:
  keep readable), DoRenderSample's asm copies, the wheel templates.

## Round 19: string scans everywhere, EDX conversions, call-scan behaviour fixes

Branch `worktree-agent-aab3ddb1f588503c0`, based on round 18 (ca9f5702;
work/thiscall-windows 45a0eaf0 is the same tree). Baseline 2231 exact,
byte-identical 180.0 KB (17.1%). Avoid-list as round 18. Scratch scripts in
the session scratchpad `r19/`: round 18's plus `strchk.py` (every source
literal, C escapes decoded, adjacent literals joined, that retail's exe lacks
NUL-terminated, with the nearest retail string), `exegrep.py WORD...` (retail
ASCII and UTF-16 strings containing WORD), `edxscan.py` (drafts whose build
has more `xor edx, edx` before a call than retail), `edxconv.py` /
`slotconv.py` (convert direct / slot calls with a NULL second argument to
DecompThiscallFunction / DecompThiscall in the listed drafts, logging each
edit), `fixslot.py` and `undo.py` (turn a conversion into its Void form or
undo it from the build's error lines), `cfdiff.py` (clang-format only the
changed lines).

### String scans over all sources and drafts

strdiff.py (all 543 drafts), underscore.py, nearstr.py and the new
strchk.py. Every literal not in retail is a fork option or log message
(`/demo`, `/race`, `/bonus`, `/battle`, `/credits`, `/devmode`, `/profiler`,
`/allowmultiple`, `/autodrive`, `/renderinactive`, `/generateocclusion`,
`/editorview`, `/network`, `/nomovies`), a comment in a header, a
DirectShow/DirectPlay wide string (retail has them as UTF-16) or a FourCC.
No new misspelled switch, file or object name. The strdiff entries were
checked: string tables read through pointers, loop bounds, duplicated
retail strings, messages retail passes per case. Two small fixes:
FileManager::Initialize loads the file list in storage modes 2 and 3 as
retail's switch does (mode 1, the developers' archive builder, is not
recovered; GetFileStorageMode always returns 3), and the network packet
heap label is passed directly.

### EDX conversions (measured, kept only where a build improved)

- Hand-picked batch (17 calls): 6 kept; SetNetworkRacerState and
  InputDeviceService::Shutdown exact.
- Direct calls, all drafts (edxconv.py, 113 calls in 60 drafts): almost
  everything got worse (constructors through ConstructFoyerModelRenderObject
  or ConstructCarDisplayModelObject -20 to -30, bonus game constructors
  -10); 3 drafts kept (+0.3..+2.0).
- Slot calls, all drafts (slotconv.py, 463 calls): 47 drafts kept (each
  +0.3 or more), e.g. CarDisplayNameObject::TranslateBrick 51.5 -> 92.1,
  WaterSheet::BuildVertices 29.8 -> 40.9, ControllerLoadingProgress::
  UpdateControllerSelectionProgress 76.4 -> 86.8, InputControllerManager::
  PollInput 48.8 -> 59.4; exact and promoted: DisplayRenderer::Shutdown,
  UpdateAnimatedResources, SelectResourceCacheAnimationFraction.
- Rule of thumb: slot calls through a dispatch table usually gain, direct
  calls to `__fastcall` constructors and helpers usually lose.

### LoadCharacterFaceTextures in its own file

The loader (and its atlas-mask helper, 0x00434e70) moved from
secondarymanagerlifecycle.cpp to frontend/resources/controllernpcportraits.cpp.
In a file of its own it was the same code with ECX/EDX swapped (97.7);
including gamecontroller.h (not needed by the code) brings back retail's
choice, exact. Edits to secondarymanagerlifecycle.cpp or renderer.h no
longer move it (checked with both). This unblocked:

- **SelectLights** with RendererLightRecord::SetEnabled (retail's inline
  helper, STUB marker at its out-of-line copy 0x004bf680): 29.1 -> 31.6.

### Vector3::Set and SetValues

Retail's SetValues (0x00404100) is an inline member: retail calls the copy
only from LegoBrickUtilsCreateALegoBrick (2), ModelReadModel (7, the
first corner in place), SetCollisionProxyBeam (8) and the
g_characterPartPresets initializer (57); every other caller expands it.
Making it inline in our build expanded it everywhere (no symbol left for
the FUNCTION marker; the presets initializer lost its exact match). So
vector3.h now has `Vector3::Set` (the same body, in line) for the callers
where retail expands it, and SetValues stays out of line for the callers
where retail calls it: CollisionResource::SetBox 8.3 -> 22.0, the terrain
CollisionResource constructor 6.1 -> 24.4, ConstructSecondaryRenderOwner
38.1 -> 47.6, the three material callbacks +5..+9, ModelReadModel
31.6 -> 33.9. (Callers in avoid-listed foyer/script files not changed.)

### Behaviour differences found in round 19 (need an in-game check)

Found by callscan2.py (calls retail makes that a draft never makes) and a
read-only review of 44 such drafts against retail; 39 were equivalent
(helpers written in place).

- **Controls menu** (MenuInputBindingWidget::HandleInput, 0x00415ae0):
  after a key was rebound, the draft wrote its name two rows further down
  (past the row array for the last two actions) and left the rebound row
  blank; it accepted keys that have no name (retail keeps waiting); the
  device list did not leave out a keyboard the other player already uses,
  so with two players the wrong device could be picked; "reset to
  defaults" set one gamepad binding to button 8 (now calls
  GameController::InitializeControllerBindingProfile as retail). Check:
  rebind keys for both players, pick devices, reset to defaults.
- **Nested text boxes** (NestedTextBoxManagerUpdate, 0x00437ac0): once a box
  had more lines than slots, older lines jumped off the top instead of
  scrolling up one line (SetPosition for retail's Translate), and the
  typewriter effect was slower by the line's length. Check: long NPC help
  texts in nested boxes.
- **Debug fly camera** (FlySecondaryRenderOwner, 0x004bade0): the second
  stick axis turns the pitch (the draft used the first axis for both).
- **Screenshots** (CaptureScreenshot, 0x004bb210): the file number starts at
  0 (the draft started at the title-bar height in windowed mode, about
  Photo020).
- **Special draw packet effect** (ApplySpecialDrawPacketEffect, 0x004de990):
  returns when either slot's stage is 15 ("none"), as retail; only on
  hardware without DOT3 (animated texture-coordinate effect).
- **Terrain stream heights** (BuildTerrainGridStream, 0x004eb530): heights
  are read as signed 16-bit as retail (the draft read them unsigned, so a
  height below 0 became about 65000). Check: terrain below height 0, if any.
- Not changed: TextBoxShutDownObject also releases the speaker's
  voice resource and clears the active flag (through
  ClearTextBoxManagerResources); retail's Remove does neither.
  DisplayRenderer::Initialize's adapter-index test is unsigned (retail
  signed: only differs for a `/device` below -1). DrawRendererPacket stores
  the draw results in a global retail leaves alone (rewritten before read).

### Results

2231 -> **2236 exact** (2261 implemented, 25 near; compare.py exit 0; no
exact function lost; promoted SetNetworkRacerState, InputDeviceService::
Shutdown, DisplayRenderer::Shutdown, UpdateAnimatedResources,
SelectResourceCacheAnimationFraction). Byte-identical 180.0 KB (17.1%) ->
**180.6 KB (17.1%)**. 68 drafts up, 4 down: CaptureScreenshot 46.5 -> 45.6
and ApplySpecialDrawPacketEffect 26.5 -> 26.4 (behaviour fixes),
FileManager::Initialize 9.2 -> 9.1 (mode fix), MechAIObject::ChooseTarget
(the known Berg/Mech pair swap). portable_check: clang-cl 549/552, avr32
176/552, 0 game-code failures.

### What is left after round 19

- More slot conversions: re-run edxscan.py after other changes; drafts in
  avoid-listed files were not converted.
- SetValues: the inline budget itself is still unexplained (round 18); the
  source now names the outcome per caller.
- callscan2.py entries in avoid-listed files (foyer, scene scripts) were
  not reviewed.
- From round 18: UpdateRaceHudArrow (stack layout), BuildTerrainGeometry
  (x87 order), the texture loaders' inline budget, tables retail writes out.

## Round 20: semantic scan (fields, constants, conditions), behaviour fixes

Branch `worktree-agent-ad187ea23d8c8a010`, based on round 19 (734de51c,
rebased onto work/thiscall-windows 29132dbe: no source change). Baseline
2236 exact, byte-identical 180.6 KB (17.1%). Avoid-list as round 18.
Scratch scripts in the session scratchpad `r20/` (round 19's plus):

- `semscan.py`: per draft, retail against ours. ALIGN: difflib on
  normalised mnemonics and operand kinds; inside matching runs it reports
  branch conditions whose signedness differs (jl vs jb), movsx/movzx,
  field displacements and immediates that differ and whose value the other
  side never uses at all, and access-size differences on fields/globals.
  ARGS: constants pushed for a call (tracked through `mov reg, imm` /
  `xor reg, reg`), matched with "?" as a wildcard, only for targets both
  sides call. WRITE: field offsets (0x10..0x100000) written by one side
  and never touched by the other, after removing a constant base shift
  (sub-objects). CMPS: compared constants (loop bounds, enum values) one
  side never uses, ignoring off-by-one bounds. Avoid-listed files skipped.
- `hs.py`: drops same-signedness branch swaps and splits the output into
  review slices; `dis2.py ADDR`: retail and rebuilt listings with names,
  from a frozen copy of the build (`r20/frozen`), so reviewers are not
  disturbed by rebuilds.

Volume: 685 drafts with hints (3841 lines) after the filters. Two read-only
reviewers triaged all of them from the hints and opened 81; I checked 14
myself. About 95% is noise: scheduling, other base registers, helpers
retail inlines, two flag `or`s merged, staged pushes, the same constant
rewritten (`x + 0x2000 - 0x5622` vs `x - 0x3622`), dead code of an inlined
flag setter (`or 0x2000000` after setting flag 8), switch trees. The
useful kinds were D3D constants (args/imm), wrong array fields (imm on
`add reg, offset`) and transposed tables (args).

### Behaviour differences fixed in round 20 (need an in-game check)

- **DisplayRenderer::DrawLitTriangles** (0x004e03d0, was
  DrawUnlitTriangles, dispatch slot +0x13c): retail sets
  D3DRS_COLORVERTEX (141) to 0, the draft set D3DRS_LIGHTING (137) to 0.
  The triangles carry normals and a white material, so retail draws them
  lit. Check: whatever uses the slot (debug visualisation shapes) is lit.
- **DisplayRenderer::ResetTextureStages** (0x004ae010): mip filter LINEAR
  (2), the draft ANISOTROPIC (3, not a valid mip filter). Check: mipmapped
  textures blend between levels, no driver warnings.
- **RendererTextureStageManager::BuildDefaultStagePlan** (0x004e2850): the
  profile 0x205 tables and the 0x241 fallback tables (rows 4-10 of the
  primary, all of the secondary and tertiary) had their columns transposed
  ({1, stage, value, state} instead of {1, state, value, stage}); retail's
  tables rebuilt from its initialiser stores (reviewer script) now match
  every row. The texture-transform link goes to the first record with
  value 1 (0x201, 0x205, 0x241 shared path), and 0x201 returns 1 without
  applying the plan, as retail. Score 9.1 -> 8.9 (shape only).
- **RendererTextureStageManager::BuildProfileStagePlan** (0x004e4fd0):
  profile 0x205 rows 13-14 are stage 2 COLOROP/ALPHAOP DISABLE (the draft
  disabled stage 1's colour op and set stage 2 COLORARG1); links on
  records[0] (0x205) and records[1] (0x201). Check for these three:
  chrome / environment-mapped materials and the multitexture fallback on a
  card without shared-memory multitexturing.
- **ControllerRecordingService::PollRequestedInput** (0x004f47c0): looks
  for the requested frame in the received input values (+0x48), the draft
  in our own sent frame numbers (+0x148). Network or recorded-input play.
- **CreateNativeWindowEx** (0x004b4800): ShowWindow SW_SHOWNORMAL (retail
  1), the draft SW_SHOW. Check: windowed start from a minimised shortcut.
- **RunDigitalMusicWorker** (0x004f1340): MsgWaitForMultipleObjects wakes
  on QS_ALLEVENTS (0xbf), the draft QS_ALLINPUT. No visible effect.
- **LoadAnimation** (0x004c00c0) starts its backslash scan at strlen - 1,
  **BuildMipSidecar** (0x004da5e0) its `.NOMIP` dot scan at the end and
  stops at index 0 (the draft could write one byte before the buffer for
  a name without a dot).
- **TextBoxShutDownObject** (0x00437a50), round 19's "seen": retail
  releases only the overlay records and sprites and calls
  GameObject::Remove; the draft also released the speaker's voice and
  cleared the active speaker (+0x58). Now a shared inline
  ReleaseTextBoxOverlays; 19.0 -> 39.4. Check: close a nested NPC help box
  while it speaks.

Checked, not changed: `/device` below -1 (round 19): retail compares the
requested adapter signed (`cmp edx, ecx; jge` at 0x004ac409), so
`/device -5` indexes before the adapter array (out of bounds read); the
draft's unsigned test falls back to the default adapter. Kept the safe
form. InitializeCollisionServices allocates 4 bytes where retail asks for
8; none of the object's eight methods (table 0x535fa0) touches this+4.
ProjectSecondaryWheelIcon's double constants equal retail's floats.

### Results

**2236 exact** (unchanged; compare.py exit 0, no exact function lost).
Byte-identical 180.6 KB (17.1%, unchanged). 7 drafts up, 1 down
(BuildDefaultStagePlan, behaviour fix). portable_check: avr32 176/552,
clang-cl clean (the 3 DirectShow units stop in SDK headers only), 0
game-code failures. Unit tests pass (test_parallel_regression's desktop
capture test failed once, passed on a rerun; it depends on window focus).

### What is left after round 20

- semscan.py hints in avoid-listed files (foyer, scene scripts, dialogue,
  storysession, controllerstartupscene) were not reviewed; run with
  `--all-files` once those files are free.
- Not re-run: edxscan.py slot conversions (none of the round-19 candidate
  drafts changed this round).
- UpdateRaceHudArrow (26.3: retail reloads `m_arrow`, +0x58 and globals at
  every use, 46 vs 22 global loads) and BuildTerrainGeometry (32.3, a
  different loop shape) are untouched; both are shape-only.

## Round 21: semantic scan extended (constants, globals, thresholds), in-game checks

Branch `worktree-agent-a7005c4f864e33423`, based on work/thiscall-windows
6b4fb226, rebased onto 6f0317bc (Controls column fix, /savedir). Baseline
2236 exact. Avoid-list as round 18 plus everything work/thiscall-windows
changed after the base (menuinputbindings.cpp/.h, forktesthooks.cpp). Scratch
scripts in the session scratchpad `r21/`:

- `semscan.py` (round 20's, extended). New hint kinds: **const** (an aligned
  pair of instructions reads .rdata constants with different values, and
  each value is absent from the other side's whole function: catches wrong
  float constants, e.g. a clamp to -1 where retail clamps to 0); **arith**
  (sar/shr, idiv/div, mul/imul swapped in aligned code); **fcmp** (the
  `test ah, mask` after an x87 compare differs); **obo** (a threshold
  `x < T`, normalised from cmp + jl/jle/jb/jbe..., that one side has and the
  other has only as T +- 1); **VOTE** (`--vote`: every aligned pair of
  global addresses across all drafts votes on which of our globals is
  retail's; a draft pairing that disagrees in both directions may use the
  wrong global). Import calls are now named, so ARGS compares constants per
  Win32/D3D import (no differences found). The rebuilt side is cut at its
  last `ret` (round 20 decoded padding after it: "write +0x41" noise).
- `newhits.py OLD NEW` (hints not seen in an earlier run), `ctx.py
  RET>OURS` (both listings around an aligned pair), `cmpctx.py ADDR V,...`
  (every `cmp x, V` on both sides), `clipcmp.py` (old and new terrain clip
  on random segments).

Volume and noise: rerun of round 20's kinds: 48 new lines, all decoded
padding or round-20 changes. const 128 lines before the value filter, 41
after, 1 real (SetListenerGains); the rest is folding (`x * 0.5 * 1.1` vs
`x * 0.55`, `0.0125 * 65536` vs `819.2`), reordered operands and abs via
branch. arith 17 (colour channels `>> 8` and mip averages: equivalent; one
signed shift fixed). fcmp 47: operand swaps, `== 0` written as two tests.
obo 27: loop/switch shapes, `> 0 && < 6` vs `>= 1 && <= 5`; it found the
Controls device list (below). VOTE 87: mostly float constants paired across
reordered code; one real (g_viewWindow).

### Behaviour differences fixed in round 21

- **ClipTerrainGridSegment / ClipTerrainGridBoundary** (0x004f8ab0,
  0x004f8c40, the clip in front of TraverseTerrainGridRay, used by the
  collision segment query, the terrain collision query and occlusion):
  rebuilt from retail. A (nearly) zero-length segment is kept only when its
  start lies inside the map; the draft accepted it anywhere, so the walker
  tested a cell outside the grid (an out-of-bounds tile read). The boundary
  now takes start and delta and rejects as retail (start > size for a
  positive delta, start < 0 for a negative one). clipcmp.py on 20000 random
  segments of each kind: inside the map and crossing its edge 0.0% differ,
  zero-length outside the map 100% (draft accepted, retail rejects). Scores
  33.2 -> 95.0 and 22.6 -> 82.1 (stack slots and branch layout only).
- **AudioService::SetListenerGains** (0x004b0ce0, dispatch +0x80): both
  gains clamped to 0..1 (0x52f2f0 is 0.0); the draft clamped to -1..1, so a
  negative gain reached the listener. 48.8 -> 68.2. No recovered caller.
- **DisplayRenderer::Initialize** (0x004ac130): hDeviceWindow and the three
  CreateDevice focus windows are `g_viewWindow` (0x0067a4a4), as retail; the
  draft used `g_mainWindow`. They are the same window except in development
  mode, where the view is the editor's static child window. 39.5 -> 37.8.
- **LocalizedStringTable::SelectLanguage**: the offset halving is a signed
  shift (retail `sar`); same result for valid string files.

Found, not changed (file changed on work/thiscall-windows after the base):
**MenuInputBindingWidget::RefreshRows** (0x00416210) builds the device list
from retail's loop: joystick 1 and joystick 2 (string 0xe4 with the numbers
1, 2), each left out when the other player's binding (+0x104) already uses
that joystick, then the keyboard (0xe5, number -1); the selection is the
entry matching the binding (mode 3 = joystick, index +0x58; mode 1 =
keyboard). The draft always lists all three, while HandleInput (round 19)
maps the selection through the filtered list, so with player 1 on joystick
1 the second player's list and selection disagree. Also mode 3 is a
joystick, not a keyboard: round 19's comment in HandleInput says keyboard.
Patch: scratchpad `r21/refreshrows-devicelist.patch` (21.8 -> 22.9). In
game (Options > Controls > Player 2 with player 1 on the keyboard) the list
shows KEYBOARD, JOYSTICK 1, JOYSTICK 2 as before; the filtered case needs a
saved joystick binding for player 1.

### Found in game, not changed (avoid-listed file)

- **The idle attract demo crashes on a PC that has been up for more than
  24.8 days.** ControllerStartupScene's constructor (0x00406ab0) picks the
  first demo as `timeGetTime() % 5` with a signed `cdq; idiv` (retail does
  the same; slot +8 of the clock is timeGetTime). Past 2^31 ms of uptime the
  value is negative, the index is -4..0, and AdvanceControllerAttractMode
  reads g_controllerAttractScenes before the table: a garbage world, then a
  NULL car record (access violation in AssignSecondarySessionPlayers'
  copy) or a car count of 0 (`i % carCount` in
  ChooseSecondarySessionCharacters: exception 0xc0000094). On this PC
  (timeGetTime 2383809735, 27.6 days) four of four idle runs of the base
  build crashed at about 48 s on the main menu (two of each kind), and the
  same with this branch's build; `/devmode` crashes the same way a few
  seconds in (it reaches the attract path sooner). `/demo N` sets the index
  and is not affected (the regression's five demos pass). Retail has the
  bug too (index 0 works, so one start in five survives). A fork fix would
  take the modulo unsigned; controllerstartupscene.cpp is the tester's
  file.
- race-4-track-4 crashed once at 3 s with 0xc0000094 in the first
  regression run (no stack: the copy exited before the debugger named it);
  four reruns of that case passed. Possibly another signed clock modulo.

### In-game checks (this branch's build)

- Parallel regression (`--exe` a copy of this build): 28 of 29 in the first
  run (race-4-track-4: the crash above), all races and demos otherwise ok
  with changing pictures; the four reruns of race-4-track-4 passed, and a
  second full run of the same build passed 29 of 29 (8.9 min).
  Documents\Games\LEGO Racers 2 unchanged (md5 of all three files).
- Options > Controls > Player 2 (key script, pictures in the scratchpad
  `r21/runs/r21p2-*.png`): the device row cycles KEYBOARD -> JOYSTICK 1 ->
  JOYSTICK 2 -> KEYBOARD (this was with the RefreshRows patch above).
- No in-game way to see the g_viewWindow change: it only differs in
  `/devmode`, which crashes first (above).

### Results

**2236 exact** (unchanged; compare.py exit 0, no exact function lost; the
menuinputbindings and Berg/Mech score moves come from the base). 3 drafts
up (ClipTerrainGridSegment 33.2 -> 95.0, ClipTerrainGridBoundary 22.6 ->
82.1, SetListenerGains 48.8 -> 68.2), 1 down (DisplayRenderer::Initialize
39.5 -> 37.8, behaviour fix). portable_check: clang-cl 550/553 (DirectShow
SDK headers only), avr32 176/553, 0 game-code failures. Unit tests pass
(the desktop capture test failed once, passed on a rerun).

### What is left after round 21

- Apply `r21/refreshrows-devicelist.patch` (Controls device list) and the
  unsigned attract-demo modulo once their files are free.
- race-4-track-4's one-off 0xc0000094 at 3 s: not reproduced.
- semscan's new kinds over avoid-listed files (`--all-files`).

## Round 22: new scan angles (slots, bounds, returns, layouts, copies)

Branch `worktree-agent-ace7663d48c87f144`, based on work/thiscall-windows
6f0317bc, rebased onto 69b9ebf3 (round 21) and f4f4bf92 (music_to_wav,
attract-demo and Controls fixes). Baseline 2236 exact. Avoid-list as round
21 plus round 21's four files (audioservice, gameobjectterrainray,
localizedstringloading, rendererinitialize). Scratch scripts in the session
scratchpad `r22/` (round 21's `semscan.py`, `dis2.py`, `ctx.py` plus):

- `scan22.py --kinds K`: one draft at a time, retail against ours.
  **slot**: dispatch slots (`call [reg+d]`, also `mov reg, [r+d]; call reg`)
  one side calls and the other never does (ours' `call [eax]` from
  DecompThiscall counts as a wildcard). **sseq**: the ordered list of slot
  calls diffed; a replaced run that is not a permutation is a slot misuse.
  **aslot**: slot calls of aligned code with different offsets (mostly
  reordered getters). **bound**: aligned `jl`/`jle` (`jb`/`jbe`...) after an
  aligned compare (count vs count-1). **loopn**: count-down loop counters
  (`mov r, N ... dec r; jne`) one side has as N and the other as N +- 1.
  **ret**: per call target, whether eax/st0 is used after the call.
  **layout**: a field offset whose access sizes are disjoint between the two
  sides (only real size differences matter: float copies through integer
  registers are noise). **ctor**: offsets a constructor-like draft writes
  in retail and never in ours. **fprec**: the same float constant read as
  float on one side and double on the other; qword stores. **fsub**: aligned
  `fsub`/`fsubr` (`fdiv`/`fdivr`) swaps on the same operands.
- `retconst.py`: constant return values one side returns and the other
  never does. `argorder.py`: the same pushed fields/constants for a call
  target in a different order. `transpose.py` / `transpose2.py`: copy blocks
  (fields to locals, locals or fields to fields) whose relative layout
  differs (transposed matrices). `callctx.py ADDR NAME`, `fieldctx.py ADDR
  DISP`: both listings around calls to NAME / accesses of +DISP.

Volume and noise: slot 141 hits, 68 after the wildcard and EBP-frame fixes,
1 real; sseq 1 (PlayMpegMovie, a rewritten DirectShow function, not a slot
misuse); aslot 37 drafts, all reordered calls; bound 36, 1 real (the rest
`lea eax, [i-1]; cmp eax, 4; jl` against `cmp i, 4; jle` and operand swaps);
loopn 6, all unrolled loops; ret 59, all equivalent (out-parameters read
from the stack instead of the returned pointer, x87 values kept on the
stack, a getter that always returns TRUE); layout 229, only 20 with a real
size difference, none a bug (low halves of dwords); ctor 76, none (fields
set by an inlined member constructor or a later initialiser); fprec 17,
same values stored as double; fsub 1, equivalent; retconst 86, all shape
(`setcc`/`sbb` against constant returns); argorder 1 (staged push);
transpose: the one real case below, nothing else.

### Behaviour differences fixed in round 22

- **DisplayRenderer::ApplySpecialDrawPacketEffect** (0x004de990), dot3
  path: each vertex's colour comes from its **normal** (vertex-buffer slot
  +0x60, GetCurrentNormal), turned into the light's frame; the draft read
  the position (+0x58). The light rotation now calls
  Matrix3::SetMatrixFromTwoVectors((0, 1, 0), direction) as retail does
  (the draft had an in-line quaternion copy of it, same result).
- **ApplySpecialDrawPacketEffect**, texture-animation path (cards without
  dot3): the light direction is turned by the world rotation **as stored**;
  only the dot3 path uses the transposed copy. The draft built the
  transposed matrix once for both, so the animated texture offsets rotated
  the wrong way on any rotated object. The two dot products are summed in
  retail's order (z, y, x: x87 rounding). 26.4 -> 28.4 for both changes.
- **ControllerRecordingService::SendRequestedInput** (0x004f4600): a peer's
  request for a frame is answered only when the frame is at or below the
  newest frame this machine has sent (`if (newest < requested) return`);
  the draft's test was inverted, so it re-sent only frames it had never
  sent (reading recorded input that does not exist yet) and ignored real
  resend requests. Network play only. Score unchanged (23.9).

In-game reach: an instrumented copy of this build (not committed: a log
line in ApplySpecialDrawPacketEffect) ran the 24 tracks and 5 demos for
25 s each, and the Arcade menus, Adventure start, Brick Builder and Battle
key scripts for 60 s each: the function was never called (draw packets
with default flag 8 do not occur there), so neither fix shows on screen in
those cases. The network fix needs two machines.

### Checked, not changed

TakeWheelContact, RemoveAIQuad, RemoveWaterSheet, DrawFoyerModelRenderObject,
CarDisplayLifecycleCopyTargetData, MemoryHeap::Allocate,
InputControllerManager::GetTimingState, RemoveRecordByKey: retail's slot
call and ours' direct call (or call through a register) reach the same
method. DrawGlobalOverlayText skips a glyph when GetGlyphMetrics fails;
ours ignores the result, but GetGlyphMetrics always returns TRUE.
MenuLabelSelector::UpdateBounds keeps the line height on the x87 stack
instead of storing it: same values. ChooseNextAISection's 8/7 counters,
ShowRaceHudDisplay's 6 vs unrolled 5+1, GetRaceHudPlaceStringIndex,
CheckMediaType, AcquireMenuPreviewCharacter, IsSolidPassOverrideActive,
GetCurrentRecordValue: same results.

### Results

**2236 exact** (unchanged; compare.py exit 0, no exact function lost).
ApplySpecialDrawPacketEffect 26.4 -> 28.4, SendRequestedInput 23.9
(unchanged); the other score moves against the old base come from rounds
21 and the attract/Controls merge. portable_check: clang-cl 550/553
(DirectShow SDK headers only), avr32 176/553, 0 game-code failures. Unit
tests pass (109).

Parallel regression (`--exe` a copy of this build): the first run passed
28 of 29; race-0-track-3 ended at 4 s (1 test second, still loading) with
exception 0xc0000094 (integer divide by zero), like round 21's one-off
race-4-track-4. The runner's debugger names only access violations, so a
copy of it that also stops on 0xc0000094 ran race-0-track-3 8 times and
all 24 tracks twice more (56 starts, 4 and 6 at once): none crashed. A
second full run passed 29 of 29 (8.9 min). Documents\Games\LEGO Racers 2
unchanged (md5 of all three files before and after).

### What is left after round 22

- The scans' remaining hits are reviewed; repeating them on new drafts is
  cheap (`scan22.py --kinds slot,sseq,bound`, `transpose.py`), the other
  kinds were all noise this round.
- PlayMpegMovie (0x00499500, 34.9) is a rewrite of retail's DirectShow
  sequence; its interface calls differ in order and number (not reviewed
  call by call).
- The two ApplySpecialDrawPacketEffect paths have no in-game case yet:
  find a model whose material sets default flag 8 to see them.
- The rare 0xc0000094 while a race loads (2 in about 120 starts over
  rounds 21-22, both in the first wave of copies, about 1-3 s in): needs
  the parallel runner's debugger to stop on that exception too (its
  `exception == ACCESS_VIOLATION` test; the runner is the tester's file),
  then the named stack.

## Round 23: the start-up divide by zero, PlayMpegMovie, scans on new drafts

Branch `worktree-agent-ac20a613ceceb5951`, based on work/thiscall-windows
41e4ecb5, rebased onto 69b9b887 (runners stop on every fatal exception)
and 32ea55c9 (round 22 merged; the tests below ran before that rebase, on
a build without round 22's two draw-packet/recording fixes). Baseline 2236
exact. Scratch in the session scratchpad `r23/`:
`divscan.py` (every `div`/`idiv` and 64-bit division helper call per
function, ours against retail), `callers.py ADDR` (direct calls of ADDR in
retail or, with `--ours`, our frozen build), `holdmutex.py` (below),
`prtool/pr23.py` (a private copy of the parallel runner that also stops on
0xc0000094/0xc0000095; no longer needed, the committed runner now does).

### The rare 0xc0000094 while a race loads: found and fixed

Caught with a named stack in a run of 192 short race starts (8 at once,
9 s each, round 22's debugger change): 1 crash, race-0-track-3 at 3 s,
first wave, like the two earlier cases:

    __alldiv  <- QueryClockTime  <- InputControllerManager::GetTimingState
    <- GetElapsedTime <- GetCurrentFrame <- PollInput
    <- ControllerPollTimerCallback   (the multimedia timer thread)

QueryClockTime divides by `m_cyclesPerSecond`, which was still 0.
GetSystemClock (0x004b2960, retail does the same) sets its "initialised"
flag first and then runs SystemClock::Initialize, which busy-waits 250 ms
to measure the cycle rate and then runs a benchmark. A second thread that
asks for the clock in that window gets the half-made clock. In a single
copy the first reader is normally InputControllerManager::InitializePolling's
PollInput, which holds the poll mutex, so the timer thread cannot poll
during the calibration. But that mutex is **named**
(`ATDControlInterfacePollMutex`) and every copy of the game opens the same
one: with several copies (the parallel tests, `/allowmultiple`) another copy
holds it while it calibrates its own clock, the start-up poll is skipped,
the main thread becomes the clock's first reader later (race set-up), and
the timer thread gets the mutex during that calibration. Retail's code has
the same race, but retail allows only one copy (the "Saracen II" mutex;
the fork's `/allowmultiple` lifts it); with one copy it needs the timer
thread to win against InitializePolling's own poll (very unlikely).

Reproduced at will: `holdmutex.py` holds the named mutex 200 ms out of
every 220 ms, like a calibrating copy. Old build: 4 of 12 race starts
crashed with the same stack at 2 s; also a single old copy started next to
a movie test crashed (exit code 0xc0000094). Fixed build: 0 of 24 with the
mutex holder. **Fork fix** in GetSystemClock (commented): one thread claims
the initialisation (InterlockedExchange), any other thread waits with
Sleep(1) until the clock is ready. Score 92.9 -> 28.0 (the wait). Behaviour
in a single copy is unchanged.

Other divisions reviewed for race start (`divscan.py`, 82 functions with a
`div`/`idiv`, same count as retail except shape differences): the divisors
are constants (360, 10, 3, 5, `% 16`), loaded data fields (terrain tile
spans, font cell sizes, ADPCM block sizes, Ogg channels: zero only for a
broken file, same as retail), guarded counts (rain/snow, occlusion cells,
resource cache, all with retail's guard), or the SystemClock rate (the bug
above). SystemClock::Initialize's benchmark is guarded (`<= 1000` cycles
gives 10000). Divisions retail could reach with 0 and ours too, not
changed: LightningBolt::Update divides by `segments - 1` (1-segment bolt);
ChooseSecondarySessionCharacters `i % carCount` (attract path, round 21).

Note: the shared poll mutex also means a copy's input poll is skipped while
another copy holds it (the next poll catches up the missed frames). Not
changed; noted in `docs/fork-notes.md` under the parallel regression.

### PlayMpegMovie (0x00499500), call by call

Retail: CoCreateInstance graph, MPEG splitter, DirectSound renderer (each
failure unwinds what exists); AddFilter splitter `MPEGSPLITTER`, audio
`ATDAUDIORENDERER`; `new MovieTextureRenderer` (game heap, hr ignored);
AddFilter video `ATDTEXTURERENDERER`; AddSourceFilter `SOURCE`; EnumPins on
the audio renderer, Next/QueryPinInfo/Release until an input pin; FindPin
splitter `Input`, video `In`, audio by the enumerated name, source `Output`;
Connect source -> splitter; FindPin splitter `Audio`, `Video`; Connect both
(**no result is tested** from EnumPins on); QueryInterface IMediaControl,
IMediaEvent (skip playback if either fails); ClearMovieTextures, Run, the
Escape poll loop, Stop; Release events, control, the six pins; RemoveFilter
source, Release source; RemoveFilter video, audio, splitter; Release audio,
splitter, graph.

Differences in the draft (now fixed): it gave up on the whole movie when
any pin look-up or connection failed (retail plays the pictures without
sound when the audio cannot connect: no sound device, or a stream without
audio), and its order of creation and release differed. Retail's own leaks,
kept fixed in ours and commented as fork fixes: QueryPinInfo's reference on
the DirectSound renderer is never released (the renderer object outlives
each movie), and a renderer the graph refuses is never deleted. Pins are
connected only when both were found (retail passes NULL to Connect, which
quartz answers with E_POINTER; Wine may not). IsMoviePlaybackIncomplete
(0x0049a1e0) matches retail's behaviour (no FreeEventParams in either).
In game: the three start-up movies play to the end and the main menu
appears at 113 s, as before. 34.9 -> 39.7.

### Scans on drafts changed since round 22

Changed since round 22's scan: systemclock.cpp and moviedirectshow.cpp
(this round), forktesthooks.cpp (avoid-listed). `scan22.py --kinds
slot,sseq,bound` and `transpose.py` over the whole build: no hit in the two
changed drafts (PlayMpegMovie's sseq hit from round 22 is gone); the rest
are round 22's reviewed noise (operand-swapped bounds, `cmp 8; jl` vs
`cmp 7; jle`) and round 22's two fixes (merged after the scan).

### Results

**2236 exact** (unchanged; compare.py exit 0, no exact function lost).
PlayMpegMovie 34.9 -> 39.7, GetSystemClock 92.9 -> 28.0 (fork fix).
portable_check: clang-cl 550/553 (DirectShow SDK headers only), avr32
176/553, 0 game-code failures. Unit tests: 109 pass (with TEMP set to a
deep worktree folder the savedir tests fail on their 64-character limit;
with the normal TEMP they pass).

Parallel regression (`--exe` a copy of the final build, the committed runner
that now stops on every fatal exception): **29 of 29** ok in about 9 min.
Documents\Games\LEGO Racers 2 unchanged (md5 before and after all runs).
Before the fix: 1 crash in 192 short race starts (above); after it, no
divide by zero in the 24 stressed starts or the 29 regression cases.

### What is left after round 23

- The input poll mutex is shared by all copies of the game; a per-process
  name under `/allowmultiple` would make parallel copies fully independent
  (inputcontrollerpolling.cpp, not changed).

## Round 24: threads, locks, handles and shutdown

Branch `worktree-agent-a0c01c7dfbbbdd82d`, based on work/thiscall-windows
32ea55c9, rebased onto 2ad34aa0 (round 23 merged). Baseline 2236 exact.
Scratch in the session scratchpad `r24/`: `impusers.py REGEX` (every
function calling a matching import, retail and ours side by side: CreateThread,
events, mutexes, critical sections, Interlocked*, CloseHandle, timeSetEvent,
CoInitialize...), `acqscan.py` (retail functions calling the poll-mutex
slots), `dis2.py`, `delta.py`, `stress.py` (below), `holdfile.py` /
`holdall.py` (keep music files open from another process).

### What runs off the main thread

From the import scan (retail and ours call the same Win32 thread APIs from
the same game functions; everything else is STRMBASE.LIB and the CRT):

| Thread | Started by | Touches | Locking |
| --- | --- | --- | --- |
| multimedia timer (WinMM) | InputControllerManager::InitializePolling, period (multiplier * 1000 / rate) - 5 ms | PollInput: SystemClock, g_inputService (DirectInput find/refresh), the controllers, recorded input | named mutex `ATDControlInterfacePollMutex`, try-lock (PollInput skips a tick when held); ResetRecording and StopPolling spin for it |
| music worker | DigitalMusicController constructor (CreateThread, HIGHEST priority) | UpdatePlaybackBuffer(2) on each DirectSound notification: decoder ring, file, sound buffer | `m_workerState` try-lock (InterlockedExchange); the main thread waits for it in StopAndReleasePlaybackBuffer |
| DirectShow streaming | PlayMpegMovie (the filter graph) | MovieTextureRenderer::DoRenderSample: textures, D3D device, Present | none; the main thread only sleeps and polls Escape until the graph ends, then Stop() joins |
| DirectPlay callbacks | ControllerRecordingService (fork `/network` only) | message queue (Enqueue), records and heap (CREATE_PLAYER) | ControllerRecordingMessageQueue's `m_lock`: test-and-set without an atomic |

Compared with retail, function by function: InitializeMultimediaTimerService
(period clamp), AcquireNamedMutex (OpenMutex, wait 0 or INFINITE, release and
close on failure), StopPolling (spin, kill timer, release, close, end period),
PollInput (every path after the acquire releases the mutex; same frame test),
RunDigitalMusicWorker (QS_ALLEVENTS since round 20, WM_QUIT), DigitalMusicThreadProc,
UpdatePlaybackBuffer (same try-lock, same chunk count `(pending + 1) % 8` and
decrements, same unlock on every path), RestoreDigitalMusicOutput, StartDigitalMusicTrack,
the queue's Enqueue/Dequeue/Shutdown locks: no rebuild difference in locking,
handle or reference handling. Shutdown order (ShutdownPlatformServices, exact):
game manager, audio (music: WM_QUIT, WaitForSingleObject, CloseHandle thread and
event), input controllers (StopPolling first, then the controllers are freed),
input service, renderer.

### Retail bugs

- **Fixed (fork, it hangs): the music hang.** OpenWaveFile opened the file
  without sharing and returned on any failure with `m_workerState` still 1
  (set by the constructor), so StopAndReleasePlaybackBuffer (exact) spun for
  ever at the next Reopen (track change), AudioService::Shutdown (sound
  quality change) or release (quit). Two copies with music, or any program
  reading the music file, triggered it. Reproduced with one copy of the base
  build while `holdall.py` held the music files (shared): hung in
  StopAndReleasePlaybackBuffer < CloseWaveFile < Reopen < StartDigitalMusicTrack
  at the menu-to-race change. Fix: FILE_SHARE_READ, and a failed open clears
  the state (`FailWaveFileOpen`). With the fix, the same test with the files
  held shared (music opens) and exclusively (music fails) ran and closed
  normally, 2 of 2 each. OpenWaveFile 61.4 -> 59.6.
- **Fixed (fork, it crashes): RestoreDigitalMusicOutput** (audio restart)
  used CreateSoundBuffer's buffer and the notification interface unchecked,
  and after a failed open built a buffer from a stale or never-read format
  that a later StartPlayback would decode into from the missing PCM ring.
  Now it keeps the device and returns when no file is open, and returns when
  either interface is missing. 33.0 -> 32.8. Not reached in game (needs a
  failed music open plus a sound quality change).
- Kept, documented: the poll mutex is named, so all copies share it (round
  23); a copy frozen while holding it would stall the others' input and their
  exit spin (StopPolling). The debugger runners end a crashed copy at once,
  which abandons the mutex; AcquireNamedMutex then releases it.
- Kept: DigitalMusicController::Shutdown posts WM_QUIT with
  PostThreadMessage without checking it; if the worker had not yet reached
  its first MsgWaitForMultipleObjects (no message queue yet) the post fails
  and WaitForSingleObject waits for ever. Needs a release within
  microseconds of the creation (the worker runs at HIGHEST priority); not
  seen in any run.
- Kept: StopAndReset (main thread) moves the decoder positions and the file
  pointer while the worker may be decoding (it only waits for the worker in
  StopAndReleasePlaybackBuffer); at worst a burst of wrong samples in a
  buffer that is being stopped. StartPlayback's own UpdatePlaybackBuffer(1)
  is skipped when the worker holds the lock (stale first buffer).
- Kept: ControllerRecordingMessageQueue's lock is `while (m_lock == 1) {}
  m_lock = 1;`, not atomic, and CREATE_PLAYER allocates from the game heap on
  the DirectPlay thread (MemoryHeap's overlap guard is fatal). Network play
  only (fork `/network`, not yet run over a network).
- Kept: CommentaryAudioStream opens its file without sharing and DebugBreaks
  on failure; nothing in the rebuild (or, as far as is known, retail) calls
  the commentary slots.

### Stress tests

`stress.py --exe EXE --runs N --jobs J --close LO,HI [--music] [--cases F]`
starts copies with the parallel runner's options and debugger but without
`/exitafter`, then closes each window with WM_CLOSE after a random time and
expects a clean exit (code 0) within 20 s; a copy still running is a hang
(every thread's stack is recorded). The regression's copies end with
TerminateProcess, so this is the only test of the game's own shutdown.

Results with the fixed build (rebased on 2ad34aa0):

- 90 copies, 6 at a time, `/nomusic`, the parallel runner's cases (menu,
  demos, races), closed between 0.3 and 30 s: 90 ok (11 closed while still
  loading), every exit within 6 s of WM_CLOSE. 4.2 min.
- Music on, one copy, `cycle.keys` (arcade race, pause, Quit Race, yes, back
  to the main menu, three times; track changes menu > race > menu), closed
  between 20 and 140 s: 6 of 6 ok. A full 150 s run reached the main menu
  after each race (gc 4 > 0 three times).
- Music files held by another process: base build hung (above); fixed build
  2 + 2 ok (shared / exclusive).

No hang, crash or leaked process in any run; the thread review found no
other difference from retail in locking or handles.

### What is left after round 24

- The poll mutex per process under `/allowmultiple` (round 23's item).
- The PostThreadMessage race in DigitalMusicController::Shutdown (retail;
  a fix would wait for the worker's queue with an event before returning
  from the constructor).
- Network play's queue lock and heap use on the DirectPlay thread, once
  `/network` can be tested.

## vtscan: every dispatch table against retail (2026-12-03)

Started from the jump-to-Mars crash: the static default scene target's table
had 21 slots where retail's 0x005323b8 has 22, so a scene path action called
whatever followed the table. `tools/fork/vtscan.py` now compares every
function-pointer table of the original with the rebuild's:

- Retail tables: runs of code pointers in .rdata/.data whose address code
  takes (`mov [reg], imm`, `push imm`, `lea`) or data points at; a table ends
  at the next such label or at the first word that is not a code pointer.
  Reads through a table (`call [table+N]`) are not labels: VC6 turns calls
  through a constant table into them, and treating them as labels cut
  LegoCar's 22-slot table short.
- Matching: the rebuild table referenced by the counterpart (compare.py
  report) of the function that installs the retail one, else the best
  rebuild table of similar length. A slot agrees when it is the mapped
  function, an identical copy (the folded constant returns), a forwarding
  bridge, or a small wrapper with the same calls, pushes and constants.
- `call [reg+N]` sites: every matched function pair's set of indirect call
  offsets was compared; the differences were all `DecompThiscall` (offset 0),
  inlined callees (FreezePlayer's +0x74/0x78/0x7c on the racer table), D3D
  surface calls, or inventory-boundary splits. None reads past a table.

Result: 460 retail labels; 342 agree outright, 63 have no rebuild
counterpart (STRMBASE C++ vtables, CRT/Vorbis tables: library code, not
hand-written), 55 differ. Of the 55, the real mismatches:

- Fixed: car, car wheel and wheel lifecycle tables (0x00536680, 0x00531a38,
  0x00536814) slot +0x08, "can sleep" (read by
  PhysicalLifecycleState::UpdateSleepState from cached constraints), is
  0x00403910 = return 0; the rebuild returned 1. A slow car or wheel touching
  fixed geometry was flagged asleep and had its spin damped (angular momentum
  x0.7, angular velocity x0.5 when 5 <= w^2 < 50). Needs an in-game look:
  slow turning or rolling near standstill.
- Fixed: six 20-slot tables lacked retail's 21st slot (+0x50, object size):
  collision SFX manager 0x00531120, weapons manager 0x00534150, global overlay
  manager 0x00535cac, car display name object 0x0052f368, secondary car
  resources 0x0052f68c, layer manager 0x00536bf0 (it used the plain base
  table). Nothing in the rebuild reads +0x50 of these classes today, but a
  scene action aimed at such an object would call past the table (as at
  Mars). Shared type `GameObjectSizedDispatchView` (gamemanager.h).
- Patch for the tester (avoid-listed file): the foyer hot spot table
  0x00530fc4 likewise lacks its +0x50 size slot (0x0042d260, 0x6c);
  `foyerhotspot-size-slot.patch` in the session's vtscan/patches folder.

The other differences are verified false alarms: constructor-transient
tables (LegoWorld 0x00534b18), abstract `_purecall` bases (controller task
source, rain, waveform, input device, audio backend, renderer resource),
runtime-filled tables (weapon base, explosion boulder copies), deliberate
fork changes (renderer BeginScene/Present hooks, the per-process poll mutex,
the fork's network layer initialiser, the North America +0x7c region slot),
rebuild tables longer than retail (start lights, foyer event state, game
template instance: extra slots are harmless), and wrappers whose callee is
an unannotated equivalent (bonus game destructors, CarWheel ClearMotion,
ThunderBall fire, pickup transform destroy).

Also: the terrain transform table's comment named the object table
(0x00536794); it is 0x00536744. tools/check_scene_dispatch.py already fails
before these changes ('GameObjectBaseInitialize' is no longer a symbol) and
still lists 20 slots for car_name/secondary_car_resources and 21 for
foyer_audio_target; it needs its inventory refreshed.

Uncertain lengths: a retail table followed directly by another table that
nothing references by address would merge into it; the scan found none among
the matched tables (every length difference above was explained), but the
63 library/unmatched tables were not checked slot by slot.

## Handling: slow-speed driving against retail (2026-12-03)

The tester's slow-speed run (`tools/fork/keys/slowspeed-arcade.keys`,
docs/wip/adventure.md) showed the rebuild's car rolling off the Sandy Bay
grid differently, drifting left into the hillside and stopping 13 s in,
where retail's kept 27-42 mph and stayed on the road.

Method: `tools/fork/phystrace.py` attaches to either game as a debugger,
breaks at physics functions (UpdateLegoCar, ApplyLegoCarForces,
MoveLegoCar, MoveCarWheel, CarWheel::UpdateSpin, TakeCarWheelContact, the
collision tests, AI steering points) and dumps the car, its racer, wheels
and AI object per simulation step. The physics runs 30 fixed steps a second,
so step N of both games can be compared bit for bit. Retail runs windowed
(`/windowed /width 640 /height 480`), its keys written into the DirectInput
keyboard buffer at the end of `KeyboardInputDevice::ReadState` (0x004ec590),
so it needs no focus. Retail is deterministic (two runs identical until the
real-time keys), and the rebuild's `/race 0` gives the same race as the
menus. `--inject-control` copies retail's per-step control word (racer
+0xb0) into the rebuild, so both cars get the same inputs per step whatever
the load times; `tools/fork/physcompare.py` prints the distance between the
cars per second.

Found and fixed, in the order of the first differing step:

1. Car inertia (step 0): `ConstructLegoCarFromFactory` set 0.44036487,
   0.35294119, 1.0666667; retail's words are 0x3ee177c7, 0x3eb4b4b4,
   0x3f888888 (0.440366954, 0.352941155, 1.0666666).
2. Float grouping (steps 1-61): VC6 without /Op regroups float sums of
   three terms, even across statements, so a STUB written in retail's order
   can still round differently by one ulp, and the car then left the grid
   one step late. Retail's grouping is now pinned (a two-statement sum, or
   `KeepFloatOrder` from the new `util/floatorder.h`, a volatile round trip)
   in `CollectTriangleArraySphereContacts` (distance (z + x) + y),
   `Terrain::FillCollisionTriangles` (length and plane distance (z + y) +
   x), `MoveCarWheel` (suspension length, closing speed, normal test, slip
   normal part, torque, traction product order), `GameManager::
   SolveContacts` (second offset ((first - second) + point) + depth * axis)
   and `ComputeTwoBodyContactImpulse` ((second + mass) + (first + mass)).
   `#pragma optimize("p", on)` did not stop the regrouping; defining the
   helper in util/portable.h flipped a register in the exact
   LoadCharacterFaceTextures, hence the separate header. Check a fix by
   disassembling the rebuild (the compare.py listing, or capstone on the
   exe): VC6 keeps a two-term sum and a local's statement order, but merged
   three `+=` on one struct field into one regrouped expression.
3. The cause of the drift (step 248): `ClassifyAIObjectDirection`
   (0x004b73d0) had its two sides swapped: retail tests the +45-degree
   product first (ahead 0, side 1 when the -45 product is negative, behind
   2, side 3), the draft the other way round. `CarAIObject::UpdateLane` then
   looked for blocking cars on the wrong side, so every computer car kept
   its starting lane offset instead of easing to the middle, and steered
   differently from the start (car 1: -20 in retail, +10 in the rebuild).
   The computer cars changed the player's start (catch-up scale, racer
   +0x128, from all racers' progress; the grid neighbour) and from there
   the whole run. Also the 45-degree angle is retail's run-time product
   0x3f490fdc (the folded constant was one ulp less). This changes how the
   computer racers drive in every race.

Result (same per-step inputs as retail's keyed run): the player's car is
bit-identical to retail through the start (step 272) and within 0.005
units for 15 s, 0.05 for 21 s; it then drifts apart slowly (0.2 at 25 s,
2 at 30 s, after the car has hit the hillside under full steering). Before
these fixes it was 3 units off after 2 s, 15 after 10 s, and stopped at
13 s (2.4 mph against retail's 27). All eight cars match retail through
the start; the small differences left (one ulp from step 273 in the moving
car's contact and tyre paths, and in a computer car's neighbour distance
from step 173) are more float grouping in drafts not traced yet
(`SolveContacts`' impulse loop, `UpdateSpin`, the AI's neighbour search).
compare.py: no exact function lost (3047 before and after).

### Second round (2026-12-05): all eight cars, step by step

Method additions: `phystrace.py --ai-dump` without `--player-only` records
every car (racer +0x58 0..7) each step; `--car N` with `--player-only`
picks one computer car; `--lazy-all` arms every breakpoint but the first
only in `--frame-lo..hi` (the game runs at normal speed outside);
`--raw-arg3` dumps a raw breakpoint's third argument (a contact). The
rebuild's frame counter is `g_simulationScheduler` + 0x10 from the map; it
moves with every relink, so read it per build. A breakpoint just after a
call (e.g. retail 0x005065a6, after `TestOrientedBoxAxes`) dumps the
callee's results from the caller's stack. Compare all cars, not only the
player: the player's first difference was a contact with a computer car
whose state had differed for 20 steps. Retail runs are reproducible to the
step only until the first real-time key (about step 700); for a fine trace
after that, inject the controls of the same retail run (`--inject-control`
with the run's own trace).

The first observed difference had moved from step 273 to 276 to 343 and
now lies beyond the 20 s traces. Causes, in order (all VC6 regrouping
float sums of three or more terms, or factoring; pinned with
`KeepFloatOrder` in retail's order, read from the retail disassembly):

1. `UpdateLegoCar`: slowness * 10000 + 10000 became (slowness + 1) *
   10000; the stick value was multiplied before the maximum steering.
   Every computer car's maximum drive differed from step 250.
2. `UpdateGroundContact`: contact normal length (x*x + z*z) + y*y.
3. `Quaternion::LookAt` / `FromDirection` normalise with `Dot`'s grouping
   ((z*z + y*y) + x*x), not `Vector3::Normalize`'s ((x*x + y*y) + z*z).
   The upright correction (LookAt + Interpolate) differed from step 262.
4. Box collision (the car-to-car contact on the grid, step 275):
   `TestOrientedBoxAxes`' axis dots, its fifteen overlap sums and edge
   distance; `SelectMinimumBoxAxis`' axis length; `GetBoxSupportPoint` /
   `GetOpposingBoxSupportPoint`' projections and corner point (one axis at
   a time). VC6 grouped the same inline dot differently at different call
   sites. Also the sphere tests' sums (`AppendSphereSphereContact`, the two
   ray-sphere routines).
5. `CachedCollisionContact::UpdateContact` (a body resting on the ground):
   separation, normal speed and acceleration, correction and friction sums.
6. `MoveCarWheel`'s mph factor: retail's 2.237414598464966 (0x400f31cd).

Checked and equal to retail (no change needed): `UpdateSpin`,
`CachedConstraint::ApplyForces`, `ComputeSingle/TwoBodyContactImpulse`,
`SeparateContact*`, `SolveContacts`' velocity and impulse loop,
`UpdateAndClampVelocities`, `IntegratePhysicalLifecycleMotion`,
`Quaternion::MultiplyRight`, the quaternion-to-matrix conversion,
`FromMatrix`, `GatherAIObjectNeighbours`, `CarAIObject::Steer`,
`UpdateLane`, `ComputeNormalForce`, `GetCarDrive` / `GetCarBrake`.

Result (retail's per-step inputs, `ret1.bin`'s keyed run): the player's car
is bit-identical to retail for 20 s (to step 874, beyond the old trace's
first difference at 273), within 0.004 units for 28 s and 0.08 at 30 s
(before: 0.22 at 25 s, 2.1 at 30 s). The computer cars stay bit-identical
to step 445 (first an impact-sound speed, `m_impactSpeed`), physically to
466. In a fresh run the player meets a computer car around step 827 that
in retail it does not touch, so the next work is the computer cars from
step 445/466 (contact generators not checked yet: `TestBoxAgainstSphere
Record`, `CollectCompoundBoxContacts`, the mesh/segment tests in
`collisionmodelsegment.cpp`), and car 2's neighbour distance from step 173
(a static body's position 1 ulp off; no effect seen). compare.py: 3063
exact before and after; the pinned collision STUBs lose some instruction
match (TestOrientedBoxAxes 60.9% -> 42.4%) for the volatile round trips.

### Third round (2026-12-05): the computer cars and the contact generators

Note first: retail runs are only reproducible to the step until the first
real-time key, so a comparison past about step 700 must inject the controls
of the very retail run it is compared with (the round-2 "computer cars
differ from 445/466" partly mixed two runs). Use `--ai-dump` without
`--player-only` and inject from that same trace.

To find a contact generator: break just after each generator's call
(retail 0x004f985f box-sphere, 0x004f9dbf box-box, 0x004f9e26 compound
mesh; the rebuild's from a call-site scan) with `--glob-ptr` on
`g_collisionServiceState` (retail 0x00679e30), `--glob-off 0x4c00` (the
contact count) and the new `--glob-last 0x4c` (the last contact appended).
Then break inside the generator (e.g. after `FindBoxTriangleOverlap`,
retail 0x0050c434) to split it further.

Pinned in retail's grouping (all checked against the retail disassembly;
where the draft's source order already was retail's, only the pin was
missing):

- `TestBoxTriangleAxes` / `FindBoxTriangleOverlap`: every three-term sum;
- `AddTriangleBoxContact`, edge case: plane, step along it, end point dot
  (the computer car's step-445 contact point);
- `FinishMeshEdgeContact`'s normal length, `GetBoxRayDepth`'s sums;
- `TestBoxAgainstSphereRecord`: projection ((z + x) + y), closest-point
  length ((z + y) + x);
- `CheckPoint::TestCrossing`: the side and crossing sums ((y + x) + z).

Result: with the controls of the same retail run injected (R2, every car
recorded), all eight cars' physical state is bit-identical to retail for
the whole 20 s trace (875 steps). Not physical and left: car 2's AI
neighbour distance to a static body is one ulp off from step 173 (the body
could not be matched up between the two games by address; no effect on
any car's physics seen), and two racer fields at +0x170/+0x188 of the
player from step 503 (not physics; probably display data).

### The long run (2026-12-05): 65 s with boost, fire and walls

`tools/fork/keys/handling-long.keys` (retail recorded with `--ai-dump`,
L1.bin, race steps 0-2385): full throttle with steering both ways, into
the hillside and a wall, reversing out, the fire key three times, the
brick boost three times. Injecting retail's controls needs more than the
first word now: `--inject-size 12` copies racer +0xb0..+0xbb (held keys
and the pressed-this-step edges at +0xb8), and `--inject-racer-bps N`
also writes them at a breakpoint whose ECX is the racer. Use
`UpdateNormalRacerLean` (rebuild map; called right after
`LegoRacer::Update`, which copies the controller into +0xb0): the racer
reads the boost key (+0xb0 bit 0x1000) before the car update, so injecting
at `UpdateLegoCar` alone lost the boost and the player differed from step
681. With that, **all eight cars' car and racer blocks are bit-identical to
retail for the whole run** (2385 steps, about 65 s after the start), the
largest position difference over all cars is 0. No source change was
needed for the longer run.

The only fields that differ are the player racer's +0x168..+0x18b from
step 335 (one or two ulps): the render transform (`RenderableGameObjectView`
keeps its drawn position at +0x188), interpolated for drawing with the
real frame time, so it varies between runs and does not feed the physics.

### Boss races (2026-12-05)

Retail has no `/race`, and its boss races are only reached from Adventure.
`tools/fork/keys/boss-race.keys` drives retail's menus to the Sandy Bay
race of the long run (1 Player > Arcade > defaults) and then about 60 s of
driving; phystrace's new `--poke BP:PTR:OFF=VAL,...` writes the session
(`*0x0053e3c0`) at `PrepareSecondarySessionPlayers` (0x00428650): mode 6,
world W, track 5, which is what the foyer manager's state 4 and the
rebuild's `/race W /track 5` leave there. Recording (retail):

```text
phystrace.py --image <retail> --out RA1.bin --frame 0x006ff530
  --bp 0x00442730 --bp <boss update> --racer-dump-bps 1 --ai-dump
  --launch "/windowed /width 640 /height 480" --keys tools/fork/keys/boss-race.keys
  --kbd-entry 0x004ec590 --kbd-exit 0x004ec5e9,0x004ec618
  --poke 0x00428650:0x0053e3c0:8=6,c=W,10=5 --kill-at 252
```

The boss update is the walking racer's slot +0x18 (`UpdateLegoBergRacer`
0x0043e370, `UpdateLegoMechRacer` 0x004461e0); `--racer-dump-bps` records
such a breakpoint with ECX the racer: the racer (car block), its body
(racer +0x1f4) in wheels 0-1, the racer's tail in wheel 2 and the AI in
wheel 3. The rebuild is traced as in the long run (`--inject-control` with
the retail trace, `--inject-size 12`, `--inject-racer-bps` on
`UpdateNormalRacerLean`) plus the same boss breakpoint from its map.

Fields that differ but are not physics (leave them out of a comparison):
the cars' and bodies' +0x4c/+0x50 (drawing distance and level, written
while drawing), a wheel's +0x23c and the car's +0x290 (copies of
`g_gameMovementSequence`, whose count before the race differs between the
menus and `/race`), the car's impact sound fields +0x2c4..+0x2cc (cleared
every fourth movement sequence, so with another phase) and the body's state
bit 0x2000 at +0x18c (set by the update, cleared by drawing).

**Arctic (the Berg, LegoBergRacer)**, fixed in the order of the first
differing step:

1. `FoyerTemplateInstance::Initialize`: the look-up axis is the attachment
   bone's first matrix column (retail reads matrix +0x0, +0xc, +0x18), not
   the diagonal. The Berg's body differed at step 0; this is also every
   minifigure's head look.
2. `BergAIObject::Reset` / `MechAIObject::Reset`: top speed half x
   difficulty + half, which VC6 had factored into (difficulty + 1) x half.
3. `ApplyCharacterBodyMotion`: retail scales the local velocity by the
   argument, then by the walking speed, and the force is (delta / step) x
   (mass x 0.4).
4. `TurnCharacterBody`: pi / 180 x degrees x step x 0.5 in that order, g_pi
   read at run time; the asm block rounded the sine to a float before the
   products, retail's intrinsic `sin` keeps it on the stack (plain
   `cos`/`sin` compile to the same `fcos`/`fsin` under VC6).

Result: the Berg (racer, body, AI) and the player are bit-identical to
retail for the whole trace (2290 steps, 76 s after the start).

**Mars (the mech, LegoMechRacer)**: with the fixes above (the mech shares
the walker body code and the Reset grouping) the mech's racer, body and AI
and the player are bit-identical for the whole trace (2301 steps, 77 s).
Inject 20 bytes (`--inject-size 20`, racer +0xb0..+0xc3): the player's
direction edges at +0xbc/+0xc0 (1 left, 2 right) come from the keys too;
with 12 they differ from the first steering (no effect on the physics).
The mech's action 8 calls an empty function in retail (0x004ef550); the
draft leaves it out, which is the same.

**Adventurers (a car of racer type 5)** and **Xalax (type 6)**: the
bosses are LegoNormalRacers driven by a cCarAIObject (the Adventurers boss
demands and fires weapon kind 8 every 10 s, then 0.05 s sooner each time).
Both cars and the boss's AI are bit-identical for the whole trace with no
change (Adventurers 2284 steps, Xalax 2300).

**Long runs** (`tools/fork/keys/boss-race-long.keys`, nine 20 s blocks of
driving, retail `--kill-at 372`, about 195 s after the start; the race
does not end while the player has not finished, checked in the rebuild
with an idle player for 225 s, so retail never reaches the results or a
save): Arctic (5860 steps) and Mars (5897) bit-identical for the whole run.
Adventurers: the first long run differed from step 2614, where the boss's
cCarAIObject swerves around a body (`SwerveAroundTarget`): its new steer
direction (AI +0x278) was 14 ulps off, and the cars drifted apart from
step 3539. Fixed on the way (retail's grouping, read from the retail
disassembly; they did not change this difference):

- `AIObject::GetAIObjectPathOffset`: the mean radius is a x 0.5 + b x 0.5
  (VC6 had factored it into (a + b) x 0.5).
- `CarAIObject::SwerveAroundTarget` and the Berg's and mech's swerve and
  pass: pi / 180 is multiplied at run time (g_pi), then by the angle;
  the swerve's share is closeness x 0.5 + 0.5 (VC6 had (closeness + 1) x
  0.5).
- `CarAIObject::Reset` and `BonusAIObject::Reset`: top speed half x
  difficulty + half, as the bosses'. (No change on Sandy Bay.)

The cause, found with a second retail long run (RD3) recorded with raw
breakpoints on the swerve (0x00457ab0), just after its path-offset call
(0x00457b10, with the new `--raw-fpu` the returned ST0), on
`GetAIObjectPathOffset` (0x004b7250) and `RotateVectorAboutAxis`
(0x004a5d20), and the rebuild traced with the same breakpoints and RD3's
controls: the offsets differed because the swerve's target position
differed by one ulp in x. `--raw-deref 284` (the object whose physical
state AI +0x284 points to) showed the target is "trex new1", a T-rex moved
along a track spline (cSplineSkeleton, `UpdateFoyerSceneEventStateObject`
places it at `SplinePath::FUN_004d1d90(distance)`). The spline's
arc lengths (`SplinePath::FUN_004d1aa0`, the segment lengths at load and
each sample) sum (x * x + z * z) + y * y in retail; VC6 had made it
(z * z + y * y) + x * x, so the distance-to-parameter search landed one
ulp elsewhere. Pinned with `KeepFloatOrder`. The AI's neighbour
distances (AI +0x74..), which had differed since early in the race by an
ulp or two, now match too: they included the T-rex.

Result: Arctic (RA2), Xalax (RX2) and the new Adventurers run (RD3)
bit-identical to retail for the whole run (about 195 s after the start:
every car, racer, walker body and AI block); Sandy Bay's 65 s run (L1)
still identical for all eight cars. The first Adventurers run (RD2) now
matches through step 2614, but the boss differs from about step 3536,
where it drives onto the "Rope_Bridge" model (found with the new
`--raw-deref-arg1 2c` on `HandleLegoCarImpact`, which dumps a contact's
second body). Every retail run reaches the bridge at the same steps
(3534-3538), so it can be re-recorded with breakpoints (RD5-RD8). Findings:

- The car-body contacts with the bridge and the solver's inputs
  (`SolveContacts`, `SeparateContactFromStaticBody`,
  `ComputeSingleBodyContactImpulse`, checked equal in the disassembly
  too) are identical; the difference is in the wheels' sphere contacts
  with the bridge mesh (`TakeCarWheelContact`, retail 0x0044bf50): in
  the failing rebuild runs one wheel gets an extra contact (depth 4.6e-5,
  normal (0.51, 0.86, 0.01)) that retail does not make.
- `AddTriangleSphereContact`: retail sums the centre's side of an edge as
  (z + y) + x; VC6 had (x + z) + y. Pinned (no change on this difference by
  itself).
- Not an uninitialised read (that was the first guess): a /W4 build of
  the collision, physics, race and world units shows no real C4700/C4701,
  filling the contact set with 0x00 or 0xff changes nothing, and the same
  retail run (RD8) injected without the extra breakpoint matches too. The
  boss's state at the bridge simply differs slightly between retail runs
  (the player's run moves it by a few hundredths), and only some states
  hit the case below.
- The cause: `CollisionBoxRecord::TestBoxAgainstSphereRecord` (retail
  0x00505630), the sphere-against-box edge case. Retail rejects the contact
  when the squared distance to the box edge exceeds the sphere record's
  stored squared radius (record +0x10, `fcom [ebp + 0x10]`); the draft
  compared with `m_radius * m_radius`. The two differ for the cars'
  wheel spheres (the boss's wheels: radius 0.5, stored 0.2), so with a
  squared distance of 0.24995 (found by emulating the test in Python on
  the dumped box and sphere) retail rejects the contact and the rebuild
  added one 4.6e-5 deep against one of the Rope_Bridge's boxes. Fixed to
  use `m_radiusSquared`. This is a real behaviour fix: every wheel that
  grazes a box edge in a collision model was affected.

Result after the fix: the bridge run RD7 bit-identical for its whole 4187
steps (it differed from 3536), and the first Adventurers run RD2 for its
whole 5890 steps. Rechecked with this fix: Arctic, Mars, Xalax and the
second Adventurers run stay bit-identical for the whole 195 s, and Sandy
Bay's 65 s run is unchanged (all eight cars' physics identical; car 7's
block differs only in pointers and two colour-like words at +0x64 and
+0x1b8, as before these changes). All five boss long runs now match.
Traps seen in this round: `/track 1` on the rebuild's command line changes
the Sandy Bay race from step 249 (compare `/race 0` alone with the menus'
race); one rebuild trace of 30 diverged at step 643 for no reason found
while about 30 other processes loaded the PC (repeat a run before chasing
a difference that appears only once); object +0x50 (the bounding radius)
is unset (2^31) at a car's first update in one rebuild run.

## Hand-matching round (2026-12-05)

Branch `worktree-agent-ac8aabc084e354a33`, based on work/thiscall-windows
97c27c8e (permuter run 4 not yet merged there, so FindAudioSource was left).
Built per "Building and comparing inside a worktree" with `--jobs 4`, its own
TMP, output in `E:\lr2-work\handmatch\msvc` (a junction from `build/msvc`).
Avoid-list as given (physics, collision, contact, terrain, checkpoints,
quaternion/math, car/wheel/racer/AI/game-race files, frontend/foyer,
scene/scripts, storysession, dialogue, forktesthooks, video, platform). The
permuter's run 4 found nothing more in this score band, so every change below
came from reading retail's code. Scratch scripts in `E:\lr2-work\handmatch\scr`.

**Result: 3072 -> 3092 exact (any kind), 20 functions promoted, no exact
function lost** (compare.py exit 0 after every commit; compare_progress:
3016 of 3016 verified-exact rows still 100%).

### Mapping fixes (no source change; whole-report scans)

- **Unmapped retail constants** (`floatscan.py`, `callscan.py`): where the
  rebuild shows a named float/string/GUID and retail a raw address at the
  same instruction, and the bytes at that retail address are the same value.
  4 floats (FLT_MAX at 0x00530a64 sits between two vtables, so reccmp took it
  for table data), 22 strings, and the dxguid/dinput8 GUIDs and data formats
  in a new `reccmp/directx-data.csv` (paired by symbol like
  strmbase-data.csv). SetNestedTextBoxFade exact; JoystickEffect 91 -> 99.4.
- **Switch tables in retail sizes** (`jtsize.py`, `jtsize2.py`): 53 recorded
  sizes ended at the last `ret` and left out the jump and byte tables VC6
  puts right after the code, so reccmp could not compare any table
  reference. Each extension was checked: table referenced by the function,
  jump entries inside the function, byte entries below the jump count, next
  inventory entry after the new end, the word after the table not another
  entry. Three exact (LoadMenuTextures,
  GetSecondaryPortraitAtlasMask, GetChannelMaskBitCount), 44 up (e.g.
  GetChannelMaskLoss 12 -> 90); 11 drafts whose tables really differ from
  retail's lost up to 4 points, which is now an honest measure. (The older
  note in work-renderer-quad-packet.md that a table "is not part of the
  function" predates this; tables are part of the function's COMDAT.)
- GLOBAL markers for data drafts already define with retail's values (menu
  input action string ids, network provider label ids, draw packet primitive
  types, LegoWorld heap label, the mouse data format, the choice selector
  table that menu-dispatch.csv already lists).

### Source fixes (all behaviour-identical)

- Calling conventions found by scanning `ret N` and call-site cleanups
  (`retscan.py`, `cleanscan.py`, `thisscan.py`): seven __cdecl helpers are
  __stdcall in retail (ClipGuiRectangle, MeasureSelectionGridModel,
  LegoUniqueBlocksUniqueSeatPosTextureExists, the DefineSecondary* item builders);
  ResetCarDisplay/InitializeCarDisplay/ReleaseCarDisplay are CarDisplay
  members (ECX); CountActiveGameCameras takes the GameManager in ECX;
  ClearWeaponOwnerEntry has retail's unused second argument (`ret 8`).
- GetGlobalPauseController(): the pause controller through its static
  storage address, as GetStaticDisplayRenderer() (menu, secondary-manager
  and pause files only).
- Small shapes: no `& 31` on progress bit numbers (all below 20), `<= 2` /
  `<= 7` loop bounds, `> 0` on an unsigned count, one variable for read and
  validation results (LoadSavedGame), a chained clear written last field
  first, the found-index test after a search loop (ReleasePreviewCamera),
  the dispatch table set before the array clears (MenuManager), the height's
  variable reused as the vertical scale (ClipGuiRectangle).

**LoadCharacterFaceTextures trap:** any extra member declaration in
GameManager (gamemanager.h), at any position, moves this exact function to
98.15 (VC6's constant-register choices; removing another declaration
restores it). So the camera counter is declared on a `GameCameraRegistry`
view in gamecameraregistry.h instead.

### Tried and left

- DecompThiscall for the SendSecondaryNetwork* messages: the inline helper
  reads the slot after the arguments, retail before (97.4 -> 51.4). The same
  for ConfigureModelShadow's renderer slot (94.9 -> 81.4) and
  DecompThiscallFunction for ConstructThrusterMobile's base constructor.
- A GameControllerSelection::IsWorldUnlocked member for UnlockDefaults (PS2
  TrackLockData::IsWorldUnlocked; retail calls it, folded into 0x0042b200):
  91 -> 98, but the folded symbol takes over IsSlotEnabled's name in
  reccmp (100 -> 0) and moves LoadCharacterFaceTextures; reverted.

### Near-match candidates (equivalent; reason they are not 100%)

| Address | Function | Score | Reason |
| --- | --- | --- | --- |
| 0x00414b00 | Static initializer for g_menuInputTranslations | 98.94 | only difference: retail passes the out-of-line MenuInputCharacter default constructor at 0x004154d0, which has no annotation (needs a new marker) |
| 0x00413310 | Static initializer for g_menuInputMode1Names | 99.12 | VC6 inline budget: retail calls MenuInputNameEntry's constructor from entry 82 on, the rebuild expands two more |
| 0x004ec680 | JoystickEffect::JoystickEffect | 99.36 | the square case calls BuildSquareDescription, a `return 0` folded at retail 0x00473140 (unannotated); the rebuild's copy folds with IsApplicationDevelopmentMode |
| 0x004fb880 | ClipGuiRectangle | 98.53 | retail pops the horizontal scale on each path after the right-edge clip |
| 0x004c3e30 | BitmapFont::GetTextAdvance | 98.28 | epilogue: retail restores ebx after the result store |
| 0x0041c310 | MenuManager::MenuManager | 97.96 | where the m_unk0x218 = 3 store is scheduled |
| 0x004b7a60 | LocalizedStringTable::BuildSortedIndex | 97.65 | inner loop exit layout (jge/jmp); goto, do-while and for(;;) forms tried |
| 0x004906f0 | WeaponsManager::GetWeaponChances | 97.56 | fadd operand order (commutative, bit-identical); VC6 picks the same order for both spellings |
| 0x00494de0, 0x00494e20, 0x00494e60 | NetworkAppLayer::SendSecondaryNetwork{Restart,NextRace,Continue} | 97.44 | only the `xor edx, edx` of the NULL EDX (see above) |
| 0x00418fd0 | MenuPanel::QuerySelection | 95.73 | retail sign-extends the inverted flag byte before `& 1`; five spellings tried |
| 0x004eca50, 0x004ecbe0 | BuildSpringDescription, BuildFrictionDescription | 94.53 | retail keeps the scaled coefficient in a stack local between the two roundings |
| 0x0041b080 | MenuChoiceSelector::MenuChoiceSelector | 94.44 | store scheduling of m_selectedOption |
| 0x0040b2c0 | GameControllerSelection::UnlockDefaults | 91.38 | retail calls the folded IsWorldUnlocked (above) |
| 0x00463af0 | UpdateSecondarySelectionLabel | 80.00 | fmul operand order (commutative) |

Checks: unit tests 131 OK (6 skipped); portable_check clang-cl 571/574
(3 DirectShow SDK-header units as before), avr32 509/574 with 0 game-code
failures, backends 29/29; parallel regression 29 of 29 ok (8.8 min, report
in `E:\lr2-work\handmatch\regress`).

## Hand-matching round 2 (2026-12-05, paused by the user)

Branch `worktree-agent-aaa5e09aad4c0e872`: round 1's tip 404d5eb3 merged
with work/thiscall-windows f6819359 (conflicts in ReverbManager::Update,
CarDisplay::Reset, PauseDetectorUpdate: the permuter's statement order with
round 1's member calls). Output in `E:\lr2-work\handmatch2\msvc`, scratch in
`E:\lr2-work\handmatch2\scr`. **Exact (any kind) 3092 -> 3098**; compare.py
exit 0 after each commit; no exact function lost.

Done (all behaviour-identical):

- BuildSineDescription, BuildEnvelopedSineDescription (exact, promoted):
  retail clamps the frequency parameter in place (if/else on the parameter),
  and computes the envelope duration after period and magnitude.
- ReverbManager::Configure (exact, promoted): the two selected volumes are
  cleared in a loop.
- **NULL EDX to a direct __fastcall bridge** (new scan `xorscan.py`: the
  rebuild has an `xor edx, edx` retail lacks). DecompThiscallFunction made
  WeaponsManager::CreateAllWeapons exact (weapon constructors),
  UpdateBonusIntro exact and the other bonus-game states +2..5 (racer
  freeze/stop helpers), SecondaryManager::ApplySavedSettings exact (the
  ApplySavedAudio* wrappers in secondarymanager.h). EndBonusGame 83.33 ->
  82.86 (register choice).
- Not helped, measured: bridges taking a GameObjectType by value
  (ConstructFoyerModelRenderObject, ConstructCarDisplayModelObject: the helper
  copies the type instead of building it in the argument slot; -15..-38);
  some slot calls (DecompThiscall reads the slot after the arguments).

Where to resume:

- `scr/sites.py FILE ADDRS [--keep]` tries each NULL-EDX call site of the
  listed functions alone (DecompThiscall/Function), keeps the ones that raise
  their function with no drop in the file. `scr/sitejobs2.txt` lists 148
  files from xorscan; a run was stopped after 15 files and its edits were
  reverted unverified (it kept 27 sites in secondarymanagerlifecycle.cpp, but
  the combined result dropped CopySecondaryTranslat... 23.6 -> 8.6: re-run
  with a combined drop check before keeping).
- Unannotated dispatch tables that vtscan says agree with retail (e.g.
  g_textBoxManagerDispatch = 0x00530a68, the weapons manager tables
  0x00534150/0x005341b8/0x005341a4): add GLOBAL markers after checking
  slot-for-slot (`scr/vtscan.py --json`, from commit 8b5b22b2).
- ReadSignedClockSeconds (0x00434150) is called as thiscall everywhere in
  retail (`mov ecx, esi` before it in GlobalPauseController::Update 97.14,
  IsBeforeDeadline, AddSecondaryModeInput): probably identical members of
  several classes folded together; not changed.
- Near-match candidates: SecondaryCarSelector::LoadWheelModels
  96.97 (only the array-end address of g_carDisplayModelPathStorage, which
  reccmp cannot map); FireIceSpikes 97.37 (store/load order of m_phase and
  the flags; six spellings tried).
- Other leads in the 85-97 band: BitmapFontSet::Release (retail is a switch
  on 0/2), CharacterVisual::SetHeadModel (retail reads +0xdc as 32 bits),
  PauseConditionSlotIsSet (sign-extended flag byte & 0x40),
  ReleaseGamePauseObserver (retail calls then returns, no tail jump).

### Round 2 resumed (2026-12-07): the 90-99.99% list

Merged work/thiscall-windows f1415b7b (pausedetector conflict: its form).
Targets: `D:/lr2-work/near90-targets.csv` (172 STUBs at 90-99.99% in the
f1415b7b report) and `D:/lr2-work/stub-at-100.txt` (13 STUBs at 100%).
**Exact (any kind) 3098 -> 3120; 23 of the 172 now at 100%, all 13 of the
100% list promoted** (each checked against the map: one symbol at its
rebuilt address, no fold). compare.py exit 0 and compare_progress 3016/3016
after each batch; audit_swaps flags only the reordered switch cases of
GetDirectPlayMessagePayloadSize (independent returns).

What worked:

- `scr/sites.py` per call site (NULL EDX -> DecompThiscall/Function),
  greedy combination with a drop check: 9 foyer/award/scene functions exact.
  Its per-file drop check is pessimistic: when an edit changes a function's
  size, single-file scoring of *other* functions in the same object shifts
  their call targets (same-object calls are resolved by offset), so a full
  build is the real check.
- **Read the table before the arguments** where retail does
  (`DecompThiscallTable`, scan `scr/addcall.py`: rebuild `add reg, N; call
  [reg]` vs retail `call [reg + N]`): GameWindowProc, TranslateBrick, the
  three SendSecondaryNetwork* (with the table in a local before the message,
  as retail loads it first). The 4/5-argument overloads are in
  `util/decompthiscalltable.h`: in decomp.h they moved
  LoadCharacterFaceTextures to 97.67 (new trap: decomp.h is as sensitive as
  gamemanager.h).
- Parameter width from the call sites: RemapTextureIndices' new index is
  pushed as a full word by all four retail callers (now LegoS32, truncated
  on the store): SetHeadModel, AddBoulders exact.
- Switch shapes: case blocks in retail's code order
  (GetDirectPlayMessagePayloadSize), two-case `switch` instead of if/else
  (SecondaryFxState::Update), one-case switch (HUD split suffix, +1.4).
- `this != NULL ? &m_properties : NULL` (retail's upcast form) for the light
  updates; signed loop counter (IsSecondaryButtonPressed).
- GLOBAL labels for tables whose slots are the retail functions: text box
  manager 0x00530a68, weapons manager 0x00534150/0x005341a4/0x005341b8
  (WeaponsManager destructor exact).

Skipped, with reasons:

- Array-end addresses reccmp cannot map: LoadWheelModels,
  LoadLanguageStrings (98.65, compares against `g_pi`'s address).
- Unannotated retail callees/aliases: MatchesPath (`_strcmpi` vs
  `_stricmp` alias, plus IsDevelopmentMode's EDX in application.h, a
  widely included header), DestructAudioService, GetAudioService,
  ThreeDimensionalDirectSoundProvider::Initialize (DirectSoundCreate8
  thunk), JoystickEffect, the static initializers (round 1).
- Untyped index buffer table (RemoveWaterSheet: retail calls slot 0, the
  rebuild has no emitted table to call through).
- Bridges taking GameObjectType by value (Construct* weapons/pickups):
  DecompThiscallFunction copies the type; would need real constructors.
- Store/load scheduling or register choice only (FireIceSpikes, Reserve,
  ReverbVolumeView, InputController ctor, ...): several spellings tried.
- Avoid-listed files (physics, video, ...) were not edited; e.g.
  QuerySegment would match with `Destroy()` for `Detach()` (same body) and
  GetMoviePlayer with a GLOBAL on g_moviePlayerDispatch (0x0053496c, slots
  checked). Note: the earlier per-site sweep did edit some avoid-listed
  files (frontend/foyer, scene/scripts, game/race racehud/racesupport,
  platform gamewindow, network) because the new target list named them.

### Round 3 (low-hanging fruit, 2026-12-07)

Branch from work/thiscall-windows 3f09446f. Targets: the two one-line fixes
from round 2, comparison-setup fixes, `D:/lr2-work/lowfruit-small-stubs.csv`
(220 small STUBs at 50-90%) and `D:/lr2-work/lowfruit-unwritten-tiny.csv`
(110 tiny inventory functions with no report row). Scratch scripts in
`E:\lr2-work\handmatch3\scr` (`show.py` source + compact diff per address,
`xref.py` retail callers/pointers, `dtor.py` the out-of-line destructor
rewrite, `mapchk.py` fold check, `ed.py` spec-file edits).
**Exact (non-STUB) 3120 -> 3235 (+115); compare.py 3145/6612 -> 3260/6613.**
compare.py exit 0 and compare_progress 3016/3016 after every batch;
audit_swaps flags only the two NULL stores reordered in the DirectSound
provider constructors (independent fields).

Counts: item 1 both (QuerySegment calls `Destroy`, a `jmp Detach`;
GetMoviePlayer with the table labelled). Item 2: 7 (MatchesPath, the audio
service atexit wrapper, GetAudioService, DestructAudioService and its three
record destructor tail calls) plus GetMainWindow. Item 3: 76 of the 220.
Item 4: 15 of the 110. 15 more came along (callers and sibling helpers).

What worked (in order of yield):

- **NULL-EDX bridges** (`xor edx, edx` in the draft): DecompThiscallFunction /
  DecompThiscall / DecompThiscallTable for the call. Still the biggest
  source. `StartFoyerSceneSelectionTransition` really takes its state on the
  stack (retail `ret 4`); the draft passed it in EDX.
- **Out-of-line destructor bodies.** Many retail Destroy functions call a
  helper `mov [ecx], table; jmp base-destructor`; the draft inlined the two
  statements. Writing the helper (static `__fastcall`, called through
  DecompThiscallFunctionVoid, placed after its caller) fixes both: race
  manager, start lights, start of race, text box manager, foyer scene
  resource, foyer manager, car display name, menu choice selector,
  character visual (the existing `~CharacterVisual`, now annotated), the six
  bonus games and their base (slot 0 of each table now its own Destroy).
  `dtor.py` finds and rewrites the simple shape.
- **Branch shape**: null/failure checks written as `if (ok) { ...; return x; }
  return NULL;` where retail falls through to a shared exit, and separate
  `if`s where retail has one `xor eax, eax; ret` per condition.
- **Heap pointer first**: `MemoryHeap* heap = GetMemoryHeap(); heap->Free(p);`
  when retail loads the argument after the call.
- **GLOBAL labels** for dispatch tables (slots checked against retail):
  movie player, foyer scene resource, foyer manager, reverb init, overlay
  records, car display name (object and transform), character visual,
  six bonus-game tables; the explosion boulder labels moved from inside the
  startup constructor to the declarations.
- `inline` on an unnamed-namespace accessor (`CommentaryState`) fixed four
  commentary functions; `ResetSecondarySavedGameBuffer` is inline in retail.
- Comparison setup: the stricmp LIBRARY annotation uses the PDB's alias
  `__strcmpi` (both labels are the same LIBCMT body), the DSOUND ordinal-11
  thunk is annotated as `_DirectSoundCreate8@12`, 0x004af2e0 (atexit
  wrapper, a `jmp`) added to the inventory (6612 -> 6613), retail sizes for
  five 11-byte destructor bodies whose inventory entry runs on, and
  FUN_0049c460 recorded FOLDED (the linker can merge it with STRMBASE's
  `CBaseRenderer::SignalTimerFired`; the report lost it after a layout
  change).

Behaviour changes, all towards retail:

- GetAudioService hands DirectSound the **main** window (retail
  FUN_004ee6d0 returns g_mainWindow); the draft used the view window.
- Freed pointers no longer cleared where retail leaves them (shockwave ring
  packet, animation master body).
- InitializeFoyerHotSpot no longer tests the foyer manager for NULL.
- ControllerRecordingMessageQueue::Shutdown frees through the heap, not
  operator delete.

Skipped, with reasons:

- Array ends (LoadWheelModels, LoadLanguageStrings): retail's
  end address is the start of unrelated data (a registry string, a static
  wheel template), so no true annotation maps it.
- JoystickEffect: retail calls its own copy of `xor eax, eax; ret`
  (0x00473140), our linker folds every such body into one.
- Unlabelled float constants read from .rdata (FireWeapon's 5.0,
  SetSecondarySelectionGridFont's 0.4, StartFoyerManager's 0.7 via
  fld/fstp): would need extern const globals of unknown origin.
- Placement `new` null tests where retail has none (GetApplication,
  ConstructControllerHudManager, InitializeFoyerSceneEvent): the retail
  form looks like function-local statics or direct constructor calls.
- HandlePrivateAudioMessage: retail is an eight-case switch with seven empty
  cases; VC6 drops empty cases from our source.
- Register/scheduling only (InitializeAudioDevices/Sources 92.9, DrawLaserSegment
  95.5, SupportsExtendedTextureStages 90.5, ...), float operand order, loop
  shapes in the spatial/collision searches.
- Tiny list: 52 entries are compiler-generated static initialisers
  (`g_twoPi`, CharBuffer24 names, `1/x` constants, axis vectors) and their
  `$CRT_CPP_Initializer` thunks/atexit pairs; one is `__break` (a `ret`).
  The rest are real helpers whose callers are still far from matching
  (texture/stage managers, story session, AI constructors); left for those
  callers' rounds.

### Round 4 (2026-12-07)

Branch from work/thiscall-windows 3ca6a585. Targets: `D:/lr2-work/round4-medium-stubs.csv`
(331 STUBs of 65-128 bytes at 50-99%), a thiscall/destructor sweep over all
STUBs, the unwritten static initialisers in `D:/lr2-work/round4-unwritten-game.csv`
and unlabelled .rdata constants. Scratch scripts in `E:\lr2-work\handmatch4\scr`
(`sites_sw.py` runs round 2's per-site sweep on a copy of the tree in 8 lanes,
`dtscan.py` lists retail's out-of-line destructor helpers, `rdscan.py` lists
diff lines that read an unlabelled .rdata address, `sd.py` single-file score
with the remaining diff, `tbl.py` dumps a retail table with names,
`rep.py` applies replacement specs, `fmtfix.py` formats only changed lines).
**Exact (non-STUB) 3235 -> 3260 (+25); compare.py 3260/6613 -> 3284/6613;
168 report rows up, none down.**
compare.py exit 0, compare_progress 3016/3016 and no report drops after each
batch; audit_swaps flags only `case` labels in the sweep commit (it rewrote
call expressions only, no statement moved).

Counts: item 1 (medium list) 10 exact (InitializePlatformServices,
RecordPeerState, StartMenuNetworkGame, EnqueueAudioCommentary, ConstructThePits,
GetDiskSensorHit, AIQuad::AIQuad, ApplyFoyerSceneSelection, FindAudioSource,
DequeueNetworkTextCharacter), plus ConstructGeneralStatic/Mobile 83 -> 92 and
three more of the list through item 4.
Item 2: the site sweep tried 819 call sites in 505 functions, kept 332;
146 functions rose, 5 to 100% (StopControllerCdTrack, PopControllerSceneStack,
NotifyFoyerStorySceneStarted, ReleaseSecondaryCarSelector, IsFoyerModeSelected).
dtor.py found nothing left; the only non-exact helper of that shape,
~ControllerStartupScene, matched with its table labelled. Item 3: 3
initialisers and their 3 thunks: the foyer scene actions file's unit axis
vectors. Item 4: 3 exact (FireWeapon, StartPitHum,
SetSecondarySelectionGridFont), UpdateValueLabel 77 -> 84, and two floats.csv
rows (GetModelDepthSortKey 88 -> 92, BergAIObject::PassTarget).

What worked:

- **File-scope float constants.** `mov reg, [.rdata]` where the draft has an
  immediate means retail read a `const float` variable (VC6 does not fold
  them). A `static const LegoFloat c_x = v;` with a GLOBAL marker at the
  retail address reproduces it; check with xref.py that only that file's
  functions read the address (many values have one copy per file).
- **Do not trust sweep_constants.py's float hits blindly**: four of its six
  were per-file `g_pi`/blend-time copies already paired through
  shared-constants.csv; labelling them as floats dropped eight initialisers
  to 0%. The drafts that read them (BuildRendererShellPacket,
  GetWheelSteeringRotation, LightningBolt::Initialize,
  StartCharacterIdleAnimation) should read `g_pi`/the header constants.
- Table-before-arguments (`DecompThiscallTable`, with a local for the table
  where retail loads it before an argument call) again fixed slot calls
  that a plain `DecompThiscall` made worse (RecordPeerState, the 5-argument
  m_processValue calls).
- Branch shapes as in round 3; `p_second[i] != p_first[i]` and a signed
  index for the inline name compare (FindAudioSource).

Skipped, with reasons:

- Sandy's 7.5/4.0 speech times: the constants go through the
  DecompThiscallFunctionVoid template, which loads them with fld/fstp
  instead of a dword copy (90 -> 88); left as literals.
- ConfigureModelShadow, GetControllerInputDevice: table form fixes the slot
  call but moves registers elsewhere (lower overall); reverted.
- ConstructThrusterMobile, ConstructWeapon, ConstructGeneral*: the bridge
  copies GameObjectType (round 2's reason); BeginMenuManagerChoice has 11
  arguments (the helpers stop at 6).
- RemoveAIQuad, ~SplineObject: retail calls the application slot where the
  fork deliberately calls ShouldBuildEditorModels.
- LeaveGamePauseObserver: retail calls a separate `mov [ecx+4], 0` body (it
  folds with SpatialLinkRegistry::ClearHead) for the mode reset.
- Initialisers: the rest of the list are shared header copies of files
  whose code is not recovered or went into an object already paired with
  another retail file (no true pairing exists), the npc text start-up pairs
  (behind accessor functions in other drafts), the 0x00570d00 object
  constructed with 0x0044e420 and the 0x00570b18 array loop.
- Register/scheduling-only diffs in the medium list (one store moved).

Behaviour changes: none. Every change is an equivalent rewrite (branch
order, comparison form, named constants with the same values, thiscall
bridges for the same calls).

### Round 5 (2026-12-07)

Branch from work/thiscall-windows b0e8163d. Targets: `D:/lr2-work/round5-targets.csv`
(508 STUBs at 75-99.99%), the GameObjectType-by-value constructors, thiscall
helpers above six arguments, and the four per-file `g_pi` readers. Scratch
scripts in `E:\lr2-work\handmatch5\scr` (`trysub.py` applies old/new text
blocks and scores the listed addresses, `conv.py` turns a NULL-EDX call into
a DecompThiscallFunction call, `bigargs.py` lists NULL-EDX calls with more
than six arguments, `fmt.sh` formats changed lines and fails on any
non-whitespace change, `incsort.py` puts a new include where clang-format
wants it, `genwide.py` generates util/decompthiscallwide.h).
**Exact (non-STUB) 3260 -> 3272 (+12 promoted, plus BeginMenuManagerChoice);
compare.py 3284/6613 -> 3296/6613.** compare.py exit 0 and compare_progress
3016/3016 after every batch.

**GameObjectType by value: real constructors (item B).** Retail's callers
build the type in the argument slot (`push ecx; mov ecx, esp; push 9; call
GameObjectType::GameObjectType`); a helper template cannot, it builds a
temporary and copies it (measured again: ConstructGeneralStatic 92 -> 83).
So the bases became real classes with real constructors:

- `FoyerModelRenderObject : GameObject, PhysicalLifecycleState`
  (foyermodelrender.h, 0x180 bytes; the lifecycle is a second base, which is
  why retail converts `this` with a null test before passing it to
  GameObject's constructor) and `CarDisplayModelObject` (moved to
  cardisplay.h).
- Allocation sites are `new T(type, template)`: VC6 emits retail's
  `operator new; test; call constructor` (the global operator new is the
  game's). ConstructGeneralStatic/Mobile exact.
- Derived classes whose layout was already known became real derived
  classes with constructors: BonusPickup, ThrusterMobile, DiskSensor (its
  `m_physical` member is now the inherited base, uses rewritten),
  RaceHudArrow, ExplosionBoulderObject (still exact). The `m_model[...]`
  placeholder arrays went away.
- Functions that still construct an untyped object in place (the weapon
  base `LegoWeapon::ConstructWeapon`, whose nine callers are weapon
  constructors written as functions; the pickups, award display, checkpoint
  and name object) use `DECOMP_CONSTRUCT(object, Class, (arguments))` from
  `util/decompconstruct.h`: an explicit constructor call with VC6 (retail's
  direct call, no null test), placement new everywhere else (clang-cl
  included). Placement new with VC6 adds a null test (ConstructWeapon 91 ->
  79), which is why the macro exists. Turn such callers into real
  constructors when their classes are recovered.

Exact: ConstructGeneralStatic, ConstructGeneralMobile, ThrusterMobile,
DiskSensor, BonusPickup, RaceHudArrow (with its two tables labelled),
ThePits::Construct, LegoWeapon::ConstructWeapon, ConstructWeaponPickupObject,
CarDisplayNameObject::ConstructCarDisplayNameObject (name field stored
first). The base constructors themselves are still far (FoyerModelRenderObject
31%, CarDisplayModelObject 24%): retail inlines the lifecycle and binding
set-up differently. ConstructGoldenBrickObject 83.3 -> 82.6 (its own store
order; the base call now matches).

**More than six arguments (item C).** `util/decompthiscallwide.h` (generated,
same forms as decomp.h for 7-10 arguments; its own header because decomp.h
moves LoadCharacterFaceTextures). BeginMenuManagerChoice (10 arguments to
InitializeMenuChoiceSelectorFromMode) exact; SetNpcTextManagerTextByName
55 -> 68 and ConfigureNpcTextBox +0.7 (InitializeNestedNpcTextBox); the
renderer's texture initialise slot +0.02. Not kept: ShowNpcHelpText and
SetNpcTextManagerText (both lower: the float argument goes through fld/fstp),
the secondary menu builder's choice helper and the font page upload (no
change).

**Per-file `g_pi` copies (item D).** BuildRendererShellPacket (`g_pi + g_pi`,
`g_pi / stacks`), GetWheelSteeringRotation, LightningBolt::Initialize and
StartCharacterIdleAnimation (`g_animationShortBlendTime`) read the header
constants; 3.14159274f and 3.14159265f are the same float, so no value
changed. StartCharacterIdleAnimation also re-reads the layer field after
each call as retail does: 53 -> 82.

**Item A (90%+ list).** Mostly register choice and store scheduling
(RestartBonusGame/BonusGameManagerBegin: one state store; BobBonusPickupModel,
the three CheckDirection: `lea` from another register; InitializeAudioPcmBuffer,
GetTriangleLowestVertex, GetRearWheelsLocalCentre, StaticSpatialGrid::Insert,
RemoveGoldenBrick, RemoveWeaponPickup: one load moved). Model locals and
inline-helper spellings did not move them; they are permuter material
(not run this round: it cannot share the build directory with the edit loop).
CreateNativeWindow had two size rows (131 and 132; the second counted the
padding nop): exact. UpdateFoyerSceneSubtitleAction (only the NULL EDX)
drops to 59 with the helper: its float argument is pushed as a raw dword in
retail.

Behaviour changes: none. `new T(...)` allocates and tests exactly as the
drafts did; the constructors run the same statements (the name object's
NULL store and the arrow's stores in retail's order, independent fields);
the constants have the same values.

Unrelated movements in the report: `RendererZeroPair::RendererZeroPair`
(0x004239f0, 40 -> 0) is the identical-code fold of
SecondaryMessageBox::Construct and the zero-pair constructor; which copy the
linker keeps moved with the layout, so reccmp no longer finds the annotated
line. SecondaryManager::Initialize 40.56 -> 40.16 (unchanged source).

### Round 6 (2026-12-07)

Built on round 5's tip 94cc6078. Scratch in `E:\lr2-work\handmatch6\scr`
(round 5's helpers plus `ed_*.py`, the edit scripts of this round, and
`tblcheck.py`, which finds the table a function stores and compares its
slots with retail's by name). Builds with `--jobs 2`.
**Exact (non-STUB) 3272 -> 3276 (four new exact functions); compare.py 3296/6613 -> 3300/6613.**
compare.py exit 0 and compare_progress 3016/3016 after every batch;
portable_check clean (clang-cl 573/576 with the usual three DirectShow
header failures, avr32-g++ 511/576, no game-code failure).

**Permuter (item A).** Run on a copy of the tree with its own build
(`E:\lr2-work\handmatch6\permtree`, work folder `...\perm`), four workers
at idle priority, three minutes per function, over the 169 functions at
90-99.99%. Stopped after 100 of them (97 searched, three skipped by a
parse error: `unclosed bracket` in 0x004f26b0, 0x004f06f0 and
InitializeAudioPcmBuffer), 60,821 attempts in 48 minutes: one gain.
CollisionTriangleArrayView::CollectTriangleArraySphereContacts (0x004fb2c0)
93.7 -> **100**: retail sums the z and x terms of the plane distance first
and adds the y term last (`y + (z + x) - d`; float addition is
commutative, so the value is the same). Of the permuter's diff only that
expression was needed (its loop and condition rewrites were dropped). The
other functions of the band gave nothing, as in round 4's run: they differ
in register choice that statement-level rewrites do not reach.

**Weapon constructors (item B).** `LegoWeapon::ConstructWeapon` is now
LegoWeapon's constructor: LegoWeapon derives from FoyerModelRenderObject
(the physical state is the second base). The weapon classes with array
members became real classes with real constructors, built with `new` in
CreateAllWeapons (`NEW_WEAPONS`, still exact): WeaponNemesis (new
weaponnemesis.h), WeaponBloodhound, WeaponCorkscrew, WeaponIcespikes,
WeaponOilslick and WeaponSlizer (moved to headers). Their `m_physical` /
`m_body` members are the inherited base now: field reads go straight
through the derived pointer (`slizer->m_linearVelocity`), the pointer
through `LegoWeapon::GetBody()` (`this + 0x58`; a base-class conversion adds
a null test, and so does `&static_cast<Base&>(*this)` in VC6).

What made them match is the arrays. Retail builds each quad corner with an
empty constructor that is not expanded in line (0x00409190, the folded
`return this`), so every array of corners goes through the compiler's
array constructor helper (0x00401020), once per quad, after the quad's
packet header stores. In source: `ExplosionQuadCorner()` declared in the
class and defined (empty) in effectexplosions.cpp, `ExplosionQuad() :
ExplosionPacketHeader(2)` (the header's constructor stores the kind and
the zero word at +0x08). The burst triangles use kind 0; the ice spike
shards call an out-of-line header constructor (0x00485d00, now
`IceSpikeShardHeader`, exact); the oil slick's quad has corners whose
texture coordinate pair is the object with the empty constructor (an array
of one, so one helper call per corner; `TexturedQuad`). Clouds use the same
oil-slick shape (CloudsQuad, not changed).

| Function | Before | After |
| --- | --- | --- |
| WeaponOilslick::WeaponOilslick (0x00488970) | 27.6 | 100, promoted |
| IceSpikeShardHeader::IceSpikeShardHeader (0x00485d00) | - | 100 (new annotation) |
| WeaponBloodhound::WeaponBloodhound (0x00481910) | 20.0 | 97.9 (also `g_pi * (1 / 180)` read from memory) |
| WeaponIcespikes::WeaponIcespikes (0x00485c90) | 18.2 | 97.0 |
| WeaponSlizer::WeaponSlizer (0x0048b850) | 14.3 | 96.9 |
| WeaponNemesis::WeaponNemesis (0x00486b90) | 10.5 | 96.0 |
| WeaponCorkscrew::WeaponCorkscrew (0x00483a50) | 17.8 | 93.8 |
| ExplosionRing::ExplosionRing (0x00473b80) | 7.1 | 61.5 (retail expands the element base constructor) |

The remaining difference in all of them is one instruction: retail pushes
the corner array's address after the quad's first store (`push fn; push 4;
push 0x18; mov [edi], 2; push esi; mov word [esi - 8], 0; call`), VC6 here
pushes it before both stores. Member initialisers, a header base class,
body stores in either order: no change. Not resolved.
ExplosionRing/ExplosionBoulder would gain from an inline ExplosionElement
constructor (Ring 92.9, Boulder 75; Boulder 100 with its table labelled),
but EffectExplosions::Initialize (draft, 50%) then expands it as well and
the exact out-of-line copy (0x00473aa0) disappears: not kept.

**Pickups and award display (item B).** BonusVortex, GoldenBrick and
WeaponPickup derive from CarDisplayModelObject (their `m_transform`
placeholders went away) with real constructors; the factories `return new
T(p_template)`. The vortex quads and vertices got constructors like the
weapon quads, and the vortex's first three fields are member initialisers
(retail stores them before the quads are built): 19 -> 92 (push order, and
its two tables are not labelled). GoldenBrick unchanged at 82.6 (retail
uses a second zero register for the shard models; member initialisers for
the first five fields did not change it). The award display
(ConstructAwardDisplay, 0x00439120) is a real class whose inline
constructor is expanded in its factory: **exact**. It needed its own
transform table (0x00530ae0, slot for slot the placed model's
0x0053529c, now labelled, with CarDisplayModelTargetDestroy made extern),
its dispatch table labelled (0x00530b30), the kind read before the flag
store, and the type built from class 9 instead of the constant 0x900 (the
same value). Not converted: CarDisplayNameObject (cardisplaybrick.h is
included by cardisplay.h, so it cannot derive from CarDisplayModelObject
without moving the class), the checkpoint and pits model (TrackModelObject
names the transform fields itself), and the three weapon constructors
that are already exact as functions (shockwave, stealth, thunderball; they
call the LegoWeapon constructor through `DECOMP_CONSTRUCT`).

Behaviour changes: none intended. Every constructor runs the same stores
as the draft (the quad packet words now from their constructors; the
vortex fields before the quads, which do not overlap them). Two differences
from the draft, both matching retail: the award display now points its
transform target at its own table, whose 20 slots are the same functions as
the table the base constructor installs (checked against the PE), and the
weapons are allocated with `new` (the game's operator new, same size and
null test). Worth a look in game: weapons (all nine kinds are created at
race start; firing the nemesis, bloodhound, corkscrew, ice spikes, oil
slick and slizer draws the quads and triangles built here), the bonus
vortex, golden bricks, weapon pickups and the foyer award stands.

Report noise: the library line reads 294/334 after the full build (294/335
before): CMemAllocator::Free (0x0049f290) shares the empty `ret` body with
ApplicationNoOp and the other no-ops, and the identical-code fold's
representative moved from renbase.obj to applicationruntime.obj, so reccmp
no longer pairs that library row (incremental builds also flipped it
between 293 and 295 exact); RunGameInstance
82.08 -> 81.56 is a function-pointer name (`FUN_004c32b0(2)` vs
`(unsigned int)`), not a code change; the CBaseRenderer/CBaseVideoRenderer
vtable rows move with the same folding.

### Round 7 (2026-12-08)

Built on 07b3c0f1. Scratch in `E:\lr2-work\handmatch7` (`scr` holds round
6's helpers plus `leascan.py`/`addscan.py`, which list changed blocks where
retail has `lea reg, [x + off]` and ours `add reg, off`; `objshape.py` and
`objhelpers.py`, which rewrite a file's transform helpers to the shape below
and print every function's single-file score change; `mini\cl.py`, which
compiles a small test file with the VC6 flags and writes a listing).
Builds with `--jobs 2`, permuter with two workers at idle priority.
**Exact (non-STUB) 3276 -> 3291 (15 promoted); compare.py 3300/6613 -> 3315/6613.**
compare.py exit 0 and compare_progress 3016/3016 after every batch;
portable_check clean (clang-cl 573/576 with the three DirectShow header
failures, avr32-g++ 511/576, no game-code failure).

**Cluster A, the quad packets: solved.** Retail stores the packet kind,
pushes the corner array and only then clears the word at +0x08. A small
test file (`mini\a.cpp`..`d.cpp`, the quad shape in isolation) reproduced
our order for every form round 6 tried and for member order, a header
member instead of a base, an `inline` constructor defined outside the
class, a wrapper struct around the array and signed types. The one change
that gives retail's order: the +0x08 word is a member object with its own
constructor. VC6 builds the base's members (the kind by member
initialiser, then the flags object's constructor) and schedules the push
between the two stores. So the header is now
`ExplosionPacketHeader(kind) : m_unk0x00(kind) {}` with a
`QuadPacketFlags m_flags` member (render/draw/quadpacketflags.h: the
flags word DrawQuadPacket tests for 0x80, cleared by its constructor), and
the bonus vortex quad uses the same type. A trivial vs non-trivial
destructor and `eh vector constructor iterator` do not come into it:
retail's helper takes four arguments, the plain iterator.

| Function | Before | After |
| --- | --- | --- |
| WeaponBloodhound::WeaponBloodhound (0x00481910) | 97.9 | 100, promoted |
| WeaponNemesis::WeaponNemesis (0x00486b90) | 96.0 | 100, promoted |
| WeaponSlizer::WeaponSlizer (0x0048b850) | 96.9 | 100, promoted |
| BonusVortex::BonusVortex (0x004395b0) | 92.5 | 100, promoted (its two tables 0x00530c00 / 0x00530bb0 labelled; their datacmp lines only name retail functions that have no annotation) |
| WeaponCorkscrew::WeaponCorkscrew (0x00483a50) | 93.8 | 96.9 |
| WeaponIcespikes::WeaponIcespikes (0x00485c90) | 97.0 | 97.0 |
| ExplosionRing::ExplosionRing (0x00473b80) | 61.5 | 65.4 |

Corkscrew and ice spikes now differ only in where `pop edi` goes (retail
right after the loop, ours after the two table stores); both have one more
store after the kind (the trail texture, the shape-ready global) than the
exact ones. Store order and declaration changes did not move it.

**Cluster B, and the same shape elsewhere: "body as `this`, table through
the object".** Retail's in-line slot calls on an object's physical part
(+0x58) compute the part as `this` first (`lea ecx, [eax + 0x58]`) and read
the table from the object again (`mov eax, [eax + 0x58]`); our helpers read
the table through the part (`add ecx, 0x58; mov eax, [ecx]`). The source
form that gives retail's code:

```cpp
PhysicalLifecycleState* body = GetObjectBody(p_object);
return DecompThiscall(&GetObjectBody(p_object)->GetTransformDispatch()->m_position, body);
```

(the same pointer twice; VC6 does not merge them). Applied as
GetObjectPosition/Rotation/Orientation in the four AI files, MobileDispatch
in legonormalracer.cpp, ClearObjectMotion in legocar.cpp, and inside the
existing helpers of bonuspickup.cpp, bonusgamemanager.cpp,
controllercamera.cpp, effectexplosions.cpp (boulder position),
charactervisualmodes.cpp and GatherAIObjectNeighbours. Exact: the three
CheckDirection copies, ClearLegoCarMotion (also its NULL-EDX slot call
converted), SetLegoNormalRacerOrientation, BobBonusPickupModel,
SandyBonusGame::FinishDelivery, CharacterVisual::SetCharacterVisualPosition
and CharacterVisual::SynchronizeHead. Retail does not use the shape
everywhere: SynchronizeCharacterBody and the selection animation read the
position slot through the transform (SetTransformPosition keeps that form),
so measure each call site. Rises: ExplosionBoulderDraw
75 -> 94.7, CarAIObject::SwitchingToAIControl 62 -> 75, about twenty AI/taxi
drafts by 1-5 points; two AI ReturnToRoute drafts fall by 0.13. Files where
it changed nothing were left alone (charactervisualbody, selectiongridmenu,
terrainocclusion). `addscan.py` lists about forty more drafts with the
pattern, mostly at 50-70% where it is one difference among many.

**Cluster C: left.** The two static initialisers and the joystick effect
are not source-shape problems:
- g_menuInputTranslations (0x00414b00): retail passes 0x004154d0 as the
  element constructor of the language array. That function is
  `mov word [ecx], 0; mov word [ecx + 2], 0; ret`, with no `mov eax, ecx`,
  so it is not a VC6 constructor (every constructor form tried, implicit
  ones included, returns `this`), and it is not in the function inventory.
  Annotating our copy would not make the bytes agree.
- g_menuInputMode1Names (0x00413310): retail's in-line budget runs out at
  entry 82, ours two entries later; not reached by source changes here.
- JoystickEffect::JoystickEffect (0x004ec680): the only difference is the
  call to BuildSquareDescription, a NULL-returning body that our linker
  folds into IsApplicationDevelopmentMode and retail keeps separate.

**Permuter (item D).** Remaining 90-99.99% band on a fresh copy of the tree
(`E:\lr2-work\handmatch7\permtree`, state seeded with round 6's finished
functions), three minutes per function. The parser now treats the branch of
`#if LR2_PLATFORM_LAYER` that VC6 never compiles as one opaque token
(tools/fork/permuter/cparse.py), so the three functions that failed with
`unclosed bracket` in round 6 (FindCompletedAudioRead,
CanStopStereoAudioBuffer, InitializeAudioPcmBuffer) were searched (no gain).
77 functions (the 66 round 6 did not reach plus the three), 36,639 attempts
in 57 minutes with two workers. Gains: AudioService::InitializeAudioSources
and InitializeAudioDevices 92.9 -> **100** (reduced by hand to the needed
part: the counter declared before the record pointer; for the devices the
pointer in the `for` initialiser), and InterpolateHMapPoints 91.6 -> 92.4
(a declaration shuffle; not kept). Everything else: no gain, register
choice again. `permuter one` on the corkscrew and ice spike constructors
finds nothing to mutate (their bodies are three stores).

Behaviour changes: none. The packet header and vortex quad store the same
values in the same places (the flags word's upper half stays unwritten, as
before); every changed slot call passes the same `this` and reads the same
table (object + 0x58 both times); the audio loops run the same iterations.
Worth a look in game: weapons (bloodhound, nemesis, slizer, corkscrew, ice
spikes are built at race start and draw these quads when fired), the bonus
vortex, the computer drivers' wrong-way check (car, berg and mech AI turn
round after 1.5 s going the wrong way), AI steering in general, the car
reset that stops all four wheels, racer orientation snaps (restarts,
teleports), bonus pickups bobbing, the sandy taxi bonus game (passenger
delivery), the follow camera, boulder trails, the minifigure following its
car and in the character selection screen (position, head), and audio
start-up.

### Round 8 (2026-12-08)

Built on de268ae2 (round 7's tip). Scratch in `E:\lr2-work\handmatch8`
(`scr` holds round 7's helpers plus the new ones below; `spec\*` the
generated rewrites and their `greedy.log`). Builds with `--jobs 2`; the
greedy runs compile one unit at a time.
**Exact (non-STUB) 3291 -> 3311 (20 promoted); compare.py 3315/6613 -> 3335/6613.**
compare.py exit 0 and compare_progress 3016/3016 after every batch;
portable_check clean (clang-cl 573/576 with the three DirectShow header
failures, avr32-g++ 511/576, backends 31/31, no game-code failure).

New helpers (scr):
- `tryfile.py SPEC [--keep] [--files a,b]`: scores every function of the
  files a spec touches (or the extra files) before and after, prints the
  changes and their sum.
- `greedy.py SPECDIR`: applies each `NNN.spec` (falling back to `NNNb.spec`
  when it does not compile), keeps it when the file's scores rise in sum and
  no function falls by more than 0.3 points; kept specs build on each other.
- Generators for greedy: `autoshape.py` (round 7's body-as-this shape),
  `nullslot.py` (slot calls with NULL EDX), `nullbridge.py` (bridge calls
  with NULL EDX), `heapfirst.py` (the heap-first shape below).
- `diffclass.py REPORT [--lo --hi] [--list CLASS]`: the classifier.
- `nulledx.py REPORT`: for the nulledx class, which call follows our extra
  `xor edx, edx` (a slot, or which bridge) and how often.

**Task 1, round 7's object shape on the addscan list.** addscan.py now
lists 25 drafts (most at 50-70%, where it is one difference of many);
autoshape.py found 16 more sites of the `X = Getter(obj);
DecompThiscall(&X->...)` form. Measured per site and kept where better:
LegoCar::GetRearWheelsCentre 62.0 -> 78.3 (new ObjectPosition helper),
UpdateWorldRainSystem 67.9 -> 68.7 and UpdateWorldSnowSystem 48.5 -> 49.2
(rotation only; the position form lost), LaunchWeaponSlizer 58.5 -> 59.4,
LegoRacer::Update 64.6 -> 65.2 (the rotation site; the position site lost),
EjectSandyPassenger +0.2 (new GetObjectRotation helper). ExplosionBoulder
::Launch lost with either form and the legocar helpers as thiscalls were
mixed (-1.3 in sum): left. The rest changed nothing.

**Task 2, the classifier.** diffclass.py reads the report's changed blocks
(retail rows vs ours) for each STUB at 75-99.99% and gives it one class:
`order` (same instructions, other order), `reg` (same after renaming
registers), `offset` (same after also normalising numbers: frame layout,
displacements, raw static addresses), else the first tag that applies to
the residual (the instructions only one side has): `nulledx` (our extra
`xor edx, edx`), `leaadd`, `ret`, `calltarget`, `fconst`, `stackadj`,
`load`, `store`, `branch`, `fpu`, `other`. On round 7's report:

| Class | Functions | Mean score | Residual <= 4 | Any-tag count |
| --- | --- | --- | --- | --- |
| order | 67 | 91.9 | 67 | |
| reg | 33 | 87.3 | 33 | |
| offset | 34 | 88.0 | 34 | |
| nulledx | 56 | 84.8 | 11 | 56 |
| leaadd | 26 | 83.0 | 1 | 35 |
| ret | 73 | 83.0 | 10 | 90 |
| calltarget | 33 | 83.2 | 8 | 77 |
| fconst | 11 | 83.8 | 2 | 21 |
| stackadj | 56 | 83.4 | 9 | 176 |
| load | 25 | 84.2 | 5 | 121 |
| store | 8 | 87.7 | 2 | 79 |
| branch | 44 | 86.3 | 12 | 236 |
| fpu | 11 | 85.9 | 2 | 87 |
| other | 14 | 87.0 | 9 | 24 |

(491 functions. `ret` is mostly a duplicated vs shared epilogue, a branch
shape, not the calling convention.) After the round: nulledx 50, the rest
within one or two.

`nulledx` was picked as the class with a clear source cause: our call
passes NULL for EDX where retail's is a plain thiscall. nulledx.py splits
it: 166 calls are dispatch slots, the rest direct calls of `__fastcall`
bridges (GetSecondaryProgressLayoutPosition 39 times, GetFoyerSceneRandomUnit
16, UpdateScheduledPathPoint 5, ...). Small test files (`mini\n1.cpp`,
`n2.cpp`) settled the source forms:
- A **real member function** call gives retail's code exactly (no EDX, the
  float argument moved as bits with `mov`).
- `DecompThiscallFunction(&Bridge, obj, x)` drops the `xor edx, edx` too, but
  a float argument goes through the template parameter by value and comes
  out as `fld`/`fstp`; and the template is an in-line expansion, so in a
  large caller it uses up VC6's inline budget (round 17/18) and the
  caller's other in-line helpers start being called. That is why round 19
  saw direct calls get worse with it, and why the greedy pass over all 461
  bridge sites kept only 19.
So bridges called often were made members, with every caller changed:
NpcTextManager::SetTextByName, FoyerSceneEventPrefix::SetAnimation and
SetFaceState, RaceHudPositions::GetPosition (0x0042dd40, still exact; the
39 race HUD calls), GameFloatRandom::NextUnit (0x0043bcb0, 40 calls) and
SecondaryManagerMediaState::GetFoyerInputMask. Exact: the three foyer
scene action updates, RaceHud::UpdateRaceHudBestLapMessage. The race HUD
drafts rise by up to 3.6, the random-number callers move by +-2 (one
draft, UpdateFoyerSceneEntry, falls 33 -> 25 by alignment: its calls are
the same, retail's code order differs). Then the generated passes:
nullslot.py over the 156 slot sites (17 kept: GameController::Remove
35 -> 54, CreateFrontendMenuWidgets 37 -> 50, Initialize 40 -> 45, ...) and
nullbridge.py over the 461 bridge sites (19 kept, FoyerSceneResourceUpdate
91 -> **100**, AwardDisplay::IsAwardEarned 42 -> 52, CarAIObject::UpdateLane
57 -> 60).

**The pattern the class sample turned up: fetch the heap first.** In the
`order` class, RemoveGoldenBrick differed only in `GetMemoryHeap()` being
called before the argument load. VC6 compiles `GetMemoryHeap()->Free(x)`
argument first; with the heap in a local (`MemoryHeap* heap =
GetMemoryHeap(); heap->Free(x);`) or behind an in-line accessor it calls
GetMemoryHeap first, as retail does at most sites (`mini\o1.cpp`; an
in-line `FreeMem(p)` wrapper does not, the argument is already
evaluated). heapfirst.py + greedy over 157 sites: **55 kept, 13 exact**
(SecondaryBrickBuilder::FreeGrid, SecondaryCarCollisionStore::Release,
SecondaryManager::ReleaseLocalizedMenuResources, RemoveGoldenBrick,
ShutdownWorldSnowSystem, GtcBlockCache::~GtcBlockCache,
ModelResourceReferences::Allocate, LocalizedStringTable::Release,
RemoveSteamPoint, FoyerAnimationPlayer::~FoyerAnimationPlayer,
SpatialPairList::Initialize, ReleaseTriangleCandidates,
CollisionCompoundTriangles::Clear) and big rises (ReadModelCollisionChunk
73 -> 93, RemoveWaterCourse 70 -> 87, ShutdownWorldRainSystem 88 -> 96,
TerrainOcclusion::~TerrainOcclusion 73 -> 89). Sites in the same scope
after the first one failed to compile (the local is redeclared) and were
left; a second pass that reuses the local, and the same shape for other
getters (`GetAudioService(1)->...`), are the obvious next steps.

**Task 3, the playtest fixes, behaviour unchanged.**
- SecondaryManagerMediaState::HasActiveSlot (0x0042b2c0) 66.7 -> **100**:
  retail indexes `m_slots[index]` in place with a signed counter (the
  pointer steps by 0x10) instead of calling GetSlot; still tests the change
  masks (+0xc, then +0x4).
- GetFoyerInputMask (0x0042b330) 58.2 -> **100**, same change; still ORs
  the held button bits (+0x0) of slots 0-2. Now a member of
  SecondaryManagerMediaState (its three callers changed).
- StartLightsManager::LoadSounds (0x0040f7e0) 36.5 -> 59.8: retail builds
  each static template with the template constructor in place; the
  constructor now takes `p_positional` (default 1) and the countdown passes
  0, so +0xd8 stays 0. The rest is raw addresses of the unlabelled statics
  and four of the eleven zero words stored from a register (making the
  other seven floats was tried: worse everywhere).
- MoveCarWheel (47%): the slot pass found nothing (its NULL-EDX slot call
  as a thiscall: -0.1). It reads the up axis as before; not changed.

Noise to know about: the library count reads 293 instead of 294 in some
builds and the two DirectShow vftables move by 2 points. Both come from the
harness's /OPT:ICF: CBaseVideoRenderer::OnDirectRender stores a function
pointer whose folded copy in our build is sometimes named InitializeWeapon.
Nothing in the library changed.

Behaviour changes: none intended. Member functions replace bridges with
the same body and callers; slot and bridge calls pass the same `this` and
arguments; the heap-first rewrite only moves the GetMemoryHeap call before
plain field reads (no kept site has a call in its arguments). Worth a look
in game: the start-line countdown sounds ("3 2 1 Go", still at full
volume), the GAME SAVED box and other message boxes closing on a fresh
press only, cutscene fast-forward (Enter) and skip (Esc), scene subtitles,
actor animations and faces in foyer cutscenes, race HUD layout (best lap
message, map, power bar, target, weapons), random effects (explosions,
shockwave, clouds, snow, shooting stars, steam, waterfall, track pickups,
wheel ice, character dust), the bonus games (arctic float text, sandy
passenger ejection), menus and the car builder (front-end widgets,
selection grid, collision store), shutdown/free paths (world, terrain,
occlusion, rain and snow, steam point, water course, models, strings,
GTC cache, animation player, recording service, renderer resources), AI
lane changes and the bonus AI looking for the player, and world loading.

### Round 9 (2026-12-08)

Built on 5946cb12. Scratch in `E:\lr2-work\handmatch9` (`scr` holds round
8's helpers plus the new ones below; `spec\*` the generated rewrites).
**Exact (non-STUB) 3311 -> 3330 (19 promoted); compare.py 3335/6613 ->
3354/6613 ("Verified 2546 implemented FUNCTION claims: 2525 exact" ->
"2565 ...: 2544 exact").** compare.py exit 0 and compare_progress 3016/3016
after every batch; portable_check clean (clang-cl 573/576 with the three
DirectShow header failures, avr32-g++ 511/576, render without the SDK
104/104).

New helpers (scr):
- `ps2types.py` (+ `ps2types_lib.py`): demangles the CodeWarrior names in
  research/ps2-symbols/ps2-name-map.csv (`Name__<n>ClassF<args>`, `C` before
  `F` for a const member; no return types) and compares the parameter list
  with each paired STUB's declaration. Output `ps2types.txt`.
- `gensign.py`: greedy specs for the sign/width mismatches.
- `greedy2.py`: greedy over several blocks per spec; when a symbol's
  signature changes it finds the function again by its mangled-name prefix
  (single-file scoring otherwise loses it and reads 0).
- `ecxscan.py REPORT`: STUBs that are free functions in our source but whose
  retail body reads ECX at entry (and is a class method on PS2).
- `memberize.py` / `mz.sh`: turns a free `__fastcall (T*, void*)` bridge
  into a member and rewrites its callers.
- `genflags.py`: specs for the in-line GameObject flag helpers.
- `getterfirst.py OUTDIR [--multi]`: round 8's heap-first shape for
  GetMemoryHeap / GetFileManager / GetGameManager / GetSystemClock, also for
  statements that wrap over two lines and reusing an existing local (`NNNb`).
- `tailscan.py REPORT`: functions where retail calls X and returns but ours
  tail-jumps to X (X should be a member), and the reverse.
- `mini\cl.py`: compiles a small file with VC6 /O2 /Ob1 and prints the code.

**Task 1, PS2 parameter types.** ps2types.py on the STUBs that have a PS2
pair:

| Mismatch | STUBs | Outcome |
| --- | --- | --- |
| ptr-vs-ref | 206 | code-neutral in VC6; not changed |
| sign | 181 | greedy over 173 specs: 1 kept (CreateTextureResource, +0.35) |
| class-vs-scalar | 102 | mostly our `GameObject*` for a PS2 class; see free-vs-member |
| const | 79 | neutral; not changed |
| void-vs-type | 28 | our `void*` for a PS2 class pointer; neutral |
| argcount | 26 | almost all mispairs or PS2-only arguments |
| ptr-sign | 23 | neutral |
| const-member | 22 | neutral |
| int-vs-float | 20 | the elapsed-time arguments: LegoFloat kept where it removed a reinterpretation (UpdateNpcTextManager exact, CarDisplayNameUpdate 79.8 -> 93.5) |
| free-vs-member | 16 | the real wins: see below |
| int-vs-ptr | 13 | address-as-integer arguments; left |
| ptrdepth | 8 | mispairs |
| width | 2 | ToggleGameObjectFlag takes a LegoU8 bit (CheckPoint::Construct +2.7) |
| member-vs-free | 2 | left |

Free-vs-member (with ecxscan.py): where PS2 has a class method and retail
reads ECX at entry, our free `__fastcall` bridge became a member, callers
changed. LegoMechRacer::SetAction and LegoBergRacer::SetAction (exact; Berg
as a switch with case 10 and a default), LegoMechRacer::ReleaseSounds (exact,
the six releases unrolled through `CharacterFootstepAudioState` at +0x304),
the walking bosses' UpdateStanding / UpdateWalking / SetupFootsteps (+5 to
+9 each), CarDisplayNameObject's three state functions (all exact),
RaceHud::ClearRaceHud (exact, PS2 cHUD::ClearHUD), StoryManager
::GetFoyerTarget (12.5 -> 29.8), Vector3::KeepMinimum / KeepMaximum (exact),
Terrain::UpdateLodMetrics (65.3 -> 75.5), GamePauseObserver::Unregister
(ReleaseGamePauseObserver exact) and LegoRacer::FreezePlayer (exact).
TerrainObject::ComputeTileBounds fell 55.1 -> 50.0 as a member; kept, as
retail's convention is the member one.

**Task 2, getter first, pass 2.** getterfirst.py found the single-line sites
round 8 missed, the two-line ones and those where a `heap` local already
exists. Exact: GlobalOverlayGlyphReplacementManagerView::Release,
RemoveLegoWorld, RendererVertexStorage::ReleaseReference,
RendererIndexStorage::ReleaseReference, BrickManagerInitialiseGrid. Rises:
FoyerAnimationController::Initialize 80.9 -> 93.3, the FoyerAnimationPlayer
constructor 34.6 -> 55.6, ModelSkin 75.7 -> 82.6, DisplayRenderer
::ShutdownResources 80.8 -> 89.7, DestroyStaticDisplayRenderer 40.4 -> 52.3,
WinFile::Open 27.1 -> 32.2 (GetFileManager). GetGameManager and
GetSystemClock sites changed nothing.

**Task 3, classes.** diffclass.py on the batch-2 report: order 68, reg 32,
offset 35, nulledx 52, leaadd 27, ret 71, calltarget 36, fconst 11, stackadj
53, load 25, store 8, branch 45, fpu 11, other 15 (489 functions).
- `ret`: a test file (`mini\t1.cpp`) shows VC6 tail-jumps (`jmp X`) only
  to non-member callees (`__fastcall`, `__cdecl`, `__stdcall`); a call of a
  thiscall member is always `call X` + epilogue. So retail's `call X; pop;
  ret` where ours is `jmp X` means X is a member (tailscan.py). This is
  how ClearRaceHud, Unregister and the CarDisplayNameObject functions were
  found.
- Flag tests (`mini\f1.cpp`): VC6 compiles an in-line `(m_flags & f) != f`
  with a constant `f` as `and edx, f; cmp dl, f`, a byte compare. Retail has
  it for flag 8 (hide/show) and flag 4 (set/clear): those are in-line
  helpers, now `game/objects/gameobjectflags.h` (HideGameObject,
  ShowGameObject, SetGameObjectFlag, ClearGameObjectFlag), used at 26 sites
  (InitializeThePits exact, SetWeaponPickupState 59.8 -> 81.5,
  ActivateFoyerSceneEvents 70.2 -> 80.0, FoyerManagerSetBossGate 34.3 ->
  56.6, SelectionGrid::HideSecondarySelectionGrid 74.8 -> 83.5).
- `stackadj`: BrickManagerInitialiseGrid was the heap-first shape.
- `order`: RestartBonusGame (98.8) and BonusGameManagerBegin (98.1) differ
  in the store order around FreezeRacer. ApplyFoyerSceneStateMode was
  LegoRacer::FreezePlayer: as a member that reads the table for each call
  it is exact, but the callers' order did not move (FreezeRacer was already
  an in-line expansion of the same call), and swapping the statements loses
  1.2. Left.

Tried and left: removing CarDisplayNameUpdate's repeated flag test (-3.8);
LegoBergRacer::ReleaseSounds as a member (no change); the sign changes of
the other 172 specs (neutral or worse). RunGameInstance moved 82.1 -> 81.6
(alignment of the callers).

Behaviour changes: none intended. The flag helpers leave the same flag
state; getter-first only moves a GetMemoryHeap / GetFileManager call before
plain field reads; members replace bridges with the same body and `this`.
Type changes: UpdateNpcTextManager and CarDisplayNameUpdate take LegoFloat
where the body already read the argument's bits as a float;
CreateTextureResource's create mode and reference type are LegoS32 (all
callers pass small constants, and the reference type is still truncated to
LegoU16 when stored); ToggleGameObjectFlag's bit index is LegoU8 (it was
already masked with 0xff). The playtest fixes (HasActiveSlot,
GetFoyerInputMask, StartLightsManager::LoadSounds, MoveCarWheel,
MapPosition, HandleKeyboardInput, EnsureSprite) were not touched. Worth a
look in game: the Mech and Berg boss races (walking, footstep sounds,
actions), the car builder's held bricks, the race HUD clearing at the end
of a race and on leaving to the foyer, the foyer story target and scenes,
terrain detail switching, pausing, NPC text boxes timing out, the car name
labels in the builder, weapon pickups and weapon initialisation, the racers
freezing at race start, end and in battle and bonus games, and the free
paths (world, renderer buffers, terrain, shadows, animation players, model
skin, file open).

### Round 14 (2026-12-09): templates from constructors, GameObjectControl

Built on the census branch 6afb207b (2603 exact). Scratch in
`E:\lr2-work\handmatch14`. `scr` holds round 13's helpers, the census
`net.py`, and:
- `newexact.py`: functions that changed against `base.json`, and STUBs now
  at 100%.
- `vci.py [ours]`: `vector constructor iterator` call sites with the
  element constructor, size and count.
- `vt\cc.ps1 FILE.cpp`: compile a test TU with VC6 to a listing.

Every change was measured over the whole compare with `net.py` and kept
only with net exact >= 0, net matched bytes > 0 and no exact function lost.

**Exact (non-STUB) 3413 -> 3422 (+9; 9 promoted). compare.py "2603 exact"
-> "2612 exact". Exact bytes +3,205 (about 144.3 KB -> 147.5 KB), matched
bytes +3,152.** compare.py exited 0, compare_progress stayed 3016/3016, and
portable_check and check_scene_dispatch were clean after every batch.

Exact: InitializeGameControllerTemplate, TextBoxManager::Initialize,
the global overlay and global pause constructors, BoulderSpitter,
ShootingStars, Sea, WorldRain and WorldSnow constructors.

Rises: Clouds ctor 42 -> 95 (float local slot order left), WaterFall ctor
21 -> 79, AISupervisor AddAISupervisorObject 72 -> 95, SteamPoint ctor
53 -> 67, CreateCamera 44 -> 64, WaterSheet ctor 32 -> 57.

Patterns:
- **Templates come from GameObjectTemplate's constructor.** Retail writes
  `GameObjectTemplate t(flags, CharBuffer24("Name"))`; the default names
  ("NoName", "") are built right to left. Default-constructing and then
  assigning adds CharBuffer24() calls and copies.
- **A 13-dword copy from a stack temporary** is a derived template type
  (PS2 sInitXxx) initialised from a base temporary:
  `EffectsManagerTemplate t(GameObjectTemplate(2, CharBuffer24("...")))`
  with `X(const GameObjectTemplate& p) : GameObjectTemplate(p) {}`.
  Managers taking a plain sInitCObject* build it in place.
- **Default-constructed effect templates** (the copy in each effect object)
  are either `m_base(0)` or `m_base(GameObjectControl().m_value)`.
  GameObjectControl (PS2 cObjectControl, `gameobjectcontrol.h`) is the
  out-of-line ten-argument constructor at 0x00404150 that packs the
  object flags (bit 3 hidden, 0x400000 owned, 0x800000). Members that are
  CharBuffer24/CharBuffer128 in the template must be declared so, or the
  default constructor misses their calls (WaterSheet's two paths).
- `DECOMP_CONSTRUCT` replaces placement new where retail has no null test.

Tried and not kept:
- **vector constructor iterator** (the 8-byte x2 pairs at sprite settings
  +0x30, 18 sites): VC6 expands the iterator in line at top level, even
  inside an inline constructor, and calls it only for an array nested in
  another array's element constructor (`struct R { P pos[2]; }; R r[1];`).
  No declaration of the settings struct reproduced retail's calls; the
  AllocateSprites trial went 47.0 -> 47.9 at best, and was reverted.
- CreditsInitText: making CreditsLine::Create inline (retail expands it
  for the first 43 lines) got 43 extra calls but the function fell
  5.8 -> 2.2; the draft's style set-up differs first (retail builds three
  styles with iterators and spilled float temporaries).
- NextUnit in line (net -536), InitializeHeader in line or as a
  constructor (InitialiseGeneric 61.8 -> 58.8; the out-of-line copy is
  used by retail's pool loop and the exact copy is lost),
  ShowSecondaryCarHelp in line (UpdateSecondaryCarSelection 29.4 -> 24.7).
- The pool template in CreateInGameManagers through a full constructor
  (65 -> 56).

Behaviour: none intended. Placement new became DECOMP_CONSTRUCT for the
global overlay and pause managers (static storage, never NULL); the text
box name is built with sprintf "Text Box %d" (still "Text Box 0"); effect
objects default-build their template copy before the memcpy;
GameObjectControl's constructor no longer returns `this` (unused).

Features touched (for the tester): NPC dialogue text boxes, global overlay
and pause, effects / weapons / collision-sound managers, in-game cameras,
character and car builder menus, AI supervisor objects, and the clouds,
rain, snow, boulder spitter, shooting stars, waterfall, steam, water
sheet, sea and lightning effects.

### Round 13 (2026-12-08): foyer action constructors, texture-stage cache, IsVisible

Built on d86a45df merged with the playtest fixes f41c9082 (78e09b82).
Scratch in `E:\lr2-work\handmatch13`. `scr` holds round 12's helpers and
these new ones:
- `rp.py FILE SPEC`: replace blocks (`OLD\n====\nNEW`, separated by
  `\n%%%%\n`); each OLD must occur once.
- `callerdiff.py ADDR`: per caller, how often retail and ours call ADDR.
- `inlcand.py`: functions ours calls more often than retail (candidates
  for a missing inline), written to `inlcand.txt`.
- `rsseq.py ADDR [SIZE]`: retail's render-state / texture-stage sets in a
  function, inline (`I`) or called (`C`), with the pushed values.
- `thunks.py`: import thunks (`jmp [__imp_...]`) with no annotation.

**Exact (non-STUB) 3364 -> 3388 (+24; 24 promoted). compare.py
3388/6614 -> 3412/6614 ("Verified 2599 implemented FUNCTION claims: 2578
exact, 21 reviewed near matches" -> "2623 ...: 2602 exact, 21"). Exact
code bytes 141,206 -> 144,109 (16.8% -> 17.2%). Libraries 298 -> 299 of
339.** compare.py exited 0, compare_progress stayed 3016/3016, and
portable_check and check_scene_dispatch were clean after every batch.

Exact:
- InitializeFoyerSceneAction0-15 and 17-19 (19 constructors, about 28-93):
  the base table (`_purecall`, NoOp, NoOp, ScaleNoOp, now GLOBAL
  0x0053335c) is stored first by a shared inline header helper
  (`foyersceneactionheader.h`), the action's own table last, and each
  returns `this`. Every dispatch table got its GLOBAL.
- DisplayRenderer::ResetTextureStages (31.0),
  SetCachedTextureStageState (43.5), SetTextureFiltering (46.0),
  BindMappedTexture (46.8), RestoreTextureStageDefaults (34.0).

Rises:
- IsVisible 48.8 -> 86.3 (still STUB: stack slot sharing and plane base)
- InputDeviceService::Initialize 97.1 -> 99.0 (findDevice through the
  service table)
- Terrain2ShutDownObject 93.3 -> 99.4
- EventListBuild 95.6 -> 97.7 (heap pointer local; string row added)
- ApplyTextureOperation 34.1 -> 68.1 (state cache and vertex stream in
  place)
- DrawTerrain 29.9 -> 30.3

Not done: AddTileVertexPositions (scheduling only), BonusPickup::SetState
and CarWheel::UpdateSpin (retail writes Vector3 maths in place; ours calls
Vector3::Subtract/Add/Scale, the largest missing-inline group in
`inlcand.txt`), and the round 12 next tier (TakeWheelContact,
SpatialAxisIndex, CanPair, SplineObject ctor, LoadDefaultSizeFoyerAsset,
AudioService::Restart).

IsVisible (0x004aa540) and the Sandy Bay intro trigger: the old draft
already did what retail does (near/far test against `ratio * radius`,
frustum sphere test, terrain occlusion when the state is 2, eight-corner
box test, fade). The only difference was the box-plane dot product summed
z, y, x where retail sums x, y, z, which changes the last bit at most. So
IsVisible did not cause Workman Fred's far trigger; UpdateScriptTrigger
(0x0047eab0) and GetFoyerSceneTriggerObject also agree with retail. Leads
left: the terrain occlusion data (g_unk0x0067bafc, set in the
TerrainOcclusion constructor only outside development mode), the child
visibility fields (0xc8/0xcc) from the loaders, and
g_renderProjectionRatio.

Behaviour: none changed. The constructors' return value is not used and
the base table store is overwritten at once; BindMappedTexture(-1) reads
the word before the map, which is m_defaultTextureIndex as before.

Features touched (for the tester): foyer cutscene scripts and actions,
object visibility culling, DirectInput start-up, scene script loading,
terrain unload, texture filtering and stage defaults, shadow/stencil and
specular render passes.

### Round 12 (2026-12-08): retail sizes, g_pi, file-local inlines

Built on 8d6788a6. Scratch in `E:\lr2-work\handmatch12`. `scr` holds round
11's helpers and these new ones:
- `sizescan.py` / `addsizes.py`: retail function ends found by scanning for
  `ret`.
- `splitchk.py`
- `pispecs.py`: pi literal -> `g_pi` greedy specs.
- `inlspecs.py` / `inlmem.py`: `inline` greedy specs for file-local helpers
  and single-file members.
- `bmark.py`: systemic markers per diff.
- `xrefs.py`
- `variants.py`

**Exact (non-STUB) 3351 -> 3363 (+12 exact; 12 promoted). compare.py
3375/6613 -> 3387/6613 ("Verified 2586 implemented FUNCTION claims: 2565
exact, 21 reviewed near matches" -> "2598 ...: 2577 exact, 21"). Exact
code bytes 137,680 -> 141,175 (16.4% -> 16.8%).** compare.py exited 0 and
compare_progress stayed at 3016/3016 after every batch; portable_check was
clean.

Exact:
- DisplayRenderer::InitializeDefaultRenderStates (62.4, 1084 bytes)
- AudioService::Initialize (80.3)
- CharacterVisual::UpdateCharacterDrivingAnimation (92.0)
- CollisionBox::GetMinimum and CollisionBox::GetMaximum (82.7)
- BitmapFontSet::~BitmapFontSet (0)
- InitializeNpcTextLineOffset, InitializeNpcTextPortraitSize,
  InitializeNpcTextPosition and InitializeNpcTextBorderSize (25)
- IsFoyerSceneParserAtEnd
- ParseFoyerSceneNumber

Rises:
- TakeWheelContact 26.5 -> 78.0
- SpatialAxisIndex::UpdateFirst/Second 10.4 -> 68.0
- SpatialPairList::CanPair 36.1 -> 81.5
- InitializeFoyerSceneAction2/3 about 28 -> 93
- EventListBuild 61.6 -> 95.6
- LoadDefaultSizeFoyerAsset 16 -> 74.7
- SplineObject::SplineObject 35.5 -> 77.0
- BonusPickup::SetState 80.6 -> 92.8
- CarWheel::UpdateSpin 82.9 -> 90.3
- AudioService::Restart 70.7 -> 80.3
- InputDeviceService::Initialize 89.4 -> 97.1
- Terrain::AddTileVertexPositions 88.8 -> 94.1
- Terrain2ShutDownObject 89.3 -> 93.3
- DrawFoyerSceneCircles +16.6
- EffectFlaresDraw +8.3

Systemic causes found:
- **File-local helpers without `inline`.** A static or unnamed-namespace
  helper without `inline` is never expanded by /Ob1, so retail's inlined
  copies show up as calls in ours. A greedy pass over 352 such helpers kept
  26. A second pass over 9 members used in only one .cpp kept 5.
- **pi literals.** Retail loads the header const `g_pi` (`fld g_pi; fadd
  st,st` for 2 pi). A greedy pass changed 20 sites in 14 files.
- **Retail sizes.** 84 sizes were added to `reccmp/function-sizes.csv`.
  Each one is a retail body that ends in `ret` and is at most max(16, 8%)
  longer than ours. Before this, the compare cut the retail body short and
  over-scored it. 11 STUBs dropped honestly: MechAIObject::ReturnToRoute
  46 -> 33, SecondaryBrickBuilder::SettleBuiltCar 86 -> 81, the
  StartLightsManager constructor 97 -> 94 and 8 smaller ones.

Changes worth knowing:
- The render-state calls in InitializeDefaultRenderStates are mixed.
  FILLMODE..FOGEND use ApplyCachedRenderState (inline) and the rest use
  SetCachedRenderState (call), which is where retail's inline budget ran
  out.
- `WheelObject::GetWheelParent` is a member (0x004cca50). Its callers were
  updated.
- `AudioService::GetAudioFrameDuration` is static.
- The Construct*AudioProvider adapters are gone. Placement `new` is used
  directly instead.
- The Keyboard and Mouse constructors are inline in inputservice.cpp.
- `SourceVertexBuffer::WritePosition` writes without advancing the cursor.
- `HideBonusPickupFlags` / `ShowBonusPickupFlags` (bonuspickup.cpp).
- In EventListBuild, the block parsers are called through
  DecompThiscallFunctionVoid. The case order follows retail's jump table;
  the mapping was checked and is unchanged.

Tried and left:
- DecompThiscall on InputDeviceService::Initialize's findDevice and on
  EnterCharacterIdleMode's SetFoyerAnimationLayerValues. Both made the
  match worse.
- Inline constructors for RendererDefaultRecord / RendererDefaultSlot in
  rendererrecords.h. LoadCharacterFaceTextures dropped from 100 to 98.
- AddArrow, WaterCourseTemplate and SetAlphaBlendMode. These are scheduling
  or structural differences.
- The permuter on AddTileVertexPositions (5 minutes, no gain).

Behaviour changes:
- AudioService::Initialize no longer clears `m_unk0x24ba4` (retail leaves
  it).
- In AddTileVertexPositions, the last corner of the level -1 case no longer
  advances the vertex cursor (retail). This only affects occlusion vertex
  generation.
- CollisionBox::GetMinimum/GetMaximum sum the axes in order 0, 1, 2. Float
  rounding can differ in the last bit. Round 9 recorded this as equivalent.
- The driving animation's collision scale is rounded to float, as in
  retail.
- EventListBuild's temp-buffer label is now retail's
  "cEventList::Build - temp mem buffer". It was "cEventList: Build". This is
  a debug label only.
- `g_pi` holds the same value as the literals it replaces.
- Adding `inline` does not change behaviour.

The playtest fixes were left alone: HasActiveSlot, GetFoyerInputMask,
StartLightsManager::LoadSounds, MapPosition, HandleKeyboardInput and
EnsureSprite. MoveCarWheel changed only in that it now calls the
GetWheelParent member.

Worth a look in game:
- collisions between cars and objects
- terrain occlusion and level unload
- keyboard and mouse start-up
- the minifig's driving and idle animation
- audio start-up and changing the sound quality
- car wheel spin
- bonus pickups appearing and disappearing
- render states on the first frame
- foyer cutscene scripts
- weapons, explosions, flares, waterfalls and steam
- NPC text boxes
- foyer actor loading
- controller tasks in the foyer
- wheel contact and collision pairing (the spatial index)
- spline objects
- the font set release

### Round 11 (2026-12-08): large near-matches, by bytes to gain

Built on 41ccafd6. Scratch in `E:\lr2-work\handmatch11` (`scr` holds round
9's helpers plus `bytes11.py`, which sums the code bytes of exact game
functions and ranks the STUBs by bytes to gain = size x (1 - match), size
taken from our linker map with the padding stripped and from
`reccmp/function-sizes.csv`). **Exact (non-STUB) 3330 -> 3348 (18
promoted); compare.py 3354/6613 -> 3372/6613 ("Verified 2565 implemented
FUNCTION claims: 2544 exact" -> "2583 ...: 2562 exact"). Exact code bytes
130,492 -> 137,442 of 837,404 (15.6% -> 16.4%).** compare.py exit 0 and
compare_progress 3016/3016 after every batch; portable_check clean.

Target list (STUBs of at least 200 bytes at 80% or better): 130 functions,
5,852 bytes to gain at the start; 115 and 5,227 at the end. The top was
ControllerEventRecordTable::LoadMenuBoxTextures (398), OverlayTextureManager
LoadHUDTextures (248), SplinePath::AddArrow (165), CharacterVisual
::UpdateCharacterDrivingAnimation (156), CarWheel::UpdateSpin (115),
BuildEnvelopedConstantDescription (114) and RunGameInstance (114).

Exact: BuildConstantForceDescription (68.0), BuildEnvelopedConstantDescription
(83.8), BuildSpringDescription, BuildFrictionDescription, StopWeaponBloodhound
(84.4), StopWeaponCorkscrew (70.8), LegoRacer::PlaySoundEffect,
BonusGameManagerStateEndPause, WorldRainShutdown, StaticSpatialGrid::Insert,
ThreeDimensionalDirectSoundProvider::Initialize, LoadLoadingScreenTextures,
LegoCar::Repair, LegoRacerCreateARacer, SelectionGrid::UpdateSelectionGrid,
GetHUDPosFileName, ReleaseDeviceResources, FollowSpline.

Rises: UpdateCharacterDrivingAnimation 82.9 -> 92.0, EndBonusGame 82.9 ->
94.3, UpdateBonusOutro 77.3 -> 88.9, SandyBonusGameStateDrivingWithPassenger
83.2 -> 94.0, DoSecondaryBricksOverlap -> 99.4, ConfigureCharacterShadowBounds
-> 98.8, UseWeaponInTraffic -> 97.9, RendererTextureStageManager::Initialize
-> 93.1, OverlayTextureManagerLoadHUDTextures 88.4 -> 89.5,
UpdateRaceHudLapText 74.3 -> 76.6, ConstructMiniFig 77.2 -> 78.5.

Changes worth knowing:
- `SetFoyerAnimationLayerValueReordered` was a free `__fastcall` bridge
  taking the float's bits as LegoU32; it is now a FoyerAnimationControllerView
  member taking LegoFloat (PS2 `AnimMaster::SetAnimBlend(float, int)`), and
  the callers pass floats (CharacterFloatBits dropped there).
- Function-scope `static` buffers in .bss (`GetHUDPosFileName`'s two names,
  the lap text, the HUD map path and world) cannot take a `// GLOBAL:` inside
  the function; moved to file scope with `// GLOBAL:` they match.
- `HideWeaponFlags` / `SetWeaponFlags` / `ShowWeaponFlags` /
  `ClearWeaponFlags` (weapondrafthelpers.h) take the flags word by reference.

Tried and left: the static initialisers and LoadMenuBoxTextures /
LoadSecondaryCircularThingTextures (VC6 inline budget); JoystickEffect (a
folded `return 0`); the unlabelled .rdata floats in the Sandy scenes;
register-only diffs (RemoveLegoCar, PickRandomWeapon,
FindOrCreateAudioChannel, where DecompThiscall made it worse); scheduling
diffs (texture stage pushes, EndBonusGame, SwapParticipants).

Behaviour changes: none intended. ReleaseDeviceResources tests the cube flag
and calls the same Release on both sides; RendererTextureStageManager
::Initialize takes the renderer from GetStaticDisplayRenderer() instead of
deriving it from `this` (the same object); the force-feedback builders store
cAxes in each branch and cast the sqrt to float before the multiply (same
value to the rounding of RoundEffectFloat); the dead `0x2000000` flag tests
are back in HideWeaponObject and HideGridObject (retail has them; the test
comes right after setting flag 8, so it never fires). The playtest fixes
(HasActiveSlot, GetFoyerInputMask, StartLightsManager::LoadSounds,
MoveCarWheel, MapPosition, HandleKeyboardInput, EnsureSprite) were not
touched. Worth a look in game: force feedback, the bloodhound and corkscrew
weapons, the end of the bonus games, their outro and Sandy's taxi game,
the race HUD layout for split screen and languages, lap text, the HUD map,
car repair, racer creation and ghosts, the selection grid, loading
screens, the renderer's device reset, spotlights following a spline, rain
stopping, 3D sound start-up, brick overlap in the car builder, character
shadows, AI weapon use in traffic, and the minifig's driving animation
(turn and collision blending) and the foyer scene actors.

### Round 10 (2026-12-08)

Built on 41ccafd6. Scratch in `E:\lr2-work\handmatch10` (`scr` holds round
9's helpers plus the new ones below). **Exact (non-STUB) 3330 -> 3334;
compare.py 3354/6613 -> 3358/6613 ("Verified 2565 implemented FUNCTION
claims: 2544 exact" -> "2569 ...: 2548 exact", 21 reviewed near matches
both times).** compare.py exit 0 and compare_progress 3016/3016 after every
batch; portable_check clean (clang-cl 573/576, avr32-g++ 511/576, render
without the SDK 104/104).

New helpers (scr):
- `memscan.py`: the membership sweep. Each STUB/FUNCTION with a PS2 pair is
  classified by PS2 kind (method or free), our kind (member, bridge, free)
  and whether retail reads ECX at entry; output `memscan.txt`.
- `bridgecalls.py`: direct NULL-EDX call sites per bridge.
- `mem2.py OLD CLASS NEW HEADER [--inc] [--cast] [--anchor]`: bridge to
  member, callers rewritten, forward declarations dropped; aborts when the
  bridge's address is taken (dispatch tables) or its name appears elsewhere.
- `trywt.py`: scores the changed units at HEAD and in the working tree, with
  aliases for renamed symbols (`aliases.txt`, mangled-name prefixes).
- `incvar.py` / `hdrpos2.py`: score a function for a list of include
  variants / declaration positions.
- `flagdiff.py`: retail vs draft byte-compare counts per function.
- `ren.py` / `ren1.sh`: class rename + commit; `objcmpren.py`: objcmp with
  the renamed classes mapped back in symbol names.

**Task 1, membership sweep.** memscan.py over the paired functions:

| Class | high | medium | low |
| --- | --- | --- | --- |
| make-member (our bridge/free, PS2 method, ECX read) | 82 | 262 | 143 |
| member-other-class (our member of a different class) | 66 | 371 | 347 |
| member-no-ecx (PS2 method, retail ignores ECX) | 8 | 14 | 22 |
| member-but-free (our member, PS2 free) | 1 | | |

Most make-member call sites already use DecompThiscallFunction, so the
conversion is often worth only +0.3; the gains come where callers passed
NULL EDX directly. Converted (all measured, file-level no drops):
DisplayRenderer::GetZOrder (two overloads, PS2 cRenderer::GetZOrder; the
point overload exact), MenuManager PushActionState / BeginChoice /
UpdateCurrentAction / BeginTransition, FoyerManager ResetInputMode /
ExitScene / ApplySceneOverlay / SetSceneTransition / NotifyStorySceneStarted
(StorySession::PlayStoryContinuationScript exact once written with a
`played` flag), NpcTextManager ClearText / ClearTextOfType / SetText /
SetFade, StoryManager ResetFoyerSceneState (PS2 TeleportToWorld, 35.1 ->
37.8) / CompleteFoyerSessionTransition (AtJumpPointNotTeleporting),
WeaponBloodhound SelectBloodhoundTarget / FollowBloodhoundRoute /
HomeBloodhound (65.5 -> 74.1). DrawWeaponCorkscrew 50.0 -> 96.6 (trail
pointer read before DrawChild). Tried and left: NpcTextManager
ShowNpcHelpText (SelectBodyPart -0.6), SecondaryManager::SetRaceData
(PrepareSecondarySessionPlayers itself 13.1 -> 10.7). Not tried: the
AnimMaster bridges (float arguments passed as words), CinematicSpline
::GetPoint, the bonus-game constructors (need real constructors).

**Task 2, flags.** Retail's byte compare (`and reg, f; cmp reg8, f`) comes
from `(x & f) == f` / `!= f` written directly, for any object, so no new
helper header was needed. RendererTextureRecord::ReleaseTexture (flag 8 of
+0x9c) is in line in the texture-record loops: an inline member in
`render/resources/renderertexturerelease.h` (in rendererrecords.h the extra
body flipped a register tie in LoadMenuBoxTextures). ReleaseTextureRecord
and ReleaseDeviceResources exact; RefreshTextureFormats 13.4 -> 17.2; the
retail out-of-line copy 0x004dbfb0 (called once by RefreshTextureFormats)
is no longer emitted, so its STUB reads 0. ResetFoyerSceneEvent uses
SetGameObjectFlag (62.5 -> 66.7).

**Task 3, class renames** (PS2 names, one mechanical commit each; the
definition carries a `// PS2 X; called Y before round 10.` line; objcmp
with the names mapped back: 0 of 576 objects differ; compare.py counts
unchanged): ControllerEventRecordTable -> OverlayTextureManager,
FoyerAnimationController -> AnimMaster, CharacterVisual -> LegoMiniFig,
SecondaryCharacterSelector -> CharacterBuilderManager, SecondaryCarSelector
-> CarBuilderManager, SelectionGrid -> ScrollingMenu, NetworkAppLayer ->
NetworkControl, FileManager -> FileCat. File names are unchanged. Left:
GameController / GameManager (name clash, gamemanager.h), TerrainObject
(two PS2 candidates), ScreenPrinter (no high-confidence method).

Behaviour changes: none intended. Members replace bridges with the same
body; ReleaseTexture releases the handle in both flag branches as before;
PlayStoryContinuationScript returns the same values. The playtest fixes
were not touched. Worth a look in game: the menus (push/choice/transition),
the foyer (scene exit, overlays, story scenes, jump-point questions and
teleport movies), NPC text boxes, the bloodhound weapon's targeting and
homing, the corkscrew trail, texture release on device reset / mode change,
and the foyer reset events.

## Patterns (apply them to other drafts)

- **Class renames touch reccmp's csv files** (round 10): mangled names in
  reccmp/folded-functions.csv and reccmp/compiler-globals.csv (static
  guards) carry the class name; compare.py fails (KeyError) or scores the
  function lower until they are updated.
- **An inline body in a common header can move register ties** (round 10):
  give a new inline helper its own header, included only where it is used.
  renderer.h edits still flip LoadCharacterFaceTextures; the include choice
  in controllernpcportraits.cpp is its tie-break (scratch `incvar.py`).
- **The single-unit scorer finds functions by line** (round 10): after
  deleting or moving lines in a file, other functions in it read 0 until a
  full build; keep line counts or rebuild before judging.
- **Bridges whose address is taken stay bridges** (round 10): dispatch
  tables (`&Name`) need the free `__fastcall` form.

- **PS2 class method + ECX at entry = member** (round 9): when the PS2 name
  is `Name__<n>Class...` and retail reads ECX first, write the function as
  a real member of that class (scratch `ecxscan.py`, `ps2types.py`).
- **VC6 never tail-jumps to a thiscall member** (round 9): retail's
  `call X; ...; ret` where the draft has `jmp X` means X is a member
  (scratch `tailscan.py`).
- **`and reg, f; cmp low-byte, f` is an in-line flag helper** (round 9):
  `(m_flags & f) != f` with a constant f; use `gameobjectflags.h`.
- **Elapsed time is a float** (round 9): update functions take LegoFloat
  (PS2 `UpdateObject(float)`); a LegoU32 argument read as float through a
  union or memcpy costs code, `*(LegoFloat*) &p` does not.
- **Getter first, also for wrapped statements and existing locals** (round
  9): reuse a `heap` local (`heap = GetMemoryHeap();`); GetFileManager
  behaves the same way.
- **PS2 parameter signs and constness are code-neutral** (round 9): don't
  change them for the score; only free-vs-member and float-vs-int matter.
- **Fetch the heap first** (round 8): `GetMemoryHeap()->Free(x)` loads x
  before calling GetMemoryHeap; retail mostly calls it first, which VC6
  does when the heap is in a local (`MemoryHeap* heap = GetMemoryHeap();`).
  Measure each site (scratch `heapfirst.py` + `greedy.py`).
- **Bridges called with NULL EDX become members** (round 8): a draft's
  extra `xor edx, edx` before a direct call means retail called a member
  function. Make the bridge a real member (exact code, no inline budget);
  `DecompThiscallFunction` costs budget and copies float arguments through
  the FPU. Slot calls: DecompThiscall, measured per site.
- **Index arrays in place** (round 8): retail's `m_slots[i]` with a signed
  counter where the draft called an accessor (GetSlot) per iteration.
- **Classify before hunting** (round 8): scratch `diffclass.py` ranks the
  75-99.99% STUBs by the kind of their difference (table in round 8).

- **Body as `this`, table through the object** (round 7): when retail has
  `lea ecx, [eax + 0x58]; mov eax, [eax + 0x58]; call [eax + N]` and the
  draft `add ecx, 0x58; mov eax, [ecx]`, compute the part once as `this`
  and read the table through `GetObjectBody(object)` again
  (scratch `addscan.py` lists candidates).
- **Member objects schedule differently from field stores** (round 7): a
  store that retail places after an argument push of a later call is often
  a member object's constructor (QuadPacketFlags), not a plain assignment.
- **Declaration order steers register choice in loops** (round 7, from the
  permuter): `LegoS32 i = 0;` before the record pointer, or the pointer in
  the `for` initialiser with the counter outside, gave retail's registers
  in the audio initialisers.

- **Arrays of objects with out-of-line constructors** (round 6): a loop that
  calls `vector constructor iterator` (0x00401020) with 0x00409190 means the
  element type has an empty constructor that is declared but defined in
  another place (not in line). Give the element that constructor and let a
  real constructor of the owner build the array; stores before the call per
  element are the element's (or its base's) member initialisers.

- **Constructors are constructors** (round 5): a construct function whose
  retail callers build an argument object in the stack slot (`push ecx;
  mov ecx, esp; call T::T`), or call a base without a null test, wants a
  real C++ constructor: `new T(...)` at allocation sites, a member
  initialiser in derived constructors, `DECOMP_CONSTRUCT` (util/decompconstruct.h)
  where the caller is still a plain function.

- **Switch tables belong to the function** (hand-matching round): record a
  retail size through the jump/byte tables after the last `ret`, or every
  table reference compares as a raw address.
- **`ret N` and call-site cleanups tell the convention** (hand-matching
  round): a draft whose `ret` immediate differs from retail's, or whose
  callers clean the stack where retail's do not, has the wrong calling
  convention or argument count; `mov reg, ecx` at retail's entry with a
  stack argument in the draft means a member function.

- **Helpers retail wrote in line.** When a draft calls a named helper that
  retail's code has in place (scratch `extracalls.py`), mark the helper
  `LR2_FORCEINLINE` and define it before its caller; plain `inline` stops
  working once the caller is large.
- **Inline budget.** When retail expands a small helper for the first N
  calls and calls it after that, the helper is an ordinary inline member
  (definition and FUNCTION marker in the header) and the source simply
  calls it every time. Do not wrap the calls in a force-inlined helper:
  it uses up the same budget (round 17).
- **What sets the budget** (round 18): the caller's own size (a fraction
  of it, with a floor of about eight small expansions) and the callee's
  size; /O1 and /Os switch it off, the pragmas do not matter, and
  `__forceinline` ignores it. An unexplained function right after a large
  draft in retail is usually the out-of-line copy of an inline helper that
  draft calls (VC6 emits it after the first caller left with a call).
- **Helpers in an unnamed namespace need `inline`.** /Ob1 only expands
  functions marked inline (or defined in a class); a plain `static` or
  unnamed-namespace helper is always called (ModelReadModel's
  renderer-table accessor, round 18).
- **Strings that differ from retail's** (scratch `strdiff.py`,
  `underscore.py`, `nearstr.py`): command-line switches without their
  `/`, underscores for spaces in file and object names. They are
  behaviour bugs and cheap to fix; map the corrected string in
  reccmp/strings.csv when it occurs once in retail.
- **Header edits and LoadCharacterFaceTextures.** Since round 19 the
  loader has its own file (controllernpcportraits.cpp) and no longer moves
  with secondarymanagerlifecycle.cpp edits; new DisplayRenderer members in
  renderer.h can still flip it (round 10, see above).
- **EDX: slot calls gain, direct calls lose** (round 19): convert dispatch
  slot calls with DecompThiscall; direct __fastcall helper calls mostly get
  worse with DecompThiscallFunction. Measure each.
- **Semantic scan** (round 20, scratch `semscan.py`): constants passed to
  D3D slots, `add reg, offset` on arrays and transposed init tables are
  where its hints turn out real; branch signedness on loop counters,
  merged flag `or`s and field offsets via another base are noise.
- **Constants by value** (round 21, semscan.py `const`): compare the values
  an aligned pair reads from .rdata, and keep only values the other side
  never uses; that drops the folding noise (`a * 0.5 * 0.5` vs `a * 0.25`).
  Clamp limits and epsilons are where real differences show.
- **Slot sequences and copy layouts** (round 22, scratch `scan22.py
  --kinds sseq`, `transpose.py`): diff the ordered list of dispatch-slot
  calls (a replaced slot that is not a reordering is a wrong method, e.g.
  position for normal), and compare the slot layout of field-to-local copy
  blocks (a transposed matrix). Both were quiet apart from one real case
  each, so they are cheap checks for new drafts.
- **Call-target swaps.** A change block where retail calls A and the draft
  calls B (scratch `callswap.py`) is usually alignment noise, but it found
  four real differences in round 16 (wrong window, heap end, wrapper calls).
- **Template constructors take plain strings** where retail re-takes the
  temporaries' addresses (`lea esi, [esp + x]` before the copies).
- **Render-state cache inlined.** Most retail callers test
  `m_cachedRenderStates[state]` in place instead of calling
  `SetCachedRenderState` (0x004adfe0). Use
  `DisplayRenderer::ApplyCachedRenderState` where the original has no call.
  Some functions (InitializeDefaultRenderStates, SetAlphaBlendMode,
  DrawRendererPacket, ApplyTextureOperation) mix both forms.
- **Renderer storage address.** `GetStaticDisplayRenderer()` is now inline;
  retail loads `g_rendererStorage`'s address directly.
- **Inline-assembly block copy/fill.** A `jecxz` followed by `rep movsd` /
  `rep stosd` and a byte tail, inside a function with an EBP frame, is
  retail's inlined `__asm` helper: `memory/memoryblock.h` (`CopyMemoryBlock`,
  `FillMemoryBlock`). About 75 drafts contain it (search the report's
  original side for `jecxz`).
- **Absolute value through memory.** `and reg, 0x7fffffff` on a float's bits
  stored back to the stack is an inline integer abs, not `fabs`.
- **Automatic search** (2026-12-03): `tools/fork/permuter/` tries
  behaviour-preserving rewrites (statement order, loop forms, operand order,
  ...) per function and keeps what scores better; docs/permuter.md. Its trial
  made 13 functions exact. Findings: VC6 compiles `((a * b) * c) * d` and
  `a * b * c * d` differently for floats; `8 > i` and `i < 8` can differ; a
  `do`/`while` without an entry test often matches retail's rotated loops.
- **Repeat the expression, not a const local** (round 11): where retail
  spills a common subexpression to the stack, writing the expression twice
  (`RoundEffectFloat(p_coefficient * 10000.0f)` in Spring and Friction)
  matches; a named local folds it into a register.
- **Stores sunk into each branch** (round 11): retail's `if (x == 1)` first,
  with the shared store written in both arms (force-feedback cAxes).
- **Flag helpers by reference** (round 11): a helper taking `LegoU32&`
  gives retail's `add ecx, 8; or [ecx], ...` shape for a flags field.
- **Field passed by reference to an inline helper** (round 11): `T*&`
  makes VC6 load the field again at each use (BonusGameManager
  StopRacerControl).
- **Function-scope bss statics** (round 11): move them to file scope with a
  `// GLOBAL:` line; reccmp does not match an annotation inside a function.
- **Abs as an `if`, not a ternary** (round 11): `a = x; if (a < 0) a = -a;`
  reproduces retail's branch shape where the ternary does not.
- **Same call on both arms** (round 11): retail sometimes keeps a test whose
  two branches call the same slot (ReleaseDeviceResources' cube flag).
- **Base value read once** (round 11): `start = m_health` before both uses
  (LegoCar::Repair); `length = strlen(...)` before indexing
  (LoadLoadingScreenTextures).
- **Sizes through jump tables** (round 11): a function whose jump tables
  follow it needs its size in `reccmp/function-sizes.csv`, or the compare
  cuts it short.
- **Float sums in retail's order** (round 12): `a*x + b*y + c*z` must keep
  retail's operand order (CollisionBox::GetMinimum sums axes 0, 1, 2).
- **pi is `g_pi`** (round 12): retail loads the header const from
  util/types.h, `g_pi + g_pi` for two pi, not literals.
- **File-local helpers need `inline`** (round 12): VC6 /Ob1 never expands a
  `static` or unnamed-namespace function without `inline`; a call to it
  where retail has the body inline is the sign. The same holds for members
  defined out of class in the .cpp.
- **Render-state cache by budget** (round 12): long state lists switch from
  ApplyCachedRenderState (inline) to SetCachedRenderState (call) where the
  inline budget ran out; find the switch point in the retail listing.
- **Static when `this` is unused** (round 12): a member that never touches
  `this` and is called with no ecx set up in retail is `static`
  (AudioService::GetAudioFrameDuration).
- **Retail sizes by `ret` scan** (round 12): `scr/sizescan.py` finds retail
  bodies longer than ours that end in `ret`; adding their sizes stops the
  compare over-scoring a short draft.
- **Constructors store the base table first** (round 13): VC6 writes the
  base vtable, then members, then the derived vtable last, and returns
  `this` (`mov eax, ecx`); a base store with nothing between it and the
  derived one is dropped.
- **No GLOBAL on a macro line** (round 13): a GLOBAL comment above a macro
  invocation takes the macro name ("ACTION_DISPATCH"); write the tables
  out.
- **Import thunks are LIBRARY** (round 13): `jmp [__imp_X]` stubs get a
  LIBRARY entry in library_msvc.h (`_timeGetTime@0`, `_Direct3DCreate8@4`
  and so on); `scr/thunks.py` lists the rest.
- **Cache inlines by reference** (round 13): `LegoU32& cached = ...; if
  (cached != v) { cached = v; device->Set...; }` gives retail's single
  `lea`; the indexed form loads twice.
- **Find missing inlines by call count** (round 13): `scr/inlcand.py` and
  `scr/callerdiff.py` compare how often each callee is called in retail and
  ours; `scr/rsseq.py` shows where a state list switches from inline to
  call.

## Functions improved

| Address | Function | Before | After | Notes |
| --- | --- | --- | --- | --- |
| 0x00506a30 | CollisionBox::GetMinimum | 12.4 | 82.7 | integer abs, local result copy |
| 0x00506b90 | CollisionBox::GetMaximum | 2.1 | 82.7 | same |
| 0x004dc7f0 | DisplayRenderer::SetDepthState | 26.7 | 100 | inline render-state cache, promoted |
| 0x004dc900 | DisplayRenderer::SetDepthAlwaysWrite | 33.3 | 100 | same, promoted |
| 0x004dc6e0..0x004ea690 | 13 more fog/stencil/projection/unlit/terrain drafts | | | e.g. SetFogRange 37->89, DrawStencilVolumes 53->90 |
| (22 drafts) | light updates, buffer policies, movie textures | | | inline GetStaticDisplayRenderer, e.g. GameSpotLight::UpdateRendererLight 67->94 |
| 0x004a4570 | WinFile::OpenPath | 80.3 | 83.5 | **bug**: retried on the wrong error code |
| 0x004d9f20 | DisplayRenderer::CreateTextureRecord | 79.0 | 100 | switch, thiscall dispatch; promoted |
| 0x004dd240 | RendererTimingStatisticsState::GetMetrics | 20.4 | 100 | asm block helper; promoted |
| (39 drafts) | memset/memcpy -> asm block helpers | | | e.g. GetSelectedAdapterMode 16->86, SetProjectionFromViewport 21->87, CollisionGeometryStorage::Serialize 6->70; CreateMip4Accels 30->22 (frame shift) |
| 0x004fb4f0 | SpatialIndexLink::Initialize | 17.0 | 100 | asm fill; promoted |
| 0x004fb550 | InitializeCollisionQueryBoundsFromEndpoints | 58.9 | 100 | asm fill, branch order; promoted |
| 0x004fb610 | InitializeCollisionQueryBoundsFromRadius | 23.9 | 100 | asm fill; promoted |
| 0x004dccc0 | DisplayRenderer::SetAlphaBlendMode | 8.9 | 69.4 | per-mode blend pairs, mixed inline/out-of-line cache |
| 0x004d9cb0 | DisplayRenderer::LoadTextureImage | 77.1 | 91.0 | table dispatch (+0x11c, record +0x0c) |
| 0x004d9dc0 | DisplayRenderer::LoadCubeTextureFace | 61.3 | 85.4 | same |

Checked and found equivalent (no change needed): ModelReadModel's
version test (`> 'LDL1'` vs `>= 'MDL1'`), ContactCacheController's
`> 127` vs `>= 128`, CollisionBox::GetMinimum/GetMaximum axis order.

## Behaviour bugs found

- `WinFile::OpenPath` (0x004a4570): retail keeps retrying `CreateFile` every
  500 ms while `GetLastError()` is `ERROR_LOCK_VIOLATION` (33); the draft
  tested `ERROR_SHARING_VIOLATION` (32). Only matters when another process
  has the file locked. Fixed.
- `DisplayRenderer::SetDepthBias` (0x004dc8c0, was named
  SetAlphaTestReference): retail sets `D3DRS_ZBIAS` (47), clamped to 0..16;
  the draft set `D3DRS_ALPHAREF` (24). The terrain decal pass calls it with
  2 and then 0, so the draft changed alpha testing instead of pulling the
  decals towards the camera (possible z-fighting on terrain decals). Fixed
  and renamed with its dispatch slot (+0x9c) and bridge. **Needs an
  in-game check** of terrain decals/shadows.
- `ControllerEventRecordTable::SetPixelTextureRegion` (0x00434d90): retail
  insets HUD texture regions by 0.49 texel, the draft by 0.5. Fixed; can
  affect HUD sprite edge sampling very slightly.
- `CarBrick::GetOrientation` (0x00440070): retail's quarter-turn
  quaternions use 0.70711f (0x3f350529), not sqrt(0.5) (0x3f3504f3).
  Negligible numeric difference in brick orientation. Fixed. (Retail builds
  the table as a function-local static array of a class with constructors
  and an empty destructor, registered with atexit; the draft's shape still
  differs.)
