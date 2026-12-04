// Host layer, Windows backend of the render interface (docs/platform-layer.md
// stage 5, docs/renderer-port.md; interface in platform/host/hostrender.h):
// Direct3D 8 itself. Each function is the call that the retail-matching
// build makes directly (render/...), with the same arguments; the handles
// are the COM interface pointers. Only compiled into portable builds
// (LR2_PLATFORM_LAYER) on Windows without SDL (LR2_HOST_RENDER_D3D8). The
// retail-matching build compiles this file to an empty object.
//
// With LR2_RENDER_TRACE=<file> in the environment (or an existing file
// lr2-render-trace.txt in the TEMP folder) the backend also records
// what the game asks of Direct3D (render states and texture-stage states
// with their values, vertex formats, the stage combinations drawn with,
// texture and buffer kinds, lock flags, primitive types) and writes the
// summary to that file every 300 frames and when the device is released:
// the inventory in docs/renderer-port.md was taken this way.
#include "portable.h"

#if LR2_PLATFORM_LAYER

#include "platform/host/hostconfig.h"

#if LR2_HOST_RENDER_D3D8

#include "d3dx8.h"
#include "platform/host/hostrender.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static IDirect3D8* HostD3D(HostRender* p_render)
{
	return reinterpret_cast<IDirect3D8*>(p_render);
}

static IDirect3DDevice8* HostD3DDevice(HostRenderDevice* p_device)
{
	return reinterpret_cast<IDirect3DDevice8*>(p_device);
}

static IDirect3DBaseTexture8* HostD3DBaseTexture(HostRenderBaseTexture* p_texture)
{
	return reinterpret_cast<IDirect3DBaseTexture8*>(p_texture);
}

static IDirect3DTexture8* HostD3DTexture(HostRenderTexture* p_texture)
{
	return reinterpret_cast<IDirect3DTexture8*>(p_texture);
}

static IDirect3DCubeTexture8* HostD3DCubeTexture(HostRenderCubeTexture* p_texture)
{
	return reinterpret_cast<IDirect3DCubeTexture8*>(p_texture);
}

static IDirect3DSurface8* HostD3DSurface(HostRenderSurface* p_surface)
{
	return reinterpret_cast<IDirect3DSurface8*>(p_surface);
}

static IDirect3DVertexBuffer8* HostD3DVertexBuffer(HostRenderVertexBuffer* p_buffer)
{
	return reinterpret_cast<IDirect3DVertexBuffer8*>(p_buffer);
}

static IDirect3DIndexBuffer8* HostD3DIndexBuffer(HostRenderIndexBuffer* p_buffer)
{
	return reinterpret_cast<IDirect3DIndexBuffer8*>(p_buffer);
}

IDirect3DDevice8* HostRenderD3D8Device(HostRenderDevice* p_device)
{
	return HostD3DDevice(p_device);
}

// ---------------------------------------------------------------------------
// The trace (LR2_RENDER_TRACE): sets of distinct values, written at the end.

#define HOST_TRACE_SET_SIZE 4096

struct HostTraceSet {
	const char* m_name;
	DWORD m_keys[HOST_TRACE_SET_SIZE][4];
	DWORD m_counts[HOST_TRACE_SET_SIZE];
	int m_used;
	int m_overflow;
};

struct HostTrace {
	char m_path[MAX_PATH];
	DWORD m_renderStates[256];
	DWORD m_stageStates[8][32];
	DWORD m_fvf;
	DWORD m_drawCount;
	DWORD m_presentCount;
	HostTraceSet m_sets[16];
};

enum HostTraceSetIndex {
	e_traceRenderState,
	e_traceStageState,
	e_traceFvf,
	e_traceDrawStages,
	e_traceDrawStates,
	e_traceTexture,
	e_traceCubeTexture,
	e_traceVertexBuffer,
	e_traceIndexBuffer,
	e_traceVertexLock,
	e_traceIndexLock,
	e_traceDraw,
	e_traceClear,
	e_traceTransform,
	e_traceLight,
	e_traceMisc,
	e_traceSetCount
};

static HostTrace* s_trace = NULL;
static int s_traceChecked = 0;

