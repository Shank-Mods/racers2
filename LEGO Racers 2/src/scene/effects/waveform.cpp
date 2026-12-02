#include "scene/effects/waveform.h"

#include "game/state/gamerandom.h"
#include "memory/memoryheap.h"

#include <math.h>
#include <stddef.h>

// Retail .rdata 0x00533120.
static const LegoFloat c_waveformPi = 3.14159274f;

// Two pi, set by the static initializer at 0x0047ad70.
// GLOBAL: LEGORACERS2 0x00572734
LegoFloat g_waveformTwoPi = c_waveformPi * 2.0f;

static Waveform* __fastcall DestroyWaveform(Waveform* p_wave, void*, LegoU32 p_flags);
LegoFloat __fastcall EvaluateSineWaveform(Waveform* p_wave, void*, LegoFloat p_time);
static LegoFloat __fastcall PeekSineWaveform(Waveform* p_wave, void*, LegoFloat p_ahead);
LegoFloat __fastcall EvaluateHalfTriangleWaveform(Waveform* p_wave, void*, LegoFloat p_time);
static LegoFloat __fastcall PeekHalfTriangleWaveform(Waveform* p_wave, void*, LegoFloat p_ahead);
LegoFloat __fastcall EvaluateSquareWaveform(Waveform* p_wave, void*, LegoFloat p_time);
static LegoFloat __fastcall PeekSquareWaveform(Waveform* p_wave, void*, LegoFloat p_ahead);
LegoFloat __fastcall EvaluateRisingWaveform(Waveform* p_wave, void*, LegoFloat p_time);
static LegoFloat __fastcall PeekRisingWaveform(Waveform* p_wave, void*, LegoFloat p_ahead);
LegoFloat __fastcall EvaluateFallingWaveform(Waveform* p_wave, void*, LegoFloat p_time);
static LegoFloat __fastcall PeekFallingWaveform(Waveform* p_wave, void*, LegoFloat p_ahead);
LegoFloat __fastcall EvaluateNoisySineWaveform(Waveform* p_wave, void*, LegoFloat p_time);
static LegoFloat __fastcall PeekNoisySineWaveform(Waveform* p_wave, void*, LegoFloat p_ahead);

// Retail table 0x00533174: the abstract base the destructor leaves behind.
static const WaveformDispatch g_waveformBaseDispatch = {&DestroyWaveform, NULL, NULL};

// Retail table 0x0053312c.
static const WaveformDispatch g_sineWaveformDispatch = {&DestroyWaveform, &EvaluateSineWaveform, &PeekSineWaveform};

// Retail table 0x00533168.
static const WaveformDispatch g_halfTriangleWaveformDispatch = {
	&DestroyWaveform,
	&EvaluateHalfTriangleWaveform,
	&PeekHalfTriangleWaveform
};

// Retail table 0x0053315c.
static const WaveformDispatch g_squareWaveformDispatch = {&DestroyWaveform, &EvaluateSquareWaveform, &PeekSquareWaveform};

// Retail table 0x00533150.
static const WaveformDispatch g_risingWaveformDispatch = {&DestroyWaveform, &EvaluateRisingWaveform, &PeekRisingWaveform};

// Retail table 0x00533144.
static const WaveformDispatch g_fallingWaveformDispatch = {
	&DestroyWaveform,
	&EvaluateFallingWaveform,
	&PeekFallingWaveform
};

// Retail table 0x00533138.
static const WaveformDispatch g_noisySineWaveformDispatch = {
	&DestroyWaveform,
	&EvaluateNoisySineWaveform,
	&PeekNoisySineWaveform
};

// Retail converts through the x87 FPU in its current rounding mode.
static inline LegoS32 RoundWaveformValue(LegoFloat p_value)
{
	LegoS32 result;
	__asm {
		fld p_value
		fistp result
	}
	return result;
}

