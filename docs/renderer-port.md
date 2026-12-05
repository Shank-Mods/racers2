# The renderer port: Direct3D 8 inventory and the render device interface

Written 2026-12-03 (platform layer stage 5, part 1). Stage overview:
`docs/platform-layer.md`; status: `docs/wip/platform-layer.md` ("Stage 5").
Related: `docs/graphics-settings.md` (what the options switch),
`docs/wip/high-refresh.md`, `docs/data-formats.md` (byte order of vertex
colours and texels, in the byte-order branch).

The renderer is the largest piece of the port: about 290 Direct3D 8 call
sites in 41 files under `render/`, plus 5 outside it (lights in
`scene/lighting/gamelight.cpp` and `secondarymanagerlifecycle.cpp`), the
movie player (`video/`, 22, stage 6) and the fork's test hooks (9). This
page lists what the game actually asks of Direct3D, describes the seam that
is now in place (`platform/host/hostrender.h` with a Direct3D 8 backend)
and designs the OpenGL 2.1 / GLES 2 backend (part 2) and the Wii GX
backend.

## 1. Inventory

Two sources: the source (a scanner over `LEGO Racers 2/src`, call sites per
method and file) and a **trace of real runs**: the Direct3D 8 backend
records every distinct state value, vertex format, texture and buffer kind
and the texture-stage combination of each draw when `LR2_RENDER_TRACE` is
set (or a file `lr2-render-trace.txt` exists in the game's TEMP folder,
which the test runners isolate per run; `--isolate`). The numbers below are
from six traced runs on this PC (GeForce-class hardware T&L card, the
game's default settings: detail and image quality from the start-up
benchmark, compression 3, windowed 640 x 480 32-bit): `/race 0..4
/autodrive` for 60-70 s each and the `menu-arcade.keys` menu walk, 9.0
million draw calls. Settings that were not exercised (detail below 10, no
hardware T&L, the NVIDIA single-pass path, 16-bit, fog) are listed from the
source.

### 1.1 Call sites by area

| Area | Files | Calls | What |
| --- | --- | ---: | --- |
| Adapter and device | `core/renderer.cpp`, `core/rendererinitialize.cpp`, `device/rendererdevice.cpp`, `device/rendererhardware.cpp`, `resources/renderertextureformats.cpp`, `video/movietextureformat.cpp` | 25 | `Direct3DCreate8`, adapter count / identifier / modes / display mode, `GetDeviceCaps`, `CheckDeviceFormat` (depth formats, 13 texture formats), `CheckDeviceMultiSampleType`, `CreateDevice` (3 tries), `GetAvailableTextureMem` |
| Lost device and reset | `device/rendererframecontrol.cpp`, `device/rendererdevicepolicy.cpp`, `device/rendererdeviceresources.cpp` | 24 | `TestCooperativeLevel` (BeginScene and the two mode-change paths), `Reset`, then the game re-creates its default-pool buffers and textures (`ReleaseDeviceResources` / `RestoreDeviceResources`, `CreateVertexBuffers`, `ReapplyLights`, `InitializeDefaultRenderStates`) |
| Frame | `device/rendererframecontrol.cpp`, `transforms/renderertransformqueries.cpp`, `device/rendererpresentation.cpp` | 6 | `BeginScene`, `EndScene`, `Clear` (target + z + stencil, black, z 1.0), `Present(NULL...)` |
| Transforms and viewport | `device/rendererframe.cpp`, `device/rendererframeops.cpp`, `transforms/renderertexturetransform.cpp`, `pipeline/renderertexturestate.cpp`, `core/renderercommands.cpp` | 13 | `SetTransform` WORLD (3.8 million times in the trace: once per object), VIEW, PROJECTION, TEXTURE0/1; `SetViewport` |
| Lights and material | `device/rendererframe*.cpp`, `pipeline/rendererlightrecords.cpp`, `scene/lighting/gamelight.cpp`, `secondarymanagerlifecycle.cpp`, `draw/*`, `terrain/rendererterrain.cpp`, `pipeline/rendererstagebuilders.cpp` | 18 | `SetLight` (32 records, at most 8 device slots), `LightEnable` (slot 31 toggled at start-up), `SetMaterial` |
| State cache | `resources/renderercache.cpp`, inline `ApplyCachedRenderState` / `ApplyCachedTextureStageState` (`renderer.h`) and 12 direct `SetRenderState` calls | ~15 | everything goes through two caches (`m_cachedRenderStates[0xac]`, `m_cachedTextureStageStates[256]` = stage << 5 \| state) and `m_cachedTextureHandles[8]` (reset to `0x12345678` after each Present) |
| Stage plans | `pipeline/rendererstageapply.cpp`, `rendererstagebuilders.cpp`, `renderertexturestate.cpp`, `rendererquadpacket.cpp`, `terrain` | 20 | `SetTexture`, `ValidateDevice` (two tries per plan), plus the cache |
| Buffers | `buffers/rendererbufferobjects.cpp`, `rendererbufferdispatch.cpp`, `rendererbufferfactory.cpp`, `device/rendererdeviceresources.cpp`, `pipeline/rendererstate.cpp`, `terrain` | 45 | `CreateVertexBuffer` / `CreateIndexBuffer`, `Lock` / `Unlock`, `Release` |
| Draws | `draw/rendererdrawpackets.cpp`, `rendererimmediate.cpp`, `rendererquaddraw.cpp`, `rendererquadpacket.cpp`, `core/renderercommands.cpp`, `pipeline/*`, `terrain` | 45 | `SetVertexShader` (an FVF code), `SetStreamSource`, `SetIndices`, `DrawIndexedPrimitive`, `DrawPrimitiveUP`, `ProcessVertices` (terrain, software T&L only) |
| Textures | `resources/renderertextureupload.cpp`, `renderertexturemaintenance.cpp`, `renderertextureloading.cpp`, `renderertexturefactory.cpp`, `renderertexturecallbacks.cpp` | 60 | `CreateTexture`, `CreateCubeTexture`, `GetSurfaceLevel`, `GetCubeMapSurface`, `LockRect`/`UnlockRect` (surfaces), `GetDesc`, `AddDirtyRect`, `UpdateTexture`, `D3DXLoadSurfaceFromSurface` (format conversion) |
| Render to texture | `core/renderercommands.cpp` (`SetTextureRenderTarget`) | 7 | `GetDepthStencilSurface`, `GetRenderTarget`, `SetRenderTarget`, `SetViewport` (not reached in the traced runs) |
| Captures | `capture/screenshotcapture.cpp` (F10), the test hooks | 6 + 9 | `CreateImageSurface` + `GetFrontBuffer` (F10 screenshots); hooks: `GetBackBuffer` + `CreateImageSurface` + `CopyRects` + `LockRect` |
| Movies (stage 6) | `video/moviefilter.cpp` | 22 | its own textures, back-buffer description, `BeginScene`/quad/`EndScene` |

No vertex or pixel shaders, state blocks, palettes, clip planes, volume
textures, N-patches, point sprites or gamma ramps are used.

### 1.2 Device creation, modes, present

- `Direct3DCreate8(D3D_SDK_VERSION)`, every adapter's caps and identifier
  (up to 10), `D3DDEVTYPE_HAL` only.
- Behaviour flags: `HARDWARE_VERTEXPROCESSING` (0x40) when the caps have
  `HWTRANSFORMANDLIGHT` and the option is on, plus `PUREDEVICE` (0x10)
  when offered; else `SOFTWARE_VERTEXPROCESSING` (0x20); `MULTITHREADED`
  (4) in development mode. Traced: 0x50.
- Present parameters: `SWAPEFFECT_DISCARD`, auto depth-stencil (the first
  of D24S8, D24X4S4, D32, D24X8, D16, D15S1 the adapter takes; D24S8 sets
  `m_foundPreferredDepthFormat`, which enables stencil shadows and stencil
  clears). Windowed: the client size, back-buffer format = desktop, 1 back
  buffer, `FullScreen_PresentationInterval` 0 (Direct3D 8 presents windowed
  immediately: no vsync). Fullscreen: the chosen mode and refresh,
  `INTERVAL_ONE` with VSync (the default) else `IMMEDIATE`, 2 back buffers
  with triple buffering, 2-4x MSAA with anti-aliasing; on failure 640 x
  480 x 16.
