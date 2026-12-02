#include "frontend/preview/secondarycarselector.h"

#include "frontend/dialogue/npctextmanager.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "frontend/preview/cardisplay.h"
#include "frontend/preview/cardisplaybrick.h"
#include "frontend/preview/characterselectionposition.h"
#include "frontend/preview/secondaryselectionwidgets.h"
#include "frontend/preview/selectiongrid.h"
#include "frontend/secondary/secondarybrickresources.h"
#include "frontend/secondary/secondarymanager.h"
#include "frontend/secondary/secondarymanagerleases.h"
#include "frontend/secondary/secondarymenuinteraction.h"
#include "frontend/widgets/menuwidget.h"
#include "game/character/bodypartmanager.h"
#include "game/character/characterpartpreset.h"
#include "game/character/charactervisual.h"
#include "game/character/charactervisualbehavior.h"
#include "game/controller/gamecontroller.h"
#include "game/controller/gamecontrollerconfig.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/session/gamecontrollersession.h"
#include "io/files/winfile.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "render/core/renderer.h"
#include "render/device/displayconfig.h"
#include "render/models/modelresourcecache.h"
#include "render/models/modelresourceloading.h"
#include "scene/lighting/gamelight.h"

#include <math.h>
#include <new.h>
#include <stdio.h>
#include <string.h>

extern LegoChar g_carDisplayModelPathStorage[14][128];
extern Vector3 g_characterBuilderPositionOffset;

// A cell of the builder's collision grid, or a size in cells.
struct SecondaryBuilderCell {
	LegoU8 m_x, m_y, m_z, m_pad;
};
DECOMP_SIZE_ASSERT(SecondaryBuilderCell, 4);

// A brick's collision voxels, read from its .BCD file (the collision store's
// m_records). The voxels follow at +0xc (m_payloads), indexed
// (y * sizeZ + z) * sizeX + x for the unturned brick. Voxel bits: 1 solid,
// 2 studs on top, 4 open underneath.
struct SecondaryBrickVoxels {
	LegoU32 m_unk0x00;
	SecondaryBuilderCell m_anchor; // 0x04, the brick's own cell inside its box
	SecondaryBuilderCell m_size;   // 0x08
};

// The cells a brick covers: minimum x, y, z then maximum x, y, z (inclusive).
struct SecondaryBuilderBox {
	LegoS32 m_minX, m_minY, m_minZ;
	LegoS32 m_maxX, m_maxY, m_maxZ;
};

// One brick of a built car, relative to the chassis.
struct SecondaryBuiltBrick {
	Vector3 m_position;
	LegoU32 m_type;     // 0x0c, index into the brick pool
	LegoU32 m_rotation; // 0x10, quarter turns
};

// A built car as it is saved (saved.ccd, the garage and the session's player
// record). The chassis is the last brick.
struct SecondaryBuiltCar {
	LegoS32 m_brickCount;
	LegoU32 m_version;       // 0x04, always 0x13
	LegoS32 m_chassisPreset; // 0x08, index into g_characterPartPresets
	Vector3 m_minimum;       // 0x0c
	Vector3 m_maximum;       // 0x18
	SecondaryBuiltBrick m_bricks[36]; // 0x24
};
DECOMP_SIZE_ASSERT(SecondaryBuiltCar, 0x2f4);

// The brick-by-brick car builder (PS2 BrickManager).
struct SecondaryBrickBuilder : GameObject {
	LegoFloat m_cellWidth;  // 0x58, 0.4 across x and z
	LegoFloat m_cellHeight; // 0x5c, 0.16 up
	LegoU32 m_worldMask;    // 0x60
	LegoS32 m_brickCount;   // 0x64, always 36
	LegoS32 m_placedCount;  // 0x68, bricks in use (the chassis included)
	CarDisplayNameObject** m_bricks;     // 0x6c
	SecondaryBuilderCell m_cells[36];    // 0x70, each brick's cell
	LegoS32 m_heldIndex;                 // 0x100, -1 for none
	CarDisplayNameObject* m_heldBrick;   // 0x104
	GameObject* m_wheels[36];            // 0x108, 9 wheel kinds x 4 corners
	LegoS32 m_chassisIndex;              // 0x198, -1 for none
	CarDisplayNameObject* m_chassisBrick; // 0x19c
	SecondaryCarResourcePool* m_pool;     // 0x1a0
	LegoU32 m_unk0x1a4;
	SecondaryBuiltCar m_car;            // 0x1a8
	LegoU32 m_settled;                  // 0x49c, set once the car is finished
	LegoS32 m_settledCount;             // 0x4a0
	CarDisplayNameObject* m_settledBricks[36]; // 0x4a4, in the order taken off
	Vector3 m_offset;                    // 0x534, where the origin cell sits
	SecondaryBuilderCell m_originCell;   // 0x540, (5, 0, 8)
	SecondaryBuilderCell m_gridDimensions; // 0x544, (10, 27, 17)
	LegoS32 m_gridSize;                  // 0x548
	LegoU8* m_grid;                      // 0x54c, voxel bits laid out [y][z][x]
};
DECOMP_SIZE_ASSERT(SecondaryBrickBuilder, 0x550);
DECOMP_STATIC_ASSERT(offsetof(SecondaryBrickBuilder, m_heldIndex) == 0x100);
DECOMP_STATIC_ASSERT(offsetof(SecondaryBrickBuilder, m_chassisIndex) == 0x198);
DECOMP_STATIC_ASSERT(offsetof(SecondaryBrickBuilder, m_car) == 0x1a8);
DECOMP_STATIC_ASSERT(offsetof(SecondaryBrickBuilder, m_settled) == 0x49c);
DECOMP_STATIC_ASSERT(offsetof(SecondaryBrickBuilder, m_offset) == 0x534);
DECOMP_STATIC_ASSERT(offsetof(SecondaryBrickBuilder, m_grid) == 0x54c);

// The car builder (PS2 cCarBuilderManager), owned by the secondary manager
// (+0x6c). Stages: 0 the opening help text, 1 the picker, 2 placing a brick,
// 3 the finished car on show; -1 when closed.
struct SecondaryCarSelector {
	LegoU32 m_worldMask; // 0x00, -1 for every world, else one world bit
	LegoS32 m_carSet;
	LegoS32 m_unk0x08; // the stage
	LegoU32 m_player;
	LegoU32 m_flags;     // 0x10, see UpdateSecondaryCarSelection
	LegoU32 m_unk0x14;   // non-zero: backing out returns to the character builder
	LegoFloat m_timer;   // 0x18
	BitmapFont* m_font;
	SecondaryBrickBuilder* m_builder; // 0x20
	CarDisplay* m_display;            // 0x24
	LegoS32 m_prebuiltCount;          // 0x28, the world's ready-made cars
	LegoS32 m_savedCount;             // 0x2c, then the player's saved cars
	LegoS32 m_selectedCar;            // 0x30
	GameControllerItemBlock* m_cars[16];   // 0x34
	GlobalOverlayRecord* m_headings[4];    // 0x74, two headings over their shadows
	GlobalOverlayRecord* m_brickLabel;     // 0x84
	GlobalOverlayRecord* m_bricksLeftText; // 0x88
	undefined m_spriteSet[0x404];          // 0x8c
	SelectionGrid m_grid;                  // 0x490
	LegoS32 m_texture;                     // 0x279c
	LegoS32 m_cameraLeases[2];             // 0x27a0: top view, turning view
	GameObject* m_cameras[2];              // 0x27a8
	LegoFloat m_cameraAngle;               // 0x27b0
	LegoFloat m_cameraSpeed;               // 0x27b4
	void* m_ambient;                       // 0x27b8
	LegoS32 m_ambientLease;
	void* m_lights[3]; // 0x27c0
	LegoS32 m_lightLeases[3];
	void* m_character; // 0x27d8
	LegoS32 m_characterLease;
	ModelResource** m_wheelModels; // 0x27e0
};
DECOMP_SIZE_ASSERT(SecondaryCarSelector, 0x27e4);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCarSelector, m_cars) == 0x34);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCarSelector, m_spriteSet) == 0x8c);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCarSelector, m_grid) == 0x490);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCarSelector, m_texture) == 0x279c);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCarSelector, m_ambient) == 0x27b8);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCarSelector, m_character) == 0x27d8);

static void __fastcall InitializeSecondaryBrickBuilder(GameObject*, void*);
static void __fastcall ReleaseSecondaryBrickBuilder(GameObject*, void*);
static void __fastcall AllocateSecondaryBuilderGrid(SecondaryBrickBuilder*, void*);
static void __fastcall ClearSecondaryBuilderGrid(SecondaryBrickBuilder*, void*);
static void __fastcall FreeSecondaryBuilderGrid(SecondaryBrickBuilder*, void*);
static GameObject* __fastcall DestroySecondaryBrickBuilder(GameObject*, void*, LegoU32);
static LegoU32 __fastcall GetSecondaryBrickBuilderSize(GameObject*, void*);
static void __fastcall LoadSecondaryWheelModels(SecondaryCarSelector*, void*);
static void __fastcall ReleaseSecondaryWheelModels(SecondaryCarSelector*, void*);
void __fastcall BuildSecondaryCarSelectorGrid(SecondaryCarSelector*, void*);
static void InitializeSecondaryCarMenuItems();
static void InitializeSecondaryCarPanelSprites();
static void InitializeSecondaryBuilderGridDimensions();
static void InitializeSecondaryBuilderCellDimensions();
struct SecondaryBuilderTuningStartup {
	SecondaryBuilderTuningStartup()
	{
		InitializeSecondaryCarMenuItems();
		InitializeSecondaryCarPanelSprites();
		InitializeSecondaryBuilderGridDimensions();
		InitializeSecondaryBuilderCellDimensions();
	}
};
// GLOBAL: LEGORACERS2 0x005714a8
static LegoU8 g_secondaryBuilderGridDimensions[4];
// GLOBAL: LEGORACERS2 0x00571610
static LegoU8 g_secondaryBuilderCellDimensions[4];
static SecondaryBuilderTuningStartup g_secondaryBuilderTuningStartup;
struct SecondaryBrickBuilderDispatch {
	GameObjectDispatchView m_base;
	GameObjectDispatchView::Value m_getSize;
};
// GLOBAL: LEGORACERS2 0x00532930
extern const SecondaryBrickBuilderDispatch g_secondaryBrickBuilderDispatch = {
	{&DestroySecondaryBrickBuilder,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeSecondaryBrickBuilder,
	 &GameObjectBaseTrue,
	 &GameObjectBaseZeroOneArgument,
	 &ReleaseSecondaryBrickBuilder,
	 &GameObjectBaseZero,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseDrawChild,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 &GameObjectBaseNoOpOneArgument},
	&GetSecondaryBrickBuilderSize
};

