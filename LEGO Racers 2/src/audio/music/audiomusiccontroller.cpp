#include "audio/music/audiomusiccontroller.h"

#include "audio/streaming/audiocommentary.h"
#include "decomp.h"

#include <string.h>
#if LR2_PLATFORM_LAYER
// Portable builds: the worker thread, its event, the file and the sound
// buffer through the host layer (docs/platform-layer.md, stage 4).
#include <stdlib.h>
#else
#include <windows.h>
#endif

// GLOBAL: LEGORACERS2 0x0054b6b0
const LegoS32 g_msAdpcmAdaptation[16] =
	{230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230};

// GLOBAL: LEGORACERS2 0x0054b6f0
const LegoS32 g_msAdpcmCoefficient1[7] = {256, 512, 0, 192, 240, 460, 392};

// GLOBAL: LEGORACERS2 0x0054b70c
const LegoS32 g_msAdpcmCoefficient2[7] = {0, -256, 0, 64, 0, -208, -232};

static DWORD __stdcall RunDigitalMusicWorker(DigitalMusicController* p_controller, void* p_unused);

#if LR2_PLATFORM_LAYER
static LegoU32 DigitalMusicThreadProc(void* p_parameter)
{
	if (p_parameter == NULL) {
		return 0;
	}
	return RunDigitalMusicWorker((DigitalMusicController*) p_parameter, p_parameter);
}
#else
// FUNCTION: LEGORACERS2 0x004f1320
static DWORD WINAPI DigitalMusicThreadProc(LPVOID p_parameter)
{
	if (p_parameter != NULL) {
		return RunDigitalMusicWorker((DigitalMusicController*) p_parameter, p_parameter);
	}
	return 0;
}
#endif

// Streaming thread: refills the next chunk of the looping buffer each time
// DirectSound signals a notification position, until WM_QUIT is posted.
// Portable builds: until Shutdown sets m_workerQuit and signals the event
// (no thread message queue; this also closes retail's window in which a
// WM_QUIT posted before the worker's first wait was lost).
// STUB: LEGORACERS2 0x004f1340
static DWORD __stdcall RunDigitalMusicWorker(DigitalMusicController* p_controller, void*)
{
#if LR2_PLATFORM_LAYER
	for (;;) {
		HostWaitEvent(p_controller->m_workerEvent, INFINITE);
		if (p_controller->m_workerQuit != 0) {
			return 0;
		}
		if (p_controller->m_playing == 1) {
			p_controller->UpdatePlaybackBuffer(2);
		}
	}
#else
	LegoU32 quit = FALSE;
	do {
		DWORD wait = MsgWaitForMultipleObjects(1, &p_controller->m_workerEvent, FALSE, INFINITE, QS_ALLEVENTS);
		if (wait != WAIT_OBJECT_0) {
			if (wait == WAIT_OBJECT_0 + 1) {
				MSG message;
				while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
					if (message.message == WM_QUIT) {
						quit = TRUE;
					}
				}
			}
		}
		else {
			if (p_controller->m_playing == 1) {
				p_controller->UpdatePlaybackBuffer(2);
			}
		}
	} while (!quit);
	return 0;
#endif
}

// FUNCTION: LEGORACERS2 0x004f13e0
DigitalMusicController::DigitalMusicController(const LegoChar* p_path, LegoU32 p_loop, AudioDeviceHandle p_device)
{
#if LR2_PLATFORM_LAYER
	m_file = NULL;
#else
	m_file = INVALID_HANDLE_VALUE;
#endif
	m_unk0x04 = NULL;
	m_streamHeader = NULL;
	m_formatExtensionSize = 0;
	m_formatExtensionData = NULL;
	m_device = NULL;
	m_playbackBuffer = NULL;
	m_workerEvent = NULL;
	m_workerThread = NULL;
	m_workerState = 1; // keeps the worker out until OpenWaveFile finishes
#if LR2_PLATFORM_LAYER
	m_workerEvent = HostCreateEvent();
	m_workerQuit = 0;
	m_workerThread = HostCreateThread(DigitalMusicThreadProc, this, e_hostThreadPriorityHighest);
#else
	m_workerEvent = CreateEventA(NULL, FALSE, FALSE, NULL);
	m_workerThread = CreateThread(NULL, 0, DigitalMusicThreadProc, this, 0, &m_workerThreadId);
	SetThreadPriority(m_workerThread, THREAD_PRIORITY_HIGHEST);
#endif
	OpenWaveFile(p_path, p_loop, p_device);
}

