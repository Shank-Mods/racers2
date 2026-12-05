#ifndef LR2_HOSTTEXT_H
#define LR2_HOSTTEXT_H

// Host layer: conversion between the game's 8-bit text and UTF-16 (the
// DirectPlay names; docs/platform-layer.md). Portable builds only; the
// retail-matching build calls Win32 directly.
//
// HostAnsiToWide is MultiByteToWideChar(CP_ACP, 0, source, -1, destination,
// count) and HostWideToAnsi is WideCharToMultiByte(CP_ACP, 0, source, -1,
// destination, count, NULL, NULL): both convert up to and including the
// terminator, write at most p_count characters and return the number
// written, or 0 when the terminator did not fit (the buffer then holds the
// truncated text without one, as Win32 leaves it). On Windows they are those
// calls; elsewhere the 8-bit text is taken as Latin-1 (the game's own text
// is ASCII, where every code page agrees), and a UTF-16 character outside
// Latin-1 becomes '?', Win32's default character.

#include "platform/host/hostwintypes.h"

#if !defined(_WIN32)
typedef unsigned short WCHAR;
#endif

inline LegoS32 HostAnsiToWide(const LegoChar* p_source, WCHAR* p_destination, LegoS32 p_count)
{
#if defined(_WIN32)
	return MultiByteToWideChar(CP_ACP, 0, p_source, -1, p_destination, p_count);
#else
	for (LegoS32 i = 0; i < p_count; ++i) {
		p_destination[i] = (WCHAR) (LegoU8) p_source[i];
		if (p_source[i] == '\0') {
			return i + 1;
		}
	}
	return 0;
#endif
}

inline LegoS32 HostWideToAnsi(const WCHAR* p_source, LegoChar* p_destination, LegoS32 p_count)
{
#if defined(_WIN32)
	return WideCharToMultiByte(CP_ACP, 0, p_source, -1, p_destination, p_count, NULL, NULL);
#else
	for (LegoS32 i = 0; i < p_count; ++i) {
		p_destination[i] = p_source[i] <= 0xff ? (LegoChar) p_source[i] : '?';
		if (p_source[i] == 0) {
			return i + 1;
		}
	}
	return 0;
#endif
}

#endif // LR2_HOSTTEXT_H
