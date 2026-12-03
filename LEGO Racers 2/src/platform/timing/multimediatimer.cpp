#include "platform/timing/multimediatimer.h"

#if LR2_PLATFORM_LAYER
#include "platform/host/hostclock.h"
#endif

// Cleared by its start-up routine (marker in core/runtime/staticinitializers.h).
// GLOBAL: LEGORACERS2 0x006e4e64
static MultimediaTimerService g_multimediaTimerStorage;

// GLOBAL: LEGORACERS2 0x006e4e6c
MultimediaTimerService* g_multimediaTimerService = NULL;

// STUB: LEGORACERS2 0x004f4a40
LegoBool32 InitializeMultimediaTimerService()
{
	if (g_multimediaTimerService != NULL) {
		return TRUE;
	}
	g_multimediaTimerService = &g_multimediaTimerStorage;
#if LR2_PLATFORM_LAYER
	LegoU32 minimum;
	LegoU32 maximum;
	if (!HostGetTimerPeriodRange(&minimum, &maximum)) {
		return FALSE;
	}
	UINT period = minimum;
	if (period <= 5) {
		period = 5;
	}
	if (period >= maximum) {
		period = maximum;
	}
	g_multimediaTimerStorage.m_period = period;
	if (!HostBeginTimerPeriod(period)) {
		g_multimediaTimerStorage.m_period = 0;
		return FALSE;
	}
	return TRUE;
#else
	TIMECAPS capabilities;
	if (timeGetDevCaps(&capabilities, sizeof(capabilities)) != TIMERR_NOERROR) {
		return FALSE;
	}
	UINT period = capabilities.wPeriodMin;
	if (period <= 5) {
		period = 5;
	}
	if (period >= capabilities.wPeriodMax) {
		period = capabilities.wPeriodMax;
	}
	g_multimediaTimerStorage.m_period = period;
	if (timeBeginPeriod(period) != TIMERR_NOERROR) {
		g_multimediaTimerStorage.m_period = 0;
		return FALSE;
	}
	return TRUE;
#endif
}

// FUNCTION: LEGORACERS2 0x004f4ad0
void ShutdownMultimediaTimerService()
{
	if (g_multimediaTimerService != NULL) {
		g_multimediaTimerService->EndPeriod();
		g_multimediaTimerService = NULL;
	}
}

// FUNCTION: LEGORACERS2 0x004f4af0
void MultimediaTimerService::EndPeriod()
{
	if (m_period != 0) {
#if LR2_PLATFORM_LAYER
		HostEndTimerPeriod(m_period);
#else
		timeEndPeriod(m_period);
#endif
		m_period = 0;
	}
}

#if LR2_PLATFORM_LAYER
// Portable builds: the same service on the host layer. The host timer calls
// a plain function with one pointer; each running timer's slot holds the
// game's multimedia-style callback.
struct MultimediaTimerSlot {
	MultimediaTimerCallback m_callback;
	HostTimer* m_timer;
};
static MultimediaTimerSlot g_multimediaTimerSlots[4];

static void RunMultimediaTimerCallback(void* p_slot)
{
	MultimediaTimerSlot* slot = (MultimediaTimerSlot*) p_slot;
	slot->m_callback(0, 0, 0, 0, 0);
}

LegoBool32 MultimediaTimerService::CreatePeriodicEvent(
	MultimediaTimerId* p_event,
	MultimediaTimerCallback p_callback,
	UINT p_delay
)
{
	*p_event = NULL;
	for (LegoU32 i = 0; i < sizeof(g_multimediaTimerSlots) / sizeof(g_multimediaTimerSlots[0]); ++i) {
		MultimediaTimerSlot* slot = &g_multimediaTimerSlots[i];
		if (slot->m_callback == NULL) {
			slot->m_callback = p_callback;
			slot->m_timer = HostStartPeriodicTimer(p_delay, m_period, RunMultimediaTimerCallback, slot);
			if (slot->m_timer == NULL) {
				slot->m_callback = NULL;
				return FALSE;
			}
			*p_event = slot->m_timer;
			return TRUE;
		}
	}
	return FALSE;
}