static void HostTraceStart()
{
	static const char* const s_names[e_traceSetCount] = {
		"render-state (state, value)",
		"texture-stage-state (stage, state, value)",
		"fvf (SetVertexShader)",
		"draw stages (stage, colorop|arg1<<8|arg2<<16, alphaop|arg1<<8|arg2<<16, texcoordindex|ttff<<8|texture<<16)",
		"draw states (fvf, "
		"lighting|fog<<1|alphatest<<2|blend<<3|specular<<4|colorvertex<<5|stencil<<6|zenable<<7|zwrite<<8, "
		"srcblend|destblend<<8|cull<<16|alphafunc<<24, fogtablemode|fogvertexmode<<8|zfunc<<16)",
		"CreateTexture (width, height, levels|usage<<8, format|pool<<16)",
		"CreateCubeTexture (edge, levels, usage, format|pool<<16)",
		"CreateVertexBuffer (length, usage, fvf, pool)",
		"CreateIndexBuffer (length, usage, format, pool)",
		"vertex buffer Lock (offset==0, size==0, flags)",
		"index buffer Lock (offset==0, size==0, flags)",
		"draw (call, primitive type, fvf)",
		"Clear (flags, color, z bits, stencil)",
		"SetTransform (state)",
		"SetLight (index, type, range>0, attenuation)",
		"other (what, a, b, c)"
	};
	char found[MAX_PATH];
	const char* path;
	int i;
	s_traceChecked = 1;
	path = getenv("LR2_RENDER_TRACE");
	if (path == NULL || path[0] == '\0') {
		// Or a file of that name in the temporary folder (the test runners
		// start the game through Explorer, which drops the environment but
		// keeps TMP/TEMP).
		const char* temp = getenv("TEMP");
		FILE* file;
		if (temp == NULL || strlen(temp) + 24 > sizeof(found)) {
			return;
		}
		sprintf(found, "%s\\lr2-render-trace.txt", temp);
		file = fopen(found, "r");
		if (file == NULL) {
			return;
		}
		fclose(file);
		path = found;
	}
	s_trace = (HostTrace*) calloc(1, sizeof(HostTrace));
	if (s_trace == NULL) {
		return;
	}
	strncpy(s_trace->m_path, path, sizeof(s_trace->m_path) - 1);
	for (i = 0; i < e_traceSetCount; ++i) {
		s_trace->m_sets[i].m_name = s_names[i];
	}
	for (i = 0; i < 256; ++i) {
		s_trace->m_renderStates[i] = 0xdeadbeef;
	}
	memset(s_trace->m_stageStates, 0xff, sizeof(s_trace->m_stageStates));
}

static void HostTraceAdd(int p_set, DWORD p_a, DWORD p_b, DWORD p_c, DWORD p_d)
{
	HostTraceSet* set;
	int i;
	if (s_trace == NULL) {
		return;
	}
	set = &s_trace->m_sets[p_set];
	for (i = 0; i < set->m_used; ++i) {
		if (set->m_keys[i][0] == p_a && set->m_keys[i][1] == p_b && set->m_keys[i][2] == p_c &&
			set->m_keys[i][3] == p_d) {
			++set->m_counts[i];
			return;
		}
	}
	if (set->m_used == HOST_TRACE_SET_SIZE) {
		++set->m_overflow;
		return;
	}
	set->m_keys[i][0] = p_a;
	set->m_keys[i][1] = p_b;
	set->m_keys[i][2] = p_c;
	set->m_keys[i][3] = p_d;
	set->m_counts[i] = 1;
	++set->m_used;
}

static DWORD HostTraceRs(D3DRENDERSTATETYPE p_state)
{
	return s_trace->m_renderStates[p_state];
}

