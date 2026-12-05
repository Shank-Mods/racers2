// Host layer, SDL2 backend of the application and window interface
// (docs/platform-layer.md, stage 2; interface in platform/host/hostapp.h).
// A skeleton: one main window, the event pump turned into the messages the
// game's window procedure and loop expect (close, activate/deactivate,
// minimise/restore, typed characters, quit), message boxes, the cursor.
// Keyboard, mouse and controllers (stage 3) are hostinputsdl.cpp, fed from
// this pump; the renderer (and so the window's OpenGL flag) is stage 5.
//
// Compiled when LR2_HOST_SDL is 1 (with SDL2's include folder on the path
// and SDL2 linked). This PC has no SDL2: tools/fork/portable_check.py
// compile-checks this file against port/sdl2-stub/SDL.h, which declares the
// SDL2 functions used here with SDL2's signatures.
#include "platform/host/hostapp.h"

#if LR2_PLATFORM_LAYER && LR2_HOST_SDL

#include "hostsdl.h"

#include <SDL.h>
#include <stdlib.h>
#include <string.h>

#if LR2_HOST_POSIX
#include <unistd.h>
#endif

// The game has one window (the development-mode child view is the window
// itself here). Its handle is the SDL_Window pointer.
static SDL_Window* s_window = NULL;
static WNDPROC s_windowProcedure = NULL;
static LegoBool32 s_closeQueued = FALSE;
static LegoS32 s_cursorCount = 0;
static LegoS16 s_f10Pressed = 0;
static LegoS16 s_escapePressed = 0;

// Posted messages waiting for the loop (a ring).
#define HOST_SDL_QUEUE_SIZE 64
static MSG s_queue[HOST_SDL_QUEUE_SIZE];
static LegoU32 s_queueRead = 0;
static LegoU32 s_queueWrite = 0;
static LegoBool32 s_quitPosted = FALSE;
static LegoS32 s_quitCode = 0;

static HWND HostSdlHandle()
{
	return (HWND) s_window;
}

static void HostSdlPost(UINT p_message, WPARAM p_wParam, LPARAM p_lParam)
{
	LegoU32 next = (s_queueWrite + 1) % HOST_SDL_QUEUE_SIZE;
	if (next == s_queueRead) {
		return; // full: drop, as a full Win32 queue does
	}
	MSG* message = &s_queue[s_queueWrite];
	memset(message, 0, sizeof(*message));
	message->hwnd = HostSdlHandle();
	message->message = p_message;
	message->wParam = p_wParam;
	message->lParam = p_lParam;
	message->time = SDL_GetTicks();
	s_queueWrite = next;
}

// One UTF-8 character of typed text as the game's single-byte character
// (Latin-1); others are dropped.
static void HostSdlPostText(const char* p_text)
{
	const unsigned char* cursor = (const unsigned char*) p_text;
	while (*cursor != 0) {
		LegoU32 character = *cursor++;
		if (character >= 0xc0 && character < 0xe0 && (*cursor & 0xc0) == 0x80) {
			character = ((character & 0x1f) << 6) | (*cursor++ & 0x3f);
		}
		else if (character >= 0x80) {
			while ((*cursor & 0xc0) == 0x80) {
				++cursor;
			}
			continue;
		}
		if (character < 0x100) {
			HostSdlPost(WM_CHAR, (WPARAM) character, 1);
		}
	}
}

