#ifndef LR2_WAVEFORM_H
#define LR2_WAVEFORM_H

#include "decomp.h"
#include "types.h"

// A periodic signal: base + amplitude x shape(cycle), where the cycle is the
// fractional part of time x frequency + phase. cLaser uses one for its
// brightness or its sweep. Built by CreateWaveform from a WaveformParameters
// record; the shape comes from the record's type.
struct WaveformParameters {
	enum {
		e_sine = 0,      // any type other than 1 to 5
		e_halfTriangle = 1, // 2c - 1 below the half cycle, then 1 - 2c (never above 0)
		e_square = 2,    // -1 for the first half cycle, then 1
		e_rising = 3,    // 2c - 1
		e_falling = 4,   // 1 - 2c
		e_noisySine = 5  // the sine times a random factor in [0, 1)
	};

	LegoS32 m_type;        // 0x00
	LegoFloat m_base;      // 0x04
	LegoFloat m_amplitude; // 0x08
	LegoFloat m_phase;     // 0x0c, in cycles
	LegoFloat m_frequency; // 0x10, cycles per second
};
DECOMP_SIZE_ASSERT(WaveformParameters, 0x14);

struct Waveform;

// Retail tables 0x00533168 (type 1) to 0x00533138 (type 5), 0x0053312c (sine)
// and the base 0x00533174.
struct WaveformDispatch {
	Waveform*(__fastcall* m_destroy)(Waveform*, void*, LegoU32);         // 0x00
	LegoFloat(__fastcall* m_evaluate)(Waveform*, void*, LegoFloat p_time); // 0x04, also keeps the cycle
	LegoFloat(__fastcall* m_peek)(Waveform*, void*, LegoFloat p_ahead);    // 0x08, at the kept cycle + p_ahead
};

struct Waveform {
	LegoFloat Evaluate(LegoFloat p_time) { return m_vtable->m_evaluate(this, NULL, p_time); }
	void Destroy() { m_vtable->m_destroy(this, NULL, 1); }

	const WaveformDispatch* m_vtable; // 0x00
	LegoFloat m_base;                 // 0x04
	LegoFloat m_amplitude;            // 0x08
	LegoFloat m_phase;                // 0x0c
	LegoFloat m_frequency;            // 0x10
	LegoFloat m_cycle;                // 0x14, 0..1, from the last Evaluate
};
DECOMP_SIZE_ASSERT(Waveform, 0x18);

Waveform* __cdecl CreateWaveform(const WaveformParameters* p_parameters); // 47ad80

#endif // LR2_WAVEFORM_H