static void HostTraceDraw(DWORD p_call, D3DPRIMITIVETYPE p_type)
{
	DWORD stage;
	DWORD flags;
	if (s_trace == NULL) {
		return;
	}
	++s_trace->m_drawCount;
	HostTraceAdd(e_traceDraw, p_call, p_type, s_trace->m_fvf, 0);
	for (stage = 0; stage < 4; ++stage) {
		DWORD* states = s_trace->m_stageStates[stage];
		HostTraceAdd(
			e_traceDrawStages,
			stage,
			states[D3DTSS_COLOROP] | (states[D3DTSS_COLORARG1] << 8) | (states[D3DTSS_COLORARG2] << 16),
			states[D3DTSS_ALPHAOP] | (states[D3DTSS_ALPHAARG1] << 8) | (states[D3DTSS_ALPHAARG2] << 16),
			(states[D3DTSS_TEXCOORDINDEX] & 0xff) | ((states[D3DTSS_TEXTURETRANSFORMFLAGS] & 0xff) << 8) |
				((states[0] & 0xff) << 16)
		);
		if (states[D3DTSS_COLOROP] == D3DTOP_DISABLE) {
			break;
		}
	}
	flags = (HostTraceRs(D3DRS_LIGHTING) & 1) | ((HostTraceRs(D3DRS_FOGENABLE) & 1) << 1) |
			((HostTraceRs(D3DRS_ALPHATESTENABLE) & 1) << 2) | ((HostTraceRs(D3DRS_ALPHABLENDENABLE) & 1) << 3) |
			((HostTraceRs(D3DRS_SPECULARENABLE) & 1) << 4) | ((HostTraceRs(D3DRS_COLORVERTEX) & 1) << 5) |
			((HostTraceRs(D3DRS_STENCILENABLE) & 1) << 6) | ((HostTraceRs(D3DRS_ZENABLE) & 1) << 7) |
			((HostTraceRs(D3DRS_ZWRITEENABLE) & 1) << 8);
	HostTraceAdd(
		e_traceDrawStates,
		s_trace->m_fvf,
		flags,
		(HostTraceRs(D3DRS_SRCBLEND) & 0xff) | ((HostTraceRs(D3DRS_DESTBLEND) & 0xff) << 8) |
			((HostTraceRs(D3DRS_CULLMODE) & 0xff) << 16) | ((HostTraceRs(D3DRS_ALPHAFUNC) & 0xff) << 24),
		(HostTraceRs(D3DRS_FOGTABLEMODE) & 0xff) | ((HostTraceRs(D3DRS_FOGVERTEXMODE) & 0xff) << 8) |
			((HostTraceRs(D3DRS_ZFUNC) & 0xff) << 16)
	);
}

static void HostTraceWrite(int p_final)
{
	FILE* file;
	int i;
	int j;
	if (s_trace == NULL) {
		return;
	}
	file = fopen(s_trace->m_path, "w");
	if (file != NULL) {
		fprintf(
			file,
			"# LR2 render trace: %lu draws, %lu frames\n",
			(unsigned long) s_trace->m_drawCount,
			(unsigned long) s_trace->m_presentCount
		);
		for (i = 0; i < e_traceSetCount; ++i) {
			HostTraceSet* set = &s_trace->m_sets[i];
			fprintf(file, "[%s] %d distinct%s\n", set->m_name, set->m_used, set->m_overflow ? " (overflow)" : "");
			for (j = 0; j < set->m_used; ++j) {
				fprintf(
					file,
					"0x%lx 0x%lx 0x%lx 0x%lx : %lu\n",
					(unsigned long) set->m_keys[j][0],
					(unsigned long) set->m_keys[j][1],
					(unsigned long) set->m_keys[j][2],
					(unsigned long) set->m_keys[j][3],
					(unsigned long) set->m_counts[j]
				);
			}
		}
		fclose(file);
	}
	if (p_final) {
		free(s_trace);
		s_trace = NULL;
	}
}

// ---------------------------------------------------------------------------
// The Direct3D object.

HostRender* HostRenderCreate(UINT p_sdkVersion)
{
	if (!s_traceChecked) {
		HostTraceStart();
	}
	return reinterpret_cast<HostRender*>(Direct3DCreate8(p_sdkVersion));
}

ULONG HostRenderAddRef(HostRender* p_render)
{
	return HostD3D(p_render)->AddRef();
}

ULONG HostRenderRelease(HostRender* p_render)
{
	return HostD3D(p_render)->Release();
}

UINT HostRenderGetAdapterCount(HostRender* p_render)
{
	return HostD3D(p_render)->GetAdapterCount();
}

HRESULT HostRenderGetAdapterIdentifier(
	HostRender* p_render,
	UINT p_adapter,
	DWORD p_flags,
	D3DADAPTER_IDENTIFIER8* p_identifier
)
{
	return HostD3D(p_render)->GetAdapterIdentifier(p_adapter, p_flags, p_identifier);
}

UINT HostRenderGetAdapterModeCount(HostRender* p_render, UINT p_adapter)
{
	return HostD3D(p_render)->GetAdapterModeCount(p_adapter);
}

HRESULT HostRenderEnumAdapterModes(HostRender* p_render, UINT p_adapter, UINT p_mode, D3DDISPLAYMODE* p_displayMode)
{
	return HostD3D(p_render)->EnumAdapterModes(p_adapter, p_mode, p_displayMode);
}

HRESULT HostRenderGetAdapterDisplayMode(HostRender* p_render, UINT p_adapter, D3DDISPLAYMODE* p_displayMode)
{
	return HostD3D(p_render)->GetAdapterDisplayMode(p_adapter, p_displayMode);
}

