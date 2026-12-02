# Developer tool: occlusion generation

Roadmap step 2 (docs/roadmap.md), developer tools. The terrain's occlusion
generator (PS2 `OcclusionDeterminer::CreateStaticInformation`) and its
helpers are drafted; the last guard in `terrainocclusion.cpp`
(`ReportUnfinishedFunction(0x004d4a50)`) is gone.

## Done

| Address | Name | Match | Notes |
| --- | --- | --- | --- |
| 0x004ca880 | Terrain::AddTileVertexPositions | 88% | in terrainocclusion.cpp (terrain unit by address, only the generator calls it) |
| 0x004d4a50 | TerrainOcclusion::CreateStaticInformation | 46% | register allocation and scheduling |
| 0x004d4ec0 | CollectOcclusionRayHole (static) | not measured | inside the inventory entry at 0x004d4a50, no marker |
| 0x004d4f40 | TerrainOcclusion::DetermineCellVisibility | 52% | float temporaries of the 2-D rays are ordered differently |
| 0x004d5310 | TerrainOcclusion::TestCellVisibility | 100% | still STUB (no new FUNCTION markers on this branch) |
| 0x004d54f0 | TerrainOcclusion::BuildCellQuads | 35% | register allocation; same reads and writes |
| 0x004d5720 | TerrainOcclusion::IsPointBehindQuad | 24% | retail inlines the first two triangle tests fully, the third partly and calls Vector3::Subtract/Cross/Dot for the fourth (VC6 inline budget); the draft inlines all four by hand |

Supporting changes:

- `include/render/buffers/sourcevertexbuffer.h`: the inlined
  "cSourceVertexBuffer" (0x28 bytes: SourceVertexLayout, owns-data flag
  +0x1c, data +0x20, write cursor +0x24) with inline `Create`/`Destroy`
  members (a placement new of a class with a destructor makes VC6 emit an
  exception frame retail does not have). The editor-model agent may need the
  same type.
- `IntersectTerrainSurfaceSegment` (0x004d6160, terraincollisionquery.cpp)
  is now the thiscall member `Terrain::IntersectSurfaceSegment` (retail calls
  it with the terrain in ECX); its score is unchanged (92%).
- terrain.h: declarations of the two Terrain members above.
- TerrainOcclusion members renamed: +0xc8 `m_viewerRaise` (5.0),
  +0x1ac `m_tileVertices`, +0x1b0 `m_quadVertices`; map helpers
  `TerrainOcclusionMap::GetState/SetState`; `TerrainOcclusionState` values.
- Globals 0x0067b868 (32 ray holes, 0x10 bytes each) and 0x0067ba6c (their
  count).

Build + compare: exit 0, exact matches 1138 -> 1139.

## Left

- Nothing is guarded any more in this area. Match polish only (see above).
- Not run: the generator has never been executed in the rebuild.
- `docs/wip/last-guards.md` still lists 0x004d4a50 as a guard, and the
  `/devmode` comment in controllerstartupscene.cpp says development mode runs
  occlusion generation; it does not (see "How it is triggered"). Both files
  belong to others; the coordinator should update them.

## What it computes (for modders)

The ground is split into square cells (at most 32 x 32; each cell is
`m_tilesPerCell` x `m_tilesPerCell` terrain tiles). For every pair of cells
(viewer, target) the generator decides what the viewer can see of the target
and stores two bits in the viewer's map:

- 0 **visible**: the target's ground can be seen.
- 1 **ground hidden**: the ground is hidden but things standing on it may be
  seen (rays to the target's box raised by 10 units get through, rays to its
  own top do not), or every corner of the viewer's box lies below every quad
  of the target's ground (it would see only the underside).
- 2 **hidden**: the terrain blocks every ray from the viewer's box (top
  corners raised by 5 units) to the target's box raised by 10 units.
- 3 **mixed** (coarser levels only): the four finer cells differ.

"Rays" are segments tested against the terrain's collision surface
(`Terrain::IntersectSurfaceSegment`). A cell always sees itself.

Holes: tiles whose ground is not drawn (tile flags at +0x11e other than
0x0e/0x0f, e.g. tunnels) do not block. When the target is not plainly
visible, 16 rays across the tile grid from the viewer's cell corners to the
target's are walked and the hole tiles they cross are collected (at most 32).
For each hole whose cell the viewer can see, the target is tested again as
seen from the hole's cell; "visible" from there makes it visible, "ground
hidden" from there improves a "hidden".

After all pairs, each coarser quad-tree level is built from the level below:
the common state of the four children, or 3 when they differ.

## What it reads and writes

Reads: the terrain already loaded from TERRDATA.TDF (heights, tile flags,
collision surface) and the occlusion boxes computed from it
(`ComputeNodeBounds`). It does not read an old "Occlusion Data".

Writes: `Occlusion Data` in the terrain's directory (the same path the game
loads it from), through `TerrainOcclusion::Save` (0x004d5e50), layout:

```
u32 version = 3
u32 width, depth            cells
u8  maps[m_visibilityBytes] (width*depth + 1) maps; each map holds every
                            level L of ((width>>L)*(depth>>L) + 3) / 4 bytes,
                            2 bits per cell, cell (c, r) at index
                            (r << log2(width>>L)) + c, bits 2*(index & 3)
then for each level L: (width>>L)*(depth>>L) boxes of 0x20 bytes
    (centre x,y,z, radius, half extent x,y,z, state word)
```

The last map belongs to no cell (the starting map) and stays all visible.
Writing uses `WinFile` mode 1 (CreateAlways) on the real file system; reading
looks in the game's packed archive first, so for a terrain that comes from the
archive a loose regenerated file is not read back. Custom (loose) terrains
pick it up on the next load.

The application's status line (dispatch slot +0x10) receives "Generating
occlusion information, please wait ...", then after each viewing cell
"... %0.1f%% complete" and, after five minutes, "... complete, %0.0f minutes
left". Retail's slot is a no-op, so nothing is shown.

## How long it takes

Not measured. Work is width x depth x width x depth cell pairs (up to about
a million), each with up to 32 segment tests against the terrain plus the
hole rays, done while the terrain loads (the game appears frozen). The
retail messages only start estimating after five minutes, so expect minutes
to hours per terrain.

## How it is triggered

Retail never runs it: both calls of the TerrainOcclusion constructor in
cTerrain2's setup (0x004c8837 and 0x004c8c21) push `p_generate = 0`, also in
development mode (development mode only stops the occlusion from being
registered in 0x0067bafc).

Fork option (not in retail): start the game with `/generateocclusion` on the
command line. Every terrain then computes its maps while loading and writes
"Occlusion Data" (overwriting the old file), then uses the new maps. Without
the option nothing changes.

## How to test

1. Build; `tools/compare.py` exit 0.
2. Copy a terrain directory out of the archive (or use a custom terrain) so
   that "Occlusion Data" is read from disk, run the game with
   `/generateocclusion`, load a race on that terrain and wait.
3. Compare the new file with the shipped one: same size (header, maps,
   boxes); the maps should be largely the same. Then run without the option
   and check that the terrain draws with no missing ground while driving.
