# Brick-by-brick car builder (WIP)

Branch: `worktree-agent-a59fcdfc1f47100aa` (started from `work/thiscall-windows` at adaf022).
Status: DRAFTED (compiles, not run). Every builder function from 0x00401490 to
0x004033c0 plus 0x00403530, 0x004036d0 and 0x00403770 has a body (STUB markers,
readable reconstructions from the disassembly, not instruction-matched).

## Done (committed, compiles)
- `include/frontend/preview/cardisplaybrick.h`: `CarDisplayTransformTarget` and the
  brick `CarDisplayNameObject` (PS2 cLegoBrickObject) with field names (0xb8
  m_modelOrigin, 0xcc m_brickType, 0xd0 m_rotation, 0xdc m_bricksAbove, 0xf4 m_landingFits).
- `cardisplay.cpp`: 0x004037f0 TranslateCarDisplayBrick, 0x00403850 SetCarDisplayBrickPosition,
  0x00403da0 HighlightCarDisplayBrick, 0x00403e00 StartCarDisplayBrickDrop,
  0x00403ea0 UpdateCarDisplayBrickDrop, 0x00403f90 StopCarDisplayBrickDrop.
- `IsSecondaryBrickLoaded` (0x004048e0, secondarymanagerlifecycle.cpp) is no longer
  static and is declared in `secondarybrickresources.h` (the only shared-file edit).
