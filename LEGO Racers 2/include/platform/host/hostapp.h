#ifndef LR2_HOSTAPP_H
#define LR2_HOSTAPP_H

// Host layer: the application and its window (docs/platform-layer.md,
// stage 2). Replaces the Win32 start-up and message loop (CreateMutex,
// FindWindow, CoInitializeEx, PeekMessage/GetMessage/DispatchMessage), the
// game window (RegisterClassEx, CreateWindowEx, ShowWindow, DestroyWindow,
// DefWindowProc, the window geometry helpers), activation and minimised
// state, the cursor, message boxes, the settings dialog's few calls and the
// remaining process calls (ExitProcess, GlobalMemoryStatus, the current
// folder).
//
// The game keeps Win32's vocabulary: its window procedure takes
// (HWND, UINT message, WPARAM, LPARAM) and its loop reads MSG records.
// The Win32 backend (hostappwin32.cpp) is the real thing, making retail's
// calls with retail's arguments, so the fork's test hooks (which patch some
// of those imports) keep working. Other backends (SDL2: hostappsdl.cpp)
// hand out opaque window handles and turn their own events into the few
// messages the game looks at:
//
//   WM_CLOSE        the user closed the window (the game then destroys it)
//   WM_DESTROY      sent by HostDestroyWindow (the game posts WM_QUIT)
//   WM_ACTIVATEAPP  wParam 1 when the window gains focus, 0 when it loses it
//   WM_ACTIVATE     the same as WA_ACTIVE / WA_INACTIVE
//   WM_SIZE         SIZE_MINIMIZED / SIZE_RESTORED
//   WM_CHAR         typed characters (the name entry's text queue)
//   WM_QUIT         after HostPostQuitMessage
//
// Keyboard, mouse and joystick input are stage 3 (hostinput.h; the SDL2
// backend's events reach hostinputsdl.cpp from this backend's pump).

#include "platform/host/hostconfig.h"
#include "platform/host/hostwintypes.h"

// Process.

// Takes the single-instance lock (retail: a mutex named "Saracen II");
// FALSE when another copy holds it, or the lock could not be made.
LegoBool32 HostClaimSingleInstance(const LegoChar* p_lockName);
// Brings the other copy's window (class and title) to the front, restoring
// it when minimised (FindWindow, IsIconic, ShowWindow, SetForegroundWindow).
void HostActivateOtherInstance(const LegoChar* p_windowClass, const LegoChar* p_windowTitle);
// Start-up and shut-down of the process services: retail's crash filter
// (end quietly) and COM (CoInitializeEx/CoUninitialize); SDL: SDL_Init/Quit.
void HostStartProcessServices();
void HostStopProcessServices();
LegoU32 HostGetProcessId();
// Changes the current folder; the path is the game's (backslashes).
void HostSetCurrentDirectory(const LegoChar* p_path);
void HostExitProcess(LegoU32 p_exitCode);
// A breakpoint (DebugBreak): retail's reaction to a failed commentary
// stream. Without a debugger the process ends (Win32: an unhandled
// breakpoint; SDL builds: abort()).
void HostDebugBreak();
// Installed physical memory in bytes, at most 0xffffffff (GlobalMemoryStatus).
LegoU32 HostGetTotalPhysicalMemory();

// Messages.

// The next message, if any (PeekMessage with PM_REMOVE or PM_NOREMOVE);
// FALSE and *p_message unchanged when there is none.
LegoBool32 HostPeekMessage(MSG* p_message, LegoBool32 p_remove);
// Waits for the next message (GetMessage): 0 for WM_QUIT, -1 on failure,
// otherwise a positive number.
LegoS32 HostWaitMessage(MSG* p_message);
// Hands a message to its window's procedure (TranslateMessage and
// DispatchMessage).
void HostDispatchMessage(MSG* p_message);
void HostPostQuitMessage(LegoS32 p_exitCode);
// What a window procedure does with messages it does not handle.
LRESULT HostDefaultWindowProc(HWND p_window, UINT p_message, WPARAM p_wParam, LPARAM p_lParam);
// GetAsyncKeyState for a virtual key (bit 15: down now; bit 0: pressed since
// the last call). Only the main loop's screenshot key (VK_F10) and the
// movie player's skip key (VK_ESCAPE, video/movieportable.cpp) need it;
// the game's own keyboard is DirectInput (stage 3).
LegoS16 HostGetAsyncKeyState(LegoS32 p_virtualKey);

// Windows.

// CW_USEDEFAULT: let the system place the window.
#define HOST_DEFAULT_POSITION ((LegoS32) 0x80000000)

