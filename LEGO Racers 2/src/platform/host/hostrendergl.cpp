// Host layer, OpenGL 2.1 / OpenGL ES 2.0 backend of the render interface
// (platform/host/hostrender.h; design in docs/renderer-port.md, section 3).
// Used when LR2_HOST_RENDER_D3D8 is 0, with the SDL2 application backend
// (hostappsdl.cpp creates the window with SDL_WINDOW_OPENGL; the game's
// HWND is the SDL_Window pointer).
//
// SKELETON (stage 5, part 1): the objects, the adapter, caps and format
// answers, the context, clears, viewports, transforms, the depth / blend /
// cull / stencil state, vertex and index buffers in CPU memory and draws of
// UNTEXTURED triangles (vertex colour, or white) with one program, present,
// and the back-buffer read-back for captures. Not yet: the generated
// fixed-function programs (texture stages, lighting, fog, alpha test),
// GL textures, render targets, display modes. Every call the game makes is
// answered so that the game runs its normal path on it.
#include "portable.h"

#if LR2_PLATFORM_LAYER

#include "platform/host/hostconfig.h"

#if LR2_HOST_SDL && !LR2_HOST_RENDER_D3D8

#include "hostgl.h"
#include "platform/host/hostrender.h"

#include <SDL.h>
#include <stdlib.h>
#include <string.h>

// ---------------------------------------------------------------------------
// Objects. The handles the game holds point at these.

enum GlSurfaceKind {
	e_glSurfaceLevel,      // a level (or cube face level) of a texture
	e_glSurfaceImage,      // CreateImageSurface: CPU memory only
	e_glSurfaceBackBuffer, // the window's colour buffer
	e_glSurfaceDepth       // the window's depth-stencil buffer
};

struct GlTexture;

struct GlSurface {
	LegoU32 m_refs;
	GlSurfaceKind m_kind;
	GlTexture* m_texture; // levels: the owner (holds the references)
	D3DFORMAT m_format;
	UINT m_width;
	UINT m_height;
	UINT m_pitch;
	BYTE* m_bits;
};

struct GlTexture {
	LegoU32 m_refs;
	LegoBool32 m_cube;
	D3DFORMAT m_format;
	D3DPOOL m_pool;
	UINT m_levels;
	UINT m_faces;
	GlSurface* m_surfaces; // m_faces * m_levels, face-major
};

struct GlBuffer {
	LegoU32 m_refs;
	UINT m_length;
	DWORD m_usage;
	DWORD m_format; // FVF (vertex buffers) or D3DFORMAT (index buffers)
	BYTE* m_bits;
};

struct GlRender {
	LegoU32 m_refs;
};

struct GlDevice {
	LegoU32 m_refs;
	SDL_Window* m_window;
	SDL_GLContext m_context;
	HostGlFunctions m_gl;
	D3DPRESENT_PARAMETERS m_parameters;
	GLuint m_program;
	GLint m_matrixLocation;
	GLint m_viewportLocation;
	GLint m_pretransformedLocation;

	DWORD m_renderStates[256];
	DWORD m_stageStates[8][32];
	D3DMATRIX m_world;
	D3DMATRIX m_view;
	D3DMATRIX m_projection;
	D3DMATRIX m_textureTransforms[8];
	D3DVIEWPORT8 m_viewport;
	D3DMATERIAL8 m_material;
	D3DLIGHT8 m_lights[8];
	BOOL m_lightEnabled[8];
	GlTexture* m_textures[8];
	DWORD m_fvf;
	GlBuffer* m_stream;
	UINT m_streamStride;
	GlBuffer* m_indices;
	UINT m_baseVertex;
	GlSurface m_backBuffer;
	GlSurface m_depthBuffer;
};

// The attribute slots of the program.
#define GL_ATTRIBUTE_POSITION 0
#define GL_ATTRIBUTE_COLOR 1

static GlRender* GlRenderOf(HostRender* p_render)
{
	return reinterpret_cast<GlRender*>(p_render);
}

static GlDevice* GlDeviceOf(HostRenderDevice* p_device)
{
	return reinterpret_cast<GlDevice*>(p_device);
}

static GlTexture* GlTextureOf(HostRenderBaseTexture* p_texture)
{
	return reinterpret_cast<GlTexture*>(p_texture);
}

static GlSurface* GlSurfaceOf(HostRenderSurface* p_surface)
{
	return reinterpret_cast<GlSurface*>(p_surface);
}

static GlBuffer* GlVertexBufferOf(HostRenderVertexBuffer* p_buffer)
{
	return reinterpret_cast<GlBuffer*>(p_buffer);
}

static GlBuffer* GlIndexBufferOf(HostRenderIndexBuffer* p_buffer)
{
	return reinterpret_cast<GlBuffer*>(p_buffer);
}

// ---------------------------------------------------------------------------
// Formats.

static UINT GlBytesPerPixel(D3DFORMAT p_format)
{
	switch (p_format) {
	case D3DFMT_A8R8G8B8:
	case D3DFMT_X8R8G8B8:
		return 4;
	case D3DFMT_R5G6B5:
	case D3DFMT_X1R5G5B5:
	case D3DFMT_A1R5G5B5:
	case D3DFMT_A4R4G4B4:
	case D3DFMT_X4R4G4B4:
		return 2;
	default:
		return 0;
	}
}

static LegoBool32 GlIsTextureFormat(D3DFORMAT p_format)
{
	// DXT and R8G8B8 are reported unsupported for now: the game then keeps
	// its textures uncompressed (docs/renderer-port.md, 3.5).
	return GlBytesPerPixel(p_format) != 0;
}

// ---------------------------------------------------------------------------
// The Direct3D object.

HostRender* HostRenderCreate(UINT)
{
	GlRender* render = (GlRender*) calloc(1, sizeof(GlRender));
	if (render == NULL) {
		return NULL;
	}
	render->m_refs = 1;
	return reinterpret_cast<HostRender*>(render);
}

ULONG HostRenderAddRef(HostRender* p_render)
{
	return ++GlRenderOf(p_render)->m_refs;
}

ULONG HostRenderRelease(HostRender* p_render)
{
	GlRender* render = GlRenderOf(p_render);
	ULONG refs = --render->m_refs;
	if (refs == 0) {
		free(render);
	}
	return refs;
}

UINT HostRenderGetAdapterCount(HostRender*)
{
	return 1;
}

HRESULT HostRenderGetAdapterIdentifier(HostRender*, UINT p_adapter, DWORD, D3DADAPTER_IDENTIFIER8* p_identifier)
{
	if (p_adapter != 0) {
		return D3DERR_INVALIDCALL;
	}
	memset(p_identifier, 0, sizeof(*p_identifier));
	strcpy(p_identifier->Driver, "opengl");
	strcpy(p_identifier->Description, "OpenGL");
	return D3D_OK;
}

// The modes the game may choose from: common sizes in 32 and 16 bits. The
// display-mode switch itself is not done yet (the window keeps its size).
static const LegoU32 g_glModeSizes[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 1024}, {1600, 1200}};

UINT HostRenderGetAdapterModeCount(HostRender*, UINT p_adapter)
{
	return p_adapter == 0 ? 2 * (UINT) (sizeof(g_glModeSizes) / sizeof(g_glModeSizes[0])) : 0;
}

HRESULT HostRenderEnumAdapterModes(HostRender*, UINT p_adapter, UINT p_mode, D3DDISPLAYMODE* p_displayMode)
{
	if (p_adapter != 0 || p_mode >= 2 * (UINT) (sizeof(g_glModeSizes) / sizeof(g_glModeSizes[0]))) {
		return D3DERR_INVALIDCALL;
	}
	p_displayMode->Width = g_glModeSizes[p_mode >> 1][0];
	p_displayMode->Height = g_glModeSizes[p_mode >> 1][1];
	p_displayMode->RefreshRate = 60;
	p_displayMode->Format = (p_mode & 1) != 0 ? D3DFMT_R5G6B5 : D3DFMT_X8R8G8B8;
	return D3D_OK;
}

HRESULT HostRenderGetAdapterDisplayMode(HostRender*, UINT p_adapter, D3DDISPLAYMODE* p_displayMode)
{
	SDL_DisplayMode mode;
	if (p_adapter != 0) {
		return D3DERR_INVALIDCALL;
	}
	if (SDL_GetDesktopDisplayMode(0, &mode) != 0) {
		mode.w = 1024;
		mode.h = 768;
		mode.refresh_rate = 60;
	}
	p_displayMode->Width = mode.w;
	p_displayMode->Height = mode.h;
	p_displayMode->RefreshRate = mode.refresh_rate;
	p_displayMode->Format = D3DFMT_X8R8G8B8;
	return D3D_OK;
}

