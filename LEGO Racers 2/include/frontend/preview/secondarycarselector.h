#ifndef LR2_SECONDARYCARSELECTOR_H
#define LR2_SECONDARYCARSELECTOR_H
#include "decomp.h"
#include "frontend/preview/selectiongrid.h"
#include "types.h"

#include <stddef.h>

class BitmapFont;
struct CarDisplay;
struct GameControllerItemBlock;
struct GameObject;
struct GlobalOverlayRecord;
struct ModelResource;
struct SecondaryBrickBuilder;
struct SecondaryManagerMediaState;
class Vector3;

// The car builder (PS2 cCarBuilderManager), owned by the secondary manager
// (+0x6c). Stages: 0 the opening help text, 1 the picker, 2 placing a brick,
// 3 the finished car on show; -1 when closed.
// PS2 CarBuilderManager; called SecondaryCarSelector before round 10.
struct CarBuilderManager {
	void GetCharacterSelectionPosition(Vector3* p_position);
	CarBuilderManager* Construct();    // 0x00467af0
	void Destroy();                    // 0x00467b80
	void Initialise(BitmapFont* p_font, LegoS32 p_carSet);
	void BeginSecondaryCarSelection(LegoU32 p_player, LegoS32 p_carSet, LegoU32 p_canGoBack);
	LegoS32 UpdateSecondaryCarSelection(LegoFloat p_elapsed, SecondaryManagerMediaState* p_input);
	void FinishSecondaryCarSelection();
	void ReleaseSecondaryCarSelector();
	void ReleaseWheelModels();
	void ClearPrebuiltCars();
	void UpdateSecondaryCarCameras(LegoFloat p_elapsed);
	void SaveSecondaryBuiltCar(LegoS32 p_slot);
	void ReturnToSecondaryCarPicker();
	void ReleaseSecondaryCarLighting();
	void ReleaseSecondaryCarFigure();
	void ReleaseSecondaryCarCameras();
	void LoadWheelModels();
	void LoadSecondaryPrebuiltCars();
	LegoS32 GetSecondaryCarPickerHelpStep();
	void SetUpSecondaryCarLighting();
	void SetUpSecondaryCarFigure();
	void SetUpSecondaryCarCameras();
	void SetSecondaryBricksLeftText();
	void BuildSecondaryCarSelectorGrid();
	void UpdateBrickItems();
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
	ScrollingMenu m_grid;                  // 0x490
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
DECOMP_SIZE_ASSERT(CarBuilderManager, 0x27e4);
DECOMP_STATIC_ASSERT(offsetof(CarBuilderManager, m_cars) == 0x34);
DECOMP_STATIC_ASSERT(offsetof(CarBuilderManager, m_spriteSet) == 0x8c);
DECOMP_STATIC_ASSERT(offsetof(CarBuilderManager, m_grid) == 0x490);
DECOMP_STATIC_ASSERT(offsetof(CarBuilderManager, m_texture) == 0x279c);
DECOMP_STATIC_ASSERT(offsetof(CarBuilderManager, m_ambient) == 0x27b8);
DECOMP_STATIC_ASSERT(offsetof(CarBuilderManager, m_character) == 0x27d8);
LegoS32 __fastcall GetSecondaryCarBuilderHelpStep(void*, void*, LegoU32* p_flags);
#endif
