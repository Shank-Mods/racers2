#include "game/ai/aisupervisor.h"

#include "core/application/application.h"
#include "core/strings/charbuffer128.h"
#include "floatorder.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/race/racesupport.h"
#include "game/world/editormodels.h"
#include "math/matrix3.h"
#include "math/spline.h"
#include "memory/memoryblock.h"
#include "memory/memoryheap.h"
#include "physics/dynamics/physicallifecycle.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/buffers/rendererbufferobjects.h"
#include "render/buffers/sourcevertexlayout.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/debug/editorview.h"
#include "render/resources/renderermaterialloading.h"

#include <math.h>
#include <new.h>
#include <stdio.h>
#include <string.h>

GameObject* __cdecl FindGameObjectByName(const LegoChar* p_name, LegoU32 p_unused, const LegoU32* p_typeMask); // 4a37f0
void __fastcall ToggleGameObjectFlag(LegoU32* p_mask, void*, LegoU32 p_bitIndex);                              // 4a3a60
void __fastcall FUN_004b60c0(void* p_this, void*, void* p_entry); // registers an AI section with its supervisor

struct AIObjectDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getAllocationSize)(GameObject*, void*);
};
DECOMP_SIZE_ASSERT(AIObjectDispatch, 0x54);

static LegoU32 __fastcall GetAISectionAllocationSize(GameObject*, void*);
static void __fastcall InitializeAISection(GameObject* p_object, void*);
static LegoU32 __fastcall GetAIQuadAllocationSize(GameObject*, void*);
static GameObject* __fastcall DestroyAIQuad(GameObject* p_object, void*, LegoU32 p_flags);
static void __fastcall InitializeAIQuad(GameObject* p_object, void*);
static void __fastcall RemoveAIQuad(GameObject* p_object, void*);
static LegoU32 __fastcall GetAISupervisorAllocationSize(GameObject*, void*);
static void __fastcall InitializeAISupervisor(GameObject* p_object, void*);

// Shared retail bodies reused by these tables: 0x004047a0 (xor eax, eax;
// ret 4) and 0x004ba110 (mov eax, 3; ret). The rebuild points the latter at
// GetFileStorageMode, which has the same bytes; the linker folds the two, and
// a second copy here would flip which name the report keeps.
LegoBool32 __stdcall IsCollisionSweepPositionClear(CollisionProxy* p_proxy);
LegoS32 GetFileStorageMode();

#define AI_OBJECT_DISPATCH_FULL(p_destroy, p_initialize, p_isActive, p_update, p_remove, p_size)                     \
	{{(p_destroy),                                                                                                      \
	  &GameObjectBaseApplyChildTransform,                                                                               \
	  &GameObjectBaseNoOp,                                                                                              \
	  &GameObjectBaseNoOp,                                                                                              \
	  (p_initialize),                                                                                                   \
	  (p_isActive),                                                                                                     \
	  (p_update),                                                                                                       \
	  (p_remove),                                                                                                       \
	  &GameObjectBaseZero,                                                                                              \
	  &GameObjectBaseZero,                                                                                              \
	  &GameObjectBaseNoOp,                                                                                              \
	  &GameObjectBaseNoOp,                                                                                              \
	  &GameObjectBaseDrawChild,                                                                                         \
	  &GameObjectBaseNoOpOneArgument,                                                                                   \
	  &GameObjectBaseZero,                                                                                              \
	  &GameObjectBaseNoOpTwoArguments,                                                                                  \
	  &GameObjectBaseZero,                                                                                              \
	  &GameObjectBaseZeroTwoArguments,                                                                                  \
	  &GameObjectBaseUpdateRegion,                                                                                      \
	  &GameObjectBaseNoOpOneArgument},                                                                                  \
	 (p_size)}
#define AI_OBJECT_DISPATCH(p_initialize, p_isActive, p_update, p_size)                                               \
	AI_OBJECT_DISPATCH_FULL(&GameObjectBaseDestroy, p_initialize, p_isActive, p_update, &GameObjectBaseRemove, p_size)

// GLOBAL: LEGORACERS2 0x00535d6c
static const AIObjectDispatch g_aiSectionDispatch =
	AI_OBJECT_DISPATCH(&InitializeAISection, &GameObjectBaseTrue, &GameObjectBaseZeroOneArgument, &GetAISectionAllocationSize);

// GLOBAL: LEGORACERS2 0x00535dc0
static const AIObjectDispatch g_aiQuadDispatch = AI_OBJECT_DISPATCH_FULL(
	&DestroyAIQuad,
	&InitializeAIQuad,
	&GameObjectBaseTrue,
	&GameObjectBaseZeroOneArgument,
	&RemoveAIQuad,
	&GetAIQuadAllocationSize
);

// GLOBAL: LEGORACERS2 0x00535e14
static const AIObjectDispatch g_aiSupervisorDispatch = AI_OBJECT_DISPATCH(
	&InitializeAISupervisor,
	&GameObjectBaseZero,
	(GameObjectDispatchView::ValueArgument) &IsCollisionSweepPositionClear,
	&GetAISupervisorAllocationSize
);

#undef AI_OBJECT_DISPATCH
#undef AI_OBJECT_DISPATCH_FULL

static inline void CopyAISectionData(AISection* p_section, const AISectionTemplate* p_template)
{
	p_section->m_index = p_template->m_index;
	p_section->m_marked = p_template->m_marked;
	p_section->m_unk0xa2 = p_template->m_unk0x7a;
	p_section->m_unk0xa4 = p_template->m_unk0x7c;
}

// FUNCTION: LEGORACERS2 0x004b5680
AISection::AISection(AISectionTemplate* p_template) : GameObject(e_gameObjectClass9, &p_template->m_base, NULL)
{
	CopyAISectionData(this, p_template);
	m_vtable = &g_aiSectionDispatch.m_base;
}

// Retail 0x004b56d0 (inside the inventory entry at 0x004b5680).
static LegoU32 __fastcall GetAISectionAllocationSize(GameObject*, void*)
{
	return sizeof(AISection);
}

