#ifndef LR2_EDITORMODELS_H
#define LR2_EDITORMODELS_H

#include "decomp.h"
#include "memory/memoryheap.h"
#include "render/buffers/rendererbufferobjects.h"
#include "render/buffers/sourcevertexlayout.h"
#include "render/models/modelresource.h"
#include "types.h"

// Editor models: the meshes the development tools build at run time to show
// objects that are otherwise invisible (an AI quad of the computer cars'
// route, a spline's direction arrows and control point tangents). They are
// only built in development mode (application dispatch slot +0x14, always 0
// in the retail executable; the fork's /devmode option turns it on).

// A "cSourceVertexBuffer": vertices written in memory with the layout's
// offsets, then copied into a renderer vertex buffer (vertex buffer dispatch
// +0x10, CopyFromVertexData, which reads it as a RendererVertexDataView).
// m_layout.m_unk0x1a is the vertex count. Retail frees the data itself when
// m_ownsData is set; the struct has no destructor.
struct SourceVertexBuffer {
	SourceVertexLayout m_layout; // 0x00
	LegoU16 m_ownsData;          // 0x1c
	LegoU8* m_data;              // 0x20
	LegoU8* m_cursor;            // 0x24, unused by the editor models

	Vector3* Position(LegoS32 p_vertex) { return (Vector3*) (m_data + p_vertex * m_layout.m_stride + m_layout.m_positionOffset); }
	Vector3* Normal(LegoS32 p_vertex) { return (Vector3*) (m_data + p_vertex * m_layout.m_stride + m_layout.m_normalOffset); }
	RendererTextureCoordinate* TexCoord(LegoS32 p_vertex)
	{
		return (RendererTextureCoordinate*) (m_data + p_vertex * m_layout.m_stride + m_layout.m_texCoordOffset);
	}
};
DECOMP_SIZE_ASSERT(SourceVertexBuffer, 0x28);

// One texture stage of a draw packet (ModelPrimitiveTextureSlot) with the
// setter retail calls out of line (0x004b5fd0, thiscall).
struct EditorModelTextureSlot : ModelPrimitiveTextureSlot {
	void Set(LegoS32 p_value, LegoS16 p_texture, LegoU8 p_coordinateSet, LegoU8 p_flags);
};
DECOMP_SIZE_ASSERT(EditorModelTextureSlot, 8);

// Placement new without a matching placement delete: retail registers no
// exception cleanup around the constructors it runs in freshly allocated
// heap memory, which <new.h>'s placement form (it has a placement delete)
// would add under /GX.
enum EditorModelPlacement {
	e_editorModelPlacement
};

#pragma warning(disable : 4291) // no matching operator delete, on purpose
inline void* operator new(size_t, void* p_storage, EditorModelPlacement)
{
	return p_storage;
}

// Arrays from the game heap, built with the compiler's array constructor
// helper (0x00401020) as retail does for the model's texture groups.
enum EditorModelHeap {
	e_editorModelHeap
};

inline void* operator new(size_t p_bytes, EditorModelHeap)
{
	return AllocateHeapMemory(p_bytes);
}

// A 32-bit material colour built from its four bytes (retail writes the bytes
// to a stack word and reads the word back).
inline LegoU32 MakeEditorModelColor(LegoU8 p_red, LegoU8 p_green, LegoU8 p_blue, LegoU8 p_alpha)
{
	union {
		LegoU8 m_bytes[4];
		LegoU32 m_value;
	} color;
	color.m_bytes[0] = p_red;
	color.m_bytes[1] = p_green;
	color.m_bytes[2] = p_blue;
	color.m_bytes[3] = p_alpha;
	return color.m_value;
}

// The empty "MDL2" model header retail writes inline after allocating a
// ModelResource (0x48 bytes) for an editor model; the builders then turn it
// into an "MDL1" model with one texture group.
inline ModelResource* InitializeEditorModel(ModelResource* p_model)
{
	p_model->m_signature = 0x324c444d;
	p_model->m_hasSpecialPrimitives = 0;
	p_model->m_unk0x08 = 0;
	p_model->m_groups = NULL;
	p_model->m_specialGroup = NULL;
	p_model->m_bounds = NULL;
	p_model->m_skin = NULL;
	p_model->m_unk0x1c = NULL;
	p_model->m_groupCount = 0;
	p_model->m_unk0x24 = 1;
	p_model->m_unk0x28 = NULL;
	p_model->m_resources.m_ids = NULL;
	p_model->m_resources.m_textureCount = 0;
	p_model->m_resources.m_materialCount = 0;
	p_model->m_collisionData = NULL;
	p_model->m_collisionDataSize = 0;
	return p_model;
}

// "Game Data\Editor Only\Control Point\Models\1 meter white diamond.MD2":
// the model path the AI quads and splines bind before replacing the model with
// the one they build. Each of the two units has its own copy (0x00679c48 in
// the AI unit, 0x0067b7c8 in the spline object unit).
#define EDITOR_CONTROL_POINT_MODEL_PATH "Game Data\\Editor Only\\Control Point\\Models\\1 meter white diamond.MD2"

// The identity rotation (0, 0, 0, 1) the editor models are bound with; retail
// 0x0067b700, filled by the spline object unit's static initialiser 0x004d0c10.
extern const LegoFloat g_editorModelRotation[4];

#endif // LR2_EDITORMODELS_H
