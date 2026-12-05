# Modding tools: the original developers' tools

(To extract, convert and repack the game's data files, see
`docs/modding.md`.)

LEGO Racers 2 shipped with the code of several tools the original team used
to build tracks. In the retail game they can never run: they sit behind the
"development mode" check (application dispatch slot +0x14, which retail
answers with 0 at `0x00403910`) or behind settings nothing passes. The
rebuild now contains all of them (drafted from the original's machine code,
roadmap step 2) and adds fork-only command-line options to switch them on.

**Status: drafted, not yet run in the game.** The code follows the original
closely, but none of these tools has been tested in play. Expect bugs.
Details for developers: `docs/wip/dev-tools.md` and the four notes it links.

## Command-line options (fork only, not in retail)

Add them to the game's command line (as for `/race`, see `docs/fork-notes.md`).
Without them the game behaves exactly as retail.

| Option | What it does |
| --- | --- |
| `/devmode` | Turns development mode on from the first main menu on. |
| `/editorview` | Shows the editor models and debug shapes on normal tracks, without development mode (see below). |
| `/showkillzones` | Shows only the kill zones. |
| `/showcheckpoints` | Shows only the checkpoint links. |
| `/generateocclusion` | Regenerates every terrain's "Occlusion Data" when it loads. |
| `/profiler` | Shows the on-screen time bars. |

### What `/devmode` changes

Development mode is the mode of the original *editor* build, not a cheat
switch. Besides running the tools below it changes the game the way the
editor needed it:

- **Every terrain is rebuilt** from its height map when it loads, and its
  `TerrData.tdf` is overwritten. The shipped tracks have no height map, so
  on a shipped track the game stops with "NumTexLayers < 1". Use
  `/devmode` only with your own terrain directory (see below).
- Cars are built without their wheel objects, lap timers are not created,
  AI sections do not register with their supervisor, objects marked
  "development only" are kept, and new objects are initialised every frame.
  A normal race is therefore not expected to work in development mode.

For most modding work you do not need `/devmode`: the terrain builder also
runs whenever a terrain directory has no `TerrData.tdf` (next section), and
`/editorview` shows the hidden track data on the shipped tracks.

### `/editorview`: see the hidden track data on any track

`/editorview` switches on only the *viewing* part of development mode. The
race itself stays exactly as in retail: the ground is not rebuilt, cars
keep their wheels, lap timers and positions work, kill zones still put cars
back on the track. On top of the normal picture you see:

| What | Looks like | Section |
| --- | --- | --- |
| AI route quads (where the computer cars may drive) | flat white quads lying over the road | 4 |
| Splines (camera paths, AI and moving-scenery paths) | rows of arrows along the curve joined by a ribbon, and a short line at each control point | 4 |
| Kill zones (where a car is put back on the track) | see-through light blue spheres and boxes | 3 |
| Checkpoint links (the race route and its branches) | yellow rods 3 units above the gates, from each gate to the next ones | 3 |

Example: `/race 0 /track 1 /editorview` starts the first Sandy Bay race
with everything above shown. For only some of it:

- `/showkillzones`: kill zones only;
- `/showcheckpoints`: checkpoint links only;
- both together: kill zones and checkpoint links, no editor models.

The editor models need two pictures from the original team's editor that
the retail install does not have (`AI.tga`, `Arrow.tga`, see section 4).
Without them the quads and arrows are drawn plain white instead of
textured; with them (as `.tga` or `.MIP`) they are textured.

The options also work together with `/devmode` (`/devmode` alone draws the
kill zones; add `/showcheckpoints` for the checkpoint links).

#### The `lr2-editorview.log` diagnostic