// Keeps the fractional part of time x frequency + phase. Retail writes this
// out in every Evaluate.
static inline LegoFloat AdvanceWaveformCycle(Waveform* p_wave, LegoFloat p_time)
{
	LegoFloat phase = p_time * p_wave->m_frequency + p_wave->m_phase;
	p_wave->m_cycle = phase -(LegoFloat) RoundWaveformValue(phase - 0.5f);
	return p_wave->m_cycle;
}

// A value in [0, 1) from the game's first float stream (no check of the
// random state's switch, unlike the AI's draws).
static inline LegoFloat NextWaveformRandom()
{
	GameFloatRandom* stream = &GetGameRandomState()->m_floatStreams[0];
	stream->m_frame = stream->m_multiplier * stream->m_frame + stream->m_increment;
	LegoU32 bits = (stream->m_mantissaMask & stream->m_frame) | stream->m_state;
	return *(LegoFloat*) &bits - 1.0f;
}

// Builds the waveform the record's type names; NULL if out of memory.
// STUB: LEGORACERS2 0x0047ad80
Waveform* __cdecl CreateWaveform(const WaveformParameters* p_parameters)
{
	const WaveformDispatch* dispatch;
	switch (p_parameters->m_type) {
	case WaveformParameters::e_halfTriangle:
		dispatch = &g_halfTriangleWaveformDispatch;
		break;
	case WaveformParameters::e_square:
		dispatch = &g_squareWaveformDispatch;
		break;
	case WaveformParameters::e_rising:
		dispatch = &g_risingWaveformDispatch;
		break;
	case WaveformParameters::e_falling:
		dispatch = &g_fallingWaveformDispatch;
		break;
	case WaveformParameters::e_noisySine:
		dispatch = &g_noisySineWaveformDispatch;
		break;
	default:
		dispatch = &g_sineWaveformDispatch;
		break;
	}
	Waveform* wave = (Waveform*) AllocateHeapMemory(sizeof(Waveform));
	if (wave == NULL) {
		return NULL;
	}
	wave->m_base = p_parameters->m_base;
	wave->m_amplitude = p_parameters->m_amplitude;
	wave->m_phase = p_parameters->m_phase;
	wave->m_frequency = p_parameters->m_frequency;
	wave->m_vtable = dispatch;
	return wave;
}

// Slot +0x00 of every waveform table.
// Retail 0x0047aed0 (inside the inventory entry at 0x0047ad80).
static Waveform* __fastcall DestroyWaveform(Waveform* p_wave, void*, LegoU32 p_flags)
{
	p_wave->m_vtable = &g_waveformBaseDispatch;
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_wave);
	}
	return p_wave;
}

// STUB: LEGORACERS2 0x0047aef0
LegoFloat __fastcall EvaluateSineWaveform(Waveform* p_wave, void*, LegoFloat p_time)
{
	LegoFloat cycle = AdvanceWaveformCycle(p_wave, p_time);
	return (LegoFloat) sin(cycle * g_waveformTwoPi) * p_wave->m_amplitude + p_wave->m_base;
}

// Retail 0x0047af30 (inside the inventory entry at 0x0047aef0).
static LegoFloat __fastcall PeekSineWaveform(Waveform* p_wave, void*, LegoFloat p_ahead)
{
	return (LegoFloat) sin((p_ahead + p_wave->m_cycle) * g_waveformTwoPi) * p_wave->m_amplitude + p_wave->m_base;
}

// STUB: LEGORACERS2 0x0047af50
LegoFloat __fastcall EvaluateHalfTriangleWaveform(Waveform* p_wave, void*, LegoFloat p_time)
{
	LegoFloat cycle = AdvanceWaveformCycle(p_wave, p_time);
	if (cycle < 0.5) {
		return (cycle + cycle - 1.0f) * p_wave->m_amplitude + p_wave->m_base;
	}
	return (1.0f - (cycle + cycle)) * p_wave->m_amplitude + p_wave->m_base;
}

