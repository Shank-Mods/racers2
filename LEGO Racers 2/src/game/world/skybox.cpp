#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "memory/memoryheap.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/core/rendererdispatch.h"
#include "render/models/modelresource.h"
#include "render/resources/rendererrecords.h"

#include <new.h>
#include <string.h>

LegoU32 __fastcall IsGameObjectDevelopmentOnly(const LegoU32* p_flags, void*); // 4a3140

// The track's sky (class "cSkyBox", type 2). Its model is a box whose faces
// carry textures named "<name>_RT.TGA", "_LF", "_DN", "_UP", "_BK" and "_FR".
// The setup scales the box to a fixed size and hands the six faces, plus a
// cube texture "<name>.TGA", to the renderer. The game's frame draw moves the
// box to the camera every frame (ForwardPositionToChildGeometry).
struct SkyBox : GameObject {
	SkyBox(GameObjectTemplate* p_template);
	~SkyBox();

	LegoS32 m_cubeTexture; // 0x58, -1 until the setup finds the faces
};
DECOMP_SIZE_ASSERT(SkyBox, 0x5c);

// The template is a GameObjectTemplate followed by the model path (+0x34).
static const LegoU32 g_skyBoxModelPathOffset = 0x34;

// Half the size of the scaled box: the largest vertex coordinate becomes this.
static const LegoFloat g_skyBoxHalfSize = 3932.16f;

static const LegoChar* const g_skyBoxFaceSuffixes[6] = {"_RT.TGA", "_LF.TGA", "_DN.TGA", "_UP.TGA", "_BK.TGA", "_FR.TGA"};

GameObject* __fastcall DestroySkyBox(GameObject* p_object, void*, LegoU32 p_flags);
void __fastcall InitializeSkyBox(GameObject* p_object, void*);
void __fastcall RemoveSkyBox(GameObject* p_object, void*);

