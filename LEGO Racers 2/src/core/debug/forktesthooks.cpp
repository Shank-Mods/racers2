// Fork test hooks: in-game capture, test log, scripted keys and a scaled
// clock for automated test runs. Fork code, not in retail; nothing here has a
// retail address and nothing runs unless its command-line option is given.
// See include/core/debug/forktesthooks.h, docs/testing.md and
// docs/fork-notes.md ("In-game test hooks").

#include "core/debug/forktesthooks.h"

#include "frontend/foyer/foyermanager.h"
#include "frontend/menu/menumanager.h"
#include "game/controller/gamecontroller.h"
#include "game/modes/bonusgamemanager.h"
#include "game/modes/bonuspickup.h"
#include "game/pause/globalpause.h"
#include "game/race/legoracer.h"
#include "game/race/racemanager.h"
#include "game/session/gamecontrollersession.h"
#include "game/session/storymanager.h"
#include "game/world/checkpoints.h"
#include "math/matrix3.h"
#include "physics/dynamics/physicallifecycle.h"
#include "physics/timing/simulationscheduler.h"
#include "physics/timing/simulationtiming.h"
#include "platform/window/nativewindow.h"
#include "render/core/renderer.h"
#include "decomp.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

namespace
{

// ---------------------------------------------------------------------------
// Options and the test clock

LegoBool32 s_started = FALSE;
LARGE_INTEGER s_startCounter;
LARGE_INTEGER s_counterFrequency;
double s_exitAfter = -1.0;
CRITICAL_SECTION s_logLock;
FILE* s_log = NULL;

LegoChar s_captureDir[MAX_PATH];
double s_captureTimes[256];
LegoS32 s_captureCount = 0;
LegoS32 s_captureNext = 0;
double s_captureEvery = 0.0;
double s_captureEveryNext = 0.0;
LegoBool32 s_sceneBegun = FALSE;

struct ScriptEvent {
	double m_time;
	LegoU32 m_code;
	LegoBool32 m_down;
	volatile LONG m_delivered; // press seen by at least one keyboard read
};

ScriptEvent* s_events = NULL;
LegoS32 s_eventCount = 0;
LegoS32 s_eventLogged = 0;
// Guards s_events against the keyboard reads of other threads (the input
// poll timer) while "/inputlive" adds events during the run.
CRITICAL_SECTION s_scriptLock;

// "/inputlive FILE": steps appended to FILE during the run are played too,
// their time counted from when they are read ("0:tap DOWN" = now), so a
// tester can react to what the game shows. Read on the main thread every
// quarter second, whole lines only.
LegoChar s_livePath[MAX_PATH];
long s_liveOffset = 0;
double s_liveNextPoll = 0.0;
double s_liveBase = 0.0;
// A line "shot" in the live file captures the next drawn frame (with
// "/capture") as shot-live-<seconds>; "burst N [S]" captures the next N
// drawn frames, or one frame every S seconds N times (shot-burst-<seconds>),
// e.g. to follow a fade frame by frame.
LegoBool32 s_liveShot = FALSE;
long s_liveBurst = 0;
double s_liveBurstInterval = 0.0;
double s_liveBurstNext = 0.0;

double ReadRealSeconds()
{
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	return (double) (now.QuadPart - s_startCounter.QuadPart) / (double) s_counterFrequency.QuadPart;
}

double ReadTestSeconds()
{
	return ReadRealSeconds();
}

// Finds "/name" followed by a space or the end in the full command line (the
// retail search copies only its first 255 characters). Returns the text after
// the option and its space, or NULL.
const LegoChar* FindOption(const LegoChar* p_commandLine, const LegoChar* p_name)
{
	size_t length = strlen(p_name);
	const LegoChar* text = p_commandLine;
	while (text != NULL && *text != '\0') {
		const LegoChar* found = text;
		while (*found != '\0' && _strnicmp(found, p_name, length) != 0) {
			++found;
		}
		if (*found == '\0') {
			return NULL;
		}
		if (found[length] == '\0') {
			return found + length;
		}
		if (found[length] == ' ' || found[length] == '\t') {
			return found + length + 1;
		}
		text = found + length;
	}
	return NULL;
}

// Copies one argument (quoted or up to the next space) and returns the text
// after it.
const LegoChar* ReadArgument(const LegoChar* p_text, LegoChar* p_output, size_t p_size)
{
	size_t used = 0;
	while (*p_text == ' ' || *p_text == '\t') {
		++p_text;
	}
	if (*p_text == '"') {
		++p_text;
		while (*p_text != '\0' && *p_text != '"') {
			if (used + 1 < p_size) {
				p_output[used++] = *p_text;
			}
			++p_text;
		}
		if (*p_text == '"') {
			++p_text;
		}
	}
	else {
		while (*p_text != '\0' && *p_text != ' ' && *p_text != '\t') {
			if (used + 1 < p_size) {
				p_output[used++] = *p_text;
			}
			++p_text;
		}
	}
	p_output[used] = '\0';
	return p_text;
}

// A path that is not absolute is taken relative to the TMP/TEMP folder
// (GetTempPath), so a test runner that gives each copy its own TEMP can keep
// the command line short: retail's option search (0x004b49e0) copies only
// the first 256 characters, without a terminator when the line is longer.
void ResolveTestPath(const LegoChar* p_path, LegoChar* p_output, size_t p_size)
{
	if (p_path[0] == '\\' || p_path[0] == '/' || (p_path[0] != '\0' && p_path[1] == ':')) {
		strncpy(p_output, p_path, p_size - 1);
		p_output[p_size - 1] = '\0';
		return;
	}
	DWORD length = GetTempPath((DWORD) p_size, p_output);
	if (length == 0 || length + strlen(p_path) + 1 >= p_size) {
		p_output[0] = '\0';
		return;
	}
	strcat(p_output, p_path);
}

void WriteLogLine(const LegoChar* p_line)
{
	if (s_log == NULL) {
		return;
	}
	EnterCriticalSection(&s_logLock);
	fputs(p_line, s_log);
	fputc('\n', s_log);
	fflush(s_log);
	LeaveCriticalSection(&s_logLock);
}

// ---------------------------------------------------------------------------
// Key scripts: the format of tools/fork/keyscript.py
// ("T:tap|hold|press|release KEY [seconds]", steps separated by ';' or new
// lines). Lines starting with '#' are comments.

struct KeyName {
	const LegoChar* m_name;
	LegoU32 m_code;
};

const KeyName g_keyNames[] = {
	{"ESCAPE", 0x01},  {"ESC", 0x01},     {"MINUS", 0x0c},    {"EQUALS", 0x0d},  {"BACK", 0x0e},    {"TAB", 0x0f},
	{"RETURN", 0x1c},  {"ENTER", 0x1c},   {"LCONTROL", 0x1d}, {"CTRL", 0x1d},    {"LSHIFT", 0x2a},  {"RSHIFT", 0x36},
	{"LALT", 0x38},    {"SPACE", 0x39},   {"UP", 0xc8},       {"DOWN", 0xd0},    {"LEFT", 0xcb},    {"RIGHT", 0xcd},
	{"HOME", 0xc7},    {"END", 0xcf},     {"PRIOR", 0xc9},    {"PGUP", 0xc9},    {"NEXT", 0xd1},    {"PGDN", 0xd1},
	{"INSERT", 0xd2},  {"DELETE", 0xd3},  {"RCONTROL", 0x9d}, {"NUMPAD7", 0x47}, {"NUMPAD8", 0x48}, {"NUMPAD9", 0x49},
	{"NUMPAD4", 0x4b}, {"NUMPAD5", 0x4c}, {"NUMPAD6", 0x4d},  {"NUMPAD1", 0x4f}, {"NUMPAD2", 0x50}, {"NUMPAD3", 0x51},
	{"NUMPAD0", 0x52},
};

LegoS32 LookUpKey(const LegoChar* p_name)
{
	LegoU32 index;
	size_t length = strlen(p_name);
	for (index = 0; index < sizeof(g_keyNames) / sizeof(g_keyNames[0]); ++index) {
		if (_stricmp(p_name, g_keyNames[index].m_name) == 0) {
			return (LegoS32) g_keyNames[index].m_code;
		}
	}
	if (length == 1) {
		LegoChar c = p_name[0];
		const LegoChar* rows[3] = {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
		const LegoU32 starts[3] = {0x10, 0x1e, 0x2c};
		LegoS32 row;
		if (c >= 'a' && c <= 'z') {
			c = (LegoChar) (c - 'a' + 'A');
		}
		if (c >= '1' && c <= '9') {
			return 0x02 + (c - '1');
		}
		if (c == '0') {
			return 0x0b;
		}
		for (row = 0; row < 3; ++row) {
			const LegoChar* at = strchr(rows[row], c);
			if (at != NULL) {
				return (LegoS32) (starts[row] + (at - rows[row]));
			}
		}
	}
	if ((p_name[0] == 'F' || p_name[0] == 'f') && length >= 2 && length <= 3) {
		LegoS32 number = atoi(p_name + 1);
		if (number >= 1 && number <= 10) {
			return 0x3b + number - 1;
		}
	}
	if (length > 2 && p_name[0] == '0' && (p_name[1] == 'x' || p_name[1] == 'X')) {
		LegoS32 code = (LegoS32) strtol(p_name + 2, NULL, 16);
		if (code > 0 && code < 0x100) {
			return code;
		}
	}
	return -1;
}

void AddScriptEvent(double p_time, LegoU32 p_code, LegoBool32 p_down)
{
	static LegoS32 s_capacity = 0;
	if (s_eventCount == s_capacity) {
		LegoS32 capacity = s_capacity == 0 ? 256 : s_capacity * 2;
		ScriptEvent* events = (ScriptEvent*) realloc(s_events, capacity * sizeof(ScriptEvent));
		if (events == NULL) {
			return;
		}
		s_events = events;
		s_capacity = capacity;
	}
	// Insert keeping the order by time; equal times keep the script's order.
	LegoS32 at = s_eventCount;
	while (at > 0 && s_events[at - 1].m_time > p_time) {
		s_events[at] = s_events[at - 1];
		--at;
	}
	s_events[at].m_time = p_time;
	s_events[at].m_code = p_code;
	s_events[at].m_down = p_down;
	s_events[at].m_delivered = 0;
	++s_eventCount;
}

// Parses one step; returns FALSE (and logs it) for a bad step.
LegoBool32 ParseScriptStep(LegoChar* p_step)
{
	LegoChar action[16];
	LegoChar key[32];
	double when;
	double duration = -1.0;
	LegoChar* colon;
	LegoChar* text = p_step;
	LegoS32 code;
	LegoS32 fields;
	while (*text == ' ' || *text == '\t' || *text == '\r') {
		++text;
	}
	if (*text == '\0' || *text == '#') {
		return TRUE;
	}
	colon = strchr(text, ':');
	if (colon == NULL) {
		return FALSE;
	}
	*colon = '\0';
	when = s_liveBase + atof(text);
	fields = sscanf(colon + 1, "%15s %31s %lf", action, key, &duration);
	if (fields < 2) {
		return FALSE;
	}
	code = LookUpKey(key);
	if (code < 0) {
		return FALSE;
	}
	if (_stricmp(action, "tap") == 0 || _stricmp(action, "hold") == 0) {
		if (fields < 3) {
			if (_stricmp(action, "hold") == 0) {
				return FALSE;
			}
			duration = 0.15;
		}
		AddScriptEvent(when, (LegoU32) code, TRUE);
		AddScriptEvent(when + duration, (LegoU32) code, FALSE);
		return TRUE;
	}
	if (_stricmp(action, "press") == 0 || _stricmp(action, "release") == 0) {
		AddScriptEvent(when, (LegoU32) code, _stricmp(action, "press") == 0);
		return TRUE;
	}
	return FALSE;
}

void LoadInputScript(const LegoChar* p_path)
{
	FILE* file = fopen(p_path, "rb");
	LegoChar line[512];
	if (file == NULL) {
		sprintf(line, "event=error what=inputscript-open file=\"%.400s\"", p_path);
		WriteLogLine(line);
		return;
	}
	long size;
	fseek(file, 0, SEEK_END);
	size = ftell(file);
	fseek(file, 0, SEEK_SET);
	LegoChar* text = (LegoChar*) malloc(size + 1);
	if (text == NULL) {
		fclose(file);
		return;
	}
	size = (long) fread(text, 1, size, file);
	text[size] = '\0';
	fclose(file);
	LegoChar* step = text;
	LegoS32 bad = 0;
	while (step != NULL) {
		LegoChar* end = step + strcspn(step, ";\n");
		LegoChar separator = *end;
		*end = '\0';
		if (ParseScriptStep(step) == FALSE) {
			++bad;
			sprintf(line, "event=error what=inputscript-step step=\"%.200s\"", step);
			WriteLogLine(line);
		}
		step = separator != '\0' ? end + 1 : NULL;
	}
	free(text);
	sprintf(line, "event=inputscript events=%ld bad=%ld", s_eventCount, bad);
	WriteLogLine(line);
}

void ComputeScriptKeysLocked(double p_time, LegoU8* p_down, LegoBool32 p_consume);

// Reads the steps appended to the "/inputlive" file since the last read.
void PollLiveInput(double p_now)
{
	if (s_livePath[0] == '\0' || p_now < s_liveNextPoll) {
		return;
	}
	s_liveNextPoll = p_now + 0.25;
	FILE* file = fopen(s_livePath, "rb");
	if (file == NULL) {
		return;
	}
	LegoChar text[4096];
	fseek(file, s_liveOffset, SEEK_SET);
	size_t size = fread(text, 1, sizeof(text) - 1, file);
	fclose(file);
	text[size] = '\0';
	LegoChar* lineEnd = strrchr(text, '\n');
	if (lineEnd == NULL) {
		return; // no whole line yet
	}
	lineEnd[1] = '\0';
	s_liveOffset += (long) (lineEnd + 1 - text);
	LegoChar* step = text;
	EnterCriticalSection(&s_scriptLock);
	s_liveBase = p_now;
	while (*step != '\0') {
		LegoChar* end = step + strcspn(step, ";\n");
		LegoChar separator = *end;
		*end = '\0';
		LegoChar copy[256];
		strncpy(copy, step, sizeof(copy) - 1);
		copy[sizeof(copy) - 1] = '\0';
		if (strncmp(copy, "burst", 5) == 0) {
			LegoChar* rest = copy + 5;
			s_liveBurst = strtol(rest, &rest, 10);
			s_liveBurstInterval = atof(rest);
			s_liveBurstNext = 0.0;
		}
		else if (strncmp(copy, "shot", 4) == 0) {
			s_liveShot = TRUE;
		}
		else if (ParseScriptStep(step) == FALSE) {
			LegoChar line[320];
			sprintf(line, "t=%.2f event=error what=inputlive-step step=\"%.200s\"", p_now, copy);
			WriteLogLine(line);
		}
		else if (copy[0] != '\0' && copy[0] != '\r') {
			LegoChar line[320];
			sprintf(line, "t=%.2f event=inputlive step=\"%.200s\"", p_now, copy);
			WriteLogLine(line);
		}
		if (separator == '\0') {
			break;
		}
		step = end + 1;
	}
	s_liveBase = 0.0;
	LeaveCriticalSection(&s_scriptLock);
}

// The scripted state at test time p_time: the last event of each key up to
// then, plus any press not yet seen by a read (so a tap shorter than the
// input poll interval is still read once).
void ComputeScriptKeys(double p_time, LegoU8* p_down, LegoBool32 p_consume)
{
	EnterCriticalSection(&s_scriptLock);
	ComputeScriptKeysLocked(p_time, p_down, p_consume);
	LeaveCriticalSection(&s_scriptLock);
}

void ComputeScriptKeysLocked(double p_time, LegoU8* p_down, LegoBool32 p_consume)
{
	LegoS32 index;
	memset(p_down, 0, 256);
	for (index = 0; index < s_eventCount && s_events[index].m_time <= p_time; ++index) {
		ScriptEvent* event = &s_events[index];
		p_down[event->m_code] = event->m_down ? 1 : 0;
	}
	if (!p_consume) {
		return; // the log and /warp see the plain script state
	}
	for (index = 0; index < s_eventCount && s_events[index].m_time <= p_time; ++index) {
		ScriptEvent* event = &s_events[index];
		if (event->m_down && event->m_delivered == 0) {
			p_down[event->m_code] = 1;
			InterlockedExchange((LONG*) &event->m_delivered, 1);
		}
	}
}

// ---------------------------------------------------------------------------
// Crash marker (only reached when no debugger is attached)

LONG WINAPI WriteCrashLine(EXCEPTION_POINTERS* p_info)
{
	LegoChar line[768];
	LegoU32 index;
	size_t used;
	IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*) GetModuleHandle(NULL);
	IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*) ((LegoU8*) dos + dos->e_lfanew);
	LegoU32 codeStart = (LegoU32) dos + nt->OptionalHeader.BaseOfCode;
	LegoU32 codeEnd = codeStart + nt->OptionalHeader.SizeOfCode;
	EXCEPTION_RECORD* record = p_info->ExceptionRecord;
	used = sprintf(
		line,
		"t=%.2f event=crash code=0x%08lx addr=0x%08lx",
		ReadTestSeconds(),
		record->ExceptionCode,
		(LegoU32) record->ExceptionAddress
	);
	if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters >= 2) {
		used += sprintf(
			line + used,
			" access=%s target=0x%08lx",
			record->ExceptionInformation[0] != 0 ? "write" : "read",
			(LegoU32) record->ExceptionInformation[1]
		);
	}
	// Stack words pointing into the executable's code (callers' return
	// addresses, plus stale words), as the guard log writes them.
	used += sprintf(line + used, " stack=%08lx", (LegoU32) record->ExceptionAddress);
	LegoU32* word = (LegoU32*) p_info->ContextRecord->Esp;
	MEMORY_BASIC_INFORMATION region;
	if (VirtualQuery(word, &region, sizeof(region)) != 0) {
		LegoU32* end = (LegoU32*) ((LegoU8*) region.BaseAddress + region.RegionSize);
		for (index = 0; word < end && index < 40 && used + 12 < sizeof(line); ++word) {
			if (*word >= codeStart && *word < codeEnd) {
				used += sprintf(line + used, ",%08lx", *word);
				++index;
			}
		}
	}
	WriteLogLine(line);
	return EXCEPTION_CONTINUE_SEARCH;
}

