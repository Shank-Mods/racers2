#include "io/files/winfile.h"

#include "core/application/application.h"
#include "io/files/filemanager.h"
#include "io/files/forkmodfolder.h"

#include <string.h>

#if LR2_PLATFORM_LAYER
#include "platform/host/hostclock.h"

// Portable builds: opens with the host layer and, like retail, waits half a
// second and tries again while another process holds a lock on the file.
static HostFile* OpenHostFileRetrying(const LegoChar* p_path, LegoS32 p_mode)
{
	LegoS32 status;
	HostFile* file = HostOpenFile(p_path, p_mode, &status);
	while (file == NULL && status == e_hostFileLocked) {
		HostSleep(500);
		file = HostOpenFile(p_path, p_mode, &status);
	}
	return file;
}
#endif

BOOL __stdcall ReadCompressedData(LPVOID p_buffer, DWORD p_bytes, DWORD p_offset, DWORD p_flags);

// GLOBAL: LEGORACERS2 0x00549b58
LegoBool32 g_checkArchiveRedirect = TRUE;

// FUNCTION: LEGORACERS2 0x004a21b0
WinFile::WinFile(LPCSTR p_path, LegoS32 p_mode, BOOL* p_result)
{
	m_handle = NULL;
	m_cachedSize = (DWORD) -1;
	m_archiveOffset = 0;
	m_position = 0;
	m_unk0x10 = (DWORD) -1;
	m_compressed = FALSE;
	Open(p_path, p_mode, p_result);
}

// STUB: LEGORACERS2 0x004a21f0
void WinFile::Open(LPCSTR p_path, LegoS32 p_mode, BOOL* p_result)
{
	BOOL result = FALSE;
	FileManager* manager;
	BOOL found;

	switch (p_mode) {
	case 0:
#if LR2_PLATFORM_LAYER
	{
		// Fork feature "/moddir DIR" (not retail): a loose file in DIR
		// overrides the archive (io/files/forkmodfolder.h).
		LegoChar modPath[512];
		if (ForkModFolderFind(p_path, modPath, sizeof(modPath))) {
			result = OpenPath(modPath);
			break;
		}
	}
#endif
		manager = GetFileManager();
		if (!manager->FindArchiveEntry(p_path, &found, this)) {
			result = OpenPath(p_path);
			if (result) {
				FileManager* files = GetFileManager();
				files->RegisterFileForReading(p_path, this);
			}
		}
		else {
			result = found;
		}
		break;
	case 1:
		result = CreateAlways(p_path);
		break;
	case 2:
		result = OpenOrCreate(p_path);
		break;
	case 3:
		result = OpenAppend(p_path);
		break;
	}

	if (p_result != NULL) {
		*p_result = result;
	}
}

// FUNCTION: LEGORACERS2 0x004a2290
BOOL WinFile::Read(LPVOID p_buffer, DWORD p_bytes, DWORD p_flags)
{
	return GetFileManager()->Read(this, p_buffer, p_bytes, p_flags);
}

// FUNCTION: LEGORACERS2 0x004a22b0
void WinFile::CloseManaged()
{
	GetFileManager()->Close(this);
}

// FUNCTION: LEGORACERS2 0x004a22c0
DWORD WinFile::GetManagedSize()
{
	return GetFileManager()->GetSize(this);
}

// FUNCTION: LEGORACERS2 0x004a22d0
WinFile::~WinFile()
{
	CloseManaged();
}

// FUNCTION: LEGORACERS2 0x004a22e0
DWORD WinFile::SeekManagedCurrent(LONG p_offset)
{
	return GetFileManager()->SeekCurrent(this, p_offset);
}

// FUNCTION: LEGORACERS2 0x004a2300
BOOL ManagedPathExists(LPCSTR p_path)
{
	return GetFileManager()->Exists(p_path);
}

// STUB: LEGORACERS2 0x004a4570
BOOL WinFile::OpenPath(LPCSTR p_path)
{
	LPCSTR openPath = p_path;
	if (g_checkArchiveRedirect) {
		if (!GetApplication()->IsDevelopmentMode() && _stricmp("GameData.dat", p_path) == 0) {
			m_compressed = TRUE;
			openPath = "GameData.gtc";
			g_checkArchiveRedirect = FALSE;
		}
	}

#if LR2_PLATFORM_LAYER
	LegoS32 status;
	m_handle = HostOpenFile(openPath, e_hostFileRead, &status);
	while (m_handle == NULL && status == e_hostFileLocked) {
		HostSleep(500);
		// Retail retries the originally requested name, even after the GTC redirect.
		m_handle = HostOpenFile(p_path, e_hostFileRead, &status);
	}
	return m_handle != NULL;
#else
	m_handle = CreateFile(
		openPath,
		GENERIC_READ,
		FILE_SHARE_READ,
		NULL,
		OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
		NULL
	);
	while (m_handle == INVALID_HANDLE_VALUE && GetLastError() == ERROR_LOCK_VIOLATION) {
		Sleep(500);
		// Retail retries the originally requested name, even after the GTC redirect.
		m_handle = CreateFile(
			p_path,
			GENERIC_READ,
			FILE_SHARE_READ,
			NULL,
			OPEN_EXISTING,
			FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
			NULL
		);
	}
	return m_handle != INVALID_HANDLE_VALUE;
#endif
}

