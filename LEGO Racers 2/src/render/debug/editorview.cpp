#include "render/debug/editorview.h"

#include "core/application/application.h"
#include "core/application/commandline.h"
#include "game/objects/gamemanager.h"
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

#if LR2_PLATFORM_LAYER
#include "platform/host/hostclock.h"
#include "platform/host/hostfile.h"
#endif

#include <new.h>
#include <stdio.h>
#include <string.h>
#if !LR2_PLATFORM_LAYER
#include <windows.h>
#endif

// Fork code, not in retail (no retail addresses in this file). See
// editorview.h for the options and docs/wip/dev-tools-viz.md for the design.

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

// What the diagnostic log reports (see editorview.h). The per-second fields
// are summed over the frames of the current second; the others are the
// latest value.
struct EditorViewStats {
	LegoBool32 m_logStarted;      // the log file was emptied for this run
	DWORD m_start;                // tick count of the first logged frame
	DWORD m_lastWrite;            // tick count of the last line
	LegoS32 m_quadRecordsKept;    // world loader (latest world)
	LegoS32 m_quadRecordsDropped; // world loader: record table full
	LegoS32 m_quadsSkipped;       // ConstructAIQuad: object list nearly full (since start)
	LegoS32 m_frames;             // per second: PrepareDebugVisualisationFrame calls
	LegoS32 m_killZones;          // last frame: kill zones added
	LegoS32 m_killZoneTriangles;  // last frame: triangles they added
	LegoS32 m_linkSupervisors;    // last frame: checkpoint supervisors drawn
	LegoS32 m_linkTriangles;      // last frame: triangles the links added
	LegoS32 m_draws;              // per second: mesh draws (one per camera)
	LegoS32 m_emptyDraws;         // per second: draws skipped, mesh empty
	LegoS32 m_drawnVertices;      // last draw
	LegoS32 m_drawnTriangles;     // last draw
	LegoS32 m_mostTriangles;      // per second: largest mesh drawn
};

static EditorViewStats g_editorViewStats;

static inline const EditorViewOptions* GetEditorViewOptions()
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

LegoBool32 HasRoomForEditorObject()
{
	if (GetApplication()->IsDevelopmentMode() != FALSE) {
		return TRUE; // development mode grows the object list as needed
	}
	return g_gameObjectCount + k_editorObjectReserve < g_gameObjectCapacity;
}

void NoteEditorAIQuadRecords(LegoS32 p_kept, LegoS32 p_dropped)
{
	g_editorViewStats.m_quadRecordsKept = p_kept;
	g_editorViewStats.m_quadRecordsDropped = p_dropped;
}

