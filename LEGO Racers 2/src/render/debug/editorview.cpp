#include "render/debug/editorview.h"

#include "core/application/application.h"
#include "core/application/commandline.h"
#include "io/files/winfile.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "render/buffers/rendererbufferobjects.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/debug/visualisation.h"
#include "render/draw/rendererdrawpacketview.h"
#include "render/models/modelresource.h"
#include "render/resources/rendererrecords.h"

#include <new.h>
#include <string.h>

// Fork code, not in retail (no retail addresses in this file). See
// editorview.h for the options and docs/wip/dev-tools-viz.md for the design.

// Checkpoint link drawing switch (retail 0x0067a068, defined in
// game/world/checkpoints.cpp; nothing in retail sets it).
extern LegoU32 g_checkPointDebugDraw;

// Room in the shared visualisation mesh per frame. A sphere takes 144
// vertices and 256 triangles, a checkpoint link (cylinder) 34 and 64. Shapes
// that do not fit are skipped for the frame with the retail diagnostic
// "visualisation vertex/triangle buffer full".
static const LegoS32 k_vizVertexCapacity = 16384;
static const LegoS32 k_vizTriangleCapacity = 16384;

// Command-line options, read once.
struct EditorViewOptions {
	LegoBool32 m_read;
	LegoBool32 m_editorView;
	LegoBool32 m_killZones;
	LegoBool32 m_checkPoints;
	LegoBool32 m_modelFailed; // creating the visualisation model failed; not retried
};

static EditorViewOptions g_editorViewOptions;

static const EditorViewOptions* GetEditorViewOptions()
{
	if (g_editorViewOptions.m_read == FALSE) {
		g_editorViewOptions.m_read = TRUE;
		g_editorViewOptions.m_editorView = FUN_004b4a60((LegoChar*) "/editorview") != FALSE;
		g_editorViewOptions.m_killZones =
			g_editorViewOptions.m_editorView || FUN_004b4a60((LegoChar*) "/showkillzones") != FALSE;
		g_editorViewOptions.m_checkPoints =
			g_editorViewOptions.m_editorView || FUN_004b4a60((LegoChar*) "/showcheckpoints") != FALSE;
	}
	return &g_editorViewOptions;
}

LegoBool32 IsEditorViewOption()
{
	return GetEditorViewOptions()->m_editorView;
}

LegoBool32 ShouldBuildEditorModels()
{
	return GetApplication()->IsDevelopmentMode() != FALSE || IsEditorViewOption();
}

LegoBool32 ShouldBuildSplineEditorModel(LegoS32 p_controlPointCount)
{
	if (GetApplication()->IsDevelopmentMode() != FALSE) {
		return TRUE; // retail development mode: fewer than 2 points is fatal
	}
	return IsEditorViewOption() && p_controlPointCount >= 2;
}

LegoBool32 ShouldDrawDebugShapes()
{
	const EditorViewOptions* options = GetEditorViewOptions();
	return GetApplication()->IsDevelopmentMode() != FALSE || options->m_killZones || options->m_checkPoints;
}

LegoS32 CreateEditorModelTexture(const LegoChar* p_path)
{
	// The texture loader accepts either the .tga or its converted .MIP.
	LegoChar mipPath[0xa4];
	strncpy(mipPath, p_path, sizeof(mipPath) - 1);
	mipPath[sizeof(mipPath) - 1] = '\0';
	LegoU32 length = (LegoU32) strlen(mipPath);
	if (length >= 4) {
		strcpy(mipPath + length - 4, ".MIP");
	}
	if (ManagedPathExists(p_path) == FALSE && ManagedPathExists(mipPath) == FALSE) {
		return -1;
	}
	return g_displayRenderer->CreateTextureResource(p_path, 0, -1, 1, 1);
}

