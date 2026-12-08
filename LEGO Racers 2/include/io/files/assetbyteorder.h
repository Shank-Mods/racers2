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

// ---------------------------------------------------------------------------
// Models (.MD2; ReadModelResourceGeometry, LoadModelResource,
// ReadModelShadowChunk, ModelSkin, ReadModelCollisionChunk). The loader reads
// field by field and record by record; it swaps each scalar as it reads it
// and calls these for the records. Layouts in docs/data-formats.md.

static const LegoU32 g_modelVersion0 = 0x304c444d;        // MDL0
static const LegoU32 g_modelLegacyVersion = 0x314c444c;   // LDL1
static const LegoU32 g_modelVersion1 = 0x314c444d;        // MDL1
static const LegoU32 g_modelVersion2 = 0x324c444d;        // MDL2
static const LegoU32 g_modelGeometry0 = 0x304f4547;       // GEO0
static const LegoU32 g_modelGeometry1 = 0x314f4547;       // GEO1
static const LegoU32 g_modelGeometryPackets = 0x30473250; // P2G0 (PS2, skipped)
static const LegoU32 g_modelShadowTag = 0x30414853;       // SHA0
static const LegoU32 g_modelSkinTag = 0x304e4b53;         // SKN0
static const LegoU32 g_modelCollisionTag = 0x444c4f43;    // COLD

static const LegoU32 g_modelBitmapSize = 0x108;
static const LegoU32 g_modelGroupSize = 0x14;
static const LegoU32 g_modelPrimitiveSize = 0x3c;
static const LegoU32 g_modelVertexDescriptionSize = 0x28;
static const LegoU32 g_modelShadowEdgeSize = 0x24;
static const LegoU32 g_modelBlendVertexSize = 0x30;

// Bitmap records: char[0x100] path, u32 resource kind, u32 source index.
inline void SwapModelBitmaps(void* p_bitmaps, LegoU32 p_count)
{
	static const ByteOrderRun runs[] = {{0x100, 2, 4}};
	SwapRecords(p_bitmaps, p_count, g_modelBitmapSize, runs, LR2_BYTE_ORDER_RUN_COUNT(runs));
}

// Material size by version: before MDL2 seven 4-byte words; from MDL2 0x58
// bytes: f32[4] x 4 colours, f32 power, f32 mode factor, u32 mode, char[8]
// name, u32 (the writer's callback pointer, always 0 in retail).
inline LegoU32 GetModelMaterialSize(LegoU32 p_signature)
{
	return p_signature < g_modelVersion2 ? 0x1c : 0x58;
}

inline void SwapModelMaterial(void* p_material, LegoU32 p_signature)
{
	LegoU8* material = (LegoU8*) p_material;
	if (p_signature < g_modelVersion2) {
		SwapArray32(material, 7);
	}
	else {
		SwapArray32(material, 0x4c / 4);
		SwapInPlace32(material + 0x54);
	}
}

// GEO1 group record: u32 type, u32, s32 primitive count, u32 vectors
// present (a pointer in the writer), u32 (pointer, ignored).
inline void SwapModelGroup(void* p_group)
{
	SwapArray32(p_group, g_modelGroupSize / 4);
}

// Primitive record (ModelPrimitiveTextureRecord): u16 primitive count,
// u16 vertex count, s16 material, u16 flags, three pointers (ignored), u32
// flags, s16 slot count, u8, u8, then 4 slots of {s32 resource kind, s16
// texture, u8 coordinate set, u8 flags}.
inline void SwapModelPrimitive(void* p_primitive)
{
	static const ByteOrderRun runs[] = {
		{0x00, 4, 2},
		{0x08, 4, 4},
		{0x18, 1, 2},
		{0x1c, 1, 4},
		{0x20, 1, 2},
		{0x24, 1, 4},
		{0x28, 1, 2},
		{0x2c, 1, 4},
		{0x30, 1, 2},
		{0x34, 1, 4},
		{0x38, 1, 2},
	};
	SwapRuns(p_primitive, runs, LR2_BYTE_ORDER_RUN_COUNT(runs));
}

// Vertex description (RendererVertexDataView): u32 position, normal, colour
// and texture coordinate offsets, s32 stride, s32 texture coordinate count,
// u16 attributes, u16 vertex count, 4 bytes (loader state), two pointers.
inline void SwapModelVertexDescription(void* p_description)
{
	static const ByteOrderRun runs[] = {{0x00, 6, 4}, {0x18, 2, 2}, {0x20, 2, 4}};
	SwapRuns(p_description, runs, LR2_BYTE_ORDER_RUN_COUNT(runs));
}

// Vertices: every field is 4 bytes wide (f32 position, normal, texture
// coordinates; the colour a u32 D3DCOLOR 0xAARRGGBB).
inline void SwapModelVertices(void* p_vertices, LegoU32 p_bytes)
{
	SwapArray32(p_vertices, p_bytes / 4);
}

