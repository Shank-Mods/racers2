#include "core/application/application.h"
#include "core/strings/charbuffer128.h"
#include "io/files/winfile.h"
#include "memory/memoryheap.h"
#include "scene/terrain/terrainobject.h"
#if LR2_SWAP_ON_LOAD
#include "byteorder.h"
#endif

// The terrain editor's data (PS2 "e" functions of Terrain2): the heights
// before the "ModData.hmd" offsets, kept in development mode so an editor can
// change the offsets, and saving the offsets back. The retail executable has
// no editor that changes them (nothing sets m_offsetHeightsChanged).
// The unit's static initializer (0x004f6de0, a two pi constant) is left to
// the static initialiser work.

// Keeps the heights before the offsets, in development mode only (the
// offsets are freed otherwise).
// STUB: LEGORACERS2 0x004f6df0
void TerrainObject::InitEditorData()
{
	if (GetApplication()->IsDevelopmentMode() == FALSE) {
		return;
	}
	m_preOffsetHeights =
		(LegoU16*) GetMemoryHeap()->Allocate(m_columns * m_rows * sizeof(LegoU16), "Pre Offset Terrain Height Data");
	for (LegoS32 column = 0; column < m_columns; column++) {
		for (LegoS32 row = 0; row < m_rows; row++) {
			LegoS32 index = m_columns * row + column;
			LegoS32 height = m_heightData[index].m_height - m_offsetHeights[index];
			if (height < 0) {
				height = 0;
			}
			else if (height > 0xffff) {
				height = 0xffff;
			}
			m_preOffsetHeights[index] = (LegoU16) height;
		}
	}
}

// Writes the height offsets to "ModData.hmd" ("ModData.hmd~" while the
// template's flag bit 0 is set and p_usePrimaryFile is FALSE;
// p_usePrimaryFile clears that flag first). Shutdown calls it with FALSE
// when an editor changed the offsets.
// FUNCTION: LEGORACERS2 0x004f6eb0
void TerrainObject::SaveOffsetHeights(LegoBool32 p_usePrimaryFile)
{
	if (p_usePrimaryFile != FALSE) {
		m_alternateOffsetHeights = 0;
	}
	CharBuffer128 path;
	m_directory.CopyPathWithSeparatorTo(path.m_data, "ModData.hmd");
	if (m_alternateOffsetHeights != 0) {
		path.AppendTilde();
	}
	LegoU32 bytes = m_rows * m_columns * sizeof(LegoS16);
	WinFile file(path.m_data, 1, NULL);
#if LR2_SWAP_ON_LOAD
	// The file stays little-endian: swap around the write (the editor keeps
	// using the offsets afterwards).
	SwapArray16(m_offsetHeights, bytes / sizeof(LegoS16));
	file.WriteExact(m_offsetHeights, bytes);
	SwapArray16(m_offsetHeights, bytes / sizeof(LegoS16));
#else
	file.WriteExact(m_offsetHeights, bytes);
#endif
}
