#include "game/modes/bonusgamemanager.h"

#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "core/application/commandline.h"
#include "frontend/dialogue/npctextmanager.h"
#include "frontend/foyer/foyerselectionhelpers.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "game/controller/gamecontroller.h"
#include "game/controller/gamecontrollerconfig.h"
#include "game/modes/bonuspickup.h"
#include "game/objects/gameanimatedobject.h"
#include "game/objects/gamemanager.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/race/legonormalracer.h"
#include "game/race/legoracer.h"
#include "game/race/racehud.h"
#include "game/race/racesupport.h"
#include "game/runtime/gameframe.h"
#include "game/session/gamecontrollersession.h"
#include "game/session/storymanager.h"
#include "game/state/gamerandom.h"
#include "input/controller/inputcontrollermanager.h"
#include "input/service/inputdeviceservice.h"
#include "math/floatpair.h"
#include "math/matrix3.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisionservice.h"
#include "physics/dynamics/physicallifecycle.h"
#include "physics/timing/simulationscheduler.h"
#include "render/core/colorbytes.h"
#include "render/core/renderer.h"
#include "render/fonts/bitmapfontset.h"
#include "scene/animation/foyeranimation.h"
#include "scene/camera/controllercamera.h"
#include "scene/effects/controllersceneobject.h"
#include "scene/effects/secondaryfxmanager.h"
#include "scene/scripts/foyerscene.h"
#include "scene/scripts/foyerscenecontrolleractions.h"
#include "scene/terrain/terrain.h"

#include <math.h>
#include <new.h>
#include <stdio.h>

extern "C" int __cdecl _purecall(void);

LegoS32 __fastcall GetModelPointSortKey(DisplayRenderer*, void*, const Vector3*);                    // 4bdf00
void __fastcall PrepareFoyerSceneSelection(void*, void*, GameObject*);                               // 433050
void __fastcall ResetFoyerSceneStateObjects(GameObject*, void*);                                     // 433090
void __fastcall RefreshSecondaryModeWidgets(void*, void*);                                           // 433130
void __fastcall ApplyFoyerSceneStateMode(GameObject*, void*, LegoU32);                               // 4496a0
void __fastcall StartControllerMusic(GameController*, void*, LegoS32, LegoS32);                      // 40a290
void __fastcall StopControllerCdTrack(GameController*, void*);                                       // 40a3b0
void __fastcall PrepareSecondarySessionPlayers(GameObject*, void*);                                  // 428650
void __fastcall EnterSecondaryManagerMode(GameObject*, void*, LegoU32);                              // 427d90
																									 // 4b3950
GameObject* __cdecl FindGameObjectByName(const LegoChar*, LegoU32, const LegoU32*);                  // 4a37f0
LegoU32 __fastcall FoyerManagerGetObjectSize(GameObject*, void*);                                    // 4954a0
GameControllerScore* __fastcall GetControllerWorldScore(void*, void*, LegoU32, LegoU32);             // 40afe0
void __fastcall SetControllerWorldScore(void*, void*, LegoU32, LegoU32, const GameControllerScore*); // 40af90
void __fastcall LoadFoyerScene(FoyerSceneResourceView*, void*, GameObject*, LegoU32);              // 47fa00


// The deadlines of the clock's warning beeps (TIMER_WARN): one beep each
// time the clock drops below the next entry.
// GLOBAL: LEGORACERS2 0x0054934c
LegoFloat g_bonusWarningTimes[21] = {
	30.0f, 25.0f, 20.0f, 15.0f, 13.0f, 11.0f, 9.0f, 7.0f, 5.0f, 4.0f, 3.0f,
	2.5f,  2.0f,  1.66f, 1.33f, 1.0f,  0.75f, 0.5f, 0.25f, 0.0f, -1.0f
};

// The Arctic car's gravity scale by the number of carried balloons.
// GLOBAL: LEGORACERS2 0x0054927c
LegoFloat g_arcticGravityScale[6] = {1.0f, 1.0f, 0.8f, 0.6f, 0.5f, -0.2f};

// The NPC who speaks for each Sandy passenger (text 0x121 + passenger when
// picked up, 0x128 when dropped off).
// GLOBAL: LEGORACERS2 0x00534760
const LegoU32 g_sandyPassengerSpeakers[7] = {30, 18, 23, 12, 14, 29, 26};

// The map markers' size and colours, each built by a start-up routine.
// GLOBAL: LEGORACERS2 0x005784a8
static FloatPair g_bonusMarkerSize(0.02f, 0.026666665f); // 0.02 by 0.02 / 0.75
// GLOBAL: LEGORACERS2 0x00578254
static ColorBytes g_bonusArrowColor(0xff, 0xff, 0xff, 0xff);
// GLOBAL: LEGORACERS2 0x00578498
static ColorBytes g_bonusPickupColor(0xff, 0xff, 0xff, 0xff);
// GLOBAL: LEGORACERS2 0x0057849c
static ColorBytes g_bonusTargetColor(0xff, 0xff, 0xff, 0xff);

extern const BonusGameDispatch g_bonusGameDispatch;
extern const BonusGameDispatch g_dinoBonusGameDispatch;
extern const BonusGameDispatch g_arcticBonusGameDispatch;
extern const BonusGameDispatch g_marsBonusGameDispatch;
extern const BonusGameDispatch g_xalaxBonusGameDispatch;
extern const BonusGameDispatch g_sandyBonusGameDispatch;
static void __fastcall DestructBonusGameManager(GameObject*, void*);
static void __fastcall DestructDinoBonusGame(GameObject*, void*);
static GameObject* __fastcall DestroyDinoBonusGame(GameObject*, void*, LegoU32);
static void __fastcall DestructArcticBonusGame(GameObject*, void*);
static GameObject* __fastcall DestroyArcticBonusGame(GameObject*, void*, LegoU32);
static void __fastcall DestructXalaxBonusGame(GameObject*, void*);
static GameObject* __fastcall DestroyXalaxBonusGame(GameObject*, void*, LegoU32);
static void __fastcall DestructMarsBonusGame(GameObject*, void*);
static GameObject* __fastcall DestroyMarsBonusGame(GameObject*, void*, LegoU32);
static void __fastcall DestructSandyBonusGame(GameObject*, void*);
static GameObject* __fastcall DestroySandyBonusGame(GameObject*, void*, LegoU32);
static GameObject* __fastcall DestroyBonusGameManager(GameObject*, void*, LegoU32);

static void SetBonusTable(GameObject* p_manager, const BonusGameDispatch* p_table)
{
	p_manager->m_vtable = (const GameObjectDispatchView*) p_table;
}

// The physical part of a model object (at +0x58).
static inline PhysicalLifecycleState* GetObjectLifecycle(GameObject* p_object)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58);
}

// These take the state as `this` first and read its table through the
// object again (the same pointer), as retail's in-line copies do.
static inline const Vector3* GetObjectPosition(GameObject* p_object)
{
	PhysicalLifecycleState* state = GetObjectLifecycle(p_object);
	return DecompThiscall(&GetObjectLifecycle(p_object)->GetTransformDispatch()->m_position, state);
}

inline static const Matrix3* GetObjectRotation(GameObject* p_object)
{
	PhysicalLifecycleState* state = GetObjectLifecycle(p_object);
	return DecompThiscall(&GetObjectLifecycle(p_object)->GetTransformDispatch()->m_rotation, state);
}

static inline const Quaternion* GetObjectOrientation(GameObject* p_object)
{
	PhysicalLifecycleState* state = GetObjectLifecycle(p_object);
	return DecompThiscall(&GetObjectLifecycle(p_object)->GetTransformDispatch()->m_orientation, state);
}

static inline void SetObjectPosition(GameObject* p_object, const Vector3* p_position)
{
	PhysicalLifecycleState* state = GetObjectLifecycle(p_object);
	DecompThiscallVoid(&GetObjectLifecycle(p_object)->GetTransformDispatch()->m_setPosition, state, p_position);
}

// Lifecycle slot +0x24 (untyped in LifecycleTransformDispatch).
static inline void SetObjectOrientation(GameObject* p_object, const Quaternion* p_orientation)
{
	typedef void(__fastcall * SetOrientation)(PhysicalLifecycleState*, void*, const Quaternion*);
	PhysicalLifecycleState* state = GetObjectLifecycle(p_object);
	DecompThiscallVoid(
		(const SetOrientation*) &GetObjectLifecycle(p_object)->GetTransformDispatch()->m_unk0x24,
		state,
		p_orientation
	);
}

static inline const LegoRacerDispatch* GetRacerDispatch(LegoNormalRacer* p_racer)
{
	return (const LegoRacerDispatch*) p_racer->m_vtable;
}

static inline const Vector3* GetRacerPosition(LegoNormalRacer* p_racer)
{
	return DecompThiscall(&GetRacerDispatch(p_racer)->m_position, p_racer);
}

// LegoRacer::SetIgnoreControllerInputs (0x0044a550) and the racer's slot
// +0x74: the racer stops reacting to the player.
static inline void StopRacerControl(LegoNormalRacer* p_racer)
{
	DecompThiscallFunctionVoid(&SetFoyerControllerActive, p_racer, 1);
	DecompThiscallVoid(&GetRacerDispatch(p_racer)->m_setCarControlFlags, p_racer, 1);
}

// LegoRacer::FreezePlayer (0x004496a0).
static inline void FreezeRacer(LegoNormalRacer* p_racer, LegoU32 p_frozen)
{
	DecompThiscallFunctionVoid(&ApplyFoyerSceneStateMode, p_racer, p_frozen);
}

static inline void PlayBonusSound(AudioSourceRecord* p_sound)
{
	DecompThiscallVoid(&p_sound->m_vtable->m_resetPlaybackState, p_sound);
}

extern const LegoFloat g_bonusFadeInTime;
extern const LegoFloat g_bonusEndPauseTime;

// EffectScreenFades::ScreenFade.
static inline void FadeBonusScreen(LegoU32 p_mode, LegoFloat p_duration)
{
	((SecondaryFxManager*) g_gameController.m_secondaryFxManager)->m_state->SetMode(p_mode, p_duration);
}

static const LegoFloat* GetBonusLayoutPosition(LegoU32 p_index)
{
	return ((RaceHudManager*) g_gameController.m_unk0x88)->m_positions.GetPosition(p_index);
}

// The squared distance between two points, summed as in retail.
static inline LegoFloat BonusDistanceSquared(const Vector3* p_from, const Vector3* p_to)
{
	LegoFloat dx = p_from->m_x - p_to->m_x;
	LegoFloat dy = p_from->m_y - p_to->m_y;
	LegoFloat dz = p_from->m_z - p_to->m_z;
	return dz * dz + dy * dy + dx * dx;
}

// The player arrow points the way the racer faces: the angle of the
// orientation's forward column, a quarter turn back. Retail stores the float
// in the sprite's type word.
static inline void PointBonusArrow(GlobalOverlaySprite* p_arrow, LegoNormalRacer* p_racer)
{
	Matrix3 matrix;
	matrix.FUN_004a4d30(
		(const LegoFloat*) DecompThiscall(&GetRacerDispatch(p_racer)->m_orientation, p_racer)
	);
	LegoFloat angle = (LegoFloat) atan2(matrix.m_values[0][2], -matrix.m_values[2][2]) - 3.14159274f * 0.5f;
	p_arrow->SetType(*(LegoU32*) &angle);
}

GameObject* __fastcall ConstructBonusGameManager(void*, void*);
void __fastcall BonusGameManagerBegin(BonusGameManager*, void*, LegoS32);
void __fastcall RestartBonusGame(BonusGameManager*, void*);
void __fastcall BonusGameManagerLoadTextures(BonusGameManager*, void*);
void __fastcall EndBonusGame(BonusGameManager*, void*, LegoS32);
void __fastcall GetBonusMapPosition(BonusGameManager*, void*, LegoFloat*, const Vector3*);

// STUB: LEGORACERS2 0x00495480
GameObject* ConstructDinoBonusGame(void* p_storage, void*)
{
	BonusGameManager* manager = (BonusGameManager*) DecompThiscallFunction(&ConstructBonusGameManager, p_storage);
	SetBonusTable(manager, &g_dinoBonusGameDispatch);
	manager->m_modelPath = "game data\\common\\models\\pickups\\bonus_dino.md2";
	return manager;
}

// Slot +0x74 of every class but Arctic: the car's gravity is the normal one.
// Retail 0x004954b0 (inside the inventory entry at 0x004954a0).
LegoFloat __fastcall GetBonusGameGravity(BonusGameManager*, void*)
{
	return g_physicalLifecycleGravity;
}

