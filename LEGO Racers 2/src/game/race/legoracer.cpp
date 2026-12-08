#include "game/race/legoracer.h"

#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "core/application/commandline.h"
#include "core/strings/charbuffer128.h"
#include "frontend/preview/characterselectionposition.h"
#include "frontend/secondary/secondarymanager.h"
#include "game/ai/aisupervisor.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameeventnames.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/race/legobergracer.h"
#include "game/race/legomechracer.h"
#include "game/race/legonormalracer.h"
#include "game/race/racemanager.h"
#include "game/recording/controllerrecordingservice.h"
#include "game/session/gamecontrollerplayers.h"
#include "game/session/gamecontrollersession.h"
#include "game/session/storymanager.h"
#include "game/weapons/weaponsmanager.h"
#include "game/world/checkpoints.h"
#include "input/controller/inputcontrollermanager.h"
#include "math/floatround.h"
#include "math/matrix3.h"
#include "memory/memoryheap.h"
#include "network/networkdeferred.h"
#include "physics/dynamics/physicallifecycle.h"
#include "physics/timing/simulationtiming.h"
#include "render/core/renderer.h"
#include "scene/camera/controllercamera.h"

#include <new.h>
#include <stdio.h>
#include <string.h>

// LegoRacer, the racer core (retail 0x004484b0-0x0044b0d0 and the rage
// routines at 0x0044cb80-0x0044cc60), the racer builder and the ghost.

extern "C" int __cdecl _purecall(void);
__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_originalAddress);

GameObject* __cdecl FindGameObjectByName(const LegoChar* p_name, LegoU32 p_unused, const LegoU32* p_typeMask); // 4a37f0
void __fastcall ApplyFoyerSceneStateMode(GameObject* p_state, void*, LegoU32 p_mode); // 4496a0, LegoRacer::FreezePlayer
void __fastcall IgnoreAIObjectSleeping(void*, void*, LegoU32, LegoU32);               // 489970
LegoU32 __fastcall IsFoyerModeProgressSet(const LegoU32* p_flags, void*, LegoU32 p_mode); // 410e70


// The step the rage runs down by (0x005790d4, game/runtime/gamemovement.cpp).
extern LegoFloat g_currentSimulationStep;

// The AI object fields the racer touches (cAIObject and its derived classes).
struct RacerAIObjectView : GameObject {
	GameObject* m_mobile;              // 0x058
	LegoU32 m_control;                 // 0x05c, the control word the racer reads
	AISupervisor* m_supervisor;        // 0x060
	LegoU32 m_flag;                    // 0x064
	AISection* m_section;              // 0x068, the AI section it is in
	LegoS32 m_record;                  // 0x06c, the route point of that section
	undefined m_unk0x70[0x218 - 0x70];
	LegoU32 m_unk0x218;                // 0x218, 1 after a checkpoint
	Vector3 m_resetPosition;           // 0x21c
	Quaternion m_resetOrientation;     // 0x228
	LegoU32 m_unk0x238;                // 0x238
	undefined m_unk0x23c[0x270 - 0x23c];
	AISection* m_previousSection;      // 0x270
	LegoS32 m_previousRecord;          // 0x274
};
DECOMP_STATIC_ASSERT(offsetof(RacerAIObjectView, m_section) == 0x68);
DECOMP_STATIC_ASSERT(offsetof(RacerAIObjectView, m_unk0x218) == 0x218);
DECOMP_STATIC_ASSERT(offsetof(RacerAIObjectView, m_previousSection) == 0x270);

inline PhysicalLifecycleState* GetMobileBody(GameObject* p_mobile)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_mobile + 0x58);
}

inline StartupPlayerSettings* GetPlayerRecord(LegoS32 p_player)
{
	return (StartupPlayerSettings*) ((LegoU8*) g_gameControllerSession + 0x4c) + p_player;
}

inline LegoRacer* GetSessionRacer(LegoU32 p_player)
{
	return (LegoRacer*) g_gameControllerSession->m_unk0x28[p_player];
}

// A table slot by byte offset, for objects whose tables are not typed here.
typedef void(__fastcall* RacerObjectAction)(GameObject*, void*);
typedef void(__fastcall* RacerObjectOneArgument)(GameObject*, void*, LegoU32);
inline const void* GetObjectSlot(GameObject* p_object, LegoU32 p_offset)
{
	return (const LegoU8*) p_object->m_vtable + p_offset;
}

union RacerFloatBits {
	LegoFloat m_float;
	LegoU32 m_word;
};

// The racer that ducked the music for its fanfare, and for how long.
// GLOBAL: LEGORACERS2 0x0056ec44
static LegoFloat g_racerMusicDuckTime;
// GLOBAL: LEGORACERS2 0x0056ec48
static LegoFloat g_racerMusicVolume;
// GLOBAL: LEGORACERS2 0x0056ec4c
static LegoRacer* g_racerMusicDuckOwner;

// The rage lasts this long.
// GLOBAL: LEGORACERS2 0x00531b04
static const LegoFloat g_rageDuration = 1.0f;
// Its inverse, computed at start-up (static initializer 0x0044cb60).
// GLOBAL: LEGORACERS2 0x0056ecc8
static LegoFloat g_rageRate = 1.0f / g_rageDuration;

static LegoU32 __fastcall LegoRacerUpdateSlot(GameObject* p_object, void*, LegoU32 p_elapsed)
{
	RacerFloatBits elapsed;
	elapsed.m_word = p_elapsed;
	return ((LegoRacer*) p_object)->Update(elapsed.m_float);
}

// GLOBAL: LEGORACERS2 0x005318b0
extern const LegoRacerDispatch g_legoRacerDispatch = {
	{&GameObjectBaseDestroy,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeLegoRacer,
	 &GameObjectBaseTrue,
	 &LegoRacerUpdateSlot,
	 &RemoveLegoRacer,
	 &GameObjectBaseZero,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseDrawChild,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &LegoRacerProcessMessage,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 &GameObjectBaseNoOpOneArgument},
	&GetLegoRacerSize,
	&GetLegoRacerPosition,
	&GetLegoRacerOrientation,
	(LegoRacerDispatch::SetPosition) _purecall,
	(LegoRacerDispatch::SetOrientation) _purecall,
	(LegoRacerDispatch::Action) _purecall,
	(LegoRacerDispatch::OneArgument) _purecall,
	(LegoRacerDispatch::FloatArgument) _purecall,
	(LegoRacerDispatch::Action) _purecall,
	(LegoRacerDispatch::OneArgument) _purecall,
	(LegoRacerDispatch::Action) _purecall,
	(LegoRacerDispatch::OneArgument) _purecall,
	(LegoRacerDispatch::Hit) _purecall
};

inline const LegoRacerDispatch* GetRacerDispatch(LegoRacer* p_racer)
{
	return (const LegoRacerDispatch*) p_racer->m_vtable;
}

// Hands the game controller's input controller for the racer's player to the
// racer (index 0 of its own controllers). PS2 GameManager::AddRacerControl
// is not mapped; the name is a working one.
// FUNCTION: LEGORACERS2 0x00409fc0
void GameController::GiveControllerToRacer(GameObject* p_racer)
{
	LegoS32 index = ((LegoRacer*) p_racer)->m_controllerIndex;
	if (index < 8) {
		g_inputControllerManager->RebindController((LegoU32) this, (LegoU32) p_racer, index, 0);
	}
}

