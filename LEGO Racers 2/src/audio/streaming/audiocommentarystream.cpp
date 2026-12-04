#include "audio/streaming/audiocommentary.h"

#if LR2_PLATFORM_LAYER
// Portable builds: the file and the sound buffer through the host layer
// (docs/platform-layer.md, stage 4).
#include "platform/host/hostapp.h"
#endif

// GLOBAL: LEGORACERS2 0x0054b728
DWORD g_commentaryWriteCursor = 0x1000;

// STUB: LEGORACERS2 0x004f2110
CommentaryAudioStream::CommentaryAudioStream(
	LPCSTR p_path,
	AudioDeviceHandle p_device,
	LegoU32 p_rate,
	LegoU32 p_channels
)
{
	m_reading = 0;
	m_startOffset = 0;
	m_byteLength = 0;
	m_state = 0;
	m_buffer = NULL;
	m_unk0x20 = 0;
	m_playing = 0;
	m_readBufferSize = 0x1000;
#if LR2_PLATFORM_LAYER
	m_file = HostOpenFile(p_path, e_hostFileReadExclusive, NULL);
	if (m_file == NULL) {
		HostDebugBreak();
#else
	m_file = CreateFile(p_path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0x08000080, NULL);
	if (m_file == INVALID_HANDLE_VALUE) {
		DebugBreak();
#endif
		return;
	}
	m_filePosition = 0;
	WAVEFORMATEX format;
	format.wFormatTag = WAVE_FORMAT_PCM;
	format.nChannels = (WORD) p_channels;
	format.nSamplesPerSec = p_rate;
	format.nBlockAlign = (WORD) (p_channels * 2);
	format.nAvgBytesPerSec = format.nBlockAlign * p_rate;
	format.wBitsPerSample = 16;
	format.cbSize = 0;
	DSBUFFERDESC description;
	ZeroMemory(&description, sizeof(description));
	description.dwSize = 0x24;
	description.dwFlags = 0x10080;
	description.dwBufferBytes = 0x5622;
	description.lpwfxFormat = &format;
#if LR2_PLATFORM_LAYER
	if (HostAudioCreateBuffer(p_device, &description, &m_buffer) != DS_OK) {
		HostDebugBreak();
	}
#else
	if (p_device->CreateSoundBuffer(&description, &m_buffer, NULL) != DS_OK) {
		DebugBreak();
	}
#endif
	void* data = NULL;
	DWORD bytes = 0;
#if LR2_PLATFORM_LAYER
	if (HostAudioBufferLock(m_buffer, 0, 0, &data, &bytes, NULL, NULL, DSBLOCK_ENTIREBUFFER) == DS_OK) {
		ClearAudioBytes(data, bytes);
		HostAudioBufferUnlock(m_buffer, data, bytes, NULL, 0);
#else
	if (m_buffer->Lock(0, 0, &data, &bytes, NULL, NULL, DSBLOCK_ENTIREBUFFER) == DS_OK) {
		ClearAudioBytes(data, bytes);
		m_buffer->Unlock(data, bytes, NULL, 0);
#endif
	}
}

// FUNCTION: LEGORACERS2 0x004f2250
CommentaryAudioStream::~CommentaryAudioStream()
{
	Stop();
#if LR2_PLATFORM_LAYER
	HostAudioBufferRelease(m_buffer);
	HostCloseFile(m_file);
#else
	m_buffer->Release();
	CloseHandle(m_file);
#endif
}

// STUB: LEGORACERS2 0x004f2270
void CommentaryAudioStream::UpdateBuffer()
{
	if (m_state == 0) {
		return;
	}
	DWORD writeCursor = 0;
	DWORD playCursor = 0;
#if LR2_PLATFORM_LAYER
	HostAudioBufferGetCurrentPosition(m_buffer, &playCursor, &writeCursor);
#else
	m_buffer->GetCurrentPosition(&playCursor, &writeCursor);
#endif
	if ((playCursor <= g_commentaryWriteCursor || g_commentaryWriteCursor + 0x2000 <= playCursor) &&
		(g_commentaryWriteCursor <= playCursor || g_commentaryWriteCursor + 0x2000 < 0x5623 ||
		 g_commentaryWriteCursor - 0x3622 <= playCursor)) {
		LegoS32 bytes = DecodePcm(m_decodeBuffer, 0x2000);
		bool silence = bytes < 1 || m_reading == 0;
		if (silence) {
			ClearAudioBytes(m_decodeBuffer, 0x2000);
			m_unk0x20 = 1;
			bytes = 0x2000;
		}
		void* first;
		void* second;
		DWORD firstBytes;
		DWORD secondBytes;
#if LR2_PLATFORM_LAYER
		HRESULT result = HostAudioBufferLock(
			m_buffer,
			g_commentaryWriteCursor,
			bytes,
			&first,
			&firstBytes,
			&second,
			&secondBytes,
			0
		);
#else
		HRESULT result = m_buffer->Lock(g_commentaryWriteCursor, bytes, &first, &firstBytes, &second, &secondBytes, 0);
#endif
		if (result == DS_OK) {
			CopyAudioBytes(first, m_decodeBuffer, firstBytes);
			g_commentaryWriteCursor += firstBytes;
			if (secondBytes != 0) {
				CopyAudioBytes(second, m_decodeBuffer + firstBytes, secondBytes);
				g_commentaryWriteCursor = secondBytes;
			}
#if LR2_PLATFORM_LAYER
			HostAudioBufferUnlock(m_buffer, first, firstBytes, second, secondBytes);
#else
			m_buffer->Unlock(first, firstBytes, second, secondBytes);
#endif
			if (g_commentaryWriteCursor >= 0x5622) {
				g_commentaryWriteCursor = 0;
			}
		}
#if LR2_PLATFORM_LAYER
		else if (!silence) {
			HostDebugBreak();
#else
		else if (!silence) {
			DebugBreak();
#endif
			return;
		}
		if (silence) {
			m_reading = 0;
		}
	}
}

// STUB: LEGORACERS2 0x004f2450
void CommentaryAudioStream::Play(LONG p_offset, DWORD p_bytes)
{
	if (p_bytes == 0xffffffff) {
#if LR2_PLATFORM_LAYER
		p_bytes = HostGetFileSize(m_file);
		if (p_bytes == 0xffffffff) {
			HostDebugBreak();
#else
		p_bytes = GetFileSize(m_file, NULL);
		if (p_bytes == INVALID_FILE_SIZE) {
			DebugBreak();
#endif
			return;
		}
	}
	m_reading = 1;
	m_unk0x20 = 0;
	m_startOffset = p_offset;
	m_byteLength = p_bytes;
#if LR2_PLATFORM_LAYER
	HostSeekFile(m_file, p_offset, e_hostSeekBegin);
#else
	SetFilePointer(m_file, p_offset, NULL, FILE_BEGIN);
#endif
	m_filePosition = p_offset;
	if (m_state != 0) {
		FinishRead();
	}
	if (m_state == 0) {
		StartRead();
	}
	UpdateBuffer();
#if LR2_PLATFORM_LAYER
	if (HostAudioBufferPlay(m_buffer, 0, 0, DSBPLAY_LOOPING) != DS_OK) {
		HostDebugBreak();
#else
	if (m_buffer->Play(0, 0, DSBPLAY_LOOPING) != DS_OK) {
		DebugBreak();
#endif
		return;
	}
	m_playing = 1;
}

// STUB: LEGORACERS2 0x004f24e0
void CommentaryAudioStream::Stop()
{
	m_playing = 0;
#if LR2_PLATFORM_LAYER
	HostAudioBufferStop(m_buffer);
#else
	m_buffer->Stop();
#endif
	void* data = NULL;
	DWORD bytes = 0;
#if LR2_PLATFORM_LAYER
	if (HostAudioBufferLock(m_buffer, 0, 0, &data, &bytes, NULL, NULL, DSBLOCK_ENTIREBUFFER) == DS_OK) {
		ClearAudioBytes(data, bytes);
		HostAudioBufferUnlock(m_buffer, data, bytes, NULL, 0);
#else
	if (m_buffer->Lock(0, 0, &data, &bytes, NULL, NULL, DSBLOCK_ENTIREBUFFER) == DS_OK) {
		ClearAudioBytes(data, bytes);
		m_buffer->Unlock(data, bytes, NULL, 0);
#endif
	}
}

// FUNCTION: LEGORACERS2 0x004f2560
void CommentaryAudioStream::SetGain(LegoFloat p_gain)
{
#if LR2_PLATFORM_LAYER
	HostAudioBufferSetVolume(m_buffer, (LONG) (((p_gain * 4.0f) - 4.0f) * 1000.0f));
#else
	m_buffer->SetVolume((LONG) (((p_gain * 4.0f) - 4.0f) * 1000.0f));
#endif
}

// FUNCTION: LEGORACERS2 0x004f2590 FOLDED
LegoU32 CommentaryAudioStream::IsReading()
{
	return m_reading;
}
