#ifndef LR2_GAMECONTROLLER_H
#define LR2_GAMECONTROLLER_H

#include "game/objects/gamemanager.h"

// Working names for the embedded records; their complete gameplay roles are
// still being traced. Fields not written by a retail constructor stay untouched.
struct GameControllerName {
	GameControllerName* Initialize();
	GameControllerName* SetNarrowText(const LegoChar* p_text);
	GameControllerName* SetWideText(const LegoU16* p_text);
	LegoU16 m_text[9];
	undefined m_unk0x12[2];
};
DECOMP_SIZE_ASSERT(GameControllerName, 0x14);

struct GameControllerScore {
	GameControllerScore* Initialize();
	GameControllerName m_name;
	LegoFloat m_value;
};
DECOMP_SIZE_ASSERT(GameControllerScore, 0x18);

struct GameControllerPair {
	LegoU32 m_first;
	LegoU32 m_second;
};
class InputController;
struct GameControllerPairGroups {
	void ConfigureControllerInputBindings(InputController* p_controller);
	void Initialize();
	LegoU32 m_index;
	LegoU32 m_enabled;
	LegoU32 m_unk0x08;
	GameControllerPair m_pairs[2];
	GameControllerPair m_firstGroups[9];
	GameControllerPair m_secondGroups[9];
};
DECOMP_SIZE_ASSERT(GameControllerPairGroups, 0xac);

struct GameControllerSelection {
	void UnlockAllSecondaryWorlds();
	void UnlockAllSecondaryRewards();
	void MergeSecondarySelection(const GameControllerSelection* p_source);
	void Initialize();
	LegoS32 GetWorldUnlockOrder(LegoS32 p_world) const;
	void UnlockWorld(LegoU32 p_world);
	void UnlockTrack(LegoU32 p_world, LegoU32 p_track);
	LegoBool32 IsTrackUnlocked(LegoU32 p_world, LegoU32 p_track) const;
	void UnlockReward(LegoU32 p_world, LegoU32 p_reward, LegoU32 p_includeBonus);
	LegoBool32 HasReward(LegoU32 p_world, LegoU32 p_reward) const;
	void SetBonusCompleted(LegoU32 p_world, LegoU32 p_variant);
	LegoBool32 IsBonusCompleted(LegoU32 p_world, LegoU32 p_variant) const;
	void UnlockDefaults(LegoU32 p_includeFinalTrack, LegoU32 p_rewards);
	LegoS32 m_values[8];
};
DECOMP_SIZE_ASSERT(GameControllerSelection, 0x20);

struct GameControllerItem {
	GameControllerItem* Initialize();
	undefined m_data[0x14];
};
struct GameControllerItemBlock {
	GameControllerItem m_items[36];
	undefined m_unk0x2d0[0x2f4 - 0x2d0];
};
DECOMP_SIZE_ASSERT(GameControllerItemBlock, 0x2f4);

struct GameControllerPlayerBlock {
	GameControllerItem m_items[36];
	undefined m_unk0x2d0[0x2e0 - 0x2d0];
	LegoU32 m_state[4];
	undefined m_unk0x2f0[0x344 - 0x2f0];
};
DECOMP_SIZE_ASSERT(GameControllerPlayerBlock, 0x344);

struct LocalizedStringTable;
class BitmapFontSet;
class InputController;
struct ControllerViewport;
struct GameObjectModelBinding;
struct PhysicalLifecycleState;
struct StoryManager;
struct ControllerEventRecordTable;

struct GameObject;
struct GameController : GameObject {
	void RegisterTrackTextureAnimation(GameObjectModelBinding* p_binding, PhysicalLifecycleState* p_lifecycle, LegoS32 p_resourceId);
	void UnregisterTrackTextureAnimation(GameObjectModelBinding* p_binding);
	void RegisterCharacterVisualBindingAssociation(void* p_binding, LegoFloat p_value);
	void SetCharacterVisualBindingAssociationValue(void* p_binding, LegoFloat p_value);
	void UnregisterCharacterVisualBindingAssociation(void* p_binding);
	void TakeControllerFromRacer(GameObject* p_racer);
	void SetRacerInputRecorded(GameObject* p_racer, LegoU32 p_record);
	void GiveControllerToRacer(GameObject* p_racer);
	void ResetControllerSelectionWidgets();
	void RefreshControllerSelection();
	void CreateInGameManagers(LegoFloat p_progressStart, LegoFloat p_progressEnd);
	void PrepareFoyerControllerScene();
	void ResetControllerSelection();
	void PrepareControllerSelection();
	void InitializeGameControllerDefaults();
	// Retail members that never read the controller (game/state/gamepreferences*.cpp,
	// io/files/userdatapath.cpp): callers pass the controller in ECX.
	void ConfigureGameScreenshotDirectory();
	LegoBool32 AccessGameLanguagePreference(LegoU32 p_write, LegoS32* p_language);
	LegoBool32 GetRegistryMediaPath(const LegoChar** p_path, LegoU32 p_useCdPath);
	LegoBool32 HasCdLanguageExport();
	void InitializeLocalizedPlayerNames(); // game/session/gamecontrollerplayernames.cpp
	void BuildUserDataPath(LegoChar* p_path, LegoBool32 p_createDirectories);
	void UpdateControllerScene();
	void ReleaseControllerSceneResources(LegoU32 p_mode);
	void LoadControllerSceneResources(LegoU32 p_mode);
	void PrepareControllerSceneChildren();
	void PrepareSelectedGameModeScene();
	void DestroyTrack();
	void ReinitializeRaceObjects();
	void ResetGameControllerSession();
	void InitializeControllerBindingProfile(GameControllerPairGroups*, LegoU32 p_enabled, LegoU32 p_index);
	void CreateControllerCameras();
	void* BuildControllerModeTemplate(LegoS32);
	void CreateCamera(
		LegoU32 p_index,
		const ControllerViewport* p_viewport,
		LegoS32 p_shadowState,
		LegoU32 p_addListener
	);
	void ApplyFonts();
	void ResetInGameManagers();
	GameController(GameObjectTemplate* p_template);
	~GameController();
	void Initialize();
	void Remove();
	void PlayStartupMovies();
	LegoU32 Update(LegoU32 p_elapsed);

