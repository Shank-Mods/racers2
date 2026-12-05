// Host layer, OpenGL 2.1 / OpenGL ES 2.0 backend of the render interface
// (platform/host/hostrender.h; design in docs/renderer-port.md, section 3).
// Used when LR2_HOST_RENDER_D3D8 is 0, with the SDL2 application backend
// (hostappsdl.cpp creates the window with SDL_WINDOW_OPENGL; the game's
// HWND is the SDL_Window pointer).
//
// The fixed-function pipeline is emulated with generated programs, one per
// state combination (hostrenderglprogram.cpp: the key, the GLSL, the state
// tables, formats and caps, all without GL calls and unit-tested in
// tests/test_render_gl.py). This file makes the GL calls:
//
//   objects      textures (GL textures for DEFAULT / MANAGED pools, CPU
//                levels for SYSTEMMEM and locked levels), cube textures,
//                surfaces, vertex and index buffers (buffer objects with a
//                CPU copy; locked ranges uploaded on Unlock, DISCARD
//                re-specifies), a streaming buffer for DrawPrimitiveUP
//   programs     a cache keyed by HostGlProgramKey; uniforms uploaded when
//                their group changed since the program last saw it
//   state        blend, depth, cull (with the winding rule), stencil
//                (INCR / DECR wrap), z bias, fill mode, dither, colour mask
//   targets      frame buffer objects for render-target textures (drawn
//                upside down so they sample as Direct3D's), the window
//   frame        clears (of the viewport, as Direct3D), present, vsync,
//                display modes and fullscreen through SDL, the back-buffer
//                read for captures (F10 and the test hooks)
//
// First built and run with SDL2 2.32.10 on Windows in stage 7a
// (docs/renderer-port.md 3.10: what was checked and the issues found).
#include "portable.h"

#if LR2_PLATFORM_LAYER

#include "platform/host/hostconfig.h"

#if LR2_HOST_SDL && !LR2_HOST_RENDER_D3D8

#include "hostgl.h"
#include "hostrenderglprogram.h"
#include "platform/host/hostrender.h"
#include "platform/host/hostsettings.h"

#include <SDL.h>
#include <stdio.h>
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

struct GlDevice;
struct GlTexture;

struct GlSurface {
	LegoU32 m_refs;
	GlSurfaceKind m_kind;
	GlTexture* m_texture; // levels: the owner (holds the references)
	UINT m_face;
	UINT m_level;
	D3DFORMAT m_format;
	UINT m_width;
	UINT m_height;
	UINT m_pitch;
	UINT m_size;
	BYTE* m_bits; // levels of GL textures: allocated on the first lock
};

struct GlTexture {
	LegoU32 m_refs;
	GlDevice* m_device;
	LegoBool32 m_cube;
	D3DFORMAT m_format;
	D3DPOOL m_pool;
	DWORD m_usage;
	UINT m_levels;
	UINT m_faces;
	LegoBool32 m_completeChain; // levels down to 1 x 1 (GLES 2 mipmapping needs it)
	GlSurface* m_surfaces;      // m_faces * m_levels, face-major
	GLuint m_name;              // 0: CPU only (SYSTEMMEM)
	GLenum m_appliedWrapS;      // sampler state last set on the GL texture
	GLenum m_appliedWrapT;
	GLenum m_appliedMin;
	GLenum m_appliedMag;
	GLuint m_framebuffer; // as a render target (level 0)
	GLuint m_depthbuffer;
};

struct GlBuffer {
	LegoU32 m_refs;
	GlDevice* m_device;
	UINT m_length;
	DWORD m_usage;
	DWORD m_format; // FVF (vertex buffers) or D3DFORMAT (index buffers)
	GLenum m_target;
	BYTE* m_bits;
	GLuint m_name;
	UINT m_lockOffset;
	UINT m_lockSize;
	DWORD m_lockFlags;
	LegoBool32 m_specified; // glBufferData done
};

struct GlRender {
	LegoU32 m_refs;
};

// Uniform groups: a program re-uploads a group when the device's version of
// it is newer than the one it last saw.
enum GlUniformGroup {
	e_glGroupTransforms, // world-view, projection, normal matrix
	e_glGroupViewport,   // viewport, depth range
	e_glGroupTextureTransforms,
	e_glGroupLights,
	e_glGroupMaterial,
	e_glGroupConstants, // texture factor, ambient, fog, alpha reference
	e_glGroupCount
};

struct GlProgram {
	HostGlProgramKey m_key;
	LegoU32 m_hash;
	GLuint m_program;
	LegoU8 m_attributes[HOST_GL_MAX_ATTRIBUTES];
	LegoU32 m_attributeCount;
	GLint m_worldView;
	GLint m_projection;
	GLint m_normalMatrix;
	GLint m_viewport;
	GLint m_depthRange;
	GLint m_textureMatrices[HOST_GL_STAGES];
	GLint m_textureFactor;
	GLint m_ambient;
	GLint m_material;
	GLint m_light;
	GLint m_fog;
	GLint m_fogColor;
	GLint m_alphaReference;
	LegoU32 m_seen[e_glGroupCount];
	LegoBool32 m_dumped; // its source is in the draw log
};

struct GlDevice {
	LegoU32 m_refs;
	SDL_Window* m_window;
	SDL_GLContext m_context;
	HostGlFunctions m_gl;
	HostGlFeatures m_features;
	D3DPRESENT_PARAMETERS m_parameters;

	DWORD m_renderStates[256];
	DWORD m_stageStates[HOST_GL_STAGES][32];
	D3DMATRIX m_world;
	D3DMATRIX m_view;
	D3DMATRIX m_projection;
	D3DMATRIX m_textureTransforms[HOST_GL_STAGES];
	D3DVIEWPORT8 m_viewport;
	D3DMATERIAL8 m_material;
	D3DLIGHT8 m_lights[HOST_GL_LIGHTS];
	BOOL m_lightEnabled[HOST_GL_LIGHTS];
	GlTexture* m_textures[HOST_GL_STAGES];
	DWORD m_fvf;
	GlBuffer* m_stream;
	UINT m_streamStride;
	GlBuffer* m_indices;
	UINT m_baseVertex;
	GlSurface m_backBuffer;
	GlSurface m_depthBuffer;
	GlSurface* m_renderTarget; // m_backBuffer or a texture's level 0

	// Programs.
	GlProgram* m_programs;
	LegoU32 m_programCount;
	LegoU32 m_programCapacity;
	GlProgram* m_program; // for the current key
	LegoBool32 m_keyDirty;
	LegoBool32 m_stateDirty;
	LegoU32 m_versions[e_glGroupCount];

	// GL bindings this backend tracks.
	GLuint m_streamBuffer; // DrawPrimitiveUP
	GLuint m_boundTextures[HOST_GL_STAGES];
	GLenum m_boundTargets[HOST_GL_STAGES];
	LegoU32 m_enabledAttributes; // bit per slot
	GLuint m_usedProgram;

	BYTE* m_scratch; // texel conversions
	UINT m_scratchSize;

	// The draw log (LR2_GL_DUMP, below).
	FILE* m_dump;
	LegoU32 m_dumpAt;     // SDL_GetTicks() after which the next frame is logged
	LegoBool32 m_dumping; // this frame is being logged

	// Frame pacing (the FrameCap setting; hostrenderglprogram.h).
	HostGlFrameCap m_frameCap;
	HostGlFramePacer m_pacer;
	HostU64 m_counterFrequency;
};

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

static LegoBool32 GlBigEndian()
{
	const LegoU16 probe = 0x0102;
	return *(const LegoU8*) &probe == 0x01;
}

// What the adapter is assumed to offer before a context exists (the game
// asks for caps and formats before it creates the device): the window is
// created with a 24-bit depth and 8-bit stencil buffer (hostappsdl.cpp).
static void GlAssumedFeatures(HostGlFeatures* p_features)
{
	memset(p_features, 0, sizeof(*p_features));
	p_features->m_gles = LR2_HOST_RENDER_GLES;
	p_features->m_bgra = !LR2_HOST_RENDER_GLES;
	p_features->m_packedDepthStencil = TRUE;
	p_features->m_mirroredRepeat = TRUE;
	p_features->m_maxTextureSize = 2048;
	p_features->m_textureUnits = 8;
	p_features->m_bigEndian = GlBigEndian();
}

static LegoBool32 GlHasExtension(const char* p_extensions, const char* p_name)
{
	size_t length = strlen(p_name);
	const char* at = p_extensions;
	while (at != NULL && (at = strstr(at, p_name)) != NULL) {
		if ((at == p_extensions || at[-1] == ' ') && (at[length] == ' ' || at[length] == '\0')) {
			return TRUE;
		}
		at += length;
	}
	return FALSE;
}

static void GlDetectFeatures(GlDevice* p_device)
{
	HostGlFunctions* gl = &p_device->m_gl;
	HostGlFeatures* features = &p_device->m_features;
	const char* version = (const char*) gl->m_getString(GL_VERSION);
	const char* extensions = (const char*) gl->m_getString(GL_EXTENSIONS);
	GLint value = 0;
	GlAssumedFeatures(features);
	features->m_gles = version != NULL && strstr(version, "OpenGL ES") != NULL;
	features->m_bgra = !features->m_gles || GlHasExtension(extensions, "GL_EXT_texture_format_BGRA8888");
	features->m_s3tc =
		gl->m_compressedTexImage2D != NULL && GlHasExtension(extensions, "GL_EXT_texture_compression_s3tc");
	gl->m_getIntegerv(GL_STENCIL_BITS, &value);
	features->m_packedDepthStencil = value >= 8;
	gl->m_getIntegerv(GL_MAX_TEXTURE_SIZE, &value);
	features->m_maxTextureSize = value > 0 ? (LegoU32) value : 2048;
	gl->m_getIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, &value);
	features->m_textureUnits = value > 0 ? (LegoU32) value : 8;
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
	// A vendor that is not NVIDIA: ConfigureNvidiaWorkaround stays off.
	memset(p_identifier, 0, sizeof(*p_identifier));
	strcpy(p_identifier->Driver, "opengl");
	strcpy(p_identifier->Description, LR2_HOST_RENDER_GLES ? "OpenGL ES 2.0" : "OpenGL 2.1");
	return D3D_OK;
}

// Display modes: SDL's for display 0, each in 32 and 16 bits (the game picks
// its colour depth from the mode's format); a fixed list when SDL has none.
static const LegoU32 g_glFallbackModes[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 1024}, {1600, 1200}};

static UINT GlBaseModeCount()
{
	int count = SDL_GetNumDisplayModes(0);
	return count > 0 ? (UINT) count : (UINT) (sizeof(g_glFallbackModes) / sizeof(g_glFallbackModes[0]));
}

static void GlBaseMode(UINT p_index, D3DDISPLAYMODE* p_mode)
{
	SDL_DisplayMode mode;
	if (SDL_GetNumDisplayModes(0) > 0 && SDL_GetDisplayMode(0, (int) p_index, &mode) == 0) {
		p_mode->Width = (UINT) mode.w;
		p_mode->Height = (UINT) mode.h;
		p_mode->RefreshRate = (UINT) mode.refresh_rate;
		return;
	}
	p_mode->Width = g_glFallbackModes[p_index][0];
	p_mode->Height = g_glFallbackModes[p_index][1];
	p_mode->RefreshRate = 60;
}

UINT HostRenderGetAdapterModeCount(HostRender*, UINT p_adapter)
{
	return p_adapter == 0 ? 2 * GlBaseModeCount() : 0;
}

