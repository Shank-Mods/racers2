# Graphics settings: what they do (2026-12-03, static research)

## In-game Options > Graphics (saved in GameSave)
| Setting | Range / default | Effect |
|---|---|---|
| Detail Level | 1-10; default from a start-up CPU benchmark (+10 if hardware T&L), likely 9-10 on modern PCs; renderer starts at 8 | Object draw distance (near = 14d+38 for d<8, 300d-2250 for d>=8: 52 at 1, 150 at 8, 750 at 10; far = near+50); model LOD (low models below 3, distance-based 3-8, full at 9-10); terrain LOD scale (12 at 1, 68 at 8, 128 at 10); shadows (none <3, flat 3-9, stencil volumes at 10); many effect cut-backs (below); default car count (4 at <=2, 6 at <=4, else 8) |
| Image Quality | 1-10, default 8 | Only: cloud count when <8, sun lens flare needs >=4, stencil shadows need >=9 |
| Compression | 1-5, default 3 | 1 = no texture compression; 2-5 compress "recommend compression" textures; HighRes sky boxes only at 1-3 (>=150 MB RAM, >=16 MB VRAM) |
| Screen Resolution | 16/32-bit modes up to 1024x768 (1280x1024, 1600x1200 with >24 MB VRAM); writes LR2.cfg; disabled windowed | Resolution; no refresh choice |

Most take effect on the next level load (draw distance, clouds, rain/snow, sea, water, flares, kept world objects, shadow geometry). Per-frame: terrain/model LOD, skid marks, sparks, specular, sun flare, shadow mode.

Detail cut-backs: <=1 optional world objects dropped; <2 reflection/extra texture layers removed; <=2 coarse sea, no water ripples; <3 no shadows; <=3 no collision particles/brick sparkles; <4 no corkscrew boulders, no specular without HW T&L; <=4 coarser water courses; <5 fewer boulder-spitter shots, no sun flare, 6-segment shells; <=5 no skid marks; <=6 line rain, fewer drops; <7 fewer flares; <8 fewer explosion sparks; >=8 more rain/snow; >9 finer water sheets; 10 stencil shadows.

## Hidden "Rendering Options" dialog (only with /options; HKLM\Software\Attention To Detail\Rendering Options; not read on a normal launch, so defaults apply)
Dithering (on, 16-bit only), Anti Aliasing (off; fullscreen 2x MSAA), Write Only VBs (on), Large VBs (on, 256 KB min), Hardware T&L (on), NVidia single-pass multitexture (off; TNT-GeForce3 device list only), VSync (on; fullscreen only), Triple Buffer (off; needs VSync).

## Automatic (from the graphics card)
Stencil shadows need HW T&L + 24-bit depth/8-bit stencil + Detail 10 + Image Quality >=9 (so in practice only at 32-bit colour); DOT3 bump textures replaced if unsupported; cube-map vs sphere-map reflections; texture size capped at 1024; bilinear/trilinear, no anisotropic; <100 MB RAM -> 16-bit textures; out-of-video-memory fallback ladder (MSAA off, triple buffer off, 16-bit textures, lower resolution, halve textures), remembered per scene.

## Command-line
/width /height /bpp (largest mode that fits; can reach modes the menu hides), /hz (default 60), /device, /windowed (+/windowx /windowy; no VSync), /wireframe, /overdraw (debug), /options.

## Fork possibilities
Easy: read dialog settings every launch (HKCU), more/widescreen resolutions in the menu, desktop refresh rate, higher MSAA + windowed MSAA, anisotropic filtering, "Ultra" detail above 10 (formulas extend), stencil shadows at 16-bit/below 10, lift the 1024 texture cap. Medium: proper widescreen (vertical FOV fixed instead of horizontal; HUD/menus use 0-1 coordinates and stretch), brightness/gamma (string exists). New HighRes art needed for sharper textures.

Key locations: menu layout secondarymenubuilder.cpp:368; apply 0x00422710 / ApplyMenuGraphicsQuality 0x004bec30; defaults 0x0040a970; dialog applicationdialog.cpp 0x0049a820; device rendererinitialize.cpp 0x004ac130; draw distance GameObject::IsVisible 0x004aa540; FOV gameobjectview.cpp:30.