- Lost device: `TestCooperativeLevel` before each frame; `DEVICELOST`
  skips the frame, `DEVICENOTRESET` releases the default-pool resources,
  `Reset`s with the same parameters and rebuilds them. Display mode changes
  (Options) go through the same release/reset/restore.
- `Clear` (traced: always `TARGET|ZBUFFER|STENCIL`, 0xff000000, 1.0, 0;
  the colour comes from the material ambient); `ClearBuffers` flag 8
  clears with a full-screen quad instead.
- `Present(NULL, NULL, NULL, NULL)`; the fork's hooks capture the back
  buffer just before it (`ForkTestHooksBeforePresent`).

### 1.3 Render states (traced values)

| State | Values used |
| --- | --- |
| `ZENABLE`, `ZWRITEENABLE`, `ZFUNC` | 0/1, 0/1, `LESSEQUAL` (4) or `ALWAYS` (8) |
| `ZBIAS` | 0, 2 (decals) |
| `ALPHABLENDENABLE`, `SRCBLEND`, `DESTBLEND` | pairs used: ONE/ONE (additive), SRCALPHA/INVSRCALPHA, ONE/INVSRCCOLOR, ZERO/INVSRCALPHA, ZERO/INVSRCCOLOR, ZERO/ONE (stencil volumes: colour writes off) |
| `ALPHATESTENABLE`, `ALPHAFUNC`, `ALPHAREF` | 0/1, `GREATER` (5), 0x7f |
| `CULLMODE` | NONE, CW, CCW (`m_clockwiseCulling` picks which of CW/CCW is "normal") |
| `FILLMODE`, `SHADEMODE` | SOLID (WIREFRAME with `/wireframe`), GOURAUD |
| `LIGHTING`, `AMBIENT`, `COLORVERTEX`, `LOCALVIEWER`, `NORMALIZENORMALS` | 0/1, about 10 grey/black/white values, 0/1, 1, 0 |
| material sources | `DIFFUSE`, `AMBIENT`, `EMISSIVE` = MATERIAL (0) or COLOR1 (1); `SPECULAR` = MATERIAL |
| `SPECULARENABLE` | 0/1 |
| `TEXTUREFACTOR` | 0xffffffff, 0x00ffffff, and alpha 0x80, 0x99, 0xbf, 0xcc with white (reflection strength) |
| `STENCILENABLE`, `STENCILFUNC`, `STENCILREF`, `STENCILPASS`, `STENCILFAIL`, `STENCILZFAIL`, masks | 0/1; `LESSEQUAL`/`ALWAYS`; 0/1; `KEEP`, `REPLACE`, `INCR`, `DECR` (wrapping); `KEEP`; `KEEP`; all ones |
| `FOGENABLE`, `FOGTABLEMODE`, `FOGVERTEXMODE`, `FOGCOLOR`, `FOGSTART`/`END`, `RANGEFOGENABLE` | fog stays **off** in every traced run (the game's `SetFogEnabled`/`SetFogRange` exist; `LINEAR` table fog is set up at start-up) |
| `DITHERENABLE`, `EDGEANTIALIAS`, `LASTPIXEL`, `CLIPPING`, `CLIPPLANEENABLE`, `VERTEXBLEND`, `MULTISAMPLEANTIALIAS` | fixed (0, 0, 0, 1, 0, 0, 1); `CLIPPING` 0 for some pre-clipped draws; `DITHERENABLE` = the dialog option in 16-bit |
| 0x1f | set to 1 and back to 0 once at start-up (not a Direct3D 8 state: ignored) |

### 1.4 Texture stages

Stage states are only ever set through the cache, from the stage plans
(`pipeline/rendererstage*.cpp`: each plan is a list of `{kind, state,
value, stage}` descriptors, kind 1 a stage state and 0 a render state) and
`RestoreTextureStageDefaults`. Traced:

| Stage state | Values |
| --- | --- |
| `COLOROP` | stage 0 `MODULATE`; stage 1 `BLENDCURRENTALPHA` or `DISABLE`; stages 2-7 `DISABLE` |
| `COLORARG1` / `COLORARG2` | `TEXTURE` / `DIFFUSE` (stage 0) or `CURRENT` |
| `ALPHAOP` | `MODULATE`, `SELECTARG2`, `DISABLE` |
| `ALPHAARG2` | `DIFFUSE`, `CURRENT`, `TFACTOR` (stage 1 of the reflection) |
| `TEXCOORDINDEX` | 0, 1, `CAMERASPACEREFLECTIONVECTOR` \| 0 or 1 |
| `TEXTURETRANSFORMFLAGS` | `DISABLE`, `COUNT2`, `COUNT3` (cube reflections) |
| `ADDRESSU/V/W` | `WRAP` or `CLAMP` (per texture flags) |
| `MAG/MIN/MIPFILTER` | `LINEAR` (POINT available), mip `LINEAR` or `POINT`; no anisotropy |
| `MIPMAPLODBIAS`, `MAXMIPLEVEL`, `BORDERCOLOR` | 0 |

The **stage combinations actually drawn** (per draw: the enabled stages'
operations, arguments, coordinate source and bound texture kind) are only
ten in all six runs:

| Combination | Share of draws |
| --- | ---: |
| `MODULATE(TEXTURE, DIFFUSE)` colour and alpha, 2D texture, set 0 (1-stage) | ~99% |
| the same with coordinate set 1, or with a texture transform (COUNT2) | <1% |
| `MODULATE` with a cube texture and `CAMERASPACEREFLECTIONVECTOR` + COUNT3 (the sky/environment) | <1% |
| 2 stages: stage 0 `MODULATE` colour, `SELECTARG2` alpha; stage 1 `BLENDCURRENTALPHA(TEXTURE, CURRENT)` colour, `SELECTARG2(.., TFACTOR)` alpha, cube texture, reflection vector, COUNT3 (shiny car paint: profile 0x201/0x205 family) | <1% |

So a generated-shader backend needs only a handful of fragment programs in
practice, but it must implement the whole set the plans can produce. From
the plan tables (`rendererstageprofilebuilder.cpp`,
`rendererstagedefaultbuilder.cpp`, `renderertexturemanager.cpp`) the
operations reachable are `DISABLE`, `SELECTARG1/2`, `MODULATE`,
`MODULATE2X`, `ADD`, `BLENDCURRENTALPHA`, `BLENDTEXTUREALPHA`,
`MODULATEALPHA_ADDCOLOR` (profile 0x205's stage 1), `DOTPRODUCT3` (bump
maps, when the caps have it), with arguments `TEXTURE`, `DIFFUSE`,
`CURRENT`, `TFACTOR`, `SPECULAR` and the complement/alpha-replicate
modifiers; profiles 0x201/0x205/0x241 add a stage-1 cube reflection
(`TEXTURETRANSFORMFLAGS` 2 or 3, depending on cube support) and
alpha-blend render states. Up to 4 stages (`MaxTextureBlendStages`
permitting); `ValidateDevice` decides between a single-pass plan and a
fallback.

### 1.5 Vertex formats (FVF)

| FVF | Layout (bytes) | Used for |
| --- | --- | --- |
| 0x002 `XYZ` | 12 | stencil shadow volumes |
| 0x102 `XYZ|TEX1` | 20 | sky / unlit geometry |
| 0x112 `XYZ|NORMAL|TEX1` | 32 | most models (lit) |
| 0x142 `XYZ|DIFFUSE|TEX1` | 24 | particles, effects, unlit coloured quads (`DrawPrimitiveUP` strips) |
| 0x152 `XYZ|NORMAL|DIFFUSE|TEX1` | 36 | terrain, vertex-coloured models |
| 0x212 `XYZ|NORMAL|TEX2` | 40 | two-coordinate models (lightmap/detail) |
| 0x1c4 `XYZRHW|DIFFUSE|SPECULAR|TEX1` | 32 | 2D: HUD, menus, sprites, text; the specular stream; the stencil overlay |
| 0x144 `XYZRHW|DIFFUSE|TEX1` | 28 | terrain after `ProcessVertices` (software T&L only) |

Colours are `D3DCOLOR` (`0xAARRGGBB` as a 32-bit number); positions and
normals floats; texture coordinates float pairs (three for the reflection
transform's output only). Strides as the FVF.

### 1.6 Buffers and draws

- Vertex buffers: `DEFAULT` pool; 256 KB pools (`Large VBs` option)
  sub-allocated by the game (`RendererVertexStorage`), usage `WRITEONLY`
  (0x8) or `WRITEONLY|DYNAMIC` (0x208); a 64 KB dynamic 0x1c4 stream, a 325
  KB 0x152 terrain stream. Locks: whole static buffers with flags 0;
  dynamic ones with `DISCARD` (0x2000), `NOSYSLOCK` (0x800) or both.
  No `NOOVERWRITE`.
- Index buffers: `INDEX16` only, `WRITEONLY`, `DEFAULT`, 6 bytes to 37 KB,
  locked whole with flags 0.
- Draws: `DrawIndexedPrimitive` triangle lists and strips (stream 0, base
  vertex through `SetIndices`), `DrawPrimitiveUP` triangle strips (0x142,
  0x1c4: about 1 million of the 9 million draws); `LINELIST` for the debug
  lines (`/editorview`, visualisation), `TRIANGLELIST` UP for lit debug
  triangles. No `DrawPrimitive` without indices from a buffer.
- `ProcessVertices` (terrain with software vertex processing only: 0x152
  into the 0x144 buffer).

### 1.7 Textures

- 2D textures from 4 x 4 to 256 x 256 (1024 x 512 for one menu picture;
  `MaxTextureWidth` caps at 1024), power of two, full or partial mip
  chains; cube textures 32 and 256 (sky box and reflection).
- Creation is in two copies: a `SYSTEMMEM` "primary" texture the game
  locks and writes (mip by mip, its own box filter), and a `DEFAULT` copy
  filled with `UpdateTexture` (`AddDirtyRect(NULL)` first). Lost devices
  only lose the second.
- Formats: the game asks `CheckDeviceFormat` for R8G8B8, A8R8G8B8,
  X8R8G8B8, R5G6B5, X1R5G5B5, A1R5G5B5, A4R4G4B4, X4R4G4B4, DXT1-5, and
  picks per texture kind (`SelectTextureFormat`: opaque/alpha, 16/32-bit,
  compressed). Traced at compression 3: A8R8G8B8 everywhere, and DXT3 for
  the "recommend compression" textures: the game writes A8R8G8B8 and
  converts with `D3DXLoadSurfaceFromSurface` (box filter) into a DXT3
  texture. Bump maps (DOT3) use their own format when `SupportsDotProduct3`.
- Locks: `LockRect` on surfaces (level surfaces and cube faces), whole
  surface, flags 0 (`READONLY` for captures); the game writes rows with
  the locked pitch.
- Render targets: `SetTextureRenderTarget` makes a texture's level 0 the
  target with the existing depth buffer (not reached in the traced runs).

### 1.8 Transforms, lights, materials, fog

- `SetTransform(WORLD)` per object, `VIEW`, `PROJECTION`
  (`SetProjection`: horizontal FOV, aspect from `m_heightToWidthRatio`,
  near/far), `TEXTURE0/1` (reflection: the inverse view rotation scaled
  0.5 or 0.25, `renderertexturetransform.cpp`).
- Lights: directional (most), point and spot with `Range` > 0,
  attenuation (1, 0, 0) or as loaded; 32 game records mapped onto device
  slots 0-7 per object (`SelectLights`), `LightEnable` per draw group.
- One material at a time (`m_material`), with colour-vertex sources for
  vertex-coloured models.
- Fog: linear table fog (start/end in view depth, colour) when a level
  turns it on; none of the traced levels did.

### 1.9 Stencil shadow volumes (detail 10, image quality >= 9, D24S8)

`DrawStencilVolumes`: z-pass volumes without caps, FVF 0x002, colour writes
off (`ZERO/ONE` blending), z-write off: front faces with `INCR`, then
culling flipped and back faces with `DECR` (both wrapping), then
`DrawStencilOverlay`: a full-screen 0x1c4 quad with `STENCILFUNC
LESSEQUAL`, `STENCILREF 1` and `ZERO/INVSRCALPHA` blending darkens where
the count is not zero. Below detail 10 (or without D24S8) the game draws
flat projected shadows with ordinary blending.

### 1.10 Caps the game reads

`DevCaps` (`HWTRANSFORMANDLIGHT` 0x10000, `PUREDEVICE` 0x100000,
`SEPARATETEXTUREMEMORIES` 0x4000), `TextureCaps` (cube maps, bit 11),
`TextureOpCaps` (`DOTPRODUCT3`), `TextureFilterCaps` (linear/point
min/mag), `MaxTextureWidth/Height`, `MaxTextureBlendStages`,
`MaxSimultaneousTextures`; `CheckDeviceFormat` for depth, texture and DXT
formats; the adapter identifier (the NVIDIA device list for the
single-pass option, `ConfigureNvidiaWorkaround`). So a backend steers the
game's choices through its caps: what it reports is what the game will
draw with.

## 2. The seam (done): `platform/host/hostrender.h`

Same shape as input (stage 3) and sound (stage 4): Direct3D 8's own subset
as **plain functions on opaque handles**, with Direct3D's records, numbers
and HRESULTs as the vocabulary (`hostrendertypes.h` = `<d3d8.h>` on
Windows; elsewhere the same records and constants, see 3.9). Handles: `HostRender`
(IDirect3D8), `HostRenderDevice`, `HostRenderBaseTexture` with
`HostRenderTexture` and `HostRenderCubeTexture` derived from it,
`HostRenderSurface`, `HostRenderVertexBuffer`, `HostRenderIndexBuffer`.
COM reference counting is kept (the game releases surfaces it got from
textures, and the device at shut-down).

**The facade.** Unlike input and audio, the renderer's 290 calls are all
written as COM method calls (`m_device->SetRenderState(...)`,
`surface->LockRect(...)`). Each handle class therefore also carries those
calls as non-virtual inline methods with Direct3D's names that forward to
the functions (`HostRenderDevice::SetRenderState` calls
`HostRenderDeviceSetRenderState(this, ...)`). The call sites do not change
at all: retail's call stays word for word in both builds; only the
types of the records and locals change, through handle names
(`render/core/rendererhandles.h`):

| Name | Matching build | Portable builds |
| --- | --- | --- |
| `RenderSystemHandle` | `IDirect3D8*` | `HostRender*` |
| `RenderDeviceHandle` | `IDirect3DDevice8*` | `HostRenderDevice*` |
| `RenderBaseTextureHandle`, `RenderTextureHandle`, `RenderCubeTextureHandle` | `IDirect3DBaseTexture8*`, `IDirect3DTexture8*`, `IDirect3DCubeTexture8*` | `HostRenderBaseTexture*`, ... |
| `RenderSurfaceHandle` | `IDirect3DSurface8*` | `HostRenderSurface*` |
| `RenderVertexBufferHandle`, `RenderIndexBufferHandle` | `IDirect3DVertexBuffer8*`, `IDirect3DIndexBuffer8*` | `HostRenderVertexBuffer*`, `HostRenderIndexBuffer*` |

The facade classes have no data and no virtual functions and are never
constructed; a missed call is a compile error (no method of that name).
Two calls are not methods and have `#if LR2_PLATFORM_LAYER` branches:
`Direct3DCreate8` -> `HostRenderCreate`, `D3DXLoadSurfaceFromSurface` ->
`HostRenderLoadSurfaceFromSurface`.

**The header trap.** In the matching build the handle names are macros,
not typedefs (as `audio/output/audiohandles.h`), and they live in
`util/directx8.h`, not in a header of their own: including even an empty
new header in `renderer.h` changed VC6's register choice in
`controllernpcportraits.obj` and `effectexplosions.obj`, two units that
only include it. The same macros written into a header every renderer unit
already includes leave all 567 objects identical (objcmp).
`rendererhandles.h` is included only by portable builds and `#undef`s the
macros before its typedefs.

**What stays on Direct3D in portable Windows builds.** The movie player
(`video/moviefilter.cpp`, retail's DirectShow renderer, kept on Windows by
the agreed rule) gets the real device through `HostRenderD3D8Device` (D3D8
backend only). Builds without DirectShow use the portable movie player
(`video/movieportable.cpp`, stage 6), which draws through this interface:
`CreateTexture` (system and default pool), `GetSurfaceLevel` + `LockRect`,
`UpdateTexture`, `GetBackBuffer` + `GetDesc`, `BeginScene`, FVF `0x1c4`
quads with `DrawPrimitiveUP`, `EndScene` (`docs/movie-port.md`). The fork's test hooks
(`core/debug/forktesthooks.cpp`, not edited) pass `m_device` to their own
`CaptureBackBuffer(IDirect3DDevice8*, ...)` in the file's unnamed
namespace; `rendererhandles.h` declares an overload for
`HostRenderDevice*` in the unnamed namespace (one per translation unit),
which hands that function the Direct3D device. When the hooks move off
Windows, their capture becomes a backend call (read back the frame:
`glReadPixels`, the GX EFB) and both go.

**The Direct3D 8 backend** (`src/platform/host/hostrenderd3d8.cpp`,
`LR2_HOST_RENDER_D3D8`, default on Windows without SDL): each function is
retail's call with retail's arguments; handles are the COM pointers. It
also holds the trace (section 1).

## 3. OpenGL 2.1 / OpenGL ES 2.0 backend (part 2)

One code path for desktop GL 2.1 (Linux, macOS compatibility profile,
Windows with SDL) and GLES 2.0 (Steam Deck's and handhelds' drivers, the
closest model to fixed-function hardware). The window and context come from
the SDL2 app backend (`hostappsdl.cpp` adds `SDL_WINDOW_OPENGL`,
`SDL_GL_CreateContext`, `SDL_GL_SwapWindow`). File:
`src/platform/host/hostrendergl.cpp` (+ `hostrendergltypes` for the
generated-shader cache), selected when `LR2_HOST_RENDER_D3D8` is 0. GL
function pointers through `SDL_GL_GetProcAddress` (GLES 2 core and GL 2.1
core only; extensions optional: S3TC, anisotropy).

### 3.1 Objects

| Direct3D 8 | GL backend |
| --- | --- |
| `HostRender` | the adapter list: one adapter ("OpenGL", the `GL_RENDERER` string), the desktop modes from SDL (`SDL_GetDisplayMode`), 16- and 32-bit variants of each |
| `GetDeviceCaps` | a fixed `D3DCAPS8` (below) |
| `CheckDeviceFormat` | the table in 3.5; depth: D24S8 yes (GL 2.1 and ES 2 with `OES_packed_depth_stencil`, else D16 only: no stencil shadows) |
| `CreateDevice`, `Reset` | the context exists already (SDL); `Reset` = resize/mode change, objects are never lost: `TestCooperativeLevel` always `D3D_OK` |
| `HostRenderDevice` | state: the render-state and stage-state arrays as Direct3D numbers, transforms, lights, material, viewport, bound textures/streams/indices; a "dirty" mask |
| vertex buffer | CPU memory (the game writes into it between Lock and Unlock) plus a GL buffer object, refreshed on Unlock (`glBufferSubData` of the locked range; whole and `DISCARD` locks: `glBufferData`) |
| index buffer | the same (`GL_UNSIGNED_SHORT`) |
| texture | CPU copies of each level for `SYSTEMMEM` ones; `DEFAULT` ones a GL texture; `UpdateTexture` uploads; `LockRect`/`UnlockRect` on a level surface of a `DEFAULT` texture uploads that level on unlock |
| surface | a level of a texture, a cube face, the back buffer, the depth buffer or a CPU image surface (`CreateImageSurface`) |
| `D3DXLoadSurfaceFromSurface` | CPU conversion between the formats in 3.5 (and DXT encode only if DXT is reported, see 3.5) |

### 3.2 Coordinates and matrices

- **Matrices:** Direct3D's `D3DMATRIX` is row-major for row vectors (`v M`);
  OpenGL reads a float[16] column-major for column vectors (`M v`). The
  same 16 floats uploaded unchanged (`glUniformMatrix4fv(..., GL_FALSE,
  m)`) are therefore already the right matrix: `M_gl v = (v M_d3d)^T`. No
  transposes, the game's own multiplications stay as they are.
- **Clip depth:** Direct3D clips z to 0..w, GL to -w..w. The vertex shader
  ends with `gl_Position.z = 2.0 * gl_Position.z - gl_Position.w`, so the
  depth buffer values are the same as Direct3D's (depth range 0..1).
- **Handedness** is in the game's matrices only (left-handed view): it needs
  nothing beyond the winding below.
- **Y and winding:** both APIs have y pointing up in clip space and
  normalised device coordinates, and both put NDC y = +1 at the top of the
  window, so the window shows the same picture without any flip; only the
  viewport's origin differs (Direct3D measures `Y` from the top, GL from the
  bottom: `y_gl = height - (Y + Height)`, also for scissors and
  `glReadPixels`, whose rows come bottom-up). Winding is judged on the
  same screen picture in both, so Direct3D's `CULL_CCW` (cull triangles that
  appear counter-clockwise) is GL's `glFrontFace(GL_CW)` +
  `glCullFace(GL_BACK)`, and `CULL_CW` the opposite. **Render targets**
  are where the conventions part: Direct3D's texture row 0 (v = 0) is the
  top of the picture, GL's texture row 0 (t = 0) is what the first uploaded
  row is, so uploaded textures sample identically, but a picture rendered
  into an FBO lands with its top at the highest t. Drawing into an FBO
  therefore negates clip y (`gl_Position.y = -gl_Position.y`) and swaps the
  front-face rule; then the rendered texture samples as Direct3D's.