// ---------------------------------------------------------------------------
// Frame capture: the back buffer after the frame is drawn, before Present.

void WriteBitmap(const LegoChar* p_path, const LegoU8* p_rgb, LegoS32 p_width, LegoS32 p_height)
{
	LegoS32 stride = (p_width * 3 + 3) & ~3;
	BITMAPFILEHEADER fileHeader;
	BITMAPINFOHEADER info;
	FILE* file = fopen(p_path, "wb");
	LegoS32 y;
	LegoU8 padding[4] = {0, 0, 0, 0};
	if (file == NULL) {
		return;
	}
	memset(&fileHeader, 0, sizeof(fileHeader));
	memset(&info, 0, sizeof(info));
	fileHeader.bfType = 0x4d42;
	fileHeader.bfOffBits = sizeof(fileHeader) + sizeof(info);
	fileHeader.bfSize = fileHeader.bfOffBits + stride * p_height;
	info.biSize = sizeof(info);
	info.biWidth = p_width;
	info.biHeight = p_height; // bottom-up
	info.biPlanes = 1;
	info.biBitCount = 24;
	fwrite(&fileHeader, sizeof(fileHeader), 1, file);
	fwrite(&info, sizeof(info), 1, file);
	for (y = p_height - 1; y >= 0; --y) {
		fwrite(p_rgb + y * p_width * 3, 1, p_width * 3, file);
		fwrite(padding, 1, stride - p_width * 3, file);
	}
	fclose(file);
}