// GLOBAL: LEGORACERS2 0x005461b8
static SecondarySelectionSpriteDefinition g_carSelectorSpriteDefinitions[26] = {
	{"BackBottom",
	 {0.0f, 0.25f, 1.0f, 1.0f},
	 {0.100000001f, 0.125f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\blue_peg_tile.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000002,
	 0x00000004},
	{"BackTop",
	 {0.0f, 0.0f, 1.0f, 0.129999995f},
	 {0.100000001f, 0.129999995f},
	 0xffffffff,
	 "Game Data\\Frontend\\Ch Builder Bits\\blue_peg_tile.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000002,
	 0x00000004},
	{"RacersLogo1",
	 {0.0f, 0.0f, 0.100000001f, 0.129999995f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Car Builder Bits\\LR2 Logo\\Car Builder logo 01.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000006},
	{"RacersLogo2",
	 {0.100000001f, 0.0f, 0.200000003f, 0.129999995f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Car Builder Bits\\LR2 Logo\\Car Builder logo 02.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000006},
	{"RacersLogo3",
	 {0.200000003f, 0.0f, 0.300000012f, 0.129999995f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Car Builder Bits\\LR2 Logo\\Car Builder logo 03.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000006},
	{"RacersLogo4",
	 {0.300000012f, 0.0f, 0.400000006f, 0.129999995f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Car Builder Bits\\LR2 Logo\\Car Builder logo 04.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000006},
	{"RacersLogo5",
	 {0.400000006f, 0.0f, 0.5f, 0.129999995f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Car Builder Bits\\LR2 Logo\\Car builder logo 05.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000006},
	{"BricksLeft",
	 {0.0299999993f, 0.819999993f, 0.0799999982f, 0.887000024f},
	 {0.0f, 0.0f},
	 0xffffffff,
	 "Game Data\\Frontend\\Car Builder Bits\\square brick logo.tga",
	 {0.0f, 1.0f, 1.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000006},
	{"TopDown0",
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
	{NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
	{NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
	{NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
	{NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
	{NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
	{NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
	{NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
	{NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
	{NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
	{NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
	{NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
	{NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
	{NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
	{NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
	{NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
	{NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
	{NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 {0.0f, 0.0f},
	 0x00000000,
	 NULL,
	 {0.0f, 0.0f, 0.0f, 0.0f},
	 0x00000000,
	 0x00000000,
	 0x00000000,
	 0x00000000},
};
// GLOBAL: LEGORACERS2 0x00545b70
static const SecondarySelectionCategoryDefinition g_carSelectorCategories[12] = {
	{{0x00000000, 0xffffffff, 0x00000003, 0x00000000}},
	{{0x00000001, 0x00000000, 0x00000059, 0x00000001}},
	{{0x00000009, 0x00000000, 0x00000059, 0x00000000}},
	{{0x00000002, 0x00000000, 0x0000005a, 0x00000000}},
	{{0x00000003, 0x00000002, 0x0000005b, 0x00000001}},
	{{0x00000004, 0x00000002, 0x0000005c, 0x00000001}},
	{{0x00000005, 0x00000002, 0x0000005c, 0x00000001}},
	{{0x00000006, 0x00000002, 0x0000005c, 0x00000001}},
	{{0x00000007, 0x00000002, 0x0000005d, 0x00000001}},
	{{0x00000008, 0x00000002, 0x0000005e, 0x00000001}},
	{{0x0000000a, 0xffffffff, 0x00000003, 0x00000000}},
	{{0x0000000b, 0x0000000a, 0x00000216, 0x00000001}},
};
// The first four grid records use two different pointer-bearing variants.
// Keep their true types in the contiguous retail catalogue; the grid API reads
// the shared 17-word packet only at the AddSecondarySelectionItem boundary.
struct SecondaryCarTextureItemDefinition {
	LegoU32 m_prefix[3];
	const LegoChar* m_texturePath;
	LegoU32 m_suffix[13];
};
struct SecondaryCarModelItemDefinition {
	LegoU32 m_prefix[4];
	const LegoChar* m_modelPath;
	LegoU32 m_suffix[12];
};
struct SecondaryCarItemCatalogue {
	SecondaryCarTextureItemDefinition m_chassis;
	SecondaryCarModelItemDefinition m_garage;
	SecondaryCarTextureItemDefinition m_accept;
	SecondaryCarTextureItemDefinition m_cancel;
	SecondaryCarModelItemDefinition m_carModel;
	SecondaryCarTextureItemDefinition m_categoryIcons[5];
	SecondaryCarTextureItemDefinition m_actions[3];
};
DECOMP_SIZE_ASSERT(SecondaryCarTextureItemDefinition, 0x44);
DECOMP_SIZE_ASSERT(SecondaryCarModelItemDefinition, 0x44);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCarTextureItemDefinition, m_texturePath) == 0x0c);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCarModelItemDefinition, m_modelPath) == 0x10);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCarItemCatalogue, m_garage) == 1 * 0x44);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCarItemCatalogue, m_accept) == 2 * 0x44);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCarItemCatalogue, m_cancel) == 3 * 0x44);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCarItemCatalogue, m_carModel) == 4 * 0x44);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCarItemCatalogue, m_categoryIcons) == 5 * 0x44);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCarItemCatalogue, m_actions) == 10 * 0x44);
DECOMP_SIZE_ASSERT(SecondaryCarItemCatalogue, 13 * 0x44);

// GLOBAL: LEGORACERS2 0x00545c34
static const LegoChar* g_carSelectorHeaderPaths[6] = {
	"Game Data\\Frontend\\Car Builder Bits\\Meshes for headers\\car icon.MD2",
	"Game Data\\Frontend\\Car Builder Bits\\square brick logo PC.tga",
	"Game Data\\Frontend\\Car Builder Bits\\sloped brick logo PC.tga",
	"Game Data\\Frontend\\Car Builder Bits\\weird brick logo PC.tga",
	"Game Data\\Frontend\\Car Builder Bits\\windows logo PC.tga",
	"Game Data\\Frontend\\Car Builder Bits\\trim logo PC.tga"
};

// GLOBAL: LEGORACERS2 0x00545c50
static SecondaryCarItemCatalogue g_carSelectorItems = {
	{{0x00000000, 0x00000002, 0x00000001},
	 "Game Data\\Frontend\\Car Builder Bits\\Chassis logo.tga",
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0x0000005f,
	  0xffffffff,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000000, 0x00000001, 0x00000000, 0x00000000},
	 "Game Data\\Frontend\\Car Builder Bits\\Meshes for headers\\garage.MD2",
	 {0x00000000,
	  0x00000001,
	  0x00000060,
	  0xffffffff,
	  0x3fb33333,
	  0x000000e1,
	  0x00000000,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff,
	  0xffffffff}},
	{{0x00000009, 0xffffffff, 0x00000000},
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
	{{0x00000009, 0xffffffff, 0x00000001},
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
	{{0x00000002, 0x00000003, 0x00000000, 0x00000000},
	 NULL,
	 {0x00000000,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0x00000000,
	  0x00000000}},
	{{{0x00000000, 0x00000000, 0x00000000},
	  NULL,
	  {0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000}},
	 {{0x00000000, 0x00000000, 0x00000000},
	  NULL,
	  {0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000}},
	 {{0x00000000, 0x00000000, 0x00000000},
	  NULL,
	  {0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000}},
	 {{0x00000000, 0x00000000, 0x00000000},
	  NULL,
	  {0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000}},
	 {{0x00000000, 0x00000000, 0x00000000},
	  NULL,
	  {0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000}}},
	{{{0x00000000, 0x00000000, 0x00000000},
	  NULL,
	  {0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000}},
	 {{0x00000000, 0x00000000, 0x00000000},
	  NULL,
	  {0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000}},
	 {{0x00000000, 0x00000000, 0x00000000},
	  NULL,
	  {0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000,
	   0x00000000}}}
};

extern const LegoS32 g_secondaryWorldCarStarts[5], g_secondaryWorldCarCounts[5];
static void __cdecl DefineSecondaryGridRowMarker(LegoU32, SecondarySelectionItemDefinition*);
static void __cdecl DefineSecondaryCarSelectionItem(LegoU32, LegoS32, void*, SecondarySelectionItemDefinition*);
static void __cdecl DefineSecondarySavedCarSelectionItem(LegoU32, void*, SecondarySelectionItemDefinition*);
static void __cdecl DefineSecondaryBrickSelectionItem(
	SecondaryCarResourcePool*,
	const CharBuffer128*,
	LegoS32,
	LegoS32,
	SecondarySelectionItemDefinition*
);
static LegoS32 __stdcall FindSecondaryChassisTag(const CharBuffer128*);
static LegoS32 __fastcall GetSecondaryCarPickerHelpStep(SecondaryCarSelector*, void*);

// The brick builder's own routines (PS2 BrickManager).
static void __fastcall UpdateSecondaryBrickPlacement(SecondaryBrickBuilder*, void*, LegoFloat, const SecondaryManagerMediaSlot*);
static LegoBool32 __fastcall SetSecondaryHeldBrickType(SecondaryBrickBuilder*, void*, LegoS32, LegoU32);
static LegoBool32 __fastcall TakeSecondaryBrick(SecondaryBrickBuilder*, void*, LegoS32, LegoU32);
static void __fastcall DropSecondaryHeldBrick(SecondaryBrickBuilder*, void*);
static LegoBool32 __fastcall RemoveSecondaryHeldBrick(SecondaryBrickBuilder*, void*);
static void __fastcall SelectSecondaryPlacedBrick(SecondaryBrickBuilder*, void*, LegoS32);
static void __fastcall SetSecondaryHeldBrickPosition(SecondaryBrickBuilder*, void*, const Vector3*, LegoU32);
static void __fastcall ShiftSecondaryHeldBrick(SecondaryBrickBuilder*, void*, LegoS32, LegoS32, LegoS32);
static void __fastcall TurnSecondaryHeldBrick(SecondaryBrickBuilder*, void*, LegoS32);
static void __fastcall ClearSecondaryBrickBuilder(SecondaryBrickBuilder*, void*);
static LegoS32 __fastcall GetSecondaryHeldBrickType(SecondaryBrickBuilder*, void*);
static LegoBool32 __fastcall PlaceSecondaryHeldBrick(SecondaryBrickBuilder*, void*);
static void __fastcall LiftSecondaryHeldBrick(SecondaryBrickBuilder*, void*);
static void __fastcall MoveSecondaryHeldBrick(SecondaryBrickBuilder*, void*, const Vector3*, LegoU32);
static void __fastcall UpdateSecondaryBricksBelow(SecondaryBrickBuilder*, void*, LegoU32, LegoU32, const SecondaryBuilderCell*, LegoU32);
static LegoBool32 __fastcall DoSecondaryBricksOverlap(
	SecondaryBrickBuilder*,
	void*,
	LegoU32,
	LegoU32,
	const SecondaryBuilderCell*,
	LegoU32,
	LegoU32,
	const SecondaryBuilderCell*
);
static void __fastcall GetSecondaryBrickBox(SecondaryBrickBuilder*, void*, LegoU32, LegoU32, const SecondaryBuilderCell*, SecondaryBuilderBox*);
static void __fastcall WorldToSecondaryBuilderCell(SecondaryBrickBuilder*, void*, const Vector3*, SecondaryBuilderCell*);
static void __fastcall SecondaryBuilderCellToWorld(SecondaryBrickBuilder*, void*, Vector3*, const SecondaryBuilderCell*);
static void __fastcall MarkSecondaryBrickInGrid(SecondaryBrickBuilder*, void*, LegoU32, LegoU32, const SecondaryBuilderCell*);
static void __fastcall ClearSecondaryBrickFromGrid(SecondaryBrickBuilder*, void*, LegoU32, LegoU32, const SecondaryBuilderCell*);
static LegoS32 __fastcall TestSecondaryBrickFit(SecondaryBrickBuilder*, void*, LegoU32, LegoU32, const SecondaryBuilderCell*);
static LegoS32 __fastcall FindSecondaryBrickLanding(SecondaryBrickBuilder*, void*, LegoU32, LegoU32, SecondaryBuilderCell*, LegoU32);
static LegoBool32 __fastcall IsSecondaryBrickSupported(SecondaryBrickBuilder*, void*, LegoU32, LegoU32, const SecondaryBuilderCell*);
static void __fastcall StoreSecondaryBuiltCar(SecondaryBrickBuilder*, void*, LegoU32);
static void __fastcall CalculateSecondaryBuiltCarBounds(SecondaryBrickBuilder*, void*, SecondaryBuiltCar*);
static void __fastcall SettleSecondaryBuiltCar(SecondaryBrickBuilder*, void*);
static void __cdecl TurnSecondaryBrickVoxelCell(const SecondaryBuilderCell*, SecondaryBuilderCell*, const SecondaryBuilderCell*, LegoS32);
static LegoU8* __fastcall GetSecondaryBrickVoxel(SecondaryCarCollisionStore*, void*, LegoU32, LegoU32, const SecondaryBuilderCell*);
static LegoU8 __fastcall GetSecondaryBrickVoxelBits(SecondaryCarCollisionStore*, void*, LegoU32, LegoU32, const SecondaryBuilderCell*);

static void __fastcall LoadSecondaryPrebuiltCars(SecondaryCarSelector*, void*);
static void __fastcall ClearSecondaryPrebuiltCars(SecondaryCarSelector*, void*);
static void __fastcall SaveSecondaryBuiltCar(SecondaryCarSelector*, void*, LegoS32);
static void __fastcall ReturnToSecondaryCarPicker(SecondaryCarSelector*, void*);
static void __fastcall UpdateSecondaryCarBrickItems(SecondaryCarSelector*, void*);
static void __fastcall SetUpSecondaryCarFigure(SecondaryCarSelector*, void*);
static void __fastcall ReleaseSecondaryCarFigure(SecondaryCarSelector*, void*);
static void __fastcall SetUpSecondaryCarLighting(SecondaryCarSelector*, void*);
static void __fastcall ReleaseSecondaryCarLighting(SecondaryCarSelector*, void*);
static void __fastcall SetUpSecondaryCarCameras(SecondaryCarSelector*, void*);
static void __fastcall ReleaseSecondaryCarCameras(SecondaryCarSelector*, void*);
static void __fastcall UpdateSecondaryCarCameras(SecondaryCarSelector*, void*, LegoFloat);
static void __fastcall SetSecondaryBricksLeftText(SecondaryCarSelector*, void*);
void __stdcall PlayMenuInteractionSound(LegoS32);
extern Vector3 g_characterSelectionPositionOffset;

// Where a player's state sits in the session (+0x4c, 0x344 bytes each).
static LegoU8* GetSessionPlayerRecord(LegoU32 p_player)
{
	return (LegoU8*) g_gameControllerSession + 0x4c + p_player * 0x344;
}

// The player's car for the session (player record +0x20).
static GameControllerItemBlock* GetSessionPlayerCar(LegoU32 p_player)
{
	return (GameControllerItemBlock*) (GetSessionPlayerRecord(p_player) + 0x20);
}

// The eight garage slots of each world in the saved settings.
static GameControllerItemBlock* GetSavedCar(LegoS32 p_carSet, LegoS32 p_slot)
{
	return (GameControllerItemBlock*) ((LegoU8*) g_gameControllerSettings + 0x94c +
									   (p_slot + p_carSet * 8) * sizeof(GameControllerItemBlock));
}

// GLOBAL: LEGORACERS2 0x005327d0
static const LegoU32 g_secondaryCarItemScales[38][2] = {
	{0x3f99999a, 0x00000000}, {0x3f800000, 0x3f000000}, {0x3f800000, 0x3f333333}, {0x3fb33333, 0x3e4ccccd},
	{0x3f666666, 0x00000000}, {0x3f800000, 0x00000000}, {0x3f666666, 0x3f99999a}, {0x3fa66666, 0x3f000000},
	{0x3fa66666, 0x3e4ccccd}, {0x3f800000, 0x00000000}, {0x3f800000, 0x00000000}, {0x3f800000, 0x3f19999a},
	{0x3f800000, 0x3f19999a}, {0x3f666666, 0x00000000}, {0x3f666666, 0x3fe66666}, {0x3fa66666, 0x3e4ccccd},
	{0x3fa66666, 0x3e99999a}, {0x3fa66666, 0x3ecccccd}, {0x3f800000, 0x3ecccccd}, {0x3f800000, 0x00000000},
	{0x3f8ccccd, 0x3f000000}, {0x3f8ccccd, 0x3f800000}, {0x3f800000, 0x00000000}, {0x3fb33333, 0x3e4ccccd},
	{0x3fc00000, 0x3f000000}, {0x3f99999a, 0x3e4ccccd}, {0x3f99999a, 0x00000000}, {0x3f8ccccd, 0xbe99999a},
	{0x3fc00000, 0x00000000}, {0x3f99999a, 0x3e99999a}, {0x3f99999a, 0x3ecccccd}, {0x3fa66666, 0x3f4ccccd},
	{0x3f99999a, 0x3f000000}, {0x3f8ccccd, 0xbdcccccd}, {0x3f8ccccd, 0x3e4ccccd}, {0x3f8ccccd, 0x3dcccccd},
	{0x3f800000, 0x3e99999a}, {0x3f4ccccd, 0xbecccccd},
};
// GLOBAL: LEGORACERS2 0x00546b94
static const LegoChar* g_secondaryChassisTags[41] = {
	"sandy police chassis",
	"Chassis beach bug",
	"Chassis CG4x4",
	"Chassis digger",
	"Chassis dumptruck",
	"Chassis firetruck",
	"Chassis postvan",
	"Sandy Bonus Car",
	"arctic utility chassis",
	"arctic skidoo chassis",
	"arctic buggy chassis",
	"arctic arm vehicle chassis",
	"arctic outpost chassis",
	"arctic small skidoo chassis",
	"arctic surfer",
	"arctic snow plough chassis",
	"adventures brown pickup chassis",
	"Chassis Bugatti",
	"Chassis Cattruck",
	"Chassis dino catcher",
	"chassis dino chasecar",
	"Chassis Jeep",
	"Chassis Tritruck",
	"Chassis Truck",
	"LOM buggy chassis",
	"LOM buggy2 chassis",
	"LOM buggy3 chassis",
	"LOM buggy4 chassis",
	"lom_hover chassis",
	"lom_hover2 chassis",
	"lom_hover3 chassis",
	"lom ATV chassis",
	"chill_chassis",
	"duster_chassis",
	"freeze_chassis",
	"ghost chassis",
	"lightor_chassis",
	"snake_chassis",
	"warrior_chassis",
	"Rocket Racer Chassis",
	NULL,
};

// STUB: LEGORACERS2 0x004011b0
static void __fastcall InitializeSecondaryBrickBuilder(GameObject* p_object, void*)
{
	SecondaryBrickBuilder* builder = (SecondaryBrickBuilder*) p_object;
	builder->m_pool = (SecondaryCarResourcePool*) ((SecondaryManager*) g_gameController.m_secondaryManager)->m_unk0x74;
	for (LegoS32 world = 0; world < 5; ++world) {
		if ((builder->m_worldMask & (1 << world)) != 0) {
			CharBuffer128 empty("");
			LoadSecondaryBuilderWorldMasks(
				builder->m_pool,
				NULL,
				world,
				&g_secondaryGenericBrickPath,
				&g_secondaryWorldBrickPaths[world],
				&empty
			);
		}
	}
	builder->m_placedCount = builder->m_brickCount = 0;
	builder->m_heldIndex = builder->m_chassisIndex = -1;
	builder->m_heldBrick = builder->m_chassisBrick = NULL;
	builder->m_bricks = (CarDisplayNameObject**) GetMemoryHeap()->Allocate(0x90, "lego brick array in brickmanager");
	builder->m_unk0x1a4 = 0;
	for (LegoS32 index = 0; index < 36; ++index) {
		builder->m_bricks[builder->m_brickCount++] = (CarDisplayNameObject*) CreateCarDisplayNameObject();
	}
	for (LegoS32 group = 0; group < 9; ++group) {
		for (LegoS32 item = 0; item < 4; ++item) {
			GameObject* object = CreateCarDisplayPartForModel(g_carDisplayModelPathStorage[group], 0x0e);
			builder->m_wheels[group * 4 + item] = object;
			object->m_flags |= 0x400000;
		}
	}
	AllocateSecondaryBuilderGrid(builder, NULL);
	builder->GameObject::Initialize();
}

// STUB: LEGORACERS2 0x00401420
static void __fastcall ReleaseSecondaryBrickBuilder(GameObject* p_object, void*)
{
	SecondaryBrickBuilder* builder = (SecondaryBrickBuilder*) p_object;
	builder->GameObject::Remove();
	FreeSecondaryBuilderGrid(builder, NULL);
	for (LegoS32 part = 35; part >= 0; --part) {
		DestroyCarDisplayModelObject(builder->m_wheels[part]);
	}
	for (LegoS32 name = 35; name >= 0; --name) {
		DestroyCarDisplayModelObject(builder->m_bricks[name]);
	}
	GetMemoryHeap()->Free(builder->m_bricks);
}

// Flag 8 hides a wheel; showing one again also raises flag 0x2000000. Retail
// also tests for 0x2000000 after setting flag 8, which cannot apply.
inline void HideSecondaryBuilderObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 8) {
		p_object->m_flags |= 8;
	}
}

inline void ShowSecondaryBuilderObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 0) {
		p_object->m_flags &= ~8;
		if ((p_object->m_flags & 8) == 0) {
			p_object->m_flags |= 0x2000000;
		}
	}
}

// The transform target every model object carries at +0x58.
inline CarDisplayTransformTarget* GetSecondaryBuilderTransform(GameObject* p_object)
{
	return (CarDisplayTransformTarget*) &((GameTemplateInstanceTargetView*) p_object)->m_dispatch;
}

inline const Vector3* GetSecondaryBrickPosition(CarDisplayNameObject* p_brick)
{
	return p_brick->m_transform.m_dispatch->m_getPosition(&p_brick->m_transform, NULL);
}

inline const SecondaryBrickVoxels* GetSecondaryBrickVoxelRecord(SecondaryBrickBuilder* p_builder, LegoU32 p_type)
{
	return (const SecondaryBrickVoxels*) p_builder->m_pool->m_collisionStore->m_records[p_type];
}

// Moves or turns the held brick with the player's input (PS2
// BrickManager::Update). The direction keys move it one cell across the car,
// the turn buttons turn it; it then hovers over where it would land.
// STUB: LEGORACERS2 0x00401490
static void __fastcall UpdateSecondaryBrickPlacement(
	SecondaryBrickBuilder* p_builder,
	void*,
	LegoFloat,
	const SecondaryManagerMediaSlot* p_input
)
{
	LegoS32 held = p_builder->m_heldIndex;
	if (held < 0 || held == p_builder->m_chassisIndex) {
		return;
	}

	LegoS32 dx = 0;
	LegoS32 dz = 0;
	LegoS32 turn = 0;
	LegoU32 directions = p_input->m_stateChangeMask;
	if (directions != 0) {
		if ((directions & 1) != 0) {
			dz = -1;
		}
		else if ((directions & 2) != 0) {
			dz = 1;
		}
		if ((directions & 4) != 0) {
			dx = -1;
		}
		else if ((directions & 8) != 0) {
			dx = 1;
		}
	}
	else if ((p_input->m_resourceChangeMask & 0x120) != 0) {
		turn = 1;
	}
	else if ((p_input->m_resourceChangeMask & 0x90) != 0) {
		turn = 3;
	}
	if ((turn | dz | dx) == 0) {
		return;
	}

	SecondaryBuilderCell from = p_builder->m_cells[held];
	SecondaryBuilderCell to = from;
	if ((dz | dx) != 0) {
		// Only move while the brick's cell stays on the grid.
		LegoS32 x = from.m_x + dx;
		LegoS32 z = from.m_z + dz;
		if (x >= 0 && z >= 0 && x < p_builder->m_gridDimensions.m_x && z < p_builder->m_gridDimensions.m_z) {
			to.m_x = (LegoU8) x;
			to.m_z = (LegoU8) z;
		}
	}
	LegoS32 rotation = p_builder->m_heldBrick->m_rotation + turn;
	if (rotation >= 4) {
		rotation -= 4;
	}

	// Sounds: 2 it cannot go there, 1 turned, 3 moved.
	LegoS32 sound = 2;
	if (FindSecondaryBrickLanding(p_builder, NULL, p_builder->m_heldBrick->m_brickType, rotation, &to, FALSE) >= 2) {
		LegoS32 shiftX = to.m_x - from.m_x;
		LegoS32 shiftY = to.m_y - from.m_y;
		LegoS32 shiftZ = to.m_z - from.m_z;
		ShiftSecondaryHeldBrick(p_builder, NULL, shiftX, shiftY, shiftZ);
		if (turn != 0) {
			TurnSecondaryHeldBrick(p_builder, NULL, turn);
			sound = 1;
		}
		if ((shiftZ | shiftX) != 0) {
			sound = 3;
		}
		if ((turn | shiftZ | shiftX) != 0) {
			CarDisplayNameObject* brick = p_builder->m_heldBrick;
			SecondaryBuilderCell landing = to;
			LegoS32 fit = FindSecondaryBrickLanding(p_builder, NULL, brick->m_brickType, brick->m_rotation, &landing, TRUE);
			Vector3 target;
			SecondaryBuilderCellToWorld(p_builder, NULL, &target, &landing);
			UpdateCarDisplayBrickDrop(
				p_builder->m_heldBrick,
				NULL,
				GetSecondaryBrickPosition(p_builder->m_heldBrick),
				&target,
				fit == 4
			);
		}
	}
	SecondaryManager* secondary = (SecondaryManager*) g_gameController.m_secondaryManager;
	if (secondary->m_unk0x154[sound] != 0) {
		PlayMenuInteractionSound(sound);
	}
}

// Gives the held brick another type or turn (PS2 BrickManager::SetBrickType).
// FALSE when the type is not loaded, or a chassis would replace a brick (or
// the other way round). The model is moved so that its origin stays put.
// STUB: LEGORACERS2 0x004016c0
static LegoBool32 __fastcall SetSecondaryHeldBrickType(
	SecondaryBrickBuilder* p_builder,
	void*,
	LegoS32 p_type,
	LegoU32 p_rotation
)
{
	if (p_type >= p_builder->m_pool->m_remainingEntries) {
		return FALSE;
	}
	if (IsSecondaryBrickLoaded(p_builder->m_pool, NULL, p_type) == 0) {
		return FALSE;
	}
	CarDisplayNameObject* brick = p_builder->m_heldBrick;
	void* model = FindCarDisplayModelResource((const LegoU8*) p_builder->m_pool, NULL, p_type, p_rotation);
	const SecondaryBrickResource* entry = &p_builder->m_pool->m_entries[p_type];
	if (brick == p_builder->m_chassisBrick) {
		if (entry->m_category != 0) {
			return FALSE;
		}
	}
	else if (entry->m_category == 0) {
		return FALSE;
	}
	AssignCarDisplayModelResource(brick, NULL, p_type, p_rotation, model);

	Vector3 back;
	back.m_x = brick->m_modelOrigin.m_x * -1.0f;
	back.m_y = brick->m_modelOrigin.m_y * -1.0f;
	back.m_z = brick->m_modelOrigin.m_z * -1.0f;
	TranslateCarDisplayBrick(brick, NULL, &back);
	Vector3 origin = p_builder->m_pool->m_entries[p_type].m_models[p_rotation].m_origin;
	TranslateCarDisplayBrick(brick, NULL, &origin);
	brick->m_modelOrigin = origin;
	return TRUE;
}

// Takes a free brick and makes it the held one (PS2 BrickManager::AddBrick).
// A chassis also puts its four wheels where its wheel preset says. When the
// type does not suit, the next types are tried. FALSE when every brick is used.
// STUB: LEGORACERS2 0x00401830
static LegoBool32 __fastcall TakeSecondaryBrick(SecondaryBrickBuilder* p_builder, void*, LegoS32 p_type, LegoU32 p_rotation)
{
	LegoS32 index = 0;
	CarDisplayNameObject** bricks = p_builder->m_bricks;
	for (; index < p_builder->m_brickCount; ++index, ++bricks) {
		if (((*bricks)->m_state & 0x10) == 0) {
			break;
		}
	}
	if (index >= p_builder->m_brickCount) {
		return FALSE;
	}

	if (p_builder->m_heldIndex > -1) {
		UpdateCarDisplayRemovalState(p_builder->m_heldBrick);
	}
	p_builder->m_heldIndex = index;
	p_builder->m_heldBrick = p_builder->m_bricks[index];
	PrepareCarDisplayObject(p_builder->m_heldBrick);

	if (p_builder->m_pool->m_entries[p_type].m_category == 0) {
		// A chassis: it carries the wheels.
		p_builder->m_chassisIndex = p_builder->m_heldIndex;
		p_builder->m_chassisBrick = p_builder->m_heldBrick;
		LegoS32 category;
		CharBuffer128 path = *(const CharBuffer128*) GetSecondaryBrickPath(p_builder->m_pool, NULL, p_type, &category);
		const CharacterPartPreset* preset = &g_characterPartPresets[FindSecondaryChassisTag(&path)];
		Vector3 origin = p_builder->m_pool->m_entries[p_type].m_models[p_rotation].m_origin;

		GameObject** wheels = p_builder->m_wheels;
		for (LegoS32 kind = 9; kind != 0; --kind) {
			for (LegoS32 count = 4; count != 0; --count) {
				HideSecondaryBuilderObject(*wheels);
				++wheels;
			}
		}

		if ((LegoS32) preset->m_kind <= 8) {
			LegoFloat upright[4] = {0.0f, 0.0f, 0.0f, 1.0f};
			LegoFloat turned[4] = {0.0f, 1.0f, 0.0f, 0.0f};
			for (LegoS32 corner = 0; corner < 4; ++corner) {
				// Kinds 2-8 put corner 0 at (+x, +z), 1 (-x, +z), 2 (+x, -z),
				// 3 (-x, -z); the others 0 (-x, +z), 1 (+x, +z), 2 (-x, -z),
				// 3 (+x, -z).
				LegoFloat x;
				LegoFloat z;
				LegoS32 kind = preset->m_kind;
				if (kind >= 2 && kind <= 8) {
					switch (corner) {
					case 0:
						x = preset->m_second.m_x + preset->m_first.m_x;
						z = preset->m_second.m_z + preset->m_first.m_z;
						break;
					case 2:
						x = preset->m_second.m_x + preset->m_first.m_x;
						z = preset->m_first.m_z - preset->m_second.m_z;
						break;
					case 3:
						x = preset->m_first.m_x - preset->m_second.m_x;
						z = preset->m_first.m_z - preset->m_second.m_z;
						break;
					default:
						x = preset->m_first.m_x - preset->m_second.m_x;
						z = preset->m_second.m_z + preset->m_first.m_z;
						break;
					}
				}
				else {
					switch (corner) {
					case 1:
						x = preset->m_second.m_x + preset->m_first.m_x;
						z = preset->m_second.m_z + preset->m_first.m_z;
						break;
					case 2:
						x = preset->m_first.m_x - preset->m_second.m_x;
						z = preset->m_first.m_z - preset->m_second.m_z;
						break;
					case 3:
						x = preset->m_second.m_x + preset->m_first.m_x;
						z = preset->m_first.m_z - preset->m_second.m_z;
						break;
					default:
						x = preset->m_first.m_x - preset->m_second.m_x;
						z = preset->m_second.m_z + preset->m_first.m_z;
						break;
					}
				}
				Vector3 position;
				position.m_x = origin.m_x + (x + p_builder->m_offset.m_x);
				position.m_y = origin.m_y + (preset->m_first.m_y + p_builder->m_offset.m_y);
				position.m_z = origin.m_z + (z + p_builder->m_offset.m_z);
				GameObject* wheel = p_builder->m_wheels[kind * 4 + corner];
				CarDisplayTransformTarget* target = GetSecondaryBuilderTransform(wheel);
				target->m_dispatch->m_setPosition(target, NULL, &position);
				target->m_dispatch->m_setOrientation(target, NULL, (corner & 1) != 0 ? upright : turned);
				ShowSecondaryBuilderObject(wheel);
			}
		}
	}

	// Find a type that suits this brick, wrapping round the pool.
	LegoS32 tries = 0;
	while (!SetSecondaryHeldBrickType(p_builder, NULL, p_type, p_rotation)) {
		++p_type;
		++tries;
		if (p_type >= p_builder->m_pool->m_remainingEntries) {
			p_type = 0;
		}
		if (tries > 100) {
			break;
		}
	}
	++p_builder->m_placedCount;
	return TRUE;
}

// Lets go of the held brick, leaving it where it is (PS2
// BrickManager::DeselectBrick).
// STUB: LEGORACERS2 0x00401b80
static void __fastcall DropSecondaryHeldBrick(SecondaryBrickBuilder* p_builder, void*)
{
	LegoS32 held = p_builder->m_heldIndex;
	if (held < 0) {
		return;
	}
	if (held != p_builder->m_chassisIndex) {
		StopCarDisplayBrickDrop(p_builder->m_heldBrick, NULL);
	}
	UpdateCarDisplayRemovalState(p_builder->m_heldBrick);
	p_builder->m_heldIndex = -1;
	p_builder->m_heldBrick = NULL;
}

// Takes the held brick off the car (PS2 BrickManager::RemoveBrick) and picks
// another placed one. The chassis can only go once it is the last brick.
// STUB: LEGORACERS2 0x00401bd0
static LegoBool32 __fastcall RemoveSecondaryHeldBrick(SecondaryBrickBuilder* p_builder, void*)
{
	LegoS32 held = p_builder->m_heldIndex;
	if (held < 0) {
		return FALSE;
	}
	if (held != p_builder->m_chassisIndex) {
		StopCarDisplayBrickDrop(p_builder->m_heldBrick, NULL);
	}
	else {
		if (p_builder->m_placedCount != 1) {
			return FALSE;
		}
		p_builder->m_chassisIndex = -1;
		p_builder->m_chassisBrick = NULL;
		GameObject** wheels = p_builder->m_wheels;
		for (LegoS32 kind = 9; kind != 0; --kind) {
			for (LegoS32 count = 4; count != 0; --count) {
				HideSecondaryBuilderObject(*wheels);
				++wheels;
			}
		}
	}
	MarkCarDisplayObjectForRemoval(p_builder->m_bricks[held]);
	if (--p_builder->m_placedCount == 0) {
		p_builder->m_heldIndex = -1;
		p_builder->m_heldBrick = NULL;
	}
	else {
		SelectSecondaryPlacedBrick(p_builder, NULL, -1);
	}
	return TRUE;
}

// Picks the next placed brick (p_step +1 or -1, wrapping round) that has no
// brick on top of it, and makes it the held one (PS2
// BrickManager::SelectNextBrick). A chassis is only picked out; another
// brick starts to bob where it is.
// STUB: LEGORACERS2 0x00401cb0
static void __fastcall SelectSecondaryPlacedBrick(SecondaryBrickBuilder* p_builder, void*, LegoS32 p_step)
{
	if (p_builder->m_placedCount == 0) {
		return;
	}
	LegoS32 index = p_builder->m_heldIndex;
	if (index > -1) {
		UpdateCarDisplayRemovalState(p_builder->m_heldBrick);
		if (index != p_builder->m_chassisIndex) {
			StopCarDisplayBrickDrop(p_builder->m_heldBrick, NULL);
		}
	}
	CarDisplayNameObject* brick;
	do {
		index += p_step;
		if (index >= p_builder->m_brickCount) {
			index = 0;
		}
		else if (index < 0) {
			index = p_builder->m_brickCount - 1;
		}
		brick = p_builder->m_bricks[index];
		p_builder->m_heldBrick = brick;
	} while ((brick->m_state & 0x10) == 0 || brick->m_bricksAbove > 0);
	p_builder->m_heldIndex = index;

	if (p_builder->m_pool->m_entries[brick->m_brickType].m_category == 0) {
		p_builder->m_chassisIndex = index;
		p_builder->m_chassisBrick = brick;
		HighlightCarDisplayBrick(brick, NULL);
		return;
	}
	Vector3 position = *GetSecondaryBrickPosition(brick);
	StartCarDisplayBrickDrop(p_builder->m_heldBrick, NULL, &position, &position, TRUE);
	HighlightCarDisplayBrick(p_builder->m_heldBrick, NULL);
}

// Puts the held brick at p_position (raised by its model origin when
// p_addOrigin is set) and records its cell (PS2 BrickManager::SetBrickPosition).
// STUB: LEGORACERS2 0x00401db0
static void __fastcall SetSecondaryHeldBrickPosition(
	SecondaryBrickBuilder* p_builder,
	void*,
	const Vector3* p_position,
	LegoU32 p_addOrigin
)
{
	if (p_builder->m_heldIndex < 0) {
		return;
	}
	SetCarDisplayBrickPosition(p_builder->m_heldBrick, NULL, p_position);
	if (p_addOrigin != 0) {
		TranslateCarDisplayBrick(p_builder->m_heldBrick, NULL, &p_builder->m_heldBrick->m_modelOrigin);
	}
	WorldToSecondaryBuilderCell(p_builder, NULL, p_position, &p_builder->m_cells[p_builder->m_heldIndex]);
}

// Moves the held brick by whole cells (not the chassis).
// STUB: LEGORACERS2 0x00401e00
static void __fastcall ShiftSecondaryHeldBrick(SecondaryBrickBuilder* p_builder, void*, LegoS32 p_x, LegoS32 p_y, LegoS32 p_z)
{
	LegoS32 held = p_builder->m_heldIndex;
	if (held < 0 || held == p_builder->m_chassisIndex) {
		return;
	}
	Vector3 delta;
	delta.m_x = p_x * p_builder->m_cellWidth;
	delta.m_y = p_y * p_builder->m_cellHeight;
	delta.m_z = p_z * p_builder->m_cellWidth;
	TranslateCarDisplayBrick(p_builder->m_heldBrick, NULL, &delta);
	p_builder->m_cells[p_builder->m_heldIndex].m_x += (LegoU8) p_x;
	p_builder->m_cells[p_builder->m_heldIndex].m_y += (LegoU8) p_y;
	p_builder->m_cells[p_builder->m_heldIndex].m_z += (LegoU8) p_z;
}

// Turns the held brick by p_turns quarter turns (not the chassis).
// STUB: LEGORACERS2 0x00401e90
static void __fastcall TurnSecondaryHeldBrick(SecondaryBrickBuilder* p_builder, void*, LegoS32 p_turns)
{
	LegoS32 held = p_builder->m_heldIndex;
	if (held < 0 || held == p_builder->m_chassisIndex) {
		return;
	}
	CarDisplayNameObject* brick = p_builder->m_heldBrick;
	LegoS32 rotation = brick->m_rotation + p_turns;
	if (rotation < 0) {
		rotation += 4;
	}
	if (rotation > 3) {
		rotation -= 4;
	}
	SetSecondaryHeldBrickType(p_builder, NULL, brick->m_brickType, rotation);
}

// Takes every placed brick off the car and empties the builder (PS2
// BrickManager::ClearBrickManager). Called whenever the car builder closes.
// STUB: LEGORACERS2 0x00401ee0
static void __fastcall ClearSecondaryBrickBuilder(SecondaryBrickBuilder* p_builder, void*)
{
	for (LegoS32 index = 0; index < 36; ++index) {
		CarDisplayNameObject* brick = p_builder->m_bricks[index];
		if ((brick->m_state & 0x10) != 0) {
			MarkCarDisplayObjectForRemoval(brick);
			--p_builder->m_placedCount;
		}
	}
	for (LegoS32 part = 0; part < 36; ++part) {
		GameObject* object = p_builder->m_wheels[part];
		if ((object->m_flags & 8) != 8) {
			object->m_flags |= 8;
		}
	}
	ClearSecondaryBuilderGrid(p_builder, NULL);
	p_builder->m_heldIndex = -1;
	p_builder->m_heldBrick = NULL;
	p_builder->m_chassisIndex = -1;
	p_builder->m_chassisBrick = NULL;
	p_builder->m_settled = 0;
}

// The type of the brick being held, -1 for none.
// FUNCTION: LEGORACERS2 0x00402050
static LegoS32 __fastcall GetSecondaryHeldBrickType(SecondaryBrickBuilder* p_builder, void*)
{
	if (p_builder->m_heldIndex < 0) {
		return -1;
	}
	return p_builder->m_heldBrick->m_brickType;
}

// STUB: LEGORACERS2 0x00402070
static void __fastcall AllocateSecondaryBuilderGrid(SecondaryBrickBuilder* p_builder, void*)
{
	p_builder->m_gridSize =
		p_builder->m_gridDimensions.m_z * p_builder->m_gridDimensions.m_y * p_builder->m_gridDimensions.m_x;
	p_builder->m_grid =
		(LegoU8*) GetMemoryHeap()->Allocate(p_builder->m_gridSize, "Voxel array for brick builder collision");
	ClearSecondaryBuilderGrid(p_builder, NULL);
}

// STUB: LEGORACERS2 0x004020c0
static void __fastcall ClearSecondaryBuilderGrid(SecondaryBrickBuilder* p_builder, void*)
{
	for (LegoS32 index = 0; index < p_builder->m_gridSize; ++index) {
		p_builder->m_grid[index] = 0;
	}
}

// STUB: LEGORACERS2 0x004020f0
static void __fastcall FreeSecondaryBuilderGrid(SecondaryBrickBuilder* p_builder, void*)
{
	GetMemoryHeap()->Free(p_builder->m_grid);
}

// Puts the held brick down where it would land (PS2 BrickManager::PlaceBrick):
// marks it in the collision grid and counts it on the bricks underneath.
// FALSE when it does not fit there. The chassis stays where it is.
// STUB: LEGORACERS2 0x00402110
static LegoBool32 __fastcall PlaceSecondaryHeldBrick(SecondaryBrickBuilder* p_builder, void*)
{
	LegoS32 held = p_builder->m_heldIndex;
	if (held < 0) {
		return FALSE;
	}
	LegoU32 type = p_builder->m_heldBrick->m_brickType;
	LegoU32 rotation = p_builder->m_heldBrick->m_rotation;
	SecondaryBuilderCell cell = p_builder->m_cells[held];
	if (held != p_builder->m_chassisIndex) {
		if (FindSecondaryBrickLanding(p_builder, NULL, type, rotation, &cell, TRUE) != 4) {
			return FALSE;
		}
		p_builder->m_cells[p_builder->m_heldIndex] = cell;
		Vector3 position;
		SecondaryBuilderCellToWorld(p_builder, NULL, &position, &cell);
		MoveSecondaryHeldBrick(p_builder, NULL, &position, TRUE);
		StopCarDisplayBrickDrop(p_builder->m_heldBrick, NULL);
	}
	MarkSecondaryBrickInGrid(p_builder, NULL, type, rotation, &cell);
	UpdateSecondaryBricksBelow(p_builder, NULL, type, rotation, &cell, TRUE);
	return TRUE;
}

// Lifts the held brick off the car again: takes it out of the collision grid
// and off the count of the bricks underneath (PS2 BrickManager::LiftBrick).
// STUB: LEGORACERS2 0x004021d0
static void __fastcall LiftSecondaryHeldBrick(SecondaryBrickBuilder* p_builder, void*)
{
	LegoS32 held = p_builder->m_heldIndex;
	if (held < 0) {
		return;
	}
	LegoU32 type = p_builder->m_heldBrick->m_brickType;
	LegoU32 rotation = p_builder->m_heldBrick->m_rotation;
	SecondaryBuilderCell cell = p_builder->m_cells[held];
	ClearSecondaryBrickFromGrid(p_builder, NULL, type, rotation, &cell);
	UpdateSecondaryBricksBelow(p_builder, NULL, type, rotation, &cell, FALSE);
}

// Moves the held brick over p_position (PS2 BrickManager::MoveBrick). Other
// than the chassis it hovers at the top of the grid and bobs down to where it
// would land; p_commit also lets it settle lower inside the grid.
// STUB: LEGORACERS2 0x00402220
static void __fastcall MoveSecondaryHeldBrick(SecondaryBrickBuilder* p_builder, void*, const Vector3* p_position, LegoU32 p_commit)
{
	LegoS32 held = p_builder->m_heldIndex;
	if (held < 0) {
		return;
	}
	Vector3 position;
	if (held == p_builder->m_chassisIndex) {
		position = *p_position;
	}
	else {
		SecondaryBuilderCell cell;
		cell.m_x = cell.m_y = cell.m_z = 0;
		WorldToSecondaryBuilderCell(p_builder, NULL, p_position, &cell);
		CarDisplayNameObject* brick = p_builder->m_heldBrick;
		FindSecondaryBrickLanding(p_builder, NULL, brick->m_brickType, brick->m_rotation, &cell, p_commit);
		SecondaryBuilderCellToWorld(p_builder, NULL, &position, &cell);
	}
	SetSecondaryHeldBrickPosition(p_builder, NULL, &position, TRUE);
	if (p_builder->m_heldBrick == p_builder->m_chassisBrick) {
		return;
	}

	SecondaryBuilderCell landing;
	landing.m_x = landing.m_y = landing.m_z = 0;
	WorldToSecondaryBuilderCell(p_builder, NULL, p_position, &landing);
	CarDisplayNameObject* brick = p_builder->m_heldBrick;
	LegoS32 fit = FindSecondaryBrickLanding(p_builder, NULL, brick->m_brickType, brick->m_rotation, &landing, TRUE);
	Vector3 target;
	SecondaryBuilderCellToWorld(p_builder, NULL, &target, &landing);
	StartCarDisplayBrickDrop(
		p_builder->m_heldBrick,
		NULL,
		GetSecondaryBrickPosition(p_builder->m_heldBrick),
		&target,
		fit == 4
	);
}

// Adds one (p_add) or takes one away from the m_bricksAbove count of each
// placed brick that this brick sits on.
// STUB: LEGORACERS2 0x00402350
static void __fastcall UpdateSecondaryBricksBelow(
	SecondaryBrickBuilder* p_builder,
	void*,
	LegoU32 p_type,
	LegoU32 p_rotation,
	const SecondaryBuilderCell* p_cell,
	LegoU32 p_add
)
{
	LegoS32 change = p_add != 0 ? 1 : -1;
	SecondaryBuilderBox box;
	GetSecondaryBrickBox(p_builder, NULL, p_type, p_rotation, p_cell, &box);
	CarDisplayNameObject** bricks = p_builder->m_bricks;
	const SecondaryBuilderCell* cells = p_builder->m_cells;
	for (LegoS32 index = 0; index < p_builder->m_brickCount; ++index, ++bricks, ++cells) {
		if (index == p_builder->m_heldIndex) {
			continue;
		}
		CarDisplayNameObject* other = *bricks;
		if ((other->m_state & 0x10) == 0) {
			continue;
		}
		LegoU32 otherType = other->m_brickType;
		LegoU32 otherRotation = other->m_rotation;
		SecondaryBuilderBox otherBox;
		GetSecondaryBrickBox(p_builder, NULL, otherType, otherRotation, cells, &otherBox);
		if (otherBox.m_minX > box.m_maxX || otherBox.m_maxX < box.m_minX || otherBox.m_minZ > box.m_maxZ ||
			otherBox.m_maxZ < box.m_minZ) {
			continue;
		}
		if (DoSecondaryBricksOverlap(p_builder, NULL, p_type, p_rotation, p_cell, otherType, otherRotation, cells)) {
			other->m_bricksAbove += change;
		}
	}
}

// The first brick's footprint seen from above: 14 cells across x by 30 along z.
// GLOBAL: LEGORACERS2 0x00553640
static LegoU8 g_secondaryBrickFootprint[30][14];

// TRUE when the two bricks' footprints, seen from above, share a cell.
// STUB: LEGORACERS2 0x00402470
static LegoBool32 __fastcall DoSecondaryBricksOverlap(
	SecondaryBrickBuilder* p_builder,
	void*,
	LegoU32 p_type,
	LegoU32 p_rotation,
	const SecondaryBuilderCell* p_cell,
	LegoU32 p_otherType,
	LegoU32 p_otherRotation,
	const SecondaryBuilderCell* p_otherCell
)
{
	SecondaryCarCollisionStore* store = p_builder->m_pool->m_collisionStore;
	memset(g_secondaryBrickFootprint, 0, sizeof(g_secondaryBrickFootprint));

	SecondaryBuilderBox box;
	GetSecondaryBrickBox(p_builder, NULL, p_type, p_rotation, p_cell, &box);
	LegoU8 sizeX = (LegoU8) (box.m_maxX - box.m_minX + 1);
	LegoU8 sizeY = (LegoU8) (box.m_maxY - box.m_minY + 1);
	LegoU8 sizeZ = (LegoU8) (box.m_maxZ - box.m_minZ + 1);
	SecondaryBuilderCell local;
	for (local.m_y = 0; local.m_y < sizeY; ++local.m_y) {
		for (local.m_z = 0; local.m_z < sizeZ; ++local.m_z) {
			for (local.m_x = 0; local.m_x < sizeX; ++local.m_x) {
				if (GetSecondaryBrickVoxelBits(store, NULL, p_type, p_rotation, &local) != 0) {
					g_secondaryBrickFootprint[box.m_minZ + local.m_z][box.m_minX + local.m_x] = 1;
				}
			}
		}
	}

	GetSecondaryBrickBox(p_builder, NULL, p_otherType, p_otherRotation, p_otherCell, &box);
	sizeX = (LegoU8) (box.m_maxX - box.m_minX + 1);
	sizeY = (LegoU8) (box.m_maxY - box.m_minY + 1);
	sizeZ = (LegoU8) (box.m_maxZ - box.m_minZ + 1);
	for (local.m_y = 0; local.m_y < sizeY; ++local.m_y) {
		for (local.m_z = 0; local.m_z < sizeZ; ++local.m_z) {
			for (local.m_x = 0; local.m_x < sizeX; ++local.m_x) {
				if (GetSecondaryBrickVoxelBits(store, NULL, p_otherType, p_otherRotation, &local) != 0 &&
					g_secondaryBrickFootprint[box.m_minZ + local.m_z][box.m_minX + local.m_x] != 0) {
					return TRUE;
				}
			}
		}
	}
	return FALSE;
}

// The cells a brick covers when its own cell is p_cell. Odd turns swap the
// x and z of its anchor and size.
// STUB: LEGORACERS2 0x00402680
static void __fastcall GetSecondaryBrickBox(
	SecondaryBrickBuilder* p_builder,
	void*,
	LegoU32 p_type,
	LegoU32 p_rotation,
	const SecondaryBuilderCell* p_cell,
	SecondaryBuilderBox* p_box
)
{
	const SecondaryBrickVoxels* record = GetSecondaryBrickVoxelRecord(p_builder, p_type);
	LegoU32 odd = p_rotation & 1;
	SecondaryBuilderCell anchor;
	if (odd != 0) {
		anchor.m_x = record->m_anchor.m_z;
		anchor.m_y = record->m_anchor.m_y;
		anchor.m_z = record->m_anchor.m_x;
	}
	else {
		anchor = record->m_anchor;
	}
	SecondaryBuilderCell size;
	if (odd != 0) {
		size.m_x = record->m_size.m_z;
		size.m_y = record->m_size.m_y;
		size.m_z = record->m_size.m_x;
	}
	else {
		size = record->m_size;
	}
	p_box->m_minX = p_cell->m_x - anchor.m_x;
	p_box->m_minY = p_cell->m_y - anchor.m_y;
	p_box->m_minZ = p_cell->m_z - anchor.m_z;
	p_box->m_maxX = size.m_x + p_box->m_minX - 1;
	p_box->m_maxY = size.m_y + p_box->m_minY - 1;
	p_box->m_maxZ = size.m_z + p_box->m_minZ - 1;
}

// The grid cell nearest to a point (rounded with the FPU's current mode).
// STUB: LEGORACERS2 0x00402770
static void __fastcall WorldToSecondaryBuilderCell(
	SecondaryBrickBuilder* p_builder,
	void*,
	const Vector3* p_position,
	SecondaryBuilderCell* p_cell
)
{
	Vector3 relative = *p_position;
	relative.m_x -= p_builder->m_offset.m_x;
	relative.m_y -= p_builder->m_offset.m_y;
	relative.m_z -= p_builder->m_offset.m_z;
	LegoFloat across = 1.0f / p_builder->m_cellWidth;
	LegoFloat up = 1.0f / p_builder->m_cellHeight;
	LegoFloat value;
	LegoS32 x;
	LegoS32 y;
	LegoS32 z;
	value = relative.m_x * across;
	__asm {
		fld value
		fistp x
	}
	value = relative.m_y * up;
	__asm {
		fld value
		fistp y
	}
	value = relative.m_z * across;
	__asm {
		fld value
		fistp z
	}
	p_cell->m_x = (LegoU8) (p_builder->m_originCell.m_x + x);
	p_cell->m_y = (LegoU8) (p_builder->m_originCell.m_y + y);
	p_cell->m_z = (LegoU8) (p_builder->m_originCell.m_z + z);
}

// The point at a grid cell.
// FUNCTION: LEGORACERS2 0x00402820
static void __fastcall SecondaryBuilderCellToWorld(
	SecondaryBrickBuilder* p_builder,
	void*,
	Vector3* p_position,
	const SecondaryBuilderCell* p_cell
)
{
	LegoS32 x = p_cell->m_x - p_builder->m_originCell.m_x;
	LegoS32 y = p_cell->m_y - p_builder->m_originCell.m_y;
	LegoS32 z = p_cell->m_z - p_builder->m_originCell.m_z;
	*p_position = p_builder->m_offset;
	p_position->m_x = x * p_builder->m_cellWidth + p_position->m_x;
	p_position->m_y = y * p_builder->m_cellHeight + p_position->m_y;
	p_position->m_z = z * p_builder->m_cellWidth + p_position->m_z;
}

// Adds a brick's voxel bits to the collision grid.
// STUB: LEGORACERS2 0x004028b0
static void __fastcall MarkSecondaryBrickInGrid(
	SecondaryBrickBuilder* p_builder,
	void*,
	LegoU32 p_type,
	LegoU32 p_rotation,
	const SecondaryBuilderCell* p_cell
)
{
	SecondaryBuilderBox box;
	GetSecondaryBrickBox(p_builder, NULL, p_type, p_rotation, p_cell, &box);
	LegoU8 sizeX = (LegoU8) (box.m_maxX - box.m_minX + 1);
	LegoU8 sizeY = (LegoU8) (box.m_maxY - box.m_minY + 1);
	LegoU8 sizeZ = (LegoU8) (box.m_maxZ - box.m_minZ + 1);
	SecondaryCarCollisionStore* store = p_builder->m_pool->m_collisionStore;
	const SecondaryBuilderCell* dimensions = &p_builder->m_gridDimensions;
	LegoU8* grid = p_builder->m_grid + (dimensions->m_z * box.m_minY + box.m_minZ) * dimensions->m_x + box.m_minX;
	SecondaryBuilderCell local;
	for (local.m_y = 0; local.m_y < sizeY; ++local.m_y) {
		for (local.m_z = 0; local.m_z < sizeZ; ++local.m_z) {
			for (local.m_x = 0; local.m_x < sizeX; ++local.m_x) {
				*grid |= GetSecondaryBrickVoxelBits(store, NULL, p_type, p_rotation, &local);
				++grid;
			}
			grid += dimensions->m_x - sizeX;
		}
		grid += (dimensions->m_z - sizeZ) * dimensions->m_x;
	}
}

// Clears the grid cells where a brick has voxels.
// STUB: LEGORACERS2 0x00402a10
static void __fastcall ClearSecondaryBrickFromGrid(
	SecondaryBrickBuilder* p_builder,
	void*,
	LegoU32 p_type,
	LegoU32 p_rotation,
	const SecondaryBuilderCell* p_cell
)
{
	SecondaryBuilderBox box;
	GetSecondaryBrickBox(p_builder, NULL, p_type, p_rotation, p_cell, &box);
	LegoU8 sizeX = (LegoU8) (box.m_maxX - box.m_minX + 1);
	LegoU8 sizeY = (LegoU8) (box.m_maxY - box.m_minY + 1);
	LegoU8 sizeZ = (LegoU8) (box.m_maxZ - box.m_minZ + 1);
	SecondaryCarCollisionStore* store = p_builder->m_pool->m_collisionStore;
	const SecondaryBuilderCell* dimensions = &p_builder->m_gridDimensions;
	LegoU8* grid = p_builder->m_grid + (dimensions->m_z * box.m_minY + box.m_minZ) * dimensions->m_x + box.m_minX;
	SecondaryBuilderCell local;
	for (local.m_y = 0; local.m_y < sizeY; ++local.m_y) {
		for (local.m_z = 0; local.m_z < sizeZ; ++local.m_z) {
			for (local.m_x = 0; local.m_x < sizeX; ++local.m_x) {
				if (GetSecondaryBrickVoxelBits(store, NULL, p_type, p_rotation, &local) != 0) {
					*grid = 0;
				}
				++grid;
			}
			grid += dimensions->m_x - sizeX;
		}
		grid += (dimensions->m_z - sizeZ) * dimensions->m_x;
	}
}

// Whether a brick fits with its own cell at p_cell: 0 off the grid, 1 it
// hits a placed brick, 2 it sticks out of the top, 3 it would float, 4 it
// fits and stands on studs.
// STUB: LEGORACERS2 0x00402b70
static LegoS32 __fastcall TestSecondaryBrickFit(
	SecondaryBrickBuilder* p_builder,
	void*,
	LegoU32 p_type,
	LegoU32 p_rotation,
	const SecondaryBuilderCell* p_cell
)
{
	LegoS32 result = 4;
	SecondaryBuilderBox box;
	GetSecondaryBrickBox(p_builder, NULL, p_type, p_rotation, p_cell, &box);
	const SecondaryBuilderCell* dimensions = &p_builder->m_gridDimensions;
	if (box.m_minX < 0 || box.m_minY < 0 || box.m_minZ < 0 || box.m_maxX >= dimensions->m_x ||
		box.m_maxZ >= dimensions->m_z) {
		return 0;
	}
	if (box.m_maxY >= dimensions->m_y) {
		// Only test the part inside the grid.
		box.m_maxY = dimensions->m_y - 1;
		result = 2;
	}
	LegoU8 sizeX = (LegoU8) (box.m_maxX - box.m_minX + 1);
	LegoU8 sizeY = (LegoU8) (box.m_maxY - box.m_minY + 1);
	LegoU8 sizeZ = (LegoU8) (box.m_maxZ - box.m_minZ + 1);
	LegoU8* grid = p_builder->m_grid + (dimensions->m_z * box.m_minY + box.m_minZ) * dimensions->m_x + box.m_minX;
	SecondaryCarCollisionStore* store = p_builder->m_pool->m_collisionStore;
	SecondaryBuilderCell local;
	for (local.m_y = 0; local.m_y < sizeY; ++local.m_y) {
		for (local.m_z = 0; local.m_z < sizeZ; ++local.m_z) {
			for (local.m_x = 0; local.m_x < sizeX; ++local.m_x) {
				if (*grid != 0 && GetSecondaryBrickVoxelBits(store, NULL, p_type, p_rotation, &local) != 0) {
					return 1;
				}
				++grid;
			}
			grid += dimensions->m_x - sizeX;
		}
		grid += (dimensions->m_z - sizeZ) * dimensions->m_x;
	}
	if (result == 4 && !IsSecondaryBrickSupported(p_builder, NULL, p_type, p_rotation, p_cell)) {
		result = 3;
	}
	return result;
}

// Drops a brick from above the grid at p_cell's x and z and returns the best
// fit found on the way down (see TestSecondaryBrickFit). p_cell is set to
// where it lands; inside the grid only when p_commit is set.
// STUB: LEGORACERS2 0x00402d70
static LegoS32 __fastcall FindSecondaryBrickLanding(
	SecondaryBrickBuilder* p_builder,
	void*,
	LegoU32 p_type,
	LegoU32 p_rotation,
	SecondaryBuilderCell* p_cell,
	LegoU32 p_commit
)
{
	LegoS32 result = 0;
	LegoU8 anchorY = GetSecondaryBrickVoxelRecord(p_builder, p_type)->m_anchor.m_y;
	p_cell->m_y = p_builder->m_gridDimensions.m_y + anchorY;
	SecondaryBuilderCell probe = *p_cell;
	LegoU8 top = p_builder->m_gridDimensions.m_y;
	probe.m_y--;
	LegoBool32 stop = FALSE;
	do {
		switch (TestSecondaryBrickFit(p_builder, NULL, p_type, p_rotation, &probe)) {
		case 0:
			if (probe.m_y <= anchorY) {
				stop = TRUE;
			}
			break;
		case 1:
			// It hit a brick: stop above it.
			if (result == 0) {
				result = 2;
			}
			stop = TRUE;
			break;
		case 2:
			if (result <= 2) {
				result = 2;
				if (probe.m_y >= top || p_commit != 0) {
					*p_cell = probe;
				}
			}
			break;
		case 3:
			if (result <= 3) {
				result = 3;
				if (probe.m_y >= top || p_commit != 0) {
					*p_cell = probe;
				}
			}
			break;
		case 4:
			result = 4;
			if (probe.m_y >= top || p_commit != 0) {
				*p_cell = probe;
			}
			break;
		default:
			stop = TRUE;
			break;
		}
		if (probe.m_y == 0) {
			break;
		}
		probe.m_y--;
	} while (!stop);
	return result;
}

// TRUE when some column of the brick has its lowest solid voxel open
// underneath (bit 4) over a grid cell with studs on top (bit 2).
// STUB: LEGORACERS2 0x00402eb0
static LegoBool32 __fastcall IsSecondaryBrickSupported(
	SecondaryBrickBuilder* p_builder,
	void*,
	LegoU32 p_type,
	LegoU32 p_rotation,
	const SecondaryBuilderCell* p_cell
)
{
	const SecondaryBrickVoxels* record = GetSecondaryBrickVoxelRecord(p_builder, p_type);
	SecondaryBuilderBox box;
	GetSecondaryBrickBox(p_builder, NULL, p_type, p_rotation, p_cell, &box);
	if (box.m_minY < 0) {
		return FALSE;
	}
	// On the grid floor there is nothing under the bottom layer.
	LegoU8 startY = 0;
	if (box.m_minY == 0) {
		startY = 1;
	}
	SecondaryCarCollisionStore* store = p_builder->m_pool->m_collisionStore;
	SecondaryBuilderCell size;
	if ((p_rotation & 1) != 0) {
		size.m_x = record->m_size.m_z;
		size.m_y = record->m_size.m_y;
		size.m_z = record->m_size.m_x;
	}
	else {
		size = record->m_size;
	}
	LegoS32 supports = 0;
	LegoS32 layer = p_builder->m_gridDimensions.m_z * p_builder->m_gridDimensions.m_x;
	LegoU8* column = p_builder->m_grid + (startY + box.m_minY - 1) * layer +
					 p_builder->m_gridDimensions.m_x * box.m_minZ + box.m_minX;
	SecondaryBuilderCell local;
	for (local.m_z = 0; local.m_z < size.m_z; ++local.m_z) {
		for (local.m_x = 0; local.m_x < size.m_x; ++local.m_x, ++column) {
			LegoU8* below = column;
			for (local.m_y = startY; local.m_y < size.m_y; ++local.m_y, below += layer) {
				LegoU8 bits = GetSecondaryBrickVoxelBits(store, NULL, p_type, p_rotation, &local);
				if ((bits & 1) != 0) {
					if ((bits & 4) != 0 && (*below & 2) != 0) {
						++supports;
					}
					break;
				}
			}
		}
		column += p_builder->m_gridDimensions.m_x - size.m_x;
	}
	return supports > 0;
}

// Writes the settled bricks into the builder's car record (PS2
// BrickManager::StoreOutCarCreationData), relative to the last one taken off
// (the chassis), and saves it to saved.ccd when p_save is set.
// STUB: LEGORACERS2 0x00403060
static void __fastcall StoreSecondaryBuiltCar(SecondaryBrickBuilder* p_builder, void*, LegoU32 p_save)
{
	Vector3 base = *GetSecondaryBrickPosition(p_builder->m_settledBricks[p_builder->m_settledCount - 1]);
	SecondaryBuiltCar* car = &p_builder->m_car;
	car->m_version = 0x13;
	car->m_brickCount = p_builder->m_settledCount;
	SecondaryBuiltBrick* out = car->m_bricks;
	CarDisplayNameObject** bricks = p_builder->m_settledBricks;
	for (LegoS32 index = 0; index < p_builder->m_settledCount; ++index, ++out, ++bricks) {
		CarDisplayNameObject* brick = *bricks;
		out->m_position = *GetSecondaryBrickPosition(brick);
		out->m_position.m_x -= base.m_x;
		out->m_position.m_y -= base.m_y;
		out->m_position.m_z -= base.m_z;
		out->m_type = brick->m_brickType;
		out->m_rotation = brick->m_rotation;
	}

	LegoS32 category;
	CharBuffer128 path = *(const CharBuffer128*)
		GetSecondaryBrickPath(p_builder->m_pool, NULL, car->m_bricks[car->m_brickCount - 1].m_type, &category);
	car->m_chassisPreset = FindSecondaryChassisTag(&path);
	CalculateSecondaryBuiltCarBounds(p_builder, NULL, car);
	if (p_save != 0) {
		WinFile file("Game Data\\Car Builder\\saved.ccd", 1, NULL);
		file.WriteExact(car, sizeof(SecondaryBuiltCar));
		file.CloseManaged();
	}
}

// The box round every brick of a built car, from each brick model's bounds.
// STUB: LEGORACERS2 0x004031e0
static void __fastcall CalculateSecondaryBuiltCarBounds(SecondaryBrickBuilder* p_builder, void*, SecondaryBuiltCar* p_car)
{
	Vector3 minimum;
	minimum.m_x = minimum.m_y = minimum.m_z = 3.402823466e+38f;
	Vector3 maximum;
	maximum.m_x = maximum.m_y = maximum.m_z = -3.402823466e+38f;
	if (p_car->m_brickCount > 0) {
		const SecondaryCarResourcePool* pool = p_builder->m_pool;
		const SecondaryBuiltBrick* brick = p_car->m_bricks;
		for (LegoS32 count = p_car->m_brickCount; count != 0; --count, ++brick) {
			const SecondaryCarModel* model = &pool->m_entries[brick->m_type].m_models[brick->m_rotation];
			Vector3 low = model->m_minimum;
			low.m_x += brick->m_position.m_x;
			low.m_y += brick->m_position.m_y;
			low.m_z += brick->m_position.m_z;
			Vector3 high = model->m_maximum;
			high.m_x += brick->m_position.m_x;
			high.m_y += brick->m_position.m_y;
			high.m_z += brick->m_position.m_z;
			if (low.m_x < minimum.m_x) {
				minimum.m_x = low.m_x;
			}
			if (low.m_y < minimum.m_y) {
				minimum.m_y = low.m_y;
			}
			if (low.m_z < minimum.m_z) {
				minimum.m_z = low.m_z;
			}
			if (high.m_x > maximum.m_x) {
				maximum.m_x = high.m_x;
			}
			if (high.m_y > maximum.m_y) {
				maximum.m_y = high.m_y;
			}
			if (high.m_z > maximum.m_z) {
				maximum.m_z = high.m_z;
			}
		}
	}
	p_car->m_minimum = minimum;
	p_car->m_maximum = maximum;
}

// Finishes the car: takes the bricks off one by one from the top, recording
// them in that order (so the chassis comes last), then marks it settled.
// STUB: LEGORACERS2 0x004033c0
static void __fastcall SettleSecondaryBuiltCar(SecondaryBrickBuilder* p_builder, void*)
{
	p_builder->m_settledCount = p_builder->m_placedCount;
	CarDisplayNameObject** out = p_builder->m_settledBricks;
	for (LegoS32 index = 0; index < p_builder->m_settledCount; ++index, ++out) {
		SelectSecondaryPlacedBrick(p_builder, NULL, -1);
		*out = p_builder->m_heldBrick;
		LiftSecondaryHeldBrick(p_builder, NULL);
		RemoveSecondaryHeldBrick(p_builder, NULL);
	}
	p_builder->m_settled = 1;
}

// Turns a voxel cell p_turns quarter turns inside a box of p_size.
// FUNCTION: LEGORACERS2 0x00403530
static void __cdecl TurnSecondaryBrickVoxelCell(
	const SecondaryBuilderCell* p_size,
	SecondaryBuilderCell* p_out,
	const SecondaryBuilderCell* p_in,
	LegoS32 p_turns
)
{
	switch (p_turns) {
	case 1:
		p_out->m_x = p_in->m_z;
		p_out->m_y = p_in->m_y;
		p_out->m_z = p_size->m_z - p_in->m_x - 1;
		break;
	case 2:
		p_out->m_x = p_size->m_x - p_in->m_x - 1;
		p_out->m_y = p_in->m_y;
		p_out->m_z = p_size->m_z - p_in->m_z - 1;
		break;
	case 3:
		p_out->m_x = p_size->m_x - p_in->m_z - 1;
		p_out->m_y = p_in->m_y;
		p_out->m_z = p_in->m_x;
		break;
	default:
		*p_out = *p_in;
		break;
	}
}

// The voxel of a turned brick at p_cell (counted inside its turned box).
// STUB: LEGORACERS2 0x004036d0
static LegoU8* __fastcall GetSecondaryBrickVoxel(
	SecondaryCarCollisionStore* p_store,
	void*,
	LegoU32 p_type,
	LegoU32 p_rotation,
	const SecondaryBuilderCell* p_cell
)
{
	const SecondaryBrickVoxels* record = (const SecondaryBrickVoxels*) p_store->m_records[p_type];
	SecondaryBuilderCell size = record->m_size;
	SecondaryBuilderCell local;
	local.m_x = local.m_y = local.m_z = 0;
	// Turn the cell back into the unturned brick.
	TurnSecondaryBrickVoxelCell(&size, &local, p_cell, 4 - p_rotation);
	return (LegoU8*) p_store->m_payloads[p_type] + (local.m_y * size.m_z + local.m_z) * size.m_x + local.m_x;
}

// STUB: LEGORACERS2 0x00403770
static LegoU8 __fastcall GetSecondaryBrickVoxelBits(
	SecondaryCarCollisionStore* p_store,
	void*,
	LegoU32 p_type,
	LegoU32 p_rotation,
	const SecondaryBuilderCell* p_cell
)
{
	return *GetSecondaryBrickVoxel(p_store, NULL, p_type, p_rotation, p_cell);
}

// STUB: LEGORACERS2 0x004654e0
static void InitializeSecondaryCarMenuItems()
{
	SecondaryCarModelItemDefinition car = {
		{2, 3, 0, 0},
		g_carSelectorHeaderPaths[0],
		{0, 1, 0xffffffff, 0xffffffff, 0x3fc00000, 0, 0, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff}
	};
	g_carSelectorItems.m_carModel = car;
	static const LegoU32 scales[5] = {0x3f800000, 0x40000000, 0x40000000, 0x3fc00000, 0x40000000};
	for (LegoU32 category = 0; category < 5; ++category) {
		SecondaryCarTextureItemDefinition icon = {
			{2, 4 + category, 1 + category},
			g_carSelectorHeaderPaths[1 + category],
			{0,
			 0,
			 0,
			 0xffffffff,
			 0xffffffff,
			 scales[category],
			 0,
			 0,
			 0xffffffff,
			 0xffffffff,
			 0xffffffff,
			 0xffffffff,
			 0xffffffff}
		};
		g_carSelectorItems.m_categoryIcons[category] = icon;
	}
	SecondaryCarTextureItemDefinition accept = {
		{2, 9, 999},
		"Game Data\\Frontend\\Ch Builder Bits\\tick.tga",
		{0, 0, 0, 0x57, 0xffffffff, 0, 0, 0, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff}
	};
	SecondaryCarTextureItemDefinition save = {
		{10, 0xffffffff, 0},
		"Game Data\\Frontend\\Ch Builder Bits\\tick.tga",
		{0, 0, 0, 0x217, 0xffffffff, 0, 0, 0, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff}
	};
	SecondaryCarTextureItemDefinition cancel = {
		{10, 0xffffffff, 1},
		"Game Data\\Frontend\\Ch Builder Bits\\cross2.tga",
		{0, 0, 0, 0x218, 0xffffffff, 0, 0, 0, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff}
	};
	g_carSelectorItems.m_actions[0] = accept;
	g_carSelectorItems.m_actions[1] = save;
	g_carSelectorItems.m_actions[2] = cancel;
}

static void DefineSecondaryCarPanelSprites(
	LegoU32 p_first,
	const LegoChar* const* p_names,
	LegoFloat p_left,
	LegoFloat p_top,
	LegoFloat p_width,
	LegoFloat p_height,
	LegoFloat p_borderX,
	LegoFloat p_borderY
)
{
	static const LegoChar* const paths[9] = {
		"Game Data\\Frontend\\Ch Builder Bits\\ch top left.tga",
		"Game Data\\Frontend\\Ch Builder Bits\\ch top mid.tga",
		"Game Data\\Frontend\\Ch Builder Bits\\ch top right.tga",
		"Game Data\\Frontend\\Ch Builder Bits\\ch left.tga",
		"Game Data\\Frontend\\Ch Builder Bits\\ch middle.tga",
		"Game Data\\Frontend\\Ch Builder Bits\\ch right.tga",
		"Game Data\\Frontend\\Ch Builder Bits\\ch bottom left.tga",
		"Game Data\\Frontend\\Ch Builder Bits\\ch bottom mid.tga",
		"Game Data\\Frontend\\Ch Builder Bits\\ch bottom right.tga"
	};
	// Retail keeps the unrounded sums in x87 while subtracting the borders.
	double right = (double) p_left + p_width;
	double bottom = (double) p_top + p_height;
	LegoFloat columns[4] = {p_left, p_left + p_borderX, (LegoFloat) (right - p_borderX), (LegoFloat) right};
	LegoFloat rows[4] = {p_top, p_top + p_borderY, (LegoFloat) (bottom - p_borderY), (LegoFloat) bottom};
	for (LegoU32 row = 0; row < 3; ++row) {
		for (LegoU32 column = 0; column < 3; ++column) {
			LegoU32 index = row * 3 + column;
			SecondarySelectionSpriteDefinition definition = {
				p_names[index],
				{columns[column], rows[row], columns[column + 1], rows[row + 1]},
				{0.0f, 0.0f},
				0xffffffff,
				paths[index],
				{0.0f, 1.0f, 1.0f, 0.0f},
				0,
				7,
				0,
				5
			};
			g_carSelectorSpriteDefinitions[p_first + index] = definition;
		}
	}
}

// STUB: LEGORACERS2 0x004658f0
static void InitializeSecondaryCarPanelSprites()
{
	static const LegoChar* const topDownNames[9] =
		{"TopDown0", "TopDown1", "TopDown2", "TopDown3", "TopDown4", "TopDown5", "TopDown6", "TopDown7", "TopDown8"};
	static const LegoChar* const threeDNames[9] =
		{"ThreeD0", "ThreeD1", "ThreeD2", "ThreeD3", "ThreeD4", "ThreeD5", "ThreeD6", "ThreeD7", "ThreeD8"};
	LegoFloat topDownBorder = 0.585f * 0.05f;
	DefineSecondaryCarPanelSprites(8, topDownNames, 0.015f, 0.315f, 0.585f, 0.5f, topDownBorder, topDownBorder);
	LegoFloat threeDBorderX = 0.365f * 0.07f;
	LegoFloat threeDBorderY = 0.455f * 0.07f;
	DefineSecondaryCarPanelSprites(17, threeDNames, 0.615f, 0.36f, 0.365f, 0.455f, threeDBorderX, threeDBorderY);
}

// FUNCTION: LEGORACERS2 0x00467520
static void InitializeSecondaryBuilderGridDimensions()
{
	g_secondaryBuilderGridDimensions[0] = 10;
	g_secondaryBuilderGridDimensions[1] = 27;
	g_secondaryBuilderGridDimensions[2] = 17;
}

// FUNCTION: LEGORACERS2 0x00467550
static void InitializeSecondaryBuilderCellDimensions()
{
	g_secondaryBuilderCellDimensions[0] = 5;
	g_secondaryBuilderCellDimensions[1] = 0;
	g_secondaryBuilderCellDimensions[2] = 8;
}

// STUB: LEGORACERS2 0x00467ba0
void __fastcall LoadSecondaryCarSelector(void* p_object, void*, BitmapFont* p_font, LegoS32 p_carSet)
{
	SecondaryCarSelector* selector = (SecondaryCarSelector*) p_object;
	selector->m_worldMask = p_carSet == -1 ? (LegoU32) -1 : 1 << (p_carSet & 31);
	selector->m_font = p_font;
	LoadSecondaryWheelModels(selector, NULL);
	struct BuilderTemplate {
		GameObjectTemplate m_base;
		LegoU32 m_worldMask;
		Vector3 m_offset;
		LegoU32 m_grid, m_cell;
	} data;
	data.m_base.m_flags = 2;
	data.m_base.m_first = CharBuffer24("NoName");
	data.m_base.m_second = CharBuffer24("");
	data.m_worldMask = selector->m_worldMask;
	data.m_offset = g_characterBuilderPositionOffset;
	memcpy(&data.m_grid, g_secondaryBuilderGridDimensions, 4);
	memcpy(&data.m_cell, g_secondaryBuilderCellDimensions, 4);
	void* storage = AllocateHeapMemory(sizeof(SecondaryBrickBuilder));
	SecondaryBrickBuilder* builder = NULL;
	if (storage != NULL) {
		builder = (SecondaryBrickBuilder*) new (storage) GameObject(0x900, &data.m_base, NULL);
		builder->m_cellWidth = 0.4f;
		builder->m_cellHeight = 0.16f;
		builder->m_worldMask = data.m_worldMask;
		for (LegoS32 cell = 0; cell < 36; ++cell) {
			builder->m_cells[cell].m_x = builder->m_cells[cell].m_y = builder->m_cells[cell].m_z = 0;
		}
		for (LegoS32 item = 0; item < 36; ++item) {
			// Retail runs the (empty) record constructor over the car's bricks.
			((GameControllerItem*) &builder->m_car.m_bricks[item])->Initialize();
		}
		builder->m_settled = 0;
		builder->m_offset = data.m_offset;
		memcpy(&builder->m_originCell, &data.m_cell, 4);
		memcpy(&builder->m_gridDimensions, &data.m_grid, 4);
		builder->m_vtable = (const GameObjectDispatchView*) &g_secondaryBrickBuilderDispatch;
	}
	selector->m_builder = builder;
	builder->m_vtable->m_initialize(builder, NULL);
	selector->m_display = (CarDisplay*) AllocateHeapMemory(sizeof(CarDisplay));
	if (selector->m_display != NULL) {
		selector->m_display->m_activeCount = 0;
		selector->m_display->m_resourceTable = builder->m_pool;
		selector->m_display->m_selectedChoice = 0;
	}
	InitializeCarDisplay(selector->m_display);
	InitializeSecondarySpriteSet(selector->m_spriteSet, NULL, g_carSelectorSpriteDefinitions, 26);
	BuildSecondaryCarSelectorGrid(selector, NULL);
	selector->m_texture =
		g_displayRenderer
			->CreateTextureResource("Game Data\\Frontend\\Ch Builder Bits\\blue_peg_tile.tga", 0, -1, 1, 1);
}

// FUNCTION: LEGORACERS2 0x00467da0
static LegoU32 __fastcall GetSecondaryBrickBuilderSize(GameObject*, void*)
{
	return 0x550;
}

// FUNCTION: LEGORACERS2 0x00467db0
static GameObject* __fastcall DestroySecondaryBrickBuilder(GameObject* p_object, void*, LegoU32 p_flags)
{
	p_object->m_vtable = (const GameObjectDispatchView*) &g_secondaryBrickBuilderDispatch;
	p_object->GameObject::~GameObject();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// STUB: LEGORACERS2 0x00467de0
static void __fastcall LoadSecondaryWheelModels(SecondaryCarSelector* p_selector, void*)
{
	p_selector->m_wheelModels =
		(ModelResource**) GetMemoryHeap()->Allocate(14 * 4, "Stored wheel models for car builder");
	for (LegoS32 index = 0; index < 14; ++index) {
		p_selector->m_wheelModels[index] = g_carDisplayModelPathStorage[index][0] == 0
											   ? NULL
											   : LoadModelResource(g_carDisplayModelPathStorage[index], 0, 0, 0);
	}
}

// STUB: LEGORACERS2 0x00467e50
static void __fastcall ReleaseSecondaryWheelModels(SecondaryCarSelector* p_selector, void*)
{
	for (LegoS32 index = 13; index >= 0; --index) {
		ModelResource*& model = p_selector->m_wheelModels[index];
		if (model != NULL && g_modelResourceCache.Release(model)) {
			model = NULL;
		}
	}
	GetMemoryHeap()->Free(p_selector->m_wheelModels);
}

// Retail: mov eax, dword ptr [ecx + 0x27e0] ; mov ecx, dword ptr [esp + 4] ; mov eax, dword ptr [eax + ecx*4] ; ret 4
// FUNCTION: LEGORACERS2 0x00467ea0
LegoU32 __fastcall FUN_00467ea0(void* p_this, void*, LegoS32 p_index)
{
	return (*(LegoU32**) ((LegoU8*) p_this + 0x27e0))[p_index];
}

// The cars the picker offers: the world's ready-made cars, then the player's
// non-empty garage slots for that world.
// STUB: LEGORACERS2 0x00467eb0
static void __fastcall LoadSecondaryPrebuiltCars(SecondaryCarSelector* p_selector, void*)
{
	p_selector->m_prebuiltCount = 0;
	p_selector->m_savedCount = 0;
	SecondaryManager* secondary = (SecondaryManager*) g_gameController.m_secondaryManager;
	LegoS32 start = g_secondaryWorldCarStarts[p_selector->m_carSet];
	LegoS32 end = g_secondaryWorldCarCounts[p_selector->m_carSet] + start - 1;
	LegoS32 slot = 0;
	for (LegoS32 car = start; car <= end; ++car) {
		p_selector->m_cars[slot++] = (GameControllerItemBlock*) secondary->m_secondaryData[car];
		++p_selector->m_prebuiltCount;
	}
	for (LegoS32 saved = 0; saved < 8; ++saved) {
		GameControllerItemBlock* car = GetSavedCar(p_selector->m_carSet, saved);
		if (*(LegoU32*) car != 0) {
			p_selector->m_cars[slot++] = car;
			++p_selector->m_savedCount;
		}
	}
}

// STUB: LEGORACERS2 0x00467f50
static void __fastcall ClearSecondaryPrebuiltCars(SecondaryCarSelector* p_selector, void*)
{
	for (LegoS32 index = p_selector->m_prebuiltCount + p_selector->m_savedCount - 1; index >= 0; --index) {
		p_selector->m_cars[index] = NULL;
	}
	p_selector->m_prebuiltCount = 0;
	p_selector->m_savedCount = 0;
}

// Copies the built car into garage slot p_slot of the world, or with -1 into
// the first empty slot (none: nothing is saved).
// STUB: LEGORACERS2 0x00467f80
static void __fastcall SaveSecondaryBuiltCar(SecondaryCarSelector* p_selector, void*, LegoS32 p_slot)
{
	if (p_slot == -1) {
		for (p_slot = 0; p_slot < 8; ++p_slot) {
			if (*(LegoU32*) GetSavedCar(p_selector->m_carSet, p_slot) == 0) {
				break;
			}
		}
		if (p_slot >= 8) {
			return;
		}
	}
	memcpy(GetSavedCar(p_selector->m_carSet, p_slot), &p_selector->m_builder->m_car, sizeof(GameControllerItemBlock));
}

// Opens the car builder for p_player and world p_carSet. p_canGoBack lets the
// player back out to the character builder.
// STUB: LEGORACERS2 0x00467ff0
void __fastcall BeginSecondaryCarSelection(void* p_object, void*, LegoU32 p_player, LegoS32 p_carSet, LegoU32 p_canGoBack)
{
	SecondaryCarSelector* selector = (SecondaryCarSelector*) p_object;
	// With one world loaded its entries are all in list 0.
	LegoU32 list = selector->m_worldMask == (LegoU32) -1 ? p_carSet : 0;
	selector->m_unk0x14 = p_canGoBack;
	selector->m_carSet = p_carSet;
	selector->m_unk0x08 = 0;
	selector->m_player = p_player;
	selector->m_flags = 0;
	selector->m_selectedCar = -1;
	selector->m_timer = 0.0f;
	LoadSecondaryPrebuiltCars(selector, NULL);
	SelectionGrid* grid = &selector->m_grid;
	LegoS32 available = selector->m_prebuiltCount + selector->m_savedCount;
	LegoS32 entries = selector->m_prebuiltCount + 8;
	for (LegoS32 car = 0; car < entries; ++car) {
		SetSelectionGridItemEnabled(grid, NULL, 1, car, car < available, list);
	}
	for (LegoS32 category = 1; category <= 8; ++category) {
		if (category != 2) {
			SetSelectionGridList(grid, NULL, category, list);
		}
	}
	SetSelectionGridList(grid, NULL, 11, list);
	ShowSecondarySpriteSet(selector->m_spriteSet, NULL);
	ShowSelectionGrid(grid, NULL, selector->m_texture, 1);
	ClearSelectionGridLabel(grid, NULL);
	HideSelectionGridArrows(grid, NULL);
	UpdateSecondaryCarBrickItems(selector, NULL);
	SetUpSecondaryCarCameras(selector, NULL);
	SetUpSecondaryCarLighting(selector, NULL);
	SetUpSecondaryCarFigure(selector, NULL);

	// Retail leaves words 2 and 3 (the position) unset; it is set below.
	LegoU32 parameters[13];
	parameters[0] = (LegoU32) selector->m_font;
	parameters[1] = 0xffffffff;
	parameters[2] = 0;
	parameters[3] = 0;
	parameters[4] = 0;
	parameters[5] = 0;
	parameters[6] = 0x3f800000;
	parameters[7] = 0x3f800000;
	parameters[8] = 0;
	parameters[9] = 0;
	parameters[10] = 0x3f36db6e; // scale 0.714286
	parameters[11] = 0;
	parameters[12] = 0;
	// Two headings (0x394 over 0x395), each over a translucent black copy.
	for (LegoS32 heading = 0; heading < 4; ++heading) {
		GlobalOverlayRecord* record = g_globalOverlayManager.AllocateRecord(parameters, -1);
		selector->m_headings[heading] = record;
		record->InitializeTextByIndex(heading <= 1 ? 0x394 : 0x395, 10, 0.0f);
		record->SetList((heading & 1) != 0 ? 5 : 6);
		if ((heading & 1) != 0) {
			LegoU32 shadow = 0x80000000;
			record->SetColor(&shadow);
		}
	}
	LegoFloat firstWidth = selector->m_headings[0]->m_measuredWidth;
	LegoFloat secondWidth = selector->m_headings[2]->m_measuredWidth;
	LegoFloat x = 0.9f - secondWidth + firstWidth * 0.5f;
	if (x > 0.85f) { // retail 0x571480, 0.9 - 0.05
		x = 0.85f;
	}
	if (x < firstWidth + 0.5f) {
		x = firstWidth + 0.5f;
	}
	LegoFloat position[2];
	position[0] = x;
	position[1] = 0.009f;
	selector->m_headings[0]->SetPosition(position, 0xffffffff);
	position[0] = 0.005f + x;
	position[1] = 0.005f + 0.009f;
	selector->m_headings[1]->SetPosition(position, 0xffffffff);
	position[0] = 0.9f;
	position[1] = 0.055f;
	selector->m_headings[2]->SetPosition(position, 0xffffffff);
	position[0] = 0.005f + 0.9f;
	position[1] = 0.055f + 0.005f;
	selector->m_headings[3]->SetPosition(position, 0xffffffff);

	parameters[10] = 0x3f800000;
	// Retail 0x5715e0 (initializer 0x00467450): right of the turning view.
	LegoFloat labelPosition[2] = {0.365f + 0.615f, 0.36f - 0.08f};
	selector->m_brickLabel = g_globalOverlayManager.AllocateRecord(parameters, -1);
	selector->m_brickLabel->SetPosition(labelPosition, 0xffffffff);
	selector->m_brickLabel->SetList(6);
	selector->m_brickLabel->InitializeTextByIndex(0x61, 2, 0.0f);
	// Retail 0x571608 (initializer 0x00467490).
	LegoFloat countPosition[2] = {0.08f, 0.845f};
	selector->m_bricksLeftText = g_globalOverlayManager.AllocateRecord(parameters, -1);
	selector->m_bricksLeftText->SetPosition(countPosition, 0xffffffff);
	selector->m_bricksLeftText->SetList(6);
	selector->m_bricksLeftText->SetScale(0.3f);
	SetSecondaryBricksLeftText(selector, NULL);
}

static void ShowSecondaryCarHelp(SecondaryCarSelector* p_selector)
{
	ShowNpcHelpText(g_gameController.m_npcTextManager, NULL, 0, 3, -1.0f, p_selector->m_player);
}

static void ShowSecondaryCarOnDisplay(SecondaryCarSelector* p_selector, const void* p_car, const Vector3* p_position)
{
	LegoFloat identity[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	ApplyCarDisplayChoice(p_selector->m_display, NULL, (const LegoU32*) p_car, &p_position->m_x, identity, 0);
}

// Called every frame while the car builder is open (secondary manager state
// 7). Returns 1 when the car is chosen and its showing is over, 2 when the
// player backs out to the character builder, else 0.
//
// m_flags: 1 help shown, 2 finish shown, 4 building from bricks, 8 the built
// car is complete, 0x10 picker open, 0x20 ready-made cars, 0x40/0x80 building
// started on an empty/non-empty car, 0x100 chassis row, 0x200 a brick row,
// 0x400/0x800/0x1000 one, two, more bricks placed.
// STUB: LEGORACERS2 0x00468350
LegoS32 __fastcall UpdateSecondaryCarSelection(
	void* p_object,
	void*,
	LegoU32 p_frameParameter,
	SecondaryManagerMediaState* p_input
)
{
	SecondaryCarSelector* selector = (SecondaryCarSelector*) p_object;
	SecondaryManager* secondary = (SecondaryManager*) g_gameController.m_secondaryManager;
	SecondaryBrickBuilder* builder = selector->m_builder;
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
	LegoS32 result = 0;
	LegoS32 sound = -1;
	SelectionGrid* grid = &selector->m_grid;
	LegoBool32 gridReady = UpdateSelectionGrid(grid, NULL, elapsed.m_float);

	switch (selector->m_unk0x08) {
	case 0:
		// The opening help, for 20 s or until a press.
		if ((selector->m_flags & 1) == 0) {
			selector->m_flags |= 1;
			ShowSecondaryCarHelp(selector);
			selector->m_timer = 0.0f;
			break;
		}
		selector->m_timer += elapsed.m_float;
		if (selector->m_timer > 20.0f || (input.m_resourceChangeMask & 1) != 0) {
			selector->m_timer = 0.0f;
			selector->m_unk0x08 = 1;
			ShowSelectionGrid(grid, NULL, selector->m_texture, 0);
			ShowSecondaryCarHelp(selector);
			selector->m_flags |= 0x10;
			sound = 0;
		}
		else if ((input.m_resourceChangeMask & 0x202) != 0 && selector->m_unk0x14 != 0) {
			result = 2;
		}
		break;

	case 1: {
		if (!gridReady) {
			break;
		}
		LegoBool32 showCar = FALSE;
		LegoBool32 showChassis = FALSE;
		LegoBool32 showSaved = FALSE;
		LegoBool32 refresh = FALSE; // redraw the display now, whatever the flags
		SelectionGridChoice choice;
		GetSelectionGridChoice(grid, NULL, (LegoU32*) &choice);
		if (choice.m_category == 3 && builder->m_placedCount == 0) {
			showChassis = TRUE;
		}
		enum {
			e_none,
			e_previous,
			e_next,
			e_accept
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
		else if (navigation != NULL && navigation->m_active != 0) {
			action = CheckSelectionGridPointer(grid, NULL, navigation);
		}

		if (action == e_previous || action == e_next) {
			LegoBool32 moved =
				action == e_previous ? SelectPreviousGridEntry(grid, NULL) : SelectNextGridEntry(grid, NULL);
			sound = moved ? 3 : -1;
			if (choice.m_category == 1) {
				showCar = TRUE;
				refresh = TRUE;
			}
			else if (choice.m_category == 3) {
				refresh = TRUE;
			}
			else if (choice.m_category == 0xb) {
				showSaved = TRUE;
			}
		}
		else if (action == e_accept) {
			if (choice.m_category <= 2 || choice.m_type == 999) {
				// Into the row this entry leads to.
				SelectChildGridCategory(grid, NULL, -1);
				sound = 5;
				ShowSecondaryCarHelp(selector);
				switch (choice.m_nextCategory) {
				case 1:
					selector->m_flags = (selector->m_flags & ~4) | 0x20;
					showCar = TRUE;
					refresh = TRUE;
					break;
				case 2:
					selector->m_flags |= 4;
					selector->m_flags |= builder->m_placedCount == 0 ? 0x40 : 0x80;
					break;
				case 3:
					selector->m_flags |= 0x100;
					refresh = TRUE;
					break;
				case 4:
				case 5:
				case 6:
				case 7:
				case 8:
					selector->m_flags |= 0x200;
					break;
				}
			}
			else if (choice.m_category == 9) {
				if (choice.m_type == 0) {
					// The tick: this is the car.
					sound = 0;
					GameControllerItemBlock* car = GetSessionPlayerCar(selector->m_player);
					if ((selector->m_flags & 4) != 0) {
						selector->m_flags |= 8;
						SettleSecondaryBuiltCar(builder, NULL);
						StoreSecondaryBuiltCar(builder, NULL, 0);
						memcpy(car, &builder->m_car, sizeof(GameControllerItemBlock));
						ShowSecondaryCarOnDisplay(selector, car, &g_characterBuilderPositionOffset);
						SelectChildGridCategory(grid, NULL, 10);
					}
					else {
						memcpy(car, selector->m_cars[selector->m_selectedCar], sizeof(GameControllerItemBlock));
						selector->m_unk0x08 = 3;
					}
					// Where the driver sits (player record +0x314) and the
					// car's wheel preset (+0x320).
					LegoU8* player = GetSessionPlayerRecord(selector->m_player);
					const LegoS32* words = (const LegoS32*) car;
					LegoS32 seat = words[0];
					FindBuilderSeatPosition(
						builder->m_pool,
						NULL,
						*(LegoS32*) ((LegoU8*) car + 0x1c + seat * 0x14),
						*(LegoS32*) ((LegoU8*) car + 0x20 + seat * 0x14),
						(Vector3*) (player + 0x314),
						0
					);
					*(CharacterPartPreset**) (player + 0x320) = &g_characterPartPresets[words[2]];
					ShowSecondaryCarHelp(selector);
				}
				else {
					// The cross: back to the picker.
					sound = 2;
					SelectParentGridCategory(grid, NULL);
					if ((selector->m_flags & 4) != 0 && builder->m_placedCount == 20) {
						SelectSecondaryPlacedBrick(builder, NULL, -1);
						LiftSecondaryHeldBrick(builder, NULL);
						selector->m_unk0x08 = 2;
						ClearSelectionGridLabel(grid, NULL);
					}
					ShowSecondaryCarHelp(selector);
				}
			}
			else if (choice.m_category == 10) {
				// Keep the built car in the garage?
				sound = 0;
				if (choice.m_type == 0) {
					LegoS32 slot;
					for (slot = 0; slot < 8; ++slot) {
						if (*(LegoU32*) GetSavedCar(selector->m_carSet, slot) == 0) {
							break;
						}
					}
					if (slot == 8) {
						// Garage full: choose a car to replace.
						SelectChildGridCategory(grid, NULL, 0xb);
						showSaved = TRUE;
						ShowSecondaryCarHelp(selector);
					}
					else {
						SaveSecondaryBuiltCar(selector, NULL, slot);
						selector->m_unk0x08 = 3;
						ShowSecondaryCarHelp(selector);
					}
				}
				else {
					selector->m_unk0x08 = 3;
					ShowSecondaryCarHelp(selector);
				}
			}
			else if (choice.m_category == 0xb) {
				SaveSecondaryBuiltCar(selector, NULL, choice.m_type);
				sound = 0;
				ShowSecondaryCarOnDisplay(
					selector,
					GetSavedCar(selector->m_carSet, choice.m_type),
					&g_characterBuilderPositionOffset
				);
				selector->m_unk0x08 = 3;
				ShowSecondaryCarHelp(selector);
			}
			else {
				if (choice.m_category == 3) {
					// A chassis: put it down and go back up.
					sound = 5;
					PlaceSecondaryHeldBrick(builder, NULL);
					UpdateSecondaryCarBrickItems(selector, NULL);
					SelectParentGridCategory(grid, NULL);
					DropSecondaryHeldBrick(builder, NULL);
					ShowSecondaryCarHelp(selector);
				}
				else {
					// A brick: start placing it.
					sound = 7;
					TakeSecondaryBrick(builder, NULL, choice.m_type, 0);
					Vector3 offset = g_characterBuilderPositionOffset;
					MoveSecondaryHeldBrick(builder, NULL, &offset, 0);
					selector->m_unk0x08 = 2;
					ClearSelectionGridLabel(grid, NULL);
				}
				ShowSecondaryCarHelp(selector);
				LegoU32 placed = builder->m_placedCount;
				selector->m_flags |= placed == 1 ? 0x400 : placed == 2 ? 0x800 : 0x1000;
			}
		}
		else if ((input.m_resourceChangeMask & 0x202) != 0) {
			sound = 2;
			if (choice.m_category == 0) {
				if (selector->m_unk0x14 != 0) {
					result = 2;
				}
			}
			else {
				if (choice.m_category == 3) {
					RemoveSecondaryHeldBrick(builder, NULL);
					showChassis = FALSE;
					UpdateSecondaryCarBrickItems(selector, NULL);
				}
				SelectParentGridCategory(grid, NULL);
				ShowSecondaryCarHelp(selector);
				if (choice.m_category == 9 && (selector->m_flags & 4) != 0 && builder->m_placedCount == 20) {
					SelectSecondaryPlacedBrick(builder, NULL, -1);
					LiftSecondaryHeldBrick(builder, NULL);
					selector->m_unk0x08 = 2;
					ClearSelectionGridLabel(grid, NULL);
				}
			}
		}
		else if ((input.m_resourceChangeMask & 0xc) != 0 && (selector->m_flags & 4) != 0 &&
				 (LegoS32) builder->m_placedCount > 0 && choice.m_category != 3 && choice.m_category != 9) {
			// The shoulder buttons pick up another placed brick to move.
			sound = 9;
			SelectSecondaryPlacedBrick(builder, NULL, (input.m_resourceChangeMask & 8) != 0 ? 1 : -1);
			LiftSecondaryHeldBrick(builder, NULL);
			if (builder->m_placedCount == 1) {
				SelectChildGridCategory(grid, NULL, 3);
			}
			else {
				selector->m_unk0x08 = 2;
				ClearSelectionGridLabel(grid, NULL);
			}
			ShowSecondaryCarHelp(selector);
		}

		if (refresh || showChassis || showSaved) {
			SelectionGridChoice current;
			GetSelectionGridChoice(grid, NULL, (LegoU32*) &current);
			if (showCar) {
				selector->m_selectedCar = current.m_type;
				ShowSecondaryCarOnDisplay(selector, selector->m_cars[current.m_type], &g_characterSelectionPositionOffset);
			}
			else if (showSaved) {
				ShowSecondaryCarOnDisplay(
					selector,
					GetSavedCar(selector->m_carSet, current.m_type),
					&g_characterBuilderPositionOffset
				);
			}
			else {
				if (builder->m_placedCount != 0) {
					RemoveSecondaryHeldBrick(builder, NULL);
				}
				TakeSecondaryBrick(builder, NULL, current.m_type, 0);
				Vector3 offset = g_characterBuilderPositionOffset;
				MoveSecondaryHeldBrick(builder, NULL, &offset, 0);
			}
		}
		break;
	}

	case 2: {
		// Placing a brick on the car.
		UpdateSecondaryBrickPlacement(builder, NULL, elapsed.m_float, &input);
		if ((input.m_resourceChangeMask & 1) != 0) {
			LegoS32 type = GetSecondaryHeldBrickType(builder, NULL);
			if (!PlaceSecondaryHeldBrick(builder, NULL)) {
				sound = 2;
			}
			else {
				sound = 7;
				if ((LegoS32) builder->m_placedCount >= 20) {
					ReturnToSecondaryCarPicker(selector, NULL);
				}
				else {
					TakeSecondaryBrick(builder, NULL, type, 0);
					Vector3 offset = g_characterBuilderPositionOffset;
					MoveSecondaryHeldBrick(builder, NULL, &offset, 0);
					selector->m_flags |= 0x1000;
				}
			}
		}
		else if ((input.m_resourceChangeMask & 0x202) != 0) {
			sound = 8;
			RemoveSecondaryHeldBrick(builder, NULL);
			ReturnToSecondaryCarPicker(selector, NULL);
		}
		else if ((input.m_resourceChangeMask & 0xc) != 0) {
			if (!PlaceSecondaryHeldBrick(builder, NULL)) {
				sound = 2;
			}
			else {
				sound = 9;
				SelectSecondaryPlacedBrick(builder, NULL, (input.m_resourceChangeMask & 8) != 0 ? 1 : -1);
				LiftSecondaryHeldBrick(builder, NULL);
			}
		}
		break;
	}

	case 3:
		// The chosen car on show, for 5 s or until a press.
		if ((selector->m_flags & 2) == 0) {
			selector->m_flags |= 2;
			ShowSecondaryCarHelp(selector);
			ClearSelectionGridLabel(grid, NULL);
			selector->m_timer = 0.0f;
			break;
		}
		selector->m_timer += elapsed.m_float;
		if (selector->m_timer > 5.0f || (input.m_resourceChangeMask & 1) != 0) {
			result = 1;
		}
		break;
	}

	if (sound != -1 && secondary->m_unk0x154[sound] != 0) {
		PlayMenuInteractionSound(sound);
	}
	UpdateSecondaryCarCameras(selector, NULL, elapsed.m_float);
	if ((selector->m_flags & 8) == 0) {
		SetSecondaryBricksLeftText(selector, NULL);
	}
	return result;
}

// STUB: LEGORACERS2 0x00468e30
void __fastcall FinishSecondaryCarSelection(void* p_object, void*)
{
	SecondaryCarSelector* selector = (SecondaryCarSelector*) p_object;
	selector->m_unk0x08 = -1;
	if (((NpcTextManager*) g_gameController.m_npcTextManager)->m_selectedIndex == 0) {
		ClearSecondaryNpcTextMode(g_gameController.m_npcTextManager, NULL, 0);
	}
	ClearSecondaryBrickBuilder(selector->m_builder, NULL);
	ResetCarDisplay(selector->m_display);
	HideSecondarySpriteSet(selector->m_spriteSet, NULL);
	HideSecondarySelectionGrid(&selector->m_grid, NULL);
	if (selector->m_bricksLeftText != NULL) {
		selector->m_bricksLeftText->Release();
		selector->m_bricksLeftText = NULL;
	}
	if (selector->m_brickLabel != NULL) {
		selector->m_brickLabel->Release();
		selector->m_brickLabel = NULL;
	}
	for (LegoS32 heading = 3; heading >= 0; --heading) {
		if (selector->m_headings[heading] != NULL) {
			selector->m_headings[heading]->Release();
			selector->m_headings[heading] = NULL;
		}
	}
	ReleaseSecondaryCarFigure(selector, NULL);
	ReleaseSecondaryCarLighting(selector, NULL);
	ReleaseSecondaryCarCameras(selector, NULL);
	ClearSecondaryPrebuiltCars(selector, NULL);
}

// STUB: LEGORACERS2 0x00468ee0
void __fastcall ReleaseSecondaryCarSelector(void* p_object, void*)
{
	SecondaryCarSelector* selector = (SecondaryCarSelector*) p_object;
	g_displayRenderer->ReleaseTextureResourceReference(selector->m_texture, 1);
	ReleaseSecondarySelectionGrid(&selector->m_grid, NULL);
	ReleaseSecondarySpriteSet(selector->m_spriteSet, NULL);
	ReleaseCarDisplay(selector->m_display);
	FreeHeapMemory(selector->m_display);
	selector->m_builder->m_vtable->m_remove(selector->m_builder, NULL);
	if (selector->m_builder != NULL) {
		selector->m_builder->m_vtable->m_destroy(selector->m_builder, NULL, 1);
	}
	ReleaseSecondaryWheelModels(selector, NULL);
}

// STUB: LEGORACERS2 0x00468f40
void __fastcall BuildSecondaryCarSelectorGrid(SecondaryCarSelector* p_selector, void*)
{
	void* grid = &p_selector->m_grid;
	InitializeSecondarySelectionGrid(grid, NULL);
	for (LegoS32 categoryIndex = 0; categoryIndex < 12; ++categoryIndex) {
		DefineSecondarySelectionCategory(grid, NULL, &g_carSelectorCategories[categoryIndex]);
	}
	const SecondarySelectionItemDefinition* initialItems =
		(const SecondarySelectionItemDefinition*) &g_carSelectorItems;
	for (LegoS32 initial = 0; initial < 13; ++initial) {
		AddSecondarySelectionItem(grid, NULL, &initialItems[initial], 1);
	}
	LegoS32 selectedWorld = -1;
	SecondarySelectionItemDefinition definition;
	for (LegoS32 world = 0; world < 5; ++world) {
		LegoU32 mask = 1 << world;
		if ((mask & p_selector->m_worldMask) == 0) {
			continue;
		}
		if (p_selector->m_worldMask != (LegoU32) -1) {
			mask = 1;
			selectedWorld = world;
		}
		LegoS32 start = g_secondaryWorldCarStarts[world], end = g_secondaryWorldCarCounts[world] - 1 + start;
		SecondaryManager* manager = (SecondaryManager*) g_gameController.m_secondaryManager;
		for (LegoS32 car = start; car <= end; ++car) {
			DefineSecondaryCarSelectionItem(car - start, car, manager->m_secondaryData[car], &definition);
			AddSecondarySelectionItem(grid, NULL, &definition, mask);
		}
		LegoS32 index = end - start;
		for (LegoS32 custom = 0; custom < 8; ++custom) {
			void* config = (LegoU8*) g_gameControllerSettings + world * 0x17a0 + custom * 0x2f4 + 0x94c;
			DefineSecondaryCarSelectionItem(++index, custom + 0x25, config, &definition);
			AddSecondarySelectionItem(grid, NULL, &definition, mask);
			DefineSecondarySavedCarSelectionItem(custom, config, &definition);
			AddSecondarySelectionItem(grid, NULL, &definition, mask);
		}
	}
	SecondaryCarResourcePool* pool = p_selector->m_builder->m_pool;
	LegoS32 brickCount = pool->m_entryCount;
	CharBuffer128 path;
	for (LegoS32 category = 0; category < 6; ++category) {
		LegoS32 count[5] = {0, 0, 0, 0, 0}, rows[5] = {1, 1, 1, 1, 1};
		LegoS32 pages[5] = {0, 0, 0, 0, 0}, perRow[5], remainder[5], remaining[5], distribution[5];
		for (LegoS32 countBrick = 0; countBrick < brickCount; ++countBrick) {
			LegoU32 mask = GetSecondaryBrickWorldMask(pool, NULL, countBrick);
			if ((mask & p_selector->m_worldMask) != 0) {
				LegoS32 brickCategory;
				memcpy(path.m_data, GetSecondaryBrickPath(pool, NULL, countBrick, &brickCategory), sizeof(path.m_data));
				if (brickCategory == category) {
					for (LegoS32 world = 0; world < 5; ++world) {
						if ((mask & p_selector->m_worldMask & (1 << world)) != 0) {
							++count[world];
						}
					}
				}
			}
		}
		for (LegoS32 world = 0; world < 5; ++world) {
			if (count[world] > 0) {
				rows[world] = (count[world] - 1) / 6 + 1;
			}
			perRow[world] = count[world] / rows[world];
			remainder[world] = count[world] - perRow[world] * rows[world];
			remaining[world] = perRow[world];
			distribution[world] = remainder[world];
			if (rows[world] <= remainder[world]) {
				remaining[world] = perRow[world] + 1;
				distribution[world] = remainder[world] - rows[world];
			}
		}
		LegoS32 unusedPageNumbers[5];
		for (LegoS32 brick = 0; brick < brickCount; ++brick) {
			LegoU32 mask = GetSecondaryBrickWorldMask(pool, NULL, brick) & p_selector->m_worldMask;
			if (mask == 0) {
				continue;
			}
			LegoS32 brickCategory;
			memcpy(path.m_data, GetSecondaryBrickPath(pool, NULL, brick, &brickCategory), sizeof(path.m_data));
			if (brickCategory != category) {
				continue;
			}
			DefineSecondaryBrickSelectionItem(pool, &path, brickCategory, brick, &definition);
			AddSecondarySelectionItem(grid, NULL, &definition, p_selector->m_worldMask == (LegoU32) -1 ? mask : 1);
			LegoU32 nextRowMask = 0;
			for (LegoS32 world = 0; world < 5; ++world) {
				if ((mask & (1 << world)) != 0 && --remaining[world] == 0) {
					nextRowMask |= p_selector->m_worldMask == (LegoU32) -1 ? 1 << world : 1;
					distribution[world] += remainder[world];
					remaining[world] = perRow[world];
					if (rows[world] <= distribution[world]) {
						remaining[world] = perRow[world] + 1;
						distribution[world] -= rows[world];
					}
				}
			}
			if (nextRowMask != 0 && category != 0) {
				DefineSecondaryGridRowMarker(brickCategory + 3, &definition);
				AddSecondarySelectionItem(grid, NULL, &definition, nextRowMask);
				for (LegoS32 world = 0; world < 5; ++world) {
					if ((nextRowMask & (1 << world)) != 0) {
						LegoS32 index = selectedWorld == -1 ? world : selectedWorld;
						LegoS32 page = ++pages[index];
						if ((page & 1) == 0 || page == rows[index]) {
							unusedPageNumbers[world] = page == rows[index] ? 1 : (page >> 1) + 1;
						}
					}
				}
			}
		}
	}
	SetSecondarySelectionGridFont(grid, NULL, p_selector->m_font);
	FinalizeSecondarySelectionGrid(grid, NULL);
}

// STUB: LEGORACERS2 0x00469450
static void __cdecl DefineSecondaryGridRowMarker(LegoU32 p_category, SecondarySelectionItemDefinition* p_result)
{
	LegoU32* values = p_result->m_values;
	values[0] = p_category;
	values[1] = 9;
	values[2] = 999;
	values[3] = (LegoU32) "Game Data\\Frontend\\Ch Builder Bits\\tick.tga";
	values[4] = values[5] = values[6] = 0;
	values[7] = 0x57;
	values[8] = -1;
	values[9] = values[10] = values[11] = 0;
	for (LegoS32 index = 12; index < 17; ++index) {
		values[index] = -1;
	}
}

// STUB: LEGORACERS2 0x004694b0
static void __cdecl DefineSecondaryCarSelectionItem(
	LegoU32 p_index,
	LegoS32 p_car,
	void* p_configuration,
	SecondarySelectionItemDefinition* p_result
)
{
	if (p_car > 37) {
		p_car = 37;
	}
	LegoU32* values = p_result->m_values;
	values[0] = 1;
	values[1] = 9;
	values[2] = p_index;
	values[3] = values[4] = 0;
	values[5] = (LegoU32) p_configuration;
	values[6] = 2;
	values[7] = values[8] = -1;
	values[9] = g_secondaryCarItemScales[p_car][0];
	values[10] = 0xe1;
	values[11] = g_secondaryCarItemScales[p_car][1];
	for (LegoS32 index = 12; index < 17; ++index) {
		values[index] = -1;
	}
}

// STUB: LEGORACERS2 0x00469530
static void __cdecl DefineSecondarySavedCarSelectionItem(
	LegoU32 p_index,
	void* p_configuration,
	SecondarySelectionItemDefinition* p_result
)
{
	LegoU32* values = p_result->m_values;
	values[0] = 11;
	values[1] = -1;
	values[2] = p_index;
	values[3] = values[4] = 0;
	values[5] = (LegoU32) p_configuration;
	values[6] = 2;
	values[7] = values[8] = -1;
	values[9] = g_secondaryCarItemScales[37][0];
	values[10] = 0xe1;
	values[11] = g_secondaryCarItemScales[37][1];
	for (LegoS32 index = 12; index < 17; ++index) {
		values[index] = -1;
	}
}

// STUB: LEGORACERS2 0x00469590
static void __cdecl DefineSecondaryBrickSelectionItem(
	SecondaryCarResourcePool* p_pool,
	const CharBuffer128* p_path,
	LegoS32 p_category,
	LegoS32 p_brick,
	SecondarySelectionItemDefinition* p_result
)
{
	LegoU32* values = p_result->m_values;
	values[0] = p_category + 3;
	values[1] = 9;
	values[2] = p_brick;
	values[3] = 0;
	values[4] = (LegoU32) p_path;
	values[5] = 0;
	values[6] = 1;
	values[7] = -1;
	LegoFloat scale = GetSecondaryBrickScale(p_pool, NULL, p_brick);
	memcpy(values + 9, &scale, 4);
	values[10] = GetSecondaryBrickOrientation(p_pool, NULL, p_brick);
	LegoFloat offset = GetSecondaryBrickOffset(p_pool, NULL, p_brick);
	memcpy(values + 11, &offset, 4);
	values[8] = p_category == 0 ? FindSecondaryChassisTag(p_path) : -1;
	for (LegoS32 index = 12; index < 17; ++index) {
		values[index] = -1;
	}
}

// Back from placing bricks to the picker: up a row when the car has no bricks
// (or its row is now empty), into the next row when the car is full, else
// the label fades back.
// STUB: LEGORACERS2 0x00469630
static void __fastcall ReturnToSecondaryCarPicker(SecondaryCarSelector* p_selector, void*)
{
	SelectionGrid* grid = &p_selector->m_grid;
	SelectionGridChoice choice;
	GetSelectionGridChoice(grid, NULL, (LegoU32*) &choice);
	UpdateSecondaryCarBrickItems(p_selector, NULL);
	LegoS32 placed = p_selector->m_builder->m_placedCount;
	LegoBool32 toParent;
	if (choice.m_category == 3) {
		toParent = placed >= 0;
	}
	else {
		toParent = choice.m_category >= 2 && choice.m_category <= 8 && placed == 0;
	}
	if (toParent) {
		SelectParentGridCategory(grid, NULL);
	}
	else if (placed >= 20 && choice.m_category >= 3 && choice.m_category <= 8) {
		SelectChildGridCategory(grid, NULL, -1);
	}
	else {
		StartSelectionGridLabelFade(grid, NULL);
	}
	EnsureSelectionGridEntryEnabled(grid, NULL);
	DropSecondaryHeldBrick(p_selector->m_builder, NULL);
	p_selector->m_unk0x08 = 1;
	ShowSecondaryCarHelp(p_selector);
}

// Brick rows open only while the car has room: the chassis row (item 0 of
// row 2) only when the car is empty, the other brick rows once it has a
// chassis and fewer than 20 bricks. The rows' ticks need two bricks.
// STUB: LEGORACERS2 0x004696e0
static void __fastcall UpdateSecondaryCarBrickItems(SecondaryCarSelector* p_selector, void*)
{
	SelectionGrid* grid = &p_selector->m_grid;
	LegoS32 placed = p_selector->m_builder->m_placedCount;
	LegoU32 empty = 0;
	LegoU32 hasRoom = 0;
	if (placed == 0) {
		empty = 1;
	}
	else if (placed > 0 && placed < 20) {
		hasRoom = 1;
	}
	for (LegoS32 item = 0; item < 6; ++item) {
		SetSelectionGridItemEnabled(grid, NULL, 2, item, item == 0 ? empty : hasRoom, 0);
	}
	SetSelectionGridDefault(grid, NULL, 2, empty != 0 ? 0 : 1, 0);
	LegoU32 canFinish = placed >= 2;
	for (LegoS32 category = 2; category < 9; ++category) {
		if (category == 3) {
			continue;
		}
		LegoU32 list = p_selector->m_worldMask == (LegoU32) -1 ? p_selector->m_carSet : 0;
		if (category == 2) {
			list = 0;
		}
		SetSelectionGridItemEnabled(grid, NULL, category, 999, canFinish, list);
	}
}

// Dresses the preview figure as the player's figure for the session, falling
// back to the first builder part where a part is outside the builder's range.
// STUB: LEGORACERS2 0x004697a0
static void __fastcall SetUpSecondaryCarFigure(SecondaryCarSelector* p_selector, void*)
{
	if (p_selector->m_characterLease == -1) {
		p_selector->m_characterLease = AcquireMenuPreviewCharacter(
			(SecondaryManager*) g_gameController.m_secondaryManager,
			NULL,
			&p_selector->m_character
		);
	}
	const LegoS32* parts = (const LegoS32*) (GetSessionPlayerRecord(p_selector->m_player) + 0x324);
	BodypartManager* bodyparts = (BodypartManager*) g_gameController.m_bodypartManager;
	LegoS32 head = parts[0];
	LegoS32 face = parts[1];
	LegoS32 torso = parts[2];
	LegoS32 legs = parts[3];
	if (head < bodyparts->m_headModelCount - 8 || head >= bodyparts->m_headModelCount) {
		head = bodyparts->m_headModelCount - 8;
	}
	if (face < bodyparts->m_faceTextureCount - 8 || face >= bodyparts->m_faceTextureCount) {
		face = bodyparts->m_faceTextureCount - 8;
	}
	if (torso < bodyparts->m_torsoTextureCount - 8 || torso >= bodyparts->m_torsoTextureCount) {
		torso = bodyparts->m_torsoTextureCount - 8;
	}
	if (legs < bodyparts->m_legTextureCount - 8 || legs >= bodyparts->m_legTextureCount) {
		legs = bodyparts->m_legTextureCount - 8;
	}
	CharacterVisual* figure = (CharacterVisual*) p_selector->m_character;
	figure->SetHeadModel(head);
	figure->SetFaceGroup(face);
	figure->SetFaceVariant(0);
	figure->SetTorsoTexture(torso, 0);
	figure->SetLegTexture(legs);
	SetCharacterVisualMode(figure, NULL, 4);
}

// STUB: LEGORACERS2 0x004698e0
static void __fastcall ReleaseSecondaryCarFigure(SecondaryCarSelector* p_selector, void*)
{
	if (p_selector->m_characterLease != -1) {
		ReleaseMenuPreviewCharacter(
			(SecondaryManager*) g_gameController.m_secondaryManager,
			NULL,
			&p_selector->m_character,
			p_selector->m_characterLease
		);
		p_selector->m_character = NULL;
		p_selector->m_characterLease = -1;
	}
}

// Retail keeps these at 0x5714e8 (three 0x3c-byte records written by the
// start-up initializer 0x004677c0) and normalizes the directions in place.
struct SecondaryCarLightSetup {
	LegoFloat m_ambient[4];
	LegoFloat m_diffuse[4];
	LegoFloat m_specular[4];
	Vector3 m_direction;
};
static const SecondaryCarLightSetup g_secondaryCarLights[3] = {
	{{0.5f, 0.5f, 0.5f, 1.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.5f, 0.5f, 0.5f, 1.0f}, {0.0f, -1.0f, 0.0f}},
	{{0.7f, 0.7f, 0.7f, 1.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {3.0f, -1.0f, 1.0f}},
	{{0.5f, 0.5f, 0.5f, 1.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.2f, 0.2f, 0.3f, 1.0f}, {-1.0f, -1.0f, 0.0f}},
};
// 0x5714b0 (initializer 0x00467790): grey 0x64, opaque.
static const LegoU8 g_secondaryCarAmbient[4] = {0x64, 0x64, 0x64, 0xff};

// The ambient colour is set every time; the lights only when first taken.
// STUB: LEGORACERS2 0x00469920
static void __fastcall SetUpSecondaryCarLighting(SecondaryCarSelector* p_selector, void*)
{
	SecondaryManager* secondary = (SecondaryManager*) g_gameController.m_secondaryManager;
	if (p_selector->m_ambientLease == -1) {
		p_selector->m_ambientLease = AcquireMenuPreviewAmbient(secondary, NULL, &p_selector->m_ambient);
	}
	GameAmbientLight* ambient = (GameAmbientLight*) p_selector->m_ambient;
	memcpy(ambient->m_color, g_secondaryCarAmbient, sizeof(ambient->m_color));
	ambient->ApplyToRenderer();
	for (LegoS32 index = 0; index < 3; ++index) {
		if (p_selector->m_lightLeases[index] != -1) {
			continue;
		}
		p_selector->m_lightLeases[index] = AcquireMenuPreviewLight(secondary, NULL, &p_selector->m_lights[index]);
		const SecondaryCarLightSetup& setup = g_secondaryCarLights[index];
		Vector3 direction = setup.m_direction;
		direction.Normalize();
		GameDirectionalLight* light = (GameDirectionalLight*) p_selector->m_lights[index];
		memcpy(&light->m_properties.m_ambient, setup.m_ambient, sizeof(D3DCOLORVALUE));
		memcpy(&light->m_properties.m_diffuse, setup.m_diffuse, sizeof(D3DCOLORVALUE));
		memcpy(&light->m_properties.m_specular, setup.m_specular, sizeof(D3DCOLORVALUE));
		light->m_direction = direction;
		light->m_properties.SetEnabled(1);
		light->UpdateRendererLight();
	}
}

// STUB: LEGORACERS2 0x00469a30
static void __fastcall ReleaseSecondaryCarLighting(SecondaryCarSelector* p_selector, void*)
{
	SecondaryManager* secondary = (SecondaryManager*) g_gameController.m_secondaryManager;
	for (LegoS32 index = 2; index >= 0; --index) {
		if (p_selector->m_lightLeases[index] != -1) {
			ReleaseMenuPreviewLight(secondary, NULL, &p_selector->m_lights[index], p_selector->m_lightLeases[index]);
			p_selector->m_lightLeases[index] = -1;
			p_selector->m_lights[index] = NULL;
		}
	}
	if (p_selector->m_ambientLease != -1) {
		ReleaseMenuPreviewAmbient(secondary, NULL, &p_selector->m_ambient, p_selector->m_ambientLease);
		p_selector->m_ambientLease = -1;
		p_selector->m_ambient = NULL;
	}
}

// fistp in the default round-to-nearest mode; only exact halves can differ.
static LegoS32 RoundCarBuilderPixel(LegoFloat p_value)
{
	return (LegoS32) (p_value < 0.0f ? p_value - 0.5f : p_value + 0.5f);
}

struct SecondaryCarCameraView {
	undefined m_prefix[0x1a4];
	LegoFloat m_fieldOfView;
};

// Two views of the car: from above on the left, turning on the right.
// Retail takes new camera leases here without checking for held ones.
// STUB: LEGORACERS2 0x00469aa0
static void __fastcall SetUpSecondaryCarCameras(SecondaryCarSelector* p_selector, void*)
{
	for (LegoS32 index = 0; index < 2; ++index) {
		p_selector->m_cameraLeases[index] = AcquireMenuPreviewCamera(
			(SecondaryManager*) g_gameController.m_secondaryManager,
			NULL,
			(void**) &p_selector->m_cameras[index]
		);
	}
	LegoFloat width = (LegoFloat) (LegoS32) g_displayConfiguration->m_width;
	LegoFloat height = (LegoFloat) (LegoS32) g_displayConfiguration->m_height;
	GameObject* top = p_selector->m_cameras[0];
	LegoS32 topHeight = RoundCarBuilderPixel(0.5f * height);
	LegoS32 topWidth = RoundCarBuilderPixel(0.585f * width);
	LegoS32 topTop = RoundCarBuilderPixel(0.315f * height);
	LegoS32 topLeft = RoundCarBuilderPixel(0.015f * width);
	SetGameObjectViewport(top, NULL, topLeft, topTop, topWidth, topHeight);
	((SecondaryCarCameraView*) top)->m_fieldOfView = 15.0f;
	UpdateGameObjectRenderGeometry(top, NULL);
	GameObject* turning = p_selector->m_cameras[1];
	LegoS32 turningHeight = RoundCarBuilderPixel(0.455f * height);
	LegoS32 turningWidth = RoundCarBuilderPixel(0.365f * width);
	LegoS32 turningTop = RoundCarBuilderPixel(0.36f * height);
	LegoS32 turningLeft = RoundCarBuilderPixel(0.615f * width);
	SetGameObjectViewport(turning, NULL, turningLeft, turningTop, turningWidth, turningHeight);
	((SecondaryCarCameraView*) turning)->m_fieldOfView = 15.0f;
	UpdateGameObjectRenderGeometry(turning, NULL);
	p_selector->m_cameraAngle = 0.0f;
	p_selector->m_cameraSpeed = 3.14159274f * 0.2f; // retail 0x5715b8
	UpdateSecondaryCarCameras(p_selector, NULL, 0.0f);
}

// STUB: LEGORACERS2 0x00469c10
static void __fastcall ReleaseSecondaryCarCameras(SecondaryCarSelector* p_selector, void*)
{
	for (LegoS32 index = 1; index >= 0; --index) {
		if (p_selector->m_cameraLeases[index] != -1) {
			ReleaseMenuPreviewCamera(
				(SecondaryManager*) g_gameController.m_secondaryManager,
				NULL,
				(void**) &p_selector->m_cameras[index],
				p_selector->m_cameraLeases[index]
			);
			p_selector->m_cameraLeases[index] = -1;
			p_selector->m_cameras[index] = NULL;
		}
	}
}

// Aims the two views. While building they look at the brick builder; else at
// the display car, zoomed out for wide or long cars and for ready-made cars
// with a small display scale. The right-hand view circles the car.
// STUB: LEGORACERS2 0x00469c50
static void __fastcall UpdateSecondaryCarCameras(SecondaryCarSelector* p_selector, void*, LegoFloat p_elapsed)
{
	LegoFloat topZoom = 1.0f;
	LegoFloat turningZoom = 1.0f;
	LegoFloat lookAhead = 0.0f;
	Vector3 position;
	Vector3 look;
	if ((p_selector->m_flags & 4) != 0) {
		position = g_characterBuilderPositionOffset;
		look.m_x = -0.2f; // retail 0x5715c0
		look.m_y = 0.0f;
		look.m_z = 0.4f;
		turningZoom = 1.2f;
	}
	else {
		look.m_x = look.m_y = look.m_z = 0.0f; // retail 0x571470
		position = g_characterSelectionPositionOffset;
		// The display's car record: bounds minimum at +0x0c, maximum at +0x18.
		const LegoU8* record = *(const LegoU8* const*) ((const LegoU8*) p_selector->m_display + 0x0c);
		if (record != NULL) {
			LegoS32 selected = p_selector->m_selectedCar;
			if (selected > -1) {
				LegoS32 car = selected >= p_selector->m_prebuiltCount
								  ? 0x25
								  : g_secondaryWorldCarStarts[p_selector->m_carSet] + selected;
				union {
					LegoU32 m_word;
					LegoFloat m_float;
				} scale;
				scale.m_word = g_secondaryCarItemScales[car][0];
				if (scale.m_float > 0.001f) {
					topZoom = 1.0f / scale.m_float;
				}
			}
			turningZoom = topZoom;
			const LegoFloat* minimum = (const LegoFloat*) (record + 0x0c);
			const LegoFloat* maximum = (const LegoFloat*) (record + 0x18);
			LegoFloat halfWidth = -minimum[0];
			if (maximum[0] > halfWidth) {
				halfWidth = maximum[0];
			}
			if (halfWidth > 2.2f) {
				topZoom *= halfWidth * (1.0f / 2.2f);
			}
			LegoFloat length = maximum[2] - minimum[2];
			if (length > 6.0f) {
				turningZoom = length * (1.0f / 6.0f) * turningZoom;
			}
			lookAhead = (minimum[2] + maximum[2]) * 0.5f + 0.2f;
			if (topZoom < 1.0f) {
				topZoom = 1.0f;
			}
			if (turningZoom < 1.0f) {
				turningZoom = 1.0f;
			}
		}
	}
	look.m_z += lookAhead;

	// From above (0, 34, 0) with -x as up (retail 0x571488, 0x5714b8).
	Vector3 eye;
	eye.m_x = position.m_x + 0.0f * topZoom + look.m_x;
	eye.m_y = position.m_y + 34.0f * topZoom + look.m_y;
	eye.m_z = position.m_z + 0.0f * topZoom + look.m_z;
	Vector3 target;
	target.m_x = position.m_x + look.m_x;
	target.m_y = position.m_y + look.m_y;
	target.m_z = position.m_z + look.m_z;
	Vector3 up = {-1.0f, 0.0f, 0.0f};
	SetGameObjectLookAt(p_selector->m_cameras[0], NULL, &eye, &target, &up);

	// Circling at radius 30, 5 up, looking 2 above the car (0x5714d8, 0x5714c8).
	eye.m_x = position.m_x + ((LegoFloat) cos(p_selector->m_cameraAngle) * 30.0f + 0.0f) * turningZoom;
	eye.m_y = position.m_y + 5.0f * turningZoom;
	eye.m_z = position.m_z + ((LegoFloat) sin(p_selector->m_cameraAngle) * 30.0f + 0.0f) * turningZoom;
	target.m_x = position.m_x + 0.0f;
	target.m_y = position.m_y + 2.0f;
	target.m_z = position.m_z + 0.0f;
	up.m_x = 0.0f;
	up.m_y = 1.0f;
	up.m_z = 0.0f;
	SetGameObjectLookAt(p_selector->m_cameras[1], NULL, &eye, &target, &up);
	p_selector->m_cameraAngle += p_elapsed * p_selector->m_cameraSpeed;
}

// FUNCTION: LEGORACERS2 0x00469fc0
static void __fastcall SetSecondaryBricksLeftText(SecondaryCarSelector* p_selector, void*)
{
	LegoChar text[12];
	sprintf(text, "x%d", 20 - (LegoS32) p_selector->m_builder->m_placedCount);
	p_selector->m_bricksLeftText->InitializeNarrowText(text, 8, 0.0f);
}

// Which help text the car builder shows (NPC text 0x0045faf0, screen 3):
// p_flags receives the builder's flags (+0x10). In the picker (stage 1) the
// step follows the picker row; stage 0 is 0, stage 2 is 6 and stage 3 is 10.
// STUB: LEGORACERS2 0x0046a000
LegoS32 __fastcall GetSecondaryCarBuilderHelpStep(void* p_object, void*, LegoU32* p_flags)
{
	SecondaryCarSelector* selector = (SecondaryCarSelector*) p_object;
	*p_flags = selector->m_flags;
	switch (selector->m_unk0x08) {
	case 1:
		return GetSecondaryCarPickerHelpStep(selector, NULL);
	case 0:
		return 0;
	case 2:
		return 6;
	case 3:
		return 10;
	}
	return -1;
}

// STUB: LEGORACERS2 0x0046a040
static LegoS32 __fastcall GetSecondaryCarPickerHelpStep(SecondaryCarSelector* p_selector, void*)
{
	SelectionGridChoice choice;
	GetSelectionGridChoice(&p_selector->m_grid, NULL, (LegoU32*) &choice);
	switch (choice.m_category) {
	case 0:
		return 1;
	case 1:
		return 2;
	case 2:
		return 3;
	case 3:
		return 4;
	case 4:
	case 5:
	case 6:
	case 7:
	case 8:
		return 5;
	case 9:
		return 7;
	case 10:
		return 8;
	case 11:
		return 9;
	}
	return -1;
}

// FUNCTION: LEGORACERS2 0x0046a200
static LegoS32 __stdcall FindSecondaryChassisTag(const CharBuffer128* p_path)
{
	for (LegoS32 index = 0; index < 41; ++index) {
		if (ContainsSeatPositionTag(g_secondaryChassisTags[index], p_path->m_data)) {
			return index;
		}
	}
	return -1;
}
