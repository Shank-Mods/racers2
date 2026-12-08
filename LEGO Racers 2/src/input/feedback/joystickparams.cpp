#include "input/feedback/joystickparams.h"

#include "decomp.h"
#include "math/floatround.h"
#include "memory/memoryblock.h"

#include <math.h>
#include <stddef.h>

DECOMP_SIZE_ASSERT(DIEFFECT, 0x38);
DECOMP_SIZE_ASSERT(DICONDITION, 0x18);
DECOMP_SIZE_ASSERT(DIENVELOPE, 0x14);

// GLOBAL: LEGORACERS2 0x0054b0fc
DWORD g_forceFeedbackAxisOffsets[2] = {0, 4};

struct ConstantForceDescription {
	DIEFFECT effect;
	DICONSTANTFORCE force;
	LONG direction[2];
};
struct ConditionDescription {
	DIEFFECT effect;
	DICONDITION condition;
	LONG direction[2];
};
struct EnvelopedConstantDescription {
	DIEFFECT effect;
	DICONSTANTFORCE force;
	DIENVELOPE envelope;
	LONG direction[2];
};
DECOMP_STATIC_ASSERT(offsetof(ConstantForceDescription, force) == 0x38);
DECOMP_STATIC_ASSERT(offsetof(ConstantForceDescription, direction) == 0x3c);
DECOMP_STATIC_ASSERT(offsetof(ConditionDescription, condition) == 0x38);
DECOMP_STATIC_ASSERT(offsetof(ConditionDescription, direction) == 0x50);
DECOMP_STATIC_ASSERT(offsetof(EnvelopedConstantDescription, force) == 0x38);
DECOMP_STATIC_ASSERT(offsetof(EnvelopedConstantDescription, envelope) == 0x3c);
DECOMP_STATIC_ASSERT(offsetof(EnvelopedConstantDescription, direction) == 0x50);

// Persistent retail workspaces. Each builder reaches its storage through a
// pointer global (followed by its first-use flag); the descriptor is cleared
// only on first use, and callers and DirectInput receive pointers into this
// stable storage.
// GLOBAL: LEGORACERS2 0x006e45e0
static ConstantForceDescription g_constantDescription;
// GLOBAL: LEGORACERS2 0x006e46b8
static ConditionDescription g_springDescription;
// GLOBAL: LEGORACERS2 0x006e463c
static ConditionDescription g_frictionDescription;
// GLOBAL: LEGORACERS2 0x006e4714
static EnvelopedConstantDescription g_envelopedConstantDescription;

// GLOBAL: LEGORACERS2 0x0054b104
static DIEFFECT* g_constantEffect = &g_constantDescription.effect;
// GLOBAL: LEGORACERS2 0x0054b108
static LegoU32 g_constantDescriptionNeedsInit = TRUE;
// GLOBAL: LEGORACERS2 0x0054b10c
static DIEFFECT* g_springEffect = &g_springDescription.effect;
// GLOBAL: LEGORACERS2 0x0054b110
static LegoU32 g_springDescriptionNeedsInit = TRUE;
// GLOBAL: LEGORACERS2 0x0054b114
static DIEFFECT* g_frictionEffect = &g_frictionDescription.effect;
// GLOBAL: LEGORACERS2 0x0054b118
static LegoU32 g_frictionDescriptionNeedsInit = TRUE;
// GLOBAL: LEGORACERS2 0x0054b11c
static DIEFFECT* g_envelopedConstantEffect = &g_envelopedConstantDescription.effect;
// GLOBAL: LEGORACERS2 0x0054b120
static LegoU32 g_envelopedConstantDescriptionNeedsInit = TRUE;

// The argument enforces the original float store/reload before FISTP. A C++
// integer cast would truncate regardless of the active x87 rounding mode.
static inline LONG RoundEffectFloat(LegoFloat p_value)
{
	LONG result;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld p_value
		fistp result
	}
#else
	result = RoundToNearestEvenInt(p_value);
#endif
	return result;
}

static inline void ClampForcePair(LegoFloat& p_x, LegoFloat& p_y)
{
	if (!(p_x >= -0.99f)) {
		p_x = -0.99f;
	}
	else if (p_y > 0.99f) {
		// Retail tests Y here, even though it assigns X.
		p_x = 0.99f;
	}
	if (!(p_y >= -0.99f)) {
		p_y = -0.99f;
	}
	else if (p_y > 0.99f) {
		p_y = 0.99f;
	}
}

// The linker folds this genuine NULL-return body with the existing zero leaf.
// Its original extent stays inventory-only; see joystickparams.h.
// The source helper retains the original caller-cleaned argument layout.
DIEFFECT* BuildSquareDescription(LegoU32, LegoFloat, LegoFloat, LegoFloat)
{
	// This linked retail helper really returns NULL; keep its unsupported path.
	return NULL;
}

