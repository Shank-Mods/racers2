/*
 * A stand-in for SDL2's <SDL.h>, for compile checks only
 * (tools/fork/portable_check.py; docs/platform-layer.md, stage 2).
 *
 * It declares just the SDL2 types, constants and functions that the SDL2
 * backend (LEGO Racers 2/src/platform/host/hostappsdl.cpp) uses, with
 * SDL2's own names, values, structure layouts and signatures (SDL 2.0.x),
 * so that code that compiles against it compiles against the real SDL2.
 * There is no implementation: never put this folder on the include path of
 * a build that links. A real build uses SDL2's include folder instead.
 */
#ifndef LR2_SDL2_STUB_H
#define LR2_SDL2_STUB_H

#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned char Uint8;
typedef unsigned short Uint16;
typedef unsigned int Uint32;
typedef int Sint32;

typedef enum { SDL_FALSE = 0, SDL_TRUE = 1 } SDL_bool;

#define SDL_INIT_VIDEO 0x00000020u
#define SDL_INIT_EVENTS 0x00004000u

int SDL_Init(Uint32 flags);
void SDL_Quit(void);
Uint32 SDL_WasInit(Uint32 flags);
Uint32 SDL_GetTicks(void);
int SDL_GetSystemRAM(void);

/* Video */

typedef struct SDL_Window SDL_Window;

typedef struct SDL_DisplayMode {
	Uint32 format;
	int w;
	int h;
	int refresh_rate;
	void* driverdata;
} SDL_DisplayMode;

typedef enum {
	SDL_WINDOW_FULLSCREEN = 0x00000001,
	SDL_WINDOW_OPENGL = 0x00000002,
	SDL_WINDOW_SHOWN = 0x00000004,
	SDL_WINDOW_HIDDEN = 0x00000008,
	SDL_WINDOW_BORDERLESS = 0x00000010,
	SDL_WINDOW_RESIZABLE = 0x00000020,
	SDL_WINDOW_MINIMIZED = 0x00000040,
	SDL_WINDOW_MAXIMIZED = 0x00000080,
	SDL_WINDOW_INPUT_GRABBED = 0x00000100,
	SDL_WINDOW_INPUT_FOCUS = 0x00000200,
	SDL_WINDOW_MOUSE_FOCUS = 0x00000400,
	SDL_WINDOW_FULLSCREEN_DESKTOP = (SDL_WINDOW_FULLSCREEN | 0x00001000)
} SDL_WindowFlags;

#define SDL_WINDOWPOS_UNDEFINED_MASK 0x1FFF0000u
#define SDL_WINDOWPOS_UNDEFINED (SDL_WINDOWPOS_UNDEFINED_MASK | 0)

typedef enum {
	SDL_WINDOWEVENT_NONE,
	SDL_WINDOWEVENT_SHOWN,
	SDL_WINDOWEVENT_HIDDEN,
	SDL_WINDOWEVENT_EXPOSED,
	SDL_WINDOWEVENT_MOVED,
	SDL_WINDOWEVENT_RESIZED,
	SDL_WINDOWEVENT_SIZE_CHANGED,
	SDL_WINDOWEVENT_MINIMIZED,
	SDL_WINDOWEVENT_MAXIMIZED,
	SDL_WINDOWEVENT_RESTORED,
	SDL_WINDOWEVENT_ENTER,
	SDL_WINDOWEVENT_LEAVE,
	SDL_WINDOWEVENT_FOCUS_GAINED,
	SDL_WINDOWEVENT_FOCUS_LOST,
	SDL_WINDOWEVENT_CLOSE
} SDL_WindowEventID;

