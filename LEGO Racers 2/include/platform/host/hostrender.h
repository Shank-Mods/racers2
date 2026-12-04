#ifndef LR2_HOSTRENDER_H
#define LR2_HOSTRENDER_H

// Host layer: the render device (docs/platform-layer.md stage 5; design and
// inventory in docs/renderer-port.md). Replaces the Direct3D 8 calls of the
// renderer (DisplayRenderer and its resource, buffer, texture, stage-plan
// and draw code).
//
// As for input and sound, the interface is Direct3D 8's own subset, as
// plain functions on opaque handles; the game keeps Direct3D's records,
// numbers and HRESULTs (platform/host/hostrendertypes.h):
//
//   HostRender               the Direct3D object (IDirect3D8): adapters,
//                            modes, format checks, caps, device creation
//   HostRenderDevice         the device (IDirect3DDevice8)
//   HostRenderBaseTexture    any texture (IDirect3DBaseTexture8); the two
//   HostRenderTexture        kinds the game makes derive from it
//   HostRenderCubeTexture    (IDirect3DTexture8, IDirect3DCubeTexture8)
//   HostRenderSurface        a surface: texture level, cube face, render
//                            target, depth buffer, back buffer, image
//                            surface (IDirect3DSurface8)
//   HostRenderVertexBuffer   IDirect3DVertexBuffer8
//   HostRenderIndexBuffer    IDirect3DIndexBuffer8
//
// One difference from stages 3 and 4: the renderer makes about 290 device
// calls, all written as COM method calls (m_device->SetRenderState(...)).
// Each handle class therefore also carries the same calls as non-virtual
// inline methods that forward to the functions (the "facade"), so a call
// site reads the same in both builds and keeps retail's call word for word.
// The retail-matching build never includes this header: there the handle
// names are the Direct3D interface pointers (render/core/rendererhandles.h)
// and the calls go to Direct3D directly. Facade methods exist only for the
// calls the game makes; anything else does not compile.
//
// Reference counts work as in COM (Release returns the count left; a
// surface obtained from a texture holds a reference on it).
//
// Backends (platform/host/hostconfig.h):
//   hostrenderd3d8.cpp  Windows without SDL (LR2_HOST_RENDER_D3D8): Direct3D 8
//                       itself, retail's calls with retail's arguments (the
//                       handles are the COM pointers).
//   hostrendergl.cpp    everywhere else: OpenGL 2.1 / OpenGL ES 2 with
//                       generated shaders for the fixed-function pipeline
//                       (docs/renderer-port.md; part 2 of the stage).

#include "platform/host/hostconfig.h"
#include "platform/host/hostrendertypes.h"
#include "platform/host/hostwintypes.h"

class HostRender;
class HostRenderDevice;
class HostRenderBaseTexture;
class HostRenderTexture;
class HostRenderCubeTexture;
class HostRenderSurface;
class HostRenderVertexBuffer;
class HostRenderIndexBuffer;

// ---------------------------------------------------------------------------
// The Direct3D object: Direct3DCreate8(p_sdkVersion); NULL on failure.
HostRender* HostRenderCreate(UINT p_sdkVersion);
ULONG HostRenderAddRef(HostRender* p_render);
ULONG HostRenderRelease(HostRender* p_render);
UINT HostRenderGetAdapterCount(HostRender* p_render);
HRESULT HostRenderGetAdapterIdentifier(
	HostRender* p_render,
	UINT p_adapter,
	DWORD p_flags,
	D3DADAPTER_IDENTIFIER8* p_identifier
);
UINT HostRenderGetAdapterModeCount(HostRender* p_render, UINT p_adapter);
HRESULT HostRenderEnumAdapterModes(HostRender* p_render, UINT p_adapter, UINT p_mode, D3DDISPLAYMODE* p_displayMode);
HRESULT HostRenderGetAdapterDisplayMode(HostRender* p_render, UINT p_adapter, D3DDISPLAYMODE* p_displayMode);
HRESULT HostRenderCheckDeviceFormat(
	HostRender* p_render,
	UINT p_adapter,
	D3DDEVTYPE p_deviceType,
	D3DFORMAT p_adapterFormat,
	DWORD p_usage,
	D3DRESOURCETYPE p_resourceType,
	D3DFORMAT p_checkFormat
);
HRESULT HostRenderCheckDeviceMultiSampleType(
	HostRender* p_render,
	UINT p_adapter,
	D3DDEVTYPE p_deviceType,
	D3DFORMAT p_surfaceFormat,
	BOOL p_windowed,
	D3DMULTISAMPLE_TYPE p_multiSampleType
);
HRESULT HostRenderGetDeviceCaps(HostRender* p_render, UINT p_adapter, D3DDEVTYPE p_deviceType, D3DCAPS8* p_caps);
HRESULT HostRenderCreateDevice(
	HostRender* p_render,
	UINT p_adapter,
	D3DDEVTYPE p_deviceType,
	HWND p_focusWindow,
	DWORD p_behaviorFlags,
	D3DPRESENT_PARAMETERS* p_presentationParameters,
	HostRenderDevice** p_device
);