// GLOBAL: LEGORACERS2 0x00536dd8
static const GameObjectDispatchView g_skyBoxDispatch = {
	&DestroySkyBox,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeSkyBox,
	&GameObjectBaseZero,
	&GameObjectBaseZeroOneArgument,
	&RemoveSkyBox,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&GameObjectBaseDrawChild,
	&GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

static inline ModelTextureGroup* FindSkyBoxMeshGroup(ModelResource* p_model)
{
	for (LegoS32 index = 0; index < p_model->m_groupCount; index++) {
		if (p_model->m_groups[index].m_type == 1) {
			return &p_model->m_groups[index];
		}
	}
	return NULL;
}

static inline ModelPrimitiveTextureRecord* GetSkyBoxPrimitives(ModelResource* p_model)
{
	ModelTextureGroup* group = FindSkyBoxMeshGroup(p_model);
	return group != NULL ? group->m_primitives : NULL;
}

static inline LegoS32 GetSkyBoxPrimitiveCount(ModelResource* p_model)
{
	ModelTextureGroup* group = FindSkyBoxMeshGroup(p_model);
	return group != NULL ? group->m_primitiveCount : 0;
}

static inline void SetSkyBoxSolidPassScope(LegoU32 p_value)
{
	((const RendererMainDispatch*) g_displayRenderer->m_vtable)->m_adjustSolidPassScope(g_displayRenderer, NULL, p_value);
}

// Retail builds the type word (2 << 8) with GameObjectType's constructor (0x00401410). The box
// sits at the origin with no rotation until the frame draw moves it.
// STUB: LEGORACERS2 0x004e8ea0
SkyBox::SkyBox(GameObjectTemplate* p_template) : GameObject(e_gameObjectClass2, p_template, NULL)
{
	m_cubeTexture = -1;
	m_vtable = &g_skyBoxDispatch;
	if (DecompThiscallFunction(&IsGameObjectDevelopmentOnly, &m_flags) == 0) {
		SetSkyBoxSolidPassScope(1);
	}
	LegoFloat position[3] = {0.0f, 0.0f, 0.0f};
	LegoFloat rotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	DecompThiscallFunctionVoid(&ConstructGameObjectModelBinding, this, (const LegoU8*) p_template + g_skyBoxModelPathOffset, position, rotation, 1);
}

// FUNCTION: LEGORACERS2 0x004e8f60
GameObject* __fastcall DestroySkyBox(GameObject* p_object, void*, LegoU32 p_flags)
{
	((SkyBox*) p_object)->~SkyBox();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// STUB: LEGORACERS2 0x004e8f80
SkyBox::~SkyBox()
{
	m_vtable = &g_skyBoxDispatch;
	if (DecompThiscallFunction(&IsGameObjectDevelopmentOnly, &m_flags) == 0) {
		SetSkyBoxSolidPassScope(0);
	}
	DecompThiscallFunctionVoid(&DestroyGameObjectModelBindingForOwner, this);
}

#define SKY_BOX_MAX(p_a, p_b) ((p_a) > (p_b) ? (p_a) : (p_b))

// Retail 0x004e8fc0 (slot +0x10; inside the inventory entry at 0x004e8f80).
void __fastcall InitializeSkyBox(GameObject* p_object, void*)
{
	SkyBox* skyBox = (SkyBox*) p_object;
	LegoFloat maxZ = 0.0f;
	LegoFloat maxY = 0.0f;
	LegoFloat maxX = 0.0f;
	((GameObjectModelBinding*) skyBox->m_unk0x48)->InitializeGameObjectModelBinding();
	skyBox->Initialize();
	ModelResource* model = (ModelResource*) ((GameObjectModelBinding*) skyBox->m_unk0x48)->m_model;

	// Find the box's extent from the first mesh.
	RendererVertexBuffer* vertices = GetSkyBoxPrimitives(model)[0].m_vertexBuffer;
	LegoS32 meshCount = GetSkyBoxPrimitiveCount(model);
	const RendererVertexBufferDispatch* dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	if (dispatch->m_lock(vertices, NULL, 0, 0, 0, 0) == 1) {
		dispatch->m_setCursor(vertices, NULL, 0);
		for (LegoS32 vertex = 0; vertex < (LegoS32) dispatch->m_getCount(vertices, NULL); vertex++) {
			const Vector3* position = dispatch->m_getCurrentPosition(vertices, NULL);
			if (maxX < position->m_x) {
				maxX = position->m_x;
			}
			if (maxY < position->m_y) {
				maxY = position->m_y;
			}
			if (maxZ < position->m_z) {
				maxZ = position->m_z;
			}
			dispatch->m_advanceCursor(vertices, NULL);
		}
		dispatch->m_unlock(vertices, NULL, 0);
	}

	// Scale every mesh so the largest coordinate becomes the fixed half size.
	LegoFloat scale = g_skyBoxHalfSize / SKY_BOX_MAX(SKY_BOX_MAX(maxX, maxY), maxZ);
	for (LegoS32 mesh = 0; mesh < meshCount; mesh++) {
		vertices = GetSkyBoxPrimitives(model)[mesh].m_vertexBuffer;
		dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		if (dispatch->m_lock(vertices, NULL, 0, 0, 0, 0) == 1) {
			dispatch->m_setCursor(vertices, NULL, 0);
			for (LegoS32 vertex = 0; vertex < (LegoS32) dispatch->m_getCount(vertices, NULL); vertex++) {
				Vector3* position = dispatch->m_getCurrentPosition(vertices, NULL);
				position->m_x = scale * position->m_x;
				position->m_y = scale * position->m_y;
				position->m_z = scale * position->m_z;
				dispatch->m_advanceCursor(vertices, NULL);
			}
			dispatch->m_unlock(vertices, NULL, 1);
		}
	}

	// The first texture named like a face gives the cube texture's name: the
	// face suffix is replaced by ".TGA".
	for (LegoS32 texture = 0; texture < model->m_resources.m_textureCount; texture++) {
		RendererTextureRecord* record = ((const RendererDispatchView*) g_displayRenderer->m_vtable)
											->m_getTextureRecord(g_displayRenderer, NULL, model->m_resources.GetTexture(texture));
		if (record == NULL) {
			continue;
		}
		LegoS32 length = strlen(record->m_resourcePath);
		const LegoChar* end = record->m_resourcePath + length;
		if (length <= 7) {
			continue;
		}
		LegoS32 face;
		for (face = 0; face < 6; face++) {
			if (strcmp(end - 7, g_skyBoxFaceSuffixes[face]) == 0) {
				break;
			}
		}
		if (face >= 6) {
			continue;
		}
		LegoChar path[0x80];
		strcpy(path, record->m_resourcePath);
		strcpy(path + length - 7, ".TGA");
		skyBox->m_cubeTexture = g_displayRenderer->CreateTextureResource(path, 0, -1, 1, 1);
		break;
	}
	g_displayRenderer->SetSkyBoxTextures(&model->m_resources, skyBox->m_cubeTexture);
}

#undef SKY_BOX_MAX

// FUNCTION: LEGORACERS2 0x004e9360
void __fastcall RemoveSkyBox(GameObject* p_object, void*)
{
	SkyBox* skyBox = (SkyBox*) p_object;
	g_displayRenderer->ReleaseTextureResourceReference(skyBox->m_cubeTexture, 1);
	skyBox->Remove();
	((GameObjectModelBinding*) skyBox->m_unk0x48)->ReleaseGameObjectModelBindingResources();
}

static const LegoChar* __fastcall GetSkyBoxFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004e93d0 (inside the inventory entry at 0x004e93b0).
static GameObject* __fastcall ConstructSkyBox(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(SkyBox));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) SkyBox(p_template);
}

// GLOBAL: LEGORACERS2 0x00536e2c
static const GameObjectFactoryDispatch g_skyBoxFactoryDispatch = {
	&GetSkyBoxFactoryClassName,
	&ConstructSkyBox,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct SkyBoxFactoryRegistration : GameObjectFactoryEntry {
	SkyBoxFactoryRegistration() : GameObjectFactoryEntry("cSkyBox") { m_vtable = &g_skyBoxFactoryDispatch; }
};

// Registered by the static initializer at 0x004e93b0.
// GLOBAL: LEGORACERS2 0x006844e0
static SkyBoxFactoryRegistration g_skyBoxFactoryRegistration;