// Turns one SDL event into messages for the game; the input backend
// (hostinputsdl.cpp) sees every event first.
static void HostSdlTranslate(const SDL_Event* p_event)
{
	HostSdlInputEvent(p_event);
	switch (p_event->type) {
	case SDL_QUIT:
		if (s_window != NULL && !s_closeQueued) {
			s_closeQueued = TRUE;
			HostSdlPost(WM_CLOSE, 0, 0);
		}
		break;
	case SDL_WINDOWEVENT:
		switch (p_event->window.event) {
		case SDL_WINDOWEVENT_CLOSE:
			if (s_window != NULL && !s_closeQueued) {
				s_closeQueued = TRUE;
				HostSdlPost(WM_CLOSE, 0, 0);
			}
			break;
		case SDL_WINDOWEVENT_FOCUS_GAINED:
			HostSdlPost(WM_ACTIVATE, WA_ACTIVE, 0);
			HostSdlPost(WM_ACTIVATEAPP, 1, 0);
			break;
		case SDL_WINDOWEVENT_FOCUS_LOST:
			HostSdlPost(WM_ACTIVATE, WA_INACTIVE, 0);
			HostSdlPost(WM_ACTIVATEAPP, 0, 0);
			break;
		case SDL_WINDOWEVENT_MINIMIZED:
			HostSdlPost(WM_SIZE, SIZE_MINIMIZED, 0);
			break;
		case SDL_WINDOWEVENT_RESTORED: {
			int width = 0;
			int height = 0;
			if (s_window != NULL) {
				SDL_GetWindowSize(s_window, &width, &height);
			}
			HostSdlPost(WM_SIZE, SIZE_RESTORED, (LPARAM) ((width & 0xffff) | ((height & 0xffff) << 16)));
			break;
		}
		}
		break;
	case SDL_TEXTINPUT:
		HostSdlPostText(p_event->text.text);
		break;
	case SDL_KEYDOWN:
		// Enter and Backspace as characters too, as Win32's TranslateMessage
		// makes them (SDL's text input has neither): the network chat
		// (network/networkapplayer.cpp UpdateNetworkChat) sends its line on
		// 13 and deletes on 8.
		if (p_event->key.keysym.scancode == SDL_SCANCODE_RETURN ||
			p_event->key.keysym.scancode == SDL_SCANCODE_KP_ENTER) {
			HostSdlPost(WM_CHAR, 13, 1);
		}
		else if (p_event->key.keysym.scancode == SDL_SCANCODE_BACKSPACE) {
			HostSdlPost(WM_CHAR, 8, 1);
		}
		// The main loop's screenshot key; the game's keyboard reads the same
		// events through HostSdlInputEvent.
		if (p_event->key.keysym.scancode == SDL_SCANCODE_F10) {
			s_f10Pressed = 1;
		}
		// The movie player's skip key (video/movieportable.cpp).
		if (p_event->key.keysym.scancode == SDL_SCANCODE_ESCAPE) {
			s_escapePressed = 1;
		}
		break;
	}
}

// Test aid, no retail counterpart: LR2_SDL_EVENTS="<seconds>:<what>; ..."
// pushes real SDL events into SDL's queue at those times (seconds since
// SDL started), so a test run in the background exercises the same path
// as a player's keys and window: they reach the input backend and the
// window messages through this pump, unlike the test hooks' /inputscript,
// which merges keys into the game's keyboard read. <what> is one of
//   focus | blur          the window gains / loses the keyboard focus; from
//                         "focus" to "blur" the script holds the focus: the
//                         system's own focus changes are ignored (a copy in
//                         the background gains and loses the real focus
//                         as other windows come and go)
//   down <key> | up <key> a key by SDL's scancode name ("Return", "Down")
//   tap <key>             down, and up 0.1 s later
//   close | quit          the window's close button / SDL_QUIT
//   text <characters>     typed text (SDL_TEXTINPUT, one event per
//                         character, 0.1 s apart; "_" types a space)
//   paddown <button> | padup <button> | padtap <button>
//                         a button ("a", "start", "dpdown": SDL's game
//                         controller names) of the first of SDL's virtual
//                         pads (LR2_SDL_VIRTUAL_PADS, hostinputsdl.cpp;
//                         SDL 2.24 or later); SDL makes the controller
//                         events from it as from a real pad
//   padaxis <axis> <value> an axis of that pad ("leftx", "lefty",
//                         "triggerright"...) to -32768..32767; stays there
// docs/wip/platform-layer.md, stage 7b.
enum HostSdlScriptKind {
	HOST_SDL_SCRIPT_FOCUS,
	HOST_SDL_SCRIPT_BLUR,
	HOST_SDL_SCRIPT_DOWN,
	HOST_SDL_SCRIPT_UP,
	HOST_SDL_SCRIPT_CLOSE,
	HOST_SDL_SCRIPT_QUIT,
	HOST_SDL_SCRIPT_PAD_DOWN,
	HOST_SDL_SCRIPT_PAD_UP,
	HOST_SDL_SCRIPT_PAD_AXIS,
	HOST_SDL_SCRIPT_TEXT
};

