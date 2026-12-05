// Host layer, the software mixer's output driver for builds without a sound
// device of their own (docs/platform-layer.md, stage 4;
// platform/host/hostaudiomixer.h). The device opens at 44100 Hz.
//
// - Normally nothing pulls the sound: buffers stay where they are until
//   someone calls HostAudioMixerRender (the self-test does). Compile checks
//   use this; a console backend replaces this file with its own driver (the
//   Wii: AX).
// - With LR2_AUDIO_CAPTURE naming a file, a thread renders in real time
//   (1024 frames every 23.2 ms, paced by the host clock) and writes the
//   mixed sound to that file as a 16-bit stereo WAVE file (a second device
//   of the same process to "<name>-2.wav", and so on): the whole
//   mixer, the music stream's notifications included, runs as with a sound
//   card, and the result can be listened to or measured.
// The retail-matching build compiles this file to an empty object.
#include "portable.h"

#if LR2_PLATFORM_LAYER

#include "platform/host/hostaudiomixer.h"

#if !LR2_HOST_SDL && !LR2_HOST_AUDIO_DSOUND

#include "platform/host/hostclock.h"
#include "platform/host/hostfile.h"
#include "platform/host/hostthread.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HOST_AUDIO_CAPTURE_FRAMES 1024

struct HostAudioCapture {
	HostAudio* m_audio;
	HostThread* m_thread;
	HostFile* m_file;
	volatile LegoS32 m_quit;
	LegoU32 m_dataBytes;
	LegoS16 m_frames[HOST_AUDIO_CAPTURE_FRAMES * 2];
};

static void PutU32(LegoU8* p_out, LegoU32 p_value)
{
	p_out[0] = (LegoU8) p_value;
	p_out[1] = (LegoU8) (p_value >> 8);
	p_out[2] = (LegoU8) (p_value >> 16);
	p_out[3] = (LegoU8) (p_value >> 24);
}

// The 44-byte RIFF header of a 44100 Hz 16-bit stereo file of p_dataBytes.
static void WriteWaveHeader(HostFile* p_file, LegoU32 p_dataBytes)
{
	LegoU8 header[44];
	memcpy(header, "RIFF", 4);
	PutU32(header + 4, 36 + p_dataBytes);
	memcpy(header + 8, "WAVEfmt ", 8);
	PutU32(header + 16, 16);
	PutU32(header + 20, 1 | (2 << 16)); // PCM, 2 channels
	PutU32(header + 24, 44100);
	PutU32(header + 28, 44100 * 4);
	PutU32(header + 32, 4 | (16 << 16)); // block 4 bytes, 16 bits
	memcpy(header + 36, "data", 4);
	PutU32(header + 40, p_dataBytes);
	LegoU32 done;
	HostSeekFile(p_file, 0, e_hostSeekBegin);
	HostWriteFile(p_file, header, sizeof(header), &done);
}

static LegoU32 RunCapture(void* p_user)
{
	HostAudioCapture* capture = (HostAudioCapture*) p_user;
	HostU64 frequency = HostReadCounterFrequency();
	HostU64 start = HostReadCounter();
	HostU64 rendered = 0; // frames
	while (capture->m_quit == 0) {
		HostAudioMixerRender(capture->m_audio, capture->m_frames, HOST_AUDIO_CAPTURE_FRAMES);
		rendered += HOST_AUDIO_CAPTURE_FRAMES;
		LegoU32 done;
		HostWriteFile(capture->m_file, capture->m_frames, sizeof(capture->m_frames), &done);
		capture->m_dataBytes += done;
		if ((rendered / HOST_AUDIO_CAPTURE_FRAMES) % 43 == 0) {
			// About once a second the header gets the length so far, so a
			// process that is ended from outside leaves a readable file.
			WriteWaveHeader(capture->m_file, capture->m_dataBytes);
			HostSeekFile(capture->m_file, 0, e_hostSeekEnd);
		}
		// Wait until the frames rendered so far have "played".
		HostU64 due = start + rendered * frequency / 44100;
		for (;;) {
			HostU64 now = HostReadCounter();
			if (now >= due || capture->m_quit != 0) {
				break;
			}
			LegoU32 milliseconds = (LegoU32) ((due - now) * 1000 / frequency);
			HostSleep(milliseconds > 1 ? milliseconds - 1 : 1);
		}
	}
	return 0;
}

LegoBool32 HostAudioOutputOpen(HostAudio* p_audio, LegoU32* p_rate, void** p_driver)
{
	*p_rate = 44100;
	*p_driver = NULL;
	const char* path = getenv("LR2_AUDIO_CAPTURE");
	if (path == NULL || path[0] == '\0') {
		return TRUE;
	}
	HostAudioCapture* capture = (HostAudioCapture*) malloc(sizeof(HostAudioCapture));
	if (capture == NULL) {
		return TRUE;
	}
	memset(capture, 0, sizeof(HostAudioCapture));
	capture->m_audio = p_audio;
	// Each device the process opens gets its own file: the first the name
	// given, the n-th "<name>-n.wav" (the movie player opens a device of its
	// own for every movie while the game's is shut down).
	static LegoU32 s_captureCount = 0;
	++s_captureCount;
	char numbered[HOST_MAX_PATH];
	if (s_captureCount > 1) {
		size_t length = strlen(path);
		if (length > 4 && (strcmp(path + length - 4, ".wav") == 0 || strcmp(path + length - 4, ".WAV") == 0)) {
			length -= 4;
		}
		if (length + 16 < sizeof(numbered)) {
			memcpy(numbered, path, length);
			sprintf(numbered + length, "-%lu.wav", (unsigned long) s_captureCount);
			path = numbered;
		}
	}
	capture->m_file = HostOpenFile(path, e_hostFileCreateAlways, NULL);
	if (capture->m_file == NULL) {
		free(capture);
		return TRUE;
	}
	WriteWaveHeader(capture->m_file, 0);
	capture->m_thread = HostCreateThread(RunCapture, capture, e_hostThreadPriorityHighest);
	if (capture->m_thread == NULL) {
		HostCloseFile(capture->m_file);
		free(capture);
		return TRUE;
	}
	*p_driver = capture;
	return TRUE;
}

void HostAudioOutputClose(HostAudio* p_audio, void* p_driver)
{
	(void) p_audio;
	HostAudioCapture* capture = (HostAudioCapture*) p_driver;
	if (capture == NULL) {
		return;
	}
	HostAtomicExchange(&capture->m_quit, 1);
	HostJoinThread(capture->m_thread);
	WriteWaveHeader(capture->m_file, capture->m_dataBytes);
	HostCloseFile(capture->m_file);
	free(capture);
}

#endif // !LR2_HOST_SDL && !LR2_HOST_AUDIO_DSOUND

#endif // LR2_PLATFORM_LAYER
