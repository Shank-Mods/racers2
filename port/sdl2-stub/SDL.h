/*
 * A stand-in for SDL2's <SDL.h>, for compile checks only
 * (tools/fork/portable_check.py; docs/platform-layer.md, stage 2).
 *
 * It declares just the SDL2 types, constants and functions that the SDL2
 * backends (LEGO Racers 2/src/platform/host/hostappsdl.cpp,
 * hostinputsdl.cpp, hostaudiosdl.cpp and hostrendergl.cpp) use, with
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
typedef short Sint16;
typedef unsigned int Uint32;
typedef int Sint32;
#if defined(_MSC_VER)
typedef unsigned __int64 Uint64; /* VC6 (the test harnesses) has no long long */
#else
typedef unsigned long long Uint64;
#endif

typedef enum { SDL_FALSE = 0, SDL_TRUE = 1 } SDL_bool;

/* The oldest SDL2 whose calls this stand-in declares (SDL_version.h). */
#define SDL_MAJOR_VERSION 2
#define SDL_MINOR_VERSION 0
#define SDL_PATCHLEVEL 18
#define SDL_VERSION_ATLEAST(X, Y, Z)                                                                                   \
	((SDL_MAJOR_VERSION >= X) && (SDL_MAJOR_VERSION > X || SDL_MINOR_VERSION >= Y) &&                                    \
	 (SDL_MAJOR_VERSION > X || SDL_MINOR_VERSION > Y || SDL_PATCHLEVEL >= Z))

#define SDL_INIT_AUDIO 0x00000010u
#define SDL_INIT_VIDEO 0x00000020u
#define SDL_INIT_JOYSTICK 0x00000200u
#define SDL_INIT_HAPTIC 0x00001000u
#define SDL_INIT_GAMECONTROLLER 0x00002000u
#define SDL_INIT_EVENTS 0x00004000u

int SDL_Init(Uint32 flags);
int SDL_InitSubSystem(Uint32 flags);
void SDL_QuitSubSystem(Uint32 flags);
void SDL_Quit(void);
Uint32 SDL_WasInit(Uint32 flags);
Uint32 SDL_GetTicks(void);
Uint64 SDL_GetPerformanceCounter(void);
Uint64 SDL_GetPerformanceFrequency(void);
void SDL_Delay(Uint32 ms);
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
Uint32 SDL_GetWindowID(SDL_Window* window);
void SDL_GetWindowPosition(SDL_Window* window, int* x, int* y);
void SDL_SetWindowPosition(SDL_Window* window, int x, int y);
int SDL_GetDesktopDisplayMode(int displayIndex, SDL_DisplayMode* mode);
int SDL_GetCurrentDisplayMode(int displayIndex, SDL_DisplayMode* mode);
int SDL_GetWindowDisplayIndex(SDL_Window* window);
int SDL_GetNumDisplayModes(int displayIndex);
int SDL_GetDisplayMode(int displayIndex, int modeIndex, SDL_DisplayMode* mode);
int SDL_SetWindowDisplayMode(SDL_Window* window, const SDL_DisplayMode* mode);
int SDL_SetWindowFullscreen(SDL_Window* window, Uint32 flags);
#define SDL_BITSPERPIXEL(format) (((format) >> 8) & 0xFF)

/* Mouse */

#define SDL_QUERY -1
#define SDL_DISABLE 0
#define SDL_ENABLE 1

int SDL_ShowCursor(int toggle);

#define SDL_BUTTON_LEFT 1
#define SDL_BUTTON_MIDDLE 2
#define SDL_BUTTON_RIGHT 3
#define SDL_BUTTON_X1 4
#define SDL_BUTTON_X2 5

typedef enum { SDL_MOUSEWHEEL_NORMAL, SDL_MOUSEWHEEL_FLIPPED } SDL_MouseWheelDirection;

/* Keyboard */

typedef enum { SDL_SCANCODE_UNKNOWN = 0, SDL_SCANCODE_RETURN = 40, SDL_SCANCODE_ESCAPE = 41, SDL_SCANCODE_BACKSPACE = 42,
	SDL_SCANCODE_F10 = 67, SDL_SCANCODE_KP_ENTER = 88, SDL_NUM_SCANCODES = 512 } SDL_Scancode;

typedef Sint32 SDL_Keycode;

typedef struct SDL_Keysym {
	SDL_Scancode scancode;
	SDL_Keycode sym;
	Uint16 mod;
	Uint32 unused;
} SDL_Keysym;

const Uint8* SDL_GetKeyboardState(int* numkeys);
SDL_Scancode SDL_GetScancodeFromName(const char* name);
#define SDL_RELEASED 0
#define SDL_PRESSED 1
SDL_Window* SDL_GetKeyboardFocus(void);
void SDL_StartTextInput(void);
void SDL_StopTextInput(void);

/* Joysticks and game controllers */

typedef struct _SDL_Joystick SDL_Joystick;
typedef struct _SDL_GameController SDL_GameController;
typedef Sint32 SDL_JoystickID;

