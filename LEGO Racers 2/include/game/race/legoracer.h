#ifndef LR2_LEGORACER_H
#define LR2_LEGORACER_H

#include "game/objects/gamemanager.h"
#include "math/packedquaternion.h"
#include "math/quaternion.h"
#include "math/vector3.h"

struct AudioSourceRecord;
struct CheckPointRacer;
struct InputDeviceRecord;
struct LegoRacer;

// The racer description CreateARacer (0x004487b0) fills in from the session's
// player record and hands to the racer constructor. Retail keeps one per
// player in GameController::m_playerProfiles (+0x110).
struct LegoRacerTemplate {
	GameObjectTemplate m_base; // 0x00, m_first is "Player %d"
	LegoS32 m_controllerIndex; // 0x34, player record +0x00
	LegoU32 m_networkId;       // 0x38, player record +0x04
	LegoS32 m_type;            // 0x3c, player record +0x08: 1, 3, 5, 6 normal, 2 mech, 4 berg
	LegoS32 m_control;         // 0x40, player record +0x0c: 1 player, 2 computer
	LegoU32 m_ghostFlags;      // 0x44, player record +0x18: bits 0-1 player, 3-4 ghost mode
	GameObject* m_camera;      // 0x48, GameController::m_cameras[record +0x10], or NULL
	LegoU32 m_unk0x4c;         // 0x4c, player record +0x1c
	LegoU32 m_unk0x50;         // 0x50, player record +0x338
	LegoU32 m_unk0x54;         // 0x54, player record +0x33c (a float in the racer)
	LegoU32 m_unk0x58;         // 0x58, player record +0x340
};
DECOMP_SIZE_ASSERT(LegoRacerTemplate, 0x5c);

// One frame of controls: two button bytes (high byte first) and two axes in
// -127..127. Retail builds one in line wherever it is used (0x00448750 sets
// an axis).
struct RacerControlData {
	RacerControlData();
	void SetAxis(LegoS32 p_axis, LegoFloat p_value);

	LegoU8 m_buttons[2]; // 0x00
	LegoS8 m_axes[2];    // 0x02
};
DECOMP_SIZE_ASSERT(RacerControlData, 0x04);

inline RacerControlData::RacerControlData()
{
	for (LegoS32 axis = 0; axis < 2; axis++) {
		SetAxis(axis, 0.0f);
	}
	m_buttons[0] = 0;
	m_buttons[1] = 0;
}

// The buttons pressed this frame and the stick directions, worked out from
// the last two frames of controls (0x004b92b0, the same record as
// SecondaryManagerMediaSlot).
struct RacerControlEdges {
	LegoU32 m_buttons;        // 0x00
	LegoU32 m_pressedButtons; // 0x04
	LegoU32 m_directions;     // 0x08, 1 left, 2 right, 4 up, 8 down
	LegoU32 m_newDirections;  // 0x0c
};
DECOMP_SIZE_ASSERT(RacerControlEdges, 0x10);

// The racer's rage: collecting a hundred studs (+0xf4) starts a short rage
// that sets flag 4 of the racer flags until it runs out. PS2
// LegoRacer::CheckRage is 0x0044cbe0.
struct RacerRage {
	RacerRage();
	void Reset();
	void Update();

	LegoFloat m_time;   // 0x00, seconds left
	LegoFloat m_amount; // 0x04, 0..1, twice the time left
	LegoRacer* m_owner; // 0x08
	Vector3 m_up;       // 0x0c, (0, 1, 0) after a reset
};
DECOMP_SIZE_ASSERT(RacerRage, 0x18);

// An overlay texture drawn over the racer's model (the shield).
struct RacerOverlay {
	LegoS32 m_mode;    // 0x00, -1 when off
	LegoS16 m_texture; // 0x04, -1 when off
	LegoU8 m_unk0x06;  // 0x06, 0x0f from the constructor
	LegoU8 m_unk0x07;  // 0x07, 3 from the constructor
};
DECOMP_SIZE_ASSERT(RacerOverlay, 0x08);

// One recorded ghost frame.
struct RacerGhostFrame {
	Vector3 m_position;            // 0x00
	PackedQuaternion m_orientation; // 0x0c
};
DECOMP_SIZE_ASSERT(RacerGhostFrame, 0x10);