- **Pre-transformed vertices (XYZRHW):** x, y in pixels, z 0..1, rhw =
  1/w. Vertex shader: `ndc = ((x + 0.5)/vpW * 2 - 1, 1 - (y + 0.5)/vpH * 2,
  z * 2 - 1)` relative to the viewport, then `gl_Position = vec4(ndc *
  w, w)` with `w = 1/rhw` (perspective-correct texturing, which the HUD
  does not need but the specular stream does). The +0.5 is Direct3D 8's
  pixel-centre convention (integer coordinates are centres; in GL they are
  corners); without it every HUD texel is sampled half a pixel off.
- Lighting and fixed-function texture coordinates are computed in view
  space (`WORLD * VIEW`), as Direct3D does.

### 3.3 Vertex formats

FVF -> attributes: a small table built from the FVF bits (offsets in the
order position, rhw, blend weights (unused), normal, point size (unused),
diffuse, specular, texture sets). `D3DCOLOR` attributes are 4
`GL_UNSIGNED_BYTE` normalised; in memory a `0xAARRGGBB` number is `BB GG RR
AA` on a little-endian host (the shader swizzles `.bgra`, or
`GL_BGRA`-sized attributes where `ARB_vertex_array_bgra` exists) and `AA RR
GG BB` on a big-endian one (`.gbar` swizzle). This follows the byte-order
convention (`docs/data-formats.md`): vertex colours are numeric colours
in host order after loading. One attribute layout per FVF, one VAO (GL 3)
or attribute set per draw (GL 2.1 / ES 2).

