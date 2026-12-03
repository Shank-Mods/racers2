// Self-test of the host platform layer (docs/platform-layer.md), one backend
// at a time, outside the game. Prints one line per check and "host self-test:
// N failed" at the end (exit status = failures).
//
// Windows, VC6 (from the repository root, with VC98\Bin on PATH and INCLUDE/LIB
// set as tools/build.py sets them):
//   cl /nologo /O2 /MT /DLR2_PORTABLE /DWIN32 /I"LEGO Racers 2\include" /Iutil
//      tools\fork\hostselftest.cpp "LEGO Racers 2\src\platform\host\hostwin32.cpp"
//      winmm.lib shfolder.lib /Fe<scratch>\hostselftest.exe
// Linux / macOS:
//   g++ -DLR2_PORTABLE -I"LEGO Racers 2/include" -Iutil -Iport/include
//      tools/fork/hostselftest.cpp "LEGO Racers 2/src/platform/host/"host{posix,stdiofile}.cpp
//      -lpthread -o /tmp/hostselftest
// Run it with the working folder set to a scratch folder: it leaves an empty
// "hostselftest-dir" there.
// The settings file (platform/host/hostsettings.h): add
// "LEGO Racers 2/src/platform/host/hostsettingsfile.cpp" and, on Windows,
// /DLR2_HOST_SETTINGS_FILE=1, and set LR2_SETTINGS_FILE to a scratch file
// (it is created and deleted); without the variable those checks are skipped.
#include "platform/host/hostclock.h"
#include "platform/host/hostfile.h"
#include "platform/host/hostsettings.h"
#include "platform/host/hostthread.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;

static void Check(const char* p_what, int p_ok)
{
	printf("%s  %s\n", p_ok ? "ok  " : "FAIL", p_what);
	if (!p_ok) {
		++g_failures;
	}
}

static volatile LegoS32 g_ticks = 0;
static void CountTick(void* p_user)
{
	HostAtomicIncrement((volatile LegoS32*) p_user);
}

static HostEvent* g_event;
static volatile LegoS32 g_threadRan = 0;
static LegoU32 ThreadBody(void* p_user)
{
	HostAtomicExchange(&g_threadRan, (LegoS32) (size_t) p_user);
	HostSignalEvent(g_event);
	return 0;
}