// The index count of an MDL0 primitive (no stored count): from the index
// type and the primitive count, as ReadModelResourceGeometry computes it.
inline LegoS32 GetModelLegacyIndexCount(LegoS32 p_type, LegoS32 p_primitiveCount)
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
	default:
		return p_primitiveCount;
	}
}

// SHA0 edges (ModelShadowEdge): f32[3] x 2, u16[2] directions, s16[2]
// faces, u32 face count. (The faces are f32[3] normals: SwapArray32.)
inline void SwapModelShadowEdges(void* p_edges, LegoU32 p_count)
{
	static const ByteOrderRun runs[] = {{0x00, 6, 4}, {0x18, 4, 2}, {0x20, 1, 4}};
	SwapRecords(p_edges, p_count, g_modelShadowEdgeSize, runs, LR2_BYTE_ORDER_RUN_COUNT(runs));
}

// SKN0 blend vertices (0x30, worked out from the 19 retail files): two
// influences of {f32[3] position in the bone's space, u16 weight (256 =
// 1.0; the used weights add up to 256), u16 bone index}, 12 unused bytes
// (exporter memory), u16 influence count (1 or 2), 2 bytes padding. The
// group lookups that follow are u16 blend vertex indices, one per vertex of
// the matching primitive.
inline void SwapModelBlendVertices(void* p_vertices, LegoU32 p_count)
{
	static const ByteOrderRun runs[] =
		{{0x00, 3, 4}, {0x0c, 2, 2}, {0x10, 3, 4}, {0x1c, 2, 2}, {0x20, 3, 4}, {0x2c, 2, 2}};
	SwapRecords(p_vertices, p_count, g_modelBlendVertexSize, runs, LR2_BYTE_ORDER_RUN_COUNT(runs));
}

// COLD: one CollisionResource block as the file stores it (before
// CollisionResource::Relocate turns its offsets into pointers):
// - 0x50 header, all 4-byte fields: u32 0x82, geometry (u32 compound and
//   simple flags, two pointers, s32 sphere and box counts, f32 radius,
//   f32[3] minimum and maximum), children (pointer, pointer, s32 transform
//   count, pointer, s32 child count), u32 runtime state;
// - a 0x100 compound record if the compound flag is set (4-byte fields:
//   pointer, s32 index count, mesh {pointer, pointer, s32 vertex count, s32
//   triangle count}, f32 centre, half extents, corners, ...; the last 0x24
//   bytes are exporter memory);
// - a 0x14 simple record if the simple flag is set (pointer, mesh);
// - spheres (5 f32), boxes (15 f32);
// - compound: u16 index tree, then its mesh; simple: its mesh. A mesh is
//   triangles (0x1c: three vertex pointers, f32[3] normal, f32 distance)
//   then vertices (f32[6]);
// - children: 0x30-byte transforms (f32[12]), u32 indices, u32 child
//   pointers, then each child block.
// Returns the block's end, or NULL when it does not fit in p_end (nothing
// past the failing part converted).
inline LegoU8* SwapCollisionResource(LegoU8* p_block, const LegoU8* p_end)
{
	LegoU8* cursor = p_block;
	if (p_end - cursor < 0x50 || ReadLittleEndian32(cursor) != 0x82) {
		return NULL;
	}
	LegoU32 compound = ReadLittleEndian32(cursor + 0x04);
	LegoU32 simple = ReadLittleEndian32(cursor + 0x08);
	LegoU32 sphereCount = ReadLittleEndian32(cursor + 0x14);
	LegoU32 boxCount = ReadLittleEndian32(cursor + 0x18);
	LegoU32 transformCount = ReadLittleEndian32(cursor + 0x40);
	LegoU32 childCount = ReadLittleEndian32(cursor + 0x48);
	SwapArray32(cursor, 0x50 / 4);
	cursor += 0x50;

	LegoU32 meshes[2][3]; // index count, triangle count, vertex count
	LegoU32 meshCount = 0;
	if (compound != 0) {
		if (p_end - cursor < 0x100) {
			return NULL;
		}
		meshes[meshCount][0] = ReadLittleEndian32(cursor + 0x04);
		meshes[meshCount][1] = ReadLittleEndian32(cursor + 0x14);
		meshes[meshCount][2] = ReadLittleEndian32(cursor + 0x10);
		++meshCount;
		SwapArray32(cursor, 0x100 / 4);
		cursor += 0x100;
	}
	if (simple != 0) {
		if (p_end - cursor < 0x14) {
			return NULL;
		}
		meshes[meshCount][0] = 0;
		meshes[meshCount][1] = ReadLittleEndian32(cursor + 0x10);
		meshes[meshCount][2] = ReadLittleEndian32(cursor + 0x0c);
		++meshCount;
		SwapArray32(cursor, 0x14 / 4);
		cursor += 0x14;
	}
	if (sphereCount > (LegoU32) (p_end - cursor) / 0x14) {
		return NULL;
	}
	SwapArray32(cursor, sphereCount * 5);
	cursor += sphereCount * 0x14;
	if (boxCount > (LegoU32) (p_end - cursor) / 0x3c) {
		return NULL;
	}
	SwapArray32(cursor, boxCount * 15);
	cursor += boxCount * 0x3c;
	for (LegoU32 mesh = 0; mesh < meshCount; ++mesh) {
		if (meshes[mesh][0] > (LegoU32) (p_end - cursor) / 2) {
			return NULL;
		}
		SwapArray16(cursor, meshes[mesh][0]);
		cursor += meshes[mesh][0] * 2;
		if (meshes[mesh][1] > (LegoU32) (p_end - cursor) / 0x1c) {
			return NULL;
		}
		SwapArray32(cursor, meshes[mesh][1] * 7);
		cursor += meshes[mesh][1] * 0x1c;
		if (meshes[mesh][2] > (LegoU32) (p_end - cursor) / 0x18) {
			return NULL;
		}
		SwapArray32(cursor, meshes[mesh][2] * 6);
		cursor += meshes[mesh][2] * 0x18;
	}
	if (childCount != 0) {
		if (transformCount > (LegoU32) (p_end - cursor) / 0x34 ||
			childCount > ((LegoU32) (p_end - cursor) - transformCount * 0x34) / 4) {
			return NULL;
		}
		SwapArray32(cursor, transformCount * 13 + childCount); // transforms, indices, child pointers
		cursor += transformCount * 0x34 + childCount * 4;
		for (LegoU32 child = 0; child < childCount; ++child) {
			cursor = SwapCollisionResource(cursor, p_end);
			if (cursor == NULL) {
				return NULL;
			}
		}
	}
	return cursor;
}

