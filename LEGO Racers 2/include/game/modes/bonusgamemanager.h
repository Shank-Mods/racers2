#ifndef LR2_BONUSGAMEMANAGER_H
#define LR2_BONUSGAMEMANAGER_H

#include "game/objects/gamemanager.h"
#include "math/vector3.h"

#include <stddef.h>

struct AudioSourceRecord;
struct FoyerSceneResourceView;
struct LegoNormalRacer;
struct GlobalOverlayRecord;
struct GlobalOverlaySprite;

// The bonus game manager (PS2 BonusGameManager), stored in GameController
// +0xbc. One class per world: Sandy (taxi, SandyBonusGame), Arctic
// (balloons, ArcticBonusGame), Dino, Mars and Xalax (the base layout). A
// bonus game is session mode 4; m_selectedMode is the world and m_track the
// game (1 or 2, m_variant 0 or 1). The player collects pickups (at most
// m_capacity at a time) and drives them to the target before the clock runs
// out. Sandy's pickups are passengers, each with its own drop-off target.
class BonusGameManager : public GameObject {
public:
	LegoU32 RecordBonusBestTime();
	// m_state values.
	enum {
		e_stateIntro = 0,      // the "bonus_intro" event list runs
		e_stateWaitStart = 1,  // waits for a button press (after a release)
		e_statePlaying = 2,    // slot +0x7c every frame
		e_stateEndPause = 3,   // the won / time-out message for 5 s
		e_stateOutro = 4,      // the "bonus_win" / "bonus_lose" event list runs
		e_stateAwardMenu = 5,  // the award menu (0x30) is open
		e_stateAfterAward = 6, // 3 s, then the results menu
		e_stateResults = 7,    // the results menu (0x29) is open
		e_stateIdle = 8        // outside a bonus game
	};

	void SetUpMap();
	void SetUpCounter();
	void UpdateCounter();

	LegoS32 m_needed;                      // 0x058, deliveries that win
	LegoU32 m_won;                         // 0x05c
	LegoU32 m_newlyAwarded;                // 0x060, the story manager recorded a first win
	LegoFloat m_timeLeft;                  // 0x064, the race HUD shows it
	LegoFloat m_timeLimit;                 // 0x068
	LegoFloat m_deliveryDelay;             // 0x06c, one delivery every 0.5 s at the target
	LegoS32 m_capacity;                    // 0x070, pickups carried at once
	LegoS32 m_delivered;                   // 0x074
	LegoS32 m_carried;                     // 0x078
	LegoS32 m_variant;                     // 0x07c, m_track - 1
	LegoS32 m_emptyIconTexture;            // 0x080, the grey carried icon
	LegoS32 m_fullIconTexture;             // 0x084
	Vector3 m_targetPosition;              // 0x088, the "target" object
	LegoU32 m_showTarget;                  // 0x094, Sandy blinks it
	GameObject* m_pickups[16];             // 0x098, "pickup%i" (Sandy: the passengers)
	LegoS32 m_pickupCount;                 // 0x0d8
	const LegoChar* m_modelPath;           // 0x0dc, the pickup model (NULL for Sandy)
	LegoNormalRacer* m_racer;              // 0x0e0, the player's racer
	AudioSourceRecord* m_scoreSound;       // 0x0e4, BONUS_SCORE
	AudioSourceRecord* m_guardSound;       // 0x0e8, BONUS_GUARD
	AudioSourceRecord* m_warnSound;        // 0x0ec, TIMER_WARN
	LegoS32 m_warningIndex;                // 0x0f0, next entry of the warning beep times
	FoyerSceneResourceView* m_eventList;   // 0x0f4, intro or outro event list
	LegoU32 m_state;                       // 0x0f8
	LegoFloat m_timer;                     // 0x0fc
	GlobalOverlayRecord* m_message;        // 0x100, the centred message text
	GlobalOverlaySprite** m_carriedIcons;  // 0x104, five, from the race HUD
	GlobalOverlaySprite* m_map;            // 0x108
	GlobalOverlaySprite** m_pickupMarkers; // 0x10c, sixteen
	GlobalOverlaySprite* m_playerArrow;    // 0x110
	GlobalOverlaySprite* m_targetMarker;   // 0x114
	GlobalOverlaySprite* m_counterIcon;    // 0x118
	GlobalOverlayRecord* m_counterText;    // 0x11c, "delivered/needed"
	LegoFloat m_counterScale;              // 0x120
	LegoS32 m_mapTexture;                  // 0x124
	LegoU32 m_texturesLoaded;              // 0x128
	LegoFloat m_mapPosition[2];            // 0x12c
	LegoFloat m_mapSize[2];                // 0x134
	LegoFloat m_terrainMinimumX;           // 0x13c
	LegoFloat m_terrainMinimumZ;           // 0x140
	LegoFloat m_inverseExtentX;            // 0x144
	LegoFloat m_inverseExtentZ;            // 0x148
	LegoS32 m_arrowTexture;                // 0x14c
	LegoS32 m_pickupTexture;               // 0x150
	LegoS32 m_targetTexture;               // 0x154
	LegoU32 m_buttonsReleased;             // 0x158
};

