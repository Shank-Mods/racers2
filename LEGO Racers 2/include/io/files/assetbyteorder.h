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

// ---------------------------------------------------------------------------
// Terrain (TerrData.tdf; TerrainObject::ReadTerrainData / WriteTerrainData,
// CreateMip4Accels). Header of eight 4-byte fields: "TDF1", s32 layers,
// columns, rows, f32 height scale, s32 mip levels, detail levels, edge
// levels (the loader swaps each as it reads it). Then, with the tile grid
// from the world's cTerrain2 record:
// - height points of every mip level, 8 bytes each: u16 height, s8[3]
//   normal, u8 flags, u16 layer weights (4 bits per layer, layer 0 lowest);
// - edge heights (u16) of detail levels 1.. (at most 4);
// - tiles of 0x120: f32[3] centre, s16 column, s16 row, f32[8][4] corners,
//   4 vertex grids of 0x20 (u32 vertex offset, s16 columns, s16 rows, u32
//   edge offset, s16[2][4] edge offsets, u8[4] edge selection), f32[2]
//   (unknown, zero in most files), s8 bytes;
// - u32 tile order (byte offsets into the tiles);
// - the distant view, 0x20-byte vertices: f32[3] position, f32[3] normal,
//   f32 u, f32 v.
// The offsets become pointers right after the read: convert before that.

static const LegoU32 g_terrainHeaderSize = 0x20;
static const LegoU32 g_terrainVertexSize = 8;
static const LegoU32 g_terrainTileSize = 0x120;
static const LegoU32 g_terrainGridOffset = 0x90;
static const LegoU32 g_terrainGridSize = 0x20;

inline void SwapTerrainVertices(void* p_vertices, LegoU32 p_count)
{
	static const ByteOrderRun runs[] = {{0x00, 1, 2}, {0x06, 1, 2}};
	SwapRecords(p_vertices, p_count, g_terrainVertexSize, runs, LR2_BYTE_ORDER_RUN_COUNT(runs));
}

inline void SwapTerrainEdgeHeights(void* p_edges, LegoU32 p_bytes)
{
	SwapArray16(p_edges, p_bytes / 2);
}

inline void SwapTerrainTiles(void* p_tiles, LegoU32 p_count)
{
	static const ByteOrderRun runs[] = {
		{0x00, 3, 4},  {0x0c, 2, 2}, {0x10, 32, 4},               // centre, column and row, corners
		{0x90, 1, 4},  {0x94, 2, 2}, {0x98, 1, 4},  {0x9c, 8, 2}, // grid 0
		{0xb0, 1, 4},  {0xb4, 2, 2}, {0xb8, 1, 4},  {0xbc, 8, 2}, // grid 1
		{0xd0, 1, 4},  {0xd4, 2, 2}, {0xd8, 1, 4},  {0xdc, 8, 2}, // grid 2
		{0xf0, 1, 4},  {0xf4, 2, 2}, {0xf8, 1, 4},  {0xfc, 8, 2}, // grid 3
		{0x110, 2, 4},
	};
	SwapRecords(p_tiles, p_count, g_terrainTileSize, runs, LR2_BYTE_ORDER_RUN_COUNT(runs));
}

// The tile order (u32) and the distant view (f32): 4-byte words.
inline void SwapTerrainWords(void* p_words, LegoU32 p_bytes)
{
	SwapArray32(p_words, p_bytes / 4);
}

// A whole file, walked the way ReadTerrainData reads it (for tests and
// tools); the tile grid is not in the file. FALSE when the sizes do not add
// up to `p_size` (nothing past the header converted then).
inline LegoBool32 SwapTerrainFile(void* p_data, LegoU32 p_size, LegoS32 p_tileColumns, LegoS32 p_tileRows)
{
	LegoU8* data = (LegoU8*) p_data;
	if (p_size < g_terrainHeaderSize || p_tileColumns <= 0 || p_tileRows <= 0) {
		return FALSE;
	}
	LegoS32 columns = (LegoS32) ReadLittleEndian32(data + 0x08);
	LegoS32 rows = (LegoS32) ReadLittleEndian32(data + 0x0c);
	LegoS32 mipLevels = (LegoS32) ReadLittleEndian32(data + 0x14);
	LegoS32 detailLevels = (LegoS32) ReadLittleEndian32(data + 0x18);
	SwapArray32(data, g_terrainHeaderSize / 4);

	LegoU32 tiles = (LegoU32) (p_tileColumns * p_tileRows);
	LegoS32 tileWidth = columns / p_tileColumns + 1;
	LegoS32 tileHeight = rows / p_tileRows + 1;
	LegoS32 distantColumns = columns / 16 / 8 + 1;
	LegoS32 distantRows = rows / 16 / 8 + 1;
	LegoU32 total = g_terrainHeaderSize;
	LegoS32 width = tileWidth;
	LegoS32 height = tileHeight;
	LegoS32 level;
	for (level = 0; level < mipLevels; level++) {
		if (level > 0) {
			width = (width - 1) / 2 + 1;
			height = (height - 1) / 2 + 1;
		}
		total += (LegoU32) (width * height) * tiles * g_terrainVertexSize;
	}
	width = tileWidth;
	height = tileHeight;
	for (level = 1; level < detailLevels; level++) {
		total += (LegoU32) (width + height) * tiles * 4;
		width = (width - 1) / 2 + 1;
		height = (height - 1) / 2 + 1;
		if (level >= 4) {
			break;
		}
	}
	total += tiles * (g_terrainTileSize + 4) + (LegoU32) (distantColumns * distantRows) * 0x2000;
	if (total != p_size) {
		return FALSE;
	}

	LegoU8* cursor = data + g_terrainHeaderSize;
	width = tileWidth;
	height = tileHeight;
	for (level = 0; level < mipLevels; level++) {
		if (level > 0) {
			width = (width - 1) / 2 + 1;
			height = (height - 1) / 2 + 1;
		}
		LegoU32 count = (LegoU32) (width * height) * tiles;
		SwapTerrainVertices(cursor, count);
		cursor += count * g_terrainVertexSize;
	}
	width = tileWidth;
	height = tileHeight;
	for (level = 1; level < detailLevels; level++) {
		LegoU32 bytes = (LegoU32) (width + height) * tiles * 4;
		SwapTerrainEdgeHeights(cursor, bytes);
		cursor += bytes;
		width = (width - 1) / 2 + 1;
		height = (height - 1) / 2 + 1;
		if (level >= 4) {
			break;
		}
	}
	SwapTerrainTiles(cursor, tiles);
	cursor += tiles * g_terrainTileSize;
	SwapTerrainWords(cursor, (LegoU32) (data + p_size - cursor));
	return TRUE;
}

#endif // LR2_ASSETBYTEORDER_H
