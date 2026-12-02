#include "game/controller/gamecontrollerinitialization.h"


// GLOBAL: LEGORACERS2 0x0053e3c4
const LegoChar g_gameLanguageSuffixes[9][4] = {"dan", "dut", "bri", "ame", "fre", "ger", "ita", "spa", "swe"};

// Built by its own start-up routine (marker in core/runtime/staticinitializers.h).
// GLOBAL: LEGORACERS2 0x0055dfe0
CharBuffer128 g_gameLocalizationPath = CharBuffer128("Game Data\\Text\\Lego Strings");