struct HostSdlScriptEvent {
	Uint32 m_at; // SDL_GetTicks
	LegoS32 m_kind;
	LegoS32 m_code;  // the key's SDL_Scancode or the pad's SDL_GameControllerButton / Axis
	LegoS32 m_value; // the axis' value
};

#define HOST_SDL_SCRIPT_EVENTS 128
static HostSdlScriptEvent s_script[HOST_SDL_SCRIPT_EVENTS];
static LegoS32 s_scriptCount = -1; // -1: not read yet
static LegoS32 s_scriptNext = 0;
static LegoBool32 s_scriptHoldsFocus = FALSE;
// Marks the window events the script pushes (in data1).
#define HOST_SDL_SCRIPT_MARK 0x4c523245

static void HostSdlScriptAdd(Uint32 p_at, LegoS32 p_kind, LegoS32 p_code)
{
	// Kept in time order (taps add an "up" that may come after later entries).
	if (s_scriptCount >= HOST_SDL_SCRIPT_EVENTS) {
		return;
	}
	LegoS32 at = s_scriptCount;
	while (at > 0 && s_script[at - 1].m_at > p_at) {
		s_script[at] = s_script[at - 1];
		--at;
	}
	s_script[at].m_at = p_at;
	s_script[at].m_kind = p_kind;
	s_script[at].m_code = p_code;
	++s_scriptCount;
}

