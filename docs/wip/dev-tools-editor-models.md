# Developer tools: editor models

Roadmap step 2 (docs/roadmap.md), "Editor models": the meshes the game builds
at run time to show route data that is otherwise invisible: AI quads and
splines (direction arrows and control point tangents). Branch
`worktree-agent-a42629164728a2c60`, based on `ef1edfc` (the `/devmode`
option and `SourceVertexLayout::Initialize`).

All of it runs only in development mode (application dispatch slot +0x14).
Retail's slot is `xor eax, eax; ret`, so the shipped game never builds these
models; the fork's `/devmode` option turns the slot on. The fork's
`/editorview` (render/debug/editorview.cpp, see dev-tools-viz.md) builds
them without development mode: `InitializeAIQuad`, `RemoveAIQuad` and the
`SplineObject` constructor/destructor test `ShouldBuildEditorModels()`
(the constructor `ShouldBuildSplineEditorModel(count)`, which skips splines
with fewer than 2 points outside development mode), and both texture loads
go through `CreateEditorModelTexture`, which answers -1 (no texture) when
neither the `.tga` nor the `.MIP` exists.

## Done

| Address | Name | Match | Notes |
| --- | --- | --- | --- |
| 0x004b57f0 | `AIQuad::AIQuad` | 62% | type-id argument (0x00401410) and the corner default global differ, as in every GameObject constructor draft |
| 0x004b5850 | `GetAIQuadAllocationSize` | inside 0x004b57f0 | 0xc0 |
| 0x004b5860 | `DestroyAIQuad` | 100% | scalar deleting destructor (slot +0x00) |
| 0x004b5880 | `InitializeAIQuad` | inside 0x004b5860 | PS2 AIQuad::InitialiseObject (slot +0x10) |
| 0x004b59f0 | `RemoveAIQuad` | 69% | slot +0x1c; releases the editor model, material and texture |
| 0x004b5a50 | `AIQuad::~AIQuad` | 50% | only the table address is unmapped |
| 0x004b5a60 | `AIQuad::MakeModel` | 55% | PS2 AIQuad::MakeModel |
| 0x004b5fd0 | `EditorModelTextureSlot::Set` | 100% | texture stage setter, also used by the spline model |
| 0x004b6d90 | `ConstructAIQuad` | inside 0x004b6d70 | factory slot +0x04; "cAIQuad" registration at 0x00679ba8 |
| 0x004d0c80 | `SplineObject::SplineObject` | 33% | guard `ReportUnfinishedFunction(0x004d0c80)` replaced; control points now start at retail's defaults instead of zeros |
| 0x004d0ee0 | `SplineObject::~SplineObject` | 61% | guard `ReportUnfinishedFunction(0x004d0ee0)` replaced |
| 0x004d18c0 | `LoadSplineArrowMaterial` | 92% | the PS2 map calls this address Spline::MakeModel; it only loads the material and Arrow.tga |
| 0x004d1980 | `SplinePath::AddSegmentArrows` | 100% | |
| 0x004d1f70 | `SplinePath::AddStartArrow` | 100% | |
| 0x004d1fc0 | `SplinePath::AddArrow` | 79% | |
| 0x004d2670 | `SplinePath::MakeModel` | 49% | |

All are `STUB` (no FUNCTION markers added on this branch). The exact-match
count went from 1138 to 1142 (`DestroyAIQuad`, `EditorModelTextureSlot::Set`,
`AddSegmentArrows`, `AddStartArrow`).

Code: `src/game/ai/aisupervisor.cpp` (AI quad, same retail unit as the AI
supervisor), `src/math/spline.cpp` (spline model, by address between
0x004d1800 and 0x004d1a20 and after 0x004d1d90), `src/game/world/splineobject.cpp`
(constructor/destructor), shared helpers in `include/game/world/editormodels.h`
(`SourceVertexBuffer`, `EditorModelTextureSlot`, `InitializeEditorModel`,
EH-free `operator new` forms).

### Static initialisers (not annotated; roadmap step 4)

Represented as globals, without markers on the compiler-generated functions:

- 0x004b57e0 and 0x004d0c70: `CharBuffer128` copies of the control point model
  path (0x00679c48 in the AI unit, 0x0067b7c8 in the spline object unit).
