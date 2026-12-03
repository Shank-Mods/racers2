// Host layer, generic backend (docs/platform-layer.md): only the C library,
// one thread. It lets the game compile for targets that have no backend
// yet (the compile checks in tools/fork/portable_check.py) and is the
// template for a console backend: on the Wii, libogc provides the clock
// (gettime/ticks_to_*), threads (LWP_CreateThread), mutexes (LWP_Mutex*),
// condition variables (LWP_Cond*) and alarms for periodic timers
// (SYS_SetPeriodicAlarm). Files: hoststdiofile.cpp.
#include "platform/host/hostclock.h"
#include "platform/host/hostthread.h"

#if LR2_PLATFORM_LAYER && LR2_HOST_GENERIC

#include <stdlib.h>
#include <time.h>

// Clock: the C library's processor clock (coarse, but steady).

LegoU32 HostReadMilliseconds()
{
	return (LegoU32) ((HostU64) clock() * 1000u / (HostU64) CLOCKS_PER_SEC);
}

HostU64 HostReadCounter()
{
	return (HostU64) clock();
}

HostU64 HostReadCounterFrequency()
{
	return (HostU64) CLOCKS_PER_SEC;
}

void HostSleep(LegoU32 p_milliseconds)
{
	LegoU32 start = HostReadMilliseconds();
	while (HostReadMilliseconds() - start < p_milliseconds) {
	}
}

void HostSetHighPriority(LegoBool32 p_high)
{
	(void) p_high;
}

LegoBool32 HostGetTimerPeriodRange(LegoU32* p_minimum, LegoU32* p_maximum)
{
	(void) p_minimum;
	(void) p_maximum;
	return FALSE; // no timers
}

LegoBool32 HostBeginTimerPeriod(LegoU32 p_milliseconds)
{
	(void) p_milliseconds;
	return FALSE;
}

void HostEndTimerPeriod(LegoU32 p_milliseconds)
{
	(void) p_milliseconds;
}

// Threads: none. Locks and events are plain flags.

HostThread* HostCreateThread(HostThreadEntry p_entry, void* p_user, LegoS32 p_priority)
{
	(void) p_entry;
	(void) p_user;
	(void) p_priority;
	return NULL;
}

void HostJoinThread(HostThread* p_thread)
{
	(void) p_thread;
}

struct HostMutex {
	LegoS32 m_count;
};

HostMutex* HostCreateMutex()
{
	HostMutex* mutex = (HostMutex*) malloc(sizeof(HostMutex));
	if (mutex != NULL) {
		mutex->m_count = 0;
	}
	return mutex;
}

void HostDestroyMutex(HostMutex* p_mutex)
{
	free(p_mutex);
}

void HostLockMutex(HostMutex* p_mutex)
{
	++p_mutex->m_count;
}

void HostUnlockMutex(HostMutex* p_mutex)
{
	--p_mutex->m_count;
}

// One shared stand-in: with one thread, a named lock is always free.
static HostMutex g_hostNamedMutex;

HostMutex* HostCreateNamedMutex(const LegoChar* p_name)
{
	(void) p_name;
	return &g_hostNamedMutex;
}

HostMutex* HostOpenAndLockNamedMutex(const LegoChar* p_name, LegoBool32 p_wait)
{
	(void) p_name;
	(void) p_wait;
	return &g_hostNamedMutex;
}

void HostUnlockAndCloseNamedMutex(HostMutex* p_mutex)
{
	(void) p_mutex;
}

void HostCloseNamedMutex(HostMutex* p_mutex)
{
	(void) p_mutex;
}

struct HostEvent {
	LegoS32 m_signalled;
};

HostEvent* HostCreateEvent()
{
	HostEvent* event = (HostEvent*) malloc(sizeof(HostEvent));
	if (event != NULL) {
		event->m_signalled = 0;
	}
	return event;
}

void HostDestroyEvent(HostEvent* p_event)
{
	free(p_event);
}

void HostSignalEvent(HostEvent* p_event)
{
	p_event->m_signalled = 1;
}

LegoBool32 HostWaitEvent(HostEvent* p_event, LegoU32 p_milliseconds)
{
	(void) p_milliseconds; // nobody else could signal it while we wait
	LegoBool32 signalled = p_event->m_signalled != 0;
	p_event->m_signalled = 0;
	return signalled;
}

LegoS32 HostAtomicExchange(volatile LegoS32* p_value, LegoS32 p_new)
{
	LegoS32 previous = *p_value;
	*p_value = p_new;
	return previous;
}

LegoS32 HostAtomicIncrement(volatile LegoS32* p_value)
{
	return ++*p_value;
}

LegoS32 HostAtomicDecrement(volatile LegoS32* p_value)
{
	return --*p_value;
}

HostTimer* HostStartPeriodicTimer(LegoU32 p_period, LegoU32 p_resolution, HostTimerCallback p_callback, void* p_user)
{
	(void) p_period;
	(void) p_resolution;
	(void) p_callback;
	(void) p_user;
	return NULL;
}

void HostStopTimer(HostTimer* p_timer)
{
	(void) p_timer;
}

#endif // LR2_PLATFORM_LAYER && LR2_HOST_GENERIC
