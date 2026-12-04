// Host layer, SDL2 output driver of the software mixer (docs/platform-layer.md,
// stage 4; platform/host/hostaudiomixer.h): one SDL audio device, 44100 Hz
// stereo signed 16-bit (SDL converts if the hardware differs), 1024-frame
// periods (23 ms); SDL's audio thread calls HostAudioMixerRender.
// Compiled into SDL2 builds (LR2_HOST_SDL) that do not use DirectSound.
// The retail-matching build compiles this file to an empty object.
#include "portable.h"

#if LR2_PLATFORM_LAYER

#include "platform/host/hostaudiomixer.h"

#if LR2_HOST_SDL && !LR2_HOST_AUDIO_DSOUND

#include <SDL.h>
#include <stdlib.h>

struct HostSdlAudioOutput {
	SDL_AudioDeviceID m_device;
};

static void SDLCALL HostSdlAudioCallback(void* p_user, Uint8* p_stream, int p_bytes)
{
	HostAudioMixerRender((HostAudio*) p_user, (LegoS16*) p_stream, (LegoU32) p_bytes / 4);
}

LegoBool32 HostAudioOutputOpen(HostAudio* p_audio, LegoU32* p_rate, void** p_driver)
{
	*p_driver = NULL;
	HostSdlAudioOutput* output = (HostSdlAudioOutput*) malloc(sizeof(HostSdlAudioOutput));
	if (output == NULL) {
		return FALSE;
	}
	if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) {
		free(output);
		return FALSE;
	}
	SDL_AudioSpec wanted;
	SDL_AudioSpec obtained;
	wanted.freq = 44100;
	wanted.format = AUDIO_S16SYS;
	wanted.channels = 2;
	wanted.silence = 0;
	wanted.samples = 1024;
	wanted.padding = 0;
	wanted.size = 0;
	wanted.callback = HostSdlAudioCallback;
	wanted.userdata = p_audio;
	// No changes allowed: SDL converts to whatever the device takes.
	output->m_device = SDL_OpenAudioDevice(NULL, 0, &wanted, &obtained, 0);
	if (output->m_device == 0) {
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
		free(output);
		return FALSE;
	}
	*p_rate = (LegoU32) wanted.freq;
	*p_driver = output;
	SDL_PauseAudioDevice(output->m_device, 0);
	return TRUE;
}

void HostAudioOutputClose(HostAudio* p_audio, void* p_driver)
{
	(void) p_audio;
	HostSdlAudioOutput* output = (HostSdlAudioOutput*) p_driver;
	if (output == NULL) {
		return;
	}
	// Waits for a running callback to finish.
	SDL_CloseAudioDevice(output->m_device);
	SDL_QuitSubSystem(SDL_INIT_AUDIO);
	free(output);
}

#endif // LR2_HOST_SDL && !LR2_HOST_AUDIO_DSOUND

#endif // LR2_PLATFORM_LAYER
