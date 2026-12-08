#ifndef LR2_QUADPACKETFLAGS_H
#define LR2_QUADPACKETFLAGS_H

#include "decomp.h"
#include "types.h"

// The flags word at +0x08 of a quad/triangle draw packet
// (DisplayRenderer::DrawQuadPacket tests 0x80: the packet selects its own
// texture stages). Its constructor clears the low half. Retail builds it as a
// member object of its own: the clear is scheduled after the packet kind's
// store and the array constructor's first argument push, which is what a
// member constructor gives and a plain field store does not (round 7).
struct QuadPacketFlags {
	QuadPacketFlags() : m_bits(0) {}

	LegoU16 m_bits;    // 0x00
	LegoU16 m_unk0x02; // 0x02
};
DECOMP_SIZE_ASSERT(QuadPacketFlags, 0x04);

#endif // LR2_QUADPACKETFLAGS_H
