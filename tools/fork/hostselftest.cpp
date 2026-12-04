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
// The software audio mixer (platform/host/hostaudio.h, stage 4: mixing,
// volume and pan laws, 3D distance, side and Doppler, one-shot ends,
// duplicates, streaming refills with position notifications): add
// "LEGO Racers 2/src/platform/host/hostaudiomixer.cpp" and hostaudionull.cpp
// and /DHOSTSELFTEST_AUDIO, on Windows also /DLR2_HOST_AUDIO_DSOUND=0 and
// the DirectX 8 SDK's include folder (the types are <dsound.h>'s there).
#include "platform/host/hostclock.h"
#include "platform/host/hostfile.h"
#ifdef HOSTSELFTEST_INPUT
#include "platform/host/hostinput.h"
#endif
#include "platform/host/hostsettings.h"
#ifdef HOSTSELFTEST_AUDIO
#include "platform/host/hostaudiomixer.h"
#endif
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

#ifdef HOSTSELFTEST_AUDIO
static int Near(float p_value, float p_expected, float p_tolerance)
{
	return p_value >= p_expected - p_tolerance && p_value <= p_expected + p_tolerance;
}

static int NearInt(LegoS32 p_value, LegoS32 p_expected, LegoS32 p_tolerance)
{
	return p_value >= p_expected - p_tolerance && p_value <= p_expected + p_tolerance;
}

// Every 16-bit sample of a buffer set to one value.
static void FillAudioConstant(HostAudioBuffer* p_buffer, LegoS16 p_value)
{
	LPVOID data = NULL;
	DWORD bytes = 0;
	if (HostAudioBufferLock(p_buffer, 0, 0, &data, &bytes, NULL, NULL, DSBLOCK_ENTIREBUFFER) == DS_OK) {
		for (DWORD i = 0; i < bytes / 2; ++i) {
			((LegoS16*) data)[i] = p_value;
		}
		HostAudioBufferUnlock(p_buffer, data, bytes, NULL, 0);
	}
}

// p_frames mono 16-bit samples from byte p_offset: p_start, p_start + 1...
static void FillAudioRamp(HostAudioBuffer* p_buffer, LegoU32 p_offset, LegoU32 p_start, LegoU32 p_frames)
{
	LPVOID first = NULL;
	LPVOID second = NULL;
	DWORD firstBytes = 0;
	DWORD secondBytes = 0;
	if (HostAudioBufferLock(p_buffer, p_offset, p_frames * 2, &first, &firstBytes, &second, &secondBytes, 0) != DS_OK) {
		return;
	}
	LegoU32 value = p_start;
	DWORD i;
	for (i = 0; i < firstBytes / 2; ++i) {
		((LegoS16*) first)[i] = (LegoS16) (value++ % 30000);
	}
	for (i = 0; i < secondBytes / 2; ++i) {
		((LegoS16*) second)[i] = (LegoS16) (value++ % 30000);
	}
	HostAudioBufferUnlock(p_buffer, first, firstBytes, second, secondBytes);
}
#endif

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

