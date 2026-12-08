# Developer tools: debug visualisation

Roadmap step 2, "Debug visualisation" (docs/roadmap.md). Branch
`worktree-agent-ad087f9a4fbee56a9`, based on ef1edfc (the `/devmode`
option).

## What it is

The PS2 code's `viz` module (`vizAddMesh`, `VizCubeGeneric`, ...). Objects
that are invisible in the game append simple shapes to **one shared model**
every frame; the model is drawn and then emptied after the frame is
presented (`VizFinishFrame`, called at the end of the frame render in
gamerenderorchestration.cpp).

**Important: retail never creates the shared model on the PC.**
`g_vizModel` (0x006844d4) is only read (by 0x004e86b0, 0x004e8720,
0x004e8830), never written, so every visualisation call returns at once,
even in development mode. The PC port of the PS2 `vizInit` was left out.
The fork now creates and draws it (next section); retail behaviour without
the fork options is unchanged.

## Fork: creating and drawing the model

Branch `worktree-agent-a0a3c91427490b311` (on top of the developer-tools
branch at 035813c). Fork-only unit `src/render/debug/editorview.cpp`
(header `include/render/debug/editorview.h`), no markers:

- Options, read once: `/editorview` (editor models + kill zones +
  checkpoint links), `/showkillzones`, `/showcheckpoints`. `/devmode` also
  creates the model, so development mode's own kill-zone drawing shows.
