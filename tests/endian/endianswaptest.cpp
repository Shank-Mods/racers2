// Host-side harness for the big-endian loaders (docs/data-formats.md,
// docs/platform-layer.md stage 8). Built and driven by
// tests/test_endian_swap.py with LR2_SWAP_ON_LOAD=1 on a little-endian PC:
// it runs the game's own conversion code (io/files/filebyteorder.h) and the
// game's GTC block decompressor (io/compression/gtccompression.cpp).
//
//   endianswaptest swap <format> <in> <out>
//       format: filelist compress cfg ccd gamesave strings bsb bsa tga
//       occlusion (and more below, in SwapCommand)
//       Converts a whole file in place, as the loader does after reading it.
//   endianswaptest batch <list>
//       The same for many files: each line of <list> is "<format> <in> <out>"
//       (paths without spaces).
//   endianswaptest loadsave <GameSave> <out>
//       Big-endian load of a GameSave (checksums checked on the file bytes,
//       then converted): prints "ok" or "bad", then "consistent" when the
//       converted image's checksum fields equal the sums of its bytes (what
//       ValidateSavedGame checks). Writes the converted image.
//   endianswaptest savesave <converted image> <out>
//       Big-endian save: the file image written for a host-order save.
//   endianswaptest gtc <FILELIST> <COMPRESS> <GAMEDATA.GTC> <out dir> <name>...
//       Loads the two index files (given as a big-endian CPU would see their
//       fields: pre-swapped), converts them with the loader's code, then
//       extracts each named file through the archive the way FileManager and
//       GtcBlockCache do. Output files are named 0, 1, 2, ...

#include "io/compression/gtccompression.h"
#include "io/files/assetbyteorder.h"
#include "io/files/filebyteorder.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !LR2_SWAP_ON_LOAD
#error build with LR2_SWAP_ON_LOAD=1
#endif

static LegoU8* ReadWholeFile(const char* p_path, LegoU32* p_size)
{
	FILE* file = fopen(p_path, "rb");
	if (file == NULL) {
		fprintf(stderr, "cannot open %s\n", p_path);
		exit(2);
	}
	fseek(file, 0, SEEK_END);
	long size = ftell(file);
	fseek(file, 0, SEEK_SET);
	LegoU8* data = (LegoU8*) malloc(size + 1);
	if (fread(data, 1, size, file) != (size_t) size) {
		fprintf(stderr, "cannot read %s\n", p_path);
		exit(2);
	}
	fclose(file);
	*p_size = (LegoU32) size;
	return data;
}

static void WriteWholeFile(const char* p_path, const void* p_data, LegoU32 p_size)
{
	FILE* file = fopen(p_path, "wb");
	if (file == NULL || fwrite(p_data, 1, p_size, file) != p_size) {
		fprintf(stderr, "cannot write %s\n", p_path);
		exit(2);
	}
	fclose(file);
}