	LegoU32 m_state;          // 0x58
	LegoU32 m_stateStarted;   // 0x5c
	LegoS32 m_requestedState; // 0x60
	LegoU32 m_startupReady;   // 0x64
	LegoU32 m_unk0x68;
	GameObject* m_pauseDetector; // 0x6c
	void* m_unk0x70;
	LocalizedStringTable* m_localizedStrings; // 0x74
	GameObject* m_secondaryManager;           // 0x78
	GameObject* m_raceManager;                // 0x7c
	GameObject* m_battleManager;              // 0x80
	GameObject* m_foyerManager;               // 0x84
	void* m_unk0x88;
	StoryManager* m_unk0x8c; // the Adventure manager (game/session/storymanager.h)
	ControllerEventRecordTable* m_unk0x90; // the frontend's texture records
	GameObject* m_textBoxManager;  // 0x94
	GameObject* m_npcTextManager;  // 0x98
	GameObject* m_bodypartManager; // 0x9c
	GameObject* m_brickPool;      // 0xa0, in-game brick pool (PS2 LegoUniqueBlocks)
	GameObject* m_effectsManager; // 0xa4
	GameObject* m_secondaryFxManager; // 0xa8; deliberately not initialized here
	GameObject* m_weaponsManager; // 0xac
	GameObject* m_menuManager; // 0xb0
	void* m_unk0xb4;
	GameObject* m_networkApp; // 0xb8
	GameObject* m_bonusGameManager; // 0xbc
	GameObject* m_killSphereSupervisor; // 0xc0
	GameObject* m_reverbManager;        // 0xc4
	GameObject* m_unk0xc8;
	BitmapFontSet* m_fontSet;
	GameObject* m_collisionSfxManager; // 0xd0
	void* m_unk0xd4;
	void* m_unk0xd8;
	LegoU32 m_unk0xdc;
	LegoS32 m_unk0xe0;
	GameObject* m_cameras[3]; // 0xe4, created at 0x00408a10
	InputController* m_controllers[8]; // 0xf0
	void* m_playerProfiles[8];         // 0x110
	undefined m_unk0x130[4];
	GameControllerName m_names[2]; // 0x134
	undefined m_unk0x15c[0x1e4 - 0x15c];
	GameControllerPairGroups m_pairGroups[2]; // 0x1e4
	LegoU32 m_graphicsQuality;                // 0x33c
	LegoU32 m_unk0x340;
	LegoU32 m_unk0x344;
	LegoU32 m_unk0x348;
	LegoU32 m_unk0x34c;
	GameControllerSelection m_selection; // 0x350
	LegoU32 m_unk0x370;
	GameControllerScore m_scores[3][25]; // 0x374
	undefined m_unk0xa7c[0xaa0 - 0xa7c];
	GameControllerItemBlock m_itemBlocks[39]; // 0xaa0
	GameControllerItem m_lastBlockItems[36];  // 0x7dcc
	LegoU32 m_blockState[2][4];               // 0x809c
	LegoU32 m_unk0x80bc[4];
	LegoU32 m_unk0x80cc;
	LegoU32 m_unk0x80d0[5];
	LegoU32 m_settingsCookie; // 0x80e4
	undefined m_unk0x80e8[0x817c - 0x80e8];
	GameControllerPlayerBlock m_playerBlocks[8]; // 0x817c
	undefined m_unk0x9b9c[0x9bdc - 0x9b9c];
	GameObject* m_screenPrinter; // 0x9bdc
};
DECOMP_STATIC_ASSERT(offsetof(GameController, m_names) == 0x134);
DECOMP_STATIC_ASSERT(offsetof(GameController, m_pairGroups) == 0x1e4);
DECOMP_STATIC_ASSERT(offsetof(GameController, m_scores) == 0x374);
DECOMP_STATIC_ASSERT(offsetof(GameController, m_lastBlockItems) == 0x7dcc);
DECOMP_STATIC_ASSERT(offsetof(GameController, m_blockState) == 0x809c);
DECOMP_STATIC_ASSERT(offsetof(GameController, m_playerBlocks) == 0x817c);
DECOMP_SIZE_ASSERT(GameController, 0x9be0);

struct GameControllerDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_size)(GameObject*, void*);
};
extern const GameControllerDispatch g_gameControllerDispatch;
// Retail constructs the controller in place in static storage at 0x005543f8 and
// addresses that storage directly; a reference global would add a pointer load.
extern LegoU32 g_gameControllerStorage[];
#define g_gameController (*(GameController*) g_gameControllerStorage)
extern GameObjectTemplate g_gameControllerTemplate;
#endif
