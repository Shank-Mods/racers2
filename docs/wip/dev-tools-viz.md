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
The drafted code therefore changes nothing in the game, with or without
`/devmode`, until something creates the model (see "Left").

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

1. Build; run with `/devmode` (fork option) on a track with kill zones.
2. Today nothing appears, because `g_vizModel` is NULL (as in retail). Check
   only that nothing crashes: kill sphere/box per-frame slots and
   `KillBox` setup/removal run in development mode now (they used to stop
   the game with "unfinished function" guards).
3. Once the model exists (below), kill zones should show as light blue
   spheres/boxes. Checkpoint links additionally need
   `g_checkPointDebugDraw` set to 1.

## Left

- **Creating and drawing the shared model (fork-only work, not in retail).**
  Needed for anything to appear. Suggested shape, following
  `WeaponPickupBandRenderer`'s packet setup (weaponsmanager.cpp): one
  `RendererDrawPacketView` with a vertex buffer of format 0xd (position,
  colour, one texture set) from `m_createVertexBuffer` and an index buffer
  from `m_createIndexBuffer` (a few thousand vertices/triangles), an
  untextured material from `AcquireAuxiliaryResource`, `m_prepareDrawPlan`;
  a `ModelResource` whose `m_groups[0].m_primitives` points at it, stored
  in `g_vizModel` when development mode is on. Draw it once per camera in
  the frame render (gamerenderorchestration.cpp) after the sorted list is
  flushed, with an identity world matrix (`m_setWorldMatrix`) and
  `m_drawRendererPacket`, before `VizFinishFrame` empties it. Untested
  questions: whether the material/lighting keeps the vertex colours, and
  depth/transparency state. Not done here because it cannot be checked
  without running the game.
- A way to set `g_checkPointDebugDraw` (e.g. a fork command-line option).
- Static initialisers left out (never read): 0x004e83c0 and 0x004e8e90
  (2*pi), 0x004e8500/0x004e8530 (application slots +0x5c/+0x60 into
  0x006843e8/0x006844a8), 0x00502d00 (2*pi).
- Match polish: the generators (38-69%), VizIsViewerInsideCylinder (61%),
  WriteTriangles (64%), DrawDebug (49%; retail builds temporary vector
  copies and calls the position getters without `xor edx, edx`).