HRESULT HostRenderEnumAdapterModes(HostRender*, UINT p_adapter, UINT p_mode, D3DDISPLAYMODE* p_displayMode)
{
	if (p_adapter != 0 || p_mode >= 2 * GlBaseModeCount()) {
		return D3DERR_INVALIDCALL;
	}
	GlBaseMode(p_mode >> 1, p_displayMode);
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
		mode.format = 0;
	}
	p_displayMode->Width = (UINT) mode.w;
	p_displayMode->Height = (UINT) mode.h;
	p_displayMode->RefreshRate = (UINT) mode.refresh_rate;
	p_displayMode->Format = mode.format != 0 && SDL_BITSPERPIXEL(mode.format) == 16 ? D3DFMT_R5G6B5 : D3DFMT_X8R8G8B8;
	return D3D_OK;
}

HRESULT HostRenderCheckDeviceFormat(
	HostRender*,
	UINT p_adapter,
	D3DDEVTYPE,
	D3DFORMAT,
	DWORD p_usage,
	D3DRESOURCETYPE p_resourceType,
	D3DFORMAT p_checkFormat
)
{
	HostGlFeatures features;
	if (p_adapter != 0) {
		return D3DERR_INVALIDCALL;
	}
	GlAssumedFeatures(&features);
	return HostGlCheckFormat(&features, p_usage, p_resourceType, p_checkFormat);
}

HRESULT HostRenderCheckDeviceMultiSampleType(HostRender*, UINT, D3DDEVTYPE, D3DFORMAT, BOOL, D3DMULTISAMPLE_TYPE)
{
	// The context's samples are chosen with the window (SDL attributes);
	// the game then draws without Direct3D's multisample types.
	return D3DERR_NOTAVAILABLE;
}

HRESULT HostRenderGetDeviceCaps(HostRender*, UINT p_adapter, D3DDEVTYPE, D3DCAPS8* p_caps)
{
	HostGlFeatures features;
	if (p_adapter != 0) {
		return D3DERR_INVALIDCALL;
	}
	GlAssumedFeatures(&features);
	HostGlFillCaps(&features, p_caps);
	return D3D_OK;
}

// The FrameCap setting (user group, next to Language; settings.ini or the
// registry, whichever the settings backend is).
static void GlReadFrameCap(HostGlFrameCap* p_cap)
{
	LegoChar text[32];
	LegoU32 bytes = sizeof(text);
	HostSettings* settings = HostOpenSettings(e_hostSettingsUser, "Software\\LEGO media\\games\\LEGO Racers 2", NULL);
	LegoBool32 found = settings != NULL && HostReadSettingString(settings, "FrameCap", text, &bytes);
	HostCloseSettings(settings);
	HostGlParseFrameCap(found ? text : NULL, p_cap);
}

// The refresh rate of the display the window is on (0: unknown).
static LegoS32 GlRefreshRate(SDL_Window* p_window)
{
	SDL_DisplayMode mode;
	LegoS32 display = SDL_GetWindowDisplayIndex(p_window);
	memset(&mode, 0, sizeof(mode));
	if (SDL_GetCurrentDisplayMode(display >= 0 ? display : 0, &mode) != 0) {
		return 0;
	}
	return mode.refresh_rate;
}

// Fullscreen with the chosen mode, or windowed at the back buffer's size;
// vsync as Direct3D 8 in fullscreen (INTERVAL_ONE), and in a window as the
// FrameCap setting says (Direct3D 8 never waits there); the limiter behind
// it.
static void GlApplyPresentation(GlDevice* p_device, const D3DPRESENT_PARAMETERS* p_parameters)
{
	if (!p_parameters->Windowed) {
		SDL_DisplayMode mode;
		memset(&mode, 0, sizeof(mode));
		mode.w = (int) p_parameters->BackBufferWidth;
		mode.h = (int) p_parameters->BackBufferHeight;
		mode.refresh_rate = (int) p_parameters->FullScreen_RefreshRateInHz;
		SDL_SetWindowDisplayMode(p_device->m_window, &mode);
		SDL_SetWindowFullscreen(p_device->m_window, SDL_WINDOW_FULLSCREEN);
	}
	else {
		SDL_SetWindowFullscreen(p_device->m_window, 0);
		SDL_SetWindowSize(
			p_device->m_window,
			(int) p_parameters->BackBufferWidth,
			(int) p_parameters->BackBufferHeight
		);
	}
	LegoS32 interval = HostGlSwapInterval(
		&p_device->m_frameCap,
		p_parameters->Windowed,
		p_parameters->FullScreen_PresentationInterval == D3DPRESENT_INTERVAL_ONE
	);
	LegoBool32 vsync = SDL_GL_SetSwapInterval(interval) == 0 && interval != 0;
	HostGlFramePacerStart(
		&p_device->m_pacer,
		p_device->m_counterFrequency,
		HostGlFrameLimitMillirate(&p_device->m_frameCap, GlRefreshRate(p_device->m_window), vsync)
	);
	p_device->m_backBuffer.m_width = p_device->m_depthBuffer.m_width = p_parameters->BackBufferWidth;
	p_device->m_backBuffer.m_height = p_device->m_depthBuffer.m_height = p_parameters->BackBufferHeight;
	p_device->m_backBuffer.m_format = p_parameters->BackBufferFormat == D3DFMT_R5G6B5 ? D3DFMT_R5G6B5 : D3DFMT_X8R8G8B8;
}

