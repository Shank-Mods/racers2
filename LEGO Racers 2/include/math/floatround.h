#ifndef LR2_FLOATROUND_H
#define LR2_FLOATROUND_H

#include "types.h"

// Retail turns floats into integers with an inline helper around `fistp`,
// which rounds in the current FPU mode (to nearest, ties to even, by
// default). A C cast truncates towards zero instead (a call to __ftol), so
// casts give different results for any fraction of a half or more. The
// helper inlines as retail's `fstp [tmp]; fld [tmp]; fistp [result]` and
// gives the function an EBP frame.
inline LegoS32 RoundFloatToInt(LegoFloat p_value)
{
	LegoS32 result;
	__asm {
		fld p_value
		fistp result
	}
	return result;
}

#endif // LR2_FLOATROUND_H
