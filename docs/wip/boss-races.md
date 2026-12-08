# Boss races (work in progress)

Branch `worktree-agent-a74a6c96ccedadbb6` (based on `work/thiscall-windows` at
`adaf022`). Drafts only: every file is compile-checked with
`tools/fork/compile_one.py`, nothing has been linked or run yet.

## Which boss is which

Track 5 of worlds 1-4 is the boss track. The boss is not an object of the
world file: `PrepareSecondarySessionPlayers` (`0x00428650`) gives every
computer racer a racer type from the world when the session mode is 6 (a boss
race, set by the foyer manager's state 4) and the track is 5, and makes it a
two-racer race:

| World | `/race N` | World file | Boss racer type | Racer class | AI object |
|---|---|---|---|---|---|
| 1 Arctic | 1 | `ARCTIC.WRL` | 4 | LegoBergRacer (`0x0043e0e0`) | cBergAIObject (`0x00453430`) |
| 2 Adventurers | 2 | `DINO.WRL` | 5 | LegoNormalRacer (a car) | cCarAIObject (bonus weapon kind 8 every few seconds) |
| 3 Mars (LOM) | 3 | `MARS.WRL` | 2 | LegoMechRacer (`0x00445ef0`) | cMechAIObject (`0x004598c0`) |
| 4 Xalax | 4 | `CARCRAZE.WRL` | 6 | LegoNormalRacer (a car) | cCarAIObject |

Types 5 and 6 get fixed driver gains (+0x338..+0x340) in the same routine;
type 5 is the cCarAIObject "bonus racer" that demands and fires weapon kind 8.

Classes the "Track 5" layer of each world asks for (from the saved world
files, `tools/fork/gtc_extract.py` + a record parser; layer = template flags
bits 5..12, the layer manager's group masks at template +0x2f8):

- Arctic (layers 7, 14, 23): cAIQuad, cAISection, cAISupervisor, cCheckPoint,
  cCheckPointSupervisor, cCinematicCamera, cDirectionalLight, cFoyerStartPos,
  cGeneralMobile, cGeneralStatic, cKillBox, cKillSphere, cMapMarker,
  cRaceStartPos, cScriptTrigger, cSkeleton, cSkyBox, cSpinner, cSpline,
  cThePits, cWeaponPickup.
- Adventurers (layers 5, 11, 12, 13, 15): as above plus cLegoStomperMech,
  cSplineSkeleton; no cKillSphere.
- Mars (layers 9, 10, 25): as Arctic plus cClouds, cSunFlare; no cKillBox,
  cKillSphere.
- Xalax (layers 9, 10, 18, 19, 21, 26, 27): adds cCinematicTarget,
  cFlareCircle, cLegoTerrain, cMiniFig, cModelAndSpotLight, cSplineLinker,
  cSpotLightLinker, cThrusterMobile.

No world asks for cBergAIObject or cMechAIObject by record: the boss racers
create them by name in their own setup (racer +0x90 before
`LegoRacer::Initialize`). The track sweep of 2026-11-29 already ran all four
track 5 layers as normal races, so the world classes are all present.

## Status (resumed 2026-12-02)

Drafted and compile-checked (nothing linked or run yet):

- [x] cMechAIObject: `game/ai/mechaiobject.{h,cpp}`, every function of the
  table and the inventory entries 0x004598c0-0x0045b060.
- [x] cBergAIObject: `game/ai/bergaiobject.{h,cpp}` (derives from
  MechAIObject; own Reset, ResetStartTimer, Update, Steer, ChooseTarget,
  Swerve, PassTarget, Restart, CheckDirection, ThrowIcicles). The shared slot
  +0x68 (`ResumeAIObjectDriving`, 0x004534b0) moved here from
  bonusaiobject.cpp. Slot +0x6c of both boss tables is one shared bridge
  (`HasBossAIObjectArrived`, mechaiobject.cpp) to CarAIObject::HasArrived.
- [x] Walker constructor 0x00452460 (`CharacterWalker`,
  game/character/characterwalker.h; CharacterVisualBodyInstance now derives
  from it) and the walker / boss body tables (charactervisualbodylifecycle.cpp).
  Fixed BindCharacterVisualBodyTemplate (0x004524c0), which stored its two
  arguments the wrong way round: retail keeps the racer at body +0x2a4.
- [x] LegoMechRacer (`game/race/legomechracer.{h,cpp}`) and LegoBergRacer
  (`game/race/legobergracer.{h,cpp}`, derives from it); LegoRacerCreateARacer builds
  them for racer types 2 and 4. The mech's body template is the foyer asset
  cache's 0x0056e2a0 ("BIG STOMPY MECH RACER", new accessor
  GetMechRacerBodyTemplate); the Berg's is 0x0056cdb8 ("BIG BERG RACER",
  filled on first use). FoyerCacheModelTemplate moved to
  frontend/foyer/foyercachemodeltemplate.h.
- [x] `/race W /track 5` (ApplyTestBossRaceOption, controllerstartupscene.cpp;
  documented in docs/fork-notes.md).