// The reverse of GiveControllerToRacer, when the racer is removed.
// FUNCTION: LEGORACERS2 0x00409fe0
void GameController::TakeControllerFromRacer(GameObject* p_racer)
{
	LegoS32 index = ((LegoRacer*) p_racer)->m_controllerIndex;
	if (index < 8) {
		g_inputControllerManager->RebindController((LegoU32) p_racer, (LegoU32) this, 0, index);
	}
}

// Slot +0x54 of the base table (the mech racer's table shares it).
// Retail 0x00445f10 (inside the inventory entry at 0x00445ef0).
const Vector3* __fastcall GetLegoRacerPosition(GameObject* p_object, void*)
{
	return &((LegoRacer*) p_object)->m_position;
}

// Slot +0x58 of the base table.
// Retail 0x00445f20 (inside the inventory entry at 0x00445ef0).
const Quaternion* __fastcall GetLegoRacerOrientation(GameObject* p_object, void*)
{
	return &((LegoRacer*) p_object)->m_orientation;
}

// STUB: LEGORACERS2 0x004484b0
LegoRacer::LegoRacer(LegoRacerTemplate* p_template) : GameObject(e_gameObjectClass9, &p_template->m_base, NULL)
{
	m_controllerIndex = p_template->m_controllerIndex;
	m_networkId = p_template->m_networkId;
	m_type = p_template->m_type;
	m_control = p_template->m_control;
	m_player = p_template->m_control;
	m_ghostAlpha = 0.0f;
	m_unk0x74 = p_template->m_unk0x50;
	*(LegoU32*) &m_unk0x78 = p_template->m_unk0x54;
	m_unk0x7c = p_template->m_unk0x58;
	m_unk0x80 = 1;
	m_unk0x84 = 0;
	m_aiSupervisor = NULL;
	m_aiObject = NULL;
	m_camera = p_template->m_camera;
	m_unk0xac = 0;
	m_playerEdges.m_newDirections = 0;
	m_playerEdges.m_directions = 0;
	m_playerEdges.m_pressedButtons = 0;
	m_playerEdges.m_buttons = 0;
	m_aiEdges.m_newDirections = 0;
	m_aiEdges.m_directions = 0;
	m_aiEdges.m_pressedButtons = 0;
	m_aiEdges.m_buttons = 0;
	m_racerFlags = 0;
	m_unk0xe4 = 1.0f;
	m_unk0xe8 = 0;
	m_unk0xec = 0;
	m_unk0xf0[0] = 0;
	m_unk0xf0[1] = 0;
	m_unk0xf0[2] = 0;
	m_unk0xf0[3] = 0;
	m_studs = 0;
	m_unk0xf6 = 2;
	m_unk0x110 = 0.0f;
	m_progress = NULL;
	m_unk0x124 = 0;
	m_catchUp = 1.0f;
	m_mobileOffset.m_x = 0.0f;
	m_mobileOffset.m_y = 0.0f;
	m_mobileOffset.m_z = 0.0f;
	m_mobileTilt.m_x = 0.0f;
	m_mobileTilt.m_y = 0.0f;
	m_mobileTilt.m_z = 0.0f;
	m_mobileTilt.m_w = 1.0f;
	m_position.m_x = 0.0f;
	m_position.m_y = 0.0f;
	m_position.m_z = 0.0f;
	m_orientation.m_x = 0.0f;
	m_orientation.m_y = 0.0f;
	m_orientation.m_z = 0.0f;
	m_orientation.m_w = 1.0f;
	m_power = 0.0f;
	m_powerLevel = 0.0f;
	m_powerRequest = 0.0f;
	m_shieldTexture = -1;
	m_unk0x1bc = 1;
	m_unk0x1c0 = 0;
	m_overlay.m_mode = -1;
	m_overlay.m_texture = -1;
	m_overlay.m_unk0x06 = 0x0f;
	m_overlay.m_unk0x07 = 3;
	m_unk0x1ec = 0;
	m_forceFeedback = NULL;
	m_vtable = &g_legoRacerDispatch.m_base;
	m_mobileTilt.Normalize();
	m_unk0x60 = (m_controllerIndex + 8) << 7;
	m_aiClassName = CharBuffer24("cINVALIDAIObject");
	memset(m_sounds, 0, sizeof(m_sounds));
}

// Stores an axis clamped to -1..1 as -127..127.
// FUNCTION: LEGORACERS2 0x00448750
void RacerControlData::SetAxis(LegoS32 p_axis, LegoFloat p_value)
{
	if (p_value < -1.0f) {
		p_value = -1.0f;
	}
	else if (p_value > 1.0f) {
		p_value = 1.0f;
	}
	m_axes[p_axis] = (LegoS8) (LegoS32) (p_value * 127.0f);
}

// Slot +0x50: the object's size.
// Retail 0x004487a0 (inside the inventory entry at 0x00448750).
LegoU32 __fastcall GetLegoRacerSize(GameObject*, void*)
{
	return sizeof(LegoRacer);
}

// Fills player p_player's racer description from its session record and
// builds the racer for its type: the normal racer for types 1, 3, 5 and 6.
// Mech (2) and Berg (4) racers are story-only and still guards. A ghost
// recorder or player is attached when the record asks for one.
// PS2 cLegoRacer::CreateARacer.
// STUB: LEGORACERS2 0x004487b0
LegoRacer* __cdecl LegoRacerCreateARacer(LegoS32 p_player)
{
	StartupPlayerSettings* record = GetPlayerRecord(p_player);
	LegoChar name[24];
	sprintf(name, "Player %d", p_player);
	GameObject* camera = NULL;
	if (record->m_unk0x10 != -1) {
		camera = g_gameController.m_cameras[record->m_unk0x10];
	}
	LegoRacerTemplate* description = (LegoRacerTemplate*) g_gameController.m_playerProfiles[record->m_index];
	description->m_base.m_first = CharBuffer24(name);
	description->m_camera = camera;
	description->m_control = record->m_unk0x0c;
	description->m_type = record->m_unk0x08;
	description->m_controllerIndex = record->m_index;
	description->m_networkId = record->m_unk0x04;
	description->m_ghostFlags = record->m_unk0x18;
	description->m_unk0x4c = record->m_unk0x1c;
	description->m_unk0x50 = record->m_unk0x338;
	description->m_unk0x54 = record->m_unk0x33c;
	description->m_unk0x58 = record->m_unk0x340;

	LegoRacer* racer;
	void* storage;
	switch (description->m_type) {
	case 1:
	case 3:
	case 5:
	case 6:
		storage = AllocateHeapMemory(0x208);
		racer = storage != NULL
					? (LegoRacer*) ((LegoNormalRacer*) storage)->ConstructLegoNormalRacer(&description->m_base)
					: NULL;
		break;
	case 2:
		// The Mars boss (story boss race only).
		storage = AllocateHeapMemory(sizeof(LegoMechRacer));
		racer = storage != NULL
					? (LegoRacer*) ((LegoMechRacer*) storage)->ConstructLegoMechRacer(&description->m_base)
					: NULL;
		break;
	case 4:
		// The Arctic boss (story boss race only).
		storage = AllocateHeapMemory(sizeof(LegoBergRacer));
		racer = storage != NULL
					? (LegoRacer*) DecompThiscallFunction(&ConstructLegoBergRacer, (LegoBergRacer*) storage, &description->m_base)
					: NULL;
		break;
	default:
		racer = NULL;
		break;
	}

	racer->m_ghost = NULL;
	if (description->m_ghostFlags != 0) {
		storage = AllocateHeapMemory(sizeof(RacerGhost));
		RacerGhost* ghost = storage != NULL ? new (storage) RacerGhost(description->m_ghostFlags) : NULL;
		racer->m_ghost = ghost;
		if (ghost != NULL) {
			racer->m_ghostPlayer = ghost->m_player;
			racer->m_ghostMode = ghost->m_mode;
			LegoU32 flags = description->m_ghostFlags;
			if ((flags & 0x18) == 0x10) {
				racer->m_ghostAlpha = 1.0f;
				racer->m_unk0x60 = GetSessionRacer(flags & 3)->m_unk0x60;
			}
		}
	}
	DecompThiscallVoid(&racer->m_vtable->m_initialize, racer);
	return racer;
}