// ---------------------------------------------------------------------------
// The device.
ULONG HostRenderDeviceAddRef(HostRenderDevice* p_device);
ULONG HostRenderDeviceRelease(HostRenderDevice* p_device);
HRESULT HostRenderDeviceTestCooperativeLevel(HostRenderDevice* p_device);
UINT HostRenderDeviceGetAvailableTextureMem(HostRenderDevice* p_device);
HRESULT HostRenderDeviceReset(HostRenderDevice* p_device, D3DPRESENT_PARAMETERS* p_presentationParameters);
HRESULT HostRenderDevicePresent(
	HostRenderDevice* p_device,
	const RECT* p_sourceRect,
	const RECT* p_destinationRect,
	HWND p_destinationWindow,
	const RGNDATA* p_dirtyRegion
);
HRESULT HostRenderDeviceGetBackBuffer(
	HostRenderDevice* p_device,
	UINT p_backBuffer,
	D3DBACKBUFFER_TYPE p_type,
	HostRenderSurface** p_surface
);
HRESULT HostRenderDeviceCreateTexture(
	HostRenderDevice* p_device,
	UINT p_width,
	UINT p_height,
	UINT p_levels,
	DWORD p_usage,
	D3DFORMAT p_format,
	D3DPOOL p_pool,
	HostRenderTexture** p_texture
);
HRESULT HostRenderDeviceCreateCubeTexture(
	HostRenderDevice* p_device,
	UINT p_edgeLength,
	UINT p_levels,
	DWORD p_usage,
	D3DFORMAT p_format,
	D3DPOOL p_pool,
	HostRenderCubeTexture** p_texture
);
HRESULT HostRenderDeviceCreateVertexBuffer(
	HostRenderDevice* p_device,
	UINT p_length,
	DWORD p_usage,
	DWORD p_fvf,
	D3DPOOL p_pool,
	HostRenderVertexBuffer** p_buffer
);
HRESULT HostRenderDeviceCreateIndexBuffer(
	HostRenderDevice* p_device,
	UINT p_length,
	DWORD p_usage,
	D3DFORMAT p_format,
	D3DPOOL p_pool,
	HostRenderIndexBuffer** p_buffer
);
HRESULT HostRenderDeviceCreateImageSurface(
	HostRenderDevice* p_device,
	UINT p_width,
	UINT p_height,
	D3DFORMAT p_format,
	HostRenderSurface** p_surface
);
HRESULT HostRenderDeviceCopyRects(
	HostRenderDevice* p_device,
	HostRenderSurface* p_source,
	const RECT* p_sourceRects,
	UINT p_rectCount,
	HostRenderSurface* p_destination,
	const POINT* p_destinationPoints
);
HRESULT HostRenderDeviceUpdateTexture(
	HostRenderDevice* p_device,
	HostRenderBaseTexture* p_source,
	HostRenderBaseTexture* p_destination
);
HRESULT HostRenderDeviceGetFrontBuffer(HostRenderDevice* p_device, HostRenderSurface* p_destination);
HRESULT HostRenderDeviceSetRenderTarget(
	HostRenderDevice* p_device,
	HostRenderSurface* p_renderTarget,
	HostRenderSurface* p_depthStencil
);
HRESULT HostRenderDeviceGetRenderTarget(HostRenderDevice* p_device, HostRenderSurface** p_renderTarget);
HRESULT HostRenderDeviceGetDepthStencilSurface(HostRenderDevice* p_device, HostRenderSurface** p_depthStencil);
HRESULT HostRenderDeviceBeginScene(HostRenderDevice* p_device);
HRESULT HostRenderDeviceEndScene(HostRenderDevice* p_device);
HRESULT HostRenderDeviceClear(
	HostRenderDevice* p_device,
	DWORD p_count,
	const D3DRECT* p_rects,
	DWORD p_flags,
	D3DCOLOR p_color,
	float p_z,
	DWORD p_stencil
);
HRESULT HostRenderDeviceSetTransform(
	HostRenderDevice* p_device,
	D3DTRANSFORMSTATETYPE p_state,
	const D3DMATRIX* p_matrix
);
HRESULT HostRenderDeviceSetViewport(HostRenderDevice* p_device, const D3DVIEWPORT8* p_viewport);
HRESULT HostRenderDeviceSetMaterial(HostRenderDevice* p_device, const D3DMATERIAL8* p_material);
HRESULT HostRenderDeviceSetLight(HostRenderDevice* p_device, DWORD p_index, const D3DLIGHT8* p_light);
HRESULT HostRenderDeviceLightEnable(HostRenderDevice* p_device, DWORD p_index, BOOL p_enable);
HRESULT HostRenderDeviceSetRenderState(HostRenderDevice* p_device, D3DRENDERSTATETYPE p_state, DWORD p_value);
HRESULT HostRenderDeviceSetTexture(HostRenderDevice* p_device, DWORD p_stage, HostRenderBaseTexture* p_texture);
HRESULT HostRenderDeviceSetTextureStageState(
	HostRenderDevice* p_device,
	DWORD p_stage,
	D3DTEXTURESTAGESTATETYPE p_type,
	DWORD p_value
);
HRESULT HostRenderDeviceValidateDevice(HostRenderDevice* p_device, DWORD* p_passes);
HRESULT HostRenderDeviceDrawIndexedPrimitive(
	HostRenderDevice* p_device,
	D3DPRIMITIVETYPE p_type,
	UINT p_minIndex,
	UINT p_vertexCount,
	UINT p_startIndex,
	UINT p_primitiveCount
);
HRESULT HostRenderDeviceDrawPrimitiveUP(
	HostRenderDevice* p_device,
	D3DPRIMITIVETYPE p_type,
	UINT p_primitiveCount,
	const void* p_vertices,
	UINT p_stride
);
HRESULT HostRenderDeviceProcessVertices(
	HostRenderDevice* p_device,
	UINT p_sourceStart,
	UINT p_destinationIndex,
	UINT p_vertexCount,
	HostRenderVertexBuffer* p_destination,
	DWORD p_flags
);
// Direct3D 8 names the fixed-function vertex format (FVF) a "vertex shader".
HRESULT HostRenderDeviceSetVertexShader(HostRenderDevice* p_device, DWORD p_fvf);
HRESULT HostRenderDeviceSetStreamSource(
	HostRenderDevice* p_device,
	UINT p_stream,
	HostRenderVertexBuffer* p_buffer,
	UINT p_stride
);
HRESULT HostRenderDeviceSetIndices(HostRenderDevice* p_device, HostRenderIndexBuffer* p_buffer, UINT p_baseVertex);

