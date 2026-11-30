# d3dlog: Direct3D 8 call logger

A proxy `d3d8.dll` that records the Direct3D 8 calls of whole frames, so the
rebuild and the original game can be compared call by call.

## Build

```bat
tools\fork\d3dlog\build.cmd            rem writes build\d3dlog\d3d8.dll
```

It uses the project's VC6 toolchain (`.tools\msvc6-sp5`) and the DirectX 8 SDK
mirror headers (`.tools\directx8-sdk-mirror\include`).

## Use

Copy `d3d8.dll` and a `d3dlog.ini` next to the executable to log. Windows
loads `d3d8.dll` from the executable's folder first; the proxy loads the real
one from the system folder by full path.

- Rebuild: `build\msvc\` (the build does not remove them; delete both files to
  run without the logger).
- Original: copy the retail exe **unchanged** into `build\retail-copy\` with the
  proxy beside it and run that copy with the installation folder as working
  directory: `quick_test.py --exe "build\retail-copy\LEGO Racers 2.exe"`. The CD
  check passes. Never put the proxy in the installation folder.

`d3dlog.ini`:

```ini
[d3dlog]
out=C:\...\build\d3dlog\out-rebuild   ; output folder (default: the dll's folder)
at=22,32                              ; capture the frame after these times (s since process start)
probe=900,250;512,300                 ; optional: pixels to read back after every draw
max=16                                ; at most this many captures per run
```

A capture also starts at the next Present while a file `capture.now` exists in
the output folder (the logger deletes it).

## Output

Per capture `frame-<pid>-<nn>.txt` and `frame-<pid>-<nn>.bmp` (the back buffer
just before Present; `bmp2png.py` converts it), plus `device-<pid>.txt` with
the CreateDevice parameters.

The text starts with the state tracked since the device was created (only
values the game set), then every hooked call of one frame:

| Line | Call |
| --- | --- |
| `RS state value hex` | SetRenderState (numbers as in `d3d8types.h`) |
| `TSS stage type value hex` | SetTextureStageState |
| `TEX stage ptr tex#N WxH fmt= lv= pool=` | SetTexture; `tex#N` is the texture's creation order, which matches between the two games while their loading matches |
| `XF type [16 floats]` | SetTransform (2 view, 3 projection, 256 world) |
| `VP x y w h minz maxz` | SetViewport |
| `SS stream vb stride=`, `IB ib base=`, `VS handle` | stream source, indices, vertex shader/FVF |
| `MAT`, `LIGHT`, `LIGHTON` | material, lights |
| `DRAW n DP/DIP/DPUP/DIPUP ...` | draw calls, numbered; DPUP also prints its first vertex |
| `PROBE i (x,y) old -> new` | a probe pixel changed in the draw just above |
| `CLEAR`, `BEGINSCENE`, `ENDSCENE`, `RT`, `CREATETEX`, `PRESENT` | |

`d3dlog_state.py FRAME.txt` prints one line per draw with the states that
decide visibility (Z, stencil, blend, cull, alpha test, lighting, stage ops,
textures, FVF, world translation), showing only what changed since the last
draw (`--all` for everything).
