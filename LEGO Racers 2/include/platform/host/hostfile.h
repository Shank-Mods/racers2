#ifndef LR2_HOSTFILE_H
#define LR2_HOSTFILE_H

// Host layer: files, folders and the user's folders (docs/platform-layer.md).
// Replaces CreateFile/ReadFile/WriteFile/SetFilePointer/GetFileSize,
// FindFirstFile, CreateDirectory, GetDriveType, GetTempPath and
// SHGetFolderPath.
//
// Paths are the game's own: relative to the installation folder, with
// backslashes ("Data\\Menus\\..."), and the file names' case does not always
// match the files. Backends for case-sensitive systems turn the separators
// round and find the file whatever its case.

#include "platform/host/hostconfig.h"

struct HostFile;

enum HostFileMode {
	// Read only; others may read too (retail: GENERIC_READ, FILE_SHARE_READ,
	// OPEN_EXISTING, sequential scan). Game data, music.
	e_hostFileRead = 0,
	// Read only; nobody else may open it (retail: share mode 0). Commentary.
	e_hostFileReadExclusive = 1,
	// Read and write, emptied or created (CREATE_ALWAYS, share mode 0).
	e_hostFileCreateAlways = 2,
	// Read and write, created if missing, kept otherwise (OPEN_ALWAYS).
	e_hostFileOpenAlways = 3,
};

enum HostFileStatus {
	e_hostFileOk = 0,
	e_hostFileFailed = 1,
	// Another process holds a lock on it (Win32 ERROR_LOCK_VIOLATION); the
	// game waits and tries again, as retail does.
	e_hostFileLocked = 2,
};

enum HostSeekOrigin {
	e_hostSeekBegin = 0,
	e_hostSeekCurrent = 1,
	e_hostSeekEnd = 2,
};

// NULL on failure; p_status (optional) says why.
HostFile* HostOpenFile(const LegoChar* p_path, LegoS32 p_mode, LegoS32* p_status);
void HostCloseFile(HostFile* p_file);
// TRUE when the call worked; *p_done is the number of bytes moved (may be
// fewer than asked at the end of the file).
LegoBool32 HostReadFile(HostFile* p_file, void* p_buffer, LegoU32 p_bytes, LegoU32* p_done);
LegoBool32 HostWriteFile(HostFile* p_file, const void* p_buffer, LegoU32 p_bytes, LegoU32* p_done);
// New position from the start, or 0xffffffff on failure (SetFilePointer).
LegoU32 HostSeekFile(HostFile* p_file, LegoS32 p_offset, LegoS32 p_origin);
// Size in bytes, or 0xffffffff on failure (GetFileSize).
LegoU32 HostGetFileSize(HostFile* p_file);

// TRUE when a file or folder of that name exists (FindFirstFile).
LegoBool32 HostPathExists(const LegoChar* p_path);
// Makes one folder; fine if it exists already (CreateDirectory).
void HostCreateDirectory(const LegoChar* p_path);

// What kind of drive a path is on, numbered as GetPathDriveKind returns it
// to the game: 0 removable, 1 fixed, 2 network, 3 RAM disk, 4 CD/DVD,
// 5 unknown. NULL: the current folder's drive. Systems without drive
// letters answer 1.
enum HostDriveKind {
	e_hostDriveRemovable = 0,
	e_hostDriveFixed = 1,
	e_hostDriveRemote = 2,
	e_hostDriveRamDisk = 3,
	e_hostDriveOptical = 4,
	e_hostDriveUnknown = 5,
};
LegoS32 HostGetDriveKind(const LegoChar* p_path);

// The user's documents folder, without a trailing separator; the game
// adds "\\Games\\LEGO Racers 2" (SHGetFolderPath CSIDL_PERSONAL with
// CSIDL_FLAG_CREATE). Windows: Documents. Elsewhere: $LR2_USER_DIR if set,
// else the XDG data folder (~/.local/share) or ~/Library/Application Support.
// p_path holds at least HOST_MAX_PATH characters.
void HostGetUserDocumentsPath(LegoChar* p_path);

// The folder for temporary files, with a trailing separator; returns its
// length, 0 on failure (GetTempPath).
LegoU32 HostGetTempPath(LegoChar* p_path, LegoU32 p_size);

#endif // LR2_HOSTFILE_H
