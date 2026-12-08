#ifndef LR2_SOURCEVERTEXBUFFER_H
#define LR2_SOURCEVERTEXBUFFER_H

#include "decomp.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "render/buffers/rendererbufferobjects.h"
#include "render/buffers/sourcevertexlayout.h"
#include "types.h"

// A "cSourceVertexBuffer" (0x28 bytes): a vertex layout plus heap storage for
// m_unk0x1a vertices and a write cursor. Retail inlines its setup, release
// and cursor helpers at each use (occlusion generation, editor models) and
// emits no exception frame for them, so they are plain inline members here
// rather than a constructor and destructor (a placement new of a class with
// a destructor makes VC6 add one).
struct SourceVertexBuffer : public SourceVertexLayout {
	// The inlined constructor: lays out the vertex and allocates the storage.
	SourceVertexBuffer* Create(LegoU32 p_flags, LegoU16 p_capacity, LegoS32 p_texCoordCount, LegoU32 p_alignment)
	{
		Initialize(p_flags, p_capacity, p_texCoordCount, p_alignment);
		m_data = (LegoU8*) GetMemoryHeap()->Allocate(m_unk0x1a * m_stride, "cSourceVertexBuffer");
		m_ownsData = 1;
		return this;
	}

	// The inlined destructor and delete.
	void Destroy()
	{
		if (m_ownsData != 0 && m_data != NULL) {
			GetMemoryHeap()->Free(m_data);
		}
		FreeHeapMemory(this);
	}

	void Rewind() { m_cursor = m_data; }

	// Writes the next vertex's position and moves the cursor on.
	void AddPosition(const Vector3* p_position)
	{
		*(Vector3*) (m_cursor + m_positionOffset) = *p_position;
		m_cursor += m_stride;
	}

	// Writes a position at the cursor without moving it (retail's last
	// corner in Terrain::AddTileVertexPositions).
	void WritePosition(const Vector3* p_position) { *(Vector3*) (m_cursor + m_positionOffset) = *p_position; }

	const Vector3* GetPosition(LegoS32 p_index) const
	{
		return (const Vector3*) (p_index * m_stride + m_data + m_positionOffset);
	}

	// Direct access to one vertex's parts (the editor models fill a stack
	// buffer this way).
	Vector3* Position(LegoS32 p_vertex) { return (Vector3*) (m_data + p_vertex * m_stride + m_positionOffset); }
	Vector3* Normal(LegoS32 p_vertex) { return (Vector3*) (m_data + p_vertex * m_stride + m_normalOffset); }
	RendererTextureCoordinate* TexCoord(LegoS32 p_vertex)
	{
		return (RendererTextureCoordinate*) (m_data + p_vertex * m_stride + m_texCoordOffset);
	}

	LegoU16 m_ownsData;  // 0x1c
	LegoU8 m_unk0x1e[2]; // 0x1e
	LegoU8* m_data;      // 0x20
	LegoU8* m_cursor;    // 0x24
};

DECOMP_SIZE_ASSERT(SourceVertexBuffer, 0x28);

#endif // LR2_SOURCEVERTEXBUFFER_H
