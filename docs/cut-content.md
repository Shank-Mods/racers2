# Cut and unused content (PC release)

Static research, 2026-12-02 (original exe, decomp source and GAMEDATA.GTC; not
yet confirmed in game unless noted). Working files were in the session
scratchpad (`cut\`: full disassembly, string-usage and asset-reference tables).

## Cut features

- **Network / Internet multiplayer** (confirmed in game: the retail 2 PLAYER
  menu goes straight to Splitscreen). Menu 3 "Splitscreen / Network" and the
  host/join/session/lobby menus 0x14-0x17 are never opened; DirectPlay is never
  initialised and the message receiver is missing. Re-enabled in the fork
  behind `/network` (see `docs/wip/network.md`).
- **2-player Adventure and Bonus Game** (medium): the split-screen menu's
  confirm handler has branches for rows 3 (Adventure) and 4 (Bonus Game), but
  the menu only shows Arcade / League / Battle.
- **Older main menu** (menu 0: New Adventure / Load Adventure / Options / Quick
  race) — never opened; its confirm handler is empty.
- **PS2 leftovers:** memory-card menu 7 and ~20 `MC_*` strings, PS2 menu
  backgrounds and loading screens (40 files; the PC code hard-codes "PC"),
  `PS2 MC ICONS\LISTICON.ICO`, `DEMO_PS2`/`DEMO_PC` placeholders.
- **Vibration setting** (menus 0x10/0x12) is unreachable on PC; force feedback
  itself is live.

## Hidden but working in retail: cheat codes

`LegoCheatDetector` (0x00417630-0x004178a0), `StoryManager::ActivateCheat`
(0x00411eb0), sequences table 0x0053ec88. Entered on a menu screen with the
direction keys (each press within 2 s, whole code within 10 s); a sound
confirms. Direction mapping 0=Left 1=Right 2=Up 3=Down is medium confidence.

| # | Sequence | Effect |
|---|---|---|
| 0 | ←←← ↑↑↑ →→→ ↓↓↓ ← ↑ → ↓ | Unlock all worlds + bonus/car flags (in Adventure: everything) |
| 1 | → ↑↑ → ← ↓↓ ← | Unlock all worlds (in Adventure: also tracks, upgrades) |
| 2 | ↑ →→ ↑ ↓ ←← ↓ | Unlock all rewards |
| 3 | ↓ ← ↑↑↑ ↓ → ↑↑↑ | Adventure: all upgrades |
| 4 | ← → ← → ← → ← → ↑ ← ↓ → | Adventure: all bonus-game progress |
| 5-8 | ←← →→ ←← →→ then ↑→← / ↑←→ / ↓←→ / ↓→← | Unlock Arctic / Dino Island / Mars / Xalax |
| 9 | → ← → ↑ ↓ ← → ↑↑ | Toggle: race as Cassiopeia (Mars) |
| 10 | ← ↑↑↑ → ↑↑↑ ← ↑↑↑ → ↑↑↑ | Toggle: top-down camera, rain falls straight |
| 11 | ←←←← →→→→ ↑↑↑↑ ↓↓↓↓ | Toggle likely mirror mode; only with `fol` on the command line |
| 12 | ←←← →→→ ↑↑↑ ↓↓↓ ←←← →→→ | Toggle: field of view widens with speed (90°→140°) |
| 13 | ← → ↑ ↓ → ← ↑ ↓ … (20 presses) | Toggle: max Grip and Power |
| 14, 15 | ← ×10 / → ×10 | Defined, no effect |

## Original command-line switches

Display: `/options /width /height /bpp /hz /device /windowed /wireframe
/windowx /windowy`. Sound/paths: `/highqualitysound /lowqualitysound /nomusic
/nosfx /backlevel`. Race: `/track N /racers N /cars N`. Developer: `/overdraw
/foyer /explore /levelname <name> /startpos <object> /script <scene>
/savecontroldata /loadcontroldata` (record/replay input to `ControlData.dat`),
and `fol` (enables cheat 11). `/levelname geoff#\default world` points at an
unshipped developer test level.

## Unused text (113 of 964 string-table entries unreferenced)

- Cut ending dialogue: `NPC_END24`-`33` and `NPC_END17` (END MOVIE.TXT uses 1-23).
- Removed "try again?" prompts: `NPC_ARCLOS2`, `BNSARC_LOS2`, `BNSSAN_LOS2`.
- Taxi "hurry up" lines `NPC_TAXI_H1`-`H3`; jump-point lines `JUMPTEST3/4`,
  `CCJUMP1/4`; `NPC_LOMWIN7`.
- Labels: "Internet", "Credits", "Quit Exploration", "Confirm", "Change Car",
  "Current Score", "American"; network status texts.
- Credits names/roles missing from the roll: "Front End Programmer", "AI And
  Network Programmer", "Assistant Producer", "John Dunn", "Technicians",
  "Producers Assistant", "LEGO LOCALISATION".

## Unused files (sample; 1,667 of 5,767 files are never named, many are runtime-built names)

- High: `HUD\MAPS\SANDY5.MIP` (minimap for a nonexistent Sandy track 5),
  `HUD\NVIDIA LOGO.MIP`, old brick lists (`UNIQUEBRICKSOLD.TXT`, `…TEST.TXT`,
  `…VERSION10-16.TXT`), test-world patches in `EDITOR GEN\PATCHES\MODELS\`
  (LIGHTINGTEST, REVERBWORLD, DEFAULT WORLD, BONUS, MIKESAND, SANDY_MIKEM,
  WHATEVER), `HEIGHTMAP OLD.MIP`, developer notes (`CHARACTERS\WHAT IS ALL THIS
  ABOUT EH.TXT`, `FACE FRAMES README.TXT`, `NPC_TEMPLATE_SCRIPT.TXT`,
  `SCRIPT KEY VALUE PAIRS.TXT`).
- Medium: `ANIMATION\FROG_WALKER` (a frog creature never placed),
  `THEBERG\WALK_BALANCE.BSA`, older HUD pieces, older logo copies, a default
  sky box, `PITMOCK.MD2`, `CP_SPIRRAL`, `CP_POST`, `GBSHARD_02`.
- Low: some sounds (`SIREN`, `TELEPORT`, `GEEZA`, `COUNTDN`, `SGATEON/OFF`, `PBEAR01-08`).

## Worlds and layers

- Sandy Bay lists **Track 5 and Track 6** layers but has 4 tracks; Track 5
  crashes in retail too; Track 6 is untested.
- Suggestive editor layers (unverified): Dino "nice sky"/"bad sky"; Arctic
  "JayScriptStuff", "Reverb Areas"; Car Craze "EndMovie", "RR Challenge"; Mars
  "YouBeatBoss", "alien script stuff", "OLD_BASE", "old_outpost".
- "default world" is referenced but not shipped.

## Not cut (reachable in retail)

1 PLAYER offers Adventure, Arcade, Best Times, Time Attack and Bonus Game;
Time Attack races a ghost of your best lap (kept in memory only). League and
Battle are in 2 PLAYER. "Choose Bonus" is the Easy/Hard bonus-game choice.
Action replay is on the end-of-race menu. The Rock Raider parts and the Ghost
car are used.
