#ifndef LR2_HOSTAUDIO_H
#define LR2_HOSTAUDIO_H

// Host layer: sound output (docs/platform-layer.md, stage 4). Replaces the
// DirectSound 8 calls under AudioService's three output providers (mono,
// stereo, 3D), the music streamer (DigitalMusicController), the commentary
// stream and the PCM stream, and the MCI CD-player calls.
//
// As for input (stage 3), the interface is DirectSound's own subset as plain
// functions on opaque handles: the game keeps DirectSound's records, flags,
// units (hundredths of a decibel) and HRESULTs
// (platform/host/hostaudiotypes.h), so every call site is a one-for-one
// translation of retail's call and behaves the same.
//
//   HostAudio          the DirectSound object (IDirectSound8)
//   HostAudioBuffer    a sound buffer (IDirectSoundBuffer): the primary
//                      buffer or a secondary buffer (a sound, a stream)
//   HostAudio3DBuffer  a secondary buffer's 3D controls (IDirectSound3DBuffer)
//   HostAudioListener  the primary buffer's 3D listener
//                      (IDirectSound3DListener)
//
// Reference counts work as in COM: the Release functions return the count
// left (the game checks that the primary buffer's is 0); a 3D buffer or
// listener holds a reference on its buffer.
//
// Backends:
//   hostaudiodsound.cpp  Windows without SDL (LR2_HOST_AUDIO_DSOUND): DirectSound
//                        8 and MCI themselves, retail's calls with retail's
//                        arguments (the handles are the COM pointers).
//   hostaudiomixer.cpp   everywhere else: a software mixer in portable C++
//                        (voices with volume, pan and pitch, DirectSound 3D's
//                        distance model, pan and Doppler, looping streams
//                        with position notifications), fed to an output
//                        driver: hostaudiosdl.cpp (SDL2 audio) or
//                        hostaudionull.cpp (no output: compile checks, tests;
//                        a console backend, e.g. the Wii's AX, replaces it).
//                        No CD audio (the game uses its digital music).

#include "platform/host/hostaudiotypes.h"
#include "platform/host/hostconfig.h"
#include "platform/host/hostwintypes.h"

typedef struct HostAudio HostAudio;
typedef struct HostAudioBuffer HostAudioBuffer;
typedef struct HostAudio3DBuffer HostAudio3DBuffer;
typedef struct HostAudioListener HostAudioListener;

// The device: DirectSoundCreate8 on the default device. *p_audio is NULL on
// failure (no output device: the game runs without sound).
HRESULT HostAudioCreate(HostAudio** p_audio);
HRESULT HostAudioSetCooperativeLevel(HostAudio* p_audio, HWND p_window, DWORD p_level);
// A buffer from a description (DSBCAPS_PRIMARYBUFFER: the primary buffer,
// whose format is the output's; otherwise a secondary buffer of
// dwBufferBytes in lpwfxFormat, 8- or 16-bit PCM, 1 or 2 channels, 3D ones
// mono). *p_buffer is NULL on failure.
HRESULT HostAudioCreateBuffer(HostAudio* p_audio, LPCDSBUFFERDESC p_description, HostAudioBuffer** p_buffer);
// A second voice sharing the source's samples (stopped, at the start, with
// the default volume, pan and frequency).
HRESULT HostAudioDuplicateBuffer(HostAudio* p_audio, HostAudioBuffer* p_source, HostAudioBuffer** p_copy);
HRESULT HostAudioCompact(HostAudio* p_audio);
ULONG HostAudioRelease(HostAudio* p_audio);

// Buffers.
HRESULT HostAudioBufferSetFormat(HostAudioBuffer* p_buffer, LPCWAVEFORMATEX p_format);
// The region from p_offset (DSBLOCK_FROMWRITECURSOR: the write cursor) of
// p_bytes (DSBLOCK_ENTIREBUFFER: the whole buffer), in one or, when it
// wraps, two parts.
HRESULT HostAudioBufferLock(
	HostAudioBuffer* p_buffer,
	DWORD p_offset,
	DWORD p_bytes,
	LPVOID* p_first,
	LPDWORD p_firstBytes,
	LPVOID* p_second,
	LPDWORD p_secondBytes,
	DWORD p_flags
);
HRESULT HostAudioBufferUnlock(
	HostAudioBuffer* p_buffer,
	LPVOID p_first,
	DWORD p_firstBytes,
	LPVOID p_second,
	DWORD p_secondBytes
);
// Play(reserved, priority, DSBPLAY_LOOPING or 0).
HRESULT HostAudioBufferPlay(HostAudioBuffer* p_buffer, DWORD p_reserved, DWORD p_priority, DWORD p_flags);
HRESULT HostAudioBufferStop(HostAudioBuffer* p_buffer);
// DSBSTATUS_PLAYING, DSBSTATUS_LOOPING.
HRESULT HostAudioBufferGetStatus(HostAudioBuffer* p_buffer, LPDWORD p_status);
// Byte offsets: the play cursor and the write cursor (where it is safe to
// write: a little ahead of the play cursor). Either may be NULL.
HRESULT HostAudioBufferGetCurrentPosition(HostAudioBuffer* p_buffer, LPDWORD p_play, LPDWORD p_write);
HRESULT HostAudioBufferSetCurrentPosition(HostAudioBuffer* p_buffer, DWORD p_offset);
// Hundredths of a decibel: DSBVOLUME_MIN (-10000, silent) to 0 (as
// recorded); needs DSBCAPS_CTRLVOLUME.
HRESULT HostAudioBufferSetVolume(HostAudioBuffer* p_buffer, LONG p_volume);
// Hundredths of a decibel taken off the other side: -10000 (left only) to
// 10000 (right only); needs DSBCAPS_CTRLPAN.
HRESULT HostAudioBufferSetPan(HostAudioBuffer* p_buffer, LONG p_pan);
// Samples per second, DSBFREQUENCY_MIN..MAX or DSBFREQUENCY_ORIGINAL; needs
// DSBCAPS_CTRLFREQUENCY.
HRESULT HostAudioBufferSetFrequency(HostAudioBuffer* p_buffer, DWORD p_frequency);
HRESULT HostAudioBufferGetFrequency(HostAudioBuffer* p_buffer, LPDWORD p_frequency);
// Position notifications (DirectSound: QueryInterface(IID_IDirectSoundNotify),
// SetNotificationPositions, Release). Each hEventNotify is a HostEvent*,
// signalled when the play cursor passes dwOffset (DSBPN_OFFSETSTOP: when the
// buffer stops). Needs DSBCAPS_CTRLPOSITIONNOTIFY and a stopped buffer.
HRESULT HostAudioBufferSetNotificationPositions(
	HostAudioBuffer* p_buffer,
	DWORD p_count,
	LPCDSBPOSITIONNOTIFY p_positions
);
// QueryInterface(IID_IDirectSound3DBuffer) on a DSBCAPS_CTRL3D buffer.
HRESULT HostAudioBufferGet3DBuffer(HostAudioBuffer* p_buffer, HostAudio3DBuffer** p_buffer3d);
// QueryInterface(IID_IDirectSound3DListener) on a DSBCAPS_CTRL3D primary
// buffer.
HRESULT HostAudioBufferGetListener(HostAudioBuffer* p_buffer, HostAudioListener** p_listener);
ULONG HostAudioBufferRelease(HostAudioBuffer* p_buffer);

