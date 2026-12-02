# Adventure mode: work in progress

Status file for the Adventure-mode effort; update with every commit.

## What works (rebuild, 2026-12-02)

- Main menu > 1 Player > Adventure > New Game > name > character builder >
  car builder (ready-made car) > "Loading Sandy Bay" > Sparky's intro
  cutscene (`scripts\sandy island\intro1.txt`) > free driving on Sandy Bay.
  Key script: `tools/fork/keys/adventure-start.keys` (no game args).
- Story step 1 -> 2: the second Sparky scene (`intro2.txt`, `$story
  PRE_TOWN_HALL`) plays when the player stands at Sparky and presses the
  trigger button. Key script `tools/fork/keys/adventure-sparky2.keys` with
  `--game-args "/warp"`: warp (F8) at 150 s, then RETURN/SPACE/E at
  156/160/164 s. The story moved to 2 between 160 and 166 s, so the trigger
  button is probably **E** (raw input bit 0x2000 = action 5 on this PC's WASD
  set; not yet isolated). After the scene the arrow points at the town hall
  (goal 183.2 87.2 -62.8).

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

1. Run `adventure-sparky2.keys`, then F8 again and E to start intro3 (town
   hall), check the 75 s scene. Isolate the trigger key (E vs SPACE).
2. Workman challenge (F8 to the goal, E): first story race; expect
   `RecordRaceResult` (`0x00411b10`) guard on a win, and the return to the
   foyer after the race.
3. Subtitle box during intro2 looked empty in one shot (helper-63): check
   whether the text is drawn (fade timing or a missing string).
4. Sparky's menu (`SPARKY FOYER.TXT`, `$sparkymenu`), yes/no (`0x00480060`),
   bonus games (other agent), other worlds, boss races (other agent),
   saving. Saves go to `Documents\Games\LEGO Racers 2\Saved Games`: back up
   GameSave and LR2.cfg first (unchanged so far).
5. Idea: a `/adventure` option that skips the menus and builders (saves
   ~70 s per run).

## Open problems

- None blocking yet.
