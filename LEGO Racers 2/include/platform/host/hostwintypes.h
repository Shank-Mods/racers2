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

#endif // !_WIN32

#endif // LR2_HOSTWINTYPES_H
