/* Compile-check stand-in for pl_mpeg.h (https://github.com/phoboslab/pl_mpeg,
 * MIT licence; not in this repository yet: docs/movie-port.md).
 *
 * Declares only the part of pl_mpeg's API that the movie backend
 * (LEGO Racers 2/src/platform/host/hostmovieplmpeg.cpp) uses, with
 * pl_mpeg's names and signatures as written from its documentation, so the
 * backend compiles in tools/fork/portable_check.py. Nothing here is
 * pl_mpeg's code; there are no definitions. When the real header is added,
 * the backend is built against it instead and any difference shows up as a
 * compile error.
 */
#ifndef PL_MPEG_H
#define PL_MPEG_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned char uint8_t;

typedef struct plm_t plm_t;
typedef struct plm_buffer_t plm_buffer_t;

typedef struct {
	unsigned int width;
	unsigned int height;
	uint8_t* data;
} plm_plane_t;

typedef struct {
	double time;
	unsigned int width;
	unsigned int height;
	plm_plane_t y;
	plm_plane_t cr;
	plm_plane_t cb;
} plm_frame_t;

#define PLM_AUDIO_SAMPLES_PER_FRAME 1152

typedef struct {
	double time;
	unsigned int count;
	float interleaved[PLM_AUDIO_SAMPLES_PER_FRAME * 2];
} plm_samples_t;

typedef void (*plm_buffer_load_callback)(plm_buffer_t* self, void* user);

plm_buffer_t* plm_buffer_create_with_capacity(size_t capacity);
void plm_buffer_set_load_callback(plm_buffer_t* self, plm_buffer_load_callback fp, void* user);
size_t plm_buffer_write(plm_buffer_t* self, uint8_t* bytes, size_t length);
void plm_buffer_signal_end(plm_buffer_t* self);
void plm_buffer_destroy(plm_buffer_t* self);

plm_t* plm_create_with_buffer(plm_buffer_t* buffer, int destroy_when_done);
void plm_destroy(plm_t* self);
int plm_has_headers(plm_t* self);
int plm_get_width(plm_t* self);
int plm_get_height(plm_t* self);
double plm_get_framerate(plm_t* self);
int plm_get_num_audio_streams(plm_t* self);
int plm_get_samplerate(plm_t* self);
void plm_set_audio_enabled(plm_t* self, int enabled);
void plm_set_loop(plm_t* self, int loop);
int plm_has_ended(plm_t* self);
plm_frame_t* plm_decode_video(plm_t* self);
plm_samples_t* plm_decode_audio(plm_t* self);

void plm_frame_to_bgra(plm_frame_t* frame, uint8_t* dest, int stride);
void plm_frame_to_argb(plm_frame_t* frame, uint8_t* dest, int stride);

#ifdef __cplusplus
}
#endif

#endif /* PL_MPEG_H */
