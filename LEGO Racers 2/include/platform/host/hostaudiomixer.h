#ifndef LR2_HOSTAUDIOMIXER_H
#define LR2_HOSTAUDIOMIXER_H

// The software mixer behind the portable audio backend
// (src/platform/host/hostaudiomixer.cpp; interface for the game in
// platform/host/hostaudio.h, design in docs/platform-layer.md stage 4).
//
// The mixer is plain C++ with no system calls apart from the host layer's
// lock and events. It implements DirectSound's buffers on top of one
// stereo 16-bit output; an output driver pulls the mixed sound:
//
//   hostaudiosdl.cpp   SDL2 audio (its callback thread calls
//                      HostAudioMixerRender)
//   hostaudionull.cpp  no output (compile checks, the self-test)
//   a console driver   e.g. the Wii's AX: a thread woken by the DSP's
//                      frame callback renders into the voice's DMA buffer.
//
// Mixing happens under the device's lock (one HostMutex), in blocks of at
// most HOST_AUDIO_MIX_BLOCK frames; the game's threads take the same lock
// for every buffer call except the data writes between Lock and Unlock (as
// with DirectSound, those touch the samples directly).

#include "platform/host/hostaudio.h"

// The longest block mixed in one go (output frames); a render call for more
// mixes several blocks. Position notifications and parameter changes are
// seen at block boundaries (5.8 ms at 44100 Hz).
#define HOST_AUDIO_MIX_BLOCK 256

// Mixes p_frames frames of stereo (left, right interleaved, signed 16-bit
// in the host's byte order) at the output rate into p_output, advancing
// every playing buffer and signalling the notifications passed. Called by
// the output driver.
void HostAudioMixerRender(HostAudio* p_audio, LegoS16* p_output, LegoU32 p_frames);
LegoU32 HostAudioMixerGetOutputRate(HostAudio* p_audio);

// The output driver (one per build): opens the system's output for a new
// device, which then calls HostAudioMixerRender as it needs sound. Returns
// FALSE when there is no output (the device is not created: the game runs
// silent, as with DirectSound without a sound card). *p_rate: the output's
// rate; *p_driver: the driver's own state, handed back to Close.
LegoBool32 HostAudioOutputOpen(HostAudio* p_audio, LegoU32* p_rate, void** p_driver);
// Stops the output; when it returns, HostAudioMixerRender is no longer
// running or called.
void HostAudioOutputClose(HostAudio* p_audio, void* p_driver);

// The laws the mixer applies, exposed for the tests and for other drivers.
//
// Volume: hundredths of a decibel to an amplitude factor (0 at
// DSBVOLUME_MIN).
float HostAudioVolumeToGain(LegoS32 p_volume);
// Pan: DirectSound's law, the other side is attenuated by |pan| hundredths
// of a decibel, the panned-to side stays at full level.
void HostAudioPanToGains(LegoS32 p_pan, float* p_left, float* p_right);
// DirectSound 3D's distance model (DS3DMODE_NORMAL): full level up to the
// minimum distance, then min / (min + rolloff * (d - min)) (with rolloff 1:
// 6 dB less each time the distance doubles), constant beyond the maximum
// distance.
float HostAudioDistanceGain(float p_distance, float p_minimum, float p_maximum, float p_rolloff);
// Where a 3D source is heard: p_side is the sine of its angle off the
// listener's front, positive to the right (the component along
// top x front, the listener's right in DirectSound's left-handed space).
// Equal-power style: the far side falls to 0 as the source moves fully to
// the other side, the near side stays at full level.
void HostAudioSideToGains(float p_side, float* p_left, float* p_right);
// The Doppler pitch factor for a source and listener moving along the
// line between them (velocities' components along the listener-to-source
// direction; positive = moving away from the listener for the source,
// towards the source for the listener), scaled by the Doppler factor;
// limited to 0.5..2.
float HostAudioDopplerFactor(float p_sourceSpeed, float p_listenerSpeed, float p_dopplerFactor);

// The speed of sound in DirectSound's units (metres per second, distance
// factor 1).
#define HOST_AUDIO_SPEED_OF_SOUND 343.3f

#endif // LR2_HOSTAUDIOMIXER_H