void __fastcall InitializeLegoRacer(GameObject* p_object, void*)
{
	((LegoRacer*) p_object)->Initialize();
}

// Slot +0x10. On the first set-up: finds the AI supervisor for the game
// state, takes the player's controller, registers the controller with the
// recording service, creates the AI object driving m_mobile and loads the
// sounds and the shield. Every time: resets the racer, places it on its
// start position (race, battle, bonus) and adds it to the checkpoint
// supervisor in a race, or puts it in the foyer; then finds the player's
// force feedback device. PS2 LegoRacer::InitialiseObject.
// STUB: LEGORACERS2 0x00448980
void LegoRacer::Initialize()
{
	if ((m_flags & 0x800000) == 0) {
		m_aiSupervisor = NULL;
		LegoU32 state = g_gameController.m_state;
		if (state == 4) {
			m_aiSupervisor = ((RaceManager*) g_gameController.m_raceManager)->m_aiSupervisor;
		}
		else if (state == 5) {
			CharBuffer24 supervisorName("AI Supervisor Battle");
			m_aiSupervisor = FindGameObjectByName(supervisorName.m_data, 1, NULL);
		}
		else if (state == 6) {
			CharBuffer24 supervisorName("AI Supervisor Bonus");
			m_aiSupervisor = FindGameObjectByName(supervisorName.m_data, 1, NULL);
		}
		else if (state == 3) {
			CharBuffer24 exploreName("AI Supervisor Explore");
			m_aiSupervisor = FindGameObjectByName(exploreName.m_data, 0, NULL);
			if (m_aiSupervisor == NULL) {
				CharBuffer24 foyerName("AI Supervisor Foyer");
				m_aiSupervisor = FindGameObjectByName(foyerName.m_data, 1, NULL);
			}
		}
		g_gameController.GiveControllerToRacer(this);
		InputController* controller = g_inputControllerManager->FindOrCreateController((LegoU32) this, 0, FALSE, TRUE);
		if (controller != NULL) {
			InputDeviceRecord* device = controller->GetControllerInputDevice();
			if (device != NULL) {
				DecompThiscallVoid(&device->m_vtable->performAction, device, (LegoU32) 1);
			}
		}
		if (*(LegoU32*) ((LegoU8*) g_gameController.m_networkApp + 0x5c) != 3) {
			const ControllerRecordingServiceDispatchView* service = g_controllerRecordingService->m_vtable;
			InputController* recorded =
				g_inputControllerManager->FindOrCreateController((LegoU32) this, 0, FALSE, TRUE);
			DecompThiscallVoid(&service->m_assignRecordOwner, g_controllerRecordingService, m_networkId, recorded);
		}
		if (m_aiSupervisor != NULL) {
			m_aiObject = DecompThiscallFunction(&AddAISupervisorObject, (AISupervisor*) m_aiSupervisor, m_mobile, m_aiClassName, 1);
		}
		LoadSounds();
		LoadShield();
	}
	GameObject::Initialize();
	m_shieldTime = 0.0f;
	m_shieldDuration = 0.0f;
	m_shieldAlpha = 1.0f;
	ClearOverlay();
	ClearOverlayMaterial();
	if (m_aiSupervisor != NULL) {
		DecompThiscallVoid(&m_aiObject->m_vtable->m_initialize, m_aiObject);
		m_aiObject->m_flags |= 0x400000;
		DecompThiscallFunctionVoid(&IgnoreAIObjectSleeping, m_aiSupervisor, (LegoU32) m_mobile, 1);
	}
	if (m_camera != NULL) {
		*(GameObject**) ((LegoU8*) m_camera + 0x180) = m_mobile;
	}
	m_racerFlags = 0;
	m_unk0x12c = 90.0f;
	m_unk0x124 = 0;
	StartupPlayerSettings* record = GetPlayerRecord(m_controllerIndex);
	m_type = record->m_unk0x08;
	DecompThiscallFunctionVoid(&SetNetworkRacerState, this, record->m_unk0x0c);
	m_unk0xe4 = 1.0f;
	m_player = record->m_unk0x0c;
	m_unk0xe8 = 0;
	m_unk0xec = 0;
	LegoU8 shade = (LegoU8) RoundFloatToInt(0.0f);
	m_unk0xf0[0] = shade;
	m_unk0xf0[1] = shade;
	m_unk0xf0[2] = shade;
	m_unk0xf0[3] = shade;
	m_studs = 0;
	m_unk0x110 = 0.0f;
	m_rage.Reset();
	m_rage.m_owner = this;
	m_power = 0.0f;
	m_catchUp = 1.0f;
	m_powerLevel = 0.0f;
	m_powerRequest = 0.0f;
	m_hitCooldown = 0.0f;
	m_weaponDelay = 0.0f;
	m_unk0x1a4 = 0.0f;
	if (m_control != 4) {
		m_ghostAlpha = 0.0f;
	}
	RacerControlData noPlayerControl;
	RacerControlData noAIControl;
	m_unk0x80 = 1;
	m_playerControl = noPlayerControl;
	m_aiControl = noAIControl;
	m_playerEdges.m_newDirections = 0;
	m_playerEdges.m_directions = 0;
	m_playerEdges.m_pressedButtons = 0;
	m_playerEdges.m_buttons = 0;
	m_aiEdges.m_newDirections = 0;
	m_aiEdges.m_directions = 0;
	m_aiEdges.m_pressedButtons = 0;
	m_aiEdges.m_buttons = 0;
	m_mobileOffset.m_x = 0.0f;
	m_mobileOffset.m_y = 0.0f;
	m_mobileOffset.m_z = 0.0f;
	m_mobileTilt.m_x = 0.0f;
	m_mobileTilt.m_y = 0.0f;
	m_mobileTilt.m_z = 0.0f;
	m_mobileTilt.m_w = 1.0f;

	LegoU32 mode = g_gameController.m_state;
	if (mode == 4) {
		DecompThiscallFunctionVoid(&ApplyFoyerSceneStateMode, this, 1);
		mode = g_gameController.m_state;
	}
	if (mode != 3) {
		LegoChar startName[24];
		if (mode == 4) {
			sprintf(startName, "Track %d Pos %d", g_gameControllerSession->m_track, record->m_unk0x14);
		}
		else if (mode == 5) {
			sprintf(startName, "Battle Pos %d", record->m_unk0x14);
		}
		else if (m_controllerIndex == 0) {
			sprintf(startName, "Bonus Start");
		}
		else {
			sprintf(startName, "Guard Pos %i", m_controllerIndex);
		}
		if (FUN_004b4a60("/startpos")) {
			FUN_004b4a80("/startpos", startName, 0x17);
		}
		CharBuffer24 startBuffer(startName);
		GameObject* start = FindGameObjectByName(startBuffer.m_data, 1, NULL);
		Vector3 position = *(Vector3*) ((LegoU8*) start + 0x58);
		if (m_type == 2) {
			position.m_y += 10.0f;
		}
		DecompThiscallVoid(&GetRacerDispatch(this)->m_setPosition, this, &position, (LegoU32) 1);
		DecompThiscallVoid(
			&GetRacerDispatch(this)->m_setOrientation,
			this,
			(const Quaternion*) ((LegoU8*) start + 0x64),
			(LegoU32) 1
		);
		if (mode == 4) {
			m_progress =
				((RaceManager*) g_gameController.m_raceManager)->m_checkPoints->AddRacer(m_mobile, TRUE);
		}
	}
	else {
		DecompThiscallFunctionVoid(&SetNetworkRacerState, this, 1);
		if (m_camera != NULL) {
			m_unk0xac = 1;
		}
		DecompThiscallFunctionVoid(&ApplyFoyerSceneStateMode, this, 0);
	}

	// The seat position of the selected minifigure in the car.
	LegoU8* configuration = (LegoU8*) &record->m_carConfiguration;
	LegoS32 seat = *(LegoS32*) configuration;
	DecompThiscallFunction(&FindBuilderSeatPosition, g_gameController.m_brickPool, *(LegoS32*) (configuration + seat * 0x14 + 0x1c), *(LegoS32*) (configuration + seat * 0x14 + 0x20), &record->m_unk0x314, 0);
	m_unk0x180.m_x = 0.0f;
	m_unk0x180.m_y = 200.0f;
	m_unk0x180.m_z = 0.0f;
	m_unk0x1c0 = 0;
	m_unk0x1bc = 1;
	g_racerMusicDuckTime = 0.0f;
	g_racerMusicVolume = 0.0f;
	g_racerMusicDuckOwner = NULL;
	if (m_ghost != NULL) {
		m_ghost->Reset(this);
	}
	if (m_control != 1) {
		m_forceFeedback = NULL;
		return;
	}
	InputController* controller = g_inputControllerManager->FindOrCreateController((LegoU32) this, 0, FALSE, TRUE);
	if (controller == NULL) {
		m_forceFeedback = NULL;
		return;
	}
	InputDeviceRecord* device = controller->GetControllerInputDevice();
	if (device == NULL) {
		m_forceFeedback = NULL;
		return;
	}
	m_forceFeedback = DecompThiscallTable(device->m_vtable, &InputDeviceDispatch::isActive, device) ? device : NULL;
}

