#ifndef LR2_AUDIOREADREQUESTS_H
#define LR2_AUDIOREADREQUESTS_H

#include "decomp.h"
#include "types.h"

#include <stddef.h>
#if !LR2_PLATFORM_LAYER
#include <windows.h>
#endif
// Portable builds: the file handle through the host layer
// (docs/platform-layer.md, stage 4).
#include "audio/output/audiohandles.h"

struct AudioReadRequest {
	LegoU32 m_active;
	LegoU32 m_overlapped;
	AudioFileHandle m_file;
	DWORD m_requestedBytes;
	DWORD m_bytesRead;
	void* m_buffer;
	void* m_destination;
#if LR2_PLATFORM_LAYER
	LegoU8 m_operation[0x14]; // OVERLAPPED's place; reads are never overlapped
#else
	OVERLAPPED m_operation;
#endif
};
DECOMP_SIZE_ASSERT(AudioReadRequest, 0x30);
DECOMP_STATIC_ASSERT(offsetof(AudioReadRequest, m_operation) == 0x1c);
extern AudioReadRequest g_audioReadRequests[32];
LegoS32 BeginAudioRead(AudioFileHandle p_file, LONG p_offset, void* p_destination, DWORD p_bytes);
LegoBool32 WaitForAudioRead(LegoS32 p_index, DWORD* p_bytesRead);
LegoS32 CountPendingAudioReads();
LegoBool32 FindCompletedAudioRead(LegoS32* p_index);
AudioReadRequest* GetAudioReadRequest(LegoS32 p_index);
#endif
