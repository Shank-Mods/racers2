#include "game/race/legonormalracer.h"

#include "game/character/charactervisual.h"
#include "game/character/charactervisualbehavior.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameeventnames.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/race/legocar.h"
#include "game/race/legoracer.h"
#include "game/race/racesupport.h"
#include "game/session/gamecontrollersession.h"
#include "game/weapons/weaponsmanager.h"
#include "game/world/killspheresupervisor.h"
#include "math/matrix3.h"
#include "memory/memoryheap.h"
#include "physics/dynamics/physicallifecycle.h"
#include "physics/timing/simulationtiming.h"
#include "scene/lighting/gamelight.h"
#include "scene/terrain/terrain.h"

#include <new.h>
#include <string.h>

struct NormalRacerCarDispatch {
	GameObjectDispatchView m_base;
	undefined4 m_unk0x50;
	void(__fastcall* m_unk0x54)(GameObject*, void*, LegoFloat); // 0x54
};

// The transform slots of a mobile's physical state (+0x58 of the car and of
// the minifigure's body).
struct NormalRacerTransformDispatch {
	undefined m_unk0x00[0x14];
	const Vector3*(__fastcall* m_position)(PhysicalLifecycleState*, void*);                // 0x14
	const Matrix3*(__fastcall* m_rotation)(PhysicalLifecycleState*, void*);                // 0x18
	const Quaternion*(__fastcall* m_orientation)(PhysicalLifecycleState*, void*);          // 0x1c
	void(__fastcall* m_setPosition)(PhysicalLifecycleState*, void*, const Vector3*);       // 0x20
	void(__fastcall* m_setOrientation)(PhysicalLifecycleState*, void*, const Quaternion*); // 0x24
};

struct NormalRacerLightDispatch {
	GameObjectDispatchView m_base;
	void(__fastcall* m_setDirection)(GameObject*, void*, const Vector3*); // 0x50
};

struct NormalRacerEffectDispatch {
	undefined m_unk0x00[0x40];
	void(__fastcall* m_start)(GameObject*, void*, LegoFloat, LegoFloat, LegoFloat); // 0x40
};

struct NormalRacerAIDispatch {
	undefined m_unk0x00[0x60];
	void(__fastcall* m_returnToTrack)(GameObject*, void*); // 0x60
};

// Retail 0x00447990 (enter the car) and 0x004496d0 (PS2
// LegoRacer::ChangeCurrentMobile), in scene/scripts/foyerscenecontrolleractions.cpp.
void __fastcall SetFoyerControllerRunMenu(GameObject*);
void __fastcall ApplyFoyerControllerSceneAction(GameObject*, void*, GameObject* p_old, GameObject* p_new);
void __fastcall LegoNormalRacerStartWheelie(void* p_this, void*, LegoU32 p_value); // stores the lean time
void __fastcall SetFoyerControllerActive(GameObject*, void*, LegoU32 p_active);
void* __fastcall SelectPauseTargetData(GameObject* p_object, void*, LegoU32 p_mode);

void __fastcall InitializeLegoNormalRacer(GameObject*, void*);
LegoU32 __fastcall UpdateLegoNormalRacer(GameObject*, void*, LegoFloat);
void __fastcall RemoveLegoNormalRacer(GameObject*, void*);
LegoU32 __fastcall GetLegoNormalRacerSize(GameObject*, void*);
void __fastcall SetLegoNormalRacerPosition(GameObject*, void*, const Vector3*, LegoU32);
void __fastcall SetLegoNormalRacerOrientation(GameObject*, void*, const Quaternion*, LegoU32);
void __fastcall RepairLegoNormalRacer(GameObject*, void*);
void __fastcall FUN_00447c10(GameObject*, void*, LegoU32);
void __fastcall AddLegoNormalRacerBoost(GameObject*, void*, LegoFloat);
void __fastcall EnterLegoNormalRacerCar(GameObject*, void*);
void __fastcall SetLegoNormalRacerCarControlFlags(GameObject*, void*, LegoU32);
void __fastcall FUN_00447b70(GameObject*, void*);
void __fastcall SetRacerIgnoreControllerInputs(GameObject*, void*, LegoU32);
void __fastcall HitLegoNormalRacer(GameObject*, void*, LegoS32, LegoFloat, const LegoNormalRacerHit*);
void __fastcall UpdateNormalRacerLean(LegoNormalRacer*, void*, LegoFloat);

