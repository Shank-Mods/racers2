#include "math/floatabs.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/draw/renderershadowshared.h"
#include "render/models/modelresource.h"
#include "render/models/modelshadow.h"

#include <math.h>
#include <new.h>
#include <string.h>

namespace
{
struct ShadowTemporaryFace {
	LegoU32 m_used;
	LegoS16 m_vertices[3];
	undefined2 m_unk0x0a;
	Vector3 m_normal;
};
DECOMP_SIZE_ASSERT(ShadowTemporaryFace, 0x18);
DECOMP_STATIC_ASSERT(offsetof(ShadowTemporaryFace, m_normal) == 0x0c);

struct ShadowTemporaryEdge {
	LegoU16 m_vertices[2];
	LegoS16 m_faces[8];
	undefined m_unk0x14[0x24 - 0x14];
	LegoU16 m_directions[8];
	undefined4 m_unk0x34;
	LegoS32 m_count;
};
DECOMP_SIZE_ASSERT(ShadowTemporaryEdge, 0x3c);
DECOMP_STATIC_ASSERT(offsetof(ShadowTemporaryEdge, m_directions) == 0x24);
DECOMP_STATIC_ASSERT(offsetof(ShadowTemporaryEdge, m_count) == 0x38);

// The model's first texture group of a type (1 = plain, 2 = the low-detail
// shadow geometry), looked up afresh on every use as retail does.
LR2_FORCEINLINE ModelTextureGroup* FindShadowGeometryGroup(ModelResource* p_model, LegoU32 p_type)
{
	for (LegoS32 index = 0; index < p_model->m_groupCount; ++index) {
		if (p_model->m_groups[index].m_type == p_type) {
			return &p_model->m_groups[index];
		}
	}
	return NULL;
}

LR2_FORCEINLINE LegoS32 GetShadowPrimitiveCount(ModelResource* p_model, LegoU32 p_type)
{
	ModelTextureGroup* group = FindShadowGeometryGroup(p_model, p_type);
	return group != NULL ? group->m_primitiveCount : 0;
}

LR2_FORCEINLINE ModelPrimitiveTextureRecord* GetShadowPrimitives(ModelResource* p_model, LegoU32 p_type)
{
	ModelTextureGroup* group = FindShadowGeometryGroup(p_model, p_type);
	return group != NULL ? group->m_primitives : NULL;
}

// The model's shadow record (ModelResource +0x28), read afresh on every use.
LR2_FORCEINLINE ModelShadowData* ShadowOf(ModelResource* p_model)
{
	return (ModelShadowData*) p_model->m_unk0x28;
}

LR2_FORCEINLINE LegoBool32 ShadowVectorsEqual(const Vector3* p_first, const Vector3* p_second)
{
	// The x87 status-word test retail uses also accepts unordered comparisons.
	return !(AbsoluteFloat(p_first->m_x - p_second->m_x) > 0.0001f) &&
		   !(AbsoluteFloat(p_first->m_y - p_second->m_y) > 0.0001f) &&
		   !(AbsoluteFloat(p_first->m_z - p_second->m_z) > 0.0001f);
}

LR2_FORCEINLINE void ReadShadowGeometry(
	ModelResource* p_model,
	LegoU32 p_type,
	ShadowTemporaryFace* p_faces,
	Vector3* p_vertices,
	LegoS32* p_faceCount,
	LegoS32* p_vertexCount
)
{
	*p_faceCount = 0;
	*p_vertexCount = 0;
	LegoS32 indexBase = 0;
	for (LegoS32 primitiveIndex = 0; primitiveIndex < GetShadowPrimitiveCount(p_model, p_type); ++primitiveIndex) {
		RendererVertexBuffer* vertices = GetShadowPrimitives(p_model, p_type)[primitiveIndex].m_vertexBuffer;
		RendererIndexBuffer* indices = GetShadowPrimitives(p_model, p_type)[primitiveIndex].m_indexBuffer;
		LegoS32 faceCount = GetShadowPrimitives(p_model, p_type)[primitiveIndex].m_primitiveCount;
		const RendererVertexBufferDispatch* vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		LegoS32 count = vertexDispatch->m_getCount(vertices, NULL);
		if (indices->m_unk0x0c != 0) {
			continue;
		}
		if (vertexDispatch->m_lock(vertices, NULL, 0, count, 0, 0) == 1) {
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			vertexDispatch->m_setCursor(vertices, NULL, 0);
			for (LegoS32 vertex = 0; vertex < count; ++vertex) {
				vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
				p_vertices[*p_vertexCount + vertex] = *vertexDispatch->m_getCurrentPosition(vertices, NULL);
				vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
				vertexDispatch->m_advanceCursor(vertices, NULL);
			}
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			vertexDispatch->m_unlock(vertices, NULL, 0);
			if (count > 0) {
				*p_vertexCount += count;
			}
		}
		const RendererIndexBufferDispatch* indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
		if (indexDispatch->m_lock(indices, NULL, 0, (indices->m_writtenEnd - indices->m_data) / 2, 0) == 1) {
			for (LegoS32 faceIndex = 0; faceIndex < faceCount; ++faceIndex) {
				ShadowTemporaryFace* face = &p_faces[(*p_faceCount)++];
				const LegoU16* triangle = (const LegoU16*) indices->m_data + faceIndex * 3;
				for (LegoS32 corner = 0; corner < 3; ++corner) {
					face->m_vertices[corner] = (LegoS16) (triangle[corner] + indexBase);
				}
				const Vector3* a = &p_vertices[face->m_vertices[0]];
				const Vector3* b = &p_vertices[face->m_vertices[1]];
				const Vector3* c = &p_vertices[face->m_vertices[2]];
				Vector3 first;
				Vector3 second;
				first.m_x = a->m_x - b->m_x;
				first.m_y = a->m_y - b->m_y;
				first.m_z = a->m_z - b->m_z;
				second.m_x = b->m_x - c->m_x;
				second.m_y = b->m_y - c->m_y;
				second.m_z = b->m_z - c->m_z;
				face->m_normal.m_z = second.m_y * first.m_x - first.m_y * second.m_x;
				face->m_normal.m_x = second.m_z * first.m_y - second.m_y * first.m_z;
				face->m_normal.m_y = first.m_z * second.m_x - second.m_z * first.m_x;
				face->m_normal.Normalize();
				face->m_used = 1;
			}
			indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
			indexDispatch->m_unlock(indices, NULL, 0, 1);
		}
		indexBase += count;
	}
}

LR2_FORCEINLINE void WeldShadowVertices(
	ShadowTemporaryFace* p_faces,
	LegoS32 p_faceCount,
	Vector3* p_vertices,
	LegoS32 p_vertexCount
)
{
	for (LegoS32 first = 0; first < p_vertexCount; ++first) {
		for (LegoS32 second = first + 1; second < p_vertexCount; ++second) {
			if (ShadowVectorsEqual(&p_vertices[first], &p_vertices[second])) {
				for (LegoS32 face = 0; face < p_faceCount; ++face) {
					for (LegoS32 corner = 0; corner < 3; ++corner) {
						if (p_faces[face].m_vertices[corner] == second) {
							p_faces[face].m_vertices[corner] = (LegoS16) first;
						}
					}
				}
			}
		}
	}
}

LR2_FORCEINLINE void RemoveDuplicateShadowFaces(ShadowTemporaryFace* p_faces, LegoS32 p_faceCount)
{
	for (LegoS32 first = 0; first < p_faceCount; ++first) {
		if (p_faces[first].m_used == 0) {
			continue;
		}
		for (LegoS32 second = first + 1; second < p_faceCount; ++second) {
			if (p_faces[second].m_used == 0) {
				continue;
			}
			LegoS32 corner;
			for (corner = 0; corner < 3; ++corner) {
				LegoS32 other;
				for (other = 0; other < 3; ++other) {
					if (p_faces[first].m_vertices[corner] == p_faces[second].m_vertices[other]) {
						break;
					}
				}
				if (other == 3) {
					break;
				}
			}
			const Vector3* a = &p_faces[first].m_normal;
			const Vector3* b = &p_faces[second].m_normal;
			if (corner == 3 && a->m_x * b->m_x + a->m_z * b->m_z + b->m_y * a->m_y > 0.0f) {
				p_faces[second].m_used = 0;
			}
		}
	}
}

LR2_FORCEINLINE LegoS32
BuildShadowEdges(ShadowTemporaryFace* p_faces, LegoS32 p_faceCount, ShadowTemporaryEdge* p_edges)
{
	LegoS32 count = 0;
	for (LegoS32 face = 0; face < p_faceCount; ++face) {
		if (p_faces[face].m_used == 0) {
			continue;
		}
		for (LegoS32 corner = 0; corner < 3; ++corner) {
			LegoU16 a = (LegoU16) p_faces[face].m_vertices[corner];
			LegoU16 b = (LegoU16) p_faces[face].m_vertices[(corner + 1) % 3];
			LegoS32 index;
			for (index = 0; index < count; ++index) {
				ShadowTemporaryEdge* edge = &p_edges[index];
				if (((edge->m_vertices[0] == a && edge->m_vertices[1] == b) ||
					 (edge->m_vertices[0] == b && edge->m_vertices[1] == a)) &&
					edge->m_count < 8) {
					edge->m_directions[edge->m_count] = edge->m_vertices[0] != a;
					edge->m_faces[edge->m_count++] = (LegoS16) face;
					break;
				}
			}
			if (index == count) {
				ShadowTemporaryEdge* edge = &p_edges[count++];
				edge->m_vertices[0] = a;
				edge->m_vertices[1] = b;
				edge->m_faces[0] = (LegoS16) face;
				edge->m_directions[0] = 0;
				edge->m_count = 1;
			}
		}
	}
	return count;
}

LR2_FORCEINLINE void RemoveCoplanarShadowEdges(
	ShadowTemporaryFace* p_faces,
	ShadowTemporaryEdge* p_edges,
	LegoS32* p_edgeCount
)
{
	for (LegoS32 edge = 0; edge < *p_edgeCount; ++edge) {
		ShadowTemporaryEdge* record = &p_edges[edge];
		LegoS32 face = 1;
		for (; face < record->m_count; ++face) {
			if (!ShadowVectorsEqual(&p_faces[record->m_faces[0]].m_normal, &p_faces[record->m_faces[face]].m_normal)) {
				break;
			}
		}
		if (face == record->m_count && record->m_count > 1) {
			*record = p_edges[--*p_edgeCount];
			--edge;
		}
	}
}

LR2_FORCEINLINE LegoS32 CompactShadowNormals(
	ShadowTemporaryFace* p_faces,
	LegoS32 p_faceCount,
	ShadowTemporaryEdge* p_edges,
	LegoS32 p_edgeCount
)
{
	LegoS32 count = 0;
	for (LegoS32 face = 0; face < p_faceCount; ++face) {
		if (p_faces[face].m_used != 1) {
			continue;
		}
		LegoBool32 used = FALSE;
		LegoS32 edge;
		for (edge = 0; edge < p_edgeCount; ++edge) {
			for (LegoS32 index = 0; index < p_edges[edge].m_count; ++index) {
				if (p_edges[edge].m_faces[index] == face) {
					used = TRUE;
				}
			}
		}
		if (!used) {
			continue;
		}
		LegoS32 destination;
		for (destination = 0; destination < count; ++destination) {
			if (face != destination && ShadowVectorsEqual(&p_faces[destination].m_normal, &p_faces[face].m_normal)) {
				break;
			}
		}
		if (destination == count) {
			p_faces[count++] = p_faces[face];
		}
		if (destination != face) {
			for (edge = 0; edge < p_edgeCount; ++edge) {
				for (LegoS32 index = 0; index < p_edges[edge].m_count; ++index) {
					if (p_edges[edge].m_faces[index] == face) {
						p_edges[edge].m_faces[index] = (LegoS16) destination;
					}
				}
			}
		}
	}
	return count;
}
} // namespace