HRESULT HostRenderCheckDeviceFormat(
	HostRender* p_render,
	UINT p_adapter,
	D3DDEVTYPE p_deviceType,
	D3DFORMAT p_adapterFormat,
	DWORD p_usage,
	D3DRESOURCETYPE p_resourceType,
	D3DFORMAT p_checkFormat
)
{
	HRESULT result =
		HostD3D(p_render)
			->CheckDeviceFormat(p_adapter, p_deviceType, p_adapterFormat, p_usage, p_resourceType, p_checkFormat);
	HostTraceAdd(e_traceMisc, 1, p_usage | (p_resourceType << 24), p_checkFormat, result == D3D_OK);
	return result;
}

HRESULT HostRenderCheckDeviceMultiSampleType(
	HostRender* p_render,
	UINT p_adapter,
	D3DDEVTYPE p_deviceType,
	D3DFORMAT p_surfaceFormat,
	BOOL p_windowed,
	D3DMULTISAMPLE_TYPE p_multiSampleType
)
{
	return HostD3D(p_render)
		->CheckDeviceMultiSampleType(p_adapter, p_deviceType, p_surfaceFormat, p_windowed, p_multiSampleType);
}

HRESULT HostRenderGetDeviceCaps(HostRender* p_render, UINT p_adapter, D3DDEVTYPE p_deviceType, D3DCAPS8* p_caps)
{
	return HostD3D(p_render)->GetDeviceCaps(p_adapter, p_deviceType, p_caps);
}

HRESULT HostRenderCreateDevice(
	HostRender* p_render,
	UINT p_adapter,
	D3DDEVTYPE p_deviceType,
	HWND p_focusWindow,
	DWORD p_behaviorFlags,
	D3DPRESENT_PARAMETERS* p_presentationParameters,
	HostRenderDevice** p_device
)
{
	HRESULT result = HostD3D(p_render)->CreateDevice(
		p_adapter,
		p_deviceType,
		p_focusWindow,
		p_behaviorFlags,
		p_presentationParameters,
		reinterpret_cast<IDirect3DDevice8**>(p_device)
	);
	HostTraceAdd(
		e_traceMisc,
		2,
		p_behaviorFlags,
		p_presentationParameters->BackBufferFormat | (p_presentationParameters->AutoDepthStencilFormat << 16),
		p_presentationParameters->Windowed | (p_presentationParameters->SwapEffect << 8) |
			(p_presentationParameters->MultiSampleType << 16) | (p_presentationParameters->BackBufferCount << 24)
	);
	return result;
}

// ---------------------------------------------------------------------------
// The device.

ULONG HostRenderDeviceAddRef(HostRenderDevice* p_device)
{
	return HostD3DDevice(p_device)->AddRef();
}

ULONG HostRenderDeviceRelease(HostRenderDevice* p_device)
{
	ULONG count = HostD3DDevice(p_device)->Release();
	if (count == 0) {
		HostTraceWrite(1);
	}
	return count;
}

HRESULT HostRenderDeviceTestCooperativeLevel(HostRenderDevice* p_device)
{
	return HostD3DDevice(p_device)->TestCooperativeLevel();
}

UINT HostRenderDeviceGetAvailableTextureMem(HostRenderDevice* p_device)
{
	return HostD3DDevice(p_device)->GetAvailableTextureMem();
}

HRESULT HostRenderDeviceReset(HostRenderDevice* p_device, D3DPRESENT_PARAMETERS* p_presentationParameters)
{
	HostTraceAdd(e_traceMisc, 3, 0, 0, 0);
	return HostD3DDevice(p_device)->Reset(p_presentationParameters);
}

HRESULT HostRenderDevicePresent(
	HostRenderDevice* p_device,
	const RECT* p_sourceRect,
	const RECT* p_destinationRect,
	HWND p_destinationWindow,
	const RGNDATA* p_dirtyRegion
)
{
	if (s_trace != NULL && ++s_trace->m_presentCount % 300 == 0) {
		HostTraceWrite(0);
	}
	return HostD3DDevice(p_device)->Present(p_sourceRect, p_destinationRect, p_destinationWindow, p_dirtyRegion);
}

HRESULT HostRenderDeviceGetBackBuffer(
	HostRenderDevice* p_device,
	UINT p_backBuffer,
	D3DBACKBUFFER_TYPE p_type,
	HostRenderSurface** p_surface
)
{
	return HostD3DDevice(p_device)
		->GetBackBuffer(p_backBuffer, p_type, reinterpret_cast<IDirect3DSurface8**>(p_surface));
}