// Retail 0x004b56e0 (slot +0x10; inside the inventory entry at 0x004b5680).
// Outside development mode the section finds its supervisor by name, on its
// own layer (or any layer for layer 0xfc), and registers itself there.
static void __fastcall InitializeAISection(GameObject* p_object, void*)
{
	AISection* section = (AISection*) p_object;
	section->Initialize();
	AISectionTemplate* source = (AISectionTemplate*) section->m_template;
	CopyAISectionData(section, source);
	for (LegoS32 index = 0; index < 8; index++) {
		section->m_next[index] = source->m_next[index];
		section->m_previous[index] = source->m_previous[index];
	}
	for (LegoS32 record = 0; record < 8; record++) {
		memcpy(&section->m_records[record], &source->m_records[record], sizeof(section->m_records[record]));
	}
	if (GetApplication()->IsDevelopmentMode() != FALSE) {
		return;
	}
	LegoU8 layer = (LegoU8) (source->m_base.m_flags >> 5);
	LegoU32 mask[8];
	LegoU32 fill = layer == 0xfc ? 0xffffffff : 0;
	for (LegoS32 word = 0; word < 8; word++) {
		mask[word] = fill;
	}
	if (layer != 0xfc) {
		ToggleGameObjectFlag(mask, NULL, layer);
	}
	section->m_supervisor = FindGameObjectByName(source->m_base.m_second.m_data, 1, mask);
	FUN_004b60c0(section->m_supervisor, NULL, section);
}

// The AI quad's editor model: its material and texture, shared by every quad
// (each MakeModel loads them again and overwrites the ids, and each removal
// releases the last ones; retail behaviour).
// GLOBAL: LEGORACERS2 0x00679bc4
static LegoS16 g_aiQuadMaterial;

// GLOBAL: LEGORACERS2 0x00679c44
static LegoS16 g_aiQuadTexture;

// Filled by the static initialiser at 0x004b57e0 (not annotated: compiler
// generated; roadmap step 4).
// GLOBAL: LEGORACERS2 0x00679c48
static CharBuffer128 g_aiQuadControlPointModelPath(EDITOR_CONTROL_POINT_MODEL_PATH);

// The corners start at the spline default point (math/spline.h); setup
// copies the template's corners over them.

// FUNCTION: LEGORACERS2 0x004b57f0
AIQuad::AIQuad(AIQuadTemplate* p_template) : GameObject(e_gameObjectClass9, &p_template->m_base, NULL)
{
	m_model = NULL;
	for (LegoS32 corner = 0; corner < 4; corner++) {
		m_corners[corner] = g_splineDefaultPoint;
	}
	m_vtable = &g_aiQuadDispatch.m_base;
}

// Retail 0x004b5850 (inside the inventory entry at 0x004b57f0).
static LegoU32 __fastcall GetAIQuadAllocationSize(GameObject*, void*)
{
	return sizeof(AIQuad);
}