// Returns the D3D result (0 on success).
HRESULT CaptureBackBuffer(RenderDeviceHandle p_device, const LegoChar* p_path, LegoS32* p_width, LegoS32* p_height)
{
	RenderSurfaceHandle backBuffer = NULL;
	RenderSurfaceHandle copy = NULL;
	D3DSURFACE_DESC description;
	D3DLOCKED_RECT locked;
	HRESULT result = p_device->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &backBuffer);
	if (FAILED(result)) {
		return result;
	}
	backBuffer->GetDesc(&description);
	*p_width = (LegoS32) description.Width;
	*p_height = (LegoS32) description.Height;
	result = p_device->CreateImageSurface(description.Width, description.Height, description.Format, &copy);
	if (SUCCEEDED(result)) {
		result = p_device->CopyRects(backBuffer, NULL, 0, copy, NULL);
	}
	if (SUCCEEDED(result)) {
		result = copy->LockRect(&locked, NULL, D3DLOCK_READONLY);
	}
	if (SUCCEEDED(result)) {
		LegoS32 width = (LegoS32) description.Width;
		LegoS32 height = (LegoS32) description.Height;
		LegoU8* rgb = (LegoU8*) malloc(width * height * 3);
		LegoS32 x;
		LegoS32 y;
		if (rgb != NULL) {
			for (y = 0; y < height; ++y) {
				const LegoU8* row = (const LegoU8*) locked.pBits + locked.Pitch * y;
				LegoU8* out = rgb + y * width * 3; // BMP order: blue, green, red
				for (x = 0; x < width; ++x) {
					LegoU32 pixel;
					switch (description.Format) {
					case D3DFMT_A8R8G8B8:
					case D3DFMT_X8R8G8B8:
						pixel = ((const LegoU32*) row)[x];
						out[0] = (LegoU8) pixel;
						out[1] = (LegoU8) (pixel >> 8);
						out[2] = (LegoU8) (pixel >> 16);
						break;
					case D3DFMT_R8G8B8:
						out[0] = row[x * 3];
						out[1] = row[x * 3 + 1];
						out[2] = row[x * 3 + 2];
						break;
					case D3DFMT_R5G6B5:
						pixel = ((const LegoU16*) row)[x];
						out[0] = (LegoU8) ((pixel & 0x1f) << 3);
						out[1] = (LegoU8) (((pixel >> 5) & 0x3f) << 2);
						out[2] = (LegoU8) (((pixel >> 11) & 0x1f) << 3);
						break;
					default: // X1R5G5B5, A1R5G5B5
						pixel = ((const LegoU16*) row)[x];
						out[0] = (LegoU8) ((pixel & 0x1f) << 3);
						out[1] = (LegoU8) (((pixel >> 5) & 0x1f) << 3);
						out[2] = (LegoU8) (((pixel >> 10) & 0x1f) << 3);
						break;
					}
					out += 3;
				}
			}
			WriteBitmap(p_path, rgb, width, height);
			free(rgb);
		}
		copy->UnlockRect();
	}
	if (copy != NULL) {
		copy->Release();
	}
	backBuffer->Release();
	return result;
}

void CaptureFrame(DisplayRenderer* p_renderer, double p_time, const LegoChar* p_name)
{
	LegoChar path[MAX_PATH + 64];
	LegoChar line[MAX_PATH + 160];
	LegoS32 width = 0;
	LegoS32 height = 0;
	sprintf(path, "%s\\%s.bmp", s_captureDir, p_name);
	HRESULT result = CaptureBackBuffer(p_renderer->m_device, path, &width, &height);
	if (SUCCEEDED(result)) {
		sprintf(line, "t=%.2f event=capture file=\"%s\" size=%ldx%ld", p_time, path, width, height);
	}
	else {
		sprintf(line, "t=%.2f event=capture-failed name=%s hr=0x%08lx", p_time, p_name, (LegoU32) result);
	}
	WriteLogLine(line);
}

void ParseCaptureTimes(const LegoChar* p_text)
{
	if (_strnicmp(p_text, "every:", 6) == 0) {
		s_captureEvery = atof(p_text + 6);
		if (s_captureEvery <= 0.0) {
			s_captureEvery = 0.0;
		}
		s_captureEveryNext = s_captureEvery;
		return;
	}
	while (*p_text != '\0' && s_captureCount < (LegoS32) (sizeof(s_captureTimes) / sizeof(s_captureTimes[0]))) {
		double value = atof(p_text);
		LegoS32 at = s_captureCount;
		while (at > 0 && s_captureTimes[at - 1] > value) {
			s_captureTimes[at] = s_captureTimes[at - 1];
			--at;
		}
		s_captureTimes[at] = value;
		++s_captureCount;
		p_text = strchr(p_text, ',');
		if (p_text == NULL) {
			break;
		}
		++p_text;
	}
}

// ---------------------------------------------------------------------------
// Test log state line