// Retail table 0x0053180c. Slots +0x3c, +0x54 and +0x58 are the LegoRacer
// base table's (0x005318b0); +0x44 is the 0x004038f0 leaf (return 0, two
// arguments).
// GLOBAL: LEGORACERS2 0x0053180c
extern const LegoNormalRacerDispatch g_legoNormalRacerDispatch = {
	{&GameObjectBaseDestroy,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeLegoNormalRacer,
	 &GameObjectBaseTrue,
	 (GameObjectDispatchView::ValueArgument) &UpdateLegoNormalRacer,
	 &RemoveLegoNormalRacer,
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
	&GetLegoNormalRacerSize,
	&GetLegoRacerPosition,
	&GetLegoRacerOrientation,
	&SetLegoNormalRacerPosition,
	&SetLegoNormalRacerOrientation,
	&RepairLegoNormalRacer,
	&FUN_00447c10,
	&AddLegoNormalRacerBoost,
	&EnterLegoNormalRacerCar,
	&SetLegoNormalRacerCarControlFlags,
	&FUN_00447b70,
	&SetRacerIgnoreControllerInputs,
	&HitLegoNormalRacer,
};

// Retail 0x0056eb68, built by the static initialiser at 0x004471c0.
static CharBuffer24 g_normalRacerBodypartName("noname");

// Retail 0x0056eb50, set to 1 / 0.5 by the static initialiser at 0x004472a0:
// the lean grows or fades at two units a second.
static LegoFloat g_normalRacerLeanRate = 1.0f / 0.5f;

static inline const LegoNormalRacerDispatch* NormalRacerDispatch(LegoNormalRacer* p_racer)
{
	return (const LegoNormalRacerDispatch*) p_racer->m_vtable;
}

static inline PhysicalLifecycleState* MobileTransform(GameObject* p_mobile)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_mobile + 0x58);
}

static inline const NormalRacerTransformDispatch* MobileTransformDispatch(PhysicalLifecycleState* p_transform)
{
	return (const NormalRacerTransformDispatch*) p_transform->m_base.m_vtable;
}

static inline const Vector3* GetMobilePosition(GameObject* p_mobile)
{
	PhysicalLifecycleState* transform = MobileTransform(p_mobile);
	return DecompThiscall(&MobileTransformDispatch(transform)->m_position, transform);
}

// Retail's in-line form of the dispatch reads: the transform part as
// `this` first, its table read through the object again.
inline static const NormalRacerTransformDispatch* MobileDispatch(GameObject* p_mobile)
{
	return MobileTransformDispatch(MobileTransform(p_mobile));
}

static const Quaternion* GetMobileOrientation(GameObject* p_mobile)
{
	PhysicalLifecycleState* transform = MobileTransform(p_mobile);
	return DecompThiscall(&MobileTransformDispatch(transform)->m_orientation, transform);
}

static inline LegoCar* NormalRacerCarOf(LegoNormalRacer* p_racer)
{
	return (LegoCar*) p_racer->m_car;
}

// The car's velocity plus p_impulse becomes its new velocity (momentum is
// rebuilt from the mass).
static void SetNormalRacerCarVelocity(LegoCar* p_car, const Vector3* p_velocity)
{
	PhysicalLifecycleState* physics = &p_car->m_physical;
	physics->m_linearMomentum = *p_velocity;
	LegoFloat mass = physics->m_mass;
	physics->m_linearMomentum.m_x *= mass;
	physics->m_linearMomentum.m_y *= mass;
	physics->m_linearMomentum.m_z *= mass;
	physics->UpdateAndClampVelocities();
}