// Registers the game's window class (retail: "Saracen II", redraw on
// resize, the application's icon, a black background, the arrow cursor
// unless p_arrowCursor is FALSE). FALSE on failure.
LegoBool32 HostRegisterWindowClass(
	HINSTANCE p_instance,
	const LegoChar* p_className,
	WNDPROC p_windowProcedure,
	LegoU32 p_iconResource,
	LegoBool32 p_arrowCursor
);
// Creates the main window: windowed, a client area of p_width x p_height
// with a caption and border (p_hasMenu: room for a menu bar, development
// mode), at p_x, p_y or HOST_DEFAULT_POSITION; or fullscreen, a topmost
// popup covering the screen. NULL on failure.
HWND HostCreateMainWindow(
	HINSTANCE p_instance,
	const LegoChar* p_className,
	const LegoChar* p_title,
	LegoS32 p_x,
	LegoS32 p_y,
	LegoS32 p_width,
	LegoS32 p_height,
	LegoBool32 p_fullscreen,
	LegoBool32 p_hasMenu
);
// Development mode only: a child view filling the main window (retail: a
// "static" control). Backends without child windows return p_parent.
HWND HostCreateViewWindow(HINSTANCE p_instance, HWND p_parent, LegoS32 p_width, LegoS32 p_height);
// Shows a new main window in front with the keyboard focus (retail: hide,
// SetForegroundWindow, SetFocus, show normal).
void HostShowMainWindow(HWND p_window);
// Development mode's keyboard accelerators (LoadAccelerators); NULL where
// there are none.
HACCEL HostLoadAccelerators(HINSTANCE p_instance, LegoU32 p_resource);
// Destroys a window; its procedure receives WM_DESTROY first.
LegoBool32 HostDestroyWindow(HWND p_window);
LegoBool32 HostIsWindowMinimised(HWND p_window);
// The window that has the keyboard focus in this program (GetActiveWindow),
// NULL when the program is in the background.
HWND HostGetActiveWindow();
// Brings the window to the front (SetForegroundWindow; the system may
// refuse when another program is in front). The input devices do this before
// taking a joystick exclusively.
LegoBool32 HostSetForegroundWindow(HWND p_window);
// Makes the window this program's active one (SetActiveWindow); returns the
// previously active window.
HWND HostSetActiveWindow(HWND p_window);
// Size of the primary screen in pixels (GetSystemMetrics SM_CXSCREEN and
// SM_CYSCREEN).
LegoS32 HostGetScreenWidth();
LegoS32 HostGetScreenHeight();
// Shows or hides the mouse pointer over the window; returns the display
// count as ShowCursor does (>= 0: shown).
LegoS32 HostShowCursor(LegoBool32 p_show);

// Window geometry (platform/window/windowutil.cpp). Rectangles are in
// screen coordinates (window) or client coordinates (client area).
LegoBool32 HostGetWindowRect(HWND p_window, RECT* p_rect);
LegoBool32 HostGetClientRect(HWND p_window, RECT* p_rect);
LegoBool32 HostMoveWindow(HWND p_window, LegoS32 p_x, LegoS32 p_y, LegoS32 p_width, LegoS32 p_height);
void HostScreenToClient(HWND p_window, POINT* p_point);
HWND HostGetWindowParent(HWND p_window);
HWND HostGetWindowOwner(HWND p_window);
// The window's Win32 style bits (WS_CHILD...); 0 on other backends.
LegoS32 HostGetWindowStyle(HWND p_window);
// Calls p_callback for every child window; FALSE when there is none.
LegoBool32 HostEnumChildWindows(HWND p_window, WNDENUMPROC p_callback, LPARAM p_user);
// Grows a client rectangle to the window rectangle of p_window's kind of
// window (its style, extended style and menu: AdjustWindowRectEx).
void HostAdjustWindowRect(HWND p_window, RECT* p_rect);

// Message boxes. p_flags are Win32's MB_* flags (buttons, icon); returns
// the button pressed (IDOK, IDCANCEL...), 0 on failure.
LegoS32 HostShowMessageBox(const LegoChar* p_text, const LegoChar* p_caption, LegoU32 p_flags);

// The rendering options dialog ("/options"; a dialog resource of the
// executable). Backends without dialog resources show nothing and return
// -1 (the options then come from the settings store as they are).
typedef INT_PTR(CALLBACK* HostDialogProc)(HWND, UINT, WPARAM, LPARAM);
INT_PTR HostRunDialog(HINSTANCE p_instance, LegoU32 p_resource, HostDialogProc p_procedure);
void HostEndDialog(HWND p_dialog, INT_PTR p_result);
// Check box state (BST_CHECKED / BST_UNCHECKED) of a dialog control.
LegoU32 HostGetDialogCheck(HWND p_dialog, LegoS32 p_control);
void HostSetDialogCheck(HWND p_dialog, LegoS32 p_control, LegoU32 p_state);

#endif // LR2_HOSTAPP_H