While `/editorview`, `/showkillzones` or `/showcheckpoints` is on, the
game writes one line per second to `lr2-editorview.log` in the Windows
temporary folder (`%TEMP%`; type `%TEMP%` into Explorer's address bar).
The file is emptied when a run writes its first line. It is there for
modders whose shapes do not show: it tells whether the data was there,
whether it was handed to the renderer, and whether it was drawn. Example
(numbers made up from the Sandy Bay data, not taken from a run):

```
t=12s frames=60 | AI quads: records kept=221 dropped=0, objects=32 skipped=0, with model=32 | kill zones=8 (340 tris) | checkpoint supervisors=1 (512 tris) | viz model=ok d3d buffers=yes, draws=60 empty=0, last draw 472 verts 852 tris, most 852 tris
```

| Field | Meaning | If it looks wrong |
| --- | --- | --- |
| `t`, `frames` | seconds since the first line; frames drawn in the last second | |
| `records kept` / `dropped` | AI quad records of the whole world file kept by the loader / left out because the world's record table (3200) was full | `kept=0`: the track has no AI quads |
| `objects` / `skipped` | AI quads created for the layers loaded now / not created because the object list was nearly full | |
| `with model` | AI quads whose white quad was built | lower than `objects`: model building failed |
| `kill zones` (tris) | kill spheres and boxes added in the last frame, and their triangles | `kill zones=N (0 tris)`: the shared model is full |
| `checkpoint supervisors` (tris) | race routes whose links were added in the last frame, and the triangles (64 per link) | `0`: the race has no checkpoints |
| `viz model` | the shared model the kill zones and links go into: `ok`, `none` (not made yet), `FAILED` | |
| `d3d buffers` | whether that model has its Direct3D buffers | `NO`: nothing of it can show |
| `draws` / `empty` | times the model was drawn in the last second (once per camera and frame) / times it was empty | `draws=0` with triangles above: the drawing step never ran |
| `last draw`, `most` | size of the last drawn model and the largest in the last second | |

AI quads and splines are drawn like any other track model, so they have
no draw count of their own: if `with model` is right but no quads show,
look at their placement (they are drawn 0.5 units above their corners).

## 1. Terrain from a height map

**What it does:** builds a track's ground (heights, normals, texture layer
blending, holes, the four detail levels and their seams, collision) from a
greyscale height map and one coverage image per texture layer, then saves
the result as `TerrData.tdf`, which every later run loads directly.

**When it runs:** when the terrain directory has no `TerrData.tdf`, or in
development mode (`/devmode`).

**Files** (all in the terrain directory, the folder that would hold
`TerrData.tdf`, e.g. `Game Data\Editor Gen\Terrain\Adventurers`):

| File | In/out | Needed | Purpose |
| --- | --- | --- | --- |
| `HeightMap.tga` | in | yes | heights |
| `Texture1.tga`, `Texture2.tga`, ... | in | at least 1 | the texture layers (up to 16; counting stops at the first missing one) |
| `Alpha1.tga`, `Alpha2.tga`, ... | in | one per layer | where each layer covers the ground |
| `ModData.hmd` | in | no | hand-made height offsets |
| `newholes.tga` | in | no | holes in the ground (tunnels, gaps) |
| `DRILLER_ROCK.TGA` | in | yes | as for any terrain |
| `TerrData.tdf` | out | | the built ground |
| `terrain layers.tga` | out | | check picture: each tile painted with its number of layers |

The retail game ships **no** `HeightMap.tga` (nor `Alpha%i.tga`/`Texture%i.tga`;
the layer textures ship as `.MIP`). The format below is what the code reads.

All images: **uncompressed TGA** (no RLE). Rows are used in file order (the
TGA origin flag is ignored), so with the usual bottom-left origin the
bottom row of the picture is the first row of the grid.

**`HeightMap.tga`**
- 8 bits per pixel, greyscale (TGA type 3) or colour-mapped (type 1, the
  palette *index* is used). Brighter = higher.
- Must be **square** (a bug in the original only works for width = height).
- Size = tiles across x cells per tile + 1. The shipped Adventurers terrain
  is 513 x 513 (32 x 32 tiles of 16 x 16 cells). The tile count must be a
  multiple of 16 and the cells per tile a multiple of 8 (at least 16); the
  tile counts come from the terrain's template.
- Each point averages the 3 x 3 pixels around it (a light blur). One grey
  level is one unit of the template's vertical scale.

**`Alpha%i.tga`** (one per texture layer)
- 8-bit **colour-mapped** (type 1) with a palette; a plain greyscale image
  does not work. Same width as the height map.
- Coverage = brightness of the palette colour (0 = none, white = full).
- Layers stack in number order: a later layer covers the earlier ones.
- A tile can draw at most **4 layers**. More give "Too many layers in grid
  box N" in the diagnostics and a "Too many layers in a grid" message; the
  extra layers are dropped on that tile. Check `terrain layers.tga`.

**`ModData.hmd`** (optional): raw signed 16-bit little-endian offsets, one
per height point, row by row, no header (width x height x 2 bytes). Added
to the heights; one grey level is about 64 units.

**`newholes.tga`** (optional): best as 8-bit colour-mapped. A pixel is a
hole when its colour is at least half bright (times its alpha). Size = the
height map size - 1, or that divided by 2, 4 or 8 (coarser holes; this also
makes holed tiles use a coarser detail level). The first row and column of
points are never holes. 24/32-bit images are read wrongly (original bug).

**How to make a new terrain:**
1. Paint `HeightMap.tga` (e.g. 513 x 513, 8-bit greyscale, uncompressed).
2. Make `Texture1.tga`... and matching palette `Alpha1.tga`... images.
3. Put them in a terrain directory without `TerrData.tdf` and point a track's
   terrain template at it (or replace a track's terrain directory with
   loose files).