// A racer's ghost: records every third frame of a lap and replays the best
// one (PS2 RacerGhostCar). Created by CreateARacer when the player record asks
// for one; mode 1 records, mode 2 replays the recording of the racer in
// m_player.
struct RacerGhost {
	enum {
		e_frameCapacity = 0x4650
	};

	RacerGhost(LegoU32 p_flags);
	void Reset(LegoRacer* p_racer);
	void Replay(LegoRacer* p_racer);
	void Record();
	void FinishLap(LegoU32 p_bestLap);

	LegoU32 m_active;                          // 0x00, replaying
	LegoU32 m_count;                           // 0x04, frames in the recording
	LegoU32 m_tick;                            // 0x08, game frames since the start
	LegoU32 m_index;                           // 0x0c, next frame to record or replay
	LegoU32 m_interval;                        // 0x10, game frames per recorded frame at the end
	RacerGhostFrame m_frames[e_frameCapacity]; // 0x14
	Vector3 m_position;                        // 0x46514
	Quaternion m_orientation;                  // 0x46520
	LegoU32 m_mode;                            // 0x46530, 1 record, 2 replay
	LegoU32 m_player;                          // 0x46534
};
DECOMP_SIZE_ASSERT(RacerGhost, 0x46538);
DECOMP_STATIC_ASSERT(offsetof(RacerGhost, m_position) == 0x46514);

// A racer: one player's or computer's driver and its controls, AI object,
// sounds, shield and ghost. The drivable object (the car or the mech) is in
// m_mobile; LegoNormalRacer (0x208 bytes, types 1, 3, 5 and 6), LegoMechRacer
// and LegoBergRacer (0x228 bytes) derive from it. PS2 LegoRacer; retail
// table 0x005318b0 (abstract: slots +0x5c to +0x80 are pure).
struct LegoRacer : GameObject {
	LegoU32 UpdateLegoRacer(LegoFloat p_elapsed);
	LegoRacer(LegoRacerTemplate* p_template);

	void Initialize();
	void Remove();
	LegoU32 Update(LegoFloat p_elapsed);
	void AddPower(LegoFloat p_amount);
	void UpdatePower(LegoFloat p_elapsed);
	void ProcessMessage(const CharBuffer24* p_name, void* p_value);
	const LegoU32* GetCharacterControllerInput(LegoU32 p_forceLive);
	void LoadSounds();
	void ReleaseSounds();
	void PlaySoundEffect(LegoS32 p_sound);
	void SetOverlay(const RacerOverlay* p_overlay);
	void SetOverlayMaterial(LegoS32 p_material);
	void ClearOverlay();
	void ClearOverlayMaterial();
	void LoadShield();
	void ReleaseShield();
	void UpdateShield();
	void ActivateShield(LegoFloat p_unused);
	LegoU32 CanUseShield();
	LegoU32 IsWeapon7Active();

	// Sound indices for PlaySoundEffect.
	enum {
		e_soundCheckPoint = 0,
		e_soundFinalLap = 1,
		e_soundWin = 2,
		e_soundLose = 3,
		e_soundGoldenBrick = 4,
		e_soundCarBonus = 5,
		e_soundCount = 6
	};

