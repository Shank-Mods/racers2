// Host layer, Windows backend (docs/platform-layer.md): the same Win32 calls,
// with the same arguments, that the retail-matching build makes directly.
// Only compiled into portable builds (LR2_PLATFORM_LAYER) on Windows.
#include "platform/host/hostclock.h"
#include "platform/host/hostfile.h"
#include "platform/host/hostthread.h"

#if LR2_PLATFORM_LAYER && LR2_HOST_WIN32

#include <stdlib.h>
#include <string.h>
#include <windows.h>
// The multimedia timer declarations need the Win32 types above.
#include <mmsystem.h>

// VC6's Win32 headers do not consistently declare this optional Shell API.
// The test hooks' "/savedir" redirects this import (core/debug/forktesthooks.cpp),
// so the user folder must keep coming from it.
extern "C" __declspec(dllimport) long WINAPI
SHGetFolderPathA(HWND p_owner, int p_folder, HANDLE p_token, DWORD p_flags, LPSTR p_path);

// Clock.

LegoU32 HostReadMilliseconds()
{
	return timeGetTime();
}

HostU64 HostReadCounter()
{
	LARGE_INTEGER counter;
	QueryPerformanceCounter(&counter);
	return (HostU64) counter.QuadPart;
}

HostU64 HostReadCounterFrequency()
{
	LARGE_INTEGER frequency;
	if (!QueryPerformanceFrequency(&frequency)) {
		return 0;
	}
	return (HostU64) frequency.QuadPart;
}

void HostSleep(LegoU32 p_milliseconds)
{
	Sleep(p_milliseconds);
}

void HostSetHighPriority(LegoBool32 p_high)
{
	SetPriorityClass(GetCurrentProcess(), p_high ? HIGH_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS);
}

LegoBool32 HostGetTimerPeriodRange(LegoU32* p_minimum, LegoU32* p_maximum)
{
	TIMECAPS capabilities;
	if (timeGetDevCaps(&capabilities, sizeof(capabilities)) != TIMERR_NOERROR) {
		return FALSE;
	}
	*p_minimum = capabilities.wPeriodMin;
	*p_maximum = capabilities.wPeriodMax;
	return TRUE;
}

LegoBool32 HostBeginTimerPeriod(LegoU32 p_milliseconds)
{
	return timeBeginPeriod(p_milliseconds) == TIMERR_NOERROR;
}

void HostEndTimerPeriod(LegoU32 p_milliseconds)
{
	timeEndPeriod(p_milliseconds);
}

// Threads.

struct HostThread {
	HANDLE m_handle;
	HostThreadEntry m_entry;
	void* m_user;
};

static DWORD WINAPI HostThreadStart(LPVOID p_parameter)
{
	HostThread* thread = (HostThread*) p_parameter;
	return thread->m_entry(thread->m_user);
}

HostThread* HostCreateThread(HostThreadEntry p_entry, void* p_user, LegoS32 p_priority)
{
	HostThread* thread = (HostThread*) malloc(sizeof(HostThread));
	if (thread == NULL) {
		return NULL;
	}
	thread->m_entry = p_entry;
	thread->m_user = p_user;
	DWORD id;
	thread->m_handle = CreateThread(NULL, 0, HostThreadStart, thread, 0, &id);
	if (thread->m_handle == NULL) {
		free(thread);
		return NULL;
	}
	if (p_priority == e_hostThreadPriorityHighest) {
		SetThreadPriority(thread->m_handle, THREAD_PRIORITY_HIGHEST);
	}
	return thread;
}

void HostJoinThread(HostThread* p_thread)
{
	if (p_thread == NULL) {
		return;
	}
	WaitForSingleObject(p_thread->m_handle, INFINITE);
	CloseHandle(p_thread->m_handle);
	free(p_thread);
}

// Locks.

struct HostMutex {
	CRITICAL_SECTION m_section;
};

HostMutex* HostCreateMutex()
{
	HostMutex* mutex = (HostMutex*) malloc(sizeof(HostMutex));
	if (mutex != NULL) {
		InitializeCriticalSection(&mutex->m_section);
	}
	return mutex;
}

