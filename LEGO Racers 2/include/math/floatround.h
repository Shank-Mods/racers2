#ifndef LR2_FLOATROUND_H
#define LR2_FLOATROUND_H

#include "types.h"

#if !LR2_MSVC_X86_TRICKS
#include <math.h>

// Portable equivalent of x87 `fistp` in the game's FPU mode: round to the
// nearest integer, halfway cases to the even one (2.5 -> 2, 3.5 -> 4,
// -2.5 -> -2). The game never changes the rounding mode
// (InitializeRendererFloatingPoint only lowers the precision). Values outside
// the 32-bit range and NaN give 0x80000000, the x87 "integer indefinite"
// that fistp stores when the invalid-operation exception is masked. The
// fraction is exact for any double below 2^52, so no precision is lost.
inline LegoS32 RoundToNearestEvenInt(double p_value)
{
	double rounded = floor(p_value);
	double fraction = p_value - rounded;
	if (fraction > 0.5 || (fraction == 0.5 && fmod(rounded, 2.0) != 0.0)) {
		rounded += 1.0;
	}
	if (!(rounded >= -2147483648.0 && rounded <= 2147483647.0)) {
		return (LegoS32) 0x80000000;
	}
	return (LegoS32) rounded;
}
#endif

// Retail turns floats into integers with an inline helper around `fistp`,
// which rounds in the current FPU mode (to nearest, ties to even, by
// default). A C cast truncates towards zero instead (a call to __ftol), so
// casts give different results for any fraction of a half or more. The
// helper inlines as retail's `fstp [tmp]; fld [tmp]; fistp [result]` and
// gives the function an EBP frame.
inline LegoS32 RoundFloatToInt(LegoFloat p_value)
{
#if LR2_MSVC_X86_TRICKS
	LegoS32 result;
	__asm {
		fld p_value
		fistp result
	}
	return result;
#else
	return RoundToNearestEvenInt(p_value);
#endif
}

#endif // LR2_FLOATROUND_H