// ---------------------------------------------------------------------------
// Textures.
ULONG HostRenderBaseTextureAddRef(HostRenderBaseTexture* p_texture);
ULONG HostRenderBaseTextureRelease(HostRenderBaseTexture* p_texture);
HRESULT HostRenderTextureGetSurfaceLevel(HostRenderTexture* p_texture, UINT p_level, HostRenderSurface** p_surface);
HRESULT HostRenderTextureAddDirtyRect(HostRenderTexture* p_texture, const RECT* p_rect);
HRESULT HostRenderCubeTextureGetCubeMapSurface(
	HostRenderCubeTexture* p_texture,
	D3DCUBEMAP_FACES p_face,
	UINT p_level,
	HostRenderSurface** p_surface
);
HRESULT HostRenderCubeTextureAddDirtyRect(
	HostRenderCubeTexture* p_texture,
	D3DCUBEMAP_FACES p_face,
	const RECT* p_rect
);

// Surfaces.
ULONG HostRenderSurfaceAddRef(HostRenderSurface* p_surface);
ULONG HostRenderSurfaceRelease(HostRenderSurface* p_surface);
HRESULT HostRenderSurfaceGetDesc(HostRenderSurface* p_surface, D3DSURFACE_DESC* p_description);
HRESULT HostRenderSurfaceLockRect(
	HostRenderSurface* p_surface,
	D3DLOCKED_RECT* p_locked,
	const RECT* p_rect,
	DWORD p_flags
);
HRESULT HostRenderSurfaceUnlockRect(HostRenderSurface* p_surface);
// D3DXLoadSurfaceFromSurface(destination, NULL, NULL, source, NULL, NULL,
// p_filter, p_colorKey): converts the whole source surface into the
// destination's format and size (the texture format conversion).
HRESULT HostRenderLoadSurfaceFromSurface(
	HostRenderSurface* p_destination,
	HostRenderSurface* p_source,
	DWORD p_filter,
	D3DCOLOR p_colorKey
);

