#ifndef LR2_RENDERERHANDLES_H
#define LR2_RENDERERHANDLES_H

// The handle types the renderer's records keep for Direct3D's objects. The
// retail-matching build uses the Direct3D 8 interfaces directly; portable
// builds reach the same calls through the host render interface
// (platform/host/hostrender.h; docs/renderer-port.md), whose handles take
// the pointers' place (same size, so the records keep retail's layout) and
// carry the same method calls, so the call sites read the same in both.
//
//   RenderSystemHandle         IDirect3D8*
//   RenderDeviceHandle         IDirect3DDevice8*
//   RenderBaseTextureHandle    IDirect3DBaseTexture8*
//   RenderTextureHandle        IDirect3DTexture8*
//   RenderCubeTextureHandle    IDirect3DCubeTexture8*
//   RenderSurfaceHandle        IDirect3DSurface8*
//   RenderVertexBufferHandle   IDirect3DVertexBuffer8*
//   RenderIndexBufferHandle    IDirect3DIndexBuffer8*
//
// Each names a pointer: declare one per declaration (in the matching build
// they are macros, and `RenderSurfaceHandle a, b;` would declare b as an
// object).
//
// Only portable builds include this header. In the retail-matching build
// the names are macros for the Direct3D interface pointers, defined in
// util/directx8.h: not typedefs, because a header that the matching build
// shares must not declare anything new, and not in a header of their own,
// because even including one more (empty) header in renderer.h changed
// VC6's register choice in two units that only include it
// (controllernpcportraits.obj, effectexplosions.obj; the same macros
// written straight into an existing header leave every object identical).

#include "portable.h"

#if LR2_PLATFORM_LAYER
#include "platform/host/hostrender.h"

// util/directx8.h defines these names as macros for the retail-matching
// build; a portable unit that included it before portable.h has them too.
#undef RenderSystemHandle
#undef RenderDeviceHandle
#undef RenderBaseTextureHandle
#undef RenderTextureHandle
#undef RenderCubeTextureHandle
#undef RenderSurfaceHandle
#undef RenderVertexBufferHandle
#undef RenderIndexBufferHandle

typedef HostRender* RenderSystemHandle;
typedef HostRenderDevice* RenderDeviceHandle;
typedef HostRenderBaseTexture* RenderBaseTextureHandle;
typedef HostRenderTexture* RenderTextureHandle;
typedef HostRenderCubeTexture* RenderCubeTextureHandle;
typedef HostRenderSurface* RenderSurfaceHandle;
typedef HostRenderVertexBuffer* RenderVertexBufferHandle;
typedef HostRenderIndexBuffer* RenderIndexBufferHandle;

#if LR2_HOST_RENDER_D3D8
// The fork's test hooks (core/debug/forktesthooks.cpp, Windows only) copy
// the back buffer with their own CaptureBackBuffer(IDirect3DDevice8*, ...),
// defined in that file's unnamed namespace, and pass it the renderer's
// m_device: this overload, in the same unnamed namespace (one per
// translation unit), hands that function the Direct3D device behind the
// handle. In every other unit it is an unused inline function. A portable
// capture (read back through the render interface) replaces both when the
// hooks move off Windows (docs/renderer-port.md).
namespace
{
HRESULT CaptureBackBuffer(IDirect3DDevice8* p_device, const char* p_path, int* p_width, int* p_height);
inline HRESULT CaptureBackBuffer(HostRenderDevice* p_device, const char* p_path, int* p_width, int* p_height)
{
	return CaptureBackBuffer(HostRenderD3D8Device(p_device), p_path, p_width, p_height);
}
} // namespace
#endif
#endif

#endif // LR2_RENDERERHANDLES_H