### 3.4 Fixed-function emulation: generated shaders

A program is generated per **key** and cached (hash map, typically a few
dozen programs; the trace's ten combinations show how few are used):

- vertex key: FVF class (XYZ / XYZRHW), has normal, has diffuse, has
  specular, number of texture sets; `LIGHTING`; per enabled light slot its
  type (directional/point/spot) up to 8; `COLORVERTEX` and the four
  material sources; `SPECULARENABLE` and `LOCALVIEWER`; per stage the
  coordinate source (`TEXCOORDINDEX` low bits and the generation mode:
  passthrough, camera-space normal, position, reflection vector) and
  `TEXTURETRANSFORMFLAGS` (disable / count 2 / count 3, projected); fog
  vertex mode (none: the game uses table fog).
- fragment key: per stage until the first `DISABLE`: colour and alpha
  operation and their two (three for `MULTIPLYADD`/`LERP`) arguments with
  modifiers, sampler kind (2D/cube/none); `ALPHATESTENABLE` + `ALPHAFUNC`
  (ES 2 has no alpha test: `discard` in the shader; GL 2.1 too, for one
  path); `FOGENABLE` + `FOGTABLEMODE` (linear/exp/exp2 on view depth from
  `gl_FragCoord.z`/w); `SPECULARENABLE` (add the specular colour after the
  stages, as Direct3D).
- uniforms (not in the key): matrices, light parameters (colour, position,
  direction, range, attenuation, spot cone), material, `AMBIENT`,
  `TEXTUREFACTOR`, fog colour/start/end, alpha reference, viewport size for
  XYZRHW.

The texture-stage operations map to GLSL one-liners (`MODULATE`: `a1 *
a2`; `MODULATE2X`: `2.0 * a1 * a2`; `ADD`: `a1 + a2`; `ADDSIGNED`: `a1 + a2
- 0.5`; `BLENDCURRENTALPHA`: `mix(a2, a1, current.a)`;
`BLENDTEXTUREALPHA`: `mix(a2, a1, tex.a)`; `MODULATEALPHA_ADDCOLOR`: `a1.rgb +
a1.a * a2.rgb`; `DOTPRODUCT3`: `vec4(clamp(4.0 * dot(a1.rgb - 0.5, a2.rgb
- 0.5), 0.0, 1.0))` replicated; ...), with `clamp` after each stage as the
hardware saturates. Arguments: `TEXTURE` the stage's sample, `DIFFUSE`
and `SPECULAR` the interpolated vertex colours (from lighting or the
vertex), `CURRENT` the previous stage's result (`DIFFUSE` for stage 0),
`TFACTOR` the uniform; `COMPLEMENT` (1 - x) and `ALPHAREPLICATE` (x.aaaa)
modifiers.

Lighting in the vertex shader follows Direct3D 8's equations exactly
(per-vertex, view space, `LOCALVIEWER` half vector, attenuation `1 / (a0 +
a1 d + a2 d^2)` within `Range`, spot falloff `((cos a - cos(phi/2)) /
(cos(theta/2) - cos(phi/2)))^falloff`, clamped colour sums, specular
separate). GLES 2 compilers unroll the fixed light loop per key.

States that stay GL state: blending (`glBlendFunc` with the factor table,
`glEnable(GL_BLEND)`), depth (`glDepthFunc`, `glDepthMask`, enable), culling
(3.2), `ZBIAS` (`glPolygonOffset(-1, -bias)`), stencil (`glStencilFunc`,
`glStencilOp` with `INCR`/`DECR` -> `GL_INCR_WRAP`/`GL_DECR_WRAP`,
`INCRSAT` -> `GL_INCR`, masks), colour write mask (Direct3D 8 has none: the
game uses `ZERO/ONE` blending; kept as blending), fill mode (`glPolygonMode`
on GL 2.1; ES 2 has no wireframe: `/wireframe` is ignored), shade mode
(GOURAUD only), dithering (`GL_DITHER` follows `DITHERENABLE`), multisample
(the context's samples).

Samplers: `ADDRESSU/V/W` -> `GL_REPEAT`/`GL_CLAMP_TO_EDGE` (`MIRROR` ->
`GL_MIRRORED_REPEAT`), MIN/MAG/MIP filters -> the GL min filter
combinations; set per texture object when the bound stage's states change
(GL 2.1/ES 2 keep sampler state in the texture; a small per-texture cache
of the last applied states avoids redundant calls). No anisotropy unless a
later option adds it (`EXT_texture_filter_anisotropic`).

Draws: `DrawIndexedPrimitive(type, minIndex, count, start, prims)` ->
`glDrawElements(mode, n, GL_UNSIGNED_SHORT, start*2)` with the stream's
attribute pointers offset by the `SetIndices` base vertex (GLES 2 has no
base-vertex draw: the attribute pointers carry it). `DrawPrimitiveUP` ->
client arrays (or a streaming buffer). Triangle lists and strips only (+
line lists for the debug views; `TRIANGLEFAN` -> `GL_TRIANGLE_FAN`).
Before each draw the backend binds the program for the current key
(recomputed only when a state in the key changed) and uploads changed
uniforms.

`ValidateDevice`: 1 pass for any combination the generator handles (all),
so the game always takes its single-pass plans. `ProcessVertices` is only
called with software vertex processing; the GL caps report hardware T&L,
so it is never reached (it would transform on the CPU).

### 3.5 Textures and formats

| Direct3D format | GL (desktop 2.1) | GLES 2 |
| --- | --- | --- |
| A8R8G8B8, X8R8G8B8 | `GL_BGRA` + `GL_UNSIGNED_INT_8_8_8_8_REV` (no conversion on little-endian) | converted to `RGBA` bytes on upload (`EXT_texture_format_BGRA8888` where present) |
| R5G6B5 | `GL_RGB` + `GL_UNSIGNED_SHORT_5_6_5` (same bit layout) | same |
| A1R5G5B5, X1R5G5B5 | `GL_BGRA` + `GL_UNSIGNED_SHORT_1_5_5_5_REV` | rotated to `RGBA` 5551 on upload (`(p << 1) \| (p >> 15)`) |
| A4R4G4B4, X4R4G4B4 | `GL_BGRA` + `GL_UNSIGNED_SHORT_4_4_4_4_REV` | rotated to `RGBA` 4444 on upload |
| R8G8B8 | reported unsupported (the game then takes X8R8G8B8) | same |
| DXT1-5 | with `EXT_texture_compression_s3tc`: `glCompressedTexImage2D`, blocks as they are; without: reported unsupported | reported unsupported unless the extension exists |
| bump formats (V8U8 ...) | reported unsupported first; DOT3 itself works (`DOTPRODUCT3` reported in `TextureOpCaps`) | same |

Since the game itself compresses (it writes A8R8G8B8 and asks D3DX to
convert to DXT3), reporting DXT as unsupported is the simplest first step:
`SelectTextureFormat` then keeps 32-bit (or 16-bit) textures and
`D3DXLoadSurfaceFromSurface` is never asked to encode. A DXT encoder (for
memory on small devices, and the Wii's CMPR = DXT1) can follow
(`stb_dxt`-style, in the conversion function).

Mip levels: the game provides every level it creates (its own filtering);
the backend uploads each level as written and sets `GL_TEXTURE_MAX_LEVEL`
to the level count - 1 (ES 2 requires complete chains for mip filtering:
a partial chain falls back to `GL_LINEAR` without mips). Sizes are powers
of two (ES 2 needs that for `GL_REPEAT` and mips anyway). Cube textures:
`GL_TEXTURE_CUBE_MAP`, faces in Direct3D's order (+X, -X, +Y, -Y, +Z, -Z,
the same as GL's). Both APIs follow the RenderMan face convention (s, t
from the top-left of each face), so the face images should go in
unchanged (no flip is involved: the lookup is by the view-space
reflection vector, which the shader computes as Direct3D does). The first
GL run should still check the sky box and a reflective car against
the Direct3D picture.

Texel byte order on big-endian hosts: the game writes 32-bit texels as
numbers or as bytes depending on the writer (`BitmapImage` conversions,
`CopyBitmapMipToLockedSurface`); the byte-order stage decides which, and the
backend's upload uses the matching type (`GL_UNSIGNED_INT_8_8_8_8_REV` reads
numbers in host order on every host).

### 3.6 Render to texture, captures, present, gamma

- `SetRenderTarget(level 0 of a texture, depth)` -> an FBO with that
  texture as colour attachment and a depth-stencil renderbuffer of its size
  (`GL_DEPTH24_STENCIL8`/`OES_packed_depth_stencil`); `SetRenderTarget(back
  buffer)` -> FBO 0. `GetRenderTarget`/`GetDepthStencilSurface` return the
  current surfaces with a reference.
- Captures: `GetFrontBuffer` (F10, into an A8R8G8B8 image surface) and the
  hooks' `GetBackBuffer` + `CopyRects` -> `glReadPixels(GL_RGBA,
  GL_UNSIGNED_BYTE)` of the back buffer (before the swap), rows flipped,
  converted to the surface's format. This is also the portable form of the
  test hooks' frame capture.
- `Present` -> `SDL_GL_SwapWindow`. VSync: `SDL_GL_SetSwapInterval(1)` in
  fullscreen with VSync on, 0 otherwise (as Direct3D 8: windowed never
  waits); `/hz` and the refresh choice through `SDL_SetWindowDisplayMode`.
- Modes and fullscreen: `SDL_WINDOW_FULLSCREEN` with the chosen mode
  (Direct3D 8 changes the display mode itself), desktop fullscreen as an
  option for the port. Anti-aliasing: `SDL_GL_MULTISAMPLESAMPLES` before
  the context (fullscreen 2x as the dialog option).
- Gamma: Direct3D 8 blends and lights in the framebuffer's (gamma) space;
  the GL backend must do the same: no sRGB framebuffer, no sRGB textures.
  The game sets no gamma ramp; a brightness option would be a final
  full-screen pass or `SDL_SetWindowBrightness`.
- Dithering in 16-bit modes: GL dithers by default when the framebuffer
  is 16-bit; nothing else to do.

### 3.7 Caps reported

A fixed `D3DCAPS8` modelled on the traced adapter so the game takes the same
paths as on Windows: `DevCaps` with `HWTRANSFORMANDLIGHT` and
`PUREDEVICE`, without `SEPARATETEXTUREMEMORIES`; `TextureCaps` with
`CUBEMAP` and `POW2`/`MIPMAP`/`MIPCUBEMAP`; `TextureOpCaps` with every
operation in 3.4 (`DOTPRODUCT3` included); `TextureFilterCaps` linear and
point for min/mag/mip; `MaxTextureWidth/Height` 2048 (the game caps at
1024); `MaxTextureBlendStages` 4, `MaxSimultaneousTextures` 4 (GLES 2
guarantees 8 units); `MaxActiveLights` 8; stencil caps `INCR`, `DECR`,
`KEEP`, `REPLACE`, `INCRSAT`, `DECRSAT`; `PrimitiveMiscCaps` cull modes;
`RasterCaps` `ZBIAS`, `FOGTABLE`, `DITHER`; vertex processing caps
`TEXGEN` and `LOCALVIEWER`. The adapter identifier reports a non-NVIDIA
vendor so `ConfigureNvidiaWorkaround` stays off.

### 3.8 Verifying the GL backend

- On Windows first: an SDL2 build with `LR2_HOST_RENDER_D3D8=0` beside the
  Direct3D build (the input and audio stages already have SDL2 backends),
  same test hooks (the capture through the backend), same regression.
- Picture comparison case by case: the D3D8 portable exe and the GL exe on
  the same deterministic frame (the start screen at 8 s is pixel-identical
  between the matching and the D3D8 portable exe today; races differ by
  timing in both) with a tolerance per pixel (different rasterisers round
  differently: expect 1-2 levels and edge pixels, not shapes).
- A render trace of the GL build (the same trace code moved into a shared
  helper) must show the same state stream as the D3D8 build.

### 3.9 Implementation status (part 2, 2026-12-03)

**Types off Windows.** `platform/host/hostrendertypes.h` defines, when
`LR2_HOST_RENDER_OWN_TYPES` is 1 (the default off Windows; selectable on
Windows for checks), Direct3D 8's records with the SDK's layout (packed to
4 like the SDK: `D3DADAPTER_IDENTIFIER8` is 1068 bytes) and the SDK's enums
and constants for the fixed-function pipeline (about 700: render and stage
states, operations, arguments, FVF bits, formats, pools, usages, locks,
caps bits, creation flags, `D3DERR_*`, the D3DX filters; values generated
from the SDK; programmable-shader tokens, patches and clip status left
out). No COM interfaces. `tests/test_render_types.py` compiles a dump of
every size, offset and constant against the SDK and against the own
definitions (VC6) and compares them: identical. The renderer headers
(`renderer.h`, `rendererbufferobjects.h`, `pixelformat.h`,
`renderertexturemanager.h`, `rendererrecords.h`, `gamelight.h`) include it
instead of `directx8.h` in portable builds; `util/d3dx8.h` is empty off
Windows. Matching build: preprocessor only, objcmp unchanged.

Result: all 98 `render/` units (plus the lights and the render backends,
104 with the new logic unit) compile with clang-cl and no DirectX SDK on the include path
(`portable_check.py`, "render without the DirectX SDK"), and 86 of 98 with
avr32-g++; the other 12 include `core/application/application.h`, whose
`applicationdispatch.h` still includes `<windows.h>` (stage 2's window
code). Making that header portable lets 9 more game units reach GCC, which
then fail on portability bugs outside the renderer (explicit constructor and
destructor calls, `__fastcall` headers without `portable.h`, extern/static
mismatches), one of them in `game/race`: left for the owners of that code.
The header switch already exposed one such unit, `legonormalracer.cpp`
(`this->LegoRacer::LegoRacer(...)`), listed as deferred in
`portable_check.py`; the other five were fixed.

**The GL backend.** Two files: `hostrenderglprogram.cpp/.h` (the pure logic,
no GL calls, unit-tested) and `hostrendergl.cpp` (the GL calls).

| Part | Status |
| --- | --- |
| Program key | FVF class and attributes, lighting with the type of each of 8 enabled slots, material sources (COLOR1/COLOR2 resolved against the vertex format), specular, local viewer, normalisation; up to 8 stages until the first `DISABLE`: colour and alpha operation, ARG0/1/2 with modifiers (only the ones the operation reads), `RESULTARG` TEMP, texture kind (none/2D/cube, and only for stages that read the texture), coordinate source (pass-through set, camera-space normal, position, reflection vector), texture-transform count and projection; alpha test function; fog mode (table, else vertex); render-target y flip; host byte order. Hashed (FNV-1a) and cached per device |
| Generated GLSL | GLSL 1.10 / ES 1.00 common subset. Vertex: world-view and projection as uploaded (no transposes), Direct3D's depth range folded in (`z' = 2(MinZ w + (MaxZ - MinZ) z) - w`), XYZRHW with the +0.5 pixel-centre rule, colour swizzle `.bgra` (`.gbar` big-endian), Direct3D 8 lighting per vertex (directional, point with range and attenuation, spot with the theta/phi/falloff cone, ambient, specular with the local-viewer half vector, clamped sums, material sources), texture coordinates with Direct3D's padding ((u, v) is (u, v, 1, 0)), generation and transform. Fragment: every `D3DTOP_*` except PREMODULATE and the bump-map ones (passed through; not in the caps), `COMPLEMENT`/`ALPHAREPLICATE`, TEMP, clamp per stage, DOT3 in all four channels, the specular add, linear/exp/exp2 fog on eye depth, alpha test on 8-bit alpha with `discard`. A stage that reads TEXTURE with nothing bound reads white |
| State | blend (factors incl. BOTHSRCALPHA, equation; MIN/MAX not on ES), depth test/func/write, cull by the screen-picture rule (flipped in render targets), stencil with INCR/DECR as wrap and INCRSAT/DECRSAT as clamp, z bias as polygon offset, dither, colour mask, wireframe (desktop). Applied only when a state changed |
| Uniforms | six groups (transforms, viewport, texture matrices, lights, material, constants), each re-uploaded to a program only when its version changed since that program last drew; lights in view space with the current view |
| Buffers | vertex/index buffers are buffer objects with a CPU copy; Unlock uploads the locked range (`glBufferSubData`), whole or DISCARD locks re-specify (`glBufferData`, DYNAMIC or STATIC usage); `DrawIndexedPrimitive` puts the base vertex in the attribute offsets (GLES 2 has no base-vertex draws); `DrawPrimitiveUP` streams through one buffer (`GL_STREAM_DRAW`) |
| Textures | SYSTEMMEM textures are CPU levels; DEFAULT/MANAGED ones a GL texture with every level's storage made at creation (`GL_TEXTURE_MAX_LEVEL` on desktop), plus CPU levels only once locked. `UpdateTexture` uploads the source's written levels (matched by size); Unlock of a GL texture's level uploads it; `D3DXLoadSurfaceFromSurface` converts on the CPU (uncompressed formats, point-sampled scaling) and uploads. Formats per 3.5 (conversions on ES 2; X formats forced opaque); DXT reported unsupported unless `EXT_texture_compression_s3tc` (then uploaded as blocks). Cube maps in Direct3D's face order. Sampler state from the stage, set on the texture when it changes; GLES 2 drops mipmapping for incomplete chains; cube maps clamp |
| Render targets | a frame buffer object per render-target texture (level 0) with its own D24S8 (or D16) renderbuffer, the image drawn upside down (clip y negated, winding flipped, viewport y not flipped) so it samples as Direct3D's; `SetRenderTarget` resets the viewport as Direct3D 8 does; FBO functions loaded from the core or EXT names, optional |
| Frame | `Clear` clears the viewport (scissor), as Direct3D; `Present` swaps; fullscreen through `SDL_SetWindowDisplayMode` + `SDL_SetWindowFullscreen`, windowed through `SDL_SetWindowSize`; vsync only fullscreen with `INTERVAL_ONE` (Direct3D 8 windowed never waits); display modes from SDL (each in 32 and 16 bits) |
| Captures | `CopyRects`/`GetFrontBuffer` from the back buffer: `glReadPixels` of the window's buffer (bound temporarily when a texture is the target), rows flipped, into A8R8G8B8/X8R8G8B8/R5G6B5/X1R5G5B5 |
| Caps | 3.7, from the context's features once it exists (version, extensions, stencil bits, texture size and units); before it exists (the game asks first) the assumed features of the window SDL was asked for (24-bit depth, 8-bit stencil, BGRA on desktop) |