#ifdef HOSTSELFTEST_AUDIO
	// The software mixer (stage 4), with the null output: the test renders.
	{
		// The laws.
		Check("volume 0 is full level", HostAudioVolumeToGain(0) == 1.0f);
		Check("volume -600 is about half", Near(HostAudioVolumeToGain(-600), 0.501f, 0.002f));
		Check("volume -10000 is silent", HostAudioVolumeToGain(-10000) == 0.0f);
		float left;
		float right;
		HostAudioPanToGains(1000, &left, &right);
		Check("pan +1000 takes 10 dB off the left", Near(left, 0.316f, 0.002f) && right == 1.0f);
		HostAudioPanToGains(-10000, &left, &right);
		Check("pan -10000 is left only", left == 1.0f && right == 0.0f);
		HostAudioPanToGains(0, &left, &right);
		Check("pan 0 is centred at full level", left == 1.0f && right == 1.0f);
		Check("distance inside the minimum: full level", HostAudioDistanceGain(20.0f, 30.0f, 150.0f, 1.0f) == 1.0f);
		Check(
			"distance twice the minimum: half",
			Near(HostAudioDistanceGain(60.0f, 30.0f, 150.0f, 1.0f), 0.5f, 0.001f)
		);
		Check(
			"distance beyond the maximum: held at the maximum's level",
			Near(HostAudioDistanceGain(1000.0f, 30.0f, 150.0f, 1.0f), 0.2f, 0.001f)
		);
		Check(
			"rolloff 2 at twice the minimum: a third",
			Near(HostAudioDistanceGain(60.0f, 30.0f, 150.0f, 2.0f), 0.333f, 0.001f)
		);
		HostAudioSideToGains(0.0f, &left, &right);
		Check("3D source in front: both sides full", left == 1.0f && right == 1.0f);
		HostAudioSideToGains(1.0f, &left, &right);
		Check("3D source on the right: right only", left == 0.0f && right == 1.0f);
		HostAudioSideToGains(-0.5f, &left, &right);
		Check("3D source half left: right -3 dB", left == 1.0f && Near(right, 0.707f, 0.001f));
		Check("Doppler at rest: 1", HostAudioDopplerFactor(0.0f, 0.0f, 1.0f) == 1.0f);
		Check(
			"Doppler, source moving away at c/10: lower",
			Near(HostAudioDopplerFactor(34.33f, 0.0f, 1.0f), 0.909f, 0.001f)
		);
		Check(
			"Doppler, listener moving towards: higher",
			Near(HostAudioDopplerFactor(0.0f, 34.33f, 1.0f), 1.1f, 0.001f)
		);
		Check("Doppler limited to 2", HostAudioDopplerFactor(0.0f, 10000.0f, 1.0f) == 2.0f);

		HostAudio* audio = NULL;
		Check("device created", HostAudioCreate(&audio) == DS_OK && audio != NULL);
		LegoU32 rate = HostAudioMixerGetOutputRate(audio);
		Check("output at 44100 Hz", rate == 44100);
		Check("cooperative level", HostAudioSetCooperativeLevel(audio, NULL, DSSCL_PRIORITY) == DS_OK);

		// The primary buffer, as the mono and stereo providers use it.
		DSBUFFERDESC description;
		memset(&description, 0, sizeof(description));
		description.dwSize = 0x24;
		description.dwFlags = DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRL3D;
		HostAudioBuffer* primary = NULL;
		Check("primary buffer", HostAudioCreateBuffer(audio, &description, &primary) == DS_OK && primary != NULL);
		WAVEFORMATEX format;
		memset(&format, 0, sizeof(format));
		format.wFormatTag = WAVE_FORMAT_PCM;
		format.nChannels = 2;
		format.nSamplesPerSec = 22100;
		format.nBlockAlign = 4;
		format.nAvgBytesPerSec = 88400;
		format.wBitsPerSample = 16;
		Check("primary format", HostAudioBufferSetFormat(primary, &format) == DS_OK);
		HostAudioListener* listener = NULL;
		Check(
			"listener from the primary buffer",
			HostAudioBufferGetListener(primary, &listener) == DS_OK && listener != NULL
		);

		// Two constant voices mixed.
		format.nChannels = 1;
		format.nSamplesPerSec = 44100;
		format.nBlockAlign = 2;
		format.nAvgBytesPerSec = 88200;
		description.dwFlags = DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLPAN | DSBCAPS_CTRLVOLUME;
		description.dwBufferBytes = 2000;
		description.lpwfxFormat = &format;
		HostAudioBuffer* first = NULL;
		HostAudioBuffer* second = NULL;
		Check("mono buffer", HostAudioCreateBuffer(audio, &description, &first) == DS_OK && first != NULL);
		HostAudioCreateBuffer(audio, &description, &second);
		FillAudioConstant(first, 1000);
		FillAudioConstant(second, 2000);
		HostAudioBufferPlay(first, 0, 0, DSBPLAY_LOOPING);
		HostAudioBufferPlay(second, 0, 0, DSBPLAY_LOOPING);
		DWORD status = 0;
		HostAudioBufferGetStatus(first, &status);
		Check("playing and looping", status == (DSBSTATUS_PLAYING | DSBSTATUS_LOOPING));
		LegoS16 output[2 * 4096];
		HostAudioMixerRender(audio, output, 64);
		Check("two voices summed: 1000 + 2000", output[0] == 3000 && output[1] == 3000 && output[127] == 3000);
		HostAudioBufferSetVolume(second, -600);
		HostAudioMixerRender(audio, output, 64);
		Check("volume -6 dB on one voice", NearInt(output[10], 2002, 2) && NearInt(output[11], 2002, 2));
		HostAudioBufferSetVolume(second, 0);
		HostAudioBufferSetPan(first, 10000);
		HostAudioMixerRender(audio, output, 64);
		Check("pan right: the left side loses the voice", output[0] == 2000 && output[1] == 3000);
		HostAudioBufferSetPan(first, 0);
		FillAudioConstant(first, 30000);
		FillAudioConstant(second, 30000);
		HostAudioMixerRender(audio, output, 64);
		Check("saturation at 32767", output[0] == 32767 && output[1] == 32767);
		Check("pan without the control is refused", HostAudioBufferSetPan(primary, 0) == DSERR_CONTROLUNAVAIL);
		Check("volume out of range is refused", HostAudioBufferSetVolume(first, 1) == DSERR_INVALIDPARAM);
		HostAudioBufferStop(second);

		// Pitch: a 22050 Hz buffer advances half a frame per output frame.
		HostAudioBufferStop(first);
		HostAudioBufferSetCurrentPosition(first, 0);
		Check("frequency set", HostAudioBufferSetFrequency(first, 22050) == DS_OK);
		DWORD frequency = 0;
		HostAudioBufferGetFrequency(first, &frequency);
		Check("frequency read back", frequency == 22050);
		HostAudioBufferPlay(first, 0, 0, DSBPLAY_LOOPING);
		HostAudioMixerRender(audio, output, 100);
		DWORD play = 0;
		DWORD write = 0;
		HostAudioBufferGetCurrentPosition(first, &play, &write);
		Check("half speed: 100 output frames move 50 frames", play == 100);
		Check("write cursor ahead of the play cursor", write > play);
		HostAudioBufferSetFrequency(first, DSBFREQUENCY_ORIGINAL);
		HostAudioMixerRender(audio, output, 100);
		HostAudioBufferGetCurrentPosition(first, &play, NULL);
		Check("original frequency again: 100 frames", play == 300);
		HostAudioBufferStop(first);

		// A one-shot buffer stops at its end and goes back to the start.
		HostEvent* stopped = HostCreateEvent();
		description.dwFlags = DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLPOSITIONNOTIFY;
		description.dwBufferBytes = 200;
		HostAudioBuffer* shot = NULL;
		HostAudioCreateBuffer(audio, &description, &shot);
		FillAudioConstant(shot, 500);
		DSBPOSITIONNOTIFY stopNotify;
		stopNotify.dwOffset = DSBPN_OFFSETSTOP;
		stopNotify.hEventNotify = (HANDLE) stopped;
		Check("stop notification set", HostAudioBufferSetNotificationPositions(shot, 1, &stopNotify) == DS_OK);
		HostAudioBufferPlay(shot, 0, 0, 0);
		HostAudioMixerRender(audio, output, 150);
		HostAudioBufferGetStatus(shot, &status);
		HostAudioBufferGetCurrentPosition(shot, &play, NULL);
		Check("one-shot: stopped, cursor back at 0", status == 0 && play == 0);
		Check("one-shot: sound then silence", output[2 * 99] == 500 && output[2 * 100] == 0 && output[2 * 149] == 0);
		Check("one-shot: stop notification signalled", HostWaitEvent(stopped, 0));

		// Duplicates share the samples.
		HostAudioBuffer* copy = NULL;
		Check("duplicate", HostAudioDuplicateBuffer(audio, shot, &copy) == DS_OK && copy != NULL);
		HostAudioBufferPlay(copy, 0, 0, 0);
		HostAudioMixerRender(audio, output, 10);
		Check("duplicate plays the source's samples", output[0] == 500);
		HostAudioBufferRelease(copy);
		HostAudioBufferRelease(shot);

		// Streaming: 4 chunks of 1000 frames, a notification at the end of
		// each, the chunk just played refilled after each notification (the
		// music controller's scheme); the output is one unbroken ramp.
		HostEvent* refill = HostCreateEvent();
		description.dwFlags = DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_CTRLPOSITIONNOTIFY | DSBCAPS_CTRLVOLUME;
		description.dwBufferBytes = 4 * 2000;
		HostAudioBuffer* stream = NULL;
		HostAudioCreateBuffer(audio, &description, &stream);
		DSBPOSITIONNOTIFY positions[4];
		LegoU32 chunk;
		for (chunk = 0; chunk < 4; ++chunk) {
			positions[chunk].dwOffset = 2000 * (chunk + 1) - 1;
			positions[chunk].hEventNotify = (HANDLE) refill;
		}
		HostAudioBufferSetNotificationPositions(stream, 4, positions);
		for (chunk = 0; chunk < 4; ++chunk) {
			FillAudioRamp(stream, chunk * 2000, chunk * 1000, 1000);
		}
		HostAudioBufferPlay(stream, 0, 0, DSBPLAY_LOOPING);
		LegoBool32 continuous = TRUE;
		LegoBool32 notified = TRUE;
		for (chunk = 0; chunk < 20; ++chunk) {
			HostAudioMixerRender(audio, output, 1000);
			for (LegoU32 i = 0; i < 1000; ++i) {
				if (output[2 * i] != (LegoS16) ((chunk * 1000 + i) % 30000)) {
					continuous = FALSE;
				}
			}
			if (!HostWaitEvent(refill, 0)) {
				notified = FALSE;
			}
			FillAudioRamp(stream, (chunk % 4) * 2000, (chunk + 4) * 1000, 1000);
		}
		Check("streaming: a notification after each chunk", notified);
		Check("streaming: 20 chunks refilled behind the cursor play as one ramp", continuous);
		LPVOID region1 = NULL;
		LPVOID region2 = NULL;
		DWORD bytes1 = 0;
		DWORD bytes2 = 0;
		HostAudioBufferStop(stream);
		Check(
			"lock across the end: two regions",
			HostAudioBufferLock(stream, 7000, 2000, &region1, &bytes1, &region2, &bytes2, 0) == DS_OK &&
				bytes1 == 1000 && bytes2 == 1000 && region2 != NULL
		);
		HostAudioBufferUnlock(stream, region1, bytes1, region2, bytes2);
		Check(
			"lock of the entire buffer",
			HostAudioBufferLock(stream, 0, 0, &region1, &bytes1, NULL, NULL, DSBLOCK_ENTIREBUFFER) == DS_OK &&
				bytes1 == 8000
		);
		HostAudioBufferUnlock(stream, region1, bytes1, NULL, 0);
		HostAudioBufferRelease(stream);
		HostDestroyEvent(refill);
		HostDestroyEvent(stopped);

		// 3D: distance, side and Doppler from the listener and the source.
		description.dwFlags = DSBCAPS_CTRL3D | DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLVOLUME;
		description.dwBufferBytes = 2000;
		HostAudioBuffer* sound = NULL;
		HostAudioCreateBuffer(audio, &description, &sound);
		FillAudioConstant(sound, 1000);
		HostAudio3DBuffer* sound3d = NULL;
		Check("3D interface", HostAudioBufferGet3DBuffer(sound, &sound3d) == DS_OK && sound3d != NULL);
		HostAudio3DBuffer* none = NULL;
		Check(
			"no 3D interface without DSBCAPS_CTRL3D",
			HostAudioBufferGet3DBuffer(first, &none) == E_NOINTERFACE && none == NULL
		);
		HostAudio3DBufferSetMinDistance(sound3d, 30.0f, DS3D_DEFERRED);
		HostAudio3DBufferSetMaxDistance(sound3d, 150.0f, DS3D_DEFERRED);
		HostAudio3DBufferSetPosition(sound3d, 0.0f, 0.0f, 60.0f, DS3D_DEFERRED);
		HostAudioListenerSetPosition(listener, 0.0f, 0.0f, 0.0f, DS3D_DEFERRED);
		HostAudioListenerSetOrientation(listener, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, DS3D_DEFERRED);
		HostAudioBufferPlay(sound, 0, 0, DSBPLAY_LOOPING);
		HostAudioMixerRender(audio, output, 16);
		Check("3D: deferred settings wait for the commit", output[0] == 1000 && output[1] == 1000);
		HostAudioListenerCommitDeferredSettings(listener);
		HostAudioMixerRender(audio, output, 16);
		Check(
			"3D: twice the minimum distance ahead: half, centred",
			NearInt(output[0], 500, 1) && NearInt(output[1], 500, 1)
		);
		HostAudio3DBufferSetPosition(sound3d, 60.0f, 0.0f, 0.0f, DS3D_IMMEDIATE);
		HostAudioMixerRender(audio, output, 16);
		Check("3D: to the right: right side only", output[0] == 0 && NearInt(output[1], 500, 1));
		HostAudioListenerSetOrientation(listener, 0.0f, 0.0f, -1.0f, 0.0f, 1.0f, 0.0f, DS3D_IMMEDIATE);
		HostAudioMixerRender(audio, output, 16);
		Check("3D: listener turned round: now on the left", NearInt(output[0], 500, 1) && output[1] == 0);
		HostAudio3DBufferSetPosition(sound3d, 0.0f, 0.0f, 5000.0f, DS3D_IMMEDIATE);
		HostAudioMixerRender(audio, output, 16);
		Check("3D: beyond the maximum: held at a fifth", NearInt(output[0], 200, 1) && NearInt(output[1], 200, 1));
		HostAudio3DBufferSetPosition(sound3d, 0.0f, 0.0f, 60.0f, DS3D_IMMEDIATE);
		HostAudio3DBufferSetVelocity(sound3d, 0.0f, 0.0f, 34.33f, DS3D_IMMEDIATE);
		HostAudioListenerSetDopplerFactor(listener, 1.0f, DS3D_IMMEDIATE);
		HostAudioBufferStop(sound);
		HostAudioBufferSetCurrentPosition(sound, 0);
		HostAudioBufferPlay(sound, 0, 0, DSBPLAY_LOOPING);
		HostAudioMixerRender(audio, output, 1000);
		HostAudioBufferGetCurrentPosition(sound, &play, NULL);
		Check("3D: source moving away at c/10 plays 9% slower", NearInt((LegoS32) play / 2, 909, 2));
		Check("3D interface keeps its buffer: two references", HostAudio3DBufferRelease(sound3d) == 1);
		Check("buffer released", HostAudioBufferRelease(sound) == 0);

		HostAudioBufferRelease(first);
		HostAudioBufferRelease(second);
		Check("listener holds the primary buffer", HostAudioListenerRelease(listener) == 1);
		Check("primary buffer released to 0", HostAudioBufferRelease(primary) == 0);
		Check("device released", HostAudioRelease(audio) == 0);
		MCI_OPEN_PARMSA open;
		memset(&open, 0, sizeof(open));
		open.lpstrDeviceType = "cdaudio";
		Check(
			"no CD audio in the mixer backend",
			HostCdAudioCommand(0, MCI_OPEN, MCI_OPEN_TYPE, (DWORD_PTR) &open) != 0
		);
	}
#endif

	printf("host self-test: %d failed\n", g_failures);
	return g_failures;
}
