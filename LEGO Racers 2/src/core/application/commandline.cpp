#include "core/application/commandline.h"

#include "core/runtime/startup.h"

#include <stdlib.h>
#include <string.h>

// FUNCTION: LEGORACERS2 0x004b49e0
LegoChar* FUN_004b49e0(LegoChar* p_text, LegoChar* p_search)
{
#if LR2_PLATFORM_LAYER
	// Fork fix (not retail; the matching build keeps retail's code below):
	// retail copies at most 256 characters with strncpy, which leaves no
	// terminator when the command line is longer, and then lower-cases and
	// searches past the copy into the stack. Retail's own command lines are
	// short; the test tools' are not (a long /inputscript path): the modern
	// build's stack check stopped the game (0xc0000409) in stage 7b. Here
	// the copies are as long as the texts.
	size_t textLength = strlen(p_text) + 1;
	size_t searchLength = strlen(p_search) + 1;
	LegoChar* copies = (LegoChar*) malloc(textLength + searchLength);
	if (copies == NULL) {
		return NULL;
	}
	memcpy(copies, p_text, textLength);
	memcpy(copies + textLength, p_search, searchLength);
	_strlwr(copies);
	_strlwr(copies + textLength);
	LegoChar* found = strstr(copies, copies + textLength);
	LegoChar* result = found != NULL ? p_text + (found - copies) : NULL;
	free(copies);
	return result;
#else
	LegoChar textCopy[256];
	LegoChar searchCopy[256];
	LegoChar* p_found;

	strncpy(textCopy, p_text, sizeof(textCopy));
	strncpy(searchCopy, p_search, sizeof(searchCopy));
	_strlwr(textCopy);
	_strlwr(searchCopy);
	p_found = strstr(textCopy, searchCopy);
	if (p_found == NULL) {
		return NULL;
	}

	return p_text + (p_found - textCopy);
#endif
}

// FUNCTION: LEGORACERS2 0x004b4a60
LegoBool32 FUN_004b4a60(LegoChar* p_search)
{
	return FUN_004b49e0(g_commandLine, p_search) != NULL;
}

// FUNCTION: LEGORACERS2 0x004b4a80
LegoBool32 FUN_004b4a80(LegoChar* p_search, LegoChar* p_output, LegoS32 p_outputLength)
{
	LegoChar* p_commandEnd = g_commandLine + strlen(g_commandLine);
	LegoChar* p_outputBuffer = p_output;
	LegoChar* p_value;
	LegoBool32 quoted;
	LegoS32 outputLength;
	LegoS32 outputLimit;

	outputLength = 0;
	quoted = FALSE;
	p_value = FUN_004b49e0(g_commandLine, p_search);
	if (p_value == NULL) {
		return FALSE;
	}

	p_value += strlen(p_search);
	if (p_value < p_commandEnd) {
		if (*p_value == ' ') {
			++p_value;
		}
		if (*p_value == '"') {
			++p_value;
			quoted = TRUE;
		}

		if (p_value < p_commandEnd) {
			outputLimit = p_outputLength - 1;
			while (TRUE) {
				if (outputLength >= outputLimit) {
					break;
				}

				LegoChar character = *p_value;
				if (character == '"') {
					quoted = !quoted;
				}
				if (!quoted && (character == ' ' || character == '"')) {
					break;
				}

				p_outputBuffer[outputLength++] = character;
				++p_value;
				if (p_value < p_commandEnd) {
					continue;
				}
				break;
			}
		}
	}

	p_outputBuffer[outputLength] = '\0';
	return TRUE;
}

// FUNCTION: LEGORACERS2 0x004b4b30
LegoS32 FUN_004b4b30(LegoChar* p_search)
{
	LegoU8 value[16];
	LegoU8* p_value;

	p_value = value;
	if (FUN_004b4a80(p_search, (LegoChar*) value, sizeof(value))) {
		do {
			if (*p_value >= '0' && *p_value <= '9') {
				break;
			}
			++p_value;
		} while (p_value < value + sizeof(value) - 1);

		return atol((LegoChar*) p_value);
	}
	return 0;
}
