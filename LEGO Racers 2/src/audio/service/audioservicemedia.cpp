#include "audio/service/audioservice.h"
#include "audio/music/audiomusiccontroller.h"
#include "audio/sources/audiochannelreload.h"
#include "core/debug/diagnostics.h"
#include "memory/memoryheap.h"

#include <new.h>
#include <stdlib.h>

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
	if (mciSendCommandA(0, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID, (DWORD_PTR) &m_mciOpenParameters) != 0) {
		MessageBoxA(NULL, "Couldn't open CD player", "Error", MB_ICONERROR);
		return;
	}

	mciSendCommandA(m_mciOpenParameters.wDeviceID, p_mode == 0 ? 0x855 : 0x809, 0, 0);
	mciSendCommandA(m_mciOpenParameters.wDeviceID, MCI_CLOSE, 0, 0);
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
void __fastcall StartDigitalMusicTrack(AudioService* p_service, void*, LegoS32 p_track)
{
	p_service->m_currentCdTrack = p_track;
	LegoChar path[0x84];
	LegoChar number[0x0c];
	strcpy(path, (const LegoChar*) p_service->m_unk0x24874);
	strcat(path, ".");
	strcat(path, _itoa(p_track, number, 10));
	// Wide copy of the path after the narrow one (0x24874 + 0x80); unused here.
	MultiByteToWideChar(CP_ACP, 0, path, -1, (LPWSTR) (p_service->m_unk0x24874 + 0x80), 0xff);

	DigitalMusicController* music = (DigitalMusicController*) p_service->m_unk0x249f4;
	if (music == NULL) {
		GetMemoryHeap()->m_useCRT = TRUE;
		void* storage = AllocateHeapMemory(sizeof(DigitalMusicController));
		p_service->m_unk0x249f4 =
			storage != NULL ? new (storage) DigitalMusicController(path, 1, g_audioBackend->m_device) : NULL;
		GetMemoryHeap()->m_useCRT = FALSE;
		p_service->m_unk0x24870 = 1;
		union {
			LegoFloat m_value;
			LegoU32 m_bits;
		} gain;
		gain.m_value = p_service->m_unk0x249f8;
		SetDigitalMusicGain(p_service, NULL, gain.m_value, gain.m_bits);
	}
	else {
		music->Reopen(path);
	}

	((DigitalMusicController*) p_service->m_unk0x249f4)->StartPlayback(0, (LegoU32) -1);
	p_service->m_digitalPlaybackStarted = 1;
}

// STUB: LEGORACERS2 0x004ef520
void __fastcall StopDigitalMusic(AudioService* p_service, void*)
{
	if (p_service->m_unk0x24870 != 0 && p_service->m_digitalPlaybackStarted != 0) {
		((DigitalMusicController*) p_service->m_unk0x249f4)->StopAndReset();
		p_service->m_digitalPlaybackStarted = 0;
	}
}

// STUB: LEGORACERS2 0x004ef5c0
void __fastcall ReleaseDigitalMusic(AudioService* p_service, void*)
{
	if (p_service->m_usesDigitalAudio == 0 || p_service->m_unk0x24870 == 0) {
		return;
	}

	StopDigitalMusic(p_service, NULL);
	GetMemoryHeap()->m_useCRT = TRUE;
	DigitalMusicController* music = (DigitalMusicController*) p_service->m_unk0x249f4;
	if (music != NULL) {
		music->Shutdown();
		FreeHeapMemory(music);
	}
	GetMemoryHeap()->m_useCRT = FALSE;
	p_service->m_unk0x249f4 = NULL;
	p_service->m_unk0x24870 = 0;
}