- `secondarycarselector.cpp`:
  - New types: `SecondaryBuilderCell` (x, y, z bytes), `SecondaryBrickVoxels` (.BCD
    record: +4 anchor, +8 size, voxels at the store's m_payloads), `SecondaryBuilderBox`,
    `SecondaryBuiltBrick` and `SecondaryBuiltCar` (the 0x2f4 record: count, 0x13,
    chassis preset, min, max, 36 bricks; the chassis is the last brick).
  - `SecondaryBrickBuilder` fields named (m_cellWidth, m_cellHeight, m_brickCount,
    m_placedCount, m_bricks, m_cells, m_heldIndex, m_heldBrick, m_wheels, m_chassisIndex,
    m_chassisBrick, m_car, m_settled, m_settledCount, m_settledBricks, m_originCell,
    m_gridDimensions, m_grid). m_car is now a `SecondaryBuiltCar` (same size as
    GameControllerItemBlock, so the existing memcpy calls still copy it).
  - Renames: RotateSecondaryHeldBrick -> SelectSecondaryPlacedBrick (it picks another
    placed brick), RefreshSecondaryHeldBrick -> LiftSecondaryHeldBrick (takes it out of
    the grid), CancelSecondaryHeldBrick -> RemoveSecondaryHeldBrick (returns BOOL).
    The caller comment "turn the last brick" now says the shoulder buttons pick
    another placed brick.
  - Drafted: 0x00401490 UpdateSecondaryBrickPlacement, 0x004016c0 SetSecondaryHeldBrickType,
    0x00401830 TakeSecondaryBrick (+ chassis wheels), 0x00401b80 DropSecondaryHeldBrick,
    0x00401bd0 RemoveSecondaryHeldBrick, 0x00401cb0 SelectSecondaryPlacedBrick,
    0x00401db0 SetSecondaryHeldBrickPosition, 0x00401e00 ShiftSecondaryHeldBrick,
    0x00401e90 TurnSecondaryHeldBrick, 0x00402110 PlaceSecondaryHeldBrick,
    0x004021d0 LiftSecondaryHeldBrick, 0x00402220 MoveSecondaryHeldBrick,
    0x00402350 UpdateSecondaryBricksBelow, 0x00402470 DoSecondaryBricksOverlap
    (footprint mask global 0x00553640, 30 x 14), 0x00402680 GetSecondaryBrickBox,
    0x00402770 WorldToSecondaryBuilderCell (inline fld/fistp), 0x00402820
    SecondaryBuilderCellToWorld, 0x004028b0 MarkSecondaryBrickInGrid, 0x00402a10
    ClearSecondaryBrickFromGrid, 0x00402b70 TestSecondaryBrickFit, 0x00402d70
    FindSecondaryBrickLanding, 0x00402eb0 IsSecondaryBrickSupported, 0x00403060
    StoreSecondaryBuiltCar (+ saved.ccd), 0x004031e0 CalculateSecondaryBuiltCarBounds,
    0x004033c0 SettleSecondaryBuiltCar, 0x00403530 TurnSecondaryBrickVoxelCell (cdecl),
    0x004036d0 GetSecondaryBrickVoxel, 0x00403770 GetSecondaryBrickVoxelBits.
  - All loops walk pointers like retail; ReportUnfinishedFunction is no longer used here.

## Main menu BUILDER
Checked in code (not run): main menu option 2 (BUILDER) -> menu action 0x18 (one or
two players) -> action 4 (option 0 character builder: menu result 2, option 1 car
builder: world list 0x1b, whose parent is 4, gives menu result 3) ->
`SecondaryManager::UpdateMenuMode` calls `BeginCarSelection` -> state 7 runs the same
`UpdateSecondaryCarSelection` / brick builder as Adventure. The car selector was loaded
at startup with car set -1 (`LoadMenuResources(-1)`), whose brick pool creates the
collision store, so the builder has its .BCD data. Session +4 is 0 there, so finishing
returns to the main menu. Nothing was missing to draft on that path.

## Uncertainties
- Not run. Behaviour is drafted from the disassembly; no instruction-match scores yet.
- InitializeSecondaryBrickBuilder (0x004011b0) builds the wheel objects differently from
  retail, but only in form.
- FindSecondaryChassisTag can return -1; retail then reads preset[-1]. Kept as retail.
- SelectSecondaryPlacedBrick loops forever if no placed brick is free on top (retail too).
- StoreSecondaryBuiltCar with no settled bricks reads m_settledBricks[-1] (retail too).
- The sound in UpdateSecondaryBrickPlacement goes through PlayMenuInteractionSound like
  the rest of the file (retail calls slot 0x34 of m_unk0x154[sound] directly).
- LoadSecondaryCarSelector still runs GameControllerItem::Initialize (empty) over the
  car's bricks through a cast, as retail does over +0x1cc.

## How to test
Keyboard (menu bindings): RETURN accept, ESC back, arrow keys move the held brick one
cell, numpad 4 / numpad 6 turn it, numpad 2 / numpad 8 (the "shoulder" buttons) put the
held brick down and pick up another placed brick to move.
- Main menu > BUILDER (3rd entry): RETURN, pick 1 player (RETURN), pick the car builder
  (2nd entry, RETURN), pick a world (RETURN).
- Adventure: the car builder follows the character builder.
Then: RETURN past the help, go to the brick categories row and RETURN, pick a chassis
(RETURN; it is placed with its wheels), then a brick category and a brick (RETURN). Move
it with the arrows, turn with numpad 4/6, RETURN places it (a new brick of the same type
follows), ESC removes the held brick. Up to 20 bricks. The tick finishes the car (settle +
store into the session), then you are asked whether to keep it in the garage.
What to look for: bricks land on studs and not inside each other, a brick that would
float or stick out cannot be placed (error sound), wheels sit at the chassis corners,
and the finished car shows complete (all bricks, chassis last) on the turntable.

## Run in game (2026-12-02, main checkout after the merge)
Key script `tools/fork/keys/brick-builder.keys` (no game args, 76 s): main menu BUILDER >
CAR > world > help > chassis row (RETURN places the first chassis with its four wheels at
the corners) > brick row > take a 2x4 plate > LEFT x3 > RETURN places it (fit 4) and the
next plate of the same type follows (count x20 -> x18). Arrows move and numpad 4 turns
the held brick (seen on screen), it is drawn see-through while held.
- Fixed: `PrepareCarDisplayObject` (`0x00403d10`) wrote to a model binding at +0x48;
  retail sets the brick's own state |= 0x30 and m_bricksAbove (+0xdc) = 0. Without the
  "in use" bit `TakeSecondaryBrick` took the chassis again for every new brick, so the
  count went down but no brick appeared.
- Not checked yet: finishing the car (tick, garage question) because saving writes
  `Game Data\Car Builder\saved.ccd` relative to the install folder (the working
  directory), which must not be modified; ESC removal; numpad 2/8 picking; whether a
  held brick dips to its landing height.
- Held brick position compared with the original (2026-12-02, same key script, the
  original started with `quick_test.py --exe retail` and every key 110 s later for its
  intro): the original also shows the held brick high above the car in the 3D view, as an
  outline with the see-through brick under it, exactly where the rebuild draws it. Not a
  rebuild bug.
