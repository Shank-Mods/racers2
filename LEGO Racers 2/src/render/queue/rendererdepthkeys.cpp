#include "game/objects/gameobjectrenderprep.h"
#include "math/floatround.h"
#include "render/models/modelrendering.h"

#include <string.h>

// PS2 cRenderer::GetZOrder(const Vector*).
// FUNCTION: LEGORACERS2 0x004bdf00
LegoS32 DisplayRenderer::GetZOrder(const Vector3* p_point)
{
	return GetZOrder(DecompThiscallFunction(&GetGameObjectViewDepth, g_unk0x00679ef0, p_point));
}

// PS2 cRenderer::GetZOrder(float).
// STUB: LEGORACERS2 0x004bdf30
LegoS32 DisplayRenderer::GetZOrder(LegoFloat p_depth)
{
	LegoU32 bits;
	memcpy(&bits, &p_depth, sizeof(bits));
	if ((bits & 0x80000000) != 0) {
		return 0;
	}
	LegoFloat value = 8192.0f - (8192.0f - p_depth) * (8192.0f - p_depth) * (8192.0f - p_depth) * (8192.0f - p_depth) *
									1.8189894035458565e-12f;
	LegoS32 result;
	// Retail uses FISTP under the current FPU rounding mode, rather than FTOL.
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld value
		fistp result
	}
#else
	result = RoundToNearestEvenInt(value);
#endif
	return result;
}
