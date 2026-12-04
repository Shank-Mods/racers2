#ifndef LR2_HOSTGL_H
#define LR2_HOSTGL_H

// Private to the OpenGL render backend (hostrendergl.cpp): the subset of
// OpenGL 2.1 / OpenGL ES 2.0 it uses, with OpenGL's own names and values.
// The functions are pointers loaded from the context
// (SDL_GL_GetProcAddress, HostGlLoad), so no OpenGL header or library is
// needed to build: the same code serves desktop GL 2.1 and GLES 2.0, and
// the compile checks need nothing but the SDL2 stub (port/sdl2-stub).
// Only functions that exist in both GL 2.1 and GLES 2.0 are listed.

#include <stddef.h>

#if defined(_WIN32) && !defined(_WIN64)
#define HOST_GL_APIENTRY __stdcall
#else
#define HOST_GL_APIENTRY
#endif

typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int GLint;
typedef int GLsizei;
typedef float GLfloat;
typedef unsigned char GLboolean;
typedef unsigned int GLbitfield;
typedef char GLchar;
typedef unsigned char GLubyte;
typedef void GLvoid;
typedef ptrdiff_t GLsizeiptr; // pointer-sized, as GL's own headers
typedef ptrdiff_t GLintptr;

#define GL_FALSE 0
#define GL_TRUE 1
#define GL_NO_ERROR 0

#define GL_DEPTH_BUFFER_BIT 0x00000100
#define GL_STENCIL_BUFFER_BIT 0x00000400
#define GL_COLOR_BUFFER_BIT 0x00004000

#define GL_LINES 0x0001
#define GL_LINE_STRIP 0x0003
#define GL_TRIANGLES 0x0004
#define GL_TRIANGLE_STRIP 0x0005
#define GL_TRIANGLE_FAN 0x0006
#define GL_POINTS 0x0000

#define GL_NEVER 0x0200
#define GL_LESS 0x0201
#define GL_EQUAL 0x0202
#define GL_LEQUAL 0x0203
#define GL_GREATER 0x0204
#define GL_NOTEQUAL 0x0205
#define GL_GEQUAL 0x0206
#define GL_ALWAYS 0x0207
#define GL_ZERO 0
#define GL_ONE 1
#define GL_SRC_COLOR 0x0300
#define GL_ONE_MINUS_SRC_COLOR 0x0301
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_DST_ALPHA 0x0304
#define GL_ONE_MINUS_DST_ALPHA 0x0305
#define GL_DST_COLOR 0x0306
#define GL_ONE_MINUS_DST_COLOR 0x0307
#define GL_SRC_ALPHA_SATURATE 0x0308

#define GL_FRONT 0x0404
#define GL_BACK 0x0405
#define GL_CW 0x0900
#define GL_CCW 0x0901

#define GL_CULL_FACE 0x0B44
#define GL_DEPTH_TEST 0x0B71
#define GL_STENCIL_TEST 0x0B90
#define GL_DITHER 0x0BD0
#define GL_BLEND 0x0BE2
#define GL_SCISSOR_TEST 0x0C11
#define GL_POLYGON_OFFSET_FILL 0x8037

#define GL_KEEP 0x1E00
#define GL_REPLACE 0x1E01
#define GL_INCR 0x1E02
#define GL_DECR 0x1E03
#define GL_INVERT 0x150A
#define GL_INCR_WRAP 0x8507
#define GL_DECR_WRAP 0x8508

#define GL_FUNC_ADD 0x8006
#define GL_MIN 0x8007 // GL 2.1 only (ES 2: EXT_blend_minmax)
#define GL_MAX 0x8008
#define GL_FUNC_SUBTRACT 0x800A
#define GL_FUNC_REVERSE_SUBTRACT 0x800B

