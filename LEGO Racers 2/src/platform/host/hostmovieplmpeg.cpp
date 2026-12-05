// Host layer, movies decoded by pl_mpeg (LR2_HOST_MOVIE_PLMPEG = 1;
// docs/platform-layer.md stage 6, docs/movie-port.md).
//
// pl_mpeg (Dominic Szablewski, MIT licence) is one C header that decodes
// exactly what the game's movies are: an MPEG-1 system stream with MPEG-1
// video and MPEG-1 Layer II audio. It is not in the tree yet (adding it is
// a download the user has to approve); until then this file is compiled
// only by tools/fork/portable_check.py, against port/plmpeg-stub/pl_mpeg.h.
// Build: put pl_mpeg.h on the include path and define
// LR2_HOST_MOVIE_PLMPEG=1 (and LR2_HOST_MOVIE_DSHOW=0 on Windows). This
// unit also compiles pl_mpeg's implementation, unless
// LR2_PLMPEG_EXTERNAL_IMPLEMENTATION says another unit does.
//
// - The file is read through the host file functions (game paths, any
//   case), fed to pl_mpeg's ring buffer from its load callback, so a movie
//   is never held whole in memory (they are up to 55 MB; the Wii has 88).
// - Pictures: pl_mpeg's YCbCr frame converted to 0xffRRGGBB values
//   (plm_frame_to_bgra on little-endian hosts, plm_frame_to_argb on
//   big-endian ones: the same values in memory order).
// - Sound: pl_mpeg's 1152-sample stereo float frames converted to 16-bit,
//   handed out in whatever counts the player asks for. pl_mpeg always
//   produces two channels.
// The retail-matching build compiles this file to an empty object.
#include "portable.h"

#if LR2_PLATFORM_LAYER

#include "platform/host/hostmovie.h"

#if !LR2_HOST_MOVIE_DSHOW && LR2_HOST_MOVIE_PLMPEG

#include "platform/host/hostfile.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h> /* pl_mpeg.h names FILE in its declarations */

#ifndef LR2_PLMPEG_EXTERNAL_IMPLEMENTATION
#define PL_MPEG_IMPLEMENTATION
#endif
#include <pl_mpeg.h>

#define HOST_PLMPEG_READ_BYTES (64 * 1024)

struct HostMovie {
	plm_t* m_decoder;
	HostFile* m_file;
	HostMovieInfo m_info;
	LegoBool32 m_videoEnded;
	// Sound decoded but not yet handed out.
	LegoS16 m_samples[PLM_AUDIO_SAMPLES_PER_FRAME * 2];
	LegoU32 m_sampleFrames;
	LegoU32 m_sampleNext;
	LegoBool32 m_audioEnded;
	uint8_t m_read[HOST_PLMPEG_READ_BYTES];
};

// pl_mpeg's buffer wants more bytes.
static void LoadHostPlmBuffer(plm_buffer_t* p_buffer, void* p_user)
{
	HostMovie* movie = (HostMovie*) p_user;
	LegoU32 done = 0;
	if (movie->m_file == NULL || !HostReadFile(movie->m_file, movie->m_read, HOST_PLMPEG_READ_BYTES, &done) ||
		done == 0) {
		plm_buffer_signal_end(p_buffer);
		return;
	}
	plm_buffer_write(p_buffer, movie->m_read, done);
}

HostMovie* HostMovieOpen(const LegoChar* p_path)
{
	HostMovie* movie = (HostMovie*) calloc(1, sizeof(HostMovie));
	if (movie == NULL) {
		return NULL;
	}
	movie->m_file = HostOpenFile(p_path, e_hostFileRead, NULL);
	if (movie->m_file == NULL) {
		free(movie);
		return NULL;
	}
	plm_buffer_t* buffer = plm_buffer_create_with_capacity(HOST_PLMPEG_READ_BYTES * 2);
	if (buffer == NULL) {
		HostMovieClose(movie);
		return NULL;
	}
	plm_buffer_set_load_callback(buffer, LoadHostPlmBuffer, movie);
	movie->m_decoder = plm_create_with_buffer(buffer, 1);
	if (movie->m_decoder == NULL) {
		plm_buffer_destroy(buffer);
		HostMovieClose(movie);
		return NULL;
	}
	if (!plm_has_headers(movie->m_decoder) || plm_get_width(movie->m_decoder) <= 0 ||
		plm_get_height(movie->m_decoder) <= 0) {
		HostMovieClose(movie);
		return NULL;
	}
	plm_set_loop(movie->m_decoder, 0);
	movie->m_info.m_width = plm_get_width(movie->m_decoder);
	movie->m_info.m_height = plm_get_height(movie->m_decoder);
	movie->m_info.m_framesPerKilosecond = (LegoU32) (plm_get_framerate(movie->m_decoder) * 1000.0 + 0.5);
	if (plm_get_num_audio_streams(movie->m_decoder) > 0) {
		plm_set_audio_enabled(movie->m_decoder, 1);
		movie->m_info.m_audioRate = (LegoU32) plm_get_samplerate(movie->m_decoder);
		movie->m_info.m_audioChannels = 2;
	}
	else {
		plm_set_audio_enabled(movie->m_decoder, 0);
		movie->m_audioEnded = TRUE;
	}
	return movie;
}

