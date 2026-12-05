// Tests of the OpenGL render backend's pure logic
// (src/platform/host/hostrenderglprogram.cpp), without a GL context.
// Built with VC6 by tests/test_render_gl.py, with the host layer's own
// Direct3D 8 records (LR2_HOST_RENDER_OWN_TYPES=1).
//
//   glprogram_test unit
//       state tables, matrices and depth, pre-transformed vertices, vertex
//       formats, texture formats and conversions, read-back, caps, and the
//       generated programs of the traced stage combinations. Prints each
//       failure; the exit code is their number.
//   glprogram_test cases <cases file> [<output folder>]
//       builds the program key and both shaders for every case (one line
//       each: name=... fvf=<hex> rs=<state>:<value> ts=<stage>:<state>:<value>
//       tex=<stage>:<kind> light=<slot>:<type> rt=1 be=1, values in hex),
//       prints "case <name> <key hash> <vertex length> <fragment length>"
//       and writes each distinct program as <hash>.vert / <hash>.frag.
#include "hostrenderglprogram.h"

#include <math.h>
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

static int Near(float p_a, float p_b)
{
	return fabs(p_a - p_b) < 1e-4f;
}

static void Identity(D3DMATRIX* p_matrix)
{
	memset(p_matrix, 0, sizeof(*p_matrix));
	p_matrix->_11 = p_matrix->_22 = p_matrix->_33 = p_matrix->_44 = 1.0f;
}

// What GLSL computes for "mat4 * vec4" with the 16 floats read column-major.
static void GlslTransform(const D3DMATRIX* p_matrix, const float* p_vector, float* p_result)
{
	const float* f = &p_matrix->_11;
	int row;
	for (row = 0; row < 4; ++row) {
		p_result[row] = f[0 * 4 + row] * p_vector[0] + f[1 * 4 + row] * p_vector[1] + f[2 * 4 + row] * p_vector[2] +
						f[3 * 4 + row] * p_vector[3];
	}
}

// Direct3D's row vector times matrix.
static void D3DTransform(const D3DMATRIX* p_matrix, const float* p_vector, float* p_result)
{
	int column;
	for (column = 0; column < 4; ++column) {
		p_result[column] = p_vector[0] * p_matrix->m[0][column] + p_vector[1] * p_matrix->m[1][column] +
						   p_vector[2] * p_matrix->m[2][column] + p_vector[3] * p_matrix->m[3][column];
	}
}

static void TestTables()
{
	GLenum source;
	GLenum destination;
	GLenum mode;
	GLsizei count;
	CHECK(HostGlCompareFunction(D3DCMP_NEVER) == GL_NEVER);
	CHECK(HostGlCompareFunction(D3DCMP_LESS) == GL_LESS);
	CHECK(HostGlCompareFunction(D3DCMP_EQUAL) == GL_EQUAL);
	CHECK(HostGlCompareFunction(D3DCMP_LESSEQUAL) == GL_LEQUAL);
	CHECK(HostGlCompareFunction(D3DCMP_GREATER) == GL_GREATER);
	CHECK(HostGlCompareFunction(D3DCMP_NOTEQUAL) == GL_NOTEQUAL);
	CHECK(HostGlCompareFunction(D3DCMP_GREATEREQUAL) == GL_GEQUAL);
	CHECK(HostGlCompareFunction(D3DCMP_ALWAYS) == GL_ALWAYS);
	// The traced blend pairs.
	HostGlBlendFactors(D3DBLEND_ONE, D3DBLEND_ONE, &source, &destination);
	CHECK(source == GL_ONE && destination == GL_ONE);
	HostGlBlendFactors(D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA, &source, &destination);
	CHECK(source == GL_SRC_ALPHA && destination == GL_ONE_MINUS_SRC_ALPHA);
	HostGlBlendFactors(D3DBLEND_ONE, D3DBLEND_INVSRCCOLOR, &source, &destination);
	CHECK(source == GL_ONE && destination == GL_ONE_MINUS_SRC_COLOR);
	HostGlBlendFactors(D3DBLEND_ZERO, D3DBLEND_INVSRCALPHA, &source, &destination);
	CHECK(source == GL_ZERO && destination == GL_ONE_MINUS_SRC_ALPHA);
	HostGlBlendFactors(D3DBLEND_ZERO, D3DBLEND_INVSRCCOLOR, &source, &destination);
	CHECK(source == GL_ZERO && destination == GL_ONE_MINUS_SRC_COLOR);
	HostGlBlendFactors(D3DBLEND_ZERO, D3DBLEND_ONE, &source, &destination);
	CHECK(source == GL_ZERO && destination == GL_ONE);
	HostGlBlendFactors(D3DBLEND_BOTHSRCALPHA, D3DBLEND_ZERO, &source, &destination);
	CHECK(source == GL_SRC_ALPHA && destination == GL_ONE_MINUS_SRC_ALPHA);
	CHECK(HostGlBlendFactor(D3DBLEND_DESTCOLOR) == GL_DST_COLOR);
	CHECK(HostGlBlendEquation(D3DBLENDOP_REVSUBTRACT) == GL_FUNC_REVERSE_SUBTRACT);
	// Stencil volumes count with wrapping.
	CHECK(HostGlStencilOperation(D3DSTENCILOP_INCR) == GL_INCR_WRAP);
	CHECK(HostGlStencilOperation(D3DSTENCILOP_DECR) == GL_DECR_WRAP);
	CHECK(HostGlStencilOperation(D3DSTENCILOP_INCRSAT) == GL_INCR);
	CHECK(HostGlStencilOperation(D3DSTENCILOP_DECRSAT) == GL_DECR);
	CHECK(HostGlStencilOperation(D3DSTENCILOP_KEEP) == GL_KEEP);
	CHECK(HostGlStencilOperation(D3DSTENCILOP_REPLACE) == GL_REPLACE);
	CHECK(HostGlStencilOperation(D3DSTENCILOP_ZERO) == GL_ZERO);
	CHECK(HostGlStencilOperation(D3DSTENCILOP_INVERT) == GL_INVERT);
	// Cull: judged on the screen picture; flipped in render targets.
	CHECK(HostGlFrontFace(D3DCULL_NONE, FALSE) == 0);
	CHECK(HostGlFrontFace(D3DCULL_CCW, FALSE) == GL_CW);
	CHECK(HostGlFrontFace(D3DCULL_CW, FALSE) == GL_CCW);
	CHECK(HostGlFrontFace(D3DCULL_CCW, TRUE) == GL_CCW);
	CHECK(HostGlFrontFace(D3DCULL_CW, TRUE) == GL_CW);
	CHECK(HostGlTextureWrap(D3DTADDRESS_WRAP) == GL_REPEAT);
	CHECK(HostGlTextureWrap(D3DTADDRESS_CLAMP) == GL_CLAMP_TO_EDGE);
	CHECK(HostGlTextureWrap(D3DTADDRESS_MIRROR) == GL_MIRRORED_REPEAT);
	CHECK(HostGlMinFilter(D3DTEXF_LINEAR, D3DTEXF_LINEAR, TRUE) == GL_LINEAR_MIPMAP_LINEAR);
	CHECK(HostGlMinFilter(D3DTEXF_LINEAR, D3DTEXF_POINT, TRUE) == GL_LINEAR_MIPMAP_NEAREST);
	CHECK(HostGlMinFilter(D3DTEXF_POINT, D3DTEXF_LINEAR, TRUE) == GL_NEAREST_MIPMAP_LINEAR);
	CHECK(HostGlMinFilter(D3DTEXF_LINEAR, D3DTEXF_LINEAR, FALSE) == GL_LINEAR);
	CHECK(HostGlMinFilter(D3DTEXF_LINEAR, D3DTEXF_NONE, TRUE) == GL_LINEAR);
	CHECK(HostGlMagFilter(D3DTEXF_POINT) == GL_NEAREST);
	CHECK(HostGlMagFilter(D3DTEXF_ANISOTROPIC) == GL_LINEAR);
	CHECK(HostGlPrimitive(D3DPT_TRIANGLELIST, 10, &mode, &count) && mode == GL_TRIANGLES && count == 30);
	CHECK(HostGlPrimitive(D3DPT_TRIANGLESTRIP, 10, &mode, &count) && mode == GL_TRIANGLE_STRIP && count == 12);
	CHECK(HostGlPrimitive(D3DPT_TRIANGLEFAN, 4, &mode, &count) && mode == GL_TRIANGLE_FAN && count == 6);
	CHECK(HostGlPrimitive(D3DPT_LINELIST, 3, &mode, &count) && mode == GL_LINES && count == 6);
	CHECK(HostGlPrimitive(D3DPT_LINESTRIP, 3, &mode, &count) && mode == GL_LINE_STRIP && count == 4);
	CHECK(HostGlPrimitive(D3DPT_POINTLIST, 3, &mode, &count) && mode == GL_POINTS && count == 3);
	CHECK(!HostGlPrimitive(0, 3, &mode, &count));
	CHECK(HostGlDepthBiasUnits(0) == 0.0f && HostGlDepthBiasUnits(2) == -2.0f);
}