SDL_Window* SDL_CreateWindow(const char* title, int x, int y, int w, int h, Uint32 flags);
void SDL_DestroyWindow(SDL_Window* window);
void SDL_ShowWindow(SDL_Window* window);
void SDL_RaiseWindow(SDL_Window* window);
Uint32 SDL_GetWindowFlags(SDL_Window* window);
void SDL_GetWindowSize(SDL_Window* window, int* w, int* h);
void SDL_SetWindowSize(SDL_Window* window, int w, int h);
void SDL_GetWindowPosition(SDL_Window* window, int* x, int* y);
void SDL_SetWindowPosition(SDL_Window* window, int x, int y);
int SDL_GetDesktopDisplayMode(int displayIndex, SDL_DisplayMode* mode);

/* Mouse */

#define SDL_QUERY -1
#define SDL_DISABLE 0
#define SDL_ENABLE 1

int SDL_ShowCursor(int toggle);

/* Keyboard */

typedef enum { SDL_SCANCODE_UNKNOWN = 0, SDL_SCANCODE_F10 = 67, SDL_NUM_SCANCODES = 512 } SDL_Scancode;

typedef Sint32 SDL_Keycode;

typedef struct SDL_Keysym {
	SDL_Scancode scancode;
	SDL_Keycode sym;
	Uint16 mod;
	Uint32 unused;
} SDL_Keysym;

const Uint8* SDL_GetKeyboardState(int* numkeys);
void SDL_StartTextInput(void);
void SDL_StopTextInput(void);

/* Events */

typedef enum {
	SDL_FIRSTEVENT = 0,
	SDL_QUIT = 0x100,
	SDL_WINDOWEVENT = 0x200,
	SDL_SYSWMEVENT,
	SDL_KEYDOWN = 0x300,
	SDL_KEYUP,
	SDL_TEXTEDITING,
	SDL_TEXTINPUT
} SDL_EventType;

typedef struct SDL_WindowEvent {
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	Uint8 event;
	Uint8 padding1;
	Uint8 padding2;
	Uint8 padding3;
	Sint32 data1;
	Sint32 data2;
} SDL_WindowEvent;

typedef struct SDL_KeyboardEvent {
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	Uint8 state;
	Uint8 repeat;
	Uint8 padding2;
	Uint8 padding3;
	SDL_Keysym keysym;
} SDL_KeyboardEvent;

#define SDL_TEXTINPUTEVENT_TEXT_SIZE (32)

typedef struct SDL_TextInputEvent {
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	char text[SDL_TEXTINPUTEVENT_TEXT_SIZE];
} SDL_TextInputEvent;

typedef union SDL_Event {
	Uint32 type;
	SDL_WindowEvent window;
	SDL_KeyboardEvent key;
	SDL_TextInputEvent text;
	Uint8 padding[56];
} SDL_Event;

int SDL_PollEvent(SDL_Event* event);
int SDL_WaitEvent(SDL_Event* event);

/* Message boxes */

typedef enum {
	SDL_MESSAGEBOX_ERROR = 0x00000010,
	SDL_MESSAGEBOX_WARNING = 0x00000020,
	SDL_MESSAGEBOX_INFORMATION = 0x00000040
} SDL_MessageBoxFlags;

typedef enum {
	SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT = 0x00000001,
	SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT = 0x00000002
} SDL_MessageBoxButtonFlags;

typedef struct SDL_MessageBoxButtonData {
	Uint32 flags;
	int buttonid;
	const char* text;
} SDL_MessageBoxButtonData;

typedef struct SDL_MessageBoxColorScheme SDL_MessageBoxColorScheme;

typedef struct SDL_MessageBoxData {
	Uint32 flags;
	SDL_Window* window;
	const char* title;
	const char* message;
	int numbuttons;
	const SDL_MessageBoxButtonData* buttons;
	const SDL_MessageBoxColorScheme* colorScheme;
} SDL_MessageBoxData;

int SDL_ShowMessageBox(const SDL_MessageBoxData* messageboxdata, int* buttonid);

#ifdef __cplusplus
}
#endif

#endif /* LR2_SDL2_STUB_H */
