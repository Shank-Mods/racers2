#ifndef LR2_HOSTRENDERGLPROGRAM_H
#define LR2_HOSTRENDERGLPROGRAM_H

// Private to the OpenGL render backend (hostrendergl.cpp): its pure logic,
// with no OpenGL or SDL calls, so that tests can check it without a GL
// context (tests/render/glprogram_test.cpp; docs/renderer-port.md 3.4):
//
//   - the program key: which generated program draws the current
//     fixed-function state (vertex format, lighting, texture stages, alpha
//     test, fog), and the GLSL text of that program;
//   - the state tables: Direct3D 8 comparison, blend, stencil, cull,
//     address, filter and primitive values to OpenGL's;
//   - vertex formats (FVF) to attribute layouts;
//   - texture formats to GL formats, and the texel conversions;
//   - the caps and format answers the game steers by;
//   - matrices, lights and viewports in the forms the programs take.
//
// The GLSL is the common subset of GLSL 1.10 (OpenGL 2.1) and GLSL ES 1.00
// (OpenGL ES 2.0): no #version line, precision only under GL_ES.

#include "hostgl.h"
#include "platform/host/hostconfig.h"
#include "platform/host/hostrendertypes.h"
#include "types.h"

#define HOST_GL_STAGES 8 // Direct3D 8's stages (the caps report 4)
#define HOST_GL_LIGHTS 8 // device light slots

// What is bound to a stage.
enum HostGlTextureKind {
	e_hostGlTextureNone = 0,
	e_hostGlTexture2D = 1,
	e_hostGlTextureCube = 2
};

// Where a stage's texture coordinates come from (D3DTSS_TEXCOORDINDEX >> 16).
enum HostGlCoordinateSource {
	e_hostGlCoordinatesPassThrough = 0,
	e_hostGlCoordinatesNormal = 1,    // D3DTSS_TCI_CAMERASPACENORMAL
	e_hostGlCoordinatesPosition = 2,  // D3DTSS_TCI_CAMERASPACEPOSITION
	e_hostGlCoordinatesReflection = 3 // D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR
};

// Material colour sources after the vertex format is taken into account
// (D3DMCS_COLOR1 without a diffuse colour in the vertex is the material).
enum HostGlColorSource {
	e_hostGlSourceMaterial = 0,
	e_hostGlSourceDiffuse = 1,
	e_hostGlSourceSpecular = 2
};

// One texture stage of the key. Every byte is defined (the key is compared
// and hashed as bytes).
struct HostGlStageKey {
	LegoU8 m_colorOperation;    // D3DTOP_*
	LegoU8 m_colorArguments[3]; // D3DTA_* (with modifiers): ARG0, ARG1, ARG2
	LegoU8 m_alphaOperation;
	LegoU8 m_alphaArguments[3];
	LegoU8 m_resultToTemp;     // D3DTSS_RESULTARG is D3DTA_TEMP
	LegoU8 m_texture;          // HostGlTextureKind
	LegoU8 m_coordinateSet;    // which texture coordinate set (pass-through)
	LegoU8 m_coordinateSource; // HostGlCoordinateSource
	LegoU8 m_setSize;          // components of that set in the vertex (1-4; 0 none)
	LegoU8 m_transformCount;   // D3DTTFF_COUNT1..4, 0 = no texture transform
	LegoU8 m_projected;        // D3DTTFF_PROJECTED
	LegoU8 m_unused;
};

// Everything a generated program depends on. Built by HostGlBuildProgramKey;
// equal keys mean the same program.
struct HostGlProgramKey {
	// Vertex format.
	LegoU8 m_pretransformed; // D3DFVF_XYZRHW
	LegoU8 m_normal;
	LegoU8 m_diffuse;
	LegoU8 m_specular;
	LegoU8 m_textureSets;
	LegoU8 m_bigEndianColors; // D3DCOLOR in memory is A, R, G, B (else B, G, R, A)
	// Lighting (vertex program).
	LegoU8 m_lighting;
	LegoU8 m_lightTypes[HOST_GL_LIGHTS]; // D3DLIGHTTYPE of each enabled slot, 0 = off
	LegoU8 m_diffuseSource;              // HostGlColorSource
	LegoU8 m_ambientSource;
	LegoU8 m_specularSource;
	LegoU8 m_emissiveSource;
	LegoU8 m_specularEnable;
	LegoU8 m_localViewer;
	LegoU8 m_normalizeNormals;
	// Fragment program.
	LegoU8 m_stageCount;    // stages before the first D3DTOP_DISABLE
	LegoU8 m_alphaFunction; // D3DCMP_* when alpha testing, 0 = off
	LegoU8 m_fogMode;       // D3DFOG_* (table mode, else vertex mode), 0 = off
	LegoU8 m_flipY;         // drawing into a texture (frame buffer object)
	LegoU8 m_unused[2];
	HostGlStageKey m_stages[HOST_GL_STAGES];
};