static int SwapCommand(const char* p_format, const char* p_in, const char* p_out)
{
	LegoU32 size;
	LegoU8* data = ReadWholeFile(p_in, &size);
	if (strcmp(p_format, "filelist") == 0) {
		SwapArchiveFileEntries(data, size / g_archiveFileEntrySize);
	}
	else if (strcmp(p_format, "compress") == 0) {
		SwapGtcChunkRecords(data, size / g_gtcChunkRecordSize);
	}
	else if (strcmp(p_format, "cfg") == 0 && size == g_displayConfigRecordSize) {
		SwapDisplayConfigRecord(data);
	}
	else if (strcmp(p_format, "ccd") == 0 && size == g_builtCarRecordSize) {
		SwapBuiltCar(data);
	}
	else if (strcmp(p_format, "gamesave") == 0 && size == g_savedGameSize) {
		SwapSavedGame(data);
	}
	else if (strcmp(p_format, "strings") == 0) {
		SwapLocalizedStrings(data, size, 0x10);
	}
	else if (strcmp(p_format, "bsb") == 0) {
		SwapSkeletonFile(data, size);
	}
	else if (strcmp(p_format, "bsa") == 0 && size >= g_animationHeaderSize) {
		// Retain reads the header and the body into separate buffers.
		SwapAnimationHeader(data);
		SwapAnimationBody(data + g_animationHeaderSize, size - g_animationHeaderSize);
	}
	else if (strncmp(p_format, "tdf", 3) == 0) {
		// tdf<tile columns>x<tile rows> (the grid comes from the world file)
		int tileColumns = 0;
		int tileRows = 0;
		if (sscanf(p_format + 3, "%dx%d", &tileColumns, &tileRows) != 2 ||
			!SwapTerrainFile(data, size, tileColumns, tileRows)) {
			return 3;
		}
	}
	else if (strcmp(p_format, "wrl") == 0) {
		LegoU32 unconverted = SwapWorldFile(data, size);
		if (unconverted == 0xffffffff) {
			return 3;
		}
		printf("%u\n", unconverted); // records whose class has no layout yet
	}
	else if (strcmp(p_format, "md2") == 0) {
		if (!SwapModelFile(data, size)) {
			return 3;
		}
	}
	else if (strcmp(p_format, "tga") == 0) {
		SwapTgaFile(data, size);
	}
	else if (strcmp(p_format, "occlusion") == 0 && size >= 12) {
		// TerrainOcclusion::Load: three swapped words, the visibility bytes
		// (sizes as TerrainOcclusion computes them), the nodes level by level.
		// This little-endian host takes the sizes from the file order.
		LegoU32* header = (LegoU32*) data;
		LegoS32 width = (LegoS32) header[1];
		LegoS32 depth = (LegoS32) header[2];
		header[0] = ByteSwap32(header[0]);
		header[1] = ByteSwap32(header[1]);
		header[2] = ByteSwap32(header[2]);
		LegoS32 smallest = width < depth ? width : depth;
		LegoS32 levels = 1;
		while (smallest > 1 && (smallest & 1) == 0) {
			smallest >>= 1;
			++levels;
		}
		LegoU32 visibility = 0;
		LegoS32 level;
		for (level = 0; level < levels; ++level) {
			visibility += (LegoU32) (((depth >> level) * (width >> level) + 3) >> 2);
		}
		visibility *= (LegoU32) (width * depth + 1);
		LegoU8* nodes = data + 12 + visibility;
		for (level = 0; level < levels; ++level) {
			LegoU32 count = (LegoU32) ((width >> level) * (depth >> level));
			if (nodes + count * g_occlusionNodeSize > data + size) {
				return 3;
			}
			SwapOcclusionNodes(nodes, count);
			nodes += count * g_occlusionNodeSize;
		}
		if (nodes != data + size) {
			return 3;
		}
	}
	else {
		fprintf(stderr, "bad format or size: %s %u\n", p_format, size);
		return 2;
	}
	WriteWholeFile(p_out, data, size);
	free(data);
	return 0;
}

static int LoadSaveCommand(const char* p_in, const char* p_out)
{
	LegoU32 size;
	LegoU8* data = ReadWholeFile(p_in, &size);
	if (size != g_savedGameSize) {
		return 2;
	}
	if (!ConvertSavedGameFromFile(data)) {
		printf("bad\n");
		return 0;
	}
	printf("ok\n");
	LegoU32 settingsSum;
	LegoU32 sessionSum;
	memcpy(&settingsSum, data + g_savedGameSettingsChecksumOffset, 4);
	memcpy(&sessionSum, data + g_savedGameSessionChecksumOffset, 4);
	if (settingsSum == SavedGameChecksum(data, g_savedGameSettingsChecksumOffset) &&
		sessionSum == SavedGameChecksum(data + g_savedGameSessionOffset, g_savedGameSessionSize)) {
		printf("consistent\n");
	}
	WriteWholeFile(p_out, data, size);
	return 0;
}

static int SaveSaveCommand(const char* p_in, const char* p_out)
{
	LegoU32 size;
	LegoU8* data = ReadWholeFile(p_in, &size);
	if (size != g_savedGameSize) {
		return 2;
	}
	LegoU8* image = (LegoU8*) malloc(size);
	BuildSavedGameFileImage(data, image);
	WriteWholeFile(p_out, image, size);
	return 0;
}

// The archive, as FileManager::FindArchiveEntry / GtcBlockCache::LoadBlock /
// ReadCompressedData use it (src/io/files/filemanager.cpp).
struct ArchiveEntryView {
	char m_name[128];
	LegoU32 m_archiveOffset;
	LegoU32 m_size;
};

struct ChunkRecordView {
	LegoU32 m_archiveOffset;
	LegoU32 m_sourceOffset;
	LegoU32 m_storedSize;
	LegoU32 m_unk0x0c;
	LegoU32 m_unk0x10;
};

static FILE* g_archive;
static ChunkRecordView* g_records;
static LegoU8* g_blockBuffer;
static LegoS32 g_currentBlock = -1;

