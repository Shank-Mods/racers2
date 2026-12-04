#ifndef LR2_HOSTWINTYPES_H
#define LR2_HOSTWINTYPES_H

// The Win32 scalar types that the game's own interfaces use (BOOL, DWORD,
// LPCSTR...). On Windows this is <windows.h> itself. Elsewhere it defines
// the same names with the same sizes, and nothing else: no Win32 functions,
// so code that still calls the API fails to compile instead of linking to a
// stand-in. Game headers that only need the types include this instead of
// <windows.h> (docs/platform-layer.md).

#include "platform/host/hostconfig.h"

#if defined(_WIN32)
#include <windows.h>
#else

#include <stddef.h>
#include <string.h>

typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned int DWORD; // 32 bits on every target (unsigned long is 64 bits on LP64)
typedef int LONG;
typedef unsigned int UINT;
typedef int INT;
typedef unsigned int ULONG;
typedef long HRESULT;
typedef char CHAR;
typedef char* LPSTR;
typedef const char* LPCSTR;
typedef void* LPVOID;
typedef const void* LPCVOID;
typedef void* HANDLE;
typedef DWORD* LPDWORD;

#ifndef WINAPI
#define WINAPI
#endif
#ifndef CALLBACK
#define CALLBACK
#endif
#ifndef MAX_PATH
#define MAX_PATH 260
#endif
#ifndef INFINITE
#define INFINITE 0xffffffff
#endif

// Window and message types (stage 2, platform/host/hostapp.h). The game's
// window procedure and message loop keep Win32's vocabulary; a non-Windows
// backend (SDL2) delivers the few messages the game handles in this form.
// Handles are opaque pointers that only the backend interprets.
typedef short SHORT;
typedef unsigned short USHORT;
typedef unsigned short ATOM;
typedef long LONG_PTR;
typedef unsigned long ULONG_PTR;
typedef unsigned long DWORD_PTR;
typedef long INT_PTR;
typedef unsigned long UINT_PTR;
typedef UINT_PTR WPARAM;
typedef LONG_PTR LPARAM;
typedef LONG_PTR LRESULT;
typedef BYTE* LPBYTE;
typedef struct HWND__* HWND;
typedef struct HINSTANCE__* HINSTANCE;
typedef struct HMENU__* HMENU;
typedef struct HICON__* HICON;
typedef struct HBRUSH__* HBRUSH;
typedef struct HACCEL__* HACCEL;
typedef struct HKEY__* HKEY;
typedef LRESULT(CALLBACK* WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef BOOL(CALLBACK* WNDENUMPROC)(HWND, LPARAM);

typedef struct tagPOINT {
	LONG x;
	LONG y;
} POINT;

typedef struct tagRECT {
	LONG left;
	LONG top;
	LONG right;
	LONG bottom;
} RECT;

typedef struct tagMSG {
	HWND hwnd;
	UINT message;
	WPARAM wParam;
	LPARAM lParam;
	DWORD time;
	POINT pt;
} MSG;

typedef struct tagMINMAXINFO {
	POINT ptReserved;
	POINT ptMaxSize;
	POINT ptMaxPosition;
	POINT ptMinTrackSize;
	POINT ptMaxTrackSize;
} MINMAXINFO;

// Only passed through (retail's crash filter takes one).
typedef struct _EXCEPTION_POINTERS EXCEPTION_POINTERS;
#define EXCEPTION_EXECUTE_HANDLER 1

#define LOWORD(value) ((WORD) (((DWORD_PTR) (value)) & 0xffff))
#define HIWORD(value) ((WORD) ((((DWORD_PTR) (value)) >> 16) & 0xffff))
// Not an operating-system call: a memset, as in <winnt.h>.
#define ZeroMemory(destination, length) memset((destination), 0, (length))

#define MAKEINTRESOURCE(id) ((LPSTR) ((ULONG_PTR) ((WORD) (id))))

// The messages the game's window procedure and loop look at.
#define WM_DESTROY 0x0002
#define WM_SIZE 0x0005
#define WM_ACTIVATE 0x0006
#define WM_SETFOCUS 0x0007
#define WM_KILLFOCUS 0x0008
#define WM_CLOSE 0x0010
#define WM_QUIT 0x0012
#define WM_ACTIVATEAPP 0x001c
#define WM_GETMINMAXINFO 0x0024
#define WM_KEYDOWN 0x0100
#define WM_KEYUP 0x0101
#define WM_CHAR 0x0102
#define WM_INITDIALOG 0x0110
#define WM_COMMAND 0x0111
#define WM_SYSCOMMAND 0x0112
#define WM_POWERBROADCAST 0x0218
#define SC_SCREENSAVE 0xf140
#define SC_MONITORPOWER 0xf170
#define SIZE_RESTORED 0
#define SIZE_MINIMIZED 1
#define WA_INACTIVE 0
#define WA_ACTIVE 1

#define WS_CHILD 0x40000000L

#define VK_ESCAPE 0x1b
#define VK_F10 0x79

// Message boxes (HostShowMessageBox takes Win32's flags).
#define MB_OK 0x00000000L
#define MB_OKCANCEL 0x00000001L
#define MB_ICONERROR 0x00000010L
#define MB_ICONINFORMATION 0x00000040L
#define IDOK 1
#define IDCANCEL 2

// Dialog check boxes.
#define BST_UNCHECKED 0x0000
#define BST_CHECKED 0x0001

// COM identifiers and results (stages 3 and 4: the DirectInput and
// DirectSound vocabularies, platform/host/hostinputtypes.h and
// hostaudiotypes.h).
typedef struct _GUID {
	DWORD Data1;
	WORD Data2;
	WORD Data3;
	BYTE Data4[8];
} GUID;
typedef GUID IID;
#ifdef __cplusplus
typedef const GUID& REFGUID;
typedef const IID& REFIID;
inline bool IsEqualGUID(REFGUID p_a, REFGUID p_b)
{
	return memcmp(&p_a, &p_b, sizeof(GUID)) == 0;
}
#endif

#define S_OK ((HRESULT) 0)
#define S_FALSE ((HRESULT) 1)
#define SUCCEEDED(result) ((HRESULT) (result) >= 0)
#define FAILED(result) ((HRESULT) (result) < 0)
#define E_NOTIMPL ((HRESULT) 0x80004001L)
#define E_NOINTERFACE ((HRESULT) 0x80004002L)
#define E_FAIL ((HRESULT) 0x80004005L)
#define E_OUTOFMEMORY ((HRESULT) 0x8007000EL)
#define E_INVALIDARG ((HRESULT) 0x80070057L)

// The two headers of a .bmp file (render/capture/screenshotcapture.cpp
// writes them as they are: little-endian hosts only, until the byte-order
// work covers it).
#pragma pack(push, 2)
typedef struct tagBITMAPFILEHEADER {
	WORD bfType;
	DWORD bfSize;
	WORD bfReserved1;
	WORD bfReserved2;
	DWORD bfOffBits;
} BITMAPFILEHEADER;
#pragma pack(pop)

typedef struct tagBITMAPINFOHEADER {
	DWORD biSize;
	LONG biWidth;
	LONG biHeight;
	WORD biPlanes;
	WORD biBitCount;
	DWORD biCompression;
	DWORD biSizeImage;
	LONG biXPelsPerMeter;
	LONG biYPelsPerMeter;
	DWORD biClrUsed;
	DWORD biClrImportant;
} BITMAPINFOHEADER;

#endif // !_WIN32

#endif // LR2_HOSTWINTYPES_H
