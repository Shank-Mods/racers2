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
// The input helpers (platform/host/hostinput.h, stage 3: the scancode to DIK
// table and the controller to DIJOYSTATE mapping): add
// "LEGO Racers 2/src/platform/host/hostinputcommon.cpp" and /DHOSTSELFTEST_INPUT
// (on Windows also the DirectX 8 SDK's include folder: the types are
// <dinput.h>'s there).
#include "platform/host/hostclock.h"
#include "platform/host/hostfile.h"
#ifdef HOSTSELFTEST_INPUT
#include "platform/host/hostinput.h"
#endif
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
	Check(
		"missing file fails",
		HostOpenFile("hostselftest-dir\\missing", e_hostFileRead, &status) == NULL && status == e_hostFileFailed
	);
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

#ifdef HOSTSELFTEST_INPUT
	// Keyboard: USB/SDL scancodes to DIK codes.
	{
		LegoBool32 letters = TRUE;
		static const LegoU8 dikLetters[26] = {DIK_A, DIK_B, DIK_C, DIK_D, DIK_E, DIK_F, DIK_G, DIK_H, DIK_I,
											  DIK_J, DIK_K, DIK_L, DIK_M, DIK_N, DIK_O, DIK_P, DIK_Q, DIK_R,
											  DIK_S, DIK_T, DIK_U, DIK_V, DIK_W, DIK_X, DIK_Y, DIK_Z};
		for (LegoU32 i = 0; i < 26; ++i) {
			letters = letters && HostInputUsbKeyToDik(4 + i) == dikLetters[i];
		}
		Check("keys: A-Z", letters);
		Check(
			"keys: 1, 9, 0",
			HostInputUsbKeyToDik(30) == DIK_1 && HostInputUsbKeyToDik(38) == DIK_9 && HostInputUsbKeyToDik(39) == DIK_0
		);
		Check(
			"keys: F1, F10, F12",
			HostInputUsbKeyToDik(58) == DIK_F1 && HostInputUsbKeyToDik(67) == DIK_F10 &&
				HostInputUsbKeyToDik(69) == DIK_F12
		);
		Check(
			"keys: arrows",
			HostInputUsbKeyToDik(82) == DIK_UP && HostInputUsbKeyToDik(81) == DIK_DOWN &&
				HostInputUsbKeyToDik(80) == DIK_LEFT && HostInputUsbKeyToDik(79) == DIK_RIGHT
		);
		Check(
			"keys: Return, Escape, Space, Shift, Ctrl, Alt",
			HostInputUsbKeyToDik(40) == DIK_RETURN && HostInputUsbKeyToDik(41) == DIK_ESCAPE &&
				HostInputUsbKeyToDik(44) == DIK_SPACE && HostInputUsbKeyToDik(225) == DIK_LSHIFT &&
				HostInputUsbKeyToDik(229) == DIK_RSHIFT && HostInputUsbKeyToDik(224) == DIK_LCONTROL &&
				HostInputUsbKeyToDik(228) == DIK_RCONTROL && HostInputUsbKeyToDik(226) == DIK_LMENU &&
				HostInputUsbKeyToDik(230) == DIK_RMENU
		);
		Check(
			"keys: numpad 0, 8, Enter",
			HostInputUsbKeyToDik(98) == DIK_NUMPAD0 && HostInputUsbKeyToDik(96) == DIK_NUMPAD8 &&
				HostInputUsbKeyToDik(88) == DIK_NUMPADENTER
		);
		Check(
			"keys: Home, End, PgUp, PgDn, Insert, Delete",
			HostInputUsbKeyToDik(74) == DIK_HOME && HostInputUsbKeyToDik(77) == DIK_END &&
				HostInputUsbKeyToDik(75) == DIK_PRIOR && HostInputUsbKeyToDik(78) == DIK_NEXT &&
				HostInputUsbKeyToDik(73) == DIK_INSERT && HostInputUsbKeyToDik(76) == DIK_DELETE
		);
		Check("keys: unknown gives 0", HostInputUsbKeyToDik(0) == 0 && HostInputUsbKeyToDik(1000) == 0);

		// Every DIK code of a 105-key keyboard is reachable, and only the three
		// deliberate aliases (ISO #, SysReq, the media mute) share a code.
		LegoU32 seen[256];
		memset(seen, 0, sizeof(seen));
		LegoU32 mapped = 0;
		LegoU32 shared = 0;
		for (LegoU32 usage = 0; usage < 512; ++usage) {
			LegoU8 dik = HostInputUsbKeyToDik(usage);
			if (dik != 0) {
				++mapped;
				if (seen[dik]++ != 0) {
					++shared;
				}
			}
		}
		LegoBool32 complete = TRUE;
		for (LegoU32 code = DIK_ESCAPE; code <= DIK_F12; ++code) {
			if (code != 0x54 && code != 0x55 && !seen[code]) { // 0x54, 0x55: no key has them
				complete = FALSE;
			}
		}
		static const LegoU8 extended[] = {
			DIK_NUMPADENTER,
			DIK_RCONTROL,
			DIK_DIVIDE,
			DIK_SYSRQ,
			DIK_RMENU,
			DIK_PAUSE,
			DIK_HOME,
			DIK_UP,
			DIK_PRIOR,
			DIK_LEFT,
			DIK_RIGHT,
			DIK_END,
			DIK_DOWN,
			DIK_NEXT,
			DIK_INSERT,
			DIK_DELETE,
			DIK_LWIN,
			DIK_RWIN,
			DIK_APPS
		};
		for (LegoU32 k = 0; k < sizeof(extended); ++k) {
			complete = complete && seen[extended[k]] != 0;
		}
		Check("keys: every key of a 105-key keyboard has its code", complete);
		Check("keys: only the 3 known aliases share a code", shared == 3);
		printf("      (%u scancodes mapped)\n", (unsigned) mapped);
	}

	// Controllers: a pad's state as DIJOYSTATE.
	{
		HostPadRanges ranges;
		HostInputResetPadRanges(&ranges);
		HostPadState pad;
		memset(&pad, 0, sizeof(pad));
		DIJOYSTATE state;
		HostInputFillJoystickState(&pad, &ranges, &state);
		Check("pad: default range centres at 32768", state.lX == 32768 && state.lY == 32768 && state.lZ == 32768);
		Check(
			"pad: POV centred, no buttons",
			state.rgdwPOV[0] == 0xffffffff && state.rgdwPOV[1] == 0xffffffff && state.rgbButtons[0] == 0
		);
		for (LegoS32 axis = 0; axis < 6; ++axis) {
			ranges.m_min[axis] = -255;
			ranges.m_max[axis] = 255;
		}
		HostInputFillJoystickState(&pad, &ranges, &state);
		Check(
			"pad: the game's -255..255 range centres at 0",
			state.lX == 0 && state.lY == 0 && state.lZ == 0 && state.lRx == 0 && state.lRy == 0 && state.lRz == 0
		);
		pad.m_axes[HOST_PAD_AXIS_LEFT_X] = -32768;
		pad.m_axes[HOST_PAD_AXIS_LEFT_Y] = 32767;
		pad.m_axes[HOST_PAD_AXIS_RIGHT_X] = 16384;
		HostInputFillJoystickState(&pad, &ranges, &state);
		Check("pad: stick ends and half way", state.lX == -255 && state.lY == 255 && state.lRx == 128);
		pad.m_axes[HOST_PAD_AXIS_TRIGGER_LEFT] = 32767;
		HostInputFillJoystickState(&pad, &ranges, &state);
		Check("pad: left trigger raises Z", state.lZ == 255);
		pad.m_axes[HOST_PAD_AXIS_TRIGGER_RIGHT] = 32767;
		HostInputFillJoystickState(&pad, &ranges, &state);
		Check("pad: both triggers cancel", state.lZ == 0);
		pad.m_axes[HOST_PAD_AXIS_TRIGGER_LEFT] = 0;
		HostInputFillJoystickState(&pad, &ranges, &state);
		Check("pad: right trigger lowers Z", state.lZ == -255);
		pad.m_buttons = (1u << HOST_PAD_BUTTON_A) | (1u << HOST_PAD_BUTTON_START) | (1u << HOST_PAD_BUTTON_DPAD_UP) |
						(1u << HOST_PAD_BUTTON_DPAD_RIGHT);
		HostInputFillJoystickState(&pad, &ranges, &state);
		Check(
			"pad: buttons A (0) and Start (7)",
			state.rgbButtons[0] == 0x80 && state.rgbButtons[7] == 0x80 && state.rgbButtons[1] == 0
		);
		Check(
			"pad: D-pad up+right is POV 45 degrees and buttons 10, 13",
			state.rgdwPOV[0] == 4500 && state.rgbButtons[10] == 0x80 && state.rgbButtons[13] == 0x80
		);
		pad.m_buttons = 1u << HOST_PAD_BUTTON_DPAD_LEFT;
		HostInputFillJoystickState(&pad, &ranges, &state);
		Check("pad: D-pad left is POV 270 degrees", state.rgdwPOV[0] == 27000);
	}
#endif

	printf("host self-test: %d failed\n", g_failures);
	return g_failures;
}