HRESULT HostRenderDeviceCreateTexture(
	HostRenderDevice* p_device,
	UINT p_width,
	UINT p_height,
	UINT p_levels,
	DWORD p_usage,
	D3DFORMAT p_format,
	D3DPOOL p_pool,
	HostRenderTexture** p_texture
)
{
	HostTraceAdd(e_traceTexture, p_width, p_height, p_levels | (p_usage << 8), p_format | (p_pool << 16));
	return HostD3DDevice(p_device)->CreateTexture(
		p_width,
		p_height,
		p_levels,
		p_usage,
		p_format,
		p_pool,
		reinterpret_cast<IDirect3DTexture8**>(p_texture)
	);
}

HRESULT HostRenderDeviceCreateCubeTexture(
	HostRenderDevice* p_device,
	UINT p_edgeLength,
	UINT p_levels,
	DWORD p_usage,
	D3DFORMAT p_format,
	D3DPOOL p_pool,
	HostRenderCubeTexture** p_texture
)
{
	HostTraceAdd(e_traceCubeTexture, p_edgeLength, p_levels, p_usage, p_format | (p_pool << 16));
	return HostD3DDevice(p_device)->CreateCubeTexture(
		p_edgeLength,
		p_levels,
		p_usage,
		p_format,
		p_pool,
		reinterpret_cast<IDirect3DCubeTexture8**>(p_texture)
	);
}

HRESULT HostRenderDeviceCreateVertexBuffer(
	HostRenderDevice* p_device,
	UINT p_length,
	DWORD p_usage,
	DWORD p_fvf,
	D3DPOOL p_pool,
	HostRenderVertexBuffer** p_buffer
)
{
	HostTraceAdd(e_traceVertexBuffer, p_length, p_usage, p_fvf, p_pool);
	return HostD3DDevice(p_device)
		->CreateVertexBuffer(p_length, p_usage, p_fvf, p_pool, reinterpret_cast<IDirect3DVertexBuffer8**>(p_buffer));
}

HRESULT HostRenderDeviceCreateIndexBuffer(
	HostRenderDevice* p_device,
	UINT p_length,
	DWORD p_usage,
	D3DFORMAT p_format,
	D3DPOOL p_pool,
	HostRenderIndexBuffer** p_buffer
)
{
	HostTraceAdd(e_traceIndexBuffer, p_length, p_usage, p_format, p_pool);
	return HostD3DDevice(p_device)
		->CreateIndexBuffer(p_length, p_usage, p_format, p_pool, reinterpret_cast<IDirect3DIndexBuffer8**>(p_buffer));
}

HRESULT HostRenderDeviceCreateImageSurface(
	HostRenderDevice* p_device,
	UINT p_width,
	UINT p_height,
	D3DFORMAT p_format,
	HostRenderSurface** p_surface
)
{
	HostTraceAdd(e_traceMisc, 4, p_format, 0, 0);
	return HostD3DDevice(p_device)
		->CreateImageSurface(p_width, p_height, p_format, reinterpret_cast<IDirect3DSurface8**>(p_surface));
}

HRESULT HostRenderDeviceCopyRects(
	HostRenderDevice* p_device,
	HostRenderSurface* p_source,
	const RECT* p_sourceRects,
	UINT p_rectCount,
	HostRenderSurface* p_destination,
	const POINT* p_destinationPoints
)
{
	return HostD3DDevice(p_device)->CopyRects(
		HostD3DSurface(p_source),
		p_sourceRects,
		p_rectCount,
		HostD3DSurface(p_destination),
		p_destinationPoints
	);
}

HRESULT HostRenderDeviceUpdateTexture(
	HostRenderDevice* p_device,
	HostRenderBaseTexture* p_source,
	HostRenderBaseTexture* p_destination
)
{
	HostTraceAdd(e_traceMisc, 5, 0, 0, 0);
	return HostD3DDevice(p_device)->UpdateTexture(HostD3DBaseTexture(p_source), HostD3DBaseTexture(p_destination));
}

HRESULT HostRenderDeviceGetFrontBuffer(HostRenderDevice* p_device, HostRenderSurface* p_destination)
{
	HostTraceAdd(e_traceMisc, 6, 0, 0, 0);
	return HostD3DDevice(p_device)->GetFrontBuffer(HostD3DSurface(p_destination));
}

HRESULT HostRenderDeviceSetRenderTarget(
	HostRenderDevice* p_device,
	HostRenderSurface* p_renderTarget,
	HostRenderSurface* p_depthStencil
)
{
	HostTraceAdd(e_traceMisc, 7, p_depthStencil != NULL, 0, 0);
	return HostD3DDevice(p_device)->SetRenderTarget(HostD3DSurface(p_renderTarget), HostD3DSurface(p_depthStencil));
}