static void TestMatrices()
{
	D3DMATRIX world;
	D3DMATRIX view;
	D3DMATRIX product;
	GLfloat normal[9];
	float vector[4] = {1.0f, 2.0f, 3.0f, 1.0f};
	float glsl[4];
	float d3d[4];
	float staged[4];
	int i;
	// A matrix with every element different, uploaded as it is: GLSL's
	// M * v equals Direct3D's v * M.
	for (i = 0; i < 16; ++i) {
		(&world._11)[i] = (float) (i * 3 % 7) - 2.5f + (float) i * 0.25f;
	}
	GlslTransform(&world, vector, glsl);
	D3DTransform(&world, vector, d3d);
	for (i = 0; i < 4; ++i) {
		CHECK(Near(glsl[i], d3d[i]));
	}
	// Row-vector product order: v * (A * B) = (v * A) * B.
	Identity(&view);
	view._41 = 5.0f;
	view._22 = 2.0f;
	HostGlMultiply(&product, &world, &view);
	D3DTransform(&world, vector, staged);
	D3DTransform(&view, staged, d3d);
	D3DTransform(&product, vector, glsl);
	for (i = 0; i < 4; ++i) {
		CHECK(Near(glsl[i], d3d[i]));
	}
	// Normal matrix of a scale: the inverse scale.
	Identity(&world);
	world._11 = 2.0f;
	world._22 = 4.0f;
	world._33 = 8.0f;
	HostGlNormalMatrix(&world, normal);
	CHECK(Near(normal[0], 0.5f) && Near(normal[4], 0.25f) && Near(normal[8], 0.125f));
	CHECK(Near(normal[1], 0.0f) && Near(normal[3], 0.0f));
	// Of a rotation: the rotation itself, applied as GLSL applies positions.
	Identity(&world);
	world._11 = 0.0f;
	world._12 = 1.0f; // x -> y
	world._21 = -1.0f;
	world._22 = 0.0f; // y -> -x
	HostGlNormalMatrix(&world, normal);
	{
		float n[3] = {1.0f, 0.0f, 0.0f};
		float r[3];
		int row;
		for (row = 0; row < 3; ++row) {
			r[row] = normal[0 * 3 + row] * n[0] + normal[1 * 3 + row] * n[1] + normal[2 * 3 + row] * n[2];
		}
		CHECK(Near(r[0], 0.0f) && Near(r[1], 1.0f) && Near(r[2], 0.0f));
	}
	// Depth: Direct3D's 0..w to GL's -w..w, and MinZ / MaxZ.
	CHECK(Near(HostGlClipDepth(0.0f, 2.0f, 0.0f, 1.0f), -2.0f));
	CHECK(Near(HostGlClipDepth(2.0f, 2.0f, 0.0f, 1.0f), 2.0f));
	CHECK(Near(HostGlClipDepth(1.0f, 2.0f, 0.0f, 1.0f), 0.0f));
	// MinZ 0.5: depth 0 lands at window depth 0.5 (ndc 0).
	CHECK(Near(HostGlClipDepth(0.0f, 2.0f, 0.5f, 1.0f), 0.0f));
	// Colours: numeric 0xAARRGGBB.
	{
		GLfloat rgba[4];
		HostGlColorValue(0x80ff4000, rgba);
		CHECK(
			Near(rgba[0], 1.0f) && Near(rgba[1], 64.0f / 255.0f) && Near(rgba[2], 0.0f) &&
			Near(rgba[3], 128.0f / 255.0f)
		);
	}
}

