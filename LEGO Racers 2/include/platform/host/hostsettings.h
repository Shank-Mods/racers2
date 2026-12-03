#ifndef LR2_HOSTSETTINGS_H
#define LR2_HOSTSETTINGS_H

// Host layer: the settings store (docs/platform-layer.md, stage 2).
// Replaces the registry calls (RegCreateKeyEx, RegQueryValueEx,
// RegSetValueEx, RegCloseKey). Retail keeps three groups there:
//
//   user     Software\LEGO media\games\LEGO Racers 2          Language
//   machine  SOFTWARE\LEGO media\games\LEGO Racers 2          CDpath, moviespath
//   machine  Software\Attention To Detail\Rendering Options   Dithering, VSync, ...
//
// Backends: the registry on Windows (the same calls as retail; HKEY_CURRENT_
// USER and HKEY_LOCAL_MACHINE), or a settings file (hostsettingsfile.cpp):
// "settings.ini" in the user folder (HostGetUserDocumentsPath() +
// "\\Games\\LEGO Racers 2", next to the saves), one section per group,
// named after the registry key:
//
//   [HKCU\Software\LEGO media\games\LEGO Racers 2]
//   Language=0
//   [HKLM\SOFTWARE\LEGO media\games\LEGO Racers 2]
//   CDpath=/home/me/lr2/
//   moviespath=/home/me/lr2/
//
// Section and value names are compared without regard to case, as the
// registry does. Numbers are written in decimal. The environment variable
// LR2_SETTINGS_FILE, when set, names another file (tests, portable installs).

#include "platform/host/hostconfig.h"

struct HostSettings;

enum HostSettingsScope {
	e_hostSettingsUser = 0,    // HKEY_CURRENT_USER
	e_hostSettingsMachine = 1, // HKEY_LOCAL_MACHINE
};

// Opens a group, creating it if needed (RegCreateKeyEx with KEY_ALL_ACCESS);
// *p_existed (optional) is TRUE when it was there before. NULL on failure
// (for example: no write access to the machine settings), as retail's key
// then stays NULL. The file backend creates the section on the first write.
HostSettings* HostOpenSettings(LegoS32 p_scope, const LegoChar* p_path, LegoBool32* p_existed);
// NULL is accepted (RegCloseKey(NULL) does nothing either).
void HostCloseSettings(HostSettings* p_settings);
// A 32-bit number; FALSE when the value is missing.
LegoBool32 HostReadSettingNumber(HostSettings* p_settings, const LegoChar* p_name, LegoU32* p_value);
// A string, with its terminator, into p_buffer of *p_bytes bytes; on return
// *p_bytes is the length stored including the terminator. FALSE when the
// value is missing or does not fit (RegQueryValueEx).
LegoBool32 HostReadSettingString(
	HostSettings* p_settings,
	const LegoChar* p_name,
	LegoChar* p_buffer,
	LegoU32* p_bytes
);
void HostWriteSettingNumber(HostSettings* p_settings, const LegoChar* p_name, LegoU32 p_value);

#endif // LR2_HOSTSETTINGS_H
