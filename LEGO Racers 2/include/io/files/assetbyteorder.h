#ifndef LR2_ASSETBYTEORDER_H
#define LR2_ASSETBYTEORDER_H

// Byte-order conversion of the game's asset formats (skeletons, animations,
// terrain, textures, models, worlds), for big-endian targets
// (docs/data-formats.md, docs/platform-layer.md stage 8). The small record
// formats (archive index, saves, configuration, strings) are in
// filebyteorder.h.
//
// Each function converts data the loader has just read, in place, from the
// file's little-endian order into the host's order. Counts and offsets are
// read little-endian before anything is converted, so every function works
// from file order only (converting twice is not a round trip). The loaders
// call them only under `#if LR2_SWAP_ON_LOAD`. Like filebyteorder.h this
// header depends on util/ only, so tests/endian/endianswaptest.cpp compiles
// it on its own. Every function checks its counts against the data size and
// stops at the first record that would not fit.

#include "byteorder.h"
#include "types.h"

// ---------------------------------------------------------------------------
// Skeletons (.BSB). FoyerTemplateInstance::Initialize and
// FoyerAnimationController::LoadTracks read the whole file:
//   00 char[8] "SKELBIN", 08 u32 version, 0c u32 file size, 10 s32 bone
//   count, 14 u32 bone offset, 18 s32 track count, 1c u32 track offset,
//   20 s32 attachment bone; then (from 0x30 in retail, 0x24..0x2f are
//   uninitialised exporter bytes) bones of 0x20: s16 index, s16 parent,
//   f32[4] orientation, f32[3] position; tracks of 0x20 are names (bytes).

static const LegoU32 g_skeletonHeaderSize = 0x24;
static const LegoU32 g_skeletonBoneSize = 0x20;

inline void SwapSkeletonFile(void* p_data, LegoU32 p_size)
{
	static const ByteOrderRun boneRuns[] = {{0x00, 2, 2}, {0x04, 7, 4}};
	LegoU8* data = (LegoU8*) p_data;
	if (p_size < g_skeletonHeaderSize) {
		return;
	}
	LegoU32 boneCount = ReadLittleEndian32(data + 0x10);
	LegoU32 boneOffset = ReadLittleEndian32(data + 0x14);
	SwapArray32(data + 0x08, (g_skeletonHeaderSize - 0x08) / 4);
	if (boneOffset > p_size || boneCount > (p_size - boneOffset) / g_skeletonBoneSize) {
		return;
	}
	SwapRecords(data + boneOffset, boneCount, g_skeletonBoneSize, boneRuns, LR2_BYTE_ORDER_RUN_COUNT(boneRuns));
}

// ---------------------------------------------------------------------------
// Animations (.BSA). FoyerAnimationMasterCache::Retain reads a 0x20 header
// and the body separately:
//   00 char[8] "ANIMBIN", 08 u32 version, 0c u32 file size, 10 s16 frame
//   count, 12 s16 flags, 14 f32 frames per second, 18 u32 quaternions per
//   frame, 1c f32 (unknown).
// The body is frames of f32[3] position, f32[3] velocity and a f32[4]
// quaternion per bone: 4-byte words throughout.

static const LegoU32 g_animationHeaderSize = 0x20;

inline void SwapAnimationHeader(void* p_header)
{
	LegoU8* header = (LegoU8*) p_header;
	SwapArray32(header + 0x08, 2);
	SwapArray16(header + 0x10, 2);
	SwapArray32(header + 0x14, 3);
}

inline void SwapAnimationBody(void* p_body, LegoU32 p_size)
{
	SwapArray32(p_body, p_size / 4);
}

// ---------------------------------------------------------------------------
// Occlusion Data (TerrainOcclusion::Load / Save): u32 version 3, s32 width,
// s32 depth (read one by one; the loader swaps each value), the visibility
// bytes (2 bits per cell, read as bytes: nothing to convert), then per level
// (width >> L) * (depth >> L) nodes of 0x20 bytes, all 4-byte fields:
// f32[3] centre, f32 radius, f32[3] half extent, u32 state.

static const LegoU32 g_occlusionNodeSize = 0x20;

inline void SwapOcclusionNodes(void* p_nodes, LegoU32 p_count)
{
	SwapArray32(p_nodes, p_count * (g_occlusionNodeSize / 4));
}

// ---------------------------------------------------------------------------
// Textures (.MIP, .tga; BitmapImage::LoadTga, WriteBitmapTgaFile). The 18-byte
// TGA header is assembled from bytes by the loader (already portable). A .MIP
// has a 20-byte image ID of five u32: "AIF1" (0x31464941), mip levels,
// recommend compression, allow compression, alpha channel. Then the palette
// (8-bit images only: BGR or BGRA bytes) and the pixels of every mip level:
// bytes for 8, 24 and 32 bits per pixel, u16 ARGB1555 for 16 (none in the
// retail archive).

static const LegoU32 g_tgaHeaderSize = 18;
static const LegoU32 g_tgaMipIdSize = 20;
static const LegoU32 g_tgaMipIdMagic = 0x31464941; // "AIF1"

inline void SwapTgaImageId(void* p_id, LegoU32 p_length)
{
	if (p_length == g_tgaMipIdSize) {
		SwapArray32(p_id, g_tgaMipIdSize / 4);
	}
}

inline void SwapTgaPixels(void* p_pixels, LegoU32 p_bytes, LegoU32 p_bitsPerPixel)
{
	if (p_bitsPerPixel == 16) {
		SwapArray16(p_pixels, p_bytes / 2);
	}
}

// A whole file, the way LoadTga walks it (for tests and tools).
inline void SwapTgaFile(void* p_data, LegoU32 p_size)
{
	LegoU8* data = (LegoU8*) p_data;
	if (p_size < g_tgaHeaderSize) {
		return;
	}
	LegoU32 offset = g_tgaHeaderSize + data[0];
	if (offset > p_size) {
		return;
	}
	SwapTgaImageId(data + g_tgaHeaderSize, data[0]);
	if (data[16] == 8) {
		offset += (LegoU32) (data[5] | ((data[6] & 1) << 8)) * (data[7] >> 3);
	}
	if (offset < p_size) {
		SwapTgaPixels(data + offset, p_size - offset, data[16]);
	}
}

#endif // LR2_ASSETBYTEORDER_H