static void HostSdlReadScript()
{
	s_scriptCount = 0;
	const char* text = getenv("LR2_SDL_EVENTS");
	while (text != NULL && *text != '\0') {
		char entry[96];
		size_t length = strcspn(text, ";");
		size_t copied = length < sizeof(entry) - 1 ? length : sizeof(entry) - 1;
		memcpy(entry, text, copied);
		entry[copied] = '\0';
		text += length;
		if (*text == ';') {
			++text;
		}
		char* colon = strchr(entry, ':');
		if (colon == NULL) {
			continue;
		}
		*colon = '\0';
		Uint32 at = (Uint32) (atof(entry) * 1000.0);
		char* what = colon + 1;
		while (*what == ' ') {
			++what;
		}
		char* name = strchr(what, ' ');
		if (name != NULL) {
			*name++ = '\0';
			while (*name == ' ') {
				++name;
			}
			size_t end = strlen(name);
			while (end > 0 && name[end - 1] == ' ') {
				name[--end] = '\0';
			}
		}
		SDL_Scancode scancode = name != NULL ? SDL_GetScancodeFromName(name) : SDL_SCANCODE_UNKNOWN;
		if (strcmp(what, "focus") == 0) {
			HostSdlScriptAdd(at, HOST_SDL_SCRIPT_FOCUS, SDL_SCANCODE_UNKNOWN);
		}
		else if (strcmp(what, "blur") == 0) {
			HostSdlScriptAdd(at, HOST_SDL_SCRIPT_BLUR, SDL_SCANCODE_UNKNOWN);
		}
		else if (strcmp(what, "close") == 0) {
			HostSdlScriptAdd(at, HOST_SDL_SCRIPT_CLOSE, SDL_SCANCODE_UNKNOWN);
		}
		else if (strcmp(what, "quit") == 0) {
			HostSdlScriptAdd(at, HOST_SDL_SCRIPT_QUIT, SDL_SCANCODE_UNKNOWN);
		}
		else if (scancode != SDL_SCANCODE_UNKNOWN && strcmp(what, "down") == 0) {
			HostSdlScriptAdd(at, HOST_SDL_SCRIPT_DOWN, scancode);
		}
		else if (scancode != SDL_SCANCODE_UNKNOWN && strcmp(what, "up") == 0) {
			HostSdlScriptAdd(at, HOST_SDL_SCRIPT_UP, scancode);
		}
		else if (scancode != SDL_SCANCODE_UNKNOWN && strcmp(what, "tap") == 0) {
			HostSdlScriptAdd(at, HOST_SDL_SCRIPT_DOWN, scancode);
			HostSdlScriptAdd(at + 100, HOST_SDL_SCRIPT_UP, scancode);
		}
		else if (name != NULL && strcmp(what, "text") == 0) {
			for (LegoS32 index = 0; name[index] != '\0'; ++index) {
				unsigned char character = (unsigned char) name[index];
				HostSdlScriptAdd(at + index * 100, HOST_SDL_SCRIPT_TEXT, character == '_' ? ' ' : character);
			}
		}
#if SDL_VERSION_ATLEAST(2, 24, 0)
		else if (name != NULL && strcmp(what, "padaxis") == 0) {
			char* value = strchr(name, ' ');
			if (value == NULL) {
				continue;
			}
			*value++ = '\0';
			SDL_GameControllerAxis axis = SDL_GameControllerGetAxisFromString(name);
			if (axis == SDL_CONTROLLER_AXIS_INVALID) {
				continue;
			}
			HostSdlScriptAdd(at, HOST_SDL_SCRIPT_PAD_AXIS, axis);
			for (LegoS32 i = 0; i < s_scriptCount; ++i) {
				if (s_script[i].m_at == at && s_script[i].m_kind == HOST_SDL_SCRIPT_PAD_AXIS &&
					s_script[i].m_code == axis) {
					s_script[i].m_value = atoi(value);
				}
			}
		}
		else if (name != NULL && strncmp(what, "pad", 3) == 0) {
			SDL_GameControllerButton button = SDL_GameControllerGetButtonFromString(name);
			if (button == SDL_CONTROLLER_BUTTON_INVALID) {
				continue;
			}
			if (strcmp(what, "paddown") == 0 || strcmp(what, "padtap") == 0) {
				HostSdlScriptAdd(at, HOST_SDL_SCRIPT_PAD_DOWN, button);
			}
			if (strcmp(what, "padup") == 0) {
				HostSdlScriptAdd(at, HOST_SDL_SCRIPT_PAD_UP, button);
			}
			if (strcmp(what, "padtap") == 0) {
				HostSdlScriptAdd(at + 100, HOST_SDL_SCRIPT_PAD_UP, button);
			}
		}
#endif
	}
}