// A whole .MD2 file, walked the way the loaders read it, with the same
// conversions (for tests and tools). The PS2 packet chunk is left as it is
// (the PC and console builds skip it). FALSE when the walk does not end at
// p_size (a zero tag ends the chunks, as in LoadModelResource).
inline LegoBool32 SwapModelFile(void* p_data, LegoU32 p_size)
{
	LegoU8* data = (LegoU8*) p_data;
	LegoU8* end = data + p_size;
	LegoU8* cursor = data;
#define LR2_MODEL_NEED(p_bytes)                                                                                        \
	if ((LegoU32) (end - cursor) < (LegoU32) (p_bytes)) {                                                              \
		return FALSE;                                                                                                  \
	}
	LR2_MODEL_NEED(4);
	LegoU32 signature = ReadLittleEndian32(cursor);
	SwapInPlace32(cursor);
	cursor += 4;
	if (signature > g_modelLegacyVersion) {
		LR2_MODEL_NEED(4);
		SwapInPlace32(cursor);
		cursor += 4;
	}
	LR2_MODEL_NEED(0x10);
	SwapArray32(cursor, 4); // origin, unknown
	cursor += 0x10;
	if (signature >= g_modelVersion1) {
		LR2_MODEL_NEED(8);
		LegoU32 boundsPresent = ReadLittleEndian32(cursor + 4);
		SwapArray32(cursor, 2);
		cursor += 8;
		if (boundsPresent != 0) {
			LR2_MODEL_NEED(0x28);
			SwapArray32(cursor, 10); // box, yaw
			cursor += 0x28;
		}
		LR2_MODEL_NEED(0x40);
		SwapArray32(cursor, 16); // unused colours
		cursor += 0x40;
	}
	LR2_MODEL_NEED(4);
	LegoU32 bitmapCount = ReadLittleEndian32(cursor);
	SwapInPlace32(cursor);
	cursor += 4;
	LR2_MODEL_NEED(bitmapCount * g_modelBitmapSize);
	SwapModelBitmaps(cursor, bitmapCount);
	cursor += bitmapCount * g_modelBitmapSize;
	LR2_MODEL_NEED(4);
	LegoU32 materialCount = ReadLittleEndian32(cursor);
	SwapInPlace32(cursor);
	cursor += 4;
	LegoU32 materialSize = GetModelMaterialSize(signature);
	LR2_MODEL_NEED(materialCount * materialSize);
	for (LegoU32 material = 0; material < materialCount; ++material, cursor += materialSize) {
		SwapModelMaterial(cursor, signature);
	}

	LegoU32 geometry = g_modelGeometry0;
	if (signature >= g_modelVersion1) {
		LR2_MODEL_NEED(8);
		geometry = ReadLittleEndian32(cursor);
		LegoU32 geometryBytes = ReadLittleEndian32(cursor + 4);
		SwapArray32(cursor, 2);
		cursor += 8;
		if (geometry == g_modelGeometryPackets) {
			LR2_MODEL_NEED(geometryBytes + 8);
			cursor += geometryBytes;
			geometry = ReadLittleEndian32(cursor);
			SwapArray32(cursor, 2);
			cursor += 8;
		}
	}
	if (geometry == g_modelGeometry0 || geometry == g_modelGeometry1) {
		LR2_MODEL_NEED(4);
		LegoU32 groupCount = ReadLittleEndian32(cursor);
		SwapInPlace32(cursor);
		cursor += 4;
		for (LegoU32 group = 0; group < groupCount; ++group) {
			LegoU32 primitiveCount;
			if (geometry == g_modelGeometry1) {
				LR2_MODEL_NEED(g_modelGroupSize);
				primitiveCount = ReadLittleEndian32(cursor + 8);
				LegoU32 vectors = ReadLittleEndian32(cursor + 12);
				SwapModelGroup(cursor);
				cursor += g_modelGroupSize;
				if (vectors != 0) {
					LR2_MODEL_NEED(primitiveCount * 12);
					SwapArray32(cursor, primitiveCount * 3);
					cursor += primitiveCount * 12;
				}
			}
			else {
				LR2_MODEL_NEED(4);
				primitiveCount = ReadLittleEndian32(cursor);
				SwapInPlace32(cursor);
				cursor += 4;
			}
			for (LegoU32 primitive = 0; primitive < primitiveCount; ++primitive) {
				LR2_MODEL_NEED(g_modelPrimitiveSize + g_modelVertexDescriptionSize);
				LegoU32 primitives = ReadLittleEndian16(cursor);
				SwapModelPrimitive(cursor);
				cursor += g_modelPrimitiveSize;
				LegoU32 vertexBytes = ReadLittleEndian32(cursor + 0x10) * ReadLittleEndian16(cursor + 0x1a);
				SwapModelVertexDescription(cursor);
				cursor += g_modelVertexDescriptionSize;
				LR2_MODEL_NEED(vertexBytes);
				SwapModelVertices(cursor, vertexBytes);
				cursor += vertexBytes;
				LegoU32 indexCount;
				if (signature < g_modelVersion1) {
					LR2_MODEL_NEED(4);
					indexCount = (LegoU32) GetModelLegacyIndexCount((LegoS32) ReadLittleEndian32(cursor), primitives);
					SwapInPlace32(cursor);
					cursor += 4;
				}
				else {
					LR2_MODEL_NEED(12);
					indexCount = ReadLittleEndian32(cursor + 8);
					SwapArray32(cursor, 3);
					cursor += 12;
				}
				LR2_MODEL_NEED(indexCount * 2);
				SwapArray16(cursor, indexCount);
				cursor += indexCount * 2;
			}
		}
	}

	while (end - cursor >= 4) {
		LegoU32 tag = ReadLittleEndian32(cursor);
		if (tag == 0) {
			cursor += 4;
			break;
		}
		LR2_MODEL_NEED(8);
		LegoU32 bytes = ReadLittleEndian32(cursor + 4);
		SwapArray32(cursor, 2);
		cursor += 8;
		LR2_MODEL_NEED(bytes);
		LegoU8* chunkEnd = cursor + bytes;
		if (tag == g_modelShadowTag) {
			LR2_MODEL_NEED(4);
			LegoU32 faces = ReadLittleEndian32(cursor);
			SwapInPlace32(cursor);
			cursor += 4;
			LR2_MODEL_NEED(faces * 12 + 4);
			SwapArray32(cursor, faces * 3);
			cursor += faces * 12;
			LegoU32 edges = ReadLittleEndian32(cursor);
			SwapInPlace32(cursor);
			cursor += 4;
			LR2_MODEL_NEED(edges * g_modelShadowEdgeSize);
			SwapModelShadowEdges(cursor, edges);
			cursor += edges * g_modelShadowEdgeSize;
		}
		else if (tag == g_modelSkinTag) {
			LR2_MODEL_NEED(8);
			LegoU32 blendBytes = ReadLittleEndian32(cursor + 4);
			SwapArray32(cursor, 2);
			cursor += 8;
			LR2_MODEL_NEED(blendBytes + 4);
			SwapModelBlendVertices(cursor, blendBytes / g_modelBlendVertexSize);
			cursor += blendBytes;
			LegoU32 groups = ReadLittleEndian32(cursor);
			SwapInPlace32(cursor);
			cursor += 4;
			for (LegoU32 group = 0; group < groups; ++group) {
				LR2_MODEL_NEED(8);
				LegoU32 lookupBytes = ReadLittleEndian32(cursor + 4);
				SwapArray32(cursor, 2);
				cursor += 8;
				LR2_MODEL_NEED(lookupBytes);
				SwapArray16(cursor, lookupBytes / 2);
				cursor += lookupBytes;
			}
		}
		else if (tag == g_modelCollisionTag) {
			if (bytes != 0 && SwapCollisionResource(cursor, chunkEnd) != chunkEnd) {
				return FALSE;
			}
			cursor = chunkEnd;
		}
		else {
			cursor = chunkEnd;
		}
		if (cursor != chunkEnd) {
			return FALSE;
		}
	}
#undef LR2_MODEL_NEED
	return cursor == end ? TRUE : FALSE;
}