HRESULT HostRenderCheckDeviceFormat(
	HostRender*,
	UINT p_adapter,
	D3DDEVTYPE,
	D3DFORMAT,
	DWORD p_usage,
	D3DRESOURCETYPE,
	D3DFORMAT p_checkFormat
)
{
	if (p_adapter != 0) {
		return D3DERR_INVALIDCALL;
	}
	if ((p_usage & D3DUSAGE_DEPTHSTENCIL) != 0) {
		return p_checkFormat == D3DFMT_D24S8 || p_checkFormat == D3DFMT_D16 ? D3D_OK : D3DERR_NOTAVAILABLE;
	}
	return GlIsTextureFormat(p_checkFormat) ? D3D_OK : D3DERR_NOTAVAILABLE;
}

HRESULT HostRenderCheckDeviceMultiSampleType(HostRender*, UINT, D3DDEVTYPE, D3DFORMAT, BOOL, D3DMULTISAMPLE_TYPE)
{
	return D3DERR_NOTAVAILABLE;
}

HRESULT HostRenderGetDeviceCaps(HostRender*, UINT p_adapter, D3DDEVTYPE, D3DCAPS8* p_caps)
{
	if (p_adapter != 0) {
		return D3DERR_INVALIDCALL;
	}
	// docs/renderer-port.md, 3.7: what the game reads steers its paths.
	memset(p_caps, 0, sizeof(*p_caps));
	p_caps->DeviceType = D3DDEVTYPE_HAL;
	p_caps->DevCaps = D3DDEVCAPS_HWTRANSFORMANDLIGHT | D3DDEVCAPS_PUREDEVICE | D3DDEVCAPS_DRAWPRIMTLVERTEX |
					  D3DDEVCAPS_HWRASTERIZATION | D3DDEVCAPS_TEXTUREVIDEOMEMORY;
	p_caps->PrimitiveMiscCaps =
		D3DPMISCCAPS_MASKZ | D3DPMISCCAPS_CULLNONE | D3DPMISCCAPS_CULLCW | D3DPMISCCAPS_CULLCCW | D3DPMISCCAPS_BLENDOP;
	p_caps->RasterCaps = D3DPRASTERCAPS_DITHER | D3DPRASTERCAPS_ZTEST | D3DPRASTERCAPS_FOGTABLE | D3DPRASTERCAPS_ZBIAS |
						 D3DPRASTERCAPS_MIPMAPLODBIAS;
	p_caps->ZCmpCaps = 0xff;
	p_caps->AlphaCmpCaps = 0xff;
	p_caps->SrcBlendCaps = 0x1fff;
	p_caps->DestBlendCaps = 0x1fff;
	p_caps->ShadeCaps = D3DPSHADECAPS_COLORGOURAUDRGB | D3DPSHADECAPS_SPECULARGOURAUDRGB |
						D3DPSHADECAPS_ALPHAGOURAUDBLEND | D3DPSHADECAPS_FOGGOURAUD;
	p_caps->TextureCaps = D3DPTEXTURECAPS_PERSPECTIVE | D3DPTEXTURECAPS_ALPHA | D3DPTEXTURECAPS_POW2 |
						  D3DPTEXTURECAPS_CUBEMAP | D3DPTEXTURECAPS_MIPMAP | D3DPTEXTURECAPS_MIPCUBEMAP |
						  D3DPTEXTURECAPS_CUBEMAP_POW2 | D3DPTEXTURECAPS_PROJECTED;
	p_caps->TextureFilterCaps = D3DPTFILTERCAPS_MINFPOINT | D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MIPFPOINT |
								D3DPTFILTERCAPS_MIPFLINEAR | D3DPTFILTERCAPS_MAGFPOINT | D3DPTFILTERCAPS_MAGFLINEAR;
	p_caps->CubeTextureFilterCaps = p_caps->TextureFilterCaps;
	p_caps->TextureAddressCaps = D3DPTADDRESSCAPS_WRAP | D3DPTADDRESSCAPS_MIRROR | D3DPTADDRESSCAPS_CLAMP;
	p_caps->MaxTextureWidth = 2048;
	p_caps->MaxTextureHeight = 2048;
	p_caps->MaxTextureRepeat = 8192;
	p_caps->MaxTextureAspectRatio = 2048;
	p_caps->StencilCaps = D3DSTENCILCAPS_KEEP | D3DSTENCILCAPS_ZERO | D3DSTENCILCAPS_REPLACE | D3DSTENCILCAPS_INCRSAT |
						  D3DSTENCILCAPS_DECRSAT | D3DSTENCILCAPS_INVERT | D3DSTENCILCAPS_INCR | D3DSTENCILCAPS_DECR;
	p_caps->FVFCaps = 8;
	p_caps->TextureOpCaps =
		D3DTEXOPCAPS_DISABLE | D3DTEXOPCAPS_SELECTARG1 | D3DTEXOPCAPS_SELECTARG2 | D3DTEXOPCAPS_MODULATE |
		D3DTEXOPCAPS_MODULATE2X | D3DTEXOPCAPS_MODULATE4X | D3DTEXOPCAPS_ADD | D3DTEXOPCAPS_ADDSIGNED |
		D3DTEXOPCAPS_ADDSIGNED2X | D3DTEXOPCAPS_SUBTRACT | D3DTEXOPCAPS_ADDSMOOTH | D3DTEXOPCAPS_BLENDDIFFUSEALPHA |
		D3DTEXOPCAPS_BLENDTEXTUREALPHA | D3DTEXOPCAPS_BLENDFACTORALPHA | D3DTEXOPCAPS_BLENDTEXTUREALPHAPM |
		D3DTEXOPCAPS_BLENDCURRENTALPHA | D3DTEXOPCAPS_MODULATEALPHA_ADDCOLOR | D3DTEXOPCAPS_MODULATECOLOR_ADDALPHA |
		D3DTEXOPCAPS_MODULATEINVALPHA_ADDCOLOR | D3DTEXOPCAPS_MODULATEINVCOLOR_ADDALPHA | D3DTEXOPCAPS_DOTPRODUCT3 |
		D3DTEXOPCAPS_MULTIPLYADD | D3DTEXOPCAPS_LERP;
	p_caps->MaxTextureBlendStages = 4;
	p_caps->MaxSimultaneousTextures = 4;
	p_caps->VertexProcessingCaps = D3DVTXPCAPS_TEXGEN | D3DVTXPCAPS_MATERIALSOURCE7 | D3DVTXPCAPS_DIRECTIONALLIGHTS |
								   D3DVTXPCAPS_POSITIONALLIGHTS | D3DVTXPCAPS_LOCALVIEWER;
	p_caps->MaxActiveLights = 8;
	p_caps->MaxVertexBlendMatrices = 1;
	p_caps->MaxPointSize = 1.0f;
	p_caps->MaxPrimitiveCount = 0xffff;
	p_caps->MaxVertexIndex = 0xffff;
	p_caps->MaxStreams = 1;
	p_caps->MaxStreamStride = 256;
	return D3D_OK;
}

static void GlSetIdentity(D3DMATRIX* p_matrix)
{
	memset(p_matrix, 0, sizeof(*p_matrix));
	p_matrix->_11 = p_matrix->_22 = p_matrix->_33 = p_matrix->_44 = 1.0f;
}

static const char* const g_glVertexShader =
	"attribute vec4 a_position;\n"
	"attribute vec4 a_color;\n"
	"uniform mat4 u_worldViewProjection;\n"
	"uniform vec4 u_viewport;\n"       // x, y, width, height (pixels)
	"uniform vec4 u_pretransformed;\n" // x: 1 for XYZRHW vertices
	"varying vec4 v_color;\n"
	"void main()\n"
	"{\n"
	"	vec4 position;\n"
	"	if (u_pretransformed.x > 0.5) {\n"
	// Direct3D 8 pixel centres are on integer coordinates (+0.5).
	"		float w = 1.0 / a_position.w;\n"
	"		position = vec4(((a_position.x - u_viewport.x + 0.5) / u_viewport.z * 2.0 - 1.0) * w,\n"
	"			(1.0 - (a_position.y - u_viewport.y + 0.5) / u_viewport.w * 2.0) * w,\n"
	"			a_position.z * w, w);\n"
	"	}\n"
	"	else {\n"
	"		position = u_worldViewProjection * vec4(a_position.xyz, 1.0);\n"
	"	}\n"
	// Direct3D clips z to 0..w, OpenGL to -w..w.
	"	position.z = 2.0 * position.z - position.w;\n"
	"	gl_Position = position;\n"
	// D3DCOLOR 0xAARRGGBB is B, G, R, A in memory on a little-endian host
	// (a big-endian host swizzles .gbar instead).
	"	v_color = a_color.bgra;\n"
	"}\n";