static void TestLights()
{
	D3DLIGHT8 light;
	D3DMATRIX view;
	GLfloat vectors[HOST_GL_LIGHT_VECTORS * 4];
	memset(&light, 0, sizeof(light));
	light.Type = D3DLIGHT_SPOT;
	light.Diffuse.r = 1.0f;
	light.Position.x = 1.0f;
	light.Direction.z = 2.0f;
	light.Range = 10.0f;
	light.Attenuation0 = 1.0f;
	light.Theta = 1.0f;
	light.Phi = 2.0f;
	light.Falloff = 1.0f;
	Identity(&view);
	view._41 = 10.0f; // camera at x = -10
	HostGlLightUniforms(&light, &view, vectors);
	CHECK(Near(vectors[0], 1.0f));
	CHECK(Near(vectors[12], 11.0f) && Near(vectors[15], 1.0f)); // position moved by the view
	CHECK(Near(vectors[18], 1.0f) && Near(vectors[16], 0.0f));  // direction normalised, not moved
	CHECK(Near(vectors[20], 1.0f) && Near(vectors[23], 10.0f));
	CHECK(Near(vectors[24], (float) cos(0.5)) && Near(vectors[25], (float) cos(1.0)));
	light.Type = D3DLIGHT_DIRECTIONAL;
	HostGlLightUniforms(&light, &view, vectors);
	CHECK(vectors[23] > 1e30f); // directional lights have no range
}

static void TestPretransformed()
{
	D3DVIEWPORT8 viewport = {0, 0, 640, 480, 0.0f, 1.0f};
	GLfloat clip[4];
	// Pixel (0, 0)'s centre in Direct3D 8 is (0, 0); in GL (0.5, 479.5) from
	// the bottom left.
	GLfloat vertex[4] = {0.0f, 0.0f, 0.25f, 1.0f};
	HostGlPretransformedToClip(vertex, &viewport, FALSE, clip);
	CHECK(Near((clip[0] / clip[3] + 1.0f) * 0.5f * 640.0f, 0.5f));
	CHECK(Near((clip[1] / clip[3] + 1.0f) * 0.5f * 480.0f, 479.5f));
	CHECK(Near((clip[2] / clip[3] + 1.0f) * 0.5f, 0.25f));
	// rhw 0.5: w 2, the same window position.
	vertex[0] = 639.0f;
	vertex[1] = 479.0f;
	vertex[3] = 0.5f;
	HostGlPretransformedToClip(vertex, &viewport, FALSE, clip);
	CHECK(Near(clip[3], 2.0f));
	CHECK(Near((clip[0] / clip[3] + 1.0f) * 0.5f * 640.0f, 639.5f));
	CHECK(Near((clip[1] / clip[3] + 1.0f) * 0.5f * 480.0f, 0.5f));
	// A viewport not at the origin: positions stay absolute pixels.
	viewport.X = 100;
	viewport.Y = 50;
	viewport.Width = 200;
	viewport.Height = 100;
	vertex[0] = 100.0f;
	vertex[1] = 50.0f;
	vertex[3] = 1.0f;
	HostGlPretransformedToClip(vertex, &viewport, FALSE, clip);
	CHECK(Near((clip[0] + 1.0f) * 0.5f * 200.0f, 0.5f));
	CHECK(Near((clip[1] + 1.0f) * 0.5f * 100.0f, 99.5f));
	// Drawn into a texture: y flipped.
	HostGlPretransformedToClip(vertex, &viewport, TRUE, clip);
	CHECK(Near((clip[1] + 1.0f) * 0.5f * 100.0f, 0.5f));
	// The viewport's y: from the top in Direct3D, from the bottom in GL.
	CHECK(HostGlViewportY(0, 480, 480, FALSE) == 0);
	CHECK(HostGlViewportY(50, 100, 480, FALSE) == 330);
	CHECK(HostGlViewportY(50, 100, 480, TRUE) == 50);
}

static void TestVertexFormats()
{
	// The traced FVFs (docs/renderer-port.md 1.5) and their sizes.
	static const DWORD s_fvfs[] = {0x002, 0x102, 0x112, 0x142, 0x152, 0x212, 0x1c4, 0x144};
	static const LegoU32 s_strides[] = {12, 20, 32, 24, 36, 40, 32, 28};
	HostGlVertexLayout layout;
	int i;
	for (i = 0; i < 8; ++i) {
		CHECK(HostGlDescribeVertexFormat(s_fvfs[i], &layout) && layout.m_stride == s_strides[i]);
	}
	HostGlDescribeVertexFormat(0x1c4, &layout);
	CHECK(
		layout.m_positionComponents == 4 && layout.m_diffuse == 16 && layout.m_specular == 20 && layout.m_sets[0] == 24
	);
	CHECK(layout.m_normal == -1);
	HostGlDescribeVertexFormat(0x152, &layout);
	CHECK(layout.m_normal == 12 && layout.m_diffuse == 24 && layout.m_sets[0] == 28 && layout.m_setSizes[0] == 2);
	HostGlDescribeVertexFormat(0x212, &layout);
	CHECK(layout.m_textureSets == 2 && layout.m_sets[1] == 32);
	// A three-component set (D3DFVF_TEXCOORDSIZE3(0)) and blend weights.
	HostGlDescribeVertexFormat(D3DFVF_XYZ | D3DFVF_TEX1 | D3DFVF_TEXCOORDSIZE3(0), &layout);
	CHECK(layout.m_setSizes[0] == 3 && layout.m_stride == 24);
	HostGlDescribeVertexFormat(D3DFVF_XYZB2 | D3DFVF_NORMAL, &layout);
	CHECK(layout.m_normal == 20 && layout.m_stride == 32);
}

