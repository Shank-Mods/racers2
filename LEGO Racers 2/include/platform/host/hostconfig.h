#ifndef LR2_HOSTCONFIG_H
#define LR2_HOSTCONFIG_H

// The host platform layer: the small set of operating-system services the
// game needs (clock, threads, files, user folders), each with one backend
// per system. See docs/platform-layer.md.
//
// It is used when LR2_PLATFORM_LAYER is 1 (util/portable.h: every portable
// build). The retail-matching VC6 build keeps calling Win32 directly and
// compiles the backends to empty objects.
//
// Backends (exactly one is selected; define one of these to 1 to override):
//   LR2_HOST_WIN32    Windows (Win32 API; the same calls retail makes)
//   LR2_HOST_POSIX    Linux, macOS, other Unix (POSIX threads, stdio)
//   LR2_HOST_GENERIC  a C library only (no threads): compile checks, and the
//                     starting point of a console backend (Wii: libogc)

#include "types.h"

#if !defined(LR2_HOST_WIN32) && !defined(LR2_HOST_POSIX) && !defined(LR2_HOST_GENERIC)
#if defined(_WIN32)
#define LR2_HOST_WIN32 1
#elif defined(__unix__) || defined(__unix) || defined(__APPLE__)
#define LR2_HOST_POSIX 1
#else
#define LR2_HOST_GENERIC 1
#endif
#endif

#ifndef LR2_HOST_WIN32
#define LR2_HOST_WIN32 0
#endif
#ifndef LR2_HOST_POSIX
#define LR2_HOST_POSIX 0
#endif
#ifndef LR2_HOST_GENERIC
#define LR2_HOST_GENERIC 0
#endif

// 64-bit integers: VC6 has no `long long`.
#if defined(_MSC_VER)
typedef unsigned __int64 HostU64;
typedef __int64 HostS64;
#else
typedef unsigned long long HostU64;
typedef long long HostS64;
#endif

// The longest path the layer builds or returns, including the terminator
// (Win32 MAX_PATH; the game's own path buffers are this size or smaller).
#define HOST_MAX_PATH 260

#endif // LR2_HOSTCONFIG_H