// FUNCTION: LEGORACERS2 0x004472c0
LegoNormalRacer* LegoNormalRacer::ConstructLegoNormalRacer(GameObjectTemplate* p_template)
{
#if defined(_MSC_VER)
	this->LegoRacer::LegoRacer((LegoRacerTemplate*) p_template);
#else
	// An explicit constructor call is Microsoft C++; elsewhere the same
	// construction in place.
	new (((LegoRacer*) this)) LegoRacer((LegoRacerTemplate*) p_template);
#endif
	m_vtable = &g_legoNormalRacerDispatch.m_base;
	m_leanTime = 0.0f;
	m_lean = 0.0f;
	m_light = NULL;
	return this;
}

// Retail 0x004472f0 (slot +0x50).
LegoU32 __fastcall GetLegoNormalRacerSize(GameObject*, void*)
{
	return sizeof(LegoNormalRacer);
}

// Builds the minifigure and the car ("<name> Car") on the first set-up, sets
// both up, picks the AI class ("cCarAIObject" for types 1, 5 and 6,
// "cBonusAIObject" for type 3), runs the LegoRacer set-up and gets in the car.
// Retail 0x00447300 (slot +0x10; inside the inventory entry at 0x004472c0).
void __fastcall InitializeLegoNormalRacer(GameObject* p_object, void*)
{
	LegoNormalRacer* racer = (LegoNormalRacer*) p_object;
	if ((racer->m_flags & 0x800000) == 0) {
		CharacterVisualTemplate miniFigTemplate;
		miniFigTemplate.Initialize((LegoU32) racer, 1, 0, 0, 0, &g_normalRacerBodypartName);
		void* storage = AllocateHeapMemory(sizeof(CharacterVisual));
		racer->m_miniFig = storage != NULL ? new (storage) CharacterVisual(&miniFigTemplate) : NULL;

		LegoChar carName[24];
		strcpy(carName, racer->m_first.m_data);
		strcat(carName, " Car");
		Vector3 carPosition;
		carPosition.m_x = 0.0f;
		carPosition.m_y = 0.0f;
		carPosition.m_z = 7.0f;
		racer->m_car = LegoCar::CreateALegoCar(racer, carName, &carPosition);
		racer->m_mobile = racer->m_car;
	}

	GameObject* miniFig = &racer->m_miniFig->m_object;
	DecompThiscallVoid(&miniFig->m_vtable->m_initialize, miniFig);
	miniFig->m_flags |= 0x400000;
	GameObject* car = racer->m_car;
	DecompThiscallVoid(&car->m_vtable->m_initialize, car);
	car->m_flags |= 0x400000;
	car->m_flags = (car->m_flags & 0xffe07fff) | 0x6000;
	((LegoCar*) car)->m_skidGain = 0.0f;
	racer->m_mobile = car;

	LegoS32 type = racer->m_type;
	racer->m_leanTime = 0.0f;
	racer->m_lean = 0.0f;
	if (type == 1 || type == 5 || type == 6) {
		racer->m_aiClassName = CharBuffer24("cCarAIObject");
	}
	else if (type == 3) {
		racer->m_aiClassName = CharBuffer24("cBonusAIObject");
	}
	InitializeLegoRacer(racer, NULL);
	DecompThiscallVoid(&NormalRacerDispatch(racer)->m_enterCar, racer);
}

// Removes the head light, the car and the minifigure after the LegoRacer
// clean-up and destroys them.
// FUNCTION: LEGORACERS2 0x004474d0
void __fastcall RemoveLegoNormalRacer(GameObject* p_object, void*)
{
	LegoNormalRacer* racer = (LegoNormalRacer*) p_object;
	racer->LegoRacer::Remove();
	if (racer->m_light != NULL) {
		racer->m_light->m_properties.SetEnabled(0);
		if (racer->m_light != NULL) {
			DecompThiscall(&racer->m_light->m_vtable->m_destroy, racer->m_light, 1);
		}
		racer->m_light = NULL;
	}
	DecompThiscallVoid(&racer->m_car->m_vtable->m_remove, racer->m_car);
	GameObject* miniFig = &racer->m_miniFig->m_object;
	DecompThiscallVoid(&miniFig->m_vtable->m_remove, miniFig);
	if (racer->m_car != NULL) {
		DecompThiscall(&racer->m_car->m_vtable->m_destroy, racer->m_car, 1);
	}
	if (racer->m_miniFig != NULL) {
		miniFig = &racer->m_miniFig->m_object;
		DecompThiscall(&miniFig->m_vtable->m_destroy, miniFig, 1);
	}
}

