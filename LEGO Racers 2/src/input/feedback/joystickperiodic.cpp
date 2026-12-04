#include "input/feedback/joystickperiodic.h"

#include "decomp.h"
#include "input/feedback/joystickparams.h"
#include "math/floatround.h"
#include "memory/memoryblock.h"

#include <stddef.h>

namespace
{

struct SineDescriptionStorage {
	DIEFFECT effect;
	DIPERIODIC periodic;
	LONG direction[3];
};

struct EnvelopedSineDescriptionStorage {
	DIEFFECT effect;
	DIPERIODIC periodic;
	DIENVELOPE envelope;
	LONG direction[3];
};

DECOMP_SIZE_ASSERT(SineDescriptionStorage, 0x54);
DECOMP_STATIC_ASSERT(offsetof(SineDescriptionStorage, periodic) == 0x38);
DECOMP_STATIC_ASSERT(offsetof(SineDescriptionStorage, direction) == 0x48);
DECOMP_STATIC_ASSERT(offsetof(EnvelopedSineDescriptionStorage, periodic) == 0x38);
DECOMP_STATIC_ASSERT(offsetof(EnvelopedSineDescriptionStorage, envelope) == 0x48);
DECOMP_STATIC_ASSERT(offsetof(EnvelopedSineDescriptionStorage, direction) == 0x5c);

// GLOBAL: LEGORACERS2 0x006e4774
static SineDescriptionStorage g_sineDescription;
// GLOBAL: LEGORACERS2 0x006e4570
static EnvelopedSineDescriptionStorage g_envelopedSineDescription;

// Retail reaches each descriptor through a pointer global, followed by its
// first-use flag.
// GLOBAL: LEGORACERS2 0x0054b124
static DIEFFECT* g_sineEffect = &g_sineDescription.effect;
// GLOBAL: LEGORACERS2 0x0054b128
static LegoU32 g_sineDescriptionNeedsInitialization = TRUE;
// GLOBAL: LEGORACERS2 0x0054b12c
static DIEFFECT* g_envelopedSineEffect = &g_envelopedSineDescription.effect;
// GLOBAL: LEGORACERS2 0x0054b130
static LegoU32 g_envelopedSineDescriptionNeedsInitialization = TRUE;

inline LegoFloat ClampSineFrequency(LegoFloat p_frequency)
{
	return p_frequency > 300.0f ? 300.0f : (p_frequency < 1.0f ? 1.0f : p_frequency);
}

inline LegoS32 RoundUsingCurrentFpuMode(LegoFloat p_value)
{
	LegoS32 result;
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

} // namespace

// STUB: LEGORACERS2 0x004ed030
DIEFFECT* BuildSineDescription(LegoU32 p_axes, LegoFloat p_frequency, LegoFloat p_magnitude)
{
	static DIPERIODIC* periodic = (DIPERIODIC*) (g_sineEffect + 1);
	static LONG* direction = (LONG*) (periodic + 1);
	if (g_sineDescriptionNeedsInitialization != FALSE) {
		g_sineDescriptionNeedsInitialization = FALSE;
		ZeroMemoryBlock(g_sineEffect, sizeof(DIEFFECT));
		g_sineEffect->dwSize = sizeof(DIEFFECT);
		g_sineEffect->dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
		g_sineEffect->dwDuration = INFINITE;
		g_sineEffect->dwSamplePeriod = 0;
		g_sineEffect->dwGain = DI_FFNOMINALMAX;
		g_sineEffect->dwTriggerButton = DIEB_NOTRIGGER;
		g_sineEffect->dwTriggerRepeatInterval = 0;
		g_sineEffect->rglDirection = direction;
		g_sineEffect->rgdwAxes = g_forceFeedbackAxisOffsets;
		g_sineEffect->cAxes = p_axes;
		g_sineEffect->lpEnvelope = NULL;
		g_sineEffect->dwStartDelay = 0;
		g_sineEffect->lpvTypeSpecificParams = periodic;
		g_sineEffect->cbTypeSpecificParams = sizeof(DIPERIODIC);
		direction[2] = 1;
		direction[1] = 1;
		direction[0] = 1;
		FillMemoryBlock(periodic, 0, sizeof(DIPERIODIC));
		periodic->dwPeriod = 0;
		periodic->dwMagnitude = 0;
		periodic->lOffset = 0;
		periodic->dwPhase = 0;
	}

	LegoFloat frequency = ClampSineFrequency(p_frequency);
	periodic->dwPeriod = RoundUsingCurrentFpuMode(((1.0f / frequency) * 1000.0f) * 10000.0f);
	periodic->dwMagnitude = RoundUsingCurrentFpuMode(p_magnitude * 10000.0f);
	return g_sineEffect;
}

// STUB: LEGORACERS2 0x004ed250
DIEFFECT* BuildEnvelopedSineDescription(
	LegoU32 p_axes,
	LegoFloat p_frequency,
	LegoFloat p_magnitude,
	LegoFloat p_duration
)
{
	static DIPERIODIC* periodic = (DIPERIODIC*) (g_envelopedSineEffect + 1);
	static DIENVELOPE* envelope = (DIENVELOPE*) (periodic + 1);
	static LONG* direction = (LONG*) (envelope + 1);
	if (g_envelopedSineDescriptionNeedsInitialization != 0) {
		g_envelopedSineDescriptionNeedsInitialization = FALSE;
		ZeroMemoryBlock(g_envelopedSineEffect, sizeof(DIEFFECT));
		g_envelopedSineEffect->dwSize = sizeof(DIEFFECT);
		g_envelopedSineEffect->dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
		g_envelopedSineEffect->dwDuration = INFINITE;
		g_envelopedSineEffect->dwSamplePeriod = 0;
		g_envelopedSineEffect->dwGain = DI_FFNOMINALMAX;
		g_envelopedSineEffect->dwTriggerButton = DIEB_NOTRIGGER;
		g_envelopedSineEffect->dwTriggerRepeatInterval = 0;
		g_envelopedSineEffect->rglDirection = direction;
		g_envelopedSineEffect->rgdwAxes = g_forceFeedbackAxisOffsets;
		g_envelopedSineEffect->cAxes = p_axes;
		g_envelopedSineEffect->dwStartDelay = 0;
		g_envelopedSineEffect->lpEnvelope = NULL;
		g_envelopedSineEffect->lpvTypeSpecificParams = periodic;
		g_envelopedSineEffect->cbTypeSpecificParams = sizeof(DIPERIODIC);
		direction[2] = 1;
		direction[1] = 1;
		direction[0] = 1;
		FillMemoryBlock(periodic, 0, sizeof(DIPERIODIC));
		periodic->dwPeriod = 0;
		periodic->dwMagnitude = 0;
		periodic->lOffset = 0;
		periodic->dwPhase = 0;
		g_envelopedSineEffect->lpEnvelope = envelope;
		envelope->dwSize = sizeof(DIENVELOPE);
		envelope->dwAttackLevel = 100;
		envelope->dwAttackTime = 100000;
		envelope->dwFadeTime = 300000;
		envelope->dwFadeLevel = 100;
	}

	LegoFloat duration = p_duration;
	LegoFloat frequency;
	duration *= 1000000.0f;
	frequency = ClampSineFrequency(p_frequency);
	periodic->dwPeriod = RoundUsingCurrentFpuMode(((1.0f / frequency) * 1000.0f) * 10000.0f);
	periodic->dwMagnitude = RoundUsingCurrentFpuMode(p_magnitude * 10000.0f);
	g_envelopedSineEffect->dwDuration = RoundUsingCurrentFpuMode(duration);
	envelope->dwAttackTime = RoundUsingCurrentFpuMode(duration * 0.2f);
	envelope->dwFadeTime = RoundUsingCurrentFpuMode(duration * 0.33333334f);
	return g_envelopedSineEffect;
}