// Vertex and index buffers.
ULONG HostRenderVertexBufferRelease(HostRenderVertexBuffer* p_buffer);
HRESULT HostRenderVertexBufferLock(
	HostRenderVertexBuffer* p_buffer,
	UINT p_offset,
	UINT p_size,
	BYTE** p_data,
	DWORD p_flags
);
HRESULT HostRenderVertexBufferUnlock(HostRenderVertexBuffer* p_buffer);
ULONG HostRenderIndexBufferRelease(HostRenderIndexBuffer* p_buffer);
HRESULT HostRenderIndexBufferLock(
	HostRenderIndexBuffer* p_buffer,
	UINT p_offset,
	UINT p_size,
	BYTE** p_data,
	DWORD p_flags
);
HRESULT HostRenderIndexBufferUnlock(HostRenderIndexBuffer* p_buffer);

#if LR2_HOST_RENDER_D3D8
// The Direct3D 8 backend only: the COM interface behind a device handle,
// for the code that has not moved onto this interface (the movie player,
// stage 6, and the fork's test hooks, whose back-buffer capture is
// Direct3D's).
IDirect3DDevice8* HostRenderD3D8Device(HostRenderDevice* p_device);
#endif

// ---------------------------------------------------------------------------
// The facade: Direct3D 8's method calls on the handles, forwarding to the
// functions above. Never constructed: the handles are what the backend
// hands out.

#define HOST_RENDER_HANDLE_CLASS(name)                                                                                 \
                                                                                                                       \
protected:                                                                                                             \
	name();                                                                                                            \
	name(const name&);                                                                                                 \
	~name();                                                                                                           \
                                                                                                                       \
public:

class HostRender {
	HOST_RENDER_HANDLE_CLASS(HostRender)
	ULONG AddRef() { return HostRenderAddRef(this); }
	ULONG Release() { return HostRenderRelease(this); }
	UINT GetAdapterCount() { return HostRenderGetAdapterCount(this); }
	HRESULT GetAdapterIdentifier(UINT p_adapter, DWORD p_flags, D3DADAPTER_IDENTIFIER8* p_identifier)
	{
		return HostRenderGetAdapterIdentifier(this, p_adapter, p_flags, p_identifier);
	}
	UINT GetAdapterModeCount(UINT p_adapter) { return HostRenderGetAdapterModeCount(this, p_adapter); }
	HRESULT EnumAdapterModes(UINT p_adapter, UINT p_mode, D3DDISPLAYMODE* p_displayMode)
	{
		return HostRenderEnumAdapterModes(this, p_adapter, p_mode, p_displayMode);
	}
	HRESULT GetAdapterDisplayMode(UINT p_adapter, D3DDISPLAYMODE* p_displayMode)
	{
		return HostRenderGetAdapterDisplayMode(this, p_adapter, p_displayMode);
	}
	HRESULT CheckDeviceFormat(
		UINT p_adapter,
		D3DDEVTYPE p_deviceType,
		D3DFORMAT p_adapterFormat,
		DWORD p_usage,
		D3DRESOURCETYPE p_resourceType,
		D3DFORMAT p_checkFormat
	)
	{
		return HostRenderCheckDeviceFormat(
			this,
			p_adapter,
			p_deviceType,
			p_adapterFormat,
			p_usage,
			p_resourceType,
			p_checkFormat
		);
	}
	HRESULT CheckDeviceMultiSampleType(
		UINT p_adapter,
		D3DDEVTYPE p_deviceType,
		D3DFORMAT p_surfaceFormat,
		BOOL p_windowed,
		D3DMULTISAMPLE_TYPE p_multiSampleType
	)
	{
		return HostRenderCheckDeviceMultiSampleType(
			this,
			p_adapter,
			p_deviceType,
			p_surfaceFormat,
			p_windowed,
			p_multiSampleType
		);
	}
	HRESULT GetDeviceCaps(UINT p_adapter, D3DDEVTYPE p_deviceType, D3DCAPS8* p_caps)
	{
		return HostRenderGetDeviceCaps(this, p_adapter, p_deviceType, p_caps);
	}
	HRESULT CreateDevice(
		UINT p_adapter,
		D3DDEVTYPE p_deviceType,
		HWND p_focusWindow,
		DWORD p_behaviorFlags,
		D3DPRESENT_PARAMETERS* p_presentationParameters,
		HostRenderDevice** p_device
	)
	{
		return HostRenderCreateDevice(
			this,
			p_adapter,
			p_deviceType,
			p_focusWindow,
			p_behaviorFlags,
			p_presentationParameters,
			p_device
		);
	}
};