// ---------------------------------------------------------------------------
// Worlds (.wrl; LegoWorldInitialiseObject). "RC2W", u32 version (11), then records
// to the end: "OBMG", char[0x1c] class name, u32 body size, the body. Every
// body starts with the 0x34-byte GameObjectTemplate (u32 flags, two
// char[0x18] names); the rest is the class's template. The objects keep
// pointers into the loaded records, so the loader converts each record once,
// in place, right after reading the file.
//
// Every one of the 61 retail classes has a layout below (checked on the five
// retail worlds: 13016 records, none left unconverted). Each layout lists the
// multi-byte runs of the body (offsets from the body start, i.e. from the
// template flags); anything not listed is bytes: names and paths (char[0x18],
// char[0x80]), u8[4] colours, padding. Layouts come from the classes'
// templates and constructors (docs/data-formats.md lists the fields); spans no
// code reads were decided from the retail data.

struct WorldClassLayout {
	const LegoChar* m_className;
	LegoU32 m_bodySize;         // the size every record of the class has; 0: variable
	const ByteOrderRun* m_runs; // within the body
	LegoU32 m_runCount;
	LegoU32 m_wordsFrom;   // non-zero: every byte from here to the body's end is a 4-byte field
	LegoU32 m_repeatCount; // 0 or 1: the runs once; n: n times, m_repeatStride apart
	LegoU32 m_repeatStride;
};