// FUNCTION: LEGORACERS2 0x004b5860
static GameObject* __fastcall DestroyAIQuad(GameObject* p_object, void*, LegoU32 p_flags)
{
	((AIQuad*) p_object)->~AIQuad();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

static inline void CopyAIQuadCorners(AIQuad* p_quad, const AIQuadTemplate* p_template)
{
	for (LegoS32 corner = 0; corner < 4; corner++) {
		p_quad->m_corners[corner] = p_template->m_corners[corner];
	}
	p_quad->m_unk0x8c = p_template->m_unk0x64;
}

// Retail 0x004b5880 (slot +0x10; inside the inventory entry at 0x004b5860).
// PS2 AIQuad::InitialiseObject. In development mode the quad binds the
// control point model, replaces it with an empty model and builds the quad
// into it (MakeModel). Fork change: retail tests development mode only;
// ShouldBuildEditorModels also builds the model for "/editorview".
//
// Fork changes (no effect without "/editorview" or "/devmode"): the model is
// built only once (retail builds a new one, leaking the old, each time the
// race restarts and sets the objects up again), and it is bound a little
// above the corners (k_editorAIQuadLift) so it does not flicker against or
// hide under the road it lies on.
static void __fastcall InitializeAIQuad(GameObject* p_object, void*)
{
	AIQuad* quad = (AIQuad*) p_object;
	if (ShouldBuildEditorModels() != FALSE && quad->m_unk0x48 == NULL) {
		CopyAIQuadCorners(quad, (const AIQuadTemplate*) quad->m_template);
		LegoFloat position[3];
		position[0] = 0.0f;
		position[1] = k_editorAIQuadLift; // fork: retail binds at 0
		position[2] = 0.0f;
		quad->m_model = NULL;
		ConstructGameObjectModelBinding(
			quad,
			NULL,
			(const LegoU8*) g_aiQuadControlPointModelPath.m_data,
			position,
			g_editorModelRotation,
			1
		);
		void* storage = AllocateHeapMemory(sizeof(ModelResource));
		quad->m_model = storage != NULL ? InitializeEditorModel((ModelResource*) storage) : NULL;
		quad->MakeModel();
		((GameObjectModelBinding*) quad->m_unk0x48)->m_model = quad->m_model;
	}
	quad->Initialize();
	AIQuadTemplate* source = (AIQuadTemplate*) quad->m_template;
	CopyAIQuadCorners(quad, source);
	if (source->m_unk0x96 == 1) {
		source->m_unk0x96 = 100;
	}
}

// Releases the editor model and the shared material and texture.
// Fork change: ShouldBuildEditorModels in place of development mode, as above.
// STUB: LEGORACERS2 0x004b59f0
static void __fastcall RemoveAIQuad(GameObject* p_object, void*)
{
	if (ShouldBuildEditorModels() != FALSE && p_object->m_unk0x48 != NULL) {
		((GameObjectModelBinding*) p_object->m_unk0x48)->ReleaseGameObjectModelBindingResources();
		p_object->DestroyModelBinding();
		g_displayRenderer->ReleaseAuxiliaryResource(g_aiQuadMaterial);
		g_displayRenderer->ReleaseTextureResourceReference(g_aiQuadTexture, 1);
	}
	p_object->Remove();
}

// FUNCTION: LEGORACERS2 0x004b5a50
AIQuad::~AIQuad()
{
	m_vtable = &g_aiQuadDispatch.m_base;
}

// PS2 AIQuad::MakeModel. Turns m_model into one textured quad over the four
// corners ("AI.tga", white material), facing up and drawn from both sides
// (four triangles: 0-1-2, 0-2-1, 0-2-3, 0-3-2).
// STUB: LEGORACERS2 0x004b5a60
void AIQuad::MakeModel()
{
	RendererMaterialProperties material;
	material.m_color0 = MakeEditorModelColor(0xff, 0xff, 0xff, 0xff);
	material.m_color1 = MakeEditorModelColor(0xff, 0xff, 0xff, 0xff);
	material.m_color2 = MakeEditorModelColor(0xff, 0xff, 0xff, 0xff);
	material.m_color1Scale = 0.8f;
	material.m_powerScale = 0.2f;
	material.m_modeFactor = 0.0f;
	material.m_mode = 0;
	g_aiQuadMaterial = (LegoS16) g_displayRenderer->LoadRendererMaterial(&material, 1);
	// Fork change: retail calls CreateTextureResource directly; the fork's
	// helper answers -1 (an untextured white quad) when AI.tga is missing, as
	// in the retail install.
	g_aiQuadTexture = (LegoS16) CreateEditorModelTexture("Game Data\\Editor Only\\Common\\Textures\\AI.tga");

	m_model->m_signature = 0x314c444d;
	ModelResource* model = m_model;
	model->m_groupCount = 1;
	ModelTextureGroup* group =
		new (e_editorModelHeap) ModelTextureGroup[1];
	model->m_groups = group;
	group->m_type = 1;
	m_model->m_groups->m_primitiveCount = 1;
	LegoU32* block = (LegoU32*) AllocateHeapMemory(sizeof(LegoU32) + sizeof(ModelPrimitiveTextureRecord));
	ModelPrimitiveTextureRecord* packet;
	if (block != NULL) {
		*block = 1; // the array cookie ModelTextureGroup::ReleaseStorage reads
		packet = new (block + 1, e_editorModelPlacement) ModelPrimitiveTextureRecord();
	}
	else {
		packet = NULL;
	}
	m_model->m_groups->m_primitives = packet;
	m_model->m_groups->m_primitives->m_material = g_aiQuadMaterial;
	packet = m_model->m_groups->m_primitives;
	packet->m_unk0x14 = 0;
	packet->m_slotCount = 0;
	packet->m_coordinateSetCount = 1;
	packet = m_model->m_groups->m_primitives;
	LegoS16 slot = packet->m_slotCount;
	if (slot < 4) {
		packet->m_slotCount = slot + 1;
		((EditorModelTextureSlot*) &packet->m_slots[slot])->Set(0, g_aiQuadTexture, 0, 0);
		packet->m_unk0x14 |= 1;
	}
	m_model->m_groups->m_primitives->m_primitiveCount = 4;
	m_model->m_groups->m_primitives->m_vertexCount = 4;
	packet = m_model->m_groups->m_primitives;
	packet->m_vertexBuffer = DecompThiscall(
		&((const RendererMainDispatch*) g_displayRenderer->m_vtable)->m_createVertexBuffer,
		g_displayRenderer,
		0xb,
		packet->m_vertexCount,
		1,
		0
	);

	// Position, normal and one set of texture coordinates per vertex.
	SourceVertexBuffer vertices;
	vertices.Initialize(0xb, 4, 1, 4);
	vertices.m_data = (LegoU8*) GetMemoryHeap()->Allocate(
		vertices.m_unk0x1a * vertices.m_stride,
		"cSourceVertexBuffer"
	);
	vertices.m_ownsData = 1;
	Vector3 up;
	up.m_x = 0.0f;
	up.m_y = 1.0f;
	up.m_z = 0.0f;
	RendererTextureCoordinate coordinate;
	*vertices.Position(0) = m_corners[0];
	*vertices.Normal(0) = up;
	coordinate.m_u = 0.0f;
	coordinate.m_v = 0.0f;
	*vertices.TexCoord(0) = coordinate;
	*vertices.Position(1) = m_corners[1];
	*vertices.Normal(1) = up;
	coordinate.m_u = 1.0f;
	coordinate.m_v = 0.0f;
	*vertices.TexCoord(1) = coordinate;
	*vertices.Position(2) = m_corners[2];
	*vertices.Normal(2) = up;
	coordinate.m_u = 1.0f;
	coordinate.m_v = 1.0f;
	*vertices.TexCoord(2) = coordinate;
	*vertices.Position(3) = m_corners[3];
	*vertices.Normal(3) = up;
	coordinate.m_u = 0.0f;
	coordinate.m_v = 1.0f;
	*vertices.TexCoord(3) = coordinate;
	RendererVertexBuffer* vertexBuffer = m_model->m_groups->m_primitives->m_vertexBuffer;
	DecompThiscallVoid(
		&((const RendererVertexBufferDispatch*) vertexBuffer->m_vtable)->m_copyFromVertexData,
		vertexBuffer,
		(RendererVertexDataView*) &vertices,
		0
	);
	*(LegoFloat*) &m_model->m_unk0x08 = 10000.0f;

	packet = m_model->m_groups->m_primitives;
	packet->m_indexBuffer = DecompThiscall(
		&((const RendererMainDispatch*) g_displayRenderer->m_vtable)->m_createIndexBuffer,
		g_displayRenderer,
		0,
		packet->m_primitiveCount * 3
	);
	packet = m_model->m_groups->m_primitives;
	RendererIndexBuffer* indices = packet->m_indexBuffer;
	if (DecompThiscall(
			&((const RendererIndexBufferDispatch*) indices->m_vtable)->m_lock,
			indices,
			0,
			packet->m_primitiveCount * 3,
			1
		) == 1) {
		LegoU16 triangles[12];
		triangles[0] = 0;
		triangles[1] = 1;
		triangles[2] = 2;
		triangles[3] = 0;
		triangles[4] = 2;
		triangles[5] = 1;
		triangles[6] = 0;
		triangles[7] = 2;
		triangles[8] = 3;
		triangles[9] = 0;
		triangles[10] = 3;
		triangles[11] = 2;
		indices = m_model->m_groups->m_primitives->m_indexBuffer;
		CopyMemoryBlock(indices->m_writtenEnd, triangles, sizeof(triangles));
		indices->m_writtenEnd += sizeof(triangles);
		indices = m_model->m_groups->m_primitives->m_indexBuffer;
		DecompThiscallVoid(&((const RendererIndexBufferDispatch*) indices->m_vtable)->m_unlock, indices, 1, 1);
	}
	if (vertices.m_ownsData != 0 && vertices.m_data != NULL) {
		GetMemoryHeap()->Free(vertices.m_data);
	}
}

// Development tools only (editor models, occlusion generation).
// FUNCTION: LEGORACERS2 0x004b5f10
void SourceVertexLayout::Initialize(LegoU32 p_flags, LegoU16 p_unk0x1a, LegoS32 p_texCoordCount, LegoU32 p_alignment)
{
	m_stride = 0;
	m_unk0x1a = p_unk0x1a;
	m_texCoordCount = p_texCoordCount;
	m_flags = (LegoU16) p_flags;
	if (p_flags & 1) {
		m_positionOffset = 0;
		m_stride = 12;
	}
	LegoU32 mask = ~(p_alignment - 1);
	m_stride = (p_alignment + m_stride - 1) & mask;
	if (p_flags & 2) {
		m_normalOffset = m_stride;
		m_stride += 12;
	}
	m_stride = (p_alignment + m_stride - 1) & mask;
	if (p_alignment == 16) {
		if (p_flags & 0x14) {
			m_colorOffset = m_stride - 4;
		}
	}
	else {
		if (p_flags & 0x14) {
			m_colorOffset = m_stride;
			m_stride += 4;
		}
		m_stride = (p_alignment + m_stride - 1) & mask;
	}
	if ((p_flags & 8) && p_texCoordCount > 0) {
		m_texCoordOffset = m_stride;
		m_stride += p_texCoordCount * 8;
	}
	m_stride = (p_alignment + m_stride - 1) & mask;
}

// Fills one texture stage of a draw packet. Also used by the spline's
// editor model (0x004d2670).
// FUNCTION: LEGORACERS2 0x004b5fd0
void EditorModelTextureSlot::Set(LegoS32 p_value, LegoS16 p_texture, LegoU8 p_coordinateSet, LegoU8 p_flags)
{
	m_unk0x00 = p_value;
	m_texture = p_texture;
	m_coordinateSet = p_coordinateSet;
	m_flags = p_flags;
}

static inline void CopyAISupervisorData(AISupervisor* p_supervisor, const AISupervisorTemplate* p_template)
{
	p_supervisor->m_sectionCount = p_template->m_sectionCount;
	p_supervisor->m_unk0x45c = p_template->m_unk0x3c;
	p_supervisor->m_unk0x460 = p_template->m_unk0x38;
	p_supervisor->m_unk0x864 = p_template->m_unk0x34;
	p_supervisor->m_objectCount = 0;
}

// FUNCTION: LEGORACERS2 0x004b5ff0
AISupervisor::AISupervisor(AISupervisorTemplate* p_template) : GameObject(e_gameObjectClass8, &p_template->m_base, NULL)
{
	CopyAISupervisorData(this, p_template);
	m_vtable = &g_aiSupervisorDispatch.m_base;
}

// Retail 0x004b6050 (inside the inventory entry at 0x004b5ff0).
static LegoU32 __fastcall GetAISupervisorAllocationSize(GameObject*, void*)
{
	return sizeof(AISupervisor);
}

// STUB: LEGORACERS2 0x004b6060
static void __fastcall InitializeAISupervisor(GameObject* p_object, void*)
{
	((AISupervisor*) p_object)->Initialize();
	AISupervisor* supervisor = (AISupervisor*) p_object;
	CopyAISupervisorData(supervisor, (const AISupervisorTemplate*) supervisor->m_template);
	memset(supervisor->m_objects, 0, sizeof(supervisor->m_objects));
	memset(supervisor->m_sections, 0, sizeof(supervisor->m_sections));
}

// Creates the AI object (class p_className, for example "cCarAIObject") that
// drives p_mobile, links it to the supervisor and the mobile, and returns it.
// LegoRacer::InitialiseObject calls it with the racer's AI class name and 1.
// Retail stores and dereferences the result without a NULL check.
// STUB: LEGORACERS2 0x004b60d0
GameObject* __fastcall AddAISupervisorObject(
	AISupervisor* p_supervisor,
	void*,
	GameObject* p_mobile,
	CharBuffer24 p_className,
	LegoU32 p_flag
)
{
	// Retail's second name is the writable empty string at 0x00553888.
	CharBuffer24 secondName("");
	GameObjectTemplate objectTemplate;
	objectTemplate.m_flags = 0;
	objectTemplate.m_first = CharBuffer24("NoName");
	objectTemplate.m_second = secondName;
	objectTemplate.m_first = p_className;
	p_supervisor->m_objects[p_supervisor->m_objectCount] =
		g_gameObjectFactoryRegistry.ConstructByClassName(p_className.m_data, 0x34, &objectTemplate, TRUE);
	((AIObject*) p_supervisor->m_objects[p_supervisor->m_objectCount])->m_supervisor = p_supervisor;
	((AIObject*) p_supervisor->m_objects[p_supervisor->m_objectCount])->m_mobile = p_mobile;
	((AIObject*) p_supervisor->m_objects[p_supervisor->m_objectCount])->m_unk0x64 = p_flag;
	p_supervisor->m_objectCount++;
	return p_supervisor->m_objects[p_supervisor->m_objectCount - 1];
}

// Hands the AI object driving p_old to p_new and clears its 32 route
// records. PS2 AISupervisor::ChangeRegisteredObject.
// FUNCTION: LEGORACERS2 0x004b61b0
void __fastcall ChangeAISupervisorObject(void* p_supervisor, void*, GameObject* p_old, GameObject* p_new)
{
	GameObject* object = DecompThiscallFunction(&GetAISupervisorObject, p_supervisor, p_old);
	if (object != NULL) {
		LegoU8* bytes = (LegoU8*) object;
		*(GameObject**) (bytes + 0x58) = p_new;
		LegoU32* record = (LegoU32*) (bytes + 0x74);
		LegoU32* end = (LegoU32*) (bytes + 0x1f4);
		while (record != end) {
			record[0] = 0;
			record[1] = 0;
			record[2] = 0;
			record += 3;
		}
		*end = 0;
	}
}

// The AI object whose mobile (+0x58) is p_mobile, or NULL. PS2
// AISupervisor::GetAIObject.
// STUB: LEGORACERS2 0x004b61f0
GameObject* __fastcall GetAISupervisorObject(void* p_supervisor, void*, GameObject* p_mobile)
{
	AISupervisor* supervisor = (AISupervisor*) p_supervisor;
	LegoS32 index;
	for (index = 0; index < 32; index++) {
		GameObject* object = supervisor->m_objects[index];
		if (object != NULL && *(GameObject**) ((LegoU8*) object + 0x58) == p_mobile) {
			return supervisor->m_objects[index];
		}
	}
	return NULL;
}

static inline LegoFloat AIRouteDistanceSquared(const Vector3* p_position, const Vector3* p_point)
{
	LegoFloat x = p_position->m_x - p_point->m_x;
	LegoFloat y = p_position->m_y - p_point->m_y;
	LegoFloat z = p_position->m_z - p_point->m_z;
	return z * z + y * y + x * x;
}

// Moves (section, record) along the route past every point whose plane the
// position has crossed (dot with the point's direction >= 0, reversed when
// driving backwards). A position farther than the point's narrower width
// (plus 40) skips ahead while the following point is closer. At most 100
// points are passed; the result is the first point still ahead.
// STUB: LEGORACERS2 0x004b6230
void AISupervisor::AdvanceAIRoutePosition(AISection** p_section, LegoS32* p_record, const Vector3* p_position, Vector3* p_heading, LegoBool32 p_forward, LegoBool32 p_takeMarked, GameObject* p_mobile)
{
	AISection* next = *p_section;
	LegoS32 nextRecord = *p_record;
	AISection* section;
	LegoS32 record;
	LegoS32 passed = 0;
	do {
		section = next;
		record = nextRecord;
		if (p_forward != FALSE) {
			if (record == 7) {
				ChooseNextAISection(&next, p_position, p_heading, TRUE, p_takeMarked, p_mobile);
				nextRecord = 0;
			}
			else {
				nextRecord = record + 1;
			}
		}
		else if (record == 0) {
			ChooseNextAISection(&next, p_position, p_heading, FALSE, p_takeMarked, p_mobile);
			nextRecord = 7;
		}
		else {
			nextRecord = record - 1;
		}

		const AIRouteRecord* current = &section->m_records[record];
		LegoFloat width = current->m_widthA;
		if (width > current->m_widthB) {
			width = current->m_widthB;
		}
		Vector3 offset;
		offset.m_x = p_position->m_x - current->m_position.m_x;
		offset.m_y = p_position->m_y - current->m_position.m_y;
		offset.m_z = p_position->m_z - current->m_position.m_z;
		LegoFloat distance = offset.m_z * offset.m_z + offset.m_y * offset.m_y + offset.m_x * offset.m_x;
		if (distance > width * width + 40.0f &&
			AIRouteDistanceSquared(p_position, &next->m_records[nextRecord].m_position) < distance) {
			continue;
		}

		Vector3 direction = current->m_direction;
		if (p_forward == FALSE) {
			direction.m_x *= -1.0f;
			direction.m_y *= -1.0f;
			direction.m_z *= -1.0f;
		}
		if (offset.m_z * direction.m_z + offset.m_y * direction.m_y + offset.m_x * direction.m_x < 0.0f) {
			break;
		}
		passed++;
	} while (passed < 100);
	*p_section = section;
	*p_record = record;
}

// Picks the section after (or before) *p_section. A single link is taken
// directly. At a branch with p_mobile NULL each candidate scores 1 - its
// alignment with p_heading (normalized in place; retail leaves the Y of a
// reversed direction unnegated), a marked section scores 10000 and, with
// p_takeMarked, is taken outright. With p_mobile the score is the number of
// sections from the candidate to the mobile's AI object's section. The lowest
// non-negative score wins; the first link is the default.
// STUB: LEGORACERS2 0x004b6450
void AISupervisor::ChooseNextAISection(
	AISection** p_section,
	const Vector3*,
	Vector3* p_heading,
	LegoBool32 p_forward,
	LegoBool32 p_takeMarked,
	GameObject* p_mobile
)
{
	LegoU32 marked = 0;
	const LegoU32* links = p_forward != FALSE ? (*p_section)->m_next : (*p_section)->m_previous;
	LegoS32 count;
	for (count = 0; count < 8; count++) {
		if (links[count] == 0) {
			break;
		}
	}
	if (count < 2) {
		*p_section = m_sections[links[0] - 1];
		return;
	}

	LegoFloat* scores = m_branchScores;
	LegoS32 fill;
	for (fill = 0; fill < 8; fill++) {
		scores[fill] = -1.0f;
	}
	if (p_mobile == NULL) {
		LegoS32 link;
		for (link = 0; link < 8; link++) {
			if (links[link] == 0) {
				continue;
			}
			p_heading->Normalize();
			AISection* candidate = m_sections[links[link] - 1];
			LegoFloat x;
			LegoFloat y;
			LegoFloat z;
			if (p_forward != FALSE) {
				x = candidate->m_records[0].m_direction.m_x;
				y = candidate->m_records[0].m_direction.m_y;
				z = candidate->m_records[0].m_direction.m_z;
			}
			else {
				x = -candidate->m_records[7].m_direction.m_x;
				y = candidate->m_records[7].m_direction.m_y;
				z = -candidate->m_records[7].m_direction.m_z;
			}
			LegoFloat alignment = y * p_heading->m_y + z * p_heading->m_z + x * p_heading->m_x;
			if (alignment < 0.0f) {
				alignment = 0.0f;
			}
			LegoFloat score = 1.0f - alignment;
			if (score < 0.0f) {
				score = 0.0f;
			}
			else if (score > 1.0f) {
				score = 1.0f;
			}
			scores[link] = score;
			if (candidate->m_marked != 0 && marked == 0) {
				scores[link] = 10000.0f;
				marked = links[link];
			}
		}
		if (marked != 0 && p_takeMarked != FALSE) {
			*p_section = m_sections[marked - 1];
			return;
		}
	}
	else {
		AIObject* object = (AIObject*) DecompThiscallFunction(&GetAISupervisorObject, this, p_mobile);
		if (object != NULL) {
			AISection* target = object->m_section;
			LegoS32 branch;
			for (branch = 0; branch < 8; branch++) {
				if (links[branch] != 0) {
					scores[branch] = (LegoFloat) CountAISectionSteps(m_sections[links[branch] - 1], target, 0, 0);
				}
			}
		}
	}

	LegoFloat best = scores[0];
	LegoU32 choice = links[0];
	LegoS32 scan;
	for (scan = 1; scan < 8; scan++) {
		if (scores[scan] >= 0.0f && best > scores[scan]) {
			choice = links[scan];
			best = scores[scan];
		}
	}
	*p_section = m_sections[choice - 1];
}

// Sections from p_from to p_to: follows single links (counting each), and at
// a branch recurses into every link, keeping the smallest count. 10000 means
// unreachable: a loop back to p_from, more than 10 steps or a fourth branch.
// STUB: LEGORACERS2 0x004b66f0
LegoS32 AISupervisor::CountAISectionSteps(
	AISection* p_from,
	AISection* p_to,
	LegoS32 p_steps,
	LegoS32 p_depth
)
{
	if (p_from == p_to) {
		return p_steps;
	}
	AISection* section = p_from;
	for (;;) {
		LegoS32 count;
		for (count = 0; count < 8; count++) {
			if (section->m_next[count] == 0) {
				break;
			}
		}
		if (count >= 2) {
			break;
		}
		p_steps++;
		if (section == p_to) {
			return p_steps;
		}
		section = m_sections[section->m_next[0] - 1];
		if (section == p_from) {
			return 10000;
		}
	}
	if (p_steps > 10 || p_depth > 2) {
		return 10000;
	}
	LegoS32 results[8];
	LegoS32 link;
	for (link = 0; link < 8; link++) {
		LegoS32 index = (LegoS32) section->m_next[link] - 1;
		if (index < 0) {
			results[link] = 10000;
		}
		else {
			results[link] =
				CountAISectionSteps(m_sections[index], p_to, p_steps, p_depth + 1);
		}
	}
	LegoS32 best = 10000;
	LegoS32 scan;
	for (scan = 0; scan < 8; scan++) {
		if (results[scan] < best) {
			best = results[scan];
		}
	}
	return best;
}

// The route direction at (section, record): the mean of its direction and
// the next four points' (0.2 each), flipped in X and Z when driving
// backwards. Branches are resolved by heading (p_heading is a copy).
// STUB: LEGORACERS2 0x004b67f0
void AISupervisor::GetAIRouteDirection(AISection* const* p_section, const LegoS32* p_record, const Vector3* p_position, LegoBool32 p_forward, Vector3* p_direction, LegoBool32 p_takeMarked, Vector3 p_heading)
{
	AISection* section = *p_section;
	LegoS32 record = *p_record;
	Vector3 sum = section->m_records[record].m_direction;
	LegoS32 remaining;
	for (remaining = 4; remaining != 0; remaining--) {
		if (p_forward != FALSE) {
			if (record == 7) {
				ChooseNextAISection(&section, p_position, &p_heading, TRUE, p_takeMarked, NULL);
				record = 0;
			}
			else {
				record++;
			}
		}
		else if (record == 0) {
			ChooseNextAISection(&section, p_position, &p_heading, FALSE, p_takeMarked, NULL);
			record = 7;
		}
		else {
			record--;
		}
		const Vector3* direction = &section->m_records[record].m_direction;
		sum.m_x = direction->m_x + sum.m_x;
		sum.m_y = sum.m_y + direction->m_y;
		sum.m_z = direction->m_z + sum.m_z;
	}
	sum.m_x *= 0.2f;
	sum.m_y *= 0.2f;
	sum.m_z *= 0.2f;
	if (p_forward == FALSE) {
		sum.m_x = -sum.m_x;
		sum.m_z = -sum.m_z;
	}
	*p_direction = sum;
}

// The route point nearest to p_position across every section, starting from
// the given one. PS2 AISupervisor::FindWhereIAm.
// STUB: LEGORACERS2 0x004b6930
void AISupervisor::FindAIRoutePosition(AISection** p_section, LegoS32* p_record, const Vector3* p_position)
{
	AISection* bestSection = *p_section;
	LegoS32 bestRecord = *p_record;
	LegoFloat best = AIRouteDistanceSquared(p_position, &bestSection->m_records[bestRecord].m_position);
	LegoS32 index;
	for (index = 0; index < m_sectionCount; index++) {
		AISection* section = m_sections[index];
		LegoS32 point;
		for (point = 0; point < 8; point++) {
			LegoFloat distance = AIRouteDistanceSquared(p_position, &section->m_records[point].m_position);
			if (distance < best) {
				best = distance;
				bestRecord = point;
				bestSection = section;
			}
		}
	}
	*p_section = bestSection;
	*p_record = bestRecord;
}

// TRUE when (p_to, p_toRecord) is at or ahead of (p_from, p_fromRecord):
// always on a route of two sections or fewer; by record within one section;
// by a direct link; otherwise by the shallower of the forward and backward
// searches (both failing gives !p_unconnected).
// FUNCTION: LEGORACERS2 0x004b6a60
LegoBool32 AISupervisor::IsRoutePositionAhead(
	AISection* p_from,
	LegoS32 p_fromRecord,
	AISection* p_to,
	LegoS32 p_toRecord,
	LegoU32,
	LegoBool32 p_unconnected
)
{
	if (m_sectionCount <= 2) {
		return TRUE;
	}
	if (p_from == p_to) {
		return p_toRecord >= p_fromRecord;
	}
	LegoU32 index = p_to->m_index;
	LegoS32 relation = -1;
	LegoS32 link;
	for (link = 0; link < 8; link++) {
		if (p_from->m_next[link] == index) {
			relation = 0;
		}
	}
	for (link = 0; link < 8; link++) {
		if (p_from->m_previous[link] == index) {
			relation = 1;
		}
	}
	if (relation != -1) {
		return relation == 0;
	}
	LegoS32 forward = FindSectionDepthForward(p_from, p_to, 0);
	LegoS32 backward = FindAISectionDepthBackward(p_from, p_to, 0);
	if (forward == 9 && backward == forward) {
		return p_unconnected == FALSE;
	}
	return forward <= backward;
}

// Link depth (from p_depth) at which p_to follows p_from, 9 when not found
// within five links; -1 for a dead end.
// STUB: LEGORACERS2 0x004b6b30
LegoS32 AISupervisor::FindSectionDepthForward(
	AISection* p_from,
	AISection* p_to,
	LegoS32 p_depth
)
{
	LegoS32 result = -1;
	LegoS32 link;
	for (link = 0; link < 8; link++) {
		if (p_from->m_next[link] == p_to->m_index) {
			result = 0;
		}
	}
	if (result == 0) {
		return p_depth;
	}
	if (p_depth == 5) {
		return 9;
	}
	for (link = 0; link < 8; link++) {
		LegoU32 index = p_from->m_next[link];
		if (index != 0) {
			result = FindSectionDepthForward(m_sections[index - 1], p_to, p_depth + 1);
			if (result != 9) {
				break;
			}
		}
	}
	return result;
}

// The same search through the preceding links.
// STUB: LEGORACERS2 0x004b6bc0
LegoS32 AISupervisor::FindAISectionDepthBackward(
	AISection* p_from,
	AISection* p_to,
	LegoS32 p_depth
)
{
	LegoS32 result = -1;
	LegoS32 link;
	for (link = 0; link < 8; link++) {
		if (p_from->m_previous[link] == p_to->m_index) {
			result = 1;
		}
	}
	if (result == 1) {
		return p_depth;
	}
	if (p_depth == 5) {
		return 9;
	}
	for (link = 0; link < 8; link++) {
		LegoU32 index = p_from->m_previous[link];
		if (index != 0) {
			result = FindAISectionDepthBackward(m_sections[index - 1], p_to, p_depth + 1);
			if (result != 9) {
				break;
			}
		}
	}
	return result;
}

static const LegoChar* __fastcall GetAIFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004b6c80 (inside the inventory entry at 0x004b6c60).
static GameObject* __fastcall ConstructAISupervisor(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(AISupervisor));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) AISupervisor((AISupervisorTemplate*) p_template);
}