	LegoS32 m_controllerIndex;        // 0x058, GameController::m_controllers index (< 8)
	LegoU32 m_networkId;              // 0x05c
	LegoU32 m_unk0x60;                // 0x060, (controller index + 8) << 7; a ghost copies its racer's
	LegoS32 m_type;                   // 0x064, LegoRacerTemplate::m_type (2 = mech)
	LegoS32 m_control;                // 0x068, 1 player, 2 computer; 3 counts as a player, 4 a ghost
	LegoS32 m_player;                 // 0x06c, the control the race started with (1 for a person)
	LegoFloat m_ghostAlpha;           // 0x070, 0 for a live racer, 0.75 or 1 for a replaying ghost
	LegoU32 m_unk0x74;                // 0x074
	LegoFloat m_unk0x78;              // 0x078, above 0: may use the shield
	LegoU32 m_unk0x7c;                // 0x07c
	LegoU32 m_unk0x80;                // 0x080, 1
	LegoU32 m_unk0x84;                // 0x084
	void* m_aiSupervisor;             // 0x088
	GameObject* m_aiObject;           // 0x08c, created in the supervisor for m_mobile
	CharBuffer24 m_aiClassName;       // 0x090, "cINVALIDAIObject" until a derived class sets it
	GameObject* m_camera;             // 0x0a8
	LegoU32 m_unk0xac;                // 0x0ac, 1 in the foyer when there is a camera
	RacerControlData m_playerControl; // 0x0b0
	RacerControlEdges m_playerEdges;  // 0x0b4
	RacerControlData m_aiControl;     // 0x0c4
	RacerControlEdges m_aiEdges;      // 0x0c8
	LegoU32 m_racerFlags;             // 0x0d8, 2 timer +0x19c running, 4 rage, 0x100 button 0x40 held
	LegoS32 m_action;                 // 0x0dc, 5 while suspended (0x0044a4c0)
	LegoS32 m_savedAction;            // 0x0e0
	LegoFloat m_unk0xe4;              // 0x0e4, 1.0
	LegoU32 m_unk0xe8;                // 0x0e8
	LegoU32 m_unk0xec;                // 0x0ec
	LegoU8 m_unk0xf0[4];              // 0x0f0
	LegoU16 m_studs;                  // 0x0f4, 100 starts the rage
	LegoU16 m_unk0xf6;                // 0x0f6, 2
	RacerRage m_rage;                 // 0x0f8
	LegoFloat m_unk0x110;             // 0x110, runs down at 0.4 per second
	LegoU32 m_ghostPlayer;            // 0x114
	LegoU32 m_ghostMode;              // 0x118
	RacerGhost* m_ghost;              // 0x11c, heap block freed with the track
	CheckPointRacer* m_progress;      // 0x120, its checkpoint supervisor record
	LegoU32 m_unk0x124;               // 0x124
	LegoFloat m_catchUp;              // 0x128, speed scale set by the catch-up rule
	LegoFloat m_unk0x12c;             // 0x12c, 90.0
	Vector3 m_mobileOffset;               // 0x130
	Quaternion m_mobileTilt;            // 0x13c
	Vector3 m_position;               // 0x14c, slot +0x54
	Quaternion m_orientation;         // 0x158, slot +0x58
	undefined m_unk0x168[0x180 - 0x168];
	Vector3 m_unk0x180;               // 0x180, (0, 200, 0)
	undefined m_unk0x18c[0x190 - 0x18c];
	LegoFloat m_power;                // 0x190, 0..1 (0x0044a160)
	LegoFloat m_powerLevel;           // 0x194, 0.5 at full power, else 0.25
	LegoFloat m_powerRequest;         // 0x198, cleared every frame
	LegoFloat m_hitCooldown;             // 0x19c, timers counting down to 0
	LegoFloat m_weaponDelay;             // 0x1a0
	LegoFloat m_unk0x1a4;             // 0x1a4
	LegoFloat m_shieldTime;           // 0x1a8, seconds left
	LegoFloat m_shieldDuration;       // 0x1ac
	LegoFloat m_shieldAlpha;          // 0x1b0
	LegoS32 m_shieldTexture;          // 0x1b4, -1 when the racer has no shield
	LegoS32 m_shieldMaterial;         // 0x1b8
	LegoU32 m_unk0x1bc;               // 0x1bc, 1
	LegoU32 m_unk0x1c0;               // 0x1c0
	RacerOverlay m_overlay;           // 0x1c4
	LegoS32 m_overlayMaterial;        // 0x1cc
	AudioSourceRecord* m_sounds[6];   // 0x1d0, e_sound* order
	GameObject* m_mobile;             // 0x1e8, the object the AI supervisor drives
	LegoU32 m_unk0x1ec;               // 0x1ec
	InputDeviceRecord* m_forceFeedback; // 0x1f0, the player's device if it reports force feedback
};
DECOMP_SIZE_ASSERT(LegoRacer, 0x1f4);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_controllerIndex) == 0x58);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_control) == 0x68);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_aiSupervisor) == 0x88);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_aiClassName) == 0x90);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_playerControl) == 0xb0);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_aiEdges) == 0xc8);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_action) == 0xdc);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_rage) == 0xf8);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_ghost) == 0x11c);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_progress) == 0x120);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_catchUp) == 0x128);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_position) == 0x14c);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_unk0x180) == 0x180);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_power) == 0x190);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_shieldTime) == 0x1a8);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_overlay) == 0x1c4);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_sounds) == 0x1d0);
DECOMP_STATIC_ASSERT(offsetof(LegoRacer, m_mobile) == 0x1e8);

