// The OpenGL render backend (src/platform/host/hostrendergl.cpp) driven
// through the render interface against a recording stand-in for SDL2 and
// OpenGL: no window, no driver. It checks the GL calls the backend makes for
// what the game does (device creation, textures and their upload, buffers
// and locks, the state of a draw, stencil shadow volumes, render targets,
// clears, captures), not the pictures; the GLSL itself is checked by
// glprogram_test.cpp and the WebGL page of tests/test_render_gl.py.
// Built with VC6 (LR2_HOST_SDL=1, own Direct3D 8 records) by
// tests/test_render_gl.py.
#include "hostgl.h"
#include "platform/host/hostrender.h"
#include "platform/host/hostsettings.h"

#include <SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(condition)                                                                                               \
	do {                                                                                                               \
		++g_checks;                                                                                                    \
		if (!(condition)) {                                                                                            \
			++g_failures;                                                                                              \
			printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                                \
		}                                                                                                              \
	} while (0)

// ---------------------------------------------------------------------------
// The call log: one line per recorded GL call.

static char g_log[1 << 20];
static size_t g_logLength = 0;

static void Log(const char* p_format, ...)
{
	va_list arguments;
	char line[512];
	size_t length;
	va_start(arguments, p_format);
	vsprintf(line, p_format, arguments);
	va_end(arguments);
	length = strlen(line);
	if (g_logLength + length + 2 < sizeof(g_log)) {
		memcpy(g_log + g_logLength, line, length);
		g_logLength += length;
		g_log[g_logLength++] = '\n';
		g_log[g_logLength] = '\0';
	}
}

static void ClearLog()
{
	g_logLength = 0;
	g_log[0] = '\0';
}

static int Logged(const char* p_text)
{
	return strstr(g_log, p_text) != NULL;
}

// ---------------------------------------------------------------------------
// OpenGL stand-ins (the calling convention of hostgl.h's pointers).

#define FAKE HOST_GL_APIENTRY
static GLuint g_nextName = 1;
static GLint g_nextLocation = 1;
static int g_lastTexImageLevel = -1;
static unsigned char g_lastTexImageFirstByte = 0;

