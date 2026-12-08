# Untouched code

Functions of the original that have no rewritten code yet, from
`tools/fork/scope.py` (2026-12-02, on top of `work/thiscall-windows`):

```sh
python tools/fork/scope.py . build/msvc/reports/LEGORACERS2.json --list
```

An inventory entry (no thunks, no xiph/ogg candidates, nothing from the C
runtime at 0x0050d8b0) is untouched when no source file names its address, or
when the only code for it is a `ReportUnfinishedFunction` / `WEAPON_GUARD`
guard. Two refinements over the first version of the script: a comment naming
an address *inside* the entry (an unsplit function, "Retail 0x... (inside the
inventory entry at 0x...)") counts as drafted, and a STUB whose body reports
its own address only on one path (for example the terrain editor path in
`InitializeTerrain`) counts as drafted. With them the total drops from
130.1 KB to 125.1 KB (11.9% of the game's code).

## Overview by area

| Area | Bytes | Status |
| --- | ---: | --- |
| DirectShow base classes `0x0049b940`-`0x004a21b0` ("AMUnblock", "LoadRegTypeLib", called from `MovieTextureRenderer`) | 26,528 | **Not game code.** The DirectX 8.0 SDK BaseClasses sample, which the rebuild builds and links; annotated as LIBRARY in `library_strmbase.h`, 267 of 272 bodies exact (`docs/library-identification.md`). Nothing to draft. |
| Boss racers: `LegoBergRacer` / `cBergAIObject` (`0x0043dde0`-`0x0043e9b0`, `0x00453330`-`0x00454c80`), `LegoMechRacer` / `cMechAIObject` (`0x00445be0`-`0x00447290`, `0x004597c0`-`0x0045b1f0`), walker helper `0x00452460` | 19,264 | **Skipped: owned by another agent** (boss races; drafted on another branch, being merged). |
| Static initialisers of header constants and factory names (16-32 byte functions writing one float or "noname"; about 450 of them) | 12,976 | Not needed: the rebuild's own static initialisation produces the values. Matching work only. |
| Bonus games: `BonusGameManager` states, Sandy taxi game, Arctic balloon/barrel game (`0x004954e0`-`0x00499a00`) | 9,664 | **Skipped: owned by another agent** (bonus games; drafted on another branch, being merged). |
| Terrain editor path: `Terrain2::CreateGridInfo`, `CreateMipLevels`, `CreateMipEdges`, `ApplyOffsetHeights`, `GetTerrainHoles`, the `TerrData.tdf` writer, `eInitEditorData` (`0x004c9260`-`0x004cc300`, `0x004f6de0`-`0x004f71f0`, `0x004f5c40`) | 9,408 | Not needed to play: the shipped tracks have `TerrData.tdf`, which `ReadTerrainData` loads. Only the development mode rebuilds the ground from `HeightMap.tga`. |
| Brick builder `0x00401000`-`0x00404000` (`BrickManager`, saved car `saved.ccd`, unique bricks) and `0x00404e8e` | 8,864 | **Skipped: owned by another agent** (brick builder; drafted on another branch, being merged). |
| Credits roll `0x0040c460` (7,936 bytes, "Too Many Strings in credits.") and its three helpers | 8,240 | Story ending only. Candidate after the in-race work (see below). |
| Debug visualisation (`vizAddMesh`, `VizCube/Cone/Sphere/Arrow/CylinderGeneric`, checkpoint debug arrows `0x004bc860`) | 6,560 | Development mode only. |
| Editor-only models: `AIQuad::MakeModel`, `Spline::MakeModel`, control point diamonds (`0x004b57e0`-`0x004b5ff0`, `0x004d0b50`-`0x004d2cb0`) | 5,936 | Development mode only (the spline and AI quad constructors already skip them). |
| Occlusion generation `OcclusionDeterminer::CreateStaticInformation` (`0x004d4a50`-`0x004d5be0`) | 4,496 | Not needed: the game loads "Occlusion Data". |
| Fireworks `FireWork::Update` and its render (entries `0x00474db0`, `0x00474280`; the render `0x00475900` lies inside `0x004758d0`) | 2,912 | **Playable gap**: both are guards in `g_fireWorkDispatch`, and the effects manager runs every system's update each frame. First to draft. |
| Foyer / trigger helpers (`0x0043acb0`, `0x0043ad10`, `0x0047dd70`-`0x0047f0b0`) | 1,184 | **Skipped: owned by another agent** (Adventure/foyer). |
| Story manager hooks (`StoryManager::GoldenBrickCollected` `0x00411260`, `BonusVortexActivated` `0x004113e0`, `NotifyBonusGameWon` `0x004114a0`, `RecordRaceResult` `0x00411b10`, `TrackLockData` helpers `0x0040b360`-`0x0040b4e0`) | 944 | **Skipped: owned by another agent** (story session). |
| Profiler `0x004e74c0` | 864 | Development only. |
| Other small pieces (about 10 KB; see the listing) | 10,259 | Mostly helpers whose drafted callers already do the work in line (renderer `0x004dddc0`, `0x004e9560`, `0x004e1c80`, `0x004ea130`; collision pair list `0x005077a0`-`0x00507d00`; texture lock `0x004aeac0`). Real gaps among them: battle mode (this branch) `BattleManager::UpdateBattleInfo` `0x00406710` and `EndBattle` `0x00406880`; DirectSound 3D `0x004f03b0`, `0x004f1310`-`0x004f1860`; audio channel helpers `0x004b07e0`-`0x004b0a20`; DirectSound error text `0x00503180`; ogg stream helpers `0x00503580`, `0x00504aa0`, `0x00505010` (probably library code missing from the xiph list); `World::InitialiseObject` `0x004e63a0`; network `0x004942f0`-`0x004943b0`. **Taken by a second drafter** (not this branch): the DirectSound 3D, audio channel, DirectSound error text, ogg, `World::InitialiseObject` and network items. |

## Drafting plan and progress

Order: what a normal race (or battle) reaches first, then size.

| Step | Target | State |
| --- | --- | --- |
| 1 | Fireworks: trail spark `0x00474db0`, update `0x00474e70` and render `0x00475900` in `scene/effects/fireworks.cpp`, wired into `g_fireWorkDispatch` | **done** (compiles; unrun). `0x00474280` (48 bytes) is a shared helper whose callers already work; left. |
| 2 | Battle mode: the whole update state machine `0x004060b0` (it was a STUB whose body was a guard), `UpdateBattleInfo` `0x00406710`, `EndBattle` `0x00406880`, `RestartBattle` `0x00406930` and `QuitBattle` `0x00406960`, all in `game/modes/battlemanager.cpp` | **done** (compiles; unrun) |
| 3 | Credits roll `0x0040c460` | next |
| 4 | Menu guards that scope.py does not see (`FailDeferredSecondaryPath` in `frontend/secondary/secondarydeferred.cpp`) | `RaceManager::NextRace` `0x0040e870` **done** (moved to `racemanager.cpp`). Left: network restart/next/continue `0x00494de0`-`0x00494e60` (network, the second drafter's area) and `0x00497280` (bonus game area). |

## Full listing

Groups are sorted by untouched bytes. Each line: address, size, PS2 name map
suggestion (h/m/l confidence), strings, dispatch tables holding the address,
and callers (named when they have rewritten code). Static initialisers of 32
bytes or less without other notes are counted but not listed; groups made only
of them (452 functions, 10,672 bytes) are left out.

```text
## 0x0049b940-0x004a21b0  26528 bytes in 156 functions
  0049b940    240  called by 0049d070
  0049ba30     32  table 00534d64
  0049ba50    208  called by 0049ba30
  0049bb20    304  table 005348c0, 00534d7c, 00534f74
  0049bc50    256  table 00534d58; called by 0049dd00
  0049bd50    192  called by 0049be10, 0049c2e0
  0049be10    560  table 005348cc, 00534d88, 00534f80
  0049c050    288
  0049c170    192  table 005348b8, 00534d74, 00534f6c
  0049c230    112  table 0053488c, 00534d48, 00534f40
  0049c2a0     64  table 00534904, 00534dc0, 00534fb8
  0049c2e0     64  table 00534920, 00534ddc, 00534fd4
  0049c320     32  table 00534924, 00534de0, 00534fd8
  0049c340     32  table 00534930, 00534dec, 00534fe4
  0049c360     32  table 00534914, 00534dd0, 00534fc8
  0049c380    224  table 00534928, 00534de4, 00534fdc
  0049c470     48  table 00534908, 00534dc4, 00534fbc
  0049c4a0    224  table 00534dac; called by 0049d450
  0049c580     48  table 0053493c, 00534df8, 00534ff0
  0049c5b0     96  table 00534940, 00534dfc, 00534ff4
  0049c610    720  table 00534934, 00534df0, 00534fe8
  0049c8e0    128  table 0053490c, 00534dc8, 00534fc0; called by 0049ba50
  0049c960    288  called by 0049c8e0
  0049ca80    176  called by 0049c960
  0049cb30     64  table 00534900, 00534dbc, 00534fb4
  0049cb70     32  called by 0049be10, 0049cb30
  0049cb90    176  table 00534918, 00534dd4, 00534fcc
  0049cc40    112  table 0053491c, 00534dd8, 00534fd0; called by 0049ba50
  0049ccb0     48  called by 0049be10, 0049c050, 0049c340, 0049c380
  0049cce0     80  called by 0049c170
  0049cd30     32  table 00534e98
  0049cd60    160  table 00534e7c
  0049ce00    160  table 00534e80
  0049cea0    192  table 00534e84
  0049cf60     32  table 00534eb8
  0049cf80     48  table 00534ebc
  0049cfb0    192  table 00534e6c
  0049d070    160  called by 00499920 MovieTextureRenderer::MovieTextureRenderer
  0049d110     32  table 00534f5c
  0049d130     48  called by 00499a00 MovieTextureRenderer::~MovieTextureRenderer, 0049d110
  0049d160    192  table 00534958, 0053500c; called by 0049d070
  0049d220     48  table 00534860, 00534d1c, 00534e44
  0049d250     32  table 005348e0, 00534f94
  0049d270    320  called by 0049d450
  0049d3b0     48  called by 0049d3e0, 0049d450
  0049d3e0     64  table 00534954, 00535008
  0049d420     48  table 005348d4, 00534f88
  0049d450   1728  table 005348d8, 00534f8c
  0049db10     64  table 00534834, 00534ee8
  0049db50     64  table 00534838, 00534eec
  0049db90    128  table 0053483c, 00534ef0
  0049dc10    144  table 00534844, 00534ef8
  0049dca0     96  called by 0049dd00
  0049dd00    448  called by 0049dd00
  0049dec0    160  table 00534894, 00534f48
  0049df60     32  called by 0049fcc0
  0049df80    240  called by 0049bc50
  0049e070     96  called by 0049b940
  0049e0d0    448  called by 0049ba50
  0049e290    176  called by 0049be10
  0049e350    176  called by 0049be10
  0049e400    240  called by 0049c050
  0049e4f0    208  table 005348ac, 00534d68, 00534f60
  0049e5c0     80  table 00534890, 00534d4c, 00534f44
  0049e610    240  table 00534d50; called by 0049dec0
  0049e700    352  called by 0049c050, 0049ca80, 0049dec0, 0049fed0
  0049e860    192  called by 0049e4f0, 0049ea30
  0049e920     32  table 00535054
  0049e950    224  called by 0049e920
  0049ea30    224  table 00535040
  0049eb10    272  table 00535044
  0049ec20     64  table 00535048
  0049ec60     48  table 0053504c
  0049ec90     48  called by 0049eb10
  0049ecc0     96  called by 0049ede0, 0049fa70
  0049ed20     32  table 00535074
  0049ed40    160  called by 0049ed20
  0049ede0    816  table 00535060
  0049f110     32  table 0053506c
  0049f130    240  called by 0049fc60
  0049f220    128  called by 0049fcc0
  0049f2a0    480  called by 0049fcc0
  0049f480    192  called by 0049f540, 0049f620
  0049f540    224  called by 0049f620
  0049f620    224  called by 0049f2a0
  0049f700    592  called by 0049cfb0
  0049f950    288  called by 0049f700
  0049fa70    496  table 00534e64
  0049fc60     96  called by 0049cce0
  0049fcc0    464
  0049fe90     64  called by 0049cf60
  0049fed0    352  called by 0049c610
  004a0030     80  table 00534e28
  004a0080    192  table 00534e2c
  004a0140     48  called by 0049ce00
  004a0170    128  called by 0049cea0
  004a01f0    480  called by 0049e700
  004a03d0     32  called by 004a0440
  004a03f0     48  called by 0049e0d0, 0049f220, 004a0fe0, 004a1990
  004a0420     32  strings "OleAut32.dll"; called by 004a0c80
  004a0440     64  called by 0049e070, 0049f130, 004a0de0
  004a0480    176  called by 0049df80, 0049f2a0, 004a0e10
  004a0530     48  called by 0049dd00, 0049df80, 0049e950, 0049ed40
  004a0560     32  called by 0049b940
  004a0580     16  called by 0049ba50
  004a0590     64  called by 0049cfb0
  004a05d0     80  called by 0049e5c0, 0049fa70
  004a0620     80  called by 0049c230
  004a0670     32  called by 0049e610, 0049f130
  004a0690    912  called by 0049dd00
  004a0a20    560  strings "AMUnblock"; called by 0049bd50
  004a0c50     16  called by 004a0fe0, 004a1990
  004a0c60     32  called by 004a0e10
  004a0c80    272  strings "LoadRegTypeLib", "LoadTypeLib"; called by 004a0d90, 004a0e10
  004a0d90     80  called by 004a0e10
  004a0de0     48  called by 004a0f60
  004a0e10    336  called by 004a0fe0
  004a0f60     80  called by 004a18d0
  004a0fb0     48  table 005350d4
  004a0fe0    208  called by 004a0fb0
  004a10b0    112  called by 004a1470
  004a1120    784  called by 004a1120, 004a1430, 004a1470
  004a1430     64  called by 004a1470
  004a1470   1120  table 00535150, 00535208
  004a18d0     96  called by 0049bb20
  004a1930     32  table 00535120, 005351d8
  004a1950     48  table 0053518c
  004a1980     16  table 00535124, 005351dc
  004a1990    128  called by 004a1950
  004a1a10     16  table 00535128, 005351e0
  004a1a20    192  called by 0049c610
  004a1ae0    192  table 00535228
  004a1ba0     48  called by 0049c320, 0049c360
  004a1bd0    208  called by 0049ca80
  004a1ca0     32  called by 0049e860
  004a1cc0     96  called by 0049e950
  004a1d20     64  called by 0049ec60, 004a1cc0
  004a1d60     32  called by 004a1e50
  004a1d80     32  called by 004a1da0
  004a1da0     64  called by 0049eb10
  004a1de0    112  called by 0049eb10, 004a1e50
  004a1e50     80  called by 0049e860
  004a1ec0     16  called by 0049ede0, 0049f220
  004a1ed0     16  called by 0049ede0, 0049f130
  004a1ee0     32  called by 004a1f00
  004a1f00     32  called by 0049f700
  004a1f20     32  called by 0049f950, 004a1ed0
  004a1f40     64  called by 0049f620
  004a1f80    208  called by 0049f540
  004a2070     96  called by 0049f950, 004a1ee0
  004a20d0     64  called by 004a1ec0, 004a1ee0, 004a2050 FUN_004a2050
  (+5 static initialisers of 32 bytes or less)

## 0x0040c460-0x0040e490  8240 bytes in 4 functions
  0040c460   7936  strings "Too Many Strings in credits."; called by 0040baf0 RemoveRaceManager
  0040e360    208  called by 0040c460
  0040e430     32  called by 0040c460
  0040e450     64  called by 0040c460

## 0x004597c0-0x0045b1f0  6592 bytes in 16 functions
  004598c0     80  strings "cMechAIObject"
  00459910     64  called by 004598c0
  00459950   1408  table 00531f40, 0053227c
  00459ed0   1552  strings "333?"; called by 00459950
  0045a4e0    608  called by 004534e0 GameObjectBaseDestroy, 00459950
  0045a740    384  called by 00459950
  0045a8c0    688  called by 0045a740
  0045ab70   1264  called by 0045a740
  0045b060    368  called by 00459950
  (+7 static initialisers of 32 bytes or less)

## 0x004c9260-0x004cb340  6576 bytes in 10 functions
  004c9260    272  PS2 Terrain2::CalcSurfaceNormal (h); strings "Negative y?"; called by 004c84c0 InitializeTerrain
  004c9370    576  strings "Alpha%i.tga"; called by 004c84c0 InitializeTerrain
  004c95b0   2544  PS2 Terrain2::CreateGridInfo (h); strings "\alpha1.tga", "Mip0 sHMapPoint Data", "Too many layers in grid box %d:"; called by 004c84c0 InitializeTerrain
  004ca6a0    432  PS2 Terrain2::CreateMipLevels (h); strings "MipX sHMapPoint Data"; called by 004c84c0 InitializeTerrain
  004ca880    784  called by 004d54f0
  004cab90    336  PS2 CreateMipVertex (m); called by 004ca6a0
  004cace0    400  PS2 InterpolateHMapPoints (m); called by 004cab90
  004cae70     64  called by 004cb100
  004caeb0    592  PS2 Terrain2::CreateMipEdges (h); strings "Terrain Edge Mip Data"; called by 004c84c0 InitializeTerrain
  004cb100    576  PS2 MapGrid::CreateMipEdgeData (m); called by 004caeb0

## 0x00402110-0x00403890  5472 bytes in 26 functions
  00402110    192  called by 00468350 UpdateSecondaryCarSelection
  004021d0     80  called by 004033c0, 00468350 UpdateSecondaryCarSelection
  00402220    304  called by 00402110, 00468350 UpdateSecondaryCarSelection
  00402350    288  called by 00402110, 004021d0
  00402470    528  called by 00402350
  00402680    240  called by 00402350, 00402470, 004028b0, 00402a10
  00402770    176  called by 00401db0, 00402220
  00402820    144  called by 00401490, 00402110, 00402220
  004028b0    352  called by 00402110
  00402a10    352  called by 004021d0
  00402b70    512  called by 00402d70
  00402d70    320  called by 00401490, 00402110, 00402220
  00402eb0    432  called by 00402b70
  00403060    384  PS2 BrickManager::StoreOutCarCreationData (h); strings "Game Data\Car Builder\saved.ccd"; called by 00468350 UpdateSecondaryCarSelection
  004031e0    416  called by 00403060
  004033c0    112  called by 00468350 UpdateSecondaryCarSelection
  00403480     96
  00403530    160  called by 004036d0
  004036d0    160  called by 00403770
  00403770     32  called by 00402470, 004028b0, 00402a10, 00402b70
  004037f0     96  called by 004016c0, 00401db0, 00401e00
  00403850     32  called by 00401db0
  (+4 static initialisers of 32 bytes or less)

## 0x00453330-0x00454c80  4816 bytes in 17 functions
  00453430     80  strings "cBergAIObject"
  00453a60   1552  called by 004534e0 GameObjectBaseDestroy
  00454070    384  called by 004534e0 GameObjectBaseDestroy
  004541f0    688  called by 00454070
  004544a0   1264  called by 00454070
  00454990    368  called by 004534e0 GameObjectBaseDestroy
  00454b00    224  called by 004534e0 GameObjectBaseDestroy
  (+10 static initialisers of 32 bytes or less)

## 0x00445be0-0x00447290  4704 bytes in 20 functions
  00445ec0     32  called by 00445ef0
  00445ef0    656  PS2 LegoMechRacer::InitialiseObject (h); strings "game data\common\effects\shadow\mini_shadow.tga", "cMechAIObject", "IDLE_LOOP"; called by 004487b0 LegoRacerCreateARacer
  00446180     96  table 00531778
  004461e0    416  table 00531774
  00446380    144  called by 00446420, 004464d0
  00446420    160  called by 004461e0
  004464d0    336  called by 004461e0
  00446790   2448  strings "game data\sounds\mars\bluemech\foot.vag", "Thud", "Empty"; called by 00445ef0
  00447120    112  called by 00446180
  (+11 static initialisers of 32 bytes or less)

## 0x004d4a50-0x004d5be0  4496 bytes in 5 functions
  004d4a50   1264  PS2 OcclusionDeterminer::CreateStaticInformation (h); strings "Generating occlusion information, please wait ..", "cSourceVertexBuffer", "Generating occlusion information, %0.1f%% comple"; called by 004d2cb0 TerrainOcclusion::TerrainOcclusion
  004d4f40    976  called by 004d4a50
  004d5310    480  called by 004d4f40
  004d54f0    560  called by 004d5310
  004d5720   1216  called by 004d5310

## 0x00496750-0x004982c0  4384 bytes in 19 functions
  00496750     16  strings "0gI"; called by 00496730 FUN_00496730
  00496f00    400  PS2 BonusGameManager::Begin (h); strings "bonus_intro_2", "bonus_intro_1", "/script"; table 005345c8; called by 004954e0 FUN_004954e0, 004956c0 FUN_004956c0, 00498300 FUN_00498300, 00498460 FUN_00498460
  00497090    320  PS2 BonusGameManager::Restart (l); table 005345cc; called by 00495540, 00495730, 00498360, 004984c0
  004971d0    176  PS2 BonusGameManager::QuitBonus (l); table 00534390, 00534438, 005345d0
  004972a0     96  PS2 BonusGameManager::StateIntro (l); called by 00496e10 RemoveBonusGameManager
  00497300   1152  called by 00496e10 RemoveBonusGameManager
  00497780    160  strings "(EU"; called by 00497820
  00497820    144  called by 004957d0, 00497300, 00498720
  004978b0    288  PS2 BonusGameManager::StateEndPause (h); strings "bonus_win", "bonus_lose"; called by 00496e10 RemoveBonusGameManager
  004979d0    128  PS2 BonusGameManager::StateOutro (l); called by 00496e10 RemoveBonusGameManager
  00497a50     64  PS2 BonusGameManager::StatePostAwardMenu (l); called by 00496e10 RemoveBonusGameManager
  00497a90    128  called by 0042e060 DestructRaceHud
  00497b10    208  called by 00497090, 00497a90
  00497be0    320  called by 00497090, 00497a90
  00497ee0    112  table 005343bc, 00534464, 005345fc
  00497f50    288  PS2 BonusGameManager::LoadTextures (h); strings "Game Data\HUD\Bonus Games\arrow.tga", "Game Data\HUD\Bonus Games\pickup.tga", "Game Data\HUD\Bonus Games\target.tga"; table 005345d4; called by 00495590, 00495780, 004983b0, 00498720
  00498100    208  strings "pickup%i", "target"; called by 00430300 HUDUpdateObject
  004981d0    160  called by 00497d20 FUN_00497d20, 00498c80
  (+1 static initialisers of 32 bytes or less)

## 0x00501e70-0x00502d10  3600 bytes in 21 functions
  00501e70    400  PS2 VizCubeGeneric (m); called by 00502340, 005027a0
  00502000    384  PS2 VizConeGeneric (h); strings "Wrong Number Of Vertices.", "Wrong Number Of Indices."; called by 00502340, 00502860
  00502180    448  PS2 VizSphereGeneric (h); strings "Wrong Number Of Vertices.", "Too Many Indices in VizSphere."; called by 00502820
  00502340    528  PS2 VizArrowGeneric (h); strings "Wrong Index."; called by 005028a0
  00502550    576  PS2 VizCylinderGeneric (h); strings "Too Many Indices in VizCylinder."; called by 005027e0
  005027a0     48
  005027e0     48
  00502820     48
  00502860     48
  005028a0     48
  005028f0    256  called by 004e8720
  00502a20    112  called by 004e8720
  00502a90    160  called by 00502a20
  00502b30     80  called by 004e83e0, 004e85a0, 004e8720, 004e8c00
  00502b80    112  called by 004e8c00
  00502bf0     80  called by 004e8c00, 004e8d60
  00502c40     80  called by 004e8d60, 005028f0
  00502c90     48  called by 004e8720
  00502cc0     48  called by 004e8720
  (+2 static initialisers of 32 bytes or less)

## 0x004986b0-0x00499a00  3504 bytes in 16 functions
  004986b0    112  table 005347d8
  00498720    432  PS2 SandyBonusGame::StateActive (m); strings "Game Data\HUD\Bonus Games\PC\people full.tga", "Game Data\HUD\Bonus Games\PC\people grey.tga"; table 005347e0
  004988d0    416  PS2 SandyBonusGame::StateDrivingSolo (l); strings "pickup%i"; called by 00498720
  00498a70    240  PS2 SandyBonusGame::StateDrivingWithPassenger (h); strings "dropoff%i"; called by 00498720
  00498b60    288  called by 00498720
  00498c80    864  PS2 SandyBonusGame::LoadPickups (h); strings "pickup%i", "target%i"; called by 00498720
  00498fe0    288  PS2 SandyBonusGame::PutThePassengerInTheTaxi (m); called by 00498a70, 00498b60, 00498c80
  00499100     64  strings "DRIVE_CENTRE"; called by 00498b60
  00499140    128  PS2 SandyBonusGame::MakeThePassengerStandUpAgain (l); strings "IDLE_LOOP"; called by 004988d0, 00498c80
  004991c0    192  called by 00498c80
  00499280     96  called by 00498c80
  004992e0    304  strings "INAIR_LOOP"; called by 00499410 FUN_00499410
  004999c0     16  table 00534864, 00534d20, 00534e48
  004999d0     16  table 00534868, 00534d24, 00534e4c
  004999e0     32  table 005348a8
  (+1 static initialisers of 32 bytes or less)

## 0x004d1f70-0x004d2cb0  3376 bytes in 4 functions
  004d1f70     80  called by 004d2670
  004d1fc0   1712  strings "cSourceVertexBuffer"; called by 004d1980, 004d1f70
  004d2670   1568  called by 004d0c80 SplineObject::SplineObject
  (+1 static initialisers of 32 bytes or less)

## 0x00474280-0x004758d0  2912 bytes in 3 functions
  00474280     48  called by 004741d0 EffectExplosions::Spawn, 00495ff0 FlyBonusPickupModel, 004df260 DisplayRenderer::DrawGuiRectangle, 004e00d0 DisplayRenderer::DrawStencilOverlay
  00474db0   2848  PS2 FireWork::Update (h); strings "4OG"; called by 00474db0
  (+1 static initialisers of 32 bytes or less)

## 0x0043dde0-0x0043e9b0  2896 bytes in 17 functions
  0043dee0    480  strings "game data\animation\theberg\theberg.skn", "game data\animation\theberg\theberg.bsb", "game data\animation\theberg\theberg.md2"
  0043e0c0     32  called by 0043e0e0
  0043e0e0    592  PS2 LegoBergRacer::InitialiseObject (h); strings "game data\common\effects\shadow\mini_shadow.tga", "cBergAIObject", "IDLE_LOOP"; called by 004487b0 LegoRacerCreateARacer
  0043e330     64  table 005313e0
  0043e370    272  table 005313dc
  0043e480    128  called by 0043e510, 0043e5c0
  0043e510    160  called by 0043e370
  0043e5c0    336  called by 0043e370
  0043e710     96  table 00531424, 005317bc
  0043e770    528  PS2 LegoBergRacer::SetupFootsteps (h); strings "game data\sounds\footstep\grass07.vag", "Thud", "Empty"; called by 0043e0e0
  0043e980     48  called by 0043e330
  (+6 static initialisers of 32 bytes or less)

## 0x00401490-0x00401ee0  2640 bytes in 9 functions
  00401490    560  called by 00468350 UpdateSecondaryCarSelection
  004016c0    368  called by 00401830, 00401e90
  00401830    848  called by 00468350 UpdateSecondaryCarSelection
  00401b80     80  called by 00468350 UpdateSecondaryCarSelection, 00469630 ReturnToSecondaryCarPicker
  00401bd0    224  called by 004033c0, 00468350 UpdateSecondaryCarSelection
  00401cb0    256  called by 00401bd0, 004033c0, 00468350 UpdateSecondaryCarSelection
  00401db0     80  called by 00402220
  00401e00    144  called by 00401490
  00401e90     80  called by 00401490

## 0x004e83c0-0x004e8ea0  2512 bytes in 25 functions
  004e83e0    176
  004e85a0    176
  004e86b0     16  called by 004e86c0, 004e86f0, 004e8720, 004e8830 FinishFrameAudioState
  004e86c0     48  called by 004e8890, 004e8900
  004e86f0     48  called by 004e8890, 004e8900
  004e8720    272  PS2 vizAddMesh (h); strings "visualisation vertex buffer full", "visualisation triangle buffer full"; called by 004e8890, 004e8900
  004e8890    112  called by 004e89e0, 004e8a80
  004e8900    224  called by 004b4f20 FUN_004b4f20
  004e89e0    160  called by 004bc860
  004e8a80    192  called by 004b4f20 FUN_004b4f20
  004e8b40     32  called by 004b4f20 FUN_004b4f20, 004bc860
  004e8b60     32  called by 004b4f20 FUN_004b4f20
  004e8b80    128  called by 004e8830 FinishFrameAudioState
  004e8c00    352  called by 004e89e0
  004e8d60    288  called by 004e8a80
  (+10 static initialisers of 32 bytes or less)

## 0x004cbaa0-0x004cc300  2144 bytes in 5 functions
  004cbaa0    176  called by 004c95b0
  004cbb50     48  called by 004cbb80
  004cbb80    400  PS2 Terrain2::ApplyOffsetHeights (h); strings "ModData.hmd", "Terrain Mod Data"; called by 004c84c0 InitializeTerrain
  004cbd10    544  PS2 Terrain2::GetTerrainHoles (h); strings "newholes.tga"; called by 004c84c0 InitializeTerrain
  004cbf30    976  strings "TerrData.tdf"; called by 004c84c0 InitializeTerrain

## 0x004b57e0-0x004b5ff0  2064 bytes in 8 functions
  004b57e0     16  strings "Game Data\Editor Only\Control Point\Models\1 met"
  004b57f0    112  strings "`XK"; called by 004b6d70
  004b5860    400  PS2 AIQuad::InitialiseObject (m); table 00535dc0
  004b59f0     96  table 00535ddc
  004b5a50     16  strings "`XK"; called by 004b5860
  004b5a60   1200  PS2 AIQuad::MakeModel (h); strings "Game Data\Editor Only\Common\Textures\AI.tga", "cSourceVertexBuffer"; called by 004b5860
  004b5f10    192  called by 004b5a60, 004d1fc0, 004d4a50
  004b5fd0     32  called by 004b5a60, 004d2670

## 0x004f1310-0x004f1860  1360 bytes in 7 functions
  004f1340    160  called by 004f1320
  004f13e0    144  called by 004ef3b0 FUN_004ef3b0
  004f1470    112  called by 004ef5c0
  004f14e0    800  called by 004f13e0, 004f1d10
  004f1800     96  called by 004f1470, 004f1d10
  (+2 static initialisers of 32 bytes or less)

## 0x004e7070-0x004e7ae0  864 bytes in 4 functions
  004e74c0    816  called by 004e71c0 BeginProfileRange, 004e77f0 EndProfileRange
  (+3 static initialisers of 32 bytes or less)

## 0x00495730-0x00495ab0  832 bytes in 7 functions
  00495730     80  table 00534434
  00495780     80  strings "Game Data\HUD\Bonus Games\PC\balloon.tga", "Game Data\HUD\Bonus Games\PC\balloon_grey.tga"; table 0053443c
  004957d0    576  PS2 ArcticBonusGame::StateActive (h); strings "BONUS_ARC1"; table 00534444
  (+4 static initialisers of 32 bytes or less)

## 0x00503580-0x005038c0  832 bytes in 2 functions
  00503580    800  called by 00503b00 FUN_00503b00
  005038a0     32  called by 00503580

## 0x0045c710-0x0045c920  512 bytes in 2 functions
  0045c710    256
  0045c820    256

## 0x00403da0-0x00403fd0  448 bytes in 5 functions
  00403da0     16  called by 00401cb0
  00403e00    160  called by 00401cb0, 00402220
  00403ea0    240  called by 00401490
  00403f90     16  called by 00401b80, 00401bd0, 00401cb0, 00402110
  (+1 static initialisers of 32 bytes or less)

## 0x00481030-0x004813c0  448 bytes in 2 functions
  00481210    432  strings "NoName", "game data\common\pickups\pickup.md2", "Weapon slizer"
  (+1 static initialisers of 32 bytes or less)

## 0x004bc860-0x004bca20  448 bytes in 1 functions
  004bc860    448  called by 004bc160 CheckPointSupervisor::Restart

## 0x00503180-0x00503340  448 bytes in 2 functions
  00503180    368  strings "The requested COM interface is not available.", "The function called is not supported at this tim", "An undetermined error occurred inside the Direct"; called by 005032f0
  005032f0     80  strings "%s:0x%08x:%s"; called by 004ef9d0 ThreeDimensionalDirectSoundProvider::Initialize, 004f03b0

## 0x004f6de0-0x004f71f0  400 bytes in 5 functions
  004f6df0    192  PS2 Terrain2::eInitEditorData (l); strings "Pre Offset Terrain Height Data"; called by 004c84c0 InitializeTerrain
  004f6eb0    160  strings "ModData.hmd"; called by 004c8fe0 ShutDownTerrain
  004f71e0     16  called by 004f71c0 DestroyWaterSheet
  (+2 static initialisers of 32 bytes or less)

## 0x004f8f30-0x004f9110  400 bytes in 5 functions
  004f8f30    256
  004f9070     80
  004f9100     16  called by 004d78b0 CollisionResource::CollisionResource(struct CollisionBox const *)
  (+2 static initialisers of 32 bytes or less)

## 0x00406710-0x00406930  384 bytes in 2 functions
  00406710    208  PS2 BattleManager::UpdateBattleInfo (l); called by 004060b0 UpdateBattleManager
  00406880    176  PS2 BattleManager::EndBattle (m); strings "hGe"; called by 00406930 RestartSecondaryBattle, 00406960 FinishSecondaryBattle

## 0x00411b10-0x00411c80  368 bytes in 1 functions
  00411b10    368  strings "(EU"; called by 0042a7e0 RecordRaceWinner

## 0x00411260-0x004114f0  352 bytes in 3 functions
  00411260     80  PS2 StoryManager::GoldenBrickCollected (l); called by 0044a1b0 LegoRacer::UpdatePower
  004113e0    192  PS2 StoryManager::BonusVortexActivated (l); strings "(EU"; called by 0044a1b0 LegoRacer::UpdatePower
  004114a0     80  PS2 StoryManager::NotifyBonusGameWon (m); called by 004978b0

## 0x004d18c0-0x004d1a20  352 bytes in 2 functions
  004d18c0    192  PS2 Spline::MakeModel (h); strings "Game Data\Editor Only\Common\Textures\Arrow.tga"; called by 004d2670
  004d1980    160  called by 004d2670

## 0x004f03b0-0x004f0550  352 bytes in 4 functions
  004f03b0    272  strings "DS3D Get3dbufint failed", "commit deferred failed"; table 00536f6c
  004f0510     32  table 00536fcc
  004f0530     32  called by 004f0510
  (+1 static initialisers of 32 bytes or less)

## 0x004e1c80-0x004e1dd0  336 bytes in 1 functions
  004e1c80    336  called by 004e1dd0 RendererTextureStageManager::AreTextureOperationsSupported, 004e6380 DisplayRenderer::SupportsDotProduct3

## 0x00505010-0x00505300  336 bytes in 3 functions
  00505010    304  called by 00504ff0 FUN_00504ff0, 00505140 FUN_00505140
  (+2 static initialisers of 32 bytes or less)

## 0x00504aa0-0x00504be0  320 bytes in 1 functions
  00504aa0    320  strings "OggS"; called by 00504be0 FUN_00504be0

## 0x004b07e0-0x004b0a20  304 bytes in 4 functions
  004b07e0     32  called by 004af430
  004b0800    112  called by 004b08a0 FindOrCreateAudioChannel
  004b0870     48  called by 004b08a0 FindOrCreateAudioChannel
  004b09b0    112  strings "aif"; called by 004b08a0 FindOrCreateAudioChannel

## 0x004e63a0-0x004e64e0  304 bytes in 2 functions
  004e63a0    288  PS2 World::InitialiseObject (h); strings "Load Temp Buffer this memory can be reclaimed wi"
  (+1 static initialisers of 32 bytes or less)

## 0x00401010-0x004011b0  272 bytes in 7 functions
  004010e0     16  strings "game data\objects\bricks\UniqueBricksGeneric.txt"
  00401100     80  strings "game data\objects\bricks\UniqueBricksSandy.txt", "game data\objects\bricks\UniqueBricksArctic.txt", "game data\objects\bricks\UniqueBricksAdventure.t"
  00401160     80  strings "game data\objects\bricks\UniqueBricksSpecialSand", "game data\objects\bricks\UniqueBricksSpecialArct", "game data\objects\bricks\UniqueBricksSpecialAdve"
  (+4 static initialisers of 32 bytes or less)

## 0x0047dd70-0x0047de80  272 bytes in 3 functions
  0047dd70     96  called by 0047dd40 ParseFoyerSceneSavePositionsBlock
  0047ddd0     80  called by 0047dd40 ParseFoyerSceneSavePositionsBlock
  0047de20     96  called by 0047dd40 ParseFoyerSceneSavePositionsBlock

## 0x0047ee40-0x0047f0b0  272 bytes in 8 functions
  0047ef40     96  strings "NoName"
  0047f0a0     16  called by 0047f080 FoyerSceneResourceDestroy
  (+6 static initialisers of 32 bytes or less)

## 0x004f5c40-0x004f5d60  272 bytes in 3 functions
  004f5c40    128  strings "Type of bitmap Unknown."; called by 004f5cc0
  004f5cc0    128  strings "Type of bitmap Unknown."; called by 004cbd10
  (+1 static initialisers of 32 bytes or less)

## 0x00404e8e-0x00404f90  258 bytes in 1 functions
  00404e8e    258  PS2 LegoUniqueBlocks::SetUniqueBlockMask (h); strings "temp buffer for Unique Blocks mask"

## 0x00452370-0x004524c0  256 bytes in 7 functions
  00452460     96  called by 0043e0c0, 00445ec0, 0044ec20 CharacterVisualBodyInstance::CharacterVisualBodyInstance
  (+6 static initialisers of 32 bytes or less)

## 0x00495540-0x00495680  256 bytes in 6 functions
  00495540     80  table 0053438c
  00495590     80  strings "Game Data\HUD\Bonus Games\PC\barrel.tga", "Game Data\HUD\Bonus Games\PC\barrel0.tga"; table 00534394
  (+4 static initialisers of 32 bytes or less)

## 0x004c2e10-0x004c3020  256 bytes in 4 functions
  004c2e30    176
  004c2ff0     48
  (+2 static initialisers of 32 bytes or less)

## 0x005077a0-0x005078b0  256 bytes in 8 functions
  005077c0     32  called by 00507a80 SpatialPairList::ProcessCommonPairs
  005077e0     32  called by 00507910 SpatialPairList::AddPair
  00507800     48  called by 00507a80 SpatialPairList::ProcessCommonPairs
  00507830     48  called by 00507a80 SpatialPairList::ProcessCommonPairs
  00507860     48  called by 00507a80 SpatialPairList::ProcessCommonPairs
  00507890     16  called by 00507a80 SpatialPairList::ProcessCommonPairs
  005078a0     16  called by 00507a80 SpatialPairList::ProcessCommonPairs
  (+1 static initialisers of 32 bytes or less)

## 0x004dddc0-0x004ddeb0  240 bytes in 1 functions
  004dddc0    240  called by 004de160 DisplayRenderer::SetViewTransform

## 0x0040b360-0x0040b4e0  224 bytes in 8 functions
  0040b360     48  called by 00411b10
  0040b3d0     16  called by 00411b10
  (+6 static initialisers of 32 bytes or less)

## 0x004984c0-0x004985e0  224 bytes in 6 functions
  004984c0     48  table 00534704
  004984f0     80  table 0053439c, 00534678, 00534714
  (+4 static initialisers of 32 bytes or less)

## 0x004e9560-0x004e9640  224 bytes in 1 functions
  004e9560    224  called by 004e94b0 DisplayRenderer::CreateVertexBuffer

## 0x0048be10-0x0048bee0  208 bytes in 1 functions
  0048be10    208

## 0x004af410-0x004af4e0  208 bytes in 2 functions
  004af410     32  table 005359f4
  004af430    176  called by 004af410

## 0x004f4920-0x004f4a40  208 bytes in 6 functions
  004f49a0     96
  (+5 static initialisers of 32 bytes or less)

## 0x00507bc0-0x00507d00  208 bytes in 7 functions
  00507bc0     16  called by 00507a80 SpatialPairList::ProcessCommonPairs
  00507bd0     16  called by 00507a00 SpatialPairList::CanPair
  00507c10     16  called by 00507ef0 BuildXAxisCollisionPairs, 00508290 CollectXAxisCandidates
  00507c20    112  called by 00507ef0 BuildXAxisCollisionPairs, 00507f80 BuildZAxisCollisionPairs
  00507c90     16  called by 00507ef0 BuildXAxisCollisionPairs, 00508290 CollectXAxisCandidates
  00507ce0     16  called by 00507f80 BuildZAxisCollisionPairs, 005081f0 CollectZAxisCandidates
  00507cf0     16  called by 00507f80 BuildZAxisCollisionPairs, 005081f0 CollectZAxisCandidates

## 0x00463b30-0x00463c60  192 bytes in 8 functions
  00463c10     32  strings "fff?"
  (+7 static initialisers of 32 bytes or less)

## 0x004942f0-0x004943b0  192 bytes in 3 functions
  004942f0     64  strings "hGe"; called by 004949a0 PrepareNetworkGame
  00494330     64  strings "hGe"; called by 004949a0 PrepareNetworkGame
  00494370     64  strings "hGe"; called by 004949a0 PrepareNetworkGame

## 0x004ab290-0x004ab440  192 bytes in 4 functions
  004ab310     96  PS2 WriteErrorMessage (m); strings "DBUG"; called by 004ab2a0 ReportFatalError, 004ab3b0 PrintDiagnostic
  004ab370     64  strings "DBUG"; called by 004ab310
  (+2 static initialisers of 32 bytes or less)

## 0x004ef5c0-0x004ef9b0  192 bytes in 4 functions
  004ef5c0    112  called by 004eec30
  004ef970     32  table 00536f50
  004ef990     32  called by 004ef970
  (+1 static initialisers of 32 bytes or less)

## 0x00406de0-0x00406f50  176 bytes in 7 functions
  00406f40     16  table 0053d088
  (+6 static initialisers of 32 bytes or less)

## 0x0043acb0-0x0043ad60  176 bytes in 2 functions
  0043acb0     96  PS2 FoyerManager::SetFoyerTargetTrigger (m); called by 0043ac30 ResetFoyerInputMode
  0043ad10     80  PS2 FoyerManager::SetFoyerTargetHotSpot (m); called by 0043ac30 ResetFoyerInputMode

## 0x0047e7c0-0x0047e8d0  176 bytes in 7 functions
  0047e7c0     16  PS2 TriggerManager::SetFFSoundPitch (m); called by 0047ff90 SetFoyerSceneAnimationMode
  (+6 static initialisers of 32 bytes or less)

## 0x00498360-0x00498420  176 bytes in 3 functions
  00498360     80  table 00534668
  004983b0     80  strings "Game Data\HUD\Bonus Games\PC\power crystals full", "Game Data\HUD\Bonus Games\PC\power crystals grey"; table 00534670, 0053470c
  (+1 static initialisers of 32 bytes or less)

## 0x004ea130-0x004ea1e0  176 bytes in 2 functions
  004ea130     80  called by 004dc000 DisplayRenderer::RestoreDeviceResources, 004e9640 DisplayRenderer::AllocateVertexStorage
  004ea180     96  called by 004dc000 DisplayRenderer::RestoreDeviceResources

## 0x00507120-0x00507310  176 bytes in 3 functions
  00507120     80  called by 00506e60 CollisionBox::SetFromProxies
  00507170     80  called by 00506e60 CollisionBox::SetFromProxies
  (+1 static initialisers of 32 bytes or less)

## 0x0043cd70-0x0043cf40  160 bytes in 6 functions
  0043ceb0     32  strings "cReverbArea"
  0043cf20     32  strings "cReverbGateway"
  (+4 static initialisers of 32 bytes or less)

## 0x004d0b50-0x004d0c80  144 bytes in 4 functions
  004d0c10     80
  004d0c70     16  strings "Game Data\Editor Only\Control Point\Models\1 met"
  (+2 static initialisers of 32 bytes or less)

## 0x004eec20-0x004eedf0  144 bytes in 3 functions
  004eec30     32  called by 004af430
  004eed90     96  table 00535a54
  (+1 static initialisers of 32 bytes or less)

## 0x0040eb70-0x0040ec90  128 bytes in 5 functions
  0040ec70     32  strings "cRaceStartPos"
  (+4 static initialisers of 32 bytes or less)

## 0x004c7740-0x004c77d0  128 bytes in 2 functions
  004c7740    112  called by 004c6fe0 RenderDeferredResource
  (+1 static initialisers of 32 bytes or less)

## 0x004aeac0-0x004aeb30  112 bytes in 3 functions
  004aeac0     48  called by 004d92a0 UploadBitmapMipChain, 004d9610 RendererTextureRecord::DropTopMip, 004da490 RendererTextureRecord::LockPrimarySurface, 004da540 RendererTextureRecord::UploadBitmapImage
  004aeaf0     32  called by 004d92a0 UploadBitmapMipChain, 004d9610 RendererTextureRecord::DropTopMip, 004da500 RendererTextureRecord::UnlockPrimarySurface, 004da540 RendererTextureRecord::UploadBitmapImage
  004aeb10     32  called by 004dbbe0 DisplayRenderer::RefreshTextureFormats

## 0x004bcda0-0x004bce10  112 bytes in 5 functions
  004bcdd0     16  table 0053dc24
  004bcde0     16  called by 004bcdd0
  (+3 static initialisers of 32 bytes or less)

## 0x0042c817-0x0042c880  105 bytes in 1 functions
  0042c817    105  PS2 MiniFigSelect::PickMiniFigParts (m)

## 0x004515c0-0x00451640  96 bytes in 3 functions
  004515c0     16  table 0053d57c
  004515d0     48  called by 004515c0
  (+1 static initialisers of 32 bytes or less)

## 0x004bf680-0x004bf6e0  96 bytes in 1 functions
  004bf680     96  called by 004bf150 DisplayRenderer::SelectLights

## 0x0040b200-0x0040b250  80 bytes in 2 functions
  0040b200     32  PS2 TrackLockData::SetBonusCompleted (m); called by 004114a0
  0040b220     48  PS2 TrackLockData::IsBonusCompleted (m); called by 004114a0

## 0x004131c0-0x00413300  80 bytes in 2 functions
  004132c0     64  called by 004131e0 InitializeMenuInputMode3Names, 00413310 InitializeMenuInputMode1Names
  (+1 static initialisers of 32 bytes or less)

## 0x004240e0-0x00424130  80 bytes in 1 functions
  004240e0     80  called by 00423ff0 UpdateSecondaryPointer

## 0x00480e00-0x00480e50  80 bytes in 1 functions
  00480e00     80  table 0053342c

## 0x004b6d70-0x004b6dc0  80 bytes in 1 functions
  004b6d70     80  strings "cAIQuad"

## 0x004f0a90-0x004f0b10  80 bytes in 3 functions
  004f0ad0     32  table 0053700c
  004f0af0     32  called by 004f0ad0
  (+1 static initialisers of 32 bytes or less)

## 0x004042a0-0x00404300  64 bytes in 3 functions
  004042a0     32  called by 00401420 BrickManagerShutDownObject, 0046a4a0 ReleaseCarDisplay
  004042f0     16  strings "game data\objects\bricks\UniqueBricks.txt"
  (+1 static initialisers of 32 bytes or less)

## 0x004a47e0-0x004a4820  64 bytes in 3 functions
  004a47e0     16  table 0053db44
  004a47f0     16  called by 004a47e0
  (+1 static initialisers of 32 bytes or less)

## 0x004bb1c0-0x004bb670  64 bytes in 4 functions
  004bb660     16  table 0053dc10
  (+3 static initialisers of 32 bytes or less)

## 0x004bd260-0x004bd2e0  64 bytes in 3 functions
  004bd270     16  table 0053dc38
  (+2 static initialisers of 32 bytes or less)

## 0x004dede0-0x004dee20  64 bytes in 1 functions
  004dede0     64  called by 004de990 ApplySpecialDrawPacketEffect

## 0x004e6780-0x004e67c0  64 bytes in 1 functions
  004e6780     64

## 0x004e7b80-0x004e7e20  64 bytes in 3 functions
  004e7b80     16  called by 004ab2a0 ReportFatalError
  004e7e00     32  strings "cSurfaceManager"
  (+1 static initialisers of 32 bytes or less)

## 0x004f0e60-0x004f0ea0  64 bytes in 1 functions
  004f0e60     64  table 00536f64, 00536fe0, 00537020

## 0x004f8460-0x004f88f0  64 bytes in 2 functions
  004f88c0     48  called by 004f8470 IntersectTerrainTriangle
  (+1 static initialisers of 32 bytes or less)

## 0x004196a8-0x004196f0  56 bytes in 2 functions
  004196a8     40
  (+1 static initialisers of 32 bytes or less)

## 0x0040af90-0x0040afc0  48 bytes in 1 functions
  0040af90     48  called by 00497780

## 0x00416a80-0x00416b20  48 bytes in 2 functions
  00416a80     32  called by 00423980 CommitMenuInputBindings
  (+1 static initialisers of 32 bytes or less)

## 0x0042b370-0x0042b3a0  48 bytes in 1 functions
  0042b370     48  called by 00415ae0 MenuInputBindingWidget::HandleInput

## 0x0043d260-0x0043d290  48 bytes in 1 functions
  0043d260     48  called by 0043cf40 ConstructReverbGateway

## 0x00491910-0x00491960  48 bytes in 3 functions
  00491910     16  strings "HIT BY CORK SCREW"
  00491930     16  strings "HIT BY SLIZER"
  00491950     16  strings "HIT BY BLOODHOUND"

## 0x004be020-0x004be050  48 bytes in 1 functions
  004be020     48  called by 004a8140 ReadModelResourceGeometry

## 0x004c04e0-0x004c0510  48 bytes in 1 functions
  004c04e0     48  called by 0044ad40 LegoRacer::LoadShield, 004512a0 InitializeCharacterVisualResources

## 0x004c06a0-0x004c06d0  48 bytes in 1 functions
  004c06a0     48  called by 004c1150 UnregisterResourceCallback

## 0x004c24b0-0x004c24e0  48 bytes in 1 functions
  004c24b0     48  called by 00450500 EnterCharacterRunningMode, 004525b0 ApplyCharacterBodyMotion, 004992e0

## 0x004dd8d0-0x004dd900  48 bytes in 1 functions
  004dd8d0     48  called by 004dd460 DisplayRenderer::DrawRendererPacket

## 0x004e9ef0-0x004e9f20  48 bytes in 1 functions
  004e9ef0     48  called by 004dc000 DisplayRenderer::RestoreDeviceResources, 004e9e10 DisplayRenderer::CreateIndexBuffer

## 0x004ee6c0-0x004ee700  48 bytes in 3 functions
  004ee6d0     16  called by 004af2f0 GetAudioService
  (+2 static initialisers of 32 bytes or less)

## 0x004ef520-0x004ef550  48 bytes in 1 functions
  004ef520     48  called by 004eed90, 004ef5c0

## 0x004efd30-0x004efd60  48 bytes in 1 functions
  004efd30     48  table 00536f60, 00536fdc

## 0x004f1d10-0x004f1d40  48 bytes in 1 functions
  004f1d10     48  called by 004ef3b0 FUN_004ef3b0

## 0x004fa8b0-0x004fa8f0  48 bytes in 2 functions
  004fa8b0     32  PS2 scChilds::GetPhysics (l); called by 004d7ff0 CollisionProxy::SetTransform
  (+1 static initialisers of 32 bytes or less)

## 0x00507d90-0x00507dc0  48 bytes in 1 functions
  00507d90     48  called by 00507dc0 IntersectCollisionCandidateArrays

## 0x00508d80-0x00508e10  48 bytes in 3 functions
  00508d90     16  table 0053decc
  (+2 static initialisers of 32 bytes or less)

## 0x004039a0-0x004039c0  32 bytes in 1 functions
  004039a0     32  called by 00403980 CarDisplayNameDestroy

## 0x00410e90-0x00410eb0  32 bytes in 1 functions
  00410e90     32  called by 00411b10

## 0x00427e90-0x00427eb0  32 bytes in 2 functions
  00427e90     16  PS2 SecondaryManager::IsYesNoSubMenuActive (l); called by 0047f630 UpdateFoyerSceneFade
  00427ea0     16  PS2 SecondaryManager::GetLastYesNoSubMenuResult (l); called by 0047f630 UpdateFoyerSceneFade

## 0x0043dd00-0x0043dd20  32 bytes in 1 functions
  0043dd00     32  strings "cReverbInit"

## 0x00467420-0x00467440  32 bytes in 1 functions
  00467420     32  strings "fff?"

## 0x004b0300-0x004b0320  32 bytes in 1 functions
  004b0300     32  called by 004af430

## 0x004b3890-0x004b38b0  32 bytes in 1 functions
  004b3890     32  called by 00407f40 GameController::Remove

## 0x004e4e60-0x004e4e80  32 bytes in 1 functions
  004e4e60     32  called by 004e2850 RendererTextureStageManager::BuildDefaultStagePlan, 004e4fd0 RendererTextureStageManager::BuildProfileStagePlan

## 0x004e66a0-0x004e66c0  32 bytes in 2 functions
  004e66b0     16  table 0053dd04
  (+1 static initialisers of 32 bytes or less)

## 0x004f5190-0x004f51b0  32 bytes in 2 functions
  004f5190     16  called by 004f51a0, 00507bd0
  004f51a0     16  called by 00507bc0, 005081f0 CollectZAxisCandidates, 00508290 CollectXAxisCandidates

## 0x0041b0c0-0x0041b0d0  16 bytes in 1 functions
  0041b0c0     16  called by 0041c810 DestroyCommonMenuWidgets

## 0x00438eb0-0x00438ec0  16 bytes in 1 functions
  00438eb0     16  called by 00438e90 TextBoxManagerDestroy

## 0x0043a3b0-0x0043a3c0  16 bytes in 1 functions
  0043a3b0     16  called by 0043a390 FoyerManagerDestroy

## 0x0044f560-0x0044f570  16 bytes in 1 functions
  0044f560     16  called by 0044f540 DestroyCharacterVisual

## 0x00480200-0x00480210  16 bytes in 1 functions
  00480200     16  called by 0047e9d0 InitializeScriptTrigger

## 0x004b0f90-0x004b0fa0  16 bytes in 1 functions
  004b0f90     16  called by 004f03b0

## 0x004b9030-0x004b9040  16 bytes in 1 functions
  004b9030     16  called by 004f4710 ControllerRecordingService::RequestInputFrame, 004f47c0 ControllerRecordingService::PollRequestedInput
```
