#ifndef LR2_FLOATPAIR_H
#define LR2_FLOATPAIR_H

#include "types.h"

// Two floats (a screen position or size) set by an inline constructor.
// Retail's file-scope layout pairs have this shape: each gets its own
// start-up routine that stores both values, even when they are constants.
struct FloatPair {
	FloatPair(LegoFloat p_x, LegoFloat p_y)
	{
		m_values[0] = p_x;
		m_values[1] = p_y;
	}

	LegoFloat m_values[2];
};

#endif // LR2_FLOATPAIR_H