// FUNCTION: LEGORACERS2 0x004ec820
DIEFFECT* BuildConstantForceDescription(LegoU32 p_axes, LegoFloat p_x, LegoFloat p_y)
{
	static DICONSTANTFORCE* force = (DICONSTANTFORCE*) (g_constantEffect + 1);
	static LONG* direction = (LONG*) (force + 1);
	ClampForcePair(p_x, p_y);
	if (g_constantDescriptionNeedsInit) {
		g_constantDescriptionNeedsInit = FALSE;
		ZeroMemoryBlock(g_constantEffect, sizeof(DIEFFECT));
		g_constantEffect->dwSize = sizeof(DIEFFECT);
		g_constantEffect->dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
		g_constantEffect->dwDuration = INFINITE;
		g_constantEffect->dwSamplePeriod = 0;
		g_constantEffect->dwGain = DI_FFNOMINALMAX;
		g_constantEffect->dwTriggerButton = DIEB_NOTRIGGER;
		g_constantEffect->dwTriggerRepeatInterval = 0;
		g_constantEffect->lpEnvelope = NULL;
		g_constantEffect->dwStartDelay = 0;
		g_constantEffect->lpvTypeSpecificParams = force;
		g_constantEffect->cbTypeSpecificParams = sizeof(DICONSTANTFORCE);
		g_constantEffect->rgdwAxes = g_forceFeedbackAxisOffsets;
		g_constantEffect->cAxes = 0;
		g_constantEffect->rglDirection = direction;
	}
	// Retail stores cAxes in each branch.
	if (p_axes == 1) {
		g_constantEffect->cAxes = p_axes;
		g_constantEffect->rglDirection[0] = 0;
		force->lMagnitude = RoundEffectFloat(p_x * 10000.0f);
	}
	else {
		g_constantEffect->cAxes = p_axes;
		force->lMagnitude = RoundEffectFloat((LegoFloat) sqrt(p_y * p_y + p_x * p_x) * 10000.0f);
		g_constantEffect->rglDirection[0] = RoundEffectFloat(p_x * 10000.0f);
		g_constantEffect->rglDirection[1] = RoundEffectFloat(p_y * 10000.0f);
	}
	return g_constantEffect;
}

// FUNCTION: LEGORACERS2 0x004eca50
DIEFFECT* BuildSpringDescription(LegoU32 p_axes, LegoFloat p_coefficient)
{
	static DICONDITION* condition = (DICONDITION*) (g_springEffect + 1);
	static LONG* direction = (LONG*) (condition + 1);
	if (g_springDescriptionNeedsInit) {
		g_springDescriptionNeedsInit = FALSE;
		ZeroMemoryBlock(g_springEffect, sizeof(DIEFFECT));
		g_springEffect->dwSize = sizeof(DIEFFECT);
		g_springEffect->dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
		g_springEffect->dwDuration = INFINITE;
		g_springEffect->dwSamplePeriod = 0;
		g_springEffect->dwGain = DI_FFNOMINALMAX;
		g_springEffect->dwTriggerButton = DIEB_NOTRIGGER;
		g_springEffect->dwTriggerRepeatInterval = 0;
		g_springEffect->rglDirection = direction;
		g_springEffect->rgdwAxes = g_forceFeedbackAxisOffsets;
		g_springEffect->cAxes = p_axes;
		g_springEffect->lpEnvelope = NULL;
		g_springEffect->dwStartDelay = 0;
		g_springEffect->lpvTypeSpecificParams = condition;
		g_springEffect->cbTypeSpecificParams = sizeof(DICONDITION);
		condition->lOffset = 0;
		condition->lDeadBand = 0;
		condition->lPositiveCoefficient = 0;
		condition->lNegativeCoefficient = 0;
		condition->dwPositiveSaturation = DI_FFNOMINALMAX;
		condition->dwNegativeSaturation = DI_FFNOMINALMAX;
	}
	condition->lPositiveCoefficient = RoundEffectFloat(p_coefficient * 10000.0f);
	condition->lNegativeCoefficient = RoundEffectFloat(p_coefficient * 10000.0f);
	return g_springEffect;
}