LegoU32 s_scenesBegun = 0;
LegoU32 s_sceneCalls = 0;
LegoU32 s_framesSinceLine = 0;
LegoU32 s_drawnSinceLine = 0;
double s_lastLineReal = 0.0;
double s_nextLine = 0.0;
GameObject* s_lastRacer = NULL;
Vector3 s_lastPosition;
double s_lastPositionTime = 0.0;

// "/autobonus" state (the driver is further down).
LegoBool32 s_autoBonus = FALSE;
LegoU8 s_autoKeys[256]; // read by the keyboard merge
LegoU8 s_autoNext[256];
LegoS32 s_autoBonusState = -1;
double s_autoStateStart = 0.0;
LegoS32 s_autoAward = 0;
double s_autoShotAt = 0.0;
LegoU8 s_autoLogged[256];
double s_autoLast = 0.0;
Vector3 s_autoLastPosition;
double s_autoForwardSign = 1.0; // the car's local +Z is its front (checked in game)
double s_autoStuckTime = 0.0;
double s_autoReverseUntil = 0.0;
double s_autoReverseSteer = 0.0;
double s_autoGoalSince = 0.0;
double s_autoBestDistance = 0.0;
double s_autoBestTime = 0.0;
double s_autoDetourUntil = 0.0;
double s_autoDetourSide = 1.0;
LegoS32 s_autoDetours = 0;
LegoS32 s_autoDodge = 0;
LegoS32 s_autoGoal = -2; // pickup index, -1 the target, -2 none
double s_autoSkipUntil[16]; // pickups given up on until this test second
double s_autoSpeed = 0.0;
double s_autoHeading = 0.0;
double s_autoError = 0.0;
Vector3 s_autoGoalPosition;

LegoBool32 IsReadableObject(const void* p_object, LegoU32 p_size)
{
	if (p_object == NULL || IsBadReadPtr(p_object, p_size)) {
		return FALSE;
	}
	LegoU32 table = *(const LegoU32*) p_object;
	return table >= 0x00400000 && table < 0x00800000;
}

void WriteStateLine(double p_time)
{
	LegoChar line[2048];
	size_t used;
	double real = ReadRealSeconds();
	double interval = real - s_lastLineReal;
	double fps = interval > 0.0 ? (double) s_drawnSinceLine / interval : 0.0;
	double loops = interval > 0.0 ? (double) s_framesSinceLine / interval : 0.0;
	s_lastLineReal = real;
	s_drawnSinceLine = 0;
	s_framesSinceLine = 0;

	used = sprintf(
		line,
		"t=%.2f real=%.2f fps=%.1f loops=%.1f sim=%lu simrate=%lu paused=%lu gc=%lu req=%ld",
		p_time,
		real,
		fps,
		loops,
		g_simulationScheduler.m_frame,
		g_simulationFrameRate,
		g_globalPauseController.m_paused,
		g_gameController.m_state,
		g_gameController.m_requestedState
	);
	// Why a frame may not be drawn (BeginScene 0x004dd130): the window state
	// and the scenes begun since the last line.
	used += sprintf(
		line + used,
		" window=%s scenes=%lu/%lu",
		g_mainWindow == NULL                    ? "none"
		: IsIconic(g_mainWindow)                ? "minimised"
		: GetForegroundWindow() == g_mainWindow ? "foreground"
												: "background",
		s_scenesBegun,
		s_sceneCalls
	);
	if (g_displayRenderer != NULL) {
		used += sprintf(line + used, " storage=%lu", g_displayRenderer->m_bufferStoragePolicy);
		if (g_displayRenderer->m_device != NULL) {
			// A windowed device is lost while another program holds a
			// fullscreen display (e.g. a fullscreen copy of the game).
			HRESULT cooperative = g_displayRenderer->m_device->TestCooperativeLevel();
			used += sprintf(
				line + used,
				" device=%s",
				cooperative == D3D_OK                  ? "ok"
				: cooperative == D3DERR_DEVICELOST     ? "lost"
				: cooperative == D3DERR_DEVICENOTRESET ? "notreset"
													   : "error"
			);
		}
	}
	s_scenesBegun = 0;
	s_sceneCalls = 0;
	MenuManager* menu = (MenuManager*) g_gameController.m_menuManager;
	if (menu != NULL && !IsBadReadPtr(menu, sizeof(MenuManager))) {
		used += sprintf(line + used, " menu=%ld menudepth=%ld", (LegoS32) menu->m_unk0x19c, (LegoS32) menu->m_unk0x198);
	}
	GameControllerSession* session = g_gameControllerSession;
	if (session != NULL && !IsBadReadPtr(session, sizeof(GameControllerSession))) {
		used += sprintf(
			line + used,
			" adventure=%lu players=%lu mode=%ld world=%ld track=%ld",
			session->m_unk0x04,
			session->m_unk0x00 + 1,
			session->m_mode,
			session->m_selectedMode,
			session->m_track
		);
	}
	StoryManager* story = g_gameController.m_unk0x8c;
	if (story != NULL && !IsBadReadPtr(story, sizeof(StorySession))) {
		used += sprintf(line + used, " story=%ld", story->m_current.m_unk0x1de4);
		// The three award levels (+0x1dfc, 5 bits each: grip, shield,
		// power as chosen in the award menu) and the reward word with the
		// won bonus games (bit world * 2 + game + 15).
		LegoU32 levels = story->m_current.m_unk0x1dfc;
		used += sprintf(
			line + used,
			" awards=%lu,%lu,%lu rewards=0x%08lx",
			levels & 0xf,
			(levels >> 5) & 0xf,
			(levels >> 10) & 0xf,
			(LegoU32) story->m_current.m_trackLocks.m_values[1]
		);
	}
	FoyerManager* foyer = (FoyerManager*) g_gameController.m_foyerManager;
	if (IsReadableObject(foyer, sizeof(FoyerManager))) {
		used += sprintf(line + used, " foyer=%lu", foyer->m_state);
	}
	RaceManager* race = (RaceManager*) g_gameController.m_raceManager;
	if (IsReadableObject(race, sizeof(RaceManager))) {
		used += sprintf(line + used, " race=%lu racetime=%.2f", race->m_state, (double) race->m_time);
	}
	// A bonus game (session mode 4): manager state, deliveries, load, clock.
	BonusGameManager* bonus = (BonusGameManager*) g_gameController.m_bonusGameManager;
	if (session != NULL && !IsBadReadPtr(session, sizeof(GameControllerSession)) && session->m_mode == 4 &&
		IsReadableObject(bonus, sizeof(BonusGameManager))) {
		used += sprintf(
			line + used,
			" bonus=%lu delivered=%ld/%ld carried=%ld/%ld left=%.1f won=%lu awarded=%lu",
			bonus->m_state,
			bonus->m_delivered,
			bonus->m_needed,
			bonus->m_carried,
			bonus->m_capacity,
			(double) bonus->m_timeLeft,
			bonus->m_won,
			bonus->m_newlyAwarded
		);
		if (session->m_selectedMode == 0) {
			SandyBonusGame* taxi = (SandyBonusGame*) bonus;
			used += sprintf(
				line + used,
				" taxi=%ld passenger=%ld marked=%ld",
				taxi->m_taxiState,
				taxi->m_passenger,
				taxi->m_markedPassenger
			);
		}
		if (s_autoBonus) {
			used += sprintf(
				line + used,
				" auto-goal=%ld goalpos=%.1f,%.1f,%.1f err=%.2f heading=%.2f dodge=%ld",
				s_autoGoal,
				(double) s_autoGoalPosition.m_x,
				(double) s_autoGoalPosition.m_y,
				(double) s_autoGoalPosition.m_z,
				s_autoError,
				s_autoHeading,
				s_autoDodge
			);
		}
	}
	// The first session racer is player 1 (the human in a 1-player race).
	GameObject* racer = NULL;
	if (session != NULL && !IsBadReadPtr(session, sizeof(GameControllerSession))) {
		racer = (GameObject*) session->m_unk0x28[0];
	}
	if (IsReadableObject(racer, sizeof(LegoRacer))) {
		LegoRacer* player = (LegoRacer*) racer;
		Vector3 position = player->m_position;
		used += sprintf(
			line + used,
			" control=%ld pos=%.1f,%.1f,%.1f",
			player->m_control,
			(double) position.m_x,
			(double) position.m_y,
			(double) position.m_z
		);
		if (racer == s_lastRacer && p_time > s_lastPositionTime) {
			double dx = position.m_x - s_lastPosition.m_x;
			double dy = position.m_y - s_lastPosition.m_y;
			double dz = position.m_z - s_lastPosition.m_z;
			used +=
				sprintf(line + used, " speed=%.1f", sqrt(dx * dx + dy * dy + dz * dz) / (p_time - s_lastPositionTime));
		}
		s_lastRacer = racer;
		s_lastPosition = position;
		s_lastPositionTime = p_time;
		CheckPointRacer* progress = player->m_progress;
		if (progress != NULL && !IsBadReadPtr(progress, sizeof(CheckPointRacer))) {
			used += sprintf(
				line + used,
				" lap=%ld laps=%ld place=%ld progress=%.3f checkpoint=%ld",
				progress->m_lap,
				progress->m_lapLimit,
				progress->m_place,
				(double) progress->m_progress,
				progress->m_checkPoint
			);
		}
	}
	else {
		s_lastRacer = NULL;
	}
	if (s_eventCount != 0) {
		LegoU8 keys[256];
		LegoS32 code;
		LegoS32 count = 0;
		ComputeScriptKeys(p_time, keys, FALSE);
		used += sprintf(line + used, " keys=");
		for (code = 0; code < 256; ++code) {
			if (keys[code] != 0 && used + 8 < sizeof(line)) {
				used += sprintf(line + used, count == 0 ? "%02lx" : ",%02lx", code);
				++count;
			}
		}
		if (count == 0) {
			used += sprintf(line + used, "-");
		}
	}
	WriteLogLine(line);
}