Still to do: the test hooks' capture through the backend (they call
Direct3D's `CaptureBackBuffer` in `forktesthooks.cpp`, not edited here; the
backend's `CopyRects` path is what they would use), `ProcessVertices`
(software T&L only; the caps report hardware), anisotropy, PREMODULATE and
bump mapping, the depth clear value (always 1.0 in the game), the movie
player (stage 6).

**Tested without SDL2 or GL** (`tests/test_render_gl.py`, VC6 harnesses):

- `tests/render/glprogram_test.cpp`: 282 checks of the pure logic: every
  state table (compare, blend pairs of the trace, stencil wrap, cull with
  and without flip, address, filters, primitives, z bias), matrices
  (GLSL's `M * v` on the uploaded floats equals Direct3D's `v * M`; the row
  product order; normal matrix of scales and rotations), depth (0..w to
  -w..w, MinZ/MaxZ), pre-transformed vertices (pixel centres, viewport
  offsets, flip), the viewport y, all eight traced FVF layouts, texture
  formats for GL 2.1 and ES 2 with and without BGRA and on big-endian
  hosts, every texel conversion, surface conversion, read-back, caps and
  format answers, light uniforms, and the generated programs of the traced
  combinations (expected GLSL fragments).
- A replay of the traced draws: the [draw stages] and [draw states] rows
  of the six traces (`tests/render/render-trace-draws.txt`: 10 stage rows,
  55 state rows) combined into every stage chain they can form with every
  state row, with two light sets and two material-source sets, plus every
  texture operation, fog mode and alpha function, coordinate source and
  transform: 4059 cases, 541 distinct programs, all generated.