// STUB: LEGORACERS2 0x004a9630
void ModelResource::ConfigureModelShadow(LegoU32 p_enable, const LegoChar* p_texture, LegoU32 p_generate)
{
	if (p_enable) {
		if (((const RendererMainDispatch*) g_displayRenderer->m_vtable)
				->m_supportsExtendedTextureStages(g_displayRenderer, NULL) == 0) {
			p_generate = 0;
		}
		this->GenerateModelShadowData(p_generate, p_texture);
		if (p_generate == 1) {
			m_hasSpecialPrimitives = 1;
		}
	}
	else {
		ReleaseShadowData();
	}
}

// STUB: LEGORACERS2 0x004c5bb0
void ModelResource::GenerateModelShadowData(LegoU32 p_generate, const LegoChar* p_texture)
{
	LegoU32 type = 2;
	LegoBool32 retried = FALSE;
	DecompThiscallFunctionVoid(&RendererInitialiseProjectedShadows, g_displayRenderer);
	if (m_unk0x28 == NULL) {
		void* storage = AllocateHeapMemory(sizeof(ModelShadowData));
		m_unk0x28 = storage != NULL ? new (storage) ModelShadowData() : NULL;
	}
	LegoS32 reference = (LegoS32) ShadowOf(this)->m_referenceCount++;
	if (p_texture != NULL) {
		ShadowOf(this)->m_textureId = g_displayRenderer->CreateTextureResource(p_texture, 0, -1, 1, 1);
		if (reference < 32) {
			ShadowOf(this)->m_textureReferenceMask |= 1 << reference;
		}
	}
	if (p_generate == 0) {
		return;
	}
	if (ShadowOf(this)->m_faceRecords == NULL) {
		if (FindShadowGeometryGroup(this, 2) == NULL) {
			type = 1;
		}
		LegoS32 maximumFaces = 0;
		for (LegoS32 index = 0; index < GetShadowPrimitiveCount(this, type); ++index) {
			maximumFaces += GetShadowPrimitives(this, type)[index].m_primitiveCount;
		}
		if (maximumFaces > 1000) {
			return;
		}
		ShadowTemporaryFace* faces =
			(ShadowTemporaryFace*) GetMemoryHeap()->AllocateFromEnd(24000, "Temp shadow faces");
		ShadowTemporaryEdge* edges =
			(ShadowTemporaryEdge*) GetMemoryHeap()->AllocateFromEnd(180000, "Temp shadow edges");
		Vector3* vertices = (Vector3*) GetMemoryHeap()->AllocateFromEnd(36000, "Temp shadow vectors");
		LegoS32 faceCount;
		LegoS32 vertexCount;
		LegoS32 edgeCount;
		for (;;) {
			ReadShadowGeometry(this, type, faces, vertices, &faceCount, &vertexCount);
			if (!retried) {
				WeldShadowVertices(faces, faceCount, vertices, vertexCount);
			}
			RemoveDuplicateShadowFaces(faces, faceCount);
			edgeCount = BuildShadowEdges(faces, faceCount, edges);
			LegoBool32 nonManifold = FALSE;
			if (!retried) {
				for (LegoS32 edge = 0; edge < edgeCount; ++edge) {
					if (edges[edge].m_count > 2) {
						nonManifold = TRUE;
					}
				}
			}
			if (!nonManifold) {
				break;
			}
			retried = TRUE;
		}
		RemoveCoplanarShadowEdges(faces, edges, &edgeCount);
		LegoS32 normalCount = CompactShadowNormals(faces, faceCount, edges, edgeCount);
		LegoS32 outputCount = 0;
		LegoS32 edge;
		for (edge = 0; edge < edgeCount; ++edge) {
			outputCount += edges[edge].m_count < 3 ? 1 : edges[edge].m_count;
		}
		ShadowOf(this)->m_faceRecords =
			(Vector3*) GetMemoryHeap()->Allocate(normalCount * sizeof(Vector3), "Shadow face info");
		Vector3* normals = ShadowOf(this)->m_faceRecords;
		ShadowOf(this)->m_edgeRecords =
			(ModelShadowEdge*) GetMemoryHeap()->Allocate(outputCount * sizeof(ModelShadowEdge), "Shadow edge info");
		ModelShadowEdge* output = ShadowOf(this)->m_edgeRecords;
		ShadowOf(this)->m_edgeRecordCount = outputCount;
		ShadowOf(this)->m_faceRecordCount = normalCount;
		for (LegoS32 normal = 0; normal < normalCount; ++normal) {
			normals[normal] = faces[normal].m_normal;
		}
		for (edge = 0; edge < edgeCount; ++edge) {
			ShadowTemporaryEdge* input = &edges[edge];
			LegoS32 records = input->m_count < 3 ? 1 : input->m_count;
			for (LegoS32 record = 0; record < records; ++record) {
				output->m_vertices[0] = vertices[input->m_vertices[0]];
				output->m_vertices[1] = vertices[input->m_vertices[1]];
				output->m_faceCount = input->m_count < 3 ? input->m_count : 1;
				for (LegoS32 face = 0; face < output->m_faceCount; ++face) {
					LegoS32 source = input->m_count < 3 ? face : record;
					output->m_directions[face] = input->m_directions[source];
					output->m_faces[face] = input->m_faces[source];
				}
				++output;
			}
		}
		GetMemoryHeap()->Free(vertices);
		GetMemoryHeap()->Free(edges);
		GetMemoryHeap()->Free(faces);
	}
	if (reference < 32) {
		ShadowOf(this)->m_geometryReferenceMask |= 1 << reference;
	}
}
