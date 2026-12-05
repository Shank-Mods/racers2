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

// Window and application (platform/host/hostapp.h, stage 2): the window,
// message loop, message boxes and process services come from
//   LR2_HOST_SDL = 1  SDL2 (src/platform/host/hostappsdl.cpp), on any system;
//   otherwise         the system's own: Win32 (hostappwin32.cpp) on Windows,
//                     none yet elsewhere (an SDL2 build is the desktop path).
#ifndef LR2_HOST_SDL
#define LR2_HOST_SDL 0
#endif

// Settings store (platform/host/hostsettings.h): the registry on Windows,
// as retail; a settings file (settings.ini in the user folder,
// hostsettingsfile.cpp) elsewhere. Define LR2_HOST_SETTINGS_FILE=1 to use
// the file on Windows too.
#ifndef LR2_HOST_SETTINGS_FILE
#if LR2_HOST_WIN32
#define LR2_HOST_SETTINGS_FILE 0
#else
#define LR2_HOST_SETTINGS_FILE 1
#endif
#endif

// Sound (platform/host/hostaudio.h, stage 4):
//   LR2_HOST_AUDIO_DSOUND = 1  DirectSound 8 and MCI (hostaudiodsound.cpp):
//                              the default on Windows without SDL;
//   otherwise                  the software mixer (hostaudiomixer.cpp) with
//                              SDL2 audio (LR2_HOST_SDL, hostaudiosdl.cpp) or
//                              no output (hostaudionull.cpp).
#ifndef LR2_HOST_AUDIO_DSOUND
#if LR2_HOST_WIN32 && !LR2_HOST_SDL
#define LR2_HOST_AUDIO_DSOUND 1
#else
#define LR2_HOST_AUDIO_DSOUND 0
#endif
#endif

// Render device (platform/host/hostrender.h, stage 5):
//   LR2_HOST_RENDER_D3D8 = 1  Direct3D 8 (hostrenderd3d8.cpp): the default on
//                             Windows without SDL;
//   otherwise                 OpenGL 2.1 / ES 2 (hostrendergl.cpp).
#ifndef LR2_HOST_RENDER_D3D8
#if LR2_HOST_WIN32 && !LR2_HOST_SDL
#define LR2_HOST_RENDER_D3D8 1
#else
#define LR2_HOST_RENDER_D3D8 0
#endif
#endif
// With OpenGL: LR2_HOST_RENDER_GLES = 1 asks for an OpenGL ES 2.0 context
// (handhelds, the Steam Deck's GLES drivers) instead of desktop OpenGL 2.1;
// the shaders are the same.
#ifndef LR2_HOST_RENDER_GLES
#define LR2_HOST_RENDER_GLES 0
#endif

// Movies (platform/host/hostmovie.h, stage 6):
//   LR2_HOST_MOVIE_DSHOW = 1  retail's DirectShow graph (video/moviedirectshow.cpp,
//                             video/moviefilter.cpp): the default on Windows
//                             without SDL; it draws with Direct3D 8, so it
//                             needs LR2_HOST_RENDER_D3D8;
//   otherwise                 the portable player (video/movieportable.cpp)
//                             over a decoder: LR2_HOST_MOVIE_PLMPEG = 1
//                             (pl_mpeg, hostmovieplmpeg.cpp), LR2_HOST_MOVIE_RAW
//                             = 1 (pre-decoded test files, hostmovieraw.cpp),
//                             else none (hostmovienull.cpp: movies skipped).
#ifndef LR2_HOST_MOVIE_DSHOW
#if LR2_HOST_WIN32 && !LR2_HOST_SDL && LR2_HOST_RENDER_D3D8
#define LR2_HOST_MOVIE_DSHOW 1
#else
#define LR2_HOST_MOVIE_DSHOW 0
#endif
#endif
#ifndef LR2_HOST_MOVIE_PLMPEG
#define LR2_HOST_MOVIE_PLMPEG 0
#endif
#ifndef LR2_HOST_MOVIE_RAW
#define LR2_HOST_MOVIE_RAW 0
#endif

// Network play (platform/host/hostnetworktypes.h):
//   LR2_HOST_NETWORK_DPLAY = 1  DirectPlay 8 (the DirectX 8 SDK's headers,
//                               retail's CoCreateInstance): the default on
//                               Windows without SDL;
//   LR2_HOST_NETWORK_UDP = 1    the DirectPlay 8 subset the game uses, over
//                               UDP sockets (src/platform/host/
//                               hostnetworkudp.cpp; docs/network-mode.md):
//                               the default elsewhere on Windows and POSIX;
//   neither                     no network sessions (consoles until they get
//                               a socket backend).
#ifndef LR2_HOST_NETWORK_DPLAY
#if LR2_HOST_WIN32 && !LR2_HOST_SDL
#define LR2_HOST_NETWORK_DPLAY 1
#else
#define LR2_HOST_NETWORK_DPLAY 0
#endif
#endif
#ifndef LR2_HOST_NETWORK_UDP
#if !LR2_HOST_NETWORK_DPLAY && (LR2_HOST_WIN32 || LR2_HOST_POSIX)
#define LR2_HOST_NETWORK_UDP 1
#else
#define LR2_HOST_NETWORK_UDP 0
#endif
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
