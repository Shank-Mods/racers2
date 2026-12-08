# Adventure mode: work in progress

Status file for the Adventure-mode effort; update with every commit.

## What works (rebuild, 2026-12-02)

- Main menu > 1 Player > Adventure > New Game > name > character builder >
  car builder (ready-made car) > "Loading Sandy Bay" > Sparky's intro
  cutscene (`scripts\sandy island\intro1.txt`) > free driving on Sandy Bay.
  Key script: `tools/fork/keys/adventure-start.keys` (no game args).
- Story step 1 -> 2: the second Sparky scene (`intro2.txt`, `$story
  PRE_TOWN_HALL`) plays when the player stands at Sparky and presses **E**
  (the talk/trigger key; confirmed 2026-12-02: E alone, no RETURN/SPACE).
- Story step 2 -> 3: the town hall scene (`intro3.txt`, about 90 s in the
  foyer manager's state 2, Workman Fred's subtitle name box shows,
  helper-65) runs from F8 + E at the town hall; afterwards the arrow points
  at the workman (goal -121.8 105.2 331.4, helper-66). Key script
  `tools/fork/keys/adventure-townhall.keys` with `--game-args "/warp"`
  (F8 150, E 156, F8 172, E 178; run 290 s).

- First story race (story 3 -> 4): F8 + E at the workman runs
  `workman2challenge.txt` (about 20 s), then the foyer manager goes to state
  9 and the Sandy Bay challenge race loads (2 laps, helper-67). With
  `/autodrive` the player wins; `StorySession::RecordRaceResult`
  (`0x00411b10`, drafted 2026-12-02) moved the story to 4, and the results
  screen "CONGRATULATIONS! YOU CAME 1ST / PRESS RETURN TO CONTINUE" shows
  (helper-68). Key script `tools/fork/keys/adventure-workman.keys`,
  `--game-args "/warp /autodrive"`, about 450 s (F8 then E every 10 s from
  190 to 303 s, because the town hall scene's end varies by 20 s; F8 only
  acts in foyer state 1 and E does not skip a scene). No save written.

- Back to the island and the second story race (story 4): RETURN on the
  results screen returns to Sandy Bay (foyer state 1, story 4, arrow to the
  postman at -170.0 91.9 75.7). F8 + E there plays the postman scene ("MIKE
  THE POSTMAN", helper-75) and loads the postman challenge race (track 2,
  3 laps, helper-76). Key script `tools/fork/keys/adventure-postrace.keys`,
  `--game-args "/warp /autodrive"`, 640 s (RETURN at 450-495 s, F8/E pairs
  520-583 s). No save written (GameSave and LR2.cfg unchanged).
- Subtitle / NPC text box fixed (2026-12-02, helper-74): box, portrait, name
  and typed text. The text was always there; the box layout was wrong.

