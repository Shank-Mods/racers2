# The last unfinished-code guards

Branch `worktree-agent-a944cc75d2a132ce7` (from `work/thiscall-windows` at
72ee438). A guard (`ReportUnfinishedFunction`) stops the game with the retail
address of code that was not written yet. This note lists every remaining one,
what it is, and whether normal play can reach it.

"Development mode" below is the application's dispatch slot +0x14. In the
retail executable that slot is 0x00403910 (`xor eax, eax; ret`), so it is
always off: code behind it cannot run in the shipped game.

## Drafted (reachable in normal play)

| Guard | What it is | Result |
| --- | --- | --- |
| 0x0043ab40 (trackpickups.cpp) | PS2 FoyerManager::GoToBonus, now `GoToFoyerBonusGame` in foyermanager.cpp. A bonus vortex touched on a world hub (session mode 7, foyer state 1): sets the session track to bonus + 1, fades out into foyer state 6 (which loads the bonus game, session mode 4) and makes the hub reopen at scene vortex index + 5. | Drafted, 80% (the only difference is the existing `StartFoyerSceneSelectionTransition` taking its argument in EDX instead of on the stack). |
| 0x0040e970 (trackpickups.cpp) | PS2 RaceManager::QuitRaceToBonus, now `RaceManager::QuitToBonusGame` in racemanager.cpp. A bonus vortex touched during a story race (session mode 6): ends the race and unloads the track, sets track bonus + 1, session mode 4, and returns the game controller to state 2 with the selected world requested. | Drafted, 100% instruction match (kept STUB: no new FUNCTION markers on this branch). |

Calling them from `ActivateStoryBonusVortex` (0x004113e0) also raised that
function from 73% to 90%.

### Bug fixed on the way (foyermanager.cpp, FoyerManagerUpdateObject 0x0043a480)

States 4 (start a story race), 6 (start a bonus game) and 8 (leave the foyer)
had the game controller's +0x5c and +0x60 swapped. Retail (0x0043a889,
0x0043a90a, 0x0043a9b2..0x0043a9e6) writes `m_stateStarted = 0` and
`m_requestedState = selected world`; the draft wrote `m_stateStarted = world`
and `m_requestedState = 0`, so state 2 reloaded world 0 instead of the selected
world (harmless only while in world 0), and leaving the foyer with no pending
transition reloaded world 0 instead of going back to the main menu (retail
leaves `m_requestedState` untouched there). The foyer edit is limited to these
three cases plus the new `GoToFoyerBonusGame`.

**How to reach it in game:** Adventure, on a world hub or during a story race,
drive into a bonus vortex (the spinning tornado). The game should fade out and
load that world's bonus game (session mode 4, track 1 or 2 by the vortex's
colour). After the bonus game the hub should come back.

## Removed without new code

| Guard | What it is | Result |
| --- | --- | --- |
| 0x00533b84, 0x00533b70 (weaponclasses.cpp) | Dispatch tables, not functions: the shockwave weapon's two embedded parts, the snowflake cloud at +0x194 (table 0x00533b84: no-op, return 1, no-op, draw 0x0048b330, shutdown 0x0048b440) and the ring at +0x5b4 (table 0x00533b70: initialize 0x0048a7a0, reset draws 0x0048aa00, no-op, draw 0x0048aa10, shutdown 0x0048ab40). | All slots were already recovered in weaponshockwave.cpp, which swapped the real tables in when the weapon was deployed ("not in retail"). `ConstructWeaponShockwave` now installs the real tables, as retail does, and the placeholder tables and the swap are gone. The guards were only hit if a table slot ran before deployment (none does in the rebuild), so nothing changes in play. |

## Not reachable in normal play (left as guards)

| Guard | What it is | Why unreachable |
| --- | --- | --- |
| 0x004b50f0 (killspheresupervisor.cpp) | Kill sphere per-frame slot +0x18: draws the sphere (debug shape). Kill spheres/boxes are the out-of-bounds zones that put a car back on the track; that part (`KillSphereSupervisor::Contains`) is recovered and not guarded. | **Drafted, guard removed** (docs/wip/dev-tools-viz.md). Development mode only, and draws nothing even then: retail never creates the shared viz model. |
| 0x004b5150 (killspheresupervisor.cpp) | Kill box setup slot +0x10: in development mode builds a debug mesh; the normal path (register with the supervisor, halve the size) is recovered. | **Drafted, guard removed.** In development mode retail does not register kill boxes with the supervisor (the old draft did). |
| 0x004b5330 (killspheresupervisor.cpp) | Kill box per-frame slot +0x18: draws the box. | **Drafted, guard removed** (same as 0x004b50f0). |
| 0x004f82c0 (watersheet.cpp) | cWaterSheet factory slot +0x0c: converts an old (version 1, 0x1d4-byte) template record. | Factory entries are only reached through `GameObjectFactoryRegistry::Find` (0x004bd150), whose only caller, `ConstructByClassName` (0x004bd1b0), calls slot +0x04 only. No code reads slot +0x0c (editor/tool path). |
| 0x005001a0 (gamelightobjects.cpp) | Ambient light factory slot +0x0c (table 0x0053741c): the same record conversion. | Same as above. |
| 0x004c84c0 (terrainobject.cpp) | Inside cTerrain2's setup: building the ground from "HeightMap.tga" and counting texture layers when there is no "TerrData.tdf", or in development mode. | **Drafted, guard removed** (docs/wip/dev-tools-terrain.md). Every terrain directory in FILELIST.INF that the game ships (Adventurers, Arctic, Car Craze tracks 1-5, LOM, Sandy Island) has TERRDATA.TDF, and no HeightMap.tga is shipped at all. |
| 0x004bc860 (checkpoints.cpp) | Checkpoint debug arrows. | **Drafted, guard removed** (`CheckPointSupervisor::DrawDebug`). Development mode plus the never-set flag 0x0067a068; draws through the viz buffer, so nothing appears (see 0x004b50f0). |
| 0x004d0c80, 0x004d0ee0 (splineobject.cpp) | Spline editor model (arrows and tangent lines; the "diamond" path is only bound) and its release. | Removed: drafted, see docs/wip/dev-tools-editor-models.md. |
| 0x004f6eb0 (terrainobject.cpp) | Saving the terrain editor's height offsets ("ModData.hmd") at shutdown. | **Drafted, guard removed** (terraineditor.cpp). Its flag (+0x4ad8) is never set in retail. |
| 0x004d4a50 (terrainocclusion.cpp) | Generating the occlusion maps. | **Drafted, guard removed** (docs/wip/dev-tools-occlusion.md). Retail never passes `p_generate`; the fork option `/generateocclusion` does. |