static const char* const g_glFragmentShader = "#ifdef GL_ES\n"
											  "precision mediump float;\n"
											  "#endif\n"
											  "varying vec4 v_color;\n"
											  "void main()\n"
											  "{\n"
											  "	gl_FragColor = v_color;\n"
											  "}\n";

static GLuint GlCompile(HostGlFunctions* p_gl, GLenum p_type, const char* p_source)
{
	GLuint shader = p_gl->m_createShader(p_type);
	GLint status = 0;
	p_gl->m_shaderSource(shader, 1, &p_source, NULL);
	p_gl->m_compileShader(shader);
	p_gl->m_getShaderiv(shader, GL_COMPILE_STATUS, &status);
	if (status == 0) {
		p_gl->m_deleteShader(shader);
		return 0;
	}
	return shader;
}

static LegoBool32 GlCreateProgram(GlDevice* p_device)
{
	HostGlFunctions* gl = &p_device->m_gl;
	GLuint vertex = GlCompile(gl, GL_VERTEX_SHADER, g_glVertexShader);
	GLuint fragment = GlCompile(gl, GL_FRAGMENT_SHADER, g_glFragmentShader);
	GLint status = 0;
	if (vertex == 0 || fragment == 0) {
		return FALSE;
	}
	p_device->m_program = gl->m_createProgram();
	gl->m_attachShader(p_device->m_program, vertex);
	gl->m_attachShader(p_device->m_program, fragment);
	gl->m_bindAttribLocation(p_device->m_program, GL_ATTRIBUTE_POSITION, "a_position");
	gl->m_bindAttribLocation(p_device->m_program, GL_ATTRIBUTE_COLOR, "a_color");
	gl->m_linkProgram(p_device->m_program);
	gl->m_deleteShader(vertex);
	gl->m_deleteShader(fragment);
	gl->m_getProgramiv(p_device->m_program, GL_LINK_STATUS, &status);
	if (status == 0) {
		return FALSE;
	}
	p_device->m_matrixLocation = gl->m_getUniformLocation(p_device->m_program, "u_worldViewProjection");
	p_device->m_viewportLocation = gl->m_getUniformLocation(p_device->m_program, "u_viewport");
	p_device->m_pretransformedLocation = gl->m_getUniformLocation(p_device->m_program, "u_pretransformed");
	return TRUE;
}

HRESULT HostRenderCreateDevice(
	HostRender*,
	UINT p_adapter,
	D3DDEVTYPE,
	HWND p_focusWindow,
	DWORD,
	D3DPRESENT_PARAMETERS* p_presentationParameters,
	HostRenderDevice** p_device
)
{
	GlDevice* device;
	UINT stage;
	*p_device = NULL;
	if (p_adapter != 0 || p_focusWindow == NULL) {
		return D3DERR_INVALIDCALL;
	}
	device = (GlDevice*) calloc(1, sizeof(GlDevice));
	if (device == NULL) {
		return E_OUTOFMEMORY;
	}
	device->m_refs = 1;
	device->m_window = (SDL_Window*) p_focusWindow;
	device->m_parameters = *p_presentationParameters;
	device->m_context = SDL_GL_CreateContext(device->m_window);
	if (device->m_context == NULL || !HostGlLoad(&device->m_gl, (HostGlGetProcAddress) SDL_GL_GetProcAddress) ||
		!GlCreateProgram(device)) {
		if (device->m_context != NULL) {
			SDL_GL_DeleteContext(device->m_context);
		}
		free(device);
		return D3DERR_NOTAVAILABLE;
	}
	SDL_GL_SetSwapInterval(
		p_presentationParameters->Windowed == 0 &&
				p_presentationParameters->FullScreen_PresentationInterval == D3DPRESENT_INTERVAL_ONE
			? 1
			: 0
	);

	// Direct3D's defaults for what the game relies on.
	device->m_renderStates[D3DRS_ZENABLE] = D3DZB_TRUE;
	device->m_renderStates[D3DRS_ZWRITEENABLE] = TRUE;
	device->m_renderStates[D3DRS_ZFUNC] = D3DCMP_LESSEQUAL;
	device->m_renderStates[D3DRS_SRCBLEND] = D3DBLEND_ONE;
	device->m_renderStates[D3DRS_DESTBLEND] = D3DBLEND_ZERO;
	device->m_renderStates[D3DRS_CULLMODE] = D3DCULL_CCW;
	device->m_renderStates[D3DRS_STENCILFUNC] = D3DCMP_ALWAYS;
	device->m_renderStates[D3DRS_STENCILFAIL] = D3DSTENCILOP_KEEP;
	device->m_renderStates[D3DRS_STENCILZFAIL] = D3DSTENCILOP_KEEP;
	device->m_renderStates[D3DRS_STENCILPASS] = D3DSTENCILOP_KEEP;
	device->m_renderStates[D3DRS_STENCILMASK] = 0xffffffff;
	device->m_renderStates[D3DRS_STENCILWRITEMASK] = 0xffffffff;
	for (stage = 0; stage < 8; ++stage) {
		device->m_stageStates[stage][D3DTSS_COLOROP] = stage == 0 ? D3DTOP_MODULATE : D3DTOP_DISABLE;
		device->m_stageStates[stage][D3DTSS_ALPHAOP] = stage == 0 ? D3DTOP_SELECTARG1 : D3DTOP_DISABLE;
		GlSetIdentity(&device->m_textureTransforms[stage]);
	}
	GlSetIdentity(&device->m_world);
	GlSetIdentity(&device->m_view);
	GlSetIdentity(&device->m_projection);
	device->m_viewport.Width = p_presentationParameters->BackBufferWidth;
	device->m_viewport.Height = p_presentationParameters->BackBufferHeight;
	device->m_viewport.MaxZ = 1.0f;

	device->m_backBuffer.m_refs = 1;
	device->m_backBuffer.m_kind = e_glSurfaceBackBuffer;
	device->m_backBuffer.m_format = D3DFMT_X8R8G8B8;
	device->m_backBuffer.m_width = p_presentationParameters->BackBufferWidth;
	device->m_backBuffer.m_height = p_presentationParameters->BackBufferHeight;
	device->m_depthBuffer.m_refs = 1;
	device->m_depthBuffer.m_kind = e_glSurfaceDepth;
	device->m_depthBuffer.m_format = p_presentationParameters->AutoDepthStencilFormat;
	device->m_depthBuffer.m_width = p_presentationParameters->BackBufferWidth;
	device->m_depthBuffer.m_height = p_presentationParameters->BackBufferHeight;

	device->m_gl.m_viewport(0, 0, device->m_viewport.Width, device->m_viewport.Height);
	*p_device = reinterpret_cast<HostRenderDevice*>(device);
	return D3D_OK;
}

// ---------------------------------------------------------------------------
// The device.

ULONG HostRenderDeviceAddRef(HostRenderDevice* p_device)
{
	return ++GlDeviceOf(p_device)->m_refs;
}

static void GlReleaseBindings(GlDevice* p_device);

ULONG HostRenderDeviceRelease(HostRenderDevice* p_device)
{
	GlDevice* device = GlDeviceOf(p_device);
	ULONG refs = --device->m_refs;
	if (refs == 0) {
		GlReleaseBindings(device);
		if (device->m_program != 0) {
			device->m_gl.m_deleteProgram(device->m_program);
		}
		SDL_GL_DeleteContext(device->m_context);
		free(device);
	}
	return refs;
}

HRESULT HostRenderDeviceTestCooperativeLevel(HostRenderDevice*)
{
	return D3D_OK; // an OpenGL context is never lost
}

UINT HostRenderDeviceGetAvailableTextureMem(HostRenderDevice*)
{
	return 256 * 1024 * 1024;
}

HRESULT HostRenderDeviceReset(HostRenderDevice* p_device, D3DPRESENT_PARAMETERS* p_presentationParameters)
{
	// Nothing is lost; a new size only changes the back buffer (the mode
	// switch itself is to do).
	GlDevice* device = GlDeviceOf(p_device);
	device->m_parameters = *p_presentationParameters;
	device->m_backBuffer.m_width = device->m_depthBuffer.m_width = p_presentationParameters->BackBufferWidth;
	device->m_backBuffer.m_height = device->m_depthBuffer.m_height = p_presentationParameters->BackBufferHeight;
	return D3D_OK;
}

HRESULT HostRenderDevicePresent(HostRenderDevice* p_device, const RECT*, const RECT*, HWND, const RGNDATA*)
{
	SDL_GL_SwapWindow(GlDeviceOf(p_device)->m_window);
	return D3D_OK;
}

HRESULT HostRenderDeviceGetBackBuffer(
	HostRenderDevice* p_device,
	UINT p_backBuffer,
	D3DBACKBUFFER_TYPE,
	HostRenderSurface** p_surface
)
{
	GlDevice* device = GlDeviceOf(p_device);
	if (p_backBuffer != 0) {
		*p_surface = NULL;
		return D3DERR_INVALIDCALL;
	}
	++device->m_backBuffer.m_refs;
	*p_surface = reinterpret_cast<HostRenderSurface*>(&device->m_backBuffer);
	return D3D_OK;
}