- All 541 programs compiled and linked by WebGL 1 (ANGLE over Direct3D
  11, GLSL ES 1.00, the GLES 2 dialect) in a browser:
  `python tests/test_render_gl.py --programs <folder>` writes them and a
  page (`glsl-check.html`) that compiles each; 541 of 541 ok. No offline
  GLSL validator (glslang) is on this PC; the desktop GLSL 1.10 dialect
  differs only in the `#ifdef GL_ES` precision lines.
- `tests/render/glbackend_test.cpp`: `hostrendergl.cpp` itself, driven
  through the render interface against recording SDL2 / GL stand-ins: 114
  checks of the calls it makes (adapter and caps, fullscreen/windowed mode
  and vsync, texture creation/upload/`UpdateTexture`/locked-level upload,
  cube faces, buffer `BufferData`/`BufferSubData`/DISCARD, a lit textured
  indexed draw: attribute slots and base-vertex offsets, index offset,
  blend, winding, z bias, sampler state; program and state caching; a
  `DrawPrimitiveUP` 2D quad; stencil volumes INCR/DECR wrap with
  `ZERO/ONE`; viewport and clear scissor y; render target FBO, flipped
  winding and back; the hooks' capture with the row flip).

**Needs a real SDL2 + GL run** (none on this PC): that the context, window
and swap work; the pictures: sky box and cube-map reflections (face
orientation and the reflection-vector convention, written as Direct3D's
documented formula with the local viewer the game uses), the stencil
shadows, render-to-texture orientation, half-pixel HUD alignment, the
lighting against the Direct3D picture (3.8); GLES 2 drivers' behaviour
(precision, incomplete mip chains); performance (per-draw uniform and state
traffic, the streaming buffer for 1 million UP draws per run).

### 3.10 First run (stage 7a, 2026-12-05)

Built with `tools/fork/build_modern.py` (VS 2022, SDL2 2.32.10) and run on
Windows with the test hooks; details in `docs/wip/platform-layer.md`,
stage 7a. Checked in game: the context and swap, generated programs,
textures (2D and cube), the render states, depth, fog, alpha test, sky
boxes, the cube-map car reflection, the stencil shadow volumes and their
darkening pass, HUD alignment (half-pixel rule), the hooks' capture through
`CopyRects`; the regression's 24 tracks and 5 demos all ok. Against the
Direct3D 8 exe at the same size: a static 2D screen 99.97% pixel-identical;
the main menu the same picture within a few levels.

Issues found:

- **DXT**: `CheckDeviceFormat` answers from the assumed features, so DXT is
  never offered and the game keeps textures uncompressed where Direct3D
  compresses them at load (colours differ by 3-8 levels, e.g. 16 against
  22 in red on the menu background; GL is the closer to the source art).
  Answering from the context's real features gives Direct3D's colours but
  breaks the textures the game compresses through
  `D3DXLoadSurfaceFromSurface` (DXT3 targets: panel and icons drawn empty),
  because the backend's version converts uncompressed formats only. To
  offer DXT, add a CPU DXT1/3/5 encoder there first.
- **Frame rate** (fixed in stage 7b, 3.11): menus ran at about 2400 fps
  windowed (no vsync, as Direct3D 8 windowed). The menu highlight's flash
  "stuck at its dimmest phase" was not a fault: the flash runs on the 30 Hz
  logic step, its period is 2/3 s, and pictures taken 2 s apart always
  show the same phase (`docs/wip/platform-layer.md`, stage 7b).
- Window size: retail's windowed `/width`/`/height` is the outer window
  (client 630 x 447 for 640 x 480); SDL's is the client. Compare captures
  with the Direct3D exe started at `/width 650 /height 513`.
- Render to texture: still not reached in a run.
- Diagnostic added: `LR2_GL_DUMP=<file>` (+ `LR2_GL_DUMP_SECONDS`, default
  10) logs every draw of one frame with its states, stage operations,
  texture formats, first vertex colour and the programs' source.
- Movies: the test hooks now see the movie pictures as drawn frames
  (captures during movies, `/exitafter` at once); closing the window
  during a movie no longer corrupts the heap (stage 7b).

### 3.11 Frame pacing (stage 7b, 2026-12-05)

Direct3D 8 presents a window without waiting (`FullScreen_PresentationInterval`
must be 0 there), so retail windowed draws as fast as it can; the logic
stays at 30 steps a second either way (`docs/wip/high-refresh.md`). The GL
backend paces frames itself, as the `FrameCap` setting says (user group,
`[HKCU\Software\LEGO media\games\LEGO Racers 2]` in `settings.ini` or the
registry):

| `FrameCap` | Window | Fullscreen | Sleeping limiter |
| --- | --- | --- | --- |
| `vsync` (default, also missing or not understood) | swap interval 1 | the game's VSync option (interval 1 with `INTERVAL_ONE`) | 5% above the display's refresh rate while vsync is set (a guard for a driver or a hidden window that does not wait); at the refresh rate when it is not |
| a number n (1 ...) | interval 0 | the game's VSync option | n frames a second |
| `off` or `0` | interval 0 | the game's VSync option | none (Direct3D 8's behaviour) |

