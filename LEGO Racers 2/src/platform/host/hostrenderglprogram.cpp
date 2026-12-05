// Host layer, OpenGL render backend: the pure logic (generated programs,
// state tables, formats, caps). No OpenGL or SDL calls: hostrendergl.cpp
// makes those. See hostrenderglprogram.h and docs/renderer-port.md 3.
#include "portable.h"

#if LR2_PLATFORM_LAYER

#include "platform/host/hostconfig.h"

#if !LR2_HOST_RENDER_D3D8

#include "hostrenderglprogram.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// ---------------------------------------------------------------------------
// Program keys.

static DWORD HostGlFloatBits(float p_value)
{
	DWORD bits;
	memcpy(&bits, &p_value, sizeof(bits));
	return bits;
}

void HostGlDefaultStates(DWORD* p_renderStates, DWORD (*p_stageStates)[32])
{
	DWORD* rs = p_renderStates;
	DWORD stage;
	memset(rs, 0, 256 * sizeof(DWORD));
	memset(p_stageStates, 0, HOST_GL_STAGES * 32 * sizeof(DWORD));
	rs[D3DRS_ZENABLE] = D3DZB_TRUE; // (with an automatic depth buffer)
	rs[D3DRS_FILLMODE] = D3DFILL_SOLID;
	rs[D3DRS_SHADEMODE] = D3DSHADE_GOURAUD;
	rs[D3DRS_ZWRITEENABLE] = TRUE;
	rs[D3DRS_LASTPIXEL] = TRUE;
	rs[D3DRS_SRCBLEND] = D3DBLEND_ONE;
	rs[D3DRS_DESTBLEND] = D3DBLEND_ZERO;
	rs[D3DRS_CULLMODE] = D3DCULL_CCW;
	rs[D3DRS_ZFUNC] = D3DCMP_LESSEQUAL;
	rs[D3DRS_ALPHAFUNC] = D3DCMP_ALWAYS;
	rs[D3DRS_FOGEND] = HostGlFloatBits(1.0f);
	rs[D3DRS_FOGDENSITY] = HostGlFloatBits(1.0f);
	rs[D3DRS_STENCILFAIL] = D3DSTENCILOP_KEEP;
	rs[D3DRS_STENCILZFAIL] = D3DSTENCILOP_KEEP;
	rs[D3DRS_STENCILPASS] = D3DSTENCILOP_KEEP;
	rs[D3DRS_STENCILFUNC] = D3DCMP_ALWAYS;
	rs[D3DRS_STENCILMASK] = 0xffffffff;
	rs[D3DRS_STENCILWRITEMASK] = 0xffffffff;
	rs[D3DRS_TEXTUREFACTOR] = 0xffffffff;
	rs[D3DRS_CLIPPING] = TRUE;
	rs[D3DRS_LIGHTING] = TRUE;
	rs[D3DRS_COLORVERTEX] = TRUE;
	rs[D3DRS_LOCALVIEWER] = TRUE;
	rs[D3DRS_DIFFUSEMATERIALSOURCE] = D3DMCS_COLOR1;
	rs[D3DRS_SPECULARMATERIALSOURCE] = D3DMCS_COLOR2;
	rs[D3DRS_AMBIENTMATERIALSOURCE] = D3DMCS_MATERIAL;
	rs[D3DRS_EMISSIVEMATERIALSOURCE] = D3DMCS_MATERIAL;
	rs[D3DRS_MULTISAMPLEANTIALIAS] = TRUE;
	rs[D3DRS_MULTISAMPLEMASK] = 0xffffffff;
	rs[D3DRS_COLORWRITEENABLE] = 0xf;
	rs[D3DRS_BLENDOP] = D3DBLENDOP_ADD;
	rs[D3DRS_POINTSIZE] = HostGlFloatBits(1.0f);
	for (stage = 0; stage < HOST_GL_STAGES; ++stage) {
		DWORD* ss = p_stageStates[stage];
		ss[D3DTSS_COLOROP] = stage == 0 ? D3DTOP_MODULATE : D3DTOP_DISABLE;
		ss[D3DTSS_COLORARG1] = D3DTA_TEXTURE;
		ss[D3DTSS_COLORARG2] = D3DTA_CURRENT;
		ss[D3DTSS_ALPHAOP] = stage == 0 ? D3DTOP_SELECTARG1 : D3DTOP_DISABLE;
		ss[D3DTSS_ALPHAARG1] = D3DTA_TEXTURE;
		ss[D3DTSS_ALPHAARG2] = D3DTA_CURRENT;
		ss[D3DTSS_TEXCOORDINDEX] = stage;
		ss[D3DTSS_ADDRESSU] = D3DTADDRESS_WRAP;
		ss[D3DTSS_ADDRESSV] = D3DTADDRESS_WRAP;
		ss[D3DTSS_ADDRESSW] = D3DTADDRESS_WRAP;
		ss[D3DTSS_MAGFILTER] = D3DTEXF_POINT;
		ss[D3DTSS_MINFILTER] = D3DTEXF_POINT;
		ss[D3DTSS_MIPFILTER] = D3DTEXF_NONE;
		ss[D3DTSS_MAXANISOTROPY] = 1;
		ss[D3DTSS_COLORARG0] = D3DTA_CURRENT;
		ss[D3DTSS_ALPHAARG0] = D3DTA_CURRENT;
		ss[D3DTSS_RESULTARG] = D3DTA_CURRENT;
	}
}

static LegoU8 HostGlColorSourceOf(DWORD p_source, LegoBool32 p_colorVertex, const HostGlProgramKey* p_key)
{
	if (!p_colorVertex) {
		return e_hostGlSourceMaterial;
	}
	if (p_source == D3DMCS_COLOR1 && p_key->m_diffuse) {
		return e_hostGlSourceDiffuse;
	}
	if (p_source == D3DMCS_COLOR2 && p_key->m_specular) {
		return e_hostGlSourceSpecular;
	}
	return e_hostGlSourceMaterial;
}

// Which of a stage's arguments an operation reads (bit 0: ARG0, 1: ARG1,
// 2: ARG2).
static LegoU32 HostGlOperationArguments(DWORD p_operation)
{
	switch (p_operation) {
	case D3DTOP_SELECTARG1:
	case D3DTOP_PREMODULATE:
		return 2;
	case D3DTOP_SELECTARG2:
		return 4;
	case D3DTOP_MULTIPLYADD:
	case D3DTOP_LERP:
		return 7;
	case D3DTOP_BUMPENVMAP:
	case D3DTOP_BUMPENVMAPLUMINANCE:
		return 0;
	default:
		return 6;
	}
}

static LegoBool32 HostGlIsColorOnlyOperation(DWORD p_operation)
{
	return p_operation >= D3DTOP_MODULATEALPHA_ADDCOLOR && p_operation <= D3DTOP_MODULATEINVCOLOR_ADDALPHA;
}

static LegoBool32 HostGlStageReadsTexture(const HostGlStageKey* p_stage)
{
	LegoU32 i;
	if (p_stage->m_colorOperation == D3DTOP_BLENDTEXTUREALPHA ||
		p_stage->m_colorOperation == D3DTOP_BLENDTEXTUREALPHAPM ||
		p_stage->m_alphaOperation == D3DTOP_BLENDTEXTUREALPHA ||
		p_stage->m_alphaOperation == D3DTOP_BLENDTEXTUREALPHAPM) {
		return TRUE;
	}
	for (i = 0; i < 3; ++i) {
		if ((p_stage->m_colorArguments[i] & D3DTA_SELECTMASK) == D3DTA_TEXTURE ||
			(p_stage->m_alphaArguments[i] & D3DTA_SELECTMASK) == D3DTA_TEXTURE) {
			return TRUE;
		}
	}
	return FALSE;
}