void __fastcall RemoveLegoRacer(GameObject* p_object, void*)
{
	((LegoRacer*) p_object)->Remove();
}

// Slot +0x1c: removes the AI object, the shield and the sounds, stops the
// player's force feedback and gives the controller back. The AI object is
// destroyed but its pointer is left in place, as in retail.
// FUNCTION: LEGORACERS2 0x00448f40
void LegoRacer::Remove()
{
	if (m_aiObject != NULL) {
		DecompThiscallVoid(&m_aiObject->m_vtable->m_remove, m_aiObject);
	}
	ReleaseShield();
	GameObject::Remove();
	ReleaseSounds();
	InputController* controller = g_inputControllerManager->FindOrCreateController((LegoU32) this, 0, FALSE, TRUE);
	if (controller != NULL) {
		InputDeviceRecord* device = controller->GetControllerInputDevice();
		if (device != NULL) {
			DecompThiscallVoid(&device->m_vtable->VTable0x44, device);
			DecompThiscallVoid(&device->m_vtable->performAction, device, (LegoU32) 0);
		}
	}
	g_gameController.TakeControllerFromRacer(this);
	if (m_aiObject != NULL) {
		DecompThiscall(&m_aiObject->m_vtable->m_destroy, m_aiObject, (LegoU32) 1);
	}
}

// Fork test option, not in retail: with "/autodrive" on the command line a
// human racer whose player presses nothing drives with its own AI object's
// control word (every racer gets one in LegoRacer::Initialize), so scripted
// tests can finish a race. Any key or axis input takes over again.
// CarAIObject::Update asks the same question to steer for the human too.
LegoBool32 IsTestAutoDriveEnabled()
{
	static LegoS32 g_testAutoDrive = -1;
	if (g_testAutoDrive < 0) {
		g_testAutoDrive = FUN_004b4a60((LegoChar*) "/autodrive") != FALSE ? 1 : 0;
	}
	return g_testAutoDrive;
}

// Fork test option, not in retail: with "/autowin" on the command line the
// computer racers get no controls (they stay on the grid), so a scripted
// Adventure test driven by "/autodrive" wins its story and boss races and
// reaches what follows a win.
static LegoBool32 IsTestAutoWinEnabled()
{
	static LegoS32 g_testAutoWin = -1;
	if (g_testAutoWin < 0) {
		g_testAutoWin = FUN_004b4a60((LegoChar*) "/autowin") != FALSE ? 1 : 0;
	}
	return g_testAutoWin;
}

static void ApplyTestAutoDrive(LegoRacer* p_racer, RacerControlData* p_input)
{
	RacerAIObjectView* ai = (RacerAIObjectView*) p_racer->m_aiObject;
	if (IsTestAutoDriveEnabled() == FALSE || ai == NULL) {
		return;
	}
	if (p_input->m_buttons[0] != 0 || p_input->m_buttons[1] != 0 || p_input->m_axes[0] != 0 || p_input->m_axes[1] != 0) {
		return;
	}
	memcpy(p_input, &ai->m_control, sizeof(*p_input));
}