void HostDestroyMutex(HostMutex* p_mutex)
{
	if (p_mutex != NULL) {
		DeleteCriticalSection(&p_mutex->m_section);
		free(p_mutex);
	}
}

void HostLockMutex(HostMutex* p_mutex)
{
	EnterCriticalSection(&p_mutex->m_section);
}

void HostUnlockMutex(HostMutex* p_mutex)
{
	LeaveCriticalSection(&p_mutex->m_section);
}

// Named locks: Win32 mutex handles, made exactly as retail makes them
// (MultimediaTimerService, 0x004f4b60-0x004f4c00).

HostMutex* HostCreateNamedMutex(const LegoChar* p_name)
{
	return (HostMutex*) CreateMutexA(NULL, FALSE, p_name);
}

HostMutex* HostOpenAndLockNamedMutex(const LegoChar* p_name, LegoBool32 p_wait)
{
	HANDLE mutex = OpenMutexA(MUTEX_ALL_ACCESS, FALSE, p_name);
	if (mutex != NULL) {
		DWORD timeout = p_wait != FALSE ? INFINITE : 0;
		if (WaitForSingleObject(mutex, timeout) != WAIT_OBJECT_0) {
			// Retail releases the mutex it failed to take (harmless: fails).
			ReleaseMutex(mutex);
			CloseHandle(mutex);
			return NULL;
		}
	}
	return (HostMutex*) mutex;
}

void HostUnlockAndCloseNamedMutex(HostMutex* p_mutex)
{
	if (p_mutex != NULL) {
		ReleaseMutex((HANDLE) p_mutex);
		CloseHandle((HANDLE) p_mutex);
	}
}

void HostCloseNamedMutex(HostMutex* p_mutex)
{
	if (p_mutex != NULL) {
		CloseHandle((HANDLE) p_mutex);
	}
}

// Events: auto-reset Win32 events.

HostEvent* HostCreateEvent()
{
	return (HostEvent*) CreateEventA(NULL, FALSE, FALSE, NULL);
}

void HostDestroyEvent(HostEvent* p_event)
{
	if (p_event != NULL) {
		CloseHandle((HANDLE) p_event);
	}
}

void HostSignalEvent(HostEvent* p_event)
{
	SetEvent((HANDLE) p_event);
}

LegoBool32 HostWaitEvent(HostEvent* p_event, LegoU32 p_milliseconds)
{
	return WaitForSingleObject((HANDLE) p_event, p_milliseconds) == WAIT_OBJECT_0;
}

// Atomics.

LegoS32 HostAtomicExchange(volatile LegoS32* p_value, LegoS32 p_new)
{
	return InterlockedExchange((LONG*) p_value, p_new);
}

LegoS32 HostAtomicIncrement(volatile LegoS32* p_value)
{
	return InterlockedIncrement((LONG*) p_value);
}

LegoS32 HostAtomicDecrement(volatile LegoS32* p_value)
{
	return InterlockedDecrement((LONG*) p_value);
}

// Periodic timers: Windows multimedia timers, as retail.

struct HostTimer {
	MMRESULT m_id;
	HostTimerCallback m_callback;
	void* m_user;
};

static void CALLBACK HostTimerProc(UINT, UINT, DWORD p_user, DWORD, DWORD)
{
	HostTimer* timer = (HostTimer*) p_user;
	timer->m_callback(timer->m_user);
}