// FUNCTION: LEGORACERS2 0x004f1470
void DigitalMusicController::Shutdown()
{
	CloseWaveFile();
	if (m_workerThread != NULL) {
#if LR2_PLATFORM_LAYER
		HostAtomicExchange(&m_workerQuit, 1);
		HostSignalEvent(m_workerEvent);
		HostJoinThread(m_workerThread);
#else
		PostThreadMessageA(m_workerThreadId, WM_QUIT, 0, 0);
		WaitForSingleObject(m_workerThread, INFINITE);
		CloseHandle(m_workerThread);
#endif
		m_workerThread = NULL;
	}
	if (m_workerEvent != NULL) {
#if LR2_PLATFORM_LAYER
		HostDestroyEvent(m_workerEvent);
#else
		CloseHandle(m_workerEvent);
#endif
		m_workerEvent = NULL;
	}
}

// Fork fix, not retail: retail returns from a failed OpenWaveFile with the
// worker state still 1 (the constructor sets it to keep the worker out while
// the file opens). StopAndReleasePlaybackBuffer waits for that state to drop
// to 0, so the next track change (Reopen), an audio restart (sound quality
// option) or the music's release hung for ever after a music file could not
// be opened. Nothing is open or playing then, so the worker may run.
// It also keeps the device: retail stores it only once a file has opened
// (RestoreDigitalMusicOutput), so after a failed first open m_device stayed
// NULL and the next track change (Reopen) created its buffer on NULL.
static inline LegoU32 FailWaveFileOpen(DigitalMusicController* p_music, AudioDeviceHandle p_device)
{
	p_music->m_device = p_device;
	p_music->m_workerState = 0;
	return 0;
}

