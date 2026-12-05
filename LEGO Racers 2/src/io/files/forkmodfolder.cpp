// Fork feature "/moddir DIR": loose files override the archive (portable
// builds only; include/io/files/forkmodfolder.h, docs/modding.md). No retail
// address; in the retail-matching build this unit is empty.

#include "io/files/forkmodfolder.h"

#if LR2_PLATFORM_LAYER
#include "core/runtime/startup.h"
#include "platform/host/hostfile.h"

#include <ctype.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif

namespace
{

enum {
	e_modRootSize = 260
};

LegoBool32 s_modChecked = FALSE;
LegoChar s_modRoot[e_modRootSize];

// "/moddir DIR" (DIR may be quoted) from the full command line. On Windows
// the process's own line is used: the game lower-cases g_commandLine.
void ReadModFolderOption()
{
	s_modChecked = TRUE;
	s_modRoot[0] = '\0';
	const LegoChar* line = NULL;
#ifdef _WIN32
	line = GetCommandLineA();
#else
	line = g_commandLine;
#endif
	if (line == NULL) {
		return;
	}
	static const LegoChar s_option[] = "/moddir";
	size_t optionLength = sizeof(s_option) - 1;
	for (const LegoChar* text = line; *text != '\0'; ++text) {
		LegoBool32 match = TRUE;
		for (size_t index = 0; index < optionLength; ++index) {
			if (tolower((unsigned char) text[index]) != s_option[index]) {
				match = FALSE;
				break;
			}
		}
		if (!match || (text[optionLength] != ' ' && text[optionLength] != '\t')) {
			continue;
		}
		const LegoChar* argument = text + optionLength;
		while (*argument == ' ' || *argument == '\t') {
			++argument;
		}
		LegoChar end = ' ';
		if (*argument == '"') {
			end = '"';
			++argument;
		}
		size_t length = 0;
		while (argument[length] != '\0' && argument[length] != end && (end == '"' || argument[length] != '\t') &&
			   length + 1 < sizeof(s_modRoot)) {
			s_modRoot[length] = argument[length];
			++length;
		}
		while (length > 0 && (s_modRoot[length - 1] == '\\' || s_modRoot[length - 1] == '/')) {
			--length;
		}
		s_modRoot[length] = '\0';
		return;
	}
}

} // namespace

LegoBool32 ForkModFolderFind(const LegoChar* p_path, LegoChar* p_modPath, LegoU32 p_size)
{
	if (!s_modChecked) {
		ReadModFolderOption();
	}
	if (s_modRoot[0] == '\0' || p_path == NULL || p_path[0] == '\0') {
		return FALSE;
	}
	// Only the game's relative data paths; absolute ones (saves, the CD) stay.
	if (p_path[0] == '\\' || p_path[0] == '/' || strchr(p_path, ':') != NULL) {
		return FALSE;
	}
	while (p_path[0] == '.' && (p_path[1] == '\\' || p_path[1] == '/')) {
		p_path += 2;
	}
	size_t rootLength = strlen(s_modRoot);
	size_t pathLength = strlen(p_path);
	if (rootLength + 1 + pathLength + 1 > p_size) {
		return FALSE;
	}
	memcpy(p_modPath, s_modRoot, rootLength);
	p_modPath[rootLength] = '\\';
	memcpy(p_modPath + rootLength + 1, p_path, pathLength + 1);
	return HostPathExists(p_modPath);
}
#endif