static void GlSetIdentity(D3DMATRIX* p_matrix)
{
	memset(p_matrix, 0, sizeof(*p_matrix));
	p_matrix->_11 = p_matrix->_22 = p_matrix->_33 = p_matrix->_44 = 1.0f;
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
	if (device->m_context == NULL || !HostGlLoad(&device->m_gl, (HostGlGetProcAddress) SDL_GL_GetProcAddress)) {
		if (device->m_context != NULL) {
			SDL_GL_DeleteContext(device->m_context);
		}
		free(device);
		return D3DERR_NOTAVAILABLE;
	}
	GlDetectFeatures(device);

	device->m_backBuffer.m_refs = 1;
	device->m_backBuffer.m_kind = e_glSurfaceBackBuffer;
	device->m_depthBuffer.m_refs = 1;
	device->m_depthBuffer.m_kind = e_glSurfaceDepth;
	device->m_depthBuffer.m_format = p_presentationParameters->AutoDepthStencilFormat;
	device->m_renderTarget = &device->m_backBuffer;
	GlReadFrameCap(&device->m_frameCap);
	device->m_counterFrequency = SDL_GetPerformanceFrequency();
	GlApplyPresentation(device, p_presentationParameters);

	HostGlDefaultStates(device->m_renderStates, device->m_stageStates);
	for (stage = 0; stage < HOST_GL_STAGES; ++stage) {
		GlSetIdentity(&device->m_textureTransforms[stage]);
	}
	GlSetIdentity(&device->m_world);
	GlSetIdentity(&device->m_view);
	GlSetIdentity(&device->m_projection);
	device->m_viewport.Width = p_presentationParameters->BackBufferWidth;
	device->m_viewport.Height = p_presentationParameters->BackBufferHeight;
	device->m_viewport.MaxZ = 1.0f;
	device->m_keyDirty = TRUE;
	device->m_stateDirty = TRUE;
	for (stage = 0; stage < e_glGroupCount; ++stage) {
		device->m_versions[stage] = 1;
	}

	// LR2_GL_DUMP=<file> (with LR2_GL_DUMP_SECONDS=<s>, default 10): every
	// draw of the first frame begun that many seconds after the device was
	// made, with the states it was drawn with, and the source of each
	// program it used. A diagnostic for comparing with the Direct3D 8
	// picture (docs/renderer-port.md 3.9).
	if (getenv("LR2_GL_DUMP") != NULL && getenv("LR2_GL_DUMP")[0] != '\0') {
		const char* seconds = getenv("LR2_GL_DUMP_SECONDS");
		device->m_dump = fopen(getenv("LR2_GL_DUMP"), "w");
		device->m_dumpAt = SDL_GetTicks() + (LegoU32) ((seconds != NULL ? atof(seconds) : 10.0) * 1000.0);
	}
	device->m_gl.m_genBuffers(1, &device->m_streamBuffer);
	device->m_gl.m_pixelStorei(GL_UNPACK_ALIGNMENT, 1);
	device->m_gl.m_pixelStorei(GL_PACK_ALIGNMENT, 1);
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
	LegoU32 i;
	if (refs == 0) {
		GlReleaseBindings(device);
		for (i = 0; i < device->m_programCount; ++i) {
			device->m_gl.m_deleteProgram(device->m_programs[i].m_program);
		}
		free(device->m_programs);
		device->m_gl.m_deleteBuffers(1, &device->m_streamBuffer);
		free(device->m_scratch);
		if (device->m_dump != NULL) {
			fclose(device->m_dump);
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
	// Nothing is lost (the game re-creates its default-pool resources
	// anyway); the mode, size and vsync change.
	GlDevice* device = GlDeviceOf(p_device);
	device->m_parameters = *p_presentationParameters;
	GlApplyPresentation(device, p_presentationParameters);
	return D3D_OK;
}

// The sleeping limiter: waits until this frame may be shown. Sleeps in
// whole milliseconds while more than 2 ms are left, then yields.
static void GlPaceFrame(GlDevice* p_device)
{
	HostU64 now = SDL_GetPerformanceCounter();
	HostU64 wait = HostGlFramePacerWait(&p_device->m_pacer, now);
	HostU64 end = now + wait;
	while (wait != 0 && now < end) {
		HostU64 milliseconds = (end - now) * 1000 / p_device->m_counterFrequency;
		SDL_Delay(milliseconds > 2 ? (Uint32) (milliseconds - 1) : 0);
		now = SDL_GetPerformanceCounter();
	}
}

HRESULT HostRenderDevicePresent(HostRenderDevice* p_device, const RECT*, const RECT*, HWND, const RGNDATA*)
{
	GlDevice* device = GlDeviceOf(p_device);
	GlPaceFrame(device);
	SDL_GL_SwapWindow(device->m_window);
	if (device->m_dumping) {
		fclose(device->m_dump);
		device->m_dump = NULL;
		device->m_dumping = FALSE;
	}
	else if (device->m_dump != NULL && SDL_GetTicks() >= device->m_dumpAt) {
		device->m_dumping = TRUE;
	}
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

// ---------------------------------------------------------------------------
// Textures.

static BYTE* GlScratch(GlDevice* p_device, UINT p_size)
{
	if (p_size > p_device->m_scratchSize) {
		BYTE* scratch = (BYTE*) realloc(p_device->m_scratch, p_size);
		if (scratch == NULL) {
			return NULL;
		}
		p_device->m_scratch = scratch;
		p_device->m_scratchSize = p_size;
	}
	return p_device->m_scratch;
}

static GLenum GlTextureTarget(const GlTexture* p_texture)
{
	return p_texture->m_cube ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D;
}

// Binds on unit 0 for uploads (the draw-time binding cache learns of it).
static void GlBindForUpload(GlDevice* p_device, GlTexture* p_texture)
{
	HostGlFunctions* gl = &p_device->m_gl;
	gl->m_activeTexture(GL_TEXTURE0);
	gl->m_bindTexture(GlTextureTarget(p_texture), p_texture->m_name);
	p_device->m_boundTextures[0] = p_texture->m_name;
	p_device->m_boundTargets[0] = GlTextureTarget(p_texture);
}

// One level of a GL texture from Direct3D-format bits (NULL: storage only).
static void GlUploadLevel(GlTexture* p_texture, UINT p_face, UINT p_level, const BYTE* p_bits, UINT p_pitch)
{
	GlDevice* device = p_texture->m_device;
	HostGlFunctions* gl = &device->m_gl;
	const GlSurface* surface = &p_texture->m_surfaces[p_face * p_texture->m_levels + p_level];
	GLenum target = p_texture->m_cube ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + p_face : GL_TEXTURE_2D;
	HostGlTextureFormat info;
	const BYTE* data = p_bits;
	if (p_texture->m_name == 0 || !HostGlDescribeTextureFormat(p_texture->m_format, &device->m_features, &info)) {
		return;
	}
	GlBindForUpload(device, p_texture);
	if (info.m_blockBytes != 0) {
		if (p_bits != NULL && gl->m_compressedTexImage2D != NULL) {
			gl->m_compressedTexImage2D(
				target,
				(GLint) p_level,
				info.m_internalFormat,
				(GLsizei) surface->m_width,
				(GLsizei) surface->m_height,
				0,
				(GLsizei) surface->m_size,
				p_bits
			);
		}
		return;
	}
	if (p_bits != NULL &&
		(info.m_conversion != e_hostGlTexelsAsTheyAre || p_pitch != surface->m_width * info.m_bytesPerPixel)) {
		BYTE* scratch = GlScratch(device, surface->m_width * surface->m_height * info.m_uploadBytesPerPixel);
		if (scratch == NULL) {
			return;
		}
		HostGlConvertTexels(&info, p_bits, p_pitch, surface->m_width, surface->m_height, scratch);
		data = scratch;
	}
	gl->m_texImage2D(
		target,
		(GLint) p_level,
		(GLint) info.m_internalFormat,
		(GLsizei) surface->m_width,
		(GLsizei) surface->m_height,
		0,
		info.m_format,
		info.m_type,
		data
	);
}

static GlTexture* GlCreateTexture(
	GlDevice* p_device,
	UINT p_width,
	UINT p_height,
	UINT p_levels,
	DWORD p_usage,
	D3DFORMAT p_format,
	D3DPOOL p_pool,
	UINT p_faces
)
{
	GlTexture* texture;
	UINT largest = p_width > p_height ? p_width : p_height;
	UINT fullChain = 1;
	UINT level;
	UINT face;
	if (HostGlSurfaceBytes(p_format, 1, 1, NULL) == 0 || p_width == 0 || p_height == 0) {
		return NULL;
	}
	while (largest > 1) {
		largest >>= 1;
		++fullChain;
	}
	if (p_levels == 0 || p_levels > fullChain) {
		p_levels = fullChain; // all levels down to 1 x 1
	}
	texture = (GlTexture*) calloc(1, sizeof(GlTexture));
	if (texture == NULL) {
		return NULL;
	}
	texture->m_refs = 1;
	texture->m_device = p_device;
	texture->m_cube = p_faces == 6;
	texture->m_format = p_format;
	texture->m_pool = p_pool;
	texture->m_usage = p_usage;
	texture->m_levels = p_levels;
	texture->m_faces = p_faces;
	texture->m_completeChain = p_levels == fullChain;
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
			surface->m_face = face;
			surface->m_level = level;
			surface->m_format = p_format;
			surface->m_width = width;
			surface->m_height = height;
			surface->m_size = HostGlSurfaceBytes(p_format, width, height, &surface->m_pitch);
			width = width > 1 ? width >> 1 : 1;
			height = height > 1 ? height >> 1 : 1;
		}
	}
	if (p_pool != D3DPOOL_SYSTEMMEM) {
		// A GL texture with every level's storage; SYSTEMMEM textures (the
		// game's "primary" copies) stay in CPU memory.
		HostGlFunctions* gl = &p_device->m_gl;
		HostGlTextureFormat info;
		if (!HostGlDescribeTextureFormat(p_format, &p_device->m_features, &info)) {
			free(texture->m_surfaces);
			free(texture);
			return NULL;
		}
		gl->m_genTextures(1, &texture->m_name);
		GlBindForUpload(p_device, texture);
		if (!p_device->m_features.m_gles) {
			gl->m_texParameteri(GlTextureTarget(texture), GL_TEXTURE_MAX_LEVEL, (GLint) (p_levels - 1));
		}
		for (face = 0; face < p_faces; ++face) {
			for (level = 0; level < p_levels; ++level) {
				GlUploadLevel(texture, face, level, NULL, 0);
			}
		}
	}
	return texture;
}

static void GlDestroyTexture(GlTexture* p_texture)
{
	GlDevice* device = p_texture->m_device;
	UINT i;
	for (i = 0; i < p_texture->m_faces * p_texture->m_levels; ++i) {
		free(p_texture->m_surfaces[i].m_bits);
	}
	if (p_texture->m_name != 0) {
		for (i = 0; i < HOST_GL_STAGES; ++i) {
			if (device->m_boundTextures[i] == p_texture->m_name) {
				device->m_boundTextures[i] = 0;
			}
		}
		device->m_gl.m_deleteTextures(1, &p_texture->m_name);
	}
	if (p_texture->m_framebuffer != 0) {
		device->m_gl.m_deleteFramebuffers(1, &p_texture->m_framebuffer);
	}
	if (p_texture->m_depthbuffer != 0) {
		device->m_gl.m_deleteRenderbuffers(1, &p_texture->m_depthbuffer);
	}
	free(p_texture->m_surfaces);
	free(p_texture);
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
	GlTexture* texture =
		GlCreateTexture(GlDeviceOf(p_device), p_width, p_height, p_levels, p_usage, p_format, p_pool, 1);
	*p_texture = reinterpret_cast<HostRenderTexture*>(texture);
	return texture != NULL ? D3D_OK : D3DERR_INVALIDCALL;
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
	GlTexture* texture =
		GlCreateTexture(GlDeviceOf(p_device), p_edgeLength, p_edgeLength, p_levels, p_usage, p_format, p_pool, 6);
	*p_texture = reinterpret_cast<HostRenderCubeTexture*>(texture);
	return texture != NULL ? D3D_OK : D3DERR_INVALIDCALL;
}

// ---------------------------------------------------------------------------
// Vertex and index buffers: buffer objects with a CPU copy.

static GlBuffer* GlCreateBuffer(GlDevice* p_device, UINT p_length, DWORD p_usage, DWORD p_format, GLenum p_target)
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
	buffer->m_device = p_device;
	buffer->m_length = p_length;
	buffer->m_usage = p_usage;
	buffer->m_format = p_format;
	buffer->m_target = p_target;
	p_device->m_gl.m_genBuffers(1, &buffer->m_name);
	return buffer;
}

static ULONG GlReleaseBuffer(GlBuffer* p_buffer)
{
	ULONG refs = --p_buffer->m_refs;
	if (refs == 0) {
		p_buffer->m_device->m_gl.m_deleteBuffers(1, &p_buffer->m_name);
		free(p_buffer->m_bits);
		free(p_buffer);
	}
	return refs;
}

HRESULT HostRenderDeviceCreateVertexBuffer(
	HostRenderDevice* p_device,
	UINT p_length,
	DWORD p_usage,
	DWORD p_fvf,
	D3DPOOL,
	HostRenderVertexBuffer** p_buffer
)
{
	GlBuffer* buffer = GlCreateBuffer(GlDeviceOf(p_device), p_length, p_usage, p_fvf, GL_ARRAY_BUFFER);
	*p_buffer = reinterpret_cast<HostRenderVertexBuffer*>(buffer);
	return buffer != NULL ? D3D_OK : E_OUTOFMEMORY;
}

HRESULT HostRenderDeviceCreateIndexBuffer(
	HostRenderDevice* p_device,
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
		return D3DERR_INVALIDCALL; // the game only makes 16-bit indices (and GLES 2 has no others)
	}
	buffer = GlCreateBuffer(GlDeviceOf(p_device), p_length, p_usage, p_format, GL_ELEMENT_ARRAY_BUFFER);
	*p_buffer = reinterpret_cast<HostRenderIndexBuffer*>(buffer);
	return buffer != NULL ? D3D_OK : E_OUTOFMEMORY;
}

static HRESULT GlLockBuffer(GlBuffer* p_buffer, UINT p_offset, UINT p_size, BYTE** p_data, DWORD p_flags)
{
	if (p_offset > p_buffer->m_length || (p_size != 0 && p_offset + p_size > p_buffer->m_length)) {
		*p_data = NULL;
		return D3DERR_INVALIDCALL;
	}
	p_buffer->m_lockOffset = p_offset;
	p_buffer->m_lockSize = p_size != 0 ? p_size : p_buffer->m_length - p_offset;
	p_buffer->m_lockFlags = p_flags;
	*p_data = p_buffer->m_bits + p_offset;
	return D3D_OK;
}

static HRESULT GlUnlockBuffer(GlBuffer* p_buffer)
{
	HostGlFunctions* gl = &p_buffer->m_device->m_gl;
	gl->m_bindBuffer(p_buffer->m_target, p_buffer->m_name);
	if (!p_buffer->m_specified || (p_buffer->m_lockFlags & D3DLOCK_DISCARD) != 0 ||
		p_buffer->m_lockSize == p_buffer->m_length) {
		// The whole buffer (re-specifying lets the driver hand out new storage
		// instead of waiting for draws still reading the old).
		gl->m_bufferData(
			p_buffer->m_target,
			(GLsizeiptr) p_buffer->m_length,
			p_buffer->m_bits,
			(p_buffer->m_usage & D3DUSAGE_DYNAMIC) != 0 ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW
		);
		p_buffer->m_specified = TRUE;
	}
	else if (p_buffer->m_lockSize != 0) {
		gl->m_bufferSubData(
			p_buffer->m_target,
			(GLintptr) p_buffer->m_lockOffset,
			(GLsizeiptr) p_buffer->m_lockSize,
			p_buffer->m_bits + p_buffer->m_lockOffset
		);
	}
	p_buffer->m_lockSize = 0;
	return D3D_OK;
}

ULONG HostRenderVertexBufferRelease(HostRenderVertexBuffer* p_buffer)
{
	return GlReleaseBuffer(GlVertexBufferOf(p_buffer));
}

HRESULT HostRenderVertexBufferLock(
	HostRenderVertexBuffer* p_buffer,
	UINT p_offset,
	UINT p_size,
	BYTE** p_data,
	DWORD p_flags
)
{
	return GlLockBuffer(GlVertexBufferOf(p_buffer), p_offset, p_size, p_data, p_flags);
}

HRESULT HostRenderVertexBufferUnlock(HostRenderVertexBuffer* p_buffer)
{
	return GlUnlockBuffer(GlVertexBufferOf(p_buffer));
}

ULONG HostRenderIndexBufferRelease(HostRenderIndexBuffer* p_buffer)
{
	return GlReleaseBuffer(GlIndexBufferOf(p_buffer));
}

HRESULT HostRenderIndexBufferLock(
	HostRenderIndexBuffer* p_buffer,
	UINT p_offset,
	UINT p_size,
	BYTE** p_data,
	DWORD p_flags
)
{
	return GlLockBuffer(GlIndexBufferOf(p_buffer), p_offset, p_size, p_data, p_flags);
}

HRESULT HostRenderIndexBufferUnlock(HostRenderIndexBuffer* p_buffer)
{
	return GlUnlockBuffer(GlIndexBufferOf(p_buffer));
}

