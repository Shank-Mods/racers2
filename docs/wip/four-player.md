# 3-4 player split screen: feasibility (2026-12-03, static research, not started)

Verdict: medium-sized and doable as a fork option. The engine underneath is not
limited to two players; the 2-player limit lives in a thin game layer.

| System | Size | Notes |
| --- | --- | --- |
| Session / racers | Small | 8 racer slots, kind 1 = human checked in loops; PrepareSecondarySessionPlayers (0x00428650) forces 2 racers / 2 humans in 2-player mode (no AI in retail 2P) |
| Cameras / rendering | Small | RenderAllObjects (0x004aa8e0) loops over every camera; renderer has 16 viewports; layouts only in two split-mode switches (CreateControllerCameras 0x004092d0, UpdateControllerScene 0x00409440); GameController::m_cameras has 3 slots (slot 2 = full screen) |
| Audio | Small | up to 8 listeners; each split camera already registers one |
| Weather / cinematics | Small | rain/snow and the cinematic director already hold 4 views; only the count function (0x0045c360) returns 1-2 |
| HUD | Medium | layout files are fractions of the viewport (a 2x2 quadrant can reuse the 1-player layout); RaceHudManager::m_huds[2]; layer tag 3 already means "any camera"; overlay pool 300 sprites / 200 texts is tight for 4 HUDs |
| Input | Medium | 12 controllers / 32 devices / 8 per-racer controllers underneath; only 2 saved control sets (m_pairGroups[2]); 3-4 players need gamepads |
| Battle / race logic | Small-medium | knock-out already N-player; FindOpponent (0x004067e0) returns "the other racer"; win message assumes top/bottom |
| Menus, names, results, strings | Large | car/character selection uses a 1-bit "whose turn" flag; names m_names[2]; only 1UP/2UP strings |

No evidence the developers planned more than 2 players (no 3UP/4UP strings).

Suggested approach:
1. Prototype without menus: a `/players N` option (like `/battle`), joysticks 0-3, a new split mode 3 (2x2), fork-side camera array, HUD count up to 4 with tags avoiding 3, reverb/cinematic view counts, nearest-opponent FindOpponent.
2. Playable: HUD scale for quadrants, larger overlay pool, fork config for control sets 3-4.
3. Menus last: turn counter, 4 names, 3UP/4UP strings, results layout.
Fork arrays must live outside retail structures (as the network feature does).

Detailed locations: see the research notes (scratchpad splitscreen\ folder) and
the files named above.
