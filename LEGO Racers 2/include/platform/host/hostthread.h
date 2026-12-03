#ifndef LR2_HOSTTHREAD_H
#define LR2_HOSTTHREAD_H

// Host layer: threads, locks, events, atomics and periodic timers
// (docs/platform-layer.md). Replaces CreateThread, CreateMutex/OpenMutex,
// CreateEvent, Interlocked* and timeSetEvent.
//
// The handles are opaque. On the generic backend (no threads) creating a
// thread or timer fails (NULL) and locks always succeed.

#include "platform/host/hostconfig.h"

struct HostThread;
struct HostMutex;
struct HostEvent;
struct HostTimer;

// Threads.
typedef LegoU32 (*HostThreadEntry)(void* p_user);
enum HostThreadPriority {
	e_hostThreadPriorityNormal = 0,
	e_hostThreadPriorityHighest = 1, // THREAD_PRIORITY_HIGHEST: audio streaming
};
HostThread* HostCreateThread(HostThreadEntry p_entry, void* p_user, LegoS32 p_priority);
// Waits for the thread to return, then frees the handle.
void HostJoinThread(HostThread* p_thread);

// Recursive locks owned by the locking thread (a Win32 mutex or critical
// section).
HostMutex* HostCreateMutex();
void HostDestroyMutex(HostMutex* p_mutex);
void HostLockMutex(HostMutex* p_mutex);
void HostUnlockMutex(HostMutex* p_mutex);

// Named locks: retail finds the input poll lock by name ("ATDControlInter-
// facePollMutex"). On Windows they are system-wide Win32 mutexes made
// through the CreateMutexA/OpenMutexA imports (so the test hooks'
// per-process renaming still applies); elsewhere the names are local to the
// process. Create makes the lock (unowned) or opens an existing one.
// OpenAndLock opens an existing lock and takes it, waiting when p_wait is
// TRUE; NULL when there is no lock of that name or it is busy.
// UnlockAndClose releases a lock taken by OpenAndLock; Close drops a handle
// from Create.
HostMutex* HostCreateNamedMutex(const LegoChar* p_name);
HostMutex* HostOpenAndLockNamedMutex(const LegoChar* p_name, LegoBool32 p_wait);
void HostUnlockAndCloseNamedMutex(HostMutex* p_mutex);
void HostCloseNamedMutex(HostMutex* p_mutex);

// Auto-reset events (one waiter wakes per signal).
HostEvent* HostCreateEvent();
void HostDestroyEvent(HostEvent* p_event);
void HostSignalEvent(HostEvent* p_event);
// TRUE when signalled, FALSE after p_milliseconds (0xffffffff: wait for ever).
LegoBool32 HostWaitEvent(HostEvent* p_event, LegoU32 p_milliseconds);

// Atomic operations on 32-bit words shared between threads; each returns
// the previous value (Exchange) or the new value (Increment, Decrement),
// as InterlockedExchange/Increment/Decrement do.
LegoS32 HostAtomicExchange(volatile LegoS32* p_value, LegoS32 p_new);
LegoS32 HostAtomicIncrement(volatile LegoS32* p_value);
LegoS32 HostAtomicDecrement(volatile LegoS32* p_value);

// Periodic timers: p_callback runs on a timer thread every p_period
// milliseconds, the first time after p_period milliseconds (timeSetEvent
// with TIME_PERIODIC; p_resolution is its accuracy hint). Stop waits until
// a running callback has returned.
typedef void (*HostTimerCallback)(void* p_user);
HostTimer* HostStartPeriodicTimer(LegoU32 p_period, LegoU32 p_resolution, HostTimerCallback p_callback, void* p_user);
void HostStopTimer(HostTimer* p_timer);

#endif // LR2_HOSTTHREAD_H