void MultimediaTimerService::KillPeriodicEvent(MultimediaTimerId* p_event)
{
	if (*p_event != NULL) {
		HostStopTimer(*p_event);
		for (LegoU32 i = 0; i < sizeof(g_multimediaTimerSlots) / sizeof(g_multimediaTimerSlots[0]); ++i) {
			if (g_multimediaTimerSlots[i].m_timer == *p_event) {
				g_multimediaTimerSlots[i].m_timer = NULL;
				g_multimediaTimerSlots[i].m_callback = NULL;
			}
		}
		*p_event = NULL;
	}
}

LegoBool32 MultimediaTimerService::CreateNamedMutex(const LegoChar* p_name, MultimediaMutex* p_mutex)
{
	MultimediaMutex mutex = HostCreateNamedMutex(p_name);
	*p_mutex = mutex;
	return mutex != NULL;
}

void MultimediaTimerService::CloseMutex(MultimediaMutex* p_mutex)
{
	HostCloseNamedMutex(*p_mutex);
	*p_mutex = NULL;
}

MultimediaMutex MultimediaTimerService::AcquireNamedMutex(const LegoChar* p_name, LegoBool32 p_wait)
{
	return HostOpenAndLockNamedMutex(p_name, p_wait);
}

void MultimediaTimerService::ReleaseNamedMutex(MultimediaMutex* p_mutex)
{
	if (*p_mutex != NULL) {
		HostUnlockAndCloseNamedMutex(*p_mutex);
		*p_mutex = NULL;
	}
}
#else
// FUNCTION: LEGORACERS2 0x004f4b10
LegoBool32 MultimediaTimerService::CreatePeriodicEvent(
	MultimediaTimerId* p_event,
	MultimediaTimerCallback p_callback,
	UINT p_delay
)
{
	MMRESULT event = timeSetEvent(p_delay, m_period, p_callback, 0, TIME_PERIODIC);
	*p_event = event;
	return event != 0;
}

// FUNCTION: LEGORACERS2 0x004f4b40
void MultimediaTimerService::KillPeriodicEvent(MultimediaTimerId* p_event)
{
	if (*p_event != 0) {
		timeKillEvent(*p_event);
		*p_event = 0;
	}
}

// FUNCTION: LEGORACERS2 0x004f4b60
LegoBool32 MultimediaTimerService::CreateNamedMutex(const LegoChar* p_name, MultimediaMutex* p_mutex)
{
	HANDLE mutex = CreateMutex(NULL, FALSE, p_name);
	*p_mutex = mutex;
	return mutex != NULL;
}

// FUNCTION: LEGORACERS2 0x004f4b90
void MultimediaTimerService::CloseMutex(MultimediaMutex* p_mutex)
{
	if (*p_mutex != NULL) {
		CloseHandle(*p_mutex);
	}
	*p_mutex = NULL;
}

// STUB: LEGORACERS2 0x004f4bb0
MultimediaMutex MultimediaTimerService::AcquireNamedMutex(const LegoChar* p_name, LegoBool32 p_wait)
{
	HANDLE mutex = OpenMutex(MUTEX_ALL_ACCESS, FALSE, p_name);
	if (mutex != NULL) {
		DWORD timeout = p_wait != FALSE ? INFINITE : 0;
		if (WaitForSingleObject(mutex, timeout) != WAIT_OBJECT_0) {
			ReleaseMutex(mutex);
			CloseHandle(mutex);
			return NULL;
		}
	}
	return mutex;
}

// FUNCTION: LEGORACERS2 0x004f4c00
void MultimediaTimerService::ReleaseNamedMutex(MultimediaMutex* p_mutex)
{
	if (*p_mutex != NULL) {
		ReleaseMutex(*p_mutex);
		CloseHandle(*p_mutex);
		*p_mutex = NULL;
	}
}
#endif
