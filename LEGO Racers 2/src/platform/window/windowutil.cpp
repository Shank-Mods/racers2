#include "platform/window/windowutil.h"

#if LR2_PLATFORM_LAYER
// Portable builds: window geometry through the host layer
// (docs/platform-layer.md, stage 2).
#include "platform/host/hostapp.h"
#endif

// GLOBAL: LEGORACERS2 0x00679b80
HWND g_unk0x00679b80 = NULL;

// FUNCTION: LEGORACERS2 0x004b4b80
LONG GetWindowWidth(HWND p_window)
{
	RECT rect;
#if LR2_PLATFORM_LAYER
	HostGetWindowRect(p_window, &rect);
#else
	GetWindowRect(p_window, &rect);
#endif
	return rect.right - rect.left;
}

// FUNCTION: LEGORACERS2 0x004b4bb0
LONG GetWindowHeight(HWND p_window)
{
	RECT rect;
#if LR2_PLATFORM_LAYER
	HostGetWindowRect(p_window, &rect);
#else
	GetWindowRect(p_window, &rect);
#endif
	return rect.bottom - rect.top;
}

// FUNCTION: LEGORACERS2 0x004b4be0
LONG GetWindowLeft(HWND p_window)
{
	RECT rect;
#if LR2_PLATFORM_LAYER
	HostGetWindowRect(p_window, &rect);
#else
	GetWindowRect(p_window, &rect);
#endif
	return rect.left;
}

// FUNCTION: LEGORACERS2 0x004b4c00
LONG GetWindowTop(HWND p_window)
{
	RECT rect;
#if LR2_PLATFORM_LAYER
	HostGetWindowRect(p_window, &rect);
#else
	GetWindowRect(p_window, &rect);
#endif
	return rect.top;
}

// FUNCTION: LEGORACERS2 0x004b4c20
HWND GetWindowOwner(HWND p_window)
{
#if LR2_PLATFORM_LAYER
	return HostGetWindowOwner(p_window);
#else
	return (HWND) GetWindowLong(p_window, GWL_HWNDPARENT);
#endif
}

// FUNCTION: LEGORACERS2 0x004b4c30
LONG GetWindowStyle(HWND p_window)
{
#if LR2_PLATFORM_LAYER
	return HostGetWindowStyle(p_window);
#else
	return GetWindowLong(p_window, GWL_STYLE);
#endif
}

// FUNCTION: LEGORACERS2 0x004b4c40
BOOL SetWindowWidth(HWND p_window, LONG p_width)
{
	RECT rect;
	if (GetWindowWidth(p_window) == p_width) {
		return FALSE;
	}
#if LR2_PLATFORM_LAYER
	HostGetWindowRect(p_window, &rect);
#else
	GetWindowRect(p_window, &rect);
#endif
	if ((GetWindowStyle(p_window) & WS_CHILD) && GetWindowOwner(p_window) != NULL) {
		ScreenRectToClient(GetWindowOwner(p_window), &rect);
	}
#if LR2_PLATFORM_LAYER
	HostMoveWindow(p_window, rect.left, rect.top, p_width, rect.bottom - rect.top);
#else
	MoveWindow(p_window, rect.left, rect.top, p_width, rect.bottom - rect.top, TRUE);
#endif
	return TRUE;
}

// FUNCTION: LEGORACERS2 0x004b4cd0
BOOL SetWindowHeight(HWND p_window, LONG p_height)
{
	RECT rect;
	if (GetWindowHeight(p_window) == p_height) {
		return FALSE;
	}
#if LR2_PLATFORM_LAYER
	HostGetWindowRect(p_window, &rect);
#else
	GetWindowRect(p_window, &rect);
#endif
	if ((GetWindowStyle(p_window) & WS_CHILD) && GetWindowOwner(p_window) != NULL) {
		ScreenRectToClient(GetWindowOwner(p_window), &rect);
	}
#if LR2_PLATFORM_LAYER
	HostMoveWindow(p_window, rect.left, rect.top, rect.right - rect.left, p_height);
#else
	MoveWindow(p_window, rect.left, rect.top, rect.right - rect.left, p_height, TRUE);
#endif
	return TRUE;
}

// FUNCTION: LEGORACERS2 0x004b4d60
BOOL CALLBACK ExpandChildWindowBounds(HWND p_window, LPARAM p_bounds)
{
	RECT rect;
	RECT* bounds = (RECT*) p_bounds;
#if LR2_PLATFORM_LAYER
	if (HostGetWindowParent(p_window) == g_unk0x00679b80) {
		HostGetWindowRect(p_window, &rect);
		ScreenRectToClient(HostGetWindowParent(p_window), &rect);
#else
	if (GetParent(p_window) == g_unk0x00679b80) {
		GetWindowRect(p_window, &rect);
		ScreenRectToClient(GetParent(p_window), &rect);
#endif
		if (rect.bottom > bounds->bottom) {
			bounds->bottom = rect.bottom;
		}
		if (rect.right > bounds->right) {
			bounds->right = rect.right;
		}
		if (rect.left < bounds->left) {
			bounds->left = rect.left;
		}
		if (rect.top < bounds->top) {
			bounds->top = rect.top;
		}
	}
	return TRUE;
}

// FUNCTION: LEGORACERS2 0x004b4de0
void FitWindowToChildren(HWND p_window)
{
	RECT rect;
	rect.bottom = 0;
	rect.top = 0;
	rect.left = 0;
	rect.right = 0;
	g_unk0x00679b80 = p_window;
#if LR2_PLATFORM_LAYER
	if (HostEnumChildWindows(p_window, ExpandChildWindowBounds, (LPARAM) &rect)) {
		HostAdjustWindowRect(p_window, &rect);
#else
	if (EnumChildWindows(p_window, ExpandChildWindowBounds, (LPARAM) &rect)) {
		LONG style = GetWindowLong(p_window, GWL_STYLE);
		LONG exStyle = GetWindowLong(p_window, GWL_EXSTYLE);
		BOOL hasMenu = GetMenu(p_window) != NULL;
		AdjustWindowRectEx(&rect, style, hasMenu, exStyle);
#endif
		LONG width = rect.right - rect.left;
		LONG height = rect.bottom - rect.top;
		SetWindowWidth(p_window, width);
		SetWindowHeight(p_window, height);
	}
}

// FUNCTION: LEGORACERS2 0x004b4e80
BOOL ScreenRectToClient(HWND p_window, RECT* p_rect)
{
	POINT topLeft;
	POINT bottomRight;
	topLeft.x = p_rect->left;
	topLeft.y = p_rect->top;
	bottomRight.x = p_rect->right;
	bottomRight.y = p_rect->bottom;
#if LR2_PLATFORM_LAYER
	HostScreenToClient(p_window, &topLeft);
	HostScreenToClient(p_window, &bottomRight);
#else
	ScreenToClient(p_window, &topLeft);
	ScreenToClient(p_window, &bottomRight);
#endif
	p_rect->bottom = bottomRight.y;
	p_rect->right = bottomRight.x;
	p_rect->top = topLeft.y;
	p_rect->left = topLeft.x;
	return TRUE;
}
