#ifndef LR2_DIRECTX8_H
#define LR2_DIRECTX8_H

// The game uses the DirectX 8 interfaces. Define the interface versions before
// either the Wine compatibility declarations or a genuine DX8 SDK is included.
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif

#ifndef DIRECTSOUND_VERSION
#define DIRECTSOUND_VERSION 0x0800
#endif

#include <windows.h>

#if defined(LR2_USE_WINE_DX8)
// Wine's current headers contain a few compiler and Winelib assumptions that
// VC6 does not provide. This narrow bridge leaves the declared COM method lists
// and vtable order intact; it does not define replacement interfaces.
#ifndef __MSABI_LONG
#define __MSABI_LONG(value) value
#endif

#include <multimon.h>
// VC6's multimon shim supplies HMONITOR, but also redirects this native API to
// an optional xGetSystemMetrics stub. The game imports USER32 directly.
#undef GetSystemMetrics

#ifndef DECLARE_INTERFACE_IID_
#define DECLARE_INTERFACE_IID_(iface, base, iid) DECLARE_INTERFACE_(iface, base)
#endif

#ifndef WINELIB_NAME_AW
#define WINELIB_NAME_AW(name) name##A
#endif

#ifndef DECL_WINELIB_TYPE_AW
#define DECL_WINELIB_TYPE_AW(type) typedef WINELIB_NAME_AW(type) type;
#endif

#include <basetsd.h>
#endif

// A portable Windows build with the host layer's own Direct3D 8 records
// (LR2_HOST_RENDER_OWN_TYPES, the OpenGL renderer) takes only DirectInput's
// and DirectSound's records from here, so it needs no DirectX 8 SDK.
#if !defined(LR2_HOST_RENDER_OWN_TYPES) || !LR2_HOST_RENDER_OWN_TYPES
#include <d3d8.h>
#endif
#include <dinput.h>
#include <dsound.h>

// The DirectX 8.0 SDK's dinput.h predates this flag; 8.1 and Wine define it.
// tools/check_input_formats.py verifies the emitted records against retail.
#ifndef DIDFT_OPTIONAL
#define DIDFT_OPTIONAL 0x80000000
#endif

// The renderer's handle names for Direct3D's objects
// (render/core/rendererhandles.h, docs/renderer-port.md). Portable builds
// make them the host render interface's handles; in the retail-matching
// build they are the Direct3D 8 interface pointers, as these macros. They
// are defined here, in a header every renderer unit already includes,
// because adding a header of their own to renderer.h changed VC6's code
// for two units that include it.
#if !defined(LR2_PLATFORM_LAYER) || !LR2_PLATFORM_LAYER
#define RenderSystemHandle IDirect3D8*
#define RenderDeviceHandle IDirect3DDevice8*
#define RenderBaseTextureHandle IDirect3DBaseTexture8*
#define RenderTextureHandle IDirect3DTexture8*
#define RenderCubeTextureHandle IDirect3DCubeTexture8*
#define RenderSurfaceHandle IDirect3DSurface8*
#define RenderVertexBufferHandle IDirect3DVertexBuffer8*
#define RenderIndexBufferHandle IDirect3DIndexBuffer8*
#endif

#endif // LR2_DIRECTX8_H