// Per frame: the LegoRacer update and the lean, then the racer's place and
// orientation follow its mobile (the car, or the minifigure's body while on
// foot after the car broke). With a built car, an AI racer whose mobile is in
// a kill zone or off the terrain is handed back to the track. Driving, the
// racer takes pending collision damage, fires its weapon, and leaves the car
// when it has broken apart; on foot it gets back in once the car is whole.
// The head light follows the racer and is lit only while driving.
// Retail 0x00447540 (slot +0x18; inside the inventory entry at 0x004474d0).
LegoU32 __fastcall UpdateLegoNormalRacer(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	LegoNormalRacer* racer = (LegoNormalRacer*) p_object;
	LegoS32 lightOn = 0;
	((LegoRacer*) racer)->Update(p_elapsed);
	UpdateNormalRacerLean(racer, NULL, p_elapsed);

	GameObject* mobile;
	const Vector3* mobilePosition;
	if (racer->m_action != 2) {
		mobile = racer->m_car;
		mobilePosition = GetMobilePosition(mobile);
	}
	else {
		mobile = racer->m_miniFig->m_body;
		mobilePosition = GetMobilePosition(mobile);
	}
	racer->m_position = *mobilePosition;
	racer->m_position.m_x += racer->m_mobileOffset.m_x;
	racer->m_position.m_y += racer->m_mobileOffset.m_y;
	racer->m_position.m_z += racer->m_mobileOffset.m_z;
	racer->m_orientation = *GetMobileOrientation(mobile);
	racer->m_orientation.MultiplyRight(&racer->m_mobileTilt);

	LegoCar* car = NormalRacerCarOf(racer);
	if (car->m_brickManager == NULL) {
		return 1;
	}

	if (racer->m_action != 4 && racer->m_aiSupervisor != NULL) {
		GameObject* ai = GetAISupervisorObject(racer->m_aiSupervisor, NULL, racer->m_mobile);
		KillSphereSupervisor* killZones = (KillSphereSupervisor*) g_gameController.m_killSphereSupervisor;
		if (killZones != NULL && killZones->Contains(GetMobilePosition(racer->m_mobile))) {
			DecompThiscallVoid(&((const NormalRacerAIDispatch*) ai->m_vtable)->m_returnToTrack, ai);
		}
		Terrain* terrain = (Terrain*) g_gameControllerSession->m_unk0x48;
		if (terrain != NULL) {
			LegoS32 minColumn;
			LegoS32 minRow;
			LegoS32 maxColumn;
			LegoS32 maxRow;
			if (terrain->GetCellRange(
					GetMobilePosition(racer->m_mobile),
					6.0f,
					&minColumn,
					&minRow,
					&maxColumn,
					&maxRow
				) == FALSE) {
				DecompThiscallVoid(&((const NormalRacerAIDispatch*) ai->m_vtable)->m_returnToTrack, ai);
			}
		}
	}

	LegoS32 action = racer->m_action;
	if (action == 2) {
		if (car->m_health / car->m_maxHealth != 0.0f) {
			SetFoyerControllerRunMenu(racer);
		}
		if ((LR2_LE_WORD(*((LegoRacer*) racer)->GetCharacterControllerInput(0)) & 0x1000) != 0) {
			racer->m_powerRequest = 1.0f;
		}
	}
	else if (action <= 3 || action > 5) {
		LegoFloat damage = car->m_bumpStrength;
		if (damage != 0.0f) {
			// Retail passes this vector without setting it.
			Vector3 hitDirection;
			StartCharacterCollisionLean(racer->m_miniFig, NULL, &hitDirection);
			car->m_bumpStrength = 0.0f;
			((LegoCar*) car)->Damage(damage);
			ActivateLegoRacerShield(car->m_racer, NULL, 0.0f);
			AddLegoRacerPower(racer, NULL, 0.2f);
		}
		if ((((const LegoU32*) SelectPauseTargetData(racer, NULL, 0))[1] & 8) != 0) {
			GameObject* weapons = g_gameController.m_weaponsManager;
			DecompThiscallVoid(
				&weapons->m_vtable->m_action0x3c,
				weapons,
				(LegoU32) &g_playerFiresWeaponEventName,
				(LegoU32) racer
			);
			SetRacerWeaponDelay(racer, NULL);
		}
		if ((LR2_LE_WORD(*((LegoRacer*) racer)->GetCharacterControllerInput(0)) & 0x1000) != 0) {
			racer->m_powerRequest = 1.0f;
		}
		if (car->m_health / car->m_maxHealth == 0.0f) {
			EjectNormalRacerFromCar(racer, NULL);
		}
		lightOn = 1;
	}

	if (racer->m_light != NULL) {
		Matrix3 rotation;
		rotation.FUN_004a4d30(&DecompThiscall(&NormalRacerDispatch(racer)->m_getOrientation, racer)->m_x);
		Vector3 direction;
		direction.m_x = 0.0f;
		direction.m_y = -0.39f;
		direction.m_z = 0.91f;
		Vector3 offset;
		offset.m_x = 0.0f;
		offset.m_y = 0.0f;
		offset.m_z = 3.0f;
		direction.FUN_004a4e00(&rotation);
		DecompThiscallVoid(
			&((const NormalRacerLightDispatch*) racer->m_light->m_vtable)->m_setDirection,
			racer->m_light,
			&direction
		);
		offset.FUN_004a4e00(&rotation);
		const Vector3* position = DecompThiscall(&NormalRacerDispatch(racer)->m_getPosition, racer);
		offset.m_x += position->m_x;
		offset.m_y += position->m_y;
		offset.m_z += position->m_z;
		racer->m_light->m_position = offset;
		racer->m_light->UpdateRendererLight();
		racer->m_light->m_properties.SetEnabled(lightOn);
	}
	return 1;
}

