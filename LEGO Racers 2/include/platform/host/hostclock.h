#ifndef LR2_HOSTCLOCK_H
#define LR2_HOSTCLOCK_H

// Host layer: time (docs/platform-layer.md). Replaces timeGetTime,
// QueryPerformanceCounter/Frequency, rdtsc, Sleep, SetPriorityClass and
// the multimedia timer resolution calls.

#include "platform/host/hostconfig.h"

// Milliseconds from an arbitrary start, wrapping at 2^32 (timeGetTime).
LegoU32 HostReadMilliseconds();

// A steady high-resolution counter (QueryPerformanceCounter). The game's
// SystemClock measures its rate itself, so any monotonic counter works.
HostU64 HostReadCounter();

// Counter ticks per second, or 0 when the system has no such counter
// (the game then calibrates against HostReadMilliseconds, as retail does).
HostU64 HostReadCounterFrequency();

// Gives up the processor for at least p_milliseconds (Sleep; 0 = yield).
void HostSleep(LegoU32 p_milliseconds);

// Raises (TRUE) or restores (FALSE) the process's scheduling priority, so
// that the start-up clock calibration is not interrupted (SetPriorityClass).
// Does nothing where it is not available.
void HostSetHighPriority(LegoBool32 p_high);

// Timer resolution (timeGetDevCaps/timeBeginPeriod/timeEndPeriod): the
// shortest and longest supported periodic timer periods in milliseconds;
// FALSE when timers are not available at all.
LegoBool32 HostGetTimerPeriodRange(LegoU32* p_minimum, LegoU32* p_maximum);
LegoBool32 HostBeginTimerPeriod(LegoU32 p_milliseconds);
void HostEndTimerPeriod(LegoU32 p_milliseconds);

#endif // LR2_HOSTCLOCK_H
