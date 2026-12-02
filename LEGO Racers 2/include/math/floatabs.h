#ifndef LR2_FLOATABS_H
#define LR2_FLOATABS_H

#include "types.h"

// Retail takes most absolute values with an inline helper that clears the
// sign bit through memory (`and reg, 0x7fffffff` on the stored float); fabs
// would use the FPU instruction and give a double.
inline LegoFloat AbsoluteFloat(LegoFloat p_value)
{
	LegoU32 bits = *(LegoU32*) &p_value & 0x7fffffff;
	return *(LegoFloat*) &bits;
}

#endif // LR2_FLOATABS_H