// The device state a key is built from (the GL device keeps Direct3D's own
// numbers).
struct HostGlFixedFunctionState {
	const DWORD* m_renderStates;           // [256], indexed by D3DRENDERSTATETYPE
	const DWORD (*m_stageStates)[32];      // [8][32], indexed by stage, D3DTEXTURESTAGESTATETYPE
	LegoU8 m_textureKinds[HOST_GL_STAGES]; // HostGlTextureKind per stage
	LegoU8 m_lightTypes[HOST_GL_LIGHTS];   // D3DLIGHTTYPE of each enabled slot, 0 = off
	DWORD m_fvf;
	LegoBool32 m_renderTarget; // drawing into a texture
	LegoBool32 m_bigEndian;    // host byte order
};

// Direct3D 8's initial render and texture-stage states (what a new device
// starts with, before the game sets its own).
void HostGlDefaultStates(DWORD* p_renderStates, DWORD (*p_stageStates)[32]);

void HostGlBuildProgramKey(const HostGlFixedFunctionState* p_state, HostGlProgramKey* p_key);
LegoU32 HostGlHashProgramKey(const HostGlProgramKey* p_key);
LegoBool32 HostGlProgramKeysEqual(const HostGlProgramKey* p_a, const HostGlProgramKey* p_b);

// The program's GLSL. Each returns the length written (without the final
// NUL), or 0 when p_size is too small.
LegoU32 HostGlWriteVertexShader(const HostGlProgramKey* p_key, char* p_buffer, LegoU32 p_size);
LegoU32 HostGlWriteFragmentShader(const HostGlProgramKey* p_key, char* p_buffer, LegoU32 p_size);

// The vertex attributes the program reads, in the order the backend binds
// them to slots 0, 1, ... (at most 4 + the texture sets; GLES 2 guarantees
// 8 slots, the game uses at most 6). Returns their number.
#define HOST_GL_MAX_ATTRIBUTES 12
enum HostGlAttribute {
	e_hostGlAttributePosition,
	e_hostGlAttributeNormal,
	e_hostGlAttributeDiffuse,
	e_hostGlAttributeSpecular,
	e_hostGlAttributeTexture0 // + set
};
LegoU32 HostGlProgramAttributes(const HostGlProgramKey* p_key, LegoU8* p_attributes);
const char* HostGlAttributeName(LegoU32 p_attribute);

// Uniform names (each program declares only what it uses; a location of -1
// is skipped).
#define HOST_GL_U_WORLD_VIEW "u_worldView"
#define HOST_GL_U_PROJECTION "u_projection"
#define HOST_GL_U_NORMAL_MATRIX "u_normalMatrix"
#define HOST_GL_U_VIEWPORT "u_viewport"            // x, y, width, height (pixels)
#define HOST_GL_U_DEPTH_RANGE "u_depthRange"       // MinZ, MaxZ - MinZ
#define HOST_GL_U_TEXTURE_MATRIX "u_textureMatrix" // + stage digit
#define HOST_GL_U_TEXTURE "u_texture"              // + stage digit
#define HOST_GL_U_TEXTURE_FACTOR "u_textureFactor"
#define HOST_GL_U_AMBIENT "u_ambient"
#define HOST_GL_U_MATERIAL "u_material" // [5]: diffuse, ambient, specular, emissive, (power, 0, 0, 0)
#define HOST_GL_U_LIGHT "u_light"       // [8 * 7]: see HostGlLightUniforms
#define HOST_GL_U_FOG "u_fog"           // start, end, density, 0
#define HOST_GL_U_FOG_COLOR "u_fogColor"
#define HOST_GL_U_ALPHA_REFERENCE "u_alphaReference" // 0..255

