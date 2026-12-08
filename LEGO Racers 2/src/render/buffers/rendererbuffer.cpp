#include "memory/memoryblock.h"
#include "render/buffers/rendererbuffer.h"

#include "memory/memoryheap.h"

#include <string.h>

// STUB: LEGORACERS2 0x004bd5f0
void RendererLookupTableState::Initialize(
	LegoU32 p_bucketCount,
	LegoU32 p_entryCapacity,
	LegoU32 p_bucketShift,
	LegoU32 p_unk0x10
)
{
	LegoU32 entryStorageBytes;
	LegoU32 bucketArrayBytes = (p_bucketCount << 2) + 4;
	m_entryCapacity = p_entryCapacity;
	m_bucketCount = p_bucketCount;
	entryStorageBytes = p_entryCapacity;
	m_bucketShift = p_bucketShift;
	m_unk0x10 = p_unk0x10;
	entryStorageBytes <<= 4;
	m_entryStorage = (Entry*) AllocateHeapMemory(entryStorageBytes);
	MemoryHeap* heap = GetMemoryHeap();
	m_bucketTails = (Entry**) heap->Allocate(bucketArrayBytes, "Render group cache order table");
	heap = GetMemoryHeap();
	m_bucketHeads = (Entry**) heap->Allocate(bucketArrayBytes, "Render group cache lookup table");

	FillMemoryBlock(m_bucketTails, 0, bucketArrayBytes);
	FillMemoryBlock(m_bucketHeads, 0, bucketArrayBytes);

	m_itemCount = 1;
	Clear();
}

// FUNCTION: LEGORACERS2 0x004bd6d0
void RendererLookupTableState::ReleaseStorage()
{
	MemoryHeap* heap = GetMemoryHeap();
	heap->Free(m_bucketHeads);
	heap = GetMemoryHeap();
	heap->Free(m_bucketTails);
	FreeHeapMemory(m_entryStorage);
}

// STUB: LEGORACERS2 0x004bd710
void RendererLookupTableState::Clear()
{
	if (m_itemCount > 0) {
		FillMemoryBlock(m_bucketHeads, 0, m_bucketCount * sizeof(LegoU32));
		m_itemCount = 0;
		m_bucketTailCount = 0;
		*m_bucketTails = 0;
	}
}

// STUB: LEGORACERS2 0x004bd770
void RendererLookupTableState::Insert(LegoU32 p_key, LegoU32 p_unk0x0c, LegoU32 p_unk0x08, LegoS32 p_hashKey)
{
	Entry* entry = &m_entryStorage[m_itemCount];
	++m_itemCount;

	LegoS32 bucketIndex = p_hashKey >> m_bucketShift;
	entry->m_key = p_key;
	entry->m_next = m_bucketHeads[bucketIndex];
	entry->m_unk0x08 = p_unk0x08;
	entry->m_unk0x0c = p_unk0x0c;
	m_bucketHeads[bucketIndex] = entry;
}