// Shared prefixes. A placed model record (CarDisplayModelObject; 0xdc):
// f32[3] position, f32[4] rotation, f32[3] scale, char[0x80] model path. A
// physical model record (FoyerModelRenderTemplate; 0xf0): 0x38 bytes of
// physics parameters (f32 position, rotation, friction, response, u32
// property, f32 mass, inertia), char[0x80] path, u32 flags. A skinned model
// (SkinnedModelTemplate; 0x1f0): a physical model, char[0x80] skeleton and
// skin paths.
static const ByteOrderRun g_worldPlacedModelRuns[] = {{0x34, 10, 4}};
static const ByteOrderRun g_worldPhysicalModelRuns[] = {{0x34, 14, 4}, {0xec, 1, 4}};
// A placed model record and one 4-byte field (cWeaponPickup, cThePits,
// cBonusVortex; 0xe0).
static const ByteOrderRun g_worldPlacedModelWordRuns[] = {{0x34, 10, 4}, {0xdc, 1, 4}};
// AISectionTemplate (0x1a0): u32 index, u32 next[8], previous[8], u16
// marked, u16, u32, 8 route points of f32[8] + u32.
static const ByteOrderRun g_worldAISectionRuns[] = {{0x34, 17, 4}, {0x78, 2, 2}, {0x7c, 73, 4}};
// AIQuadTemplate (0x98): f32[3] corners[4], f32[3]; then route links like a
// section's (never read by the PC code): u32 index, u32 next[8], u16 marked;
// u16 at 0x96 (a speed percentage).
static const ByteOrderRun g_worldAIQuadRuns[] = {{0x34, 15, 4}, {0x70, 9, 4}, {0x94, 2, 2}};
// CheckPointTemplate (0x19c): a placed model record, then s32 index, next[4],
// f32 scales[4], progress, s32 point count, f32[3] points[10], normal,
// centre, f32 radius: 4-byte fields.
static const ByteOrderRun g_worldCheckPointRuns[] = {{0x34, 10, 4}, {0xdc, 0x30, 4}};
// GameTemplateInstanceTemplate (cSplineLinker; 0x84): char[0x18] spline,
// char[0x18] target, f32/u32 values[8].
static const ByteOrderRun g_worldSplineLinkerRuns[] = {{0x64, 8, 4}};
// ScriptTriggerTemplate (0x148): f32[3] position, f32 radius, char[0x80]
// script x 2, u32 enabled.
static const ByteOrderRun g_worldScriptTriggerRuns[] = {{0x34, 4, 4}, {0x144, 1, 4}};
// AudioSourceDefinition (Sound; 0x14c): char[0x18] owner, char[0x18] source,
// char[0x80] path, char[0x18] (unused), then gains, flags, falloff, range and
// values: 4-byte fields.
static const ByteOrderRun g_worldSoundRuns[] = {{0xfc, 20, 4}};
// ThrusterMobileTemplate (0x100): a physical model, u8[4] colours x 3, s32
// flare kind.
static const ByteOrderRun g_worldThrusterMobileRuns[] = {{0x34, 14, 4}, {0xec, 1, 4}, {0xfc, 1, 4}};
// CheckPointSupervisor (0xfc): s32 start, s32 count, char[0x18] x 8.
static const ByteOrderRun g_worldCheckPointSupervisorRuns[] = {{0x34, 2, 4}};
// WaterSheetTemplate (0x1d4): char[0x80] texture and environment paths,
// 4-byte fields, a material record (RendererAuxiliaryResourceRecord: f32[16],
// f32 power, f32 factor, u32 mode, char[8] path, u32 callback), f32 x 2.
static const ByteOrderRun g_worldWaterSheetRuns[] = {{0x134, 35, 4}, {0x1c8, 3, 4}};
// AwardDisplayTemplate (0x160): a placed model, char[0x80] award path, s32.
static const ByteOrderRun g_worldAwardDisplayRuns[] = {{0x34, 10, 4}, {0x15c, 1, 4}};
// FoyerSceneEventStateTemplate (cSplineSkeleton; 0x74): char[0x18] x 2,
// 4-byte values[4].
static const ByteOrderRun g_worldSplineSkeletonRuns[] = {{0x64, 4, 4}};
// cLegoTerrain (0x164): a placed model (path = the terrain directory), then
// 4-byte fields (grid scale, tile counts, material properties with u32
// colours, flags, surface indices[16]).
static const ByteOrderRun g_worldLegoTerrainRuns[] = {{0x34, 10, 4}, {0xdc, 34, 4}};
// cPatch (0x1ac): a placed model; the rest is never read: 7 words,
// char[0x80] texture path, 5 words, 4 text bytes, 7 words (from the data).
static const ByteOrderRun g_worldPatchRuns[] = {{0x34, 10, 4}, {0xdc, 7, 4}, {0x178, 5, 4}, {0x190, 7, 4}};
// LayerManagerTemplate (0x528): u32[8] mask, u32, char[0x18] x 28 (not read),
// u32[10][8] layer masks, char[0x18] x 10 layer names.
static const ByteOrderRun g_worldLayerManagerRuns[] = {{0x34, 9, 4}, {0x2f8, 80, 4}};
// cSurfaceManager (0xb34): 64 surface records of 0x14 (f32[3], u8[4] colour,
// s16 kind, u16 flags), then char[0x18] x 64 names.
static const ByteOrderRun g_worldSurfaceRuns[] = {{0x34, 3, 4}, {0x44, 2, 2}};
// SpotLightTemplate (cModelAndSpotLight; 0x118): 4-byte light fields,
// char[0x80] model path.
static const ByteOrderRun g_worldModelAndSpotLightRuns[] = {{0x34, 25, 4}};
// cSpotLightLinker (0x54): char[0x18] light name, f32 speed, f32 start.
static const ByteOrderRun g_worldSpotLightLinkerRuns[] = {{0x4c, 2, 4}};
// WheelObjectTemplate (0x138): a physical model, then 4-byte fields.
static const ByteOrderRun g_worldWheelRuns[] = {{0x34, 14, 4}, {0xec, 19, 4}};
// WaterFallTemplate (0x7c): char[0x18] model, s32 direction, u8[4] colour,
// f32 density, f32[2] speeds, char[0x18] sheet, f32 splash scale.
static const ByteOrderRun g_worldWaterFallRuns[] = {{0x4c, 1, 4}, {0x54, 3, 4}, {0x78, 1, 4}};
// SteamPointTemplate (0xa0): f32[3], f32[4], u8[4] colour, f32[9],
// char[0x18] parent, f32[3] offset, u32 dormant.
static const ByteOrderRun g_worldSteamPointRuns[] = {{0x34, 7, 4}, {0x54, 9, 4}, {0x90, 4, 4}};
// SeaTemplate (0x160): char[0x18] terrain, char[0x80] texture and
// environment paths, f32[3], u8[4] colour, f32 (past the template).
static const ByteOrderRun g_worldSeaRuns[] = {{0x14c, 3, 4}, {0x15c, 1, 4}};
// CloudsTemplate (0x180): 4-byte fields, char[0x80] x 2 textures, u32
// additive, f32[3] intensities.
static const ByteOrderRun g_worldCloudsRuns[] = {{0x34, 15, 4}, {0x170, 4, 4}};
// WaterCourseTemplate (0x438): char[0x80] x 2 paths, f32[3], a material
// record (as cWaterSheet's, its char[8] path at 0x18c), 4-byte fields and 32
// points of f32[5].
static const ByteOrderRun g_worldWaterCourseRuns[] = {{0x134, 22, 4}, {0x194, 169, 4}};
// FlareCircleTemplate (0x54): f32[3], f32, s32, f32, u8[4] colour, s32 kind.
static const ByteOrderRun g_worldFlareCircleRuns[] = {{0x34, 6, 4}, {0x50, 1, 4}};
// Classes whose body is bytes only after the GameObjectTemplate:
// cAmbientLight (u8[4] colour), cSkyBox (char[0x80] model path).
static const ByteOrderRun g_worldNoRuns[] = {{0, 0, 4}};