// Retail 0x004b6cb0: names a new supervisor after its layer (editor use).
static LegoU32 __fastcall NameAISupervisor(
	GameObjectFactoryEntry*,
	void*,
	LegoU32 p_template,
	LegoU32,
	LegoU32 p_mode,
	LegoU32
)
{
	if ((LegoS32) p_mode >= 2) {
		return 0;
	}
	GameObjectTemplate* source = (GameObjectTemplate*) p_template;
	sprintf(source->m_first.m_data, "AI Supervisor Layer %i", (source->m_flags >> 5) & 0xff);
	return 1;
}

// GLOBAL: LEGORACERS2 0x00535e68
static const GameObjectFactoryDispatch g_aiSupervisorFactoryDispatch = {
	&GetAIFactoryClassName,
	&ConstructAISupervisor,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GetFileStorageMode,
	&NameAISupervisor
};

// The saved record is always kept (flag 4) before the section is built.
// FUNCTION: LEGORACERS2 0x004b6d20
static GameObject* __fastcall ConstructAISection(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	if ((p_template->m_flags & 4) != 4) {
		p_template->m_flags |= 4;
	}
	void* storage = AllocateHeapMemory(sizeof(AISection));
	if (storage != NULL) {
		return new (storage) AISection((AISectionTemplate*) p_template);
	}
	return NULL;
}