// ---------------------------------------------------------------------------
// Surfaces, copies and captures.

HRESULT HostRenderDeviceCreateImageSurface(
	HostRenderDevice*,
	UINT p_width,
	UINT p_height,
	D3DFORMAT p_format,
	HostRenderSurface** p_surface
)
{
	GlSurface* surface;
	UINT size;
	UINT pitch;
	*p_surface = NULL;
	size = HostGlSurfaceBytes(p_format, p_width, p_height, &pitch);
	if (size == 0) {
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
	surface->m_pitch = pitch;
	surface->m_size = size;
	surface->m_bits = (BYTE*) calloc(1, size);
	if (surface->m_bits == NULL) {
		free(surface);
		return E_OUTOFMEMORY;
	}
	*p_surface = reinterpret_cast<HostRenderSurface*>(surface);
	return D3D_OK;
}

static BYTE* GlSurfaceBits(GlSurface* p_surface)
{
	if (p_surface->m_bits == NULL && p_surface->m_size != 0) {
		p_surface->m_bits = (BYTE*) calloc(1, p_surface->m_size);
	}
	return p_surface->m_bits;
}

static void GlBindTarget(GlDevice* p_device, GlSurface* p_target);

// The window's colour buffer into a CPU surface (A8R8G8B8, X8R8G8B8,
// R5G6B5, X1R5G5B5): the captures (F10 and the test hooks). The top-left
// part when the surface is smaller.
static HRESULT GlReadBackBuffer(GlDevice* p_device, GlSurface* p_destination)
{
	UINT width = p_device->m_backBuffer.m_width;
	UINT height = p_device->m_backBuffer.m_height;
	GlSurface* target = p_device->m_renderTarget;
	BYTE* rgba;
	BYTE* bits = GlSurfaceBits(p_destination);
	LegoBool32 converted;
	if (bits == NULL) {
		return D3DERR_INVALIDCALL;
	}
	if (width > p_destination->m_width) {
		width = p_destination->m_width;
	}
	if (height > p_destination->m_height) {
		height = p_destination->m_height;
	}
	rgba = GlScratch(p_device, width * height * 4);
	if (rgba == NULL) {
		return E_OUTOFMEMORY;
	}
	if (target != &p_device->m_backBuffer) {
		GlBindTarget(p_device, &p_device->m_backBuffer);
	}
	p_device->m_gl.m_readPixels(
		0,
		(GLint) (p_device->m_backBuffer.m_height - height),
		(GLsizei) width,
		(GLsizei) height,
		GL_RGBA,
		GL_UNSIGNED_BYTE,
		rgba
	);
	if (target != &p_device->m_backBuffer) {
		GlBindTarget(p_device, target);
	}
	converted = HostGlConvertReadback(rgba, width, height, p_destination->m_format, bits, p_destination->m_pitch);
	return converted ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT GlCopySurface(GlSurface* p_source, GlSurface* p_destination)
{
	const BYTE* source = GlSurfaceBits(p_source);
	BYTE* destination = GlSurfaceBits(p_destination);
	UINT y;
	UINT rows;
	UINT bytes;
	if (source == NULL || destination == NULL || p_source->m_format != p_destination->m_format ||
		p_source->m_width != p_destination->m_width || p_source->m_height != p_destination->m_height) {
		return D3DERR_INVALIDCALL;
	}
	rows = p_source->m_size / p_source->m_pitch;
	bytes = p_source->m_pitch < p_destination->m_pitch ? p_source->m_pitch : p_destination->m_pitch;
	for (y = 0; y < rows; ++y) {
		memcpy(destination + y * p_destination->m_pitch, source + y * p_source->m_pitch, bytes);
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
	// The system-memory copy's levels into the GL texture (and its CPU levels,
	// when the game has locked them before).
	GlTexture* source = GlTextureOf(p_source);
	GlTexture* destination = GlTextureOf(p_destination);
	UINT face;
	UINT level;
	UINT skip;
	if (source->m_faces != destination->m_faces || source->m_format != destination->m_format) {
		return D3DERR_INVALIDCALL;
	}
	// Direct3D matches levels by size: a source with more levels skips its
	// largest.
	skip = source->m_levels > destination->m_levels ? source->m_levels - destination->m_levels : 0;
	for (face = 0; face < source->m_faces; ++face) {
		for (level = 0; level < destination->m_levels && level + skip < source->m_levels; ++level) {
			GlSurface* from = &source->m_surfaces[face * source->m_levels + level + skip];
			GlSurface* to = &destination->m_surfaces[face * destination->m_levels + level];
			if (from->m_bits == NULL) {
				continue; // never written
			}
			if (to->m_bits != NULL) {
				GlCopySurface(from, to);
			}
			GlUploadLevel(destination, face, level, from->m_bits, from->m_pitch);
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

// ---------------------------------------------------------------------------
// Render targets.

static LegoBool32 GlHasFramebuffers(GlDevice* p_device)
{
	return p_device->m_gl.m_genFramebuffers != NULL;
}

// A frame buffer object on a texture's level 0, with a depth(-stencil)
// buffer of its size (Direct3D would share the window's: the game clears
// what it renders into).
static LegoBool32 GlEnsureFramebuffer(GlDevice* p_device, GlTexture* p_texture)
{
	HostGlFunctions* gl = &p_device->m_gl;
	const GlSurface* level = &p_texture->m_surfaces[0];
	if (p_texture->m_framebuffer != 0) {
		return TRUE;
	}
	if (!GlHasFramebuffers(p_device) || p_texture->m_name == 0 || p_texture->m_cube) {
		return FALSE;
	}
	gl->m_genFramebuffers(1, &p_texture->m_framebuffer);
	gl->m_bindFramebuffer(GL_FRAMEBUFFER, p_texture->m_framebuffer);
	gl->m_framebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, p_texture->m_name, 0);
	gl->m_genRenderbuffers(1, &p_texture->m_depthbuffer);
	gl->m_bindRenderbuffer(GL_RENDERBUFFER, p_texture->m_depthbuffer);
	if (p_device->m_features.m_packedDepthStencil) {
		gl->m_renderbufferStorage(
			GL_RENDERBUFFER,
			GL_DEPTH24_STENCIL8,
			(GLsizei) level->m_width,
			(GLsizei) level->m_height
		);
		gl->m_framebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, p_texture->m_depthbuffer);
		gl->m_framebufferRenderbuffer(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_RENDERBUFFER, p_texture->m_depthbuffer);
	}
	else {
		gl->m_renderbufferStorage(
			GL_RENDERBUFFER,
			GL_DEPTH_COMPONENT16,
			(GLsizei) level->m_width,
			(GLsizei) level->m_height
		);
		gl->m_framebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, p_texture->m_depthbuffer);
	}
	if (gl->m_checkFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
		gl->m_bindFramebuffer(GL_FRAMEBUFFER, 0);
		gl->m_deleteFramebuffers(1, &p_texture->m_framebuffer);
		gl->m_deleteRenderbuffers(1, &p_texture->m_depthbuffer);
		p_texture->m_framebuffer = p_texture->m_depthbuffer = 0;
		return FALSE;
	}
	return TRUE;
}

static void GlBindTarget(GlDevice* p_device, GlSurface* p_target)
{
	if (!GlHasFramebuffers(p_device)) {
		return;
	}
	p_device->m_gl.m_bindFramebuffer(
		GL_FRAMEBUFFER,
		p_target->m_kind == e_glSurfaceLevel ? p_target->m_texture->m_framebuffer : 0
	);
}

static LegoBool32 GlDrawingIntoTexture(const GlDevice* p_device)
{
	return p_device->m_renderTarget->m_kind == e_glSurfaceLevel;
}

static void GlApplyViewport(GlDevice* p_device)
{
	const D3DVIEWPORT8* viewport = &p_device->m_viewport;
	p_device->m_gl.m_viewport(
		(GLint) viewport->X,
		HostGlViewportY(
			viewport->Y,
			viewport->Height,
			p_device->m_renderTarget->m_height,
			GlDrawingIntoTexture(p_device)
		),
		(GLsizei) viewport->Width,
		(GLsizei) viewport->Height
	);
}

HRESULT
HostRenderDeviceSetRenderTarget(HostRenderDevice* p_device, HostRenderSurface* p_renderTarget, HostRenderSurface*)
{
	GlDevice* device = GlDeviceOf(p_device);
	GlSurface* target = GlSurfaceOf(p_renderTarget);
	if (target == NULL) {
		return D3D_OK; // keep the current target (Direct3D 8: NULL keeps it)
	}
	if (target->m_kind == e_glSurfaceLevel) {
		if (target->m_level != 0 || !GlEnsureFramebuffer(device, target->m_texture)) {
			return D3DERR_INVALIDCALL;
		}
	}
	else if (target != &device->m_backBuffer) {
		return D3DERR_INVALIDCALL;
	}
	device->m_renderTarget = target;
	GlBindTarget(device, target);
	// Direct3D 8 resets the viewport to the whole new target.
	device->m_viewport.X = device->m_viewport.Y = 0;
	device->m_viewport.Width = target->m_width;
	device->m_viewport.Height = target->m_height;
	device->m_viewport.MinZ = 0.0f;
	device->m_viewport.MaxZ = 1.0f;
	GlApplyViewport(device);
	++device->m_versions[e_glGroupViewport];
	device->m_keyDirty = TRUE;   // the y flip
	device->m_stateDirty = TRUE; // the winding rule
	return D3D_OK;
}

HRESULT HostRenderDeviceGetRenderTarget(HostRenderDevice* p_device, HostRenderSurface** p_renderTarget)
{
	GlDevice* device = GlDeviceOf(p_device);
	*p_renderTarget = reinterpret_cast<HostRenderSurface*>(device->m_renderTarget);
	HostRenderSurfaceAddRef(*p_renderTarget);
	return D3D_OK;
}

HRESULT HostRenderDeviceGetDepthStencilSurface(HostRenderDevice* p_device, HostRenderSurface** p_depthStencil)
{
	GlDevice* device = GlDeviceOf(p_device);
	++device->m_depthBuffer.m_refs;
	*p_depthStencil = reinterpret_cast<HostRenderSurface*>(&device->m_depthBuffer);
	return D3D_OK;
}

// ---------------------------------------------------------------------------
// Frame.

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
	// Direct3D clears the viewport, regardless of the write masks; GL clears
	// the scissor box and obeys them. The depth clear value stays GL's
	// default, 1.0, the only one the game uses (GL 2.1 and GLES 2 name its
	// setter differently).
	GlDevice* device = GlDeviceOf(p_device);
	HostGlFunctions* gl = &device->m_gl;
	const D3DVIEWPORT8* viewport = &device->m_viewport;
	GLbitfield mask = 0;
	GLfloat color[4];
	if (p_count != 0) {
		return D3DERR_INVALIDCALL; // the game always clears whole viewports
	}
	if ((p_flags & D3DCLEAR_TARGET) != 0) {
		HostGlColorValue(p_color, color);
		gl->m_colorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		gl->m_clearColor(color[0], color[1], color[2], color[3]);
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
	gl->m_enable(GL_SCISSOR_TEST);
	gl->m_scissor(
		(GLint) viewport->X,
		HostGlViewportY(viewport->Y, viewport->Height, device->m_renderTarget->m_height, GlDrawingIntoTexture(device)),
		(GLsizei) viewport->Width,
		(GLsizei) viewport->Height
	);
	gl->m_clear(mask);
	gl->m_disable(GL_SCISSOR_TEST);
	device->m_stateDirty = TRUE; // the masks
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
		++device->m_versions[e_glGroupTransforms];
	}
	else if (p_state == D3DTS_VIEW) {
		device->m_view = *p_matrix;
		++device->m_versions[e_glGroupTransforms];
		++device->m_versions[e_glGroupLights]; // lights are uploaded in view space
	}
	else if (p_state == D3DTS_PROJECTION) {
		device->m_projection = *p_matrix;
		++device->m_versions[e_glGroupTransforms];
	}
	else if (p_state >= D3DTS_TEXTURE0 && p_state <= D3DTS_TEXTURE7) {
		device->m_textureTransforms[p_state - D3DTS_TEXTURE0] = *p_matrix;
		++device->m_versions[e_glGroupTextureTransforms];
	}
	return D3D_OK;
}

HRESULT HostRenderDeviceSetViewport(HostRenderDevice* p_device, const D3DVIEWPORT8* p_viewport)
{
	// Direct3D's viewport is measured from the top, GL's from the bottom.
	GlDevice* device = GlDeviceOf(p_device);
	device->m_viewport = *p_viewport;
	GlApplyViewport(device);
	++device->m_versions[e_glGroupViewport];
	return D3D_OK;
}

HRESULT HostRenderDeviceSetMaterial(HostRenderDevice* p_device, const D3DMATERIAL8* p_material)
{
	GlDevice* device = GlDeviceOf(p_device);
	device->m_material = *p_material;
	++device->m_versions[e_glGroupMaterial];
	return D3D_OK;
}

HRESULT HostRenderDeviceSetLight(HostRenderDevice* p_device, DWORD p_index, const D3DLIGHT8* p_light)
{
	GlDevice* device = GlDeviceOf(p_device);
	if (p_index < HOST_GL_LIGHTS) {
		if (device->m_lights[p_index].Type != p_light->Type && device->m_lightEnabled[p_index]) {
			device->m_keyDirty = TRUE;
		}
		device->m_lights[p_index] = *p_light;
		++device->m_versions[e_glGroupLights];
	}
	return D3D_OK;
}

HRESULT HostRenderDeviceLightEnable(HostRenderDevice* p_device, DWORD p_index, BOOL p_enable)
{
	// Slot 31 is toggled once at start-up; only 8 lights are active at once.
	GlDevice* device = GlDeviceOf(p_device);
	if (p_index < HOST_GL_LIGHTS && (device->m_lightEnabled[p_index] != 0) != (p_enable != 0)) {
		device->m_lightEnabled[p_index] = p_enable;
		device->m_keyDirty = TRUE;
		++device->m_versions[e_glGroupLights];
	}
	return D3D_OK;
}

HRESULT HostRenderDeviceSetRenderState(HostRenderDevice* p_device, D3DRENDERSTATETYPE p_state, DWORD p_value)
{
	GlDevice* device = GlDeviceOf(p_device);
	if ((DWORD) p_state >= 256 || device->m_renderStates[p_state] == p_value) {
		return D3D_OK;
	}
	device->m_renderStates[p_state] = p_value;
	switch (p_state) {
	// In the program key.
	case D3DRS_LIGHTING:
	case D3DRS_COLORVERTEX:
	case D3DRS_DIFFUSEMATERIALSOURCE:
	case D3DRS_AMBIENTMATERIALSOURCE:
	case D3DRS_SPECULARMATERIALSOURCE:
	case D3DRS_EMISSIVEMATERIALSOURCE:
	case D3DRS_SPECULARENABLE:
	case D3DRS_LOCALVIEWER:
	case D3DRS_NORMALIZENORMALS:
	case D3DRS_ALPHATESTENABLE:
	case D3DRS_ALPHAFUNC:
	case D3DRS_FOGENABLE:
	case D3DRS_FOGTABLEMODE:
	case D3DRS_FOGVERTEXMODE:
		device->m_keyDirty = TRUE;
		break;
	// Uniforms.
	case D3DRS_TEXTUREFACTOR:
	case D3DRS_AMBIENT:
	case D3DRS_FOGCOLOR:
	case D3DRS_FOGSTART:
	case D3DRS_FOGEND:
	case D3DRS_FOGDENSITY:
	case D3DRS_ALPHAREF:
		++device->m_versions[e_glGroupConstants];
		break;
	// GL state.
	default:
		device->m_stateDirty = TRUE;
		break;
	}
	return D3D_OK;
}

HRESULT HostRenderDeviceSetTexture(HostRenderDevice* p_device, DWORD p_stage, HostRenderBaseTexture* p_texture)
{
	// As Direct3D, a bound texture holds a reference.
	GlDevice* device = GlDeviceOf(p_device);
	GlTexture* texture = GlTextureOf(p_texture);
	GlTexture* previous;
	if (p_stage >= HOST_GL_STAGES) {
		return D3DERR_INVALIDCALL;
	}
	previous = device->m_textures[p_stage];
	if (texture == previous) {
		return D3D_OK;
	}
	if (texture != NULL) {
		++texture->m_refs;
	}
	if (previous == NULL || texture == NULL || previous->m_cube != texture->m_cube) {
		device->m_keyDirty = TRUE; // the sampler kind
	}
	device->m_textures[p_stage] = texture;
	if (previous != NULL) {
		HostRenderBaseTextureRelease(reinterpret_cast<HostRenderBaseTexture*>(previous));
	}
	return D3D_OK;
}

HRESULT HostRenderDeviceSetTextureStageState(
	HostRenderDevice* p_device,
	DWORD p_stage,
	D3DTEXTURESTAGESTATETYPE p_type,
	DWORD p_value
)
{
	GlDevice* device = GlDeviceOf(p_device);
	if (p_stage >= HOST_GL_STAGES || (DWORD) p_type >= 32 || device->m_stageStates[p_stage][p_type] == p_value) {
		return D3D_OK;
	}
	device->m_stageStates[p_stage][p_type] = p_value;
	switch (p_type) {
	case D3DTSS_ADDRESSU:
	case D3DTSS_ADDRESSV:
	case D3DTSS_ADDRESSW:
	case D3DTSS_MAGFILTER:
	case D3DTSS_MINFILTER:
	case D3DTSS_MIPFILTER:
	case D3DTSS_MIPMAPLODBIAS:
	case D3DTSS_MAXMIPLEVEL:
	case D3DTSS_MAXANISOTROPY:
	case D3DTSS_BORDERCOLOR:
		break; // sampler state, applied per draw
	default:
		device->m_keyDirty = TRUE;
		break;
	}
	return D3D_OK;
}

HRESULT HostRenderDeviceValidateDevice(HostRenderDevice*, DWORD* p_passes)
{
	*p_passes = 1; // every stage combination is one program
	return D3D_OK;
}

// ---------------------------------------------------------------------------
// Programs.

static GLuint GlCompile(HostGlFunctions* p_gl, GLenum p_type, const char* p_source)
{
	GLuint shader = p_gl->m_createShader(p_type);
	GLint status = 0;
	p_gl->m_shaderSource(shader, 1, &p_source, NULL);
	p_gl->m_compileShader(shader);
	p_gl->m_getShaderiv(shader, GL_COMPILE_STATUS, &status);
	if (status == 0) {
		char log[1024];
		log[0] = '\0';
		p_gl->m_getShaderInfoLog(shader, sizeof(log), NULL, log);
		SDL_Log("LR2 GL: shader compile failed: %s\n%s", log, p_source);
		p_gl->m_deleteShader(shader);
		return 0;
	}
	return shader;
}

static char g_glVertexSource[16384];
static char g_glFragmentSource[16384];

static LegoBool32 GlLinkProgram(GlDevice* p_device, GlProgram* p_program)
{
	HostGlFunctions* gl = &p_device->m_gl;
	GLuint vertex;
	GLuint fragment;
	GLint status = 0;
	LegoU32 i;
	char name[32];
	if (HostGlWriteVertexShader(&p_program->m_key, g_glVertexSource, sizeof(g_glVertexSource)) == 0 ||
		HostGlWriteFragmentShader(&p_program->m_key, g_glFragmentSource, sizeof(g_glFragmentSource)) == 0) {
		return FALSE;
	}
	vertex = GlCompile(gl, GL_VERTEX_SHADER, g_glVertexSource);
	fragment = GlCompile(gl, GL_FRAGMENT_SHADER, g_glFragmentSource);
	if (vertex == 0 || fragment == 0) {
		if (vertex != 0) {
			gl->m_deleteShader(vertex);
		}
		if (fragment != 0) {
			gl->m_deleteShader(fragment);
		}
		return FALSE;
	}
	p_program->m_program = gl->m_createProgram();
	gl->m_attachShader(p_program->m_program, vertex);
	gl->m_attachShader(p_program->m_program, fragment);
	p_program->m_attributeCount = HostGlProgramAttributes(&p_program->m_key, p_program->m_attributes);
	for (i = 0; i < p_program->m_attributeCount; ++i) {
		gl->m_bindAttribLocation(p_program->m_program, i, HostGlAttributeName(p_program->m_attributes[i]));
	}
	gl->m_linkProgram(p_program->m_program);
	gl->m_deleteShader(vertex);
	gl->m_deleteShader(fragment);
	gl->m_getProgramiv(p_program->m_program, GL_LINK_STATUS, &status);
	if (status == 0) {
		gl->m_deleteProgram(p_program->m_program);
		p_program->m_program = 0;
		return FALSE;
	}
	p_program->m_worldView = gl->m_getUniformLocation(p_program->m_program, HOST_GL_U_WORLD_VIEW);
	p_program->m_projection = gl->m_getUniformLocation(p_program->m_program, HOST_GL_U_PROJECTION);
	p_program->m_normalMatrix = gl->m_getUniformLocation(p_program->m_program, HOST_GL_U_NORMAL_MATRIX);
	p_program->m_viewport = gl->m_getUniformLocation(p_program->m_program, HOST_GL_U_VIEWPORT);
	p_program->m_depthRange = gl->m_getUniformLocation(p_program->m_program, HOST_GL_U_DEPTH_RANGE);
	p_program->m_textureFactor = gl->m_getUniformLocation(p_program->m_program, HOST_GL_U_TEXTURE_FACTOR);
	p_program->m_ambient = gl->m_getUniformLocation(p_program->m_program, HOST_GL_U_AMBIENT);
	p_program->m_material = gl->m_getUniformLocation(p_program->m_program, HOST_GL_U_MATERIAL);
	p_program->m_light = gl->m_getUniformLocation(p_program->m_program, HOST_GL_U_LIGHT);
	p_program->m_fog = gl->m_getUniformLocation(p_program->m_program, HOST_GL_U_FOG);
	p_program->m_fogColor = gl->m_getUniformLocation(p_program->m_program, HOST_GL_U_FOG_COLOR);
	p_program->m_alphaReference = gl->m_getUniformLocation(p_program->m_program, HOST_GL_U_ALPHA_REFERENCE);
	gl->m_useProgram(p_program->m_program);
	p_device->m_usedProgram = p_program->m_program;
	for (i = 0; i < HOST_GL_STAGES; ++i) {
		GLint sampler;
		sprintf(name, HOST_GL_U_TEXTURE_MATRIX "%d", (int) i);
		p_program->m_textureMatrices[i] = gl->m_getUniformLocation(p_program->m_program, name);
		sprintf(name, HOST_GL_U_TEXTURE "%d", (int) i);
		sampler = gl->m_getUniformLocation(p_program->m_program, name);
		if (sampler != -1) {
			gl->m_uniform1i(sampler, (GLint) i); // stage i samples texture unit i
		}
	}
	return TRUE;
}

static void GlCurrentKey(GlDevice* p_device, HostGlProgramKey* p_key)
{
	HostGlFixedFunctionState state;
	UINT i;
	memset(&state, 0, sizeof(state));
	state.m_renderStates = p_device->m_renderStates;
	state.m_stageStates = p_device->m_stageStates;
	for (i = 0; i < HOST_GL_STAGES; ++i) {
		GlTexture* texture = p_device->m_textures[i];
		state.m_textureKinds[i] = (LegoU8) (texture == NULL   ? e_hostGlTextureNone
											: texture->m_cube ? e_hostGlTextureCube
															  : e_hostGlTexture2D);
	}
	for (i = 0; i < HOST_GL_LIGHTS; ++i) {
		state.m_lightTypes[i] = (LegoU8) (p_device->m_lightEnabled[i] ? p_device->m_lights[i].Type : 0);
	}
	state.m_fvf = p_device->m_fvf;
	state.m_renderTarget = GlDrawingIntoTexture(p_device);
	state.m_bigEndian = p_device->m_features.m_bigEndian;
	HostGlBuildProgramKey(&state, p_key);
}

// The program for the current state: from the cache, or generated.
static GlProgram* GlFindProgram(GlDevice* p_device)
{
	HostGlProgramKey key;
	LegoU32 hash;
	LegoU32 i;
	GlProgram* program;
	if (!p_device->m_keyDirty && p_device->m_program != NULL) {
		return p_device->m_program;
	}
	GlCurrentKey(p_device, &key);
	hash = HostGlHashProgramKey(&key);
	for (i = 0; i < p_device->m_programCount; ++i) {
		program = &p_device->m_programs[i];
		if (program->m_hash == hash && HostGlProgramKeysEqual(&program->m_key, &key)) {
			p_device->m_program = program;
			p_device->m_keyDirty = FALSE;
			return program;
		}
	}
	if (p_device->m_programCount == p_device->m_programCapacity) {
		LegoU32 capacity = p_device->m_programCapacity != 0 ? p_device->m_programCapacity * 2 : 32;
		GlProgram* programs = (GlProgram*) realloc(p_device->m_programs, capacity * sizeof(GlProgram));
		if (programs == NULL) {
			return NULL;
		}
		p_device->m_programs = programs;
		p_device->m_programCapacity = capacity;
	}
	program = &p_device->m_programs[p_device->m_programCount];
	memset(program, 0, sizeof(*program));
	program->m_key = key;
	program->m_hash = hash;
	if (!GlLinkProgram(p_device, program)) {
		return NULL;
	}
	++p_device->m_programCount;
	p_device->m_program = program;
	p_device->m_keyDirty = FALSE;
	return program;
}

static float GlFloatState(const GlDevice* p_device, D3DRENDERSTATETYPE p_state)
{
	float value;
	memcpy(&value, &p_device->m_renderStates[p_state], sizeof(value));
	return value;
}

static void GlUploadUniforms(GlDevice* p_device, GlProgram* p_program)
{
	HostGlFunctions* gl = &p_device->m_gl;
	const LegoU32* versions = p_device->m_versions;
	LegoU32 i;
	if (p_program->m_seen[e_glGroupTransforms] != versions[e_glGroupTransforms]) {
		D3DMATRIX worldView;
		GLfloat normal[9];
		HostGlMultiply(&worldView, &p_device->m_world, &p_device->m_view);
		// Direct3D's row-major matrices for row vectors are, read
		// column-major, GL's for column vectors: uploaded as they are.
		if (p_program->m_worldView != -1) {
			gl->m_uniformMatrix4fv(p_program->m_worldView, 1, GL_FALSE, &worldView._11);
		}
		if (p_program->m_projection != -1) {
			gl->m_uniformMatrix4fv(p_program->m_projection, 1, GL_FALSE, &p_device->m_projection._11);
		}
		if (p_program->m_normalMatrix != -1) {
			HostGlNormalMatrix(&worldView, normal);
			gl->m_uniformMatrix3fv(p_program->m_normalMatrix, 1, GL_FALSE, normal);
		}
		p_program->m_seen[e_glGroupTransforms] = versions[e_glGroupTransforms];
	}
	if (p_program->m_seen[e_glGroupViewport] != versions[e_glGroupViewport]) {
		GLfloat viewport[4];
		GLfloat depthRange[4];
		viewport[0] = (GLfloat) p_device->m_viewport.X;
		viewport[1] = (GLfloat) p_device->m_viewport.Y;
		viewport[2] = (GLfloat) p_device->m_viewport.Width;
		viewport[3] = (GLfloat) p_device->m_viewport.Height;
		depthRange[0] = p_device->m_viewport.MinZ;
		depthRange[1] = p_device->m_viewport.MaxZ - p_device->m_viewport.MinZ;
		depthRange[2] = depthRange[3] = 0.0f;
		if (p_program->m_viewport != -1) {
			gl->m_uniform4fv(p_program->m_viewport, 1, viewport);
		}
		if (p_program->m_depthRange != -1) {
			gl->m_uniform4fv(p_program->m_depthRange, 1, depthRange);
		}
		p_program->m_seen[e_glGroupViewport] = versions[e_glGroupViewport];
	}
	if (p_program->m_seen[e_glGroupTextureTransforms] != versions[e_glGroupTextureTransforms]) {
		for (i = 0; i < HOST_GL_STAGES; ++i) {
			if (p_program->m_textureMatrices[i] != -1) {
				gl->m_uniformMatrix4fv(
					p_program->m_textureMatrices[i],
					1,
					GL_FALSE,
					&p_device->m_textureTransforms[i]._11
				);
			}
		}
		p_program->m_seen[e_glGroupTextureTransforms] = versions[e_glGroupTextureTransforms];
	}
	if (p_program->m_seen[e_glGroupLights] != versions[e_glGroupLights]) {
		if (p_program->m_light != -1) {
			GLfloat lights[HOST_GL_LIGHTS * HOST_GL_LIGHT_VECTORS * 4];
			memset(lights, 0, sizeof(lights));
			for (i = 0; i < HOST_GL_LIGHTS; ++i) {
				if (p_device->m_lightEnabled[i]) {
					HostGlLightUniforms(
						&p_device->m_lights[i],
						&p_device->m_view,
						lights + i * HOST_GL_LIGHT_VECTORS * 4
					);
				}
			}
			gl->m_uniform4fv(p_program->m_light, HOST_GL_LIGHTS * HOST_GL_LIGHT_VECTORS, lights);
		}
		p_program->m_seen[e_glGroupLights] = versions[e_glGroupLights];
	}
	if (p_program->m_seen[e_glGroupMaterial] != versions[e_glGroupMaterial]) {
		if (p_program->m_material != -1) {
			GLfloat material[5 * 4];
			HostGlMaterialUniforms(&p_device->m_material, material);
			gl->m_uniform4fv(p_program->m_material, 5, material);
		}
		p_program->m_seen[e_glGroupMaterial] = versions[e_glGroupMaterial];
	}
	if (p_program->m_seen[e_glGroupConstants] != versions[e_glGroupConstants]) {
		GLfloat vector[4];
		if (p_program->m_textureFactor != -1) {
			HostGlColorValue(p_device->m_renderStates[D3DRS_TEXTUREFACTOR], vector);
			gl->m_uniform4fv(p_program->m_textureFactor, 1, vector);
		}
		if (p_program->m_ambient != -1) {
			HostGlColorValue(p_device->m_renderStates[D3DRS_AMBIENT], vector);
			gl->m_uniform4fv(p_program->m_ambient, 1, vector);
		}
		if (p_program->m_fogColor != -1) {
			HostGlColorValue(p_device->m_renderStates[D3DRS_FOGCOLOR], vector);
			gl->m_uniform4fv(p_program->m_fogColor, 1, vector);
		}
		if (p_program->m_fog != -1) {
			vector[0] = GlFloatState(p_device, D3DRS_FOGSTART);
			vector[1] = GlFloatState(p_device, D3DRS_FOGEND);
			if (vector[1] == vector[0]) {
				vector[1] = vector[0] + 1e-6f;
			}
			vector[2] = GlFloatState(p_device, D3DRS_FOGDENSITY);
			vector[3] = 0.0f;
			gl->m_uniform4fv(p_program->m_fog, 1, vector);
		}
		if (p_program->m_alphaReference != -1) {
			gl->m_uniform1f(p_program->m_alphaReference, (GLfloat) (p_device->m_renderStates[D3DRS_ALPHAREF] & 0xff));
		}
		p_program->m_seen[e_glGroupConstants] = versions[e_glGroupConstants];
	}
}

// ---------------------------------------------------------------------------
// Draws.

// The fixed-function state that stays GL state (docs/renderer-port.md 3.4).
static void GlApplyState(GlDevice* p_device)
{
	HostGlFunctions* gl = &p_device->m_gl;
	const DWORD* rs = p_device->m_renderStates;
	GLenum source;
	GLenum destination;
	GLenum front;
	DWORD mask;
	if (!p_device->m_stateDirty) {
		return;
	}
	p_device->m_stateDirty = FALSE;
	if (rs[D3DRS_ZENABLE] != D3DZB_FALSE) {
		gl->m_enable(GL_DEPTH_TEST);
		gl->m_depthFunc(HostGlCompareFunction(rs[D3DRS_ZFUNC]));
	}
	else {
		gl->m_disable(GL_DEPTH_TEST);
	}
	gl->m_depthMask(rs[D3DRS_ZWRITEENABLE] != 0 ? GL_TRUE : GL_FALSE);
	if (rs[D3DRS_ALPHABLENDENABLE] != 0) {
		gl->m_enable(GL_BLEND);
		HostGlBlendFactors(rs[D3DRS_SRCBLEND], rs[D3DRS_DESTBLEND], &source, &destination);
		gl->m_blendFunc(source, destination);
		if (p_device->m_features.m_gles &&
			(rs[D3DRS_BLENDOP] == D3DBLENDOP_MIN || rs[D3DRS_BLENDOP] == D3DBLENDOP_MAX)) {
			gl->m_blendEquation(GL_FUNC_ADD); // not in GLES 2 (and not reported in the caps)
		}
		else {
			gl->m_blendEquation(HostGlBlendEquation(rs[D3DRS_BLENDOP]));
		}
	}
	else {
		gl->m_disable(GL_BLEND);
	}
	// The same screen picture in both APIs: Direct3D's "cull
	// counter-clockwise" is GL's "front = clockwise, cull back"; render
	// targets are drawn upside down, which turns the rule round.
	front = HostGlFrontFace(rs[D3DRS_CULLMODE], GlDrawingIntoTexture(p_device));
	if (front == 0) {
		gl->m_disable(GL_CULL_FACE);
	}
	else {
		gl->m_enable(GL_CULL_FACE);
		gl->m_cullFace(GL_BACK);
		gl->m_frontFace(front);
	}
	if (rs[D3DRS_STENCILENABLE] != 0) {
		gl->m_enable(GL_STENCIL_TEST);
		gl->m_stencilFunc(
			HostGlCompareFunction(rs[D3DRS_STENCILFUNC]),
			(GLint) rs[D3DRS_STENCILREF],
			rs[D3DRS_STENCILMASK]
		);
		gl->m_stencilOp(
			HostGlStencilOperation(rs[D3DRS_STENCILFAIL]),
			HostGlStencilOperation(rs[D3DRS_STENCILZFAIL]),
			HostGlStencilOperation(rs[D3DRS_STENCILPASS])
		);
		gl->m_stencilMask(rs[D3DRS_STENCILWRITEMASK]);
	}
	else {
		gl->m_disable(GL_STENCIL_TEST);
	}
	if (rs[D3DRS_ZBIAS] != 0) {
		gl->m_enable(GL_POLYGON_OFFSET_FILL);
		gl->m_polygonOffset(-1.0f, HostGlDepthBiasUnits(rs[D3DRS_ZBIAS]));
	}
	else {
		gl->m_disable(GL_POLYGON_OFFSET_FILL);
	}
	if (rs[D3DRS_DITHERENABLE] != 0) {
		gl->m_enable(GL_DITHER);
	}
	else {
		gl->m_disable(GL_DITHER);
	}
	mask = rs[D3DRS_COLORWRITEENABLE];
	gl->m_colorMask(
		(mask & D3DCOLORWRITEENABLE_RED) != 0 ? GL_TRUE : GL_FALSE,
		(mask & D3DCOLORWRITEENABLE_GREEN) != 0 ? GL_TRUE : GL_FALSE,
		(mask & D3DCOLORWRITEENABLE_BLUE) != 0 ? GL_TRUE : GL_FALSE,
		(mask & D3DCOLORWRITEENABLE_ALPHA) != 0 ? GL_TRUE : GL_FALSE
	);
	if (gl->m_polygonMode != NULL) {
		// /wireframe (desktop GL only; GLES 2 has no polygon mode).
		gl->m_polygonMode(GL_FRONT_AND_BACK, rs[D3DRS_FILLMODE] == D3DFILL_WIREFRAME ? GL_LINE : GL_FILL);
	}
}

// Binds each stage's texture to its unit and sets the GL texture's sampler
// state from the stage's (GL 2.1 / GLES 2 keep it in the texture).
static void GlBindTextures(GlDevice* p_device, const GlProgram* p_program)
{
	HostGlFunctions* gl = &p_device->m_gl;
	LegoU32 stage;
	for (stage = 0; stage < p_program->m_key.m_stageCount; ++stage) {
		GlTexture* texture = p_device->m_textures[stage];
		const DWORD* ss = p_device->m_stageStates[stage];
		GLenum target;
		GLenum wrapS;
		GLenum wrapT;
		GLenum minFilter;
		GLenum magFilter;
		LegoBool32 mipmapped;
		if (p_program->m_key.m_stages[stage].m_texture == e_hostGlTextureNone || texture == NULL ||
			texture->m_name == 0) {
			continue;
		}
		target = GlTextureTarget(texture);
		if (p_device->m_boundTextures[stage] != texture->m_name || p_device->m_boundTargets[stage] != target) {
			gl->m_activeTexture(GL_TEXTURE0 + stage);
			gl->m_bindTexture(target, texture->m_name);
			p_device->m_boundTextures[stage] = texture->m_name;
			p_device->m_boundTargets[stage] = target;
		}
		// GLES 2 samples an incomplete mipmap chain as black: no mipmaps then.
		mipmapped = texture->m_levels > 1 && (texture->m_completeChain || !p_device->m_features.m_gles);
		wrapS = HostGlTextureWrap(ss[D3DTSS_ADDRESSU]);
		wrapT = HostGlTextureWrap(ss[D3DTSS_ADDRESSV]);
		minFilter = HostGlMinFilter(ss[D3DTSS_MINFILTER], ss[D3DTSS_MIPFILTER], mipmapped);
		magFilter = HostGlMagFilter(ss[D3DTSS_MAGFILTER]);
		if (texture->m_cube) {
			wrapS = wrapT = GL_CLAMP_TO_EDGE; // seamless enough, and what GLES 2 requires
		}
		if (wrapS != texture->m_appliedWrapS || wrapT != texture->m_appliedWrapT ||
			minFilter != texture->m_appliedMin || magFilter != texture->m_appliedMag) {
			gl->m_activeTexture(GL_TEXTURE0 + stage);
			gl->m_texParameteri(target, GL_TEXTURE_WRAP_S, (GLint) wrapS);
			gl->m_texParameteri(target, GL_TEXTURE_WRAP_T, (GLint) wrapT);
			gl->m_texParameteri(target, GL_TEXTURE_MIN_FILTER, (GLint) minFilter);
			gl->m_texParameteri(target, GL_TEXTURE_MAG_FILTER, (GLint) magFilter);
			texture->m_appliedWrapS = wrapS;
			texture->m_appliedWrapT = wrapT;
			texture->m_appliedMin = minFilter;
			texture->m_appliedMag = magFilter;
		}
	}
}

// A byte offset into the bound buffer object, as GL takes it.
static const BYTE* GlBufferOffset(size_t p_offset)
{
	return reinterpret_cast<const BYTE*>(p_offset);
}

// Attribute pointers for the program's inputs, from p_base (a buffer offset
// when a buffer object is bound, else a client pointer).
static LegoBool32 GlBindAttributes(GlDevice* p_device, const GlProgram* p_program, const BYTE* p_base, UINT p_stride)
{
	HostGlFunctions* gl = &p_device->m_gl;
	HostGlVertexLayout layout;
	LegoU32 needed = 0;
	LegoU32 slot;
	if (!HostGlDescribeVertexFormat(p_device->m_fvf, &layout)) {
		return FALSE;
	}
	for (slot = 0; slot < p_program->m_attributeCount; ++slot) {
		LegoU32 attribute = p_program->m_attributes[slot];
		GLint size;
		GLenum type = GL_FLOAT;
		GLboolean normalized = GL_FALSE;
		LegoS32 offset;
		if (attribute == e_hostGlAttributePosition) {
			size = layout.m_positionComponents;
			offset = 0;
		}
		else if (attribute == e_hostGlAttributeNormal) {
			size = 3;
			offset = layout.m_normal;
		}
		else if (attribute == e_hostGlAttributeDiffuse || attribute == e_hostGlAttributeSpecular) {
			// D3DCOLOR: four normalised bytes; the program swizzles them.
			size = 4;
			type = GL_UNSIGNED_BYTE;
			normalized = GL_TRUE;
			offset = attribute == e_hostGlAttributeDiffuse ? layout.m_diffuse : layout.m_specular;
		}
		else {
			LegoU32 set = attribute - e_hostGlAttributeTexture0;
			size = layout.m_setSizes[set];
			offset = layout.m_sets[set];
		}
		if (offset < 0) {
			return FALSE;
		}
		gl->m_vertexAttribPointer(slot, size, type, normalized, (GLsizei) p_stride, p_base + offset);
		needed |= 1u << slot;
	}
	for (slot = 0; slot < 16; ++slot) {
		LegoU32 bit = 1u << slot;
		if ((needed & bit) != 0 && (p_device->m_enabledAttributes & bit) == 0) {
			gl->m_enableVertexAttribArray(slot);
		}
		else if ((needed & bit) == 0 && (p_device->m_enabledAttributes & bit) != 0) {
			gl->m_disableVertexAttribArray(slot);
		}
	}
	p_device->m_enabledAttributes = needed;
	return TRUE;
}

// Everything but the attributes: program, uniforms, textures, GL state.
// One line of the draw log per draw of the logged frame (LR2_GL_DUMP).
static void GlDumpDraw(
	GlDevice* p_device,
	GlProgram* p_program,
	const char* p_kind,
	UINT p_count,
	const void* p_vertices
)
{
	FILE* out = p_device->m_dump;
	const DWORD* rs = p_device->m_renderStates;
	UINT stage;
	if (!p_program->m_dumped) {
		p_program->m_dumped = TRUE;
		HostGlWriteVertexShader(&p_program->m_key, g_glVertexSource, sizeof(g_glVertexSource));
		HostGlWriteFragmentShader(&p_program->m_key, g_glFragmentSource, sizeof(g_glFragmentSource));
		fprintf(
			out,
			"program %08lx\n--- vertex\n%s--- fragment\n%s---\n",
			(unsigned long) p_program->m_hash,
			g_glVertexSource,
			g_glFragmentSource
		);
	}
	fprintf(
		out,
		"draw %s n=%u program=%08lx fvf=%03lx target=%s",
		p_kind,
		p_count,
		(unsigned long) p_program->m_hash,
		(unsigned long) p_device->m_fvf,
		GlDrawingIntoTexture(p_device) ? "texture" : "window"
	);
	fprintf(
		out,
		" z=%lu/%lu/%lu blend=%lu:%lu/%lu atest=%lu:%lu/%02lx cull=%lu light=%lu fog=%lu tf=%08lx stencil=%lu",
		(unsigned long) rs[D3DRS_ZENABLE],
		(unsigned long) rs[D3DRS_ZWRITEENABLE],
		(unsigned long) rs[D3DRS_ZFUNC],
		(unsigned long) rs[D3DRS_ALPHABLENDENABLE],
		(unsigned long) rs[D3DRS_SRCBLEND],
		(unsigned long) rs[D3DRS_DESTBLEND],
		(unsigned long) rs[D3DRS_ALPHATESTENABLE],
		(unsigned long) rs[D3DRS_ALPHAFUNC],
		(unsigned long) rs[D3DRS_ALPHAREF],
		(unsigned long) rs[D3DRS_CULLMODE],
		(unsigned long) rs[D3DRS_LIGHTING],
		(unsigned long) rs[D3DRS_FOGENABLE],
		(unsigned long) rs[D3DRS_TEXTUREFACTOR],
		(unsigned long) rs[D3DRS_STENCILENABLE]
	);
	for (stage = 0; stage < 2; ++stage) {
		const DWORD* ts = p_device->m_stageStates[stage];
		GlTexture* texture = p_device->m_textures[stage];
		fprintf(
			out,
			" s%u=%lu(%lx,%lx)/%lu(%lx,%lx)",
			stage,
			(unsigned long) ts[D3DTSS_COLOROP],
			(unsigned long) ts[D3DTSS_COLORARG1],
			(unsigned long) ts[D3DTSS_COLORARG2],
			(unsigned long) ts[D3DTSS_ALPHAOP],
			(unsigned long) ts[D3DTSS_ALPHAARG1],
			(unsigned long) ts[D3DTSS_ALPHAARG2]
		);
		if (texture != NULL) {
			fprintf(out, "[fmt %lu]", (unsigned long) texture->m_format);
		}
	}
	if (p_vertices != NULL && (p_device->m_fvf & D3DFVF_DIFFUSE) != 0) {
		// The first vertex's diffuse colour.
		UINT offset = (p_device->m_fvf & D3DFVF_POSITION_MASK) == D3DFVF_XYZRHW ? 16 : 12;
		if ((p_device->m_fvf & D3DFVF_NORMAL) != 0) {
			offset += 12;
		}
		DWORD color;
		memcpy(&color, (const BYTE*) p_vertices + offset, sizeof(color));
		fprintf(out, " diffuse=%08lx", (unsigned long) color);
	}
	fprintf(out, "\n");
}

static GlProgram* GlPrepareDraw(GlDevice* p_device)
{
	GlProgram* program = GlFindProgram(p_device);
	if (program == NULL) {
		return NULL;
	}
	if (p_device->m_usedProgram != program->m_program) {
		p_device->m_gl.m_useProgram(program->m_program);
		p_device->m_usedProgram = program->m_program;
	}
	GlUploadUniforms(p_device, program);
	GlBindTextures(p_device, program);
	GlApplyState(p_device);
	return program;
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
	HostGlFunctions* gl = &device->m_gl;
	GlProgram* program;
	GLenum mode;
	GLsizei count;
	if (device->m_stream == NULL || device->m_indices == NULL ||
		!HostGlPrimitive(p_type, p_primitiveCount, &mode, &count)) {
		return D3DERR_INVALIDCALL;
	}
	program = GlPrepareDraw(device);
	if (program == NULL) {
		return D3DERR_INVALIDCALL;
	}
	if (device->m_dumping) {
		GlDumpDraw(device, program, "indexed", p_primitiveCount, NULL);
	}
	// GLES 2 has no base-vertex draws: the attribute offsets carry it.
	gl->m_bindBuffer(GL_ARRAY_BUFFER, device->m_stream->m_name);
	if (!GlBindAttributes(
			device,
			program,
			GlBufferOffset(device->m_baseVertex * device->m_streamStride),
			device->m_streamStride
		)) {
		return D3DERR_INVALIDCALL;
	}
	gl->m_bindBuffer(GL_ELEMENT_ARRAY_BUFFER, device->m_indices->m_name);
	gl->m_drawElements(mode, count, GL_UNSIGNED_SHORT, GlBufferOffset(p_startIndex * 2));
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
	HostGlFunctions* gl = &device->m_gl;
	GlProgram* program;
	GLenum mode;
	GLsizei count;
	if (!HostGlPrimitive(p_type, p_primitiveCount, &mode, &count)) {
		return D3DERR_INVALIDCALL;
	}
	program = GlPrepareDraw(device);
	if (program == NULL) {
		return D3DERR_INVALIDCALL;
	}
	if (device->m_dumping) {
		GlDumpDraw(device, program, "up", p_primitiveCount, p_vertices);
	}
	// A streaming buffer, re-specified for each draw.
	gl->m_bindBuffer(GL_ARRAY_BUFFER, device->m_streamBuffer);
	gl->m_bufferData(GL_ARRAY_BUFFER, (GLsizeiptr) (count * p_stride), p_vertices, GL_STREAM_DRAW);
	if (!GlBindAttributes(device, program, NULL, p_stride)) {
		return D3DERR_INVALIDCALL;
	}
	gl->m_drawArrays(mode, 0, count);
	return D3D_OK;
}

HRESULT HostRenderDeviceProcessVertices(HostRenderDevice*, UINT, UINT, UINT, HostRenderVertexBuffer*, DWORD)
{
	// Only used with software vertex processing; the caps report hardware.
	return D3DERR_INVALIDCALL;
}

HRESULT HostRenderDeviceSetVertexShader(HostRenderDevice* p_device, DWORD p_fvf)
{
	GlDevice* device = GlDeviceOf(p_device);
	if (device->m_fvf != p_fvf) {
		device->m_fvf = p_fvf;
		device->m_keyDirty = TRUE;
	}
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
	for (stage = 0; stage < HOST_GL_STAGES; ++stage) {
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
	return D3D_OK; // UpdateTexture uploads every level
}

HRESULT HostRenderCubeTextureGetCubeMapSurface(
	HostRenderCubeTexture* p_texture,
	D3DCUBEMAP_FACES p_face,
	UINT p_level,
	HostRenderSurface** p_surface
)
{
	// Direct3D's face order (+X, -X, +Y, -Y, +Z, -Z) is GL's.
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
	p_description->Type = D3DRTYPE_SURFACE;
	if (surface->m_kind == e_glSurfaceBackBuffer) {
		p_description->Usage = D3DUSAGE_RENDERTARGET;
		p_description->Pool = D3DPOOL_DEFAULT;
	}
	else if (surface->m_kind == e_glSurfaceDepth) {
		p_description->Usage = D3DUSAGE_DEPTHSTENCIL;
		p_description->Pool = D3DPOOL_DEFAULT;
	}
	else if (surface->m_kind == e_glSurfaceLevel) {
		p_description->Usage = surface->m_texture->m_usage;
		p_description->Pool = surface->m_texture->m_pool;
	}
	else {
		p_description->Pool = D3DPOOL_SYSTEMMEM;
	}
	p_description->Size = surface->m_size;
	p_description->Width = surface->m_width;
	p_description->Height = surface->m_height;
	return D3D_OK;
}

HRESULT HostRenderSurfaceLockRect(HostRenderSurface* p_surface, D3DLOCKED_RECT* p_locked, const RECT* p_rect, DWORD)
{
	GlSurface* surface = GlSurfaceOf(p_surface);
	BYTE* bits;
	UINT bytes = HostGlSurfaceBytes(surface->m_format, 1, 1, NULL);
	if (surface->m_kind == e_glSurfaceBackBuffer || surface->m_kind == e_glSurfaceDepth) {
		return D3DERR_INVALIDCALL; // not lockable (as Direct3D 8 by default); the hooks copy them first
	}
	bits = GlSurfaceBits(surface);
	if (bits == NULL) {
		return E_OUTOFMEMORY;
	}
	p_locked->Pitch = (INT) surface->m_pitch;
	p_locked->pBits = bits;
	if (p_rect != NULL && bytes != 0) {
		p_locked->pBits = bits + p_rect->top * surface->m_pitch + p_rect->left * bytes;
	}
	return D3D_OK;
}

HRESULT HostRenderSurfaceUnlockRect(HostRenderSurface* p_surface)
{
	// A level of a GL texture written directly: upload it (Direct3D's
	// default and managed pools; system-memory levels wait for UpdateTexture).
	GlSurface* surface = GlSurfaceOf(p_surface);
	if (surface->m_kind == e_glSurfaceLevel && surface->m_texture->m_name != 0 && surface->m_bits != NULL) {
		GlUploadLevel(surface->m_texture, surface->m_face, surface->m_level, surface->m_bits, surface->m_pitch);
	}
	return D3D_OK;
}

HRESULT HostRenderLoadSurfaceFromSurface(HostRenderSurface* p_destination, HostRenderSurface* p_source, DWORD, D3DCOLOR)
{
	// D3DXLoadSurfaceFromSurface: a format conversion (DXT targets are not
	// reported, so not asked for); the destination's GL level is uploaded.
	GlSurface* destination = GlSurfaceOf(p_destination);
	GlSurface* source = GlSurfaceOf(p_source);
	BYTE* from = GlSurfaceBits(source);
	BYTE* to = GlSurfaceBits(destination);
	if (from == NULL || to == NULL ||
		!HostGlConvertSurface(
			source->m_format,
			from,
			source->m_pitch,
			source->m_width,
			source->m_height,
			destination->m_format,
			to,
			destination->m_pitch,
			destination->m_width,
			destination->m_height
		)) {
		return D3DERR_INVALIDCALL;
	}
	return HostRenderSurfaceUnlockRect(p_destination);
}

// ---------------------------------------------------------------------------
// The GL function table.

int HostGlLoad(HostGlFunctions* p_functions, HostGlGetProcAddress p_getProcAddress)
{
	struct Entry {
		const char* m_name;
		const char* m_alternative; // EXT name on GL 2.1 drivers, or NULL
		void** m_slot;
		int m_optional;
	};
#define HOST_GL_ENTRY(name, member) {name, NULL, (void**) &p_functions->member, 0}
#define HOST_GL_OPTIONAL(name, alternative, member) {name, alternative, (void**) &p_functions->member, 1}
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
		HOST_GL_ENTRY("glGetIntegerv", m_getIntegerv),
		HOST_GL_ENTRY("glScissor", m_scissor),
		HOST_GL_ENTRY("glBlendEquation", m_blendEquation),
		HOST_GL_ENTRY("glGenTextures", m_genTextures),
		HOST_GL_ENTRY("glDeleteTextures", m_deleteTextures),
		HOST_GL_ENTRY("glBindTexture", m_bindTexture),
		HOST_GL_ENTRY("glActiveTexture", m_activeTexture),
		HOST_GL_ENTRY("glTexParameteri", m_texParameteri),
		HOST_GL_ENTRY("glTexImage2D", m_texImage2D),
		HOST_GL_ENTRY("glGenBuffers", m_genBuffers),
		HOST_GL_ENTRY("glDeleteBuffers", m_deleteBuffers),
		HOST_GL_ENTRY("glBufferData", m_bufferData),
		HOST_GL_ENTRY("glBufferSubData", m_bufferSubData),
		HOST_GL_ENTRY("glUniform1i", m_uniform1i),
		HOST_GL_ENTRY("glUniform1f", m_uniform1f),
		HOST_GL_ENTRY("glUniformMatrix3fv", m_uniformMatrix3fv),
		HOST_GL_OPTIONAL("glCompressedTexImage2D", NULL, m_compressedTexImage2D),
		HOST_GL_OPTIONAL("glPolygonMode", NULL, m_polygonMode),
		HOST_GL_OPTIONAL("glGenFramebuffers", "glGenFramebuffersEXT", m_genFramebuffers),
		HOST_GL_OPTIONAL("glDeleteFramebuffers", "glDeleteFramebuffersEXT", m_deleteFramebuffers),
		HOST_GL_OPTIONAL("glBindFramebuffer", "glBindFramebufferEXT", m_bindFramebuffer),
		HOST_GL_OPTIONAL("glFramebufferTexture2D", "glFramebufferTexture2DEXT", m_framebufferTexture2D),
		HOST_GL_OPTIONAL("glCheckFramebufferStatus", "glCheckFramebufferStatusEXT", m_checkFramebufferStatus),
		HOST_GL_OPTIONAL("glGenRenderbuffers", "glGenRenderbuffersEXT", m_genRenderbuffers),
		HOST_GL_OPTIONAL("glDeleteRenderbuffers", "glDeleteRenderbuffersEXT", m_deleteRenderbuffers),
		HOST_GL_OPTIONAL("glBindRenderbuffer", "glBindRenderbufferEXT", m_bindRenderbuffer),
		HOST_GL_OPTIONAL("glRenderbufferStorage", "glRenderbufferStorageEXT", m_renderbufferStorage),
		HOST_GL_OPTIONAL("glFramebufferRenderbuffer", "glFramebufferRenderbufferEXT", m_framebufferRenderbuffer),
	};
#undef HOST_GL_ENTRY
#undef HOST_GL_OPTIONAL
	size_t i;
	memset(p_functions, 0, sizeof(*p_functions));
	for (i = 0; i < sizeof(entries) / sizeof(entries[0]); ++i) {
		*entries[i].m_slot = p_getProcAddress(entries[i].m_name);
		if (*entries[i].m_slot == NULL && entries[i].m_alternative != NULL) {
			*entries[i].m_slot = p_getProcAddress(entries[i].m_alternative);
		}
		if (*entries[i].m_slot == NULL && !entries[i].m_optional) {
			return 0;
		}
	}
	// Frame buffer objects only as a complete set.
	if (p_functions->m_genFramebuffers == NULL || p_functions->m_deleteFramebuffers == NULL ||
		p_functions->m_bindFramebuffer == NULL || p_functions->m_framebufferTexture2D == NULL ||
		p_functions->m_checkFramebufferStatus == NULL || p_functions->m_genRenderbuffers == NULL ||
		p_functions->m_deleteRenderbuffers == NULL || p_functions->m_bindRenderbuffer == NULL ||
		p_functions->m_renderbufferStorage == NULL || p_functions->m_framebufferRenderbuffer == NULL) {
		p_functions->m_genFramebuffers = NULL;
	}
	return 1;
}

#endif // LR2_HOST_SDL && !LR2_HOST_RENDER_D3D8

#endif // LR2_PLATFORM_LAYER