typedef enum {
	SDL_CONTROLLER_AXIS_INVALID = -1,
	SDL_CONTROLLER_AXIS_LEFTX,
	SDL_CONTROLLER_AXIS_LEFTY,
	SDL_CONTROLLER_AXIS_RIGHTX,
	SDL_CONTROLLER_AXIS_RIGHTY,
	SDL_CONTROLLER_AXIS_TRIGGERLEFT,
	SDL_CONTROLLER_AXIS_TRIGGERRIGHT,
	SDL_CONTROLLER_AXIS_MAX
} SDL_GameControllerAxis;

/* SDL 2.0.14 adds MISC1, PADDLE1-4 and TOUCHPAD before MAX. */
typedef enum {
	SDL_CONTROLLER_BUTTON_INVALID = -1,
	SDL_CONTROLLER_BUTTON_A,
	SDL_CONTROLLER_BUTTON_B,
	SDL_CONTROLLER_BUTTON_X,
	SDL_CONTROLLER_BUTTON_Y,
	SDL_CONTROLLER_BUTTON_BACK,
	SDL_CONTROLLER_BUTTON_GUIDE,
	SDL_CONTROLLER_BUTTON_START,
	SDL_CONTROLLER_BUTTON_LEFTSTICK,
	SDL_CONTROLLER_BUTTON_RIGHTSTICK,
	SDL_CONTROLLER_BUTTON_LEFTSHOULDER,
	SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
	SDL_CONTROLLER_BUTTON_DPAD_UP,
	SDL_CONTROLLER_BUTTON_DPAD_DOWN,
	SDL_CONTROLLER_BUTTON_DPAD_LEFT,
	SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
	SDL_CONTROLLER_BUTTON_MAX
} SDL_GameControllerButton;

int SDL_NumJoysticks(void);
SDL_JoystickID SDL_JoystickInstanceID(SDL_Joystick* joystick);
SDL_bool SDL_IsGameController(int joystick_index);
SDL_GameController* SDL_GameControllerOpen(int joystick_index);
void SDL_GameControllerClose(SDL_GameController* gamecontroller);
const char* SDL_GameControllerName(SDL_GameController* gamecontroller);
SDL_Joystick* SDL_GameControllerGetJoystick(SDL_GameController* gamecontroller);
Sint16 SDL_GameControllerGetAxis(SDL_GameController* gamecontroller, SDL_GameControllerAxis axis);
Uint8 SDL_GameControllerGetButton(SDL_GameController* gamecontroller, SDL_GameControllerButton button);
/* SDL 2.0.9 and later. */
int SDL_GameControllerRumble(
	SDL_GameController* gamecontroller,
	Uint16 low_frequency_rumble,
	Uint16 high_frequency_rumble,
	Uint32 duration_ms
);
/* SDL 2.0.18 and later. */
SDL_bool SDL_GameControllerHasRumble(SDL_GameController* gamecontroller);

/* Events */