#define LR2_WORLD_RUNS(p_runs) p_runs, LR2_BYTE_ORDER_RUN_COUNT(p_runs), 0
#define LR2_WORLD_WORDS g_worldNoRuns, 0, 0x34

static const WorldClassLayout g_worldClassLayouts[] = {
	// Model objects.
	{"cGeneralStatic", 0xdc, LR2_WORLD_RUNS(g_worldPlacedModelRuns)},
	{"cMergedGeneralStatic", 0xdc, LR2_WORLD_RUNS(g_worldPlacedModelRuns)},
	{"cGoldenBrick", 0xdc, LR2_WORLD_RUNS(g_worldPlacedModelRuns)},
	{"cGeneralMobile", 0xf0, LR2_WORLD_RUNS(g_worldPhysicalModelRuns)},
	{"cBonusPickup", 0xf0, LR2_WORLD_RUNS(g_worldPhysicalModelRuns)},
	{"cSkeleton", 0x1f0, LR2_WORLD_RUNS(g_worldPhysicalModelRuns)},
	{"cLegoStomperMech", 0x1f0, LR2_WORLD_RUNS(g_worldPhysicalModelRuns)},
	{"cWeaponPickup", 0xe0, LR2_WORLD_RUNS(g_worldPlacedModelWordRuns)},
	{"cThePits", 0xe0, LR2_WORLD_RUNS(g_worldPlacedModelWordRuns)},
	{"cBonusVortex", 0xe0, LR2_WORLD_RUNS(g_worldPlacedModelWordRuns)},
	{"cAwardDisplay", 0x160, LR2_WORLD_RUNS(g_worldAwardDisplayRuns)},
	{"cPatch", 0x1ac, LR2_WORLD_RUNS(g_worldPatchRuns)},
	{"cThrusterMobile", 0x100, LR2_WORLD_RUNS(g_worldThrusterMobileRuns)},
	{"cWheel", 0x138, LR2_WORLD_RUNS(g_worldWheelRuns)},
	{"cSkyBox", 0xb4, g_worldNoRuns, 0, 0},
	{"cLegoTerrain", 0x164, LR2_WORLD_RUNS(g_worldLegoTerrainRuns)},
	// AI and race.
	{"cAISection", 0x1a0, LR2_WORLD_RUNS(g_worldAISectionRuns)},
	{"cAIQuad", 0x98, LR2_WORLD_RUNS(g_worldAIQuadRuns)},
	{"cAISupervisor", 0x44, LR2_WORLD_WORDS}, // u32 x 3, s32 section count
	{"cCheckPoint", 0x19c, LR2_WORLD_RUNS(g_worldCheckPointRuns)},
	{"cCheckPointSupervisor", 0xfc, LR2_WORLD_RUNS(g_worldCheckPointSupervisorRuns)},
	{"cMapMarker", 0x48, LR2_WORLD_WORDS},       // f32[3], s32 track, s32 index
	{"cKillBox", 0x4c, LR2_WORLD_WORDS},         // f32[3] position, f32[3] size
	{"cKillSphere", 0x44, LR2_WORLD_WORDS},      // f32[3] position, f32 radius
	{"cWorldProperties", 0x38, LR2_WORLD_WORDS}, // f32 gravity
	// Splines, cameras, scripts.
	{"cSpline", 0, LR2_WORLD_WORDS}, // s32 closed, s32 count, u32, f32, segments f32[7] + u32
	{"cSplineLinker", 0x84, LR2_WORLD_RUNS(g_worldSplineLinkerRuns)},
	{"cSplineSkeleton", 0x74, LR2_WORLD_RUNS(g_worldSplineSkeletonRuns)},
	{"cSpinner", 0x5c, LR2_WORLD_WORDS},
	{"cFoyerStartPos", 0x54, LR2_WORLD_WORDS},
	{"cRaceStartPos", 0x54, LR2_WORLD_WORDS},
	{"cCinematicCamera", 0x54, LR2_WORLD_WORDS},
	{"cCinematicTarget", 0x48, LR2_WORLD_WORDS}, // f32[3] position, f32 x 2 (not read)
	{"cCamera", 0x68, LR2_WORLD_WORDS},          // s32[4] viewport, f32[4], f32[3], u32 flags, f32
	{"cScriptTrigger", 0x148, LR2_WORLD_RUNS(g_worldScriptTriggerRuns)},
	{"cFoyerHotSpot", 0x48, LR2_WORLD_WORDS}, // f32[3], f32 radius, s32 slot
	{"cMiniFig", 0x54, LR2_WORLD_WORDS},      // u32 character, f32[3], f32[4]
	{"cLayerManager", 0x528, LR2_WORLD_RUNS(g_worldLayerManagerRuns)},
	{"cSurfaceManager", 0xb34, g_worldSurfaceRuns, LR2_BYTE_ORDER_RUN_COUNT(g_worldSurfaceRuns), 0, 64, 0x14},
	// Lights.
	{"cAmbientLight", 0x38, g_worldNoRuns, 0, 0},
	{"cDirectionalLight", 0x70, LR2_WORLD_WORDS}, // D3DCOLORVALUE x 3, f32[3] direction
	{"cPointLight", 0x80, LR2_WORLD_WORDS},       // D3DCOLORVALUE x 3, f32 x 6, u32
	{"cModelAndSpotLight", 0x118, LR2_WORLD_RUNS(g_worldModelAndSpotLightRuns)},
	{"cSpotLightLinker", 0x54, LR2_WORLD_RUNS(g_worldSpotLightLinkerRuns)},
	// Sound.
	{"Sound", 0x14c, LR2_WORLD_RUNS(g_worldSoundRuns)},
	{"cReverbGateway", 0x5c, LR2_WORLD_WORDS}, // f32[3], f32[4], f32 x 2, u32 mode
	{"cReverbArea", 0x44, LR2_WORLD_WORDS},    // f32 x 2, u32 x 2
	{"cReverbInit", 0x58, LR2_WORLD_WORDS},    // 6 words (not read), u32 state, f32 x 2
	// Effects.
	{"cWaterSheet", 0x1d4, LR2_WORLD_RUNS(g_worldWaterSheetRuns)},
	{"cWaterFall", 0x7c, LR2_WORLD_RUNS(g_worldWaterFallRuns)},
	{"cWaterCourse", 0x438, LR2_WORLD_RUNS(g_worldWaterCourseRuns)},
	{"cSea", 0x160, LR2_WORLD_RUNS(g_worldSeaRuns)},
	{"cSteamPoint", 0xa0, LR2_WORLD_RUNS(g_worldSteamPointRuns)},
	{"cClouds", 0x180, LR2_WORLD_RUNS(g_worldCloudsRuns)},
	{"cFlareCircle", 0x54, LR2_WORLD_RUNS(g_worldFlareCircleRuns)},
	{"cSunFlare", 0x50, LR2_WORLD_WORDS},       // f32[4] rotation, f32[3] (not read)
	{"cLightning", 0x70, LR2_WORLD_WORDS},      // f32[3] x 2, s32 x 2, f32 x 7
	{"cBoulderSpitter", 0x60, LR2_WORLD_WORDS}, // f32[4] (not read), f32[3], f32 x 4
	{"cFireWork", 0x44, LR2_WORLD_WORDS},       // f32[3] position, f32
	{"cWorldSnow", 0x3c, LR2_WORLD_WORDS},      // s32 flakes, u32 straight fall
	{"cWorldRain", 0x38, LR2_WORLD_WORDS},      // s32 drops
	{"cShootingStars", 0x3c, LR2_WORLD_WORDS},  // s32 stars, f32 frequency
};