// 3D buffers. p_apply: DS3D_IMMEDIATE, or DS3D_DEFERRED (takes effect at
// the listener's CommitDeferredSettings).
HRESULT HostAudio3DBufferSetPosition(
	HostAudio3DBuffer* p_buffer,
	D3DVALUE p_x,
	D3DVALUE p_y,
	D3DVALUE p_z,
	DWORD p_apply
);
HRESULT HostAudio3DBufferSetVelocity(
	HostAudio3DBuffer* p_buffer,
	D3DVALUE p_x,
	D3DVALUE p_y,
	D3DVALUE p_z,
	DWORD p_apply
);
HRESULT HostAudio3DBufferSetMinDistance(HostAudio3DBuffer* p_buffer, D3DVALUE p_distance, DWORD p_apply);
HRESULT HostAudio3DBufferSetMaxDistance(HostAudio3DBuffer* p_buffer, D3DVALUE p_distance, DWORD p_apply);
ULONG HostAudio3DBufferRelease(HostAudio3DBuffer* p_buffer);

// The listener.
HRESULT HostAudioListenerSetPosition(
	HostAudioListener* p_listener,
	D3DVALUE p_x,
	D3DVALUE p_y,
	D3DVALUE p_z,
	DWORD p_apply
);
HRESULT HostAudioListenerSetVelocity(
	HostAudioListener* p_listener,
	D3DVALUE p_x,
	D3DVALUE p_y,
	D3DVALUE p_z,
	DWORD p_apply
);
// Front and top vectors.
HRESULT HostAudioListenerSetOrientation(
	HostAudioListener* p_listener,
	D3DVALUE p_frontX,
	D3DVALUE p_frontY,
	D3DVALUE p_frontZ,
	D3DVALUE p_topX,
	D3DVALUE p_topY,
	D3DVALUE p_topZ,
	DWORD p_apply
);
HRESULT HostAudioListenerSetDopplerFactor(HostAudioListener* p_listener, D3DVALUE p_factor, DWORD p_apply);
HRESULT HostAudioListenerCommitDeferredSettings(HostAudioListener* p_listener);
ULONG HostAudioListenerRelease(HostAudioListener* p_listener);

// The CD player: mciSendCommandA's arguments and results (MCI_OPEN of
// "cdaudio", MCI_SET time format, MCI_PLAY with MCI_NOTIFY, MCI_STOP,
// MCI_PAUSE/MCI_RESUME, MCI_CLOSE). Backends without CD audio answer
// MCIERR_DEVICE_NOT_INSTALLED.
MCIERROR HostCdAudioCommand(MCIDEVICEID p_device, UINT p_message, DWORD_PTR p_flags, DWORD_PTR p_parameters);

// The CD line's volume on the system's mixer (the CD player's volume when
// the game plays CD audio; with its digital music it never asks). Retail's
// sequence: mixerGetNumDevs (exactly one device, else nothing is done),
// mixerGetDevCaps, mixerOpen, mixerGetLineInfo (the CD source),
// mixerGetLineControls (its volume), mixerGetControlDetails, and for a set
// mixerSetControlDetails, then mixerClose. p_set TRUE writes *p_value
// (0..0xffff), FALSE reads the first channel's value into it. The result
// names the first step that failed, so the game can report it as retail
// does; backends without a system mixer answer e_hostCdVolumeNoMixer.
enum HostCdVolumeResult {
	e_hostCdVolumeOk = 0,
	e_hostCdVolumeNoMixer = 1,
	e_hostCdVolumeCapsFailed = 2,
	e_hostCdVolumeOpenFailed = 3,
	e_hostCdVolumeLineFailed = 4,
	e_hostCdVolumeControlsFailed = 5,
	e_hostCdVolumeGetFailed = 6,
	e_hostCdVolumeSetFailed = 7,
	e_hostCdVolumeCloseFailed = 8,
};
LegoS32 HostCdAudioVolume(LegoBool32 p_set, LegoU32* p_value);

#endif // LR2_HOSTAUDIO_H
