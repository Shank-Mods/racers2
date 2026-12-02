# Credits roll (work in progress)

Branch: drafted in a worktree branched from `work/thiscall-windows`.

## How the credits are reached

- Story (Adventure) only. `StorySession::IsCreditsDue` (`0x004117a0`) is true
  after the race on world 4, track 5 (the Xalax boss) in the game
  controller's race state (4).
- The race manager's state 7 (end-of-race scene, `boss_win`) then calls
  `RestartSecondaryRace(race, 1)` (`0x0040e830`): the race is replayed, and
  because the credits are due the race manager goes to state 12 instead of 0.
- State 12 (in `UpdateRaceManager`, `racemanager.cpp`) calls
  `BuildCreditsRoll` (`0x0040c460`) on the roll at GameController +0xd8
  (allocated by the game controller's setup, 0x2f0 bytes), moves every line
  one screen down, hides them, and goes to state 0 (set up the replay).
- The game controller's update, state 4 (`gamecontrollerupdate.cpp`, there
  called `GameControllerTimedEvents`), moves every line by the roll's scroll
  step each update, shows only the lines inside the visible area (0..1), and
  releases the roll once the last line has left the top.
- While the roll is active a replay cannot be skipped with a button (race
  manager state 2).
- Back to the menu: when the replay ends the race manager shows the results
  menu (secondary mode 0x29, state 8); quitting from there calls
  `FinishSecondaryRace` (`0x0040e8e0`), whose `EndRace` (`0x0040e730`)
  releases any lines still left, and the game controller returns to its menu
  state (2).

## The text

There is no separate credits file. Every line is a string of the language
table, `GAME DATA\TEXT\LEGO STRINGS.<language>` in `GAMEDATA.GTC` (English
source: `LEGO STRINGS.TXT`; tags `CRDH_*` for titles, `CRD_*` for names).
`tools/fork/gtc_extract.py "STRINGS.TXT" out.txt` extracts it. The string
index is the entry's position in that file (0x248 is `CRDH_ATD`).

Three styles, all font 3, centred at x 0.5, text flags 9:

| Style | Used for | Colour | Scale | Gap above |
| --- | --- | --- | --- | --- |
| title | company names (ATTENTION TO DETAIL, KABOOM, LEGO QA, ...) | 0xffff5a5a | 1.3 | 0.1 |
| role | job titles | 0xffffa000 | 1.2 | 0.1 |
| name | people and sentences | 0xffc3c3ff | 1.0 | 0 |

159 lines in eleven sections; the code comments give each line's tag and
English text.

## Done

- `BuildCreditsRoll` `0x0040c460`: drafted (STUB with body). Split into
  static helpers, one per section (`AddAttentionToDetailCredits` ...
  `AddDisclaimerCredits`) plus the style setup. Retail has one 7.9 KB
  function: the first 43 lines expanded in place, the other 116 as calls to
  `0x0040e360`; the draft calls `CreditsLine::Create` for all of them.
- `CreditsLine::Create` `0x0040e360`, `CreditsLine::GetBottom` `0x0040e430`,
  `CreditsLine::FitWidth` `0x0040e450`: drafted (STUBs).
- `RaceCreditsRoll` now names every field (visible area, scroll step).
- Everything compiles (`tools/fork/compile_one.py`); nothing has been run or
  compared with reccmp.

## Left

- Run it (see "How to test"); `/credits` is added but untested.
- reccmp comparison of the four functions; the split into helpers costs
  similarity in `0x0040c460` by design.

## How to test

Without finishing the story: start the rebuild with `/credits` (fork test
option, documented in `docs/fork-notes.md`). About a second after the main
menu it starts a one-player race on Xalax; before the countdown the race
manager goes through state 12 and builds the roll, which then scrolls up over
the race for about two minutes (title ATTENTION TO DETAIL first, the
disclaimer last). Add `/autodrive` so the car drives itself:
`quick_test.py --game-args "/credits /autodrive" --seconds 200 --shots 20,60,120`.
`/credits /race N` uses world N. What to look for: red section titles,
orange job titles, pale blue names, centred, no line wider than the screen,
lines appearing at the bottom and vanishing at the top, no crash when the
race ends and the results menu appears.
With a save that has reached the Xalax boss: win the boss race on world 4,
track 5; after the `boss_win` scene the race replays with the credits
scrolling over it, then the results menu appears.

## Menu guards outside scope.py (`FailDeferredSecondaryPath`)

The calls in `frontend/secondary/secondarydeferred.cpp` on this branch:

| Address | Function | State |
| --- | --- | --- |
| `0x00406930` | `RestartSecondaryBattle` | left: battle mode branch (drafted there) |
| `0x0040e870` | `StartSecondarySessionRace` | left: drafted on another branch (moved to `racemanager.cpp` there) |
| `0x00494de0` | `SendSecondaryNetworkRestart` | **drafted**, moved to `network/networkapplayer.cpp`: sends message 0x1b (PS2 `ThatsItManGameOverManGameOver`, really "leave the game"; the working name is kept to avoid touching the menu caller) |
| `0x00494e20` | `SendSecondaryNetworkNextRace` | **drafted**: message 0x1c, value 1 |
| `0x00494e60` | `SendSecondaryNetworkContinue` | **drafted**: message 0x1e, value 1 (play again) |
| `0x00497280` | `RequestSecondaryNetworkExit` | left: bonus games branch |

The three network senders are client-side menu requests (network races only;
not testable without two PCs). They compile; not run.