static void HostSdlPushScriptEvents()
{
	if (s_scriptCount < 0) {
		HostSdlReadScript();
	}
	Uint32 now = SDL_GetTicks();
	while (s_scriptNext < s_scriptCount && s_script[s_scriptNext].m_at <= now) {
		const HostSdlScriptEvent* entry = &s_script[s_scriptNext++];
		if (entry->m_kind == HOST_SDL_SCRIPT_PAD_DOWN || entry->m_kind == HOST_SDL_SCRIPT_PAD_UP ||
			entry->m_kind == HOST_SDL_SCRIPT_PAD_AXIS) {
#if SDL_VERSION_ATLEAST(2, 24, 0)
			static SDL_Joystick* s_pad = NULL;
			for (int i = 0; s_pad == NULL && i < SDL_NumJoysticks(); ++i) {
				if (SDL_JoystickIsVirtual(i)) {
					s_pad = SDL_JoystickOpen(i);
				}
			}
			if (s_pad != NULL && entry->m_kind == HOST_SDL_SCRIPT_PAD_AXIS) {
				SDL_JoystickSetVirtualAxis(s_pad, entry->m_code, (Sint16) entry->m_value);
			}
			else if (s_pad != NULL) {
				SDL_JoystickSetVirtualButton(s_pad, entry->m_code, entry->m_kind == HOST_SDL_SCRIPT_PAD_DOWN ? 1 : 0);
			}
#endif
			continue;
		}
		SDL_Event event;
		memset(&event, 0, sizeof(event));
		switch (entry->m_kind) {
		case HOST_SDL_SCRIPT_FOCUS:
		case HOST_SDL_SCRIPT_BLUR:
		case HOST_SDL_SCRIPT_CLOSE:
			event.type = SDL_WINDOWEVENT;
			event.window.windowID = s_window != NULL ? SDL_GetWindowID(s_window) : 0;
			event.window.event = entry->m_kind == HOST_SDL_SCRIPT_FOCUS  ? SDL_WINDOWEVENT_FOCUS_GAINED
								 : entry->m_kind == HOST_SDL_SCRIPT_BLUR ? SDL_WINDOWEVENT_FOCUS_LOST
																		 : SDL_WINDOWEVENT_CLOSE;
			event.window.data1 = HOST_SDL_SCRIPT_MARK;
			if (entry->m_kind != HOST_SDL_SCRIPT_CLOSE) {
				s_scriptHoldsFocus = entry->m_kind == HOST_SDL_SCRIPT_FOCUS;
			}
			break;
		case HOST_SDL_SCRIPT_QUIT:
			event.type = SDL_QUIT;
			break;
		case HOST_SDL_SCRIPT_TEXT:
			event.type = SDL_TEXTINPUT;
			event.text.windowID = s_window != NULL ? SDL_GetWindowID(s_window) : 0;
			event.text.text[0] = (char) entry->m_code;
			break;
		default:
			event.type = entry->m_kind == HOST_SDL_SCRIPT_DOWN ? SDL_KEYDOWN : SDL_KEYUP;
			event.key.windowID = s_window != NULL ? SDL_GetWindowID(s_window) : 0;
			event.key.state = entry->m_kind == HOST_SDL_SCRIPT_DOWN ? SDL_PRESSED : SDL_RELEASED;
			event.key.keysym.scancode = (SDL_Scancode) entry->m_code;
			break;
		}
		SDL_PushEvent(&event);
	}
}

static void HostSdlPump()
{
	SDL_Event event;
	if (s_scriptCount != 0) {
		HostSdlPushScriptEvents();
	}
	while (SDL_PollEvent(&event)) {
		if (s_scriptHoldsFocus && event.type == SDL_WINDOWEVENT && event.window.data1 != HOST_SDL_SCRIPT_MARK &&
			(event.window.event == SDL_WINDOWEVENT_FOCUS_GAINED || event.window.event == SDL_WINDOWEVENT_FOCUS_LOST)) {
			continue; // the script holds the focus
		}
		HostSdlTranslate(&event);
	}
	HostSdlInputUpdate();
}

static LegoBool32 HostSdlTake(MSG* p_message, LegoBool32 p_remove)
{
	if (s_queueRead != s_queueWrite) {
		*p_message = s_queue[s_queueRead];
		if (p_remove) {
			s_queueRead = (s_queueRead + 1) % HOST_SDL_QUEUE_SIZE;
		}
		return TRUE;
	}
	if (s_quitPosted) {
		memset(p_message, 0, sizeof(*p_message));
		p_message->message = WM_QUIT;
		p_message->wParam = (WPARAM) s_quitCode;
		if (p_remove) {
			s_quitPosted = FALSE;
		}
		return TRUE;
	}
	return FALSE;
}

// Process.

LegoBool32 HostClaimSingleInstance(const LegoChar*)
{
	// No system-wide lock here: several copies may run (a lock file in the
	// user folder would go here).
	return TRUE;
}

void HostActivateOtherInstance(const LegoChar*, const LegoChar*)
{
}

void HostStartProcessServices()
{
	SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS);
}

void HostStopProcessServices()
{
	SDL_Quit();
}

LegoU32 HostGetProcessId()
{
#if LR2_HOST_POSIX
	return (LegoU32) getpid();
#else
	return 0;
#endif
}