#undef LR2_WORLD_RUNS
#undef LR2_WORLD_WORDS

static const LegoU32 g_worldRecordHeaderSize = 0x24;
static const LegoU32 g_worldClassNameSize = 0x1c;

inline const WorldClassLayout* FindWorldClassLayout(const LegoChar* p_className)
{
	for (LegoU32 index = 0; index < LR2_BYTE_ORDER_RUN_COUNT(g_worldClassLayouts); ++index) {
		if (strncmp(p_className, g_worldClassLayouts[index].m_className, g_worldClassNameSize) == 0) {
			return &g_worldClassLayouts[index];
		}
	}
	return NULL;
}

// One record (header and body), from file order.
inline LegoBool32 SwapWorldRecord(LegoU8* p_record)
{
	LegoU32 size = ReadLittleEndian32(p_record + 0x20);
	LegoU8* body = p_record + g_worldRecordHeaderSize;
	SwapInPlace32(p_record + 0x20);
	if (size >= 4) {
		SwapInPlace32(body); // GameObjectTemplate::m_flags
	}
	const WorldClassLayout* layout = FindWorldClassLayout((const LegoChar*) p_record + 4);
	if (layout == NULL || (layout->m_bodySize != 0 && layout->m_bodySize != size)) {
		return FALSE;
	}
	if (layout->m_repeatCount > 1) {
		SwapRecords(body, layout->m_repeatCount, layout->m_repeatStride, layout->m_runs, layout->m_runCount);
	}
	else {
		SwapRuns(body, layout->m_runs, layout->m_runCount);
	}
	if (layout->m_wordsFrom != 0 && layout->m_wordsFrom < size) {
		SwapArray32(body + layout->m_wordsFrom, (size - layout->m_wordsFrom) / 4);
	}
	return TRUE;
}

// The whole file. Returns the number of records whose class has no layout
// (none in retail; a modded class would get only its size and flags
// converted), or
// 0xffffffff when the records do not tile the file (nothing converted past
// the bad record).
inline LegoU32 SwapWorldFile(void* p_data, LegoU32 p_size)
{
	LegoU8* data = (LegoU8*) p_data;
	if (p_size < 8) {
		return 0xffffffff;
	}
	SwapInPlace32(data + 4); // version
	LegoU8* record = data + 8;
	LegoU8* end = data + p_size;
	LegoU32 unconverted = 0;
	while (record < end) {
		if ((LegoU32) (end - record) < g_worldRecordHeaderSize ||
			ReadLittleEndian32(record + 0x20) > (LegoU32) (end - record) - g_worldRecordHeaderSize) {
			return 0xffffffff;
		}
		LegoU32 size = ReadLittleEndian32(record + 0x20);
		if (!SwapWorldRecord(record)) {
			++unconverted;
		}
		record += g_worldRecordHeaderSize + size;
	}
	return unconverted;
}

#endif // LR2_ASSETBYTEORDER_H
