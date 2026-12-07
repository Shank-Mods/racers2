#include "core/application/application.h"

#include "core/strings/charbuffer128.h"
#include "io/files/filemanager.h"
#include "io/files/userdatapath.h"
#include "io/files/winfile.h"

#include <stdlib.h>
#include <string.h>
#include <windows.h>

#if LR2_PLATFORM_LAYER
#include "platform/host/hostfile.h"
#endif
#if LR2_SWAP_ON_LOAD
#include "io/files/filebyteorder.h"
#endif

struct DisplayConfigRecord {
	LegoU32 m_marker;
	ApplicationDisplaySettings m_display;
};

DECOMP_SIZE_ASSERT(DisplayConfigRecord, 0x10);

// GLOBAL: LEGORACERS2 0x00549788
const LegoChar* g_savedGamesDirectory = "Saved Games";

// GLOBAL: LEGORACERS2 0x0054978c
const LegoChar* g_displayConfigFilename = "LR2.cfg";

// GLOBAL: LEGORACERS2 0x00578640
static LegoU8 g_savedDisplayConfigInitialized = 0;

// GLOBAL: LEGORACERS2 0x00578760
static DisplayConfigRecord g_savedDisplayConfig;

static void OnSavedDisplayConfigExit();

// FUNCTION: LEGORACERS2 0x0040ec90 FOLDED
ApplicationDisplaySettings* Application::GetDisplaySettings()
{
	return &m_display;
}

// FUNCTION: LEGORACERS2 0x0049a6a0 FOLDED
LegoU32 Application::GetUnknownFlag()
{
	return m_unk0x10;
}

// STUB: LEGORACERS2 0x0049b5d0
void Application::LoadDisplayConfig()
{
	m_display.m_width = 640;
	m_display.m_height = 480;
	m_display.m_bitDepth = 16;
	GetFileManager()->SetFlags(1, TRUE);

	CharBuffer128 path;
	g_gameController.BuildUserDataPath(path.m_data, FALSE);
	strcat(path.m_data, "\\");
	strcat(path.m_data, g_savedGamesDirectory);
	strcat(path.m_data, "\\");
	strcat(path.m_data, g_displayConfigFilename);

	if (ManagedPathExists(path.m_data)) {
		WinFile file(path.m_data, 0, NULL);
		if (file.GetManagedSize() == sizeof(DisplayConfigRecord)) {
			DisplayConfigRecord record;
			record.m_display.m_width = 640;
			record.m_display.m_height = 480;
			record.m_display.m_bitDepth = 32;
			file.Read(&record, sizeof(record), 1);
			file.CloseManaged();
#if LR2_SWAP_ON_LOAD
			SwapDisplayConfigRecord(&record);
#endif
			if (record.m_marker == 0xc0f1c0f1) {
				m_display = record.m_display;
			}
		}
	}
	GetFileManager()->SetFlags(1, FALSE);
}

// FUNCTION: LEGORACERS2 0x0049b780
void Application::SaveDisplayConfig()
{
	GetFileManager()->SetFlags(1, TRUE);
	CharBuffer128 path;
	g_gameController.BuildUserDataPath(path.m_data, FALSE);
	strcat(path.m_data, "\\");
	strcat(path.m_data, g_savedGamesDirectory);
#if LR2_PLATFORM_LAYER
	HostCreateDirectory(path.m_data);
#else
	CreateDirectory(path.m_data, NULL);
#endif
	strcat(path.m_data, "\\");
	strcat(path.m_data, g_displayConfigFilename);

	if ((g_savedDisplayConfigInitialized & 1) == 0) {
		g_savedDisplayConfigInitialized |= 1;
		g_savedDisplayConfig.m_display.m_width = 640;
		g_savedDisplayConfig.m_display.m_height = 480;
		g_savedDisplayConfig.m_display.m_bitDepth = 32;
		atexit(OnSavedDisplayConfigExit);
	}
	g_savedDisplayConfig.m_marker = 0xc0f1c0f1;
	g_savedDisplayConfig.m_display = m_display;
	WinFile file(path.m_data, 1, NULL);
#if LR2_SWAP_ON_LOAD
	// The file stays little-endian: write a converted copy.
	DisplayConfigRecord fileRecord = g_savedDisplayConfig;
	SwapDisplayConfigRecord(&fileRecord);
	file.WriteExact(&fileRecord, sizeof(fileRecord));
#else
	file.WriteExact(&g_savedDisplayConfig, sizeof(g_savedDisplayConfig));
#endif
	file.CloseManaged();
	GetFileManager()->SetFlags(1, FALSE);
}

// Retail 0x0049b930: bare RET. The linker folds it with the other empty exit
// callbacks; reccmp/folded-functions.csv verifies the shared body.
// FUNCTION: LEGORACERS2 0x0049b930 FOLDED
static void OnSavedDisplayConfigExit()
{
}

// Retail: mov dword ptr [ecx + 0x68], 0 ; ret. The linker can fold it with
// STRMBASE's CBaseRenderer::SignalTimerFired (same bytes).
// FUNCTION: LEGORACERS2 0x0049c460 FOLDED
void __fastcall FUN_0049c460(void* p_this, void*)
{
	*(LegoU32*) ((LegoU8*) p_this + 0x68) = 0;
}