void HostGlBuildProgramKey(const HostGlFixedFunctionState* p_state, HostGlProgramKey* p_key)
{
	const DWORD* rs = p_state->m_renderStates;
	HostGlVertexLayout layout;
	LegoU32 stage;
	LegoU32 i;
	memset(p_key, 0, sizeof(*p_key));
	if (!HostGlDescribeVertexFormat(p_state->m_fvf, &layout)) {
		memset(&layout, 0, sizeof(layout));
		layout.m_positionComponents = 3;
	}
	p_key->m_pretransformed = layout.m_positionComponents == 4;
	p_key->m_normal = layout.m_normal >= 0 && !p_key->m_pretransformed;
	p_key->m_diffuse = layout.m_diffuse >= 0;
	p_key->m_specular = layout.m_specular >= 0;
	p_key->m_textureSets = layout.m_textureSets;
	p_key->m_bigEndianColors = p_state->m_bigEndian != 0;
	p_key->m_specularEnable = rs[D3DRS_SPECULARENABLE] != 0;

	// Direct3D lights only untransformed vertices.
	p_key->m_lighting = rs[D3DRS_LIGHTING] != 0 && !p_key->m_pretransformed;
	if (p_key->m_lighting) {
		LegoBool32 colorVertex = rs[D3DRS_COLORVERTEX] != 0;
		for (i = 0; i < HOST_GL_LIGHTS; ++i) {
			LegoU8 type = p_state->m_lightTypes[i];
			p_key->m_lightTypes[i] = type >= D3DLIGHT_POINT && type <= D3DLIGHT_DIRECTIONAL ? type : 0;
		}
		p_key->m_diffuseSource = HostGlColorSourceOf(rs[D3DRS_DIFFUSEMATERIALSOURCE], colorVertex, p_key);
		p_key->m_ambientSource = HostGlColorSourceOf(rs[D3DRS_AMBIENTMATERIALSOURCE], colorVertex, p_key);
		p_key->m_specularSource = HostGlColorSourceOf(rs[D3DRS_SPECULARMATERIALSOURCE], colorVertex, p_key);
		p_key->m_emissiveSource = HostGlColorSourceOf(rs[D3DRS_EMISSIVEMATERIALSOURCE], colorVertex, p_key);
		p_key->m_localViewer = rs[D3DRS_LOCALVIEWER] != 0;
		p_key->m_normalizeNormals = rs[D3DRS_NORMALIZENORMALS] != 0;
	}

	if (rs[D3DRS_ALPHATESTENABLE] != 0) {
		DWORD function = rs[D3DRS_ALPHAFUNC];
		p_key->m_alphaFunction =
			(LegoU8) (function >= D3DCMP_NEVER && function <= D3DCMP_ALWAYS ? function : D3DCMP_ALWAYS);
		if (p_key->m_alphaFunction == D3DCMP_ALWAYS) {
			p_key->m_alphaFunction = 0;
		}
	}
	if (rs[D3DRS_FOGENABLE] != 0) {
		DWORD mode = rs[D3DRS_FOGTABLEMODE] != D3DFOG_NONE ? rs[D3DRS_FOGTABLEMODE] : rs[D3DRS_FOGVERTEXMODE];
		p_key->m_fogMode = (LegoU8) (mode <= D3DFOG_LINEAR ? mode : D3DFOG_NONE);
	}
	p_key->m_flipY = p_state->m_renderTarget != 0;

	for (stage = 0; stage < HOST_GL_STAGES; ++stage) {
		const DWORD* ss = p_state->m_stageStates[stage];
		HostGlStageKey* key = &p_key->m_stages[stage];
		DWORD colorOperation = ss[D3DTSS_COLOROP];
		DWORD alphaOperation = ss[D3DTSS_ALPHAOP];
		LegoU32 used;
		if (colorOperation == D3DTOP_DISABLE || colorOperation == 0 || colorOperation > D3DTOP_LERP) {
			break;
		}
		key->m_colorOperation = (LegoU8) colorOperation;
		used = HostGlOperationArguments(colorOperation);
		key->m_colorArguments[0] = (LegoU8) ((used & 1) != 0 ? ss[D3DTSS_COLORARG0] & 0x3f : 0);
		key->m_colorArguments[1] = (LegoU8) ((used & 2) != 0 ? ss[D3DTSS_COLORARG1] & 0x3f : 0);
		key->m_colorArguments[2] = (LegoU8) ((used & 4) != 0 ? ss[D3DTSS_COLORARG2] & 0x3f : 0);
		if (alphaOperation == D3DTOP_DISABLE || alphaOperation == 0 || alphaOperation > D3DTOP_LERP ||
			HostGlIsColorOnlyOperation(alphaOperation)) {
			// The alpha of the stage before (Direct3D leaves a disabled alpha
			// stage's alpha as it was).
			key->m_alphaOperation = D3DTOP_SELECTARG1;
			key->m_alphaArguments[1] = D3DTA_CURRENT;
		}
		else {
			key->m_alphaOperation = (LegoU8) alphaOperation;
			used = HostGlOperationArguments(alphaOperation);
			key->m_alphaArguments[0] = (LegoU8) ((used & 1) != 0 ? ss[D3DTSS_ALPHAARG0] & 0x3f : 0);
			key->m_alphaArguments[1] = (LegoU8) ((used & 2) != 0 ? ss[D3DTSS_ALPHAARG1] & 0x3f : 0);
			key->m_alphaArguments[2] = (LegoU8) ((used & 4) != 0 ? ss[D3DTSS_ALPHAARG2] & 0x3f : 0);
		}
		key->m_resultToTemp = ss[D3DTSS_RESULTARG] == D3DTA_TEMP;
		if (HostGlStageReadsTexture(key)) {
			DWORD index = ss[D3DTSS_TEXCOORDINDEX];
			DWORD flags = ss[D3DTSS_TEXTURETRANSFORMFLAGS];
			key->m_texture = p_state->m_textureKinds[stage];
			key->m_coordinateSet = (LegoU8) (index & 7);
			key->m_coordinateSource = (LegoU8) ((index >> 16) & 3);
			key->m_transformCount = (LegoU8) ((flags & 0xff) <= 4 ? flags & 0xff : 0);
			key->m_projected = (flags & D3DTTFF_PROJECTED) != 0 && key->m_transformCount > 1;
			if (p_key->m_pretransformed) {
				// No coordinate generation or transforms for transformed vertices.
				key->m_coordinateSource = e_hostGlCoordinatesPassThrough;
				key->m_transformCount = 0;
				key->m_projected = 0;
			}
			if (key->m_coordinateSource == e_hostGlCoordinatesPassThrough) {
				key->m_setSize =
					key->m_coordinateSet < layout.m_textureSets ? layout.m_setSizes[key->m_coordinateSet] : 0;
			}
			else {
				key->m_coordinateSet = 0;
			}
		}
		p_key->m_stageCount = (LegoU8) (stage + 1);
	}
}

LegoU32 HostGlHashProgramKey(const HostGlProgramKey* p_key)
{
	// FNV-1a over the key's bytes.
	const LegoU8* bytes = (const LegoU8*) p_key;
	LegoU32 hash = 2166136261u;
	LegoU32 i;
	for (i = 0; i < sizeof(*p_key); ++i) {
		hash = (hash ^ bytes[i]) * 16777619u;
	}
	return hash;
}

LegoBool32 HostGlProgramKeysEqual(const HostGlProgramKey* p_a, const HostGlProgramKey* p_b)
{
	return memcmp(p_a, p_b, sizeof(*p_a)) == 0;
}

// ---------------------------------------------------------------------------
// GLSL text.

struct HostGlText {
	char* m_buffer;
	LegoU32 m_size;
	LegoU32 m_length;
	LegoBool32 m_overflow;
};

static void HostGlPut(HostGlText* p_text, const char* p_string)
{
	LegoU32 length = (LegoU32) strlen(p_string);
	if (p_text->m_overflow || p_text->m_length + length + 1 > p_text->m_size) {
		p_text->m_overflow = TRUE;
		return;
	}
	memcpy(p_text->m_buffer + p_text->m_length, p_string, length + 1);
	p_text->m_length += length;
}

// p_format with one, two or three integer arguments (all the generator needs).
static void HostGlPutf(HostGlText* p_text, const char* p_format, LegoS32 p_a, LegoS32 p_b = 0, LegoS32 p_c = 0)
{
	char line[512];
	sprintf(line, p_format, p_a, p_b, p_c);
	HostGlPut(p_text, line);
}

static LegoU32 HostGlFinish(HostGlText* p_text)
{
	return p_text->m_overflow ? 0 : p_text->m_length;
}

static LegoBool32 HostGlStageUsesTexture(const HostGlProgramKey* p_key, LegoU32 p_stage)
{
	return p_stage < p_key->m_stageCount && p_key->m_stages[p_stage].m_texture != e_hostGlTextureNone;
}

static LegoBool32 HostGlStageNeedsCoordinates(const HostGlProgramKey* p_key, LegoU32 p_stage)
{
	return HostGlStageUsesTexture(p_key, p_stage);
}

static LegoBool32 HostGlNeedsNormal(const HostGlProgramKey* p_key)
{
	LegoU32 stage;
	if (p_key->m_lighting) {
		return TRUE;
	}
	for (stage = 0; stage < p_key->m_stageCount; ++stage) {
		if (HostGlStageNeedsCoordinates(p_key, stage) &&
			(p_key->m_stages[stage].m_coordinateSource == e_hostGlCoordinatesNormal ||
			 p_key->m_stages[stage].m_coordinateSource == e_hostGlCoordinatesReflection)) {
			return TRUE;
		}
	}
	return FALSE;
}

static LegoBool32 HostGlUsesTextureSet(const HostGlProgramKey* p_key, LegoU32 p_set)
{
	LegoU32 stage;
	for (stage = 0; stage < p_key->m_stageCount; ++stage) {
		const HostGlStageKey* key = &p_key->m_stages[stage];
		if (HostGlStageNeedsCoordinates(p_key, stage) && key->m_coordinateSource == e_hostGlCoordinatesPassThrough &&
			key->m_setSize != 0 && key->m_coordinateSet == p_set) {
			return TRUE;
		}
	}
	return FALSE;
}

LegoU32 HostGlProgramAttributes(const HostGlProgramKey* p_key, LegoU8* p_attributes)
{
	LegoU32 count = 0;
	LegoU32 set;
	p_attributes[count++] = e_hostGlAttributePosition;
	if (p_key->m_normal && HostGlNeedsNormal(p_key)) {
		p_attributes[count++] = e_hostGlAttributeNormal;
	}
	if (p_key->m_diffuse) {
		p_attributes[count++] = e_hostGlAttributeDiffuse;
	}
	if (p_key->m_specular) {
		p_attributes[count++] = e_hostGlAttributeSpecular;
	}
	for (set = 0; set < p_key->m_textureSets && set < 8; ++set) {
		if (HostGlUsesTextureSet(p_key, set)) {
			p_attributes[count++] = (LegoU8) (e_hostGlAttributeTexture0 + set);
		}
	}
	return count;
}

const char* HostGlAttributeName(LegoU32 p_attribute)
{
	static const char* const s_names[] = {
		"a_position",
		"a_normal",
		"a_diffuse",
		"a_specular",
		"a_texcoord0",
		"a_texcoord1",
		"a_texcoord2",
		"a_texcoord3",
		"a_texcoord4",
		"a_texcoord5",
		"a_texcoord6",
		"a_texcoord7"
	};
	return p_attribute < sizeof(s_names) / sizeof(s_names[0]) ? s_names[p_attribute] : "";
}

static const char* HostGlColorSwizzle(const HostGlProgramKey* p_key)
{
	// A D3DCOLOR number 0xAARRGGBB is B, G, R, A in memory on a little-endian
	// host and A, R, G, B on a big-endian one; the attribute reads the bytes
	// as x, y, z, w (docs/renderer-port.md 3.3).
	return p_key->m_bigEndianColors ? "gbar" : "bgra";
}

static const char* HostGlSourceExpression(LegoU8 p_source, LegoU32 p_material)
{
	static const char* const s_materials[] = {"u_material[0]", "u_material[1]", "u_material[2]", "u_material[3]"};
	if (p_source == e_hostGlSourceDiffuse) {
		return "vertexDiffuse";
	}
	if (p_source == e_hostGlSourceSpecular) {
		return "vertexSpecular";
	}
	return s_materials[p_material];
}

static void HostGlWriteLight(HostGlText* p_text, const HostGlProgramKey* p_key, LegoU32 p_index)
{
	LegoU8 type = p_key->m_lightTypes[p_index];
	LegoS32 base = (LegoS32) (p_index * HOST_GL_LIGHT_VECTORS);
	static const char* const s_names[] = {"", "point", "spot", "directional"};
	HostGlPutf(p_text, "\t// light %d (", (LegoS32) p_index);
	HostGlPut(p_text, s_names[type]);
	HostGlPut(p_text, ")\n\t{\n");
	if (type == D3DLIGHT_DIRECTIONAL) {
		HostGlPutf(p_text, "\t\tvec3 toLight = -u_light[%d].xyz;\n", base + 4);
		HostGlPut(p_text, "\t\tfloat attenuation = 1.0;\n");
	}
	else {
		HostGlPutf(p_text, "\t\tvec3 offset = u_light[%d].xyz - eye.xyz;\n", base + 3);
		HostGlPut(p_text, "\t\tfloat distance = length(offset);\n");
		HostGlPut(p_text, "\t\tvec3 toLight = offset / max(distance, 1e-6);\n");
		HostGlPutf(
			p_text,
			"\t\tfloat attenuation = distance <= u_light[%d].w ? 1.0 / max(u_light[%d].x + u_light[%d].y * distance + ",
			base + 5,
			base + 5,
			base + 5
		);
		HostGlPutf(p_text, "u_light[%d].z * distance * distance, 1e-6) : 0.0;\n", base + 5);
		if (type == D3DLIGHT_SPOT) {
			// Direct3D's cone: full inside theta, nothing outside phi, the
			// falloff power between.
			HostGlPutf(p_text, "\t\tfloat rho = dot(-u_light[%d].xyz, toLight);\n", base + 4);
			HostGlPutf(p_text, "\t\tvec4 spot = u_light[%d];\n", base + 6);
			HostGlPut(p_text, "\t\tfloat cone = 1.0;\n");
			HostGlPut(p_text, "\t\tif (rho <= spot.y) {\n\t\t\tcone = 0.0;\n\t\t}\n");
			HostGlPut(
				p_text,
				"\t\telse if (rho <= spot.x) {\n\t\t\tcone = pow(clamp((rho - spot.y) / max(spot.x - spot.y, 1e-6), "
				"0.0, "
				"1.0), max(spot.z, 1e-6));\n\t\t}\n"
			);
			HostGlPut(p_text, "\t\tattenuation *= cone;\n");
		}
	}
	HostGlPutf(p_text, "\t\tambientSum += attenuation * u_light[%d].rgb;\n", base + 2);
	HostGlPut(p_text, "\t\tfloat diffuseFactor = dot(normal, toLight);\n");
	HostGlPut(p_text, "\t\tif (diffuseFactor > 0.0) {\n");
	HostGlPutf(p_text, "\t\t\tdiffuseSum += attenuation * diffuseFactor * u_light[%d].rgb;\n", base + 0);
	if (p_key->m_specularEnable) {
		HostGlPut(p_text, "\t\t\tfloat highlight = max(dot(normal, normalize(toLight + toViewer)), 0.0);\n");
		HostGlPut(p_text, "\t\t\tif (highlight > 0.0) {\n");
		HostGlPutf(
			p_text,
			"\t\t\t\tspecularSum += attenuation * (u_material[4].x > 0.0 ? pow(highlight, u_material[4].x) : 1.0) * "
			"u_light[%d].rgb;\n",
			base + 1
		);
		HostGlPut(p_text, "\t\t\t}\n");
	}
	HostGlPut(p_text, "\t\t}\n\t}\n");
}