static GLenum FAKE FakeGetError(void)
{
	return GL_NO_ERROR;
}
static const GLubyte* FAKE FakeGetString(GLenum p_name)
{
	if (p_name == GL_VERSION) {
		return (const GLubyte*) "2.1 fake";
	}
	if (p_name == GL_EXTENSIONS) {
		return (const GLubyte*) "GL_ARB_framebuffer_object GL_EXT_texture_compression_s3tc";
	}
	return (const GLubyte*) "fake";
}
static void FAKE FakeEnable(GLenum p_cap)
{
	Log("glEnable %x", p_cap);
}
static void FAKE FakeDisable(GLenum p_cap)
{
	Log("glDisable %x", p_cap);
}
static void FAKE FakeViewport(GLint p_x, GLint p_y, GLsizei p_width, GLsizei p_height)
{
	Log("glViewport %d %d %d %d", p_x, p_y, p_width, p_height);
}
static void FAKE FakeClear(GLbitfield p_mask)
{
	Log("glClear %x", p_mask);
}
static void FAKE FakeClearColor(GLfloat p_r, GLfloat p_g, GLfloat p_b, GLfloat p_a)
{
	Log("glClearColor %.3f %.3f %.3f %.3f", p_r, p_g, p_b, p_a);
}
static void FAKE FakeClearStencil(GLint p_s)
{
	Log("glClearStencil %d", p_s);
}
static void FAKE FakeColorMask(GLboolean p_r, GLboolean p_g, GLboolean p_b, GLboolean p_a)
{
	Log("glColorMask %d %d %d %d", p_r, p_g, p_b, p_a);
}
static void FAKE FakeDepthMask(GLboolean p_flag)
{
	Log("glDepthMask %d", p_flag);
}
static void FAKE FakeDepthFunc(GLenum p_func)
{
	Log("glDepthFunc %x", p_func);
}
static void FAKE FakeBlendFunc(GLenum p_s, GLenum p_d)
{
	Log("glBlendFunc %x %x", p_s, p_d);
}
static void FAKE FakeCullFace(GLenum p_mode)
{
	Log("glCullFace %x", p_mode);
}
static void FAKE FakeFrontFace(GLenum p_mode)
{
	Log("glFrontFace %x", p_mode);
}
static void FAKE FakePolygonOffset(GLfloat p_factor, GLfloat p_units)
{
	Log("glPolygonOffset %.1f %.1f", p_factor, p_units);
}
static void FAKE FakeStencilFunc(GLenum p_func, GLint p_ref, GLuint p_mask)
{
	Log("glStencilFunc %x %d %x", p_func, p_ref, p_mask);
}
static void FAKE FakeStencilOp(GLenum p_fail, GLenum p_zfail, GLenum p_zpass)
{
	Log("glStencilOp %x %x %x", p_fail, p_zfail, p_zpass);
}
static void FAKE FakeStencilMask(GLuint p_mask)
{
	Log("glStencilMask %x", p_mask);
}
static void FAKE FakePixelStorei(GLenum, GLint)
{
}
static void FAKE
FakeReadPixels(GLint p_x, GLint p_y, GLsizei p_width, GLsizei p_height, GLenum, GLenum, GLvoid* p_pixels)
{
	// Row r (from the bottom) is filled with r + 1 in every byte.
	GLsizei row;
	Log("glReadPixels %d %d %d %d", p_x, p_y, p_width, p_height);
	for (row = 0; row < p_height; ++row) {
		memset((unsigned char*) p_pixels + row * p_width * 4, row + 1, p_width * 4);
	}
}
static void FAKE FakeDrawArrays(GLenum p_mode, GLint p_first, GLsizei p_count)
{
	Log("glDrawArrays %x %d %d", p_mode, p_first, p_count);
}
static void FAKE FakeDrawElements(GLenum p_mode, GLsizei p_count, GLenum p_type, const GLvoid* p_indices)
{
	Log("glDrawElements %x %d %x %lu", p_mode, p_count, p_type, (unsigned long) (size_t) p_indices);
}
static void FAKE FakeBindBuffer(GLenum p_target, GLuint p_buffer)
{
	Log("glBindBuffer %x %u", p_target, p_buffer);
}
static GLuint FAKE FakeCreateShader(GLenum)
{
	return g_nextName++;
}
static void FAKE FakeShaderSource(GLuint, GLsizei, const GLchar* const* p_string, const GLint*)
{
	Log("glShaderSource %s", strstr(p_string[0], "vertex program") != NULL ? "vertex" : "fragment");
}
static void FAKE FakeCompileShader(GLuint)
{
}
static void FAKE FakeGetShaderiv(GLuint, GLenum, GLint* p_params)
{
	*p_params = 1;
}
static void FAKE FakeGetShaderInfoLog(GLuint, GLsizei, GLsizei*, GLchar* p_log)
{
	p_log[0] = '\0';
}
static void FAKE FakeDeleteShader(GLuint)
{
}
static GLuint FAKE FakeCreateProgram(void)
{
	Log("glCreateProgram");
	return g_nextName++;
}
static void FAKE FakeAttachShader(GLuint, GLuint)
{
}
static void FAKE FakeBindAttribLocation(GLuint, GLuint p_index, const GLchar* p_name)
{
	Log("glBindAttribLocation %u %s", p_index, p_name);
}
static void FAKE FakeLinkProgram(GLuint)
{
}
static void FAKE FakeGetProgramiv(GLuint, GLenum, GLint* p_params)
{
	*p_params = 1;
}
static void FAKE FakeGetProgramInfoLog(GLuint, GLsizei, GLsizei*, GLchar* p_log)
{
	p_log[0] = '\0';
}
static void FAKE FakeDeleteProgram(GLuint)
{
}
static void FAKE FakeUseProgram(GLuint p_program)
{
	Log("glUseProgram %u", p_program);
}
static GLint FAKE FakeGetUniformLocation(GLuint, const GLchar* p_name)
{
	Log("glGetUniformLocation %s", p_name);
	return g_nextLocation++;
}
static void FAKE FakeUniform4fv(GLint, GLsizei p_count, const GLfloat* p_value)
{
	Log("glUniform4fv %d %.3f %.3f %.3f %.3f", p_count, p_value[0], p_value[1], p_value[2], p_value[3]);
}
static void FAKE FakeUniformMatrix4fv(GLint, GLsizei, GLboolean p_transpose, const GLfloat* p_value)
{
	Log("glUniformMatrix4fv %d %.1f %.1f", p_transpose, p_value[0], p_value[12]);
}
static void FAKE FakeEnableVertexAttribArray(GLuint p_index)
{
	Log("glEnableVertexAttribArray %u", p_index);
}
static void FAKE FakeDisableVertexAttribArray(GLuint p_index)
{
	Log("glDisableVertexAttribArray %u", p_index);
}
static void FAKE FakeVertexAttribPointer(
	GLuint p_index,
	GLint p_size,
	GLenum p_type,
	GLboolean p_normalized,
	GLsizei p_stride,
	const GLvoid* p_pointer
)
{
	Log("glVertexAttribPointer %u %d %x %d %d %lu",
		p_index,
		p_size,
		p_type,
		p_normalized,
		p_stride,
		(unsigned long) (size_t) p_pointer);
}
static void FAKE FakeVertexAttrib4f(GLuint, GLfloat, GLfloat, GLfloat, GLfloat)
{
}
static void FAKE FakeGetIntegerv(GLenum p_name, GLint* p_params)
{
	*p_params = p_name == GL_STENCIL_BITS ? 8 : p_name == GL_MAX_TEXTURE_SIZE ? 4096 : 16;
}
static void FAKE FakeScissor(GLint p_x, GLint p_y, GLsizei p_width, GLsizei p_height)
{
	Log("glScissor %d %d %d %d", p_x, p_y, p_width, p_height);
}
static void FAKE FakeBlendEquation(GLenum p_mode)
{
	Log("glBlendEquation %x", p_mode);
}
static void FAKE FakeGenTextures(GLsizei, GLuint* p_names)
{
	*p_names = g_nextName++;
	Log("glGenTextures %u", *p_names);
}
static void FAKE FakeDeleteTextures(GLsizei, const GLuint* p_names)
{
	Log("glDeleteTextures %u", *p_names);
}
static void FAKE FakeBindTexture(GLenum p_target, GLuint p_name)
{
	Log("glBindTexture %x %u", p_target, p_name);
}
static void FAKE FakeActiveTexture(GLenum p_unit)
{
	Log("glActiveTexture %x", p_unit);
}
static void FAKE FakeTexParameteri(GLenum p_target, GLenum p_name, GLint p_value)
{
	Log("glTexParameteri %x %x %x", p_target, p_name, p_value);
}
static void FAKE FakeTexImage2D(
	GLenum p_target,
	GLint p_level,
	GLint p_internal,
	GLsizei p_width,
	GLsizei p_height,
	GLint,
	GLenum p_format,
	GLenum p_type,
	const GLvoid* p_pixels
)
{
	Log("glTexImage2D %x %d %x %d %d %x %x %s",
		p_target,
		p_level,
		p_internal,
		p_width,
		p_height,
		p_format,
		p_type,
		p_pixels != NULL ? "data" : "null");
	if (p_pixels != NULL) {
		g_lastTexImageLevel = p_level;
		g_lastTexImageFirstByte = *(const unsigned char*) p_pixels;
	}
}
static void FAKE FakeGenBuffers(GLsizei, GLuint* p_names)
{
	*p_names = g_nextName++;
}
static void FAKE FakeDeleteBuffers(GLsizei, const GLuint*)
{
}
static void FAKE FakeBufferData(GLenum p_target, GLsizeiptr p_size, const GLvoid*, GLenum p_usage)
{
	Log("glBufferData %x %ld %x", p_target, (long) p_size, p_usage);
}
static void FAKE FakeBufferSubData(GLenum p_target, GLintptr p_offset, GLsizeiptr p_size, const GLvoid*)
{
	Log("glBufferSubData %x %ld %ld", p_target, (long) p_offset, (long) p_size);
}
static void FAKE FakeUniform1i(GLint, GLint p_value)
{
	Log("glUniform1i %d", p_value);
}
static void FAKE FakeUniform1f(GLint, GLfloat p_value)
{
	Log("glUniform1f %.1f", p_value);
}
static void FAKE FakeUniformMatrix3fv(GLint, GLsizei, GLboolean, const GLfloat*)
{
	Log("glUniformMatrix3fv");
}
static void FAKE
FakeCompressedTexImage2D(GLenum, GLint p_level, GLenum p_internal, GLsizei, GLsizei, GLint, GLsizei p_size, const GLvoid*)
{
	Log("glCompressedTexImage2D %d %x %d", p_level, p_internal, p_size);
}
static void FAKE FakePolygonMode(GLenum, GLenum p_mode)
{
	Log("glPolygonMode %x", p_mode);
}
static void FAKE FakeGenFramebuffers(GLsizei, GLuint* p_names)
{
	*p_names = g_nextName++;
	Log("glGenFramebuffers %u", *p_names);
}
static void FAKE FakeDeleteFramebuffers(GLsizei, const GLuint*)
{
}
static void FAKE FakeBindFramebuffer(GLenum, GLuint p_name)
{
	Log("glBindFramebuffer %u", p_name);
}
static void FAKE FakeFramebufferTexture2D(GLenum, GLenum p_attachment, GLenum, GLuint p_texture, GLint)
{
	Log("glFramebufferTexture2D %x %u", p_attachment, p_texture);
}
static GLenum FAKE FakeCheckFramebufferStatus(GLenum)
{
	return GL_FRAMEBUFFER_COMPLETE;
}
static void FAKE FakeGenRenderbuffers(GLsizei, GLuint* p_names)
{
	*p_names = g_nextName++;
}
static void FAKE FakeDeleteRenderbuffers(GLsizei, const GLuint*)
{
}
static void FAKE FakeBindRenderbuffer(GLenum, GLuint)
{
}
static void FAKE FakeRenderbufferStorage(GLenum, GLenum p_format, GLsizei p_width, GLsizei p_height)
{
	Log("glRenderbufferStorage %x %d %d", p_format, p_width, p_height);
}
static void FAKE FakeFramebufferRenderbuffer(GLenum, GLenum p_attachment, GLenum, GLuint)
{
	Log("glFramebufferRenderbuffer %x", p_attachment);
}