class HostRenderDevice {
	HOST_RENDER_HANDLE_CLASS(HostRenderDevice)
	ULONG AddRef() { return HostRenderDeviceAddRef(this); }
	ULONG Release() { return HostRenderDeviceRelease(this); }
	HRESULT TestCooperativeLevel() { return HostRenderDeviceTestCooperativeLevel(this); }
	UINT GetAvailableTextureMem() { return HostRenderDeviceGetAvailableTextureMem(this); }
	HRESULT Reset(D3DPRESENT_PARAMETERS* p_presentationParameters)
	{
		return HostRenderDeviceReset(this, p_presentationParameters);
	}
	HRESULT Present(
		const RECT* p_sourceRect,
		const RECT* p_destinationRect,
		HWND p_destinationWindow,
		const RGNDATA* p_dirtyRegion
	)
	{
		return HostRenderDevicePresent(this, p_sourceRect, p_destinationRect, p_destinationWindow, p_dirtyRegion);
	}
	HRESULT GetBackBuffer(UINT p_backBuffer, D3DBACKBUFFER_TYPE p_type, HostRenderSurface** p_surface)
	{
		return HostRenderDeviceGetBackBuffer(this, p_backBuffer, p_type, p_surface);
	}
	HRESULT CreateTexture(
		UINT p_width,
		UINT p_height,
		UINT p_levels,
		DWORD p_usage,
		D3DFORMAT p_format,
		D3DPOOL p_pool,
		HostRenderTexture** p_texture
	)
	{
		return HostRenderDeviceCreateTexture(this, p_width, p_height, p_levels, p_usage, p_format, p_pool, p_texture);
	}
	HRESULT CreateCubeTexture(
		UINT p_edgeLength,
		UINT p_levels,
		DWORD p_usage,
		D3DFORMAT p_format,
		D3DPOOL p_pool,
		HostRenderCubeTexture** p_texture
	)
	{
		return HostRenderDeviceCreateCubeTexture(this, p_edgeLength, p_levels, p_usage, p_format, p_pool, p_texture);
	}
	HRESULT CreateVertexBuffer(
		UINT p_length,
		DWORD p_usage,
		DWORD p_fvf,
		D3DPOOL p_pool,
		HostRenderVertexBuffer** p_buffer
	)
	{
		return HostRenderDeviceCreateVertexBuffer(this, p_length, p_usage, p_fvf, p_pool, p_buffer);
	}
	HRESULT CreateIndexBuffer(
		UINT p_length,
		DWORD p_usage,
		D3DFORMAT p_format,
		D3DPOOL p_pool,
		HostRenderIndexBuffer** p_buffer
	)
	{
		return HostRenderDeviceCreateIndexBuffer(this, p_length, p_usage, p_format, p_pool, p_buffer);
	}
	HRESULT CreateImageSurface(UINT p_width, UINT p_height, D3DFORMAT p_format, HostRenderSurface** p_surface)
	{
		return HostRenderDeviceCreateImageSurface(this, p_width, p_height, p_format, p_surface);
	}
	HRESULT CopyRects(
		HostRenderSurface* p_source,
		const RECT* p_sourceRects,
		UINT p_rectCount,
		HostRenderSurface* p_destination,
		const POINT* p_destinationPoints
	)
	{
		return HostRenderDeviceCopyRects(
			this,
			p_source,
			p_sourceRects,
			p_rectCount,
			p_destination,
			p_destinationPoints
		);
	}
	HRESULT UpdateTexture(HostRenderBaseTexture* p_source, HostRenderBaseTexture* p_destination)
	{
		return HostRenderDeviceUpdateTexture(this, p_source, p_destination);
	}
	HRESULT GetFrontBuffer(HostRenderSurface* p_destination)
	{
		return HostRenderDeviceGetFrontBuffer(this, p_destination);
	}
	HRESULT SetRenderTarget(HostRenderSurface* p_renderTarget, HostRenderSurface* p_depthStencil)
	{
		return HostRenderDeviceSetRenderTarget(this, p_renderTarget, p_depthStencil);
	}
	HRESULT GetRenderTarget(HostRenderSurface** p_renderTarget)
	{
		return HostRenderDeviceGetRenderTarget(this, p_renderTarget);
	}
	HRESULT GetDepthStencilSurface(HostRenderSurface** p_depthStencil)
	{
		return HostRenderDeviceGetDepthStencilSurface(this, p_depthStencil);
	}
	HRESULT BeginScene() { return HostRenderDeviceBeginScene(this); }
	HRESULT EndScene() { return HostRenderDeviceEndScene(this); }
	HRESULT Clear(DWORD p_count, const D3DRECT* p_rects, DWORD p_flags, D3DCOLOR p_color, float p_z, DWORD p_stencil)
	{
		return HostRenderDeviceClear(this, p_count, p_rects, p_flags, p_color, p_z, p_stencil);
	}
	HRESULT SetTransform(D3DTRANSFORMSTATETYPE p_state, const D3DMATRIX* p_matrix)
	{
		return HostRenderDeviceSetTransform(this, p_state, p_matrix);
	}
	HRESULT SetViewport(const D3DVIEWPORT8* p_viewport) { return HostRenderDeviceSetViewport(this, p_viewport); }
	HRESULT SetMaterial(const D3DMATERIAL8* p_material) { return HostRenderDeviceSetMaterial(this, p_material); }
	HRESULT SetLight(DWORD p_index, const D3DLIGHT8* p_light)
	{
		return HostRenderDeviceSetLight(this, p_index, p_light);
	}
	HRESULT LightEnable(DWORD p_index, BOOL p_enable) { return HostRenderDeviceLightEnable(this, p_index, p_enable); }
	HRESULT SetRenderState(D3DRENDERSTATETYPE p_state, DWORD p_value)
	{
		return HostRenderDeviceSetRenderState(this, p_state, p_value);
	}
	HRESULT SetTexture(DWORD p_stage, HostRenderBaseTexture* p_texture)
	{
		return HostRenderDeviceSetTexture(this, p_stage, p_texture);
	}
	HRESULT SetTextureStageState(DWORD p_stage, D3DTEXTURESTAGESTATETYPE p_type, DWORD p_value)
	{
		return HostRenderDeviceSetTextureStageState(this, p_stage, p_type, p_value);
	}
	HRESULT ValidateDevice(DWORD* p_passes) { return HostRenderDeviceValidateDevice(this, p_passes); }
	HRESULT DrawIndexedPrimitive(
		D3DPRIMITIVETYPE p_type,
		UINT p_minIndex,
		UINT p_vertexCount,
		UINT p_startIndex,
		UINT p_primitiveCount
	)
	{
		return HostRenderDeviceDrawIndexedPrimitive(
			this,
			p_type,
			p_minIndex,
			p_vertexCount,
			p_startIndex,
			p_primitiveCount
		);
	}
	HRESULT DrawPrimitiveUP(D3DPRIMITIVETYPE p_type, UINT p_primitiveCount, const void* p_vertices, UINT p_stride)
	{
		return HostRenderDeviceDrawPrimitiveUP(this, p_type, p_primitiveCount, p_vertices, p_stride);
	}
	HRESULT ProcessVertices(
		UINT p_sourceStart,
		UINT p_destinationIndex,
		UINT p_vertexCount,
		HostRenderVertexBuffer* p_destination,
		DWORD p_flags
	)
	{
		return HostRenderDeviceProcessVertices(
			this,
			p_sourceStart,
			p_destinationIndex,
			p_vertexCount,
			p_destination,
			p_flags
		);
	}
	HRESULT SetVertexShader(DWORD p_fvf) { return HostRenderDeviceSetVertexShader(this, p_fvf); }
	HRESULT SetStreamSource(UINT p_stream, HostRenderVertexBuffer* p_buffer, UINT p_stride)
	{
		return HostRenderDeviceSetStreamSource(this, p_stream, p_buffer, p_stride);
	}
	HRESULT SetIndices(HostRenderIndexBuffer* p_buffer, UINT p_baseVertex)
	{
		return HostRenderDeviceSetIndices(this, p_buffer, p_baseVertex);
	}
};

