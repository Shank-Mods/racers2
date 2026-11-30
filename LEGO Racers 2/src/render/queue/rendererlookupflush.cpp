#include "math/matrix3.h"
#include "math/vector3.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/buffers/rendererbufferobjects.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/models/modelshadow.h"
#include "render/terrain/rendererterrain.h"

#include <math.h>
#include <string.h>

extern DisplayRenderer* g_displayRenderer;

extern void __fastcall RenderDeferredResource(DisplayRenderer* p_renderer, void*, void* p_resource);
extern void __fastcall RenderInitializedResource(void* p_object, void*, void* p_resource);

// The next independently initialized renderer array begins at 0x0067b638.
// This address range is used as point-depth scratch; the 1000-float extent is
// only a working storage bound and is not asserted as the original capacity.
// GLOBAL: LEGORACERS2 0x0067a698
LegoFloat g_rendererPointDepthScratch[1000] = {0.0f};

// The light vector points the way the light travels (SelectLights), so a
// non-negative dot product means the face looks away from the light. Retail
// tests only the sign bit of the stored product: +0.0f counts as facing away,
// -0.0f as facing the light.
static LegoBool32 IsShadowFaceAwayFromLight(LegoS16 p_faceIndex)
{
	const LegoU8* depth = (const LegoU8*) &g_rendererPointDepthScratch[p_faceIndex];
	return (depth[3] & 0x80) == 0;
}

static void CopyShadowPoint(LegoU8* p_destination, const Vector3* p_point)
{
	memcpy(p_destination, p_point, sizeof(Vector3));
}

// STUB: LEGORACERS2 0x004bd870
void RendererLookupTableState::FlushOrderedEntries()
{
	if (m_itemCount <= 0) {
		return;
	}

	for (LegoS32 bucket = (LegoS32) m_bucketCount - 1; bucket >= 0; --bucket) {
		Entry* entry = m_bucketHeads[bucket];
		while (entry != NULL) {
			g_displayRenderer->DrawLookupEntry(entry);
			entry = entry->m_next;
		}
	}
}

// STUB: LEGORACERS2 0x004bd8c0
void RendererLookupTableState::FlushBucketedEntries()
{
	if (m_itemCount <= 0) {
		return;
	}

	Entry** tail = m_bucketTails;
	while (*tail != NULL) {
		Entry* entry = *tail;
		while (entry != NULL) {
			g_displayRenderer->DrawLookupEntry(entry);
			entry = entry->m_next;
		}
		++tail;
	}

	Clear();
}

// STUB: LEGORACERS2 0x004bd900
void RendererLookupTableState::FlushDeferredDrawResources()
{
	if (g_displayRenderer->m_unk0x4d0 < 3 || m_itemCount <= 0) {
		return;
	}

	RendererMainDispatch* dispatch = (RendererMainDispatch*) g_displayRenderer->m_vtable;
	if (dispatch->m_supportsExtendedTextureStages(g_displayRenderer, NULL) != 1) {
		Entry** bucket = m_bucketTails;
		while (*bucket != NULL) {
			Entry* entry = *bucket;
			while (entry != NULL) {
				RenderDeferredResource(g_displayRenderer, NULL, (void*) entry->m_unk0x0c);
				entry = entry->m_next;
			}
			++bucket;
		}
		return;
	}

	// Models with volume geometry (face normals) get stencil shadow volumes;
	// the rest get a projected texture on the ground.
	Entry** bucket = m_bucketTails;
	while (*bucket != NULL) {
		Entry* entry = *bucket;
		while (entry != NULL) {
			void* resource = (void*) entry->m_unk0x0c;
			void* object = *(void**) ((LegoU8*) resource + 8);
			ModelShadowData* shadow = *(ModelShadowData**) ((LegoU8*) object + 0x28);
			if (shadow == NULL || shadow->m_faceRecords == NULL) {
				RenderDeferredResource(g_displayRenderer, NULL, resource);
			}
			entry = entry->m_next;
		}
		++bucket;
	}

	dispatch->m_applyTextureOperation(g_displayRenderer, NULL, 3);

	bucket = m_bucketTails;
	while (*bucket != NULL) {
		Entry* entry = *bucket;
		while (entry != NULL) {
			void* resource = (void*) entry->m_unk0x0c;
			void* object = *(void**) ((LegoU8*) resource + 8);
			ModelShadowData* shadow = *(ModelShadowData**) ((LegoU8*) object + 0x28);
			if (shadow != NULL && shadow->m_faceRecords != NULL) {
				RenderInitializedResource(object, NULL, resource);
			}
			entry = entry->m_next;
		}
		++bucket;
	}

	dispatch->m_drawStencilOverlay(g_displayRenderer, NULL);
	dispatch->m_applyTextureOperation(g_displayRenderer, NULL, 4);
}

