// Host layer, POSIX backend (docs/platform-layer.md): Linux, macOS and other
// Unix systems. Clock from CLOCK_MONOTONIC, threads, locks and events from
// POSIX threads, periodic timers as a thread. Files: hoststdiofile.cpp.
#include "platform/host/hostclock.h"
#include "platform/host/hostthread.h"

#if LR2_PLATFORM_LAYER && LR2_HOST_POSIX

#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

// Clock.

static HostU64 HostReadNanoseconds()
{
	struct timespec now;
#if defined(CLOCK_MONOTONIC)
	clock_gettime(CLOCK_MONOTONIC, &now);
#else
	clock_gettime(CLOCK_REALTIME, &now);
#endif
	return (HostU64) now.tv_sec * 1000000000u + (HostU64) now.tv_nsec;
}

LegoU32 HostReadMilliseconds()
{
	return (LegoU32) (HostReadNanoseconds() / 1000000u);
}

HostU64 HostReadCounter()
{
	return HostReadNanoseconds();
}

HostU64 HostReadCounterFrequency()
{
	return 1000000000u;
}

static void HostSleepNanoseconds(HostU64 p_nanoseconds)
{
	struct timespec wait;
	wait.tv_sec = (time_t) (p_nanoseconds / 1000000000u);
	wait.tv_nsec = (long) (p_nanoseconds % 1000000000u);
	while (nanosleep(&wait, &wait) != 0 && errno == EINTR) {
	}
}

void HostSleep(LegoU32 p_milliseconds)
{
	if (p_milliseconds == 0) {
		sched_yield();
		return;
	}
	HostSleepNanoseconds((HostU64) p_milliseconds * 1000000u);
}

void HostSetHighPriority(LegoBool32 p_high)
{
	// Raising priority needs privileges on most Unix systems; the clock
	// calibration works without it.
	(void) p_high;
}

LegoBool32 HostGetTimerPeriodRange(LegoU32* p_minimum, LegoU32* p_maximum)
{
	*p_minimum = 1;
	*p_maximum = 1000000;
	return TRUE;
}

LegoBool32 HostBeginTimerPeriod(LegoU32 p_milliseconds)
{
	(void) p_milliseconds; // the system timer is already fine-grained
	return TRUE;
}

void HostEndTimerPeriod(LegoU32 p_milliseconds)
{
	(void) p_milliseconds;
}

// Threads.

struct HostThread {
	pthread_t m_thread;
	HostThreadEntry m_entry;
	void* m_user;
};

static void* HostThreadStart(void* p_parameter)
{
	HostThread* thread = (HostThread*) p_parameter;
	thread->m_entry(thread->m_user);
	return NULL;
}

HostThread* HostCreateThread(HostThreadEntry p_entry, void* p_user, LegoS32 p_priority)
{
	// Priorities: ordinary users may not raise them on Linux; the audio
	// thread's work is short and wakes on an event, so the default is used.
	(void) p_priority;
	HostThread* thread = (HostThread*) malloc(sizeof(HostThread));
	if (thread == NULL) {
		return NULL;
	}
	thread->m_entry = p_entry;
	thread->m_user = p_user;
	if (pthread_create(&thread->m_thread, NULL, HostThreadStart, thread) != 0) {
		free(thread);
		return NULL;
	}
	return thread;
}

void HostJoinThread(HostThread* p_thread)
{
	if (p_thread == NULL) {
		return;
	}
	pthread_join(p_thread->m_thread, NULL);
	free(p_thread);
}

// Locks: recursive, like Win32 mutexes and critical sections.

struct HostMutex {
	pthread_mutex_t m_mutex;
};

static void HostInitializeMutex(HostMutex* p_mutex)
{
	pthread_mutexattr_t attributes;
	pthread_mutexattr_init(&attributes);
	pthread_mutexattr_settype(&attributes, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&p_mutex->m_mutex, &attributes);
	pthread_mutexattr_destroy(&attributes);
}

HostMutex* HostCreateMutex()
{
	HostMutex* mutex = (HostMutex*) malloc(sizeof(HostMutex));
	if (mutex != NULL) {
		HostInitializeMutex(mutex);
	}
	return mutex;
}

void HostDestroyMutex(HostMutex* p_mutex)
{
	if (p_mutex != NULL) {
		pthread_mutex_destroy(&p_mutex->m_mutex);
		free(p_mutex);
	}
}