// Dino: 330 s for 6 deliveries, or 270 s for 8.
// Retail 0x004954f0 (inside the inventory entry at 0x004954e0).
void __fastcall BeginDinoBonusGame(BonusGameManager* p_manager, void*, LegoS32 p_variant)
{
	BonusGameManagerBegin(p_manager, NULL, p_variant);
	if (p_variant != 0) {
		p_manager->m_timeLimit = 270.0f;
		p_manager->m_needed = 8;
	}
	else {
		p_manager->m_timeLimit = 330.0f;
		p_manager->m_needed = 6;
	}
	p_manager->m_capacity = 5;
	p_manager->m_timeLeft = p_manager->m_timeLimit;
	p_manager->m_showTarget = 1;
}

// FUNCTION: LEGORACERS2 0x004954c0
static GameObject* __fastcall DestroyDinoBonusGame(GameObject* p_object, void*, LegoU32 p_flags)
{
	DecompThiscallFunctionVoid(&DestructDinoBonusGame, p_object);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// The destructor proper: restores this game's table, then the base's.
// FUNCTION: LEGORACERS2 0x004954e0
static void __fastcall DestructDinoBonusGame(GameObject* p_object, void*)
{
	p_object->m_vtable = (const GameObjectDispatchView*) &g_dinoBonusGameDispatch;
	DecompThiscallFunctionVoid(&DestructBonusGameManager, p_object);
}

// FUNCTION: LEGORACERS2 0x00495540
void __fastcall RestartDinoBonusGame(BonusGameManager* p_manager, void*)
{
	DecompThiscallFunctionVoid(&RestartBonusGame, p_manager);
	if (p_manager->m_variant != 0) {
		p_manager->m_timeLimit = 270.0f;
		p_manager->m_needed = 8;
	}
	else {
		p_manager->m_timeLimit = 330.0f;
		p_manager->m_needed = 6;
	}
	p_manager->m_capacity = 5;
	p_manager->m_timeLeft = p_manager->m_timeLimit;
	p_manager->m_showTarget = 1;
}

// STUB: LEGORACERS2 0x00495590
void __fastcall LoadDinoBonusTextures(BonusGameManager* p_manager, void*)
{
	DecompThiscallFunctionVoid(&BonusGameManagerLoadTextures, p_manager);
	p_manager->m_fullIconTexture =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Bonus Games\\PC\\barrel.tga", 0, -1, 1, 1);
	p_manager->m_emptyIconTexture =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Bonus Games\\PC\\barrel0.tga", 0, -1, 1, 1);
}

// STUB: LEGORACERS2 0x00495680
GameObject* ConstructArcticBonusGame(void* p_storage, void*)
{
	BonusGameManager* manager = (BonusGameManager*) DecompThiscallFunction(&ConstructBonusGameManager, p_storage);
	SetBonusTable(manager, &g_arcticBonusGameDispatch);
	manager->m_modelPath = "game data\\common\\models\\pickups\\bonus_arctic.md2";
	return manager;
}

// Arctic: 360 s, or 300 s, for 8 deliveries; keeps the normal gravity.
// Retail 0x004956d0 (inside the inventory entry at 0x004956c0).
void __fastcall BeginArcticBonusGame(BonusGameManager* p_manager, void*, LegoS32 p_variant)
{
	BonusGameManagerBegin(p_manager, NULL, p_variant);
	if (p_variant != 0) {
		p_manager->m_timeLimit = 300.0f;
	}
	else {
		p_manager->m_timeLimit = 360.0f;
	}
	p_manager->m_needed = 8;
	p_manager->m_timeLeft = p_manager->m_timeLimit;
	p_manager->m_capacity = 5;
	p_manager->m_showTarget = 1;
	((ArcticBonusGame*) p_manager)->m_gravity = g_physicalLifecycleGravity;
}

// FUNCTION: LEGORACERS2 0x004956a0
static GameObject* __fastcall DestroyArcticBonusGame(GameObject* p_object, void*, LegoU32 p_flags)
{
	DecompThiscallFunctionVoid(&DestructArcticBonusGame, p_object);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// The destructor proper: restores this game's table, then the base's.
// FUNCTION: LEGORACERS2 0x004956c0
static void __fastcall DestructArcticBonusGame(GameObject* p_object, void*)
{
	p_object->m_vtable = (const GameObjectDispatchView*) &g_arcticBonusGameDispatch;
	DecompThiscallFunctionVoid(&DestructBonusGameManager, p_object);
}

// PS2 cArcticBonusGame::Restart.
// FUNCTION: LEGORACERS2 0x00495730
void __fastcall ArcticBonusGameRestart(BonusGameManager* p_manager, void*)
{
	DecompThiscallFunctionVoid(&RestartBonusGame, p_manager);
	if (p_manager->m_variant != 0) {
		p_manager->m_timeLimit = 300.0f;
	}
	else {
		p_manager->m_timeLimit = 360.0f;
	}
	p_manager->m_needed = 8;
	p_manager->m_timeLeft = p_manager->m_timeLimit;
	p_manager->m_capacity = 5;
	p_manager->m_showTarget = 1;
	((ArcticBonusGame*) p_manager)->m_gravity = g_physicalLifecycleGravity;
}

// PS2 cArcticBonusGame::LoadTextures.
// STUB: LEGORACERS2 0x00495780
void __fastcall ArcticBonusGameLoadTextures(BonusGameManager* p_manager, void*)
{
	DecompThiscallFunctionVoid(&BonusGameManagerLoadTextures, p_manager);
	p_manager->m_fullIconTexture =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Bonus Games\\PC\\balloon.tga", 0, -1, 1, 1);
	p_manager->m_emptyIconTexture =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Bonus Games\\PC\\balloon_grey.tga", 0, -1, 1, 1);
}

// Slot +0x68 (Arctic): takes a shown pickup while there is room; the last
// balloon starts the float timer.
// PS2 cArcticBonusGame::ProcessPickup.
// FUNCTION: LEGORACERS2 0x004957d0
void __fastcall ArcticBonusGameProcessPickup(BonusGameManager* p_manager, void*, GameObject* p_pickup)
{
	ArcticBonusGame* arctic = (ArcticBonusGame*) p_manager;
	BonusPickup* pickup = (BonusPickup*) p_pickup;
	if (arctic->m_carried < arctic->m_capacity && pickup->m_state == BonusPickup::e_stateShown &&
		pickup->IsReturning() == FALSE) {
		if (++arctic->m_carried == arctic->m_capacity) {
			arctic->m_floatTimer = 0;
			arctic->m_floatStep = 0;
		}
		pickup->SetState(2, NULL, NULL);
		PlayBonusSound(arctic->m_scoreSound);
	}
}

// Slot +0x74 (Arctic): the gravity scaled by the carried balloons.
// Retail 0x00495830 (inside the inventory entry at 0x004957d0).
LegoFloat __fastcall GetArcticBonusGravity(BonusGameManager* p_manager, void*)
{
	return g_arcticGravityScale[p_manager->m_carried] * ((ArcticBonusGame*) p_manager)->m_gravity;
}

// Slot +0x7c (Arctic): the base game without the warning beeps, plus the
// float: one second after the last balloon a message, 8.5 s after it the
// balloons drop and the gravity is restored.
// Retail 0x00495850 (inside the inventory entry at 0x004957d0).
LegoU32 __fastcall UpdateArcticBonusGame(BonusGameManager* p_manager, void*, LegoFloat p_elapsed)
{
	ArcticBonusGame* arctic = (ArcticBonusGame*) p_manager;
	arctic->m_timeLeft = arctic->m_timeLeft - p_elapsed;
	if (arctic->m_timeLeft < 0.0f) {
		arctic->m_timeLeft = 0;
		arctic->m_won = 0;
		EndBonusGame(arctic, NULL, 0x8b);
	}
	if (arctic->m_delivered == arctic->m_needed) {
		arctic->m_won = 1;
		EndBonusGame(arctic, NULL, 0x23);
	}
	if (arctic->m_carried != 0) {
		Vector3 target = arctic->m_targetPosition;
		if (BonusDistanceSquared(&target, GetRacerPosition(arctic->m_racer)) < 500.0f) {
			arctic->m_deliveryDelay = arctic->m_deliveryDelay - p_elapsed;
			if (arctic->m_deliveryDelay < 0.0f) {
				arctic->m_deliveryDelay = 0.5f;
				DecompThiscallVoid(&GetBonusGameDispatch(arctic)->m_deliver, arctic);
			}
		}
	}
	if (arctic->m_carried == arctic->m_capacity) {
		arctic->m_floatTimer = p_elapsed + arctic->m_floatTimer;
		switch (arctic->m_floatStep) {
		case 0:
			if (arctic->m_floatTimer > 1.0f) {
				arctic->m_floatStep = 1;
				CharBuffer24 name("BONUS_ARC1");
				((NpcTextManager*) g_gameController.m_npcTextManager)->SetTextByName(0, name.m_data, 7.5f, 0);
				return 1;
			}
			break;
		case 1:
			if (arctic->m_floatTimer > 8.5f) {
				DecompThiscallVoid(&GetBonusGameDispatch(arctic)->m_hitByRacer, arctic);
				SetPhysicalLifecycleGravity(arctic->m_gravity);
				ClearSecondaryNpcTextMode(g_gameController.m_npcTextManager, NULL, 0);
				arctic->m_floatStep = 2;
				return 1;
			}
			break;
		}
	}
	return 1;
}

// GLOBAL: LEGORACERS2 0x00578218
static GameObjectTemplate g_bonusGameTemplate = GameObjectTemplate(2, CharBuffer24("NoName"), CharBuffer24(""));

// Retail builds the type word with GameObjectType's constructor (0x00401410).
// STUB: LEGORACERS2 0x00496700
GameObject* __fastcall ConstructBonusGameManager(void* p_storage, void*)
{
	GameObject* manager;
	manager = new (p_storage) GameObject(e_gameObjectClass9, &g_bonusGameTemplate, NULL);
	((BonusGameManager*) manager)->m_texturesLoaded = 0;
	SetBonusTable(manager, &g_bonusGameDispatch);
	return manager;
}

GameObject* ConstructSandyBonusGame(void*, void*);
GameObject* ConstructMarsBonusGame(void*, void*);
GameObject* ConstructXalaxBonusGame(void*, void*);

// FUNCTION: LEGORACERS2 0x00496730
static GameObject* __fastcall DestroyBonusGameManager(GameObject* p_object, void*, LegoU32 p_flags)
{
	DecompThiscallFunctionVoid(&DestructBonusGameManager, p_object);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// The base destructor: restores the bonus game table and runs ~GameObject.
// FUNCTION: LEGORACERS2 0x00496750
static void __fastcall DestructBonusGameManager(GameObject* p_object, void*)
{
	p_object->m_vtable = (const GameObjectDispatchView*) &g_bonusGameDispatch;
	p_object->GameObject::~GameObject();
}

// Creates the bonus game manager for the world (0 sandy, 1 arctic, 2 dino,
// 3 mars, anything else xalax) and runs its setup. As in retail, a failed
// allocation is not checked before the setup call.
// STUB: LEGORACERS2 0x00496760
GameObject* __cdecl CreateBonusGameManager(LegoS32 p_world)
{
	GameObject* manager = NULL;
	void* storage;
	switch (p_world) {
	case 0:
		storage = AllocateHeapMemory(sizeof(SandyBonusGame));
		if (storage != NULL) {
			manager = ConstructSandyBonusGame(storage, NULL);
		}
		break;
	case 1:
		storage = AllocateHeapMemory(sizeof(ArcticBonusGame));
		if (storage != NULL) {
			manager = ConstructArcticBonusGame(storage, NULL);
		}
		break;
	case 2:
		storage = AllocateHeapMemory(sizeof(BonusGameManager));
		if (storage != NULL) {
			manager = ConstructDinoBonusGame(storage, NULL);
		}
		break;
	case 3:
		storage = AllocateHeapMemory(sizeof(BonusGameManager));
		if (storage != NULL) {
			manager = ConstructMarsBonusGame(storage, NULL);
		}
		break;
	default:
		storage = AllocateHeapMemory(sizeof(BonusGameManager));
		if (storage != NULL) {
			manager = ConstructXalaxBonusGame(storage, NULL);
		}
		break;
	}
	DecompThiscallVoid(&manager->m_vtable->m_initialize, manager);
	return manager;
}

// The shared setup: a centred message text record in the second font and
// the three sounds. PS2 BonusGameManager::InitialiseObject.
// Retail 0x00496860. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall InitializeBonusGameManager(GameObject* p_object, void*)
{
	BonusGameManager* manager = (BonusGameManager*) p_object;
	if ((manager->m_flags & 0x800000) == 0) {
		LegoU32 parameters[13];
		for (LegoS32 word = 0; word < 13; word++) {
			parameters[word] = 0;
		}
		parameters[1] = 0xffffffff;
		parameters[6] = 0x3f800000;
		parameters[7] = 0x3f800000;
		parameters[10] = 0x3f800000;
		GlobalOverlayRecord* record = g_globalOverlayManager.AllocateRecord(parameters, -1);
		manager->m_message = record;
		LegoFloat position[2];
		position[0] = 0.5f;
		position[1] = 0.5f;
		record->SetPosition(position, 0xffffffff);
		manager->m_message->SetFont(g_gameController.m_fontSet->m_fonts[1]);

		// Function-local statics in retail (0x00578260, 0x00578380, 0x005784d0,
		// guard byte 0x00578258); the second flag word is cleared every time.
		static AudioSourceTemplate score("BONUS_SCORE", "game data\\sounds\\common\\checkpt.vag", "noname");
		static AudioSourceTemplate guard("BONUS_GUARD", "game data\\sounds\\weapons\\ststeal.vag", "noname");
		static AudioSourceTemplate warn("TIMER_WARN", "game data\\sounds\\common\\timeout.vag", "noname");
		score.m_flags[1] = 0;
		guard.m_flags[1] = 0;
		warn.m_flags[1] = 0;
		AudioService* audio = GetAudioService(1);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &score, (LegoU32) manager, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &guard, (LegoU32) manager, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &warn, (LegoU32) manager, 0);
		CharBuffer24 scoreName("BONUS_SCORE");
		manager->m_scoreSound =
			DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) manager, (LPCSTR) scoreName.m_data);
		CharBuffer24 guardName("BONUS_GUARD");
		manager->m_guardSound =
			DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) manager, (LPCSTR) guardName.m_data);
		CharBuffer24 warnName("TIMER_WARN");
		manager->m_warnSound =
			DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) manager, (LPCSTR) warnName.m_data);
	}
	manager->GameObject::Initialize();
	manager->m_state = BonusGameManager::e_stateIdle;
}