struct FakeEntry {
	const char* m_name;
	void* m_function;
};

static const FakeEntry g_fakes[] = {
	{"glGetError", (void*) FakeGetError},
	{"glGetString", (void*) FakeGetString},
	{"glEnable", (void*) FakeEnable},
	{"glDisable", (void*) FakeDisable},
	{"glViewport", (void*) FakeViewport},
	{"glClear", (void*) FakeClear},
	{"glClearColor", (void*) FakeClearColor},
	{"glClearStencil", (void*) FakeClearStencil},
	{"glColorMask", (void*) FakeColorMask},
	{"glDepthMask", (void*) FakeDepthMask},
	{"glDepthFunc", (void*) FakeDepthFunc},
	{"glBlendFunc", (void*) FakeBlendFunc},
	{"glCullFace", (void*) FakeCullFace},
	{"glFrontFace", (void*) FakeFrontFace},
	{"glPolygonOffset", (void*) FakePolygonOffset},
	{"glStencilFunc", (void*) FakeStencilFunc},
	{"glStencilOp", (void*) FakeStencilOp},
	{"glStencilMask", (void*) FakeStencilMask},
	{"glPixelStorei", (void*) FakePixelStorei},
	{"glReadPixels", (void*) FakeReadPixels},
	{"glDrawArrays", (void*) FakeDrawArrays},
	{"glDrawElements", (void*) FakeDrawElements},
	{"glBindBuffer", (void*) FakeBindBuffer},
	{"glCreateShader", (void*) FakeCreateShader},
	{"glShaderSource", (void*) FakeShaderSource},
	{"glCompileShader", (void*) FakeCompileShader},
	{"glGetShaderiv", (void*) FakeGetShaderiv},
	{"glGetShaderInfoLog", (void*) FakeGetShaderInfoLog},
	{"glDeleteShader", (void*) FakeDeleteShader},
	{"glCreateProgram", (void*) FakeCreateProgram},
	{"glAttachShader", (void*) FakeAttachShader},
	{"glBindAttribLocation", (void*) FakeBindAttribLocation},
	{"glLinkProgram", (void*) FakeLinkProgram},
	{"glGetProgramiv", (void*) FakeGetProgramiv},
	{"glGetProgramInfoLog", (void*) FakeGetProgramInfoLog},
	{"glDeleteProgram", (void*) FakeDeleteProgram},
	{"glUseProgram", (void*) FakeUseProgram},
	{"glGetUniformLocation", (void*) FakeGetUniformLocation},
	{"glUniform4fv", (void*) FakeUniform4fv},
	{"glUniformMatrix4fv", (void*) FakeUniformMatrix4fv},
	{"glEnableVertexAttribArray", (void*) FakeEnableVertexAttribArray},
	{"glDisableVertexAttribArray", (void*) FakeDisableVertexAttribArray},
	{"glVertexAttribPointer", (void*) FakeVertexAttribPointer},
	{"glVertexAttrib4f", (void*) FakeVertexAttrib4f},
	{"glGetIntegerv", (void*) FakeGetIntegerv},
	{"glScissor", (void*) FakeScissor},
	{"glBlendEquation", (void*) FakeBlendEquation},
	{"glGenTextures", (void*) FakeGenTextures},
	{"glDeleteTextures", (void*) FakeDeleteTextures},
	{"glBindTexture", (void*) FakeBindTexture},
	{"glActiveTexture", (void*) FakeActiveTexture},
	{"glTexParameteri", (void*) FakeTexParameteri},
	{"glTexImage2D", (void*) FakeTexImage2D},
	{"glGenBuffers", (void*) FakeGenBuffers},
	{"glDeleteBuffers", (void*) FakeDeleteBuffers},
	{"glBufferData", (void*) FakeBufferData},
	{"glBufferSubData", (void*) FakeBufferSubData},
	{"glUniform1i", (void*) FakeUniform1i},
	{"glUniform1f", (void*) FakeUniform1f},
	{"glUniformMatrix3fv", (void*) FakeUniformMatrix3fv},
	{"glCompressedTexImage2D", (void*) FakeCompressedTexImage2D},
	{"glPolygonMode", (void*) FakePolygonMode},
	{"glGenFramebuffers", (void*) FakeGenFramebuffers},
	{"glDeleteFramebuffers", (void*) FakeDeleteFramebuffers},
	{"glBindFramebuffer", (void*) FakeBindFramebuffer},
	{"glFramebufferTexture2D", (void*) FakeFramebufferTexture2D},
	{"glCheckFramebufferStatus", (void*) FakeCheckFramebufferStatus},
	{"glGenRenderbuffers", (void*) FakeGenRenderbuffers},
	{"glDeleteRenderbuffers", (void*) FakeDeleteRenderbuffers},
	{"glBindRenderbuffer", (void*) FakeBindRenderbuffer},
	{"glRenderbufferStorage", (void*) FakeRenderbufferStorage},
	{"glFramebufferRenderbuffer", (void*) FakeFramebufferRenderbuffer},
};