#define GL_UNSIGNED_BYTE 0x1401
#define GL_UNSIGNED_SHORT 0x1403
#define GL_FLOAT 0x1406
#define GL_RGB 0x1907
#define GL_RGBA 0x1908
#define GL_BGRA 0x80E1 // GL 1.2; ES 2: EXT_texture_format_BGRA8888 (GL_BGRA_EXT, same value)
#define GL_UNSIGNED_SHORT_4_4_4_4 0x8033
#define GL_UNSIGNED_SHORT_5_5_5_1 0x8034
#define GL_UNSIGNED_SHORT_5_6_5 0x8363
#define GL_UNSIGNED_SHORT_4_4_4_4_REV 0x8365 // desktop only
#define GL_UNSIGNED_SHORT_1_5_5_5_REV 0x8366 // desktop only
#define GL_UNSIGNED_INT_8_8_8_8_REV 0x8367   // desktop only
#define GL_COMPRESSED_RGB_S3TC_DXT1_EXT 0x83F0
#define GL_COMPRESSED_RGBA_S3TC_DXT1_EXT 0x83F1
#define GL_COMPRESSED_RGBA_S3TC_DXT3_EXT 0x83F2
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83F3
#define GL_PACK_ALIGNMENT 0x0D05
#define GL_UNPACK_ALIGNMENT 0x0CF5

#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE_CUBE_MAP 0x8513
#define GL_TEXTURE_CUBE_MAP_POSITIVE_X 0x8515 // + face, in Direct3D's order
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_TEXTURE_MAX_LEVEL 0x813D // desktop only (ES 2 needs complete chains)
#define GL_NEAREST 0x2600
#define GL_LINEAR 0x2601
#define GL_NEAREST_MIPMAP_NEAREST 0x2700
#define GL_LINEAR_MIPMAP_NEAREST 0x2701
#define GL_NEAREST_MIPMAP_LINEAR 0x2702
#define GL_LINEAR_MIPMAP_LINEAR 0x2703
#define GL_REPEAT 0x2901
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_MIRRORED_REPEAT 0x8370
#define GL_MAX_TEXTURE_SIZE 0x0D33
#define GL_MAX_TEXTURE_IMAGE_UNITS 0x8872

#define GL_STREAM_DRAW 0x88E0
#define GL_STATIC_DRAW 0x88E4
#define GL_DYNAMIC_DRAW 0x88E8

#define GL_FRAMEBUFFER 0x8D40
#define GL_RENDERBUFFER 0x8D41
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_STENCIL_ATTACHMENT 0x8D20
#define GL_DEPTH_COMPONENT16 0x81A5
#define GL_DEPTH24_STENCIL8 0x88F0 // GL 3 / ARB_framebuffer_object; ES 2: OES_packed_depth_stencil (same value)
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5

#define GL_LINE 0x1B01 // glPolygonMode (desktop only)
#define GL_FILL 0x1B02
#define GL_FRONT_AND_BACK 0x0408

#define GL_STENCIL_BITS 0x0D57
#define GL_VENDOR 0x1F00
#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02
#define GL_EXTENSIONS 0x1F03

#define GL_ARRAY_BUFFER 0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893

#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_INFO_LOG_LENGTH 0x8B84