// FUNCTION: LEGORACERS2 0x004ecbe0
DIEFFECT* BuildFrictionDescription(LegoU32 p_axes, LegoFloat p_coefficient)
{
	static DICONDITION* condition = (DICONDITION*) (g_frictionEffect + 1);
	static LONG* direction = (LONG*) (condition + 1);
	if (g_frictionDescriptionNeedsInit) {
		g_frictionDescriptionNeedsInit = FALSE;
		ZeroMemoryBlock(g_frictionEffect, sizeof(DIEFFECT));
		g_frictionEffect->dwSize = sizeof(DIEFFECT);
		g_frictionEffect->dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
		g_frictionEffect->dwDuration = INFINITE;
		g_frictionEffect->dwSamplePeriod = 0;
		g_frictionEffect->dwGain = DI_FFNOMINALMAX;
		g_frictionEffect->dwTriggerButton = DIEB_NOTRIGGER;
		g_frictionEffect->dwTriggerRepeatInterval = 0;
		g_frictionEffect->rglDirection = direction;
		g_frictionEffect->rgdwAxes = g_forceFeedbackAxisOffsets;
		g_frictionEffect->cAxes = p_axes;
		g_frictionEffect->lpEnvelope = NULL;
		g_frictionEffect->dwStartDelay = 0;
		g_frictionEffect->lpvTypeSpecificParams = condition;
		g_frictionEffect->cbTypeSpecificParams = sizeof(DICONDITION);
		condition->lOffset = 0;
		condition->lDeadBand = 0;
		condition->lPositiveCoefficient = 0;
		condition->lNegativeCoefficient = 0;
		condition->dwPositiveSaturation = DI_FFNOMINALMAX;
		condition->dwNegativeSaturation = DI_FFNOMINALMAX;
	}
	condition->lPositiveCoefficient = RoundEffectFloat(p_coefficient * 10000.0f);
	condition->lNegativeCoefficient = RoundEffectFloat(p_coefficient * 10000.0f);
	return g_frictionEffect;
}

// FUNCTION: LEGORACERS2 0x004ecd70
DIEFFECT* BuildEnvelopedConstantDescription(LegoU32 p_axes, LegoFloat p_x, LegoFloat p_y)
{
	static DICONSTANTFORCE* force = (DICONSTANTFORCE*) (g_envelopedConstantEffect + 1);
	static DIENVELOPE* envelope = (DIENVELOPE*) (force + 1);
	static LONG* direction = (LONG*) (envelope + 1);
	ClampForcePair(p_x, p_y);
	if (g_envelopedConstantDescriptionNeedsInit) {
		g_envelopedConstantDescriptionNeedsInit = FALSE;
		ZeroMemoryBlock(g_envelopedConstantEffect, sizeof(DIEFFECT));
		g_envelopedConstantEffect->dwSize = sizeof(DIEFFECT);
		g_envelopedConstantEffect->dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
		g_envelopedConstantEffect->dwDuration = 100000;
		g_envelopedConstantEffect->dwSamplePeriod = 0;
		g_envelopedConstantEffect->dwGain = DI_FFNOMINALMAX;
		g_envelopedConstantEffect->dwTriggerButton = DIEB_NOTRIGGER;
		g_envelopedConstantEffect->dwTriggerRepeatInterval = 0;
		// Retail prepares the envelope below but leaves lpEnvelope NULL.
		g_envelopedConstantEffect->lpEnvelope = NULL;
		g_envelopedConstantEffect->dwStartDelay = 0;
		g_envelopedConstantEffect->lpvTypeSpecificParams = force;
		g_envelopedConstantEffect->cbTypeSpecificParams = sizeof(DICONSTANTFORCE);
		g_envelopedConstantEffect->rgdwAxes = g_forceFeedbackAxisOffsets;
		g_envelopedConstantEffect->cAxes = 0;
		g_envelopedConstantEffect->rglDirection = direction;
		FillMemoryBlock(envelope, 0, sizeof(DIENVELOPE));
		envelope->dwSize = sizeof(DIENVELOPE);
		envelope->dwAttackLevel = 10000;
		envelope->dwAttackTime = 100000;
		envelope->dwFadeTime = 300000;
		envelope->dwFadeLevel = 100;
	}
	// Retail stores cAxes in each branch.
	if (p_axes == 1) {
		g_envelopedConstantEffect->cAxes = p_axes;
		g_envelopedConstantEffect->rglDirection[0] = 0;
		force->lMagnitude = RoundEffectFloat(p_x * 10000.0f);
	}
	else {
		g_envelopedConstantEffect->cAxes = p_axes;
		force->lMagnitude = RoundEffectFloat((LegoFloat) sqrt(p_x * p_x + p_y * p_y) * 10000.0f);
		g_envelopedConstantEffect->rglDirection[0] = RoundEffectFloat(p_x * 10000.0f);
		g_envelopedConstantEffect->rglDirection[1] = RoundEffectFloat(p_y * 10000.0f);
	}
	return g_envelopedConstantEffect;
}
