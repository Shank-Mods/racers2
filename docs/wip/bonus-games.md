# Bonus games: work in progress

Branch `worktree-agent-afaa920d60f58a5b8` (from `work/thiscall-windows` at
adaf022). Status (2026-12-02): the whole bonus game path is drafted from the
retail disassembly and every changed file compiles with VC6. Nothing has been
linked into a full build or run yet.

## What was done

- **Dispatch tables fixed.** The six bonus classes now use complete 36-slot
  tables (`g_bonusGameDispatch`, `g_sandy/dino/arctic/mars/xalaxBonusGameDispatch`)
  defined at the end of `src/game/modes/bonusgamemanager.cpp`, typed by
  `BonusGameDispatch` in the new `include/game/modes/bonusgamemanager.h`.
  The generated 26-slot tables were removed from `weapontables.cpp/.h` and
  from `tools/fork/gen_weapon_tables.py` (regenerating gives the same file).
- **Class layout** in the new header: `BonusGameManager` (0x15c),
  `ArcticBonusGame` (0x168), `SandyBonusGame` (0x208), with state enums.
- **Drafted functions** (all in `bonusgamemanager.cpp`, ascending address):
  gravity 0x004954b0; Dino 0x004954f0, 0x00495540, 0x00495590; Arctic
  0x004956d0, 0x00495730, 0x00495780, 0x004957d0, 0x00495830, 0x00495850;
  update slot 0x00496e70; Begin 0x00496f00; Restart 0x00497090; Quit
  0x004971d0; award callback 0x00497280 (moved out of secondarydeferred.cpp,
  renamed `NotifyBonusGameAwarded`; the results-menu caller in
  secondarymanagerlifecycle.cpp now calls it); states 0x004972a0,
  0x00497300, 0x004973c0, 0x004978b0, 0x004979d0, 0x00497a50; pickups
  0x004974f0, 0x004975b0, 0x004984f0; best time 0x00497780; end 0x00497820;
  HUD 0x00497a90, 0x00497b10, 0x00497be0, 0x00497c80, 0x00497d20,
  0x00497d80, 0x00497ee0, 0x00497f50, 0x00498100, 0x00498120, 0x004981d0;
  Xalax 0x00498310, 0x00498360, 0x004983b0 (also Mars); Mars 0x00498470,
  0x004984c0; Sandy 0x00498640, 0x004986b0, 0x00498720, 0x00498770,
  0x004988d0, 0x00498a70, 0x00498b60, 0x00498c80, 0x00498db0, 0x00498e70,
  0x00498fe0, 0x00499100, 0x00499140, 0x004991c0, 0x00499280, 0x004992e0,
  0x00499410. Existing ones were converted to the class layout.
- **Shared-file additions** (small): `SetControllerWorldScore` 0x0040af90
  (racesupport.cpp); `GameControllerSelection::SetBonusCompleted` 0x0040b200
  and `IsBonusCompleted` 0x0040b220 (gamecontrollerunlocks.cpp, declared in
  gamecontroller.h); `NotifyBonusGameWon` 0x004114a0 (secondarymenustate.cpp);
  `GameAnimatedObject::SetLaunchVelocity` 0x004c24b0 and the field +0x288
  (gameanimatedobject.cpp/.h); secondarydeferred.cpp/.h lose the 0x00497280
  stub; secondarymanagerlifecycle.cpp includes the new header.
- **Fork test option** `/bonus W N` in
  `src/frontend/menu/controllerstartupscene.cpp`, documented in
  `docs/fork-notes.md`.

## How a bonus game starts and ends

- Session: `m_mode` 4, `m_selectedMode` the world (0 Sandy, 1 Arctic,
  2 Dino/Adventurers, 3 Mars, 4 Xalax), `m_track` the bonus game number,
  1 or 2. Adventure (`m_unk0x04` != 0) comes from foyer state 6; the
  1 Player menu's option 4 also sets mode 4 (non-Adventure).
- `GameController::Update` state 1 maps mode 4 to state 6.
  `PrepareSelectedGameModeScene` loads the world's "Static" and "Bonus"
  layers and builds the race HUD with the bonus parts (racehud.cpp calls
  `SetBonusGameHudObjects`). Then state 6 calls slot +0x54 (Begin) with
  `m_track - 1`.
- Begin: intro event list in Adventure ("bonus_intro_1/2"), else an NPC
  "press a button" text (state 1). The first button press after a release
  starts the music and the racer (state 2).
- State 2 (slot +0x7c): clock with warning beeps, pickups collected through
  "HIT A BONUS PICKUP" (slot +0x68), delivered one every 0.5 s within
  sqrt(500) of the target (slot +0x78); a racer hit drops them (slot +0x6c).
- Won (`delivered >= needed`) or time out: message 0x23 / 0x8b blinks 5 s;
  the time is recorded as best when better. Adventure: "bonus_win" (first
  win only, recorded by `NotifyBonusGameWon`) or "bonus_lose" event list;
  then the award menu 0x30 (first win) or the results menu 0x29.
- Quit (slot +0x5c): Adventure returns to the island (session mode 7,
  controller state 2, requested state = world); otherwise the main menu.

## How to test (once built)

