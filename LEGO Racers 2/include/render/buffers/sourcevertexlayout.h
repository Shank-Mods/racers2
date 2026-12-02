#ifndef LR2_SOURCEVERTEXLAYOUT_H
#define LR2_SOURCEVERTEXLAYOUT_H

#include "decomp.h"
#include "types.h"

// Layout of one vertex in a "cSourceVertexBuffer" built at run time by the
// development tools (AI quad and spline editor models, occlusion generation).
// The flags select the parts: 0x01 position (3 floats), 0x02 normal
// (3 floats), 0x04 or 0x10 a 32-bit colour, 0x08 texture coordinates
// (2 floats per set). Each part starts on the given alignment; with an
// alignment of 16 the colour goes into the 4 padding bytes after the normal.
struct SourceVertexLayout {
	void Initialize(LegoU32 p_flags, LegoU16 p_unk0x1a, LegoS32 p_texCoordCount, LegoU32 p_alignment);

	LegoU32 m_positionOffset; // 0x00
	LegoU32 m_normalOffset;   // 0x04
	LegoU32 m_colorOffset;    // 0x08
	LegoU32 m_texCoordOffset; // 0x0c
	LegoU32 m_stride;         // 0x10
	LegoS32 m_texCoordCount;  // 0x14
	LegoU16 m_flags;          // 0x18
	LegoU16 m_unk0x1a;        // 0x1a
};

DECOMP_SIZE_ASSERT(SourceVertexLayout, 0x1c);

#endif // LR2_SOURCEVERTEXLAYOUT_H