- All four Sandy Bay challenges by playing them (2026-12-02): key script
  `tools/fork/keys/adventure-sandy.keys` (`--game-args "/warp /autodrive"`,
  about 1600 s: the town hall keys, then F8, E and RETURN every 15 s from
  270 s). Workman, postman and fireman races are won (story 3 -> 6, each
  back on the island). The policeman's scene crashed 6 s in (`$mobile
  policecar $motion ...`, action 14): `ApplyFoyerSceneActionParameters`
  (`0x00480140`) passed the mobile and the spline to the spline linker in
  the wrong order, and `SetFoyerSceneActionParameters` (`0x004d7270`) set the
  target's flag bit 0 to the old bit XOR the result instead of the result.
  Both fixed (7bb8806). Confirmed in a 2400 s run: the policeman's scene
  plays, his race loads and is won (story 6 -> 7). Losing also works (the
  lose scene plays and the island comes back with the same step; the
  fireman race was lost three times in one run).
- Story 7 (all four challenges won). Corrected 2026-12-02 evening: the arrow
  points at Sparky's jetty (hot spot 10, goal 68.7 59.7 -497.6). Talking to
  him there first asks **SAVE GAME YES/NO** (NO preselected, helper-86).
  YES writes `GameSave` (the same 40432 bytes, the settings part unchanged,
  the Adventure slot from about 0x7f6c on; identical bytes both times, so no
  clock in it); a copy of the written file is kept in the tester's
  scratchpad (`GameSave-written-by-test`). The user's file was restored
  from the backup each time. The earlier "YES unloads the island" runs were
  probably this save question too.
- Sparky's jump menu (hot spot 11, 458.9 58.9 431.8, `SPARKY FOYER.TXT`):
  "CHOOSE JUMP POINT: DINO ISLAND / MARS / ARCTIC / XALAX" (helper-85). Wait
  until his text has typed out (about 20 s) before RETURN, or the key is lost.
  RETURN on DINO ISLAND: "OK, BUDDY. JUST ...", and then talking to Sparky at
  the jetty plays `DINO_JUMP_FULL.TXT`: a yes/no without the SAVE GAME title
  (helper-87; his subtitle stops at "LI" while the box waits, the scene time
  stops at `$yesno`). YES: the blimp flies away (helper-84), the island is
  unloaded, then the **car builder for Dino Island** opens (chassis and
  garage row, new brick set; building brick by brick there works too).
  RIGHT, RETURN opens the garage; RIGHT, RIGHT, RETURN, RETURN takes a
  ready-made car. **Dino Island then loads**: Sparky's intro there
  (helper-88), then free driving in the Adventurers temple foyer
  (helper-89; story step still 7, the step counter only matters on Sandy
  Bay). Whole route in `tools/fork/keys/adventure-dino.keys`
  (`--game-args "/warp"`, about 640 s): new game (14-67), cheat 6 in the
  pause menu (175-186), F7, F6 to slot 9, F6 to slot 10 + E + RETURN (says
  NO to saving), F6 to slot 11 + E + RETURN (Dino Island), F8 + E at the
  jetty, LEFT + RETURN (yes), garage car (380-395). No save written.
- Fast route to story 7, retail only (no race needed): the original's cheat
  code 6 (`docs/cut-content.md`), entered with the menu keys while the pause
  menu is open on the island (ESC; the code needs every double press within
  0.3 s, so taps 0.18 s apart and 0.07 s long). In the Adventure it sets the
  story to 7 and Sandy Bay's four tracks won, exactly what winning the four
  challenges leaves (+0x1dec is already 10). Entered on a menu screen before
  the island it does not stick: the first visit to Sandy Bay
  (`GetFoyerSceneIndex` `0x00411a30`) sets the story back to 1 and plays
  intro1, in the original too. Afterwards F7 re-points the arrow. Direction
  mapping confirmed in game: 0 Left, 1 Right, 2 Up, 3 Down. The character
  and car builders are not menu mode 0, so codes typed there are ignored.
  Key script: `tools/fork/keys/adventure-dino.keys` (`--game-args "/warp"`).

- **Loading a saved game works** (2026-12-03): with the save written at
  Sparky's jetty (story 7) copied over `GameSave`, 1 Player > Adventure >
  CONTINUE GAME > "ARE YOU SURE?" LEFT (yes) + RETURN loads Sandy Bay at
  story 7 with the 4 collected bricks, arrow at the jetty, about 28 s after
  launch (keys 14 RETURN, 17 RETURN, 19 DOWN, 20 RETURN, 23 LEFT, 24 RETURN).
  This replaces the cheat-code route, whose 0.18 s taps sometimes do not
  register (one run in two on 2026-12-03 stayed at story 1). From there the
  Dino jump keys are `tools/fork/keys/adventure-load-dino.keys`; the Dino
  car builder appears about 255 s in and Sparky's builder tutorial is still
  typing 75 s later. The tester restores the user's `GameSave`/`LR2.cfg`
  from the backup after every such run.

- **Dino Island's four races** (2026-12-03, hooked quick_test with `--save
  tools/fork/saves/adventure-sandy-story7.GameSave`, `/warp /autodrive`):
  from the save, the jump keys (`adventure-load-dino.keys`) and the Dino
  car builder (RIGHT 275, RETURN 300/320/340: garage, first car, finished)
  give Dino Island free driving at about 450 s. There is **no HUD arrow on
  the other worlds**, in retail too: `SelectFoyerInputTarget` (`0x00411d40`)
  answers -1/-1 whenever the session's selected mode is not 0 (Sandy Bay).
  The tracks start from the island's hot spots: F6 to slot 0, 1, 2, 3 loads
  Dino tracks 1-4 at once (no E needed); hot spots 4 (-231.4 151.2 102.8)
  and 8 (-466.6 151.2 101.9) are the others (boss / jump, not yet
  identified). All four races ran to the results and back to the island
  (2000 s run): `/autodrive` came 6th, **1st**, 8th, 3rd, so only track 2
  was won; the lose/back-to-island path works for each. Next: the cheat
  codes 1 (all tracks won) and 13 (max grip and power), typed by the game's
  own key script (`/inputscript`, reliable), to reach the boss.

- **Dino Island's jump point, saving there, the boss race** (2026-12-03):
  hot spot 8 is Sparky's way back: `ADVENTURERS\JUMP POINT\SANDY JUMP
  SHORT.TXT`, "WOULD YOU LIKE TO GO BACK TO SANDY BAY?" (helper-97 shows the
  next step). NO there calls `CompleteFoyerSessionTransition` (`0x00411e50`,
  PS2 `AtJumpPointNotTeleporting`): players frozen, selection mode 3, the
  SAVE GAME YES/NO menu (menu 0x2e, helper-97). YES writes `GameSave`, and
  CONTINUE GAME with that save **loads straight onto Dino Island** (world 2,
  Sparky's arrival scene, free driving about 41 s after the start;
  helper-99). Hot spot 4 (-231.4 151.2 102.8) is the boss race (track 5,
  2 laps of about 180 s; helper-98): no challenge scene before it in these
  runs, it loads as soon as the car is there. `/autodrive` lost it (2nd, the
  boss ahead all the way); with the new fork option `/autowin` (computer
  racers stay on the grid) it was won 1st, then the End of Race menu and
  back to the island. Losing plays a 10 s scene and returns to the island.
  **The cheat code 1 marks every boss beaten too** (`ActivateCheat` modes ->
  `UnlockSecondaryModeProgress`, +0x1dfc), so after it `IsBossSceneAllowed`
  (`0x0040ea20`) refuses the boss scenes: the won boss race above played no
  `BOSSYOUWIN.TXT` and the world did not complete. Retail does the same with
  the cheat. The story path therefore needs the four tracks won by racing.
- **Dino Island completed by racing** (2026-12-03, `/autodrive /autowin`,
  `adventure-dino-start.GameSave`, key script: F6, E, RETURN, LEFT, RETURN
  every 25 s from 70 s, about 1800 s): hot spots 0-3 load tracks 1-4 (3 laps,
  about 280 s each, all won 1st; the standard win needs no scene), then hot
  spot 4 the boss race (won). After the boss's finish the race stays in race
  state 7 for 40 s while `BOSSYOUWIN.TXT` plays on the track (Sanister
  crying, Sparky, helper-100), then the End of Race menu; back on the island
  `world_completed` (`WORLD COMPLETE.TXT`, Sparky, helper-101) plays, as
  `GetFoyerSceneIndex` (`0x00411a30`, checked against retail) returns 13 for
  a world whose boss is beaten. 8/35 bricks. Saved there:
  `adventure-dino-done.GameSave` (loading it plays `world_completed` again).
- **Boss scenes' first shot checked against retail** (2026-12-08): a
  playtester found the first shot of `BOSS CHALLENGE.TXT` and
  `BOSSYOUWIN.TXT` (`OBJECT_OBJECT PLAYER SANISTER`, the player's head
  filling the left of the frame) "way zoomed in". Retail frames it the
  same: a copy of the original (with a stand-in `SHFOLDER.dll` beside it
  for a private save folder) ran on a modded archive (`lr2mod.py`: Dino's
  hot spot 4 moved onto the car's load position of a "boss not yet beaten"
  save, so the boss race and its challenge scene start right after
  CONTINUE GAME; in a second archive the challenge's first shot took the
  win scene's `$startrelative 1.7 1.2 -0.7` / `$endrelative 1.5 1.2 -0.5`).
  Keys went in with `SendInput` (the window in front; `fol` on the command
  line lets Escape skip the movies). Retail's frames and the rebuild's on
  the same archive match: the player's helmet spans about 17-45 % of the
  width, Sanister's 56-66 %, in both. The over-the-shoulder close-up is the
  original's; nothing to fix.
- **Character builder part picture slid the wrong way** (2026-12-08,
  playtester): picking a part with RETURN slid the part pictures down;
  retail slides them up (the next row's part comes in from below; going
  back with ESC slides down). `UpdateSecondaryCharacterPartSlide`
  (`0x00464d70`) had slide directions 3 and 4 swapped: retail's jump table
  sends 3 to "incoming y -= rise * t" and 4 to "incoming y += rise * t".
  Checked in game both ways (retail and the rebuild, frames of the face to
  hat slide). The builders' row-change animations (`ScrollingMenu`
  `AnimateSelectionGridParent`/`Child`, `DrawRow`'s y offset) match retail's
  signs; the car builder has no part-picture slide.
- **Workman Fred win cutscene framed Fred off the right edge** (2026-12-08,
  playtester screenshot from the rebuild): the first shot of
  `WORKMAN2WIN.TXT` showed sky with Fred cut off; retail frames Fred fully,
  over the player's shoulder. Cause: `$zoom CUSTOM_SIZE` (zoom mode 8) had no
  curve. Retail's action callback table at `0x00532508` has 19 slots, the
  last being `0x0045cd90` (atan of reference distance over the argument, in
  degrees, times the script value); the rebuild's table stopped at 18 and
  `UpdateFoyerSceneScheduledActionProgress` checked `index < 8`, which retail
  does not. Now `ProgressScaledAngle` (exact). Also used by `SANDY
  INTRO3.TXT`, `ARCTIC JUMP FULL.TXT`, `POSTMANLOSE.TXT` and
  `WORKMAN2LOSE.TXT`. Captured in both games from a modded archive copy: a
  SANDY.WRL with the workman challenge triggers moved next to the start,
  `/script boss_win` to win the race at once, then a burst of frames through
  the win cutscene.
- Back to Sandy Bay: Dino hot spot 8, YES: Sandy Bay loads in about 2 s, the
  player at Sparky's jetty with the Sandy car, arrow to the jetty (story 7).
- **The jump to Mars** (2026-12-03, driven live with `/inputlive`): on
  Sandy Bay after Dino the arrow points at hot spot 11 (458.9 58.9 431.8),
  Sparky at the Mars jump point: "TRAVEL TO MARS. DO YOU WANT TO GO NOW?"
  (helper-102). YES **crashed** 20 s later (call through a null pointer in
  `InitializeScheduledActionPathProgress` `0x0045c9e0`): the scene's path
  action aimed at the static default scene target, whose dispatch table had
  21 slots; retail's (0x005323b8) has 22, slot 21 (+0x54, "has a track") =
  0x00403910 (returns 0). Fixed in `foyersceneaudiotarget.cpp`. Then the
  MARS movie (about 55 s, no frames presented meanwhile), the car builder
  (RIGHT, RETURN x3 for the first garage car), and **Mars loads**: its intro
  scene (helper-103), free driving about 380 s after the start. Mars hot
  spots: 4 (160.0 147.3 -435.6, the boss; nothing happens there before the
  tracks), 8 (31.1 147.7 -500.9, Sparky: back to Sandy Bay / save). Saved
  there: `adventure-mars-start.GameSave`.
- Hot spot 9 on Sandy Bay (the helipad Sparky) asks SAVE GAME too, until
  Mars is done; then it is the **Arctic** jump point (by helicopter,
  helper-106): YES, the ARCTIC movie, the car builder, and Arctic loads
  (Sparky's intro, helper-107). Mars was completed the same way as Dino
  (four tracks and the boss won with `/autowin`; the boss race opens with
  Riegel's scene, helper-104; the win scene, helper-105). Saves
  `adventure-mars-done` and `adventure-arctic-start` (Arctic hot spots: 4
  591.9 81.0 -250.0, 8 579.5 78.1 -124.5).
- **Arctic completed** the same way (2026-12-03): four tracks, then the
  boss race (2 laps) opening with the `BERG CHALLENGE` scene and ending with
  its win scene (helper-110). Saved: `adventure-arctic-done.GameSave`.
- **Xalax and the end of the Adventure** (2026-12-03): back on Sandy Bay
  the arrow points at hot spot 12 (164.2 92.4 -240.6), Sparky at the Xalax
  jump gate ("TO XALAX! DO YOU WANT TO GO NOW?", helper-111); YES, the XALAX
  movie, the car builder, Xalax loads (helper-112; hot spots 4 83.3 254.5
  -52.3 the boss, 8 -51.8 255.7 -59.6 Sparky). Its four tracks won (each
  ends with a short win scene in race state 7), then the boss race against
  Rocket Racer (3 laps, his challenge scene, helper-113), won. Race state 7
  then plays `END MOVIE.TXT` for about 3.5 minutes (every character in the
  stadium, helper-114, helper-115), then the **credits roll over a race**
  (helper-116, about 2 minutes, the race manager's state 12), the End of
  Race menu, and back on Xalax's hub `world_completed` (helper-117; 20/35
  bricks). Saved after it: `adventure-complete.GameSave`. No stop, guard or
  crash anywhere on the way from Dino Island to the credits once the Mars
  jump fix was in.
- **Bonus vortices work** (2026-12-03, `adventure-dino-start.GameSave`,
  `/inputlive`): Dino's hub has two (-311.7 151.0 116.5 and -312.6 151.0
  87.6), hidden (`GetBonusVortexState` -2) until found in a race; in story
  races they always show (Dino track 1: -116.0 39.8 109.8 and 397.3 38.2
  307.7). New `/warp` key F4 puts the car on the level's next vortex
  (positions noted by `InitializeBonusVortex`); F4 three times in track 1
  took the player into the bonus game (`QuitToBonusGame`, game state 6,
  session mode 4): `DINOBONUS1.TXT` intro with Pippin and Thunder
  (helper-108), "PRESS A BUTTON TO START" (SPACE; RETURN does nothing), a
  5:30 timer. Left alone it timed out: the End of Bonus Game menu
  (CONTINUE / PLAY AGAIN / EXPLORE / QUIT ADVENTURE, helper-109), CONTINUE
  returns to Dino's hub. There the vortex now shows (state 0) and touching
  it (F4) starts the bonus game again from the hub (`GoToFoyerBonusGame`).
  Winning a bonus game is not tried yet (it needs real driving).
- A crash found on the way was the test hook's fault: `/warp` moved the
  frozen car (jump point question/save menu open) onto the boss hot spot, the
  race loaded under the open save menu, and its RETURN reached
  `FinishSecondarySelection` with the island gone (read of 0xaaaa0096 in
  `SetFoyerSceneTransition`). F8/F6/F5 now do nothing while the story
  session's selection mode (+0x1de8) is not -1.

## Fork test option `/warp` (not retail)

`src/frontend/foyer/foyerdebugwarp.cpp`, called at the top of
`FoyerManagerUpdateObject` (costs that STUB 24.83% -> 24.74%). With `/warp`:
F8 puts the car 10 units short of the arrow's goal (FoyerManager +0xd0,
valid flag +0xdc), facing it, while the foyer manager is in state 1; every
2 s a line (manager state, story step = StorySession +0x1de4, car and goal
positions) goes to `%TEMP%\lr2-foyer.log`. Delete the log before a run.
F7 (state 1) re-points the arrow at the current goal; for story 3-6 it
first skips the current Sandy Bay challenge: marks its track (step - 2) won
and advances the story step, as a won challenge race would. Limited: it
skips the win scenes, which move the next challenger into place
(`FIREMANWIN.TXT` moves the policeman), so after F7 to step 6 F8 + E at the
arrow did nothing (no policeman there). F4 (state 1 or 9) puts the car on the level's next bonus vortex. F8, F6
and F5 do nothing while a jump point question or the save menu is open. F6 (state 1) puts the car on the
next foyer hot spot (`cFoyerHotSpot`, slot order) and logs it; Sandy Bay
has slots 9 (-501.8 32.2 166.7, a helipad with Sparky), 10 (the jetty
Sparky: save question), 11 (Sparky's jump menu) and 12 (164.2 92.4 -240.6).
The hook checks the player with `IsBadReadPtr` before reading it, so a
debugger attached by quick_test no longer stops on a caught fault while
the island unloads.

## Story steps (from the scripts, `tools/fork/gtc_extract.py`)

Story token table `0x00547f50`: INTRO 0, PRE_TOWN_HALL 1, TOWN_HALL 2,
WORKMAN/POSTMAN/FIREMAN/POLICEMAN_CHALLENGE 3-6.
`PlayStoryContinuationScript` (`0x004119b0`): steps 1 and 2 only as the next
step (and advance it), 3-6 once reached. Sandy Bay order: intro1 (auto) ->
drive to Sparky -> intro2 -> drive to the town hall (`$trigger workman2`) ->
intro3 (75 s town hall scene) -> challenges: `workmanchallenge` etc. end in
foyer manager state 2 with scene type 3..6 -> `ApplyFoyerSceneSelection`
(track = type - 2) -> state 4 -> session mode 6 -> story race. Winning
reaches `StorySession::RecordRaceResult` (`0x00411b10`), still a guard.

## Current step / next steps

1. Done: the whole Adventure to the credits. Left: the remaining bricks
   (golden bricks) and the world-selection hub after completion, compared
   with the original.
2. Bonus games (2026-12-03, `docs/wip/bonus-games.md`): won in the
   Adventure from a story race's vortex (Dino 1 and 2,
   `tools/fork/keys/adventure-bonus-dino.keys`, `--save
   adventure-dino-start.GameSave`, `/warp /autobonus 1`): won message,
   `bonus_win` scene, CHOOSE AWARD (GRIP/SHIELD/POWER), END OF BONUS GAME,
   CONTINUE back to the hub; the award levels (StorySession +0x1dfc) 0,1,0
   then 0,2,0, the reward word's bonus bits 19 and 20, the hub's shield
   counter 1 then 2. A second win of the same game: no award, straight to
   END OF BONUS GAME. Outside the Adventure also won: Xalax 1, Sandy 1,
   Arctic 1. Fixed on the way: the bonus HUD (map, counter, carried icons,
   TIME LEFT) was misplaced by a HUD positions reader bug.
3. Slow-speed handling against retail (2026-12-03, same keys,
   `tools/fork/keys/slowspeed-arcade.keys`: 1 Player > Arcade > Sandy Bay
   track 1, race at about 184 s): retail's car rolls off the grid by itself
   (the grid is on a slope) and keeps 27-42 mph for 14 s; the rebuild's
   drifted left into the hillside and stopped 13.7 s in (helper-124).
   **Fixed** (docs/wip/matching.md, "Handling"): the computer cars' lane
   check had its sides swapped (`ClassifyAIObjectDirection`), so they drove
   differently from the start and changed the player's start; plus the
   car's inertia constants and the float grouping of several physics drafts.
   Traced step by step against retail with `tools/fork/phystrace.py`: with
   the same per-step inputs the rebuild's car now follows retail's within
   0.05 units for 21 s (before: 15 units off after 10 s and stopped at 13 s).
   Second round (2026-12-05): bit-identical for 20 s, within 0.004 units for
   28 s (drive, ground contact, LookAt, box/sphere collision and resting
   contact sums pinned to retail's grouping); the computer cars stay
   identical to step 445.
4. The other worlds, the bonus vortex on the island (drafted, untested), the
   credits after Xalax.
5. The held brick in the brick builder hovering high in the 3D view is how the
   original draws it too (compared 2026-12-02, `docs/wip/brick-builder.md`).

## Open problems

- None blocking yet.