4. Load the track. The game builds the ground and writes `TerrData.tdf` and
   `terrain layers.tga`. Delete `TerrData.tdf` to rebuild after a change.
5. Run step 2 (occlusion) once the ground is final.

## 2. Occlusion generation

**What it does:** works out, for every pair of ground cells (up to 32 x 32
cells), whether the ground hides one cell from the other, by casting rays
over the terrain's collision surface (holes such as tunnels are followed).
The game uses this to skip drawing what the player cannot see, so a new or
edited track without it draws everything (slow) or hides the wrong parts.

**When it runs:** never in retail (it needs a flag the game never passes).
With `/generateocclusion`, every terrain that loads is processed and its
`Occlusion Data` overwritten. Development mode does not run it.

**Files:** reads only the loaded terrain (its `TerrData.tdf`); writes
`Occlusion Data` in the terrain directory (version 3: width, depth, 2 bits
per cell pair, then the bounding boxes per level).

**How long:** not measured; up to about a million cell pairs, so expect
minutes or more per terrain. The original's progress text ("Generating
occlusion information, ... % complete") goes to an application hook that
retail leaves empty, so nothing is shown while it works.

**Note:** reading looks in the packed game archive first, so a regenerated
loose `Occlusion Data` is only used for terrains that are not in the archive
(your own).

**How to use:** after building a terrain (step 1), start once with
`/generateocclusion` and load the track; then start without it.

## 3. Debug visualisation

**What it does:** draws normally invisible objects as coloured shapes:

- kill spheres and kill boxes (the zones that put a car back on the track):
  light blue, half see-through, the size of the zone itself;
- checkpoint links: a yellow rod (0.2 units thick, 3 units above the
  gates) from each checkpoint to each of its next ones (up to four, so
  branches show as forks). Links shorter than 0.1 units are left out.

**When it runs:** with `/editorview`, `/showkillzones` or
`/showcheckpoints` (any track), or with `/devmode` (kill zones; add
`/showcheckpoints` for the links). Files read: none.

The PC game never created the shared model the shapes are drawn into (the
PS2 version's `vizInit` was left out), so retail draws nothing even in
development mode. The fork creates it (new code, not in retail). It holds
up to 16384 corners and 16384 triangles per frame; past that, further
shapes are skipped for the frame and "visualisation vertex buffer full" or
"visualisation triangle buffer full" goes to the diagnostics.

The fork adds the kill zones (outside development mode) and the checkpoint
links once per drawn frame. In development mode the kill zones are added
in the game's simulation step instead (retail's code): if the game draws
more frames per second than it simulates, a frame without a step shows
none (flicker).

## 4. Editor models

**What they show** (with `/editorview` or in development mode, built when
the object is set up):

- **AI quads** (the computer cars' route areas): a white double-sided quad
  over the four corners, textured `AI.tga`.
- **Splines** (paths): eight arrows per segment (and one at the start of
  an open spline), joined by a ribbon, textured `Arrow.tga`, and a line
  along each control point's tangent.

**Files used** (none of them is in the retail install; all optional):

- `Game Data\Editor Only\Common\Textures\AI.tga` (or `AI.MIP`)
- `Game Data\Editor Only\Common\Textures\Arrow.tga` (or `ARROW.MIP`)
- `Game Data\Editor Only\Control Point\Models\1 meter white diamond.MD2`
  (only recorded, never loaded: the built model replaces it at once)

When neither the `.tga` nor the `.MIP` of a texture exists, the fork draws
that model untextured (plain white, lit by the track's lights). A `.tga`
is converted to a `.MIP` next to it by the game's usual texture loader
(not verified for this folder).

In development mode a spline with fewer than 2 control points stops the
game with "Not enough control points" (retail behaviour); with
`/editorview` such a spline simply gets no model.

The retail game's world loader leaves every AI quad out of the track
(even in development mode), so on the PC they only exist with the fork:
with `/editorview` or `/devmode` the loader keeps them. Each quad's model
is drawn 0.5 units above its corners, so it does not flicker against or
hide under the road. Outside development mode the game's object list
cannot grow, so a quad is left out when fewer than 300 free places would
remain (the log's `skipped` count).

## 5. Profiler (time bars)

**What it does:** shows one row per timed part of each frame ("Total Time",
"Move All Time", "Update All Time", "Update Sound Time", ... up to 10 rows):
its name and a bar as long as the time it took. The bar area (from 5% to
95% of the screen width) is 66.7 ms, four frames at 60 frames per second;
tick marks along the top show each frame, half and quarter frame. It uses
`game data\fonts\print_font.tga`. Useful to find what is slow, for example
when porting to slower machines.

**When it runs:** never in retail (its settings function always says "off").
With `/profiler` it is on from the first frame.
