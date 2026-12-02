# Bonus games: work in progress

Branch `worktree-agent-afaa920d60f58a5b8` (from `work/thiscall-windows` at
adaf022). Paused at the user's request before any code change: this file
holds the research so far. Nothing below is compiled or run yet.

## How a bonus game starts and ends

- Session: `m_mode` 4, `m_selectedMode` the world (0 Sandy, 1 Arctic,
  2 Dino/Adventurers, 3 Mars, 4 Xalax), `m_track` the bonus game number,
  1 or 2. Adventure (`m_unk0x04` != 0) comes from foyer state 6; the
  1 Player menu's option 4 also sets mode 4 (non-Adventure).
- `GameController::Update` state 1 maps mode 4 to state 6.
  `PrepareSelectedGameModeScene` loads the world's "Static" and "Bonus"
  layers and builds the race HUD with the bonus parts (racehud.cpp calls
  `SetBonusGameHudObjects` 0x00497a90). Then state 6 calls the bonus
  manager's slot +0x54 (Begin) with `m_track - 1`.
- The race HUD calls `UpdateBonusGameHud` (0x00498100) every frame in
  controller state 6 and reads the time left (+0x64).
- `LegoRacer::ProcessMessage`: "HIT A BONUS PICKUP" -> slot +0x68 with the
  pickup; "HIT A RACER" in state 6 -> slot +0x6c. legocar.cpp calls slot
  +0x70 (impact, a no-op) and +0x74 (gravity).
- Pause/results menu actions (secondarymanagerlifecycle.cpp ~3360-3450):
  case 8 restart -> slot +0x58; cases 9/10/13 -> slot +0x5c (quit, arg 0/1);
  case 11 (after the award menu 0x30) -> 0x00497280 (today a deferred stub
  `RequestSecondaryNetworkExit` in secondarydeferred.cpp; it is really
  BonusGameManager::NotifyBonusHasBeenAwarded: state 6, timer 0, then
  0x00433130).
- Quit (0x004971d0): stops music, clears HUDs, DestroyTrack; Adventure ->
  session mode 7, PrepareSecondarySessionPlayers, controller state 2 with
  requested state = world (back to the island); otherwise state 2 only
  (main menu). Manager state 8.

## Data (from GAMEDATA.GTC, `tools/fork/gtc_extract.py SANDY.WRL out`)

Two bonus games per world (variant 0/1 = `m_track` 1/2), one "Bonus" layer
per world. Story progress bit: `0x0040b200/0x0040b220` use bit
`world*2 + variant + 15` of word +4 at StoryManager +0x1e04.
- Sandy: taxi game. Passengers "pickup0".."pickup6", drop points
  "target0".."target6", scripts "pickup%i"/"dropoff%i" event lists.
- Others: "pickup0".."pickup9" (cBonusPickup) and one drop point "target".
- Event lists "bonus_intro_1"/"bonus_intro_2", "bonus_win", "bonus_lose"
  (Adventure only).

Per-world values set by Begin/Restart (variant 0 / variant 1):
- Dino: limit 330 s / 270 s, needed 6 / 8, capacity 5.
- Arctic: limit 360 / 300, needed 8, capacity 5; gravity scaled by the
  table at 0x0054927c by the carried count (1, 1, 0.8, 0.6, 0.5, -0.2);
  +0x15c saves the gravity global 0x005790cc (rebuild name
  `g_physicalLifecycleStep`).
- Mars: limit 300 / 240, needed 10, capacity 5. Retail Restart
  (0x004984c0) does not reset the limit (bug, keep it).
- Xalax: limit 240 / 180, needed 8 / 10, capacity 5.
- Sandy: limit 300 / 240, needed 3 / 5, capacity 1, no target marker.

Other retail data: warning beep thresholds 0x0054934c (30,25,20,15,13,11,
9,7,5,4,3,2.5,2,1.66,1.33,1,0.75,0.5,0.25,0,-1); Sandy NPC ids 0x00534760
(30,18,23,12,14,29,26) with text ids 0x121+i (pickup) and 0x128 (drop-off);
HUD colours 0x00578254/0x00578498/0x0057849c = 0xffffffff and marker size
0x005784a8 = (0.02, 0.02667) (static initializers 0x004965e0-0x00496670).

## Class layout (BonusGameManager, base 0x15c bytes)

+0x58 needed, +0x5c won, +0x60 newly awarded, +0x64 time left, +0x68 limit,
+0x6c delivery delay (0.5 s), +0x70 capacity, +0x74 delivered, +0x78
carried, +0x7c variant, +0x80/+0x84 grey/full icon textures, +0x88 target
position, +0x94 show target, +0x98 pickups[16], +0xd8 pickup count, +0xdc
model path, +0xe0 player racer (LegoNormalRacer, car at +0x1f8), +0xe4/e8/ec
sounds SCORE/GUARD/WARN, +0xf0 warning index, +0xf4 event list, +0xf8 state,
+0xfc timer, +0x100 message text, +0x104..+0x124 HUD objects from
SetBonusGameHudObjects (carried icons[5], map, pickup markers[16], player
arrow, target marker, counter back, counter text, +0x120 counter scale,
+0x124 map texture), +0x128 textures loaded, +0x12c map pos, +0x134 map
size, +0x13c/+0x140 terrain min x/z, +0x144/+0x148 1/extent, +0x14c/150/154
arrow/pickup/target textures, +0x158 buttons released.
Arctic (0x168): +0x15c gravity, +0x160 end timer, +0x164 end step.
Sandy (0x208): +0x15c targets[16], +0x1a0 ?, +0x1a4 scene timer, +0x1a8
eject timer, +0x1ac/+0x1b0 pickup/drop-off event list, +0x1b4 scene step,
+0x1b8 passenger states[16] (0/1 waiting, 2 riding, 3 delivered), +0x1f8
current passenger, +0x1fc blink timer, +0x200 Sandy state (0 solo,
1 carrying, 2 pickup scene, 3 drop-off scene), +0x204 marked passenger.