static void TestTextureFormats()
{
	HostGlFeatures desktop;
	HostGlFeatures gles;
	HostGlTextureFormat info;
	memset(&desktop, 0, sizeof(desktop));
	desktop.m_bgra = TRUE;
	desktop.m_packedDepthStencil = TRUE;
	gles = desktop;
	gles.m_gles = TRUE;
	gles.m_bgra = FALSE;
	CHECK(HostGlDescribeTextureFormat(D3DFMT_A8R8G8B8, &desktop, &info));
	CHECK(
		info.m_format == GL_BGRA && info.m_type == GL_UNSIGNED_INT_8_8_8_8_REV &&
		info.m_conversion == e_hostGlTexelsAsTheyAre
	);
	CHECK(HostGlDescribeTextureFormat(D3DFMT_X8R8G8B8, &desktop, &info) && info.m_internalFormat == GL_RGB);
	CHECK(HostGlDescribeTextureFormat(D3DFMT_R5G6B5, &desktop, &info) && info.m_type == GL_UNSIGNED_SHORT_5_6_5);
	CHECK(
		HostGlDescribeTextureFormat(D3DFMT_A1R5G5B5, &desktop, &info) && info.m_type == GL_UNSIGNED_SHORT_1_5_5_5_REV
	);
	CHECK(
		HostGlDescribeTextureFormat(D3DFMT_A4R4G4B4, &desktop, &info) && info.m_type == GL_UNSIGNED_SHORT_4_4_4_4_REV
	);
	CHECK(!HostGlDescribeTextureFormat(D3DFMT_R8G8B8, &desktop, &info));
	CHECK(!HostGlDescribeTextureFormat(D3DFMT_DXT3, &desktop, &info));
	CHECK(!HostGlDescribeTextureFormat(D3DFMT_V8U8, &desktop, &info));
	desktop.m_s3tc = TRUE;
	CHECK(
		HostGlDescribeTextureFormat(D3DFMT_DXT3, &desktop, &info) &&
		info.m_internalFormat == GL_COMPRESSED_RGBA_S3TC_DXT3_EXT
	);
	CHECK(HostGlDescribeTextureFormat(D3DFMT_DXT1, &desktop, &info) && info.m_blockBytes == 8);
	CHECK(!HostGlDescribeTextureFormat(D3DFMT_DXT2, &desktop, &info));
	desktop.m_s3tc = FALSE;
	CHECK(HostGlDescribeTextureFormat(D3DFMT_A8R8G8B8, &gles, &info) && info.m_conversion == e_hostGlTexelsArgb8ToRgba);
	CHECK(info.m_format == GL_RGBA && info.m_type == GL_UNSIGNED_BYTE);
	gles.m_bgra = TRUE;
	CHECK(HostGlDescribeTextureFormat(D3DFMT_A8R8G8B8, &gles, &info) && info.m_conversion == e_hostGlTexelsAsTheyAre);
	gles.m_bigEndian = TRUE;
	CHECK(HostGlDescribeTextureFormat(D3DFMT_A8R8G8B8, &gles, &info) && info.m_conversion == e_hostGlTexelsArgb8ToRgba);
	gles.m_bgra = gles.m_bigEndian = FALSE;
	CHECK(HostGlDescribeTextureFormat(D3DFMT_X1R5G5B5, &gles, &info) && info.m_type == GL_UNSIGNED_SHORT_5_5_5_1);

	// Conversions.
	{
		LegoU32 texels[2] = {0x11223344, 0x80ff0001};
		BYTE out[8];
		HostGlDescribeTextureFormat(D3DFMT_A8R8G8B8, &gles, &info);
		HostGlConvertTexels(&info, (const BYTE*) texels, 8, 2, 1, out);
		CHECK(out[0] == 0x22 && out[1] == 0x33 && out[2] == 0x44 && out[3] == 0x11);
		CHECK(out[4] == 0xff && out[5] == 0x00 && out[6] == 0x01 && out[7] == 0x80);
		HostGlDescribeTextureFormat(D3DFMT_X8R8G8B8, &gles, &info);
		HostGlConvertTexels(&info, (const BYTE*) texels, 8, 2, 1, out);
		CHECK(out[3] == 0xff && out[7] == 0xff && out[0] == 0x22);
	}
	{
		// ARGB 1555 (A=1, R=31, G=0, B=1) to RGBA 5551; X forces alpha.
		LegoU16 texels[2] = {(LegoU16) (0x8000 | (31 << 10) | 1), (LegoU16) ((1 << 5))};
		LegoU16 out[2];
		HostGlDescribeTextureFormat(D3DFMT_A1R5G5B5, &gles, &info);
		HostGlConvertTexels(&info, (const BYTE*) texels, 4, 2, 1, (BYTE*) out);
		CHECK(out[0] == (LegoU16) ((31 << 11) | (1 << 1) | 1));
		CHECK(out[1] == (LegoU16) (1 << 6));
		HostGlDescribeTextureFormat(D3DFMT_X1R5G5B5, &gles, &info);
		HostGlConvertTexels(&info, (const BYTE*) texels, 4, 2, 1, (BYTE*) out);
		CHECK(out[1] == (LegoU16) ((1 << 6) | 1));
	}
	{
		LegoU16 texel = 0x1234; // A=1 R=2 G=3 B=4
		LegoU16 out;
		HostGlDescribeTextureFormat(D3DFMT_A4R4G4B4, &gles, &info);
		HostGlConvertTexels(&info, (const BYTE*) &texel, 2, 1, 1, (BYTE*) &out);
		CHECK(out == 0x2341);
		HostGlDescribeTextureFormat(D3DFMT_X4R4G4B4, &gles, &info);
		HostGlConvertTexels(&info, (const BYTE*) &texel, 2, 1, 1, (BYTE*) &out);
		CHECK(out == 0x234f);
	}
	{
		// Rows with a pitch wider than the texels, copied as they are.
		LegoU16 rows[2][4] = {{1, 2, 99, 99}, {3, 4, 99, 99}};
		LegoU16 out[4];
		HostGlDescribeTextureFormat(D3DFMT_R5G6B5, &gles, &info);
		HostGlConvertTexels(&info, (const BYTE*) rows, 8, 2, 2, (BYTE*) out);
		CHECK(out[0] == 1 && out[1] == 2 && out[2] == 3 && out[3] == 4);
	}
	{
		// D3DXLoadSurfaceFromSurface stand-in: format conversion, scaling.
		LegoU32 argb[4] = {0xffff0000, 0x8000ff00, 0x000000ff, 0xffffffff};
		LegoU16 r565[4];
		LegoU32 back[4];
		LegoU32 one;
		CHECK(HostGlConvertSurface(D3DFMT_A8R8G8B8, (const BYTE*) argb, 8, 2, 2, D3DFMT_R5G6B5, (BYTE*) r565, 4, 2, 2));
		CHECK(r565[0] == 0xf800 && r565[1] == 0x07e0 && r565[2] == 0x001f && r565[3] == 0xffff);
		CHECK(HostGlConvertSurface(D3DFMT_R5G6B5, (const BYTE*) r565, 4, 2, 2, D3DFMT_A8R8G8B8, (BYTE*) back, 8, 2, 2));
		CHECK(back[0] == 0xffff0000 && back[1] == 0xff00ff00 && back[3] == 0xffffffff);
		CHECK(HostGlConvertSurface(D3DFMT_A8R8G8B8, (const BYTE*) argb, 8, 2, 2, D3DFMT_A4R4G4B4, (BYTE*) r565, 4, 2, 2)
		);
		CHECK(r565[1] == 0x80f0 && r565[2] == 0x000f);
		CHECK(HostGlConvertSurface(D3DFMT_A8R8G8B8, (const BYTE*) argb, 8, 2, 2, D3DFMT_A8R8G8B8, (BYTE*) &one, 4, 1, 1)
		);
		CHECK(one == 0xffff0000);
		CHECK(!HostGlConvertSurface(D3DFMT_A8R8G8B8, (const BYTE*) argb, 8, 2, 2, D3DFMT_DXT3, (BYTE*) back, 8, 2, 2));
	}
	{
		LegoU32 pitch;
		CHECK(HostGlSurfaceBytes(D3DFMT_A8R8G8B8, 16, 8, &pitch) == 512 && pitch == 64);
		CHECK(HostGlSurfaceBytes(D3DFMT_DXT1, 16, 8, &pitch) == 64 && pitch == 32);
		CHECK(HostGlSurfaceBytes(D3DFMT_DXT3, 2, 2, &pitch) == 16);
	}
}