class HostRenderBaseTexture {
	HOST_RENDER_HANDLE_CLASS(HostRenderBaseTexture)
	ULONG AddRef() { return HostRenderBaseTextureAddRef(this); }
	ULONG Release() { return HostRenderBaseTextureRelease(this); }
};

class HostRenderTexture : public HostRenderBaseTexture {
	HOST_RENDER_HANDLE_CLASS(HostRenderTexture)
	HRESULT GetSurfaceLevel(UINT p_level, HostRenderSurface** p_surface)
	{
		return HostRenderTextureGetSurfaceLevel(this, p_level, p_surface);
	}
	HRESULT AddDirtyRect(const RECT* p_rect) { return HostRenderTextureAddDirtyRect(this, p_rect); }
};

class HostRenderCubeTexture : public HostRenderBaseTexture {
	HOST_RENDER_HANDLE_CLASS(HostRenderCubeTexture)
	HRESULT GetCubeMapSurface(D3DCUBEMAP_FACES p_face, UINT p_level, HostRenderSurface** p_surface)
	{
		return HostRenderCubeTextureGetCubeMapSurface(this, p_face, p_level, p_surface);
	}
	HRESULT AddDirtyRect(D3DCUBEMAP_FACES p_face, const RECT* p_rect)
	{
		return HostRenderCubeTextureAddDirtyRect(this, p_face, p_rect);
	}
};