// GLOBAL: LEGORACERS2 0x00535e78
static const GameObjectFactoryDispatch g_aiSectionFactoryDispatch = {
	&GetAIFactoryClassName,
	&ConstructAISection,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

static inline PhysicalLifecycleState* GetAIObjectMobileBody(const AIObject* p_object)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_object->m_mobile + 0x58);
}

// Records up to 32 objects with a body within the AI object's range of its
// mobile (skipping its own body, bodies parented to it, objects without
// +0x48 and those whose flag byte at bit 13 is 1), then each one's cosine
// against the mobile's forward axis (Z column; (0, 0, 1) when it has no
// horizontal part).
// STUB: LEGORACERS2 0x004b6fa0
void __fastcall GatherAIObjectNeighbours(AIObject* p_object, void*)
{
	PhysicalLifecycleState* own = GetAIObjectMobileBody(p_object);
	Vector3 position = *DecompThiscall(&GetAIObjectMobileBody(p_object)->GetTransformDispatch()->m_position, own);
	PhysicalLifecycleState* ownBody = (PhysicalLifecycleState*) p_object->m_mobile->m_lifecycle0x54;
	AIObjectNeighbour* neighbour = p_object->m_neighbours;
	AIObjectNeighbour* entry;
	for (entry = p_object->m_neighbours; entry != &p_object->m_neighbours[32]; entry++) {
		entry->m_distance = 0.0f;
		entry->m_alignment = 0.0f;
		entry->m_body = NULL;
	}
	p_object->m_neighbourCount = 0;

	GetGameManager();
	GameObject** objects = g_gameObjectsWithActiveComponents;
	LegoS32 remaining;
	for (remaining = g_gameObjectsWithActiveComponentsCount; remaining > 0; remaining--, objects++) {
		GameObject* other = *objects;
		PhysicalLifecycleState* body = (PhysicalLifecycleState*) other->m_lifecycle0x54;
		if (body == NULL || (LegoU8) (other->m_flags >> 13) == 1 || other->m_unk0x48 == NULL || body == ownBody) {
			continue;
		}
		if (DecompThiscall(&body->GetTransformDispatch()->m_parent, body) == ownBody) {
			continue;
		}
		LegoFloat distance = AIRouteDistanceSquared(DecompThiscall(&body->GetTransformDispatch()->m_position, body), &position);
		if (distance <= p_object->m_neighbourRangeSquared) {
			neighbour->m_body = body;
			neighbour->m_distance = (LegoFloat) sqrt(distance);
			neighbour++;
			p_object->m_neighbourCount++;
			if (p_object->m_neighbourCount >= 32) {
				break;
			}
		}
	}

	const Matrix3* rotation = DecompThiscall(&own->GetTransformDispatch()->m_rotation, own);
	Vector3 forward;
	forward.m_x = rotation->m_values[0][2];
	forward.m_y = rotation->m_values[1][2];
	forward.m_z = rotation->m_values[2][2];
	if (forward.m_x == 0.0f && forward.m_z == 0.0f) {
		forward.m_x = 0.0f;
		forward.m_y = 0.0f;
		forward.m_z = 1.0f;
	}
	else {
		forward.Normalize();
	}
	neighbour = p_object->m_neighbours;
	LegoS32 count;
	for (count = p_object->m_neighbourCount; count > 0; count--, neighbour++) {
		const Vector3* other = DecompThiscall(&neighbour->m_body->GetTransformDispatch()->m_position, neighbour->m_body);
		LegoFloat x = other->m_x - position.m_x;
		LegoFloat y = other->m_y - position.m_y;
		LegoFloat z = other->m_z - position.m_z;
		if (x == 0.0f && z == 0.0f) {
			neighbour->m_alignment = 0.0f;
			continue;
		}
		LegoFloat cosine = (y * forward.m_y + z * forward.m_z + x * forward.m_x) / (LegoFloat) sqrt(z * z + y * y + x * x);
		if (cosine > 1.0f) {
			cosine = 1.0f;
		}
		else if (cosine < -1.0f) {
			cosine = -1.0f;
		}
		neighbour->m_alignment = cosine;
	}
}

