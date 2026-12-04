#include "audio/service/audioservice.h"
#include "audio/music/audiomusiccontroller.h"
#include "audio/sources/audiochannelreload.h"
#include "core/debug/diagnostics.h"
#include "memory/memoryheap.h"

#include <new.h>
#include <stdlib.h>

#if LR2_PLATFORM_LAYER
#include "platform/host/hostapp.h"
#include "platform/host/hostaudio.h"
#endif

#include <string.h>

// STUB: LEGORACERS2 0x004ef2a0
void AudioService::SetCdPlayerMode(LegoU32 p_mode)
{
	if (m_initializationFailed != 0 || m_shutdown != 0) {
		return;
	}
	if (m_usesDigitalAudio != 0) {
		return;
	}

	m_mciOpenParameters.lpstrDeviceType = (LPCSTR) 0x204;
#if LR2_PLATFORM_LAYER
	if (HostCdAudioCommand(0, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID, (DWORD_PTR) &m_mciOpenParameters) != 0) {
#else
	if (mciSendCommandA(0, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID, (DWORD_PTR) &m_mciOpenParameters) != 0) {
#endif
#if LR2_PLATFORM_LAYER
		HostShowMessageBox("Couldn't open CD player", "Error", MB_ICONERROR);
#else
		MessageBoxA(NULL, "Couldn't open CD player", "Error", MB_ICONERROR);
#endif
		return;
	}

#if LR2_PLATFORM_LAYER
	HostCdAudioCommand(m_mciOpenParameters.wDeviceID, p_mode == 0 ? 0x855 : 0x809, 0, 0);
	HostCdAudioCommand(m_mciOpenParameters.wDeviceID, MCI_CLOSE, 0, 0);
#else
	mciSendCommandA(m_mciOpenParameters.wDeviceID, p_mode == 0 ? 0x855 : 0x809, 0, 0);
	mciSendCommandA(m_mciOpenParameters.wDeviceID, MCI_CLOSE, 0, 0);
#endif
}

// FUNCTION: LEGORACERS2 0x004ef360
void AudioService::SetDigitalAudioPath(LPCSTR p_path, LegoU32)
{
	if (m_initializationFailed != 0 || m_shutdown != 0) {
		return;
	}

	m_usesDigitalAudio = TRUE;
	strcpy((LegoChar*) m_unk0x24874, p_path);
}

// Plays "<digital audio path>.<track>" (for example "game data\\music\\menu.1"),
// creating the streaming controller on first use.
// STUB: LEGORACERS2 0x004ef3b0
void AudioService::StartDigitalMusicTrack(LegoS32 p_track)
{
	m_currentCdTrack = p_track;
	LegoChar path[0x84];
	LegoChar number[0x0c];
	strcpy(path, (const LegoChar*) m_unk0x24874);
	strcat(path, ".");
	strcat(path, _itoa(p_track, number, 10));
	// Wide copy of the path after the narrow one (0x24874 + 0x80); unused here.
#if LR2_PLATFORM_LAYER
	// The game's paths are ASCII, where the ANSI code page and UTF-16 agree.
	LegoU16* wide = (LegoU16*) (m_unk0x24874 + 0x80);
	for (LegoS32 i = 0; i < 0xff; ++i) {
		wide[i] = (LegoU8) path[i];
		if (path[i] == '\0') {
			break;
		}
	}
#else
	MultiByteToWideChar(CP_ACP, 0, path, -1, (LPWSTR) (m_unk0x24874 + 0x80), 0xff);
#endif

	DigitalMusicController* music = (DigitalMusicController*) m_unk0x249f4;
	if (music == NULL) {
		GetMemoryHeap()->m_useCRT = TRUE;
		void* storage = AllocateHeapMemory(sizeof(DigitalMusicController));
		m_unk0x249f4 =
			storage != NULL ? new (storage) DigitalMusicController(path, 1, g_audioBackend->m_device) : NULL;
		GetMemoryHeap()->m_useCRT = FALSE;
		m_unk0x24870 = 1;
		union {
			LegoFloat m_value;
			LegoU32 m_bits;
		} gain;
		gain.m_value = m_unk0x249f8;
		SetDigitalMusicGain(gain.m_value, gain.m_bits);
	}
	else {
		music->Reopen(path);
	}

	((DigitalMusicController*) m_unk0x249f4)->StartPlayback(0, (LegoU32) -1);
	m_digitalPlaybackStarted = 1;
}

// FUNCTION: LEGORACERS2 0x004ef520
void AudioService::StopDigitalMusic()
{
	if (m_unk0x24870 != 0 && m_digitalPlaybackStarted != 0) {
		((DigitalMusicController*) m_unk0x249f4)->StopAndReset();
		m_digitalPlaybackStarted = 0;
	}
}

// FUNCTION: LEGORACERS2 0x004ef5c0
void AudioService::ReleaseDigitalMusic()
{
	if (m_usesDigitalAudio == 0 || m_unk0x24870 == 0) {
		return;
	}

	StopDigitalMusic();
	GetMemoryHeap()->m_useCRT = TRUE;
	DigitalMusicController* music = (DigitalMusicController*) m_unk0x249f4;
	if (music != NULL) {
		music->Shutdown();
		FreeHeapMemory(music);
	}
	GetMemoryHeap()->m_useCRT = FALSE;
	m_unk0x249f4 = NULL;
	m_unk0x24870 = 0;
}