void NoteEditorAIQuadSkipped()
{
	g_editorViewStats.m_quadsSkipped++;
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

// Outside development mode the renderer creates no Direct3D buffers when a
// vertex or index buffer is made (m_createDeviceBuffers is 0): the buffers
// made while a track loads get theirs from RestoreDeviceResources when the
// loading ends. The visualisation model is made later, at the first drawn
// frame, so without this its buffers never had a Direct3D side: the shapes
// were written into the local copies only and every draw failed (the cause
// of the missing kill zones and checkpoint links in the first in-game test).
// This creates them as RestoreDeviceResources would; a device reset later
// releases and restores them with all the others.
static void EnsureDebugVisualisationDeviceBuffers(
	DisplayRenderer* p_renderer,
	RendererVertexBuffer* p_vertices,
	RendererIndexBuffer* p_indices
)
{
	RendererVertexStorage* storage = p_vertices->m_storage;
	if (storage != NULL && storage->m_deviceBuffer == NULL) {
		DWORD usage =
			(storage->m_flags & 2) != 0 ? p_renderer->m_vertexBufferUsage | D3DUSAGE_DYNAMIC : D3DUSAGE_WRITEONLY;
		if (p_renderer->m_device->CreateVertexBuffer(
				storage->m_capacity,
				usage,
				storage->m_format,
				D3DPOOL_DEFAULT,
				&storage->m_deviceBuffer
			) == D3D_OK &&
			storage->m_nextVertex > 0) {
			// The storage may be shared with buffers made earlier: upload them.
			BYTE* mapped = storage->Lock(0, storage->m_nextVertex, 1, 0);
			if (mapped != NULL) {
				memcpy(mapped, storage->m_base, storage->m_stride * storage->m_nextVertex);
				storage->Unlock();
			}
		}
	}
	if (p_indices->m_deviceBuffer == NULL) {
		p_renderer->m_device->CreateIndexBuffer(
			p_indices->m_count * 2,
			D3DUSAGE_WRITEONLY,
			D3DFMT_INDEX16,
			D3DPOOL_DEFAULT,
			&p_indices->m_deviceBuffer
		);
	}
}

static inline LegoBool32 HasDebugVisualisationDeviceBuffers()
{
	if (g_vizModel == NULL) {
		return FALSE;
	}
	ModelPrimitiveTextureRecord* mesh = g_vizModel->m_groups->m_primitives;
	return mesh->m_vertexBuffer->m_storage != NULL && mesh->m_vertexBuffer->m_storage->m_deviceBuffer != NULL &&
		   mesh->m_indexBuffer->m_deviceBuffer != NULL;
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

	EnsureDebugVisualisationDeviceBuffers(renderer, packet->m_vertices, packet->m_indices);
	return model;
}

static inline LegoS32 GetDebugVisualisationTriangles()
{
	return g_vizModel != NULL ? g_vizModel->m_groups->m_primitives->m_primitiveCount : 0;
}

// Writes one line of the diagnostic log (see editorview.h), at most once a
// second, and starts the next second's counts.
static void WriteEditorViewLog()
{
	EditorViewStats* stats = &g_editorViewStats;
#if LR2_PLATFORM_LAYER
	DWORD now = HostReadMilliseconds();
#else
	DWORD now = GetTickCount();
#endif
	if (stats->m_logStarted && now - stats->m_lastWrite < 1000) {
		return;
	}

	LegoChar path[MAX_PATH + 32];
#if LR2_PLATFORM_LAYER
	DWORD length = HostGetTempPath(path, MAX_PATH);
#else
	DWORD length = GetTempPathA(MAX_PATH, path);
#endif
	if (length == 0 || length > MAX_PATH) {
		strcpy(path, ".\\");
	}
	strcat(path, "lr2-editorview.log");
	FILE* file = fopen(path, stats->m_logStarted ? "a" : "w");
	if (!stats->m_logStarted) {
		stats->m_logStarted = TRUE;
		stats->m_start = now;
		if (file != NULL) {
			fprintf(
				file,
				"LEGO Racers 2 fork: /editorview diagnostics, one line per second (docs/modding-tools.md)\n"
				"options: editorview=%d killzones=%d checkpoints=%d devmode=%d\n",
				g_editorViewOptions.m_editorView != FALSE,
				g_editorViewOptions.m_killZones != FALSE,
				g_editorViewOptions.m_checkPoints != FALSE,
				GetApplication()->IsDevelopmentMode() != FALSE
			);
		}
	}
	stats->m_lastWrite = now;

	if (file != NULL) {
		LegoS32 quads;
		LegoS32 quadModels;
		CountEditorAIQuads(&quads, &quadModels);
		const LegoChar* model = g_vizModel != NULL ? "ok" : (g_editorViewOptions.m_modelFailed ? "FAILED" : "none");
		fprintf(
			file,
			"t=%lus frames=%ld | AI quads: records kept=%ld dropped=%ld, objects=%ld skipped=%ld, with model=%ld"
			" | kill zones=%ld (%ld tris) | checkpoint supervisors=%ld (%ld tris)"
			" | viz model=%s d3d buffers=%s, draws=%ld empty=%ld, last draw %ld verts %ld tris, most %ld tris\n",
			(unsigned long) ((now - stats->m_start) / 1000),
			(long) stats->m_frames,
			(long) stats->m_quadRecordsKept,
			(long) stats->m_quadRecordsDropped,
			(long) quads,
			(long) stats->m_quadsSkipped,
			(long) quadModels,
			(long) stats->m_killZones,
			(long) stats->m_killZoneTriangles,
			(long) stats->m_linkSupervisors,
			(long) stats->m_linkTriangles,
			model,
			HasDebugVisualisationDeviceBuffers() ? "yes" : "NO",
			(long) stats->m_draws,
			(long) stats->m_emptyDraws,
			(long) stats->m_drawnVertices,
			(long) stats->m_drawnTriangles,
			(long) stats->m_mostTriangles
		);
		fclose(file);
	}
	stats->m_frames = 0;
	stats->m_draws = 0;
	stats->m_emptyDraws = 0;
	stats->m_mostTriangles = 0;
}

void PrepareDebugVisualisationFrame()
{
	const EditorViewOptions* options = GetEditorViewOptions();
	LegoBool32 developmentMode = GetApplication()->IsDevelopmentMode() != FALSE;
	LegoBool32 logging = options->m_editorView || options->m_killZones || options->m_checkPoints;
	if (!developmentMode && !logging) {
		return;
	}
	if (logging) {
		g_editorViewStats.m_frames++;
		WriteEditorViewLog();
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

	// In development mode the kill zones draw themselves in their update;
	// outside it they are not updated (the supervisor handles them), so the
	// shapes are added here instead.
	if (options->m_killZones && !developmentMode) {
		LegoS32 before = GetDebugVisualisationTriangles();
		g_editorViewStats.m_killZones = AddKillZoneShapes();
		g_editorViewStats.m_killZoneTriangles = GetDebugVisualisationTriangles() - before;
	}

	// The checkpoint links, added here once per drawn frame rather than in
	// the supervisor's update (retail's g_checkPointDebugDraw switch), which
	// only runs in frames with a simulation step: the links would flicker.
	if (options->m_checkPoints) {
		LegoS32 before = GetDebugVisualisationTriangles();
		g_editorViewStats.m_linkSupervisors = AddCheckPointLinkShapes();
		g_editorViewStats.m_linkTriangles = GetDebugVisualisationTriangles() - before;
	}
}

void DrawDebugVisualisation()
{
	if (g_vizModel == NULL) {
		return;
	}
	ModelPrimitiveTextureRecord* mesh = g_vizModel->m_groups->m_primitives;
	if (mesh->m_primitiveCount == 0) {
		g_editorViewStats.m_emptyDraws++;
		return;
	}
	g_editorViewStats.m_draws++;
	g_editorViewStats.m_drawnVertices = mesh->m_vertexCount;
	g_editorViewStats.m_drawnTriangles = mesh->m_primitiveCount;
	if (g_editorViewStats.m_mostTriangles < mesh->m_primitiveCount) {
		g_editorViewStats.m_mostTriangles = mesh->m_primitiveCount;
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