// Slot +0x18. Reads the controls (the player's controller for people, the AI
// object's control word for the computer), records or replays the ghost,
// runs the shield, rage, power and the timers, restores the music after a
// fanfare and, on the frame a checkpoint is crossed, gives the AI object a
// reset point and plays the checkpoint, final lap, win or lose sound. PS2
// LegoRacer::UpdateObject.
// STUB: LEGORACERS2 0x00448fc0
LegoU32 LegoRacer::Update(LegoFloat p_elapsed)
{
	if (m_control == 1 || m_control == 3) {
		RacerControlData input;
		g_inputControllerManager->GetControllerInputForOwner((LegoU32) this, (LegoU32*) &input, 0, 0);
		ApplyTestAutoDrive(this, &input);
		((SecondaryManagerMediaSlot*) &m_playerEdges)->Decode((const LegoU8*) &input);
		m_playerControl = input;
	}
	else if (m_player == 1) {
		RacerControlData input;
		g_inputControllerManager->GetControllerInputForOwner((LegoU32) this, (LegoU32*) &input, 0, 1);
		((SecondaryManagerMediaSlot*) &m_playerEdges)->Decode((const LegoU8*) &input);
		m_playerControl = input;
	}
	else {
		m_playerEdges.m_newDirections = 0;
		m_playerEdges.m_directions = 0;
		m_playerEdges.m_pressedButtons = 0;
		m_playerEdges.m_buttons = 0;
		RacerControlData none;
		m_playerControl = none;
	}

	if (m_control != 1 && m_control != 3 && m_control != 4) {
		RacerControlData input;
		RacerAIObjectView* ai = (RacerAIObjectView*) DecompThiscallFunction(&GetAISupervisorObject, m_aiSupervisor, m_mobile);
		*(LegoU32*) &input = ai->m_control;
		if (IsTestAutoWinEnabled()) {
			*(LegoU32*) &input = 0; // fork test option "/autowin", see above
		}
		((SecondaryManagerMediaSlot*) &m_aiEdges)->Decode((const LegoU8*) &input);
		m_aiControl = input;
	}
	else {
		m_aiEdges.m_newDirections = 0;
		m_aiEdges.m_directions = 0;
		m_aiEdges.m_pressedButtons = 0;
		m_aiEdges.m_buttons = 0;
		RacerControlData none;
		m_aiControl = none;
		RacerGhost* ghost = m_ghost;
		if (ghost != NULL) {
			if (ghost->m_mode == 2) {
				if (ghost->m_active == 1) {
					ghost->Replay(this);
					DecompThiscallVoid(&GetRacerDispatch(this)->m_setPosition, this, &m_ghost->m_position, (LegoU32) 1);
					DecompThiscallVoid(
						&GetRacerDispatch(this)->m_setOrientation,
						this,
						&m_ghost->m_orientation,
						(LegoU32) 1
					);
				}
			}
			else {
				m_ghost->m_position = *DecompThiscall(&GetRacerDispatch(this)->m_position, this);
				m_ghost->m_orientation = *DecompThiscall(&GetRacerDispatch(this)->m_orientation, this);
				m_ghost->Record();
				if ((m_progress->m_events & 4) != 0) {
					m_ghost->FinishLap((m_progress->m_events & 8) >> 3);
				}
			}
		}
	}

	UpdateShield();
	m_rage.Update();
	UpdatePower(p_elapsed);
	if (m_hitCooldown > 0.0f) {
		m_hitCooldown -= p_elapsed;
		if (m_hitCooldown < 0.0f) {
			m_hitCooldown = 0.0f;
			m_racerFlags &= ~2;
		}
	}
	if (m_weaponDelay > 0.0f) {
		m_weaponDelay -= p_elapsed;
		if (m_weaponDelay < 0.0f) {
			m_weaponDelay = 0.0f;
		}
	}
	if (m_unk0x1a4 > 0.0f) {
		m_unk0x1a4 -= p_elapsed;
		if (m_unk0x1a4 < 0.0f) {
			m_unk0x1a4 = 0.0f;
		}
	}
	if (m_unk0x110 > 0.0f) {
		m_unk0x110 -= p_elapsed * 0.4f;
		if (m_unk0x110 < 0.0f) {
			m_unk0x110 = 0.0f;
		}
	}
	if (m_control == 1 && (((const LegoU8*) GetCharacterControllerInput(0))[1] & 0x40) != 0) {
		m_racerFlags |= 0x100;
	}
	else {
		m_racerFlags &= ~0x100;
	}

	if (g_racerMusicDuckTime > 0.0f && this == g_racerMusicDuckOwner) {
		g_racerMusicDuckTime -= p_elapsed;
		if (g_racerMusicDuckTime <= 0.0f) {
			g_racerMusicDuckTime = 0.0f;
			AudioService* audio = GetAudioService(TRUE);
			RacerFloatBits volume;
			volume.m_float = g_racerMusicVolume;
			DecompThiscallVoid(&audio->m_vtable->m_setMixerVolume, audio, volume.m_float, volume.m_word);
			g_racerMusicVolume = 0.0f;
			g_racerMusicDuckOwner = NULL;
		}
	}

	if (m_progress == NULL || (m_progress->m_events & 1) == 0) {
		return 1;
	}
	LegoU32 lapDone = (m_progress->m_events & 4) >> 2;
	RacerAIObjectView* ai = (RacerAIObjectView*) DecompThiscallFunction(&GetAISupervisorObject, m_aiSupervisor, m_mobile);
	PhysicalLifecycleState* body = GetMobileBody(m_mobile);
	const Quaternion* orientation = DecompThiscall(&body->GetTransformDispatch()->m_orientation, body);
	const Vector3* position = DecompThiscall(&body->GetTransformDispatch()->m_position, body);
	ai->m_resetPosition = *position;
	ai->m_resetOrientation = *orientation;
	if (ai->m_section != NULL) {
		ai->m_previousSection = ai->m_section;
		ai->m_previousRecord = ai->m_record;
		PhysicalLifecycleState* aiBody = GetMobileBody(ai->m_mobile);
		const Vector3* aiPosition = DecompThiscall(&aiBody->GetTransformDispatch()->m_position, aiBody);
		ai->m_supervisor->FindAIRoutePosition(&ai->m_section, &ai->m_record, aiPosition);
		aiBody = GetMobileBody(ai->m_mobile);
		const Matrix3* rotation =
			DecompThiscall(&GetMobileBody(ai->m_mobile)->GetTransformDispatch()->m_rotation, aiBody);
		const AIRouteRecord* route = &ai->m_section->m_records[ai->m_record];
		const Vector3* direction = &route->m_direction;
		LegoFloat facing = rotation->m_values[2][2] * direction->m_z + rotation->m_values[1][2] * direction->m_y +
						   rotation->m_values[0][2] * direction->m_x;
		if (facing < 0.9f) {
			Vector3 up;
			up.m_x = 0.0f;
			up.m_y = 1.0f;
			up.m_z = 0.0f;
			Vector3 origin;
			origin.m_x = 0.0f;
			origin.m_y = 0.0f;
			origin.m_z = 0.0f;
			ai->m_resetPosition = route->m_position;
			ai->m_resetPosition.m_y += 0.5f;
			ai->m_resetOrientation.LookAt(direction, &origin, &up, 0);
		}
	}
	ai->m_unk0x238 = 0;
	ai->m_unk0x218 = 1;

	if (m_control == 1) {
		if (lapDone != 0) {
			if (m_progress->m_lap == m_progress->m_lapLimit) {
				PlaySoundEffect(e_soundFinalLap);
				return 1;
			}
			if (m_progress->m_lap > m_progress->m_lapLimit) {
				PlaySoundEffect(m_progress->m_place != 1 ? e_soundLose : e_soundWin);
				return 1;
			}
		}
		if ((m_progress->m_events & 2) == 0) {
			PlaySoundEffect(e_soundCheckPoint);
		}
	}
	else if (m_player == 1 && m_progress->m_lap > m_progress->m_lapLimit && lapDone != 0) {
		PlaySoundEffect(m_progress->m_place != 1 ? e_soundLose : e_soundWin);
	}
	return 1;
}