States (+0xf8): 0 intro script, 1 wait for a button (after release), 2
playing (slot +0x7c), 3 end pause 5 s (message 0x23 won / 0x8b time out),
4 outro script, 5 award menu 0x30, 6 3 s then results 0x29, 7 results,
8 idle.

## Dispatch tables: IMPORTANT

The six retail tables have 36 slots (0x00-0x8c), but the rebuild sets the
generated 26-slot `g_weaponBonus*ObjectDispatch` (weapontables.cpp), so
callers reading +0x68..+0x8c read past the table. Plan: define complete
36-slot const tables in bonusgamemanager.cpp (like g_foyerManagerDispatch:
base slots GameObjectBaseDestroy, ApplyChildTransform, NoOp, NoOp,
InitializeBonusGameManager, True, Update, Remove, Zero, Zero, NoOp, NoOp,
NoOp (Sandy: DrawSandyBonusGame), NoOpOneArgument, Zero, NoOpTwoArguments,
Zero, ZeroTwoArguments, UpdateRegion, NoOpOneArgument, +0x50
FoyerManagerGetObjectSize) and stop using the generated ones.

Slots +0x54..+0x8c (base / Sandy / Dino / Arctic / Mars / Xalax):
- +0x54 Begin: 496f00 / 498640 / 4954f0 / 4956d0 / 498470 / 498310
- +0x58 Restart: 497090 / 4986b0 / 495540 / 495730 / 4984c0 / 498360
- +0x5c Quit 4971d0 (all)
- +0x60 LoadTextures: 497f50 / 498720 / 495590 / 495780 / 4983b0 / 4983b0
- +0x64 ReleaseBonusGameTextures 498070 (all, done)
- +0x68 Collect: purecall / 403930 no-op / 4984f0 / 4957d0 / 4984f0 / 4984f0
- +0x6c HitByRacer: 4975b0 (drop carried) / 499410 (eject passenger)
- +0x70 no-op one argument (all)
- +0x74 Gravity: 4954b0 (returns 0x005790cc) / Arctic 495830
- +0x78 Deliver 4974f0; +0x7c UpdateActive: 4973c0 / Sandy 498770 /
  Arctic 495850; +0x80 SetUpCarriedIcons 497c80; +0x84 UpdateMap: 497d80 /
  Sandy 498e70; +0x88 UpdateCarriedIcons 497ee0; +0x8c FindPickups:
  498120 / Sandy 498db0.

## Functions to draft (call-graph order), none done yet

All disassembled (`tools/fork/disasm.py <addr>`); inventory entries take
STUB, the rest "Retail 0x... (inside the inventory entry at 0x...)".
1. Tables above; base Begin 496f00, world Begin wrappers.
2. Update states: 4972a0, 497300, 4973c0 (+ Arctic 495850, Sandy 498770),
   497820 end, 497780 record best time (uses 0x0040af90, add
   SetControllerWorldScore to racesupport.cpp after 0x0040af60), 4978b0
   (calls StoryManager 0x004114a0, needs 0x0040b200/0x0040b220), 4979d0,
   497a50.
3. HUD: 497a90, 497b10, 497be0, 497c80, 497d20, 497d80, 497ee0, 497f50,
   498100, 498120, 4981d0 and world LoadTextures.
4. Pickups: 4984f0, 4957d0, 495830, 4974f0, 4975b0.
5. Sandy: 4988d0, 498a70, 498b60, 498c80, 498db0, 498e70, 498fe0, 499100,
   499140, 4991c0, 499280, 4992e0, 499410; needs 0x004c24b0
   (GameAnimatedObject: +0x288 = vector, +0x18c |= 0x20000; add to
   gameanimatedobject.cpp before 0x004c26e0).
6. Restart 497090 and world Restarts, Quit 4971d0, 497280 (move from
   secondarydeferred.cpp, update its caller).
7. Fork test option `/bonus W N` in controllerstartupscene.cpp, like
   `/race`: m_unk0x04 0, m_unk0x00 0, m_mode 4, m_selectedMode W,
   m_track N (1 or 2), ReturnToController(1), BeginMenuTransition(1);
   document in docs/fork-notes.md.

Callers of AddSparks 0x00473fb0: 0x004741d0 (explosion spawner, weapons),
0x00474db0 (self-recursive, not bonus), slizer 0x0048bee0, bonus pickup
0x00495ff0 (done). None is on the bonus path beyond the pickup.

Callees all exist in the rebuild (STUB or FUNCTION) except 0x0040af90,
0x0040b200, 0x0040b220, 0x004114a0, 0x004c24b0. Not yet checked: guards in
the secondary menus 0x29/0x30 for mode 4 and in the bonus HUD template.

## How to test (once drafted)

`/bonus W N` (planned). Expected: the world's Bonus layer, a "press to
start" NPC text, the clock counting down from the limit, the counter
"delivered/needed", pickups on the map; collect up to 5 and drive to the
target; win or time out shows a message for 5 s, then the results menu.