// FUNCTION length: 0x305 bytes (0x004c6980-0x004c6c84).
// STUB: LEGORACERS2 0x004c6980
void __fastcall RenderInitializedResource(void* p_object, void*, void* p_resource)
{
	DisplayRenderer* renderer = g_displayRenderer;
	LegoU8* resource = (LegoU8*) p_resource;
	ModelShadowData* shadow = *(ModelShadowData**) ((LegoU8*) p_object + 0x28);
	RendererMainDispatch* rendererDispatch = (RendererMainDispatch*) renderer->m_vtable;
	if (rendererDispatch->m_supportsExtendedTextureStages(renderer, NULL) == 0 || shadow == NULL ||
		shadow->m_faceRecords == NULL || shadow->m_enabled == 0) {
		return;
	}

	// The light direction (+0xd8) is the world-space direction of travel that
	// SelectLights computes per model each frame at the model's centre
	// (directional lights plus point lights in range). It is taken into model
	// space with the transposed rotation, and the sides are extruded a fixed
	// 50 units along it. Checked against retail on 2026-11-29: like retail,
	// the volumes have no caps and no length, height or orientation limit,
	// so a car on a loop wall (light grazing the track) casts a 50-unit streak
	// and an upside-down car's volume ends in mid-air, where its open end and
	// a camera inside it upset the z-pass counts.
	Matrix3 rotation;
	rotation.FUN_004a4d30((const LegoFloat*) (resource + 0x8c));
	Matrix3 inverseRotation;
	inverseRotation.FUN_004a5040(&rotation);
	Vector3 lightDirection = *(Vector3*) (resource + 0xd8);
	lightDirection.FUN_004a4e00(&inverseRotation);
	Vector3 extrusion = lightDirection;
	extrusion.m_x *= 50.0f;
	extrusion.m_y *= 50.0f;
	extrusion.m_z *= 50.0f;

	for (LegoS32 faceIndex = 0; faceIndex < (LegoS32) shadow->m_faceRecordCount; ++faceIndex) {
		const Vector3* normal = &shadow->m_faceRecords[faceIndex];
		g_rendererPointDepthScratch[faceIndex] =
			lightDirection.m_x * normal->m_x + lightDirection.m_y * normal->m_y + lightDirection.m_z * normal->m_z;
	}

	RendererVertexBuffer* vertexBuffer = rendererDispatch->m_getQuadVertexBuffer(renderer, NULL);
	if (vertexBuffer == NULL) {
		return;
	}
	RendererVertexBufferDispatch* vertexDispatch = (RendererVertexBufferDispatch*) vertexBuffer->m_vtable;
	if (vertexDispatch->m_lock(vertexBuffer, NULL, 0, 0, 1, 1) != 1) {
		return;
	}

	LegoU8* destination =
		vertexDispatch->m_getVertex(vertexBuffer, NULL, 0) + vertexDispatch->m_getPositionOffset(vertexBuffer, NULL);
	LegoU32 stride = vertexDispatch->m_getStride(vertexBuffer, NULL);
	vertexDispatch->m_setCursor(vertexBuffer, NULL, 0);
	// Each silhouette edge becomes one quad of the quad index buffer:
	// start, end, start + extrusion, end + extrusion. Retail keeps the chosen
	// direction across edges; it is always assigned before an emit.
	LegoS32 outputVertexCount = 0;
	LegoS32 direction = 0;
	const ModelShadowEdge* edge = shadow->m_edgeRecords;
	const ModelShadowEdge* edgeEnd = edge + shadow->m_edgeRecordCount;
	// An edge is a silhouette edge when exactly one of its faces looks away
	// from the light; the edge is taken in that face's vertex order.
	for (; edge < edgeEnd; ++edge) {
		LegoBool32 firstAway = IsShadowFaceAwayFromLight(edge->m_faces[0]);
		LegoBool32 emit = firstAway;
		if (firstAway) {
			direction = edge->m_directions[0];
		}
		if (edge->m_faceCount == 2 && IsShadowFaceAwayFromLight(edge->m_faces[1])) {
			// Both faces look away: not a silhouette edge.
			emit = !firstAway;
			if (emit) {
				direction = edge->m_directions[1];
			}
		}
		if (!emit) {
			continue;
		}

		const Vector3* edgeStart = &edge->m_vertices[direction];
		const Vector3* edgeFinish = &edge->m_vertices[1 - direction];
		Vector3 extrudedStart;
		extrudedStart.m_x = extrusion.m_x + edgeStart->m_x;
		extrudedStart.m_y = extrusion.m_y + edgeStart->m_y;
		extrudedStart.m_z = extrusion.m_z + edgeStart->m_z;
		Vector3 extrudedFinish;
		extrudedFinish.m_x = extrusion.m_x + edgeFinish->m_x;
		extrudedFinish.m_y = extrusion.m_y + edgeFinish->m_y;
		extrudedFinish.m_z = extrusion.m_z + edgeFinish->m_z;
		CopyShadowPoint(destination, edgeStart);
		destination += stride;
		CopyShadowPoint(destination, edgeFinish);
		destination += stride;
		CopyShadowPoint(destination, &extrudedStart);
		destination += stride;
		CopyShadowPoint(destination, &extrudedFinish);
		destination += stride;
		outputVertexCount += 4;
	}

	vertexDispatch->m_unlock(vertexBuffer, NULL, 1);
	if (outputVertexCount > 0) {
		rendererDispatch->m_setWorldQuaternion(
			renderer,
			NULL,
			(const Quaternion*) (resource + 0x8c),
			(const Vector3*) (resource + 0x9c)
		);
		rendererDispatch->m_drawStencilVolumes(renderer, NULL, outputVertexCount);
	}
}