// ---------------------------------------------------------------------------
// SDL2 stand-ins (only what the backend calls).

extern "C"
{
	void* SDL_GL_GetProcAddress(const char* p_name)
	{
		size_t i;
		for (i = 0; i < sizeof(g_fakes) / sizeof(g_fakes[0]); ++i) {
			if (strcmp(g_fakes[i].m_name, p_name) == 0) {
				return g_fakes[i].m_function;
			}
		}
		return NULL;
	}
	SDL_GLContext SDL_GL_CreateContext(SDL_Window*)
	{
		return (SDL_GLContext) 1;
	}
	void SDL_GL_DeleteContext(SDL_GLContext)
	{
	}
	int SDL_GL_SetSwapInterval(int p_interval)
	{
		Log("SDL_GL_SetSwapInterval %d", p_interval);
		return 0;
	}
	void SDL_GL_SwapWindow(SDL_Window*)
	{
		Log("SDL_GL_SwapWindow");
	}
	// A fake performance counter at 1 MHz; SDL_Delay advances it.
	static Uint64 g_counter = 1000;
	static Uint32 g_delayed = 0; // milliseconds slept since the last ClearDelays
	Uint64 SDL_GetPerformanceCounter(void)
	{
		return ++g_counter; // a tick per read, so a yielding wait still ends
	}
	Uint64 SDL_GetPerformanceFrequency(void)
	{
		return 1000000;
	}
	void SDL_Delay(Uint32 p_milliseconds)
	{
		g_delayed += p_milliseconds;
		g_counter += (Uint64) p_milliseconds * 1000;
	}
	int SDL_GetWindowDisplayIndex(SDL_Window*)
	{
		return 0;
	}
	int SDL_GetCurrentDisplayMode(int, SDL_DisplayMode* p_mode)
	{
		p_mode->w = 1920;
		p_mode->h = 1080;
		p_mode->refresh_rate = 60;
		p_mode->format = 0x16161804;
		return 0;
	}
	Uint32 SDL_GetTicks(void)
	{
		return 0; // the draw log (LR2_GL_DUMP) reads it; never set in these tests
	}
	int SDL_GetDesktopDisplayMode(int, SDL_DisplayMode* p_mode)
	{
		p_mode->w = 1920;
		p_mode->h = 1080;
		p_mode->refresh_rate = 60;
		p_mode->format = 0x16161804; // SDL_PIXELFORMAT_RGB888: 24 bits per pixel
		return 0;
	}
	int SDL_GetNumDisplayModes(int)
	{
		return 2;
	}
	int SDL_GetDisplayMode(int, int p_index, SDL_DisplayMode* p_mode)
	{
		p_mode->w = p_index == 0 ? 1920 : 640;
		p_mode->h = p_index == 0 ? 1080 : 480;
		p_mode->refresh_rate = 60;
		return 0;
	}
	int SDL_SetWindowDisplayMode(SDL_Window*, const SDL_DisplayMode* p_mode)
	{
		Log("SDL_SetWindowDisplayMode %d %d", p_mode->w, p_mode->h);
		return 0;
	}
	int SDL_SetWindowFullscreen(SDL_Window*, Uint32 p_flags)
	{
		Log("SDL_SetWindowFullscreen %u", p_flags);
		return 0;
	}
	void SDL_SetWindowSize(SDL_Window*, int p_w, int p_h)
	{
		Log("SDL_SetWindowSize %d %d", p_w, p_h);
	}
	void SDL_Log(const char* p_format, ...)
	{
		printf("SDL_Log: %s\n", p_format);
	}
}