HRESULT HostRenderDeviceGetRenderTarget(HostRenderDevice* p_device, HostRenderSurface** p_renderTarget)
{
	return HostD3DDevice(p_device)->GetRenderTarget(reinterpret_cast<IDirect3DSurface8**>(p_renderTarget));
}

HRESULT HostRenderDeviceGetDepthStencilSurface(HostRenderDevice* p_device, HostRenderSurface** p_depthStencil)
{
	return HostD3DDevice(p_device)->GetDepthStencilSurface(reinterpret_cast<IDirect3DSurface8**>(p_depthStencil));
}

HRESULT HostRenderDeviceBeginScene(HostRenderDevice* p_device)
{
	return HostD3DDevice(p_device)->BeginScene();
}

HRESULT HostRenderDeviceEndScene(HostRenderDevice* p_device)
{
	return HostD3DDevice(p_device)->EndScene();
}

HRESULT HostRenderDeviceClear(
	HostRenderDevice* p_device,
	DWORD p_count,
	const D3DRECT* p_rects,
	DWORD p_flags,
	D3DCOLOR p_color,
	float p_z,
	DWORD p_stencil
)
{
	if (s_trace != NULL) {
		DWORD zBits;
		memcpy(&zBits, &p_z, sizeof(zBits));
		HostTraceAdd(e_traceClear, p_flags | (p_count << 16), p_color, zBits, p_stencil);
	}
	return HostD3DDevice(p_device)->Clear(p_count, p_rects, p_flags, p_color, p_z, p_stencil);
}

HRESULT HostRenderDeviceSetTransform(
	HostRenderDevice* p_device,
	D3DTRANSFORMSTATETYPE p_state,
	const D3DMATRIX* p_matrix
)
{
	HostTraceAdd(e_traceTransform, p_state, 0, 0, 0);
	return HostD3DDevice(p_device)->SetTransform(p_state, p_matrix);
}

HRESULT HostRenderDeviceSetViewport(HostRenderDevice* p_device, const D3DVIEWPORT8* p_viewport)
{
	return HostD3DDevice(p_device)->SetViewport(p_viewport);
}

HRESULT HostRenderDeviceSetMaterial(HostRenderDevice* p_device, const D3DMATERIAL8* p_material)
{
	return HostD3DDevice(p_device)->SetMaterial(p_material);
}

HRESULT HostRenderDeviceSetLight(HostRenderDevice* p_device, DWORD p_index, const D3DLIGHT8* p_light)
{
	if (s_trace != NULL) {
		DWORD attenuation;
		memcpy(&attenuation, &p_light->Attenuation1, sizeof(attenuation));
		HostTraceAdd(e_traceLight, p_index, p_light->Type, p_light->Range > 0.0f, attenuation);
	}
	return HostD3DDevice(p_device)->SetLight(p_index, p_light);
}

HRESULT HostRenderDeviceLightEnable(HostRenderDevice* p_device, DWORD p_index, BOOL p_enable)
{
	return HostD3DDevice(p_device)->LightEnable(p_index, p_enable);
}

HRESULT HostRenderDeviceSetRenderState(HostRenderDevice* p_device, D3DRENDERSTATETYPE p_state, DWORD p_value)
{
	if (s_trace != NULL) {
		HostTraceAdd(
			e_traceRenderState,
			p_state,
			p_state == D3DRS_FOGSTART || p_state == D3DRS_FOGEND ? 0 : p_value,
			0,
			0
		);
		if ((DWORD) p_state < 256) {
			s_trace->m_renderStates[p_state] = p_value;
		}
	}
	return HostD3DDevice(p_device)->SetRenderState(p_state, p_value);
}

HRESULT HostRenderDeviceSetTexture(HostRenderDevice* p_device, DWORD p_stage, HostRenderBaseTexture* p_texture)
{
	if (s_trace != NULL && p_stage < 8) {
		// Word 0 of the stage's record (unused by Direct3D's numbering) holds
		// the kind of texture bound: 0 none, 1 texture, 2 cube texture.
		DWORD kind = 0;
		if (p_texture != NULL) {
			kind = HostD3DBaseTexture(p_texture)->GetType() == D3DRTYPE_CUBETEXTURE ? 2 : 1;
		}
		s_trace->m_stageStates[p_stage][0] = kind;
	}
	return HostD3DDevice(p_device)->SetTexture(p_stage, HostD3DBaseTexture(p_texture));
}

