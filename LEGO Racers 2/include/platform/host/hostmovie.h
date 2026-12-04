#ifndef LR2_HOSTMOVIE_H
#define LR2_HOSTMOVIE_H

// Host layer: movie decoding (docs/platform-layer.md stage 6;
// docs/movie-port.md).
//
// The game plays its movies (the three start-up splashes and the world
// movies, all MPEG-1 system streams: MPEG-1 video 512x384 at 25 or 30
// frames per second, MPEG-1 Layer II stereo audio at 44100 or 48000 Hz)
// through one function, PlayMpegMovie (video/moviedirectshow.h). Retail
// builds a DirectShow graph for it; the agreed rule is never to rewrite
// DirectShow, so:
//
//   LR2_HOST_MOVIE_DSHOW = 1  (Windows without SDL; always in the matching
//       build) PlayMpegMovie is retail's DirectShow graph
//       (video/moviedirectshow.cpp, video/moviefilter.cpp), unchanged.
//       Nothing here is used.
//   LR2_HOST_MOVIE_DSHOW = 0  PlayMpegMovie is the portable player
//       (video/movieportable.cpp): it pulls frames and samples from the
//       decoder below, draws the frames through the render device
//       (platform/host/hostrender.h, as retail's movie texture renderer
//       does), streams the sound into a host audio buffer
//       (platform/host/hostaudio.h), keeps time on the audio position or
//       the host clock (platform/host/hostclock.h) and lets Escape skip.
//
// The decoder is pull-based: open, read the stream's description, then
// ask for the next picture and for sound samples as the player needs them.
// The player does not care which codec is behind it.
//
// Backends (platform/host/hostconfig.h):
//   hostmovieplmpeg.cpp  LR2_HOST_MOVIE_PLMPEG = 1: pl_mpeg (a single-file
//                        MPEG-1 video + Layer II audio + system stream
//                        decoder, MIT licence), not yet in the tree.
//   hostmovieraw.cpp     LR2_HOST_MOVIE_RAW = 1: test backend; reads
//                        pictures and samples decoded beforehand by another
//                        program (docs/movie-port.md), to test the player.
//   hostmovienull.cpp    otherwise: no decoder; HostMovieOpen fails, so
//                        every movie is skipped at once, as /nomovies does.

#include "platform/host/hostconfig.h"

typedef struct HostMovie HostMovie;

struct HostMovieInfo {
	LegoS32 m_width; // pictures, in pixels
	LegoS32 m_height;
	LegoU32 m_framesPerKilosecond; // picture rate x 1000 (25000, 29970, 30000)
	LegoU32 m_audioRate;           // samples per second; 0 = no sound
	LegoU32 m_audioChannels;       // 1 or 2; 0 = no sound
};

// Opens a movie file (a game path: backslashes and any case, as the other
// host file functions take). NULL when it cannot be opened or no decoder
// is available; the player then skips the movie.
HostMovie* HostMovieOpen(const LegoChar* p_path);
void HostMovieGetInfo(HostMovie* p_movie, HostMovieInfo* p_info);

// Decodes the next picture into p_pixels, top row first, p_pitch bytes per
// row, each pixel one LegoU32 0xffRRGGBB (written as a value, so the
// layout in memory is the host's byte order). *p_timeMs is the picture's
// presentation time from the start of the movie. FALSE at the end of the
// video (or on an error that ends it).
LegoBool32 HostMovieDecodeVideo(HostMovie* p_movie, LegoU32* p_pixels, LegoS32 p_pitch, LegoU32* p_timeMs);

// Decodes up to p_frames sample frames (one sample per channel, interleaved,
// signed 16-bit in the host's byte order) into p_samples. Returns the count
// written: less than asked only at the end of the sound, 0 after it (and
// always 0 when the movie has no sound).
LegoU32 HostMovieDecodeAudio(HostMovie* p_movie, LegoS16* p_samples, LegoU32 p_frames);

void HostMovieClose(HostMovie* p_movie);

#endif // LR2_HOSTMOVIE_H