// PS2 BonusGameManager::ShutDownObject (slot +0x1c): stops the three sounds,
// frees the message text and the class's textures (slot +0x64).
// FUNCTION: LEGORACERS2 0x00496e10
void __fastcall RemoveBonusGameManager(GameObject* p_object, void*)
{
	BonusGameManager* manager = (BonusGameManager*) p_object;
	manager->GameObject::Remove();
	AudioService* audio = GetAudioService(1);
	DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, manager->m_warnSound);
	DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, manager->m_guardSound);
	DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, manager->m_scoreSound);
	manager->m_message->Release();
	DecompThiscallVoid(&GetBonusGameDispatch(manager)->m_releaseTextures, manager);
}

LegoU32 __fastcall UpdateBonusIntro(BonusGameManager*, void*, LegoFloat);
LegoU32 __fastcall WaitForBonusStart(BonusGameManager*, void*, LegoFloat);
LegoU32 __fastcall BonusGameManagerStateEndPause(BonusGameManager*, void*, LegoFloat);
LegoU32 __fastcall UpdateBonusOutro(BonusGameManager*, void*, LegoFloat);
LegoU32 __fastcall UpdateBonusAfterAward(BonusGameManager*, void*, LegoFloat);

// The update slot: runs the current state. Setup leaves the state at 8, so
// outside a bonus game (every race) it does nothing.
// Retail 0x00496e70 (inside the inventory entry at 0x00496e10).
LegoU32 __fastcall UpdateBonusGameManager(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	BonusGameManager* manager = (BonusGameManager*) p_object;
	switch (manager->m_state) {
	case BonusGameManager::e_stateIntro:
		return UpdateBonusIntro(manager, NULL, p_elapsed);
	case BonusGameManager::e_stateWaitStart:
		return WaitForBonusStart(manager, NULL, p_elapsed);
	case BonusGameManager::e_statePlaying:
		return DecompThiscall(&GetBonusGameDispatch(manager)->m_updatePlaying, manager, p_elapsed);
	case BonusGameManager::e_stateEndPause:
		return BonusGameManagerStateEndPause(manager, NULL, p_elapsed);
	case BonusGameManager::e_stateOutro:
		return UpdateBonusOutro(manager, NULL, p_elapsed);
	case BonusGameManager::e_stateAfterAward:
		return UpdateBonusAfterAward(manager, NULL, p_elapsed);
	}
	return 0;
}

// Slot +0x54, called by the game controller once the world's bonus layer is
// loaded: resets the counts, freezes the player's racer and runs the intro
// event list (Adventure only, or the one named by "/script"), else asks for
// a button press. PS2 BonusGameManager::Begin.
// PS2 cBonusGameManager::Begin.
// STUB: LEGORACERS2 0x00496f00
void __fastcall BonusGameManagerBegin(BonusGameManager* p_manager, void*, LegoS32 p_variant)
{
	FadeBonusScreen(2, g_bonusFadeInTime);
	AudioService* audio = GetAudioService(1);
	DecompThiscallVoid(&audio->m_vtable->m_setMusicEnabled, audio, 0);
	p_manager->m_timer = 0;
	p_manager->m_deliveryDelay = 0;
	p_manager->m_delivered = 0;
	p_manager->m_carried = 0;
	p_manager->m_variant = p_variant;
	p_manager->m_newlyAwarded = 0;
	p_manager->m_warningIndex = 0;
	p_manager->m_racer = (LegoNormalRacer*) g_gameControllerSession->m_unk0x28[0];
	DecompThiscallFunctionVoid(&PrepareFoyerSceneSelection, g_gameController.m_unk0x88, p_manager->m_racer);
	((GameObjectView*) p_manager->m_racer->m_camera)->UpdateGameObjectRenderGeometry();
	FreezeRacer(p_manager->m_racer, 1);
	if (g_gameControllerSession->m_unk0x04 != 0) {
		p_manager->m_eventList = FindFoyerSceneResource(p_variant != 0 ? "bonus_intro_2" : "bonus_intro_1");
	}
	else {
		p_manager->m_eventList = NULL;
	}
	if (FUN_004b4a60("/script")) {
		LegoChar name[32];
		FUN_004b4a80("/script", name, 0x1f);
		p_manager->m_eventList = FindFoyerSceneResource(name);
	}
	if (p_manager->m_eventList != NULL) {
		DecompThiscallFunctionVoid(&LoadFoyerScene, p_manager->m_eventList, p_manager->m_racer, 1);
		p_manager->m_state = BonusGameManager::e_stateIntro;
	}
	else {
		DecompThiscallFunctionVoid(&ShowNpcHelpText, g_gameController.m_npcTextManager, 0, 4, -1.0f, 0);
		p_manager->m_state = BonusGameManager::e_stateWaitStart;
		FreezeRacer(p_manager->m_racer, 1);
		p_manager->m_buttonsReleased = 0;
	}
	GetInitializedSimulationScheduler()->Reset(0);
}

// Slot +0x58, the pause menu's restart: the track's objects are reset and
// the game waits for a button press again. PS2 BonusGameManager::Restart.
// STUB: LEGORACERS2 0x00497090
void __fastcall RestartBonusGame(BonusGameManager* p_manager, void*)
{
	DecompThiscallFunctionVoid(&StopControllerCdTrack, &g_gameController);
	DecompThiscallFunctionVoid(&ResetFoyerSceneStateObjects, (GameObject*) g_gameController.m_unk0x88);
	FadeBonusScreen(2, g_bonusFadeInTime);
	AudioService* audio = GetAudioService(1);
	DecompThiscallVoid(&audio->m_vtable->m_unk0x50, audio, 2);
	p_manager->m_timer = 0;
	p_manager->m_deliveryDelay = 0;
	p_manager->m_delivered = 0;
	p_manager->m_carried = 0;
	p_manager->m_newlyAwarded = 0;
	p_manager->m_warningIndex = 0;
	p_manager->m_racer = (LegoNormalRacer*) g_gameControllerSession->m_unk0x28[0];
	DecompThiscallFunctionVoid(&PrepareFoyerSceneSelection, g_gameController.m_unk0x88, p_manager->m_racer);
	((GameObjectView*) p_manager->m_racer->m_camera)->UpdateGameObjectRenderGeometry();
	FreezeRacer(p_manager->m_racer, 1);
	GetInitializedSimulationScheduler()->Reset(0);
	g_gameController.ReinitializeRaceObjects();
	p_manager->SetUpMap();
	p_manager->SetUpCounter();
	DecompThiscallVoid(&GetBonusGameDispatch(p_manager)->m_setUpCarriedIcons, p_manager);
	DecompThiscallFunctionVoid(&ShowNpcHelpText, g_gameController.m_npcTextManager, 0, 4, -1.0f, 0);
	p_manager->m_state = BonusGameManager::e_stateWaitStart;
	p_manager->m_buttonsReleased = 0;
	FreezeRacer(p_manager->m_racer, 1);
	audio = GetAudioService(1);
	DecompThiscallVoid(&audio->m_vtable->m_setMusicEnabled, audio, 0);
}

// Slot +0x5c, the pause and results menus' quit: the track is destroyed. In
// Adventure the game returns to the world's island (session mode 7), except
// from the results menu when called with p_fromResults; otherwise to the
// main menu. PS2 BonusGameManager::QuitBonus.
// STUB: LEGORACERS2 0x004971d0
void __fastcall QuitBonusGame(BonusGameManager* p_manager, void*, LegoU32 p_fromResults)
{
	DecompThiscallFunctionVoid(&StopControllerCdTrack, &g_gameController);
	DecompThiscallFunctionVoid(&ResetFoyerSceneStateObjects, (GameObject*) g_gameController.m_unk0x88);
	g_gameController.DestroyTrack();
	GameControllerSession* session = g_gameControllerSession;
	if (session->m_unk0x04 != 0 &&
		(p_fromResults == 0 || p_manager->m_state != BonusGameManager::e_stateResults)) {
		session->m_mode = 7;
		DecompThiscallFunctionVoid(&PrepareSecondarySessionPlayers, g_gameController.m_secondaryManager);
		g_gameController.m_state = 2;
		g_gameController.m_stateStarted = 0;
		g_gameController.m_requestedState = g_gameControllerSession->m_selectedMode;
		p_manager->m_state = BonusGameManager::e_stateIdle;
		return;
	}
	g_gameController.m_state = 2;
	g_gameController.m_stateStarted = 0;
	p_manager->m_state = BonusGameManager::e_stateIdle;
}

// The award menu (0x30) closed: 3 s later the results menu opens. PS2
// BonusGameManager::NotifyBonusHasBeenAwarded.
// FUNCTION: LEGORACERS2 0x00497280
void BonusGameManager::NotifyBonusGameAwarded()
{
	m_state = BonusGameManager::e_stateAfterAward;
	m_timer = 0;
	DecompThiscallFunctionVoid(&RefreshSecondaryModeWidgets, g_gameController.m_unk0x88);
}

// State 0: waits for the intro event list, then asks for a button press.
// PS2 BonusGameManager::StateIntro.
// FUNCTION: LEGORACERS2 0x004972a0
LegoU32 __fastcall UpdateBonusIntro(BonusGameManager* p_manager, void*, LegoFloat)
{
	LegoU32 running = DecompThiscallFunction(&IsFoyerSceneRunning, p_manager->m_eventList);
	if (running == 0) {
		p_manager->m_state = BonusGameManager::e_stateWaitStart;
		p_manager->m_buttonsReleased = running;
		FreezeRacer(p_manager->m_racer, 1);
		DecompThiscallFunctionVoid(&ShowNpcHelpText, g_gameController.m_npcTextManager, 0, 4, -1.0f, 0);
		return 1;
	}
	return 0;
}

