# Roadmap

Agreed order of work (2026-12-02), once every player-facing feature had code.
The end goal is a playable, portable and moddable source port; matching the
original byte for byte is a background goal.

## 1. Now: make everything that is drafted actually work

Test and fix in game until the whole game plays: Adventure mode end to end,
the 10 bonus games, the 4 boss races, battle mode, fireworks, the credits roll,
the new audio code (music, stereo panning, 3D sound) and saving a car from the
brick builder.

## 2. Next: the developer tools (for modding)

About 27 KB of untouched code that only runs in the developers' mode, but that
would let modders build tracks the way the original team did:

| Tool | Retail code | Why it helps modders |
| --- | --- | --- |
| Terrain from a height map | `Terrain2::CreateGridInfo`, `CreateMipLevels`, `CreateMipEdges`, `ApplyOffsetHeights`, `GetTerrainHoles`, the `TerrData.tdf` writer, `eInitEditorData` (`0x004c9260`-`0x004cc300`, `0x004f6de0`-`0x004f71f0`, `0x004f5c40`) | New ground from a painted greyscale image instead of hand-made data files |
| Occlusion generation | `OcclusionDeterminer::CreateStaticInformation` (`0x004d4a50`-`0x004d5be0`) | New or edited tracks draw efficiently without pop-in |
| Debug visualisation | `vizAddMesh`, `VizCube/Cone/Sphere/Arrow/CylinderGeneric`, checkpoint arrows `0x004bc860` | Shows checkpoints, kill zones and other invisible objects |
| Editor models | `AIQuad::MakeModel`, `Spline::MakeModel`, control-point diamonds (`0x004b57e0`-`0x004b5ff0`, `0x004d0b50`-`0x004d2cb0`) | Shows AI routes and splines while editing |
| Profiler | `0x004e74c0` | Performance tuning on slower targets (e.g. Wii) |

Data side (started 2026-12-05): `tools/modding/` extracts and repacks the
archive (byte for byte when unchanged) and converts strings, cars, textures
and models; portable builds read loose override files with `/moddir`. User
guide `docs/modding.md`, status `docs/wip/modding.md`.

## 3. Then: the cut network mode (a port feature)

LAN/online play exists in the code (menus text, lobby, chat, DirectPlay 8
layer, senders for every message) but was cut from the PC release: DirectPlay
is never initialised, the menu entry needs a state nothing sets, and the
message receiver is missing. Re-enabling it means drafting 11 small guards,
writing the receive handler and the host state flow as new code, and swapping
DirectPlay through the 34-slot service table. Lock-step play also needs fully
deterministic simulation. Details: `docs/wip/network.md`.

Status 2026-12-02: guards drafted, receiver and host states written as fork
code behind `/network` (plus `/allowmultiple` for one-PC tests); not yet run.
Status 2026-12-05: a two-player network race runs between two copies of the
portable build on one PC, over a UDP stand-in for DirectPlay (stage 10
started early); four draft bugs fixed on the way. DirectPlay itself is not
installed on the test PC. Write-up, verdict and transport design:
`docs/network-mode.md`.

## Alongside: the platform layer (port groundwork)

Started 2026-12-03, in parallel with the above: an operating-system layer
used only by portable builds, so the matching Windows build is unchanged.
Stage 1 (clock, threads, files, user folders) is done; next the window and
app, input, audio, then the renderer (SDL2 + OpenGL for desktop, GX/AX/WPAD
for the Wii). Design and stages: `docs/platform-layer.md`.
Movies (stage 6): DirectShow stays on Windows; elsewhere a portable player
over pl_mpeg, whose single header still needs the user's approval to
download (`docs/movie-port.md`).

## 4. Last: static initialisers (matching only)

About 450 tiny functions (13 KB) that store one constant at start-up. The
rebuild's own static initialisation already produces the values, so they only
matter for the byte-matching percentage.

## Never: the DirectShow base classes

`0x0049b940`-`0x004a21b0` (26 KB) is Microsoft's `STRMBASE.LIB`, which the
rebuild links as is. It is Windows-only, so a port replaces intro video
playback with a portable decoder instead of rewriting it.