void __fastcall AddLegoRacerPower(GameObject* p_object, void*, LegoFloat p_amount)
{
	((LegoRacer*) p_object)->AddPower(p_amount);
}

// Adds to the racer's power, kept within 0..1.
// FUNCTION: LEGORACERS2 0x0044a160
void LegoRacer::AddPower(LegoFloat p_amount)
{
	m_power += p_amount;
	if (m_power > 1.0f) {
		m_power = 1.0f;
		return;
	}
	if (m_power < 0.0f) {
		m_power = 0.0f;
	}
}

// Spends power while it is requested (m_powerRequest, set by the derived
// racer each frame): the level is fixed when it starts (0.5 at full power,
// else 0.25) and the power runs down at 0.2 per second.
// STUB: LEGORACERS2 0x0044a1b0
void LegoRacer::UpdatePower(LegoFloat p_elapsed)
{
	if (m_powerRequest == 0.0f) {
		m_powerLevel = 0.0f;
		m_powerRequest = 0.0f;
		return;
	}
	if (m_power != 0.0f && m_powerLevel == 0.0f) {
		if (*(LegoU32*) &m_power == 0x3f800000) {
			m_powerLevel = 0.5f;
		}
		else {
			m_powerLevel = 0.25f;
		}
	}
	if (m_power > 0.0f) {
		m_power -= p_elapsed * 0.2f;
		if (!(m_power > 0.0f)) {
			m_power = 0.0f;
			m_powerLevel = 0.0f;
			m_powerRequest = 0.0f;
			return;
		}
	}
	m_powerRequest = 0.0f;
}

void __fastcall LegoRacerProcessMessage(GameObject* p_object, void*, LegoU32 p_name, LegoU32 p_value)
{
	((LegoRacer*) p_object)->ProcessMessage((const CharBuffer24*) p_name, (void*) p_value);
}

inline LegoBool32 IsRacerMessage(const CharBuffer24* p_name, const CharBuffer24* p_message)
{
	return strncmp(p_name->m_data, p_message->m_data, 24) == 0;
}

// Slot +0x3c, the messages the racer's car passes on. A pickup becomes
// "PLAYER WANTS WEAPON" for the weapons manager (not for a replaying ghost);
// hitting another racer goes to the bonus game manager in the bonus game, or
// to the racer's weapon; golden bricks, bonus vortices and bonus pickups go
// to the story and bonus managers for a person's racer; weapon hits call
// the derived racer's slot +0x80 with a hit kind and strength.
// Retail 0x0044a280 (inside the inventory entry at 0x0044a1b0).
void LegoRacer::ProcessMessage(const CharBuffer24* p_name, void* p_value)
{
	if (IsRacerMessage(p_name, &g_hitPickupEventName) && (m_ghost == NULL || m_ghost->m_mode != 2)) {
		WeaponsManager::WeaponRequest request;
		request.m_racer = this;
		request.m_pickup = (GameObject*) p_value;
		GameObject* weapons = g_gameController.m_weaponsManager;
		DecompThiscallVoid(
			&weapons->m_vtable->m_action0x3c,
			weapons,
			(LegoU32) &g_playerWantsWeaponEventName,
			(LegoU32) &request
		);
	}
	if (IsRacerMessage(p_name, &g_hitRacerEventName)) {
		if (g_gameController.m_state == 6) {
			GameObject* bonus = g_gameController.m_bonusGameManager;
			DecompThiscallVoid((const RacerObjectAction*) GetObjectSlot(bonus, 0x6c), bonus);
			return;
		}
		GameObject* weapon = ((WeaponsManager*) g_gameController.m_weaponsManager)->FindRacerWeapon(this);
		if (weapon != NULL) {
			DecompThiscallVoid(
				&weapon->m_vtable->m_action0x3c,
				weapon,
				(LegoU32) &g_hitRacerEventName,
				(LegoU32) p_value
			);
		}
		return;
	}
	if (IsRacerMessage(p_name, &g_hitGoldenBrickEventName) && m_control == 1) {
		PlaySoundEffect(e_soundGoldenBrick);
		g_gameController.m_unk0x8c->CollectGoldenBrick((GameObject*) p_value);
	}
	if (IsRacerMessage(p_name, &g_hitBonusVortexEventName) && m_control == 1) {
		g_gameController.m_unk0x8c->ActivateBonusVortex((GameObject*) p_value);
	}
	if (IsRacerMessage(p_name, &g_hitByCorkScrewEventName)) {
		DecompThiscallVoid(&GetRacerDispatch(this)->m_hit, this, (LegoS32) 4, 255.0f, (const void*) NULL);
	}
	if (IsRacerMessage(p_name, &g_hitBySlizerEventName)) {
		DecompThiscallVoid(&GetRacerDispatch(this)->m_hit, this, (LegoS32) 5, 0.0f, (const void*) NULL);
		GameObject* slizer = (GameObject*) p_value;
		DecompThiscallVoid((const RacerObjectAction*) GetObjectSlot(slizer, 0x60), slizer);
	}
	if (IsRacerMessage(p_name, &g_hitByBloodhoundEventName)) {
		DecompThiscallVoid(&GetRacerDispatch(this)->m_hit, this, (LegoS32) 3, 170.0f, (const void*) NULL);
	}
	if (IsRacerMessage(p_name, &g_hitIceSpikeEventName)) {
		DecompThiscallVoid(&GetRacerDispatch(this)->m_hit, this, (LegoS32) 9, 200.0f, (const void*) NULL);
	}
	if (IsRacerMessage(p_name, &g_hitBonusPickupEventName) && m_control == 1) {
		GameObject* bonus = g_gameController.m_bonusGameManager;
		DecompThiscallVoid((const RacerObjectOneArgument*) GetObjectSlot(bonus, 0x68), bonus, (LegoU32) p_value);
	}
}

// p_flags: bits 0-1 the player whose recording is replayed, bits 3-4 the
// mode.
// FUNCTION: LEGORACERS2 0x0044a590
RacerGhost::RacerGhost(LegoU32 p_flags)
{
	m_active = 0;
	m_mode = (p_flags >> 3) & 3;
	m_player = p_flags & 3;
	m_tick = 0;
	m_index = 0;
	m_count = 0;
}

// FUNCTION: LEGORACERS2 0x0044a5c0
void RacerGhost::Reset(LegoRacer* p_racer)
{
	m_active = 0;
	m_tick = 0;
	m_index = 0;
	m_count = 0;
	if (m_mode == 2) {
		p_racer->m_ghostAlpha = 1.0f;
	}
}