// How far p_point lies off the mobile's line of travel, as a fraction of the
// mean of the two radii (the mobile's +0x50 and p_radius): 0 on the line,
// 255 when the point is behind, level with it, or the mobile moves slower
// than 1 unit.
// STUB: LEGORACERS2 0x004b7250
LegoFloat AIObject::GetAIObjectPathOffset(const Vector3* p_point, LegoFloat p_radius)
{
	GameObject* mobile = m_mobile;
	// Retail halves each radius before the sum (VC6 would factor out the half).
	LegoFloat radius = KeepFloatOrder(mobile->m_unk0x50 * 0.5f) + p_radius * 0.5f;
	Vector3 offset = *p_point;
	PhysicalLifecycleState* body = GetAIObjectMobileBody(this);
	const Vector3* position = DecompThiscall(&body->GetTransformDispatch()->m_position, body);
	offset.m_x -= position->m_x;
	offset.m_y -= position->m_y;
	offset.m_z -= position->m_z;
	if (offset.m_x == 0.0f && offset.m_z == 0.0f) {
		return 255.0f;
	}
	Vector3 velocity = body->m_linearVelocity;
	if (velocity.m_x == 0.0f && velocity.m_z == 0.0f) {
		return 255.0f;
	}
	if (velocity.Normalize() < 1.0f) {
		return 255.0f;
	}
	LegoFloat along = velocity.m_y * offset.m_y + velocity.m_z * offset.m_z + velocity.m_x * offset.m_x;
	LegoFloat length = offset.Normalize();
	if (along < 0.0f) {
		return 255.0f;
	}
	LegoFloat across = length * length - along * along;
	if (across < 0.01f) {
		return 0.0f / radius;
	}
	return (LegoFloat) sqrt(across) / radius;
}