// ---------------------------------------------------------------------------
// Uniform values.

// Row-vector product (Direct3D's order): p_left then p_right.
void HostGlMultiply(D3DMATRIX* p_result, const D3DMATRIX* p_left, const D3DMATRIX* p_right);
// The normal matrix for GLSL (column-major mat3): the inverse transpose of
// the world-view matrix's upper 3 x 3, as Direct3D transforms normals.
void HostGlNormalMatrix(const D3DMATRIX* p_worldView, GLfloat* p_matrix);
void HostGlColorValue(D3DCOLOR p_color, GLfloat* p_rgba); // numeric 0xAARRGGBB

// One light's seven vec4s in view space: diffuse, specular, ambient,
// position, direction (normalised, from the light), attenuation (a0, a1,
// a2, range), spot (cos(theta / 2), cos(phi / 2), falloff, 0).
#define HOST_GL_LIGHT_VECTORS 7
void HostGlLightUniforms(const D3DLIGHT8* p_light, const D3DMATRIX* p_view, GLfloat* p_vectors);
void HostGlMaterialUniforms(const D3DMATERIAL8* p_material, GLfloat* p_vectors);

// D3DTS_TEXTUREn as given; the program pads the coordinates as Direct3D
// does: (u, v) is (u, v, 1, 0) and (u, v, w) is (u, v, w, 1) before the
// transform; generated coordinates are (x, y, z, 1).

// Where a pre-transformed (XYZRHW) vertex lands in clip space: the same
// formula as the programs (Direct3D 8 pixel centres are on integers).
void HostGlPretransformedToClip(
	const GLfloat* p_vertex,
	const D3DVIEWPORT8* p_viewport,
	LegoBool32 p_flipY,
	GLfloat* p_clip
);
// A transformed position's depth from Direct3D's clip space (0 <= z <= w)
// to GL's (-w <= z <= w), with the viewport's MinZ / MaxZ.
GLfloat HostGlClipDepth(GLfloat p_z, GLfloat p_w, GLfloat p_minZ, GLfloat p_maxZ);

// The GL viewport's y (measured from the bottom) for Direct3D's (from the
// top) of a target p_targetHeight high. Render targets (frame buffer
// objects) are drawn upside down (p_flipY) and keep Direct3D's y.
GLint HostGlViewportY(DWORD p_y, DWORD p_height, DWORD p_targetHeight, LegoBool32 p_flipY);

// ---------------------------------------------------------------------------
// State tables.

GLenum HostGlCompareFunction(DWORD p_function); // D3DCMP_*
GLenum HostGlBlendFactor(DWORD p_blend); // D3DBLEND_*; 0 for BOTHSRCALPHA / BOTHINVSRCALPHA (see HostGlBlendFactors)
// Both factors, with Direct3D's two combined modes (BOTHSRCALPHA: source
// SRCALPHA and destination INVSRCALPHA; BOTHINVSRCALPHA the reverse).
void HostGlBlendFactors(DWORD p_source, DWORD p_destination, GLenum* p_glSource, GLenum* p_glDestination);
GLenum HostGlBlendEquation(DWORD p_operation);    // D3DBLENDOP_*
GLenum HostGlStencilOperation(DWORD p_operation); // D3DSTENCILOP_*: INCR/DECR wrap, INCRSAT/DECRSAT clamp
// The front face for a cull mode: 0 = no culling, else GL_CW or GL_CCW with
// glCullFace(GL_BACK). Direct3D's CULL_CCW removes what appears
// counter-clockwise on screen; drawing into a texture (y flipped) turns the
// rule round.
GLenum HostGlFrontFace(DWORD p_cullMode, LegoBool32 p_flipY);
GLenum HostGlTextureWrap(DWORD p_address); // D3DTADDRESS_*
// Filters: D3DTEXF_* (NONE, POINT, LINEAR; ANISOTROPIC as LINEAR).
GLenum HostGlMinFilter(DWORD p_minFilter, DWORD p_mipFilter, LegoBool32 p_mipmapped);
GLenum HostGlMagFilter(DWORD p_magFilter);
// D3DPRIMITIVETYPE and primitive count to GL's mode and vertex count.
LegoBool32 HostGlPrimitive(DWORD p_type, UINT p_primitives, GLenum* p_mode, GLsizei* p_count);
// D3DRS_ZBIAS (0-16, larger is nearer) to glPolygonOffset units.
GLfloat HostGlDepthBiasUnits(DWORD p_zBias);

