#include "game/state/gamepreferences.h"

#include "core/strings/charbuffer128.h"
#include "io/files/userdatapath.h"
#include "render/capture/screenshot.h"

#include <string.h>

#if LR2_PLATFORM_LAYER
// Portable builds: the registry through the host settings store
// (docs/platform-layer.md, stage 2).
#include "platform/host/hostsettings.h"
#endif

// STUB: LEGORACERS2 0x0040a540
LegoBool32 GameController::AccessGameLanguagePreference(LegoU32 p_write, LegoS32* p_language)
{
#if LR2_PLATFORM_LAYER
	LegoBool32 result = FALSE;
	LegoBool32 existed = FALSE;
	HostSettings* key = HostOpenSettings(e_hostSettingsUser, "Software\\LEGO media\\games\\LEGO Racers 2", &existed);
	if (p_write == 0) {
		if (existed) {
			LegoU32 value;
			if (HostReadSettingNumber(key, "Language", &value)) {
				LegoS32 language = (LegoS32) value;
				*p_language = language;
				if (language >= 0 && language < 9) {
					result = TRUE;
				}
			}
		}
	}
	else if (*p_language >= 0 && *p_language < 9) {
		HostWriteSettingNumber(key, "Language", (LegoU32) *p_language);
		result = TRUE;
	}
	HostCloseSettings(key);
	return result;
#else
	LegoBool32 result = FALSE;
	HKEY key = NULL;
	DWORD disposition = 0;
	RegCreateKeyEx(
		HKEY_CURRENT_USER,
		"Software\\LEGO media\\games\\LEGO Racers 2",
		0,
		NULL,
		0,
		KEY_ALL_ACCESS,
		NULL,
		&key,
		&disposition
	);
	if (p_write == 0) {
		if (disposition == REG_OPENED_EXISTING_KEY) {
			DWORD size = 4;
			LegoS32 language;
			if (RegQueryValueEx(key, "Language", NULL, NULL, (BYTE*) &language, &size) == ERROR_SUCCESS) {
				*p_language = language;
				if (language >= 0 && language < 9) {
					result = TRUE;
				}
			}
		}
	}
	else if (*p_language >= 0 && *p_language < 9) {
		RegSetValueEx(key, "Language", 0, REG_DWORD, (const BYTE*) p_language, 4);
		result = TRUE;
	}
	RegCloseKey(key);
	return result;
#endif
}

// FUNCTION: LEGORACERS2 0x0040a760
void GameController::ConfigureGameScreenshotDirectory()
{
	CharBuffer128 directory;
	BuildUserDataPath(directory.m_data, TRUE);
	strcat(directory.m_data, "\\Photos");
	SetScreenshotDirectory(&directory);
}