// ---------------------------------------------------------------------------
// Settings stand-ins: the FrameCap value (NULL: missing).

static const char* g_frameCap = NULL;

HostSettings* HostOpenSettings(LegoS32 p_scope, const LegoChar* p_path, LegoBool32*)
{
	Log("HostOpenSettings %ld %s", (long) p_scope, p_path);
	return (HostSettings*) 1;
}

void HostCloseSettings(HostSettings*)
{
}

LegoBool32 HostReadSettingString(HostSettings*, const LegoChar* p_name, LegoChar* p_buffer, LegoU32* p_bytes)
{
	if (g_frameCap == NULL || strcmp(p_name, "FrameCap") != 0 || strlen(g_frameCap) + 1 > *p_bytes) {
		return FALSE;
	}
	strcpy(p_buffer, g_frameCap);
	*p_bytes = (LegoU32) strlen(g_frameCap) + 1;
	return TRUE;
}

// ---------------------------------------------------------------------------
// Tests.

static HostRenderDevice* CreateDevice(BOOL p_windowed)
{
	HostRender* render = HostRenderCreate(D3D_SDK_VERSION);
	HostRenderDevice* device = NULL;
	D3DPRESENT_PARAMETERS parameters;
	memset(&parameters, 0, sizeof(parameters));
	parameters.BackBufferWidth = 640;
	parameters.BackBufferHeight = 480;
	parameters.BackBufferFormat = D3DFMT_X8R8G8B8;
	parameters.Windowed = p_windowed;
	parameters.EnableAutoDepthStencil = TRUE;
	parameters.AutoDepthStencilFormat = D3DFMT_D24S8;
	parameters.FullScreen_PresentationInterval = p_windowed ? 0 : D3DPRESENT_INTERVAL_ONE;
	CHECK(render->CreateDevice(0, D3DDEVTYPE_HAL, (HWND) 1, 0x50, &parameters, &device) == D3D_OK);
	render->Release();
	return device;
}

static void TestAdapter()
{
	HostRender* render = HostRenderCreate(D3D_SDK_VERSION);
	D3DCAPS8 caps;
	D3DDISPLAYMODE mode;
	D3DADAPTER_IDENTIFIER8 identifier;
	CHECK(render != NULL && render->GetAdapterCount() == 1);
	CHECK(render->GetDeviceCaps(0, D3DDEVTYPE_HAL, &caps) == D3D_OK);
	CHECK((caps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) != 0 && caps.MaxTextureBlendStages == 4);
	CHECK(render->GetAdapterModeCount(0) == 4);
	CHECK(render->EnumAdapterModes(0, 3, &mode) == D3D_OK && mode.Width == 640 && mode.Format == D3DFMT_R5G6B5);
	CHECK(render->GetAdapterDisplayMode(0, &mode) == D3D_OK && mode.Width == 1920 && mode.Format == D3DFMT_X8R8G8B8);
	CHECK(render->GetAdapterIdentifier(0, 0, &identifier) == D3D_OK && identifier.VendorId != 0x10de);
	CHECK(
		render->CheckDeviceFormat(
			0,
			D3DDEVTYPE_HAL,
			D3DFMT_X8R8G8B8,
			D3DUSAGE_DEPTHSTENCIL,
			D3DRTYPE_SURFACE,
			D3DFMT_D24S8
		) == D3D_OK
	);
	CHECK(
		render->CheckDeviceFormat(0, D3DDEVTYPE_HAL, D3DFMT_X8R8G8B8, 0, D3DRTYPE_TEXTURE, D3DFMT_DXT3) ==
		D3DERR_NOTAVAILABLE
	);
	CHECK(render->Release() == 0);
}

static void TestCreateAndPresent()
{
	HostRenderDevice* device;
	D3DPRESENT_PARAMETERS parameters;
	ClearLog();
	device = CreateDevice(FALSE);
	CHECK(Logged("SDL_SetWindowDisplayMode 640 480"));
	CHECK(Logged("SDL_SetWindowFullscreen 1"));
	CHECK(Logged("SDL_GL_SetSwapInterval 1")); // fullscreen with INTERVAL_ONE: vsync
	ClearLog();
	memset(&parameters, 0, sizeof(parameters));
	parameters.BackBufferWidth = 800;
	parameters.BackBufferHeight = 600;
	parameters.Windowed = TRUE;
	CHECK(device->Reset(&parameters) == D3D_OK);
	CHECK(Logged("SDL_SetWindowFullscreen 0") && Logged("SDL_SetWindowSize 800 600"));
	CHECK(Logged("SDL_GL_SetSwapInterval 1")); // windowed: vsync (FrameCap missing), not as Direct3D 8
	CHECK(device->TestCooperativeLevel() == D3D_OK);
	ClearLog();
	CHECK(device->Present(NULL, NULL, NULL, NULL) == D3D_OK && Logged("SDL_GL_SwapWindow"));
	CHECK(device->Release() == 0);
}