HRESULT HostRenderDeviceSetTextureStageState(
	HostRenderDevice* p_device,
	DWORD p_stage,
	D3DTEXTURESTAGESTATETYPE p_type,
	DWORD p_value
)
{
	if (s_trace != NULL) {
		HostTraceAdd(e_traceStageState, p_stage, p_type, p_type == D3DTSS_BUMPENVMAT00 ? 0 : p_value, 0);
		if (p_stage < 8 && (DWORD) p_type < 32) {
			s_trace->m_stageStates[p_stage][p_type] = p_value;
		}
	}
	return HostD3DDevice(p_device)->SetTextureStageState(p_stage, p_type, p_value);
}

HRESULT HostRenderDeviceValidateDevice(HostRenderDevice* p_device, DWORD* p_passes)
{
	HRESULT result = HostD3DDevice(p_device)->ValidateDevice(p_passes);
	HostTraceAdd(e_traceMisc, 8, (DWORD) result, *p_passes, 0);
	return result;
}

HRESULT HostRenderDeviceDrawIndexedPrimitive(
	HostRenderDevice* p_device,
	D3DPRIMITIVETYPE p_type,
	UINT p_minIndex,
	UINT p_vertexCount,
	UINT p_startIndex,
	UINT p_primitiveCount
)
{
	HostTraceDraw(1, p_type);
	return HostD3DDevice(p_device)
		->DrawIndexedPrimitive(p_type, p_minIndex, p_vertexCount, p_startIndex, p_primitiveCount);
}

HRESULT HostRenderDeviceDrawPrimitiveUP(
	HostRenderDevice* p_device,
	D3DPRIMITIVETYPE p_type,
	UINT p_primitiveCount,
	const void* p_vertices,
	UINT p_stride
)
{
	HostTraceDraw(2, p_type);
	return HostD3DDevice(p_device)->DrawPrimitiveUP(p_type, p_primitiveCount, p_vertices, p_stride);
}

HRESULT HostRenderDeviceProcessVertices(
	HostRenderDevice* p_device,
	UINT p_sourceStart,
	UINT p_destinationIndex,
	UINT p_vertexCount,
	HostRenderVertexBuffer* p_destination,
	DWORD p_flags
)
{
	HostTraceAdd(e_traceMisc, 9, p_flags, s_trace != NULL ? s_trace->m_fvf : 0, 0);
	return HostD3DDevice(p_device)->ProcessVertices(
		p_sourceStart,
		p_destinationIndex,
		p_vertexCount,
		HostD3DVertexBuffer(p_destination),
		p_flags
	);
}

HRESULT HostRenderDeviceSetVertexShader(HostRenderDevice* p_device, DWORD p_fvf)
{
	if (s_trace != NULL) {
		s_trace->m_fvf = p_fvf;
		HostTraceAdd(e_traceFvf, p_fvf, 0, 0, 0);
	}
	return HostD3DDevice(p_device)->SetVertexShader(p_fvf);
}

HRESULT HostRenderDeviceSetStreamSource(
	HostRenderDevice* p_device,
	UINT p_stream,
	HostRenderVertexBuffer* p_buffer,
	UINT p_stride
)
{
	HostTraceAdd(e_traceMisc, 10, p_stream, p_stride, s_trace != NULL ? s_trace->m_fvf : 0);
	return HostD3DDevice(p_device)->SetStreamSource(p_stream, HostD3DVertexBuffer(p_buffer), p_stride);
}

HRESULT HostRenderDeviceSetIndices(HostRenderDevice* p_device, HostRenderIndexBuffer* p_buffer, UINT p_baseVertex)
{
	return HostD3DDevice(p_device)->SetIndices(HostD3DIndexBuffer(p_buffer), p_baseVertex);
}

// ---------------------------------------------------------------------------
// Textures and surfaces.

ULONG HostRenderBaseTextureAddRef(HostRenderBaseTexture* p_texture)
{
	return HostD3DBaseTexture(p_texture)->AddRef();
}

ULONG HostRenderBaseTextureRelease(HostRenderBaseTexture* p_texture)
{
	return HostD3DBaseTexture(p_texture)->Release();
}

HRESULT HostRenderTextureGetSurfaceLevel(HostRenderTexture* p_texture, UINT p_level, HostRenderSurface** p_surface)
{
	return HostD3DTexture(p_texture)->GetSurfaceLevel(p_level, reinterpret_cast<IDirect3DSurface8**>(p_surface));
}