// Which 90-degree quadrant around p_forward p_direction falls in, using
// p_forward turned 45 degrees each way about p_axis: 0 ahead, 1 and 3 the
// sides, 2 behind, 4 on a boundary. The AI object itself is not used.
// STUB: LEGORACERS2 0x004b73d0
LegoS32 __fastcall ClassifyAIObjectDirection(
	AIObject*,
	void*,
	const Vector3* p_forward,
	const Vector3* p_direction,
	const Vector3* p_axis
)
{
	// Retail multiplies pi by 1/180 and by 45 at run time, in single
	// precision: 0x3f490fdc. Folded by the compiler the product rounds to
	// 0x3f490fdb, one ulp less.
	LegoFloat angle = 0.785398245f;
	Vector3 forward = *p_forward;
	forward.Normalize();
	Vector3 turned = forward;
	Vector3 opposite = forward;
	RotateVectorAboutAxis(&turned, p_axis, angle, FALSE);
	RotateVectorAboutAxis(&opposite, p_axis, -angle, FALSE);
	// (y + z) + x as retail; VC6 regroups a single three-term sum.
	LegoFloat first = turned.m_y * p_direction->m_y + turned.m_z * p_direction->m_z;
	first += turned.m_x * p_direction->m_x;
	LegoFloat second = opposite.m_y * p_direction->m_y + opposite.m_z * p_direction->m_z;
	second += opposite.m_x * p_direction->m_x;
	// Retail tests the first (+45 degrees) product outside: positive with the
	// second positive is ahead (0) and with it negative side 1; negative with
	// the second negative is behind (2) and with it positive side 3. The
	// draft had the two sides swapped, so a computer car looked for blocking
	// cars on the wrong side and kept its lane on the starting grid.
	if (first > 0.0f) {
		if (second > 0.0f) {
			return 0;
		}
		if (second < 0.0f) {
			return 1;
		}
	}
	if (first < 0.0f) {
		if (second < 0.0f) {
			return 2;
		}
		if (second > 0.0f) {
			return 3;
		}
	}
	return 4;
}

