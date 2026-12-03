#include "io/files/userdatapath.h"

#include <string.h>

#if LR2_PLATFORM_LAYER
#include "platform/host/hostfile.h"
#else
#include <windows.h>

// VC6's Win32 headers do not consistently declare this optional Shell API.
extern "C" __declspec(dllimport) long WINAPI
SHGetFolderPathA(HWND p_owner, int p_folder, HANDLE p_token, DWORD p_flags, LPSTR p_path);
#endif

// FUNCTION: LEGORACERS2 0x0040a7d0
void GameController::BuildUserDataPath(LegoChar* p_path, LegoBool32 p_createDirectories)
{
#if LR2_PLATFORM_LAYER
	// Portable builds: the same folders through the host layer (Windows:
	// still SHGetFolderPathA, so the test hooks' "/savedir" applies). The
	// backslashes are the game's own; other systems' backends convert them.
	HostGetUserDocumentsPath(p_path);
	strcat(p_path, "\\Games");
	if (p_createDirectories) {
		HostCreateDirectory(p_path);
	}
	strcat(p_path, "\\LEGO Racers 2");
	if (p_createDirectories) {
		HostCreateDirectory(p_path);
	}
#else
	SHGetFolderPathA(NULL, 0x8005, NULL, 0, p_path);
	strcat(p_path, "\\Games");
	if (p_createDirectories) {
		CreateDirectory(p_path, NULL);
	}
	strcat(p_path, "\\LEGO Racers 2");
	if (p_createDirectories) {
		CreateDirectory(p_path, NULL);
	}
#endif
}
