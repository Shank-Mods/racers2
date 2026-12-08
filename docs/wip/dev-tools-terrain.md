# Developer tool: terrain from a height map

Roadmap step 2 (docs/roadmap.md), the terrain part. Branch
`worktree-agent-aa1b4bdda13b7afdf`, based on ef1edfc (the `/devmode` option).

The track's ground (`cTerrain2` / `cLegoTerrain`) normally loads ready-made
from its terrain directory's `TerrData.tdf`. Retail also contains the
developers' tool that builds the ground from a height map and layer images
and then writes `TerrData.tdf`. That path is now drafted and its two guards
(0x004c84c0, 0x004f6eb0) are gone; it runs exactly when retail runs it.

## What triggers it

`InitializeTerrain` (0x004c84c0) takes the height-map path when

- the terrain directory has no `TerrData.tdf`, or
- development mode is on (application slot +0x14). Retail's slot always
  returns 0; in the rebuild the fork option `/devmode` turns it on.

**Warning:** in development mode *every* terrain is rebuilt from its height
map and its `TerrData.tdf` is overwritten. The shipped game has no
`HeightMap.tga`, `Alpha%i.tga` or `Texture%i.tga` files (the layer textures
ship as `TEXTURE%i.MIP` only), so with `/devmode` a shipped track stops with
"NumTexLayers < 1". Use `/devmode` only with a terrain directory that holds
the inputs below.

## Files read and written

All names are relative to the terrain directory named by the terrain's
template (the folder that would hold `TerrData.tdf`, e.g.
`Game Data\Editor Gen\Terrain\Adventurers`). The files go through the
game's normal file layer (`WinFile`, `BitmapImage::LoadFile`).

| File | Direction | Required | What it is |
| --- | --- | --- | --- |
| `Texture1.tga`, `Texture2.tga`, ... | read (existence) | at least `Texture1.tga` | one per texture layer; counting stops at the first missing `Texture%i.tga` or `Alpha%i.tga`; at most 16 layers (more overflow the 16 layer slots) |
| `Alpha1.tga`, `Alpha2.tga`, ... | read | one per layer | where each layer covers the ground |
| `HeightMap.tga` | read | yes | the heights |
| `ModData.hmd` (`ModData.hmd~` with template flag bit 0) | read | no | hand-made height offsets |
| `newholes.tga` (`newholes.tga~` with template flag bit 2) | read | no | holes in the ground |
| `alpha1.tga` | read | yes (it is `Alpha1.tga`) | canvas for the layer count picture |
| `terrain layers.tga` | written | | debug picture: each tile's block painted with its layer count |
| `TerrData.tdf` | written | | the built ground, loaded by every later run without development mode |
| `ModData.hmd` | written at shutdown | | only when an editor changed the offsets; nothing in retail does |
| `Occlusion Data` | read | no | loaded as on the normal path; generating it is the occlusion tool's job |
| `DRILLER_ROCK.TGA`, `Texture%i.tga` | read (textures) | | loaded as on the normal path |

All images must be **uncompressed** TGA (image type 1, 2 or 3; RLE is not
read). The loader ignores the TGA origin bit: rows are used in file order,
so with the usual bottom-left origin the first row of the grid is the
bottom row of the picture. Grid point (column, row) is pixel (column, row).

### HeightMap.tga

- 8 bits per pixel: greyscale (type 3) or colour-mapped (type 1). The raw
  byte is the height (for a colour-mapped image the palette *index*, not
  its colour).
- **Square.** Retail steps through the rows by the row count (in the height
  sampling and the normals), so only width = height works.
- Size: width = tile columns x points per tile edge + 1. The template's tile
  columns and rows (template +0xec, +0xf0) must divide width - 1 and
  height - 1, the tile columns must be a multiple of 16 (the distant view is
  16 x 16 regions), and the cells per tile edge a multiple of 8 (at least
  16) so that all four detail levels exist. Adventurers' shipped
  TerrData.tdf is 513 x 513 points in 32 x 32 tiles of 16 x 16 cells, with
  10 layers, 4 detail levels and 3 edge levels (checked from its header and
  size).
- Heights: each point takes the sum of the 3 x 3 pixels around it (clamped
  at the borders), times 7.138562 (16383 / 255 / 9), rounded, plus 0x1fff:
  0x1fff..0x5ffe. The vertical scale becomes the template's y scale times
  255 / 16383, so one grey level is one unit of the template's y scale:
  world height = (average grey level + about 127.5) x template y scale.

### Alpha%i.tga (texture layer coverage)

- 8-bit **colour-mapped** (type 1) with a palette: the code looks every
  pixel up in the palette (a greyscale type 3 image has no palette and
  gives garbage). Width must equal the height map's width (rows are read
  with the height map's width as stride).
- Coverage = (blue + green + red) / 3 / 255 of the palette colour.
- Layers stack in number order: layer i covers the earlier layers, which
  are multiplied by (1 - coverage of i). The resulting weight of each layer
  at each point is stored in 4 bits (weight x 15.5, truncated: 0..15).
- A tile uses a layer when any of its points has a weight above 1. A tile
  can draw at most 4 layers: more give "Too many layers in grid box %d:"
  (with the layer list) in the diagnostics and one "Too many layers in a
  grid" message box at the end; the extra layers are dropped from that tile.