// The game ended by itself (WM_QUIT, a start-up failure, exit()).
void __cdecl WriteProcessExitLine()
{
	if (s_log != NULL) {
		// device=0: the game quit during start-up before it had a Direct3D
		// device (seen while another copy held a fullscreen display).
		LegoChar line[96];
		sprintf(
			line,
			"t=%.2f event=exit reason=process device=%d",
			ReadTestSeconds(),
			g_displayRenderer != NULL && g_displayRenderer->m_device != NULL ? 1 : 0
		);
		WriteLogLine(line);
	}
}

// "/savedir DIR": the folder that stands in for the user's documents folder.
// At most this long, so the game's 128-character save paths still fit
// (tools/fork/testhooks.py SAVEDIR_ROOT_LIMIT must agree).
#define FORK_SAVEDIR_ROOT_LIMIT 64
LegoChar s_saveRoot[MAX_PATH];

// Stands in for SHFOLDER's SHGetFolderPathA once "/savedir" patched the
// import: every user-folder query answers the test folder, so the game's
// "Games\LEGO Racers 2" (saves, settings, photos) is built inside it.
HRESULT WINAPI ForkSaveDirFolderPath(HWND, int, HANDLE, DWORD, LPSTR p_path)
{
	strcpy(p_path, s_saveRoot);
	return S_OK;
}

// Points this executable's import of p_import (by name) at p_replacement, so
// the retail-matching callers stay unchanged; the import's previous target goes
// to p_original when given. Calls made from this file go through the same
// import, so a replacement must call the previous target, never the import.
// Returns FALSE if the import was not found.
LegoBool32 PatchImport(const LegoChar* p_import, void* p_replacement, void** p_original = NULL)
{
	LegoU8* base = (LegoU8*) GetModuleHandle(NULL);
	IMAGE_NT_HEADERS* headers = (IMAGE_NT_HEADERS*) (base + ((IMAGE_DOS_HEADER*) base)->e_lfanew);
	IMAGE_DATA_DIRECTORY* directory = &headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
	if (directory->VirtualAddress == 0) {
		return FALSE;
	}
	for (IMAGE_IMPORT_DESCRIPTOR* module = (IMAGE_IMPORT_DESCRIPTOR*) (base + directory->VirtualAddress); module->Name != 0;
		 ++module) {
		if (module->OriginalFirstThunk == 0) {
			continue;
		}
		// 32-bit thunks: a name entry's offset (or an ordinal) and the bound slot.
		DWORD* names = (DWORD*) (base + module->OriginalFirstThunk);
		DWORD* slots = (DWORD*) (base + module->FirstThunk);
		for (; *names != 0; ++names, ++slots) {
			if ((*names & 0x80000000) != 0) {
				continue;
			}
			IMAGE_IMPORT_BY_NAME* name = (IMAGE_IMPORT_BY_NAME*) (base + *names);
			if (strcmp((const char*) name->Name, p_import) != 0) {
				continue;
			}
			DWORD oldProtect;
			if (!VirtualProtect(slots, sizeof(*slots), PAGE_READWRITE, &oldProtect)) {
				return FALSE;
			}
			if (p_original != NULL) {
				*p_original = (void*) *slots;
			}
			*slots = (DWORD) p_replacement;
			VirtualProtect(slots, sizeof(*slots), oldProtect, &oldProtect);
			return TRUE;
		}
	}
	return FALSE;
}

// The user-folder query is SHGetFolderPathA (GameController::BuildUserDataPath
// 0x0040a7d0 is its only caller).
LegoBool32 PatchUserFolderImport()
{
	return PatchImport("SHGetFolderPathA", (void*) &ForkSaveDirFolderPath);
}

// "/allowmultiple": the input poll mutex (InputControllerManager, retail
// "ATDControlInterfacePollMutex", created at 0x004b9500 and opened before
// every poll at 0x004b94c0) gets a per-process name, as the instance mutex
// does in gameentry.cpp. With one name for all copies, a copy's poll found
// the mutex held by another copy's poll and was skipped. The retail callers
// stay unchanged: the CreateMutexA and OpenMutexA imports are redirected and
// rename only that mutex.
const LegoChar s_pollMutexName[] = "ATDControlInterfacePollMutex";
LegoChar s_processPollMutexName[64];
typedef HANDLE(WINAPI* CreateMutexFunction)(LPSECURITY_ATTRIBUTES, BOOL, LPCSTR);
typedef HANDLE(WINAPI* OpenMutexFunction)(DWORD, BOOL, LPCSTR);
CreateMutexFunction s_createMutex;
OpenMutexFunction s_openMutex;

LPCSTR ProcessMutexName(LPCSTR p_name)
{
	if (p_name != NULL && strcmp(p_name, s_pollMutexName) == 0) {
		return s_processPollMutexName;
	}
	return p_name;
}

HANDLE WINAPI ForkCreateMutex(LPSECURITY_ATTRIBUTES p_attributes, BOOL p_owned, LPCSTR p_name)
{
	return s_createMutex(p_attributes, p_owned, ProcessMutexName(p_name));
}

HANDLE WINAPI ForkOpenMutex(DWORD p_access, BOOL p_inherit, LPCSTR p_name)
{
	return s_openMutex(p_access, p_inherit, ProcessMutexName(p_name));
}

// ---------------------------------------------------------------------------
// "/autobonus": a test driver for the bonus games. While a bonus game is
// being played (bonus game manager state 2) it presses player 1's keys (this
// PC's WASD set: W accelerate, A/D steer, S brake, X reverse, E talk) to
// drive to the nearest shown pickup, then to the target, and stops there
// until the load is delivered; in the Sandy taxi game it drives to the
// nearest waiting passenger, presses E, and drives to his drop-off. In the
// "press a button" state it taps SPACE. The game itself is untouched: the
// keys go in through the same keyboard read as "/inputscript", and every
// change of the keys is logged (event=autokey) so a run can be turned into a
// key script. Real driving with the real physics, not a teleport.


enum {
	e_dikW = 0x11,
	e_dikE = 0x12,
	e_dikA = 0x1e,
	e_dikS = 0x1f,
	e_dikD = 0x20,
	e_dikX = 0x2d,
	e_dikSpace = 0x39
};

const Vector3* GetAutoObjectPosition(GameObject* p_object)
{
	PhysicalLifecycleState* state = (PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58);
	return DecompThiscall(&state->GetTransformDispatch()->m_position, state);
}

double AutoDistanceXZ(const Vector3* p_a, const Vector3* p_b)
{
	double dx = p_a->m_x - p_b->m_x;
	double dz = p_a->m_z - p_b->m_z;
	return sqrt(dx * dx + dz * dz);
}