void HostMovieGetInfo(HostMovie* p_movie, HostMovieInfo* p_info)
{
	*p_info = p_movie->m_info;
}

LegoBool32 HostMovieDecodeVideo(HostMovie* p_movie, LegoU32* p_pixels, LegoS32 p_pitch, LegoU32* p_timeMs)
{
	if (p_movie->m_videoEnded) {
		return FALSE;
	}
	plm_frame_t* frame = plm_decode_video(p_movie->m_decoder);
	if (frame == NULL) {
		p_movie->m_videoEnded = TRUE;
		return FALSE;
	}
#if LR2_BIG_ENDIAN
	plm_frame_to_argb(frame, (uint8_t*) p_pixels, p_pitch);
#else
	plm_frame_to_bgra(frame, (uint8_t*) p_pixels, p_pitch);
#endif
	// pl_mpeg leaves the fourth byte alone: make every pixel opaque.
	LegoU8* row = (LegoU8*) p_pixels;
	for (LegoS32 y = 0; y < p_movie->m_info.m_height; ++y, row += p_pitch) {
		LegoU32* pixel = (LegoU32*) row;
		for (LegoS32 x = 0; x < p_movie->m_info.m_width; ++x) {
			pixel[x] |= 0xff000000;
		}
	}
	*p_timeMs = (LegoU32) (frame->time * 1000.0 + 0.5);
	return TRUE;
}

LegoU32 HostMovieDecodeAudio(HostMovie* p_movie, LegoS16* p_samples, LegoU32 p_frames)
{
	LegoU32 written = 0;
	while (written < p_frames) {
		if (p_movie->m_sampleNext == p_movie->m_sampleFrames) {
			if (p_movie->m_audioEnded) {
				break;
			}
			plm_samples_t* decoded = plm_decode_audio(p_movie->m_decoder);
			if (decoded == NULL) {
				p_movie->m_audioEnded = TRUE;
				break;
			}
			LegoU32 count = decoded->count;
			if (count > PLM_AUDIO_SAMPLES_PER_FRAME) {
				count = PLM_AUDIO_SAMPLES_PER_FRAME;
			}
			for (LegoU32 i = 0; i < count * 2; ++i) {
				float value = decoded->interleaved[i] * 32767.0f;
				if (value > 32767.0f) {
					value = 32767.0f;
				}
				else if (value < -32768.0f) {
					value = -32768.0f;
				}
				p_movie->m_samples[i] = (LegoS16) (value < 0.0f ? value - 0.5f : value + 0.5f);
			}
			p_movie->m_sampleFrames = count;
			p_movie->m_sampleNext = 0;
			continue;
		}
		LegoU32 frames = p_movie->m_sampleFrames - p_movie->m_sampleNext;
		if (frames > p_frames - written) {
			frames = p_frames - written;
		}
		memcpy(p_samples + written * 2, p_movie->m_samples + p_movie->m_sampleNext * 2, frames * 2 * sizeof(LegoS16));
		p_movie->m_sampleNext += frames;
		written += frames;
	}
	return written;
}

void HostMovieClose(HostMovie* p_movie)
{
	if (p_movie == NULL) {
		return;
	}
	if (p_movie->m_decoder != NULL) {
		plm_destroy(p_movie->m_decoder); // also destroys the buffer
	}
	if (p_movie->m_file != NULL) {
		HostCloseFile(p_movie->m_file);
	}
	free(p_movie);
}

#endif // pl_mpeg

#endif // LR2_PLATFORM_LAYER