LegoU32 HostGlWriteVertexShader(const HostGlProgramKey* p_key, char* p_buffer, LegoU32 p_size)
{
	HostGlText text = {p_buffer, p_size, 0, FALSE};
	HostGlText* t = &text;
	LegoU32 stage;
	LegoU32 set;
	LegoU32 i;
	LegoBool32 needsNormal = HostGlNeedsNormal(p_key);
	if (p_size != 0) {
		p_buffer[0] = '\0';
	}
	HostGlPut(t, "// LR2 fixed-function vertex program (hostrenderglprogram.cpp)\n");
	HostGlPut(t, "#ifdef GL_ES\nprecision highp float;\n#endif\n");
	HostGlPut(t, "attribute vec4 a_position;\n");
	if (needsNormal && p_key->m_normal) {
		HostGlPut(t, "attribute vec3 a_normal;\n");
	}
	if (p_key->m_diffuse) {
		HostGlPut(t, "attribute vec4 a_diffuse;\n");
	}
	if (p_key->m_specular) {
		HostGlPut(t, "attribute vec4 a_specular;\n");
	}
	for (set = 0; set < p_key->m_textureSets && set < 8; ++set) {
		if (HostGlUsesTextureSet(p_key, set)) {
			HostGlPutf(t, "attribute vec4 a_texcoord%d;\n", (LegoS32) set);
		}
	}
	if (p_key->m_pretransformed) {
		HostGlPut(t, "uniform vec4 u_viewport;\n");
	}
	else {
		HostGlPut(t, "uniform mat4 u_worldView;\nuniform mat4 u_projection;\nuniform vec4 u_depthRange;\n");
		if (needsNormal) {
			HostGlPut(t, "uniform mat3 u_normalMatrix;\n");
		}
	}
	if (p_key->m_lighting) {
		HostGlPutf(t, "uniform vec4 u_light[%d];\n", HOST_GL_LIGHTS * HOST_GL_LIGHT_VECTORS);
		HostGlPut(t, "uniform vec4 u_material[5];\nuniform vec4 u_ambient;\n");
	}
	for (stage = 0; stage < p_key->m_stageCount; ++stage) {
		if (HostGlStageNeedsCoordinates(p_key, stage) && p_key->m_stages[stage].m_transformCount != 0) {
			HostGlPutf(t, "uniform mat4 u_textureMatrix%d;\n", (LegoS32) stage);
		}
	}
	HostGlPut(t, "varying vec4 v_diffuse;\nvarying vec4 v_specular;\n");
	for (stage = 0; stage < p_key->m_stageCount; ++stage) {
		if (HostGlStageNeedsCoordinates(p_key, stage)) {
			HostGlPutf(t, "varying vec4 v_texcoord%d;\n", (LegoS32) stage);
		}
	}
	if (p_key->m_fogMode != 0) {
		HostGlPut(t, "varying float v_fogDepth;\n");
	}
	HostGlPut(t, "void main()\n{\n");

	// Colours from the vertex (white and black when it has none).
	if (p_key->m_diffuse) {
		HostGlPut(t, "\tvec4 vertexDiffuse = a_diffuse.");
		HostGlPut(t, HostGlColorSwizzle(p_key));
		HostGlPut(t, ";\n");
	}
	else {
		HostGlPut(t, "\tvec4 vertexDiffuse = vec4(1.0);\n");
	}
	if (p_key->m_specular) {
		HostGlPut(t, "\tvec4 vertexSpecular = a_specular.");
		HostGlPut(t, HostGlColorSwizzle(p_key));
		HostGlPut(t, ";\n");
	}
	else {
		HostGlPut(t, "\tvec4 vertexSpecular = vec4(0.0);\n");
	}

	if (p_key->m_pretransformed) {
		// Pixels, z 0..1 and 1/w (docs/renderer-port.md 3.2): Direct3D 8 puts
		// pixel centres on integer coordinates, GL half a pixel further.
		HostGlPut(t, "\tfloat w = a_position.w != 0.0 ? 1.0 / a_position.w : 1.0;\n");
		HostGlPut(t, "\tvec4 position = vec4(((a_position.x - u_viewport.x + 0.5) / u_viewport.z * 2.0 - 1.0) * w,\n");
		HostGlPut(t, "\t\t(1.0 - (a_position.y - u_viewport.y + 0.5) / u_viewport.w * 2.0) * w,\n");
		HostGlPut(t, "\t\t(2.0 * a_position.z - 1.0) * w, w);\n");
		HostGlPut(t, "\tvec4 eye = vec4(0.0, 0.0, w, 1.0);\n");
	}
	else {
		// Direct3D's matrices uploaded as they are (row vectors read column-major).
		HostGlPut(t, "\tvec4 eye = u_worldView * vec4(a_position.xyz, 1.0);\n");
		HostGlPut(t, "\tvec4 position = u_projection * eye;\n");
		// Direct3D clips z to 0..w and maps it to MinZ..MaxZ; GL clips to -w..w.
		HostGlPut(
			t,
			"\tposition.z = 2.0 * (u_depthRange.x * position.w + u_depthRange.y * position.z) - position.w;\n"
		);
	}
	if (p_key->m_flipY) {
		HostGlPut(t, "\tposition.y = -position.y; // drawing into a texture\n");
	}
	HostGlPut(t, "\tgl_Position = position;\n");

	if (needsNormal) {
		if (p_key->m_normal && !p_key->m_pretransformed) {
			HostGlPut(t, "\tvec3 normal = u_normalMatrix * a_normal;\n");
			if (p_key->m_normalizeNormals) {
				HostGlPut(t, "\tnormal = normalize(normal);\n");
			}
		}
		else {
			HostGlPut(t, "\tvec3 normal = vec3(0.0);\n");
		}
	}

	if (p_key->m_lighting) {
		HostGlPut(
			t,
			"\tvec3 ambientSum = vec3(0.0);\n\tvec3 diffuseSum = vec3(0.0);\n\tvec3 specularSum = vec3(0.0);\n"
		);
		if (p_key->m_specularEnable) {
			HostGlPut(
				t,
				p_key->m_localViewer ? "\tvec3 toViewer = normalize(-eye.xyz);\n"
									 : "\tvec3 toViewer = vec3(0.0, 0.0, -1.0);\n"
			);
		}
		for (i = 0; i < HOST_GL_LIGHTS; ++i) {
			if (p_key->m_lightTypes[i] != 0) {
				HostGlWriteLight(t, p_key, i);
			}
		}
		HostGlPut(t, "\tvec4 materialDiffuse = ");
		HostGlPut(t, HostGlSourceExpression(p_key->m_diffuseSource, 0));
		HostGlPut(t, ";\n\tvec4 materialAmbient = ");
		HostGlPut(t, HostGlSourceExpression(p_key->m_ambientSource, 1));
		HostGlPut(t, ";\n\tvec4 materialSpecular = ");
		HostGlPut(t, HostGlSourceExpression(p_key->m_specularSource, 2));
		HostGlPut(t, ";\n\tvec4 materialEmissive = ");
		HostGlPut(t, HostGlSourceExpression(p_key->m_emissiveSource, 3));
		HostGlPut(t, ";\n");
		HostGlPut(
			t,
			"\tvec3 litColor = materialEmissive.rgb + materialAmbient.rgb * (u_ambient.rgb + ambientSum) + "
			"materialDiffuse.rgb * diffuseSum;\n"
		);
		HostGlPut(t, "\tv_diffuse = clamp(vec4(litColor, materialDiffuse.a), 0.0, 1.0);\n");
		if (p_key->m_specularEnable) {
			HostGlPut(
				t,
				"\tv_specular = clamp(vec4(materialSpecular.rgb * specularSum, materialSpecular.a), 0.0, 1.0);\n"
			);
		}
		else {
			HostGlPut(t, "\tv_specular = vec4(0.0);\n");
		}
	}
	else {
		HostGlPut(t, "\tv_diffuse = vertexDiffuse;\n\tv_specular = vertexSpecular;\n");
	}

	for (stage = 0; stage < p_key->m_stageCount; ++stage) {
		const HostGlStageKey* key = &p_key->m_stages[stage];
		LegoS32 s = (LegoS32) stage;
		if (!HostGlStageNeedsCoordinates(p_key, stage)) {
			continue;
		}
		switch (key->m_coordinateSource) {
		case e_hostGlCoordinatesNormal:
			HostGlPutf(t, "\tvec4 coordinates%d = vec4(normalize(normal), 1.0);\n", s);
			break;
		case e_hostGlCoordinatesPosition:
			HostGlPutf(t, "\tvec4 coordinates%d = vec4(eye.xyz, 1.0);\n", s);
			break;
		case e_hostGlCoordinatesReflection:
			// The view vector reflected about the normal, in camera space
			// (eye at the origin, looking along +z; non-local viewer: +z).
			HostGlPutf(t, "\tvec4 coordinates%d = vec4(reflect(", s);
			HostGlPut(t, p_key->m_localViewer ? "normalize(eye.xyz)" : "vec3(0.0, 0.0, 1.0)");
			HostGlPut(t, ", normalize(normal)), 1.0);\n");
			break;
		default:
			// Direct3D pads a set with 1 after its last component, then 0.
			switch (key->m_setSize) {
			case 1:
				HostGlPutf(t, "\tvec4 coordinates%d = vec4(a_texcoord%d.x, 1.0, 0.0, 0.0);\n", s, key->m_coordinateSet);
				break;
			case 2:
				HostGlPutf(t, "\tvec4 coordinates%d = vec4(a_texcoord%d.xy, 1.0, 0.0);\n", s, key->m_coordinateSet);
				break;
			case 3:
				HostGlPutf(t, "\tvec4 coordinates%d = vec4(a_texcoord%d.xyz, 1.0);\n", s, key->m_coordinateSet);
				break;
			case 4:
				HostGlPutf(t, "\tvec4 coordinates%d = a_texcoord%d;\n", s, key->m_coordinateSet);
				break;
			default:
				HostGlPutf(t, "\tvec4 coordinates%d = vec4(0.0, 0.0, 1.0, 0.0);\n", s);
				break;
			}
			break;
		}
		if (key->m_transformCount != 0) {
			// D3DTS_TEXTUREn for row vectors, uploaded as it is.
			HostGlPutf(t, "\tcoordinates%d = u_textureMatrix%d * coordinates%d;\n", s, s, s);
		}
		HostGlPutf(t, "\tv_texcoord%d = coordinates%d;\n", s, s);
	}
	if (p_key->m_fogMode != 0) {
		// Table fog on eye depth (Direct3D's w-based fog).
		HostGlPut(t, "\tv_fogDepth = eye.z;\n");
	}
	HostGlPut(t, "}\n");
	return HostGlFinish(t);
}

