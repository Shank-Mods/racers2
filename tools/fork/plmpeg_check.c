/* Decode an MPEG-1 movie with pl_mpeg and compare with ffmpeg's raw BGRA frames and s16 audio. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg.h"

int main(int argc, char** argv)
{
	if (argc < 4) {
		fprintf(stderr, "plmcheck movie.mpg ref.bgra ref.s16 [frames]\n");
		return 2;
	}
	int maxFrames = argc > 4 ? atoi(argv[4]) : 200;
	plm_t* plm = plm_create_with_filename(argv[1]);
	if (!plm) {
		fprintf(stderr, "open failed\n");
		return 1;
	}
	int w = plm_get_width(plm), h = plm_get_height(plm);
	printf("pl_mpeg: %dx%d %.3f fps, audio %d Hz, duration %.2f s\n", w, h, plm_get_framerate(plm),
		   plm_get_samplerate(plm), plm_get_duration(plm));

	FILE* ref = fopen(argv[2], "rb");
	size_t fsz = (size_t) w * h * 4;
	unsigned char* mine = malloc(fsz);
	unsigned char* theirs = malloc(fsz);
	plm_set_audio_enabled(plm, 0);
	double worst = 0, total = 0;
	int n = 0, maxdiffAll = 0;
	plm_frame_t* f;
	while (n < maxFrames && (f = plm_decode_video(plm)) != NULL) {
		if (fread(theirs, 1, fsz, ref) != fsz) {
			break;
		}
		plm_frame_to_bgra(f, mine, w * 4);
		double sum = 0;
		for (size_t i = 0; i < fsz; i++) {
			if ((i & 3) == 3) {
				continue;
			}
			int d = abs((int) mine[i] - (int) theirs[i]);
			sum += d;
			if (d > maxdiffAll) {
				maxdiffAll = d;
			}
		}
		double mean = sum / (w * h * 3);
		total += mean;
		if (mean > worst) {
			worst = mean;
		}
		n++;
	}
	printf("video: %d frames compared, mean abs diff %.3f, worst frame %.3f, max pixel diff %d\n", n,
		   n ? total / n : 0, worst, maxdiffAll);
	fclose(ref);
	plm_destroy(plm);

	/* audio */
	plm = plm_create_with_filename(argv[1]);
	plm_set_video_enabled(plm, 0);
	FILE* sref = fopen(argv[3], "rb");
	double sxy = 0, sxx = 0, syy = 0;
	long count = 0;
	plm_samples_t* s;
	while (count < 44100L * 2 * 10 && (s = plm_decode_audio(plm)) != NULL) {
		for (unsigned i = 0; i < s->count * 2; i++) {
			short r;
			if (fread(&r, 2, 1, sref) != 1) {
				goto done;
			}
			double x = s->interleaved[i] * 32767.0, y = r;
			sxy += x * y;
			sxx += x * x;
			syy += y * y;
			count++;
		}
	}
done:
	printf("audio: %ld samples compared, correlation %.5f, level ratio %.3f dB\n", count,
		   sxy / sqrt(sxx * syy + 1e-9), 10 * log10((sxx + 1e-9) / (syy + 1e-9)));
	fclose(sref);
	plm_destroy(plm);
	return 0;
}
