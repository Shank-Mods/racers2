#ifndef LR2_FORKMODFOLDER_H
#define LR2_FORKMODFOLDER_H

#include "types.h"

// Fork feature, not in retail: "/moddir DIR" on the command line makes the
// game read a loose file DIR\<path> instead of the archive's <path>, and
// lets mods add files the archive does not have (docs/modding.md). Portable
// builds only (LR2_PLATFORM_LAYER): the retail-matching build is unchanged;
// it loads mods through a rebuilt archive (tools/modding/lr2mod.py pack).

#if LR2_PLATFORM_LAYER
// TRUE when "/moddir" is given and DIR has a file for this game path (a
// relative path such as "Game Data\Text\Lego Strings.bri"); its full path
// goes to p_modPath.
LegoBool32 ForkModFolderFind(const LegoChar* p_path, LegoChar* p_modPath, LegoU32 p_size);
#endif

#endif // LR2_FORKMODFOLDER_H
