#ifndef LR2_SECONDARYMESSAGEBOX_H
#define LR2_SECONDARYMESSAGEBOX_H

#include "decomp.h"
#include "types.h"

struct GlobalOverlayRecord;

// A centred message of one or two lines (PS2 MessageBox), owned by the
// secondary manager (+0x8c) and also used by the battle and network code.
// A text wider than the maximum width is split over both records.
struct SecondaryMessageBox {
	SecondaryMessageBox* Construct();                                                        // 0x004239f0
	void Close();                                                                            // 0x00423a00
	void Show(LegoU32 p_stringIndex, const LegoFloat* p_position, LegoFloat p_maximumWidth); // 0x00423a30

	GlobalOverlayRecord* m_records[2];
};
DECOMP_SIZE_ASSERT(SecondaryMessageBox, 0x08);

#endif
