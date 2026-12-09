#if 0
// Identified library routines; measured separately from reconstructed game code.

// The compiler-generated array constructor helper (no exception handling):
// calls the constructor on each element. Generated in every object that
// needs it; the linker keeps one copy.
// SYNTHETIC: LEGORACERS2 0x00401020
// `vector constructor iterator'

// LIBRARY: LEGORACERS2 0x00519ee0
// __onexit

// LIBRARY: LEGORACERS2 0x00519f5e
// _atexit

// LIBRARY: LEGORACERS2 0x00519f9f
// _sprintf

// LIBRARY: LEGORACERS2 0x0051a000
// _strncmp

// LIBRARY: LEGORACERS2 0x0051a038
// __ftol

// chkstk.obj and the linked PDB also expose __alloca_probe as an alias.
// LIBRARY: LEGORACERS2 0x0051a060
// __chkstk

// LIBRARY: LEGORACERS2 0x0051a08f
// __purecall

// LIBRARY: LEGORACERS2 0x0051a0a0
// _strrchr

// LIBRARY: LEGORACERS2 0x0051a19b
// _atol

// LIBRARY: LEGORACERS2 0x0051a231
// _vsprintf

// LIBRARY: LEGORACERS2 0x0051a2c2
// _atof

// LIBRARY: LEGORACERS2 0x0051a33b
// _WinMainCRTStartup

// LIBRARY: LEGORACERS2 0x0051a870
// __alldiv

// llshl.obj: all 31 bytes raw-identical (called by DirectShow's llMulDiv).
// LIBRARY: LEGORACERS2 0x0051a920
// __allshl

// LIBRARY: LEGORACERS2 0x0051a940
// __aullrem

// LIBRARY: LEGORACERS2 0x0051a9c0
// __aulldiv

// LIBRARY: LEGORACERS2 0x0051aa30
// __allmul

// LIBRARY: LEGORACERS2 0x0051aa70
// _strncpy

// LIBRARY: LEGORACERS2 0x0051ab6e
// _malloc

// LIBRARY: LEGORACERS2 0x0051ab80
// __nh_malloc

// LIBRARY: LEGORACERS2 0x0051abac
// __heap_alloc

// LIBRARY: LEGORACERS2 0x0051aca8
// _free

// LIBRARY: LEGORACERS2 0x0051ad91
// _wcscpy

// LIBRARY: LEGORACERS2 0x0051adc0
// _strstr

// LIBRARY: LEGORACERS2 0x0051b929
// _toupper

// LIBRARY: LEGORACERS2 0x0051baa0
// _memchr

// LIBRARY: LEGORACERS2 0x0051bb45
// _ldexp

// LIBRARY: LEGORACERS2 0x0051bd2b
// _floor

// LIBRARY: LEGORACERS2 0x0051be77
// _qsort

// LIBRARY: LEGORACERS2 0x0051bfcb
// _shortsort

// LIBRARY: LEGORACERS2 0x0051c019
// _swap

// LIBRARY: LEGORACERS2 0x0051c045
// _frexp

// LIBRARY: LEGORACERS2 0x0051c16e
// __forcdecpt

// LIBRARY: LEGORACERS2 0x0051c22e
// __fassign

// LIBRARY: LEGORACERS2 0x0051c26c
// __cftoe

// LIBRARY: LEGORACERS2 0x0051c2cd
// __cftoe2

// LIBRARY: LEGORACERS2 0x0051c38f
// __cftof

// LIBRARY: LEGORACERS2 0x0051c3e4
// __cftof2

// LIBRARY: LEGORACERS2 0x0051c48b
// __cftog

// LIBRARY: LEGORACERS2 0x0051c51e
// __cfltcvt

// LIBRARY: LEGORACERS2 0x0051e470
// _strlen

// LIBRARY: LEGORACERS2 0x0051e731
// __wincmdln

// LIBRARY: LEGORACERS2 0x0051e842
// __setargv

// LIBRARY: LEGORACERS2 0x0051e8db
// _parse_cmdline

// LIBRARY: LEGORACERS2 0x0051ea8f
// ___crtGetEnvironmentStringsA

// LIBRARY: LEGORACERS2 0x0051ebc1
// __ioinit

// LIBRARY: LEGORACERS2 0x00520dd0
// _strchr

// LIBRARY: LEGORACERS2 0x00521097
// __powhlp

// LIBRARY: LEGORACERS2 0x00521230
// _memset

// LIBRARY: LEGORACERS2 0x005217e9
// _strncnt

// LIBRARY: LEGORACERS2 0x00522115
// __copysign

// LIBRARY: LEGORACERS2 0x00522a14
// __abstract_cw

// LIBRARY: LEGORACERS2 0x00522aa6
// __hw_cw

// LIBRARY: LEGORACERS2 0x00522b2f
// _tolower

// LIBRARY: LEGORACERS2 0x00522c69
// __ZeroTail

// LIBRARY: LEGORACERS2 0x00522dd6
// __ShrMan

// LIBRARY: LEGORACERS2 0x00523055
// __fptostr

// LIBRARY: LEGORACERS2 0x00523128
// ___dtold

// LIBRARY: LEGORACERS2 0x005231e0
// _strcpy

// LIBRARY: LEGORACERS2 0x005231f0
// _strcat

// LIBRARY: LEGORACERS2 0x005236f9
// ___strgtold12

// LIBRARY: LEGORACERS2 0x00523e03
// _CPtoLCID

// LIBRARY: LEGORACERS2 0x00524017
// _strtoxl

// LIBRARY: LEGORACERS2 0x00524360
// _strcmp

// LIBRARY: LEGORACERS2 0x00524400
// _strcspn

// LIBRARY: LEGORACERS2 0x00524440
// _strpbrk

// LIBRARY: LEGORACERS2 0x00524e20
// __itoa

// LIBRARY: LEGORACERS2 0x00524e4d
// _xtoa

// _stricmp and _strcmpi are two labels on the same LIBCMT stricmp.obj body;
// the PDB names the address __strcmpi, so the annotation uses that alias.
// LIBRARY: LEGORACERS2 0x00524eb0
// __strcmpi

// LIBRARY: LEGORACERS2 0x00524f80
// __strnicmp

// LIBRARY: LEGORACERS2 0x005250c0
// _D3DXLoadSurfaceFromMemory@40

// LIBRARY: LEGORACERS2 0x005252f6
// _D3DXLoadSurfaceFromSurface@32

// Import thunks (`jmp [__imp_...]`) linked from the import libraries.
// LIBRARY: LEGORACERS2 0x004b2c30
// _timeGetTime@0

// LIBRARY: LEGORACERS2 0x00525090
// _RtlUnwind@16

// LIBRARY: LEGORACERS2 0x00525096
// _Direct3DCreate8@4

// Import thunk: `jmp [__imp__DirectInput8Create@20]` (DINPUT8.dll).
// LIBRARY: LEGORACERS2 0x0052dc00
// _DirectInput8Create@20

// Import thunk: retail imports DSOUND.dll by ordinal 11, which is DirectSoundCreate8.
// LIBRARY: LEGORACERS2 0x0052ded0
// _DirectSoundCreate8@12

// LIBRARY: LEGORACERS2 0x0052ded6
// __strupr

// LIBRARY: LEGORACERS2 0x0052e00a
// __strlwr
#endif
