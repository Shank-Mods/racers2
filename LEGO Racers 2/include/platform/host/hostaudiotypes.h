#ifndef LR2_HOSTAUDIOTYPES_H
#define LR2_HOSTAUDIOTYPES_H

// DirectSound 8's and the MCI CD player's vocabulary for the host audio
// interface (platform/host/hostaudio.h, docs/platform-layer.md stage 4).
//
// The game's audio code keeps DirectSound's records and numbers: the
// WAVEFORMATEX it reads from its files and builds for its buffers,
// DSBUFFERDESC with its flags, the notification positions of the music
// stream, volumes and pans in hundredths of a decibel, DS_OK checks, and the
// MCI records of the CD player. On Windows this header is the DirectX 8
// SDK's <dsound.h> (through util/directx8.h) and <mmsystem.h>. Elsewhere it
// defines those records with the same layout and the constants the game and
// the backends use, and nothing else (no COM interfaces: a missed
// DirectSound call is a compile error).

#include "platform/host/hostwintypes.h"

#if defined(_WIN32)
#include "directx8.h"

#include <mmsystem.h>
#else

typedef float D3DVALUE;
typedef unsigned short WCHAR;

#define DIRECTSOUND_VERSION 0x0800

// Wave formats: packed, as in <mmreg.h> (18 bytes; the music controller
// reads the `fmt ` chunk straight over it and the fields after it).
#pragma pack(push, 1)
typedef struct tWAVEFORMATEX {
	WORD wFormatTag;
	WORD nChannels;
	DWORD nSamplesPerSec;
	DWORD nAvgBytesPerSec;
	WORD nBlockAlign;
	WORD wBitsPerSample;
	WORD cbSize;
} WAVEFORMATEX, *LPWAVEFORMATEX;
#pragma pack(pop)
typedef const WAVEFORMATEX* LPCWAVEFORMATEX;
#define WAVE_FORMAT_PCM 1
#define WAVE_FORMAT_ADPCM 2

// Results.
#define DS_OK S_OK
#define DS_NO_VIRTUALIZATION ((HRESULT) 0x0878000AL)
#define DSERR_ALLOCATED ((HRESULT) 0x8878000AL)
#define DSERR_CONTROLUNAVAIL ((HRESULT) 0x8878001EL)
#define DSERR_INVALIDPARAM E_INVALIDARG
#define DSERR_INVALIDCALL ((HRESULT) 0x88780032L)
#define DSERR_GENERIC E_FAIL
#define DSERR_PRIOLEVELNEEDED ((HRESULT) 0x88780046L)
#define DSERR_OUTOFMEMORY E_OUTOFMEMORY
#define DSERR_BADFORMAT ((HRESULT) 0x88780064L)
#define DSERR_UNSUPPORTED E_NOTIMPL
#define DSERR_NODRIVER ((HRESULT) 0x88780078L)
#define DSERR_ALREADYINITIALIZED ((HRESULT) 0x88780082L)
#define DSERR_NOAGGREGATION ((HRESULT) 0x80040110L)
#define DSERR_BUFFERLOST ((HRESULT) 0x88780096L)
#define DSERR_OTHERAPPHASPRIO ((HRESULT) 0x887800A0L)
#define DSERR_UNINITIALIZED ((HRESULT) 0x887800AAL)
#define DSERR_NOINTERFACE E_NOINTERFACE
#define DSERR_ACCESSDENIED ((HRESULT) 0x80070005L)

// Cooperative levels.
#define DSSCL_NORMAL 0x00000001
#define DSSCL_PRIORITY 0x00000002
#define DSSCL_EXCLUSIVE 0x00000003
#define DSSCL_WRITEPRIMARY 0x00000004

// Buffer description flags.
#define DSBCAPS_PRIMARYBUFFER 0x00000001
#define DSBCAPS_STATIC 0x00000002
#define DSBCAPS_LOCHARDWARE 0x00000004
#define DSBCAPS_LOCSOFTWARE 0x00000008
#define DSBCAPS_CTRL3D 0x00000010
#define DSBCAPS_CTRLFREQUENCY 0x00000020
#define DSBCAPS_CTRLPAN 0x00000040
#define DSBCAPS_CTRLVOLUME 0x00000080
#define DSBCAPS_CTRLPOSITIONNOTIFY 0x00000100
#define DSBCAPS_CTRLFX 0x00000200
#define DSBCAPS_STICKYFOCUS 0x00004000
#define DSBCAPS_GLOBALFOCUS 0x00008000
#define DSBCAPS_GETCURRENTPOSITION2 0x00010000
#define DSBCAPS_MUTE3DATMAXDISTANCE 0x00020000
#define DSBCAPS_LOCDEFER 0x00040000