void LogAutoKeys(double p_now)
{
	// Built in s_autoNext, published whole for the input poll thread.
	memcpy(s_autoKeys, s_autoNext, sizeof(s_autoKeys));
	LegoS32 code;
	for (code = 0; code < 256; ++code) {
		if (s_autoKeys[code] != s_autoLogged[code]) {
			LegoChar line[96];
			sprintf(line, "t=%.2f event=autokey code=0x%02lx down=%ld", p_now, code, (LegoS32) s_autoKeys[code]);
			WriteLogLine(line);
			s_autoLogged[code] = s_autoKeys[code];
		}
	}
}

double AutoAngle(double p_angle)
{
	while (p_angle > 3.14159265) {
		p_angle -= 2 * 3.14159265;
	}
	while (p_angle < -3.14159265) {
		p_angle += 2 * 3.14159265;
	}
	return p_angle;
}

// Steers towards p_goal: W (unless p_stop), A or D by the heading error.
// Stuck (no speed for 1.5 s): back off for 1.5 s. No progress towards the
// goal for 8 s: a detour, 5 s at 80 degrees to the goal's direction,
// alternating sides.
void AutoSteer(double p_now, LegoRacer* p_racer, const Vector3* p_goal, LegoBool32 p_stop)
{
	Matrix3 matrix;
	matrix.FUN_004a4d30(&p_racer->m_orientation.m_x);
	double fx = matrix.m_values[0][2] * s_autoForwardSign;
	double fz = matrix.m_values[2][2] * s_autoForwardSign;
	double gx = p_goal->m_x - p_racer->m_position.m_x;
	double gz = p_goal->m_z - p_racer->m_position.m_z;
	double distance = sqrt(gx * gx + gz * gz);
	double heading = atan2(fx, fz);
	double wanted = atan2(gx, gz);

	// Progress check (a new goal resets it).
	if (p_goal->m_x != s_autoGoalPosition.m_x || p_goal->m_z != s_autoGoalPosition.m_z) {
		s_autoBestDistance = distance;
		s_autoBestTime = p_now;
	}
	else if (distance < s_autoBestDistance - 5.0) {
		s_autoBestDistance = distance;
		s_autoBestTime = p_now;
		s_autoDetours = 0;
	}
	else if (!p_stop && p_now - s_autoBestTime > 8.0 && p_now >= s_autoDetourUntil) {
		// Back off (longer each time in a row), then drive across.
		double back = 1.5 + (s_autoDetours < 4 ? s_autoDetours : 4);
		++s_autoDetours;
		s_autoDetourSide = -s_autoDetourSide;
		s_autoReverseUntil = p_now + back;
		s_autoReverseSteer = s_autoDetourSide;
		s_autoDetourUntil = p_now + back + 5.0;
		s_autoBestTime = p_now + back + 5.0;
		s_autoBestDistance = distance;
	}
	if (p_now < s_autoDetourUntil) {
		wanted += s_autoDetourSide * 1.4;
	}
	// Keep away from the other racers (the chasers): a hit drops the load.
	GameControllerSession* session = g_gameControllerSession;
	s_autoDodge = 0;
	for (LegoS32 other = 1; other < 8 && distance > 15.0; ++other) {
		LegoRacer* racer = (LegoRacer*) session->m_unk0x28[other];
		if (racer == NULL || (GameObject*) racer == (GameObject*) p_racer ||
			!IsReadableObject(racer, sizeof(LegoRacer))) {
			continue;
		}
		double ox = racer->m_position.m_x - p_racer->m_position.m_x;
		double oz = racer->m_position.m_z - p_racer->m_position.m_z;
		double away = sqrt(ox * ox + oz * oz);
		double side = AutoAngle(atan2(ox, oz) - heading);
		if (away < 45.0 && fabs(side) < 1.5 && away < distance) {
			wanted = heading + (side > 0 ? -1.0 : 1.0);
			s_autoDodge = other;
			break;
		}
	}
	double error = AutoAngle(wanted - heading);
	s_autoHeading = heading;
	s_autoError = error;
	s_autoGoalPosition = *p_goal;

	if (p_now < s_autoReverseUntil) {
		s_autoNext[e_dikX] = 1;
		s_autoNext[s_autoReverseSteer > 0 ? e_dikD : e_dikA] = 1;
		return;
	}
	if (p_stop) {
		if (s_autoSpeed > 3.0) {
			s_autoNext[e_dikS] = 1;
		}
		s_autoStuckTime = 0.0;
		return;
	}
	// Positive error: the goal is to the car's right (A lowers the heading
	// atan2(x, z), D raises it; checked in game).
	// Small errors: steer for part of each 0.2 s (less weaving).
	LegoBool32 steer = fabs(error) >= 0.4 || fmod(p_now, 0.2) < 0.2 * fabs(error) / 0.4;
	if (error > 0.05 && steer) {
		s_autoNext[e_dikD] = 1;
	}
	else if (error < -0.05 && steer) {
		s_autoNext[e_dikA] = 1;
	}
	if (fabs(error) > 2.0 && s_autoSpeed > 25.0) {
		s_autoNext[e_dikS] = 1; // a tight turn: slow down first
	}
	else if (distance < 30.0 && fabs(error) > 0.7 && p_now >= s_autoDetourUntil) {
		// Close but facing away: turn slowly instead of circling it.
		if (s_autoSpeed > 12.0) {
			s_autoNext[e_dikS] = 1;
		}
		else if (fmod(p_now, 0.5) < 0.25) {
			s_autoNext[e_dikW] = 1;
		}
	}
	else {
		s_autoNext[e_dikW] = 1;
	}
	// Stuck against something: back off for 1.5 s, steering the other way.
	if (s_autoSpeed < 2.5) {
		s_autoStuckTime += p_now - s_autoLast;
		if (s_autoStuckTime > 1.5) {
			s_autoStuckTime = 0.0;
			s_autoReverseUntil = p_now + 1.5;
			s_autoReverseSteer = error > 0 ? -1.0 : 1.0;
		}
	}
	else {
		s_autoStuckTime = 0.0;
	}
}

