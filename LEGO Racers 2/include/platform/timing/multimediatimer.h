#ifndef LR2_MULTIMEDIATIMER_H
#define LR2_MULTIMEDIATIMER_H

#include "types.h"

#if LR2_PLATFORM_LAYER
// Portable builds: a host-layer periodic timer and named lock
// (docs/platform-layer.md). The callback keeps the multimedia timer's
// signature, so its users do not change.
#include "platform/host/hostthread.h"
#include "platform/host/hostwintypes.h"

typedef HostTimer* MultimediaTimerId;
typedef HostMutex* MultimediaMutex;
typedef void(CALLBACK* MultimediaTimerCallback)(UINT, UINT, DWORD, DWORD, DWORD);
#else
#include <windows.h>
// The SDK multimedia declarations require the Win32 types above.
#include <mmsystem.h>

typedef MMRESULT MultimediaTimerId;
typedef HANDLE MultimediaMutex;
typedef LPTIMECALLBACK MultimediaTimerCallback;
#endif

// Observed WinMM/mutex adapter used by the controller polling service.
// Its library provenance is unresolved; these are descriptive working names.
struct MultimediaTimerService {
	MultimediaTimerService() { m_period = 0; }

	void EndPeriod();
	LegoBool32 CreatePeriodicEvent(MultimediaTimerId* p_event, MultimediaTimerCallback p_callback, UINT p_delay);
	void KillPeriodicEvent(MultimediaTimerId* p_event);
	LegoBool32 CreateNamedMutex(const LegoChar* p_name, MultimediaMutex* p_mutex);
	void CloseMutex(MultimediaMutex* p_mutex);
	MultimediaMutex AcquireNamedMutex(const LegoChar* p_name, LegoBool32 p_wait);
	void ReleaseNamedMutex(MultimediaMutex* p_mutex);

	UINT m_period;
};

extern MultimediaTimerService* g_multimediaTimerService;
LegoBool32 InitializeMultimediaTimerService();
void ShutdownMultimediaTimerService();

#endif // LR2_MULTIMEDIATIMER_H