// The expression of one stage argument (a vec4).
static void HostGlArgument(HostGlText* p_text, LegoU8 p_argument, LegoU32 p_stage)
{
	char base[32];
	switch (p_argument & D3DTA_SELECTMASK) {
	case D3DTA_CURRENT:
		strcpy(base, p_stage == 0 ? "v_diffuse" : "current");
		break;
	case D3DTA_TEXTURE:
		sprintf(base, "t%d", (int) p_stage);
		break;
	case D3DTA_TFACTOR:
		strcpy(base, "u_textureFactor");
		break;
	case D3DTA_SPECULAR:
		strcpy(base, "v_specular");
		break;
	case D3DTA_TEMP:
		strcpy(base, "temp");
		break;
	default:
		strcpy(base, "v_diffuse");
		break;
	}
	if ((p_argument & D3DTA_ALPHAREPLICATE) != 0) {
		HostGlPut(p_text, "(");
	}
	if ((p_argument & D3DTA_COMPLEMENT) != 0) {
		HostGlPut(p_text, "(vec4(1.0) - ");
		HostGlPut(p_text, base);
		HostGlPut(p_text, ")");
	}
	else {
		HostGlPut(p_text, base);
	}
	if ((p_argument & D3DTA_ALPHAREPLICATE) != 0) {
		HostGlPut(p_text, ").aaaa");
	}
}

// "(argument).rgb" or "(argument).a".
static void HostGlArgumentPart(HostGlText* p_text, LegoU8 p_argument, LegoU32 p_stage, const char* p_part)
{
	HostGlPut(p_text, "(");
	HostGlArgument(p_text, p_argument, p_stage);
	HostGlPut(p_text, ")");
	HostGlPut(p_text, p_part);
}

// The operation's expression: p_alpha selects the float (.a) form, else vec3 (.rgb).
static void HostGlOperation(
	HostGlText* p_text,
	LegoU8 p_operation,
	const LegoU8* p_arguments,
	LegoU32 p_stage,
	LegoBool32 p_alpha
)
{
	const char* part = p_alpha ? ".a" : ".rgb";
	const char* one = p_alpha ? "1.0" : "vec3(1.0)";
	const char* half = p_alpha ? "0.5" : "vec3(0.5)";
	char currentAlpha[32];
	char textureAlpha[32];
	strcpy(currentAlpha, p_stage == 0 ? "v_diffuse.a" : "current.a");
	sprintf(textureAlpha, "t%d.a", (int) p_stage);

#define ARG(n) HostGlArgumentPart(p_text, p_arguments[n], p_stage, part)
#define ARG_ALPHA(n) HostGlArgumentPart(p_text, p_arguments[n], p_stage, ".a")
#define PUT(s) HostGlPut(p_text, s)

	switch (p_operation) {
	case D3DTOP_SELECTARG1:
	case D3DTOP_PREMODULATE: // (modulates with the next stage's texture: not reported in the caps)
		ARG(1);
		break;
	case D3DTOP_SELECTARG2:
		ARG(2);
		break;
	case D3DTOP_MODULATE:
		ARG(1), PUT(" * "), ARG(2);
		break;
	case D3DTOP_MODULATE2X:
		PUT("2.0 * "), ARG(1), PUT(" * "), ARG(2);
		break;
	case D3DTOP_MODULATE4X:
		PUT("4.0 * "), ARG(1), PUT(" * "), ARG(2);
		break;
	case D3DTOP_ADD:
		ARG(1), PUT(" + "), ARG(2);
		break;
	case D3DTOP_ADDSIGNED:
		ARG(1), PUT(" + "), ARG(2), PUT(" - "), PUT(half);
		break;
	case D3DTOP_ADDSIGNED2X:
		PUT("2.0 * ("), ARG(1), PUT(" + "), ARG(2), PUT(" - "), PUT(half), PUT(")");
		break;
	case D3DTOP_SUBTRACT:
		ARG(1), PUT(" - "), ARG(2);
		break;
	case D3DTOP_ADDSMOOTH:
		ARG(1), PUT(" + "), ARG(2), PUT(" * ("), PUT(one), PUT(" - "), ARG(1), PUT(")");
		break;
	case D3DTOP_BLENDDIFFUSEALPHA:
		PUT("mix("), ARG(2), PUT(", "), ARG(1), PUT(", v_diffuse.a)");
		break;
	case D3DTOP_BLENDTEXTUREALPHA:
		PUT("mix("), ARG(2), PUT(", "), ARG(1), PUT(", "), PUT(textureAlpha), PUT(")");
		break;
	case D3DTOP_BLENDFACTORALPHA:
		PUT("mix("), ARG(2), PUT(", "), ARG(1), PUT(", u_textureFactor.a)");
		break;
	case D3DTOP_BLENDTEXTUREALPHAPM:
		ARG(1), PUT(" + "), ARG(2), PUT(" * (1.0 - "), PUT(textureAlpha), PUT(")");
		break;
	case D3DTOP_BLENDCURRENTALPHA:
		PUT("mix("), ARG(2), PUT(", "), ARG(1), PUT(", "), PUT(currentAlpha), PUT(")");
		break;
	case D3DTOP_MODULATEALPHA_ADDCOLOR:
		ARG(1), PUT(" + "), ARG_ALPHA(1), PUT(" * "), ARG(2);
		break;
	case D3DTOP_MODULATECOLOR_ADDALPHA:
		ARG(1), PUT(" * "), ARG(2), PUT(" + "), ARG_ALPHA(1);
		break;
	case D3DTOP_MODULATEINVALPHA_ADDCOLOR:
		PUT("(1.0 - "), ARG_ALPHA(1), PUT(") * "), ARG(2), PUT(" + "), ARG(1);
		break;
	case D3DTOP_MODULATEINVCOLOR_ADDALPHA:
		PUT("("), PUT(one), PUT(" - "), ARG(1), PUT(") * "), ARG(2), PUT(" + "), ARG_ALPHA(1);
		break;
	case D3DTOP_DOTPRODUCT3:
		// 4 * ((r1 - 0.5)(r2 - 0.5) + ...), in every channel (alpha too).
		PUT(p_alpha ? "" : "vec3(");
		PUT("4.0 * dot(("), HostGlArgument(p_text, p_arguments[1], p_stage), PUT(").rgb - vec3(0.5), (");
		HostGlArgument(p_text, p_arguments[2], p_stage), PUT(").rgb - vec3(0.5))");
		PUT(p_alpha ? "" : ")");
		break;
	case D3DTOP_MULTIPLYADD:
		ARG(0), PUT(" + "), ARG(1), PUT(" * "), ARG(2);
		break;
	case D3DTOP_LERP:
		PUT("mix("), ARG(2), PUT(", "), ARG(1), PUT(", "), ARG(0), PUT(")");
		break;
	default: // BUMPENVMAP, BUMPENVMAPLUMINANCE (not reported in the caps): the stage passes
		PUT(p_stage == 0 ? "v_diffuse" : "current");
		PUT(part);
		break;
	}
#undef ARG
#undef ARG_ALPHA
#undef PUT
}

static const char* const g_hostGlOperationNames[] = {
	"?",
	"DISABLE",
	"SELECTARG1",
	"SELECTARG2",
	"MODULATE",
	"MODULATE2X",
	"MODULATE4X",
	"ADD",
	"ADDSIGNED",
	"ADDSIGNED2X",
	"SUBTRACT",
	"ADDSMOOTH",
	"BLENDDIFFUSEALPHA",
	"BLENDTEXTUREALPHA",
	"BLENDFACTORALPHA",
	"BLENDTEXTUREALPHAPM",
	"BLENDCURRENTALPHA",
	"PREMODULATE",
	"MODULATEALPHA_ADDCOLOR",
	"MODULATECOLOR_ADDALPHA",
	"MODULATEINVALPHA_ADDCOLOR",
	"MODULATEINVCOLOR_ADDALPHA",
	"BUMPENVMAP",
	"BUMPENVMAPLUMINANCE",
	"DOTPRODUCT3",
	"MULTIPLYADD",
	"LERP"
};