// The racer table. Slots +0x5c to +0x80 are pure in the base table and are
// filled by the derived racers.
struct LegoRacerDispatch {
	typedef LegoU32(__fastcall* Size)(GameObject*, void*);
	typedef const Vector3*(__fastcall* Position)(GameObject*, void*);
	typedef const Quaternion*(__fastcall* Orientation)(GameObject*, void*);
	typedef void(__fastcall* SetPosition)(GameObject*, void*, const Vector3*, LegoU32);
	typedef void(__fastcall* SetOrientation)(GameObject*, void*, const Quaternion*, LegoU32);
	typedef void(__fastcall* Action)(GameObject*, void*);
	typedef void(__fastcall* OneArgument)(GameObject*, void*, LegoU32);
	typedef void(__fastcall* FloatArgument)(GameObject*, void*, LegoFloat);
	typedef void(__fastcall* Hit)(GameObject*, void*, LegoS32, LegoFloat, const void*);

	GameObjectDispatchView m_base;   // 0x00
	Size m_size;                     // 0x50, 0x004487a0 in the base table
	Position m_position;             // 0x54
	Orientation m_orientation;       // 0x58
	SetPosition m_setPosition;       // 0x5c, (position, 1) places the racer
	SetOrientation m_setOrientation; // 0x60
	Action m_repair;                 // 0x64
	OneArgument m_unk0x68;           // 0x68
	FloatArgument m_addBoost;        // 0x6c
	Action m_enterCar;               // 0x70, also at the end of a race
	OneArgument m_setCarControlFlags; // 0x74, FreezePlayer (0x004496a0) uses +0x74 to +0x7c
	Action m_unk0x78;                // 0x78
	OneArgument m_setIgnoreControllerInputs; // 0x7c
	Hit m_hit;                       // 0x80, (kind, strength, NULL) when a weapon hits
};
DECOMP_SIZE_ASSERT(LegoRacerDispatch, 0x84);
DECOMP_STATIC_ASSERT(offsetof(LegoRacerDispatch, m_setPosition) == 0x5c);
DECOMP_STATIC_ASSERT(offsetof(LegoRacerDispatch, m_hit) == 0x80);

// Retail table 0x005318b0. Not labelled as data: the slots are fastcall
// bridges.
extern const LegoRacerDispatch g_legoRacerDispatch;

// Fastcall forms of the LegoRacer routines for the derived racers and their
// tables (the object travels in ECX). The table slots of the base table are
// InitializeLegoRacer (+0x10), RemoveLegoRacer (+0x1c),
// LegoRacerProcessMessage (+0x3c), GetLegoRacerSize (+0x50),
// GetLegoRacerPosition (+0x54) and GetLegoRacerOrientation (+0x58).
GameObject* __fastcall ConstructLegoRacer(GameObject* p_this, void*, GameObjectTemplate* p_template); // 4484b0
void __fastcall InitializeLegoRacer(GameObject* p_object, void*);                                    // 448980
void __fastcall RemoveLegoRacer(GameObject* p_object, void*);                                        // 448f40
void __fastcall AddLegoRacerPower(GameObject* p_object, void*, LegoFloat p_amount);                  // 44a160
void __fastcall LegoRacerProcessMessage(GameObject* p_object, void*, LegoU32 p_name, LegoU32 p_value); // 44a280
void __fastcall ActivateLegoRacerShield(GameObject* p_object, void*, LegoFloat p_unused);            // 44afb0

// Fork test option "/autodrive" (not in retail); see legoracer.cpp.
LegoBool32 IsTestAutoDriveEnabled();
LegoU32 __fastcall GetLegoRacerSize(GameObject* p_object, void*);                                    // 4487a0
const Vector3* __fastcall GetLegoRacerPosition(GameObject* p_object, void*);                         // 445f10
const Quaternion* __fastcall GetLegoRacerOrientation(GameObject* p_object, void*);                   // 445f20

// Builds player p_player's racer from its session record and sets it up.
// PS2 LegoRacer::CreateARacer.
LegoRacer* __cdecl CreateARacer(LegoS32 p_player); // 4487b0

// LegoRacer::PlaySoundEffect (0x0044abd0) for callers that hold the racer as a
// plain pointer.
inline void PlayRacerSound(void* p_racer, LegoS32 p_sound)
{
	((LegoRacer*) p_racer)->PlaySoundEffect(p_sound);
}

#endif // LR2_LEGORACER_H