### ModData.hmd (height offsets)

- Raw little-endian signed 16-bit values, one per height point, row after
  row (index = row x width + column), width x height x 2 bytes, no header.
- Each is added to the point's height (0..65535, clamped); one grey level of
  the height map is about 64.25 height units.
- Optional. In development mode the offsets stay in memory (all zero
  without the file) and the heights before the offsets are kept too
  (`InitEditorData`), so an editor could change them; at shutdown they are
  written back if `m_offsetHeightsChanged` (+0x4ad8) is set.

### newholes.tga (holes)

- Best as 8-bit colour-mapped (type 1): the pixel's palette colour is used.
  24/32-bit images are read with a retail bug (the x position is not
  multiplied by the bytes per pixel), so they come out wrong.
- A pixel is a hole when (blue + green + red) / 765 x alpha / 255 >= 0.5. A
  24-bit palette gets alpha 255 (except a black last entry); a 32-bit
  palette keeps its own alpha.
- Size: the height map's width - 1 divided by 1, 2, 4 or 8. Point
  (column, row) uses pixel ((column - 1) / scale, (row - 1) / scale): one
  pixel per cell at scale 1, marking the cell's far corner point. Points on
  column 0 or row 0 are never holes.
- Scale 2, 4 or 8 also sets the hole level to 1, 2 or 3: a tile with a hole
  point inside it (not on its first column or row) gets that level as its
  finest drawn level. At scale 1 it stays -1.
- Without the file there are no holes.

## Done

| Address | Function | Match |
| --- | --- | --- |
| 0x004c84c0 | InitializeTerrain (height-map branch, guard removed) | 45% (was 22%) |
| 0x004c8fe0 | Terrain2ShutDownObject (calls SaveOffsetHeights, guard removed) | 82% (was 78%) |
| 0x004c9260 | TerrainObject::CalcSurfaceNormal | 76% |
| 0x004c9370 | TerrainObject::LoadAlphaLevels | 30% |
| 0x004c95b0 | TerrainObject::CreateGridInfo | 62% |
| 0x004ca6a0 | TerrainObject::CreateMipLevels | 45% |
| 0x004cab90 | CreateMipVertex | 100% |
| 0x004cace0 | InterpolateHMapPoints | 86% |
| 0x004cae70 | InterpolateEdgeHeights | 100% |
| 0x004caeb0 | TerrainObject::CreateMipEdges | 28% |
| 0x004cb100 | TerrainVertexGrid::CreateMipEdgeData | 79% |
| 0x004cbaa0 | TerrainObject::FillLayerImageBlock | 57% |
| 0x004cbb50 | OffsetHeight | 100% |
| 0x004cbb80 | TerrainObject::ApplyOffsetHeights | 59% |
| 0x004cbd10 | TerrainObject::GetTerrainHoles | 50% |
| 0x004cbf30 | TerrainObject::WriteTerrainData | 48% |
| 0x004f5c40 | BitmapImage::GetPixel | 47% |
| 0x004f5cc0 | BitmapImage::GetPixelColor | 46% |
| 0x004f6df0 | TerrainObject::InitEditorData (terraineditor.cpp) | 72% |
| 0x004f6eb0 | TerrainObject::SaveOffsetHeights (terraineditor.cpp) | 62% |

All are STUBs (no new FUNCTION markers on this branch), including the three
at 100%. `TerrainObject` moved to `include/scene/terrain/terrainobject.h`
so the editor unit can use it; `ShowDiagnosticDialog` (0x004e7b50) is no
longer static.

Known code-generation differences, no behaviour difference found:

- Retail destroys `BitmapImage` locals through 0x004f5a00 (a jump to
  `ReleaseStorage`, i.e. a destructor). The rebuild has no destructor (adding
  one would change other units' functions and their unwinding), so the
  drafts call `ReleaseStorage` directly at the same points.
- Retail inlines the `fld/fistp` rounding (`RoundToNearest`) in each caller.
- Register allocation and loop shapes in the larger functions.

## Not mine / skipped

- 0x004ca880: called by the occlusion generator; the occlusion agent drafts it.
- 0x004f5d50, 0x004f6de0, 0x004f6f60: static initializers (two pi) of the
  foyer mesh, terrain editor and water sheet units; roadmap step 4.
- 0x004f71e0: the water sheet's destructor (scene/effects/watersheet.cpp).

## How to test

Matching: full build and `tools/compare.py` (see docs/wip/matching.md).

In game (not run yet): make a terrain directory with `HeightMap.tga`,
`Texture1.tga` + `Alpha1.tga` (and more layers), `DRILLER_ROCK.TGA`,
optionally `ModData.hmd` and `newholes.tga`, and either no `TerrData.tdf`
or start with `/devmode`. Point a track's terrain template at it (or
replace a shipped track's terrain directory with loose files). Loading the
track should build the ground, write `TerrData.tdf` and
`terrain layers.tga`, and race normally. Loading again without `/devmode`
must then take the normal path and give the same ground. A first check
without new art: rebuild a shipped track by exporting its heights from its
`TerrData.tdf` to a 513 x 513 `HeightMap.tga` and comparing the new
`TerrData.tdf` with the shipped one (layer weights need the alpha images).