LegoU32 HostGlWriteFragmentShader(const HostGlProgramKey* p_key, char* p_buffer, LegoU32 p_size)
{
	HostGlText text = {p_buffer, p_size, 0, FALSE};
	HostGlText* t = &text;
	LegoU32 stage;
	LegoBool32 usesTemp = FALSE;
	if (p_size != 0) {
		p_buffer[0] = '\0';
	}
	HostGlPut(t, "// LR2 fixed-function fragment program (hostrenderglprogram.cpp)\n");
	HostGlPut(t, "#ifdef GL_ES\nprecision mediump float;\n#endif\n");
	HostGlPut(t, "varying vec4 v_diffuse;\nvarying vec4 v_specular;\n");
	for (stage = 0; stage < p_key->m_stageCount; ++stage) {
		const HostGlStageKey* key = &p_key->m_stages[stage];
		LegoU32 i;
		if (HostGlStageNeedsCoordinates(p_key, stage)) {
			HostGlPutf(t, "varying vec4 v_texcoord%d;\n", (LegoS32) stage);
			HostGlPutf(
				t,
				key->m_texture == e_hostGlTextureCube ? "uniform samplerCube u_texture%d;\n"
													  : "uniform sampler2D u_texture%d;\n",
				(LegoS32) stage
			);
		}
		if (key->m_resultToTemp) {
			usesTemp = TRUE;
		}
		for (i = 0; i < 3; ++i) {
			if ((key->m_colorArguments[i] & D3DTA_SELECTMASK) == D3DTA_TEMP ||
				(key->m_alphaArguments[i] & D3DTA_SELECTMASK) == D3DTA_TEMP) {
				usesTemp = TRUE;
			}
		}
	}
	HostGlPut(t, "uniform vec4 u_textureFactor;\n");
	if (p_key->m_fogMode != 0) {
		HostGlPut(t, "varying float v_fogDepth;\nuniform vec4 u_fog;\nuniform vec4 u_fogColor;\n");
	}
	if (p_key->m_alphaFunction != 0) {
		HostGlPut(t, "uniform float u_alphaReference;\n");
	}
	HostGlPut(t, "void main()\n{\n");
	HostGlPut(t, "\tvec4 current = v_diffuse;\n");
	if (usesTemp) {
		HostGlPut(t, "\tvec4 temp = vec4(0.0);\n");
	}
	for (stage = 0; stage < p_key->m_stageCount; ++stage) {
		const HostGlStageKey* key = &p_key->m_stages[stage];
		LegoS32 s = (LegoS32) stage;
		HostGlPutf(t, "\t// stage %d: colour ", s);
		HostGlPut(t, g_hostGlOperationNames[key->m_colorOperation]);
		HostGlPut(t, ", alpha ");
		HostGlPut(t, g_hostGlOperationNames[key->m_alphaOperation]);
		HostGlPut(t, "\n");
		if (HostGlStageNeedsCoordinates(p_key, stage)) {
			if (key->m_texture == e_hostGlTextureCube) {
				HostGlPutf(t, "\tvec4 t%d = textureCube(u_texture%d, v_texcoord%d.xyz);\n", s, s, s);
			}
			else if (key->m_projected) {
				static const char* const s_components[] = {"x", "x", "y", "z", "w"};
				HostGlPutf(t, "\tvec4 t%d = texture2D(u_texture%d, v_texcoord%d.xy / v_texcoord", s, s, s);
				HostGlPutf(t, "%d.", s);
				HostGlPut(t, s_components[key->m_transformCount]);
				HostGlPut(t, ");\n");
			}
			else {
				HostGlPutf(t, "\tvec4 t%d = texture2D(u_texture%d, v_texcoord%d.xy);\n", s, s, s);
			}
		}
		else {
			// A stage reading TEXTURE with nothing bound reads white.
			HostGlPutf(t, "\tvec4 t%d = vec4(1.0);\n", s);
		}
		HostGlPutf(t, "\tvec4 s%d;\n", s);
		HostGlPutf(t, "\ts%d.rgb = clamp(", s);
		HostGlOperation(t, key->m_colorOperation, key->m_colorArguments, stage, FALSE);
		HostGlPut(t, ", 0.0, 1.0);\n");
		HostGlPutf(t, "\ts%d.a = clamp(", s);
		if (key->m_colorOperation == D3DTOP_DOTPRODUCT3) {
			HostGlOperation(t, key->m_colorOperation, key->m_colorArguments, stage, TRUE);
		}
		else {
			HostGlOperation(t, key->m_alphaOperation, key->m_alphaArguments, stage, TRUE);
		}
		HostGlPut(t, ", 0.0, 1.0);\n");
		HostGlPutf(t, key->m_resultToTemp ? "\ttemp = s%d;\n" : "\tcurrent = s%d;\n", s);
	}
	HostGlPut(t, "\tvec4 color = current;\n");
	if (p_key->m_specularEnable) {
		HostGlPut(t, "\tcolor.rgb = clamp(color.rgb + v_specular.rgb, 0.0, 1.0);\n");
	}
	switch (p_key->m_fogMode) {
	case D3DFOG_LINEAR:
		HostGlPut(t, "\tfloat fog = clamp((u_fog.y - v_fogDepth) / (u_fog.y - u_fog.x), 0.0, 1.0);\n");
		break;
	case D3DFOG_EXP:
		HostGlPut(t, "\tfloat fog = clamp(exp(-u_fog.z * v_fogDepth), 0.0, 1.0);\n");
		break;
	case D3DFOG_EXP2:
		HostGlPut(t, "\tfloat fog = clamp(exp(-(u_fog.z * v_fogDepth) * (u_fog.z * v_fogDepth)), 0.0, 1.0);\n");
		break;
	default:
		break;
	}
	if (p_key->m_fogMode != 0) {
		HostGlPut(t, "\tcolor.rgb = mix(u_fogColor.rgb, color.rgb, fog);\n");
	}
	if (p_key->m_alphaFunction != 0) {
		// Direct3D compares 8-bit alpha with D3DRS_ALPHAREF (0-255).
		static const char* const s_tests[] = {"", "false", "<", "==", "<=", ">", "!=", ">=", "true"};
		HostGlPut(t, "\tfloat alpha = floor(color.a * 255.0 + 0.5);\n");
		if (p_key->m_alphaFunction == D3DCMP_NEVER) {
			HostGlPut(t, "\tdiscard;\n");
		}
		else {
			HostGlPut(t, "\tif (!(alpha ");
			HostGlPut(t, s_tests[p_key->m_alphaFunction]);
			HostGlPut(t, " u_alphaReference)) {\n\t\tdiscard;\n\t}\n");
		}
	}
	HostGlPut(t, "\tgl_FragColor = color;\n}\n");
	return HostGlFinish(t);
}

// ---------------------------------------------------------------------------
// Uniform values.

void HostGlMultiply(D3DMATRIX* p_result, const D3DMATRIX* p_left, const D3DMATRIX* p_right)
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

void HostGlNormalMatrix(const D3DMATRIX* p_worldView, GLfloat* p_matrix)
{
	// Row vectors: n' = n (M^-1)^T, which as a column-vector matrix is M^-1
	// itself; GLSL reads p_matrix column-major.
	const float(*m)[4] = p_worldView->m;
	float inverse[3][3];
	float determinant;
	int row;
	int column;
	inverse[0][0] = m[1][1] * m[2][2] - m[1][2] * m[2][1];
	inverse[0][1] = m[0][2] * m[2][1] - m[0][1] * m[2][2];
	inverse[0][2] = m[0][1] * m[1][2] - m[0][2] * m[1][1];
	inverse[1][0] = m[1][2] * m[2][0] - m[1][0] * m[2][2];
	inverse[1][1] = m[0][0] * m[2][2] - m[0][2] * m[2][0];
	inverse[1][2] = m[0][2] * m[1][0] - m[0][0] * m[1][2];
	inverse[2][0] = m[1][0] * m[2][1] - m[1][1] * m[2][0];
	inverse[2][1] = m[0][1] * m[2][0] - m[0][0] * m[2][1];
	inverse[2][2] = m[0][0] * m[1][1] - m[0][1] * m[1][0];
	determinant = m[0][0] * inverse[0][0] + m[0][1] * inverse[1][0] + m[0][2] * inverse[2][0];
	if (determinant == 0.0f) {
		determinant = 1.0f;
	}
	for (row = 0; row < 3; ++row) {
		for (column = 0; column < 3; ++column) {
			p_matrix[column * 3 + row] = inverse[row][column] / determinant;
		}
	}
}

void HostGlColorValue(D3DCOLOR p_color, GLfloat* p_rgba)
{
	p_rgba[0] = (GLfloat) ((p_color >> 16) & 0xff) / 255.0f;
	p_rgba[1] = (GLfloat) ((p_color >> 8) & 0xff) / 255.0f;
	p_rgba[2] = (GLfloat) (p_color & 0xff) / 255.0f;
	p_rgba[3] = (GLfloat) ((p_color >> 24) & 0xff) / 255.0f;
}

static void HostGlColorVector(const D3DCOLORVALUE* p_color, GLfloat* p_vector)
{
	p_vector[0] = p_color->r;
	p_vector[1] = p_color->g;
	p_vector[2] = p_color->b;
	p_vector[3] = p_color->a;
}

void HostGlLightUniforms(const D3DLIGHT8* p_light, const D3DMATRIX* p_view, GLfloat* p_vectors)
{
	const float(*v)[4] = p_view->m;
	const D3DVECTOR* p = &p_light->Position;
	const D3DVECTOR* d = &p_light->Direction;
	GLfloat length;
	HostGlColorVector(&p_light->Diffuse, p_vectors + 0);
	HostGlColorVector(&p_light->Specular, p_vectors + 4);
	HostGlColorVector(&p_light->Ambient, p_vectors + 8);
	// Position (x, y, z, 1) and direction (x, y, z, 0) times the view matrix.
	p_vectors[12] = p->x * v[0][0] + p->y * v[1][0] + p->z * v[2][0] + v[3][0];
	p_vectors[13] = p->x * v[0][1] + p->y * v[1][1] + p->z * v[2][1] + v[3][1];
	p_vectors[14] = p->x * v[0][2] + p->y * v[1][2] + p->z * v[2][2] + v[3][2];
	p_vectors[15] = 1.0f;
	p_vectors[16] = d->x * v[0][0] + d->y * v[1][0] + d->z * v[2][0];
	p_vectors[17] = d->x * v[0][1] + d->y * v[1][1] + d->z * v[2][1];
	p_vectors[18] = d->x * v[0][2] + d->y * v[1][2] + d->z * v[2][2];
	length =
		(GLfloat) sqrt(p_vectors[16] * p_vectors[16] + p_vectors[17] * p_vectors[17] + p_vectors[18] * p_vectors[18]);
	if (length > 0.0f) {
		p_vectors[16] /= length;
		p_vectors[17] /= length;
		p_vectors[18] /= length;
	}
	p_vectors[19] = 0.0f;
	p_vectors[20] = p_light->Attenuation0;
	p_vectors[21] = p_light->Attenuation1;
	p_vectors[22] = p_light->Attenuation2;
	p_vectors[23] = p_light->Type == D3DLIGHT_DIRECTIONAL ? 3.4e38f : p_light->Range;
	p_vectors[24] = (GLfloat) cos(p_light->Theta * 0.5f);
	p_vectors[25] = (GLfloat) cos(p_light->Phi * 0.5f);
	p_vectors[26] = p_light->Falloff;
	p_vectors[27] = 0.0f;
}

void HostGlMaterialUniforms(const D3DMATERIAL8* p_material, GLfloat* p_vectors)
{
	HostGlColorVector(&p_material->Diffuse, p_vectors + 0);
	HostGlColorVector(&p_material->Ambient, p_vectors + 4);
	HostGlColorVector(&p_material->Specular, p_vectors + 8);
	HostGlColorVector(&p_material->Emissive, p_vectors + 12);
	p_vectors[16] = p_material->Power;
	p_vectors[17] = p_vectors[18] = p_vectors[19] = 0.0f;
}

void HostGlPretransformedToClip(
	const GLfloat* p_vertex,
	const D3DVIEWPORT8* p_viewport,
	LegoBool32 p_flipY,
	GLfloat* p_clip
)
{
	GLfloat w = p_vertex[3] != 0.0f ? 1.0f / p_vertex[3] : 1.0f;
	p_clip[0] = ((p_vertex[0] - (GLfloat) p_viewport->X + 0.5f) / (GLfloat) p_viewport->Width * 2.0f - 1.0f) * w;
	p_clip[1] = (1.0f - (p_vertex[1] - (GLfloat) p_viewport->Y + 0.5f) / (GLfloat) p_viewport->Height * 2.0f) * w;
	p_clip[2] = (2.0f * p_vertex[2] - 1.0f) * w;
	p_clip[3] = w;
	if (p_flipY) {
		p_clip[1] = -p_clip[1];
	}
}