class HostRenderSurface {
	HOST_RENDER_HANDLE_CLASS(HostRenderSurface)
	ULONG AddRef() { return HostRenderSurfaceAddRef(this); }
	ULONG Release() { return HostRenderSurfaceRelease(this); }
	HRESULT GetDesc(D3DSURFACE_DESC* p_description) { return HostRenderSurfaceGetDesc(this, p_description); }
	HRESULT LockRect(D3DLOCKED_RECT* p_locked, const RECT* p_rect, DWORD p_flags)
	{
		return HostRenderSurfaceLockRect(this, p_locked, p_rect, p_flags);
	}
	HRESULT UnlockRect() { return HostRenderSurfaceUnlockRect(this); }
};

class HostRenderVertexBuffer {
	HOST_RENDER_HANDLE_CLASS(HostRenderVertexBuffer)
	ULONG Release() { return HostRenderVertexBufferRelease(this); }
	HRESULT Lock(UINT p_offset, UINT p_size, BYTE** p_data, DWORD p_flags)
	{
		return HostRenderVertexBufferLock(this, p_offset, p_size, p_data, p_flags);
	}
	HRESULT Unlock() { return HostRenderVertexBufferUnlock(this); }
};

class HostRenderIndexBuffer {
	HOST_RENDER_HANDLE_CLASS(HostRenderIndexBuffer)
	ULONG Release() { return HostRenderIndexBufferRelease(this); }
	HRESULT Lock(UINT p_offset, UINT p_size, BYTE** p_data, DWORD p_flags)
	{
		return HostRenderIndexBufferLock(this, p_offset, p_size, p_data, p_flags);
	}
	HRESULT Unlock() { return HostRenderIndexBufferUnlock(this); }
};

#undef HOST_RENDER_HANDLE_CLASS

#endif // LR2_HOSTRENDER_H
