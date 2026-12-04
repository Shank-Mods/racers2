// Host layer, Windows backend of the application, window and settings
// interfaces (docs/platform-layer.md, stage 2): the same Win32 calls, with the
// same arguments, that the retail-matching build makes directly (in
// core/runtime/gameentry.cpp, platform/window/*.cpp, the registry readers).
// Only compiled into portable builds (LR2_PLATFORM_LAYER) on Windows.
#ifndef _WIN32_DCOM
#define _WIN32_DCOM
#endif

#include "platform/host/hostapp.h"
#include "platform/host/hostsettings.h"

#if LR2_PLATFORM_LAYER && LR2_HOST_WIN32

#include <string.h>
#include <windows.h>

#if !LR2_HOST_SDL

#include <objbase.h>

// Process.

LegoBool32 HostClaimSingleInstance(const LegoChar* p_lockName)
{
	// Retail keeps the handle for the life of the process.
	HANDLE instanceMutex = CreateMutex(NULL, FALSE, p_lockName);
	return instanceMutex != NULL && GetLastError() != ERROR_ALREADY_EXISTS;
}

void HostActivateOtherInstance(const LegoChar* p_windowClass, const LegoChar* p_windowTitle)
{
	HWND previousWindow = FindWindow(p_windowClass, p_windowTitle);
	if (previousWindow != NULL) {
		if (IsIconic(previousWindow)) {
			ShowWindow(previousWindow, SW_RESTORE);
		}
		SetForegroundWindow(previousWindow);
	}
}

// Retail's filter (0x004c32b0): any crash ends the process without the
// system's error dialog.
static LONG WINAPI HostQuietCrashFilter(EXCEPTION_POINTERS*)
{
	return EXCEPTION_EXECUTE_HANDLER;
}

void HostStartProcessServices()
{
	SetUnhandledExceptionFilter(HostQuietCrashFilter);
	CoInitializeEx(NULL, 0);
}

void HostStopProcessServices()
{
	CoUninitialize();
}

LegoU32 HostGetProcessId()
{
	return GetCurrentProcessId();
}

void HostSetCurrentDirectory(const LegoChar* p_path)
{
	SetCurrentDirectory(p_path);
}

void HostExitProcess(LegoU32 p_exitCode)
{
	ExitProcess(p_exitCode);
}

void HostDebugBreak()
{
	DebugBreak();
}

LegoU32 HostGetTotalPhysicalMemory()
{
	MEMORYSTATUS memoryStatus;
	memset(&memoryStatus, 0, sizeof(memoryStatus));
	memoryStatus.dwLength = sizeof(memoryStatus);
	GlobalMemoryStatus(&memoryStatus);
	return (LegoU32) memoryStatus.dwTotalPhys;
}

// Messages.

LegoBool32 HostPeekMessage(MSG* p_message, LegoBool32 p_remove)
{
	return PeekMessage(p_message, NULL, 0, 0, p_remove ? PM_REMOVE : PM_NOREMOVE) != FALSE;
}

LegoS32 HostWaitMessage(MSG* p_message)
{
	return GetMessage(p_message, NULL, 0, 0);
}

void HostDispatchMessage(MSG* p_message)
{
	TranslateMessage(p_message);
	DispatchMessage(p_message);
}

void HostPostQuitMessage(LegoS32 p_exitCode)
{
	PostQuitMessage(p_exitCode);
}

LRESULT HostDefaultWindowProc(HWND p_window, UINT p_message, WPARAM p_wParam, LPARAM p_lParam)
{
	return DefWindowProc(p_window, p_message, p_wParam, p_lParam);
}

LegoS16 HostGetAsyncKeyState(LegoS32 p_virtualKey)
{
	return GetAsyncKeyState(p_virtualKey);
}

// Windows.