int main()
{
	// Clock.
	LegoU32 start = HostReadMilliseconds();
	HostU64 counterStart = HostReadCounter();
	HostSleep(50);
	LegoU32 elapsed = HostReadMilliseconds() - start;
	HostU64 frequency = HostReadCounterFrequency();
	Check("sleep 50 ms takes 45-500 ms", elapsed >= 45 && elapsed < 500);
	Check("counter has a frequency", frequency != 0);
	if (frequency != 0) {
		HostU64 ticks = HostReadCounter() - counterStart;
		LegoU32 counterMs = (LegoU32) (ticks * 1000 / frequency);
		Check("counter agrees with milliseconds (+-20 ms)", counterMs + 20 >= elapsed && counterMs <= elapsed + 20);
	}
	LegoU32 minimum = 0, maximum = 0;
	Check("timer period range", HostGetTimerPeriodRange(&minimum, &maximum) && minimum <= maximum);

	// Threads, events, atomics.
	g_event = HostCreateEvent();
	HostThread* thread = HostCreateThread(ThreadBody, (void*) 7, e_hostThreadPriorityHighest);
	Check("thread created", thread != NULL);
	Check("event signalled by the thread", HostWaitEvent(g_event, 2000));
	HostJoinThread(thread);
	Check("thread ran with its argument", g_threadRan == 7);
	Check("event auto-resets (times out)", !HostWaitEvent(g_event, 10));
	HostDestroyEvent(g_event);
	volatile LegoS32 value = 5;
	Check("exchange returns the old value", HostAtomicExchange(&value, 9) == 5 && value == 9);
	Check("increment returns the new value", HostAtomicIncrement(&value) == 10);
	Check("decrement returns the new value", HostAtomicDecrement(&value) == 9);

	HostMutex* mutex = HostCreateMutex();
	HostLockMutex(mutex);
	HostLockMutex(mutex); // recursive
	HostUnlockMutex(mutex);
	HostUnlockMutex(mutex);
	HostDestroyMutex(mutex);
	Check("recursive lock", 1);

	// Named locks, as the input poll uses them.
	const char* name = "LR2HostSelfTestMutex";
	Check("open of a missing named lock fails", HostOpenAndLockNamedMutex(name, FALSE) == NULL);
	HostMutex* named = HostCreateNamedMutex(name);
	Check("named lock created", named != NULL);
	HostMutex* held = HostOpenAndLockNamedMutex(name, FALSE);
	Check("named lock taken", held != NULL);
	HostUnlockAndCloseNamedMutex(held);
	HostCloseNamedMutex(named);

	// Periodic timer: 20 ms for about 300 ms.
	volatile LegoS32 ticks = 0;
	HostBeginTimerPeriod(minimum > 5 ? minimum : 5);
	HostTimer* timer = HostStartPeriodicTimer(20, 5, CountTick, (void*) &ticks);
	Check("timer started", timer != NULL);
	HostSleep(300);
	HostStopTimer(timer);
	LegoS32 counted = ticks;
	HostSleep(60);
	HostEndTimerPeriod(minimum > 5 ? minimum : 5);
	printf("      (timer ticks in 300 ms: %d)\n", (int) counted);
	Check("timer ticked 8-20 times", counted >= 8 && counted <= 20);
	Check("timer stopped", ticks == counted);

	// Files, with the game's backslash paths.
	HostCreateDirectory("hostselftest-dir");
	Check("folder exists", HostPathExists("hostselftest-dir"));
	const char* path = "hostselftest-dir\\Test.bin";
	LegoS32 status = -1;
	HostFile* file = HostOpenFile(path, e_hostFileCreateAlways, &status);
	Check("create", file != NULL && status == e_hostFileOk);
	LegoU32 done = 0;
	Check("write 10 bytes", HostWriteFile(file, "0123456789", 10, &done) && done == 10);
	Check("size 10", HostGetFileSize(file) == 10);
	Check("seek to 4", HostSeekFile(file, 4, e_hostSeekBegin) == 4);
	char buffer[16];
	memset(buffer, 0, sizeof(buffer));
	Check("read 3", HostReadFile(file, buffer, 3, &done) && done == 3 && memcmp(buffer, "456", 3) == 0);
	Check("seek -2 from the end", HostSeekFile(file, -2, e_hostSeekEnd) == 8);
	Check("seek +1 from here", HostSeekFile(file, 1, e_hostSeekCurrent) == 9);
	HostCloseFile(file);

	file = HostOpenFile("HOSTSELFTEST-DIR\\test.BIN", e_hostFileRead, &status); // case-insensitive names
	Check("reopen read-only, other case", file != NULL);
	if (file != NULL) {
		Check("read at end gives what is left", HostReadFile(file, buffer, 16, &done) && done == 10);
		HostCloseFile(file);
	}
	file = HostOpenFile(path, e_hostFileOpenAlways, &status);
	Check("open-always keeps the contents", file != NULL && HostGetFileSize(file) == 10);
	HostCloseFile(file);
	Check("missing file fails", HostOpenFile("hostselftest-dir\\missing", e_hostFileRead, &status) == NULL &&
									status == e_hostFileFailed);
	Check("missing path does not exist", !HostPathExists("hostselftest-dir\\missing"));
	remove("hostselftest-dir/Test.bin");
	remove("hostselftest-dir\\Test.bin");

	char folder[HOST_MAX_PATH];
	folder[0] = '\0';
	HostGetUserDocumentsPath(folder);
	printf("      (documents: %s)\n", folder);
	Check("documents folder exists", folder[0] != '\0' && HostPathExists(folder));
	LegoU32 length = HostGetTempPath(folder, sizeof(folder));
	printf("      (temp: %s)\n", folder);
	Check("temp folder ends with a separator", length > 0 && (folder[length - 1] == '\\' || folder[length - 1] == '/'));
	printf("      (drive kind of the current folder: %d)\n", (int) HostGetDriveKind(NULL));

#if LR2_HOST_SETTINGS_FILE
	// The settings file (stage 2). Only with $LR2_SETTINGS_FILE set, so the
	// test never writes the user's own settings.ini.
	const char* settingsFile = getenv("LR2_SETTINGS_FILE");
	if (settingsFile != NULL && settingsFile[0] != '\0') {
		remove(settingsFile);
		const char* user = "Software\\LEGO media\\games\\LEGO Racers 2";
		const char* options = "Software\\Attention To Detail\\Rendering Options";
		LegoBool32 existed = TRUE;
		HostSettings* settings = HostOpenSettings(e_hostSettingsUser, user, &existed);
		LegoU32 number = 0;
		Check("settings: new group did not exist", settings != NULL && !existed);
		Check("settings: missing value", !HostReadSettingNumber(settings, "Language", &number));
		HostWriteSettingNumber(settings, "Language", 3);
		HostCloseSettings(settings);
		settings = HostOpenSettings(e_hostSettingsUser, user, &existed);
		Check("settings: group exists after a write", existed);
		Check("settings: number read back", HostReadSettingNumber(settings, "language", &number) && number == 3);
		HostCloseSettings(settings);
		settings = HostOpenSettings(e_hostSettingsMachine, options, &existed);
		Check("settings: other group is new", !existed);
		HostWriteSettingNumber(settings, "VSync", 1);
		HostWriteSettingNumber(settings, "Dithering", 0);
		HostCloseSettings(settings);
		settings = HostOpenSettings(e_hostSettingsUser, user, NULL);
		HostWriteSettingNumber(settings, "Language", 5);
		Check("settings: number replaced", HostReadSettingNumber(settings, "Language", &number) && number == 5);
		HostCloseSettings(settings);
		settings = HostOpenSettings(e_hostSettingsMachine, options, NULL);
		Check(
			"settings: second group kept",
			HostReadSettingNumber(settings, "VSYNC", &number) && number == 1 &&
				HostReadSettingNumber(settings, "Dithering", &number) && number == 0
		);
		Check("settings: machine and user groups differ", !HostReadSettingNumber(settings, "Language", &number));
		HostCloseSettings(settings);

		FILE* text = fopen(settingsFile, "ab");
		if (text != NULL) {
			fputs("\r\n[HKLM\\SOFTWARE\\LEGO media\\games\\LEGO Racers 2]\r\n  CDpath = D:\\lr2\r\n", text);
			fclose(text);
		}
		settings = HostOpenSettings(e_hostSettingsMachine, "SOFTWARE\\LEGO media\\games\\LEGO Racers 2", &existed);
		char path[16];
		LegoU32 bytes = sizeof(path);
		Check("settings: hand-written group found", existed);
		Check(
			"settings: string read (spaces, CRLF)",
			HostReadSettingString(settings, "CDpath", path, &bytes) && strcmp(path, "D:\\lr2") == 0 && bytes == 7
		);
		bytes = 4;
		Check("settings: string too long fails", !HostReadSettingString(settings, "CDpath", path, &bytes));
		HostCloseSettings(settings);
		settings = HostOpenSettings(e_hostSettingsUser, user, NULL);
		Check("settings: earlier group intact", HostReadSettingNumber(settings, "Language", &number) && number == 5);
		HostCloseSettings(settings);
		remove(settingsFile);
	}
	else {
		printf("      (settings file not tested: set LR2_SETTINGS_FILE to a scratch file)\n");
	}
#endif

	printf("host self-test: %d failed\n", g_failures);
	return g_failures;
}