DECOMP_SIZE_ASSERT(BonusGameManager, 0x15c);
DECOMP_STATIC_ASSERT(offsetof(BonusGameManager, m_needed) == 0x58);
DECOMP_STATIC_ASSERT(offsetof(BonusGameManager, m_pickups) == 0x98);
DECOMP_STATIC_ASSERT(offsetof(BonusGameManager, m_state) == 0xf8);
DECOMP_STATIC_ASSERT(offsetof(BonusGameManager, m_carriedIcons) == 0x104);
DECOMP_STATIC_ASSERT(offsetof(BonusGameManager, m_texturesLoaded) == 0x128);
DECOMP_STATIC_ASSERT(offsetof(BonusGameManager, m_buttonsReleased) == 0x158);

// The Arctic game: carried balloons lower the gravity (0x0054927c), five
// make the car float up; after 8.5 s the balloons are dropped.
class ArcticBonusGame : public BonusGameManager {
public:
	LegoFloat m_gravity;    // 0x15c, the gravity at the start
	LegoFloat m_floatTimer; // 0x160
	LegoS32 m_floatStep;    // 0x164, 0 waiting, 1 message shown, 2 balloons dropped
};

DECOMP_SIZE_ASSERT(ArcticBonusGame, 0x168);

// The Sandy taxi game: one passenger at a time ("pickup%i"), each with its
// own drop-off ("target%i") and event lists "pickup%i" / "dropoff%i".
class SandyBonusGame : public BonusGameManager {
public:
	void StandSandyPassengerUp();
	void EjectSandyPassenger();
	void FinishDelivery();
	void PlacePassengerAtTarget();
	void PlayPassengerRide();
	void SeatPassenger();
	// m_taxiState values.
	enum {
		e_taxiEmpty = 0,
		e_taxiCarrying = 1,
		e_taxiPickupScene = 2,
		e_taxiDropOffScene = 3
	};
	// m_passengerStates values.
	enum {
		e_passengerWaiting = 0, // 1 also waits (after being ejected)
		e_passengerRiding = 2,
		e_passengerDelivered = 3
	};

	GameObject* m_targets[16];            // 0x15c
	undefined4 m_unk0x19c;                // 0x19c
	LegoU32 m_unk0x1a0;                   // 0x1a0, cleared only
	LegoFloat m_sceneTimer;               // 0x1a4
	LegoFloat m_ejectTimer;               // 0x1a8, 3 s after a racer hit the taxi
	FoyerSceneResourceView* m_pickupScene;  // 0x1ac
	FoyerSceneResourceView* m_dropOffScene; // 0x1b0
	LegoS32 m_sceneStep;                  // 0x1b4, 0 fading, 1 the event list runs
	LegoS32 m_passengerStates[16];        // 0x1b8
	LegoS32 m_passenger;                  // 0x1f8, -1 for none
	LegoFloat m_blinkTimer;               // 0x1fc
	LegoS32 m_taxiState;                  // 0x200
	LegoS32 m_markedPassenger;            // 0x204, the nearest waiting passenger, -1 for none
};

DECOMP_SIZE_ASSERT(SandyBonusGame, 0x208);
DECOMP_STATIC_ASSERT(offsetof(SandyBonusGame, m_unk0x1a0) == 0x1a0);
DECOMP_STATIC_ASSERT(offsetof(SandyBonusGame, m_passengerStates) == 0x1b8);
DECOMP_STATIC_ASSERT(offsetof(SandyBonusGame, m_markedPassenger) == 0x204);