The limiter (`HostGlFramePacerWait`, pure logic in `hostrenderglprogram.cpp`)
keeps an even cadence on `SDL_GetPerformanceCounter`, waits before
`SDL_GL_SwapWindow` in whole-millisecond `SDL_Delay`s and yields for the
last 2 ms, and restarts its cadence after a frame later than one period.
Unit-tested (parsing, intervals, rates, the pacer; the backend against a
fake counter); in game: 60.0 fps with the default on this 60 Hz display,
100.0 with `FrameCap=100`, about 2400 with `off`.

## 4. Wii: GX backend notes

GX is fixed-function like Direct3D 8, so it maps more directly than GL:

- **States:** `GX_SetBlendMode` (the six blend pairs exist: `GX_BL_ONE`,
  `GX_BL_SRCALPHA`, `GX_BL_INVSRCALPHA`, `GX_BL_INVSRCCLR`, `GX_BL_ZERO`),
  `GX_SetZMode` (+ `GX_SetZCompLoc` before texturing when alpha test is
  on), `GX_SetCullMode` (judged on the screen picture as in GL:
  Direct3D's `CULL_CCW` culls what appears counter-clockwise; which GX
  constant that is follows from GX's front-face convention, to be checked
  on the first frame), `GX_SetAlphaCompare` (`GX_GREATER`, ref
  0x7f), `GX_SetFog` (linear, eye space), `GX_SetCoPlanar`/depth offset
  for `ZBIAS`.