Run the rebuild with `/bonus W N`, e.g. `/bonus 2 1` (Dino, first game) or
`/bonus 0 1` (Sandy taxi). Expected:
1. About 1 s after the main menu, the world loads with its Bonus layer.
2. An NPC text asks for a button; the racer is frozen.
3. Press a key (after releasing all): music starts, the racer drives, the
   clock (race HUD text 5) counts down from the limit (Dino 330 s).
4. HUD: the map with pickup markers, the player arrow and the target, the
   "0/6" counter and five grey icons.
5. Drive into pickups (up to 5 carried; icons turn full), then to the target:
   one delivered every 0.5 s, the counter rises.
6. On winning or at 0:00 the message blinks for 5 s, then the results menu.
Sandy: walk-up passengers are marked by a floating marker; the action button
(input bit 0x2000) picks one up (event list "pickup%i"), drive to its
target (blinking on the map), drop-off scene, repeat.
Arctic: five balloons make the car float (gravity x -0.2); after 8.5 s the
balloons drop ("BONUS_ARC1" text after 1 s).

## Uncertainties

- Not linked or run. Possible runtime failures: other unrecovered callees
  on the path (the menus 0x29/0x30 for mode 4, race HUD template for
  bonus mode, PrepareSecondarySessionPlayers for mode 4 racers).
- Retail quirks kept on purpose: Mars Restart does not reset the time limit;
  Sandy's pickup writes the "riding" state for index `m_pickupCount`, not
  the picked passenger; Sandy's pickup scene without an event list never
  leaves taxi state 2; Arctic's update has no warning beeps and wins only on
  `delivered == needed`.
- The player arrow's angle is passed through `GlobalOverlaySprite::SetType`
  (retail stores the float in that word); its meaning there is assumed.
- Passenger field +0x2e8 (GameAnimatedObject) is written raw (1 walking,
  0 seated); not named.
- `SandyBonusGame::m_unk0x1a0` is only ever cleared.
- `0x00534750` (pickup/drop-off scene delay) is 0.0, so the scenes start on
  the first frame.
- Matching has not been measured (no full build); all drafts are STUB or
  "inside the inventory entry" comments.

## What is left

- A full build, `tools/compare.py`, and a run of `/bonus W N` per world.
- Check the results/award menus (0x29, 0x30) and their mode-4 options at
  runtime.

## Played to a win (2026-12-03)

Driven by the fork option `/autobonus` (`docs/fork-notes.md`, in-game test
hooks: a key-pressing driver with the real physics), started with `/bonus W
N` (not Adventure) or from an Adventure story race through a bonus vortex.

- **HUD positions reader fixed** (`ReadRaceHudPositions`, `0x0042db40`):
  `FUN_0045dcb0` moves the file cursor past a line; retail then reads the
  line's tokens with a second cursor from the line's start (the copy at
  [esp+0x20], `0x0042dbbb`). The rebuild read them with the file cursor, so
  after a line that ended without a comment the next line was skipped: from
  entry 0x3f on the table was shifted by three (68 entries instead of 73).
  Only the bonus game HUD uses those entries: the map (0x41/0x42) was drawn
  as a strip along the top of the screen, and the "TIME LEFT" text, the
  carried icons and the "0/6" counter were missing. Now all show (map
  bottom right with the pickups, the arrow and the target; helper-118). The
  race HUD's entries (0x00-0x3e) were not affected.
- Won (2026-12-03, `/bonus W N /autobonus`): Dino 1 (6/6), Dino 2 (8/8),
  Xalax 1 (8/8), Sandy 1 (3 passengers, the taxi pick-up with E and the
  drop-off scenes work; helper-119), Arctic 1 (8/8 with 0.6 s left: the
  balloons lift the car, the float ends after 8.5 s; helper-120); Dino 1 and
  2 also in the Adventure.
- Not won by the driver in 3-4 tries each (game logic seen working, the
  driver too weak): Sandy 2 (2/5 in 240 s), Arctic 2 (best 7/8), Mars 1 (best
  6/10: the chasers knock the load off again and again), Mars 2 (best 3/10:
  the target sits behind ridges the straight-line driver does not get round),
  Xalax 2 (best 9/10). Wins there need route planning (or a person). Each: the won message (blinking 5 s), then in the
  Adventure the `bonus_win` scene, **CHOOSE AWARD (GRIP / SHIELD / POWER)**,
  3 s, **END OF BONUS GAME (CONTINUE / PLAY AGAIN / EXPLORE / QUIT
  ADVENTURE)**, CONTINUE back to the world's hub. Outside the Adventure the
  results menu comes at once (menu 0x29).
- Award recorded: after Dino 1 (SHIELD chosen) the story's award levels
  (StorySession +0x1dfc) went 0,0,0 -> 0,1,0 and the reward word gained
  bit 19 (world 2, game 1 completed); after Dino 2 (SHIELD again) 0,2,0 and
  bit 20. The island HUD's shield counter showed 1, then 2.
- Winning Dino 1 a second time: no award menu and no `bonus_win` scene
  (`NotifyBonusGameWon` says already won), straight to END OF BONUS GAME;
  the award levels stayed the same.
- Racers that touch the player make him drop his whole load (Mars especially).
- Key script for the Adventure route: `tools/fork/keys/adventure-bonus-dino.keys`.