void HostSetCurrentDirectory(const LegoChar* p_path)
{
#if LR2_HOST_POSIX
	LegoChar path[HOST_MAX_PATH];
	size_t length = strlen(p_path);
	if (length >= sizeof(path)) {
		return;
	}
	for (size_t i = 0; i <= length; ++i) {
		path[i] = p_path[i] == '\\' ? '/' : p_path[i];
	}
	if (chdir(path) != 0) {
		return;
	}
#else
	(void) p_path;
#endif
}

void HostExitProcess(LegoU32 p_exitCode)
{
	exit((int) p_exitCode);
}

void HostDebugBreak()
{
	abort();
}

LegoU32 HostGetTotalPhysicalMemory()
{
	int megabytes = SDL_GetSystemRAM();
	if (megabytes <= 0) {
		return 0;
	}
	if (megabytes >= 4096) {
		return 0xffffffff;
	}
	return (LegoU32) megabytes * 1024 * 1024;
}

// Messages.

LegoBool32 HostPeekMessage(MSG* p_message, LegoBool32 p_remove)
{
	if (s_queueRead == s_queueWrite) {
		HostSdlPump();
	}
	return HostSdlTake(p_message, p_remove);
}

LegoS32 HostWaitMessage(MSG* p_message)
{
	for (;;) {
		if (HostPeekMessage(p_message, TRUE)) {
			return p_message->message == WM_QUIT ? 0 : 1;
		}
		SDL_Event event;
		if (!SDL_WaitEvent(&event)) {
			return -1;
		}
		HostSdlTranslate(&event);
	}
}

void HostDispatchMessage(MSG* p_message)
{
	if (p_message->message == WM_QUIT || s_windowProcedure == NULL || p_message->hwnd == NULL ||
		p_message->hwnd != HostSdlHandle()) {
		return;
	}
	s_windowProcedure(p_message->hwnd, p_message->message, p_message->wParam, p_message->lParam);
}

void HostPostQuitMessage(LegoS32 p_exitCode)
{
	s_quitPosted = TRUE;
	s_quitCode = p_exitCode;
}

LRESULT HostDefaultWindowProc(HWND, UINT, WPARAM, LPARAM)
{
	return 0;
}

LegoS16 HostGetAsyncKeyState(LegoS32 p_virtualKey)
{
	LegoS16* pressed;
	SDL_Scancode scancode;
	if (p_virtualKey == VK_F10) {
		pressed = &s_f10Pressed;
		scancode = SDL_SCANCODE_F10;
	}
	else if (p_virtualKey == VK_ESCAPE) {
		pressed = &s_escapePressed;
		scancode = SDL_SCANCODE_ESCAPE;
	}
	else {
		return 0;
	}
	HostSdlPump();
	LegoS16 state = *pressed;
	*pressed = 0;
	const Uint8* keys = SDL_GetKeyboardState(NULL);
	if (keys != NULL && keys[scancode]) {
		state = (LegoS16) (state | 0x8000);
	}
	return state;
}

// Windows.

LegoBool32 HostRegisterWindowClass(HINSTANCE, const LegoChar*, WNDPROC p_windowProcedure, LegoU32, LegoBool32)
{
	// SDL has no window classes: keep the procedure for the main window.
	if (!SDL_WasInit(SDL_INIT_VIDEO) && SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
		return FALSE;
	}
	s_windowProcedure = p_windowProcedure;
	return TRUE;
}