static LegoU32 ScaleShadowChannel(LegoU32 p_channel, LegoU32 p_factor)
{
	return ((p_channel & 0xff) * p_factor) >> 8;
}

static LegoU32 ScaleShadowColor(LegoU32 p_color, LegoU32 p_factor)
{
	return ScaleShadowChannel(p_color, p_factor) | (ScaleShadowChannel(p_color >> 8, p_factor) << 8) |
		   (ScaleShadowChannel(p_color >> 16, p_factor) << 16) | (ScaleShadowChannel(p_color >> 24, p_factor) << 24);
}

// Retail converts with fistp in the default round-to-nearest-even mode.
static LegoS32 RoundShadowLevel(LegoFloat p_value)
{
	LegoFloat integral = (LegoFloat) floor((double) p_value);
	LegoFloat fraction = p_value - integral;
	LegoS32 result = (LegoS32) integral;
	if (fraction > 0.5f || (fraction == 0.5f && (result & 1) != 0)) {
		result++;
	}
	return result;
}

// Retail tests the sign bit, then compares unsigned against 0xff.
static LegoU32 ClampShadowLevel(LegoS32 p_level)
{
	if (p_level < 0) {
		return 0;
	}
	if ((LegoU32) p_level > 0xff) {
		return 0xff;
	}
	return (LegoU32) p_level;
}