// Retail 0x00447920 (slot +0x70): gets in the car.
void __fastcall EnterLegoNormalRacerCar(GameObject* p_object, void*)
{
	SetFoyerControllerRunMenu(p_object);
}

// The car broke apart: the minifigure runs (mode 2) and becomes the mobile.
// FUNCTION: LEGORACERS2 0x00447930
void __fastcall EjectNormalRacerFromCar(LegoNormalRacer* p_racer, void*)
{
	((LegoCar*) p_racer->m_car)->DisableCollisions();
	DecompThiscallFunctionVoid(&SetCharacterVisualMode, p_racer->m_miniFig, 2);
	p_racer->m_action = 2;
	DecompThiscallFunctionVoid(&ApplyFoyerControllerSceneAction, p_racer, p_racer->m_mobile, p_racer->m_miniFig->m_body);
	if (p_racer->m_camera != NULL) {
		*(CharacterVisual**) ((LegoU8*) p_racer->m_camera + 0x180) = p_racer->m_miniFig;
	}
}

// Moves the car and the minifigure; with p_snap the racer's place follows at
// once.
// STUB: LEGORACERS2 0x00447a40
void __fastcall SetLegoNormalRacerPosition(GameObject* p_object, void*, const Vector3* p_position, LegoU32 p_snap)
{
	LegoNormalRacer* racer = (LegoNormalRacer*) p_object;
	PhysicalLifecycleState* transform = MobileTransform(racer->m_car);
	DecompThiscallVoid(&MobileDispatch(racer->m_car)->m_setPosition, transform, p_position);
	racer->m_miniFig->SetCharacterVisualPosition(p_position);
	if (p_snap != 0) {
		racer->m_position = *GetMobilePosition(racer->m_car);
		racer->m_position.m_x += racer->m_mobileOffset.m_x;
		racer->m_position.m_y += racer->m_mobileOffset.m_y;
		racer->m_position.m_z += racer->m_mobileOffset.m_z;
	}
}