// The FrameCap setting: the swap interval and the sleeping limiter.
static void TestFramePacing()
{
	HostRenderDevice* device;
	Uint64 start;
	int i;

	ClearLog();
	g_frameCap = NULL;
	device = CreateDevice(TRUE);
	CHECK(Logged("HostOpenSettings 0 Software\\LEGO media\\games\\LEGO Racers 2"));
	CHECK(Logged("SDL_GL_SetSwapInterval 1"));
	// vsync set: the limiter is a guard at 63 frames a second (the stand-in
	// swap does not wait, like a driver that ignores the interval).
	start = g_counter;
	for (i = 0; i < 64; ++i) {
		device->Present(NULL, NULL, NULL, NULL);
	}
	CHECK(g_counter - start >= 63 * 15873 && g_counter - start < 64 * 15873 + 5000); // 63 periods of 1/63 s
	CHECK(device->Release() == 0);

	ClearLog();
	g_frameCap = "100";
	device = CreateDevice(TRUE);
	CHECK(Logged("SDL_GL_SetSwapInterval 0"));
	start = g_counter;
	g_delayed = 0;
	for (i = 0; i < 11; ++i) {
		device->Present(NULL, NULL, NULL, NULL);
	}
	CHECK(g_counter - start >= 100000 && g_counter - start < 105000); // 10 periods of 10 ms
	CHECK(g_delayed >= 70 && g_delayed <= 100);                       // mostly asleep, not spinning
	CHECK(device->Release() == 0);

	ClearLog();
	g_frameCap = "off";
	device = CreateDevice(TRUE);
	CHECK(Logged("SDL_GL_SetSwapInterval 0"));
	start = g_counter;
	g_delayed = 0;
	for (i = 0; i < 100; ++i) {
		device->Present(NULL, NULL, NULL, NULL);
	}
	CHECK(g_delayed == 0 && g_counter - start < 1000);
	CHECK(device->Release() == 0);

	// Fullscreen: the game's own VSync (INTERVAL_ONE in CreateDevice) wins.
	ClearLog();
	device = CreateDevice(FALSE);
	CHECK(Logged("SDL_GL_SetSwapInterval 1"));
	CHECK(device->Release() == 0);
	g_frameCap = NULL;
}

static void TestTextures(HostRenderDevice* p_device)
{
	HostRenderTexture* primary = NULL;
	HostRenderTexture* texture = NULL;
	HostRenderSurface* level = NULL;
	D3DLOCKED_RECT locked;
	D3DSURFACE_DESC description;
	ClearLog();
	// The game's two copies: SYSTEMMEM written mip by mip, DEFAULT filled
	// with UpdateTexture.
	CHECK(p_device->CreateTexture(8, 8, 0, 0, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &primary) == D3D_OK);
	CHECK(!Logged("glGenTextures")); // CPU only
	CHECK(p_device->CreateTexture(8, 8, 0, 0, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &texture) == D3D_OK);
	CHECK(Logged("glGenTextures") && Logged("glTexImage2D de1 3 1908 1 1 80e1 8367 null"));
	CHECK(Logged("glTexParameteri de1 813d 3")); // GL_TEXTURE_MAX_LEVEL: 4 levels
	CHECK(primary->GetSurfaceLevel(1, &level) == D3D_OK);
	CHECK(level->GetDesc(&description) == D3D_OK && description.Width == 4 && description.Pool == D3DPOOL_SYSTEMMEM);
	CHECK(level->LockRect(&locked, NULL, 0) == D3D_OK && locked.Pitch == 16);
	memset(locked.pBits, 0x5a, 16 * 4);
	CHECK(level->UnlockRect() == D3D_OK);
	level->Release();
	ClearLog();
	CHECK(texture->AddDirtyRect(NULL) == D3D_OK);
	CHECK(p_device->UpdateTexture(primary, texture) == D3D_OK);
	CHECK(Logged("glTexImage2D de1 1 1908 4 4 80e1 8367 data"));
	CHECK(!Logged("glTexImage2D de1 0 1908 8 8 80e1 8367 data")); // level 0 never written: skipped
	CHECK(g_lastTexImageLevel == 1 && g_lastTexImageFirstByte == 0x5a);
	// A locked level of a DEFAULT texture uploads on unlock.
	ClearLog();
	CHECK(texture->GetSurfaceLevel(0, &level) == D3D_OK);
	CHECK(level->LockRect(&locked, NULL, 0) == D3D_OK);
	CHECK(level->UnlockRect() == D3D_OK && Logged("glTexImage2D de1 0 1908 8 8 80e1 8367 data"));
	level->Release();
	// The level surface held a reference on its texture.
	CHECK(primary->Release() == 0);
	ClearLog();
	CHECK(texture->Release() == 0 && Logged("glDeleteTextures"));
}

static void TestCubeTexture(HostRenderDevice* p_device)
{
	HostRenderCubeTexture* cube = NULL;
	HostRenderSurface* face = NULL;
	D3DLOCKED_RECT locked;
	ClearLog();
	CHECK(p_device->CreateCubeTexture(32, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &cube) == D3D_OK);
	CHECK(Logged("glTexImage2D 8515 0 1907 32 32") && Logged("glTexImage2D 851a 0 1907 32 32")); // +X ... -Z, RGB
	CHECK(cube->GetCubeMapSurface(D3DCUBEMAP_FACE_NEGATIVE_Y, 0, &face) == D3D_OK);
	CHECK(face->LockRect(&locked, NULL, 0) == D3D_OK);
	ClearLog();
	CHECK(face->UnlockRect() == D3D_OK && Logged("glTexImage2D 8518 0 1907 32 32 80e1 8367 data"));
	face->Release();
	CHECK(cube->Release() == 0);
}