static GlTexture* GlCreateTexture(
	UINT p_width,
	UINT p_height,
	UINT p_levels,
	D3DFORMAT p_format,
	D3DPOOL p_pool,
	UINT p_faces
)
{
	GlTexture* texture;
	UINT bytes = GlBytesPerPixel(p_format);
	UINT size;
	UINT level;
	UINT face;
	if (bytes == 0 || p_width == 0 || p_height == 0) {
		return NULL;
	}
	if (p_levels == 0) {
		// All levels down to 1 x 1.
		UINT largest = p_width > p_height ? p_width : p_height;
		for (p_levels = 1; largest > 1; largest >>= 1) {
			++p_levels;
		}
	}
	texture = (GlTexture*) calloc(1, sizeof(GlTexture));
	if (texture == NULL) {
		return NULL;
	}
	texture->m_refs = 1;
	texture->m_cube = p_faces == 6;
	texture->m_format = p_format;
	texture->m_pool = p_pool;
	texture->m_levels = p_levels;
	texture->m_faces = p_faces;
	texture->m_surfaces = (GlSurface*) calloc(p_faces * p_levels, sizeof(GlSurface));
	if (texture->m_surfaces == NULL) {
		free(texture);
		return NULL;
	}
	for (face = 0; face < p_faces; ++face) {
		UINT width = p_width;
		UINT height = p_height;
		for (level = 0; level < p_levels; ++level) {
			GlSurface* surface = &texture->m_surfaces[face * p_levels + level];
			surface->m_kind = e_glSurfaceLevel;
			surface->m_texture = texture;
			surface->m_format = p_format;
			surface->m_width = width;
			surface->m_height = height;
			surface->m_pitch = width * bytes;
			size = surface->m_pitch * height;
			surface->m_bits = (BYTE*) calloc(1, size);
			width = width > 1 ? width >> 1 : 1;
			height = height > 1 ? height >> 1 : 1;
		}
	}
	return texture;
}

static void GlDestroyTexture(GlTexture* p_texture)
{
	UINT i;
	for (i = 0; i < p_texture->m_faces * p_texture->m_levels; ++i) {
		free(p_texture->m_surfaces[i].m_bits);
	}
	free(p_texture->m_surfaces);
	free(p_texture);
}

HRESULT HostRenderDeviceCreateTexture(
	HostRenderDevice*,
	UINT p_width,
	UINT p_height,
	UINT p_levels,
	DWORD,
	D3DFORMAT p_format,
	D3DPOOL p_pool,
	HostRenderTexture** p_texture
)
{
	GlTexture* texture = GlCreateTexture(p_width, p_height, p_levels, p_format, p_pool, 1);
	*p_texture = reinterpret_cast<HostRenderTexture*>(texture);
	return texture != NULL ? D3D_OK : D3DERR_INVALIDCALL;
}

HRESULT HostRenderDeviceCreateCubeTexture(
	HostRenderDevice*,
	UINT p_edgeLength,
	UINT p_levels,
	DWORD,
	D3DFORMAT p_format,
	D3DPOOL p_pool,
	HostRenderCubeTexture** p_texture
)
{
	GlTexture* texture = GlCreateTexture(p_edgeLength, p_edgeLength, p_levels, p_format, p_pool, 6);
	*p_texture = reinterpret_cast<HostRenderCubeTexture*>(texture);
	return texture != NULL ? D3D_OK : D3DERR_INVALIDCALL;
}

static GlBuffer* GlCreateBuffer(UINT p_length, DWORD p_usage, DWORD p_format)
{
	GlBuffer* buffer = (GlBuffer*) calloc(1, sizeof(GlBuffer));
	if (buffer == NULL) {
		return NULL;
	}
	buffer->m_bits = (BYTE*) calloc(1, p_length != 0 ? p_length : 1);
	if (buffer->m_bits == NULL) {
		free(buffer);
		return NULL;
	}
	buffer->m_refs = 1;
	buffer->m_length = p_length;
	buffer->m_usage = p_usage;
	buffer->m_format = p_format;
	return buffer;
}

static ULONG GlReleaseBuffer(GlBuffer* p_buffer)
{
	ULONG refs = --p_buffer->m_refs;
	if (refs == 0) {
		free(p_buffer->m_bits);
		free(p_buffer);
	}
	return refs;
}

HRESULT HostRenderDeviceCreateVertexBuffer(
	HostRenderDevice*,
	UINT p_length,
	DWORD p_usage,
	DWORD p_fvf,
	D3DPOOL,
	HostRenderVertexBuffer** p_buffer
)
{
	GlBuffer* buffer = GlCreateBuffer(p_length, p_usage, p_fvf);
	*p_buffer = reinterpret_cast<HostRenderVertexBuffer*>(buffer);
	return buffer != NULL ? D3D_OK : E_OUTOFMEMORY;
}

HRESULT HostRenderDeviceCreateIndexBuffer(
	HostRenderDevice*,
	UINT p_length,
	DWORD p_usage,
	D3DFORMAT p_format,
	D3DPOOL,
	HostRenderIndexBuffer** p_buffer
)
{
	GlBuffer* buffer;
	if (p_format != D3DFMT_INDEX16) {
		*p_buffer = NULL;
		return D3DERR_INVALIDCALL; // the game only makes 16-bit indices
	}
	buffer = GlCreateBuffer(p_length, p_usage, p_format);
	*p_buffer = reinterpret_cast<HostRenderIndexBuffer*>(buffer);
	return buffer != NULL ? D3D_OK : E_OUTOFMEMORY;
}

HRESULT HostRenderDeviceCreateImageSurface(
	HostRenderDevice*,
	UINT p_width,
	UINT p_height,
	D3DFORMAT p_format,
	HostRenderSurface** p_surface
)
{
	GlSurface* surface;
	UINT bytes = GlBytesPerPixel(p_format);
	*p_surface = NULL;
	if (bytes == 0) {
		return D3DERR_INVALIDCALL;
	}
	surface = (GlSurface*) calloc(1, sizeof(GlSurface));
	if (surface == NULL) {
		return E_OUTOFMEMORY;
	}
	surface->m_refs = 1;
	surface->m_kind = e_glSurfaceImage;
	surface->m_format = p_format;
	surface->m_width = p_width;
	surface->m_height = p_height;
	surface->m_pitch = p_width * bytes;
	surface->m_bits = (BYTE*) calloc(1, surface->m_pitch * p_height);
	if (surface->m_bits == NULL) {
		free(surface);
		return E_OUTOFMEMORY;
	}
	*p_surface = reinterpret_cast<HostRenderSurface*>(surface);
	return D3D_OK;
}

// The colour buffer into a CPU surface (A8R8G8B8 or X8R8G8B8, or 16-bit
// 565): the captures (F10 and the test hooks). Rows come bottom-up.
static HRESULT GlReadBackBuffer(GlDevice* p_device, GlSurface* p_destination)
{
	UINT width = p_device->m_backBuffer.m_width;
	UINT height = p_device->m_backBuffer.m_height;
	BYTE* rgba;
	UINT x;
	UINT y;
	if (p_destination->m_bits == NULL || GlBytesPerPixel(p_destination->m_format) == 0) {
		return D3DERR_INVALIDCALL;
	}
	if (width > p_destination->m_width) {
		width = p_destination->m_width;
	}
	if (height > p_destination->m_height) {
		height = p_destination->m_height;
	}
	rgba = (BYTE*) malloc(width * height * 4);
	if (rgba == NULL) {
		return E_OUTOFMEMORY;
	}
	p_device->m_gl.m_pixelStorei(GL_PACK_ALIGNMENT, 1);
	p_device->m_gl.m_readPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	for (y = 0; y < height; ++y) {
		const BYTE* source = rgba + (height - 1 - y) * width * 4;
		BYTE* row = p_destination->m_bits + y * p_destination->m_pitch;
		for (x = 0; x < width; ++x, source += 4) {
			if (GlBytesPerPixel(p_destination->m_format) == 4) {
				((LegoU32*) row)[x] =
					0xff000000 | ((LegoU32) source[0] << 16) | ((LegoU32) source[1] << 8) | (LegoU32) source[2];
			}
			else {
				((LegoU16*) row)[x] = (LegoU16) (((source[0] >> 3) << 11) | ((source[1] >> 2) << 5) | (source[2] >> 3));
			}
		}
	}
	free(rgba);
	return D3D_OK;
}

