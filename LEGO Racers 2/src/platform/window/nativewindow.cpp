#include "platform/window/nativewindow.h"

#include "core/application/application.h"
#include "core/application/commandline.h"
#include "core/debug/diagnostics.h"
#include "core/runtime/startup.h"
#include "platform/window/windowutil.h"
#include "render/device/displayconfig.h"
#include "types.h"

#if LR2_PLATFORM_LAYER
// Portable builds: the window through the host layer (docs/platform-layer.md,
// stage 2). The Win32 backend makes the calls below with the same arguments.
#include "platform/host/hostapp.h"
#endif

// GLOBAL: LEGORACERS2 0x0067a4a0
HWND g_mainWindow = NULL;

// GLOBAL: LEGORACERS2 0x0067a4a4
HWND g_viewWindow = NULL;

// The display initializer copies the application title to this buffer before
// creating the window. The following WNDPROC global begins 64 bytes later.
// GLOBAL: LEGORACERS2 0x0067a4ac
char g_windowTitle[64] = {0};

// GLOBAL: LEGORACERS2 0x0067a4f4
HACCEL g_windowAccelerators = NULL;

// FUNCTION: LEGORACERS2 0x004b46c0
BOOL CreateNativeWindow(WNDPROC p_windowProcedure)
{
#if LR2_PLATFORM_LAYER
	// The backend gives the class its black background itself.
	ATOM windowClass = RegisterNativeWindowClass(p_windowProcedure, NULL);
#else
	HBRUSH backgroundBrush = (HBRUSH) GetStockObject(4);
	ATOM windowClass = RegisterNativeWindowClass(p_windowProcedure, backgroundBrush);
#endif
	if ((SHORT) windowClass == 0) {
		return FALSE;
	}

	LONG x = 0;
	LONG y = 0;
	if (FUN_004b4a60("/windowx")) {
		x = FUN_004b4b30("/windowx");
	}
	if (FUN_004b4a60("/windowy")) {
		y = FUN_004b4b30("/windowy");
	}

	return CreateNativeWindowEx(
		1,
		x,
		y,
		g_displayConfiguration->m_width,
		g_displayConfiguration->m_height,
		g_displayConfiguration->m_fullscreen
	);
}

// STUB: LEGORACERS2 0x004b4750
ATOM RegisterNativeWindowClass(WNDPROC p_windowProcedure, HBRUSH p_backgroundBrush)
{
#if LR2_PLATFORM_LAYER
	// Nonzero when registered (the caller only tests that).
	(void) p_backgroundBrush;
	LegoU32 iconResource = GetApplication()->GetIconResourceId();
	LegoBool32 arrowCursor = GetApplication()->IsDevelopmentMode() ? FALSE : TRUE;
	return HostRegisterWindowClass(g_hInstance, "Saracen II", p_windowProcedure, iconResource, arrowCursor) ? 1 : 0;
#else
	WNDCLASSEX windowClass;
	ZeroMemory(&windowClass, sizeof(windowClass));

	DWORD backgroundValue = (DWORD) p_backgroundBrush;
	if (backgroundValue <= 0x18) {
		p_backgroundBrush = (HBRUSH) (backgroundValue + 1);
	}

	windowClass.cbSize = sizeof(windowClass);
	windowClass.style = CS_HREDRAW | CS_VREDRAW;
	windowClass.lpfnWndProc = p_windowProcedure;
	windowClass.hInstance = g_hInstance;
	windowClass.hIcon = LoadIcon(g_hInstance, MAKEINTRESOURCE((WORD) GetApplication()->GetIconResourceId()));
	windowClass.hCursor = GetApplication()->IsDevelopmentMode() ? NULL : LoadCursor(NULL, MAKEINTRESOURCE(0x7f00));
	windowClass.lpszClassName = "Saracen II";
	windowClass.hbrBackground = p_backgroundBrush;

	return RegisterClassEx(&windowClass);
#endif
}