static void TestBuffersAndDraws(HostRenderDevice* p_device)
{
	HostRenderVertexBuffer* vertices = NULL;
	HostRenderIndexBuffer* indices = NULL;
	BYTE* data;
	D3DLIGHT8 light;
	D3DMATERIAL8 material;
	HostRenderTexture* texture = NULL;
	ClearLog();
	CHECK(p_device->CreateVertexBuffer(32 * 100, D3DUSAGE_WRITEONLY, 0x112, D3DPOOL_DEFAULT, &vertices) == D3D_OK);
	CHECK(p_device->CreateIndexBuffer(600, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_DEFAULT, &indices) == D3D_OK);
	CHECK(p_device->CreateIndexBuffer(600, 0, D3DFMT_INDEX32, D3DPOOL_DEFAULT, &indices) == D3DERR_INVALIDCALL);
	CHECK(p_device->CreateIndexBuffer(600, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_DEFAULT, &indices) == D3D_OK);
	// Whole lock: the whole buffer specified; then a partial one: sub-data.
	CHECK(vertices->Lock(0, 0, &data, 0) == D3D_OK && vertices->Unlock() == D3D_OK);
	CHECK(Logged("glBufferData 8892 3200 88e4"));
	ClearLog();
	CHECK(vertices->Lock(320, 64, &data, 0) == D3D_OK && vertices->Unlock() == D3D_OK);
	CHECK(Logged("glBufferSubData 8892 320 64"));
	ClearLog();
	CHECK(vertices->Lock(320, 64, &data, D3DLOCK_DISCARD) == D3D_OK && vertices->Unlock() == D3D_OK);
	CHECK(Logged("glBufferData 8892 3200"));
	CHECK(indices->Lock(0, 0, &data, 0) == D3D_OK && indices->Unlock() == D3D_OK);
	CHECK(Logged("glBufferData 8893 600"));

	// A lit, textured model: the traced common case.
	CHECK(p_device->CreateTexture(4, 4, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &texture) == D3D_OK);
	memset(&light, 0, sizeof(light));
	light.Type = D3DLIGHT_DIRECTIONAL;
	light.Direction.z = 1.0f;
	light.Diffuse.r = light.Diffuse.g = light.Diffuse.b = 1.0f;
	memset(&material, 0, sizeof(material));
	material.Diffuse.r = 0.5f;
	CHECK(p_device->SetLight(0, &light) == D3D_OK && p_device->LightEnable(0, TRUE) == D3D_OK);
	CHECK(p_device->SetMaterial(&material) == D3D_OK);
	CHECK(p_device->SetTexture(0, texture) == D3D_OK);
	p_device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
	p_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	p_device->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
	p_device->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	p_device->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	p_device->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	p_device->SetVertexShader(0x112);
	p_device->SetStreamSource(0, vertices, 32);
	p_device->SetIndices(indices, 10);
	p_device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	p_device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	p_device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	p_device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
	p_device->SetRenderState(D3DRS_ZBIAS, 2);
	ClearLog();
	CHECK(p_device->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 30, 6, 10) == D3D_OK);
	CHECK(Logged("glCreateProgram") && Logged("glShaderSource vertex") && Logged("glShaderSource fragment"));
	CHECK(
		Logged("glBindAttribLocation 0 a_position") && Logged("glBindAttribLocation 1 a_normal") &&
		Logged("glBindAttribLocation 2 a_texcoord0")
	);
	CHECK(Logged("glUniform1i 0")); // u_texture0 on unit 0
	// The base vertex in the attribute offsets: 10 * 32 bytes.
	CHECK(
		Logged("glVertexAttribPointer 0 3 1406 0 32 320") && Logged("glVertexAttribPointer 1 3 1406 0 32 332") &&
		Logged("glVertexAttribPointer 2 2 1406 0 32 344")
	);
	CHECK(Logged("glDrawElements 4 30 1403 12")); // start index 6: byte 12
	CHECK(Logged("glBlendFunc 302 303") && Logged("glFrontFace 900") && Logged("glPolygonOffset -1.0 -2.0"));
	CHECK(Logged("glTexParameteri de1 2802 812f") && Logged("glTexParameteri de1 2801 2601")); // clamp, linear
	CHECK(Logged("glUniformMatrix3fv"));                                                       // normals
	// The same state again: no new program, no state, no texture parameters.
	ClearLog();
	CHECK(p_device->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, 30, 0, 8) == D3D_OK);
	CHECK(
		!Logged("glCreateProgram") && !Logged("glBlendFunc") && !Logged("glTexParameteri") &&
		!Logged("glUniformMatrix4fv")
	);
	CHECK(Logged("glDrawElements 5 10 1403 0"));
	// A new world matrix: the transforms only.
	{
		D3DMATRIX world;
		memset(&world, 0, sizeof(world));
		world._11 = world._22 = world._33 = world._44 = 1.0f;
		world._41 = 7.0f;
		CHECK(p_device->SetTransform(D3DTS_WORLD, &world) == D3D_OK);
	}
	ClearLog();
	CHECK(p_device->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 30, 0, 1) == D3D_OK);
	CHECK(Logged("glUniformMatrix4fv 0 1.0 7.0") && !Logged("glCreateProgram"));

	// 2D: XYZRHW, DrawPrimitiveUP through the streaming buffer.
	{
		BYTE quad[4 * 32];
		memset(quad, 0, sizeof(quad));
		p_device->SetVertexShader(0x1c4);
		ClearLog();
		CHECK(p_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, 32) == D3D_OK);
		CHECK(Logged("glCreateProgram") && Logged("glGetUniformLocation u_viewport"));
		CHECK(Logged("glBufferData 8892 128 88e0") && Logged("glDrawArrays 5 0 4"));
		CHECK(Logged("glVertexAttribPointer 0 4 1406 0 32 0") && Logged("glVertexAttribPointer 1 4 1401 1 32 16"));
	}
	p_device->SetTexture(0, NULL);
	CHECK(texture->Release() == 0);
	p_device->SetStreamSource(0, NULL, 0);
	p_device->SetIndices(NULL, 0);
	CHECK(vertices->Release() == 0);
	CHECK(indices->Release() == 0);
}

