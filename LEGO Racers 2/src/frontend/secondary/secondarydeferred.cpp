#include "frontend/secondary/secondarydeferred.h"

#include "core/debug/diagnostics.h"

#include <windows.h>

// Deliberate first-menu milestone boundaries. These entries do not implement
// retail behavior. Startup loads and cleanup live in the actual selector units;
// these branches require a later user choice, race/session action or disconnect.
static inline void FailDeferredSecondaryPath(const LegoChar* p_name)
{
	ReportFatalError("Unfinished post-menu operation: %s", p_name);
	ExitProcess(1);
}

// BattleManager::RestartBattle (0x00406930) is in game/modes/battlemanager.cpp.

// StartSecondarySessionRace (0x0040e870) is in game/race/racemanager.cpp.