HostTimer* HostStartPeriodicTimer(LegoU32 p_period, LegoU32 p_resolution, HostTimerCallback p_callback, void* p_user)
{
	HostTimer* timer = (HostTimer*) malloc(sizeof(HostTimer));
	if (timer == NULL) {
		return NULL;
	}
	timer->m_callback = p_callback;
	timer->m_user = p_user;
	timer->m_id = timeSetEvent(p_period, p_resolution, (LPTIMECALLBACK) HostTimerProc, (DWORD) timer, TIME_PERIODIC);
	if (timer->m_id == 0) {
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
	timeKillEvent(p_timer->m_id);
	free(p_timer);
}

// Files: the Win32 handle is the HostFile pointer.

HostFile* HostOpenFile(const LegoChar* p_path, LegoS32 p_mode, LegoS32* p_status)
{
	HANDLE handle;
	switch (p_mode) {
	case e_hostFileRead:
		handle = CreateFileA(
			p_path,
			GENERIC_READ,
			FILE_SHARE_READ,
			NULL,
			OPEN_EXISTING,
			FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
			NULL
		);
		break;
	case e_hostFileReadExclusive:
		handle = CreateFileA(
			p_path,
			GENERIC_READ,
			0,
			NULL,
			OPEN_EXISTING,
			FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
			NULL
		);
		break;
	case e_hostFileCreateAlways:
		handle = CreateFileA(p_path, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
		break;
	case e_hostFileOpenAlways:
		handle = CreateFileA(p_path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
		break;
	default:
		handle = INVALID_HANDLE_VALUE;
		SetLastError(ERROR_INVALID_PARAMETER);
		break;
	}
	if (handle == INVALID_HANDLE_VALUE) {
		if (p_status != NULL) {
			*p_status = GetLastError() == ERROR_LOCK_VIOLATION ? e_hostFileLocked : e_hostFileFailed;
		}
		return NULL;
	}
	if (p_status != NULL) {
		*p_status = e_hostFileOk;
	}
	return (HostFile*) handle;
}

void HostCloseFile(HostFile* p_file)
{
	if (p_file != NULL) {
		CloseHandle((HANDLE) p_file);
	}
}

LegoBool32 HostReadFile(HostFile* p_file, void* p_buffer, LegoU32 p_bytes, LegoU32* p_done)
{
	DWORD done = 0;
	BOOL result = ReadFile((HANDLE) p_file, p_buffer, p_bytes, &done, NULL);
	*p_done = done;
	return result != FALSE;
}

LegoBool32 HostWriteFile(HostFile* p_file, const void* p_buffer, LegoU32 p_bytes, LegoU32* p_done)
{
	DWORD done = 0;
	BOOL result = WriteFile((HANDLE) p_file, p_buffer, p_bytes, &done, NULL);
	*p_done = done;
	return result != FALSE;
}

LegoU32 HostSeekFile(HostFile* p_file, LegoS32 p_offset, LegoS32 p_origin)
{
	DWORD method = p_origin == e_hostSeekEnd ? FILE_END : p_origin == e_hostSeekCurrent ? FILE_CURRENT : FILE_BEGIN;
	return SetFilePointer((HANDLE) p_file, p_offset, NULL, method);
}

LegoU32 HostGetFileSize(HostFile* p_file)
{
	return GetFileSize((HANDLE) p_file, NULL);
}

LegoBool32 HostPathExists(const LegoChar* p_path)
{
	WIN32_FIND_DATAA findData;
	HANDLE handle = FindFirstFileA(p_path, &findData);
	if (handle == INVALID_HANDLE_VALUE) {
		return FALSE;
	}
	FindClose(handle);
	return TRUE;
}

void HostCreateDirectory(const LegoChar* p_path)
{
	CreateDirectoryA(p_path, NULL);
}

LegoS32 HostGetDriveKind(const LegoChar* p_path)
{
	UINT type;
	if (p_path == NULL) {
		type = GetDriveTypeA(NULL);
	}
	else {
		// The drive root: the path's first three characters ("C:\").
		LegoChar root[4];
		memcpy(root, p_path, 3);
		root[3] = '\0';
		type = GetDriveTypeA(root);
	}
	switch (type) {
	case DRIVE_REMOVABLE:
		return e_hostDriveRemovable;
	case DRIVE_FIXED:
		return e_hostDriveFixed;
	case DRIVE_REMOTE:
		return e_hostDriveRemote;
	case DRIVE_CDROM:
		return e_hostDriveOptical;
	case DRIVE_RAMDISK:
		return e_hostDriveRamDisk;
	default:
		return e_hostDriveUnknown;
	}
}

void HostGetUserDocumentsPath(LegoChar* p_path)
{
	// CSIDL_PERSONAL | CSIDL_FLAG_CREATE, as retail (0x0040a7d0).
	SHGetFolderPathA(NULL, 0x8005, NULL, 0, p_path);
}

LegoU32 HostGetTempPath(LegoChar* p_path, LegoU32 p_size)
{
	return GetTempPathA(p_size, p_path);
}

#endif // LR2_PLATFORM_LAYER && LR2_HOST_WIN32
