#include "core/debug/forktesthooks.h"
#include "core/runtime/gameentry.h"

#if LR2_PLATFORM_LAYER && !defined(_WIN32)
#include <string.h>

// Portable builds off Windows (docs/platform-layer.md, stage 2): a C main
// that joins the arguments into one command line, as Windows hands it to
// WinMain (the game lower-cases and searches it in place). The fork's test
// hooks are Windows-only for now.
int main(int p_argumentCount, char** p_arguments)
{
	static char commandLine[1024];
	size_t used = 0;
	for (int index = 1; index < p_argumentCount; ++index) {
		size_t length = strlen(p_arguments[index]);
		if (used + length + 2 > sizeof(commandLine)) {
			break;
		}
		if (used != 0) {
			commandLine[used++] = ' ';
		}
		memcpy(commandLine + used, p_arguments[index], length);
		used += length;
	}
	commandLine[used] = '\0';
	return RunGameInstance(NULL, NULL, commandLine, 1);
}
#else
// Adapter for the recovered retail entry path at 0x004c3040.
int WINAPI WinMain(HINSTANCE p_instance, HINSTANCE p_previous, LPSTR p_commandLine, int p_showCommand)
{
	ForkTestHooksStartup(); // fork test options (/testlog, /capture, ...), core/debug/forktesthooks.h
	return RunGameInstance(p_instance, p_previous, p_commandLine, p_showCommand);
}
#endif