// FUNCTION: LEGORACERS2 0x00447ac0
void __fastcall SetLegoNormalRacerOrientation(
	GameObject* p_object,
	void*,
	const Quaternion* p_orientation,
	LegoU32 p_snap
)
{
	LegoNormalRacer* racer = (LegoNormalRacer*) p_object;
	PhysicalLifecycleState* transform = MobileTransform(racer->m_car);
	DecompThiscallVoid(&MobileDispatch(racer->m_car)->m_setOrientation, transform, p_orientation);
	if (p_snap != 0) {
		transform = MobileTransform(racer->m_car);
		racer->m_orientation = *DecompThiscall(&MobileDispatch(racer->m_car)->m_orientation, transform);
		racer->m_orientation.MultiplyRight(&racer->m_mobileTilt);
	}
}

// Retail 0x00447b20 (slot +0x74; inside the inventory entry at 0x00447ac0).
void __fastcall SetLegoNormalRacerCarControlFlags(GameObject* p_object, void*, LegoU32 p_enabled)
{
	LegoNormalRacer* racer = (LegoNormalRacer*) p_object;
	LegoCar* car = NormalRacerCarOf(racer);
	if (p_enabled != 0) {
		car->m_controlFlags |= 2;
	}
	else {
		car->m_controlFlags &= ~2u;
	}
	car = NormalRacerCarOf(racer);
	if (p_enabled != 0) {
		car->m_controlFlags |= 4;
	}
	else {
		car->m_controlFlags &= ~4u;
	}
}

// Retail 0x00447b70 (slot +0x78; inside the inventory entry at 0x00447ac0):
// the car's slot +0x54 with four simulation steps.
void __fastcall FUN_00447b70(GameObject* p_object, void*)
{
	GameObject* car = ((LegoNormalRacer*) p_object)->m_car;
	DecompThiscallVoid(
		&((const NormalRacerCarDispatch*) car->m_vtable)->m_unk0x54,
		car,
		g_simulationStepSeconds * 4.0f
	);
}

// Gets back in the car if needed and repairs it fully.
// FUNCTION: LEGORACERS2 0x00447b90
void __fastcall RepairLegoNormalRacer(GameObject* p_object, void*)
{
	LegoNormalRacer* racer = (LegoNormalRacer*) p_object;
	if (racer->m_action != 1) {
		SetFoyerControllerRunMenu(racer);
	}
	((LegoCar*) racer->m_car)->RestoreAllBricks();
}

// Adds boost (capped at 1), pushes the car forward and leans the racer for
// five times the amount in seconds.
// Retail 0x00447bb0 (slot +0x6c; inside the inventory entry at 0x00447b90).
void __fastcall AddLegoNormalRacerBoost(GameObject* p_object, void*, LegoFloat p_amount)
{
	typedef void(__fastcall * SetLeanTime)(void*, void*, LegoFloat);
	LegoNormalRacer* racer = (LegoNormalRacer*) p_object;
	LegoCar* car = NormalRacerCarOf(racer);
	car->m_boost += p_amount;
	if (car->m_boost > 1.0f) {
		car->m_boost = 1.0f;
	}
	((LegoCar*) racer->m_car)->ApplyForwardImpulse(p_amount);
	// 0x00447c50 stores its argument at +0x1fc; it is typed by its bits there.
	((SetLeanTime) &LegoNormalRacerStartWheelie)(racer, NULL, p_amount * 5.0f);
}

// Retail 0x00447c10 (slot +0x68; inside the inventory entry at 0x00447b90).
void __fastcall FUN_00447c10(GameObject* p_object, void*, LegoU32 p_value)
{
	LegoNormalRacer* racer = (LegoNormalRacer*) p_object;
	((LegoCar*) racer->m_car)->StartPitHum(*(LegoFloat*) &p_value); // the slot forwards the float bits
	if (racer->m_unk0x1a4 == 0.0f) {
		racer->m_unk0x1a4 = 3.0f;
	}
}

