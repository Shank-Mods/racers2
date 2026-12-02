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
- Story 7 (all four challenges won): the arrow points at Sparky's jetty by
  the airship (goal 68.7 59.7 -497.6). F8 + E plays a scene that asks a
  yes/no question with NO preselected (helper-77, the yes/no box and
  Sparky's subtitle). Answering NO (RETURN) ends the scene and the island
  goes on. Answering YES (LEFT, RETURN; key script
  `tools/fork/keys/adventure-sandy-yes.keys`, about 4000 s because
  `/autodrive` sometimes loses a race and it is replayed) fades out and
  unloads the island. Twice the fork's `/warp` hook then read the freed
  player and crashed (fixed in 9fcf72ce: the hook now only reads the player
  in foyer states 1 and 9). What loads after YES is NOT seen yet: the third
  run (16:00) lost the fireman race to `/autodrive` four times in a row and
  was stopped before story 7.

## Fork test option `/warp` (not retail)

`src/frontend/foyer/foyerdebugwarp.cpp`, called at the top of
`FoyerManagerUpdate` (costs that STUB 24.83% -> 24.74%). With `/warp`:
F8 puts the car 10 units short of the arrow's goal (FoyerManager +0xd0,
valid flag +0xdc), facing it, while the foyer manager is in state 1; every
2 s a line (manager state, story step = StorySession +0x1de4, car and goal
positions) goes to `%TEMP%\lr2-foyer.log`. Delete the log before a run.
F7 (state 1, story 3-6) skips the current Sandy Bay challenge: marks its
track (step - 2) won and advances the story step, as a won challenge race
would, and re-points the arrow. Limited: it skips the win scenes, which
move the next challenger into place (`FIREMANWIN.TXT` moves the policeman),
so after F7 to step 6 F8 + E at the arrow did nothing (no policeman there).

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

1. See what happens after YES at Sparky (story 7): rerun
   `adventure-sandy-yes.keys` (`--game-args "/warp /autodrive"`,
   `--seconds 4000`; it takes 35-65 min because `/autodrive` often loses the
   fireman race, which is then replayed). A faster route would help: make
   `/autodrive` win more reliably in story races, or a faithful skip that
   plays each challenge's win scene (F7 skips without them, so the next
   challenger is not in place).
2. Then: the Sandy Bay boss race / next world, Sparky's menu
   (`SPARKY FOYER.TXT`, `$sparkymenu`), the bonus vortex on the island
   (drafted, untested), saving. Saves go to
   `Documents\Games\LEGO Racers 2\Saved Games`: back up GameSave and LR2.cfg
   first (unchanged so far; backup in
   `C:\Users\lab2\Documents\Claude\LR2 Decomp\save-backup-adventure`).
3. The held brick in the brick builder hovering high in the 3D view is how the
   original draws it too (compared 2026-12-02, `docs/wip/brick-builder.md`).

## Open problems

- None blocking yet.