LegoBool32 HostRegisterWindowClass(
	HINSTANCE p_instance,
	const LegoChar* p_className,
	WNDPROC p_windowProcedure,
	LegoU32 p_iconResource,
	LegoBool32 p_arrowCursor
)
{
	WNDCLASSEX windowClass;
	ZeroMemory(&windowClass, sizeof(windowClass));
	windowClass.cbSize = sizeof(windowClass);
	windowClass.style = CS_HREDRAW | CS_VREDRAW;
	windowClass.lpfnWndProc = p_windowProcedure;
	windowClass.hInstance = p_instance;
	windowClass.hIcon = LoadIcon(p_instance, MAKEINTRESOURCE((WORD) p_iconResource));
	windowClass.hCursor = p_arrowCursor ? LoadCursor(NULL, MAKEINTRESOURCE(0x7f00)) : NULL;
	windowClass.lpszClassName = p_className;
	windowClass.hbrBackground = (HBRUSH) GetStockObject(4);
	return (SHORT) RegisterClassEx(&windowClass) != 0;
}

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
)
{
	DWORD extendedStyle;
	DWORD style;
	LONG windowWidth;
	LONG windowHeight;
	if (!p_fullscreen) {
		// Retail's sizes: a caption, border and minimise/maximise boxes, with
		// a client edge (0x300 = WS_EX_CLIENTEDGE | WS_EX_WINDOWEDGE).
		RECT bounds;
		bounds.left = 0;
		bounds.top = 0;
		bounds.right = p_width;
		bounds.bottom = p_height;
		AdjustWindowRectEx(&bounds, WS_OVERLAPPEDWINDOW, p_hasMenu, 0x300);
		windowWidth = bounds.right - bounds.left;
		windowHeight = bounds.bottom - bounds.top;
		extendedStyle = 0x300;
		style = 0x00cb0000;
	}
	else {
		p_x = 0;
		p_y = 0;
		windowWidth = GetSystemMetrics(SM_CXSCREEN);
		windowHeight = GetSystemMetrics(SM_CYSCREEN);
		extendedStyle = WS_EX_TOPMOST;
		style = WS_POPUP;
	}
	return CreateWindowEx(
		extendedStyle,
		p_className,
		p_title,
		style,
		p_x,
		p_y,
		windowWidth,
		windowHeight,
		NULL,
		NULL,
		p_instance,
		NULL
	);
}

HWND HostCreateViewWindow(HINSTANCE p_instance, HWND p_parent, LegoS32 p_width, LegoS32 p_height)
{
	return CreateWindowEx(
		0,
		"static",
		"I love this editor",
		0x50000007,
		0,
		0,
		p_width,
		p_height,
		p_parent,
		(HMENU) 1,
		p_instance,
		NULL
	);
}

void HostShowMainWindow(HWND p_window)
{
	ShowWindow(p_window, SW_HIDE);
	SetForegroundWindow(p_window);
	SetFocus(p_window);
	ShowWindow(p_window, SW_SHOWNORMAL);
}

HACCEL HostLoadAccelerators(HINSTANCE p_instance, LegoU32 p_resource)
{
	return LoadAccelerators(p_instance, MAKEINTRESOURCE((WORD) p_resource));
}

LegoBool32 HostDestroyWindow(HWND p_window)
{
	return DestroyWindow(p_window) != FALSE;
}

LegoBool32 HostIsWindowMinimised(HWND p_window)
{
	return IsIconic(p_window) != FALSE;
}

HWND HostGetActiveWindow()
{
	return GetActiveWindow();
}

LegoBool32 HostSetForegroundWindow(HWND p_window)
{
	return SetForegroundWindow(p_window);
}

HWND HostSetActiveWindow(HWND p_window)
{
	return SetActiveWindow(p_window);
}

LegoS32 HostGetScreenWidth()
{
	return GetSystemMetrics(SM_CXSCREEN);
}

LegoS32 HostGetScreenHeight()
{
	return GetSystemMetrics(SM_CYSCREEN);
}

LegoS32 HostShowCursor(LegoBool32 p_show)
{
	return ShowCursor(p_show);
}

LegoBool32 HostGetWindowRect(HWND p_window, RECT* p_rect)
{
	return GetWindowRect(p_window, p_rect) != FALSE;
}

LegoBool32 HostGetClientRect(HWND p_window, RECT* p_rect)
{
	return GetClientRect(p_window, p_rect) != FALSE;
}

LegoBool32 HostMoveWindow(HWND p_window, LegoS32 p_x, LegoS32 p_y, LegoS32 p_width, LegoS32 p_height)
{
	return MoveWindow(p_window, p_x, p_y, p_width, p_height, TRUE) != FALSE;
}

void HostScreenToClient(HWND p_window, POINT* p_point)
{
	ScreenToClient(p_window, p_point);
}