static void TestReadback()
{
	// GL rows bottom-up: row 0 of the read is the bottom of the picture.
	BYTE rgba[2 * 2 * 4] = {
		10,
		20,
		30,
		0,
		40,
		50,
		60,
		0, // bottom row
		70,
		80,
		90,
		0,
		255,
		0,
		255,
		0 // top row
	};
	LegoU32 out[2 * 2];
	LegoU16 out16[2];
	CHECK(HostGlConvertReadback(rgba, 2, 2, D3DFMT_X8R8G8B8, (BYTE*) out, 8));
	CHECK(out[0] == 0xff46505a && out[1] == 0xffff00ff && out[2] == 0xff0a141e && out[3] == 0xff28323c);
	CHECK(HostGlConvertReadback(rgba + 8, 2, 1, D3DFMT_R5G6B5, (BYTE*) out16, 4));
	CHECK(out16[1] == 0xf81f);
	CHECK(!HostGlConvertReadback(rgba, 2, 2, D3DFMT_DXT1, (BYTE*) out, 8));
}

static void TestCaps()
{
	HostGlFeatures features;
	D3DCAPS8 caps;
	memset(&features, 0, sizeof(features));
	features.m_packedDepthStencil = TRUE;
	features.m_maxTextureSize = 8192;
	features.m_textureUnits = 16;
	HostGlFillCaps(&features, &caps);
	CHECK((caps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) != 0 && (caps.DevCaps & D3DDEVCAPS_PUREDEVICE) != 0);
	CHECK((caps.DevCaps & D3DDEVCAPS_SEPARATETEXTUREMEMORIES) == 0);
	CHECK((caps.TextureCaps & D3DPTEXTURECAPS_CUBEMAP) != 0);
	CHECK((caps.TextureOpCaps & D3DTEXOPCAPS_DOTPRODUCT3) != 0 && (caps.TextureOpCaps & D3DTEXOPCAPS_BUMPENVMAP) == 0);
	CHECK(caps.MaxTextureBlendStages == 4 && caps.MaxSimultaneousTextures == 4 && caps.MaxActiveLights == 8);
	CHECK(caps.MaxTextureWidth == 2048);
	CHECK(
		(caps.StencilCaps & (D3DSTENCILCAPS_INCR | D3DSTENCILCAPS_DECR)) == (D3DSTENCILCAPS_INCR | D3DSTENCILCAPS_DECR)
	);
	CHECK((caps.PrimitiveMiscCaps & D3DPMISCCAPS_CULLCCW) != 0);
	CHECK(HostGlCheckFormat(&features, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, D3DFMT_D24S8) == D3D_OK);
	CHECK(HostGlCheckFormat(&features, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, D3DFMT_D32) == D3DERR_NOTAVAILABLE);
	CHECK(HostGlCheckFormat(&features, 0, D3DRTYPE_TEXTURE, D3DFMT_DXT3) == D3DERR_NOTAVAILABLE);
	CHECK(HostGlCheckFormat(&features, 0, D3DRTYPE_TEXTURE, D3DFMT_A8R8G8B8) == D3D_OK);
	CHECK(HostGlCheckFormat(&features, 0, D3DRTYPE_CUBETEXTURE, D3DFMT_R5G6B5) == D3D_OK);
	CHECK(HostGlCheckFormat(&features, D3DUSAGE_RENDERTARGET, D3DRTYPE_TEXTURE, D3DFMT_A8R8G8B8) == D3D_OK);
	features.m_packedDepthStencil = FALSE; // no stencil: the game draws flat shadows
	CHECK(HostGlCheckFormat(&features, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, D3DFMT_D24S8) == D3DERR_NOTAVAILABLE);
	CHECK(HostGlCheckFormat(&features, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, D3DFMT_D16) == D3D_OK);
	features.m_gles = TRUE;
	HostGlFillCaps(&features, &caps);
	CHECK((caps.PrimitiveMiscCaps & D3DPMISCCAPS_BLENDOP) == 0);
}

// ---------------------------------------------------------------------------
// Programs.

struct Device {
	DWORD m_renderStates[256];
	DWORD m_stageStates[HOST_GL_STAGES][32];
	HostGlFixedFunctionState m_state;
};