// State 1: once every button is released, the next press starts the clock,
// the music and the racer.
// STUB: LEGORACERS2 0x00497300
LegoU32 __fastcall WaitForBonusStart(BonusGameManager* p_manager, void*, LegoFloat)
{
	LegoU8 input[4];
	*(LegoU16*) &input[2] = 0;
	input[0] = 0;
	input[1] = 0;
	g_inputControllerManager->GetControllerInputForOwner((LegoU32) p_manager->m_racer, (LegoU32*) input, 0, 1);
	LegoU32 buttons = ((LegoU32) input[0] << 8) | input[1];
	if (buttons == 0) {
		if (p_manager->m_buttonsReleased == 0) {
			p_manager->m_buttonsReleased = 1;
			return 1;
		}
		return 0;
	}
	if (p_manager->m_buttonsReleased != 0) {
		DecompThiscallFunctionVoid(&StartControllerMusic, &g_gameController, 3, 1);
		DecompThiscall(&g_inputService->m_vtable->poll, g_inputService, 1);
		p_manager->m_state = BonusGameManager::e_statePlaying;
		FreezeRacer(p_manager->m_racer, 0);
		DecompThiscallFunctionVoid(&ClearFoyerNpcText, g_gameController.m_npcTextManager);
		return 1;
	}
	return 0;
}

// Slot +0x7c, state 2: runs the clock (with warning beeps), ends the game on
// time out or once enough pickups are delivered, and delivers one carried
// pickup every 0.5 s while the racer is near the target.
// Retail 0x004973c0 (inside the inventory entry at 0x00497300).
LegoU32 __fastcall UpdateBonusGamePlaying(BonusGameManager* p_manager, void*, LegoFloat p_elapsed)
{
	p_manager->m_timeLeft = p_manager->m_timeLeft - p_elapsed;
	if (p_manager->m_timeLeft < g_bonusWarningTimes[p_manager->m_warningIndex]) {
		AudioSourceRecord* warn = p_manager->m_warnSound;
		DecompThiscallVoid(&warn->m_vtable->m_setMaximumGain, warn, 2.0f);
		PlayBonusSound(p_manager->m_warnSound);
		p_manager->m_warningIndex++;
	}
	if (p_manager->m_timeLeft < 0.0f) {
		p_manager->m_timeLeft = 0;
		p_manager->m_won = 0;
		EndBonusGame(p_manager, NULL, 0x8b);
	}
	if (p_manager->m_delivered >= p_manager->m_needed) {
		p_manager->m_won = 1;
		EndBonusGame(p_manager, NULL, 0x23);
	}
	if (p_manager->m_carried != 0) {
		Vector3 target = p_manager->m_targetPosition;
		if (BonusDistanceSquared(&target, GetRacerPosition(p_manager->m_racer)) < 500.0f) {
			p_manager->m_deliveryDelay = p_manager->m_deliveryDelay - p_elapsed;
			if (p_manager->m_deliveryDelay < 0.0f) {
				p_manager->m_deliveryDelay = 0.5f;
				DecompThiscallVoid(&GetBonusGameDispatch(p_manager)->m_deliver, p_manager);
			}
		}
	}
	return 1;
}

// Slot +0x78: the first carried pickup flies from above the racer to above
// the target.
// Retail 0x004974f0 (inside the inventory entry at 0x00497300).
void __fastcall DeliverBonusPickup(BonusGameManager* p_manager, void*)
{
	GameObject** pickups = p_manager->m_pickups;
	for (LegoS32 i = 0; i < p_manager->m_pickupCount; i++, pickups++) {
		BonusPickup* pickup = (BonusPickup*) *pickups;
		if (pickup->m_state == 2) {
			PlayBonusSound(p_manager->m_scoreSound);
			Vector3 start = *GetRacerPosition(p_manager->m_racer);
			start.m_y = start.m_y + 2.0f;
			Vector3 end = p_manager->m_targetPosition;
			end.m_y = end.m_y + 6.0f;
			pickup->SetState(BonusPickup::e_stateCollected, &start, &end);
			p_manager->m_carried--;
			p_manager->m_delivered++;
			return;
		}
	}
}

// A value in [-10, 10) from the game's second float stream.
static inline LegoFloat NextBonusDropSpread()
{
	GameFloatRandom* random = &GetGameRandomState()->m_floatStreams[1];
	random->m_frame = random->m_multiplier * random->m_frame + random->m_increment;
	LegoU32 bits = (random->m_mantissaMask & random->m_frame) | random->m_state;
	LegoFloat spread = (*(LegoFloat*) &bits - 1.0f - 0.5f) * 10.0f;
	return spread + spread;
}

// Slot +0x6c: another racer hit the player, who drops every carried pickup:
// each is thrown up from the car's roof in a random direction and comes back
// as a pickup after 2 s.
// Retail 0x004975b0 (inside the inventory entry at 0x00497300).
void __fastcall DropCarriedBonusPickups(BonusGameManager* p_manager, void*)
{
	PlayBonusSound(p_manager->m_guardSound);
	GameObject** pickups = p_manager->m_pickups;
	for (LegoS32 i = 0; i < p_manager->m_pickupCount; i++, pickups++) {
		BonusPickup* pickup = (BonusPickup*) *pickups;
		if (pickup->m_state != 2) {
			continue;
		}
		Vector3 position = *GetRacerPosition(p_manager->m_racer);
		Vector3 up;
		up.m_x = 0;
		up.m_y = 1.0f;
		up.m_z = 0;
		Matrix3 matrix;
		matrix.FUN_004a4d30((const LegoFloat*) GetObjectOrientation(p_manager->m_racer->m_car));
		up.FUN_004a4e00(&matrix);
		position.m_x = position.m_x + up.m_x;
		position.m_y = position.m_y + up.m_y;
		position.m_z = position.m_z + up.m_z;
		SetObjectPosition(pickup, &position);
		Vector3 velocity;
		velocity.m_y = 10.0f;
		velocity.m_x = NextBonusDropSpread();
		velocity.m_z = NextBonusDropSpread();
		PhysicalLifecycleState* state = GetObjectLifecycle(pickup);
		state->m_linearMomentum = velocity;
		state->m_linearVelocity = velocity;
		p_manager->m_carried--;
		pickup->SetState(BonusPickup::e_stateReturning, NULL, NULL);
	}
}

// A won game records the time taken as the world's best bonus time when it
// beats the stored one (or none is stored).
// STUB: LEGORACERS2 0x00497780
LegoU32 BonusGameManager::RecordBonusBestTime()
{
	GameControllerSettings* settings = GetGameControllerSettings();
	void* scores = (LegoU8*) settings + 0x244;
	LegoFloat best = DecompThiscallFunction(&GetControllerWorldScore, scores, g_gameControllerSession->m_selectedMode, m_variant)
						 ->m_value;
	LegoFloat time = m_timeLimit - m_timeLeft;
	if (best < 0.0f || time < best) {
		GameControllerScore score;
		score.m_name = settings->m_names[0];
		score.m_value = time;
		DecompThiscallFunctionVoid(&SetControllerWorldScore, scores, g_gameControllerSession->m_selectedMode, m_variant, &score);
		return 1;
	}
	return 0;
}

// The end of play: the message (0x23 won, 0x8b out of time) is shown in the
// centre and the racer stops. PS2 BonusGameManager::EndBonus.
// STUB: LEGORACERS2 0x00497820
void __fastcall EndBonusGame(BonusGameManager* p_manager, void*, LegoS32 p_message)
{
	if (p_manager->m_won == 1) {
		p_manager->RecordBonusBestTime();
	}
	p_manager->m_state = BonusGameManager::e_stateEndPause;
	p_manager->m_message->InitializeTextByIndex(p_message, 1, 0.0f);
	LegoFloat position[2];
	position[0] = 0.5f;
	position[1] = 0.5f;
	p_manager->m_message->SetPosition(position, 0xffffffff);
	p_manager->m_timer = 0;
	StopRacerControl(p_manager->m_racer);
	DecompThiscall(&g_inputService->m_vtable->poll, g_inputService, 0);
}

// State 3: the message blinks for 5 s. Then the outro event list runs
// (Adventure: "bonus_win" for a first win, "bonus_lose"), or the award menu
// opens for a first win, or the results menu. PS2 BonusGameManager::StateEndPause.
// PS2 cBonusGameManager::StateEndPause.
// STUB: LEGORACERS2 0x004978b0
LegoU32 __fastcall BonusGameManagerStateEndPause(BonusGameManager* p_manager, void*, LegoFloat p_elapsed)
{
	p_manager->m_timer = p_elapsed + p_manager->m_timer;
	if (p_manager->m_timer < g_bonusEndPauseTime) {
		p_manager->m_message->SetSelectionGridTextVisible((LegoS32) (p_manager->m_timer * 3.0f) & 1);
		return 1;
	}
	p_manager->m_eventList = NULL;
	if (g_gameControllerSession->m_unk0x04 != 0) {
		if (p_manager->m_won != 0) {
			p_manager->m_newlyAwarded = g_gameController.m_unk0x8c->NotifyBonusGameWon();
			if (p_manager->m_newlyAwarded != 0) {
				p_manager->m_eventList = FindFoyerSceneResource("bonus_win");
			}
		}
		else {
			p_manager->m_eventList = FindFoyerSceneResource("bonus_lose");
		}
	}
	if (p_manager->m_eventList != NULL) {
		DecompThiscallFunctionVoid(&LoadFoyerScene, p_manager->m_eventList, p_manager->m_racer, 1);
		p_manager->m_state = BonusGameManager::e_stateOutro;
	}
	else if (p_manager->m_won != 0 && p_manager->m_newlyAwarded != 0) {
		p_manager->m_state = BonusGameManager::e_stateAwardMenu;
		DecompThiscallFunctionVoid(&EnterSecondaryManagerMode, g_gameController.m_secondaryManager, 0x30);
		StopRacerControl(p_manager->m_racer);
	}
	else {
		DecompThiscallFunctionVoid(&EnterSecondaryManagerMode, g_gameController.m_secondaryManager, 0x29);
		p_manager->m_state = BonusGameManager::e_stateResults;
	}
	p_manager->m_message->SetSelectionGridTextVisible(0);
	return 1;
}

// State 4: waits for the outro event list, then the award or results menu.
// PS2 BonusGameManager::StateOutro.
// STUB: LEGORACERS2 0x004979d0
LegoU32 __fastcall UpdateBonusOutro(BonusGameManager* p_manager, void*, LegoFloat)
{
	if (DecompThiscallFunction(&IsFoyerSceneRunning, p_manager->m_eventList) != 0) {
		return 0;
	}
	StopRacerControl(p_manager->m_racer);
	if (p_manager->m_won != 0 && p_manager->m_newlyAwarded != 0) {
		p_manager->m_state = BonusGameManager::e_stateAwardMenu;
		DecompThiscallFunctionVoid(&EnterSecondaryManagerMode, g_gameController.m_secondaryManager, 0x30);
		return 1;
	}
	DecompThiscallFunctionVoid(&EnterSecondaryManagerMode, g_gameController.m_secondaryManager, 0x29);
	p_manager->m_state = BonusGameManager::e_stateResults;
	return 1;
}

// State 6: 3 s after the award menu, the results menu.
// FUNCTION: LEGORACERS2 0x00497a50
LegoU32 __fastcall UpdateBonusAfterAward(BonusGameManager* p_manager, void*, LegoFloat p_elapsed)
{
	p_manager->m_timer = p_elapsed + p_manager->m_timer;
	if (p_manager->m_timer > 3.0f) {
		DecompThiscallFunctionVoid(&EnterSecondaryManagerMode, g_gameController.m_secondaryManager, 0x29);
		p_manager->m_state = BonusGameManager::e_stateResults;
	}
	return 1;
}

// The race HUD's bonus objects (racehud.cpp): two sprite arrays, five
// sprites/texts and the map texture. Then the class's textures, the map,
// the counter and the carried icons are set up.
struct BonusGameHudObjects {
	GlobalOverlaySprite** m_carriedIcons;
	GlobalOverlaySprite* m_map;
	GlobalOverlaySprite** m_pickupMarkers;
	GlobalOverlaySprite* m_playerArrow;
	GlobalOverlaySprite* m_targetMarker;
	GlobalOverlaySprite* m_counterIcon;
	GlobalOverlayRecord* m_counterText;
	LegoS32 m_mapTexture;
};

// FUNCTION: LEGORACERS2 0x00497a90
void __fastcall SetBonusGameHudObjects(GameObject* p_object, void*, const void* p_objects)
{
	BonusGameManager* manager = (BonusGameManager*) p_object;
	const BonusGameHudObjects* objects = (const BonusGameHudObjects*) p_objects;
	manager->m_carriedIcons = objects->m_carriedIcons;
	manager->m_pickupMarkers = objects->m_pickupMarkers;
	manager->m_playerArrow = objects->m_playerArrow;
	manager->m_targetMarker = objects->m_targetMarker;
	manager->m_counterIcon = objects->m_counterIcon;
	manager->m_counterText = objects->m_counterText;
	manager->m_map = objects->m_map;
	manager->m_mapTexture = objects->m_mapTexture;
	DecompThiscallVoid(&GetBonusGameDispatch(manager)->m_loadTextures, manager);
	manager->SetUpMap();
	manager->SetUpCounter();
	DecompThiscallVoid(&GetBonusGameDispatch(manager)->m_setUpCarriedIcons, manager);
}

