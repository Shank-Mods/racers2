#include "platform/system/platformfpu.h"

#include "types.h"

// GLOBAL: LEGORACERS2 0x006843ac
static LegoU16 g_savedFloatingPointControl = 0;

// x87 control registers and FINIT have no equivalent portable C++ operation.
// Use the actual hardware instructions here, not byte-encoded function bodies.
// STUB: LEGORACERS2 0x004e7b10
void InitializeRendererFloatingPoint()
{
#if LR2_MSVC_X86_TRICKS
	LegoU16 controlWord;
	// clang-format off
	__asm {
		finit
		fstcw controlWord
	}
	// clang-format on
	controlWord &= 0xfcff;
	// clang-format off
	__asm {
		fldcw controlWord
		fwait
	}
	// clang-format on
#else
	// Portable: nothing to do. The x87 precision control has no equivalent
	// on SSE or PowerPC, where float arithmetic is already single precision.
#endif
}

// FUNCTION: LEGORACERS2 0x004e7b30
void SaveFloatingPointControl()
{
#if LR2_MSVC_X86_TRICKS
	__asm { fstcw g_savedFloatingPointControl }
#else
	(void) g_savedFloatingPointControl;
#endif
}

// FUNCTION: LEGORACERS2 0x004e7b40
void RestoreFloatingPointControl()
{
#if LR2_MSVC_X86_TRICKS
	__asm { fldcw g_savedFloatingPointControl }
#else
	(void) g_savedFloatingPointControl;
#endif
}