static HRESULT GlCopySurface(GlSurface* p_source, GlSurface* p_destination)
{
	UINT y;
	UINT bytes;
	if (p_source->m_bits == NULL || p_destination->m_bits == NULL || p_source->m_format != p_destination->m_format ||
		p_source->m_width != p_destination->m_width || p_source->m_height != p_destination->m_height) {
		return D3DERR_INVALIDCALL;
	}
	bytes = p_source->m_width * GlBytesPerPixel(p_source->m_format);
	for (y = 0; y < p_source->m_height; ++y) {
		memcpy(p_destination->m_bits + y * p_destination->m_pitch, p_source->m_bits + y * p_source->m_pitch, bytes);
	}
	return D3D_OK;
}

HRESULT HostRenderDeviceCopyRects(
	HostRenderDevice* p_device,
	HostRenderSurface* p_source,
	const RECT* p_sourceRects,
	UINT,
	HostRenderSurface* p_destination,
	const POINT* p_destinationPoints
)
{
	GlSurface* source = GlSurfaceOf(p_source);
	if (p_sourceRects != NULL || p_destinationPoints != NULL) {
		return D3DERR_INVALIDCALL; // the game copies whole surfaces only
	}
	if (source->m_kind == e_glSurfaceBackBuffer) {
		return GlReadBackBuffer(GlDeviceOf(p_device), GlSurfaceOf(p_destination));
	}
	return GlCopySurface(source, GlSurfaceOf(p_destination));
}

HRESULT HostRenderDeviceUpdateTexture(
	HostRenderDevice*,
	HostRenderBaseTexture* p_source,
	HostRenderBaseTexture* p_destination
)
{
	// The CPU copy of each level (uploading to a GL texture is to do).
	GlTexture* source = GlTextureOf(p_source);
	GlTexture* destination = GlTextureOf(p_destination);
	UINT face;
	UINT level;
	if (source->m_faces != destination->m_faces || source->m_format != destination->m_format) {
		return D3DERR_INVALIDCALL;
	}
	for (face = 0; face < source->m_faces; ++face) {
		for (level = 0; level < source->m_levels && level < destination->m_levels; ++level) {
			GlCopySurface(
				&source->m_surfaces[face * source->m_levels + level],
				&destination->m_surfaces[face * destination->m_levels + level]
			);
		}
	}
	return D3D_OK;
}

HRESULT HostRenderDeviceGetFrontBuffer(HostRenderDevice* p_device, HostRenderSurface* p_destination)
{
	// The last presented frame is gone after the swap; the back buffer holds
	// the frame being drawn, which is what a screenshot key sees anyway.
	return GlReadBackBuffer(GlDeviceOf(p_device), GlSurfaceOf(p_destination));
}

HRESULT
HostRenderDeviceSetRenderTarget(HostRenderDevice* p_device, HostRenderSurface* p_renderTarget, HostRenderSurface*)
{
	GlDevice* device = GlDeviceOf(p_device);
	if (p_renderTarget != NULL && GlSurfaceOf(p_renderTarget) != &device->m_backBuffer) {
		return D3DERR_INVALIDCALL; // render to texture (frame buffer objects) is to do
	}
	return D3D_OK;
}

HRESULT HostRenderDeviceGetRenderTarget(HostRenderDevice* p_device, HostRenderSurface** p_renderTarget)
{
	GlDevice* device = GlDeviceOf(p_device);
	++device->m_backBuffer.m_refs;
	*p_renderTarget = reinterpret_cast<HostRenderSurface*>(&device->m_backBuffer);
	return D3D_OK;
}

HRESULT HostRenderDeviceGetDepthStencilSurface(HostRenderDevice* p_device, HostRenderSurface** p_depthStencil)
{
	GlDevice* device = GlDeviceOf(p_device);
	++device->m_depthBuffer.m_refs;
	*p_depthStencil = reinterpret_cast<HostRenderSurface*>(&device->m_depthBuffer);
	return D3D_OK;
}

HRESULT HostRenderDeviceBeginScene(HostRenderDevice*)
{
	return D3D_OK;
}

HRESULT HostRenderDeviceEndScene(HostRenderDevice*)
{
	return D3D_OK;
}

HRESULT HostRenderDeviceClear(
	HostRenderDevice* p_device,
	DWORD p_count,
	const D3DRECT*,
	DWORD p_flags,
	D3DCOLOR p_color,
	float,
	DWORD p_stencil
)
{
	// Direct3D clears regardless of the write masks; GL obeys them. The
	// depth clear value stays GL's default, 1.0, which is the only value
	// the game uses (and GL 2.1 and GLES 2 name its setter differently).
	GlDevice* device = GlDeviceOf(p_device);
	HostGlFunctions* gl = &device->m_gl;
	GLbitfield mask = 0;
	if (p_count != 0) {
		return D3DERR_INVALIDCALL; // the game always clears whole targets
	}
	if ((p_flags & D3DCLEAR_TARGET) != 0) {
		gl->m_colorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		gl->m_clearColor(
			((p_color >> 16) & 0xff) / 255.0f,
			((p_color >> 8) & 0xff) / 255.0f,
			(p_color & 0xff) / 255.0f,
			(p_color >> 24) / 255.0f
		);
		mask |= GL_COLOR_BUFFER_BIT;
	}
	if ((p_flags & D3DCLEAR_ZBUFFER) != 0) {
		gl->m_depthMask(GL_TRUE);
		mask |= GL_DEPTH_BUFFER_BIT;
	}
	if ((p_flags & D3DCLEAR_STENCIL) != 0) {
		gl->m_stencilMask(0xffffffff);
		gl->m_clearStencil((GLint) p_stencil);
		mask |= GL_STENCIL_BUFFER_BIT;
	}
	gl->m_disable(GL_SCISSOR_TEST);
	gl->m_clear(mask);
	return D3D_OK;
}

HRESULT HostRenderDeviceSetTransform(
	HostRenderDevice* p_device,
	D3DTRANSFORMSTATETYPE p_state,
	const D3DMATRIX* p_matrix
)
{
	GlDevice* device = GlDeviceOf(p_device);
	if (p_state == D3DTS_WORLD) {
		device->m_world = *p_matrix;
	}
	else if (p_state == D3DTS_VIEW) {
		device->m_view = *p_matrix;
	}
	else if (p_state == D3DTS_PROJECTION) {
		device->m_projection = *p_matrix;
	}
	else if (p_state >= D3DTS_TEXTURE0 && p_state <= D3DTS_TEXTURE7) {
		device->m_textureTransforms[p_state - D3DTS_TEXTURE0] = *p_matrix;
	}
	return D3D_OK;
}

HRESULT HostRenderDeviceSetViewport(HostRenderDevice* p_device, const D3DVIEWPORT8* p_viewport)
{
	// Direct3D's viewport is measured from the top, GL's from the bottom.
	GlDevice* device = GlDeviceOf(p_device);
	device->m_viewport = *p_viewport;
	device->m_gl.m_viewport(
		(GLint) p_viewport->X,
		(GLint) device->m_backBuffer.m_height - (GLint) (p_viewport->Y + p_viewport->Height),
		(GLsizei) p_viewport->Width,
		(GLsizei) p_viewport->Height
	);
	return D3D_OK;
}

HRESULT HostRenderDeviceSetMaterial(HostRenderDevice* p_device, const D3DMATERIAL8* p_material)
{
	GlDeviceOf(p_device)->m_material = *p_material;
	return D3D_OK;
}

HRESULT HostRenderDeviceSetLight(HostRenderDevice* p_device, DWORD p_index, const D3DLIGHT8* p_light)
{
	if (p_index < 8) {
		GlDeviceOf(p_device)->m_lights[p_index] = *p_light;
	}
	return D3D_OK;
}

HRESULT HostRenderDeviceLightEnable(HostRenderDevice* p_device, DWORD p_index, BOOL p_enable)
{
	// Slot 31 is toggled once at start-up; only 8 lights are active at once.
	if (p_index < 8) {
		GlDeviceOf(p_device)->m_lightEnabled[p_index] = p_enable;
	}
	return D3D_OK;
}

HRESULT HostRenderDeviceSetRenderState(HostRenderDevice* p_device, D3DRENDERSTATETYPE p_state, DWORD p_value)
{
	if ((DWORD) p_state < 256) {
		GlDeviceOf(p_device)->m_renderStates[p_state] = p_value;
	}
	return D3D_OK;
}

HRESULT HostRenderDeviceSetTexture(HostRenderDevice* p_device, DWORD p_stage, HostRenderBaseTexture* p_texture)
{
	// As Direct3D, a bound texture holds a reference.
	GlDevice* device = GlDeviceOf(p_device);
	GlTexture* texture = GlTextureOf(p_texture);
	if (p_stage >= 8) {
		return D3DERR_INVALIDCALL;
	}
	if (texture != NULL) {
		++texture->m_refs;
	}
	if (device->m_textures[p_stage] != NULL) {
		HostRenderBaseTextureRelease(reinterpret_cast<HostRenderBaseTexture*>(device->m_textures[p_stage]));
	}
	device->m_textures[p_stage] = texture;
	return D3D_OK;
}

