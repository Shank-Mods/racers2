#include "portable.h"

#if LR2_PLATFORM_LAYER
#include "platform/host/hostconfig.h"
#endif

// Retail's DirectShow movie path: the matching build and portable builds
// with LR2_HOST_MOVIE_DSHOW (platform/host/hostconfig.h); other portable
// builds use the portable player (video/movieportable.cpp) instead.
#if !LR2_PLATFORM_LAYER || LR2_HOST_MOVIE_DSHOW
#include <streams.h>

// SYNTHETIC: static DirectShow base-class factory table glue; no retail VA.
CFactoryTemplate* g_Templates = NULL;
int g_cTemplates = 0;

#endif // !LR2_PLATFORM_LAYER || LR2_HOST_MOVIE_DSHOW