void UpdateAutoBonus(double p_now)
{
	memset(s_autoNext, 0, sizeof(s_autoNext));
	double elapsed = p_now - s_autoLast;
	BonusGameManager* manager = (BonusGameManager*) g_gameController.m_bonusGameManager;
	GameControllerSession* session = g_gameControllerSession;
	// Every change of the manager's state is logged, and a frame is saved
	// 1.2 s later (the won message, which blinks, the award menu, the results).
	if (session != NULL && session->m_mode == 4 && IsReadableObject(manager, sizeof(BonusGameManager)) &&
		manager->m_state != s_autoBonusState) {
		LegoChar line[160];
		sprintf(
			line,
			"t=%.2f event=bonus-state from=%ld to=%lu delivered=%ld/%ld left=%.1f",
			p_now,
			s_autoBonusState,
			manager->m_state,
			manager->m_delivered,
			manager->m_needed,
			(double) manager->m_timeLeft
		);
		WriteLogLine(line);
		s_autoBonusState = (LegoS32) manager->m_state;
		s_autoStateStart = p_now;
		s_autoShotAt = p_now + 1.2;
	}
	if (session != NULL && session->m_mode == 4 && IsReadableObject(manager, sizeof(BonusGameManager))) {
		// The menus after a game: in the award menu (state 5) DOWN K times,
		// then RETURN; in the Adventure's results menu (state 7) RETURN
		// (CONTINUE: back to the island). 3 s after the menu opens.
		double since = p_now - s_autoStateStart - 3.0;
		if (manager->m_state == BonusGameManager::e_stateAwardMenu && since >= 0.0) {
			LegoS32 step = (LegoS32) (since / 0.5);
			LegoBool32 pressed = since - step * 0.5 < 0.2;
			if (step < s_autoAward) {
				s_autoNext[0xd0] = pressed ? 1 : 0; // DOWN
			}
			else if (step == s_autoAward + 1) {
				s_autoNext[0x1c] = pressed ? 1 : 0; // RETURN
			}
		}
		else if (manager->m_state == BonusGameManager::e_stateResults && session->m_unk0x04 != 0 && since >= 0.0 &&
				 since < 0.2) {
			s_autoNext[0x1c] = 1;
		}
	}
	if (s_autoShotAt > 0.0 && p_now >= s_autoShotAt) {
		s_liveShot = TRUE;
		s_autoShotAt = 0.0;
	}
	if (session == NULL || session->m_mode != 4 || !IsReadableObject(manager, sizeof(BonusGameManager)) ||
		!IsReadableObject(manager->m_racer, sizeof(LegoRacer))) {
		s_autoLast = p_now;
		LogAutoKeys(p_now);
		return;
	}
	LegoRacer* racer = (LegoRacer*) manager->m_racer;
	if (elapsed > 0.0) {
		double dx = racer->m_position.m_x - s_autoLastPosition.m_x;
		double dz = racer->m_position.m_z - s_autoLastPosition.m_z;
		double speed = sqrt(dx * dx + dz * dz) / elapsed;
		s_autoSpeed = s_autoSpeed * 0.8 + speed * 0.2;
	}
	s_autoLastPosition = racer->m_position;

	if (manager->m_state == BonusGameManager::e_stateWaitStart) {
		// A press after a release: tap W (accelerate).
		s_autoNext[e_dikW] = fmod(p_now, 0.6) < 0.3 ? 1 : 0;
	}
	else if (manager->m_state == BonusGameManager::e_statePlaying) {
		LegoBool32 sandy = session->m_selectedMode == 0;
		const Vector3* position = &racer->m_position;
		if (sandy) {
			SandyBonusGame* taxi = (SandyBonusGame*) manager;
			if (taxi->m_taxiState == SandyBonusGame::e_taxiEmpty) {
				LegoS32 best = -1;
				double bestDistance = 1e30;
				for (LegoS32 i = 0; i < taxi->m_pickupCount && i < 16; ++i) {
					LegoS32 state = taxi->m_passengerStates[i];
					if ((state == 0 || state == 1) && p_now >= s_autoSkipUntil[i]) {
						// The whole trip: to the passenger, then to his drop-off.
						const Vector3* at = GetAutoObjectPosition(taxi->m_pickups[i]);
						double distance = AutoDistanceXZ(position, at);
						if (taxi->m_targets[i] != NULL) {
							distance += AutoDistanceXZ(at, GetAutoObjectPosition(taxi->m_targets[i]));
						}
						if (distance < bestDistance) {
							bestDistance = distance;
							best = i;
						}
					}
				}
				if (best != s_autoGoal) {
					s_autoGoal = best;
					s_autoGoalSince = p_now;
				}
				if (best >= 0) {
					Vector3 goal = *GetAutoObjectPosition(taxi->m_pickups[best]);
					LegoBool32 atPassenger = taxi->m_markedPassenger != -1 && AutoDistanceXZ(position, &goal) < 12.0;
					AutoSteer(p_now, racer, &goal, atPassenger);
					if (atPassenger && s_autoSpeed < 4.0) {
						s_autoNext[e_dikE] = fmod(p_now, 0.6) < 0.3 ? 1 : 0;
					}
					if (p_now - s_autoGoalSince > 60.0) {
						s_autoSkipUntil[best] = p_now + 60.0;
					}
				}
			}
			else if (taxi->m_taxiState == SandyBonusGame::e_taxiCarrying && taxi->m_passenger >= 0 &&
					 taxi->m_passenger < 16 && taxi->m_targets[taxi->m_passenger] != NULL) {
				Vector3 goal = *GetAutoObjectPosition(taxi->m_targets[taxi->m_passenger]);
				AutoSteer(p_now, racer, &goal, AutoDistanceXZ(position, &goal) < 8.0);
				s_autoGoal = -1;
			}
		}
		else {
			LegoS32 best = -1;
			double bestDistance = 1e30;
			for (LegoS32 i = 0; i < manager->m_pickupCount && i < 16; ++i) {
				BonusPickup* pickup = (BonusPickup*) manager->m_pickups[i];
				if (pickup != NULL && pickup->m_state == BonusPickup::e_stateShown && p_now >= s_autoSkipUntil[i]) {
					const Vector3* at = GetAutoObjectPosition(pickup);
					double distance = AutoDistanceXZ(position, at) + 3.0 * fabs(at->m_y - position->m_y);
					if (distance < bestDistance) {
						bestDistance = distance;
						best = i;
					}
				}
			}
			double targetDistance = AutoDistanceXZ(position, &manager->m_targetPosition);
			// Deliver when full, when nothing is left to take, when the load
			// finishes the game, or when the target is the nearer stop with
			// two or more on board. Outside Dino the load is delivered at
			// three: a chaser's hit drops the whole load (Mars, Xalax), and
			// on Arctic the fifth balloon floats the car away for 8.5 s.
			LegoS32 full = session->m_selectedMode == 2 ? manager->m_capacity : 3;
			LegoBool32 deliver = manager->m_carried > 0 &&
								 (manager->m_carried >= full || best < 0 ||
								  manager->m_delivered + manager->m_carried >= manager->m_needed ||
								  (manager->m_carried >= 2 && targetDistance < bestDistance * 1.2) ||
								  targetDistance < bestDistance * 0.5);
			LegoS32 goalIndex = deliver ? -1 : best;
			if (goalIndex != s_autoGoal) {
				s_autoGoal = goalIndex;
				s_autoGoalSince = p_now;
			}
			if (deliver) {
				AutoSteer(p_now, racer, &manager->m_targetPosition, targetDistance < 10.0);
			}
			else if (best >= 0) {
				AutoSteer(p_now, racer, GetAutoObjectPosition(manager->m_pickups[best]), FALSE);
				if (p_now - s_autoGoalSince > 30.0) {
					s_autoSkipUntil[best] = p_now + 60.0; // unreachable for now: try another
				}
			}
		}
	}
	s_autoLast = p_now;
	LogAutoKeys(p_now);
}

} // namespace

