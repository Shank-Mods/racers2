#ifndef LR2_LEGOWORLD_H
#define LR2_LEGOWORLD_H

#include "core/strings/charbuffer128.h"
#include "game/objects/gamemanager.h"

// One loaded layer ("Static", "Race", ...), added by LoadWorldLayer.
struct LegoWorldLabel {
	CharBuffer24 m_name;    // 0x00
	LegoU32 m_firstObject;  // 0x18, index into the object list
	LegoU32 m_objectCount;  // 0x1c
	LegoU32 m_selected;     // 0x20, wanted state of mask bit 0xfd
};
DECOMP_SIZE_ASSERT(LegoWorldLabel, 0x24);

// The loaded world (PS2 LegoWorld), stored in GameController +0xdc. Its
// setup reads the saved world file (.wrl) and creates the layer manager.
// LoadWorldLayer then creates the objects of each named layer from the
// records kept here, and InitializeWorldObjects runs their setup.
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
	LegoU32 m_objectCount;         // 0x32e4
	GameObject** m_objectList;     // 0x32e8 "cObject Pointer List"
	GameObject** m_sortedList;     // 0x32ec "cObject Pointer sorted List"
	LegoU32 m_labelCount;          // 0x32f0
	LegoWorldLabel m_labels[10];   // 0x32f4
};
DECOMP_SIZE_ASSERT(LegoWorld, 0x345c);

void __fastcall LoadWorldLayer(LegoWorld* p_world, void*, const CharBuffer24* p_name, LegoU32 p_selected);
void __fastcall InitializeWorldObjects(LegoWorld* p_world, void*, LegoFloat p_progressStart, LegoFloat p_progressEnd);

#endif // LR2_LEGOWORLD_H