// ---------------------------------------------------------------------------
// Vertex formats.

struct HostGlVertexLayout {
	LegoU32 m_stride;            // the FVF's own size in bytes
	LegoU8 m_positionComponents; // 3 (XYZ, blend weights skipped) or 4 (XYZRHW)
	LegoU8 m_textureSets;
	LegoU8 m_setSizes[8]; // components per texture set
	LegoS32 m_normal;     // byte offsets, -1 when absent
	LegoS32 m_diffuse;
	LegoS32 m_specular;
	LegoS32 m_sets[8];
};
LegoBool32 HostGlDescribeVertexFormat(DWORD p_fvf, HostGlVertexLayout* p_layout);

// ---------------------------------------------------------------------------
// Textures.

// What the GL context offers (filled by the backend from GL_EXTENSIONS and
// the version; tests choose).
struct HostGlFeatures {
	LegoBool32 m_gles;               // OpenGL ES 2.0
	LegoBool32 m_bgra;               // GL_BGRA uploads (desktop; ES: EXT_texture_format_BGRA8888)
	LegoBool32 m_s3tc;               // EXT_texture_compression_s3tc
	LegoBool32 m_packedDepthStencil; // 24-bit depth + 8-bit stencil buffers (ES: OES_packed_depth_stencil)
	LegoBool32 m_mirroredRepeat;     // GL 1.4 / ES 2: always
	LegoU32 m_maxTextureSize;
	LegoU32 m_textureUnits; // fragment texture units
	LegoBool32 m_bigEndian;
};

enum HostGlTexelConversion {
	e_hostGlTexelsAsTheyAre,   // upload the locked bytes
	e_hostGlTexelsArgb8ToRgba, // 0xAARRGGBB numbers to R, G, B, A bytes
	e_hostGlTexelsXrgb8ToRgba, // the same with alpha 0xff
	e_hostGlTexelsArgb1555ToRgba5551,
	e_hostGlTexelsXrgb1555ToRgba5551,
	e_hostGlTexelsArgb4444ToRgba4444,
	e_hostGlTexelsXrgb4444ToRgba4444
};

struct HostGlTextureFormat {
	LegoU32 m_bytesPerPixel; // of the Direct3D surface (DXT: 0, see m_blockBytes)
	LegoU32 m_blockBytes;    // DXT: bytes per 4 x 4 block
	GLenum m_internalFormat;
	GLenum m_format; // glTexImage2D format (0 for compressed)
	GLenum m_type;
	LegoU32 m_conversion;          // HostGlTexelConversion
	LegoU32 m_uploadBytesPerPixel; // after conversion
};
// FALSE when the format is not offered (the game then picks another).
LegoBool32 HostGlDescribeTextureFormat(
	D3DFORMAT p_format,
	const HostGlFeatures* p_features,
	HostGlTextureFormat* p_info
);
// Surface bytes (rows p_pitch apart) to upload bytes (tightly packed).
void HostGlConvertTexels(
	const HostGlTextureFormat* p_info,
	const BYTE* p_source,
	LegoU32 p_pitch,
	LegoU32 p_width,
	LegoU32 p_height,
	BYTE* p_destination
);
// Bytes of a level of p_width x p_height in p_format (DXT in whole blocks).
LegoU32 HostGlSurfaceBytes(D3DFORMAT p_format, LegoU32 p_width, LegoU32 p_height, LegoU32* p_pitch);
// glReadPixels output (R, G, B, A bytes, rows bottom-up) into a Direct3D
// surface of p_format (A8R8G8B8, X8R8G8B8, R5G6B5, X1R5G5B5), top-down.
LegoBool32 HostGlConvertReadback(
	const BYTE* p_rgba,
	LegoU32 p_width,
	LegoU32 p_height,
	D3DFORMAT p_format,
	BYTE* p_destination,
	LegoU32 p_pitch
);