typedef enum {
	SDL_FIRSTEVENT = 0,
	SDL_QUIT = 0x100,
	SDL_WINDOWEVENT = 0x200,
	SDL_SYSWMEVENT,
	SDL_KEYDOWN = 0x300,
	SDL_KEYUP,
	SDL_TEXTEDITING,
	SDL_TEXTINPUT,
	SDL_MOUSEMOTION = 0x400,
	SDL_MOUSEBUTTONDOWN,
	SDL_MOUSEBUTTONUP,
	SDL_MOUSEWHEEL,
	SDL_CONTROLLERAXISMOTION = 0x650,
	SDL_CONTROLLERBUTTONDOWN,
	SDL_CONTROLLERBUTTONUP,
	SDL_CONTROLLERDEVICEADDED,
	SDL_CONTROLLERDEVICEREMOVED,
	SDL_CONTROLLERDEVICEREMAPPED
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

typedef struct SDL_MouseMotionEvent {
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	Uint32 which;
	Uint32 state;
	Sint32 x;
	Sint32 y;
	Sint32 xrel;
	Sint32 yrel;
} SDL_MouseMotionEvent;

typedef struct SDL_MouseButtonEvent {
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	Uint32 which;
	Uint8 button;
	Uint8 state;
	Uint8 clicks;
	Uint8 padding1;
	Sint32 x;
	Sint32 y;
} SDL_MouseButtonEvent;

/* SDL 2.0.18 and 2.26 append preciseX/preciseY and mouseX/mouseY. */
typedef struct SDL_MouseWheelEvent {
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	Uint32 which;
	Sint32 x;
	Sint32 y;
	Uint32 direction;
} SDL_MouseWheelEvent;

typedef struct SDL_ControllerAxisEvent {
	Uint32 type;
	Uint32 timestamp;
	SDL_JoystickID which;
	Uint8 axis;
	Uint8 padding1;
	Uint8 padding2;
	Uint8 padding3;
	Sint16 value;
	Uint16 padding4;
} SDL_ControllerAxisEvent;

typedef struct SDL_ControllerButtonEvent {
	Uint32 type;
	Uint32 timestamp;
	SDL_JoystickID which;
	Uint8 button;
	Uint8 state;
	Uint8 padding1;
	Uint8 padding2;
} SDL_ControllerButtonEvent;

typedef struct SDL_ControllerDeviceEvent {
	Uint32 type;
	Uint32 timestamp;
	Sint32 which;
} SDL_ControllerDeviceEvent;

typedef union SDL_Event {
	Uint32 type;
	SDL_WindowEvent window;
	SDL_KeyboardEvent key;
	SDL_TextInputEvent text;
	SDL_MouseMotionEvent motion;
	SDL_MouseButtonEvent button;
	SDL_MouseWheelEvent wheel;
	SDL_ControllerAxisEvent caxis;
	SDL_ControllerButtonEvent cbutton;
	SDL_ControllerDeviceEvent cdevice;
	Uint8 padding[56];
} SDL_Event;

int SDL_PollEvent(SDL_Event* event);
int SDL_PushEvent(SDL_Event* event);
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

/* Audio (SDL_audio.h) */

#define SDLCALL
typedef Uint16 SDL_AudioFormat;
#define AUDIO_S16LSB 0x8010
#define AUDIO_S16MSB 0x9010
#if defined(__BIG_ENDIAN__) || defined(__AVR32__) || defined(__PPC__) || defined(__ppc__) || defined(__powerpc__)
#define AUDIO_S16SYS AUDIO_S16MSB
#else
#define AUDIO_S16SYS AUDIO_S16LSB
#endif
typedef void(SDLCALL* SDL_AudioCallback)(void* userdata, Uint8* stream, int len);
typedef struct SDL_AudioSpec {
	int freq;
	SDL_AudioFormat format;
	Uint8 channels;
	Uint8 silence;
	Uint16 samples;
	Uint16 padding;
	Uint32 size;
	SDL_AudioCallback callback;
	void* userdata;
} SDL_AudioSpec;
typedef Uint32 SDL_AudioDeviceID;
SDL_AudioDeviceID SDL_OpenAudioDevice(
	const char* device,
	int iscapture,
	const SDL_AudioSpec* desired,
	SDL_AudioSpec* obtained,
	int allowed_changes
);
void SDL_PauseAudioDevice(SDL_AudioDeviceID dev, int pause_on);
void SDL_LockAudioDevice(SDL_AudioDeviceID dev);
void SDL_UnlockAudioDevice(SDL_AudioDeviceID dev);
void SDL_CloseAudioDevice(SDL_AudioDeviceID dev);
const char* SDL_GetError(void);
void SDL_Log(const char* fmt, ...);

/* OpenGL (stage 5: the render backend, hostrendergl.cpp) */

typedef void* SDL_GLContext;

typedef enum {
	SDL_GL_RED_SIZE,
	SDL_GL_GREEN_SIZE,
	SDL_GL_BLUE_SIZE,
	SDL_GL_ALPHA_SIZE,
	SDL_GL_BUFFER_SIZE,
	SDL_GL_DOUBLEBUFFER,
	SDL_GL_DEPTH_SIZE,
	SDL_GL_STENCIL_SIZE,
	SDL_GL_ACCUM_RED_SIZE,
	SDL_GL_ACCUM_GREEN_SIZE,
	SDL_GL_ACCUM_BLUE_SIZE,
	SDL_GL_ACCUM_ALPHA_SIZE,
	SDL_GL_STEREO,
	SDL_GL_MULTISAMPLEBUFFERS,
	SDL_GL_MULTISAMPLESAMPLES,
	SDL_GL_ACCELERATED_VISUAL,
	SDL_GL_RETAINED_BACKING,
	SDL_GL_CONTEXT_MAJOR_VERSION,
	SDL_GL_CONTEXT_MINOR_VERSION,
	SDL_GL_CONTEXT_EGL,
	SDL_GL_CONTEXT_FLAGS,
	SDL_GL_CONTEXT_PROFILE_MASK
} SDL_GLattr;

typedef enum {
	SDL_GL_CONTEXT_PROFILE_CORE = 0x0001,
	SDL_GL_CONTEXT_PROFILE_COMPATIBILITY = 0x0002,
	SDL_GL_CONTEXT_PROFILE_ES = 0x0004
} SDL_GLprofile;

int SDL_GL_SetAttribute(SDL_GLattr attr, int value);
SDL_GLContext SDL_GL_CreateContext(SDL_Window* window);
int SDL_GL_MakeCurrent(SDL_Window* window, SDL_GLContext context);
void SDL_GL_DeleteContext(SDL_GLContext context);
void* SDL_GL_GetProcAddress(const char* proc);
int SDL_GL_SetSwapInterval(int interval);
void SDL_GL_SwapWindow(SDL_Window* window);
void SDL_GL_GetDrawableSize(SDL_Window* window, int* w, int* h);

#ifdef __cplusplus
}
#endif

#endif /* LR2_SDL2_STUB_H */