GLfloat HostGlClipDepth(GLfloat p_z, GLfloat p_w, GLfloat p_minZ, GLfloat p_maxZ)
{
	return 2.0f * (p_minZ * p_w + (p_maxZ - p_minZ) * p_z) - p_w;
}

GLint HostGlViewportY(DWORD p_y, DWORD p_height, DWORD p_targetHeight, LegoBool32 p_flipY)
{
	if (p_flipY) {
		return (GLint) p_y;
	}
	return (GLint) p_targetHeight - (GLint) (p_y + p_height);
}

// ---------------------------------------------------------------------------
// State tables.

GLenum HostGlCompareFunction(DWORD p_function)
{
	// D3DCMP_NEVER (1) ... D3DCMP_ALWAYS (8) are GL_NEVER ... GL_ALWAYS in order.
	return p_function >= D3DCMP_NEVER && p_function <= D3DCMP_ALWAYS ? GL_NEVER + (p_function - D3DCMP_NEVER)
																	 : GL_ALWAYS;
}

GLenum HostGlBlendFactor(DWORD p_blend)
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

void HostGlBlendFactors(DWORD p_source, DWORD p_destination, GLenum* p_glSource, GLenum* p_glDestination)
{
	if (p_source == D3DBLEND_BOTHSRCALPHA) {
		*p_glSource = GL_SRC_ALPHA;
		*p_glDestination = GL_ONE_MINUS_SRC_ALPHA;
		return;
	}
	if (p_source == D3DBLEND_BOTHINVSRCALPHA) {
		*p_glSource = GL_ONE_MINUS_SRC_ALPHA;
		*p_glDestination = GL_SRC_ALPHA;
		return;
	}
	*p_glSource = HostGlBlendFactor(p_source);
	*p_glDestination = HostGlBlendFactor(p_destination);
}

GLenum HostGlBlendEquation(DWORD p_operation)
{
	switch (p_operation) {
	case D3DBLENDOP_SUBTRACT:
		return GL_FUNC_SUBTRACT;
	case D3DBLENDOP_REVSUBTRACT:
		return GL_FUNC_REVERSE_SUBTRACT;
	case D3DBLENDOP_MIN:
		return GL_MIN;
	case D3DBLENDOP_MAX:
		return GL_MAX;
	default:
		return GL_FUNC_ADD;
	}
}

GLenum HostGlStencilOperation(DWORD p_operation)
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
		return GL_INCR_WRAP; // the shadow volumes count with wrapping
	case D3DSTENCILOP_DECR:
		return GL_DECR_WRAP;
	default:
		return GL_KEEP;
	}
}

GLenum HostGlFrontFace(DWORD p_cullMode, LegoBool32 p_flipY)
{
	GLenum front;
	if (p_cullMode == D3DCULL_CW) {
		front = GL_CCW; // cull what appears clockwise: keep counter-clockwise
	}
	else if (p_cullMode == D3DCULL_CCW) {
		front = GL_CW;
	}
	else {
		return 0;
	}
	if (p_flipY) {
		front = front == GL_CW ? GL_CCW : GL_CW;
	}
	return front;
}

GLenum HostGlTextureWrap(DWORD p_address)
{
	switch (p_address) {
	case D3DTADDRESS_MIRROR:
	case D3DTADDRESS_MIRRORONCE:
		return GL_MIRRORED_REPEAT;
	case D3DTADDRESS_CLAMP:
	case D3DTADDRESS_BORDER: // (no border colour in GL ES 2; the game sets none)
		return GL_CLAMP_TO_EDGE;
	default:
		return GL_REPEAT;
	}
}

GLenum HostGlMinFilter(DWORD p_minFilter, DWORD p_mipFilter, LegoBool32 p_mipmapped)
{
	LegoBool32 linear = p_minFilter >= D3DTEXF_LINEAR;
	if (!p_mipmapped || p_mipFilter == D3DTEXF_NONE) {
		return linear ? GL_LINEAR : GL_NEAREST;
	}
	if (p_mipFilter >= D3DTEXF_LINEAR) {
		return linear ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_LINEAR;
	}
	return linear ? GL_LINEAR_MIPMAP_NEAREST : GL_NEAREST_MIPMAP_NEAREST;
}

GLenum HostGlMagFilter(DWORD p_magFilter)
{
	return p_magFilter >= D3DTEXF_LINEAR ? GL_LINEAR : GL_NEAREST;
}

LegoBool32 HostGlPrimitive(DWORD p_type, UINT p_primitives, GLenum* p_mode, GLsizei* p_count)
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

GLfloat HostGlDepthBiasUnits(DWORD p_zBias)
{
	// Larger biases draw nearer: negative GL offsets.
	return -(GLfloat) (p_zBias <= 16 ? p_zBias : 16);
}

// ---------------------------------------------------------------------------
// Vertex formats.