// The map's place on screen (layout 0x41 and 0x42) and the terrain bounds
// that map world x/z to it; then the class finds its pickups (slot +0x8c).
// STUB: LEGORACERS2 0x00497b10
void BonusGameManager::SetUpMap()
{
	const LegoFloat* position = GetBonusLayoutPosition(0x41);
	m_mapPosition[0] = position[0];
	m_mapPosition[1] = position[1];
	const LegoFloat* size = GetBonusLayoutPosition(0x42);
	m_mapSize[0] = size[0];
	m_mapSize[1] = size[1];
	Terrain* terrain = (Terrain*) g_gameControllerSession->m_unk0x48;
	Vector3 bounds;
	m_terrainMinimumX = terrain->GetMinimumBounds(&bounds)->m_x;
	m_terrainMinimumZ = terrain->GetMinimumBounds(&bounds)->m_z;
	m_inverseExtentX = 1.0f / (terrain->GetMaximumBounds(&bounds)->m_x - m_terrainMinimumX);
	m_inverseExtentZ = 1.0f / (terrain->GetMaximumBounds(&bounds)->m_z - m_terrainMinimumZ);
	DecompThiscallVoid(&GetBonusGameDispatch(this)->m_findPickups, this);
}

// The "delivered/needed" text (layout 0x45, scale 0x46, the fourth font)
// and its icon (layout 0x43 and 0x44).
// STUB: LEGORACERS2 0x00497be0
void BonusGameManager::SetUpCounter()
{
	m_counterText->SetPosition(GetBonusLayoutPosition(0x45), 0xffffffff);
	m_counterText->SetFont(g_gameController.m_fontSet->m_fonts[3]);
	m_counterText->SetList(4);
	m_counterScale = GetBonusLayoutPosition(0x46)[0];
	m_counterIcon->SetPosition(GetBonusLayoutPosition(0x43));
	m_counterIcon->SetSize(GetBonusLayoutPosition(0x44));
	m_counterIcon->SetTexture(m_fullIconTexture);
}

// Slot +0x80: the five carried icons in a row from layout 0x47, size 0x48,
// grey and hidden.
// Retail 0x00497c80 (inside the inventory entry at 0x00497be0).
void __fastcall SetUpBonusCarriedIcons(BonusGameManager* p_manager, void*)
{
	LegoFloat position[2];
	const LegoFloat* layout = GetBonusLayoutPosition(0x47);
	position[0] = layout[0];
	position[1] = layout[1];
	LegoFloat size[2];
	layout = GetBonusLayoutPosition(0x48);
	size[0] = layout[0];
	size[1] = layout[1];
	for (LegoS32 i = 0; i < 5; i++) {
		GlobalOverlaySprite* icon = p_manager->m_carriedIcons[i];
		icon->SetTexture(p_manager->m_emptyIconTexture);
		icon->SetPosition(position);
		icon->SetSize(size);
		icon->SetVisible(0);
		position[0] = 0.01f + position[0] + size[0];
	}
}

// The counter text, rebuilt every frame.
// FUNCTION: LEGORACERS2 0x00497d20
void BonusGameManager::UpdateCounter()
{
	LegoChar text[16];
	sprintf(text, "%d/%d", m_delivered, m_needed);
	m_counterText->InitializeNarrowText(text, 0, 0.0f);
	m_counterText->SetScale(m_counterScale);
	m_counterIcon->SetVisible(1);
}

// Slot +0x84: a marker for every shown pickup, the player's arrow and the
// target.
// Retail 0x00497d80 (inside the inventory entry at 0x00497d20).
void __fastcall UpdateBonusMap(BonusGameManager* p_manager, void*)
{
	LegoFloat mapPosition[2];
	GameObject** pickups = p_manager->m_pickups;
	for (LegoS32 i = 0; i < p_manager->m_pickupCount; i++, pickups++) {
		if (((BonusPickup*) *pickups)->m_state == BonusPickup::e_stateShown) {
			GlobalOverlaySprite* marker = p_manager->m_pickupMarkers[i];
			marker->SetVisible(1);
			GetBonusMapPosition(p_manager, NULL, mapPosition, GetObjectPosition(*pickups));
			marker->SetPosition(mapPosition);
		}
		else {
			p_manager->m_pickupMarkers[i]->SetVisible(0);
		}
	}
	GetBonusMapPosition(p_manager, NULL, mapPosition, GetRacerPosition(p_manager->m_racer));
	PointBonusArrow(p_manager->m_playerArrow, p_manager->m_racer);
	p_manager->m_playerArrow->SetPosition(mapPosition);
	p_manager->m_playerArrow->SetVisible(1);
	if (p_manager->m_showTarget != 0) {
		GetBonusMapPosition(p_manager, NULL, mapPosition, &p_manager->m_targetPosition);
		p_manager->m_targetMarker->SetPosition(mapPosition);
		p_manager->m_targetMarker->SetVisible(1);
	}
	else {
		p_manager->m_targetMarker->SetVisible(0);
	}
	p_manager->m_map->SetVisible(1);
}

// Slot +0x88: full icons for the carried pickups, grey ones for the room
// left.
// FUNCTION: LEGORACERS2 0x00497ee0
void __fastcall UpdateBonusCarriedIcons(BonusGameManager* p_manager, void*)
{
	LegoS32 i;
	for (i = 0; i < p_manager->m_carried; i++) {
		GlobalOverlaySprite* icon = p_manager->m_carriedIcons[i];
		icon->SetVisible(1);
		icon->SetTexture(p_manager->m_fullIconTexture);
	}
	for (i = p_manager->m_carried; i < p_manager->m_capacity; i++) {
		GlobalOverlaySprite* icon = p_manager->m_carriedIcons[i];
		icon->SetVisible(1);
		icon->SetTexture(p_manager->m_emptyIconTexture);
	}
}

// Slot +0x60 (shared part): the map marker textures and their sprites.
// PS2 BonusGameManager::LoadTextures.
// PS2 cBonusGameManager::LoadTextures.
// STUB: LEGORACERS2 0x00497f50
void __fastcall BonusGameManagerLoadTextures(BonusGameManager* p_manager, void*)
{
	p_manager->m_arrowTexture =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Bonus Games\\arrow.tga", 0, -1, 1, 1);
	p_manager->m_pickupTexture =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Bonus Games\\pickup.tga", 0, -1, 1, 1);
	p_manager->m_targetTexture =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Bonus Games\\target.tga", 0, -1, 1, 1);
	p_manager->m_playerArrow->SetColor(g_bonusArrowColor.GetWord());
	p_manager->m_playerArrow->SetSize(g_bonusMarkerSize.m_values);
	p_manager->m_playerArrow->SetTexture(p_manager->m_arrowTexture);
	p_manager->m_targetMarker->SetColor(g_bonusTargetColor.GetWord());
	p_manager->m_targetMarker->SetSize(g_bonusMarkerSize.m_values);
	p_manager->m_targetMarker->SetTexture(p_manager->m_targetTexture);
	for (LegoS32 i = 0; i < 16; i++) {
		GlobalOverlaySprite* marker = p_manager->m_pickupMarkers[i];
		marker->SetColor(g_bonusPickupColor.GetWord());
		marker->SetSize(g_bonusMarkerSize.m_values);
		marker->SetTexture(p_manager->m_pickupTexture);
		marker->SetVisible(0);
	}
	p_manager->m_texturesLoaded = 1;
}

// Frees the bonus HUD's textures (slot +0x64) once SetBonusGameHudObjects
// has loaded them.
// FUNCTION: LEGORACERS2 0x00498070
void __fastcall ReleaseBonusGameTextures(BonusGameManager* p_manager, void*)
{
	if (p_manager->m_texturesLoaded == 0) {
		return;
	}
	g_displayRenderer->ReleaseTextureResourceReference(p_manager->m_arrowTexture, 1);
	g_displayRenderer->ReleaseTextureResourceReference(p_manager->m_pickupTexture, 1);
	g_displayRenderer->ReleaseTextureResourceReference(p_manager->m_targetTexture, 1);
	g_displayRenderer->ReleaseTextureResourceReference(p_manager->m_fullIconTexture, 1);
	g_displayRenderer->ReleaseTextureResourceReference(p_manager->m_emptyIconTexture, 1);
	g_displayRenderer->ReleaseTextureResourceReference(p_manager->m_mapTexture, 1);
}

// The race HUD's per-frame call in a bonus game: counter, map and icons.
// FUNCTION: LEGORACERS2 0x00498100
void BonusGameManager::UpdateBonusGameHud()
{
	UpdateCounter();
	DecompThiscallVoid(&GetBonusGameDispatch(this)->m_updateMap, this);
	DecompThiscallVoid(&GetBonusGameDispatch(this)->m_updateCarriedIcons, this);
}

// Slot +0x8c: the pickups "pickup0", "pickup1"... (shown) and the position
// of the "target" object.
// Retail 0x00498120 (inside the inventory entry at 0x00498100).
void __fastcall FindBonusPickups(BonusGameManager* p_manager, void*)
{
	for (p_manager->m_pickupCount = 0;; p_manager->m_pickupCount++) {
		LegoChar name[16];
		sprintf(name, "pickup%i", p_manager->m_pickupCount);
		GameObject* pickup = FindGameObjectByName(CharBuffer24(name).m_data, 0, NULL);
		if (pickup == NULL) {
			break;
		}
		p_manager->m_pickups[p_manager->m_pickupCount] = pickup;
		((BonusPickup*) pickup)->SetState(BonusPickup::e_stateShown, NULL, NULL);
	}
	GameObject* target = FindGameObjectByName(CharBuffer24("target").m_data, 1, NULL);
	p_manager->m_targetPosition = *GetObjectPosition(target);
}

// A world position on the map: z runs across, x down; the terrain fills
// 0.8 of the map with a 0.05 border.
// STUB: LEGORACERS2 0x004981d0
void __fastcall GetBonusMapPosition(BonusGameManager* p_manager, void*, LegoFloat* p_result, const Vector3* p_world)
{
	LegoFloat across =
		(-(1.0f - (p_world->m_z - p_manager->m_terrainMinimumZ) * p_manager->m_inverseExtentZ - 0.5f) + 0.5f) * 0.8f +
		0.05f;
	across = across * p_manager->m_mapSize[0];
	LegoFloat down =
		((p_world->m_x - p_manager->m_terrainMinimumX) * p_manager->m_inverseExtentX - 0.5f + 0.5f) * 0.8f + 0.05f;
	down = down * p_manager->m_mapSize[1];
	p_result[0] = p_manager->m_mapPosition[0];
	p_result[1] = p_manager->m_mapPosition[1];
	p_result[0] = across + p_result[0];
	p_result[1] = down + p_result[1];
}

// STUB: LEGORACERS2 0x004982c0
GameObject* ConstructXalaxBonusGame(void* p_storage, void*)
{
	BonusGameManager* manager = (BonusGameManager*) DecompThiscallFunction(&ConstructBonusGameManager, p_storage);
	SetBonusTable(manager, &g_xalaxBonusGameDispatch);
	manager->m_modelPath = "game data\\common\\models\\pickups\\bonus_xalax.md2";
	return manager;
}

// Xalax: 240 s for 8 deliveries, or 180 s for 10.
// Retail 0x00498310 (inside the inventory entry at 0x00498300).
void __fastcall BeginXalaxBonusGame(BonusGameManager* p_manager, void*, LegoS32 p_variant)
{
	BonusGameManagerBegin(p_manager, NULL, p_variant);
	if (p_variant != 0) {
		p_manager->m_timeLimit = 180.0f;
		p_manager->m_needed = 10;
	}
	else {
		p_manager->m_timeLimit = 240.0f;
		p_manager->m_needed = 8;
	}
	p_manager->m_capacity = 5;
	p_manager->m_timeLeft = p_manager->m_timeLimit;
	p_manager->m_showTarget = 1;
}