static void ResetDevice(Device* p_device)
{
	HostGlDefaultStates(p_device->m_renderStates, p_device->m_stageStates);
	memset(&p_device->m_state, 0, sizeof(p_device->m_state));
	p_device->m_state.m_renderStates = p_device->m_renderStates;
	p_device->m_state.m_stageStates = p_device->m_stageStates;
}

static char g_vertex[32768];
static char g_fragment[32768];

static void Generate(Device* p_device, HostGlProgramKey* p_key)
{
	HostGlBuildProgramKey(&p_device->m_state, p_key);
	CHECK(HostGlWriteVertexShader(p_key, g_vertex, sizeof(g_vertex)) != 0);
	CHECK(HostGlWriteFragmentShader(p_key, g_fragment, sizeof(g_fragment)) != 0);
}

static void SetStage(
	Device* p_device,
	int p_stage,
	DWORD p_colorOp,
	DWORD p_colorArg1,
	DWORD p_colorArg2,
	DWORD p_alphaOp,
	DWORD p_alphaArg1,
	DWORD p_alphaArg2
)
{
	DWORD* ss = p_device->m_stageStates[p_stage];
	ss[D3DTSS_COLOROP] = p_colorOp;
	ss[D3DTSS_COLORARG1] = p_colorArg1;
	ss[D3DTSS_COLORARG2] = p_colorArg2;
	ss[D3DTSS_ALPHAOP] = p_alphaOp;
	ss[D3DTSS_ALPHAARG1] = p_alphaArg1;
	ss[D3DTSS_ALPHAARG2] = p_alphaArg2;
}

static void TestFramePacing()
{
	HostGlFrameCap cap;
	HostGlFramePacer pacer;
	HostGlParseFrameCap(NULL, &cap);
	CHECK(cap.m_mode == e_hostGlFrameCapVSync);
	HostGlParseFrameCap("vsync", &cap);
	CHECK(cap.m_mode == e_hostGlFrameCapVSync);
	HostGlParseFrameCap("rubbish", &cap);
	CHECK(cap.m_mode == e_hostGlFrameCapVSync);
	HostGlParseFrameCap(" Off", &cap);
	CHECK(cap.m_mode == e_hostGlFrameCapOff);
	HostGlParseFrameCap("0", &cap);
	CHECK(cap.m_mode == e_hostGlFrameCapOff);
	HostGlParseFrameCap("144", &cap);
	CHECK(cap.m_mode == e_hostGlFrameCapRate && cap.m_rate == 144);

	// Swap intervals: windowed as the setting, fullscreen as the game's VSync.
	HostGlParseFrameCap(NULL, &cap);
	CHECK(HostGlSwapInterval(&cap, TRUE, FALSE) == 1);
	CHECK(HostGlSwapInterval(&cap, FALSE, FALSE) == 0 && HostGlSwapInterval(&cap, FALSE, TRUE) == 1);
	HostGlParseFrameCap("off", &cap);
	CHECK(HostGlSwapInterval(&cap, TRUE, FALSE) == 0 && HostGlSwapInterval(&cap, FALSE, TRUE) == 1);
	HostGlParseFrameCap("100", &cap);
	CHECK(HostGlSwapInterval(&cap, TRUE, FALSE) == 0);

	// Limiter rates.
	HostGlParseFrameCap(NULL, &cap);
	CHECK(HostGlFrameLimitMillirate(&cap, 144, FALSE) == 144000); // no vsync: at the refresh rate
	CHECK(HostGlFrameLimitMillirate(&cap, 60, TRUE) == 63000);    // vsync: a guard 5% above
	CHECK(HostGlFrameLimitMillirate(&cap, 0, FALSE) == 60000);    // unknown refresh: 60
	HostGlParseFrameCap("off", &cap);
	CHECK(HostGlFrameLimitMillirate(&cap, 60, FALSE) == 0);
	HostGlParseFrameCap("100", &cap);
	CHECK(HostGlFrameLimitMillirate(&cap, 60, TRUE) == 100000);

	// The pacer: 100 frames a second on a 1 MHz counter = 10000 ticks.
	HostGlFramePacerStart(&pacer, 1000000, 100000);
	CHECK(pacer.m_period == 10000);
	CHECK(HostGlFramePacerWait(&pacer, 5000) == 0);      // first frame: shown, cadence from it
	CHECK(HostGlFramePacerWait(&pacer, 5100) == 9900);   // early: waits for 15000
	CHECK(HostGlFramePacerWait(&pacer, 15000) == 10000); // shown at 15000, the next at once: waits for 25000
	CHECK(HostGlFramePacerWait(&pacer, 37000) == 0);     // 2000 late for 35000: no wait, cadence kept
	CHECK(pacer.m_next == 45000);
	CHECK(HostGlFramePacerWait(&pacer, 80000) == 0); // a long stall: restart, no burst
	CHECK(pacer.m_next == 90000);
	CHECK(HostGlFramePacerWait(&pacer, 80001) == 9999);
	HostGlFramePacerStart(&pacer, 1000000, 0);
	CHECK(pacer.m_period == 0 && HostGlFramePacerWait(&pacer, 1) == 0 && HostGlFramePacerWait(&pacer, 2) == 0);
}

