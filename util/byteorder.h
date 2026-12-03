#ifndef LR2_BYTEORDER_H
#define LR2_BYTEORDER_H

// Byte-order helpers for the data loaders (docs/data-formats.md,
// docs/platform-layer.md stage 8).
//
// The game's files are little-endian, and the loaders read them by copying
// file bytes straight into structures. On a big-endian target each loader
// converts the structure once, right after the read, with the in-place
// helpers below (and converts a copy back before writing a save). The calls
// sit behind `#if LR2_SWAP_ON_LOAD` (util/portable.h), so the little-endian
// builds, including the retail-matching one, never see them.
//
// Everything here is plain C++98 and works on any alignment: in-place swaps
// go byte by byte, so they are safe on records that the file packs without
// padding (the Wii's PowerPC faults on some misaligned float accesses).

#include "types.h"

#include <string.h>

// Value swaps.
inline LegoU16 ByteSwap16(LegoU16 p_value)
{
	return (LegoU16) ((p_value >> 8) | (p_value << 8));
}

inline LegoU32 ByteSwap32(LegoU32 p_value)
{
	return (p_value >> 24) | ((p_value >> 8) & 0x0000ff00) | ((p_value << 8) & 0x00ff0000) | (p_value << 24);
}

inline LegoFloat ByteSwapFloat(LegoFloat p_value)
{
	LegoU32 bits;
	memcpy(&bits, &p_value, sizeof(bits));
	bits = ByteSwap32(bits);
	memcpy(&p_value, &bits, sizeof(bits));
	return p_value;
}

// In-place swaps of one field, any alignment.
inline void SwapInPlace16(void* p_field)
{
	LegoU8* bytes = (LegoU8*) p_field;
	LegoU8 first = bytes[0];
	bytes[0] = bytes[1];
	bytes[1] = first;
}

inline void SwapInPlace32(void* p_field)
{
	LegoU8* bytes = (LegoU8*) p_field;
	LegoU8 value = bytes[0];
	bytes[0] = bytes[3];
	bytes[3] = value;
	value = bytes[1];
	bytes[1] = bytes[2];
	bytes[2] = value;
}

// In-place swaps of a run of equal fields.
inline void SwapArray16(void* p_fields, LegoU32 p_count)
{
	LegoU8* bytes = (LegoU8*) p_fields;
	for (LegoU32 index = 0; index < p_count; ++index, bytes += 2) {
		SwapInPlace16(bytes);
	}
}

inline void SwapArray32(void* p_fields, LegoU32 p_count)
{
	LegoU8* bytes = (LegoU8*) p_fields;
	for (LegoU32 index = 0; index < p_count; ++index, bytes += 4) {
		SwapInPlace32(bytes);
	}
}

// Reads of little-endian values from file bytes, any alignment, any host.
inline LegoU16 ReadLittleEndian16(const void* p_bytes)
{
	const LegoU8* bytes = (const LegoU8*) p_bytes;
	return (LegoU16) (bytes[0] | (bytes[1] << 8));
}

inline LegoU32 ReadLittleEndian32(const void* p_bytes)
{
	const LegoU8* bytes = (const LegoU8*) p_bytes;
	return (LegoU32) bytes[0] | ((LegoU32) bytes[1] << 8) | ((LegoU32) bytes[2] << 16) | ((LegoU32) bytes[3] << 24);
}

inline void WriteLittleEndian32(void* p_bytes, LegoU32 p_value)
{
	LegoU8* bytes = (LegoU8*) p_bytes;
	bytes[0] = (LegoU8) p_value;
	bytes[1] = (LegoU8) (p_value >> 8);
	bytes[2] = (LegoU8) (p_value >> 16);
	bytes[3] = (LegoU8) (p_value >> 24);
}

// A structure layout for the in-place swap: `m_count` fields of `m_width`
// bytes (2 or 4; 1 = bytes, left alone) starting at `m_offset`. A format's
// table lists the multi-byte runs of one record; anything not listed (names,
// paths, colour bytes, padding) is left as it is.
struct ByteOrderRun {
	LegoU32 m_offset;
	LegoU32 m_count;
	LegoU32 m_width;
};

inline void SwapRuns(void* p_record, const ByteOrderRun* p_runs, LegoU32 p_runCount)
{
	LegoU8* record = (LegoU8*) p_record;
	for (LegoU32 index = 0; index < p_runCount; ++index) {
		const ByteOrderRun* run = &p_runs[index];
		if (run->m_width == 4) {
			SwapArray32(record + run->m_offset, run->m_count);
		}
		else if (run->m_width == 2) {
			SwapArray16(record + run->m_offset, run->m_count);
		}
	}
}

// The same layout applied to `p_recordCount` records `p_stride` bytes apart.
inline void SwapRecords(
	void* p_records,
	LegoU32 p_recordCount,
	LegoU32 p_stride,
	const ByteOrderRun* p_runs,
	LegoU32 p_runCount
)
{
	LegoU8* record = (LegoU8*) p_records;
	for (LegoU32 index = 0; index < p_recordCount; ++index, record += p_stride) {
		SwapRuns(record, p_runs, p_runCount);
	}
}

#define LR2_BYTE_ORDER_RUN_COUNT(p_runs) (sizeof(p_runs) / sizeof((p_runs)[0]))

#endif // LR2_BYTEORDER_H