// The 36-slot table of the bonus game classes (retail 0x00534574 base,
// 0x00534780 Sandy, 0x00534334 Dino, 0x005343dc Arctic, 0x005346ac Mars,
// 0x00534610 Xalax). Slots +0x00 to +0x50 are the GameObject ones.
struct BonusGameDispatch {
	typedef LegoU32(__fastcall* FrameUpdate)(GameObject*, void*, LegoFloat);
	typedef void(__fastcall* Action)(BonusGameManager*, void*);
	typedef void(__fastcall* Begin)(BonusGameManager*, void*, LegoS32);
	typedef void(__fastcall* Quit)(BonusGameManager*, void*, LegoU32);
	typedef void(__fastcall* Collect)(BonusGameManager*, void*, GameObject*);
	typedef void(__fastcall* Impact)(GameObject*, void*, LegoU32);
	typedef LegoFloat(__fastcall* Gravity)(BonusGameManager*, void*);
	typedef LegoU32(__fastcall* Update)(BonusGameManager*, void*, LegoFloat);

	GameObjectDispatchView::Destroy m_destroy;
	GameObjectDispatchView::TwoArguments m_applyTransform;
	GameObjectDispatchView::Action m_action0x08;
	GameObjectDispatchView::Action m_action0x0c;
	GameObjectDispatchView::Action m_initialize;
	GameObjectDispatchView::Value m_isActive;
	FrameUpdate m_update;
	GameObjectDispatchView::Action m_remove;
	GameObjectDispatchView::Value m_value0x20;
	GameObjectDispatchView::Value m_value0x24;
	GameObjectDispatchView::Action m_action0x28;
	GameObjectDispatchView::Action m_action0x2c;
	GameObjectDispatchView::Action m_draw;
	GameObjectDispatchView::Update m_action0x34;
	GameObjectDispatchView::Value m_value0x38;
	GameObjectDispatchView::TwoArguments m_processMessage;
	GameObjectDispatchView::Value m_value0x40;
	GameObjectDispatchView::ValueTwoArguments m_value0x44;
	GameObjectDispatchView::Update m_updateRegion;
	GameObjectDispatchView::Update m_action0x4c;
	GameObjectDispatchView::Value m_objectSize;    // 0x50
	Begin m_begin;                                 // 0x54, (variant)
	Action m_restart;                              // 0x58
	Quit m_quit;                                   // 0x5c, (from the results menu)
	Action m_loadTextures;                         // 0x60
	Action m_releaseTextures;                      // 0x64
	Collect m_collect;                             // 0x68, "HIT A BONUS PICKUP"
	Action m_hitByRacer;                           // 0x6c, "HIT A RACER" while playing
	Impact m_impact;                               // 0x70, the car hit something (unused)
	Gravity m_gravity;                             // 0x74, the car's gravity
	Action m_deliver;                              // 0x78
	Update m_updatePlaying;                        // 0x7c
	Action m_setUpCarriedIcons;                    // 0x80
	Action m_updateMap;                            // 0x84
	Action m_updateCarriedIcons;                   // 0x88
	Action m_findPickups;                          // 0x8c
};

DECOMP_SIZE_ASSERT(BonusGameDispatch, 0x90);
DECOMP_STATIC_ASSERT(offsetof(BonusGameDispatch, m_begin) == 0x54);
DECOMP_STATIC_ASSERT(offsetof(BonusGameDispatch, m_findPickups) == 0x8c);

inline const BonusGameDispatch* GetBonusGameDispatch(const BonusGameManager* p_manager)
{
	return (const BonusGameDispatch*) p_manager->m_vtable;
}

GameObject* __cdecl CreateBonusGameManager(LegoS32 p_world);                                  // 496760
void __fastcall NotifyBonusGameAwarded(GameObject* p_manager, void*);                         // 497280
void __fastcall SetBonusGameHudObjects(GameObject* p_manager, void*, const void* p_objects); // 497a90
void __fastcall UpdateBonusGameHud(GameObject* p_manager, void*);                             // 498100

#endif // LR2_BONUSGAMEMANAGER_H
