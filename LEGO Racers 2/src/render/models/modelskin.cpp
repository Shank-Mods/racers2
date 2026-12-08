#include "render/models/modelskin.h"

#include "io/files/winfile.h"
#include "memory/memoryheap.h"
#if LR2_SWAP_ON_LOAD
#include "io/files/assetbyteorder.h"
#endif

// STUB: LEGORACERS2 0x004e7f10
ModelSkin::ModelSkin(ModelResource* p_model, WinFile* p_file)
{
	m_unk0x00 = 0;
	m_model = p_model;
	m_unk0x08 = 1;
	p_file->Read(&m_unk0x0c, 4, 1);
	LegoU32 bytes;
	p_file->Read(&bytes, 4, 1);
#if LR2_SWAP_ON_LOAD
	SwapInPlace32(&m_unk0x0c); // the blend vertex count
	SwapInPlace32(&bytes);
#endif
	MemoryHeap* heap = GetMemoryHeap();
	m_blendVertices = heap->Allocate(bytes, "blend vertices");
	p_file->Read(m_blendVertices, bytes, 1);
	p_file->Read(&m_groupCount, 4, 1);
#if LR2_SWAP_ON_LOAD
	SwapModelBlendVertices(m_blendVertices, bytes / g_modelBlendVertexSize);
	SwapInPlace32(&m_groupCount);
#endif
	m_groups = (ModelSkinGroup*) AllocateHeapMemory(m_groupCount * sizeof(ModelSkinGroup));
	for (LegoS32 index = 0; index < m_groupCount; ++index) {
		ModelSkinGroup* group = &m_groups[index];
		p_file->Read(&group->m_vertexCount, 4, 1);
		p_file->Read(&bytes, 4, 1);
#if LR2_SWAP_ON_LOAD
		SwapInPlace32(&group->m_vertexCount);
		SwapInPlace32(&bytes);
#endif
		MemoryHeap* heap = GetMemoryHeap();
		group->m_lookupData = heap->Allocate(bytes, "BlendVertex lookup array");
		p_file->Read(group->m_lookupData, bytes, 1);
#if LR2_SWAP_ON_LOAD
		SwapArray16(group->m_lookupData, bytes / 2); // u16 blend vertex index per vertex
#endif
		heap = GetMemoryHeap();
		group->m_positions = (Vector3*) heap->Allocate(group->m_vertexCount * sizeof(Vector3), "Vector positions");
	}
}

// STUB: LEGORACERS2 0x004e8030
void ModelSkin::ReleaseStorage()
{
	for (LegoS32 index = m_groupCount - 1; index >= 0; --index) {
		GetMemoryHeap()->Free(m_groups[index].m_positions);
		GetMemoryHeap()->Free(m_groups[index].m_lookupData);
	}
	FreeHeapMemory(m_groups);
	GetMemoryHeap()->Free(m_blendVertices);
}