// FUNCTION: LEGORACERS2 0x004a4620
BOOL WinFile::CreateAlways(LPCSTR p_path)
{
#if LR2_PLATFORM_LAYER
	m_handle = OpenHostFileRetrying(p_path, e_hostFileCreateAlways);
	return m_handle != NULL;
#else
	m_handle = CreateFile(p_path, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	while (m_handle == INVALID_HANDLE_VALUE && GetLastError() == ERROR_LOCK_VIOLATION) {
		Sleep(500);
		m_handle =
			CreateFile(p_path, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	}
	return m_handle != INVALID_HANDLE_VALUE;
#endif
}

// FUNCTION: LEGORACERS2 0x004a46a0
BOOL WinFile::OpenOrCreate(LPCSTR p_path)
{
#if LR2_PLATFORM_LAYER
	m_handle = OpenHostFileRetrying(p_path, e_hostFileOpenAlways);
	return m_handle != NULL;
#else
	m_handle = CreateFile(p_path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	while (m_handle == INVALID_HANDLE_VALUE && GetLastError() == ERROR_LOCK_VIOLATION) {
		Sleep(500);
		m_handle = CreateFile(p_path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	}
	return m_handle != INVALID_HANDLE_VALUE;
#endif
}

// FUNCTION: LEGORACERS2 0x004a4720
DWORD WinFile::SeekEnd()
{
#if LR2_PLATFORM_LAYER
	DWORD position = HostSeekFile(m_handle, 0, e_hostSeekEnd);
#else
	DWORD position = SetFilePointer(m_handle, 0, NULL, FILE_END);
#endif
	if (position == (DWORD) -1) {
		return 0;
	}
	return position;
}

// FUNCTION: LEGORACERS2 0x004a4740
DWORD WinFile::SeekBounded(LONG p_offset)
{
	LONG size = GetManagedSize();
	if (p_offset < -size) {
		p_offset = -size;
	}
	if (p_offset > size) {
		p_offset = size;
	}
	DWORD position;
#if LR2_PLATFORM_LAYER
	if (p_offset >= 0) {
		position = HostSeekFile(m_handle, p_offset, e_hostSeekBegin);
	}
	else {
		position = HostSeekFile(m_handle, p_offset, e_hostSeekEnd);
	}
#else
	if (p_offset >= 0) {
		position = SetFilePointer(m_handle, p_offset, NULL, FILE_BEGIN);
	}
	else {
		position = SetFilePointer(m_handle, p_offset, NULL, FILE_END);
	}
#endif
	if (position == (DWORD) -1) {
		return 0;
	}
	return position;
}

// FUNCTION: LEGORACERS2 0x004a4790
DWORD WinFile::SeekCurrent(LONG p_offset)
{
#if LR2_PLATFORM_LAYER
	DWORD position = HostSeekFile(m_handle, p_offset, e_hostSeekCurrent);
#else
	DWORD position = SetFilePointer(m_handle, p_offset, NULL, FILE_CURRENT);
#endif
	if (position == (DWORD) -1) {
		return 0;
	}
	return position;
}

// FUNCTION: LEGORACERS2 0x004a47b0
BOOL WinFile::OpenAppend(LPCSTR p_path)
{
	if (!OpenOrCreate(p_path)) {
		return FALSE;
	}
	if (m_handle != NULL) {
		SeekEnd();
	}
	return TRUE;
}

// STUB: LEGORACERS2 0x004a4a90
BOOL WinFile::ReadAt(LPVOID p_buffer, DWORD p_bytes, DWORD p_offset, DWORD p_flags)
{
	if (m_compressed) {
		ReadCompressedData(p_buffer, p_bytes, p_offset, p_flags);
		return TRUE;
	}
	return ReadExact(p_buffer, p_bytes, p_offset, p_flags);
}

// FUNCTION: LEGORACERS2 0x004a4ac0
BOOL WinFile::ReadExact(LPVOID p_buffer, DWORD p_bytes, DWORD p_unk1, DWORD p_unk2)
{
#if LR2_PLATFORM_LAYER
	LegoU32 bytesRead;
	if (!HostReadFile(m_handle, p_buffer, p_bytes, &bytesRead)) {
		return FALSE;
	}
#else
	DWORD bytesRead;
	if (!ReadFile(m_handle, p_buffer, p_bytes, &bytesRead, NULL)) {
		return FALSE;
	}
#endif
	return bytesRead == p_bytes;
}

// FUNCTION: LEGORACERS2 0x004a4b00
BOOL WinFile::WriteExact(LPCVOID p_buffer, DWORD p_bytes)
{
#if LR2_PLATFORM_LAYER
	LegoU32 bytesWritten;
	if (!HostWriteFile(m_handle, p_buffer, p_bytes, &bytesWritten)) {
		return FALSE;
	}
#else
	DWORD bytesWritten;
	if (!WriteFile(m_handle, p_buffer, p_bytes, &bytesWritten, NULL)) {
		return FALSE;
	}
#endif
	return bytesWritten == p_bytes;
}

// FUNCTION: LEGORACERS2 0x004a4b40
DWORD WinFile::GetSize()
{
#if LR2_PLATFORM_LAYER
	DWORD size = HostGetFileSize(m_handle);
	if (size == 0xffffffff) {
#else
	DWORD size = GetFileSize(m_handle, NULL);
	if (size == INVALID_FILE_SIZE) {
#endif
		size = 0;
	}
	return size;
}

// FUNCTION: LEGORACERS2 0x004a4b60
void WinFile::Close()
{
#if LR2_PLATFORM_LAYER
	// A closed host file is NULL, the value a new WinFile starts with.
	if (m_handle != NULL) {
		HostCloseFile(m_handle);
	}
	m_handle = NULL;
#else
	if (m_handle != INVALID_HANDLE_VALUE) {
		CloseHandle(m_handle);
	}
	m_handle = INVALID_HANDLE_VALUE;
#endif
}
