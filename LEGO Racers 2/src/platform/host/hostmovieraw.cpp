// Host layer, movies from pre-decoded files: a test backend
// (LR2_HOST_MOVIE_RAW = 1; docs/movie-port.md, "Testing the player"). It
// lets the portable player (video/movieportable.cpp) run in game without
// an MPEG-1 decoder in the tree: another program decodes each movie
// beforehand into three files in the folder named by the environment
// variable LR2_MOVIE_RAW_DIR (default: lr2-movies in the temp folder, which
// the test runners give each run), named after the movie file without its
// folder and extension ("Game Data\\Movies\\ATD splash.mpg" -> "ATD splash"):
//
//   <name>.info  one line of text: width height frames-per-kilosecond
//                sample-rate channels (channels 0: no sound)
//   <name>.bgra  the pictures, top row first, 4 bytes per pixel in the
//                order blue, green, red, (unused)
//   <name>.s16   the sound, interleaved signed 16-bit little-endian
//
// (tools/fork/moviedecode.py makes them with ffmpeg.) A movie without its
// files is skipped, as with the null backend.
// The retail-matching build compiles this file to an empty object.
#include "portable.h"

#if LR2_PLATFORM_LAYER

#include "platform/host/hostmovie.h"

#if !LR2_HOST_MOVIE_DSHOW && !LR2_HOST_MOVIE_PLMPEG && LR2_HOST_MOVIE_RAW

#include "platform/host/hostfile.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct HostMovie {
	HostMovieInfo m_info;
	HostFile* m_video;
	HostFile* m_audio;
	LegoU32 m_frame; // pictures read so far
	LegoU8* m_row;   // one picture row as read
};

// <LR2_MOVIE_RAW_DIR>/<movie name><p_extension>, or FALSE if it does not fit.
static LegoBool32 BuildRawMoviePath(const LegoChar* p_moviePath, const LegoChar* p_extension, LegoChar* p_path)
{
	LegoChar fallback[HOST_MAX_PATH];
	const LegoChar* folder = getenv("LR2_MOVIE_RAW_DIR");
	if (folder == NULL || folder[0] == '\0') {
		// <temp>lr2-movies (the temp path ends with a separator).
		LegoU32 length = HostGetTempPath(fallback, HOST_MAX_PATH);
		if (length == 0 || length + 11 > HOST_MAX_PATH) {
			return FALSE;
		}
		strcpy(fallback + length, "lr2-movies");
		folder = fallback;
	}
	const LegoChar* name = p_moviePath;
	for (const LegoChar* scan = p_moviePath; *scan != '\0'; ++scan) {
		if (*scan == '\\' || *scan == '/' || *scan == ':') {
			name = scan + 1;
		}
	}
	size_t nameLength = strlen(name);
	const LegoChar* dot = strrchr(name, '.');
	if (dot != NULL) {
		nameLength = (size_t) (dot - name);
	}
	size_t folderLength = strlen(folder);
	if (folderLength + 1 + nameLength + strlen(p_extension) + 1 > HOST_MAX_PATH) {
		return FALSE;
	}
	memcpy(p_path, folder, folderLength);
	p_path[folderLength] = '/';
	memcpy(p_path + folderLength + 1, name, nameLength);
	strcpy(p_path + folderLength + 1 + nameLength, p_extension);
	return TRUE;
}