HWND HostCreateMainWindow(
	HINSTANCE,
	const LegoChar*,
	const LegoChar* p_title,
	LegoS32 p_x,
	LegoS32 p_y,
	LegoS32 p_width,
	LegoS32 p_height,
	LegoBool32 p_fullscreen,
	LegoBool32
)
{
	// Hidden until HostShowMainWindow. Fullscreen uses the desktop's mode
	// for now (the display-mode switch belongs to the render backend).
	Uint32 flags = SDL_WINDOW_HIDDEN;
	if (p_fullscreen) {
		flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
	}
#if !LR2_HOST_RENDER_D3D8
	// The OpenGL render backend (hostrendergl.cpp) makes its context on this
	// window: the pixel format (Direct3D's D24S8 depth-stencil, double
	// buffered) is fixed when the window is created.
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
	SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
#if LR2_HOST_RENDER_GLES
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#else
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
#endif
	flags |= SDL_WINDOW_OPENGL;
#endif
	int x = p_x == HOST_DEFAULT_POSITION ? (int) SDL_WINDOWPOS_UNDEFINED : (int) p_x;
	int y = p_y == HOST_DEFAULT_POSITION ? (int) SDL_WINDOWPOS_UNDEFINED : (int) p_y;
	s_window = SDL_CreateWindow(p_title, x, y, (int) p_width, (int) p_height, flags);
	s_closeQueued = FALSE;
	if (s_window != NULL) {
		// Typed characters for the name entry (WM_CHAR).
		SDL_StartTextInput();
	}
	return HostSdlHandle();
}

HWND HostCreateViewWindow(HINSTANCE, HWND p_parent, LegoS32, LegoS32)
{
	return p_parent;
}

void HostShowMainWindow(HWND p_window)
{
	if (p_window != NULL && p_window == HostSdlHandle()) {
		SDL_ShowWindow(s_window);
		SDL_RaiseWindow(s_window);
	}
}

HACCEL HostLoadAccelerators(HINSTANCE, LegoU32)
{
	return NULL;
}

LegoBool32 HostDestroyWindow(HWND p_window)
{
	if (p_window == NULL || p_window != HostSdlHandle()) {
		return FALSE;
	}
	if (s_windowProcedure != NULL) {
		s_windowProcedure(p_window, WM_DESTROY, 0, 0);
	}
	SDL_StopTextInput();
	SDL_DestroyWindow(s_window);
	s_window = NULL;
	return TRUE;
}

LegoBool32 HostIsWindowMinimised(HWND p_window)
{
	if (p_window == NULL || p_window != HostSdlHandle()) {
		return FALSE;
	}
	return (SDL_GetWindowFlags(s_window) & SDL_WINDOW_MINIMIZED) != 0;
}

HWND HostGetActiveWindow()
{
	if (s_window != NULL && (SDL_GetWindowFlags(s_window) & SDL_WINDOW_INPUT_FOCUS) != 0) {
		return HostSdlHandle();
	}
	return NULL;
}

LegoBool32 HostSetForegroundWindow(HWND p_window)
{
	if (p_window == NULL || p_window != HostSdlHandle()) {
		return FALSE;
	}
	SDL_RaiseWindow(s_window);
	return TRUE;
}

HWND HostSetActiveWindow(HWND p_window)
{
	// One window: it is the active one whenever the program has the focus.
	HWND previous = HostGetActiveWindow();
	(void) p_window;
	return previous;
}

LegoS32 HostGetScreenWidth()
{
	SDL_DisplayMode mode;
	if (SDL_GetDesktopDisplayMode(0, &mode) != 0) {
		return 640;
	}
	return mode.w;
}

LegoS32 HostGetScreenHeight()
{
	SDL_DisplayMode mode;
	if (SDL_GetDesktopDisplayMode(0, &mode) != 0) {
		return 480;
	}
	return mode.h;
}

LegoS32 HostShowCursor(LegoBool32 p_show)
{
	s_cursorCount += p_show ? 1 : -1;
	SDL_ShowCursor(s_cursorCount >= 0 ? SDL_ENABLE : SDL_DISABLE);
	return s_cursorCount;
}

// Geometry: SDL reports the client area; the frame is the window manager's,
// so the window rectangle is the client area in screen coordinates.

LegoBool32 HostGetWindowRect(HWND p_window, RECT* p_rect)
{
	if (p_window == NULL || p_window != HostSdlHandle()) {
		return FALSE;
	}
	int x = 0;
	int y = 0;
	int width = 0;
	int height = 0;
	SDL_GetWindowPosition(s_window, &x, &y);
	SDL_GetWindowSize(s_window, &width, &height);
	p_rect->left = x;
	p_rect->top = y;
	p_rect->right = x + width;
	p_rect->bottom = y + height;
	return TRUE;
}

