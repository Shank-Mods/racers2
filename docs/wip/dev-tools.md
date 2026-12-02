# Developer tools (roadmap step 2)

Branch `worktree-agent-aec7ba451edc85ecc` (from `work/thiscall-windows` at
50dd04e, with work/thiscall-windows merged again at 2257e60). User-facing
description: `docs/modding-tools.md`. Per-tool notes (formats, function
tables, open points):

- `docs/wip/dev-tools-terrain.md`: terrain from a height map
- `docs/wip/dev-tools-occlusion.md`: occlusion generation
- `docs/wip/dev-tools-viz.md`: debug visualisation
- `docs/wip/dev-tools-editor-models.md`: AI quad and spline editor models

## Done

All untouched code of the five tools is drafted (STUB markers; no FUNCTION
markers added) and every development-only guard is gone: 0x004c84c0,
0x004f6eb0 (terrain), 0x004d4a50 (occlusion), 0x004bc860, 0x004b50f0,
0x004b5150, 0x004b5330 (viz callers), 0x004d0c80, 0x004d0ee0 (splines).

| Area | Functions | Notes |
| --- | --- | --- |
| Shared | 0x004b5f10 `SourceVertexLayout::Initialize` (100%) | `render/buffers/sourcevertexlayout.h`; `SourceVertexBuffer` (the inlined cSourceVertexBuffer) in `sourcevertexbuffer.h` is shared by the editor models and occlusion |
| Terrain | 20 functions, 0x004c9260-0x004cbf30, 0x004f5c40/0x004f5cc0, 0x004f6df0/0x004f6eb0 | 28-100%; new `include/scene/terrain/terrainobject.h`, `src/scene/terrain/terraineditor.cpp` |
| Occlusion | 0x004ca880, 0x004d4a50-0x004d5720 | 24-100%; fork option `/generateocclusion` in terrainocclusion.cpp |
| Viz | 0x004e86b0-0x004e8d60, 0x00501e70-0x00502cc0, DrawDebug 0x004bc860, kill-zone slots | many at 100%; new `src/render/debug/visualisation*.cpp`; 0x004e8830 renamed `VizFinishFrame` |
| Editor models | 0x004b57f0-0x004b5fd0, 0x004d18c0-0x004d2670, SplineObject ctor/dtor | 33-100% |
| Profiler | 0x004e74c0 `TimeBarProfiler::TimeBarProfiler` (32%), Begin/EndProfileRange (30%/32%) | fork option `/profiler` read in GetProfilerConfiguration (94% -> 70%) |
| `/devmode` | controllerstartupscene.cpp | swaps the application's dispatch table for a copy whose slot +0x14 is `ApplicationTruePolicy` |
| Viz model, `/editorview`, `/showkillzones`, `/showcheckpoints` | new fork unit `src/render/debug/editorview.cpp` (branch `worktree-agent-a0a3c91427490b311`) | creates and draws `g_vizModel`; editor models and debug shapes on retail tracks without development mode; untextured editor models when AI.tga/Arrow.tga are missing. Details in dev-tools-viz.md |

Full build + compare.py exit 0. Exact matches 1138 -> 1161 before merging
work/thiscall-windows again; 1218 after it (no previously exact function
dropped). The viz/editor-view work kept 1218 functions at 100% (1150 exact
FUNCTION claims); hooked drafts: LoadSplineArrowMaterial 92 -> 78,
AIQuad::MakeModel 55 -> 53, RemoveAIQuad 69 -> 72, DrawDebug 49 -> 51.

## Left

- Nothing has been run in the game. First tests:
  - `/profiler` on any race: the time bars should appear.
  - Terrain: a terrain directory with loose inputs and no `TerrData.tdf`
    (without `/devmode`); compare the written `TerrData.tdf` with a shipped
    one (export a shipped terrain's heights to a HeightMap.tga first).
  - `/generateocclusion` on that terrain, then check pop-in.
  - `/race 0 /track 1 /editorview` (first test 2026-12-02: only the spline
    ribbons showed; fixed statically, see dev-tools-viz.md, retest and read
    `%TEMP%\lr2-editorview.log`): white AI quads over the road, arrow
    ribbons along the splines, light blue kill zones, yellow checkpoint
    links; the race otherwise normal. Then the same with the editor-only
    textures supplied (textured quads/arrows).
  - `/devmode` on a track of your own: kill zones drawn by retail's code.
- `/devmode` still makes shipped tracks unusable (terrain rebuild, no
  wheels, no lap timers); `/editorview` is the retail-track view.
- Static initialisers left for roadmap step 4: 0x004f5d50, 0x004f6de0,
  0x004f6f60, 0x004d0b50, 0x004d0be0, 0x004d2ca0, 0x004e83c0, 0x004e8e90,
  0x00502d00, 0x004e8500, 0x004e8530. 0x004f71e0 is the water sheet's
  destructor (other subsystem).
- Matching polish of the low-scoring drafts.