// Builds g_vizModel: one texture group with one draw packet (the mesh
// VizAddMesh appends to). Vertices are position, colour and one set of
// texture coordinates (format 0xd, as VizSource::WriteVertices writes them);
// the packet is untextured, unlit and drawn from both sides (flags 0x20 and
// 0x40, as the shooting stars), so the shapes show in their vertex colours;
// the material blends by vertex alpha (mode 1), so kill zones (alpha 0x80)
// are see-through. VizSetTransparent's flags 0x6 would draw a wireframe in
// the material colour (white) instead; no caller uses it.
static ModelResource* CreateDebugVisualisationModel()
{
	DisplayRenderer* renderer = g_displayRenderer;
	if (renderer == NULL) {
		return NULL;
	}

	ModelResource* model = (ModelResource*) AllocateHeapMemory(sizeof(ModelResource));
	void* groupStorage = AllocateHeapMemory(sizeof(ModelTextureGroup));
	void* meshStorage = AllocateHeapMemory(sizeof(ModelPrimitiveTextureRecord));
	if (model == NULL || groupStorage == NULL || meshStorage == NULL) {
		return NULL;
	}

	RendererAuxiliaryResourceRecord material;
	memset(&material, 0, sizeof(material));
	for (LegoS32 component = 0; component < 4; component++) {
		material.m_color0[component] = 1.0f;
		material.m_color1[component] = 1.0f;
		material.m_color2[component] = 1.0f;
		material.m_scaledColor1[component] = 1.0f;
	}
	material.m_mode = 1;

	ModelPrimitiveTextureRecord* mesh = new (meshStorage) ModelPrimitiveTextureRecord();
	RendererDrawPacketView* packet = (RendererDrawPacketView*) mesh;
	packet->m_auxiliaryRecord = (LegoS16) renderer->AcquireAuxiliaryResource(&material, 1);
	const RendererMainDispatch* dispatch = (const RendererMainDispatch*) renderer->m_vtable;
	packet->m_vertices = DecompThiscall(&dispatch->m_createVertexBuffer, renderer, 0xd, k_vizVertexCapacity, 1, 1);
	packet->m_indices = DecompThiscall(&dispatch->m_createIndexBuffer, renderer, 0, k_vizTriangleCapacity * 3);
	if (packet->m_vertices == NULL || packet->m_indices == NULL) {
		return NULL;
	}
	packet->m_primitiveCount = 0;
	packet->m_vertexCount = 0;

	// No texture: one default slot with the "none" mask.
	RendererDefaultRecord* defaults = &packet->m_defaults;
	defaults->m_unk0x00 = 0;
	defaults->m_unk0x04 = 0;
	defaults->m_unk0x07 = 1;
	RendererDefaultSlot* slot = &defaults->m_slots[0];
	slot->m_value = 0;
	slot->m_mask = 0xffff;
	slot->m_kind = 0;
	slot->m_flags = 0;
	defaults->m_unk0x04 = 1;
	defaults->m_unk0x00 |= 1;
	packet->m_flags |= 0x20 | 0x40;
	DecompThiscallVoid(&dispatch->m_prepareDrawPlan, renderer, (RendererStagePlanRequest*) packet);

	ModelTextureGroup* group = new (groupStorage) ModelTextureGroup();
	group->m_type = 1;
	group->m_primitiveCount = 1;
	group->m_primitives = mesh;

	memset(model, 0, sizeof(ModelResource));
	model->m_signature = 0x314c444d; // "MDL1"
	model->m_unk0x24 = 1;
	model->m_groupCount = 1;
	model->m_groups = group;
	return model;
}

void PrepareDebugVisualisationFrame()
{
	const EditorViewOptions* options = GetEditorViewOptions();
	LegoBool32 developmentMode = GetApplication()->IsDevelopmentMode() != FALSE;
	if (!developmentMode && !options->m_killZones && !options->m_checkPoints) {
		return;
	}

	if (g_vizModel == NULL) {
		if (g_editorViewOptions.m_modelFailed) {
			return;
		}
		g_vizModel = CreateDebugVisualisationModel();
		if (g_vizModel == NULL) {
			g_editorViewOptions.m_modelFailed = TRUE;
			return;
		}
	}

	// The supervisor draws the links in its update (CheckPointSupervisor::
	// DrawDebug) while this is set.
	if (options->m_checkPoints) {
		g_checkPointDebugDraw = 1;
	}

	// In development mode the kill zones draw themselves in their update;
	// outside it they are not updated (the supervisor handles them), so the
	// shapes are added here instead.
	if (options->m_killZones && !developmentMode) {
		AddKillZoneShapes();
	}
}

void DrawDebugVisualisation()
{
	if (g_vizModel == NULL) {
		return;
	}
	ModelPrimitiveTextureRecord* mesh = g_vizModel->m_groups->m_primitives;
	if (mesh->m_primitiveCount == 0) {
		return;
	}

	// The shapes are already in world space.
	Quaternion rotation;
	rotation.m_x = 0.0f;
	rotation.m_y = 0.0f;
	rotation.m_z = 0.0f;
	rotation.m_w = 1.0f;
	Vector3 origin;
	origin.m_x = 0.0f;
	origin.m_y = 0.0f;
	origin.m_z = 0.0f;
	DisplayRenderer* renderer = g_displayRenderer;
	const RendererMainDispatch* dispatch = (const RendererMainDispatch*) renderer->m_vtable;
	DecompThiscallVoid(&dispatch->m_setWorldQuaternion, renderer, &rotation, &origin);
	DecompThiscallVoid(&dispatch->m_drawRendererPacket, renderer, (RendererDrawPacketView*) mesh);
}
