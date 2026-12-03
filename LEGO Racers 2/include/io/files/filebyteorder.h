#ifndef LR2_FILEBYTEORDER_H
#define LR2_FILEBYTEORDER_H

// Byte-order conversion of the simple file formats, for big-endian targets
// (docs/data-formats.md, docs/platform-layer.md stage 8).
//
// Each function converts one loaded record (or array) in place between the
// file's little-endian order and the host's order; the same call converts a
// copy back before it is written. The loaders call them only under
// `#if LR2_SWAP_ON_LOAD`. This header depends on nothing but util/, so the
// host-side test (tests/endian/endianswaptest.cpp) compiles it on its own.
//
// Layouts (offsets in bytes):
// - FILELIST.INF: 0x88-byte entries, char name[0x80], u32 offset, u32 size.
// - COMPRESS.INF: 0x14-byte records, five u32.
// - LR2.cfg: u32 marker 0xc0f1c0f1, s32 width, height, bit depth.
// - .ccd (built car, 0x2f4): all 4-byte fields (s32, u32, float).
// - GameSave (0x9df0): all 4-byte fields except the player names, which are
//   UTF-16 (u16[9] + 2 bytes padding, 0x14 bytes).

#include "byteorder.h"
#include "types.h"

static const LegoU32 g_archiveFileEntrySize = 0x88;
static const LegoU32 g_gtcChunkRecordSize = 0x14;
static const LegoU32 g_displayConfigRecordSize = 0x10;
static const LegoU32 g_builtCarRecordSize = 0x2f4;
static const LegoU32 g_savedGameSize = 0x9df0;

// GameSave: the settings block (GameController +0x130), the cookie and its
// checksum, the Adventure session (StorySession, 0x1e30 bytes saved) and its
// checksum.
static const LegoU32 g_savedGameSessionOffset = 0x7fbc;
static const LegoU32 g_savedGameSessionSize = 0x1e30;
static const LegoU32 g_savedGameNameSize = 0x14;
static const LegoU32 g_savedGameSettingsNamesOffset = 0x004; // GameControllerName[2]
static const LegoU32 g_savedGameScoresOffset = 0x244;        // GameControllerScore[3][25]
static const LegoU32 g_savedGameScoreCount = 75;
static const LegoU32 g_savedGameScoreSize = 0x18;          // name (0x14) + float
static const LegoU32 g_savedGameSessionNamesOffset = 0x08; // StorySession::m_names[2]

// FILELIST.INF entries (FileManager::Initialize): only the two u32 after the
// name.
inline void SwapArchiveFileEntries(void* p_entries, LegoU32 p_count)
{
	static const ByteOrderRun runs[] = {{0x80, 2, 4}};
	SwapRecords(p_entries, p_count, g_archiveFileEntrySize, runs, LR2_BYTE_ORDER_RUN_COUNT(runs));
}

// COMPRESS.INF records (GtcBlockCache): five u32 each.
inline void SwapGtcChunkRecords(void* p_records, LegoU32 p_count)
{
	SwapArray32(p_records, p_count * (g_gtcChunkRecordSize / 4));
}

// LR2.cfg (Application::LoadDisplayConfig / SaveDisplayConfig).
inline void SwapDisplayConfigRecord(void* p_record)
{
	SwapArray32(p_record, g_displayConfigRecordSize / 4);
}

// A built car (.ccd; LoadDefaultPlayerCar, saved.ccd, and 40 of them in the
// saved settings, 10 in the saved session): s32 brick count, u32 version,
// s32 chassis preset, float min[3], max[3], then 36 bricks of float
// position[3], u32 type, u32 rotation.
inline void SwapBuiltCar(void* p_car)
{
	SwapArray32(p_car, g_builtCarRecordSize / 4);
}

// A player name: u16 text[9], then two padding bytes left as they are.
inline void SwapSavedGameName(LegoU8* p_name)
{
	SwapArray16(p_name, 9);
}

// The whole GameSave image. The two checksums are swapped as plain u32; they
// are sums over the file's bytes, so the loader checks them before the swap
// (see SecondaryManager::LoadSavedGame).
inline void SwapSavedGame(void* p_save)
{
	LegoU8* save = (LegoU8*) p_save;
	LegoU32 index;

	// The 4-byte fields everywhere except the names.
	SwapArray32(save, g_savedGameSettingsNamesOffset / 4);
	SwapArray32(
		save + g_savedGameSettingsNamesOffset + 2 * g_savedGameNameSize,
		(g_savedGameScoresOffset - g_savedGameSettingsNamesOffset - 2 * g_savedGameNameSize) / 4
	);
	for (index = 0; index < g_savedGameScoreCount; ++index) {
		SwapInPlace32(save + g_savedGameScoresOffset + index * g_savedGameScoreSize + g_savedGameNameSize);
	}
	{
		LegoU32 scoresEnd = g_savedGameScoresOffset + g_savedGameScoreCount * g_savedGameScoreSize;
		SwapArray32(save + scoresEnd, (g_savedGameSessionOffset - scoresEnd) / 4);
	}
	{
		LegoU8* session = save + g_savedGameSessionOffset;
		LegoU32 namesEnd = g_savedGameSessionNamesOffset + 2 * g_savedGameNameSize;
		SwapArray32(session, g_savedGameSessionNamesOffset / 4);
		SwapArray32(session + namesEnd, (g_savedGameSessionSize - namesEnd) / 4 + 1); // + checksum
	}

	// The UTF-16 names.
	for (index = 0; index < 2; ++index) {
		SwapSavedGameName(save + g_savedGameSettingsNamesOffset + index * g_savedGameNameSize);
		SwapSavedGameName(
			save + g_savedGameSessionOffset + g_savedGameSessionNamesOffset + index * g_savedGameNameSize
		);
	}
	for (index = 0; index < g_savedGameScoreCount; ++index) {
		SwapSavedGameName(save + g_savedGameScoresOffset + index * g_savedGameScoreSize);
	}
}