- [x] Story pickups: CollectStoryGoldenBrick (0x00411260) and
  ActivateStoryBonusVortex (0x004113e0) in game/world/trackpickups.cpp, called
  from LegoRacer::ProcessMessage. The vortex's exits to the bonus game
  (FoyerManager::GoToBonus 0x0043ab40, RaceManager::QuitRaceToBonus
  0x0040e970) are still guards. Outside Adventure (m_unk0x04 0, as with
  `/race`) GetStoryBonusVortexState keeps every vortex hidden and no golden
  brick is registered, so a `/race` boss race reaches neither.
- [x] Mode 6 end of race, checked (no code change needed for a boss race):
  RaceManager state 6 asks GetEndOfRaceScript for "boss_win" / "boss_lose"
  (played only if the world has that scene and IsBossSceneAllowed, which is
  always 1 outside Adventure), then the results; IsCreditsDue is 0 outside
  Adventure, so CreditsInitText (0x0040c460, a guard) is only reached after
  the Xalax boss in Adventure. FinishSecondaryRace then switches the session
  to mode 7 and requests game state = the world, as after a story race: with
  `/race` (not Adventure) what follows the results is untested.

Constants that differ between the two (the code is otherwise the same):
Mech top speed base 45 (22.5 + 22.5 x difficulty), edge-brake share 0.7,
start delay 3.2 s, route restart +10; Berg base 42, share 0.6, start 0.8 s
(first throw after 2 s), restart +2.

### cMechAIObject (0x2e0 bytes) and cBergAIObject (0x2e8 bytes)

