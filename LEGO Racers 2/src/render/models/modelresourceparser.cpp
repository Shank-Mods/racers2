#include "render/models/modelresourceparser.h"

#include "io/files/winfile.h"
#include "math/matrix3.h"
#include "memory/memoryheap.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/buffers/renderervertexdata.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/draw/rendererdrawpacketview.h"
#include "render/models/modelbounds.h"
#include "render/models/modelresource.h"
#include "render/models/modelskin.h"
#include "render/pipeline/rendererstageplan.h"

#include <math.h>
#include <new>
#include <string.h>
#if LR2_SWAP_ON_LOAD
#include "io/files/assetbyteorder.h"
#endif

namespace
{
const LegoU32 kModelVersion1 = 0x314c444d;          // MDL1
const LegoU32 kModelVersion2 = 0x324c444d;          // MDL2
const LegoU32 kLegacyModelVersion = 0x314c444c;     // LDL1
const LegoU32 kGeometryVersion0 = 0x304f4547;       // GEO0
const LegoU32 kGeometryVersion1 = 0x314f4547;       // GEO1
const LegoU32 kGeometryPacketVersion0 = 0x30473250; // P2G0

struct ModelBitmapRecord {
	LegoChar m_path[0x100];
	LegoU32 m_resourceKind;
	LegoU32 m_sourceIndex;
};
DECOMP_SIZE_ASSERT(ModelBitmapRecord, 0x108);

LR2_FORCEINLINE LegoS32 GetLegacyModelIndexCount(LegoS32 p_type, LegoS32 p_primitiveCount)
{
	switch (p_type) {
	case 0:
		return p_primitiveCount * 3;
	case 1:
	case 2:
		return p_primitiveCount + 2;
	case 3:
		return p_primitiveCount * 2;
	case 4:
		return p_primitiveCount + 1;
	case 5:
		return p_primitiveCount;
	default:
		return p_primitiveCount;
	}
}

LR2_FORCEINLINE LegoS32 GetModelPrimitiveCount(LegoS32 p_type, LegoS32 p_indexCount)
{
	switch (p_type) {
	case 0:
		return p_indexCount / 3;
	case 1:
	case 2:
		return p_indexCount - 2;
	case 3:
		return p_indexCount / 2;
	case 4:
		return p_indexCount - 1;
	case 5:
	default:
		return p_indexCount;
	}
}

// The bounding box saved in the model file (MDL1 and later): its two
// corners and the offset of the box, turned by a yaw angle.
struct ModelFileBox {
	Vector3 m_minimum; // 0x00
	Vector3 m_maximum; // 0x0c
	Vector3 m_origin;  // 0x18
};
DECOMP_SIZE_ASSERT(ModelFileBox, 0x24);

// The eight corners of the turned box, its centre and radius.
LR2_FORCEINLINE void SetModelBoundsFromFile(ModelBounds* p_bounds, const ModelFileBox* p_box, LegoFloat p_yaw)
{
	Matrix3 rotation;
	LegoFloat angles[3] = {0.0f, p_yaw, 0.0f};
	rotation.FUN_004a4f60(angles);
	const Vector3& minimum = p_box->m_minimum;
	const Vector3& maximum = p_box->m_maximum;
	Vector3 corner;
	p_bounds->m_corners[0] = *corner.Set(minimum.m_x, maximum.m_y, minimum.m_z);
	p_bounds->m_corners[1] = *corner.SetValues(minimum.m_x, minimum.m_y, minimum.m_z);
	p_bounds->m_corners[2] = *corner.SetValues(maximum.m_x, maximum.m_y, minimum.m_z);
	p_bounds->m_corners[3] = *corner.SetValues(maximum.m_x, minimum.m_y, minimum.m_z);
	p_bounds->m_corners[4] = *corner.SetValues(minimum.m_x, maximum.m_y, maximum.m_z);
	p_bounds->m_corners[5] = *corner.SetValues(minimum.m_x, minimum.m_y, maximum.m_z);
	p_bounds->m_corners[6] = *corner.SetValues(maximum.m_x, maximum.m_y, maximum.m_z);
	p_bounds->m_corners[7] = *corner.SetValues(maximum.m_x, minimum.m_y, maximum.m_z);
	for (LegoS32 index = 0; index < 8; ++index) {
		p_bounds->m_corners[index].FUN_004a4e00(&rotation);
		p_bounds->m_corners[index].Add(&p_box->m_origin);
	}
	Vector3* center = &p_bounds->m_center;
	*center = p_bounds->m_corners[6];
	center->Subtract(&p_bounds->m_corners[1]);
	center->Scale(0.5f);
	p_bounds->m_radius = center->Dot(center) > 0.0f ? (LegoFloat) sqrt(center->Dot(center)) : 0.0f;
	center->Add(&p_bounds->m_corners[1]);
	p_bounds->ClassifyXZAspectRatio();
}

// The vertex data of one primitive as the model file stores it (its
// header, then the vertices). It frees the vertices when it goes out of
// scope if it still owns them; the loader clears the flag and frees them
// itself.
struct ModelVertexData : RendererVertexDataView {
	LegoU16& OwnsData() { return *(LegoU16*) m_unk0x1c; } // 0x1c
	ModelVertexData()
	{
		m_vertexCount = 0;
		m_data = NULL;
	}
	~ModelVertexData()
	{
		if (OwnsData() != 0 && m_data != NULL) {
			MemoryHeap* heap = GetMemoryHeap();
			heap->Free(m_data);
		}
	}
};

// The renderer's dispatch table, read again at every call as retail does.
LR2_FORCEINLINE RendererMainDispatch* RendererSlots()
{
	return (RendererMainDispatch*) g_displayRenderer->m_vtable;
}

} // namespace