// Retail 0x004b6d90 (inside the inventory entry at 0x004b6d70).
// Fork change: retail never gets here (its world loader drops the AI quad
// records). The fork keeps them for "/editorview" and leaves the quad out
// (1: "no object", as LoadWorldLayer expects) when the object list is close
// to full, so the race's own objects still fit.
static GameObject* __fastcall ConstructAIQuad(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	if (HasRoomForEditorObject() == FALSE) {
		NoteEditorAIQuadSkipped();
		return (GameObject*) 1;
	}
	void* storage = AllocateHeapMemory(sizeof(AIQuad));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage, e_editorModelPlacement) AIQuad((AIQuadTemplate*) p_template);
}

// GLOBAL: LEGORACERS2 0x00535e88
static const GameObjectFactoryDispatch g_aiQuadFactoryDispatch = {
	&GetAIFactoryClassName,
	&ConstructAIQuad,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct AISupervisorFactoryRegistration : GameObjectFactoryEntry {
	AISupervisorFactoryRegistration() : GameObjectFactoryEntry("cAISupervisor") { m_vtable = &g_aiSupervisorFactoryDispatch; }
};

struct AISectionFactoryRegistration : GameObjectFactoryEntry {
	AISectionFactoryRegistration() : GameObjectFactoryEntry("cAISection") { m_vtable = &g_aiSectionFactoryDispatch; }
};

// Registered by the static initializer at 0x004b6c60.
// GLOBAL: LEGORACERS2 0x00679c28
static AISupervisorFactoryRegistration g_aiSupervisorFactoryRegistration;

// Registered by the static initializer at 0x004b6d00.
// GLOBAL: LEGORACERS2 0x00679c08
static AISectionFactoryRegistration g_aiSectionFactoryRegistration;

struct AIQuadFactoryRegistration : GameObjectFactoryEntry {
	AIQuadFactoryRegistration() : GameObjectFactoryEntry("cAIQuad") { m_vtable = &g_aiQuadFactoryDispatch; }
};

// Registered by the static initializer at 0x004b6d70.
// GLOBAL: LEGORACERS2 0x00679ba8
static AIQuadFactoryRegistration g_aiQuadFactoryRegistration;

// Fork code, not in retail: the "/editorview" log's AI quad count
// (render/debug/editorview.h). Counts the AI quads among the game's objects
// and how many of them carry a built editor model.
void CountEditorAIQuads(LegoS32* p_objects, LegoS32* p_models)
{
	*p_objects = 0;
	*p_models = 0;
	for (LegoS32 index = 0; index < g_gameObjectCount; index++) {
		GameObject* object = g_gameObjects[index];
		if (object->m_vtable != &g_aiQuadDispatch.m_base) {
			continue;
		}
		(*p_objects)++;
		GameObjectModelBinding* binding = (GameObjectModelBinding*) object->m_unk0x48;
		if (binding != NULL && binding->m_model != NULL) {
			(*p_models)++;
		}
	}
}
