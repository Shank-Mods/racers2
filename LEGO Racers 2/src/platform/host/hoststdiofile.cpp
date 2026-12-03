// Host layer: files through the C library (docs/platform-layer.md), for every
// backend but Windows. The POSIX backend also turns the game's backslashes
// into slashes and finds files whatever the case of their names (the data
// files' names do not always match the case the game asks for).
#include "platform/host/hostfile.h"

#if LR2_PLATFORM_LAYER && !LR2_HOST_WIN32

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if LR2_HOST_POSIX
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

// Converts a game path into this system's form in p_out (HOST_MAX_PATH).
static void HostResolvePath(const LegoChar* p_path, LegoChar* p_out)
{
	size_t length = strlen(p_path);
	if (length >= HOST_MAX_PATH) {
		length = HOST_MAX_PATH - 1;
	}
	for (size_t i = 0; i < length; ++i) {
		p_out[i] = p_path[i] == '\\' ? '/' : p_path[i];
	}
	p_out[length] = '\0';

#if LR2_HOST_POSIX
	struct stat info;
	if (stat(p_out, &info) == 0) {
		return;
	}
	// Not found as written: rebuild it one name at a time, taking each from
	// its folder's listing when only the case differs. Names that are not
	// there at all are kept (a file or folder about to be created).
	LegoChar resolved[HOST_MAX_PATH];
	size_t used = 0;
	const LegoChar* cursor = p_out;
	if (*cursor == '/') {
		resolved[used++] = '/';
		++cursor;
	}
	resolved[used] = '\0';
	while (*cursor != '\0') {
		const LegoChar* end = strchr(cursor, '/');
		size_t nameLength = end != NULL ? (size_t) (end - cursor) : strlen(cursor);
		LegoChar name[HOST_MAX_PATH];
		memcpy(name, cursor, nameLength);
		name[nameLength] = '\0';

		if (nameLength != 0 && strcmp(name, ".") != 0 && strcmp(name, "..") != 0) {
			DIR* folder = opendir(used != 0 ? resolved : ".");
			if (folder != NULL) {
				struct dirent* entry;
				while ((entry = readdir(folder)) != NULL) {
					if (strcasecmp(entry->d_name, name) == 0) {
						strncpy(name, entry->d_name, sizeof(name) - 1);
						name[sizeof(name) - 1] = '\0';
						nameLength = strlen(name);
						break;
					}
				}
				closedir(folder);
			}
		}
		if (used + nameLength + 2 > sizeof(resolved)) {
			return; // too long: leave the plain conversion
		}
		memcpy(resolved + used, name, nameLength);
		used += nameLength;
		if (end != NULL) {
			resolved[used++] = '/';
		}
		resolved[used] = '\0';
		cursor = end != NULL ? end + 1 : cursor + nameLength;
	}
	strcpy(p_out, resolved);
#endif
}

HostFile* HostOpenFile(const LegoChar* p_path, LegoS32 p_mode, LegoS32* p_status)
{
	LegoChar path[HOST_MAX_PATH];
	HostResolvePath(p_path, path);
	FILE* file = NULL;
	switch (p_mode) {
	case e_hostFileRead:
	case e_hostFileReadExclusive:
		file = fopen(path, "rb");
		break;
	case e_hostFileCreateAlways:
		file = fopen(path, "w+b");
		break;
	case e_hostFileOpenAlways:
		file = fopen(path, "r+b");
		if (file == NULL) {
			file = fopen(path, "w+b");
		}
		break;
	}
	if (p_status != NULL) {
		*p_status = file != NULL ? e_hostFileOk : e_hostFileFailed;
	}
	return (HostFile*) file;
}

void HostCloseFile(HostFile* p_file)
{
	if (p_file != NULL) {
		fclose((FILE*) p_file);
	}
}

LegoBool32 HostReadFile(HostFile* p_file, void* p_buffer, LegoU32 p_bytes, LegoU32* p_done)
{
	FILE* file = (FILE*) p_file;
	size_t done = fread(p_buffer, 1, p_bytes, file);
	*p_done = (LegoU32) done;
	return done == p_bytes || !ferror(file);
}