The two are nearly the same code (retail Berg is very likely derived from
Mech: Berg's table slot +0x10 is Mech's Initialize `0x00459950` and Berg's
Update calls Mech's ReturnToRoute `0x0045a4e0` directly). Source files are
alphabetical in retail: bergaiobject, bonusaiobject, caraiobject,
mechaiobject. Plan: `game/ai/mechaiobject.{h,cpp}` (MechAIObject : AIObject)
and `game/ai/bergaiobject.{h,cpp}` (BergAIObject : MechAIObject), both in
sources.txt.

Shared layout (after AIObject up to +0x1f8): +0x1f8 frame (0..24),
+0x1fc restart position, +0x208 restart orientation, +0x218..+0x238 the
racer's checkpoint restart (as cCarAIObject), +0x23c restart save timer,
+0x240 difficulty, +0x244 0.3 (steering gain), +0x248 1, +0x24c difficulty,
+0x250 1, +0x254 top speed, +0x260 written 1 by slot +0x68, +0x26c busy,
+0x270/+0x274 previous section/record, +0x278 steer direction, +0x284 target
body, +0x2a4 arrived, +0x2a8 timer, +0x2ac/+0x2c4 cleared, +0x2b0 state,
+0x2b4 speed, +0x2b8 wrong-way time, +0x2bc direction-check time, +0x2c0
stuck time, +0x2c8 velocity, +0x2d4 forward, +0x2d8 fire time. Berg adds
+0x2e0 weapon timer and +0x2e4 weapon interval.

Mech addresses: registration `0x004598c0` (construct `0x004598e0`, factory
table `0x0053225c`), constructor `0x00459910` (object table `0x0053226c`,
size slot `0x00459940` returns 0x2e0), Initialize `0x00459950` (base init;
+0x240 = +0x24c = session difficulty, +0x244 0.3, +0x248 = +0x250 1; then
slot +0x50), Reset `0x004599a0` (range 1400, first section, top speed
22.5 x difficulty + 22.5, state 0, timer 10000, forward/busy/arrived/frame 1,
clears neighbours and controls), ResetStartTimer `0x00459ab0` (timer 3.2),
Update `0x00459ad0`, Steer `0x00459ed0`, ReturnToRoute `0x0045a4e0`,
ChooseTarget `0x0045a740` (bubble sort by alignment, kinds {5, 0} at
`0x00532254`), Swerve `0x0045a8c0` (kind 0), PassTarget `0x0045ab70`
(kind 5, 90 degree turn), Restart `0x0045ae60` (route point + 10 in a race),
CheckDirection `0x0045b060`.

Berg addresses: registration `0x00453430` (construct `0x00453450`, factory
table `0x00531f20`), constructor `0x00453480` (table `0x00531f30`),
slot +0x68 `0x004534b0` (sets +0x260 = 1, +0x26c = 0; retail folds the
bonus AI's slot onto it: move the body from bonusaiobject.cpp here),
size `0x004534d0` (0x2e8), Reset `0x00453500` (as Mech but top speed base 42,
also +0x2e4 = 10000, +0x2e0 = 0), ResetStartTimer `0x00453620` (timer 0.8,
+0x2e4 = 2), Update `0x00453640`, Steer `0x00453a60`, ChooseTarget
`0x00454070` (kinds at `0x00531f18`), Swerve `0x004541f0`, PassTarget
`0x004544a0`, Restart `0x00454790` (+2), CheckDirection `0x00454990`,
FireIcicles `0x00454b00` (like CarAIObject::UseBonusWeapon: weapon kind 9,
racer = mobile +0x39c, skipped after the last lap; interval -0.05, min 1).
Both use slot 0 GameObjectBaseDestroy, slot +0x58 NoOp, +0x64
NoOpTwoArguments, +0x6c CarAIObject::HasArrived.

Update (both): return 0 in controller state 3; +0x2bc += dt; every 2 s
save the restart point; [Berg: weapon timer]; odd frames advance the route
(forward = +0x2d4, no marked, no rival) and measure speed; frame wraps at 25;
below the section floor find the route, 100 below restart; frame 1 gather
neighbours, frame 9 CheckDirection in a race, frame 17 ChooseTarget if not
busy; states 2/5/6 count the timer down, 7 ReturnToRoute; state 0 counts the
start delay; otherwise stuck time (same route point) > 2.5 s puts the boss
back (axis 127, reverse, slot +0x60; Berg also sets busy), else Steer; fire
time handling clears button 8.

Steer: steering = sqrt(1 - cos) signed by side (not acos); lane pull 0.5;
brakes near the edge (distance < 9, share > 0.6, speed > 15) or past it
(share > 1) with gain (1 + +0x244) and counts +0x2a8; route speed band from
the record's +0x20 word (f = 1 - w x 0.00125; 15..top and 30..top); above
the top speed no accelerator; after 1.5 s off the edge state 7.

ReturnToRoute: stuck += step x 0.2; aim at route point 4 below the mobile's
height; within the narrower half width state 1; within 4 widths blend with
the route direction by (d - w) / 3w; accelerator on.

### Racers

- LegoMechRacer (`0x00445ef0`, 0x228 bytes, table `0x0053175c`) and
  LegoBergRacer (`0x0043e0e0`, table `0x005313c4`) are walking characters:
  their mobile is a 0x3a0 walker body (`0x00445ec0` / `0x0043e0c0`, tables
  `0x00531708`/`0x005316b8` and `0x00531370`/`0x00531320`) built on the
  walker constructor `0x00452460` (unrecovered; CharacterVisualBodyInstance
  0x0044ec20 inlines it). The body tables equal the walker's
  (`0x00531e78`/`0x00531e28`) except object slots +0x3c
  (IgnoreAIObjectSleeping for Berg, `0x004466c0` for Mech), +0x44 (camera:
  LegoRacerProcessNormalRacerCamera with 8 / 20) and +0x50 (0x3a0 size).
- Racer code: init `0x0043e100` / `0x00445f40` (AI class name to racer
  +0x90, IDLE_LOOP and RUN_LOOP / SUPERRUN_LOOP animations, then
  LegoRacer::Initialize), remove `0x0043e330` / `0x00446180`, update
  `0x0043e370` / `0x004461e0` (body states 9/10 resp. 6/7/8 at racer +0xdc),
  footstep sounds `0x0043e770` / `0x00446790` (pattern of
  charactervisualaudio.cpp), sound removal `0x0043e980` / `0x00447120`,
  slot +0x60 `0x0043e710`, +0x5c `0x00446640`, +0x80 `0x004466b0`.
- All other callees exist in the rebuild (checked with a call-target scan).
- Then replace the two ReportUnfinishedFunction calls in LegoRacerCreateARacer
  (legoracer.cpp) with the constructors.

### Still to check

Story pickups `0x00411260` / `0x004113e0` (golden brick, bonus vortex in
LegoRacer::ProcessMessage); the mode 6 end of race (racemanager.cpp:483 and
the other `m_mode == 6` branches) for remaining guards.

## Uncertainties

- Nothing has been linked or run. Every changed file compiles alone.
- The walkers' mobile kind is 6 (flags bits 13..20 = 0xc000 >> 13), so the
  boss AI's ChooseTarget (which needs kind 3) never reacts to neighbours;
  that is what retail's code says.
- LegoBergRacer's hit slot (+0x80) is a new empty three-argument function:
  retail's slot is the folded leaf 0x004c1d20, which is static in
  secondarymanagerlifecycle.cpp.
- The two boss AI objects share one non-static bridge for slot +0x6c
  (`HasBossAIObjectArrived`) instead of each having its own.
- The Berg's body template is filled on first use rather than by a static
  initialiser (0x0043dee0); its float statics 0x0056cfa8-0x0056cfb4
  (initialisers 0x0043de20-0x0043deb0) are not used by the drafted code.

## How to test

`tools\fork\quick_test.py --race W --game-args "/track 5"`, W = 1..4
(ApplyTestBossRaceOption sets session mode 6 and track 5 before the players
are prepared). Expected: a two-racer race on the world's track 5, the player
against the boss: 1 the Berg (walks, throws ice spikes from 2 s in, then more
often), 2 a car that drops oil slicks (weapon kind 8, the cCarAIObject bonus
racer), 3 the blue mech (walks, raises a shield when hit), 4 a car.