// Reads the RIFF/WAVE header of an MS-ADPCM file up to its data chunk,
// allocates the decode buffers and creates the looping output buffer.
// STUB: LEGORACERS2 0x004f14e0
LegoU32 DigitalMusicController::OpenWaveFile(const LegoChar* p_path, LegoU32 p_loop, AudioDeviceHandle p_device)
{
	LegoU32 found = 0; // bit 0: `fmt `, bit 1: `data`
	// Fork fix, not retail: retail opens the music without sharing, so a
	// second copy of the game (fork option /allowmultiple) or any program
	// reading the file made the open fail (and then hang, see above). The
	// file is only ever read, so other readers are allowed.
#if LR2_PLATFORM_LAYER
	m_file = HostOpenFile(p_path, e_hostFileRead, NULL);
	if (m_file == NULL) {
#else
	m_file = CreateFileA(
		p_path,
		GENERIC_READ,
		FILE_SHARE_READ,
		NULL,
		OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
		NULL
	);
	if (m_file == INVALID_HANDLE_VALUE) {
#endif
		return FailWaveFileOpen(this, p_device);
	}

	m_filePosition = 0;
	LegoU32 tag;
	LegoU32 riffSize;
	LegoU32 chunkSize;
	ReadFileBytes(&tag, 4);
	if (tag != 0x46464952) { // "RIFF"
		return FailWaveFileOpen(this, p_device);
	}
	ReadFileBytes(&riffSize, 4);
	ReadFileBytes(&tag, 4);
	if (tag != 0x45564157) { // "WAVE"
		return FailWaveFileOpen(this, p_device);
	}

	if (ReadFileBytes(&tag, 4)) {
		do {
			if (tag == 0x20746d66) { // "fmt "
				ReadFileBytes(&chunkSize, 4);
				if (chunkSize > 0xe) {
					ClearAudioBytes(&m_waveFormat, 0x34);
					if (chunkSize < 0x34) {
						ReadFileBytes(&m_waveFormat, chunkSize);
						m_formatExtensionSize = 0;
					}
					else {
						ReadFileBytes(&m_waveFormat, 0x34);
						m_formatExtensionSize = chunkSize - 0x34;
					}
					if ((LegoS32) m_formatExtensionSize > 0) {
#if LR2_PLATFORM_LAYER
						m_formatExtensionData = malloc(m_formatExtensionSize);
#else
						m_formatExtensionData = GlobalAlloc(GMEM_FIXED, m_formatExtensionSize);
#endif
						if (m_formatExtensionData == NULL) {
							m_formatExtensionSize = 0;
							SkipFileBytes(0); // retail skips nothing here
						}
						else {
							ReadFileBytes(m_formatExtensionData, m_formatExtensionSize);
						}
					}
					// Only 4-bit mono or stereo ADPCM is supported.
					if (m_waveFormat.wBitsPerSample != 4 || m_waveFormat.nChannels < 1 || m_waveFormat.nChannels > 2) {
						return FailWaveFileOpen(this, p_device);
					}
					if (m_coefficientCount > 7) {
						m_coefficientCount = 7;
					}
				}
				else if (chunkSize == 0xe) {
					ReadFileBytes(&m_waveFormat, 0xe);
					m_formatExtensionSize = 0;
					m_waveFormat.wBitsPerSample = 0;
					m_waveFormat.cbSize = 0;
				}
				else {
					SkipFileBytes(chunkSize);
				}
				found |= 1;
			}
			else if (tag == 0x61746164) { // "data"
				ReadFileBytes(&m_waveDataBytes, 4);
				if (m_waveFormat.wFormatTag == 2 /* WAVE_FORMAT_ADPCM */ && (LegoS32) m_waveDataBytes % 2 != 0) {
					m_waveDataBytes++;
				}
				m_fileDataOffset = m_filePosition;
				found |= 2;
				if (found == 3) {
					break;
				}
				SkipFileBytes(m_waveDataBytes);
			}
			else if (tag == 0x74636166) { // "fact"
				ReadFileBytes(&chunkSize, 4);
				if (chunkSize == 4) {
					ReadFileBytes(&m_factSampleCount, chunkSize);
				}
				else {
					SkipFileBytes(chunkSize);
				}
			}
			// Retail does not skip the body of other chunks.
		} while (found != 3 && ReadFileBytes(&tag, 4));
	}

	LegoU32 blockAlign = m_waveFormat.nBlockAlign;
	LegoU32 samplesPerBlock = m_samplesPerBlock;
	m_blockHeaderBytes = blockAlign - samplesPerBlock;
	m_samplesPerBlockTwice = samplesPerBlock * 2;
	LegoU32 headerBytes = blockAlign + samplesPerBlock * 4 + 0x1c;
#if LR2_PLATFORM_LAYER
	m_streamHeader = (DigitalMusicPcmRing*) malloc(headerBytes);
#else
	m_streamHeader = (DigitalMusicPcmRing*) GlobalAlloc(GMEM_FIXED, headerBytes);
#endif
	if (m_streamHeader == NULL) {
		return FailWaveFileOpen(this, p_device);
	}
	ClearAudioBytes(m_streamHeader, headerBytes);
	ResetFileAndStreamState();
	// The compressed block and the decoded samples follow the ring header.
	m_streamHeader->m_adpcmBlock = (LegoU8*) (m_streamHeader + 1);
	m_streamHeader->m_pcmSamples = (LegoS16*) ((LegoU8*) (m_streamHeader + 1) + m_waveFormat.nBlockAlign);

	LegoS32 dataBytes = (LegoS32) m_waveDataBytes;
	m_dataBlockCount = dataBytes / (LegoS32) m_waveFormat.nBlockAlign;
	if (dataBytes % (LegoS32) m_waveFormat.nBlockAlign != 0) {
		m_dataBlockCount++;
	}
	m_decodedSampleLimit = (dataBytes - m_dataBlockCount * m_blockHeaderBytes) * 2;
	m_wasPlaying = 0;
	m_playing = 0;
	DecompThiscallFunctionVoid(&RestoreDigitalMusicOutput, this, p_device, 0x5622, 1);
	m_loopEnabled = p_loop;
	m_workerState = 0;
	m_pendingChunkCount = 0;
	return 1;
}

// FUNCTION: LEGORACERS2 0x004f1800
LegoU32 DigitalMusicController::CloseWaveFile()
{
	StopAndReleasePlaybackBuffer();
	if (m_streamHeader != NULL) {
#if LR2_PLATFORM_LAYER
		free(m_streamHeader);
#else
		GlobalFree(m_streamHeader);
#endif
		m_streamHeader = NULL;
	}
	if (m_formatExtensionData != NULL) {
#if LR2_PLATFORM_LAYER
		free(m_formatExtensionData);
#else
		GlobalFree(m_formatExtensionData);
#endif
		m_formatExtensionData = NULL;
	}
#if LR2_PLATFORM_LAYER
	if (m_unk0x04 != NULL) {
		HostCloseFile(m_unk0x04);
		m_unk0x04 = NULL;
	}
	if (m_file != NULL) {
		HostCloseFile(m_file);
		m_file = NULL;
	}
#else
	if (m_unk0x04 != NULL) {
		CloseHandle(m_unk0x04);
		m_unk0x04 = NULL;
	}
	if (m_file != INVALID_HANDLE_VALUE) {
		CloseHandle(m_file);
		m_file = INVALID_HANDLE_VALUE;
	}
#endif
	return 1;
}

// STUB: LEGORACERS2 0x004f1860
LegoU32 DigitalMusicController::StartPlayback(LegoU32, LegoU32)
{
	if (m_playbackBuffer != NULL && m_playing == 0) {
		UpdatePlaybackBuffer(1);
		m_wasPlaying = 1;
		m_playing = 1;
#if LR2_PLATFORM_LAYER
		HostAudioBufferSetCurrentPosition(m_playbackBuffer, 0);
		HostAudioBufferPlay(m_playbackBuffer, 0, 0, DSBPLAY_LOOPING);
#else
		m_playbackBuffer->SetCurrentPosition(0);
		m_playbackBuffer->Play(0, 0, DSBPLAY_LOOPING);
#endif
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x004f18c0
LegoU32 DigitalMusicController::StopPlaybackIfActive()
{
	// Shared with the streaming thread, so retail rereads it from memory.
	if (*(volatile LegoU32*) &m_playing == 1) {
		if (m_playbackBuffer != NULL) {
#if LR2_PLATFORM_LAYER
			HostAudioBufferStop(m_playbackBuffer);
#else
			m_playbackBuffer->Stop();
#endif
		}
		m_wasPlaying = 0;
		m_playing = 0;
	}
	return 1;
}

// STUB: LEGORACERS2 0x004f1900
LegoU32 DigitalMusicController::SetEnabled(LegoU32 p_enabled)
{
	if (p_enabled == 1) {
		m_wasPlaying = m_playing;
		if (m_playing == 1) {
			if (m_playbackBuffer != NULL) {
#if LR2_PLATFORM_LAYER
				HostAudioBufferStop(m_playbackBuffer);
#else
				m_playbackBuffer->Stop();
#endif
			}
			m_playing = 0;
		}
	}
	else if (m_wasPlaying == 1) {
		StartPlayback(0, (LegoU32) -1);
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x004f1970
LegoU32 DigitalMusicController::ResetFileAndStreamState()
{
	if (m_streamHeader != NULL) {
		m_streamHeader->m_blockCount = 0;
		m_streamHeader->m_pcmReadPosition = 0;
		m_streamHeader->m_fileSamplePosition = 0;
		if (m_filePosition != m_fileDataOffset) {
#if LR2_PLATFORM_LAYER
			HostSeekFile(m_file, (LegoS32) m_fileDataOffset, e_hostSeekBegin);
#else
			SetFilePointer(m_file, m_fileDataOffset, NULL, FILE_BEGIN);
#endif
		}
		return 1;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x004f19b0
LegoU32 DigitalMusicController::StopAndReset()
{
	StopPlaybackIfActive();
	ResetFileAndStreamState();
	return 1;
}

// STUB: LEGORACERS2 0x004f19d0
LegoU32 DigitalMusicController::UpdatePlaybackBuffer(LegoU32 p_mode)
{
	LONG* state = (LONG*) &m_workerState;
#if LR2_PLATFORM_LAYER
	if (HostAtomicExchange((volatile LegoS32*) state, 1) != 0) {
		if (p_mode == 2) {
			HostAtomicIncrement(&m_pendingChunkCount);
		}
#else
	if (InterlockedExchange(state, 1) != 0) {
		if (p_mode == 2) {
			InterlockedIncrement((LONG*) &m_pendingChunkCount);
		}
#endif
		return 0;
	}

	LegoU32 bytesToLock = 0;
	LegoU32 playCursor = 0;
	if (m_playbackBuffer != NULL) {
		if (m_playing == 1) {
			if (p_mode == 1) {
				bytesToLock = m_bufferByteCount;
				m_playbackCursor = 0;
				m_pendingChunkCount = 0;
			}
			else if (p_mode == 0) {
				DWORD writeCursor = 0;
#if LR2_PLATFORM_LAYER
				if (HostAudioBufferGetCurrentPosition(m_playbackBuffer, (DWORD*) &playCursor, &writeCursor) != DS_OK) {
#else
				if (m_playbackBuffer->GetCurrentPosition((DWORD*) &playCursor, &writeCursor) != DS_OK) {
#endif
					goto done;
				}
				if (playCursor > m_playbackCursor) {
					bytesToLock = playCursor - m_playbackCursor;
				}
				else {
					bytesToLock = m_bufferByteCount - m_playbackCursor + playCursor;
				}
			}
			else if (p_mode == 2) {
				LegoU32 chunks = ((LegoU32) (m_pendingChunkCount + 1)) & 0x80000007;
				if ((LegoS32) chunks < 0) {
					chunks = (chunks - 1 | 0xfffffff8) + 1;
				}
				bytesToLock = m_chunkByteCount * chunks;
				for (LegoU32 i = 1; i < chunks; ++i) {
#if LR2_PLATFORM_LAYER
					HostAtomicDecrement(&m_pendingChunkCount);
#else
					InterlockedDecrement((LONG*) &m_pendingChunkCount);
#endif
				}
			}
			else {
				goto done;
			}
		}
		else if (p_mode == 1) {
			bytesToLock = m_bufferByteCount;
			m_playbackCursor = 0;
			m_pendingChunkCount = 0;
		}
		else {
			goto done;
		}

		if ((LegoS32) bytesToLock > 0) {
			void* firstRegion = NULL;
			void* secondRegion = NULL;
			DWORD firstBytes = 0;
			DWORD secondBytes = 0;
#if LR2_PLATFORM_LAYER
			if (HostAudioBufferLock(
					m_playbackBuffer,
					m_playbackCursor,
					bytesToLock,
					&firstRegion,
					&firstBytes,
					&secondRegion,
					&secondBytes,
					0
				) == DS_OK) {
#else
			if (m_playbackBuffer
					->Lock(m_playbackCursor, bytesToLock, &firstRegion, &firstBytes, &secondRegion, &secondBytes, 0) ==
				DS_OK) {
#endif
				if (firstRegion != NULL) {
					CopyDecodedSamples((LegoS16*) firstRegion, firstBytes >> 1);
				}
				if (secondRegion != NULL) {
					CopyDecodedSamples((LegoS16*) secondRegion, secondBytes >> 1);
				}
				// Retail ignores the Unlock result.
#if LR2_PLATFORM_LAYER
				HostAudioBufferUnlock(m_playbackBuffer, firstRegion, firstBytes, secondRegion, secondBytes);
#else
				m_playbackBuffer->Unlock(firstRegion, firstBytes, secondRegion, secondBytes);
#endif
				if (p_mode == 0) {
					m_playbackCursor = playCursor;
#if LR2_PLATFORM_LAYER
					HostAtomicExchange((volatile LegoS32*) state, 0);
#else
					InterlockedExchange(state, 0);
#endif
					return 1;
				}
				if (p_mode == 2) {
					m_playbackCursor += bytesToLock;
					if (m_playbackCursor >= m_bufferByteCount) {
						m_playbackCursor -= m_bufferByteCount;
					}
				}
			}
		}
	}

#if LR2_PLATFORM_LAYER
done:
	HostAtomicExchange((volatile LegoS32*) state, 0);
#else
done:
	InterlockedExchange(state, 0);
#endif
	return 1;
}

// FUNCTION: LEGORACERS2 0x004f1bc0
void DigitalMusicController::StopAndReleasePlaybackBuffer()
{
	StopAndReset();
	while (m_workerState == 1) {
	}
	if (m_playbackBuffer != NULL) {
#if LR2_PLATFORM_LAYER
		HostAudioBufferRelease(m_playbackBuffer);
#else
		m_playbackBuffer->Release();
#endif
		m_playbackBuffer = NULL;
	}
}

// Switches to another file, keeping the loop flag and the device.
// FUNCTION: LEGORACERS2 0x004f1d10
void DigitalMusicController::Reopen(const LegoChar* p_path)
{
	CloseWaveFile();
	OpenWaveFile(p_path, m_loopEnabled, m_device);
}

// Decodes the next MS-ADPCM block into the PCM ring. The block header gives
// each channel's predictor, step (delta) and first two samples; the packed
// nibbles are first spread into the PCM buffer, then decoded in place.
// STUB: LEGORACERS2 0x004f1d70
void DigitalMusicController::DecodeAdpcmBlock()
{
	LegoS32 channels = m_waveFormat.nChannels;
	LegoS32 channelMask = channels - 1;
	LegoS32 twoFramesBack = -2 * channels;
	DigitalMusicPcmRing* ring = m_streamHeader;
	LegoS32 sampleCount = m_samplesPerBlockTwice;
	LegoS32 remaining = (LegoS32) (m_decodedSampleLimit - ring->m_fileSamplePosition);
	if (sampleCount >= remaining) {
		sampleCount = remaining;
	}
	LegoS32 blockBytes = sampleCount / channels + (LegoS32) m_blockHeaderBytes;
	ReadFileBytes(ring->m_adpcmBlock, blockBytes);

	LegoS32 predictor[2];
	LegoS32 delta[2];
	LegoU8* block = m_streamHeader->m_adpcmBlock;
	LegoS16* pcm = m_streamHeader->m_pcmSamples;
	LegoS32 headerBytes;
	if (m_waveFormat.nChannels == 1) {
		predictor[0] = block[0];
		delta[1] = 0;
		delta[0] = *(LegoS16*) (block + 1);
		pcm[1] = *(LegoS16*) (block + 3); // newer sample
		pcm[0] = *(LegoS16*) (block + 5); // older sample
		headerBytes = 7;
	}
	else {
		predictor[0] = block[0];
		delta[1] = *(LegoS16*) (block + 4);
		predictor[1] = block[1];
		delta[0] = *(LegoS16*) (block + 2);
		pcm[2] = *(LegoS16*) (block + 6);
		pcm[3] = *(LegoS16*) (block + 8);
		pcm[0] = *(LegoS16*) (block + 10);
		pcm[1] = *(LegoS16*) (block + 12);
		headerBytes = 14;
	}
	// Retail sign-extends the already signed steps a second time.
	if ((delta[0] & 0x8000) != 0) {
		delta[0] -= 0x10000;
	}
	if ((delta[1] & 0x8000) != 0) {
		delta[1] -= 0x10000;
	}

	// Each byte holds two 4-bit codes, high nibble first.
	const LegoU8* packed = m_streamHeader->m_adpcmBlock + headerBytes;
	LegoU32* expanded = (LegoU32*) (m_streamHeader->m_pcmSamples + channels * 2);
	for (LegoS32 count = blockBytes - headerBytes; count != 0; --count) {
		LegoU32 value = *packed++;
		*expanded++ = (value >> 4) | ((value & 0x0f) << 16);
	}

	LegoS16* sample = m_streamHeader->m_pcmSamples + channels * 2;
	for (LegoS32 i = channels * 2; i < sampleCount; ++i, ++sample) {
		LegoS32 channel = i & channelMask;
		LegoS32 code = *sample;
		LegoS32 step = delta[channel];
		delta[channel] = (g_msAdpcmAdaptation[code] * step) >> 8;
		if (delta[channel] < 16) {
			delta[channel] = 16;
		}
		if ((code & 8) != 0) {
			code -= 16;
		}

		// Predict from the previous two samples of this channel, then add the
		// signed code scaled by the step from before the adaptation.
		LegoS32 value = ((sample[twoFramesBack] * g_msAdpcmCoefficient2[predictor[channel]] +
						  sample[-channels] * g_msAdpcmCoefficient1[predictor[channel]]) >>
						 8) +
						step * code;
		if (value > 32767) {
			value = 32767;
		}
		else if (value < -32768) {
			value = -32768;
		}
		*sample = (LegoS16) value;
	}

	m_streamHeader->m_blockCount++;
	m_streamHeader->m_fileSamplePosition += sampleCount;
	m_streamHeader->m_pcmCapacity = sampleCount;
}

// STUB: LEGORACERS2 0x004f1fa0
LegoS32 DigitalMusicController::CopyDecodedSamples(LegoS16* p_destination, LegoS32 p_sampleCount)
{
	LegoS32 copied = 0;
	while (copied < p_sampleCount) {
		if (m_streamHeader->m_fileSamplePosition >= m_decodedSampleLimit) {
			if (m_loopEnabled == 0) {
				memset(p_destination + copied, 0, (p_sampleCount - copied) * sizeof(LegoS16));
				return copied;
			}
			ResetFileAndStreamState();
		}
		if (m_streamHeader->m_pcmReadPosition == 0) {
			DecodeAdpcmBlock();
		}
		LegoU32 available = m_streamHeader->m_pcmCapacity - m_streamHeader->m_pcmReadPosition;
		LegoU32 count = (LegoU32) (p_sampleCount - copied);
		if (available <= count) {
			count = available;
		}
		memcpy(
			p_destination + copied,
			m_streamHeader->m_pcmSamples + m_streamHeader->m_pcmReadPosition,
			count * sizeof(LegoS16)
		);
		copied += count;
		m_streamHeader->m_pcmReadPosition += count;
		if (m_streamHeader->m_pcmReadPosition >= m_streamHeader->m_pcmCapacity) {
			m_streamHeader->m_pcmReadPosition -= m_streamHeader->m_pcmCapacity;
		}
	}
	return copied;
}

// STUB: LEGORACERS2 0x004f2070
LegoU32 DigitalMusicController::ReadFileBytes(void* p_destination, LegoU32 p_bytes)
{
#if LR2_PLATFORM_LAYER
	LegoU32 bytesRead = 0;
	if (!HostReadFile(m_file, p_destination, p_bytes, &bytesRead)) {
#else
	DWORD bytesRead = 0;
	if (!ReadFile(m_file, p_destination, p_bytes, &bytesRead, NULL)) {
#endif
		return 0;
	}
	if (bytesRead != p_bytes) {
		return 0;
	}
	m_filePosition += bytesRead;
	return 1;
}

// FUNCTION: LEGORACERS2 0x004f20c0
void DigitalMusicController::SkipFileBytes(LegoU32 p_bytes)
{
#if LR2_PLATFORM_LAYER
	HostSeekFile(m_file, (LegoS32) p_bytes, e_hostSeekCurrent);
#else
	SetFilePointer(m_file, p_bytes, NULL, FILE_CURRENT);
#endif
	m_filePosition += p_bytes;
}

void DigitalMusicController::SetDigitalMusicControllerEnabled(LegoU32 p_enabled)
{
	SetEnabled(p_enabled);
}
