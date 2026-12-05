// Host layer, movies without a decoder (docs/platform-layer.md, stage 6;
// platform/host/hostmovie.h): every open fails, so the portable player
// returns at once and the game goes on as with /nomovies (the start-up
// movies' audio shut-down and restart still happen around it, as in
// retail). The default until a decoder backend is chosen; a console port's
// first bring-up uses it too.
// The retail-matching build compiles this file to an empty object.
#include "portable.h"

#if LR2_PLATFORM_LAYER

#include "platform/host/hostmovie.h"

#if !LR2_HOST_MOVIE_DSHOW && !LR2_HOST_MOVIE_PLMPEG && !LR2_HOST_MOVIE_RAW

HostMovie* HostMovieOpen(const LegoChar*)
{
	return NULL;
}

void HostMovieGetInfo(HostMovie*, HostMovieInfo* p_info)
{
	p_info->m_width = 0;
	p_info->m_height = 0;
	p_info->m_framesPerKilosecond = 0;
	p_info->m_audioRate = 0;
	p_info->m_audioChannels = 0;
}

LegoBool32 HostMovieDecodeVideo(HostMovie*, LegoU32*, LegoS32, LegoU32*)
{
	return FALSE;
}

LegoU32 HostMovieDecodeAudio(HostMovie*, LegoS16*, LegoU32)
{
	return 0;
}

void HostMovieClose(HostMovie*)
{
}

#endif // no decoder

#endif // LR2_PLATFORM_LAYER