HostMovie* HostMovieOpen(const LegoChar* p_path)
{
	LegoChar path[HOST_MAX_PATH];
	if (!BuildRawMoviePath(p_path, ".info", path)) {
		return NULL;
	}
	HostFile* infoFile = HostOpenFile(path, e_hostFileRead, NULL);
	if (infoFile == NULL) {
		return NULL;
	}
	LegoChar text[128];
	LegoU32 done = 0;
	HostReadFile(infoFile, text, sizeof(text) - 1, &done);
	HostCloseFile(infoFile);
	text[done] = '\0';

	HostMovie* movie = (HostMovie*) calloc(1, sizeof(HostMovie));
	if (movie == NULL) {
		return NULL;
	}
	unsigned long values[5] = {0, 0, 0, 0, 0};
	if (sscanf(text, "%lu %lu %lu %lu %lu", &values[0], &values[1], &values[2], &values[3], &values[4]) != 5 ||
		values[0] == 0 || values[1] == 0 || values[2] == 0 || values[0] > 4096 || values[1] > 4096) {
		free(movie);
		return NULL;
	}
	movie->m_info.m_width = (LegoS32) values[0];
	movie->m_info.m_height = (LegoS32) values[1];
	movie->m_info.m_framesPerKilosecond = (LegoU32) values[2];
	movie->m_info.m_audioRate = (LegoU32) values[3];
	movie->m_info.m_audioChannels = (LegoU32) values[4];

	if (BuildRawMoviePath(p_path, ".bgra", path)) {
		movie->m_video = HostOpenFile(path, e_hostFileRead, NULL);
	}
	if (movie->m_info.m_audioChannels != 0 && BuildRawMoviePath(p_path, ".s16", path)) {
		movie->m_audio = HostOpenFile(path, e_hostFileRead, NULL);
	}
	if (movie->m_audio == NULL) {
		movie->m_info.m_audioRate = 0;
		movie->m_info.m_audioChannels = 0;
	}
	movie->m_row = (LegoU8*) malloc((size_t) movie->m_info.m_width * 4);
	if (movie->m_video == NULL || movie->m_row == NULL) {
		HostMovieClose(movie);
		return NULL;
	}
	return movie;
}

void HostMovieGetInfo(HostMovie* p_movie, HostMovieInfo* p_info)
{
	*p_info = p_movie->m_info;
}

LegoBool32 HostMovieDecodeVideo(HostMovie* p_movie, LegoU32* p_pixels, LegoS32 p_pitch, LegoU32* p_timeMs)
{
	LegoU32 rowBytes = (LegoU32) p_movie->m_info.m_width * 4;
	LegoU8* destinationRow = (LegoU8*) p_pixels;
	for (LegoS32 y = 0; y < p_movie->m_info.m_height; ++y) {
		LegoU32 done = 0;
		if (!HostReadFile(p_movie->m_video, p_movie->m_row, rowBytes, &done) || done != rowBytes) {
			return FALSE;
		}
		LegoU32* destination = (LegoU32*) destinationRow;
		const LegoU8* source = p_movie->m_row;
		for (LegoS32 x = 0; x < p_movie->m_info.m_width; ++x, source += 4) {
			destination[x] = 0xff000000 | ((LegoU32) source[2] << 16) | ((LegoU32) source[1] << 8) | source[0];
		}
		destinationRow += p_pitch;
	}
	*p_timeMs = (LegoU32) ((HostU64) p_movie->m_frame * 1000000 / p_movie->m_info.m_framesPerKilosecond);
	++p_movie->m_frame;
	return TRUE;
}

LegoU32 HostMovieDecodeAudio(HostMovie* p_movie, LegoS16* p_samples, LegoU32 p_frames)
{
	if (p_movie->m_audio == NULL) {
		return 0;
	}
	LegoU32 frameBytes = p_movie->m_info.m_audioChannels * 2;
	LegoU32 done = 0;
	if (!HostReadFile(p_movie->m_audio, p_samples, p_frames * frameBytes, &done)) {
		return 0;
	}
	LegoU32 frames = done / frameBytes;
#if LR2_BIG_ENDIAN
	for (LegoU32 i = 0; i < frames * p_movie->m_info.m_audioChannels; ++i) {
		LegoU16 value = (LegoU16) p_samples[i];
		p_samples[i] = (LegoS16) ((value >> 8) | (value << 8));
	}
#endif
	return frames;
}

void HostMovieClose(HostMovie* p_movie)
{
	if (p_movie == NULL) {
		return;
	}
	if (p_movie->m_video != NULL) {
		HostCloseFile(p_movie->m_video);
	}
	if (p_movie->m_audio != NULL) {
		HostCloseFile(p_movie->m_audio);
	}
	free(p_movie->m_row);
	free(p_movie);
}

#endif // the raw test backend

#endif // LR2_PLATFORM_LAYER