void HostLockMutex(HostMutex* p_mutex)
{
	pthread_mutex_lock(&p_mutex->m_mutex);
}

void HostUnlockMutex(HostMutex* p_mutex)
{
	pthread_mutex_unlock(&p_mutex->m_mutex);
}

// Named locks, known only inside this process: a small table of names with
// a count of open handles each.

struct HostNamedMutex {
	HostMutex m_lock; // first, so a HostNamedMutex* is also its HostMutex*
	LegoChar m_name[64];
	LegoS32 m_references;
};

#define HOST_NAMED_MUTEX_COUNT 16
static HostNamedMutex g_hostNamedMutexes[HOST_NAMED_MUTEX_COUNT];
static pthread_mutex_t g_hostNamedMutexTable = PTHREAD_MUTEX_INITIALIZER;

static HostNamedMutex* HostFindNamedMutex(const LegoChar* p_name)
{
	for (LegoS32 i = 0; i < HOST_NAMED_MUTEX_COUNT; ++i) {
		HostNamedMutex* entry = &g_hostNamedMutexes[i];
		if (entry->m_references > 0 && strcmp(entry->m_name, p_name) == 0) {
			return entry;
		}
	}
	return NULL;
}

HostMutex* HostCreateNamedMutex(const LegoChar* p_name)
{
	pthread_mutex_lock(&g_hostNamedMutexTable);
	HostNamedMutex* entry = HostFindNamedMutex(p_name);
	if (entry == NULL) {
		for (LegoS32 i = 0; i < HOST_NAMED_MUTEX_COUNT; ++i) {
			if (g_hostNamedMutexes[i].m_references == 0) {
				entry = &g_hostNamedMutexes[i];
				HostInitializeMutex(&entry->m_lock);
				strncpy(entry->m_name, p_name, sizeof(entry->m_name) - 1);
				entry->m_name[sizeof(entry->m_name) - 1] = '\0';
				break;
			}
		}
	}
	if (entry != NULL) {
		++entry->m_references;
	}
	pthread_mutex_unlock(&g_hostNamedMutexTable);
	return entry != NULL ? &entry->m_lock : NULL;
}

void HostCloseNamedMutex(HostMutex* p_mutex)
{
	if (p_mutex == NULL) {
		return;
	}
	HostNamedMutex* entry = (HostNamedMutex*) p_mutex;
	pthread_mutex_lock(&g_hostNamedMutexTable);
	if (--entry->m_references == 0) {
		pthread_mutex_destroy(&entry->m_lock.m_mutex);
		entry->m_name[0] = '\0';
	}
	pthread_mutex_unlock(&g_hostNamedMutexTable);
}

HostMutex* HostOpenAndLockNamedMutex(const LegoChar* p_name, LegoBool32 p_wait)
{
	pthread_mutex_lock(&g_hostNamedMutexTable);
	HostNamedMutex* entry = HostFindNamedMutex(p_name);
	if (entry != NULL) {
		++entry->m_references;
	}
	pthread_mutex_unlock(&g_hostNamedMutexTable);
	if (entry == NULL) {
		return NULL;
	}
	if (p_wait) {
		pthread_mutex_lock(&entry->m_lock.m_mutex);
	}
	else if (pthread_mutex_trylock(&entry->m_lock.m_mutex) != 0) {
		HostCloseNamedMutex(&entry->m_lock);
		return NULL;
	}
	return &entry->m_lock;
}

void HostUnlockAndCloseNamedMutex(HostMutex* p_mutex)
{
	if (p_mutex != NULL) {
		pthread_mutex_unlock(&p_mutex->m_mutex);
		HostCloseNamedMutex(p_mutex);
	}
}

// Events: a flag under a lock, with a condition to wait on.

struct HostEvent {
	pthread_mutex_t m_mutex;
	pthread_cond_t m_condition;
	LegoS32 m_signalled;
};

HostEvent* HostCreateEvent()
{
	HostEvent* event = (HostEvent*) malloc(sizeof(HostEvent));
	if (event != NULL) {
		pthread_mutex_init(&event->m_mutex, NULL);
		pthread_cond_init(&event->m_condition, NULL);
		event->m_signalled = 0;
	}
	return event;
}