// FUNCTION: LEGORACERS2 0x004982e0
static GameObject* __fastcall DestroyXalaxBonusGame(GameObject* p_object, void*, LegoU32 p_flags)
{
	DecompThiscallFunctionVoid(&DestructXalaxBonusGame, p_object);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// The destructor proper: restores this game's table, then the base's.
// FUNCTION: LEGORACERS2 0x00498300
static void __fastcall DestructXalaxBonusGame(GameObject* p_object, void*)
{
	p_object->m_vtable = (const GameObjectDispatchView*) &g_xalaxBonusGameDispatch;
	DecompThiscallFunctionVoid(&DestructBonusGameManager, p_object);
}

// FUNCTION: LEGORACERS2 0x00498360
void __fastcall RestartXalaxBonusGame(BonusGameManager* p_manager, void*)
{
	DecompThiscallFunctionVoid(&RestartBonusGame, p_manager);
	if (p_manager->m_variant != 0) {
		p_manager->m_timeLimit = 180.0f;
		p_manager->m_needed = 10;
	}
	else {
		p_manager->m_timeLimit = 240.0f;
		p_manager->m_needed = 8;
	}
	p_manager->m_capacity = 5;
	p_manager->m_timeLeft = p_manager->m_timeLimit;
	p_manager->m_showTarget = 1;
}

// Slot +0x60 of Mars and Xalax: power crystal icons.
// STUB: LEGORACERS2 0x004983b0
void __fastcall LoadCrystalBonusTextures(BonusGameManager* p_manager, void*)
{
	DecompThiscallFunctionVoid(&BonusGameManagerLoadTextures, p_manager);
	p_manager->m_fullIconTexture = g_displayRenderer->CreateTextureResource(
		"Game Data\\HUD\\Bonus Games\\PC\\power crystals full.tga",
		0,
		-1,
		1,
		1
	);
	p_manager->m_emptyIconTexture = g_displayRenderer->CreateTextureResource(
		"Game Data\\HUD\\Bonus Games\\PC\\power crystals grey.tga",
		0,
		-1,
		1,
		1
	);
}

// STUB: LEGORACERS2 0x00498420
GameObject* ConstructMarsBonusGame(void* p_storage, void*)
{
	BonusGameManager* manager = (BonusGameManager*) DecompThiscallFunction(&ConstructBonusGameManager, p_storage);
	SetBonusTable(manager, &g_marsBonusGameDispatch);
	manager->m_modelPath = "game data\\common\\models\\pickups\\bonus_mars.md2";
	return manager;
}

// Mars: 300 s, or 240 s, for 10 deliveries.
// Retail 0x00498470 (inside the inventory entry at 0x00498460).
void __fastcall BeginMarsBonusGame(BonusGameManager* p_manager, void*, LegoS32 p_variant)
{
	BonusGameManagerBegin(p_manager, NULL, p_variant);
	if (p_variant != 0) {
		p_manager->m_timeLimit = 240.0f;
	}
	else {
		p_manager->m_timeLimit = 300.0f;
	}
	p_manager->m_needed = 10;
	p_manager->m_timeLeft = p_manager->m_timeLimit;
	p_manager->m_capacity = 5;
	p_manager->m_showTarget = 1;
}

// FUNCTION: LEGORACERS2 0x00498440
static GameObject* __fastcall DestroyMarsBonusGame(GameObject* p_object, void*, LegoU32 p_flags)
{
	DecompThiscallFunctionVoid(&DestructMarsBonusGame, p_object);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// The destructor proper: restores this game's table, then the base's.
// FUNCTION: LEGORACERS2 0x00498460
static void __fastcall DestructMarsBonusGame(GameObject* p_object, void*)
{
	p_object->m_vtable = (const GameObjectDispatchView*) &g_marsBonusGameDispatch;
	DecompThiscallFunctionVoid(&DestructBonusGameManager, p_object);
}

// As in retail, the Mars restart keeps the time limit set by Begin (it
// tests the variant but sets no limit).
// STUB: LEGORACERS2 0x004984c0
void __fastcall RestartMarsBonusGame(BonusGameManager* p_manager, void*)
{
	DecompThiscallFunctionVoid(&RestartBonusGame, p_manager);
	p_manager->m_needed = 10;
	p_manager->m_capacity = 5;
	p_manager->m_timeLeft = p_manager->m_timeLimit;
	p_manager->m_showTarget = 1;
}

// Slot +0x68 (Dino, Mars, Xalax): takes a shown pickup while there is room.
// FUNCTION: LEGORACERS2 0x004984f0
void __fastcall CollectBonusPickup(BonusGameManager* p_manager, void*, GameObject* p_pickup)
{
	BonusPickup* pickup = (BonusPickup*) p_pickup;
	if (p_manager->m_carried < p_manager->m_capacity && pickup->m_state == BonusPickup::e_stateShown &&
		pickup->IsReturning() == FALSE) {
		p_manager->m_carried++;
		pickup->SetState(2, NULL, NULL);
		PlayBonusSound(p_manager->m_scoreSound);
	}
}

// The sandy bonus game has no pickup model; +0x204 starts at -1.
// STUB: LEGORACERS2 0x004985e0
GameObject* ConstructSandyBonusGame(void* p_storage, void*)
{
	SandyBonusGame* manager = (SandyBonusGame*) DecompThiscallFunction(&ConstructBonusGameManager, p_storage);
	SetBonusTable(manager, &g_sandyBonusGameDispatch);
	manager->m_modelPath = NULL;
	manager->m_markedPassenger = -1;
	return manager;
}

// Sandy: 300 s for 3 passengers, or 240 s for 5; one passenger at a time.
// Retail 0x00498640 (inside the inventory entry at 0x00498630).
void __fastcall BeginSandyBonusGame(BonusGameManager* p_manager, void*, LegoS32 p_variant)
{
	SandyBonusGame* sandy = (SandyBonusGame*) p_manager;
	BonusGameManagerBegin(sandy, NULL, p_variant);
	if (p_variant != 0) {
		sandy->m_timeLimit = 240.0f;
		sandy->m_needed = 5;
	}
	else {
		sandy->m_timeLimit = 300.0f;
		sandy->m_needed = 3;
	}
	sandy->m_capacity = 1;
	sandy->m_timeLeft = sandy->m_timeLimit;
	sandy->m_showTarget = 0;
	sandy->m_unk0x1a0 = 0;
	sandy->m_passenger = -1;
	sandy->m_blinkTimer = 0;
	sandy->m_taxiState = SandyBonusGame::e_taxiEmpty;
	sandy->m_ejectTimer = 0;
}

// FUNCTION: LEGORACERS2 0x00498610
static GameObject* __fastcall DestroySandyBonusGame(GameObject* p_object, void*, LegoU32 p_flags)
{
	DecompThiscallFunctionVoid(&DestructSandyBonusGame, p_object);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// The destructor proper: restores this game's table, then the base's.
// FUNCTION: LEGORACERS2 0x00498630
static void __fastcall DestructSandyBonusGame(GameObject* p_object, void*)
{
	p_object->m_vtable = (const GameObjectDispatchView*) &g_sandyBonusGameDispatch;
	DecompThiscallFunctionVoid(&DestructBonusGameManager, p_object);
}

// PS2 cSandyBonusGame::Restart.
// FUNCTION: LEGORACERS2 0x004986b0
void __fastcall SandyBonusGameRestart(BonusGameManager* p_manager, void*)
{
	SandyBonusGame* sandy = (SandyBonusGame*) p_manager;
	DecompThiscallFunctionVoid(&RestartBonusGame, sandy);
	if (sandy->m_variant != 0) {
		sandy->m_timeLimit = 240.0f;
		sandy->m_needed = 5;
	}
	else {
		sandy->m_timeLimit = 300.0f;
		sandy->m_needed = 3;
	}
	sandy->m_capacity = 1;
	sandy->m_timeLeft = sandy->m_timeLimit;
	sandy->m_showTarget = 0;
	sandy->m_unk0x1a0 = 0;
	sandy->m_passenger = -1;
	sandy->m_blinkTimer = 0;
	sandy->m_taxiState = SandyBonusGame::e_taxiEmpty;
	sandy->m_ejectTimer = 0;
}

// PS2 cSandyBonusGame::LoadTextures.
// STUB: LEGORACERS2 0x00498720
void __fastcall SandyBonusGameLoadTextures(BonusGameManager* p_manager, void*)
{
	DecompThiscallFunctionVoid(&BonusGameManagerLoadTextures, p_manager);
	p_manager->m_fullIconTexture =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Bonus Games\\PC\\people full.tga", 0, -1, 1, 1);
	p_manager->m_emptyIconTexture =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Bonus Games\\PC\\people grey.tga", 0, -1, 1, 1);
}

void __fastcall UpdateSandyTaxiEmpty(SandyBonusGame*, void*, LegoFloat);
void __fastcall SandyBonusGameStateDrivingWithPassenger(SandyBonusGame*, void*, LegoFloat);
void __fastcall UpdateSandyPickupScene(SandyBonusGame*, void*, LegoFloat);
void __fastcall UpdateSandyDropOffScene(SandyBonusGame*, void*, LegoFloat);

// Slot +0x7c (Sandy): the target marker blinks twice a second; the clock
// and its end as in the base game; then the taxi's state. The clock stops
// during the pickup and drop-off scenes.
// Retail 0x00498770 (inside the inventory entry at 0x00498720).
LegoU32 __fastcall UpdateSandyBonusGame(BonusGameManager* p_manager, void*, LegoFloat p_elapsed)
{
	SandyBonusGame* sandy = (SandyBonusGame*) p_manager;
	sandy->m_markedPassenger = -1;
	sandy->m_blinkTimer = p_elapsed + sandy->m_blinkTimer;
	if (sandy->m_blinkTimer > 0.5f) {
		sandy->m_showTarget = sandy->m_showTarget == 0;
		sandy->m_blinkTimer = sandy->m_blinkTimer - 0.5f;
	}
	sandy->m_timeLeft = sandy->m_timeLeft - p_elapsed;
	if (sandy->m_timeLeft < g_bonusWarningTimes[sandy->m_warningIndex]) {
		AudioSourceRecord* warn = sandy->m_warnSound;
		DecompThiscallVoid(&warn->m_vtable->m_setMaximumGain, warn, 2.0f);
		PlayBonusSound(sandy->m_warnSound);
		sandy->m_warningIndex++;
	}
	if (sandy->m_timeLeft < 0.0f) {
		sandy->m_timeLeft = 0;
		sandy->m_won = 0;
		EndBonusGame(sandy, NULL, 0x8b);
	}
	if (sandy->m_delivered == sandy->m_needed) {
		sandy->m_won = 1;
		EndBonusGame(sandy, NULL, 0x23);
	}
	switch (sandy->m_taxiState) {
	case SandyBonusGame::e_taxiEmpty:
		UpdateSandyTaxiEmpty(sandy, NULL, p_elapsed);
		return 1;
	case SandyBonusGame::e_taxiCarrying:
		SandyBonusGameStateDrivingWithPassenger(sandy, NULL, p_elapsed);
		return 1;
	case SandyBonusGame::e_taxiPickupScene:
		UpdateSandyPickupScene(sandy, NULL, p_elapsed);
		sandy->m_timeLeft = p_elapsed + sandy->m_timeLeft;
		return 1;
	case SandyBonusGame::e_taxiDropOffScene:
		UpdateSandyDropOffScene(sandy, NULL, p_elapsed);
		sandy->m_timeLeft = p_elapsed + sandy->m_timeLeft;
		break;
	}
	return 1;
}

// The empty taxi: after an ejection the passenger stands up again 3 s later.
// Otherwise the nearest waiting passenger within reach is marked (drawn by
// DrawSandyBonusGame), and button 0x2000 picks it up.
// PS2 SandyBonusGame::StateDrivingSolo.
// STUB: LEGORACERS2 0x004988d0
void __fastcall UpdateSandyTaxiEmpty(SandyBonusGame* p_sandy, void*, LegoFloat p_elapsed)
{
	if (p_sandy->m_ejectTimer > 0.0f) {
		p_sandy->m_ejectTimer = p_sandy->m_ejectTimer - p_elapsed;
		if (p_sandy->m_ejectTimer < 0.0f) {
			p_sandy->StandSandyPassengerUp();
			p_sandy->m_passengerStates[p_sandy->m_passenger] = 1;
		}
		return;
	}
	LegoFloat nearest = 3.40282347e+38f;
	LegoS32 i;
	GameObject** passengers = p_sandy->m_pickups;
	for (i = 0; i < p_sandy->m_pickupCount; i++, passengers++) {
		LegoS32 state = p_sandy->m_passengerStates[i];
		if (state == SandyBonusGame::e_passengerWaiting || state == 1) {
			Vector3 racer = *GetRacerPosition(p_sandy->m_racer);
			LegoFloat distance = BonusDistanceSquared(&racer, GetObjectPosition(*passengers));
			if (distance < nearest && distance < 250.0f) {
				nearest = distance;
				p_sandy->m_markedPassenger = i;
			}
		}
	}
	if (p_sandy->m_markedPassenger != -1 &&
		(LR2_LE_WORD(*((LegoRacer*) p_sandy->m_racer)->GetCharacterControllerInput(1)) & 0x2000) != 0) {
		p_sandy->m_passenger = p_sandy->m_markedPassenger;
		LegoChar name[16];
		p_sandy->m_taxiState = SandyBonusGame::e_taxiPickupScene;
		sprintf(name, "pickup%i", p_sandy->m_passenger);
		p_sandy->m_pickupScene = FindFoyerSceneResource(name);
		p_sandy->m_sceneTimer = 0;
		p_sandy->m_sceneStep = 0;
		p_sandy->m_carried = 1;
		// As in retail: the state is written for the loop's end index (the
		// passenger count), not for the passenger picked up.
		p_sandy->m_passengerStates[i] = SandyBonusGame::e_passengerRiding;
	}
}

// The taxi with a passenger: reaching the passenger's target starts the
// drop-off scene. PS2 SandyBonusGame::StateDrivingWithPassenger.
// PS2 cSandyBonusGame::StateDrivingWithPassenger.
// STUB: LEGORACERS2 0x00498a70
void __fastcall SandyBonusGameStateDrivingWithPassenger(SandyBonusGame* p_sandy, void*, LegoFloat)
{
	p_sandy->SeatPassenger();
	Vector3 target = *GetObjectPosition(p_sandy->m_targets[p_sandy->m_passenger]);
	if (BonusDistanceSquared(&target, GetRacerPosition(p_sandy->m_racer)) < 250.0f) {
		p_sandy->m_taxiState = SandyBonusGame::e_taxiDropOffScene;
		p_sandy->m_passengerStates[p_sandy->m_passenger] = SandyBonusGame::e_passengerDelivered;
		StopRacerControl(p_sandy->m_racer);
		LegoChar name[16];
		sprintf(name, "dropoff%i", p_sandy->m_passenger);
		p_sandy->m_dropOffScene = FindFoyerSceneResource(name);
		p_sandy->m_sceneTimer = 0;
		p_sandy->m_sceneStep = 0;
	}
}

// The pickup scene: the "pickup%i" event list runs with the passenger's
// line; afterwards the taxi drives on carrying the passenger.
// STUB: LEGORACERS2 0x00498b60
void __fastcall UpdateSandyPickupScene(SandyBonusGame* p_sandy, void*, LegoFloat p_elapsed)
{
	switch (p_sandy->m_sceneStep) {
	case 0:
		p_sandy->m_sceneTimer = p_elapsed + p_sandy->m_sceneTimer;
		if (p_sandy->m_sceneTimer > 0.0f) {
			if (p_sandy->m_pickupScene != NULL) {
				DecompThiscallFunctionVoid(&LoadFoyerScene, p_sandy->m_pickupScene, p_sandy->m_racer, 1);
				FadeBonusScreen(1, 0.0f);
				DecompThiscallFunctionVoid(&SetNpcTextManagerText, g_gameController.m_npcTextManager, g_sandyPassengerSpeakers[p_sandy->m_passenger], p_sandy->m_passenger + 0x121, 7.5f, 0);
				p_sandy->PlayPassengerRide();
				FreezeRacer(p_sandy->m_racer, 1);
				p_sandy->m_sceneStep = 1;
				return;
			}
			p_sandy->m_unk0x1a0 = 0;
			FreezeRacer(p_sandy->m_racer, 0);
			p_sandy->PlayPassengerRide();
		}
		break;
	case 1: {
		LegoU32 running = DecompThiscallFunction(&IsFoyerSceneRunning, p_sandy->m_pickupScene);
		if (running == 0) {
			FreezeRacer(p_sandy->m_racer, running);
			p_sandy->m_taxiState = SandyBonusGame::e_taxiCarrying;
			FadeBonusScreen(2, 0.0f);
			return;
		}
		p_sandy->SeatPassenger();
		break;
	}
	}
}

// The drop-off scene: the "dropoff%i" event list runs with the passenger
// standing at the target; afterwards the delivery counts.
// STUB: LEGORACERS2 0x00498c80
void __fastcall UpdateSandyDropOffScene(SandyBonusGame* p_sandy, void*, LegoFloat p_elapsed)
{
	switch (p_sandy->m_sceneStep) {
	case 0:
		p_sandy->m_sceneTimer = p_elapsed + p_sandy->m_sceneTimer;
		if (p_sandy->m_sceneTimer > 0.0f) {
			if (p_sandy->m_dropOffScene != NULL) {
				DecompThiscallFunctionVoid(&LoadFoyerScene, p_sandy->m_dropOffScene, p_sandy->m_racer, 1);
				FadeBonusScreen(1, 0.0f);
				DecompThiscallFunctionVoid(&SetNpcTextManagerText, g_gameController.m_npcTextManager, g_sandyPassengerSpeakers[p_sandy->m_passenger], 0x128, 4.0f, 0);
				p_sandy->StandSandyPassengerUp();
				p_sandy->PlacePassengerAtTarget();
				FreezeRacer(p_sandy->m_racer, 1);
				p_sandy->m_sceneStep = 1;
				return;
			}
			FreezeRacer(p_sandy->m_racer, 0);
			p_sandy->m_taxiState = SandyBonusGame::e_taxiEmpty;
			p_sandy->FinishDelivery();
			return;
		}
		p_sandy->SeatPassenger();
		break;
	case 1: {
		LegoU32 running = DecompThiscallFunction(&IsFoyerSceneRunning, p_sandy->m_dropOffScene);
		if (running == 0) {
			FreezeRacer(p_sandy->m_racer, running);
			p_sandy->m_taxiState = SandyBonusGame::e_taxiEmpty;
			p_sandy->FinishDelivery();
			FadeBonusScreen(2, 0.0f);
			return;
		}
		p_sandy->PlacePassengerAtTarget();
		break;
	}
	}
}

// Slot +0x8c (Sandy): the passengers "pickup%i" with their drop-off points
// "target%i", all waiting.
// Retail 0x00498db0 (inside the inventory entry at 0x00498c80).
void __fastcall FindSandyPassengers(BonusGameManager* p_manager, void*)
{
	SandyBonusGame* sandy = (SandyBonusGame*) p_manager;
	for (sandy->m_pickupCount = 0;; sandy->m_pickupCount++) {
		LegoChar name[16];
		sprintf(name, "pickup%i", sandy->m_pickupCount);
		GameObject* passenger = FindGameObjectByName(CharBuffer24(name).m_data, 0, NULL);
		if (passenger == NULL) {
			break;
		}
		sandy->m_pickups[sandy->m_pickupCount] = passenger;
		sprintf(name, "target%i", sandy->m_pickupCount);
		sandy->m_targets[sandy->m_pickupCount] = FindGameObjectByName(CharBuffer24(name).m_data, 0, NULL);
		sandy->m_passengerStates[sandy->m_pickupCount] = SandyBonusGame::e_passengerWaiting;
	}
}

// Slot +0x84 (Sandy): markers for the waiting passengers, the arrow, and
// the current passenger's target (blinking) while carrying.
// Retail 0x00498e70 (inside the inventory entry at 0x00498c80).
void __fastcall UpdateSandyMap(BonusGameManager* p_manager, void*)
{
	SandyBonusGame* sandy = (SandyBonusGame*) p_manager;
	LegoFloat mapPosition[2];
	GameObject** passengers = sandy->m_pickups;
	for (LegoS32 i = 0; i < sandy->m_pickupCount; i++, passengers++) {
		GlobalOverlaySprite* marker = sandy->m_pickupMarkers[i];
		LegoS32 state = sandy->m_passengerStates[i];
		if (state == SandyBonusGame::e_passengerWaiting || state == 1) {
			GetBonusMapPosition(sandy, NULL, mapPosition, GetObjectPosition(*passengers));
			marker->SetPosition(mapPosition);
			marker->SetVisible(1);
		}
		else {
			marker->SetVisible(0);
		}
	}
	GetBonusMapPosition(sandy, NULL, mapPosition, GetRacerPosition(sandy->m_racer));
	PointBonusArrow(sandy->m_playerArrow, sandy->m_racer);
	sandy->m_playerArrow->SetPosition(mapPosition);
	sandy->m_playerArrow->SetVisible(1);
	if (sandy->m_passenger != -1 && sandy->m_taxiState == SandyBonusGame::e_taxiCarrying) {
		GetBonusMapPosition(sandy, NULL, mapPosition, GetObjectPosition(sandy->m_targets[sandy->m_passenger]));
		sandy->m_targetMarker->SetPosition(mapPosition);
		sandy->m_targetMarker->SetVisible(sandy->m_showTarget);
	}
	else {
		sandy->m_targetMarker->SetVisible(0);
	}
	sandy->m_map->SetVisible(1);
}

// Puts the passenger in the taxi's passenger seat (the player's seat offset
// in the session player record, moved by (1.2, 0.2, -0.1)) facing forward,
// out of collisions. PS2 SandyBonusGame::PutThePassengerInTheTaxi.
// STUB: LEGORACERS2 0x00498fe0
void SandyBonusGame::SeatPassenger()
{
	GameAnimatedObject* passenger = (GameAnimatedObject*) m_pickups[m_passenger];
	GameObject* car = m_racer->m_car;
	const Quaternion* orientation = GetObjectOrientation(car);
	Vector3 seat = *(const Vector3*) ((LegoU8*) g_gameControllerSession + 0x360 +
									  m_racer->m_controllerIndex * 0x344);
	seat.m_x = seat.m_x + 1.2f;
	seat.m_y = seat.m_y + 0.2f;
	seat.m_z = seat.m_z - 0.1f;
	Matrix3 matrix;
	matrix.FUN_004a4d30((const LegoFloat*) orientation);
	seat.FUN_004a4e00(&matrix);
	const Vector3* carPosition = GetObjectPosition(car);
	seat.m_x = seat.m_x + carPosition->m_x;
	seat.m_y = seat.m_y + carPosition->m_y;
	seat.m_z = seat.m_z + carPosition->m_z;
	SetObjectPosition(passenger, &seat);
	SetObjectOrientation(passenger, orientation);
	passenger->UpdateFacing((const LegoFloat*) orientation);
	*(LegoU32*) ((LegoU8*) passenger + 0x2e8) = 0;
	DetachCollisionProxy(GetObjectLifecycle(passenger)->m_base.m_collisionProxy);
}

// The passenger's riding animation in its three slots.
// FUNCTION: LEGORACERS2 0x00499100
void SandyBonusGame::PlayPassengerRide()
{
	FoyerAnimationControllerView* animation =
		((GameAnimatedObject*) m_pickups[m_passenger])->m_animation;
	DecompThiscallFunctionVoid(&StartFoyerAnimation, animation, "DRIVE_CENTRE", 0);
	DecompThiscallFunctionVoid(&StartFoyerAnimation, animation, "DRIVE_CENTRE", 1);
	DecompThiscallFunctionVoid(&StartFoyerAnimation, animation, "DRIVE_CENTRE", 2);
}

// The passenger is a walking character again: back in collisions, idle.
// PS2 SandyBonusGame::MakeThePassengerStandUpAgain.
// STUB: LEGORACERS2 0x00499140
void SandyBonusGame::StandSandyPassengerUp()
{
	GameAnimatedObject* passenger = (GameAnimatedObject*) m_pickups[m_passenger];
	PhysicalLifecycleState* state = GetObjectLifecycle(passenger);
	*(LegoU32*) ((LegoU8*) passenger + 0x2e8) = 1;
	LegoU32 active = 1;
	if (DecompThiscall(&state->GetTransformDispatch()->m_isActive, state, (LegoU32) 0) == FALSE) {
		active = 0;
	}
	state->m_base.m_stateFlags = ((state->m_base.m_stateFlags ^ active) & 1) ^ state->m_base.m_stateFlags;
	AttachCollisionProxy(passenger->m_transform.m_collisionProxy);
	FoyerAnimationControllerView* animation = passenger->m_animation;
	DecompThiscallFunctionVoid(&StartFoyerAnimation, animation, "IDLE_LOOP", 0);
	DecompThiscallFunctionVoid(&StartFoyerAnimation, animation, "IDLE_LOOP", 1);
	DecompThiscallFunctionVoid(&StartFoyerAnimation, animation, "IDLE_LOOP", 2);
}

// The passenger stands at its target: (0.5, -0.2, 1.5) in the target's
// frame, facing as the target.
// STUB: LEGORACERS2 0x004991c0
void SandyBonusGame::PlacePassengerAtTarget()
{
	GameObject* target = m_targets[m_passenger];
	Vector3 position;
	position.m_x = 0.5f;
	position.m_y = -0.2f;
	position.m_z = 1.5f;
	Matrix3 matrix;
	matrix.FUN_004a4d30((const LegoFloat*) GetObjectOrientation(target));
	position.FUN_004a4e00(&matrix);
	const Vector3* targetPosition = GetObjectPosition(target);
	position.m_x = position.m_x + targetPosition->m_x;
	position.m_y = position.m_y + targetPosition->m_y;
	position.m_z = position.m_z + targetPosition->m_z;
	GameAnimatedObject* passenger = (GameAnimatedObject*) m_pickups[m_passenger];
	SetObjectPosition(passenger, &position);
	SetObjectOrientation(passenger, GetObjectOrientation(target));
	passenger->UpdateFacing((const LegoFloat*) GetObjectOrientation(target));
}

// The delivered passenger is moved to the origin (out of the way); the
// delivery counts.
// FUNCTION: LEGORACERS2 0x00499280
void SandyBonusGame::FinishDelivery()
{
	Vector3 origin;
	origin.m_x = 0;
	origin.m_y = 0;
	origin.m_z = 0;
	SetObjectPosition(m_pickups[m_passenger], &origin);
	m_passenger = -1;
	m_carried = 0;
	m_delivered++;
}

// The passenger is thrown out of the taxi: back in collisions, placed two
// units along the car's up axis and launched upwards, in the air animation.
// STUB: LEGORACERS2 0x004992e0
void SandyBonusGame::EjectSandyPassenger()
{
	GameAnimatedObject* passenger = (GameAnimatedObject*) m_pickups[m_passenger];
	FoyerAnimationControllerView* animation = passenger->m_animation;
	AttachCollisionProxy(passenger->m_transform.m_collisionProxy);
	if ((passenger->m_flags & 2) != 0) {
		passenger->m_flags &= ~2;
	}
	PhysicalLifecycleState* state = GetObjectLifecycle(passenger);
	*(LegoU32*) ((LegoU8*) passenger + 0x2e8) = 1;
	state->m_base.m_stateFlags &= ~1;
	const Matrix3* rotation = GetObjectRotation(m_racer->m_car);
	Vector3 up;
	up.m_x = rotation->m_values[0][1];
	up.m_y = rotation->m_values[1][1];
	up.m_z = rotation->m_values[2][1];
	passenger->m_behaviorFlags |= 0x40000;
	Vector3 launch;
	launch.m_x = 0;
	launch.m_y = 2000.0f;
	launch.m_z = 0;
	up.m_x = up.m_x + up.m_x;
	up.m_y = up.m_y + up.m_y;
	up.m_z = up.m_z + up.m_z;
	passenger->SetLaunchVelocity(&launch);
	Vector3 position = *GetObjectPosition(passenger);
	position.m_x = position.m_x + up.m_x;
	position.m_y = position.m_y + up.m_y;
	position.m_z = position.m_z + up.m_z;
	SetObjectPosition(passenger, &position);
	DecompThiscallFunctionVoid(&StartFoyerAnimation, animation, "INAIR_LOOP", 0);
	DecompThiscallFunctionVoid(&StartFoyerAnimation, animation, "INAIR_LOOP", 1);
}

// Slot +0x6c (Sandy): a racer hit the taxi; a riding passenger is thrown
// out and stands up again 3 s later.
// PS2 cSandyBonusGame::DropAllPickups.
// FUNCTION: LEGORACERS2 0x00499410
void __fastcall SandyBonusGameDropAllPickups(BonusGameManager* p_manager, void*)
{
	SandyBonusGame* sandy = (SandyBonusGame*) p_manager;
	if (sandy->m_taxiState == SandyBonusGame::e_taxiCarrying) {
		PlayBonusSound(sandy->m_guardSound);
		sandy->EjectSandyPassenger();
		sandy->m_ejectTimer = 3.0f;
		sandy->m_taxiState = SandyBonusGame::e_taxiEmpty;
		sandy->m_carried = 0;
	}
}

// The sandy bonus game's draw slot (+0x30): while a passenger is marked, the
// controller scene's marker is placed 3 units above it and queued in the
// ordered draw list.
// Retail 0x00499450 (inside the inventory entry at 0x00499410).
void __fastcall DrawSandyBonusGame(GameObject* p_object, void*)
{
	SandyBonusGame* sandy = (SandyBonusGame*) p_object;
	LegoS32 marked = sandy->m_markedPassenger;
	if (marked == -1) {
		return;
	}
	GameObject* object = sandy->m_pickups[marked];
	PhysicalLifecycleState* state = (PhysicalLifecycleState*) object->m_lifecycle0x54;
	Vector3 position = *state->GetTransformDispatch()->m_position(state, NULL);
	position.m_y = 3.0f + position.m_y;
	LegoU8* marker = (LegoU8*) ((ControllerSceneObject*) GetControllerSceneObject())->m_secondaryObject;
	*(Vector3*) (marker + 0x10) = position;
	LegoS32 sortKey = GetModelPointSortKey(g_displayRenderer, NULL, &position);
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, void*, LegoS32);
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[1];
	DecompThiscallVoid((const Insert*) queue->m_vtable, queue, 2, 0, (void*) marker, sortKey);
}

// The six class tables. Every class shares the GameObject slots except the
// draw slot of Sandy and the deleting destructor: retail has one per class,
// restoring its own table and then the base class's before ~GameObject.
// The base class leaves slot +0x68 pure.
#define BONUS_GAME_OBJECT_SLOTS(p_destroy, p_draw)                                                                     \
	p_destroy, &GameObjectBaseApplyChildTransform, &GameObjectBaseNoOp, &GameObjectBaseNoOp,                           \
		&InitializeBonusGameManager, &GameObjectBaseTrue, &UpdateBonusGameManager, &RemoveBonusGameManager,            \
		&GameObjectBaseZero, &GameObjectBaseZero, &GameObjectBaseNoOp, &GameObjectBaseNoOp, p_draw,                    \
		&GameObjectBaseNoOpOneArgument, &GameObjectBaseZero, &GameObjectBaseNoOpTwoArguments, &GameObjectBaseZero,     \
		&GameObjectBaseZeroTwoArguments, &GameObjectBaseUpdateRegion, &GameObjectBaseNoOpOneArgument,                  \
		&FoyerManagerGetObjectSize

// Retail table 0x00534574.
// GLOBAL: LEGORACERS2 0x00534574
extern const BonusGameDispatch g_bonusGameDispatch = {
	BONUS_GAME_OBJECT_SLOTS(&DestroyBonusGameManager, &GameObjectBaseNoOp),
	&BonusGameManagerBegin,
	&RestartBonusGame,
	&QuitBonusGame,
	&BonusGameManagerLoadTextures,
	&ReleaseBonusGameTextures,
	(BonusGameDispatch::Collect) _purecall,
	&DropCarriedBonusPickups,
	&GameObjectBaseNoOpOneArgument,
	&GetBonusGameGravity,
	&DeliverBonusPickup,
	&UpdateBonusGamePlaying,
	&SetUpBonusCarriedIcons,
	&UpdateBonusMap,
	&UpdateBonusCarriedIcons,
	&FindBonusPickups,
};

// Retail table 0x00534780.
// GLOBAL: LEGORACERS2 0x00534780
extern const BonusGameDispatch g_sandyBonusGameDispatch = {
	BONUS_GAME_OBJECT_SLOTS(&DestroySandyBonusGame, &DrawSandyBonusGame),
	&BeginSandyBonusGame,
	&SandyBonusGameRestart,
	&QuitBonusGame,
	&SandyBonusGameLoadTextures,
	&ReleaseBonusGameTextures,
	(BonusGameDispatch::Collect) &GameObjectBaseNoOpOneArgument,
	&SandyBonusGameDropAllPickups,
	&GameObjectBaseNoOpOneArgument,
	&GetBonusGameGravity,
	&DeliverBonusPickup,
	&UpdateSandyBonusGame,
	&SetUpBonusCarriedIcons,
	&UpdateSandyMap,
	&UpdateBonusCarriedIcons,
	&FindSandyPassengers,
};

// Retail table 0x00534334.
// GLOBAL: LEGORACERS2 0x00534334
extern const BonusGameDispatch g_dinoBonusGameDispatch = {
	BONUS_GAME_OBJECT_SLOTS(&DestroyDinoBonusGame, &GameObjectBaseNoOp),
	&BeginDinoBonusGame,
	&RestartDinoBonusGame,
	&QuitBonusGame,
	&LoadDinoBonusTextures,
	&ReleaseBonusGameTextures,
	&CollectBonusPickup,
	&DropCarriedBonusPickups,
	&GameObjectBaseNoOpOneArgument,
	&GetBonusGameGravity,
	&DeliverBonusPickup,
	&UpdateBonusGamePlaying,
	&SetUpBonusCarriedIcons,
	&UpdateBonusMap,
	&UpdateBonusCarriedIcons,
	&FindBonusPickups,
};

// Retail table 0x005343dc.
// GLOBAL: LEGORACERS2 0x005343dc
extern const BonusGameDispatch g_arcticBonusGameDispatch = {
	BONUS_GAME_OBJECT_SLOTS(&DestroyArcticBonusGame, &GameObjectBaseNoOp),
	&BeginArcticBonusGame,
	&ArcticBonusGameRestart,
	&QuitBonusGame,
	&ArcticBonusGameLoadTextures,
	&ReleaseBonusGameTextures,
	&ArcticBonusGameProcessPickup,
	&DropCarriedBonusPickups,
	&GameObjectBaseNoOpOneArgument,
	&GetArcticBonusGravity,
	&DeliverBonusPickup,
	&UpdateArcticBonusGame,
	&SetUpBonusCarriedIcons,
	&UpdateBonusMap,
	&UpdateBonusCarriedIcons,
	&FindBonusPickups,
};

// Retail table 0x005346ac.
// GLOBAL: LEGORACERS2 0x005346ac
extern const BonusGameDispatch g_marsBonusGameDispatch = {
	BONUS_GAME_OBJECT_SLOTS(&DestroyMarsBonusGame, &GameObjectBaseNoOp),
	&BeginMarsBonusGame,
	&RestartMarsBonusGame,
	&QuitBonusGame,
	&LoadCrystalBonusTextures,
	&ReleaseBonusGameTextures,
	&CollectBonusPickup,
	&DropCarriedBonusPickups,
	&GameObjectBaseNoOpOneArgument,
	&GetBonusGameGravity,
	&DeliverBonusPickup,
	&UpdateBonusGamePlaying,
	&SetUpBonusCarriedIcons,
	&UpdateBonusMap,
	&UpdateBonusCarriedIcons,
	&FindBonusPickups,
};

// Retail table 0x00534610.
// GLOBAL: LEGORACERS2 0x00534610
extern const BonusGameDispatch g_xalaxBonusGameDispatch = {
	BONUS_GAME_OBJECT_SLOTS(&DestroyXalaxBonusGame, &GameObjectBaseNoOp),
	&BeginXalaxBonusGame,
	&RestartXalaxBonusGame,
	&QuitBonusGame,
	&LoadCrystalBonusTextures,
	&ReleaseBonusGameTextures,
	&CollectBonusPickup,
	&DropCarriedBonusPickups,
	&GameObjectBaseNoOpOneArgument,
	&GetBonusGameGravity,
	&DeliverBonusPickup,
	&UpdateBonusGamePlaying,
	&SetUpBonusCarriedIcons,
	&UpdateBonusMap,
	&UpdateBonusCarriedIcons,
	&FindBonusPickups,
};

// Seconds of the fade in at the start and restart, and of the blinking
// end message. Defined after their users so the compiler reads them from
// memory, as retail does.
// GLOBAL: LEGORACERS2 0x00534558
extern const LegoFloat g_bonusFadeInTime = 1.0f;
// GLOBAL: LEGORACERS2 0x0053455c
extern const LegoFloat g_bonusEndPauseTime = 5.0f;