HRESULT HostRenderDeviceSetTextureStageState(
	HostRenderDevice* p_device,
	DWORD p_stage,
	D3DTEXTURESTAGESTATETYPE p_type,
	DWORD p_value
)
{
	if (p_stage < 8 && (DWORD) p_type < 32) {
		GlDeviceOf(p_device)->m_stageStates[p_stage][p_type] = p_value;
	}
	return D3D_OK;
}

HRESULT HostRenderDeviceValidateDevice(HostRenderDevice*, DWORD* p_passes)
{
	*p_passes = 1; // every stage combination is one program
	return D3D_OK;
}

// D3DMATRIX product for row vectors (Direct3D's order).
static void GlMultiply(D3DMATRIX* p_result, const D3DMATRIX* p_left, const D3DMATRIX* p_right)
{
	D3DMATRIX result;
	int row;
	int column;
	for (row = 0; row < 4; ++row) {
		for (column = 0; column < 4; ++column) {
			result.m[row][column] =
				p_left->m[row][0] * p_right->m[0][column] + p_left->m[row][1] * p_right->m[1][column] +
				p_left->m[row][2] * p_right->m[2][column] + p_left->m[row][3] * p_right->m[3][column];
		}
	}
	*p_result = result;
}

static GLenum GlCompare(DWORD p_function)
{
	// D3DCMP_NEVER (1) ... D3DCMP_ALWAYS (8) = GL_NEVER ... GL_ALWAYS in order.
	return p_function >= D3DCMP_NEVER && p_function <= D3DCMP_ALWAYS ? GL_NEVER + (p_function - D3DCMP_NEVER)
																	 : GL_ALWAYS;
}

static GLenum GlBlendFactor(DWORD p_blend)
{
	switch (p_blend) {
	case D3DBLEND_ZERO:
		return GL_ZERO;
	case D3DBLEND_ONE:
		return GL_ONE;
	case D3DBLEND_SRCCOLOR:
		return GL_SRC_COLOR;
	case D3DBLEND_INVSRCCOLOR:
		return GL_ONE_MINUS_SRC_COLOR;
	case D3DBLEND_SRCALPHA:
		return GL_SRC_ALPHA;
	case D3DBLEND_INVSRCALPHA:
		return GL_ONE_MINUS_SRC_ALPHA;
	case D3DBLEND_DESTALPHA:
		return GL_DST_ALPHA;
	case D3DBLEND_INVDESTALPHA:
		return GL_ONE_MINUS_DST_ALPHA;
	case D3DBLEND_DESTCOLOR:
		return GL_DST_COLOR;
	case D3DBLEND_INVDESTCOLOR:
		return GL_ONE_MINUS_DST_COLOR;
	case D3DBLEND_SRCALPHASAT:
		return GL_SRC_ALPHA_SATURATE;
	default:
		return GL_ONE;
	}
}

static GLenum GlStencilOperation(DWORD p_operation)
{
	switch (p_operation) {
	case D3DSTENCILOP_ZERO:
		return GL_ZERO;
	case D3DSTENCILOP_REPLACE:
		return GL_REPLACE;
	case D3DSTENCILOP_INCRSAT:
		return GL_INCR;
	case D3DSTENCILOP_DECRSAT:
		return GL_DECR;
	case D3DSTENCILOP_INVERT:
		return GL_INVERT;
	case D3DSTENCILOP_INCR:
		return GL_INCR_WRAP;
	case D3DSTENCILOP_DECR:
		return GL_DECR_WRAP;
	default:
		return GL_KEEP;
	}
}

// The fixed-function state that stays GL state (docs/renderer-port.md 3.4).
static void GlApplyState(GlDevice* p_device)
{
	HostGlFunctions* gl = &p_device->m_gl;
	const DWORD* rs = p_device->m_renderStates;
	if (rs[D3DRS_ZENABLE] != D3DZB_FALSE) {
		gl->m_enable(GL_DEPTH_TEST);
		gl->m_depthFunc(GlCompare(rs[D3DRS_ZFUNC]));
	}
	else {
		gl->m_disable(GL_DEPTH_TEST);
	}
	gl->m_depthMask(rs[D3DRS_ZWRITEENABLE] != 0 ? GL_TRUE : GL_FALSE);
	if (rs[D3DRS_ALPHABLENDENABLE] != 0) {
		gl->m_enable(GL_BLEND);
		gl->m_blendFunc(GlBlendFactor(rs[D3DRS_SRCBLEND]), GlBlendFactor(rs[D3DRS_DESTBLEND]));
	}
	else {
		gl->m_disable(GL_BLEND);
	}
	// Both APIs see the same screen (their y axes agree in clip space), so
	// Direct3D's "cull counter-clockwise" is GL's "front = clockwise, cull
	// back" (docs/renderer-port.md 3.2).
	if (rs[D3DRS_CULLMODE] == D3DCULL_NONE) {
		gl->m_disable(GL_CULL_FACE);
	}
	else {
		gl->m_enable(GL_CULL_FACE);
		gl->m_cullFace(GL_BACK);
		gl->m_frontFace(rs[D3DRS_CULLMODE] == D3DCULL_CCW ? GL_CW : GL_CCW);
	}
	if (rs[D3DRS_STENCILENABLE] != 0) {
		gl->m_enable(GL_STENCIL_TEST);
		gl->m_stencilFunc(GlCompare(rs[D3DRS_STENCILFUNC]), (GLint) rs[D3DRS_STENCILREF], rs[D3DRS_STENCILMASK]);
		gl->m_stencilOp(
			GlStencilOperation(rs[D3DRS_STENCILFAIL]),
			GlStencilOperation(rs[D3DRS_STENCILZFAIL]),
			GlStencilOperation(rs[D3DRS_STENCILPASS])
		);
		gl->m_stencilMask(rs[D3DRS_STENCILWRITEMASK]);
	}
	else {
		gl->m_disable(GL_STENCIL_TEST);
	}
	if (rs[D3DRS_ZBIAS] != 0) {
		gl->m_enable(GL_POLYGON_OFFSET_FILL);
		gl->m_polygonOffset(-1.0f, -(GLfloat) rs[D3DRS_ZBIAS]);
	}
	else {
		gl->m_disable(GL_POLYGON_OFFSET_FILL);
	}
}

