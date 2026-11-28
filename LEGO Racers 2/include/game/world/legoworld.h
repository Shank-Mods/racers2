#ifndef LR2_LEGOWORLD_H
#define LR2_LEGOWORLD_H

#include "core/strings/charbuffer128.h"
#include "game/objects/gamemanager.h"

// One labelled entry; the label routine at 0x0049b190 fills these.
struct LegoWorldLabel {
	CharBuffer24 m_name; // 0x00
	LegoU32 m_unk0x18[3];
};
DECOMP_SIZE_ASSERT(LegoWorldLabel, 0x24);

// The loaded world (PS2 LegoWorld), stored in GameController +0xdc. Its
// setup reads the saved world file (.wrl) and creates the layer manager,
// which builds the rest of the world from the records kept here.
//
// A .wrl file is an 8-byte header followed by object records:
//   +0x00  unknown    +0x04  class name    +0x20  size of the data
//   +0x24  data: a GameObjectTemplate (flags, name, second name) and the
//          class's own fields
struct LegoWorld : public GameObject {
	LegoWorld(const CharBuffer128* p_path);

	CharBuffer128 m_path;         // 0x58
	LegoU8* m_records;             // 0xd8 kept records, copied out of the file
	LegoU32 m_recordCount;         // 0xdc
	LegoU8* m_recordTable[3200];   // 0xe0
	GameObject* m_layerManager;    // 0x32e0
	LegoU32 m_unk0x32e4;           // 0x32e4
	GameObject** m_objectList;     // 0x32e8 "cObject Pointer List"
	GameObject** m_sortedList;     // 0x32ec "cObject Pointer sorted List"
	LegoU32 m_unk0x32f0;           // 0x32f0
	LegoWorldLabel m_labels[10];   // 0x32f4
};
DECOMP_SIZE_ASSERT(LegoWorld, 0x345c);

#endif // LR2_LEGOWORLD_H