static void TestPrograms()
{
	Device device;
	HostGlProgramKey key;
	HostGlProgramKey other;
	LegoU8 attributes[HOST_GL_MAX_ATTRIBUTES];

	// The common case (~99% of the traced draws): lit model, one 2D texture,
	// MODULATE(TEXTURE, DIFFUSE) colour and alpha.
	ResetDevice(&device);
	device.m_state.m_fvf = 0x112;
	device.m_state.m_textureKinds[0] = e_hostGlTexture2D;
	device.m_state.m_lightTypes[0] = D3DLIGHT_DIRECTIONAL;
	SetStage(&device, 0, D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_DIFFUSE, D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_DIFFUSE);
	Generate(&device, &key);
	CHECK(key.m_stageCount == 1 && key.m_lighting && key.m_normal && !key.m_diffuse);
	CHECK(key.m_diffuseSource == e_hostGlSourceMaterial); // COLOR1 without vertex colours
	CHECK(strstr(g_fragment, "texture2D(u_texture0, v_texcoord0.xy)") != NULL);
	CHECK(strstr(g_fragment, "(t0).rgb * (v_diffuse).rgb") != NULL);
	CHECK(strstr(g_fragment, "(t0).a * (v_diffuse).a") != NULL);
	CHECK(strstr(g_vertex, "u_light[4]") != NULL);
	CHECK(strstr(g_vertex, "vec4(a_texcoord0.xy, 1.0, 0.0)") != NULL);
	CHECK(strstr(g_vertex, "position.z = 2.0 * (u_depthRange.x") != NULL);
	CHECK(HostGlProgramAttributes(&key, attributes) == 3);
	CHECK(
		attributes[0] == e_hostGlAttributePosition && attributes[1] == e_hostGlAttributeNormal &&
		attributes[2] == e_hostGlAttributeTexture0
	);

	// A state the program does not depend on leaves the key alone.
	device.m_renderStates[D3DRS_ALPHABLENDENABLE] = TRUE;
	device.m_renderStates[D3DRS_ZFUNC] = D3DCMP_ALWAYS;
	HostGlBuildProgramKey(&device.m_state, &other);
	CHECK(HostGlProgramKeysEqual(&key, &other) && HostGlHashProgramKey(&key) == HostGlHashProgramKey(&other));
	// One it depends on changes it.
	device.m_renderStates[D3DRS_ALPHATESTENABLE] = TRUE;
	device.m_renderStates[D3DRS_ALPHAFUNC] = D3DCMP_GREATER;
	Generate(&device, &other);
	CHECK(!HostGlProgramKeysEqual(&key, &other));
	CHECK(strstr(g_fragment, "if (!(alpha > u_alphaReference))") != NULL);
	CHECK(strstr(g_fragment, "floor(color.a * 255.0 + 0.5)") != NULL);

	// 2D: XYZRHW with diffuse and specular (0x1c4), unlit.
	ResetDevice(&device);
	device.m_state.m_fvf = 0x1c4;
	device.m_state.m_textureKinds[0] = e_hostGlTexture2D;
	SetStage(&device, 0, D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_DIFFUSE, D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_DIFFUSE);
	Generate(&device, &key);
	CHECK(key.m_pretransformed && !key.m_lighting);
	CHECK(strstr(g_vertex, "+ 0.5) / u_viewport.z") != NULL);
	CHECK(strstr(g_vertex, "a_diffuse.bgra") != NULL);
	CHECK(strstr(g_vertex, "u_worldView") == NULL);
	device.m_state.m_bigEndian = TRUE;
	Generate(&device, &key);
	CHECK(strstr(g_vertex, "a_diffuse.gbar") != NULL);
	device.m_state.m_bigEndian = FALSE;
	device.m_state.m_renderTarget = TRUE;
	Generate(&device, &key);
	CHECK(strstr(g_vertex, "position.y = -position.y") != NULL);

	// Shiny paint: stage 0 MODULATE colour / SELECTARG2 alpha, stage 1
	// BLENDCURRENTALPHA(TEXTURE, CURRENT) with a cube texture, reflection
	// vector, COUNT3; alpha SELECTARG2(.., TFACTOR).
	ResetDevice(&device);
	device.m_state.m_fvf = 0x152;
	device.m_state.m_textureKinds[0] = e_hostGlTexture2D;
	device.m_state.m_textureKinds[1] = e_hostGlTextureCube;
	device.m_state.m_lightTypes[0] = D3DLIGHT_DIRECTIONAL;
	device.m_state.m_lightTypes[1] = D3DLIGHT_POINT;
	device.m_state.m_lightTypes[2] = D3DLIGHT_SPOT;
	SetStage(
		&device,
		0,
		D3DTOP_MODULATE,
		D3DTA_TEXTURE,
		D3DTA_DIFFUSE,
		D3DTOP_SELECTARG2,
		D3DTA_TEXTURE,
		D3DTA_DIFFUSE
	);
	SetStage(
		&device,
		1,
		D3DTOP_BLENDCURRENTALPHA,
		D3DTA_TEXTURE,
		D3DTA_CURRENT,
		D3DTOP_SELECTARG2,
		D3DTA_TEXTURE,
		D3DTA_TFACTOR
	);
	device.m_stageStates[1][D3DTSS_TEXCOORDINDEX] = D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR | 1;
	device.m_stageStates[1][D3DTSS_TEXTURETRANSFORMFLAGS] = D3DTTFF_COUNT3;
	device.m_renderStates[D3DRS_SPECULARENABLE] = TRUE;
	Generate(&device, &key);
	CHECK(key.m_stageCount == 2 && key.m_diffuseSource == e_hostGlSourceDiffuse);
	CHECK(key.m_stages[1].m_coordinateSource == e_hostGlCoordinatesReflection && key.m_stages[1].m_transformCount == 3);
	CHECK(strstr(g_fragment, "textureCube(u_texture1, v_texcoord1.xyz)") != NULL);
	CHECK(strstr(g_fragment, "mix((current).rgb, (t1).rgb, current.a)") != NULL);
	CHECK(strstr(g_fragment, "s1.a = clamp((u_textureFactor).a") != NULL);
	CHECK(strstr(g_vertex, "reflect(normalize(eye.xyz), normalize(normal))") != NULL);
	CHECK(strstr(g_vertex, "u_textureMatrix1 * coordinates1") != NULL);
	CHECK(strstr(g_vertex, "(spot)") != NULL && strstr(g_vertex, "(point)") != NULL);
	CHECK(strstr(g_vertex, "pow(highlight") != NULL);
	CHECK(strstr(g_fragment, "color.rgb + v_specular.rgb") != NULL);

	// Stencil volumes: XYZ only, no texture.
	ResetDevice(&device);
	device.m_state.m_fvf = 0x002;
	device.m_renderStates[D3DRS_LIGHTING] = FALSE;
	Generate(&device, &key);
	CHECK(key.m_stageCount == 1 && key.m_stages[0].m_texture == e_hostGlTextureNone);
	CHECK(strstr(g_fragment, "vec4 t0 = vec4(1.0)") != NULL);

	// The whole operation set and argument modifiers produce programs.
	{
		DWORD operation;
		for (operation = D3DTOP_SELECTARG1; operation <= D3DTOP_LERP; ++operation) {
			ResetDevice(&device);
			device.m_state.m_fvf = 0x252; // XYZ NORMAL DIFFUSE TEX2
			device.m_state.m_textureKinds[0] = e_hostGlTexture2D;
			device.m_state.m_textureKinds[1] = e_hostGlTexture2D;
			SetStage(
				&device,
				0,
				D3DTOP_MODULATE,
				D3DTA_TEXTURE,
				D3DTA_DIFFUSE,
				D3DTOP_MODULATE,
				D3DTA_TEXTURE,
				D3DTA_DIFFUSE
			);
			SetStage(
				&device,
				1,
				operation,
				D3DTA_TEXTURE | D3DTA_COMPLEMENT,
				D3DTA_CURRENT | D3DTA_ALPHAREPLICATE,
				operation,
				D3DTA_TEXTURE,
				D3DTA_TFACTOR
			);
			device.m_stageStates[1][D3DTSS_COLORARG0] = D3DTA_SPECULAR;
			device.m_stageStates[1][D3DTSS_RESULTARG] = operation == D3DTOP_LERP ? D3DTA_TEMP : D3DTA_CURRENT;
			Generate(&device, &key);
			CHECK(key.m_stageCount == 2);
		}
	}
	// Fog.
	ResetDevice(&device);
	device.m_state.m_fvf = 0x112;
	device.m_renderStates[D3DRS_FOGENABLE] = TRUE;
	device.m_renderStates[D3DRS_FOGTABLEMODE] = D3DFOG_LINEAR;
	Generate(&device, &key);
	CHECK(key.m_fogMode == D3DFOG_LINEAR && strstr(g_fragment, "mix(u_fogColor.rgb, color.rgb, fog)") != NULL);
	CHECK(strstr(g_vertex, "v_fogDepth = eye.z") != NULL);
	// A buffer too small is reported.
	CHECK(HostGlWriteVertexShader(&key, g_vertex, 16) == 0);
}

