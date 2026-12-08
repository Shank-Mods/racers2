#ifndef LR2_BITMAPIMAGE_H
#define LR2_BITMAPIMAGE_H

#include "decomp.h"
#include "types.h"

#include <stddef.h>

// One pixel's four bytes as stored (blue, green, red, alpha in a TGA).
// Returned through a hidden pointer, so not a plain struct.
struct BitmapPixel {
	BitmapPixel() {}

	LegoU8 m_channels[4];
};

class BitmapImage {
public:
	LegoBool32 WriteBitmapTgaFile(const LegoChar* p_path);
	BitmapImage();
	LegoBool32 LoadFile(const LegoChar* p_path, LegoU32 p_ignored);
	void ReleaseStorage();
	void Destroy(); // 0x004f5a00: a jump to ReleaseStorage, probably the destructor
	LegoU32 GetPixel(LegoS32 p_x, LegoS32 p_y);
	BitmapPixel GetPixelColor(LegoS32 p_x, LegoS32 p_y);

	void* m_palette;       // 0x00
	LegoU8* m_pixels;      // 0x04
	LegoS16 m_width;       // 0x08
	LegoS16 m_height;      // 0x0a
	LegoU8 m_bitsPerPixel; // 0x0c
	LegoU8 m_mipLevels;    // 0x0d
#if LR2_BIG_ENDIAN
	// The code also reads and writes these flags as a u16 mask (palette
	// entries & 0x1ff, compression bits 9 and 10, alpha bit 11). Big-endian
	// GCC allocates bitfields from the most significant bit, so the fields are
	// listed in reverse to keep the same bits.
	LegoU16 m_unk0x0fBits3To7 : 5;
	LegoU16 m_unk0x0fBit2 : 1;
	LegoU16 m_unk0x0fBit1 : 1;
	LegoU16 m_paletteEntries : 9; // 0x0e, bits 0-8
#else
	LegoU16 m_paletteEntries : 9; // 0x0e, bits 0-8
	LegoU16 m_unk0x0fBit1 : 1;
	LegoU16 m_unk0x0fBit2 : 1;
	LegoU16 m_unk0x0fBits3To7 : 5;
#endif
	LegoS32 m_unk0x10; // 0x10

	// Partial image model; the constructor leaves the upper five flag bits untouched.
};

DECOMP_SIZE_ASSERT(BitmapImage, 0x14);
DECOMP_STATIC_ASSERT(offsetof(BitmapImage, m_palette) == 0x00);
DECOMP_STATIC_ASSERT(offsetof(BitmapImage, m_pixels) == 0x04);
DECOMP_STATIC_ASSERT(offsetof(BitmapImage, m_width) == 0x08);
DECOMP_STATIC_ASSERT(offsetof(BitmapImage, m_height) == 0x0a);
DECOMP_STATIC_ASSERT(offsetof(BitmapImage, m_bitsPerPixel) == 0x0c);
DECOMP_STATIC_ASSERT(offsetof(BitmapImage, m_mipLevels) == 0x0d);
DECOMP_STATIC_ASSERT(offsetof(BitmapImage, m_unk0x10) == 0x10);

#endif // LR2_BITMAPIMAGE_H