// FUNCTION: LEGORACERS2 0x00447c60
void __fastcall AddNormalRacerLeanTime(LegoNormalRacer* p_racer, void*, LegoFloat p_seconds)
{
	p_racer->m_leanTime += p_seconds;
}

// The car's body offset follows the car's rotation. While lean time is left
// the lean grows to 1, afterwards it fades to 0; the lean tips the racer
// back about its x axis (up to 0.2 against 0.9) and is handed to the car.
// STUB: LEGORACERS2 0x00447c80
void __fastcall UpdateNormalRacerLean(LegoNormalRacer* p_racer, void*, LegoFloat p_elapsed)
{
	LegoCar* car = NormalRacerCarOf(p_racer);
	Vector3 offset = car->m_wheelBase;
	PhysicalLifecycleState* transform = &car->m_physical;
	offset.FUN_004a4e00(DecompThiscall(&MobileTransformDispatch(transform)->m_rotation, transform));
	p_racer->m_mobileOffset = offset;
	if (p_racer->m_lean == 0.0f && p_racer->m_leanTime == 0.0f) {
		return;
	}

	LegoFloat step = g_normalRacerLeanRate * p_elapsed;
	if (p_racer->m_leanTime > 0.0f) {
		p_racer->m_leanTime -= p_elapsed;
		if (p_racer->m_leanTime < 0.0f) {
			p_racer->m_leanTime = 0.0f;
		}
		p_racer->m_lean += step;
		if (p_racer->m_lean > 1.0f) {
			p_racer->m_lean = 1.0f;
		}
	}
	else {
		p_racer->m_lean -= step;
		if (p_racer->m_lean < 0.0f) {
			p_racer->m_mobileTilt = QuaternionValue(0.0f, 0.0f, 0.0f, 1.0f);
			p_racer->m_lean = 0.0f;
		}
	}
	p_racer->m_mobileTilt = QuaternionValue(-(0.2f * p_racer->m_lean), 0.0f, 0.0f, 0.9f);
	p_racer->m_mobileTilt.Normalize();
	((LegoCar*) p_racer->m_car)->AddRearAxleOffset(&p_racer->m_mobileOffset, &p_racer->m_mobileTilt);
}