LegoBool32 HostWriteFile(HostFile* p_file, const void* p_buffer, LegoU32 p_bytes, LegoU32* p_done)
{
	FILE* file = (FILE*) p_file;
	// A stream opened for update needs a seek between reading and writing.
	fseek(file, 0, SEEK_CUR);
	size_t done = fwrite(p_buffer, 1, p_bytes, file);
	*p_done = (LegoU32) done;
	fflush(file);
	return done == p_bytes;
}

LegoU32 HostSeekFile(HostFile* p_file, LegoS32 p_offset, LegoS32 p_origin)
{
	FILE* file = (FILE*) p_file;
	int origin = p_origin == e_hostSeekEnd ? SEEK_END : p_origin == e_hostSeekCurrent ? SEEK_CUR : SEEK_SET;
	if (fseek(file, p_offset, origin) != 0) {
		return 0xffffffff;
	}
	return (LegoU32) ftell(file);
}

LegoU32 HostGetFileSize(HostFile* p_file)
{
	FILE* file = (FILE*) p_file;
	long position = ftell(file);
	if (position < 0 || fseek(file, 0, SEEK_END) != 0) {
		return 0xffffffff;
	}
	long size = ftell(file);
	fseek(file, position, SEEK_SET);
	return size < 0 ? 0xffffffff : (LegoU32) size;
}

LegoBool32 HostPathExists(const LegoChar* p_path)
{
	LegoChar path[HOST_MAX_PATH];
	HostResolvePath(p_path, path);
#if LR2_HOST_POSIX
	struct stat info;
	return stat(path, &info) == 0;
#else
	FILE* file = fopen(path, "rb");
	if (file == NULL) {
		return FALSE;
	}
	fclose(file);
	return TRUE;
#endif
}

void HostCreateDirectory(const LegoChar* p_path)
{
#if LR2_HOST_POSIX
	LegoChar path[HOST_MAX_PATH];
	HostResolvePath(p_path, path);
	mkdir(path, 0755);
#else
	(void) p_path; // the generic backend has no folders to make
#endif
}

LegoS32 HostGetDriveKind(const LegoChar* p_path)
{
	(void) p_path;
	return e_hostDriveFixed;
}

// Copies p_first and p_second (either may be NULL) into p_path, cut to fit.
static void HostJoinPath(LegoChar* p_path, const LegoChar* p_first, const LegoChar* p_second)
{
	p_path[0] = '\0';
	if (p_first != NULL) {
		strncat(p_path, p_first, HOST_MAX_PATH - 1);
	}
	if (p_second != NULL) {
		strncat(p_path, p_second, HOST_MAX_PATH - 1 - strlen(p_path));
	}
}

void HostGetUserDocumentsPath(LegoChar* p_path)
{
	const LegoChar* folder = getenv("LR2_USER_DIR");
	if (folder != NULL && folder[0] != '\0') {
		HostJoinPath(p_path, folder, NULL);
		return;
	}
#if LR2_HOST_POSIX
	const LegoChar* home = getenv("HOME");
#if defined(__APPLE__)
	if (home != NULL) {
		HostJoinPath(p_path, home, "/Library/Application Support");
		return;
	}
#else
	const LegoChar* data = getenv("XDG_DATA_HOME");
	if (data != NULL && data[0] == '/') {
		HostJoinPath(p_path, data, NULL);
		return;
	}
	if (home != NULL) {
		LegoChar local[HOST_MAX_PATH];
		HostJoinPath(local, home, "/.local");
		mkdir(local, 0755);
		HostJoinPath(p_path, home, "/.local/share");
		mkdir(p_path, 0755);
		return;
	}
#endif
#endif
	HostJoinPath(p_path, ".", NULL);
}

LegoU32 HostGetTempPath(LegoChar* p_path, LegoU32 p_size)
{
	const LegoChar* folder = NULL;
#if LR2_HOST_POSIX
	folder = getenv("TMPDIR");
	if (folder == NULL || folder[0] == '\0') {
		folder = "/tmp";
	}
#else
	folder = ".";
#endif
	size_t length = strlen(folder);
	if (length + 2 > p_size) {
		return 0;
	}
	memcpy(p_path, folder, length);
	if (length == 0 || p_path[length - 1] != '/') {
		p_path[length++] = '/';
	}
	p_path[length] = '\0';
	return (LegoU32) length;
}

#endif // LR2_PLATFORM_LAYER && !LR2_HOST_WIN32