HWND HostGetWindowParent(HWND p_window)
{
	return GetParent(p_window);
}

HWND HostGetWindowOwner(HWND p_window)
{
	return (HWND) GetWindowLong(p_window, GWL_HWNDPARENT);
}

LegoS32 HostGetWindowStyle(HWND p_window)
{
	return GetWindowLong(p_window, GWL_STYLE);
}

LegoBool32 HostEnumChildWindows(HWND p_window, WNDENUMPROC p_callback, LPARAM p_user)
{
	return EnumChildWindows(p_window, p_callback, p_user) != FALSE;
}

void HostAdjustWindowRect(HWND p_window, RECT* p_rect)
{
	LONG style = GetWindowLong(p_window, GWL_STYLE);
	LONG exStyle = GetWindowLong(p_window, GWL_EXSTYLE);
	BOOL hasMenu = GetMenu(p_window) != NULL;
	AdjustWindowRectEx(p_rect, style, hasMenu, exStyle);
}

// Message boxes and the options dialog.

LegoS32 HostShowMessageBox(const LegoChar* p_text, const LegoChar* p_caption, LegoU32 p_flags)
{
	return MessageBox(NULL, p_text, p_caption, p_flags);
}

INT_PTR HostRunDialog(HINSTANCE p_instance, LegoU32 p_resource, HostDialogProc p_procedure)
{
	return DialogBoxParam(p_instance, MAKEINTRESOURCE((WORD) p_resource), NULL, (DLGPROC) p_procedure, 0);
}

void HostEndDialog(HWND p_dialog, INT_PTR p_result)
{
	EndDialog(p_dialog, p_result);
}

LegoU32 HostGetDialogCheck(HWND p_dialog, LegoS32 p_control)
{
	return (LegoU32) SendDlgItemMessage(p_dialog, p_control, BM_GETCHECK, 0, 0);
}

void HostSetDialogCheck(HWND p_dialog, LegoS32 p_control, LegoU32 p_state)
{
	SendDlgItemMessage(p_dialog, p_control, BM_SETCHECK, p_state, 0);
}

#endif // !LR2_HOST_SDL

#if !LR2_HOST_SETTINGS_FILE

// Settings: the registry. The handle is the HKEY itself.

HostSettings* HostOpenSettings(LegoS32 p_scope, const LegoChar* p_path, LegoBool32* p_existed)
{
	HKEY key = NULL;
	DWORD disposition = 0;
	RegCreateKeyEx(
		p_scope == e_hostSettingsMachine ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER,
		p_path,
		0,
		NULL,
		0,
		KEY_ALL_ACCESS,
		NULL,
		&key,
		&disposition
	);
	if (p_existed != NULL) {
		*p_existed = disposition == REG_OPENED_EXISTING_KEY;
	}
	return (HostSettings*) key;
}

void HostCloseSettings(HostSettings* p_settings)
{
	RegCloseKey((HKEY) p_settings);
}

LegoBool32 HostReadSettingNumber(HostSettings* p_settings, const LegoChar* p_name, LegoU32* p_value)
{
	DWORD value;
	DWORD size = sizeof(value);
	if (RegQueryValueEx((HKEY) p_settings, p_name, NULL, NULL, (BYTE*) &value, &size) != ERROR_SUCCESS) {
		return FALSE;
	}
	*p_value = value;
	return TRUE;
}

LegoBool32 HostReadSettingString(HostSettings* p_settings, const LegoChar* p_name, LegoChar* p_buffer, LegoU32* p_bytes)
{
	DWORD size = *p_bytes;
	if (RegQueryValueEx((HKEY) p_settings, p_name, NULL, NULL, (BYTE*) p_buffer, &size) != ERROR_SUCCESS) {
		return FALSE;
	}
	*p_bytes = size;
	return TRUE;
}

void HostWriteSettingNumber(HostSettings* p_settings, const LegoChar* p_name, LegoU32 p_value)
{
	DWORD value = p_value;
	RegSetValueEx((HKEY) p_settings, p_name, 0, REG_DWORD, (const BYTE*) &value, sizeof(value));
}

#endif // !LR2_HOST_SETTINGS_FILE

#endif // LR2_PLATFORM_LAYER && LR2_HOST_WIN32