// A hit (weapon or hazard) unless one was taken in the last moments. Kind 1
// pushes the car along the hit (or, for hit kind 1, throws it up); kinds 3, 4
// and 6 start the 0x1f0 effect, damage the car by the strength and throw it
// up; kind 5 does 8 damage and throws it up; kind 9 does a tenth of the
// strength in damage and throws it up; the rest do 1 damage. Only a racer in
// its car is affected, apart from the effect.
// Retail 0x00447e50 (slot +0x80; inside the inventory entry at 0x00447c80).
void __fastcall HitLegoNormalRacer(
	GameObject* p_object,
	void*,
	LegoS32 p_kind,
	LegoFloat p_strength,
	const LegoNormalRacerHit* p_hit
)
{
	LegoNormalRacer* racer = (LegoNormalRacer*) p_object;
	if (racer->m_hitCooldown > 0.0f) {
		return;
	}
	LegoCar* car;
	Vector3 velocity;
	switch (p_kind) {
	case 1:
		car = NormalRacerCarOf(racer);
		if (racer->m_mobile != car) {
			return;
		}
		if (p_hit->m_kind != 1) {
			velocity = car->m_physical.m_linearVelocity;
			LegoFloat scale = p_hit->m_scale;
			velocity.m_x += p_hit->m_direction.m_x * scale;
			velocity.m_y += p_hit->m_direction.m_y * scale;
			velocity.m_z += p_hit->m_direction.m_z * scale;
			SetNormalRacerCarVelocity(car, &velocity);
			return;
		}
		velocity = car->m_physical.m_linearVelocity;
		velocity.m_x *= 0.5f;
		velocity.m_y = velocity.m_y * 0.5f + 20.0f;
		velocity.m_z *= 0.5f;
		SetNormalRacerCarVelocity(car, &velocity);
		racer->m_hitCooldown += 2.0f;
		racer->m_racerFlags |= 2;
		return;
	case 3:
	case 4:
	case 6:
		if (racer->m_forceFeedback != NULL) {
			DecompThiscallVoid(
				&((const NormalRacerEffectDispatch*) ((GameObject*) racer->m_forceFeedback)->m_vtable)->m_start,
				(GameObject*) racer->m_forceFeedback,
				80.0f,
				1.0f,
				1.0f
			);
		}
		car = NormalRacerCarOf(racer);
		if (racer->m_mobile != car) {
			return;
		}
		p_strength *= 0.029297162f;
		velocity = car->m_physical.m_linearVelocity;
		((LegoCar*) car)->Damage(p_strength);
		ActivateLegoRacerShield(NormalRacerCarOf(racer)->m_racer, NULL, 0.0f);
		velocity.m_x *= 0.5f;
		velocity.m_y = p_strength + p_strength + velocity.m_y;
		velocity.m_z *= 0.5f;
		racer->m_hitCooldown += 2.0f;
		SetNormalRacerCarVelocity(NormalRacerCarOf(racer), &velocity);
		return;
	case 9:
		car = NormalRacerCarOf(racer);
		if (racer->m_mobile != car) {
			return;
		}
		p_strength *= 0.029297162f;
		velocity = car->m_physical.m_linearVelocity;
		((LegoCar*) car)->Damage(p_strength * 0.1f);
		ActivateLegoRacerShield(NormalRacerCarOf(racer)->m_racer, NULL, 0.0f);
		velocity.m_x *= 0.5f;
		velocity.m_y = p_strength + p_strength + velocity.m_y;
		velocity.m_z *= 0.5f;
		racer->m_hitCooldown += 2.0f;
		SetNormalRacerCarVelocity(NormalRacerCarOf(racer), &velocity);
		return;
	case 5:
		car = NormalRacerCarOf(racer);
		if (racer->m_mobile != car) {
			return;
		}
		velocity = car->m_physical.m_linearVelocity;
		((LegoCar*) car)->Damage(8.0f);
		ActivateLegoRacerShield(NormalRacerCarOf(racer)->m_racer, NULL, 0.0f);
		velocity.m_x *= 0.5f;
		velocity.m_z *= 0.5f;
		velocity.m_y += 20.0f;
		SetNormalRacerCarVelocity(NormalRacerCarOf(racer), &velocity);
		racer->m_hitCooldown += 2.0f;
		racer->m_racerFlags |= 2;
		return;
	default:
		if (racer->m_mobile == racer->m_car) {
			((LegoCar*) racer->m_car)->Damage(1.0f);
		}
		return;
	}
}

// After firing, the racer waits by weapon kind (+0x180 of the held weapon):
// 5 seconds for kind 2, 1 for kind 5, 7 for kind 6, none for kind 7 or
// without a weapon, otherwise 3.
// FUNCTION: LEGORACERS2 0x00448330
void __fastcall SetRacerWeaponDelay(LegoNormalRacer* p_racer, void*)
{
	GameObject* weapon = ((WeaponsManager*) g_gameController.m_weaponsManager)->FindRacerWeapon(p_racer);
	if (weapon == NULL) {
		p_racer->m_weaponDelay = 0.0f;
		return;
	}
	switch (*(LegoS32*) ((LegoU8*) weapon + 0x180)) {
	case 6:
		p_racer->m_weaponDelay = 7.0f;
		return;
	case 2:
		p_racer->m_weaponDelay = 5.0f;
		return;
	case 5:
		p_racer->m_weaponDelay = 1.0f;
		return;
	case 7:
		p_racer->m_weaponDelay = 0.0f;
		return;
	default:
		p_racer->m_weaponDelay = 3.0f;
		return;
	}
}

// Shared by the racer tables 0x00531440, 0x005317d8 and 0x0053180c (slot
// +0x7c): PS2 LegoRacer::SetIgnoreControllerInputs through 0x0044a550.
// Retail 0x00446630 (inside the inventory entry at 0x00446620).
void __fastcall SetRacerIgnoreControllerInputs(GameObject* p_object, void*, LegoU32 p_ignore)
{
	SetFoyerControllerActive(p_object, NULL, p_ignore);
}