// Vertex attributes from the FVF: position (XYZ or XYZRHW) and the diffuse
// colour; the rest (normals, specular, texture sets) is skipped by offset.
static LegoBool32 GlBindVertices(GlDevice* p_device, const BYTE* p_vertices, UINT p_stride)
{
	HostGlFunctions* gl = &p_device->m_gl;
	DWORD fvf = p_device->m_fvf;
	DWORD position = fvf & D3DFVF_POSITION_MASK;
	UINT offset;
	GLfloat viewport[4];
	GLfloat pretransformed[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	if (position == D3DFVF_XYZRHW) {
		pretransformed[0] = 1.0f;
		offset = 16;
	}
	else if (position == D3DFVF_XYZ) {
		offset = 12;
	}
	else if (position >= D3DFVF_XYZB1 && position <= D3DFVF_XYZB5) {
		offset = 12 + 4 * ((position - D3DFVF_XYZ) / 2);
	}
	else {
		return FALSE;
	}
	gl->m_bindBuffer(GL_ARRAY_BUFFER, 0);
	gl->m_enableVertexAttribArray(GL_ATTRIBUTE_POSITION);
	gl->m_vertexAttribPointer(
		GL_ATTRIBUTE_POSITION,
		position == D3DFVF_XYZRHW ? 4 : 3,
		GL_FLOAT,
		GL_FALSE,
		(GLsizei) p_stride,
		p_vertices
	);
	if ((fvf & D3DFVF_NORMAL) != 0) {
		offset += 12;
	}
	if ((fvf & D3DFVF_PSIZE) != 0) {
		offset += 4;
	}
	if ((fvf & D3DFVF_DIFFUSE) != 0) {
		gl->m_enableVertexAttribArray(GL_ATTRIBUTE_COLOR);
		gl->m_vertexAttribPointer(
			GL_ATTRIBUTE_COLOR,
			4,
			GL_UNSIGNED_BYTE,
			GL_TRUE,
			(GLsizei) p_stride,
			p_vertices + offset
		);
	}
	else {
		gl->m_disableVertexAttribArray(GL_ATTRIBUTE_COLOR);
		gl->m_vertexAttrib4f(GL_ATTRIBUTE_COLOR, 1.0f, 1.0f, 1.0f, 1.0f);
	}

	gl->m_useProgram(p_device->m_program);
	if (position != D3DFVF_XYZRHW) {
		D3DMATRIX worldView;
		D3DMATRIX worldViewProjection;
		GlMultiply(&worldView, &p_device->m_world, &p_device->m_view);
		GlMultiply(&worldViewProjection, &worldView, &p_device->m_projection);
		// Direct3D's row-major matrix for row vectors is, read column-major,
		// GL's matrix for column vectors: uploaded as it is.
		gl->m_uniformMatrix4fv(p_device->m_matrixLocation, 1, GL_FALSE, &worldViewProjection._11);
	}
	viewport[0] = (GLfloat) p_device->m_viewport.X;
	viewport[1] = (GLfloat) p_device->m_viewport.Y;
	viewport[2] = (GLfloat) p_device->m_viewport.Width;
	viewport[3] = (GLfloat) p_device->m_viewport.Height;
	gl->m_uniform4fv(p_device->m_viewportLocation, 1, viewport);
	gl->m_uniform4fv(p_device->m_pretransformedLocation, 1, pretransformed);
	GlApplyState(p_device);
	return TRUE;
}

static LegoBool32 GlPrimitive(D3DPRIMITIVETYPE p_type, UINT p_primitives, GLenum* p_mode, GLsizei* p_count)
{
	switch (p_type) {
	case D3DPT_POINTLIST:
		*p_mode = GL_POINTS;
		*p_count = (GLsizei) p_primitives;
		return TRUE;
	case D3DPT_LINELIST:
		*p_mode = GL_LINES;
		*p_count = (GLsizei) (p_primitives * 2);
		return TRUE;
	case D3DPT_LINESTRIP:
		*p_mode = GL_LINE_STRIP;
		*p_count = (GLsizei) (p_primitives + 1);
		return TRUE;
	case D3DPT_TRIANGLELIST:
		*p_mode = GL_TRIANGLES;
		*p_count = (GLsizei) (p_primitives * 3);
		return TRUE;
	case D3DPT_TRIANGLESTRIP:
		*p_mode = GL_TRIANGLE_STRIP;
		*p_count = (GLsizei) (p_primitives + 2);
		return TRUE;
	case D3DPT_TRIANGLEFAN:
		*p_mode = GL_TRIANGLE_FAN;
		*p_count = (GLsizei) (p_primitives + 2);
		return TRUE;
	default:
		return FALSE;
	}
}

HRESULT HostRenderDeviceDrawIndexedPrimitive(
	HostRenderDevice* p_device,
	D3DPRIMITIVETYPE p_type,
	UINT,
	UINT,
	UINT p_startIndex,
	UINT p_primitiveCount
)
{
	GlDevice* device = GlDeviceOf(p_device);
	GLenum mode;
	GLsizei count;
	if (device->m_stream == NULL || device->m_indices == NULL ||
		!GlPrimitive(p_type, p_primitiveCount, &mode, &count)) {
		return D3DERR_INVALIDCALL;
	}
	// GLES 2 has no base-vertex draws: the attribute pointers carry it.
	if (!GlBindVertices(
			device,
			device->m_stream->m_bits + device->m_baseVertex * device->m_streamStride,
			device->m_streamStride
		)) {
		return D3DERR_INVALIDCALL;
	}
	device->m_gl.m_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
	device->m_gl.m_drawElements(mode, count, GL_UNSIGNED_SHORT, device->m_indices->m_bits + p_startIndex * 2);
	return D3D_OK;
}

HRESULT HostRenderDeviceDrawPrimitiveUP(
	HostRenderDevice* p_device,
	D3DPRIMITIVETYPE p_type,
	UINT p_primitiveCount,
	const void* p_vertices,
	UINT p_stride
)
{
	GlDevice* device = GlDeviceOf(p_device);
	GLenum mode;
	GLsizei count;
	if (!GlPrimitive(p_type, p_primitiveCount, &mode, &count) ||
		!GlBindVertices(device, (const BYTE*) p_vertices, p_stride)) {
		return D3DERR_INVALIDCALL;
	}
	device->m_gl.m_drawArrays(mode, 0, count);
	return D3D_OK;
}

HRESULT HostRenderDeviceProcessVertices(HostRenderDevice*, UINT, UINT, UINT, HostRenderVertexBuffer*, DWORD)
{
	// Only used with software vertex processing; the caps report hardware.
	return D3DERR_INVALIDCALL;
}

HRESULT HostRenderDeviceSetVertexShader(HostRenderDevice* p_device, DWORD p_fvf)
{
	GlDeviceOf(p_device)->m_fvf = p_fvf;
	return D3D_OK;
}

HRESULT HostRenderDeviceSetStreamSource(
	HostRenderDevice* p_device,
	UINT p_stream,
	HostRenderVertexBuffer* p_buffer,
	UINT p_stride
)
{
	GlDevice* device = GlDeviceOf(p_device);
	GlBuffer* buffer = GlVertexBufferOf(p_buffer);
	if (p_stream != 0) {
		return D3DERR_INVALIDCALL;
	}
	if (buffer != NULL) {
		++buffer->m_refs;
	}
	if (device->m_stream != NULL) {
		GlReleaseBuffer(device->m_stream);
	}
	device->m_stream = buffer;
	device->m_streamStride = p_stride;
	return D3D_OK;
}

HRESULT HostRenderDeviceSetIndices(HostRenderDevice* p_device, HostRenderIndexBuffer* p_buffer, UINT p_baseVertex)
{
	GlDevice* device = GlDeviceOf(p_device);
	GlBuffer* buffer = GlIndexBufferOf(p_buffer);
	if (buffer != NULL) {
		++buffer->m_refs;
	}
	if (device->m_indices != NULL) {
		GlReleaseBuffer(device->m_indices);
	}
	device->m_indices = buffer;
	device->m_baseVertex = p_baseVertex;
	return D3D_OK;
}

static void GlReleaseBindings(GlDevice* p_device)
{
	UINT stage;
	for (stage = 0; stage < 8; ++stage) {
		HostRenderDeviceSetTexture(reinterpret_cast<HostRenderDevice*>(p_device), stage, NULL);
	}
	HostRenderDeviceSetStreamSource(reinterpret_cast<HostRenderDevice*>(p_device), 0, NULL, 0);
	HostRenderDeviceSetIndices(reinterpret_cast<HostRenderDevice*>(p_device), NULL, 0);
}

// ---------------------------------------------------------------------------
// Textures and surfaces.

ULONG HostRenderBaseTextureAddRef(HostRenderBaseTexture* p_texture)
{
	return ++GlTextureOf(p_texture)->m_refs;
}

ULONG HostRenderBaseTextureRelease(HostRenderBaseTexture* p_texture)
{
	GlTexture* texture = GlTextureOf(p_texture);
	ULONG refs = --texture->m_refs;
	if (refs == 0) {
		GlDestroyTexture(texture);
	}
	return refs;
}

static HRESULT GlTextureSurface(GlTexture* p_texture, UINT p_face, UINT p_level, HostRenderSurface** p_surface)
{
	if (p_face >= p_texture->m_faces || p_level >= p_texture->m_levels) {
		*p_surface = NULL;
		return D3DERR_INVALIDCALL;
	}
	// A level surface holds a reference on its texture (COM: the surface's
	// own count is the texture's).
	++p_texture->m_refs;
	*p_surface = reinterpret_cast<HostRenderSurface*>(&p_texture->m_surfaces[p_face * p_texture->m_levels + p_level]);
	return D3D_OK;
}

HRESULT HostRenderTextureGetSurfaceLevel(HostRenderTexture* p_texture, UINT p_level, HostRenderSurface** p_surface)
{
	return GlTextureSurface(GlTextureOf(p_texture), 0, p_level, p_surface);
}

HRESULT HostRenderTextureAddDirtyRect(HostRenderTexture*, const RECT*)
{
	return D3D_OK; // UpdateTexture copies every level
}

HRESULT HostRenderCubeTextureGetCubeMapSurface(
	HostRenderCubeTexture* p_texture,
	D3DCUBEMAP_FACES p_face,
	UINT p_level,
	HostRenderSurface** p_surface
)
{
	return GlTextureSurface(GlTextureOf(p_texture), (UINT) p_face, p_level, p_surface);
}

HRESULT HostRenderCubeTextureAddDirtyRect(HostRenderCubeTexture*, D3DCUBEMAP_FACES, const RECT*)
{
	return D3D_OK;
}

ULONG HostRenderSurfaceAddRef(HostRenderSurface* p_surface)
{
	GlSurface* surface = GlSurfaceOf(p_surface);
	if (surface->m_kind == e_glSurfaceLevel) {
		return HostRenderBaseTextureAddRef(reinterpret_cast<HostRenderBaseTexture*>(surface->m_texture));
	}
	return ++surface->m_refs;
}

ULONG HostRenderSurfaceRelease(HostRenderSurface* p_surface)
{
	GlSurface* surface = GlSurfaceOf(p_surface);
	ULONG refs;
	if (surface->m_kind == e_glSurfaceLevel) {
		return HostRenderBaseTextureRelease(reinterpret_cast<HostRenderBaseTexture*>(surface->m_texture));
	}
	refs = --surface->m_refs;
	if (refs == 0 && surface->m_kind == e_glSurfaceImage) {
		free(surface->m_bits);
		free(surface);
	}
	// The back and depth buffers belong to the device.
	return refs;
}

HRESULT HostRenderSurfaceGetDesc(HostRenderSurface* p_surface, D3DSURFACE_DESC* p_description)
{
	GlSurface* surface = GlSurfaceOf(p_surface);
	memset(p_description, 0, sizeof(*p_description));
	p_description->Format = surface->m_format;
	p_description->Type = surface->m_kind == e_glSurfaceLevel ? D3DRTYPE_SURFACE : D3DRTYPE_SURFACE;
	p_description->Usage = surface->m_kind == e_glSurfaceBackBuffer ? D3DUSAGE_RENDERTARGET
						   : surface->m_kind == e_glSurfaceDepth    ? D3DUSAGE_DEPTHSTENCIL
																	: 0;
	p_description->Pool = surface->m_kind == e_glSurfaceImage ? D3DPOOL_SYSTEMMEM : D3DPOOL_DEFAULT;
	p_description->Size = surface->m_pitch * surface->m_height;
	p_description->Width = surface->m_width;
	p_description->Height = surface->m_height;
	return D3D_OK;
}

HRESULT HostRenderSurfaceLockRect(HostRenderSurface* p_surface, D3DLOCKED_RECT* p_locked, const RECT* p_rect, DWORD)
{
	GlSurface* surface = GlSurfaceOf(p_surface);
	UINT bytes = GlBytesPerPixel(surface->m_format);
	if (surface->m_bits == NULL || bytes == 0) {
		return D3DERR_INVALIDCALL; // the back and depth buffers are not lockable (as Direct3D 8 by default)
	}
	p_locked->Pitch = (INT) surface->m_pitch;
	p_locked->pBits = surface->m_bits;
	if (p_rect != NULL) {
		p_locked->pBits = surface->m_bits + p_rect->top * surface->m_pitch + p_rect->left * bytes;
	}
	return D3D_OK;
}

HRESULT HostRenderSurfaceUnlockRect(HostRenderSurface*)
{
	return D3D_OK; // uploading a DEFAULT texture's level is to do
}

HRESULT HostRenderLoadSurfaceFromSurface(HostRenderSurface* p_destination, HostRenderSurface* p_source, DWORD, D3DCOLOR)
{
	// Only reached for DXT targets, which this backend does not report.
	return GlCopySurface(GlSurfaceOf(p_source), GlSurfaceOf(p_destination));
}

// ---------------------------------------------------------------------------
// Vertex and index buffers: CPU memory, drawn from client arrays.

ULONG HostRenderVertexBufferRelease(HostRenderVertexBuffer* p_buffer)
{
	return GlReleaseBuffer(GlVertexBufferOf(p_buffer));
}

static HRESULT GlLockBuffer(GlBuffer* p_buffer, UINT p_offset, UINT p_size, BYTE** p_data)
{
	if (p_offset > p_buffer->m_length || (p_size != 0 && p_offset + p_size > p_buffer->m_length)) {
		*p_data = NULL;
		return D3DERR_INVALIDCALL;
	}
	*p_data = p_buffer->m_bits + p_offset;
	return D3D_OK;
}

HRESULT HostRenderVertexBufferLock(HostRenderVertexBuffer* p_buffer, UINT p_offset, UINT p_size, BYTE** p_data, DWORD)
{
	return GlLockBuffer(GlVertexBufferOf(p_buffer), p_offset, p_size, p_data);
}

HRESULT HostRenderVertexBufferUnlock(HostRenderVertexBuffer*)
{
	return D3D_OK;
}

ULONG HostRenderIndexBufferRelease(HostRenderIndexBuffer* p_buffer)
{
	return GlReleaseBuffer(GlIndexBufferOf(p_buffer));
}

HRESULT HostRenderIndexBufferLock(HostRenderIndexBuffer* p_buffer, UINT p_offset, UINT p_size, BYTE** p_data, DWORD)
{
	return GlLockBuffer(GlIndexBufferOf(p_buffer), p_offset, p_size, p_data);
}

HRESULT HostRenderIndexBufferUnlock(HostRenderIndexBuffer*)
{
	return D3D_OK;
}

// ---------------------------------------------------------------------------
// The GL function table.

int HostGlLoad(HostGlFunctions* p_functions, HostGlGetProcAddress p_getProcAddress)
{
	struct Entry {
		const char* m_name;
		void** m_slot;
	};
#define HOST_GL_ENTRY(name, member) {name, (void**) &p_functions->member}
	Entry entries[] = {
		HOST_GL_ENTRY("glGetError", m_getError),
		HOST_GL_ENTRY("glGetString", m_getString),
		HOST_GL_ENTRY("glEnable", m_enable),
		HOST_GL_ENTRY("glDisable", m_disable),
		HOST_GL_ENTRY("glViewport", m_viewport),
		HOST_GL_ENTRY("glClear", m_clear),
		HOST_GL_ENTRY("glClearColor", m_clearColor),
		HOST_GL_ENTRY("glClearStencil", m_clearStencil),
		HOST_GL_ENTRY("glColorMask", m_colorMask),
		HOST_GL_ENTRY("glDepthMask", m_depthMask),
		HOST_GL_ENTRY("glDepthFunc", m_depthFunc),
		HOST_GL_ENTRY("glBlendFunc", m_blendFunc),
		HOST_GL_ENTRY("glCullFace", m_cullFace),
		HOST_GL_ENTRY("glFrontFace", m_frontFace),
		HOST_GL_ENTRY("glPolygonOffset", m_polygonOffset),
		HOST_GL_ENTRY("glStencilFunc", m_stencilFunc),
		HOST_GL_ENTRY("glStencilOp", m_stencilOp),
		HOST_GL_ENTRY("glStencilMask", m_stencilMask),
		HOST_GL_ENTRY("glPixelStorei", m_pixelStorei),
		HOST_GL_ENTRY("glReadPixels", m_readPixels),
		HOST_GL_ENTRY("glDrawArrays", m_drawArrays),
		HOST_GL_ENTRY("glDrawElements", m_drawElements),
		HOST_GL_ENTRY("glBindBuffer", m_bindBuffer),
		HOST_GL_ENTRY("glCreateShader", m_createShader),
		HOST_GL_ENTRY("glShaderSource", m_shaderSource),
		HOST_GL_ENTRY("glCompileShader", m_compileShader),
		HOST_GL_ENTRY("glGetShaderiv", m_getShaderiv),
		HOST_GL_ENTRY("glGetShaderInfoLog", m_getShaderInfoLog),
		HOST_GL_ENTRY("glDeleteShader", m_deleteShader),
		HOST_GL_ENTRY("glCreateProgram", m_createProgram),
		HOST_GL_ENTRY("glAttachShader", m_attachShader),
		HOST_GL_ENTRY("glBindAttribLocation", m_bindAttribLocation),
		HOST_GL_ENTRY("glLinkProgram", m_linkProgram),
		HOST_GL_ENTRY("glGetProgramiv", m_getProgramiv),
		HOST_GL_ENTRY("glGetProgramInfoLog", m_getProgramInfoLog),
		HOST_GL_ENTRY("glDeleteProgram", m_deleteProgram),
		HOST_GL_ENTRY("glUseProgram", m_useProgram),
		HOST_GL_ENTRY("glGetUniformLocation", m_getUniformLocation),
		HOST_GL_ENTRY("glUniform4fv", m_uniform4fv),
		HOST_GL_ENTRY("glUniformMatrix4fv", m_uniformMatrix4fv),
		HOST_GL_ENTRY("glEnableVertexAttribArray", m_enableVertexAttribArray),
		HOST_GL_ENTRY("glDisableVertexAttribArray", m_disableVertexAttribArray),
		HOST_GL_ENTRY("glVertexAttribPointer", m_vertexAttribPointer),
		HOST_GL_ENTRY("glVertexAttrib4f", m_vertexAttrib4f),
	};
#undef HOST_GL_ENTRY
	size_t i;
	for (i = 0; i < sizeof(entries) / sizeof(entries[0]); ++i) {
		*entries[i].m_slot = p_getProcAddress(entries[i].m_name);
		if (*entries[i].m_slot == NULL) {
			return 0;
		}
	}
	return 1;
}

#endif // LR2_HOST_SDL && !LR2_HOST_RENDER_D3D8

#endif // LR2_PLATFORM_LAYER