// The projected shadow rectangle in model space (FUN_004c7740, thiscall on
// the shadow data): front-left, front-right, back-left, back-right. Only the
// x/z bounds of these points reach BuildTerrainGeometry.
static void GetProjectedShadowCorners(const ModelShadowData* p_shadow, Vector3* p_corners)
{
	const LegoFloat left = p_shadow->m_center.m_x - p_shadow->m_scaleX;
	const LegoFloat right = p_shadow->m_scaleX + p_shadow->m_center.m_x;
	const LegoFloat front = p_shadow->m_scaleY + p_shadow->m_center.m_z;
	const LegoFloat back = p_shadow->m_center.m_z - p_shadow->m_scaleY;
	p_corners[0].m_x = left;
	p_corners[0].m_y = 0.0f;
	p_corners[0].m_z = front;
	p_corners[1].m_x = right;
	p_corners[1].m_y = 0.0f;
	p_corners[1].m_z = front;
	p_corners[2].m_x = left;
	p_corners[2].m_y = 0.0f;
	p_corners[2].m_z = back;
	p_corners[3].m_x = right;
	p_corners[3].m_y = 0.0f;
	p_corners[3].m_z = back;
}

// Projected (texture) shadow of one model onto every shadow-receiving terrain
// in the renderer's receiver list (DisplayRenderer +0x4c4). The rectangle is
// turned to the model's heading in the ground plane, the terrain under it is
// fetched with BuildTerrainGeometry, and each fetched vertex gets texture
// coordinates in the rectangle and a grey (0xa0) colour scaled by how upright
// the model is and how far above the ground it is.
// FUNCTION length: 0x5e1 bytes (0x004c6fe0-0x004c75c0).
// STUB: LEGORACERS2 0x004c6fe0
void __fastcall RenderDeferredResource(DisplayRenderer* p_renderer, void*, void* p_resource)
{
	LegoU8* resource = (LegoU8*) p_resource;
	LegoU8* resourceOwner = *(LegoU8**) (resource + 8);
	ModelShadowData* shadow = *(ModelShadowData**) (resourceOwner + 0x28);
	if (shadow->m_enabled == 0 || p_renderer->m_unk0x4c0 < 1) {
		return;
	}

	RendererDrawPacketView* packet = (RendererDrawPacketView*) p_renderer->m_unk0x4b4;
	LegoS32 texture = shadow->m_textureId;
	if (texture == -1) {
		texture = *(LegoS32*) ((LegoU8*) p_renderer + 0x4bc);
	}
	packet->m_defaults.m_slots[0].m_mask = (LegoU16) texture;
	RendererVertexBuffer* vertexBuffer = packet->m_vertices;
	RendererIndexBuffer* indexBuffer = packet->m_indices;

	Matrix3 rotation;
	rotation.FUN_004a4d30((const LegoFloat*) (resource + 0x8c));
	const Vector3 modelPosition = *(const Vector3*) (resource + 0x9c);
	// m[1][1] is the y component of the model's up axis: no shadow once the
	// model is tilted more than 60 degrees (or upside down).
	const LegoFloat upright = rotation.m_values[1][1];
	if (!(upright >= 0.5f)) {
		return;
	}
	const LegoFloat strength = (upright - 0.5f) * 2.0f * (1.0f - *(LegoFloat*) (resource + 0xc0));
	const LegoU32 level = ClampShadowLevel(RoundShadowLevel(strength * 255.0f));
	const LegoU32 baseColor = ScaleShadowColor(0xa0a0a0a0, level);


	// The model's forward axis flattened onto the ground, and its
	// perpendicular. Corners map (x, z) -> x * side + z * forward and texture
	// coordinates invert that mapping.
	Vector3 forward;
	forward.m_x = rotation.m_values[0][2];
	forward.m_y = 0.0f;
	forward.m_z = rotation.m_values[2][2];
	forward.Normalize();
	Vector3 side;
	side.m_x = 0.0f - forward.m_z;
	side.m_y = 0.0f;
	side.m_z = forward.m_x - 0.0f;

	Vector3 corners[4];
	GetProjectedShadowCorners(shadow, corners);
	const LegoFloat inverseWidth = 1.0f / (shadow->m_scaleX + shadow->m_scaleX);
	const LegoFloat inverseDepth = 1.0f / (shadow->m_scaleY + shadow->m_scaleY);
	for (LegoS32 i = 0; i < 4; ++i) {
		Vector3* corner = &corners[i];
		const LegoFloat x = side.m_x * corner->m_x + side.m_y * corner->m_y + side.m_z * corner->m_z;
		const LegoFloat z = forward.m_x * corner->m_x + forward.m_z * corner->m_z + forward.m_y * corner->m_y;
		corner->m_x = modelPosition.m_x + x;
		corner->m_y = modelPosition.m_y + 0.0f;
		corner->m_z = modelPosition.m_z + z;
	}

	// Vertical extent of the model: no shadow on ground above its top, and
	// the shadow fades out over the first 10 units its bottom is above the
	// ground. Retail reads +0x04 and +0x10 of the bounds record, or uses the
	// radius at +0x08.
	LegoFloat top;
	LegoFloat bottom;
	const LegoFloat* bounds = *(const LegoFloat**) (resourceOwner + 0x14);
	if (bounds != NULL) {
		top = bounds[1] + modelPosition.m_y;
		bottom = bounds[4] + modelPosition.m_y;
	}
	else {
		const LegoFloat radius = *(LegoFloat*) (resourceOwner + 8);
		top = radius + modelPosition.m_y;
		bottom = modelPosition.m_y - radius;
	}

	Vector3 groundPoint;
	groundPoint.m_x = 0.0f;
	groundPoint.m_y = 0.0f;
	groundPoint.m_z = 0.0f;
	((RendererVertexBufferDispatch*) vertexBuffer->m_vtable)->m_setBufferPolicy(vertexBuffer, NULL, 1);
	((RendererIndexBufferDispatch*) indexBuffer->m_vtable)->m_setBufferPolicy(indexBuffer, NULL, 1);

	for (LegoS32 itemIndex = 0; itemIndex < (LegoS32) p_renderer->m_resourceWorkList->m_count; ++itemIndex) {
		// The list holds pointers to the shadow-receiving objects (the ground).
		LegoU8* item = *(LegoU8**) ((LegoU8*) p_renderer->m_resourceWorkList->m_elements +
									 p_renderer->m_resourceWorkList->m_stride * itemIndex);
		void* itemGeometry = *(void**) (item + 0x54);
		typedef Vector3*(__fastcall * GetItemVector)(void*, void*);
		typedef Matrix3*(__fastcall * GetItemMatrix)(void*, void*);
		void** itemVtable = *(void***) itemGeometry;
		// Becomes the receiver's position relative to the model below.
		Vector3 receiverOffset = *((GetItemVector) itemVtable[0x14 / 4])(itemGeometry, NULL);
		Matrix3 receiverRotation = *((GetItemMatrix) itemVtable[0x18 / 4])(itemGeometry, NULL);

		packet->m_primitiveCount = 0;
		RendererVertexBufferDispatch* vertexDispatch = (RendererVertexBufferDispatch*) vertexBuffer->m_vtable;
		if (vertexDispatch->m_lock(vertexBuffer, NULL, 0, 0, 0, 0) == 1) {
			if (((RendererIndexBufferDispatch*) indexBuffer->m_vtable)->m_lock(indexBuffer, NULL, 0, 0, 1) == 1) {
				RendererMainDispatch* dispatch = (RendererMainDispatch*) p_renderer->m_vtable;
				dispatch->m_buildTerrainGeometry(
					(Terrain*) item,
					&groundPoint,
					corners,
					4,
					(RendererTerrainGeometryPacket*) packet,
					0
				);
				LegoS32 vertexCount = packet->m_vertexCount;
				// The ground height under the rectangle's centre, in world space.
				groundPoint.FUN_004a4e00(&receiverRotation);
				groundPoint.m_x += receiverOffset.m_x;
				groundPoint.m_y += receiverOffset.m_y;
				groundPoint.m_z += receiverOffset.m_z;
				receiverOffset.m_x -= modelPosition.m_x;
				receiverOffset.m_y -= modelPosition.m_y;
				receiverOffset.m_z -= modelPosition.m_z;
				if (vertexCount > 0 && top > groundPoint.m_y) {
					LegoFloat height = bottom - groundPoint.m_y;
					if (!(height >= 0.0f)) {
						height = 0.0f;
					}
					else if (height > 10.0f) {
						height = 10.0f;
					}
					const LegoU32 fade =
						ClampShadowLevel(RoundShadowLevel((1.0f - height * 0.1f) * strength * 255.0f));
					LegoU32 color = ScaleShadowColor(baseColor, fade);


					vertexDispatch = (RendererVertexBufferDispatch*) vertexBuffer->m_vtable;
					vertexDispatch->m_setCursor(vertexBuffer, NULL, 0);
					do {
						// Vertex relative to the model, in world orientation.
						Vector3 offset = *vertexDispatch->m_getCurrentPosition(vertexBuffer, NULL);
						offset.FUN_004a4e00(&receiverRotation);
						offset.m_x += receiverOffset.m_x;
						offset.m_y += receiverOffset.m_y;
						offset.m_z += receiverOffset.m_z;
						RendererTextureCoordinate uv;
						uv.m_u = (offset.m_x * side.m_x + offset.m_z * side.m_z + offset.m_y * side.m_y) * inverseWidth +
								 0.5f;
						uv.m_v =
							(offset.m_y * forward.m_y + offset.m_x * forward.m_x + offset.m_z * forward.m_z) *
								inverseDepth +
							0.5f;
						vertexDispatch->m_setCurrentTextureCoordinate(vertexBuffer, NULL, 0, &uv);
						vertexDispatch->m_setCurrentColor(vertexBuffer, NULL, &color);
						vertexDispatch->m_advanceCursor(vertexBuffer, NULL);
					} while (--vertexCount != 0);
				}
				else {
					// Nothing under the rectangle, or ground above the model:
					// the fetched triangles must not be drawn.
					packet->m_primitiveCount = 0;
				}
				((RendererIndexBufferDispatch*) indexBuffer->m_vtable)->m_unlock(indexBuffer, NULL, 1, 0);
			}
			((RendererVertexBufferDispatch*) vertexBuffer->m_vtable)->m_unlock(vertexBuffer, NULL, 1);
		}
		if (packet->m_primitiveCount != 0) {
			RendererMainDispatch* dispatch = (RendererMainDispatch*) p_renderer->m_vtable;
			Vector3* itemPosition = ((GetItemVector) itemVtable[0x14 / 4])(itemGeometry, NULL);
			Matrix3* itemRotation = ((GetItemMatrix) itemVtable[0x18 / 4])(itemGeometry, NULL);
			dispatch->m_setWorldMatrix(p_renderer, NULL, itemRotation, itemPosition);
			dispatch->m_drawRendererPacket(p_renderer, NULL, packet);
		}
	}
	((RendererIndexBufferDispatch*) indexBuffer->m_vtable)->m_setBufferPolicy(indexBuffer, NULL, 0);
	((RendererVertexBufferDispatch*) vertexBuffer->m_vtable)->m_setBufferPolicy(vertexBuffer, NULL, 0);
}