// Moves a replaying ghost on by one game frame, between the recorded frames.
// PS2 RacerGhostCar::GenerateGhostDataForFrame.
// STUB: LEGORACERS2 0x0044a5f0
void RacerGhost::Replay(LegoRacer* p_racer)
{
	if (m_index == m_count) {
		m_active = 0;
		p_racer->m_ghostAlpha = 1.0f;
		return;
	}
	LegoU32 interval = m_index >= m_count - 1 ? m_interval : 3;
	if (m_tick % interval == 0) {
		m_position = m_frames[m_index].m_position;
		m_orientation.Decode(&m_frames[m_index].m_orientation);
		m_index++;
		m_tick++;
		return;
	}
	Quaternion next;
	next.Decode(&m_frames[m_index].m_orientation);
	Quaternion previous;
	previous.Decode(&m_frames[m_index - 1].m_orientation);
	LegoS32 step = m_tick % interval;
	LegoFloat blend = (LegoFloat) step / (LegoS32) interval;
	m_position.FUN_004a4ce0(&m_frames[m_index].m_position, &m_frames[m_index - 1].m_position, blend);
	m_orientation.Interpolate(&next, &previous, blend);
	p_racer->m_ghostAlpha = 0.75f;
	m_tick++;
}

// Stores every third game frame of the race (state 2 of the race manager).
// PS2 RacerGhostCar::GhostLapChecker.
// STUB: LEGORACERS2 0x0044a710
void RacerGhost::Record()
{
	if (((RaceManager*) g_gameController.m_raceManager)->m_state != 2 || m_index >= e_frameCapacity) {
		return;
	}
	if (m_tick % 3 == 0) {
		LegoU32 index = m_index;
		m_frames[index].m_position = m_position;
		m_index = index + 1;
		m_frames[index].m_orientation.Pack(&m_orientation);
	}
	m_tick++;
}

// At the end of a recorded lap: closes the recording and, for the best lap
// so far, copies it to the ghost of the racer in m_player, which then starts
// replaying from the beginning.
// STUB: LEGORACERS2 0x0044a780
void RacerGhost::FinishLap(LegoU32 p_bestLap)
{
	if (m_mode != 1) {
		return;
	}
	m_interval = m_tick % 3;
	if (m_interval == 0) {
		m_interval = 3;
	}
	RacerGhost* replay = GetSessionRacer(m_player)->m_ghost;
	if (m_index < e_frameCapacity) {
		m_count = m_index;
		m_frames[m_index].m_position = m_position;
		m_frames[m_index].m_orientation.Pack(&m_orientation);
		if (p_bestLap == 1) {
			memcpy(replay->m_frames, m_frames, sizeof(m_frames));
			replay->m_count = m_count;
			replay->m_interval = m_interval;
		}
	}
	replay->m_active = 1;
	replay->m_tick = 0;
	replay->m_index = 0;
	m_count = 0;
	m_tick = 0;
	m_index = 0;
}

// The racer's six sounds, in e_sound* order.
static const LegoChar* const g_racerSoundPaths[LegoRacer::e_soundCount] = {
	"Game Data\\sounds\\common\\Checkpt.vag",
	"Game Data\\sounds\\fanfare\\ff_flap.vag",
	"Game Data\\sounds\\fanfare\\ff_win.vag",
	"Game Data\\sounds\\fanfare\\ff_lose.vag",
	"Game Data\\sounds\\fanfare\\ff_gold.vag",
	"Game Data\\sounds\\fanfare\\ff_carbo.vag"
};

// Loads the six sounds of a person's racer (the golden brick sound only when
// the session has golden bricks, +0x04); a computer racer has none. PS2
// LegoRacer::LoadSounds.
// STUB: LEGORACERS2 0x0044a920
void LegoRacer::LoadSounds()
{
	// Retail function statics at 0x0056ebb0, guard 0x0056ec40.
	static CharBuffer24 soundNames[e_soundCount] = {
		CharBuffer24("RacerSoundCheckPoint"),
		CharBuffer24("RacerSoundFinalLap"),
		CharBuffer24("RacerSoundWin"),
		CharBuffer24("RacerSoundLose"),
		CharBuffer24("RacerSoundGoldenBrick"),
		CharBuffer24("RacerSoundCarBonus")
	};
	AudioService* audio = GetAudioService(TRUE);
	LegoS32 sound;
	for (sound = 0; sound < e_soundCount; sound++) {
		if (m_player != 1 || (sound == e_soundGoldenBrick && g_gameControllerSession->m_unk0x04 == 0)) {
			m_sounds[sound] = NULL;
			continue;
		}
		CharBuffer128 path(g_racerSoundPaths[sound]);
		AudioSourceTemplate source = MakeAudioSourceTemplate(m_first, soundNames[sound], path);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &source, (LegoU32) this, 0);
		AudioSourceRecord* record =
			DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) this, soundNames[sound].m_data);
		m_sounds[sound] = record;
		LegoFloat gain = 0.75f;
		if (sound != e_soundCheckPoint) {
			gain = 1.0f;
		}
		DecompThiscallVoid(&record->m_vtable->m_setFlagsLow, record, 6);
		DecompThiscallVoid(&m_sounds[sound]->m_vtable->m_setPlaybackGains, m_sounds[sound], gain, gain);
		DecompThiscallVoid(&m_sounds[sound]->m_vtable->m_setFlagsHigh, m_sounds[sound], 0x100);
	}
}

// FUNCTION: LEGORACERS2 0x0044ab90
void LegoRacer::ReleaseSounds()
{
	AudioService* audio = GetAudioService(TRUE);
	LegoS32 sound;
	for (sound = e_soundCount - 1; sound >= 0; sound--) {
		if (m_sounds[sound] != NULL) {
			DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, m_sounds[sound]);
			m_sounds[sound] = NULL;
		}
	}
}

// Plays one of the racer's sounds. The fanfares (final lap, win, lose,
// golden brick, car bonus) turn the music down to 0.11 for their length; a
// longer fanfare during another extends it. PS2 LegoRacer::PlaySound.
// STUB: LEGORACERS2 0x0044abd0
void LegoRacer::PlaySoundEffect(LegoS32 p_sound)
{
	AudioSourceRecord* record = m_sounds[p_sound];
	if (record != NULL) {
		DecompThiscallVoid(&record->m_vtable->m_resetPlaybackState, record);
	}
	LegoFloat length;
	switch (p_sound) {
	case e_soundFinalLap:
		length = 1.4f;
		break;
	case e_soundWin:
		length = 3.9f;
		break;
	case e_soundLose:
		length = 3.6f;
		break;
	case e_soundGoldenBrick:
		length = 5.0f;
		break;
	case e_soundCarBonus:
		length = 2.55f;
		break;
	default:
		return;
	}
	if (g_racerMusicDuckTime == 0.0f) {
		g_racerMusicDuckTime = length;
		AudioService* audio = GetAudioService(TRUE);
		LegoFloat volume;
		DecompThiscallVoid(&audio->m_vtable->m_getMixerVolume, audio, &volume, &volume);
		g_racerMusicVolume = volume;
		RacerFloatBits ducked;
		ducked.m_float = 0.11f;
		if (volume < 0.11f) {
			ducked.m_float = volume;
		}
		g_racerMusicDuckOwner = this;
		DecompThiscallVoid(&audio->m_vtable->m_setMixerVolume, audio, ducked.m_float, ducked.m_word);
		return;
	}
	if (length > g_racerMusicDuckTime) {
		g_racerMusicDuckTime = length;
		g_racerMusicDuckOwner = this;
	}
}