// Play, status and lock flags.
#define DSBPLAY_LOOPING 0x00000001
#define DSBSTATUS_PLAYING 0x00000001
#define DSBSTATUS_BUFFERLOST 0x00000002
#define DSBSTATUS_LOOPING 0x00000004
#define DSBLOCK_FROMWRITECURSOR 0x00000001
#define DSBLOCK_ENTIREBUFFER 0x00000002

// Limits: volume and pan in hundredths of a decibel; frequency in Hz.
#define DSBVOLUME_MIN -10000
#define DSBVOLUME_MAX 0
#define DSBPAN_LEFT -10000
#define DSBPAN_CENTER 0
#define DSBPAN_RIGHT 10000
#define DSBFREQUENCY_ORIGINAL 0
#define DSBFREQUENCY_MIN 100
#define DSBFREQUENCY_MAX 100000
#define DSBSIZE_MIN 4
#define DSBSIZE_MAX 0x0FFFFFFF
#define DSBPN_OFFSETSTOP 0xFFFFFFFF

// 3D: when a setting takes effect, defaults.
#define DS3D_IMMEDIATE 0x00000000
#define DS3D_DEFERRED 0x00000001
#define DS3DMODE_NORMAL 0x00000000
#define DS3DMODE_HEADRELATIVE 0x00000001
#define DS3DMODE_DISABLE 0x00000002
#define DS3D_DEFAULTDISTANCEFACTOR 1.0f
#define DS3D_DEFAULTROLLOFFFACTOR 1.0f
#define DS3D_DEFAULTDOPPLERFACTOR 1.0f
#define DS3D_DEFAULTMINDISTANCE 1.0f
#define DS3D_DEFAULTMAXDISTANCE 1000000000.0f

typedef struct _DSBUFFERDESC {
	DWORD dwSize; // 0x24 on 32-bit targets (the game writes 0x24)
	DWORD dwFlags;
	DWORD dwBufferBytes;
	DWORD dwReserved;
	LPWAVEFORMATEX lpwfxFormat;
	GUID guid3DAlgorithm;
} DSBUFFERDESC, *LPDSBUFFERDESC;
typedef const DSBUFFERDESC* LPCDSBUFFERDESC;

// A notification position: hEventNotify is a HostEvent* (on Windows a HostEvent*
// is the Win32 event handle itself, so either backend takes the same record).
typedef struct _DSBPOSITIONNOTIFY {
	DWORD dwOffset;
	HANDLE hEventNotify;
} DSBPOSITIONNOTIFY, *LPDSBPOSITIONNOTIFY;
typedef const DSBPOSITIONNOTIFY* LPCDSBPOSITIONNOTIFY;

// The 3D algorithms the game names (dxguid.lib on Windows;
// hostaudiomixer.cpp defines them with DirectSound's values).
extern const GUID DS3DALG_NO_VIRTUALIZATION;
extern const GUID DS3DALG_HRTF_FULL;

// MCI, the CD player (only the records and numbers the game uses).
typedef UINT MCIDEVICEID;
typedef DWORD MCIERROR;
typedef struct tagMCI_OPEN_PARMSA {
	DWORD_PTR dwCallback;
	MCIDEVICEID wDeviceID;
	LPCSTR lpstrDeviceType;
	LPCSTR lpstrElementName;
	LPCSTR lpstrAlias;
} MCI_OPEN_PARMSA;
typedef struct tagMCI_SET_PARMS {
	DWORD_PTR dwCallback;
	DWORD dwTimeFormat;
	DWORD dwAudio;
} MCI_SET_PARMS;
typedef struct tagMCI_PLAY_PARMS {
	DWORD_PTR dwCallback;
	DWORD dwFrom;
	DWORD dwTo;
} MCI_PLAY_PARMS;
#define MCI_OPEN 0x0803
#define MCI_CLOSE 0x0804
#define MCI_PLAY 0x0806
#define MCI_STOP 0x0808
#define MCI_PAUSE 0x0809
#define MCI_SET 0x080D
#define MCI_RESUME 0x0855
#define MCI_NOTIFY 0x00000001L
#define MCI_FROM 0x00000004L
#define MCI_TO 0x00000008L
#define MCI_OPEN_TYPE_ID 0x00001000L
#define MCI_OPEN_TYPE 0x00002000L
#define MCI_SET_TIME_FORMAT 0x00000400L
#define MCI_FORMAT_TMSF 10
#define MCIERR_BASE 256
#define MCIERR_DEVICE_NOT_INSTALLED (MCIERR_BASE + 50)

// Code page conversion: the game keeps an (unused) wide copy of the music
// path.
#define CP_ACP 0

#endif // !_WIN32

#endif // LR2_HOSTAUDIOTYPES_H