LegoBool32 HostGlDescribeVertexFormat(DWORD p_fvf, HostGlVertexLayout* p_layout)
{
	DWORD position = p_fvf & D3DFVF_POSITION_MASK;
	LegoU32 offset;
	LegoU32 set;
	memset(p_layout, 0, sizeof(*p_layout));
	p_layout->m_normal = p_layout->m_diffuse = p_layout->m_specular = -1;
	for (set = 0; set < 8; ++set) {
		p_layout->m_sets[set] = -1;
	}
	if (position == D3DFVF_XYZ) {
		p_layout->m_positionComponents = 3;
		offset = 12;
	}
	else if (position == D3DFVF_XYZRHW) {
		p_layout->m_positionComponents = 4;
		offset = 16;
	}
	else if (position >= D3DFVF_XYZB1 && position <= D3DFVF_XYZB5) {
		// Blend weights after the position (one float each): skipped.
		p_layout->m_positionComponents = 3;
		offset = 12 + 4 * ((position - D3DFVF_XYZRHW) / 2);
	}
	else {
		return FALSE;
	}
	if ((p_fvf & D3DFVF_NORMAL) != 0) {
		p_layout->m_normal = (LegoS32) offset;
		offset += 12;
	}
	if ((p_fvf & D3DFVF_PSIZE) != 0) {
		offset += 4;
	}
	if ((p_fvf & D3DFVF_DIFFUSE) != 0) {
		p_layout->m_diffuse = (LegoS32) offset;
		offset += 4;
	}
	if ((p_fvf & D3DFVF_SPECULAR) != 0) {
		p_layout->m_specular = (LegoS32) offset;
		offset += 4;
	}
	p_layout->m_textureSets = (LegoU8) ((p_fvf & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT);
	if (p_layout->m_textureSets > 8) {
		return FALSE;
	}
	for (set = 0; set < p_layout->m_textureSets; ++set) {
		// D3DFVF_TEXCOORDSIZEn: 0 = 2 floats, 1 = 3, 2 = 4, 3 = 1.
		static const LegoU8 s_sizes[] = {2, 3, 4, 1};
		LegoU8 size = s_sizes[(p_fvf >> (16 + 2 * set)) & 3];
		p_layout->m_setSizes[set] = size;
		p_layout->m_sets[set] = (LegoS32) offset;
		offset += 4 * size;
	}
	p_layout->m_stride = offset;
	return TRUE;
}

// ---------------------------------------------------------------------------
// Textures.

static LegoBool32 HostGlDescribeDxt(D3DFORMAT p_format, HostGlTextureFormat* p_info)
{
	switch ((DWORD) p_format) {
	case D3DFMT_DXT1:
		p_info->m_internalFormat = GL_COMPRESSED_RGBA_S3TC_DXT1_EXT;
		p_info->m_blockBytes = 8;
		return TRUE;
	case D3DFMT_DXT3:
		p_info->m_internalFormat = GL_COMPRESSED_RGBA_S3TC_DXT3_EXT;
		p_info->m_blockBytes = 16;
		return TRUE;
	case D3DFMT_DXT5:
		p_info->m_internalFormat = GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
		p_info->m_blockBytes = 16;
		return TRUE;
	default:
		return FALSE; // DXT2 / DXT4 (premultiplied alpha) have no GL format
	}
}

LegoBool32 HostGlDescribeTextureFormat(
	D3DFORMAT p_format,
	const HostGlFeatures* p_features,
	HostGlTextureFormat* p_info
)
{
	LegoBool32 gles = p_features->m_gles;
	memset(p_info, 0, sizeof(*p_info));
	p_info->m_conversion = e_hostGlTexelsAsTheyAre;
	switch ((DWORD) p_format) {
	case D3DFMT_A8R8G8B8:
	case D3DFMT_X8R8G8B8:
		p_info->m_bytesPerPixel = 4;
		p_info->m_uploadBytesPerPixel = 4;
		if (!gles) {
			// Read as 32-bit numbers in host order: no conversion on any host.
			// An X format's internal RGB ignores the undefined alpha byte.
			p_info->m_internalFormat = p_format == D3DFMT_A8R8G8B8 ? GL_RGBA : GL_RGB;
			p_info->m_format = GL_BGRA;
			p_info->m_type = GL_UNSIGNED_INT_8_8_8_8_REV;
		}
		else if (p_format == D3DFMT_A8R8G8B8 && p_features->m_bgra && !p_features->m_bigEndian) {
			// EXT_texture_format_BGRA8888 reads B, G, R, A bytes: the
			// numbers' bytes on a little-endian host.
			p_info->m_internalFormat = GL_BGRA;
			p_info->m_format = GL_BGRA;
			p_info->m_type = GL_UNSIGNED_BYTE;
		}
		else {
			p_info->m_internalFormat = GL_RGBA;
			p_info->m_format = GL_RGBA;
			p_info->m_type = GL_UNSIGNED_BYTE;
			p_info->m_conversion = p_format == D3DFMT_A8R8G8B8 ? e_hostGlTexelsArgb8ToRgba : e_hostGlTexelsXrgb8ToRgba;
		}
		return TRUE;
	case D3DFMT_R5G6B5:
		// The same bit layout in both APIs (a 16-bit number in host order).
		p_info->m_bytesPerPixel = p_info->m_uploadBytesPerPixel = 2;
		p_info->m_internalFormat = GL_RGB;
		p_info->m_format = GL_RGB;
		p_info->m_type = GL_UNSIGNED_SHORT_5_6_5;
		return TRUE;
	case D3DFMT_A1R5G5B5:
	case D3DFMT_X1R5G5B5:
		p_info->m_bytesPerPixel = p_info->m_uploadBytesPerPixel = 2;
		if (!gles) {
			p_info->m_internalFormat = p_format == D3DFMT_A1R5G5B5 ? GL_RGBA : GL_RGB;
			p_info->m_format = GL_BGRA;
			p_info->m_type = GL_UNSIGNED_SHORT_1_5_5_5_REV;
		}
		else {
			p_info->m_internalFormat = GL_RGBA;
			p_info->m_format = GL_RGBA;
			p_info->m_type = GL_UNSIGNED_SHORT_5_5_5_1;
			p_info->m_conversion =
				p_format == D3DFMT_A1R5G5B5 ? e_hostGlTexelsArgb1555ToRgba5551 : e_hostGlTexelsXrgb1555ToRgba5551;
		}
		return TRUE;
	case D3DFMT_A4R4G4B4:
	case D3DFMT_X4R4G4B4:
		p_info->m_bytesPerPixel = p_info->m_uploadBytesPerPixel = 2;
		if (!gles) {
			p_info->m_internalFormat = p_format == D3DFMT_A4R4G4B4 ? GL_RGBA : GL_RGB;
			p_info->m_format = GL_BGRA;
			p_info->m_type = GL_UNSIGNED_SHORT_4_4_4_4_REV;
		}
		else {
			p_info->m_internalFormat = GL_RGBA;
			p_info->m_format = GL_RGBA;
			p_info->m_type = GL_UNSIGNED_SHORT_4_4_4_4;
			p_info->m_conversion =
				p_format == D3DFMT_A4R4G4B4 ? e_hostGlTexelsArgb4444ToRgba4444 : e_hostGlTexelsXrgb4444ToRgba4444;
		}
		return TRUE;
	case D3DFMT_DXT1:
	case D3DFMT_DXT2:
	case D3DFMT_DXT3:
	case D3DFMT_DXT4:
	case D3DFMT_DXT5:
		// Uploaded as they are with EXT_texture_compression_s3tc; without it
		// reported unsupported, and the game keeps its textures uncompressed
		// (docs/renderer-port.md 3.5).
		return p_features->m_s3tc && HostGlDescribeDxt(p_format, p_info);
	default:
		return FALSE; // R8G8B8, palettes, luminance, bump and the rest
	}
}

void HostGlConvertTexels(
	const HostGlTextureFormat* p_info,
	const BYTE* p_source,
	LegoU32 p_pitch,
	LegoU32 p_width,
	LegoU32 p_height,
	BYTE* p_destination
)
{
	LegoU32 x;
	LegoU32 y;
	for (y = 0; y < p_height; ++y) {
		const BYTE* row = p_source + y * p_pitch;
		switch (p_info->m_conversion) {
		case e_hostGlTexelsArgb8ToRgba:
		case e_hostGlTexelsXrgb8ToRgba:
			for (x = 0; x < p_width; ++x) {
				LegoU32 p = ((const LegoU32*) row)[x];
				p_destination[0] = (BYTE) (p >> 16);
				p_destination[1] = (BYTE) (p >> 8);
				p_destination[2] = (BYTE) p;
				p_destination[3] = p_info->m_conversion == e_hostGlTexelsXrgb8ToRgba ? (BYTE) 0xff : (BYTE) (p >> 24);
				p_destination += 4;
			}
			break;
		case e_hostGlTexelsArgb1555ToRgba5551:
		case e_hostGlTexelsXrgb1555ToRgba5551:
			for (x = 0; x < p_width; ++x) {
				LegoU16 p = ((const LegoU16*) row)[x];
				if (p_info->m_conversion == e_hostGlTexelsXrgb1555ToRgba5551) {
					p |= 0x8000;
				}
				((LegoU16*) p_destination)[0] = (LegoU16) ((p << 1) | (p >> 15));
				p_destination += 2;
			}
			break;
		case e_hostGlTexelsArgb4444ToRgba4444:
		case e_hostGlTexelsXrgb4444ToRgba4444:
			for (x = 0; x < p_width; ++x) {
				LegoU16 p = ((const LegoU16*) row)[x];
				if (p_info->m_conversion == e_hostGlTexelsXrgb4444ToRgba4444) {
					p |= 0xf000;
				}
				((LegoU16*) p_destination)[0] = (LegoU16) ((p << 4) | (p >> 12));
				p_destination += 2;
			}
			break;
		default: {
			LegoU32 bytes = p_info->m_bytesPerPixel * p_width;
			memcpy(p_destination, row, bytes);
			p_destination += bytes;
			break;
		}
		}
	}
}

LegoU32 HostGlSurfaceBytes(D3DFORMAT p_format, LegoU32 p_width, LegoU32 p_height, LegoU32* p_pitch)
{
	LegoU32 pitch;
	LegoU32 rows = p_height;
	switch ((DWORD) p_format) {
	case D3DFMT_DXT1:
		// One row of 4 x 4 blocks per "row" (Direct3D's pitch for DXT).
		pitch = ((p_width + 3) / 4) * 8;
		rows = (p_height + 3) / 4;
		break;
	case D3DFMT_DXT2:
	case D3DFMT_DXT3:
	case D3DFMT_DXT4:
	case D3DFMT_DXT5:
		pitch = ((p_width + 3) / 4) * 16;
		rows = (p_height + 3) / 4;
		break;
	case D3DFMT_A8R8G8B8:
	case D3DFMT_X8R8G8B8:
		pitch = p_width * 4;
		break;
	case D3DFMT_R5G6B5:
	case D3DFMT_X1R5G5B5:
	case D3DFMT_A1R5G5B5:
	case D3DFMT_A4R4G4B4:
	case D3DFMT_X4R4G4B4:
		pitch = p_width * 2;
		break;
	default:
		pitch = 0;
		break;
	}
	if (p_pitch != NULL) {
		*p_pitch = pitch;
	}
	return pitch * rows;
}

LegoBool32 HostGlConvertReadback(
	const BYTE* p_rgba,
	LegoU32 p_width,
	LegoU32 p_height,
	D3DFORMAT p_format,
	BYTE* p_destination,
	LegoU32 p_pitch
)
{
	LegoU32 x;
	LegoU32 y;
	for (y = 0; y < p_height; ++y) {
		const BYTE* source = p_rgba + (p_height - 1 - y) * p_width * 4; // GL rows come bottom-up
		BYTE* row = p_destination + y * p_pitch;
		for (x = 0; x < p_width; ++x, source += 4) {
			LegoU32 r = source[0];
			LegoU32 g = source[1];
			LegoU32 b = source[2];
			switch ((DWORD) p_format) {
			case D3DFMT_A8R8G8B8:
			case D3DFMT_X8R8G8B8:
				((LegoU32*) row)[x] = 0xff000000u | (r << 16) | (g << 8) | b;
				break;
			case D3DFMT_R5G6B5:
				((LegoU16*) row)[x] = (LegoU16) (((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
				break;
			case D3DFMT_X1R5G5B5:
			case D3DFMT_A1R5G5B5:
				((LegoU16*) row)[x] = (LegoU16) (0x8000 | ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3));
				break;
			default:
				return FALSE;
			}
		}
	}
	return TRUE;
}

// One texel as 0xAARRGGBB (8 bits a channel, the high bits repeated into
// the low ones); FALSE for a format this does not handle.
static LegoBool32 HostGlDecodeTexel(D3DFORMAT p_format, const BYTE* p_texel, LegoU32* p_argb)
{
	LegoU32 p;
	LegoU32 a;
	LegoU32 r;
	LegoU32 g;
	LegoU32 b;
	switch ((DWORD) p_format) {
	case D3DFMT_A8R8G8B8:
		*p_argb = *(const LegoU32*) p_texel;
		return TRUE;
	case D3DFMT_X8R8G8B8:
		*p_argb = *(const LegoU32*) p_texel | 0xff000000u;
		return TRUE;
	case D3DFMT_R5G6B5:
		p = *(const LegoU16*) p_texel;
		r = (p >> 11) & 0x1f;
		g = (p >> 5) & 0x3f;
		b = p & 0x1f;
		*p_argb = 0xff000000u | (((r << 3) | (r >> 2)) << 16) | (((g << 2) | (g >> 4)) << 8) | ((b << 3) | (b >> 2));
		return TRUE;
	case D3DFMT_X1R5G5B5:
	case D3DFMT_A1R5G5B5:
		p = *(const LegoU16*) p_texel;
		a = p_format == D3DFMT_X1R5G5B5 || (p & 0x8000) != 0 ? 0xff : 0;
		r = (p >> 10) & 0x1f;
		g = (p >> 5) & 0x1f;
		b = p & 0x1f;
		*p_argb = (a << 24) | (((r << 3) | (r >> 2)) << 16) | (((g << 3) | (g >> 2)) << 8) | ((b << 3) | (b >> 2));
		return TRUE;
	case D3DFMT_A4R4G4B4:
	case D3DFMT_X4R4G4B4:
		p = *(const LegoU16*) p_texel;
		a = p_format == D3DFMT_X4R4G4B4 ? 0xf : (p >> 12) & 0xf;
		r = (p >> 8) & 0xf;
		g = (p >> 4) & 0xf;
		b = p & 0xf;
		*p_argb = ((a * 0x11) << 24) | ((r * 0x11) << 16) | ((g * 0x11) << 8) | (b * 0x11);
		return TRUE;
	default:
		return FALSE;
	}
}

static LegoBool32 HostGlEncodeTexel(D3DFORMAT p_format, LegoU32 p_argb, BYTE* p_texel)
{
	LegoU32 a = p_argb >> 24;
	LegoU32 r = (p_argb >> 16) & 0xff;
	LegoU32 g = (p_argb >> 8) & 0xff;
	LegoU32 b = p_argb & 0xff;
	switch ((DWORD) p_format) {
	case D3DFMT_A8R8G8B8:
	case D3DFMT_X8R8G8B8:
		*(LegoU32*) p_texel = p_argb;
		return TRUE;
	case D3DFMT_R5G6B5:
		*(LegoU16*) p_texel = (LegoU16) (((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
		return TRUE;
	case D3DFMT_X1R5G5B5:
	case D3DFMT_A1R5G5B5:
		*(LegoU16*) p_texel = (LegoU16) (((a >= 0x80 || p_format == D3DFMT_X1R5G5B5) ? 0x8000 : 0) | ((r >> 3) << 10) |
										 ((g >> 3) << 5) | (b >> 3));
		return TRUE;
	case D3DFMT_A4R4G4B4:
	case D3DFMT_X4R4G4B4:
		*(LegoU16*) p_texel = (LegoU16) (((p_format == D3DFMT_X4R4G4B4 ? 0xf : a >> 4) << 12) | ((r >> 4) << 8) |
										 ((g >> 4) << 4) | (b >> 4));
		return TRUE;
	default:
		return FALSE;
	}
}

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
)
{
	LegoU32 sourceBytes = HostGlSurfaceBytes(p_sourceFormat, 1, 1, NULL);
	LegoU32 destinationBytes = HostGlSurfaceBytes(p_destinationFormat, 1, 1, NULL);
	LegoU32 x;
	LegoU32 y;
	LegoU32 argb;
	if (sourceBytes == 0 || destinationBytes == 0 || p_sourceWidth == 0 || p_sourceHeight == 0 ||
		!HostGlDecodeTexel(p_sourceFormat, p_source, &argb) || (DWORD) p_destinationFormat == D3DFMT_DXT1 ||
		!HostGlEncodeTexel(p_destinationFormat, argb, p_destination)) {
		return FALSE;
	}
	for (y = 0; y < p_destinationHeight; ++y) {
		const BYTE* row = p_source + (y * p_sourceHeight / p_destinationHeight) * p_sourcePitch;
		BYTE* out = p_destination + y * p_destinationPitch;
		for (x = 0; x < p_destinationWidth; ++x) {
			HostGlDecodeTexel(p_sourceFormat, row + (x * p_sourceWidth / p_destinationWidth) * sourceBytes, &argb);
			HostGlEncodeTexel(p_destinationFormat, argb, out + x * destinationBytes);
		}
	}
	return TRUE;
}

// ---------------------------------------------------------------------------
// Caps.

void HostGlFillCaps(const HostGlFeatures* p_features, D3DCAPS8* p_caps)
{
	// docs/renderer-port.md 3.7: modelled on the traced adapter, so the game
	// takes the same paths as on Windows. What it reads steers it.
	LegoU32 maxTexture = p_features->m_maxTextureSize != 0 ? p_features->m_maxTextureSize : 2048;
	LegoU32 units = p_features->m_textureUnits != 0 ? p_features->m_textureUnits : 8;
	memset(p_caps, 0, sizeof(*p_caps));
	if (maxTexture > 2048) {
		maxTexture = 2048;
	}
	if (units > 4) {
		units = 4;
	}
	p_caps->DeviceType = D3DDEVTYPE_HAL;
	p_caps->Caps2 = D3DCAPS2_CANRENDERWINDOWED;
	p_caps->PresentationIntervals = D3DPRESENT_INTERVAL_IMMEDIATE | D3DPRESENT_INTERVAL_ONE;
	// No SEPARATETEXTUREMEMORIES: one texture memory.
	p_caps->DevCaps = D3DDEVCAPS_HWTRANSFORMANDLIGHT | D3DDEVCAPS_PUREDEVICE | D3DDEVCAPS_DRAWPRIMTLVERTEX |
					  D3DDEVCAPS_HWRASTERIZATION | D3DDEVCAPS_TEXTUREVIDEOMEMORY | D3DDEVCAPS_EXECUTEVIDEOMEMORY |
					  D3DDEVCAPS_TLVERTEXVIDEOMEMORY | D3DDEVCAPS_DRAWPRIMITIVES2 | D3DDEVCAPS_DRAWPRIMITIVES2EX;
	p_caps->PrimitiveMiscCaps = D3DPMISCCAPS_MASKZ | D3DPMISCCAPS_CULLNONE | D3DPMISCCAPS_CULLCW |
								D3DPMISCCAPS_CULLCCW | D3DPMISCCAPS_TSSARGTEMP;
	if (!p_features->m_gles) {
		p_caps->PrimitiveMiscCaps |= D3DPMISCCAPS_BLENDOP;
	}
	p_caps->RasterCaps = D3DPRASTERCAPS_DITHER | D3DPRASTERCAPS_ZTEST | D3DPRASTERCAPS_FOGTABLE |
						 D3DPRASTERCAPS_FOGVERTEX | D3DPRASTERCAPS_ZBIAS | D3DPRASTERCAPS_MIPMAPLODBIAS |
						 D3DPRASTERCAPS_WFOG | D3DPRASTERCAPS_FOGRANGE;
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
	p_caps->TextureAddressCaps =
		D3DPTADDRESSCAPS_WRAP | D3DPTADDRESSCAPS_MIRROR | D3DPTADDRESSCAPS_CLAMP | D3DPTADDRESSCAPS_INDEPENDENTUV;
	p_caps->LineCaps = D3DLINECAPS_TEXTURE | D3DLINECAPS_ZTEST | D3DLINECAPS_BLEND | D3DLINECAPS_ALPHACMP;
	p_caps->MaxTextureWidth = maxTexture;
	p_caps->MaxTextureHeight = maxTexture;
	p_caps->MaxTextureRepeat = 8192;
	p_caps->MaxTextureAspectRatio = maxTexture;
	p_caps->MaxAnisotropy = 1;
	p_caps->MaxVertexW = 1e10f;
	p_caps->GuardBandLeft = -1e8f;
	p_caps->GuardBandTop = -1e8f;
	p_caps->GuardBandRight = 1e8f;
	p_caps->GuardBandBottom = 1e8f;
	p_caps->StencilCaps = D3DSTENCILCAPS_KEEP | D3DSTENCILCAPS_ZERO | D3DSTENCILCAPS_REPLACE | D3DSTENCILCAPS_INCRSAT |
						  D3DSTENCILCAPS_DECRSAT | D3DSTENCILCAPS_INVERT | D3DSTENCILCAPS_INCR | D3DSTENCILCAPS_DECR;
	p_caps->FVFCaps = 8; // texture coordinate sets
	// Every operation the generated programs implement (not PREMODULATE and
	// the bump-map ones).
	p_caps->TextureOpCaps =
		D3DTEXOPCAPS_DISABLE | D3DTEXOPCAPS_SELECTARG1 | D3DTEXOPCAPS_SELECTARG2 | D3DTEXOPCAPS_MODULATE |
		D3DTEXOPCAPS_MODULATE2X | D3DTEXOPCAPS_MODULATE4X | D3DTEXOPCAPS_ADD | D3DTEXOPCAPS_ADDSIGNED |
		D3DTEXOPCAPS_ADDSIGNED2X | D3DTEXOPCAPS_SUBTRACT | D3DTEXOPCAPS_ADDSMOOTH | D3DTEXOPCAPS_BLENDDIFFUSEALPHA |
		D3DTEXOPCAPS_BLENDTEXTUREALPHA | D3DTEXOPCAPS_BLENDFACTORALPHA | D3DTEXOPCAPS_BLENDTEXTUREALPHAPM |
		D3DTEXOPCAPS_BLENDCURRENTALPHA | D3DTEXOPCAPS_MODULATEALPHA_ADDCOLOR | D3DTEXOPCAPS_MODULATECOLOR_ADDALPHA |
		D3DTEXOPCAPS_MODULATEINVALPHA_ADDCOLOR | D3DTEXOPCAPS_MODULATEINVCOLOR_ADDALPHA | D3DTEXOPCAPS_DOTPRODUCT3 |
		D3DTEXOPCAPS_MULTIPLYADD | D3DTEXOPCAPS_LERP;
	p_caps->MaxTextureBlendStages = units;
	p_caps->MaxSimultaneousTextures = units;
	p_caps->VertexProcessingCaps = D3DVTXPCAPS_TEXGEN | D3DVTXPCAPS_MATERIALSOURCE7 | D3DVTXPCAPS_DIRECTIONALLIGHTS |
								   D3DVTXPCAPS_POSITIONALLIGHTS | D3DVTXPCAPS_LOCALVIEWER;
	p_caps->MaxActiveLights = HOST_GL_LIGHTS;
	p_caps->MaxVertexBlendMatrices = 1;
	p_caps->MaxPointSize = 1.0f;
	p_caps->MaxPrimitiveCount = 0xffff;
	p_caps->MaxVertexIndex = 0xffff;
	p_caps->MaxStreams = 1;
	p_caps->MaxStreamStride = 256;
}

HRESULT HostGlCheckFormat(const HostGlFeatures* p_features, DWORD p_usage, D3DRESOURCETYPE p_type, D3DFORMAT p_format)
{
	HostGlTextureFormat info;
	if ((p_usage & D3DUSAGE_DEPTHSTENCIL) != 0) {
		// D24S8 (stencil shadows) where the context can make it, else D16.
		if (p_format == D3DFMT_D24S8) {
			return p_features->m_packedDepthStencil ? D3D_OK : D3DERR_NOTAVAILABLE;
		}
		return p_format == D3DFMT_D16 ? D3D_OK : D3DERR_NOTAVAILABLE;
	}
	if ((p_usage & D3DUSAGE_RENDERTARGET) != 0) {
		// Frame buffer object colour attachments.
		return p_format == D3DFMT_A8R8G8B8 || p_format == D3DFMT_X8R8G8B8 || p_format == D3DFMT_R5G6B5
				   ? D3D_OK
				   : D3DERR_NOTAVAILABLE;
	}
	if (p_type != D3DRTYPE_TEXTURE && p_type != D3DRTYPE_CUBETEXTURE && p_type != D3DRTYPE_SURFACE) {
		return D3DERR_NOTAVAILABLE;
	}
	return HostGlDescribeTextureFormat(p_format, p_features, &info) ? D3D_OK : D3DERR_NOTAVAILABLE;
}

// ---------------------------------------------------------------------------
// Frame pacing.

void HostGlParseFrameCap(const LegoChar* p_text, HostGlFrameCap* p_cap)
{
	p_cap->m_mode = e_hostGlFrameCapVSync;
	p_cap->m_rate = 0;
	if (p_text == NULL) {
		return;
	}
	while (*p_text == ' ' || *p_text == '	') {
		++p_text;
	}
	if ((p_text[0] == 'o' || p_text[0] == 'O') && (p_text[1] == 'f' || p_text[1] == 'F') &&
		(p_text[2] == 'f' || p_text[2] == 'F')) {
		p_cap->m_mode = e_hostGlFrameCapOff;
		return;
	}
	if (*p_text >= '0' && *p_text <= '9') {
		LegoU32 rate = 0;
		while (*p_text >= '0' && *p_text <= '9') {
			rate = rate < 100000 ? rate * 10 + (LegoU32) (*p_text - '0') : rate;
			++p_text;
		}
		p_cap->m_mode = rate == 0 ? e_hostGlFrameCapOff : e_hostGlFrameCapRate;
		p_cap->m_rate = rate;
	}
}

LegoS32 HostGlSwapInterval(const HostGlFrameCap* p_cap, LegoBool32 p_windowed, LegoBool32 p_fullscreenVSync)
{
	if (!p_windowed) {
		return p_fullscreenVSync ? 1 : 0;
	}
	return p_cap->m_mode == e_hostGlFrameCapVSync ? 1 : 0;
}

LegoU32 HostGlFrameLimitMillirate(const HostGlFrameCap* p_cap, LegoS32 p_refreshRate, LegoBool32 p_vsyncInEffect)
{
	LegoU32 refresh = p_refreshRate > 0 ? (LegoU32) p_refreshRate : 60;
	if (p_cap->m_mode == e_hostGlFrameCapOff) {
		return 0;
	}
	if (p_cap->m_mode == e_hostGlFrameCapRate) {
		return p_cap->m_rate * 1000;
	}
	return p_vsyncInEffect ? refresh * 1050 : refresh * 1000;
}

void HostGlFramePacerStart(HostGlFramePacer* p_pacer, HostU64 p_frequency, LegoU32 p_millirate)
{
	p_pacer->m_period = p_millirate != 0 ? p_frequency * 1000 / p_millirate : 0;
	p_pacer->m_next = 0;
}

HostU64 HostGlFramePacerWait(HostGlFramePacer* p_pacer, HostU64 p_now)
{
	HostU64 wait;
	if (p_pacer->m_period == 0) {
		return 0;
	}
	if (p_pacer->m_next == 0 || p_now >= p_pacer->m_next + p_pacer->m_period) {
		p_pacer->m_next = p_now + p_pacer->m_period;
		return 0;
	}
	wait = p_now < p_pacer->m_next ? p_pacer->m_next - p_now : 0;
	p_pacer->m_next += p_pacer->m_period;
	return wait;
}

#endif // !LR2_HOST_RENDER_D3D8

#endif // LR2_PLATFORM_LAYER