void HostDestroyEvent(HostEvent* p_event)
{
	if (p_event != NULL) {
		pthread_cond_destroy(&p_event->m_condition);
		pthread_mutex_destroy(&p_event->m_mutex);
		free(p_event);
	}
}

void HostSignalEvent(HostEvent* p_event)
{
	pthread_mutex_lock(&p_event->m_mutex);
	p_event->m_signalled = 1;
	pthread_cond_signal(&p_event->m_condition);
	pthread_mutex_unlock(&p_event->m_mutex);
}

LegoBool32 HostWaitEvent(HostEvent* p_event, LegoU32 p_milliseconds)
{
	struct timespec deadline;
	if (p_milliseconds != 0xffffffff) {
		struct timeval now;
		gettimeofday(&now, NULL);
		HostU64 nanoseconds = (HostU64) now.tv_usec * 1000u + (HostU64) p_milliseconds * 1000000u;
		deadline.tv_sec = now.tv_sec + (time_t) (nanoseconds / 1000000000u);
		deadline.tv_nsec = (long) (nanoseconds % 1000000000u);
	}
	pthread_mutex_lock(&p_event->m_mutex);
	while (p_event->m_signalled == 0) {
		if (p_milliseconds == 0xffffffff) {
			pthread_cond_wait(&p_event->m_condition, &p_event->m_mutex);
		}
		else if (pthread_cond_timedwait(&p_event->m_condition, &p_event->m_mutex, &deadline) == ETIMEDOUT) {
			break;
		}
	}
	LegoBool32 signalled = p_event->m_signalled != 0;
	p_event->m_signalled = 0; // auto-reset
	pthread_mutex_unlock(&p_event->m_mutex);
	return signalled;
}

// Atomics (GCC and Clang built-ins, full barriers but for Exchange, which
// is an acquire barrier; enough for the game's flags and counters).

LegoS32 HostAtomicExchange(volatile LegoS32* p_value, LegoS32 p_new)
{
	__sync_synchronize();
	return __sync_lock_test_and_set(p_value, p_new);
}

LegoS32 HostAtomicIncrement(volatile LegoS32* p_value)
{
	return __sync_add_and_fetch(p_value, 1);
}

LegoS32 HostAtomicDecrement(volatile LegoS32* p_value)
{
	return __sync_sub_and_fetch(p_value, 1);
}

// Periodic timers: a thread that sleeps until each next due time.

struct HostTimer {
	HostThread* m_thread;
	HostTimerCallback m_callback;
	void* m_user;
	LegoU32 m_period;
	volatile LegoS32 m_stop;
};

static LegoU32 HostRunTimer(void* p_user)
{
	HostTimer* timer = (HostTimer*) p_user;
	HostU64 period = (HostU64) timer->m_period * 1000000u;
	HostU64 due = HostReadNanoseconds() + period;
	while (timer->m_stop == 0) {
		HostU64 now = HostReadNanoseconds();
		if (now < due) {
			HostSleepNanoseconds(due - now);
			continue;
		}
		timer->m_callback(timer->m_user);
		due += period;
		if (HostReadNanoseconds() > due + period) {
			due = HostReadNanoseconds() + period; // fell behind: do not catch up in a burst
		}
	}
	return 0;
}

HostTimer* HostStartPeriodicTimer(LegoU32 p_period, LegoU32 p_resolution, HostTimerCallback p_callback, void* p_user)
{
	(void) p_resolution;
	HostTimer* timer = (HostTimer*) malloc(sizeof(HostTimer));
	if (timer == NULL) {
		return NULL;
	}
	timer->m_callback = p_callback;
	timer->m_user = p_user;
	timer->m_period = p_period != 0 ? p_period : 1;
	timer->m_stop = 0;
	timer->m_thread = HostCreateThread(HostRunTimer, timer, e_hostThreadPriorityHighest);
	if (timer->m_thread == NULL) {
		free(timer);
		return NULL;
	}
	return timer;
}

void HostStopTimer(HostTimer* p_timer)
{
	if (p_timer == NULL) {
		return;
	}
	HostAtomicExchange(&p_timer->m_stop, 1);
	HostJoinThread(p_timer->m_thread);
	free(p_timer);
}

#endif // LR2_PLATFORM_LAYER && LR2_HOST_POSIX