static void TestShadowVolumes(HostRenderDevice* p_device)
{
	// DrawStencilVolumes: colour writes off by ZERO/ONE blending, front faces
	// INCR, then back faces DECR, both wrapping.
	BYTE triangle[3 * 12];
	memset(triangle, 0, sizeof(triangle));
	p_device->SetVertexShader(D3DFVF_XYZ);
	p_device->SetRenderState(D3DRS_LIGHTING, FALSE);
	p_device->SetRenderState(D3DRS_ZBIAS, 0);
	p_device->SetRenderState(D3DRS_STENCILENABLE, TRUE);
	p_device->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
	p_device->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_INCR);
	p_device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
	p_device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
	p_device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	ClearLog();
	CHECK(p_device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, triangle, 12) == D3D_OK);
	CHECK(Logged("glStencilOp 1e00 1e00 8507") && Logged("glStencilFunc 207 0 ffffffff"));
	CHECK(Logged("glBlendFunc 0 1") && Logged("glDepthMask 0") && Logged("glFrontFace 900"));
	p_device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
	p_device->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_DECR);
	ClearLog();
	CHECK(p_device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, triangle, 12) == D3D_OK);
	CHECK(Logged("glStencilOp 1e00 1e00 8508") && Logged("glFrontFace 901"));
	p_device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	p_device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
	p_device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
}

static void TestClearViewportTarget(HostRenderDevice* p_device)
{
	D3DVIEWPORT8 viewport = {100, 50, 200, 100, 0.0f, 1.0f};
	HostRenderTexture* target = NULL;
	HostRenderSurface* level = NULL;
	HostRenderSurface* back = NULL;
	HostRenderSurface* depth = NULL;
	BYTE triangle[3 * 12];
	memset(triangle, 0, sizeof(triangle));
	ClearLog();
	CHECK(p_device->SetViewport(&viewport) == D3D_OK);
	CHECK(Logged("glViewport 100 450 200 100")); // GL y from the bottom: 600 - (50 + 100)
	ClearLog();
	CHECK(
		p_device->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, 0xff000000, 1.0f, 0) == D3D_OK
	);
	CHECK(
		Logged("glScissor 100 450 200 100") && Logged("glClear 4500") && Logged("glClearColor 0.000 0.000 0.000 1.000")
	);
	// Render to texture: a frame buffer object, drawn upside down.
	CHECK(p_device->GetRenderTarget(&back) == D3D_OK && p_device->GetDepthStencilSurface(&depth) == D3D_OK);
	CHECK(
		p_device->CreateTexture(64, 64, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &target) == D3D_OK
	);
	CHECK(target->GetSurfaceLevel(0, &level) == D3D_OK);
	ClearLog();
	CHECK(p_device->SetRenderTarget(level, depth) == D3D_OK);
	CHECK(
		Logged("glGenFramebuffers") && Logged("glFramebufferTexture2D 8ce0") &&
		Logged("glRenderbufferStorage 88f0 64 64")
	);
	CHECK(Logged("glViewport 0 0 64 64"));
	ClearLog();
	CHECK(p_device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, triangle, 12) == D3D_OK);
	CHECK(Logged("glCreateProgram") && Logged("glFrontFace 901")); // flipped winding rule
	ClearLog();
	CHECK(p_device->SetRenderTarget(back, depth) == D3D_OK && Logged("glBindFramebuffer 0"));
	level->Release();
	back->Release();
	depth->Release();
	CHECK(target->Release() == 0);
}

static void TestCapture(HostRenderDevice* p_device)
{
	// The test hooks: GetBackBuffer + CreateImageSurface + CopyRects + LockRect.
	HostRenderSurface* back = NULL;
	HostRenderSurface* image = NULL;
	D3DLOCKED_RECT locked;
	CHECK(p_device->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &back) == D3D_OK);
	CHECK(p_device->CreateImageSurface(800, 600, D3DFMT_A8R8G8B8, &image) == D3D_OK);
	ClearLog();
	CHECK(p_device->CopyRects(back, NULL, 0, image, NULL) == D3D_OK);
	CHECK(Logged("glReadPixels 0 0 800 600"));
	CHECK(image->LockRect(&locked, NULL, D3DLOCK_READONLY) == D3D_OK);
	// GL row 0 is the bottom: filled with 1; Direct3D's last row.
	CHECK(((LegoU32*) locked.pBits)[0] == 0xff585858); // top row: GL row 599 -> (599 + 1) & 0xff = 0x58
	CHECK(((LegoU32*) ((BYTE*) locked.pBits + 599 * locked.Pitch))[0] == 0xff010101);
	CHECK(image->UnlockRect() == D3D_OK);
	CHECK(back->LockRect(&locked, NULL, 0) == D3DERR_INVALIDCALL);
	back->Release();
	CHECK(image->Release() == 0);
}

int main()
{
	HostRenderDevice* device;
	TestAdapter();
	TestCreateAndPresent();
	TestFramePacing();
	g_frameCap = "off"; // the rest presents without waiting
	device = CreateDevice(TRUE);
	{
		// Windowed at 800 x 600 for the rest.
		D3DPRESENT_PARAMETERS parameters;
		memset(&parameters, 0, sizeof(parameters));
		parameters.BackBufferWidth = 800;
		parameters.BackBufferHeight = 600;
		parameters.Windowed = TRUE;
		device->Reset(&parameters);
	}
	TestTextures(device);
	TestCubeTexture(device);
	TestBuffersAndDraws(device);
	TestShadowVolumes(device);
	TestClearViewportTarget(device);
	TestCapture(device);
	CHECK(device->Release() == 0);
	printf("checks %d failures %d\n", g_checks, g_failures);
	return g_failures;
}