LegoBool32 HostGetClientRect(HWND p_window, RECT* p_rect)
{
	if (p_window == NULL || p_window != HostSdlHandle()) {
		return FALSE;
	}
	int width = 0;
	int height = 0;
	SDL_GetWindowSize(s_window, &width, &height);
	p_rect->left = 0;
	p_rect->top = 0;
	p_rect->right = width;
	p_rect->bottom = height;
	return TRUE;
}

LegoBool32 HostMoveWindow(HWND p_window, LegoS32 p_x, LegoS32 p_y, LegoS32 p_width, LegoS32 p_height)
{
	if (p_window == NULL || p_window != HostSdlHandle()) {
		return FALSE;
	}
	SDL_SetWindowPosition(s_window, (int) p_x, (int) p_y);
	SDL_SetWindowSize(s_window, (int) p_width, (int) p_height);
	return TRUE;
}

void HostScreenToClient(HWND p_window, POINT* p_point)
{
	if (p_window == NULL || p_window != HostSdlHandle()) {
		return;
	}
	int x = 0;
	int y = 0;
	SDL_GetWindowPosition(s_window, &x, &y);
	p_point->x -= x;
	p_point->y -= y;
}

HWND HostGetWindowParent(HWND)
{
	return NULL;
}

HWND HostGetWindowOwner(HWND)
{
	return NULL;
}

LegoS32 HostGetWindowStyle(HWND)
{
	return 0;
}

LegoBool32 HostEnumChildWindows(HWND, WNDENUMPROC, LPARAM)
{
	return FALSE;
}

void HostAdjustWindowRect(HWND, RECT*)
{
}

// Message boxes and the options dialog.

LegoS32 HostShowMessageBox(const LegoChar* p_text, const LegoChar* p_caption, LegoU32 p_flags)
{
	SDL_MessageBoxButtonData buttons[2];
	int buttonCount = 1;
	buttons[0].flags = SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT;
	buttons[0].buttonid = IDOK;
	buttons[0].text = "OK";
	if ((p_flags & 0x0f) == MB_OKCANCEL) {
		buttons[1].flags = SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT;
		buttons[1].buttonid = IDCANCEL;
		buttons[1].text = "Cancel";
		buttonCount = 2;
	}

	SDL_MessageBoxData box;
	memset(&box, 0, sizeof(box));
	switch (p_flags & 0xf0) {
	case MB_ICONERROR:
		box.flags = SDL_MESSAGEBOX_ERROR;
		break;
	case 0x30: // MB_ICONWARNING
		box.flags = SDL_MESSAGEBOX_WARNING;
		break;
	default:
		box.flags = SDL_MESSAGEBOX_INFORMATION;
		break;
	}
	box.window = s_window;
	box.title = p_caption;
	box.message = p_text;
	box.numbuttons = buttonCount;
	box.buttons = buttons;

	int pressed = 0;
	if (SDL_ShowMessageBox(&box, &pressed) != 0) {
		return 0;
	}
	// Closing the box without a button counts as Cancel (or OK when it is
	// the only one), as on Windows.
	if (pressed < 0) {
		pressed = buttonCount == 2 ? IDCANCEL : IDOK;
	}
	return pressed;
}

INT_PTR HostRunDialog(HINSTANCE, LegoU32, HostDialogProc)
{
	// No dialog resources: the rendering options stay as the settings store
	// has them (settings.ini, platform/host/hostsettings.h).
	return -1;
}

void HostEndDialog(HWND, INT_PTR)
{
}

LegoU32 HostGetDialogCheck(HWND, LegoS32)
{
	return BST_UNCHECKED;
}

void HostSetDialogCheck(HWND, LegoS32, LegoU32)
{
}

#endif // LR2_PLATFORM_LAYER && LR2_HOST_SDL