void ForkTestHooksStartup()
{
	if (s_started) {
		return;
	}
	s_started = TRUE;
	QueryPerformanceFrequency(&s_counterFrequency);
	QueryPerformanceCounter(&s_startCounter);
	InitializeCriticalSection(&s_logLock);
	InitializeCriticalSection(&s_scriptLock);

	const LegoChar* commandLine = GetCommandLineA();
	LegoChar argument[MAX_PATH];
	LegoChar path[MAX_PATH];
	const LegoChar* option;

	option = FindOption(commandLine, "/testlog");
	if (option != NULL) {
		ReadArgument(option, argument, sizeof(argument));
		ResolveTestPath(argument, path, sizeof(path));
		s_log = fopen(path, "w");
	}
	option = FindOption(commandLine, "/exitafter");
	if (option != NULL) {
		ReadArgument(option, argument, sizeof(argument));
		s_exitAfter = atof(argument);
	}
	option = FindOption(commandLine, "/capture");
	if (option != NULL) {
		option = ReadArgument(option, path, sizeof(path));
		ResolveTestPath(path, s_captureDir, sizeof(s_captureDir));
		ReadArgument(option, argument, sizeof(argument));
		if (s_captureDir[0] != '\0') {
			CreateDirectory(s_captureDir, NULL);
			ParseCaptureTimes(argument);
		}
	}
	if (s_log != NULL) {
		LegoChar line[MAX_PATH + 256];
		sprintf(
			line,
			"t=0.00 event=start pid=%lu exitafter=%.2f capture=\"%s\" captures=%ld every=%.2f",
			GetCurrentProcessId(),
			s_exitAfter,
			s_captureDir,
			s_captureCount,
			s_captureEvery
		);
		WriteLogLine(line);
		SetUnhandledExceptionFilter(WriteCrashLine);
		atexit(WriteProcessExitLine);
	}
	option = FindOption(commandLine, "/inputlive");
	if (option != NULL) {
		ReadArgument(option, argument, sizeof(argument));
		ResolveTestPath(argument, s_livePath, sizeof(s_livePath));
	}
	option = FindOption(commandLine, "/autobonus");
	s_autoBonus = option != NULL;
	if (option != NULL) {
		// "/autobonus K": the award to take in the Adventure's award menu
		// (0 the first option, 1 the second, 2 the third); default 0.
		ReadArgument(option, argument, sizeof(argument));
		if (argument[0] >= '0' && argument[0] <= '2' && strlen(argument) == 1) {
			s_autoAward = argument[0] - '0';
		}
	}
	option = FindOption(commandLine, "/inputscript");
	if (option != NULL) {
		ReadArgument(option, argument, sizeof(argument));
		ResolveTestPath(argument, path, sizeof(path));
		LoadInputScript(path);
	}
	// "/savedir DIR": the game's user folder (saves, LR2.cfg, photos) becomes
	// DIR\Games\LEGO Racers 2, so a test never touches the user's own saves.
	// A name without a drive or leading slash is a folder under
	// %LR2_SAVEDIR_BASE% (set by the test tools; not the copy's TEMP, which is
	// too deep), else %LOCALAPPDATA%\lr2u: the game
	// keeps the save paths in 128-character buffers (CharBuffer128), so a
	// root longer than FORK_SAVEDIR_ROOT_LIMIT is refused.
	option = FindOption(commandLine, "/savedir");
	if (option != NULL) {
		ReadArgument(option, argument, sizeof(argument));
		LegoBool32 absolute = argument[0] == '\\' || argument[0] == '/' || (argument[0] != '\0' && argument[1] == ':');
		s_saveRoot[0] = '\0';
		if (absolute) {
			strncpy(s_saveRoot, argument, sizeof(s_saveRoot) - 1);
			s_saveRoot[sizeof(s_saveRoot) - 1] = '\0';
		}
		else {
			// The test tools name the base folder in LR2_SAVEDIR_BASE (under
			// their own TEMP); without it, %LOCALAPPDATA%\lr2u.
			DWORD length = GetEnvironmentVariable("LR2_SAVEDIR_BASE", path, sizeof(path));
			if (length == 0 || length >= sizeof(path)) {
				length = GetEnvironmentVariable("LOCALAPPDATA", path, sizeof(path));
				if (length != 0 && length + 6 < sizeof(path)) {
					strcat(path, "\\lr2u");
				}
				else {
					length = 0;
				}
			}
			if (length != 0 && strlen(path) + strlen(argument) + 2 < sizeof(path)) {
				CreateDirectory(path, NULL);
				sprintf(s_saveRoot, "%s\\%s", path, argument);
			}
		}
		LegoBool32 fits = s_saveRoot[0] != '\0' && strlen(s_saveRoot) <= FORK_SAVEDIR_ROOT_LIMIT;
		if (fits) {
			CreateDirectory(s_saveRoot, NULL);
		}
		LegoBool32 patched = fits && PatchUserFolderImport();
		if (s_log != NULL) {
			LegoChar line[MAX_PATH + 64];
			sprintf(line, "t=0.00 event=savedir dir=\"%s\" patched=%d", s_saveRoot, patched ? 1 : 0);
			WriteLogLine(line);
		}
		if (!patched) {
			// Never fall back to the user's real folder.
			ExitProcess(3);
		}
	}
	if (FindOption(commandLine, "/allowmultiple") != NULL) {
		sprintf(s_processPollMutexName, "%s %lu", s_pollMutexName, GetCurrentProcessId());
		// Both or neither: a renamed mutex that the poll opens by the old name
		// would never be found, and input would stop.
		LegoBool32 patched = PatchImport("CreateMutexA", (void*) &ForkCreateMutex, (void**) &s_createMutex);
		if (patched && !PatchImport("OpenMutexA", (void*) &ForkOpenMutex, (void**) &s_openMutex)) {
			PatchImport("CreateMutexA", (void*) s_createMutex);
			patched = FALSE;
		}
		if (s_log != NULL) {
			LegoChar line[128];
			sprintf(line, "t=0.00 event=pollmutex name=\"%s\" patched=%d", s_processPollMutexName, patched ? 1 : 0);
			WriteLogLine(line);
		}
	}
}

LegoBool32 ForkTestHooksWantRenderInactive()
{
	return s_captureDir[0] != '\0';
}

LegoFloat ForkTestHooksTime()
{
	return (LegoFloat) ReadTestSeconds();
}

void ForkTestHooksSceneBegun(LegoBool32 p_began)
{
	s_sceneBegun = p_began == 1;
	++s_sceneCalls;
	if (p_began == 1) {
		++s_scenesBegun;
	}
}

void ForkTestHooksBeforePresent(DisplayRenderer* p_renderer)
{
	if (!s_started) {
		return;
	}
	double now = ReadTestSeconds();
	LegoBool32 drawn = s_sceneBegun;
	s_sceneBegun = FALSE;
	++s_framesSinceLine;
	if (drawn) {
		++s_drawnSinceLine;
	}

	PollLiveInput(now);
	if (s_autoBonus) {
		UpdateAutoBonus(now);
	}

	// Key events reached since the last frame (the keys themselves go in at
	// every keyboard read).
	while (s_log != NULL && s_eventLogged < s_eventCount && s_events[s_eventLogged].m_time <= now) {
		LegoChar line[96];
		sprintf(
			line,
			"t=%.2f event=key at=%.2f code=0x%02lx down=%ld",
			now,
			s_events[s_eventLogged].m_time,
			s_events[s_eventLogged].m_code,
			(LegoS32) (s_events[s_eventLogged].m_down ? 1 : 0)
		);
		WriteLogLine(line);
		++s_eventLogged;
	}

	if (s_log != NULL && now >= s_nextLine) {
		WriteStateLine(now);
		while (s_nextLine <= now) {
			s_nextLine += 1.0;
		}
	}

	if (s_captureDir[0] != '\0' && drawn && p_renderer != NULL) {
		LegoChar name[48];
		if (s_captureNext < s_captureCount && now >= s_captureTimes[s_captureNext]) {
			sprintf(name, "shot-%07.2fs", s_captureTimes[s_captureNext]);
			CaptureFrame(p_renderer, now, name);
			while (s_captureNext < s_captureCount && now >= s_captureTimes[s_captureNext]) {
				++s_captureNext;
			}
		}
		if (s_liveShot) {
			s_liveShot = FALSE;
			sprintf(name, "shot-live-%07.2fs", now);
			CaptureFrame(p_renderer, now, name);
		}
		if (s_liveBurst > 0 && now >= s_liveBurstNext) {
			--s_liveBurst;
			s_liveBurstNext = now + s_liveBurstInterval;
			sprintf(name, "shot-burst-%07.3fs", now);
			CaptureFrame(p_renderer, now, name);
		}
		if (s_captureEvery > 0.0 && now >= s_captureEveryNext) {
			sprintf(name, "shot-%07.2fs", s_captureEveryNext);
			CaptureFrame(p_renderer, now, name);
			while (s_captureEveryNext <= now) {
				s_captureEveryNext += s_captureEvery;
			}
		}
	}

	if (s_exitAfter >= 0.0 && now >= s_exitAfter) {
		// The last frame, when one was drawn; otherwise wait up to two more
		// test seconds for one.
		if (s_captureDir[0] != '\0' && p_renderer != NULL) {
			if (!drawn && now < s_exitAfter + 2.0) {
				return;
			}
			if (drawn) {
				CaptureFrame(p_renderer, now, "end");
			}
			else {
				LegoChar line[80];
				sprintf(line, "t=%.2f event=capture-failed name=end reason=no-frame-drawn", now);
				WriteLogLine(line);
			}
		}
		if (s_log != NULL) {
			WriteStateLine(now);
			LegoChar line[64];
			sprintf(line, "t=%.2f event=exit reason=exitafter", now);
			WriteLogLine(line);
			fclose(s_log);
			s_log = NULL;
		}
		// No shutdown: nothing is saved and the copy ends at once, as when a
		// test runner kills it.
		TerminateProcess(GetCurrentProcess(), 0);
	}
}

void ForkTestHooksMergeKeyboard(LegoU8* p_keyState)
{
	if (s_eventCount == 0 && s_livePath[0] == '\0' && !s_autoBonus) {
		return;
	}
	LegoU8 keys[256];
	LegoS32 code;
	ComputeScriptKeys(ReadTestSeconds(), keys, TRUE);
	for (code = 0; code < 256; ++code) {
		// "/autobonus" keys too (s_autoKeys, set on the main thread).
		if (keys[code] != 0 || (s_autoBonus && s_autoKeys[code] != 0)) {
			p_keyState[code] |= 0x80;
		}
	}
}

LegoBool32 ForkTestHooksScriptKeyDown(LegoU32 p_dik)
{
	if ((s_eventCount == 0 && s_livePath[0] == '\0') || p_dik >= 256) {
		return FALSE;
	}
	LegoU8 keys[256];
	ComputeScriptKeys(ReadTestSeconds(), keys, FALSE);
	return keys[p_dik] != 0;
}

void ForkTestHooksGuard(LegoU32 p_originalAddress)
{
	LegoChar line[96];
	sprintf(line, "t=%.2f event=guard addr=0x%08lx", s_started ? ReadTestSeconds() : 0.0, p_originalAddress);
	WriteLogLine(line);
}