// ---------------------------------------------------------------------------
// Cases from a file.

static int RunCases(const char* p_path, const char* p_folder)
{
	FILE* file = fopen(p_path, "r");
	static char line[8192];
	static LegoU32 s_seen[65536];
	LegoU32 seen = 0;
	int cases = 0;
	int errors = 0;
	if (file == NULL) {
		printf("cannot open %s\n", p_path);
		return 1;
	}
	while (fgets(line, sizeof(line), file) != NULL) {
		Device device;
		HostGlProgramKey key;
		char name[256] = "?";
		char* token;
		LegoU32 hash;
		LegoU32 vertexLength;
		LegoU32 fragmentLength;
		LegoU32 i;
		LegoBool32 known = FALSE;
		if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') {
			continue;
		}
		ResetDevice(&device);
		for (token = strtok(line, " \t\r\n"); token != NULL; token = strtok(NULL, " \t\r\n")) {
			unsigned long a;
			unsigned long b;
			unsigned long c;
			if (strncmp(token, "name=", 5) == 0) {
				strncpy(name, token + 5, sizeof(name) - 1);
			}
			else if (sscanf(token, "fvf=%lx", &a) == 1) {
				device.m_state.m_fvf = a;
			}
			else if (sscanf(token, "rs=%lx:%lx", &a, &b) == 2 && a < 256) {
				device.m_renderStates[a] = b;
			}
			else if (sscanf(token, "ts=%lx:%lx:%lx", &a, &b, &c) == 3 && a < HOST_GL_STAGES && b < 32) {
				device.m_stageStates[a][b] = c;
			}
			else if (sscanf(token, "tex=%lx:%lx", &a, &b) == 2 && a < HOST_GL_STAGES) {
				device.m_state.m_textureKinds[a] = (LegoU8) b;
			}
			else if (sscanf(token, "light=%lx:%lx", &a, &b) == 2 && a < HOST_GL_LIGHTS) {
				device.m_state.m_lightTypes[a] = (LegoU8) b;
			}
			else if (sscanf(token, "rt=%lx", &a) == 1) {
				device.m_state.m_renderTarget = a != 0;
			}
			else if (sscanf(token, "be=%lx", &a) == 1) {
				device.m_state.m_bigEndian = a != 0;
			}
			else {
				printf("bad token %s\n", token);
				++errors;
			}
		}
		HostGlBuildProgramKey(&device.m_state, &key);
		hash = HostGlHashProgramKey(&key);
		vertexLength = HostGlWriteVertexShader(&key, g_vertex, sizeof(g_vertex));
		fragmentLength = HostGlWriteFragmentShader(&key, g_fragment, sizeof(g_fragment));
		if (vertexLength == 0 || fragmentLength == 0) {
			++errors;
		}
		printf(
			"case %s %08lx %lu %lu\n",
			name,
			(unsigned long) hash,
			(unsigned long) vertexLength,
			(unsigned long) fragmentLength
		);
		++cases;
		for (i = 0; i < seen; ++i) {
			if (s_seen[i] == hash) {
				known = TRUE;
			}
		}
		if (!known && seen < sizeof(s_seen) / sizeof(s_seen[0])) {
			s_seen[seen++] = hash;
			if (p_folder != NULL) {
				char path[1024];
				FILE* out;
				sprintf(path, "%s/%08lx.vert", p_folder, (unsigned long) hash);
				out = fopen(path, "w");
				if (out != NULL) {
					fputs(g_vertex, out);
					fclose(out);
				}
				sprintf(path, "%s/%08lx.frag", p_folder, (unsigned long) hash);
				out = fopen(path, "w");
				if (out != NULL) {
					fputs(g_fragment, out);
					fclose(out);
				}
			}
		}
	}
	fclose(file);
	printf("cases %d programs %lu errors %d\n", cases, (unsigned long) seen, errors);
	return errors;
}

int main(int p_argc, char** p_argv)
{
	if (p_argc >= 3 && strcmp(p_argv[1], "cases") == 0) {
		return RunCases(p_argv[2], p_argc >= 4 ? p_argv[3] : NULL);
	}
	TestTables();
	TestMatrices();
	TestLights();
	TestPretransformed();
	TestVertexFormats();
	TestTextureFormats();
	TestReadback();
	TestCaps();
	TestFramePacing();
	TestPrograms();
	printf("checks %d failures %d\n", g_checks, g_failures);
	return g_failures;
}