// Retail 0x0047afb0 (inside the inventory entry at 0x0047af50).
static LegoFloat __fastcall PeekHalfTriangleWaveform(Waveform* p_wave, void*, LegoFloat p_ahead)
{
	LegoFloat cycle = p_ahead + p_wave->m_cycle;
	if (cycle < 0.5) {
		return (cycle + cycle - 1.0f) * p_wave->m_amplitude + p_wave->m_base;
	}
	return (1.0f - (cycle + cycle)) * p_wave->m_amplitude + p_wave->m_base;
}

// STUB: LEGORACERS2 0x0047aff0
LegoFloat __fastcall EvaluateSquareWaveform(Waveform* p_wave, void*, LegoFloat p_time)
{
	if (AdvanceWaveformCycle(p_wave, p_time) < 0.5f) {
		return -1.0f * p_wave->m_amplitude + p_wave->m_base;
	}
	return 1.0f * p_wave->m_amplitude + p_wave->m_base;
}

// Retail 0x0047b050 (inside the inventory entry at 0x0047aff0).
static LegoFloat __fastcall PeekSquareWaveform(Waveform* p_wave, void*, LegoFloat p_ahead)
{
	if (p_ahead + p_wave->m_cycle < 0.5f) {
		return -1.0f * p_wave->m_amplitude + p_wave->m_base;
	}
	return 1.0f * p_wave->m_amplitude + p_wave->m_base;
}

// STUB: LEGORACERS2 0x0047b090
LegoFloat __fastcall EvaluateRisingWaveform(Waveform* p_wave, void*, LegoFloat p_time)
{
	LegoFloat cycle = AdvanceWaveformCycle(p_wave, p_time);
	return (cycle + cycle - 1.0f) * p_wave->m_amplitude + p_wave->m_base;
}

// Retail 0x0047b0d0 (inside the inventory entry at 0x0047b090).
static LegoFloat __fastcall PeekRisingWaveform(Waveform* p_wave, void*, LegoFloat p_ahead)
{
	LegoFloat cycle = p_ahead + p_wave->m_cycle;
	return (cycle + cycle - 1.0f) * p_wave->m_amplitude + p_wave->m_base;
}

// STUB: LEGORACERS2 0x0047b0f0
LegoFloat __fastcall EvaluateFallingWaveform(Waveform* p_wave, void*, LegoFloat p_time)
{
	LegoFloat cycle = AdvanceWaveformCycle(p_wave, p_time);
	return (1.0f - (cycle + cycle)) * p_wave->m_amplitude + p_wave->m_base;
}

// Retail 0x0047b130 (inside the inventory entry at 0x0047b0f0).
static LegoFloat __fastcall PeekFallingWaveform(Waveform* p_wave, void*, LegoFloat p_ahead)
{
	LegoFloat cycle = p_ahead + p_wave->m_cycle;
	return (1.0f - (cycle + cycle)) * p_wave->m_amplitude + p_wave->m_base;
}

// STUB: LEGORACERS2 0x0047b150
LegoFloat __fastcall EvaluateNoisySineWaveform(Waveform* p_wave, void*, LegoFloat p_time)
{
	LegoFloat cycle = AdvanceWaveformCycle(p_wave, p_time);
	LegoFloat value = (LegoFloat) sin(cycle * g_waveformTwoPi) * p_wave->m_amplitude + p_wave->m_base;
	return NextWaveformRandom() * value;
}

// Retail 0x0047b1c0 (inside the inventory entry at 0x0047b150).
static LegoFloat __fastcall PeekNoisySineWaveform(Waveform* p_wave, void*, LegoFloat p_ahead)
{
	LegoFloat value =
		(LegoFloat) sin((p_ahead + p_wave->m_cycle) * g_waveformTwoPi) * p_wave->m_amplitude + p_wave->m_base;
	return NextWaveformRandom() * value;
}