- `PrepareDebugVisualisationFrame`, called once per frame by
  `GameManager::RenderAllObjects` right after `UpdateComponents`: creates
  `g_vizModel` on first use (heap `ModelResource` "MDL1" with one
  `ModelTextureGroup` and one `ModelPrimitiveTextureRecord`, set up as the
  shooting stars' packet: vertex buffer format 0xd, 16384 vertices, dynamic
  (mode 1); index buffer of 16384 triangles; one "none" texture slot;
  flags 0x20 (no culling) and 0x40 (no lighting, so the vertex colours
  show); material mode 1 (blend by source alpha, no depth writes), white;
  `m_prepareDrawPlan`; Direct3D buffers made at once, see below). A failed
  creation is not retried. Then adds the checkpoint links
  (`AddCheckPointLinkShapes`) for the checkpoint option and, outside
  development mode, calls `AddKillZoneShapes` (killspheresupervisor.cpp):
  kill zones carry flag 4 in normal play, so their update slot (retail's
  drawing) never runs; the fork walks `g_gameObjects`, finds kill
  spheres/boxes by dispatch table and adds them with retail's style
  (boxes: corners computed on the fly, as development mode's setup does).
- `DrawDebugVisualisation`, called by `RenderAllObjects` for every camera that
  draws the world, after the last lookup-table flush (table 0) and its
  texture-operation reset: identity `m_setWorldQuaternion`, then
  `m_drawRendererPacket` on the mesh when it has triangles.
  `VizFinishFrame` empties it after `m_present`, as before.
- `CheckPointSupervisor::DrawDebug` tests `ShouldDrawDebugShapes()`
  (development mode or any option) instead of development mode only.

### First in-game test and its fixes (2026-12-02)

`/race 0 /track 1 /editorview` on Sandy Bay showed the spline ribbons but
no AI quads, kill zones or checkpoint links. Causes found statically
(commit "Make /editorview show AI quads, kill zones and checkpoint links"):

- **No Direct3D buffers for the visualisation model.** Outside development
  mode `DisplayRenderer::m_createDeviceBuffers` is 0, so `CreateVertexBuffer`
  / `CreateIndexBuffer` only make the local copies; the Direct3D side is
  made by `RestoreDeviceResources` (SetDeviceResourceMode 2) when a track
  has loaded. Models built while loading (splines, shooting stars) get
  theirs; `g_vizModel`, made at the first drawn frame, never did, so the
  shapes went into the local copies only and `DrawIndexedPrimitive` ran
  with no index buffer. Development mode sets `m_createDeviceBuffers`, which
  is why retail's own (development-only) drawing would not have hit this.
  `EnsureDebugVisualisationDeviceBuffers` (editorview.cpp) now creates them
  as the restore does (and uploads a shared storage's earlier contents);
  `ReleaseDeviceResources`/`RestoreDeviceResources` handle them after that.
- **No AI quads at all.** Retail's `LegoWorldInitialiseObject` (0x0049ae80,
  verified in the disassembly: `strcmp` with "cAIQuad" at 0x0049af60) marks
  every cAIQuad record dropped, in development mode too, so `InitializeAIQuad`
  never ran. `KeepEditorAIQuadRecords` (legoworld.cpp) keeps them when
  `ShouldBuildEditorModels()`, within the 3200-entry record table (Dino has
  3345 records in all); `ConstructAIQuad` returns 1 ("no object") when fewer
  than 300 object slots would stay free outside development mode (the
  object list is fixed at 1500 there). Sandy Bay has 221 quads (32 on track
  1's layer 4), 7 kill boxes and 1 kill sphere (layer 0) and 4 checkpoint
  supervisors.
- AI quad models are bound 0.5 units up (`k_editorAIQuadLift`) against
  z-fighting, and built once (retail would rebuild and leak on a restart).
- Checkpoint links are added once per drawn frame by
  `AddCheckPointLinkShapes` (checkpoints.cpp) instead of through
  `g_checkPointDebugDraw` in the supervisor's update, which skipped frames
  without a simulation step. The fork no longer sets `g_checkPointDebugDraw`.
- Diagnostic log `%TEMP%\lr2-editorview.log` (fields in modding-tools.md).

Match cost (all STUB): LegoWorldInitialiseObject 30.6 -> 30.0; exact matches
unchanged (1247 functions at 100%).

Mode 1 blending makes the kill zones (alpha 0x80) half see-through and the
checkpoint links (alpha 0xff) solid. `VizSetTransparent(1)` (flags 0x6)
would draw a white wireframe instead (packet flag 2 draws with fill mode
wireframe in the material colour, flag 4 skips the solid draw); no caller
uses it.

Match cost of the hooks (all STUB): RenderAllObjects 20.9 -> 21.6 (alignment),
DrawDebug 48.8 -> 51.0. Exact matches unchanged.

## Done

All drafts are STUB (no new FUNCTION markers on this branch). Match % from
`tools/compare.py`.

Per-frame unit, `src/render/debug/visualisation.cpp` (retail
0x004e83c0-0x004e8e90; 0x004e8830 stays in `game/runtime/gamerenderaudio.cpp`):

| Address | Name | Match | What it does |
| --- | --- | --- | --- |
| 0x004e86b0 | IsVizActive | 100 | `g_vizModel != NULL` |
| 0x004e86c0 | SetVizVertices | 100 | sets the vertex source (data, count, stride) |
| 0x004e86f0 | SetVizTriangles | 100 | sets the triangle source |
| 0x004e8720 | VizAddMesh (PS2 vizAddMesh) | 78 | appends the sources to the shared mesh through a local transform and `g_vizTransform`, in `g_vizColour`; "visualisation vertex/triangle buffer full" diagnostics |
| 0x004e8830 | VizFinishFrame (was FinishFrameAudioState) | 100 | resets colour/transform/flags and empties the mesh |
| 0x004e8890 | VizAddShape | 100 | one unit shape with position, rotation, scale |
| 0x004e8900 | VizAddWorldMesh | 95 | a mesh already in world space (kill boxes) |
| 0x004e89e0 | VizDrawCylinder | 93 | rod from a point along a unit direction |
| 0x004e8a80 | VizDrawSphere | 76 | sphere at a point with a radius |
| 0x004e8b40 | VizSetColour | 100 | |
| 0x004e8b60 | VizSetTransparent | 100 | sets mesh flags 0x6 while adding |
| 0x004e8b80 | VizResetState | 82 | back to the defaults |
| 0x004e8c00 | VizIsViewerInsideCylinder | 61 | viewer-inside test (result unused on the PC) |
| 0x004e8d60 | VizIsViewerInsideSphere | 90 | same for spheres |

Shapes unit, `src/render/debug/visualisationshapes.cpp` (retail
0x00501e70-0x00502d00):

| Address | Name | Match |
| --- | --- | --- |
| 0x00501e70 | VizCubeGeneric | 53 |
| 0x00502000 | VizConeGeneric | 63 |
| 0x00502180 | VizSphereGeneric | 38 |
| 0x00502340 | VizArrowGeneric | 69 |
| 0x00502550 | VizCylinderGeneric | 48 |
| 0x005028d0 | VizSource::Set | 100 |
| 0x005028f0 | VizSource::WriteVertices | 100 |
| 0x005029f0 | VizSource::VizSource | 100 |
| 0x00502a20 | VizSource::WriteTriangles | 64 |
| 0x00502a90 | RendererIndexBuffer::AppendTriangles | 76 |
| 0x00502b30 | VizTransform::VizTransform | 100 |
| 0x00502b80 | VizTransform::ApplyToFrame | 100 |
| 0x00502bf0 | VizTransform::ApplyInverse | 100 |
| 0x00502c40 | VizTransform::Apply | 100 |
| 0x00502c90 | VizSource::WouldOverflowVertices | 84 |
| 0x00502cc0 | VizSource::WouldOverflowTriangles | 100 |

0x00502a10 is the shared one-store setter (`VizSource::SetBuffer`), already
claimed as `SetControllerSelectionProgressValue`; the draft inlines it.
The generators are behaviourally checked against the disassembly; the
remaining differences are register/stack allocation and retail's temporary
vector copies. Static initialisers 0x005027a0-0x005028a0 (build the five
shapes at start-up) are written as dynamic initialisers of `g_viz*Built`;
0x004e83e0-0x004e8690 (defaults) as `VizStateInitializer`.

Callers (guards removed):

| Address | Name | Match |
| --- | --- | --- |
| 0x004bc860 | CheckPointSupervisor::DrawDebug (checkpoints.cpp) | 49 |
| 0x004b50f0 | kill sphere slot +0x18 (inside 0x004b4f20) | not measured |
| 0x004b5150 | kill box slot +0x10, development part (inside 0x004b4f20) | not measured |
| 0x004b5330 | kill box slot +0x18 (inside 0x004b4f20) | not measured |
| 0x004b4f20 | kill box corner table initialiser (`KillBoxCornersInitializer`) | not measured |

Behaviour fix on the way: in development mode retail's kill box setup
(0x004b5150) leaves the box out of the KillSphereSupervisor (it only builds
the debug mesh and clears flag 4); the old draft registered it anyway
(unreachable before, since the guard stopped the game).

## What each shape shows (for modders and testers)

Colours are given as the code writes them (red, green, blue, alpha; PS2
style, where 0x80 is full intensity/opacity); `WriteVertices` swaps red and
blue for Direct3D.

- **Checkpoint links** (`cCheckPointSupervisor`, only while
  `g_checkPointDebugDraw` (0x0067a068) is non-zero, which nothing in retail
  sets, and in development mode): for every gate, a yellow (255, 255, 0,
  255) rod of radius 0.2 from the gate's position to each of its up to four
  following gates (`m_next`), both ends raised by 3 units. Links shorter
  than 0.1 are skipped. Shows the route order and branches.
- **Kill spheres** (`cKillSphere`, development mode, objects not flagged
  development-only): a sphere at the kill zone's position with its radius,
  light blue (0x80, 0xc8, 0xff, 0x80), not transparent.
- **Kill boxes** (`cKillBox`): the box itself (8 corners, 12 triangles) in
  world space, same colour. The corners are computed once at setup from the
  box's position and size into a 0x60-byte heap block ("KillBox Vis Mesh
  vertices") freed when the box is removed. Note: in development mode kill
  boxes are not registered with the supervisor, so they do not reset cars.
- Unused by retail callers: the cone and arrow shapes (arrow = box shaft to
  0.8 plus cone head, along +y) are built but nothing draws them.

Unit shapes (built at start-up, scaled per call): cube -1..1 (8 vertices,
36 indices), cylinder radius 1 from y 0 to 1 (34 vertices, 192 indices),
sphere radius 1 as 9 rings of 16 (144 vertices, 768 of at most 3072
indices), cone radius 1, apex at y 1 (10 vertices, 48 indices), arrow (18
vertices, 84 indices). Each generator reports a fatal error ("Wrong Number
Of Vertices.", "Too Many Indices in VizSphere.", ...) if its table
overflows.

Buffer limits: whatever the shared model's vertex and index buffers hold.
When a shape does not fit, the application's diagnostic slot (+0x88) gets
"visualisation vertex buffer full" or "visualisation triangle buffer full"
and the shape is skipped for that frame.

No files are read.

## How to test

1. `/race 0 /track 1 /showkillzones /showcheckpoints` (or `/editorview`):
   yellow rods should link the checkpoints along the route, 3 units above
   the gates, and every kill zone should show as a half see-through light
   blue sphere or box. The race should otherwise play normally (kill zones
   still reset the car, lap counter works).
2. With `/devmode` on a terrain of your own: kill zones as above (drawn by
   retail's update slots now that the model exists).
3. Things to look for: the shapes in the wrong place (world transform),
   black or white shapes instead of yellow/blue (vertex colour or lighting
   state), shapes hidden behind or drawn over everything (depth state),
   "visualisation ... buffer full" in the diagnostics. Read
   `%TEMP%\lr2-editorview.log` (modding-tools.md) when nothing shows.

## Left

- **Run it in the game** (the fork's model creation and drawing above is
  untested). Open questions: the vertex colours with lighting off, depth
  and blend state after the lookup-table flush, a device reset (the
  buffers are ordinary renderer buffers, restored like the shooting stars').
- The model is never released (it lives as long as the renderer).
- Static initialisers left out (never read): 0x004e83c0 and 0x004e8e90
  (2*pi), 0x004e8500/0x004e8530 (application slots +0x5c/+0x60 into
  0x006843e8/0x006844a8), 0x00502d00 (2*pi).
- Match polish: the generators (38-69%), VizIsViewerInsideCylinder (61%),
  WriteTriangles (64%), DrawDebug (49%; retail builds temporary vector
  copies and calls the position getters without `xor edx, edx`).
