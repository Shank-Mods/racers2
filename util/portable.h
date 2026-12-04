#ifndef LR2_PORTABLE_HEADER_H
#define LR2_PORTABLE_HEADER_H

// Portability switch for the byte-matching helpers.
//
// The rebuild is compared instruction by instruction with the retail
// executable, which was built by 32-bit x86 Visual C++ 6. To reproduce
// retail's code, some helpers rely on things only that compiler does:
// inline x87 assembly, calling a __fastcall function through a
// member-function pointer, register calling conventions. See
// docs/porting.md.
//
// LR2_MSVC_X86_TRICKS is 1 when those helpers use the matching tricks: a
// 32-bit x86 Microsoft compiler, and LR2_PORTABLE not defined. Everywhere
// else, and whenever LR2_PORTABLE is defined (even with VC6, to check that
// the portable code compiles), it is 0 and every helper uses plain,
// standard C++ with the same behaviour. Test it with #if, never #ifdef.
#if defined(_MSC_VER) && defined(_M_IX86) && !defined(LR2_PORTABLE)
#define LR2_MSVC_X86_TRICKS 1
#else
#define LR2_MSVC_X86_TRICKS 0
#endif

// LR2_PLATFORM_LAYER is 1 when the game reaches the operating system through
// the portable host layer (platform/host/*.h: clock, threads, files, user
// folders; docs/platform-layer.md) instead of calling Win32 directly. It
// follows LR2_MSVC_X86_TRICKS: the retail-matching build keeps retail's
// direct Win32/DirectX calls, every portable build uses the layer. Define it
// to 0 or 1 on the command line to choose otherwise. Test it with #if.
#ifndef LR2_PLATFORM_LAYER
#if LR2_MSVC_X86_TRICKS
#define LR2_PLATFORM_LAYER 0
#else
#define LR2_PLATFORM_LAYER 1
#endif
#endif

// LR2_BIG_ENDIAN is 1 on big-endian targets (the Wii's PowerPC). Every data
// file the game reads is little-endian (docs/data-formats.md); a big-endian
// build swaps each multi-byte field once, right after a loader reads it, and
// back before a save is written. Detected from the compiler; define it to 0
// or 1 on the command line to override. Test it with #if.
//
// LR2_SWAP_ON_LOAD selects the swapping code in the loaders. It follows
// LR2_BIG_ENDIAN; the host-side tests (tests/test_endian_swap.py) set it to 1
// on a little-endian PC to run the swaps on pre-swapped files. Both are 0 in
// the retail-matching build, where the swaps compile to nothing.
#ifndef LR2_BIG_ENDIAN
#if (defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__) ||          \
	defined(__BIG_ENDIAN__) || defined(_BIG_ENDIAN) || defined(__ARMEB__) || defined(__AVR32__)
#define LR2_BIG_ENDIAN 1
#else
#define LR2_BIG_ENDIAN 0
#endif
#endif

#ifndef LR2_SWAP_ON_LOAD
#define LR2_SWAP_ON_LOAD LR2_BIG_ENDIAN
#endif

// In-memory byte order (docs/data-formats.md, "In-memory byte order"). Some
// game data is a 4-byte memory image written byte by byte and read as a word,
// or the reverse: D3D colours (0xAARRGGBB, so bytes B, G, R, A on a
// little-endian CPU) built or patched through a byte pointer, controller
// input words ({u8 buttons, u8 buttons, s8 axis, s8 axis}) tested with masks.
// LR2_WORD_BYTE(n) is the byte offset of bits 8n..8n+7 within a 32-bit word,
// LR2_HALF_BYTE(n) the same within a 16-bit word, and LR2_LE_WORD(value)
// converts between a word's value and the value a little-endian CPU reads
// from the same four bytes (a byte swap on big-endian). All three are the
// identity on little-endian builds, so retail's code is unchanged there.
#if LR2_BIG_ENDIAN
#define LR2_WORD_BYTE(p_index) (3 - (p_index))
#define LR2_HALF_BYTE(p_index) (1 - (p_index))
#define LR2_LE_WORD(p_value)                                                                                           \
	((((unsigned long) (p_value)) >> 24) | ((((unsigned long) (p_value)) >> 8) & 0x0000ff00UL) |                       \
	 ((((unsigned long) (p_value)) << 8) & 0x00ff0000UL) | (((unsigned long) (p_value)) << 24))
#else
#define LR2_WORD_BYTE(p_index) (p_index)
#define LR2_HALF_BYTE(p_index) (p_index)
#define LR2_LE_WORD(p_value) (p_value)
#endif

// LR2_FORCEINLINE marks the helpers of a few large retail functions that
// VC6 compiled as one body. VC6 stops expanding ordinary inline functions
// once a caller grows large, so these need __forceinline to come out in
// line as in retail; any other compiler treats them as plain inline.
#if LR2_MSVC_X86_TRICKS
#define LR2_FORCEINLINE __forceinline
#else
#define LR2_FORCEINLINE inline
#endif

// Microsoft calling-convention and declaration keywords.
//
// The game code marks many functions __fastcall, __cdecl or __stdcall so that
// they use retail's register conventions (most "fastcall bridges" are really
// thiscall member functions whose unused second parameter stands for EDX).
// The program behaves the same with the platform's default convention, as
// long as every declaration of a function agrees, which they do because the
// keyword is part of each declaration. On Windows targets (MSVC, MinGW,
// clang) the compiler or the system headers already understand them, and the
// Win32 and DirectX interfaces need them, so they are left alone. On other
// targets they are defined away.
#if !defined(_MSC_VER) && !defined(_WIN32)
#undef __cdecl
#undef __stdcall
#undef __fastcall
#undef __thiscall
#define __cdecl
#define __stdcall
#define __fastcall
#define __thiscall
// __declspec(noreturn) only marks the guard for unfinished code; dllimport
// only appears in Windows-only code.
#ifndef __declspec
#define __declspec(attributes)
#endif
#endif

// Microsoft C runtime names used by the game, mapped to their POSIX
// equivalents on other systems.
#if !defined(_WIN32)
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h> // strcasecmp, strncasecmp (newlib, glibc)

#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define _vsnprintf vsnprintf

#ifdef __cplusplus
inline char* _strupr(char* p_string)
{
	for (char* c = p_string; *c != '\0'; ++c) {
		*c = (char) toupper((unsigned char) *c);
	}
	return p_string;
}

inline char* _strlwr(char* p_string)
{
	for (char* c = p_string; *c != '\0'; ++c) {
		*c = (char) tolower((unsigned char) *c);
	}
	return p_string;
}

inline char* _itoa(int p_value, char* p_buffer, int p_radix)
{
	if (p_radix == 10) {
		sprintf(p_buffer, "%d", p_value);
		return p_buffer;
	}
	// Other radixes convert the value as unsigned, as the Microsoft function does.
	unsigned int value = (unsigned int) p_value;
	char digits[33];
	int count = 0;
	do {
		int digit = (int) (value % (unsigned int) p_radix);
		digits[count++] = (char) (digit < 10 ? '0' + digit : 'a' + digit - 10);
		value /= (unsigned int) p_radix;
	} while (value != 0);
	for (int i = 0; i < count; ++i) {
		p_buffer[i] = digits[count - 1 - i];
	}
	p_buffer[count] = '\0';
	return p_buffer;
}
#endif
#endif

#endif // LR2_PORTABLE_HEADER_H
