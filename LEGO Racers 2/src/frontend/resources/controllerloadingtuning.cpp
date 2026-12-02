#include "frontend/resources/controllerloadingprogress.h"

// The loading screen's layout. Each value is built by its own start-up
// routine (markers in core/runtime/staticinitializers.h); retail's routine
// 0x004337c0 before them is this file's copy of g_twoPi.

// The screen top the origins are measured from (named, retail .rdata).
// GLOBAL: LEGORACERS2 0x005309b8
static const LegoFloat g_controllerLoadingTop = 0.0f;

// GLOBAL: LEGORACERS2 0x0056be80
FloatPair g_controllerLoadingProgressOrigin(0.029296875f, g_controllerLoadingTop + 0.848958313f);
// GLOBAL: LEGORACERS2 0x0056be60
FloatPair g_controllerLoadingProgressSize(0.044921875f, 0.125f);
// GLOBAL: LEGORACERS2 0x0056be78
FloatPair g_controllerLoadingEqualizerOrigin(0.60546875f, g_controllerLoadingTop + 0.677083313f);
// GLOBAL: LEGORACERS2 0x0056be68
FloatPair g_controllerLoadingEqualizerSize(0.0625f, 0.0651041642f);
// GLOBAL: LEGORACERS2 0x0056be58
FloatPair g_controllerLoadingWordSize(0.25f, 0.0416666679f);
