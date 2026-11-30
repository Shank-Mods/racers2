#include "frontend/preview/secondarycharacterselector.h"

#include "frontend/dialogue/npctextmanager.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "frontend/preview/secondaryselectionwidgets.h"
#include "frontend/secondary/secondarymanagerleases.h"
#include "frontend/secondary/secondarymenuinteraction.h"
#include "frontend/widgets/menuwidget.h"
#include "game/character/bodypartmanager.h"
#include "game/character/charactervisual.h"
#include "game/character/charactervisualbehavior.h"
#include "game/controller/gamecontroller.h"
#include "game/controller/gamecontrollerconfig.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/session/gamecontrollersession.h"
#include "render/core/renderer.h"
#include "render/device/displayconfig.h"
#include "scene/lighting/gamelight.h"

#include <string.h>

// GLOBAL: LEGORACERS2 0x00543f50
static const SecondarySelectionSpriteDefinition g_characterSelectorSpriteDefinitions[25] = {
	{"b0",
	 {0.0f, 0.25f, 1.0f, 1.0f},
	 {0.100000001f, 0.125f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\red_peg_tile.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000002,
	 4},
	{"b1",
	 {0.0f, 0.0f, 1.0f, 0.129999995f},
	 {0.100000001f, 0.129999995f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\red_peg_tile.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000002,
	 4},
	{"racers_logo1",
	 {0.0f, 0.0f, 0.100000001f, 0.129999995f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\LR2 Logo\\Ch Builder logo 01.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 6},
	{"racers_logo2",
	 {0.100000001f, 0.0f, 0.200000003f, 0.129999995f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\LR2 Logo\\Ch Builder logo 02.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 6},
	{"racers_logo3",
	 {0.200000003f, 0.0f, 0.300000012f, 0.129999995f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\LR2 Logo\\Ch Builder logo 03.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 6},
	{"racers_logo4",
	 {0.300000012f, 0.0f, 0.400000006f, 0.129999995f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\LR2 Logo\\Ch Builder logo 04.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 6},
	{"racers_logo5",
	 {0.400000006f, 0.0f, 0.5f, 0.129999995f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\LR2 Logo\\Ch Builder logo 05.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 6},
	{"fig0",
	 {0.0500000007f, 0.330000013f, 0.0675000027f, 0.362500012f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch top left.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
	{"fig1",
	 {0.0675000027f, 0.330000013f, 0.382499993f, 0.362500012f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch top mid.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
	{"fig2",
	 {0.382499993f, 0.330000013f, 0.400000006f, 0.362500012f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch top right.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
	{"fig3",
	 {0.0500000007f, 0.362500012f, 0.0675000027f, 0.94749999f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch left.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
	{"fig4",
	 {0.0675000027f, 0.362500012f, 0.382499993f, 0.94749999f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch middle.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
	{"fig5",
	 {0.382499993f, 0.362500012f, 0.400000006f, 0.94749999f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch right.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
	{"fig6",
	 {0.0500000007f, 0.94749999f, 0.0675000027f, 0.980000019f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch bottom left.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
	{"fig7",
	 {0.0675000027f, 0.94749999f, 0.382499993f, 0.980000019f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch bottom mid.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
	{"fig8",
	 {0.382499993f, 0.94749999f, 0.400000006f, 0.980000019f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch bottom right.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
	{"part0",
	 {0.579999983f, 0.330000013f, 0.597499967f, 0.360800028f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch top left.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
	{"part1",
	 {0.597499967f, 0.330000013f, 0.8125f, 0.360800028f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch top mid.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
	{"part2",
	 {0.8125f, 0.330000013f, 0.829999983f, 0.360800028f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch top right.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
	{"part3",
	 {0.579999983f, 0.360800028f, 0.597499967f, 0.739199996f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch left.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
	{"part4",
	 {0.597499967f, 0.360800028f, 0.8125f, 0.739199996f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch middle.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
	{"part5",
	 {0.8125f, 0.360800028f, 0.829999983f, 0.739199996f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch right.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
	{"part6",
	 {0.579999983f, 0.739199996f, 0.597499967f, 0.769999981f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch bottom left.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
	{"part7",
	 {0.597499967f, 0.739199996f, 0.8125f, 0.769999981f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch bottom mid.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
	{"part8",
	 {0.8125f, 0.739199996f, 0.829999983f, 0.769999981f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\ch bottom right.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000007,
	 0x00000000,
	 5},
};
// GLOBAL: LEGORACERS2 0x005445f4
static LegoS32 g_characterSelectorSpriteCount = 25;
// GLOBAL: LEGORACERS2 0x00544b98
static const SecondarySelectionCategoryDefinition g_characterSelectorCategories[5] = {
	{{0x00000000, 0xffffffff, 0x00000053, 0x00000001}},
	{{0x00000001, 0x00000000, 0x00000054, 0x00000001}},
	{{0x00000002, 0x00000001, 0x00000055, 0x00000001}},
	{{0x00000003, 0x00000002, 0x00000056, 0x00000001}},
	{{0x00000004, 0x00000003, 0x00000057, 0x00000000}},
};
// GLOBAL: LEGORACERS2 0x00544be8
static LegoS32 g_characterSelectorCategoryCount = 5;
struct CharacterSelectionItemDefinition {
	LegoU32 m_prefix[3];
	const LegoChar* m_texturePath;
	LegoU32 m_suffix[13];
};
DECOMP_SIZE_ASSERT(CharacterSelectionItemDefinition, 0x44);
DECOMP_STATIC_ASSERT(offsetof(CharacterSelectionItemDefinition, m_texturePath) == 0x0c);
DECOMP_STATIC_ASSERT(offsetof(CharacterSelectionItemDefinition, m_suffix) == 0x10);

// GLOBAL: LEGORACERS2 0x00544bf0
static const CharacterSelectionItemDefinition g_characterSelectorItems[34] = {
	{{0x00000000, 0x00000001, 0x00000000},
	 "Game Data\\Frontend\\Body Parts\\head_goofy.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000000, 0x00000001, 0x00000001},
	 "Game Data\\Frontend\\Body Parts\\head_sanister.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000000, 0x00000001, 0x00000002},
	 "Game Data\\Frontend\\Body Parts\\head_rock_raider.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000000, 0x00000001, 0x00000003},
	 "Game Data\\Frontend\\Body Parts\\head_man.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000000, 0x00000001, 0x00000004},
	 "Game Data\\Frontend\\Body Parts\\head_jack.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000000, 0x00000001, 0x00000005},
	 "Game Data\\Frontend\\Body Parts\\head_girl2.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000000, 0x00000001, 0x00000006},
	 "Game Data\\Frontend\\Body Parts\\head_girl1.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000000, 0x00000001, 0x00000007},
	 "Game Data\\Frontend\\Body Parts\\head_ice_queen.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000001, 0x00000002, 0x00000000},
	 "Game Data\\Frontend\\Body Parts\\hat_workman.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000001, 0x00000002, 0x00000001},
	 "Game Data\\Frontend\\Body Parts\\hat_bush.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000001, 0x00000002, 0x00000002},
	 "Game Data\\Frontend\\Body Parts\\hat_cap.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000001, 0x00000002, 0x00000003},
	 "Game Data\\Frontend\\Body Parts\\hat_fireman.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000001, 0x00000002, 0x00000004},
	 "Game Data\\Frontend\\Body Parts\\hat_helmet1.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000001, 0x00000002, 0x00000005},
	 "Game Data\\Frontend\\Body Parts\\hat_helmet2.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000001, 0x00000002, 0x00000006},
	 "Game Data\\Frontend\\Body Parts\\hat_stunt.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000001, 0x00000002, 0x00000007},
	 "Game Data\\Frontend\\Body Parts\\hat_arctic.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000002, 0x00000003, 0x00000000},
	 "Game Data\\Frontend\\Body Parts\\torso_captain_ross.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000002, 0x00000003, 0x00000001},
	 "Game Data\\Frontend\\Body Parts\\torso_girl.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000002, 0x00000003, 0x00000002},
	 "Game Data\\Frontend\\Body Parts\\torso_goofy.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000002, 0x00000003, 0x00000003},
	 "Game Data\\Frontend\\Body Parts\\torso_pilot.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000002, 0x00000003, 0x00000004},
	 "Game Data\\Frontend\\Body Parts\\torso_rock_raider.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000002, 0x00000003, 0x00000005},
	 "Game Data\\Frontend\\Body Parts\\torso_sheriff.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000002, 0x00000003, 0x00000006},
	 "Game Data\\Frontend\\Body Parts\\torso_space_ranger.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000002, 0x00000003, 0x00000007},
	 "Game Data\\Frontend\\Body Parts\\torso_workman.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000003, 0x00000004, 0x00000000},
	 "Game Data\\Frontend\\Body Parts\\legs_yellow_black.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000003, 0x00000004, 0x00000001},
	 "Game Data\\Frontend\\Body Parts\\legs_red.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000003, 0x00000004, 0x00000002},
	 "Game Data\\Frontend\\Body Parts\\legs_orange.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000003, 0x00000004, 0x00000003},
	 "Game Data\\Frontend\\Body Parts\\legs_green.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000003, 0x00000004, 0x00000004},
	 "Game Data\\Frontend\\Body Parts\\legs_grey_grey.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000003, 0x00000004, 0x00000005},
	 "Game Data\\Frontend\\Body Parts\\legs_brown.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000003, 0x00000004, 0x00000006},
	 "Game Data\\Frontend\\Body Parts\\legs_blue_black.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000003, 0x00000004, 0x00000007},
	 "Game Data\\Frontend\\Body Parts\\legs_black_grey.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000004, 0xffffffff, 0x00000000},
	 "Game Data\\Frontend\\Ch Builder Bits\\tick.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0x00000057,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000004, 0x00000000, 0x00000001},
	 "Game Data\\Frontend\\Ch Builder Bits\\cross2.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0x00000058,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
};
// GLOBAL: LEGORACERS2 0x005454f8
static LegoS32 g_characterSelectorItemCount = 34;

static void __fastcall InitializeSecondaryCharacterSelectorGrid(SecondaryCharacterSelector*, void*);
static void __fastcall ReleaseSecondaryCharacterPreview(SecondaryCharacterSelector*, void*);
static void __fastcall ReleaseSecondaryCharacterLighting(SecondaryCharacterSelector*, void*);
static void __fastcall ReleaseSecondaryCharacterCamera(SecondaryCharacterSelector*, void*);
static void __fastcall SetUpSecondaryCharacterFigure(SecondaryCharacterSelector*, void*);
static void __fastcall SetUpSecondaryCharacterLighting(SecondaryCharacterSelector*, void*);
static void __fastcall SetUpSecondaryCharacterCamera(SecondaryCharacterSelector*, void*);
static void __fastcall UpdateSecondaryCharacterPartSlide(SecondaryCharacterSelector*, void*, LegoFloat);
static void __fastcall ClipSecondaryCharacterPartPicture(SecondaryCharacterSelector*, void*, GlobalOverlaySprite*);
static void __fastcall StartSecondaryCharacterPartSlide(SecondaryCharacterSelector*, void*, LegoU32, LegoFloat);
static LegoS32 __fastcall AcceptSecondaryCharacterChoice(SecondaryCharacterSelector*, void*, const SelectionGridChoice*);
static void __fastcall ApplySecondaryCharacterPart(SecondaryCharacterSelector*, void*, const SelectionGridChoice*);
void __stdcall PlayMenuInteractionSound(LegoS32);

// The part pictures: a 0.25-wide square at x 0.58, shown through a window
// from x 0.585 to 0.825 and y 0.338 to 0.762.
static const LegoFloat g_characterPartPictureX = 0.58f;      // 0x532750
static const LegoFloat g_characterPartPictureY = 0.55f;      // 0x532758, centre
static const LegoFloat g_characterPartSlideX = 0.245f;       // 0x532754
static const LegoFloat g_characterPartWindowBottom = 0.762f; // 0x53274c

// STUB: LEGORACERS2 0x00463f40
void __fastcall LoadSecondaryCharacterSelector(void* p_object, void*, BitmapFont* p_font)
{
	SecondaryCharacterSelector* selector = (SecondaryCharacterSelector*) p_object;
	selector->m_font = p_font;
	InitializeSecondarySpriteSet(
		selector->m_spriteSet,
		NULL,
		g_characterSelectorSpriteDefinitions,
		g_characterSelectorSpriteCount
	);
	InitializeSecondaryCharacterSelectorGrid(selector, NULL);

	// Retail leaves the initial text position fields untouched. These records
	// are cleared below and positioned when their text is selected for display.
	LegoU32 textParameters[13];
	textParameters[0] = (LegoU32) selector->m_font;
	textParameters[1] = 0xffffffff;
	textParameters[4] = 0;
	textParameters[5] = 0;
	textParameters[6] = 0x3f800000;
	textParameters[7] = 0x3f800000;
	textParameters[8] = 0;
	textParameters[9] = 0;
	textParameters[10] = 0x3f36db6e;
	textParameters[11] = 0;
	textParameters[12] = 0;
	selector->m_overlayFont = selector->m_font;
	selector->m_textRecords[0] = g_globalOverlayManager.AllocateRecord(textParameters, -1);
	selector->m_textRecords[0]->SetList(6);
	selector->m_textRecords[1] = g_globalOverlayManager.AllocateRecord(textParameters, -1);
	selector->m_textRecords[1]->SetList(5);
	LegoU32 shadowColor = 0x80000000;
	selector->m_textRecords[1]->SetColor(&shadowColor);
	selector->m_textRecords[2] = g_globalOverlayManager.AllocateRecord(textParameters, -1);
	selector->m_textRecords[2]->SetList(6);
	selector->m_textRecords[3] = g_globalOverlayManager.AllocateRecord(textParameters, -1);
	selector->m_textRecords[3]->SetList(5);
	selector->m_textRecords[3]->SetColor(&shadowColor);
	textParameters[10] = 0x3f2f8af9;
	selector->m_textRecords[4] = g_globalOverlayManager.AllocateRecord(textParameters, -1);
	LegoFloat hintPosition[2] = {0.225f, 0.9f};
	selector->m_textRecords[4]->SetPosition(hintPosition, 0xffffffff);
	selector->m_textRecords[4]->SetList(6);
	selector->m_textRecords[4]->SetScale(0.685714304f);

	// The no-op array constructors in the retail path leave tiling and texture
	// coordinates untouched; the sprite's initial texture is the -1 sentinel.
	LegoU32 spriteParameters[21];
	spriteParameters[0] = 0;
	spriteParameters[1] = 0;
	spriteParameters[2] = 0x3e800000;
	spriteParameters[3] = 0x3eaaaaab;
	spriteParameters[4] = 0;
	spriteParameters[5] = 0;
	spriteParameters[6] = 0x3f800000;
	spriteParameters[7] = 0x3f800000;
	spriteParameters[10] = 0xffffffff;
	spriteParameters[11] = 0xffffffff;
	spriteParameters[16] = 0;
	spriteParameters[17] = 0;
	spriteParameters[18] = 0;
	spriteParameters[19] = 0;
	spriteParameters[20] = 0;
	selector->m_sprites[0] = g_globalOverlayManager.AllocateSprite(spriteParameters);
	selector->m_sprites[1] = g_globalOverlayManager.AllocateSprite(spriteParameters);
	selector->m_sprites[0]->SetList(6);
	selector->m_sprites[1]->SetList(6);
	selector->m_backgroundTexture =
		g_displayRenderer->CreateTextureResource("Game Data\\Frontend\\Ch Builder Bits\\red_peg_tile.tga", 0, -1, 1, 1);
	FinishSecondaryCharacterSelection(selector, NULL);
}

// Called every frame while the builder is open (secondary manager state 6).
// Returns 1 when the figure is finished (after the finishing pose, 5 s or a
// press), -1 when the player backs out of the first row, else 0.
// STUB: LEGORACERS2 0x00464240
LegoS32 __fastcall UpdateSecondaryCharacterSelection(
	void* p_object,
	void*,
	LegoU32 p_frameParameter,
	SecondaryManagerMediaState* p_input
)
{
	SecondaryCharacterSelector* selector = (SecondaryCharacterSelector*) p_object;
	SecondaryManager* secondary = (SecondaryManager*) g_gameController.m_secondaryManager;
	SecondaryManagerMediaSlot input = {0, 0, 0, 0};
	if (p_input != NULL) {
		for (LegoU32 slot = 0; slot <= 2; ++slot) {
			if (p_input->IsSlotEnabled(slot)) {
				MergeSecondaryMediaSlot(&input, NULL, p_input->GetSlot(slot));
			}
		}
	}
	MenuNavigationState* navigation = (MenuNavigationState*) secondary->m_unk0x7c;
	if (navigation != NULL) {
		navigation->ReadDirectionInput(0);
	}
	union {
		LegoU32 m_word;
		LegoFloat m_float;
	} elapsed;
	elapsed.m_word = p_frameParameter;
	UpdateSecondaryCharacterPartSlide(selector, NULL, elapsed.m_float);

	if (selector->m_state == 5) {
		selector->m_finishTime += elapsed.m_float;
		if (selector->m_finishTime <= 5.0f && (input.m_resourceChangeMask & 1) == 0) {
			return 0;
		}
		// Keep the figure: in the session's player record (+0x4c, 0x344 bytes
		// each; parts at +0x324, face flag at +0x334) and as the player's
		// saved custom figure, which the menus offer as choice 8 or 9.
		LegoU8* player = (LegoU8*) g_gameControllerSession + 0x4c + selector->m_player * 0x344;
		memcpy(player + 0x324, selector->m_parts, sizeof(selector->m_parts));
		*(LegoU32*) (player + 0x334) = selector->m_faceFlag;
		LegoU8* settings = (LegoU8*) g_gameControllerSettings;
		memcpy(settings + 0x7f6c + selector->m_player * 16, selector->m_parts, sizeof(selector->m_parts));
		*(LegoS32*) (settings + 0x7f8c + selector->m_player * 4) = selector->m_player + 8;
		return 1;
	}

	SelectionGrid* grid = &selector->m_grid;
	if (!UpdateSelectionGrid(grid, NULL, elapsed.m_float)) {
		return 0;
	}
	SelectionGridChoice choice;
	GetSelectionGridChoice(grid, NULL, (LegoU32*) &choice);
	if (selector->m_partPending != 0) {
		selector->m_partPending = 0;
		ApplySecondaryCharacterPart(selector, NULL, &choice);
	}

	enum {
		e_none,
		e_previous,
		e_next,
		e_accept,
		e_back
	};
	LegoU32 action = e_none;
	if ((input.m_resourceChangeMask & 1) != 0) {
		action = e_accept;
	}
	else if ((input.m_state & 1) != 0) {
		action = e_previous;
	}
	else if ((input.m_state & 2) != 0) {
		action = e_next;
	}
	else {
		if (navigation != NULL && navigation->m_active != 0) {
			// 1 and 2 are the arrows, 3 the centre icon.
			action = CheckSelectionGridPointer(grid, NULL, navigation);
		}
		if (action == e_none) {
			if ((input.m_resourceChangeMask & 0x202) == 0) {
				return 0;
			}
			action = e_back;
		}
	}

	LegoS32 result = 0;
	LegoS32 sound;
	switch (action) {
	case e_previous:
		if (!SelectPreviousGridEntry(grid, NULL)) {
			return 0;
		}
		StartSecondaryCharacterPartSlide(selector, NULL, 1, 0.3f);
		sound = 3;
		break;
	case e_next:
		if (!SelectNextGridEntry(grid, NULL)) {
			return 0;
		}
		StartSecondaryCharacterPartSlide(selector, NULL, 2, 0.3f);
		sound = 3;
		break;
	case e_accept:
		sound = AcceptSecondaryCharacterChoice(selector, NULL, &choice);
		if (sound == -1) {
			return 0;
		}
		break;
	default:
		sound = 2;
		if (choice.m_category == 0) {
			result = -1;
		}
		else {
			SelectParentGridCategory(grid, NULL);
			StartSecondaryCharacterPartSlide(selector, NULL, 3, 0.4f);
			--selector->m_state;
			ShowNpcHelpText(g_gameController.m_npcTextManager, NULL, 0, 2, -1.0f, selector->m_player);
		}
		break;
	}
	if (secondary->m_unk0x154[sound] != 0) {
		PlayMenuInteractionSound(sound);
	}
	return result;
}

// Opens the builder for p_player on the face row, with the player's saved
// custom figure preselected.
// STUB: LEGORACERS2 0x004644d0
void __fastcall BeginSecondaryCharacterSelection(void* p_object, void*, LegoU32 p_player)
{
	SecondaryCharacterSelector* selector = (SecondaryCharacterSelector*) p_object;
	selector->m_state = 0;
	selector->m_player = p_player;
	ShowNpcHelpText(g_gameController.m_npcTextManager, NULL, 0, 2, -1.0f, p_player);
	ShowSecondarySpriteSet(selector->m_spriteSet, NULL);
	SetUpSecondaryCharacterCamera(selector, NULL);
	SetUpSecondaryCharacterLighting(selector, NULL);
	SetUpSecondaryCharacterFigure(selector, NULL);
	ShowSelectionGrid(&selector->m_grid, NULL, selector->m_backgroundTexture, 0);
	selector->m_sprites[0]->SetVisible(1);
	selector->m_slideTime = 0.0f;
	SelectionGridChoice choice;
	GetSelectionGridChoice(&selector->m_grid, NULL, (LegoU32*) &choice);
	selector->m_partTextures[0] = choice.m_texture;
	selector->m_partTextures[1] = -1;
	selector->m_sprites[0]->SetTexture(choice.m_texture);
	UpdateSecondaryCharacterPartSlide(selector, NULL, 0.0f);

	// Two headings (string 0x396 over 0x397), each over a darker copy 0.005
	// down and right; the first is placed so both fit left of x 0.9.
	selector->m_textRecords[0]->InitializeTextByIndex(0x396, 10, 0.0f);
	selector->m_textRecords[1]->InitializeTextByIndex(0x396, 10, 0.0f);
	selector->m_textRecords[2]->InitializeTextByIndex(0x397, 10, 0.0f);
	selector->m_textRecords[3]->InitializeTextByIndex(0x397, 10, 0.0f);
	LegoFloat firstWidth = selector->m_textRecords[0]->m_measuredWidth;
	LegoFloat secondWidth = selector->m_textRecords[2]->m_measuredWidth;
	LegoFloat x = 0.9f - secondWidth + firstWidth * 0.5f;
	if (x > 0.85f) { // retail 0x570d80, 0.9 - 0.05
		x = 0.85f;
	}
	if (x < firstWidth + 0.5f) {
		x = firstWidth + 0.5f;
	}
	LegoFloat position[2];
	position[0] = x;
	position[1] = 0.009f;
	selector->m_textRecords[0]->SetPosition(position, 0xffffffff);
	position[0] = 0.005f + x;
	position[1] = 0.005f + 0.009f;
	selector->m_textRecords[1]->SetPosition(position, 0xffffffff);
	position[0] = 0.9f;
	position[1] = 0.055f;
	selector->m_textRecords[2]->SetPosition(position, 0xffffffff);
	position[0] = 0.005f + 0.9f;
	position[1] = 0.055f + 0.005f;
	selector->m_textRecords[3]->SetPosition(position, 0xffffffff);
	selector->m_textRecords[4]->InitializeText(g_gameControllerSettings->m_names[p_player].m_text, 9, 0.0f);
	selector->m_partPending = 1;
}

// STUB: LEGORACERS2 0x00464700
void __fastcall FinishSecondaryCharacterSelection(void* p_object, void*)
{
	SecondaryCharacterSelector* p_selector = (SecondaryCharacterSelector*) p_object;
	p_selector->m_state = -1;
	if (((NpcTextManager*) g_gameController.m_npcTextManager)->m_selectedIndex == 0) {
		ClearSecondaryNpcTextMode(g_gameController.m_npcTextManager, NULL, 0);
	}
	HideSecondarySpriteSet(p_selector->m_spriteSet, NULL);
	HideSecondarySelectionGrid(&p_selector->m_grid, NULL);
	ReleaseSecondaryCharacterPreview(p_selector, NULL);
	ReleaseSecondaryCharacterLighting(p_selector, NULL);
	ReleaseSecondaryCharacterCamera(p_selector, NULL);
	p_selector->m_sprites[0]->SetVisible(0);
	p_selector->m_sprites[1]->SetVisible(0);
	for (LegoS32 i = 0; i < 5; ++i) {
		p_selector->m_textRecords[i]->InitializeTextByIndex(-1, 0, 0.0f);
	}
	p_selector->m_state = -1;
}

// STUB: LEGORACERS2 0x004647c0
void __fastcall ReleaseSecondaryCharacterSelector(void* p_object, void*)
{
	SecondaryCharacterSelector* selector = (SecondaryCharacterSelector*) p_object;
	for (LegoS32 i = 4; i >= 0; --i) {
		selector->m_textRecords[i]->Release();
	}
	ReleaseSecondarySpriteSet(selector->m_spriteSet, NULL);
	ReleaseSecondarySelectionGrid(&selector->m_grid, NULL);
	selector->m_sprites[0]->Release();
	selector->m_sprites[1]->Release();
	g_displayRenderer->ReleaseTextureResourceReference(selector->m_backgroundTexture, 1);
}

// STUB: LEGORACERS2 0x00464840
static void __fastcall InitializeSecondaryCharacterSelectorGrid(SecondaryCharacterSelector* p_selector, void*)
{
	InitializeSecondarySelectionGrid(&p_selector->m_grid, NULL);
	for (LegoS32 i = 0; i < g_characterSelectorCategoryCount; ++i) {
		DefineSecondarySelectionCategory(&p_selector->m_grid, NULL, &g_characterSelectorCategories[i]);
	}
	for (LegoS32 j = 0; j < g_characterSelectorItemCount; ++j) {
		AddSecondarySelectionItem(
			&p_selector->m_grid,
			NULL,
			(const SecondarySelectionItemDefinition*) &g_characterSelectorItems[j],
			1
		);
	}
	SetSecondarySelectionGridFont(&p_selector->m_grid, NULL, p_selector->m_font);
	FinalizeSecondarySelectionGrid(&p_selector->m_grid, NULL);
}

// Takes a preview figure and dresses it: the builder offers the last eight
// parts of each list and starts on the player's saved custom figure (part 0
// where the saved one is not among them). The figure itself starts on the
// part just before each list until a part is applied.
// STUB: LEGORACERS2 0x004648c0
static void __fastcall SetUpSecondaryCharacterFigure(SecondaryCharacterSelector* p_selector, void*)
{
	if (p_selector->m_characterLease == -1) {
		p_selector->m_characterLease = AcquireMenuPreviewCharacter(
			(SecondaryManager*) g_gameController.m_secondaryManager,
			NULL,
			&p_selector->m_previewCharacter
		);
	}
	BodypartManager* parts = (BodypartManager*) g_gameController.m_bodypartManager;
	p_selector->m_partBases[0] = parts->m_torsoTextureCount - 8;
	p_selector->m_partBases[1] = parts->m_legTextureCount - 8;
	p_selector->m_partBases[2] = parts->m_headModelCount - 8;
	p_selector->m_partBases[3] = parts->m_faceTextureCount - 8;
	const LegoS32* saved =
		(const LegoS32*) ((LegoU8*) g_gameControllerSettings + 0x7f6c + p_selector->m_player * 16);
	LegoS32 head = saved[0] - p_selector->m_partBases[2];
	LegoS32 face = saved[1] - p_selector->m_partBases[3];
	LegoS32 torso = saved[2] - p_selector->m_partBases[0];
	LegoS32 legs = saved[3] - p_selector->m_partBases[1];
	if (head < 0 || head >= 8) {
		head = 0;
	}
	if (face < 0 || face >= 8) {
		face = 0;
	}
	if (torso < 0 || torso >= 8) {
		torso = 0;
	}
	if (legs < 0 || legs >= 8) {
		legs = 0;
	}
	CharacterVisual* figure = (CharacterVisual*) p_selector->m_previewCharacter;
	figure->SetHeadModel(p_selector->m_partBases[2] - 1);
	figure->SetFaceGroup(p_selector->m_partBases[3] + face);
	figure->SetFaceVariant(0);
	figure->SetTorsoTexture(p_selector->m_partBases[0] - 1, 0);
	figure->SetLegTexture(p_selector->m_partBases[1] - 1);
	SetSelectionGridDefault(&p_selector->m_grid, NULL, 0, face, 0);
	SetSelectionGridDefault(&p_selector->m_grid, NULL, 1, head, 0);
	SetSelectionGridDefault(&p_selector->m_grid, NULL, 2, torso, 0);
	SetSelectionGridDefault(&p_selector->m_grid, NULL, 3, legs, 0);
	SetCharacterVisualMode(figure, NULL, 3);
}

// STUB: LEGORACERS2 0x00464a60
static void __fastcall ReleaseSecondaryCharacterPreview(SecondaryCharacterSelector* p_selector, void*)
{
	if (p_selector->m_characterLease != -1) {
		ReleaseMenuPreviewCharacter(
			(SecondaryManager*) g_gameController.m_secondaryManager,
			NULL,
			&p_selector->m_previewCharacter,
			p_selector->m_characterLease
		);
		p_selector->m_previewCharacter = NULL;
		p_selector->m_characterLease = -1;
	}
}

// Retail keeps these at 0x570d88 (two 0x3c-byte records written by the
// start-up initializer 0x00463ca0) and normalizes the directions in place.
struct SecondaryCharacterLightSetup {
	LegoFloat m_ambient[4];
	LegoFloat m_diffuse[4];
	LegoFloat m_specular[4];
	Vector3 m_direction;
};
static const SecondaryCharacterLightSetup g_secondaryCharacterLights[2] = {
	{{0.5f, 0.5f, 0.5f, 1.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {1.0f, -1.0f, 0.0f}},
	{{0.7f, 0.7f, 0.7f, 1.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {-1.0f, 1.0f, -1.0f}},
};
// 0x570cf8 (initializer 0x00463c70): grey 0x96, opaque.
static const LegoU8 g_secondaryCharacterAmbient[4] = {0x96, 0x96, 0x96, 0xff};

// The ambient colour is set every time; the two lights only when first taken.
// STUB: LEGORACERS2 0x00464aa0
static void __fastcall SetUpSecondaryCharacterLighting(SecondaryCharacterSelector* p_selector, void*)
{
	SecondaryManager* secondary = (SecondaryManager*) g_gameController.m_secondaryManager;
	if (p_selector->m_ambientLease == -1) {
		p_selector->m_ambientLease = AcquireMenuPreviewAmbient(secondary, NULL, &p_selector->m_previewAmbient);
	}
	GameAmbientLight* ambient = (GameAmbientLight*) p_selector->m_previewAmbient;
	memcpy(ambient->m_color, g_secondaryCharacterAmbient, sizeof(ambient->m_color));
	ambient->ApplyToRenderer();
	for (LegoS32 index = 0; index < 2; ++index) {
		if (p_selector->m_lightLeases[index] != -1) {
			continue;
		}
		p_selector->m_lightLeases[index] =
			AcquireMenuPreviewLight(secondary, NULL, &p_selector->m_previewLights[index]);
		const SecondaryCharacterLightSetup& setup = g_secondaryCharacterLights[index];
		Vector3 direction = setup.m_direction;
		direction.Normalize();
		GameDirectionalLight* light = (GameDirectionalLight*) p_selector->m_previewLights[index];
		memcpy(&light->m_properties.m_ambient, setup.m_ambient, sizeof(D3DCOLORVALUE));
		memcpy(&light->m_properties.m_diffuse, setup.m_diffuse, sizeof(D3DCOLORVALUE));
		memcpy(&light->m_properties.m_specular, setup.m_specular, sizeof(D3DCOLORVALUE));
		light->m_direction = direction;
		light->m_properties.SetEnabled(1);
		light->UpdateRendererLight();
	}
}

// STUB: LEGORACERS2 0x00464bb0
static void __fastcall ReleaseSecondaryCharacterLighting(SecondaryCharacterSelector* p_selector, void*)
{
	for (LegoS32 i = 1; i >= 0; --i) {
		if (p_selector->m_lightLeases[i] != -1) {
			ReleaseMenuPreviewLight(
				(SecondaryManager*) g_gameController.m_secondaryManager,
				NULL,
				&p_selector->m_previewLights[i],
				p_selector->m_lightLeases[i]
			);
			p_selector->m_lightLeases[i] = -1;
			p_selector->m_previewLights[i] = NULL;
		}
	}
	if (p_selector->m_ambientLease != -1) {
		ReleaseMenuPreviewAmbient(
			(SecondaryManager*) g_gameController.m_secondaryManager,
			NULL,
			&p_selector->m_previewAmbient,
			p_selector->m_ambientLease
		);
		p_selector->m_ambientLease = -1;
		p_selector->m_previewAmbient = NULL;
	}
}

// fistp in the default round-to-nearest mode; only exact halves can differ.
static LegoS32 RoundCharacterBuilderPixel(LegoFloat p_value)
{
	return (LegoS32) (p_value < 0.0f ? p_value - 0.5f : p_value + 0.5f);
}

struct SecondaryCharacterCameraView {
	undefined m_prefix[0x1a4];
	LegoFloat m_fieldOfView;
};

// The figure is drawn in the left panel. Retail takes a new camera lease here
// without checking for one already held.
// STUB: LEGORACERS2 0x00464c20
static void __fastcall SetUpSecondaryCharacterCamera(SecondaryCharacterSelector* p_selector, void*)
{
	p_selector->m_cameraLease = AcquireMenuPreviewCamera(
		(SecondaryManager*) g_gameController.m_secondaryManager,
		NULL,
		&p_selector->m_previewCamera
	);
	LegoFloat width = (LegoFloat) (LegoS32) g_displayConfiguration->m_width;
	LegoFloat height = (LegoFloat) (LegoS32) g_displayConfiguration->m_height;
	LegoS32 viewportHeight = RoundCharacterBuilderPixel(height * 0.634f);
	LegoS32 viewportWidth = RoundCharacterBuilderPixel(width * 0.34f);
	LegoS32 viewportTop = RoundCharacterBuilderPixel(height * 0.338f);
	LegoS32 viewportLeft = RoundCharacterBuilderPixel(width * 0.055f);
	SetGameObjectViewport(p_selector->m_previewCamera, NULL, viewportLeft, viewportTop, viewportWidth, viewportHeight);
	((SecondaryCharacterCameraView*) p_selector->m_previewCamera)->m_fieldOfView = 47.5f;
	UpdateGameObjectRenderGeometry(p_selector->m_previewCamera, NULL);
	Vector3 eye = {-0.8f, 1.3f, 2.4f};
	Vector3 target = {0.0f, 0.5f, 0.0f};
	Vector3 up = {0.0f, 1.0f, 0.0f};
	SetGameObjectLookAt(p_selector->m_previewCamera, NULL, &eye, &target, &up);
}

// STUB: LEGORACERS2 0x00464d30
static void __fastcall ReleaseSecondaryCharacterCamera(SecondaryCharacterSelector* p_selector, void*)
{
	if (p_selector->m_cameraLease != -1) {
		ReleaseMenuPreviewCamera(
			(SecondaryManager*) g_gameController.m_secondaryManager,
			NULL,
			&p_selector->m_previewCamera,
			p_selector->m_cameraLease
		);
		p_selector->m_previewCamera = NULL;
		p_selector->m_cameraLease = -1;
	}
}

// Slides the picture of the new part in and the old one out (direction 1
// right, 2 left, 3 up, 4 down), then starts the next slide once its delay
// has passed.
// STUB: LEGORACERS2 0x00464d70
static void __fastcall UpdateSecondaryCharacterPartSlide(
	SecondaryCharacterSelector* p_selector,
	void*,
	LegoFloat p_elapsed
)
{
	LegoFloat height = (4.0f / 3.0f) * 0.25f;
	LegoFloat incoming[2];
	LegoFloat outgoing[2];
	incoming[0] = outgoing[0] = g_characterPartPictureX;
	incoming[1] = outgoing[1] = g_characterPartPictureY - height * 0.5f;
	if (p_selector->m_slideTime > p_elapsed) {
		p_selector->m_slideTime -= p_elapsed;
		LegoFloat t = p_selector->m_slideTime * p_selector->m_slideRate;
		LegoFloat rise = (g_characterPartWindowBottom - height) - (g_characterPartPictureY - height * 0.5f) + height;
		switch (p_selector->m_slideDirection) {
		case 1:
			incoming[0] = g_characterPartPictureX - t * g_characterPartSlideX;
			outgoing[0] += (1.0f - t) * g_characterPartSlideX;
			break;
		case 2:
			incoming[0] = t * g_characterPartSlideX + g_characterPartPictureX;
			outgoing[0] -= (1.0f - t) * g_characterPartSlideX;
			break;
		case 3:
			incoming[1] += rise * t;
			outgoing[1] -= (1.0f - t) * rise;
			break;
		case 4:
			incoming[1] -= rise * t;
			outgoing[1] += (1.0f - t) * rise;
			break;
		}
	}
	else {
		outgoing[0] = 0.825f; // past the window: hidden
	}
	p_selector->m_sprites[0]->SetPosition(incoming);
	p_selector->m_sprites[1]->SetPosition(outgoing);
	p_selector->m_sprites[0]->SetTexture(p_selector->m_partTextures[0]);
	p_selector->m_sprites[1]->SetTexture(p_selector->m_partTextures[1]);
	ClipSecondaryCharacterPartPicture(p_selector, NULL, p_selector->m_sprites[0]);
	ClipSecondaryCharacterPartPicture(p_selector, NULL, p_selector->m_sprites[1]);
	if (p_selector->m_slideDelay > p_elapsed) {
		p_selector->m_slideDelay -= p_elapsed;
		if (p_selector->m_slideDelay < p_elapsed) {
			p_selector->m_slideDirection = p_selector->m_pendingSlideDirection;
			p_selector->m_partTextures[1] = p_selector->m_partTextures[0];
			p_selector->m_slideTime = p_selector->m_slideDuration;
			p_selector->m_slideRate = 1.0f / p_selector->m_slideDuration;
			SelectionGridChoice choice;
			GetSelectionGridChoice(&p_selector->m_grid, NULL, (LegoU32*) &choice);
			p_selector->m_partTextures[0] = choice.m_texture;
		}
	}
}

// Crops a part picture to its window by moving its edge and its texture
// coordinates; hides it once it is wholly outside.
// STUB: LEGORACERS2 0x00464ff0
static void __fastcall ClipSecondaryCharacterPartPicture(
	SecondaryCharacterSelector*,
	void*,
	GlobalOverlaySprite* p_sprite
)
{
	LegoFloat height = (4.0f / 3.0f) * 0.25f;
	LegoFloat position[2];
	position[0] = p_sprite->m_left;
	position[1] = p_sprite->m_top;
	LegoFloat size[2];
	size[0] = 0.25f;
	size[1] = height;
	LegoFloat textureStart[2];
	textureStart[0] = 0.0f;
	textureStart[1] = 1.0f;
	LegoFloat textureEnd[2];
	textureEnd[0] = 1.0f;
	textureEnd[1] = 0.0f;
	if (position[0] < 0.585f) {
		LegoFloat cut = 0.585f - position[0];
		if (cut > 0.25f) {
			p_sprite->SetVisible(0);
			return;
		}
		textureStart[0] = cut * 4.0f;
		size[0] = (1.0f - textureStart[0]) * 0.25f;
		position[0] += cut;
	}
	else if (position[0] > 0.575f) {
		LegoFloat cut = position[0] - 0.575f;
		if (cut > 0.25f) {
			p_sprite->SetVisible(0);
			return;
		}
		textureEnd[0] = 1.0f - cut * 4.0f;
		size[0] = textureEnd[0] * 0.25f;
	}
	if (position[1] < 0.338f) {
		LegoFloat cut = 0.338f - position[1];
		if (cut > height) {
			p_sprite->SetVisible(0);
			return;
		}
		textureStart[1] = 1.0f - (1.0f / height) * cut;
		size[1] *= textureStart[1];
		position[1] += cut;
	}
	else if (position[1] > g_characterPartWindowBottom - height) {
		LegoFloat cut = position[1] - (g_characterPartWindowBottom - height);
		if (cut > height) {
			p_sprite->SetVisible(0);
			return;
		}
		textureEnd[1] = (1.0f / height) * cut;
		size[1] *= 1.0f - textureEnd[1];
	}
	p_sprite->SetPosition(position);
	p_sprite->SetSize(size);
	p_sprite->SetTextureRegion(textureStart, textureEnd, -1);
	p_sprite->SetVisible(1);
}

// The slide starts 0.1 s later; the new part is applied on the next update.
// STUB: LEGORACERS2 0x00465210
static void __fastcall StartSecondaryCharacterPartSlide(
	SecondaryCharacterSelector* p_selector,
	void*,
	LegoU32 p_direction,
	LegoFloat p_duration
)
{
	p_selector->m_slideDelay = 0.1f;
	p_selector->m_pendingSlideDirection = p_direction;
	p_selector->m_slideDuration = p_duration;
	p_selector->m_partPending = 1;
}

// Accept on the current row: on a part row the figure poses and the next row
// opens; on the last row the tick finishes (stage 5) and the cross starts
// again from the face row. Returns the menu sound to play.
// STUB: LEGORACERS2 0x00465240
static LegoS32 __fastcall AcceptSecondaryCharacterChoice(
	SecondaryCharacterSelector* p_selector,
	void*,
	const SelectionGridChoice* p_choice
)
{
	LegoS32 sound = 5;
	CharacterVisual* figure = (CharacterVisual*) p_selector->m_previewCharacter;
	const LegoChar* pose = NULL;
	LegoFloat speed = 1.0f;
	switch (p_choice->m_category) {
	case 0:
		pose = "CB_HEAD";
		break;
	case 1:
		pose = "CB_HAT";
		break;
	case 2:
		pose = "CB_TORSO";
		break;
	case 3:
		pose = "CB_LEGS";
		speed = 0.66f;
		break;
	case 4:
		if (p_choice->m_type == 0) {
			StartCharacterIdleAnimation(figure, NULL, "CB_FINISHED", 1.0f, 0);
			sound = 0;
			p_selector->m_finishTime = 0.0f;
			++p_selector->m_state;
		}
		else if (p_choice->m_type == 1) {
			sound = 2;
			SelectChildGridCategory(&p_selector->m_grid, NULL, -1);
			StartSecondaryCharacterPartSlide(p_selector, NULL, 4, 0.4f);
			SetSelectionGridDefault(&p_selector->m_grid, NULL, 4, 0, 0);
			p_selector->m_state = 0;
		}
		break;
	}
	if (pose != NULL) {
		StartCharacterIdleAnimation(figure, NULL, pose, speed, 0);
		SelectChildGridCategory(&p_selector->m_grid, NULL, -1);
		StartSecondaryCharacterPartSlide(p_selector, NULL, 4, 0.4f);
		++p_selector->m_state;
	}
	ShowNpcHelpText(g_gameController.m_npcTextManager, NULL, 0, 2, -1.0f, p_selector->m_player);
	return sound;
}

// Puts the selected part on the figure and remembers it.
// STUB: LEGORACERS2 0x004653b0
static void __fastcall ApplySecondaryCharacterPart(
	SecondaryCharacterSelector* p_selector,
	void*,
	const SelectionGridChoice* p_choice
)
{
	CharacterVisual* figure = (CharacterVisual*) p_selector->m_previewCharacter;
	LegoS32 index = (LegoS32) p_choice->m_type;
	switch (p_choice->m_category) {
	case 0: {
		LegoS32 face = p_selector->m_partBases[3] + index;
		figure->SetFaceGroup(face);
		figure->SetFaceVariant(0);
		p_selector->m_parts[1] = face;
		p_selector->m_faceFlag = index < 5;
		break;
	}
	case 1: {
		LegoS32 head = p_selector->m_partBases[2] + index;
		figure->SetHeadModel(head);
		figure->SetFaceGroup(p_selector->m_parts[1]);
		figure->SetFaceVariant(0);
		p_selector->m_parts[0] = head;
		break;
	}
	case 2: {
		LegoS32 torso = p_selector->m_partBases[0] + index;
		figure->SetTorsoTexture(torso, 0);
		p_selector->m_parts[2] = torso;
		break;
	}
	case 3: {
		LegoS32 legs = p_selector->m_partBases[1] + index;
		figure->SetLegTexture(legs);
		p_selector->m_parts[3] = legs;
		break;
	}
	}
}