// FUNCTION: LEGORACERS2 0x0044ace0
void LegoRacer::SetOverlay(const RacerOverlay* p_overlay)
{
	m_overlay = *p_overlay;
}

// FUNCTION: LEGORACERS2 0x0044ad00
void LegoRacer::SetOverlayMaterial(LegoS32 p_material)
{
	m_overlayMaterial = p_material;
}

// FUNCTION: LEGORACERS2 0x0044ad10
void LegoRacer::ClearOverlay()
{
	m_overlay.m_mode = -1;
	m_overlay.m_texture = -1;
}

// FUNCTION: LEGORACERS2 0x0044ad30
void LegoRacer::ClearOverlayMaterial()
{
	m_overlayMaterial = -1;
}

// Loads the shield material ("MSHIELD") and texture for a racer that can use
// it; otherwise marks the racer as having none.
// STUB: LEGORACERS2 0x0044ad40
void LegoRacer::LoadShield()
{
	if (CanUseShield() != 1) {
		m_shieldTexture = -1;
		return;
	}
	RendererAuxiliaryResourceRecord material;
	memset(&material, 0, sizeof(material));
	material.m_scaledColor1[0] = 2.0f;
	material.m_scaledColor1[1] = 2.0f;
	material.m_scaledColor1[2] = 0.0f;
	material.m_scaledColor1[3] = 1.0f;
	material.m_power = 0.0f;
	material.m_modeFactor = 0.5f;
	material.m_mode = 1;
	material.m_callback = NULL;
	strcpy(material.m_path, "MSHIELD");
	m_shieldMaterial = g_displayRenderer->AcquireAuxiliaryResource(&material, 1);
	m_shieldTexture =
		g_displayRenderer->CreateTextureResource("game data\\common\\textures\\shield\\shield.tga", 1, -1, 1, 1);
	m_shieldTime = 0.0f;
	m_shieldDuration = 0.0f;
	m_shieldAlpha = 1.0f;
}

// FUNCTION: LEGORACERS2 0x0044ae80
void LegoRacer::ReleaseShield()
{
	LegoU32 canUse = CanUseShield();
	if (canUse == 1) {
		g_displayRenderer->ReleaseTextureResourceReference(m_shieldTexture, canUse);
		g_displayRenderer->ReleaseAuxiliaryResource(m_shieldMaterial);
	}
}

// Fades the shield in over its first 0.2 seconds and back over the rest
// (invisible in between until the last 2 seconds of the 2.5), then takes the
// overlay off when it runs out.
// FUNCTION: LEGORACERS2 0x0044aec0
void LegoRacer::UpdateShield()
{
	if (m_shieldTexture == -1 || !(m_shieldTime > 0.0f)) {
		return;
	}
	if (m_shieldDuration - 0.2f < m_shieldTime) {
		m_shieldAlpha = 1.0f - (m_shieldDuration - m_shieldTime) * 5.0f;
	}
	else {
		LegoFloat fadeStart = m_shieldDuration - 2.0f;
		if (fadeStart < m_shieldTime) {
			m_shieldAlpha = 0.0f;
		}
		else {
			m_shieldAlpha = (fadeStart - m_shieldTime) / fadeStart;
		}
	}
	g_gameController.SetCharacterVisualBindingAssociationValue(m_unk0x48, m_shieldAlpha);
	m_shieldTime -= g_simulationStepSeconds;
	if (m_shieldTime < 0.0f) {
		m_shieldTime = 0.0f;
		ClearOverlay();
		ClearOverlayMaterial();
	}
}

void __fastcall ActivateLegoRacerShield(GameObject* p_object, void*, LegoFloat p_unused)
{
	((LegoRacer*) p_object)->ActivateShield(p_unused);
}

// Puts the shield up for 2.5 seconds when the racer is hit, if it has one
// (mech racers, or once the story has given the shield) and it is not
// already up.
// STUB: LEGORACERS2 0x0044afb0
void LegoRacer::ActivateShield(LegoFloat)
{
	if (m_shieldTexture == -1 || g_gameControllerSession->m_unk0x04 == 0) {
		return;
	}
	if (m_type != 2 &&
		!DecompThiscallFunction(&IsFoyerModeProgressSet, &g_gameController.m_unk0x8c->m_current.m_unk0x1dfc, 1)) {
		return;
	}
	if (m_shieldTime > 0.0f) {
		return;
	}
	RacerOverlay overlay;
	overlay.m_mode = 1;
	overlay.m_texture = (LegoS16) m_shieldTexture;
	overlay.m_unk0x06 = 0;
	overlay.m_unk0x07 = 0;
	SetOverlay(&overlay);
	SetOverlayMaterial(m_shieldMaterial);
	UpdateShield();
	m_shieldTime = 2.5f;
	m_shieldDuration = 2.5f;
}

// Whether the racer can show a shield: in a session with golden bricks
// (+0x04), mech racers and racers with m_unk0x78 above zero.
// FUNCTION: LEGORACERS2 0x0044b060
LegoU32 LegoRacer::CanUseShield()
{
	if (g_gameControllerSession->m_unk0x04 == 0) {
		return 0;
	}
	if (m_type == 2) {
		return 1;
	}
	if (m_unk0x78 > 0.0f) {
		return 1;
	}
	return 0;
}

// Whether the racer's weapon is of kind 7 and in state 5.
// STUB: LEGORACERS2 0x0044b0a0
LegoU32 LegoRacer::IsWeapon7Active()
{
	GameObject* weapon = ((WeaponsManager*) g_gameController.m_weaponsManager)->FindRacerWeapon(this);
	if (weapon == NULL) {
		return 0;
	}
	if (*(LegoU32*) ((LegoU8*) weapon + 0x180) != 7) {
		return 0;
	}
	return *(LegoU32*) ((LegoU8*) weapon + 0x184) == 5;
}

// FUNCTION: LEGORACERS2 0x0044cb80
RacerRage::RacerRage()
{
	m_time = 0.0f;
	m_amount = 0.0f;
	m_owner = NULL;
}

// STUB: LEGORACERS2 0x0044cb90
void RacerRage::Reset()
{
	m_time = 0.0f;
	m_amount = 0.0f;
	m_up.m_x = 0.0f;
	m_up.m_y = 1.0f;
	m_up.m_z = 0.0f;
}

// A hundred studs start the rage (flag 4 of the racer flags) for
// g_rageDuration seconds. PS2 LegoRacer::CheckRage.
// FUNCTION: LEGORACERS2 0x0044cbe0
void RacerRage::Update()
{
	if (m_owner->m_studs == 100) {
		m_owner->m_racerFlags |= 4;
		m_time = g_rageDuration;
	}
	if (m_time == 0.0f) {
		return;
	}
	m_time -= g_currentSimulationStep;
	if (m_time < 0.0f) {
		m_time = 0.0f;
		if (m_owner != NULL) {
			m_owner->m_racerFlags &= ~4;
		}
	}
	m_amount = (m_time + m_time) * g_rageRate;
	if (m_amount > 1.0f) {
		m_amount = 1.0f;
	}
}
