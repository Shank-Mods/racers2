// Cross-check harness for tools/fork/music_to_wav.py: runs the rebuild's own
// DigitalMusicController (audio/music/audiomusiccontroller.cpp) on a music
// file without DirectSound and writes the first N interleaved 16-bit samples
// it produces (CopyDecodedSamples, looping off) as raw little-endian PCM.
//
//     music_decoder_harness.exe <music file> <output.raw> <samples>
//
// Built and compared by tools/fork/music_to_wav.py --crosscheck.

#include "audio/music/audiomusiccontroller.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Stand-ins for the two helpers the controller links against.
void ClearAudioBytes(void* p_destination, DWORD p_bytes)
{
	memset(p_destination, 0, p_bytes);
}

void __fastcall RestoreDigitalMusicOutput(DigitalMusicController* p_music, void*, IDirectSound8* p_device, LegoU32, LegoU32)
{
	p_music->m_device = p_device;
	p_music->m_playbackBuffer = NULL; // no output buffer: nothing plays
}

int main(int argc, char** argv)
{
	if (argc != 4) {
		fprintf(stderr, "usage: %s <music file> <output.raw> <samples>\n", argv[0]);
		return 2;
	}
	LegoS32 count = atoi(argv[3]);
	DigitalMusicController* music = new DigitalMusicController(argv[1], 0, NULL);
	if (music->m_streamHeader == NULL) {
		fprintf(stderr, "OpenWaveFile failed\n");
		return 1;
	}
	LegoS16* samples = (LegoS16*) malloc(count * sizeof(LegoS16));
	LegoS32 copied = music->CopyDecodedSamples(samples, count);
	FILE* out = fopen(argv[2], "wb");
	fwrite(samples, sizeof(LegoS16), count, out);
	fclose(out);
	printf("%d %d %d %u\n", copied, music->m_waveFormat.nChannels, music->m_waveFormat.nSamplesPerSec,
		   music->m_decodedSampleLimit);
	music->Shutdown();
	return 0;
}
