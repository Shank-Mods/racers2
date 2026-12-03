#ifndef TYPES_H
#define TYPES_H

#include "portable.h"

#ifndef TRUE
#define TRUE 1
#endif

#ifndef FALSE
#define FALSE 0
#endif

#ifndef NULL
#define NULL 0
#endif

typedef char LegoS8;
typedef unsigned char LegoU8;
typedef short LegoS16;
typedef unsigned short LegoU16;
typedef int LegoS32;
typedef unsigned int LegoU32;
typedef float LegoFloat;
typedef char LegoChar;

typedef LegoU8 LegoBool;
typedef LegoU32 LegoBool32;

#ifdef __cplusplus
// Retail's common header defined pi and two pi as const objects, so every
// source file has its own copy, and each file computes g_twoPi in its own
// start-up code (VC6 does not fold const float objects into constants): about
// 270 of the original's static initialisers. See
// docs/wip/static-initialisers.md.
const LegoFloat g_pi = 3.14159265f;
const LegoFloat g_twoPi = g_pi * 2.0f;
#endif

#endif // TYPES_H