// STUB: LEGORACERS2 0x004b4800
BOOL CreateNativeWindowEx(LONG p_unused, LONG p_x, LONG p_y, LONG p_width, LONG p_height, LONG p_fullscreen)
{
#if LR2_PLATFORM_LAYER
	if (p_x == 0) {
		p_x = HOST_DEFAULT_POSITION;
	}
	if (p_y == 0) {
		p_y = HOST_DEFAULT_POSITION;
	}
	if (p_width == 0) {
		p_width = HostGetScreenWidth() / 4 * 3;
	}
	if (p_height == 0) {
		p_height = HostGetScreenHeight() / 4 * 3;
	}

	// Windowed: a caption and border around a p_width x p_height client
	// area; fullscreen: a topmost popup over the whole screen.
	HWND window = HostCreateMainWindow(
		g_hInstance,
		"Saracen II",
		g_windowTitle,
		p_x,
		p_y,
		p_width,
		p_height,
		p_fullscreen != 0,
		GetApplication()->IsDevelopmentMode()
	);
	if (window == NULL) {
		return FALSE;
	}

	HWND viewWindow = window;
	if (GetApplication()->IsDevelopmentMode()) {
		viewWindow = HostCreateViewWindow(g_hInstance, window, p_width, p_height);
		if (viewWindow == NULL) {
			ReportFatalError("Could not make view window");
		}
	}

	HostShowMainWindow(window);
	FitWindowToChildren(window);

	g_mainWindow = window;
	g_viewWindow = viewWindow;

	if (GetApplication()->IsDevelopmentMode()) {
		g_windowAccelerators = HostLoadAccelerators(g_hInstance, GetApplication()->GetAcceleratorResourceId());
	}

	return TRUE;
#else
	if (p_x == 0) {
		p_x = CW_USEDEFAULT;
	}
	if (p_y == 0) {
		p_y = CW_USEDEFAULT;
	}
	if (p_width == 0) {
		p_width = GetSystemMetrics(SM_CXSCREEN) / 4 * 3;
	}
	if (p_height == 0) {
		p_height = GetSystemMetrics(SM_CYSCREEN) / 4 * 3;
	}

	DWORD extendedStyle;
	DWORD style;
	LONG windowWidth;
	LONG windowHeight;
	if (p_fullscreen == 0) {
		RECT bounds;
		bounds.left = 0;
		bounds.top = 0;
		bounds.right = p_width;
		bounds.bottom = p_height;
		AdjustWindowRectEx(&bounds, WS_OVERLAPPEDWINDOW, GetApplication()->IsDevelopmentMode(), 0x300);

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

	HWND window = CreateWindowEx(
		extendedStyle,
		"Saracen II",
		g_windowTitle,
		style,
		p_x,
		p_y,
		windowWidth,
		windowHeight,
		NULL,
		NULL,
		g_hInstance,
		NULL
	);
	if (window == NULL) {
		return FALSE;
	}

	HWND viewWindow = window;
	if (GetApplication()->IsDevelopmentMode()) {
		viewWindow = CreateWindowEx(
			0,
			"static",
			"I love this editor",
			0x50000007,
			0,
			0,
			p_width,
			p_height,
			window,
			(HMENU) 1,
			g_hInstance,
			NULL
		);
		if (viewWindow == NULL) {
			ReportFatalError("Could not make view window");
		}
	}

	ShowWindow(window, SW_HIDE);
	SetForegroundWindow(window);
	SetFocus(window);
	ShowWindow(window, SW_SHOWNORMAL);
	FitWindowToChildren(window);

	g_mainWindow = window;
	g_viewWindow = viewWindow;

	if (GetApplication()->IsDevelopmentMode()) {
		g_windowAccelerators =
			LoadAccelerators(g_hInstance, MAKEINTRESOURCE((WORD) GetApplication()->GetAcceleratorResourceId()));
	}

	return TRUE;
#endif
}

// Retail keeps this accessor in a separate small unit (after the joystick
// code); the audio service asks it for the DirectSound window.
// FUNCTION: LEGORACERS2 0x004ee6d0
HWND GetMainWindow()
{
	return g_mainWindow;
}
