# Match-quality work on drafted functions

Raising the instruction match of already-drafted functions in rendering,
physics/collision, terrain, weapons, core and resources, by comparing them
with the original. Behaviour differences found this way are bugs and come
first; pure code-generation differences second.

## Building and comparing inside a worktree

A worktree (`.claude/worktrees/<name>`) has none of the git-ignored setup.
Nothing needs copying except one small file; everything else is referenced in
the main checkout by absolute path, read-only. Verified 2026-12-02:

1. Copy `reccmp-user.yml` (the path of the original executable) from the main
   checkout into the worktree root. It is ignored by git.
2. Point the build at the main checkout's toolchain, DirectX configuration and
   extracted resources (the DirectX JSON already names the main checkout's
   `.tools` folders by absolute path, so it works unchanged). Run from the
   worktree root, in Git Bash:

   ```sh
   M="C:/Users/lab2/Documents/Claude/LR2 Decomp/racers2"
   export MSVC6_ROOT="$M/.tools/msvc6-sp5"
   "$M/.venv/Scripts/python.exe" tools/build.py --jobs 0 \
     --directx8-config "$M/build/config/directx8/directx8-config.json" \
     --resources "$M/build/resources/retail.res" \
     --shfolder-lib "C:/Program Files (x86)/Windows Kits/10/Lib/10.0.26100.0/um/x86/ShFolder.Lib"
   "$M/.venv/Scripts/python.exe" tools/compare.py
   ```

   In PowerShell set `$env:MSVC6_ROOT` instead of `export`. `--toolchain`
   does the same as `MSVC6_ROOT`. Add `--incremental` for the edit loop.
3. Output goes to the worktree's own `build/msvc` (exe, pdb, map, reports), so
   the main checkout is never written. A full build took about 11 s with
   `--jobs 0`, compare.py about 12 s.

`tools/fork/compare_progress.py` compares against `docs/progress.md`, which
lags behind the branch, so its DROP/RISE lines include other agents' work. To
check your own changes, keep a copy of `build/msvc/reports/LEGORACERS2.json`
from the first compare and diff the `matching` values against it. A few
unrelated drafts (UpdateControllerStartupScene, ApplyMenuConfirmAction) move
by themselves between builds: their code is unchanged, only reccmp's
alignment of the diff differs.

Keep scratch files in a folder of your own: subagents of one session share
the scratchpad directory, so a fixed name such as `cmp.log` gets overwritten
by another agent.

## Baseline (work/thiscall-windows at 5aaf435)

1013 implemented FUNCTION claims: 964 exact, 49 reviewed near matches.

Now (this branch): 1075 implemented, 1026 exact, 49 near. 55 of the new
exact claims are drafts in these areas that already matched at 100% but were
still STUB (physics, terrain, lighting, weapons, scene effects except
fireworks). About 80 more such 100% STUBs remain in other agents' areas
(game/race, game/world, frontend, ...); promote them with
`tools/fork/promote.py` once their owners agree.

## Patterns found (apply them to other drafts)

- **Render-state cache inlined.** Most retail callers test
  `m_cachedRenderStates[state]` in place instead of calling
  `SetCachedRenderState` (0x004adfe0). Use
  `DisplayRenderer::ApplyCachedRenderState` where the original has no call.
  Some functions (InitializeDefaultRenderStates, SetAlphaBlendMode,
  DrawRendererPacket, ApplyTextureOperation) mix both forms.
- **Renderer storage address.** `GetStaticDisplayRenderer()` is now inline;
  retail loads `g_rendererStorage`'s address directly.
- **Inline-assembly block copy/fill.** A `jecxz` followed by `rep movsd` /
  `rep stosd` and a byte tail, inside a function with an EBP frame, is
  retail's inlined `__asm` helper: `memory/memoryblock.h` (`CopyMemoryBlock`,
  `FillMemoryBlock`). About 75 drafts contain it (search the report's
  original side for `jecxz`).
- **Absolute value through memory.** `and reg, 0x7fffffff` on a float's bits
  stored back to the stack is an inline integer abs, not `fabs`.

## Functions improved

| Address | Function | Before | After | Notes |
| --- | --- | --- | --- | --- |
| 0x00506a30 | CollisionBox::GetMinimum | 12.4 | 82.7 | integer abs, local result copy |
| 0x00506b90 | CollisionBox::GetMaximum | 2.1 | 82.7 | same |
| 0x004dc7f0 | DisplayRenderer::SetDepthState | 26.7 | 100 | inline render-state cache, promoted |
| 0x004dc900 | DisplayRenderer::SetDepthAlwaysWrite | 33.3 | 100 | same, promoted |
| 0x004dc6e0..0x004ea690 | 13 more fog/stencil/projection/unlit/terrain drafts | | | e.g. SetFogRange 37->89, DrawStencilVolumes 53->90 |
| (22 drafts) | light updates, buffer policies, movie textures | | | inline GetStaticDisplayRenderer, e.g. GameSpotLight::UpdateRendererLight 67->94 |
| 0x004a4570 | WinFile::OpenPath | 80.3 | 83.5 | **bug**: retried on the wrong error code |
| 0x004d9f20 | DisplayRenderer::CreateTextureRecord | 79.0 | 100 | switch, thiscall dispatch; promoted |
| 0x004dd240 | RendererTimingStatisticsState::GetMetrics | 20.4 | 100 | asm block helper; promoted |
| (39 drafts) | memset/memcpy -> asm block helpers | | | e.g. GetSelectedAdapterMode 16->86, SetProjectionFromViewport 21->87, CollisionGeometryStorage::Serialize 6->70; CreateMip4Accels 30->22 (frame shift) |
| 0x004fb4f0 | SpatialIndexLink::Initialize | 17.0 | 100 | asm fill; promoted |
| 0x004fb550 | InitializeCollisionQueryBoundsFromEndpoints | 58.9 | 100 | asm fill, branch order; promoted |
| 0x004fb610 | InitializeCollisionQueryBoundsFromRadius | 23.9 | 100 | asm fill; promoted |
| 0x004dccc0 | DisplayRenderer::SetAlphaBlendMode | 8.9 | 69.4 | per-mode blend pairs, mixed inline/out-of-line cache |
| 0x004d9cb0 | DisplayRenderer::LoadTextureImage | 77.1 | 91.0 | table dispatch (+0x11c, record +0x0c) |
| 0x004d9dc0 | DisplayRenderer::LoadCubeTextureFace | 61.3 | 85.4 | same |

Checked and found equivalent (no change needed): ReadModelResourceGeometry's
version test (`> 'LDL1'` vs `>= 'MDL1'`), ContactCacheController's
`> 127` vs `>= 128`, CollisionBox::GetMinimum/GetMaximum axis order.

## Behaviour bugs found

- `WinFile::OpenPath` (0x004a4570): retail keeps retrying `CreateFile` every
  500 ms while `GetLastError()` is `ERROR_LOCK_VIOLATION` (33); the draft
  tested `ERROR_SHARING_VIOLATION` (32). Only matters when another process
  has the file locked. Fixed.