- **Texture stages -> TEV stages**, one per Direct3D stage: `MODULATE` =
  `GX_SetTevOp(GX_MODULATE)` with `GX_CC_TEXC`/`GX_CC_RASC`;
  `SELECTARG2(.., DIFFUSE)` alpha = `GX_CA_RASA`; `BLENDCURRENTALPHA` =
  `GX_SetTevColorIn(d=0, a=CPREV, b=TEXC, c=APREV)`; `TFACTOR` = a
  konstant colour (`GX_SetTevKColor`, `GX_CC_KONST`); `MODULATE2X` =
  `GX_TEV_SCALE_1`; `ADD`, `ADDSIGNED` (`GX_TB_SUBHALF`); specular added
  in a last stage from the second colour channel. `DOTPRODUCT3` has no
  TEV equivalent (GX's indirect bump is different): report it unsupported,
  the game then drops bump maps (`BuildBumpMapVectors` path).
- **Lighting:** two colour channels, 8 hardware lights each
  (`GX_InitLightPos`/`Dir`/`Attn`, `GX_LoadLightObj`); channel 0 =
  Direct3D's diffuse with ambient and material sources
  (`GX_SetChanCtrl` with `GX_SRC_VTX`/`GX_SRC_REG` for `COLORVERTEX` and the
  material sources), channel 1 = specular (`GX_AF_SPEC`, the half-angle
  form; `LOCALVIEWER` is approximated). Directional lights are lights at a
  far position along the direction.
- **Vertex descriptors from the FVF:** `GX_ClearVtxDesc`, then
  `GX_VA_POS` (`GX_POS_XYZ`, `GX_F32`), `GX_VA_NRM` (`GX_NRM_XYZ`, `GX_F32`),
  `GX_VA_CLR0`/`CLR1` (`GX_CLR_RGBA`, `GX_RGBA8`), `GX_VA_TEX0..1`
  (`GX_TEX_ST`, `GX_F32`); `GX_INDEX16` with `GX_SetArray` on the vertex
  buffer for indexed draws (GX reads attributes by index straight from the
  game's buffers; strides as the FVF), direct data in the FIFO for
  `DrawPrimitiveUP`. Vertex buffers live in MEM2, flushed with
  `DCFlushRange` on Unlock.
- **The vertex colour kinds note** (`docs/data-formats.md`, byte order):
  after loading, a vertex colour is a host-order `u32` `0xAARRGGBB` (a
  numeric colour), so on the big-endian Wii its bytes in memory are `AA RR
  GG BB`, while `GX_RGBA8` reads `RR GG BB AA`. The backend rotates each
  colour left by 8 bits when it converts a buffer on Unlock (static
  buffers: once; the dynamic 0x142/0x1c4 strips go through the FIFO, where
  the colour is written with `GX_Color1u32(c << 8 | c >> 24)`). Numeric
  colours in render states (`AMBIENT`, `TEXTUREFACTOR`, `FOGCOLOR`, the clear
  colour, the material) are unpacked numerically (`(c >> 16) & 0xff` ...),
  never through a byte pointer; byte colours (`u8[4]` in the `.wrl`
  records) never reach the backend as colours.
- **Pre-transformed (XYZRHW) vertices:** an orthographic projection in
  pixels (`GX_LoadProjectionMtx` with `GX_ORTHOGRAPHIC`) and the identity
  position matrix; z as given. This loses perspective-correct texturing for
  the specular stream (HUD and sprites do not need it); the specular stream
  is only used without hardware T&L, which the GX caps report, so it is
  not reached.
- **Textures:** converted to GX tiles on Unlock/`UpdateTexture`:
  A8R8G8B8 -> `GX_TF_RGBA8` (4x4 tiles, AR and GB planes), R5G6B5 ->
  `GX_TF_RGB565`, A1R5G5B5/A4R4G4B4 -> `GX_TF_RGB5A3`, DXT1 -> `GX_TF_CMPR`
  (2x2 groups of 4x4 blocks, colours byte-swapped, index bits reversed);
  DXT3/5 decoded to RGBA8 or RGB5A3 (or report only DXT1 compressed, which
  the game's preference list allows). No cube maps on GX: report
  `TextureCaps` without `CUBEMAP`, and the game uses its sphere-map
  reflections (`SupportsCubeTextures`). Memory: 24 MB MEM1 + 64 MB MEM2;
  the game's own options (HighRes off, compression on) apply.
- **EFB copies:** render-to-texture = draw into the EFB, then
  `GX_SetTexCopySrc`/`GX_CopyTex` into the texture (the target size must
  fit the EFB, 640 x 528); `Present` = `GX_CopyDisp` to the XFB +
  `VIDEO_SetNextFramebuffer`/`VIDEO_Flush`; captures = `GX_CopyTex` of the
  EFB to an RGBA8 buffer (or `GX_PeekARGB`).
- **No stencil** in GX: report no D24S8 depth format, so
  `m_foundPreferredDepthFormat` stays 0: no stencil clears, no shadow
  volumes, flat shadows (the game's own path below detail 10).
- **Caps:** HW T&L, 8 lights, `MaxTextureBlendStages` 4 (of 16 TEV
  stages), `MaxSimultaneousTextures` 2-4, no cube maps, no DOT3, DXT1 only.

## 5. Order of work

1. (done) Seam, D3D8 backend, trace, inventory; this page.
2. (done, part 2) `hostrendertypes.h` for non-Windows hosts; the renderer
   headers include it in portable builds (3.9).
3. GL backend. **Part 2 done** (3.9): generated programs for the whole
   operation set, lighting, alpha test, fog, GL textures and formats,
   buffer objects, render targets, modes, captures, caps; tested without
   GL. Part 1, the skeleton (`src/platform/host/hostrendergl.cpp`,
   part 1): every interface function answered (one adapter, the caps of
   3.7, the formats of 3.5 without DXT), the context on the SDL2 window,
   clears, viewports, transforms, depth/blend/cull/stencil/z-bias state,
   vertex and index buffers in CPU memory drawn from client arrays,
   untextured draws (vertex colour or white; XYZ through world x view x
   projection, XYZRHW in pixels) with one program, present, the back-buffer
   read-back for captures, CPU copies for `UpdateTexture`. GL is reached
   through `src/platform/host/hostgl.h`, a private loader of the GL 2.1 /
   ES 2 subset through `SDL_GL_GetProcAddress`, so no GL header or library
   is needed to build; `portable_check.py` compiles it (and two renderer
   units without the Direct3D 8 backend) against the SDL2 stub with
   clang-cl. First built and run in stage 7a (3.10).
4. SDL2 app backend: `SDL_WINDOW_OPENGL`, context, swap (done in part 1);
   mode switching is in the render backend's `Reset` (part 2).
5. A Windows SDL2+GL build running the test hooks and the regression
   (done, stage 7a: `tools/fork/build_modern.py`, 3.10); a Linux build
   (stage 7).
6. GX backend with the Wii stages.