HRESULT HostRenderTextureAddDirtyRect(HostRenderTexture* p_texture, const RECT* p_rect)
{
	return HostD3DTexture(p_texture)->AddDirtyRect(p_rect);
}

HRESULT HostRenderCubeTextureGetCubeMapSurface(
	HostRenderCubeTexture* p_texture,
	D3DCUBEMAP_FACES p_face,
	UINT p_level,
	HostRenderSurface** p_surface
)
{
	return HostD3DCubeTexture(p_texture)
		->GetCubeMapSurface(p_face, p_level, reinterpret_cast<IDirect3DSurface8**>(p_surface));
}

HRESULT HostRenderCubeTextureAddDirtyRect(HostRenderCubeTexture* p_texture, D3DCUBEMAP_FACES p_face, const RECT* p_rect)
{
	return HostD3DCubeTexture(p_texture)->AddDirtyRect(p_face, p_rect);
}

ULONG HostRenderSurfaceAddRef(HostRenderSurface* p_surface)
{
	return HostD3DSurface(p_surface)->AddRef();
}

ULONG HostRenderSurfaceRelease(HostRenderSurface* p_surface)
{
	return HostD3DSurface(p_surface)->Release();
}

HRESULT HostRenderSurfaceGetDesc(HostRenderSurface* p_surface, D3DSURFACE_DESC* p_description)
{
	return HostD3DSurface(p_surface)->GetDesc(p_description);
}

HRESULT HostRenderSurfaceLockRect(
	HostRenderSurface* p_surface,
	D3DLOCKED_RECT* p_locked,
	const RECT* p_rect,
	DWORD p_flags
)
{
	HostTraceAdd(e_traceMisc, 11, p_rect != NULL, p_flags, 0);
	return HostD3DSurface(p_surface)->LockRect(p_locked, p_rect, p_flags);
}

HRESULT HostRenderSurfaceUnlockRect(HostRenderSurface* p_surface)
{
	return HostD3DSurface(p_surface)->UnlockRect();
}

HRESULT HostRenderLoadSurfaceFromSurface(
	HostRenderSurface* p_destination,
	HostRenderSurface* p_source,
	DWORD p_filter,
	D3DCOLOR p_colorKey
)
{
	if (s_trace != NULL) {
		D3DSURFACE_DESC source;
		D3DSURFACE_DESC destination;
		HostD3DSurface(p_source)->GetDesc(&source);
		HostD3DSurface(p_destination)->GetDesc(&destination);
		HostTraceAdd(e_traceMisc, 12, source.Format, destination.Format, p_filter);
	}
	return D3DXLoadSurfaceFromSurface(
		HostD3DSurface(p_destination),
		NULL,
		NULL,
		HostD3DSurface(p_source),
		NULL,
		NULL,
		p_filter,
		p_colorKey
	);
}

// ---------------------------------------------------------------------------
// Vertex and index buffers.

ULONG HostRenderVertexBufferRelease(HostRenderVertexBuffer* p_buffer)
{
	return HostD3DVertexBuffer(p_buffer)->Release();
}

HRESULT HostRenderVertexBufferLock(
	HostRenderVertexBuffer* p_buffer,
	UINT p_offset,
	UINT p_size,
	BYTE** p_data,
	DWORD p_flags
)
{
	HostTraceAdd(e_traceVertexLock, p_offset == 0, p_size == 0, p_flags, 0);
	return HostD3DVertexBuffer(p_buffer)->Lock(p_offset, p_size, p_data, p_flags);
}

HRESULT HostRenderVertexBufferUnlock(HostRenderVertexBuffer* p_buffer)
{
	return HostD3DVertexBuffer(p_buffer)->Unlock();
}

ULONG HostRenderIndexBufferRelease(HostRenderIndexBuffer* p_buffer)
{
	return HostD3DIndexBuffer(p_buffer)->Release();
}

HRESULT HostRenderIndexBufferLock(
	HostRenderIndexBuffer* p_buffer,
	UINT p_offset,
	UINT p_size,
	BYTE** p_data,
	DWORD p_flags
)
{
	HostTraceAdd(e_traceIndexLock, p_offset == 0, p_size == 0, p_flags, 0);
	return HostD3DIndexBuffer(p_buffer)->Lock(p_offset, p_size, p_data, p_flags);
}

HRESULT HostRenderIndexBufferUnlock(HostRenderIndexBuffer* p_buffer)
{
	return HostD3DIndexBuffer(p_buffer)->Unlock();
}

#endif // LR2_HOST_RENDER_D3D8

#endif // LR2_PLATFORM_LAYER
