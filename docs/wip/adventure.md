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

## Fork test option `/warp` (not retail)

`src/frontend/foyer/foyerdebugwarp.cpp`, called at the top of
`FoyerManagerUpdate` (costs that STUB 24.83% -> 24.74%). With `/warp`:
F8 puts the car 10 units short of the arrow's goal (FoyerManager +0xd0,
valid flag +0xdc), facing it, while the foyer manager is in state 1; every
2 s a line (manager state, story step = StorySession +0x1de4, car and goal
positions) goes to `%TEMP%\lr2-foyer.log`. Delete the log before a run.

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

1. After the story race: press RETURN on the results screen and check the
   return to the Sandy Bay foyer (story 4, arrow to the postman), then the
   postman/fireman/policeman challenges (story 4..6 -> 7).
2. Subtitle box in the foyer scenes (helper-63, helper-65): the speaker's
   name draws but the text does not, and the box looks broken (a solid blue
   block from x 15 to 495 overlapping a frame from 220 to 745). The builders'
   help text (same text box, fixed position) draws. Compare with the
   original's intro1 (reachable on retail with adventure-start.keys and
   `--exe retail --no-attach`, shots at 80-110 s);
   `InitializeNestedNpcTextBox` (`0x00437dc0`) lays out the 9-slice.
3. Sparky's menu (`SPARKY FOYER.TXT`, `$sparkymenu`), yes/no (`0x00480060`),
   bonus games (merged from another agent), other worlds, boss races (other
   agent), saving. Saves go to `Documents\Games\LEGO Racers 2\Saved Games`:
   back up GameSave and LR2.cfg first (unchanged so far; a backup is in
   `C:\Users\lab2\Documents\Claude\LR2 Decomp\save-backup-adventure`).
   Remaining story-path guards named by the coordinator: bonus vortex exits
   `0x0043ab40`, `0x0040e970`; credits `0x0040c460` (after the Xalax boss).
4. Idea: a `/adventure` option that skips the menus and builders (saves
   ~70 s per run).

## Open problems

- None blocking yet.
