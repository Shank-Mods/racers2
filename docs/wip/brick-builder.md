# Brick-by-brick car builder (WIP)

Branch: `worktree-agent-a59fcdfc1f47100aa` (started from `work/thiscall-windows` at adaf022).
Status: PAUSED on request. Every guard has been read and decoded (notes below);
so far only the brick object helpers in `cardisplay.cpp` are drafted.

## Done (committed, compiles)
- New header `include/frontend/preview/cardisplaybrick.h`: `CarDisplayTransformTarget`
  and the brick `CarDisplayNameObject` (PS2 cLegoBrickObject) moved out of
  `cardisplay.cpp`, with field names (0xb8 m_modelOrigin, 0xcc m_brickType, 0xd0
  m_rotation, 0xdc m_bricksAbove, 0xf4 m_landingFits). `AssignCarDisplayModelResource`
  is no longer static. `PrepareCarDisplayObject` and `UpdateCarDisplayRemovalState`
  are out of the anonymous namespace because secondarycarselector needs them.
- Drafted in `cardisplay.cpp` (STUB markers): 0x004037f0 TranslateCarDisplayBrick,
  0x00403850 SetCarDisplayBrickPosition, 0x00403da0 HighlightCarDisplayBrick
  (state |= 0x20), 0x00403e00 StartCarDisplayBrickDrop, 0x00403ea0
  UpdateCarDisplayBrickDrop, 0x00403f90 StopCarDisplayBrickDrop (state &= ~0x100).

## Next steps (all in secondarycarselector.cpp unless noted)
1. Make `IsSecondaryBrickLoaded` (0x004048e0, secondarymanagerlifecycle.cpp) non-static
   and declare it in `secondarybrickresources.h`. This is a minimal edit to a shared file.
2. Include `cardisplaybrick.h` and drop the local `MarkCarDisplayObjectForRemoval` prototype.
3. Rename the SecondaryBrickBuilder fields everywhere they are used, including
   LoadSecondaryCarSelector:
   0x58 m_cellWidth (0.4), 0x5c m_cellHeight (0.16), 0x64 m_brickCount (36),
   0x68 m_placedCount, 0x6c m_bricks (CarDisplayNameObject**), 0x70 m_cells[36]
   (struct {u8 x,y,z,pad}), 0x100 m_heldIndex, 0x104 m_heldBrick, 0x108 m_wheels[36]
   (9 wheel groups x 4), 0x198 m_chassisIndex, 0x19c m_chassisBrick, 0x1a0 m_pool,
   0x1a8 m_car (0x2f4 record), 0x49c m_settled, 0x4a0 m_settledCount,
   0x4a4 m_settledBricks[36], 0x534 m_offset, 0x540 m_originCell[4] (5,0,8),
   0x544 m_gridDimensions (x10, y27, z17), 0x548 m_gridSize, 0x54c m_grid (laid out [y][z][x]).
4. Car record layout (0x2f4 bytes): +0 brick count, +4 = 0x13, +8 chassis preset
   (FindSecondaryChassisTag), +0xc min, +0x18 max, +0x24 36 x {Vector3 pos, type, rot}.
   The chassis is the LAST brick.
   Brick voxel record (pool->m_collisionStore->m_records[type], read from the .BCD file):
   +4 anchor xyz bytes, +8 size xyz bytes, voxels at +0xc (m_payloads), indexed
   (y*sizeZ+z)*sizeX+x. Voxel bits: 1 solid, 2 top studs, 4 bottom. Odd rotations swap
   the x and z of anchor and size.