// PS2 cModel::ReadModel.
// STUB: LEGORACERS2 0x004a8140
void __fastcall ModelReadModel(
	ModelResource* p_model,
	void* p_unusedEdx,
	const LegoChar* p_path,
	WinFile* p_file,
	LegoU32 p_uncached,
	LegoU32 p_flags
)
{
	ModelResource* model = p_model;
	(void) p_unusedEdx;
	LegoU32 legacyHeader = 0;
	LegoU32 geometrySignature = 0;
	LegoU32 geometryBytes = 0;
	LegoS32 bitmapCount = 0;
	LegoS32 materialCount = 0;
	LegoS32 index;
	LegoS32 slotIndex;
	LegoS32 groupIndex;
	LegoS32 primitiveIndex;
	LegoS32 search;
	LegoBool32 usePacketVertexData = FALSE;
	(void) p_path;
	(void) p_flags;

	p_file->Read(&model->m_signature, 4, 1);
#if LR2_SWAP_ON_LOAD
	// Each field is swapped as it is read (the version is compared as a
	// number); the records below with assetbyteorder.h.
	SwapInPlace32(&model->m_signature);
#endif
	if (model->m_signature > kLegacyModelVersion) {
		p_file->Read(&legacyHeader, 4, 1);
	}
	p_file->Read(&model->m_origin, 0x0c, 1);
	p_file->Read(&model->m_unk0x08, 4, 1);
#if LR2_SWAP_ON_LOAD
	SwapArray32(&model->m_origin, 3);
	SwapInPlace32(&model->m_unk0x08);
#endif
	if (model->m_signature < kModelVersion1) {
		model->m_unk0x24 = 0;
	}
	else {
		LegoU32 boundsPresent;
		ModelFileBox box;
		LegoFloat boundsYaw;
		p_file->Read(&model->m_unk0x24, 4, 1);
		p_file->Read(&boundsPresent, 4, 1);
#if LR2_SWAP_ON_LOAD
		SwapInPlace32(&model->m_unk0x24);
		SwapInPlace32(&boundsPresent);
#endif
		if (boundsPresent != 0) {
			model->m_bounds = (ModelBounds*) AllocateHeapMemory(sizeof(ModelBounds));
			if (model->m_bounds != NULL) {
				model->m_bounds->m_isElongatedXZ = 1;
				model->m_bounds->m_radius = 0.0f;
			}
			p_file->Read(&box, sizeof(box), 1);
			p_file->Read(&boundsYaw, 4, 1);
#if LR2_SWAP_ON_LOAD
			SwapArray32(&box, sizeof(box) / 4);
			SwapInPlace32(&boundsYaw);
#endif
			SetModelBoundsFromFile(model->m_bounds, &box, boundsYaw);
		}
	}
	if (model->m_signature >= kModelVersion1) {
		// Sixteen floats (a material's colours) that are read and ignored.
		LegoFloat unusedColors[16];
		p_file->Read(unusedColors, sizeof(unusedColors), 1);
	}

	p_file->Read(&bitmapCount, 4, 1);
#if LR2_SWAP_ON_LOAD
	SwapInPlace32(&bitmapCount);
#endif
	ModelBitmapRecord* bitmaps = (ModelBitmapRecord*) GetMemoryHeap()->AllocateFromEnd(
		(LegoU32) bitmapCount * sizeof(ModelBitmapRecord),
		"Temporary model bitmaps"
	);
	LegoS32* textureIds = (LegoS32*) GetMemoryHeap()->AllocateFromEnd(
		(LegoU32) bitmapCount * sizeof(LegoS32),
		"Temporary model bitmap indices"
	);
	p_file->Read(bitmaps, (DWORD) bitmapCount * sizeof(ModelBitmapRecord), 1);
#if LR2_SWAP_ON_LOAD
	SwapModelBitmaps(bitmaps, (LegoU32) bitmapCount);
#endif
	for (index = 0; index < bitmapCount; ++index) {
		ModelBitmapRecord* bitmap = &bitmaps[index];
		if (DecompThiscall(&RendererSlots()->m_acceptUnusedRendererPolicy, g_displayRenderer, bitmap->m_resourceKind) ==
			TRUE) {
			LegoS32 textureIndex =
				bitmap->m_sourceIndex == (LegoU32) index
					? g_displayRenderer->CreateTextureResource(bitmap->m_path, bitmap->m_resourceKind, -1, 1, 1)
					: g_displayRenderer->CreateTextureResource(
						  bitmap->m_path,
						  bitmap->m_resourceKind,
						  textureIds[bitmap->m_sourceIndex],
						  1,
						  1
					  );
			textureIds[index] = textureIndex;
		}
		else {
			textureIds[index] = -1;
		}
	}

	p_file->Read(&materialCount, 4, 1);
#if LR2_SWAP_ON_LOAD
	SwapInPlace32(&materialCount);
#endif
	model->m_resources.Allocate((LegoS16) bitmapCount, (LegoS16) materialCount);
	for (index = 0; index < bitmapCount; ++index) {
		model->m_resources.SetTexture(index, (LegoS16) textureIds[index]);
	}
	GetMemoryHeap()->Free(textureIds);
	GetMemoryHeap()->Free(bitmaps);

	for (index = 0; index < materialCount; ++index) {
		// A fresh record each time: older files give only packed colours, so
		// the name and callback must start empty (retail clears them here).
		RendererAuxiliaryResourceRecord material;
		material.InitializeHeader();
		if (model->m_signature < kModelVersion2) {
			LegoU32 data[7];
			p_file->Read(data, sizeof(data), 1);
#if LR2_SWAP_ON_LOAD
			SwapModelMaterial(data, model->m_signature);
#endif
			material.InitializeMaterial(
				data[0],
				data[1],
				data[2],
				data[3],
				*(LegoFloat*) &data[4],
				*(LegoFloat*) &data[5],
				*(LegoFloat*) &data[6]
			);
		}
		else {
			p_file->Read(&material, 0x58, 1);
#if LR2_SWAP_ON_LOAD
			SwapModelMaterial(&material, model->m_signature);
#endif
		}
		model->m_resources.SetMaterial(index, (LegoS16) g_displayRenderer->AcquireAuxiliaryResource(&material, 1));
	}

	if (model->m_signature < kModelVersion1) {
		geometrySignature = kGeometryVersion0;
	}
	else {
		p_file->Read(&geometrySignature, 4, 1);
		p_file->Read(&geometryBytes, 4, 1);
#if LR2_SWAP_ON_LOAD
		SwapInPlace32(&geometrySignature);
		SwapInPlace32(&geometryBytes);
#endif
		if (geometrySignature == kGeometryPacketVersion0) {
			// This option dispatch is the renderer's existing six-argument
			// geometry policy. A rejected packet chunk is skipped verbatim.
			usePacketVertexData = DecompThiscall(
									  &RendererSlots()->m_supportsUnknownDrawFeature,
									  g_displayRenderer,
									  (LegoU32) p_file,
									  (LegoU32) model,
									  geometrySignature,
									  geometryBytes,
									  p_uncached,
									  p_flags
								  ) != FALSE;
			if (usePacketVertexData == FALSE) {
				p_file->SeekManagedCurrent((LONG) geometryBytes);
			}
			p_file->Read(&geometrySignature, 4, 1);
			p_file->Read(&geometryBytes, 4, 1);
#if LR2_SWAP_ON_LOAD
			SwapInPlace32(&geometrySignature);
			SwapInPlace32(&geometryBytes);
#endif
		}
		if (geometrySignature != kGeometryVersion0 && geometrySignature != kGeometryVersion1) {
			goto selectSpecialGroup;
		}
	}

	p_file->Read(&model->m_groupCount, 4, 1);
#if LR2_SWAP_ON_LOAD
	SwapInPlace32(&model->m_groupCount);
#endif
	model->m_groups = (ModelTextureGroup*) AllocateHeapMemory(model->m_groupCount * sizeof(ModelTextureGroup));
	if (model->m_groups != NULL) {
		for (groupIndex = 0; groupIndex < model->m_groupCount; ++groupIndex) {
			new (&model->m_groups[groupIndex]) ModelTextureGroup();
		}
	}
	for (groupIndex = 0; groupIndex < model->m_groupCount; ++groupIndex) {
		model->m_groups[groupIndex].m_type = groupIndex + 1;
	}
	for (groupIndex = 0; groupIndex < model->m_groupCount; ++groupIndex) {
		ModelTextureGroup* group = &model->m_groups[groupIndex];
		LegoS32 groupVertexCount = 0;
		if (geometrySignature == kGeometryVersion1) {
			p_file->Read(group, sizeof(ModelTextureGroup), 1);
#if LR2_SWAP_ON_LOAD
			SwapModelGroup(group);
#endif
			groupVertexCount = group->m_primitiveCount;
			if (group->m_primitiveVectors != NULL) {
				group->m_primitiveVectors = (Vector3*) AllocateHeapMemory(groupVertexCount * sizeof(Vector3));
				p_file->Read(group->m_primitiveVectors, groupVertexCount * sizeof(Vector3), 1);
#if LR2_SWAP_ON_LOAD
				SwapArray32(group->m_primitiveVectors, groupVertexCount * 3);
#endif
			}
		}
		else {
			p_file->Read(&groupVertexCount, 4, 1);
#if LR2_SWAP_ON_LOAD
			SwapInPlace32(&groupVertexCount);
#endif
			group->m_primitiveCount = groupVertexCount;
		}
		ModelPrimitiveTextureRecord* allocation = (ModelPrimitiveTextureRecord*) AllocateHeapMemory(
			groupVertexCount * sizeof(ModelPrimitiveTextureRecord) + sizeof(LegoU32)
		);
		if (allocation != NULL) {
			*((LegoU32*) allocation) = groupVertexCount;
			group->m_primitives = (ModelPrimitiveTextureRecord*) ((LegoU32*) allocation + 1);
			for (primitiveIndex = 0; primitiveIndex < groupVertexCount; ++primitiveIndex) {
				new (&group->m_primitives[primitiveIndex]) ModelPrimitiveTextureRecord();
			}
		}
		else {
			group->m_primitives = NULL;
		}

		for (primitiveIndex = 0; primitiveIndex < groupVertexCount; ++primitiveIndex) {
			ModelPrimitiveTextureRecord* primitive = &group->m_primitives[primitiveIndex];
			p_file->Read(primitive, sizeof(ModelPrimitiveTextureRecord), 1);
#if LR2_SWAP_ON_LOAD
			SwapModelPrimitive(primitive);
#endif
			primitive->m_heapData = NULL;
			primitive->m_vertexBuffer = NULL;
			primitive->m_indexBuffer = NULL;

			LegoU32 vertexBufferMode = p_uncached;
			for (slotIndex = 0; slotIndex < primitive->m_slotCount; ++slotIndex) {
				ModelPrimitiveTextureSlot* slot = &primitive->m_slots[slotIndex];
				if (DecompThiscall(
						&RendererSlots()->m_isTextureResourceKindSpecial,
						g_displayRenderer,
						slot->m_unk0x00
					) == TRUE) {
					vertexBufferMode = 1;
				}
				if (slot->m_texture != -1) {
					slot->m_texture = (LegoS16) model->m_resources.GetTexture(slot->m_texture);
				}
			}
			primitive->m_material = (LegoS16) model->m_resources.GetMaterial(primitive->m_material);
			LegoU8 maximumCoordinateSet = 0;
			for (slotIndex = 0; slotIndex < primitive->m_slotCount; ++slotIndex) {
				ModelPrimitiveTextureSlot* slot = &primitive->m_slots[slotIndex];
				if (DecompThiscall(
						&RendererSlots()->m_isTextureResourceKindAccepted,
						g_displayRenderer,
						slot->m_unk0x00
					) == FALSE) {
					slot->m_coordinateSet = 0x0f;
				}
				else if ((slot->m_coordinateSet & 0x0f) != 0x0f &&
						 maximumCoordinateSet < (slot->m_coordinateSet & 0x0f)) {
					maximumCoordinateSet = slot->m_coordinateSet & 0x0f;
				}
			}
			primitive->m_coordinateSetCount = maximumCoordinateSet + 1;
			for (slotIndex = 0; slotIndex < primitive->m_slotCount; ++slotIndex) {
				ModelPrimitiveTextureSlot* slot = &primitive->m_slots[slotIndex];
				LegoU8 coordinateSet = 0;
				if (DecompThiscall(
						&RendererSlots()->m_isTextureResourceKindAccepted,
						g_displayRenderer,
						slot->m_unk0x00
					) == TRUE) {
					coordinateSet = slot->m_coordinateSet & 0x0f;
					if (coordinateSet == 0x0f) {
						for (coordinateSet = 0; coordinateSet < 4; ++coordinateSet) {
							LegoBool32 found = FALSE;
							for (search = 0; search < primitive->m_slotCount; ++search) {
								if ((primitive->m_slots[search].m_coordinateSet & 0x0f) == coordinateSet) {
									found = TRUE;
									break;
								}
							}
							if (found == FALSE) {
								break;
							}
						}
						if (primitive->m_coordinateSetCount <= coordinateSet) {
							primitive->m_coordinateSetCount = (LegoU8) (coordinateSet + 1);
						}
					}
				}
				slot->m_coordinateSet = coordinateSet;
			}

			ModelVertexData vertexData;
			p_file->Read(&vertexData, sizeof(RendererVertexDataView), 1);
#if LR2_SWAP_ON_LOAD
			SwapModelVertexDescription(&vertexData);
#endif
			if (usePacketVertexData == TRUE) {
				p_file->SeekManagedCurrent((LONG) (vertexData.m_vertexCount * vertexData.m_stride));
				primitive->m_vertexBuffer = NULL;
				vertexData.m_data = NULL;
				vertexData.OwnsData() = 0;
			}
			else {
				LegoU8* data = (LegoU8*) GetMemoryHeap()->AllocateFromEnd(
					vertexData.m_vertexCount * vertexData.m_stride,
					"Temporary vertex buffer"
				);
				vertexData.OwnsData() = 0;
				vertexData.m_data = data;
				p_file->Read(data, vertexData.m_vertexCount * vertexData.m_stride, 1);
#if LR2_SWAP_ON_LOAD
				SwapModelVertices(data, vertexData.m_vertexCount * vertexData.m_stride);
#endif
				LegoU32 vertexAttributes =
					vertexData.m_attributes |
					DecompThiscall(&RendererSlots()->m_getDotProductStageFlag, g_displayRenderer, primitive->m_unk0x14);
				primitive->m_vertexBuffer = DecompThiscall(
					&RendererSlots()->m_createVertexBuffer,
					g_displayRenderer,
					vertexAttributes,
					vertexData.m_vertexCount,
					primitive->m_coordinateSetCount,
					vertexBufferMode
				);
				RendererVertexBuffer* vertices = primitive->m_vertexBuffer;
				DecompThiscallVoid(
					&((const RendererVertexBufferDispatch*) vertices->m_vtable)->m_copyFromVertexData,
					vertices,
					&vertexData,
					0
				);
				GetMemoryHeap()->Free(vertexData.m_data);
			}

			LegoS32 indexType = 0;
			LegoS32 indexCount;
			if (model->m_signature < kModelVersion1) {
				p_file->Read(&indexType, 4, 1);
#if LR2_SWAP_ON_LOAD
				SwapInPlace32(&indexType);
#endif
				indexCount = GetLegacyModelIndexCount(indexType, primitive->m_primitiveCount);
			}
			else {
				LegoS32 indexInfo[3];
				p_file->Read(indexInfo, sizeof(indexInfo), 1);
#if LR2_SWAP_ON_LOAD
				SwapArray32(indexInfo, 3);
#endif
				indexType = indexInfo[1];
				indexCount = indexInfo[2];
				primitive->m_primitiveCount = (LegoU16) GetModelPrimitiveCount(indexType, indexCount);
			}
			if (usePacketVertexData == TRUE) {
				LegoU32 specialData = DecompThiscall(
					&RendererSlots()->m_rejectUnknownDrawRequestAgain,
					g_displayRenderer,
					(LegoU32) model->m_unk0x1c,
					(LegoU32) groupIndex,
					(LegoU32) primitiveIndex
				);
				p_file->SeekManagedCurrent(indexCount * 2);
				primitive->m_indexBuffer =
					DecompThiscall(&RendererSlots()->m_createIndexBuffer, g_displayRenderer, 6, 0);
				primitive->m_indexBuffer->m_data = (LegoU8*) specialData;
			}
			else {
				primitive->m_indexBuffer =
					DecompThiscall(&RendererSlots()->m_createIndexBuffer, g_displayRenderer, indexType, indexCount);
				RendererIndexBuffer* indices = primitive->m_indexBuffer;
				const RendererIndexBufferDispatch* indexDispatch =
					(const RendererIndexBufferDispatch*) indices->m_vtable;
				if (DecompThiscall(&indexDispatch->m_lock, indices, 0, indexCount, 1) == TRUE) {
					indices->ReadIndices(p_file, indexCount);
					DecompThiscallVoid(
						&((const RendererIndexBufferDispatch*) indices->m_vtable)->m_unlock,
						indices,
						1,
						1
					);
				}
			}
			DecompThiscallVoid(
				&RendererSlots()->m_prepareDrawPlan,
				g_displayRenderer,
				(RendererStagePlanRequest*) primitive
			);
			if ((primitive->m_unk0x14 & 8) != 0) {
				model->m_hasSpecialPrimitives = 1;
			}
		}
	}
selectSpecialGroup:
	model->m_specialGroup = NULL;
	for (index = 0; index < model->m_groupCount; ++index) {
		if (model->m_groups[index].m_type == 3) {
			model->m_specialGroup = &model->m_groups[index];
			break;
		}
	}
}