- 0x004b6d70: the "cAIQuad" factory registration (0x00679ba8).
- 0x004d0c10: the identity rotation at 0x0067b700 (here the constant
  `g_editorModelRotation`).

Left for step 4: 0x004d0b50 and 0x004d2ca0 (2 pi into 0x0067b7a0 and
0x0067bae4; the second belongs to the terrain occlusion unit), 0x004d0be0 (a
global `SplineBasis(3, 1.2)` at 0x0067b710, no readers found). The vectors
0x006e4e20 (0, 0, 7) and 0x006e4e58 (0, 1, 0), filled by the unrecovered
static initialisers 0x004f4940 and 0x004f4970, are copied here from file
constants (AI quad corners and spline control point defaults).

## What each model shows (for modders)

- **AI quad** ("cAIQuad", type 9, saved with the track's AI layer): one
  quad over the record's four corners, textured with `AI.tga`, white
  material (diffuse scale 0.8), drawn from both sides (four triangles
  0-1-2, 0-2-1, 0-2-3, 0-3-2), texture coordinates (0,0) (1,0) (1,1) (0,1).
  Outside development mode an AI quad is an invisible object (only its
  record's word at +0x96 is touched: 1 becomes 100).
- **Spline** ("cSpline", type 7: camera paths, AI and moving scenery paths):
  - arrows along the curve: eight per segment (t = 1/8 .. 1), plus one at the
    start of an open spline. Each arrow is two sheets (facing the curve's up
    vector and away from it), 1 unit wide across the direction, textured with
    `Arrow.tga` (grey ambient, white diffuse/specular). Consecutive arrows
    are joined by a ribbon of four triangles; a closed spline joins the last
    to the first.
  - a line from every control point along its tangent (point to
    point + tangent), untextured, same material.
  - fewer than two control points stops the game with "Not enough control
    points" (development mode only).

Both are built when the object is constructed or set up: the spline in its
constructor (when the track's objects are created), the AI quad in its setup
slot (when the track's objects are initialised). They are released when the
object is removed or destroyed. The material and texture ids are file-level
globals shared by all quads (or all splines); each build overwrites them and
each release frees the current ids (retail behaviour).

### Game data files

| File | Used by |
| --- | --- |
| `Game Data\Editor Only\Common\Textures\AI.tga` | AI quad texture |
| `Game Data\Editor Only\Common\Textures\Arrow.tga` | spline arrow texture |
| `Game Data\Editor Only\Control Point\Models\1 meter white diamond.MD2` | path given to the model binding of both objects |

None of these is in the retail install: FILELIST.INF has no `EDITOR ONLY`
entries (it does have `EDITOR GEN\...` terrain data, a different folder).
A modder has to supply them. The texture loader normally reads `.MIP` files
where the game names `.tga` (every shipped texture is a `.MIP`; see
`DisplayRenderer::BuildMipSidecar` for the TGA-to-MIP path); whether a plain
TGA in that folder loads, or an `AI.MIP` / `ARROW.MIP` is needed, is not
verified. The diamond model is never loaded: the binding only stores the
path (ConstructGameObjectModelBinding) and the object puts the built model
into the binding right away, so the binding's loader returns early. Without
the textures the fork draws the models untextured (texture slot -1).

## How to test

Build with the usual worktree command (docs/wip/matching.md), start the game
with `/devmode`, and load a track that has AI quads and splines (every race
track has an AI layer; boss races list cAIQuad, see docs/wip/boss-races.md).
Expect white quads textured with AI.tga over the AI route areas and arrow ribbons along
the splines with tangent lines at the control points. Not run yet (no game
runs on this task). Without the texture files above, expect the texture
loader's missing-file behaviour (unknown: may stop or show untextured).

## Left

- Matching: the GameObject type-id argument (0x00401410 builds a by-value
  type word) is common to all GameObject constructors; the dispatch tables
  have no GLOBAL markers, so their addresses show as differences
  (`AIQuad::~AIQuad` 50%). `SplinePath::MakeModel` and `AIQuad::MakeModel`
  differ in register allocation and in retail using the array constructor
  helper (0x00401020) for the single texture group, which VC6 turns into a
  direct constructor call here.
- Not checked at run time.