5. Draft these from the disassembly (`tools/fork/disasm.py <addr>`), in this order:
   - 0x00401490 UpdateSecondaryBrickPlacement(dt unused, input): return if nothing is
     held or the held brick is the chassis. input+0xc direction bits: 1 z-1, 2 z+1,
     4 x-1, 8 x+1. Otherwise input+4 & 0x120 means turn 1 and & 0x90 means turn 3.
     The new x/z is kept only if it stays inside the grid. rot' = (rot + turn) % 4.
     sound = 2. If FindDropHeight(type, rot', &to, 0) >= 2: Shift(dx,dy,dz); if turn,
     Turn(turn) and sound = 1; if dx|dz, sound = 3; if anything changed, get the landing
     from FindDropHeight(..., commit 1), CellToWorld, then
     UpdateCarDisplayBrickDrop(held, held pos, &landing, r == 4). Play the sound with
     secondary->m_unk0x154[sound] / PlayMenuInteractionSound.
   - 0x004016c0 SetHeldBrickType(type, rot) -> bool: needs type < pool->m_remainingEntries
     and IsSecondaryBrickLoaded. The chassis brick must have category 0 and other bricks
     a non-zero category.
     AssignCarDisplayModelResource(held, type, rot, FindCarDisplayModelResource(pool, type, rot)).
     Translate by -m_modelOrigin, then by entry.m_models[rot].m_origin, and store the new origin.
   - 0x00401830 TakeSecondaryBrick(type, rot) -> bool:
     - Take the first brick without state 0x10; if there is none, return FALSE.
     - Remove the highlight from the old held brick, make the new one held and call
       PrepareCarDisplayObject.
     - If its category is 0: it becomes the chassis.
       preset = g_characterPartPresets[FindSecondaryChassisTag(path)]. Hide all wheels.
       If preset.kind <= 8, place 4 wheels m_wheels[kind*4+c] at
       origin + (cornerXZ, first.y) + m_offset. Odd corners get orientation (0,0,0,1),
       even corners (0,1,0,0).
       Corner signs for kind 2..8: c0(+,+) c1(-,+) c2(+,-) c3(-,-).
       Other kinds: c0(-,+) c1(+,+) c2(-,-) c3(+,-). Here x = f.x +/- s.x and z = f.z +/- s.z.
     - Then try SetHeldBrickType(type++), up to 100 times, wrapping the type.
     - ++m_placedCount; return TRUE.
   - 0x00401b80 Drop: deselect. Stop the drop unless it is the chassis, remove the
     highlight, set held = -1 / NULL.
   - 0x00401bd0 Remove held -> bool (rename from CancelSecondaryHeldBrick).
     Retail order: if index != chassis, StopDrop. Then if index == chassis: only allowed
     when placed == 1 (then clear the chassis and hide the wheels).
     Then MarkCarDisplayObjectForRemoval. If --placed == 0, held = -1; else Select(-1).
   - 0x00401cb0 SelectSecondaryPlacedBrick(step). It is currently misnamed
     RotateSecondaryHeldBrick; also fix the caller comment that says "turn the last brick".
     It cycles (wrapping) to the next brick with state 0x10 and m_bricksAbove <= 0.
     A chassis is recorded and highlighted; any other brick gets StartDrop(pos, pos, 1)
     and a highlight.
   - 0x00401db0 SetHeldPosition(pos, addOrigin), 0x00401e00 Shift(dx, dy, dz as ints),
     0x00401e90 Turn(delta), which calls SetHeldBrickType with the rotation wrapped to 0-3.
   - 0x00402110 Place -> bool. 0x004021d0 Lift (rename of RefreshSecondaryHeldBrick:
     ClearFromGrid + UpdateBricksBelow(-1)). 0x00402220 Move(pos, commit).
   - 0x00402350 UpdateBricksBelow(type, rot, cell, add): adds +1 or -1 to m_bricksAbove
     of other active bricks whose XZ boxes overlap and for which
     0x00402470 Overlap(type, rot, cell, type2, rot2, cell2) agrees.
   - 0x00402470 Overlap uses a 14-wide XZ mask at the global 0x00553640
     (0x1a4 bytes, cleared each call).
   - 0x00402680 GetBrickBox (6 ints). 0x00402770 WorldToCell rounds with fistp: put the
     inline __asm inside the function, not in a helper (a helper would fold with
     ConvertFpuRounded). 0x00402820 CellToWorld.
   - 0x004028b0 MarkInGrid (|=), 0x00402a10 ClearFromGrid (= 0 where a voxel is set).
   - 0x00402b70 TestFit returns 0 outside the grid, 1 collision, 2 sticking out of the
     top (maxY clamped), 3 floating, 4 fits and supported.
     0x00402eb0 IsSupported: true if some voxel with bits 1 and 4 sits over a grid cell
     with bit 2 below it.
   - 0x00402d70 FindDropHeight(type, rot, cell, commit): sets cell.y = dimY + anchor.y,
     then probes downward. Jump table at 0x402e90 (0 -> 0x402df9, 1 -> 0x402e1e,
     2 -> 0x402e29, 3 -> 0x402e4b, 4 -> 0x402e6d).
     Case 0: stop if probe.y <= anchor.y. Case 1: stop, and set result = 2 if it was 0.
     Cases 2/3: only if result <= the case; set result = case; store *cell = probe when
     probe.y >= dimY or commit. Case 4: result = 4, stored the same way.
     Stop at y = 0. Returns result.
   - 0x00403060 StoreSecondaryBuiltCar(save): positions are relative to the last settled
     brick. If save, write "Game Data\Car Builder\saved.ccd"
     (WinFile(path, 1, NULL), WriteExact 0x2f4, CloseManaged).
   - 0x004031e0 CalculateBuiltCarBounds(car), from entry.m_models[rot].m_minimum/m_maximum
     plus each brick's position.
   - 0x004033c0 Settle: settledCount = placed. For each: Select(-1), record the held
     brick, Lift, Remove. Then m_settled = 1.
   - 0x00403530 (cdecl) RotateBrickVoxelCell(dims, out, in, turns);
     0x004036d0 GetBrickVoxel(store; type, rot, cell), which uses turns = 4 - rot;
     0x00403770 returns that voxel's byte. Put them after 0x004033c0 in
     secondarycarselector.cpp.
6. Check that the main menu BUILDER entry reaches the SecondaryManager car builder
   (not looked at yet).
7. Compile-check each step with tools/fork/compile_one.py, commit, and update this file.

## Uncertainties
- 0x00401f80 GetSelectedBuilderSeatPosition (characterselectionposition.cpp) is already drafted.
- InitializeSecondaryBrickBuilder (0x004011b0) builds the wheel objects differently from
  retail, but only in form.
- FindSecondaryChassisTag can return -1; retail then reads preset[-1]. Kept as retail.

## How to test (once drafted)
Main menu > BUILDER (or Adventure's car builder): RETURN past the help, choose to build
a car (the brick categories row), pick a chassis (RETURN), then a brick. The arrow keys
move it, the rotate buttons turn it, RETURN places it, ESC cancels, and the shoulder
keys pick another placed brick. The tick finishes the car (settle + store).