// Lego Strings.<language> (LocalizedStringTable::SelectLanguage): u32 N,
// N + 2 u32 (unknown), u32 string count, then the entries (p_stride bytes:
// a char key, the last 4 bytes a u32 offset), then the UTF-16 text to the end.
// Converts the header words, each entry's offset and the text; the keys are
// bytes. `p_size` bytes of `p_data` are valid; the counts are read before the
// conversion, so this works in either direction only from file order.
inline void SwapLocalizedStrings(void* p_data, LegoU32 p_size, LegoU32 p_stride)
{
	LegoU8* data = (LegoU8*) p_data;
	if (p_size < 4) {
		return;
	}
	LegoU32 headerWords = ReadLittleEndian32(data) + 4;
	if (headerWords > p_size / 4) {
		return;
	}
	LegoU32 count = ReadLittleEndian32(data + (headerWords - 1) * 4);
	LegoU8* entry = data + headerWords * 4;
	SwapArray32(data, headerWords);
	if (p_stride < 4 || count > (p_size - headerWords * 4) / p_stride) {
		return;
	}
	for (LegoU32 index = 0; index < count; ++index, entry += p_stride) {
		SwapInPlace32(entry + p_stride - 4);
	}
	SwapArray16(entry, (p_size - (LegoU32) (entry - data)) / 2);
}

// The GameSave checksum (retail ComputeSecondarySaveChecksum, 0x00428620):
// the sum of the products of neighbouring bytes. It runs over bytes, so it
// depends on the byte order of the image it is given.
inline LegoU32 SavedGameChecksum(const LegoU8* p_data, LegoU32 p_bytes)
{
	LegoU32 sum = 0;
	for (LegoU32 index = 0; index + 1 < p_bytes; ++index) {
		sum += (LegoU32) p_data[index] * p_data[index + 1];
	}
	return sum;
}

static const LegoU32 g_savedGameSettingsChecksumOffset = 0x7fb8; // covers bytes 0..0x7fb7
static const LegoU32 g_savedGameSessionChecksumOffset = 0x9dec;

// Load: `p_save` holds the file's bytes. The stored checksums are sums over
// those little-endian bytes, so they are checked first; then the image is
// converted to host order and given the checksums of the converted image,
// which SecondaryManager::ValidateSavedGame recomputes and compares. FALSE
// (image left as read) when a checksum does not match.
inline LegoBool32 ConvertSavedGameFromFile(void* p_save)
{
	LegoU8* save = (LegoU8*) p_save;
	LegoU8* session = save + g_savedGameSessionOffset;
	LegoU32 settingsSum;
	LegoU32 sessionSum;
	if (ReadLittleEndian32(save + g_savedGameSettingsChecksumOffset) !=
			SavedGameChecksum(save, g_savedGameSettingsChecksumOffset) ||
		ReadLittleEndian32(save + g_savedGameSessionChecksumOffset) !=
			SavedGameChecksum(session, g_savedGameSessionSize)) {
		return FALSE;
	}
	SwapSavedGame(save);
	settingsSum = SavedGameChecksum(save, g_savedGameSettingsChecksumOffset);
	sessionSum = SavedGameChecksum(session, g_savedGameSessionSize);
	memcpy(save + g_savedGameSettingsChecksumOffset, &settingsSum, 4);
	memcpy(save + g_savedGameSessionChecksumOffset, &sessionSum, 4);
	return TRUE;
}

// Save: `p_image` receives the file's bytes for the host-order game
// `p_save`, with the checksums of the little-endian image.
inline void BuildSavedGameFileImage(const void* p_save, void* p_image)
{
	LegoU8* image = (LegoU8*) p_image;
	memcpy(image, p_save, g_savedGameSize);
	SwapSavedGame(image);
	WriteLittleEndian32(
		image + g_savedGameSettingsChecksumOffset,
		SavedGameChecksum(image, g_savedGameSettingsChecksumOffset)
	);
	WriteLittleEndian32(
		image + g_savedGameSessionChecksumOffset,
		SavedGameChecksum(image + g_savedGameSessionOffset, g_savedGameSessionSize)
	);
}

#endif // LR2_FILEBYTEORDER_H