// The function table (HostGl.m_...), filled by HostGlLoad.
struct HostGlFunctions {
	GLenum(HOST_GL_APIENTRY* m_getError)(void);
	const GLubyte*(HOST_GL_APIENTRY* m_getString)(GLenum name);
	void(HOST_GL_APIENTRY* m_enable)(GLenum cap);
	void(HOST_GL_APIENTRY* m_disable)(GLenum cap);
	void(HOST_GL_APIENTRY* m_viewport)(GLint x, GLint y, GLsizei width, GLsizei height);
	void(HOST_GL_APIENTRY* m_clear)(GLbitfield mask);
	void(HOST_GL_APIENTRY* m_clearColor)(GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha);
	void(HOST_GL_APIENTRY* m_clearStencil)(GLint s);
	void(HOST_GL_APIENTRY* m_colorMask)(GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha);
	void(HOST_GL_APIENTRY* m_depthMask)(GLboolean flag);
	void(HOST_GL_APIENTRY* m_depthFunc)(GLenum func);
	void(HOST_GL_APIENTRY* m_blendFunc)(GLenum sfactor, GLenum dfactor);
	void(HOST_GL_APIENTRY* m_cullFace)(GLenum mode);
	void(HOST_GL_APIENTRY* m_frontFace)(GLenum mode);
	void(HOST_GL_APIENTRY* m_polygonOffset)(GLfloat factor, GLfloat units);
	void(HOST_GL_APIENTRY* m_stencilFunc)(GLenum func, GLint ref, GLuint mask);
	void(HOST_GL_APIENTRY* m_stencilOp)(GLenum fail, GLenum zfail, GLenum zpass);
	void(HOST_GL_APIENTRY* m_stencilMask)(GLuint mask);
	void(HOST_GL_APIENTRY* m_pixelStorei)(GLenum pname, GLint param);
	void(HOST_GL_APIENTRY*
			 m_readPixels)(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, GLvoid* pixels);
	void(HOST_GL_APIENTRY* m_drawArrays)(GLenum mode, GLint first, GLsizei count);
	void(HOST_GL_APIENTRY* m_drawElements)(GLenum mode, GLsizei count, GLenum type, const GLvoid* indices);
	void(HOST_GL_APIENTRY* m_bindBuffer)(GLenum target, GLuint buffer);
	GLuint(HOST_GL_APIENTRY* m_createShader)(GLenum type);
	void(HOST_GL_APIENTRY*
			 m_shaderSource)(GLuint shader, GLsizei count, const GLchar* const* string, const GLint* length);
	void(HOST_GL_APIENTRY* m_compileShader)(GLuint shader);
	void(HOST_GL_APIENTRY* m_getShaderiv)(GLuint shader, GLenum pname, GLint* params);
	void(HOST_GL_APIENTRY* m_getShaderInfoLog)(GLuint shader, GLsizei bufSize, GLsizei* length, GLchar* infoLog);
	void(HOST_GL_APIENTRY* m_deleteShader)(GLuint shader);
	GLuint(HOST_GL_APIENTRY* m_createProgram)(void);
	void(HOST_GL_APIENTRY* m_attachShader)(GLuint program, GLuint shader);
	void(HOST_GL_APIENTRY* m_bindAttribLocation)(GLuint program, GLuint index, const GLchar* name);
	void(HOST_GL_APIENTRY* m_linkProgram)(GLuint program);
	void(HOST_GL_APIENTRY* m_getProgramiv)(GLuint program, GLenum pname, GLint* params);
	void(HOST_GL_APIENTRY* m_getProgramInfoLog)(GLuint program, GLsizei bufSize, GLsizei* length, GLchar* infoLog);
	void(HOST_GL_APIENTRY* m_deleteProgram)(GLuint program);
	void(HOST_GL_APIENTRY* m_useProgram)(GLuint program);
	GLint(HOST_GL_APIENTRY* m_getUniformLocation)(GLuint program, const GLchar* name);
	void(HOST_GL_APIENTRY* m_uniform4fv)(GLint location, GLsizei count, const GLfloat* value);
	void(HOST_GL_APIENTRY*
			 m_uniformMatrix4fv)(GLint location, GLsizei count, GLboolean transpose, const GLfloat* value);
	void(HOST_GL_APIENTRY* m_enableVertexAttribArray)(GLuint index);
	void(HOST_GL_APIENTRY* m_disableVertexAttribArray)(GLuint index);
	void(HOST_GL_APIENTRY* m_vertexAttribPointer)(
		GLuint index,
		GLint size,
		GLenum type,
		GLboolean normalized,
		GLsizei stride,
		const GLvoid* pointer
	);
	void(HOST_GL_APIENTRY* m_vertexAttrib4f)(GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w);
	// Part 2: textures, buffer objects, more uniforms and state.
	void(HOST_GL_APIENTRY* m_getIntegerv)(GLenum pname, GLint* params);
	void(HOST_GL_APIENTRY* m_scissor)(GLint x, GLint y, GLsizei width, GLsizei height);
	void(HOST_GL_APIENTRY* m_blendEquation)(GLenum mode);
	void(HOST_GL_APIENTRY* m_genTextures)(GLsizei n, GLuint* textures);
	void(HOST_GL_APIENTRY* m_deleteTextures)(GLsizei n, const GLuint* textures);
	void(HOST_GL_APIENTRY* m_bindTexture)(GLenum target, GLuint texture);
	void(HOST_GL_APIENTRY* m_activeTexture)(GLenum texture);
	void(HOST_GL_APIENTRY* m_texParameteri)(GLenum target, GLenum pname, GLint param);
	void(HOST_GL_APIENTRY* m_texImage2D)(
		GLenum target,
		GLint level,
		GLint internalformat,
		GLsizei width,
		GLsizei height,
		GLint border,
		GLenum format,
		GLenum type,
		const GLvoid* pixels
	);
	void(HOST_GL_APIENTRY* m_genBuffers)(GLsizei n, GLuint* buffers);
	void(HOST_GL_APIENTRY* m_deleteBuffers)(GLsizei n, const GLuint* buffers);
	void(HOST_GL_APIENTRY* m_bufferData)(GLenum target, GLsizeiptr size, const GLvoid* data, GLenum usage);
	void(HOST_GL_APIENTRY* m_bufferSubData)(GLenum target, GLintptr offset, GLsizeiptr size, const GLvoid* data);
	void(HOST_GL_APIENTRY* m_uniform1i)(GLint location, GLint value);
	void(HOST_GL_APIENTRY* m_uniform1f)(GLint location, GLfloat value);
	void(HOST_GL_APIENTRY*
			 m_uniformMatrix3fv)(GLint location, GLsizei count, GLboolean transpose, const GLfloat* value);
	// Optional (NULL when the context lacks them): S3TC uploads, wireframe
	// (desktop only), frame buffer objects (GL 3 / ARB_framebuffer_object /
	// EXT_framebuffer_object on GL 2.1; core in ES 2).
	void(HOST_GL_APIENTRY* m_compressedTexImage2D)(
		GLenum target,
		GLint level,
		GLenum internalformat,
		GLsizei width,
		GLsizei height,
		GLint border,
		GLsizei imageSize,
		const GLvoid* data
	);
	void(HOST_GL_APIENTRY* m_polygonMode)(GLenum face, GLenum mode);
	void(HOST_GL_APIENTRY* m_genFramebuffers)(GLsizei n, GLuint* framebuffers);
	void(HOST_GL_APIENTRY* m_deleteFramebuffers)(GLsizei n, const GLuint* framebuffers);
	void(HOST_GL_APIENTRY* m_bindFramebuffer)(GLenum target, GLuint framebuffer);
	void(HOST_GL_APIENTRY*
			 m_framebufferTexture2D)(GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level);
	GLenum(HOST_GL_APIENTRY* m_checkFramebufferStatus)(GLenum target);
	void(HOST_GL_APIENTRY* m_genRenderbuffers)(GLsizei n, GLuint* renderbuffers);
	void(HOST_GL_APIENTRY* m_deleteRenderbuffers)(GLsizei n, const GLuint* renderbuffers);
	void(HOST_GL_APIENTRY* m_bindRenderbuffer)(GLenum target, GLuint renderbuffer);
	void(HOST_GL_APIENTRY* m_renderbufferStorage)(GLenum target, GLenum internalformat, GLsizei width, GLsizei height);
	void(HOST_GL_APIENTRY* m_framebufferRenderbuffer)(
		GLenum target,
		GLenum attachment,
		GLenum renderbuffertarget,
		GLuint renderbuffer
	);
};

// Loads every function through p_getProcAddress (SDL_GL_GetProcAddress);
// returns 0 when one is missing.
typedef void* (*HostGlGetProcAddress)(const char* p_name);
int HostGlLoad(HostGlFunctions* p_functions, HostGlGetProcAddress p_getProcAddress);

#endif // LR2_HOSTGL_H