// D3DXLoadSurfaceFromSurface for the uncompressed formats (A8R8G8B8,
// X8R8G8B8, R5G6B5, X1R5G5B5, A1R5G5B5, A4R4G4B4, X4R4G4B4): converts the
// whole source into the destination's format, point-sampled when the sizes
// differ. FALSE for other formats (DXT is not reported, so not asked for).
LegoBool32 HostGlConvertSurface(
	D3DFORMAT p_sourceFormat,
	const BYTE* p_source,
	LegoU32 p_sourcePitch,
	LegoU32 p_sourceWidth,
	LegoU32 p_sourceHeight,
	D3DFORMAT p_destinationFormat,
	BYTE* p_destination,
	LegoU32 p_destinationPitch,
	LegoU32 p_destinationWidth,
	LegoU32 p_destinationHeight
);

// ---------------------------------------------------------------------------
// Caps and format answers.

void HostGlFillCaps(const HostGlFeatures* p_features, D3DCAPS8* p_caps);
// CheckDeviceFormat: D3D_OK or D3DERR_NOTAVAILABLE.
HRESULT HostGlCheckFormat(const HostGlFeatures* p_features, DWORD p_usage, D3DRESOURCETYPE p_type, D3DFORMAT p_format);

// ---------------------------------------------------------------------------
// Frame pacing (docs/renderer-port.md 3.11). Direct3D 8 never waits in a
// window, so the game draws as fast as it can there (menus at thousands of
// frames per second; the logic itself stays at 30 steps a second). The
// port waits for vsync instead, with a sleeping limiter behind it.
//
// The settings key FrameCap (in the user group, next to Language):
//   vsync   (also when missing, empty or not understood) wait for vsync in a
//           window too; in fullscreen the game's own VSync option decides,
//           as in retail. A sleeping limiter at the display's refresh rate
//           stands behind it for when the swap does not wait (no vsync from
//           the driver, the option off, a hidden window).
//   off     never wait (Direct3D 8's windowed behaviour).
//   <n>     no vsync in a window; the sleeping limiter at n frames a second.
//           0 is the same as off.

enum HostGlFrameCapMode {
	e_hostGlFrameCapVSync = 0,
	e_hostGlFrameCapOff = 1,
	e_hostGlFrameCapRate = 2
};

struct HostGlFrameCap {
	LegoS32 m_mode; // HostGlFrameCapMode
	LegoU32 m_rate; // e_hostGlFrameCapRate: frames per second
};

// The setting's text (NULL: missing) to a cap.
void HostGlParseFrameCap(const LegoChar* p_text, HostGlFrameCap* p_cap);

// The swap interval a cap asks for: 1 to wait for vsync, else 0.
// p_fullscreenVSync is the game's choice (FullScreen_PresentationInterval
// is D3DPRESENT_INTERVAL_ONE).
LegoS32 HostGlSwapInterval(const HostGlFrameCap* p_cap, LegoBool32 p_windowed, LegoBool32 p_fullscreenVSync);

// The limiter's rate in thousandths of a frame a second (0: no limiter).
// p_refreshRate is the display's (0: unknown, taken as 60);
// p_vsyncInEffect is TRUE when the swap interval 1 was set successfully:
// the limiter then sits 5% above the refresh rate, as a guard only, so
// that it never delays a frame the vsync wait already paced.
LegoU32 HostGlFrameLimitMillirate(const HostGlFrameCap* p_cap, LegoS32 p_refreshRate, LegoBool32 p_vsyncInEffect);

// The sleeping limiter, in the ticks of a counter of p_frequency ticks a
// second (SDL_GetPerformanceCounter).
struct HostGlFramePacer {
	HostU64 m_period; // ticks per frame; 0: no limit
	HostU64 m_next;   // when the next frame may be shown; 0: not started
};

void HostGlFramePacerStart(HostGlFramePacer* p_pacer, HostU64 p_frequency, LegoU32 p_millirate);
// Called once per presented frame, at p_now: the ticks to wait before
// showing it (0: show it now). Frames keep an even cadence; after a frame
// later than one period the cadence restarts from it (no burst to catch
// up).
HostU64 HostGlFramePacerWait(HostGlFramePacer* p_pacer, HostU64 p_now);

#endif // LR2_HOSTRENDERGLPROGRAM_H