static void LoadBlock(LegoS32 p_index)
{
	if (g_currentBlock == p_index) {
		return;
	}
	g_currentBlock = p_index;
	ChunkRecordView* record = &g_records[p_index];
	fseek(g_archive, record->m_archiveOffset, SEEK_SET);
	if ((LegoS32) record->m_storedSize < 0x20000) {
		LegoU8* storedData = g_blockBuffer + 0x20040 - record->m_storedSize;
		fread(storedData, 1, record->m_storedSize, g_archive);
		DecompressGtcBlock(g_blockBuffer + 0x20040 - record->m_sourceOffset, g_blockBuffer, FALSE);
	}
	else {
		fread(g_blockBuffer, 1, 0x20000, g_archive);
	}
}

static void ReadArchive(LegoU8* p_out, LegoU32 p_offset, LegoU32 p_bytes)
{
	LegoS32 block = (LegoS32) (p_offset >> 17);
	LegoU32 inBlock = p_offset & 0x1ffff;
	while (p_bytes > 0) {
		LoadBlock(block);
		LegoU32 count = 0x20000 - inBlock;
		if (count > p_bytes) {
			count = p_bytes;
		}
		memcpy(p_out, g_blockBuffer + inBlock, count);
		p_out += count;
		p_bytes -= count;
		++block;
		inBlock = 0;
	}
}

static int GtcCommand(int p_argc, char** p_argv)
{
	LegoU32 listSize;
	LegoU32 chunkSize;
	ArchiveEntryView* entries = (ArchiveEntryView*) ReadWholeFile(p_argv[2], &listSize);
	g_records = (ChunkRecordView*) ReadWholeFile(p_argv[3], &chunkSize);
	LegoU32 entryCount = listSize / g_archiveFileEntrySize;
	SwapArchiveFileEntries(entries, entryCount);
	SwapGtcChunkRecords(g_records, chunkSize / g_gtcChunkRecordSize);
	g_archive = fopen(p_argv[4], "rb");
	if (g_archive == NULL) {
		return 2;
	}
	g_blockBuffer = (LegoU8*) malloc(0x20080);

	for (int arg = 6; arg < p_argc; ++arg) {
		char name[128];
		memset(name, 0, sizeof(name));
		strncpy(name, p_argv[arg], sizeof(name) - 1);
		for (char* c = name; *c != '\0'; ++c) {
			*c = (char) toupper((unsigned char) *c);
		}
		ArchiveEntryView* found = NULL;
		for (LegoU32 index = 0; index < entryCount; ++index) {
			char entryName[128];
			memcpy(entryName, entries[index].m_name, sizeof(entryName));
			for (LegoU32 c = 0; c < sizeof(entryName); ++c) {
				entryName[c] = (char) toupper((unsigned char) entryName[c]);
			}
			if (memcmp(entryName, name, sizeof(name)) == 0) {
				found = &entries[index];
				break;
			}
		}
		if (found == NULL) {
			fprintf(stderr, "not in archive: %s\n", p_argv[arg]);
			return 3;
		}
		LegoU8* data = (LegoU8*) malloc(found->m_size + 1);
		ReadArchive(data, found->m_archiveOffset, found->m_size);
		char path[1024];
		sprintf(path, "%s/%d", p_argv[5], arg - 6);
		WriteWholeFile(path, data, found->m_size);
		free(data);
	}
	return 0;
}

int main(int p_argc, char** p_argv)
{
	if (p_argc == 5 && strcmp(p_argv[1], "swap") == 0) {
		return SwapCommand(p_argv[2], p_argv[3], p_argv[4]);
	}
	if (p_argc == 4 && strcmp(p_argv[1], "loadsave") == 0) {
		return LoadSaveCommand(p_argv[2], p_argv[3]);
	}
	if (p_argc == 4 && strcmp(p_argv[1], "savesave") == 0) {
		return SaveSaveCommand(p_argv[2], p_argv[3]);
	}
	if (p_argc >= 6 && strcmp(p_argv[1], "gtc") == 0) {
		return GtcCommand(p_argc, p_argv);
	}
	if (p_argc == 3 && strcmp(p_argv[1], "batch") == 0) {
		FILE* list = fopen(p_argv[2], "r");
		if (list == NULL) {
			return 2;
		}
		char format[64];
		char in[1024];
		char out[1024];
		while (fscanf(list, "%63s %1023s %1023s", format, in, out) == 3) {
			int result = SwapCommand(format, in, out);
			if (result != 0) {
				fprintf(stderr, "%s %s: %d\n", format, in, result);
				return result;
			}
		}
		fclose(list);
		return 0;
	}
	fprintf(stderr, "usage: see the top of endianswaptest.cpp\n");
	return 2;
}
