#ifndef LR2_RACEHUD_H
#define LR2_RACEHUD_H

#include "game/objects/gamemanager.h"
#include "math/vector3.h"

struct CheckPointRacer;
struct GlobalOverlayRecord;
struct GlobalOverlaySprite;
struct AudioSourceRecord;
struct LegoRacer;

// The race HUD (PS2 HUDManager / HUD). PrepareSelectedGameModeScene and
// PrepareFoyerControllerScene allocate the manager (0x3f4 bytes) and keep it at
// GameController +0x88. The manager reads "HUD Positions*.txt", loads the HUD
// textures into the controller's record table and creates one RaceHud per
// screen (two in split screen). Every RaceHud draws through the global overlay
// manager's sprites and text records; neither object has a draw slot.

// 73 screen positions read from "game data\HUD\Positions\HUD Positions%s%s.txt"
// (PS2 HUDPositions). A line whose word is "POS" is a position; other lines
// are sizes.
struct RaceHudPositions {
	LegoFloat ParseRaceHudPositionNumber(const LegoChar* p_text);
	void GetRaceHudPositionsFileName(LegoChar* p_path);
	void ReadRaceHudPositions(const LegoChar*);
	const LegoFloat* GetPosition(LegoU32 p_index) const;
	LegoFloat m_values[73][2]; // 0x000
	LegoU32 m_isPosition[73];  // 0x248
};
DECOMP_SIZE_ASSERT(RaceHudPositions, 0x36c);

// Type 9, retail table 0x00530940.
struct RaceHudManager : GameObject {
	void MapPosition(const Vector3* p_position, LegoFloat* p_result);
	void Destruct();

	GameObject* m_huds[2];        // 0x058
	LegoS32 m_hudCount;           // 0x060, 2 when the session has two players
	RaceHudPositions m_positions; // 0x064
	LegoU32 m_mode;               // 0x3d0, template +0x34: 0 race, 1 bonus game, 2 foyer
	LegoFloat m_mapAxis[2];       // 0x3d4, world x/z to map x/y
	LegoFloat m_mapOrigin[2];     // 0x3dc, world x and z of "cMapMarker1"
	LegoFloat m_mapSize[2];       // 0x3e4, the map sprite's size
	LegoFloat m_mapScale[2];      // 0x3ec
};
DECOMP_SIZE_ASSERT(RaceHudManager, 0x3f4);
DECOMP_STATIC_ASSERT(offsetof(RaceHudManager, m_positions) == 0x64);
DECOMP_STATIC_ASSERT(offsetof(RaceHudManager, m_mode) == 0x3d0);
DECOMP_STATIC_ASSERT(offsetof(RaceHudManager, m_mapSize) == 0x3e4);

// One screen's HUD (type 9, retail table 0x00530788). States (+0x58):
// 0 wait for the start, 1 fade in, 2 countdown, 3 race, 4 race over,
// 5 results text shown, 6 replay, 7 idle (no racer yet).
// ConfigureFoyerSceneObjectForController (0x0042f490) attaches the racer.
struct RaceHud : GameObject {
	LegoFloat GetRaceHudWeaponFlashInterval(GameObject* p_weapon);
	void UpdateRaceHudBestLapMessage(LegoFloat p_elapsed);
	void UpdateRaceHudTarget();
	void UpdateRaceHudOpponentWeapons();
	LegoU32 ProjectRaceHudPoint(GameObject* p_object, LegoFloat* p_screen, LegoFloat* p_depth);
	void UpdateRaceHudWeapon(LegoFloat p_elapsed);
	void UpdateRaceHudBonusTime();
	void UpdateRaceHudTimes();
	void ShowRaceHudNetworkResults();
	void UpdateRaceHudArrow(LegoFloat p_elapsed);
	void UpdateRaceHudSpeed();
	void UpdateRaceHudPowerBar(LegoFloat);
	void UpdateRaceHudPlace();
	LegoS32 UpdateRaceHudLapText();
	void UpdateRaceHudBrickCount();
	void ShowRaceHudDisplay();
	LegoFloat GetRaceHudWeaponFlashPeriod(GameObject* p_weapon);
	LegoS32 GetRaceHudPlaceStringIndex(LegoS32);
	void UpdateMapDots();
	void UpdateRecordText();
	void Destruct();

	LegoU32 m_state;                    // 0x058
	LegoFloat m_time;                   // 0x05c, seconds in the state
	RaceHudManager* m_manager;          // 0x060, template +0x34
	LegoRacer* m_racer;                 // 0x064
	CheckPointRacer* m_progress;        // 0x068, the racer's supervisor record
	GameObject* m_camera;               // 0x06c
	GlobalOverlayRecord* m_texts[17];   // 0x070
	GlobalOverlaySprite* m_sprites[59]; // 0x0b4
	GameObject* m_arrow;                // 0x1a0, the 3D checkpoint arrow
	LegoFloat m_arrowTime;              // 0x1a4
	LegoS32 m_arrowMode;                // 0x1a8, 0 at the camera, 1 flying out, 2 at the target, 3 flying back
	Vector3 m_arrowVelocity;            // 0x1ac
	LegoS32 m_arrowTarget;              // 0x1b8, the checkpoint it points at
	LegoFloat m_power;                  // 0x1bc, follows the racer's +0x190
	LegoFloat m_bestLap;                // 0x1c0
	LegoFloat m_bestLapMessageTime;     // 0x1c4
	LegoFloat m_weaponTime;             // 0x1c8
	LegoFloat m_weaponFlashTime;        // 0x1cc
	LegoS32 m_weaponState;              // 0x1d0, -1 idle, 0 spin, 1 held, 2 flash, 3 fade
	LegoS32 m_weaponShown;              // 0x1d4
	LegoS32 m_weaponSpins;              // 0x1d8
	LegoFloat m_weaponSpinInterval;     // 0x1dc
	LegoFloat m_weaponFlashInterval;    // 0x1e0
	LegoS32 m_weaponFlashCount;         // 0x1e4
	LegoFloat m_weaponFlashPeriod;      // 0x1e8
	LegoFloat m_weaponFlashRate;        // 0x1ec
	LegoS32 m_weaponFlashCycles;        // 0x1f0
	LegoFloat m_shownSpeed;             // 0x1f4
	LegoFloat m_speedHoldTime;          // 0x1f8
	AudioSourceRecord* m_spinSound;     // 0x1fc, "Power spin"
	LegoFloat m_projectionX;            // 0x200
	LegoFloat m_projectionY;            // 0x204
};
DECOMP_SIZE_ASSERT(RaceHud, 0x208);
DECOMP_STATIC_ASSERT(offsetof(RaceHud, m_texts) == 0x70);
DECOMP_STATIC_ASSERT(offsetof(RaceHud, m_sprites) == 0xb4);
DECOMP_STATIC_ASSERT(offsetof(RaceHud, m_arrow) == 0x1a0);
DECOMP_STATIC_ASSERT(offsetof(RaceHud, m_power) == 0x1bc);
DECOMP_STATIC_ASSERT(offsetof(RaceHud, m_weaponState) == 0x1d0);
DECOMP_STATIC_ASSERT(offsetof(RaceHud, m_spinSound) == 0x1fc);

void* __fastcall ConstructControllerHudManager(void*, void*, GameObjectTemplate*); // 432e40

#endif // LR2_RACEHUD_H
