#include "game/race/legocar.h"

#include "floatorder.h"
#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "audio/sources/collisionsfxmanager.h"
#include "core/strings/charbuffer128.h"
#include "core/strings/charbuffer24.h"
#include "frontend/preview/cardisplay.h"
#include "game/character/characterpartpreset.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameeventnames.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/race/carbrickmanager.h"
#include "game/race/carshellmanager.h"
#include "game/race/carwheel.h"
#include "game/race/legonormalracer.h"
#include "game/race/legoracer.h"
#include "game/session/gamecontrollersession.h"
#include "game/state/gamerandom.h"
#include "math/floatabs.h"
#include "math/matrix3.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisioncontacts.h"
#include "physics/collision/collisionservice.h"
#include "physics/timing/simulationtiming.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/models/modelresource.h"
#include "scene/objects/foyermodelrender.h"
#include "scene/objects/foyertemplateinstance.h"
#include "scene/terrain/terrain.h"

#include <math.h>
#include <new.h>
#include <string.h>

// ---------------------------------------------------------------------------
// Other packages.

// Race camera (scene/camera/controllercamera.cpp).
LegoU32 __fastcall LegoRacerProcessNormalRacerCamera(
	void* p_controller,
	void*,
	GameObject* p_camera,
	LegoU32* p_updated,
	LegoFloat p_distance,
	LegoFloat p_height
);

// Model-object pieces shared with the character code.
extern LegoChar g_carDisplayModelPathStorage[14][128];
extern LegoU32 g_gameMovementSequence;
extern LegoFloat g_currentSimulationStep;

// ---------------------------------------------------------------------------
// Helpers.

template <class T>
static T& CarField(void* p_object, LegoU32 p_offset)
{
	return *(T*) ((LegoU8*) p_object + p_offset);
}

static inline PhysicalLifecycleState* ObjectState(GameObject* p_object)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58);
}

// The same slot for a child object: retail takes the state as `this`
// first and reads its table through the object again.
inline static void ClearObjectMotion(GameObject* p_object)
{
	typedef void(__fastcall * Clear)(PhysicalLifecycleState*, void*);
	PhysicalLifecycleState* state = ObjectState(p_object);
	DecompThiscallVoid((const Clear*) ((const LegoU8*) ObjectState(p_object)->m_base.m_vtable + 0x4c), state);
}

static inline LegoCar* CarFromState(PhysicalLifecycleState* p_state)
{
	return (LegoCar*) ((LegoU8*) p_state - offsetof(LegoCar, m_physical));
}

static inline GameObjectModelBinding* ObjectBinding(GameObject* p_object)
{
	return (GameObjectModelBinding*) p_object->m_unk0x48;
}

static inline CollisionProxy* ObjectCollisionProxy(GameObject* p_object)
{
	return CarField<CollisionProxy*>(p_object, 0x60);
}

static inline const Vector3* StatePosition(PhysicalLifecycleState* p_state)
{
	return p_state->GetTransformDispatch()->m_position(p_state, NULL);
}

// A child object's position, in retail's in-line shape (state as `this`,
// table read through the object again).
inline static const Vector3* ObjectPosition(GameObject* p_object)
{
	PhysicalLifecycleState* state = ObjectState(p_object);
	return DecompThiscall(&ObjectState(p_object)->GetTransformDispatch()->m_position, state);
}

static inline const Matrix3* StateRotation(PhysicalLifecycleState* p_state)
{
	return DecompThiscall(&p_state->GetTransformDispatch()->m_rotation, p_state);
}

static inline const Quaternion* StateOrientation(PhysicalLifecycleState* p_state)
{
	return p_state->GetTransformDispatch()->m_orientation(p_state, NULL);
}

static inline void SetStatePosition(PhysicalLifecycleState* p_state, const Vector3* p_position)
{
	p_state->GetTransformDispatch()->m_setPosition(p_state, NULL, p_position);
}

static inline void SetStateOrientation(PhysicalLifecycleState* p_state, const Quaternion* p_orientation)
{
	typedef void(__fastcall * SetOrientation)(PhysicalLifecycleState*, void*, const Quaternion*);
	(*(SetOrientation*) ((const LegoU8*) p_state->m_base.m_vtable + 0x24))(p_state, NULL, p_orientation);
}

static inline void ClearStateMotion(PhysicalLifecycleState* p_state)
{
	typedef void(__fastcall * Clear)(PhysicalLifecycleState*, void*);
	DecompThiscallVoid((const Clear*) ((const LegoU8*) p_state->m_base.m_vtable + 0x4c), p_state);
}

static LegoBool32 IsStateActive(PhysicalLifecycleState* p_state)
{
	return p_state->GetTransformDispatch()->m_isActive(p_state, NULL, 0);
}

static inline void PlaySound(AudioSourceRecord* p_sound)
{
	DecompThiscallVoid(&p_sound->m_vtable->m_resetPlaybackState, p_sound);
}

static inline void StopSound(AudioSourceRecord* p_sound)
{
	DecompThiscallVoid(&p_sound->m_vtable->m_clearSourceFlag, p_sound);
}

static inline void SetSoundGains(AudioSourceRecord* p_sound, LegoFloat p_gain)
{
	DecompThiscallVoid(&p_sound->m_vtable->m_setPlaybackGains, p_sound, p_gain, p_gain);
}

static inline void SetSoundPitch(AudioSourceRecord* p_sound, LegoFloat p_pitch)
{
	DecompThiscallVoid(&p_sound->m_vtable->m_setMaximumGain, p_sound, p_pitch);
}

// Retail calls the renderer slot in line at each use.
static inline LegoBool32 SupportsExtendedTextureStages()
{
	const RendererMainDispatch* dispatch = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	return DecompThiscall(&dispatch->m_supportsExtendedTextureStages, g_displayRenderer);
}

static inline void SendRacerMessage(GameObject* p_racer, const CharBuffer24* p_name, LegoU32 p_value)
{
	DecompThiscallVoid(&p_racer->m_vtable->m_action0x3c, p_racer, (LegoU32) p_name, p_value);
}

static inline LegoBool32 SameMessage(const LegoChar* p_name, const CharBuffer24* p_other)
{
	return strncmp(p_name, p_other->m_data, 24) == 0;
}

// Flag 8 hides an object; clearing it also raises flag 0x2000000.
static inline void ShowGameObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 0) {
		p_object->m_flags &= ~8;
		if ((p_object->m_flags & 8) == 0) {
			p_object->m_flags |= 0x2000000;
		}
	}
}

static inline void HideGameObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 8) {
		p_object->m_flags |= 8;
	}
}

// Copies the racer's tint onto a model binding (racer +0x1cc, +0x1c4, and
// the association value +0x1b0 while +0x1ac runs).
static inline void CopyRacerTint(GameObject* p_racer, GameObjectModelBinding* p_binding)
{
	p_binding->m_boundMinimumX = CarField<LegoS16>(p_racer, 0x1cc);
	p_binding->RefreshCharacterVisualModelFlags();
	p_binding->UpdateCharacterVisualBindingTransform(&CarField<LegoS32>(p_racer, 0x1c4));
	p_binding->m_flags |= 0x20;
	if (CarField<LegoFloat>(p_racer, 0x1ac) > 0.0f) {
		g_gameController.SetCharacterVisualBindingAssociationValue(p_binding, CarField<LegoFloat>(p_racer, 0x1b0));
	}
}

// The racer's model-base values (racer +0x70, +0x80, +0x84).
static inline void CopyRacerModelValues(GameObject* p_racer, GameObject* p_object)
{
	CarField<LegoFloat>(p_object, 0x180) = CarField<LegoFloat>(p_racer, 0x70);
	if (CarField<LegoU32>(p_racer, 0x80) != 0) {
		CarField<LegoU32>(p_object, 0x184) = 1;
	}
	else {
		CarField<LegoU32>(p_object, 0x188) = CarField<LegoU32>(p_racer, 0x84);
		CarField<LegoU32>(p_object, 0x184) = 0;
	}
}

static inline CharacterPartPreset* GetRacerLayout(GameObject* p_racer)
{
	LegoS32 player = CarField<LegoS32>(p_racer, 0x58);
	return *(CharacterPartPreset**) ((LegoU8*) g_gameControllerSession + player * 0x344 + 0x36c);
}

// ---------------------------------------------------------------------------
// Dispatch tables.

GameObject* __fastcall DestroyLegoCar(GameObject* p_object, void*, LegoU32 p_flags);
static void __fastcall ApplyLegoCarChildTransform(GameObject* p_object, void*, LegoU32 p_position, LegoU32 p_rotation);
static void __fastcall InitializeLegoCar(GameObject* p_object, void*);
static LegoU32 __fastcall UpdateLegoCar(GameObject* p_object, void*, LegoU32 p_delta);
void __fastcall RemoveLegoCar(GameObject* p_object, void*);
static LegoU32 __fastcall MoveLegoCar(GameObject* p_object, void*);
static LegoU32 __fastcall ApplyLegoCarForces(GameObject* p_object, void*);
void __fastcall ProcessLegoCarMessage(GameObject* p_object, void*, LegoU32 p_name, LegoU32 p_value);
static LegoU32 __fastcall UpdateLegoCarCamera(GameObject* p_object, void*, LegoU32 p_camera, LegoU32 p_updated);
static LegoU32 __fastcall GetLegoCarSize(GameObject*, void*);
static void __fastcall SetLegoCarStunTime(GameObject* p_object, void*, LegoFloat p_time);

void __fastcall HandleLegoCarImpact(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact);
static LegoU32 __fastcall MoveLegoCarLifecycle(PhysicalLifecycleState* p_state, void*);
static LegoU32 __fastcall ApplyLegoCarLifecycleForces(PhysicalLifecycleState* p_state, void*);
static LegoU32 __fastcall SendLegoCarRacerContact(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact);
static void __fastcall RespondToLegoCarContact(
	PhysicalLifecycleState* p_state,
	void*,
	CollisionContact* p_contact,
	LegoFloat* p_response
);
static GameObject* __fastcall DestroyLegoCarLifecycle(PhysicalLifecycleState* p_state, void*, LegoU32 p_flags);
void __fastcall ClearLegoCarMotion(PhysicalLifecycleState* p_state, void*);

// GLOBAL: LEGORACERS2 0x00531604
static const CarBaseDispatch g_legoCarDispatch = {
	{&DestroyLegoCar,
	 &ApplyLegoCarChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeLegoCar,
	 &GameObjectBaseTrue,
	 &UpdateLegoCar,
	 &RemoveLegoCar,
	 &MoveLegoCar,
	 &ApplyLegoCarForces,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &DrawFoyerModelRenderObject,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &ProcessLegoCarMessage,
	 &GetFoyerTemplateObjectCategory,
	 &UpdateLegoCarCamera,
	 &GameObjectBaseUpdateRegion,
	 (GameObjectDispatchView::Update) &UpdateFoyerModelRenderRegion},
	&GetLegoCarSize,
	&SetLegoCarStunTime
};

#define LEGO_CAR_CALLBACK(p_function) ((void(__cdecl*)())(p_function))
// GLOBAL: LEGORACERS2 0x005315b4
static const PhysicalLifecycleDispatch g_legoCarLifecycleDispatch = {
	{LEGO_CAR_CALLBACK(&IsLifecycleActive),
	 LEGO_CAR_CALLBACK(&GetLifecycleParentValue),
	 LEGO_CAR_CALLBACK(&GameObjectBaseZero),
	 LEGO_CAR_CALLBACK(&CarDisplayLifecycleCopyTargetData),
	 LEGO_CAR_CALLBACK(&HandleLegoCarImpact),
	 LEGO_CAR_CALLBACK(&GetLifecyclePosition),
	 LEGO_CAR_CALLBACK(&GetLifecycleRotation),
	 LEGO_CAR_CALLBACK(&GetLifecycleOrientation),
	 LEGO_CAR_CALLBACK(&SetLifecyclePosition),
	 LEGO_CAR_CALLBACK(&SetLifecycleOrientation),
	 LEGO_CAR_CALLBACK(&GetLifecycleParent),
	 LEGO_CAR_CALLBACK(&MoveLegoCarLifecycle),
	 LEGO_CAR_CALLBACK(&ApplyLegoCarLifecycleForces),
	 LEGO_CAR_CALLBACK(&SendLegoCarRacerContact),
	 LEGO_CAR_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 LEGO_CAR_CALLBACK(&RespondToLegoCarContact),
	 LEGO_CAR_CALLBACK(&CaptureLifecycleTransform),
	 LEGO_CAR_CALLBACK(&GetCapturedLifecycleTransform),
	 LEGO_CAR_CALLBACK(&DestroyLegoCarLifecycle),
	 LEGO_CAR_CALLBACK(&ClearLegoCarMotion)}
};
#undef LEGO_CAR_CALLBACK

// ---------------------------------------------------------------------------
// Factory, construction and destruction.

static const LegoChar* __fastcall GetLegoCarFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Sets the inertia (template +0x60) and the steering limit (+0xf8) every car
// is built with, then constructs it.
// Retail 0x00440830 (factory slot +0x04; inside the inventory entry at 0x00440810).
static GameObject* __fastcall ConstructLegoCarFromFactory(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	LegoCarTemplate* source = (LegoCarTemplate*) p_template;
	Vector3 inertia;
	// Retail's words 0x3ee177c7, 0x3eb4b4b4, 0x3f888888 (the drafted
	// 0.44036487f, 0.35294119f and 1.0666667f were 70, 1 and 1 ulp off and
	// changed every car's handling slightly; see docs/wip/matching.md,
	// "Handling").
	inertia.m_x = 0.440366954f;
	inertia.m_y = 0.352941155f;
	inertia.m_z = 1.0666666f;
	source->m_maxSteering = 0.5f;
	source->m_model.m_physical.m_inertia = inertia;
	void* storage = AllocateHeapMemory(sizeof(LegoCar));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) LegoCar(p_template);
}

// Retail table 0x005315a4.
// GLOBAL: LEGORACERS2 0x005315a4
static const GameObjectFactoryDispatch g_legoCarFactoryDispatch = {
	&GetLegoCarFactoryClassName,
	&ConstructLegoCarFromFactory,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct LegoCarFactoryRegistration : GameObjectFactoryEntry {
	LegoCarFactoryRegistration() : GameObjectFactoryEntry("cLegoCar") { m_vtable = &g_legoCarFactoryDispatch; }
};

// Registered by the static initializer at 0x00440810.
// GLOBAL: LEGORACERS2 0x0056d6b8
static LegoCarFactoryRegistration g_legoCarFactoryRegistration;

// PS2 cLegoCar::cLegoCar.
// STUB: LEGORACERS2 0x004408a0
LegoCar::LegoCar(GameObjectTemplate* p_template) : CarBase(p_template)
{
	LegoCar* p_car = this;
	LegoCarTemplate* source = (LegoCarTemplate*) p_template;
	p_car->m_racer = source->m_racer;
	p_car->m_racerGrip = NULL;
	p_car->m_boost = 0.0f;
	p_car->m_unk0x204 = 0;
	p_car->m_driveFlags = 0;
	p_car->m_speedScale = 0.0f;
	p_car->m_unk0x21c = 0.0f;
	p_car->m_maxWheelSpin = 0.0f;
	p_car->m_maxRearSlip = 0.0f;
	p_car->m_skidGain = 0.0f;
	p_car->m_whooshGain = 0.0f;
	p_car->m_lastImpactSequence = 0;
	p_car->m_configuration = source->m_configuration;
	p_car->m_shellManager = NULL;
	p_car->m_impactSpeed = 0.0f;
	p_car->m_impactGain = 0.0f;
	p_car->m_impactSound = 0;
	p_car->m_vtable = &g_legoCarDispatch.m_base;
	p_car->m_physical.m_base.m_vtable = (const GameLifecycleDispatchView*) &g_legoCarLifecycleDispatch;
	p_car->m_wheels[0] = NULL;
	p_car->m_wheels[1] = NULL;
	p_car->m_wheels[2] = NULL;
	p_car->m_wheels[3] = NULL;
}

// Retail 0x00440950 (slot +0x50; inside the inventory entry at 0x004408a0).
static LegoU32 __fastcall GetLegoCarSize(GameObject*, void*)
{
	return sizeof(LegoCar);
}

// FUNCTION: LEGORACERS2 0x00440960
GameObject* __fastcall DestroyLegoCar(GameObject* p_object, void*, LegoU32 p_flags)
{
	((LegoCar*) p_object)->~LegoCar();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// The car has no destructor body of its own; cCar's puts back the model
// object's tables (0x005308d0, 0x00530880) before the model object's
// destructor (0x004bcea0), all in line in retail.
// STUB: LEGORACERS2 0x00440980
LegoCar::~LegoCar()
{
}

// ---------------------------------------------------------------------------
// Setup.

// The wheel template (WheelObjectTemplate, 0x134 bytes). Retail keeps it as
// a function-local static at 0x0056e098 (guard 0x0056d528 bit 0).
static WheelObjectTemplate* GetWheelObjectTemplate()
{
	static WheelObjectTemplate wheel;
	static LegoBool32 initialized = FALSE;
	if (!initialized) {
		initialized = TRUE;
		wheel.m_model.m_base.m_flags = 0;
		wheel.m_model.m_base.m_first = CharBuffer24("NoName");
		wheel.m_model.m_base.m_second = CharBuffer24("");
		PhysicalLifecycleParameters* physical = &wheel.m_model.m_physical;
		physical->m_position.m_x = 0.0f;
		physical->m_position.m_y = 0.0f;
		physical->m_position.m_z = 0.0f;
		physical->m_orientation.m_x = 0.0f;
		physical->m_orientation.m_y = 0.0f;
		physical->m_orientation.m_z = 0.0f;
		physical->m_orientation.m_w = 1.0f;
		physical->m_contactFriction = 0.5f;
		physical->m_contactResponse = 0.1f;
		physical->m_propertyIndex = 0;
		physical->m_mass = 10.0f;
		physical->m_inertia.m_x = 1.0f;
		physical->m_inertia.m_y = 1.0f;
		physical->m_inertia.m_z = 1.0f;
		memcpy(wheel.m_model.m_path, g_carDisplayModelPathStorage[0], sizeof(wheel.m_model.m_path));
		wheel.m_model.m_childFlags = 0;
		wheel.m_steeringScale = 0.0f;
		wheel.m_brakeScale = 0.0f;
		wheel.m_driveScale = 0.0f;
		wheel.m_suspensionAxis.m_x = 0.0f;
		wheel.m_suspensionAxis.m_y = 1.0f;
		wheel.m_suspensionAxis.m_z = 0.0f;
		wheel.m_axle.m_x = 1.0f;
		wheel.m_axle.m_y = 0.0f;
		wheel.m_axle.m_z = 0.0f;
		wheel.m_radius = 0.375f;
		wheel.m_springRate = 50000.0f;
		wheel.m_damping = 7000.0f;
		wheel.m_restLength = 0.3f;
		wheel.m_contactHeightScale = 0.75f;
		wheel.m_grip = 2.5f;
		wheel.m_spinResponse = 0.02f;
		wheel.m_axisFlags = 1;
	}
	return &wheel;
}

// The engine sound set of each chassis kind (1..13).
static LegoS32 GetEngineKind(LegoU32 p_chassisKind)
{
	switch (p_chassisKind) {
	case 1:
		return 4;
	case 2:
	case 3:
	case 4:
	case 5:
	case 6:
	case 7:
		return 3;
	case 9:
	case 11:
		return 0;
	case 10:
		return 6;
	case 12:
		return 2;
	case 13:
		return 5;
	default:
		return 1;
	}
}

// Creates the four wheels, the brick manager and the sounds (first setup
// only).
static void CreateLegoCarParts(LegoCar* p_car)
{
	GameObject* racer = p_car->m_racer;
	p_car->m_layout = GetRacerLayout(racer);
	p_car->m_hasWheelShadows = 0;
	for (LegoU32 index = 0; index < 4; index++) {
		WheelObjectTemplate* wheel = GetWheelObjectTemplate();
		if (index == 1) {
			wheel->m_axisFlags = 0x20;
		}
		else if (index == 2) {
			wheel->m_axisFlags = 0x40;
		}
		else if (index == 3) {
			wheel->m_axisFlags = 0x80;
		}
		else {
			wheel->m_axisFlags = 0x10;
		}
		if (index < 2) {
			wheel->m_steeringScale = 1.0f;
			wheel->m_brakeScale = 1.0f;
			wheel->m_driveScale = 4.0f;
		}
		else {
			wheel->m_steeringScale = 0.0f;
			wheel->m_brakeScale = 4.0f;
			wheel->m_driveScale = 6.0f;
		}
		wheel->m_grip = 2.4f;
		wheel->m_spinResponse = 0.02f;
		wheel->m_contactHeightScale = 0.15f;
		wheel->m_springRate = 30000.0f;
		wheel->m_damping = 4000.0f;
		wheel->m_restLength = 0.6f;
		wheel->m_radius = 0.45f;
		wheel->m_model.m_base.m_first = CharBuffer24("Car x Wheel x");
		wheel->m_model.m_base.m_first.m_data[12] = (LegoChar) ('0' + index);
		wheel->m_model.m_base.m_first.m_data[4] = (LegoChar) ('0' + CarField<LegoS32>(racer, 0x58));
		memcpy(
			wheel->m_model.m_path,
			g_carDisplayModelPathStorage[GetRacerLayout(racer)->m_kind],
			sizeof(wheel->m_model.m_path)
		);
		CarWheel* object = NULL;
		void* storage = AllocateHeapMemory(sizeof(CarWheel));
		if (storage != NULL) {
			object = new (storage) CarWheel((GameObjectTemplate*) wheel);
		}
		p_car->m_wheels[index] = object;
		LegoU32 kind = p_car->m_layout->m_kind;
		if (kind != 0 && kind <= 8) {
			p_car->m_wheelShadows[index] = AllocateHeapMemory(0x14);
			p_car->m_hasWheelShadows = 1;
		}
		if (index == 0) {
			p_car->m_engineKind = GetEngineKind(p_car->m_layout->m_kind);
		}
	}

	CarBrickManagerTemplate bricks;
	bricks.m_base.m_flags = 0; // PreviewTemplateFlags::Pack of ten zeros
	bricks.m_base.m_first = CharBuffer24("NoName");
	bricks.m_base.m_second = CharBuffer24("");
	bricks.m_configuration = (const CarBrickConfiguration*) p_car->m_configuration;
	bricks.m_car = p_car;
	CarBrickManager* manager = NULL;
	void* managerStorage = AllocateHeapMemory(sizeof(CarBrickManager));
	if (managerStorage != NULL) {
		manager = new (managerStorage) CarBrickManager((GameObjectTemplate*) &bricks);
	}
	p_car->m_brickManager = manager;
	manager->m_flags |= 0x400000;

	AudioService* audio = GetAudioService(1);
	CharBuffer128 revPath;
	CharBuffer128 idlePath;
	switch (p_car->m_engineKind) {
	case 0:
		revPath = CharBuffer128("Game Data\\sounds\\engines\\looped\\2strrev.vag");
		idlePath = CharBuffer128("Game Data\\sounds\\engines\\looped\\2stidle.vag");
		break;
	case 1:
		revPath = CharBuffer128("Game Data\\sounds\\engines\\looped\\smaldrev.vag");
		idlePath = CharBuffer128("Game Data\\sounds\\engines\\looped\\smaldidl.vag");
		break;
	case 3:
		revPath = CharBuffer128("Game Data\\sounds\\engines\\looped\\revpet1.vag");
		idlePath = CharBuffer128("Game Data\\sounds\\engines\\looped\\idlepet2.vag");
		break;
	case 4:
		revPath = CharBuffer128("Game Data\\sounds\\engines\\looped\\revpet2.vag");
		idlePath = CharBuffer128("Game Data\\sounds\\engines\\looped\\idlepet2.vag");
		break;
	case 5:
		revPath = CharBuffer128("Game Data\\sounds\\mars\\ufo02.vag");
		idlePath = CharBuffer128("Game Data\\sounds\\mars\\blueeng.vag");
		break;
	case 6:
		revPath = CharBuffer128("Game Data\\sounds\\engines\\looped\\landyat.vag");
		idlePath = CharBuffer128("Game Data\\sounds\\car effects\\looped\\gravel.vag");
		break;
	default:
		revPath = CharBuffer128("Game Data\\sounds\\engines\\looped\\bigdrev.vag");
		idlePath = CharBuffer128("Game Data\\sounds\\engines\\looped\\bigdidle.vag");
		break;
	}

	struct LegoCarSound {
		const LegoChar* m_name;
		const LegoChar* m_path;
		LegoU32 m_member;
	};
	const LegoCarSound sounds[9] = {
		{"Rev", NULL, offsetof(LegoCar, m_revSound)},
		{"Idle", NULL, offsetof(LegoCar, m_idleSound)},
		{"Skid", "Game Data\\sounds\\car effects\\looped\\gravel.vag", offsetof(LegoCar, m_skidSound)},
		{"Whoosh", "Game Data\\sounds\\engines\\looped\\rageloop.vag", offsetof(LegoCar, m_whooshSound)},
		{"Boom", "Game Data\\sounds\\engines\\looped\\rageboom.vag", offsetof(LegoCar, m_boomSound)},
		{"PitHum", "Game Data\\sounds\\common\\pitshum.vag", offsetof(LegoCar, m_pitHumSound)},
		{"PitAddBrick", "Game Data\\sounds\\front end\\newbrick.vag", offsetof(LegoCar, m_addBrickSound)},
		{"BrickLost", "Game Data\\sounds\\front end\\newbrick.vag", offsetof(LegoCar, m_lostBrickSound)},
		{"ChassisBroken", "Game Data\\sounds\\front end\\delete.vag", offsetof(LegoCar, m_brokenSound)}
	};
	LegoS32 sound;
	for (sound = 0; sound < 9; sound++) {
		CharBuffer128 path;
		if (sound == 0) {
			path = revPath;
		}
		else if (sound == 1) {
			path = idlePath;
		}
		else {
			path = CharBuffer128(sounds[sound].m_path);
		}
		AudioSourceTemplate source(CharBuffer24(sounds[sound].m_name), path, p_car->m_first);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &source, (LegoU32) p_car, 0);
	}
	for (sound = 0; sound < 9; sound++) {
		CharBuffer24 name(sounds[sound].m_name);
		CarField<AudioSourceRecord*>(p_car, sounds[sound].m_member) =
			DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_car, (LPCSTR) name.m_data);
	}

	SetSoundGains(p_car->m_idleSound, 0.0f);
	SetSoundPitch(p_car->m_idleSound, 0.0f);
	DecompThiscallVoid(&p_car->m_idleSound->m_vtable->m_setFlagsHigh, p_car->m_idleSound, 0x5c0);
	SetSoundGains(p_car->m_revSound, 0.0f);
	SetSoundPitch(p_car->m_revSound, 0.0f);
	DecompThiscallVoid(&p_car->m_revSound->m_vtable->m_setFlagsHigh, p_car->m_revSound, 0x5c0);
	SetSoundGains(p_car->m_skidSound, 0.0f);
	SetSoundPitch(p_car->m_skidSound, 0.0f);
	DecompThiscallVoid(&p_car->m_skidSound->m_vtable->m_setFlagsHigh, p_car->m_skidSound, 0x580);
	StopSound(p_car->m_skidSound);

	struct SoundSettings {
		LegoU32 m_member;
		LegoFloat m_gain;
		LegoU32 m_flags;
	};
	const SoundSettings settings[6] = {
		{offsetof(LegoCar, m_whooshSound), 0.7f, 0x5c0},
		{offsetof(LegoCar, m_boomSound), 0.7f, 0x1c0},
		{offsetof(LegoCar, m_pitHumSound), 0.7f, 0x580},
		{offsetof(LegoCar, m_addBrickSound), 0.9f, 0x180},
		{offsetof(LegoCar, m_lostBrickSound), 0.9f, 0x180},
		{offsetof(LegoCar, m_brokenSound), 0.9f, 0x180}
	};
	for (LegoS32 setting = 0; setting < 6; setting++) {
		AudioSourceRecord* record = CarField<AudioSourceRecord*>(p_car, settings[setting].m_member);
		SetSoundGains(record, settings[setting].m_gain);
		SetSoundPitch(record, 1.0f);
		DecompThiscallVoid(&record->m_vtable->m_setFlagsHigh, record, settings[setting].m_flags);
		StopSound(record);
	}
}

// Wheel corner on the chassis layout. Chassis kinds 2..8 swap the left and
// right wheels of the other kinds.
static void GetWheelCorner(const CharacterPartPreset* p_layout, LegoU32 p_index, Vector3* p_corner)
{
	const Vector3* centre = &p_layout->m_first;
	const Vector3* half = &p_layout->m_second;
	LegoBool32 swapped = p_layout->m_kind >= 2 && p_layout->m_kind <= 8;
	LegoBool32 plusX;
	LegoBool32 plusZ;
	switch (p_index) {
	case 0:
		plusX = swapped;
		plusZ = TRUE;
		break;
	case 1:
		plusX = !swapped;
		plusZ = TRUE;
		break;
	case 2:
		plusX = swapped;
		plusZ = FALSE;
		break;
	default:
		plusX = !swapped;
		plusZ = FALSE;
		break;
	}
	p_corner->m_x = plusX ? half->m_x + centre->m_x : centre->m_x - half->m_x;
	p_corner->m_y = centre->m_y;
	p_corner->m_z = plusZ ? half->m_z + centre->m_z : centre->m_z - half->m_z;
}

// Slot +0x10 (PS2 cLegoCar::InitialiseObject). The first time it creates
// the wheels, the brick manager and the sounds; every time it resets the
// car under its racer, places and attaches the wheels and resets the
// driving state.
// Retail 0x004409a0 (inside the inventory entry at 0x00440980).
static void __fastcall InitializeLegoCar(GameObject* p_object, void*)
{
	LegoCar* car = (LegoCar*) p_object;
	LegoBool32 first = FALSE;
	if ((car->m_flags & 0x800000) == 0) {
		first = TRUE;
		CreateLegoCarParts(car);
	}
	InitializeCarBase(car, NULL);
	GameObject* racer = car->m_racer;
	if (first == TRUE && ((LegoRacer*) racer)->CanUseShield() == 1) {
		g_gameController.RegisterCharacterVisualBindingAssociation(car->m_unk0x48, 0.0f);
	}
	DecompThiscallVoid(&car->m_brickManager->m_vtable->m_initialize, car->m_brickManager);
	Vector3 origin;
	origin.m_x = 0.0f;
	origin.m_y = 0.0f;
	origin.m_z = 0.0f;
	Quaternion identity;
	identity.m_x = 0.0f;
	identity.m_y = 0.0f;
	identity.m_z = 0.0f;
	identity.m_w = 1.0f;
	SetStatePosition(&car->m_physical, &origin);
	SetStateOrientation(&car->m_physical, &identity);
	car->m_physical.m_parentValue = CarField<LegoU32>(racer, 0x60);
	car->m_layout = GetRacerLayout(racer);
	car->m_startTime = 0.3f;
	car->m_wheelBase = car->m_layout->m_third;

	for (LegoU32 index = 0; index < 4; index++) {
		GameObject* wheel = car->m_wheels[index];
		Vector3 corner;
		GetWheelCorner(car->m_layout, index, &corner);
		Vector3 suspension;
		suspension.m_x = (index == 1 || index == 3) ? 0.8f : -0.8f;
		suspension.m_y = 0.0f;
		suspension.m_z = index < 2 ? 1.5f : -1.5f;
		car->m_wheels[index]->m_unk0x2a0 = suspension;
		car->m_wheels[index]->m_unk0x294 = corner;
		GetWheelObjectTemplate()->m_model.m_physical.m_position = suspension;
		DecompThiscallVoid(&wheel->m_vtable->m_initialize, wheel);
		wheel->SetParent(car, 0);
		if (car->m_hasWheelShadows != 0) {
			LegoU8* shape = *(LegoU8**) ObjectCollisionProxy(wheel);
			if (*(LegoS32*) (shape + 0x14) < 1) {
				*(void**) (shape + 0xc) = car->m_wheelShadows[index];
				*(LegoS32*) (shape + 0x14) = 1;
			}
			LegoFloat* shadow = *(LegoFloat**) (shape + 0xc);
			shadow[0] = 0.0f;
			shadow[1] = 0.0f;
			shadow[2] = 0.0f;
			shadow[3] = 0.5f;
			shadow[4] = 0.2f;
		}
		if (first == TRUE) {
			if (car->m_layout->m_kind <= 8 && SupportsExtendedTextureStages() == 1) {
				(ObjectBinding(wheel))->ReleaseCharacterVisualModelBinding(1, 0, 1);
			}
			if (((LegoRacer*) racer)->CanUseShield() == 1) {
				g_gameController.RegisterCharacterVisualBindingAssociation(wheel->m_unk0x48, 0.0f);
			}
		}
		ObjectState(wheel)->m_parentValue = (LegoU32) -4;
		if (car->m_layout->m_kind > 8) {
			HideGameObject(wheel);
		}
		else {
			ShowGameObject(wheel);
		}
	}
	if (first == TRUE) {
		car->RegisterTrackTextures(1, ObjectBinding(car));
	}
	car->m_wheels[0]->m_partner = car->m_wheels[1];
	car->m_wheels[1]->m_partner = car->m_wheels[0];
	car->m_wheels[2]->m_partner = car->m_wheels[3];
	car->m_wheels[3]->m_partner = car->m_wheels[2];
	car->m_groundState = -1;
	car->m_wheelsOnGround = 0;
	car->m_groundStateFrames = 0;
	car->m_speedScale = CarField<LegoFloat>(racer, 0x7c) + CarField<LegoFloat>(racer, 0x7c);
	car->m_unk0x21c = CarField<LegoFloat>(racer, 0x74);
	car->m_unk0x220 = CarField<LegoFloat>(racer, 0x78);
	car->m_chassisHealth = 3.0f;
	car->m_unk0x2b4 = 12.0f;
	car->m_maxHealth = 15.0f;
	car->m_health = 15.0f;
	car->m_cameraDistance = 5.0f;
	LegoS32 bricks = car->m_brickManager->m_brickCount;
	if (bricks == 0) {
		bricks = 1;
	}
	car->m_pitRepairRate = 0.0f;
	car->m_racerGrip = &CarField<LegoFloat>(racer, 0xe4);
	car->m_pitContactTime = 0.0f;
	car->m_pitHumTime = 0.0f;
	car->m_bumpStrength = 0.0f;
	car->m_bumpTime = 0.0f;
	car->m_healthPerBrick = 12.0f / (LegoFloat) bricks;
	const LegoU8* configuration = (const LegoU8*) car->m_configuration;
	car->m_cameraDistanceTarget =
		(*(const LegoFloat*) (configuration + 0x20) - *(const LegoFloat*) (configuration + 0x14)) * 0.15f;
	if (car->m_cameraDistanceTarget < 1.0f) {
		car->m_cameraDistanceTarget = 1.0f;
	}
}

// Pit hum: how long it keeps playing after the last repair contact, and its
// gain at that point. Retail reads both from .rdata (file-scope constants).
// GLOBAL: LEGORACERS2 0x00531598
static const LegoFloat c_pitHumDuration = 0.3f;
// GLOBAL: LEGORACERS2 0x0053159c
static const LegoFloat c_pitHumGain = 0.7f;

// Slot +0x1c. Removes the wheels, the bricks and the sounds; frees the
// brick manager, the wheel shadows and the wheels.
// STUB: LEGORACERS2 0x004425a0
void __fastcall RemoveLegoCar(GameObject* p_object, void*)
{
	LegoCar* car = (LegoCar*) p_object;
	car->RegisterTrackTextures(0, ObjectBinding(car));
	LegoS32 index;
	for (index = 3; index >= 0; index--) {
		GameObject* wheel = car->m_wheels[index];
		if (((LegoRacer*) car->m_racer)->CanUseShield() == 1) {
			g_gameController.UnregisterCharacterVisualBindingAssociation(wheel->m_unk0x48);
		}
		if (car->m_layout->m_kind <= 8 && SupportsExtendedTextureStages() == 1) {
			(ObjectBinding(wheel))->ReleaseCharacterVisualModelBinding(0, 0, 1);
		}
		DecompThiscallVoid(&wheel->m_vtable->m_remove, wheel);
	}
	DecompThiscallVoid(&car->m_brickManager->m_vtable->m_remove, car->m_brickManager);
	if (((LegoRacer*) car->m_racer)->CanUseShield() == 1) {
		g_gameController.UnregisterCharacterVisualBindingAssociation(car->m_unk0x48);
	}
	DecompThiscallFunctionVoid(&CarDisplayModelRemove, car);
	AudioService* audio = GetAudioService(1);
	DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, car->m_brokenSound);
	DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, car->m_lostBrickSound);
	DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, car->m_addBrickSound);
	DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, car->m_pitHumSound);
	DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, car->m_boomSound);
	DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, car->m_whooshSound);
	DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, car->m_skidSound);
	DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, car->m_revSound);
	DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, car->m_idleSound);
	if (car->m_brickManager != NULL) {
		DecompThiscall(&car->m_brickManager->m_vtable->m_destroy, car->m_brickManager, (LegoU32) 1);
	}
	for (index = 3; index >= 0; index--) {
		if (car->m_hasWheelShadows != 0) {
			FreeHeapMemory(car->m_wheelShadows[index]);
			LegoU8* shape = *(LegoU8**) ObjectCollisionProxy(car->m_wheels[index]);
			*(void**) (shape + 0xc) = NULL;
			*(LegoS32*) (shape + 0x14) = 0;
		}
		GameObject* wheel = car->m_wheels[index];
		if (wheel != NULL) {
			DecompThiscall(&wheel->m_vtable->m_destroy, wheel, (LegoU32) 1);
		}
	}
}

// Slot +0x18. Copies the racer's look onto the car and its wheels, runs the
// engine sounds, turns the controller into throttle, steering and brake,
// counts the start, pit and bump timers down and updates the ground
// contact. Returns whether the inputs changed (or the car is stunned and
// still moving).
// Retail 0x00442730 (inside the inventory entry at 0x004425a0).
static LegoU32 __fastcall UpdateLegoCar(GameObject* p_object, void*, LegoU32 p_delta)
{
	LegoCar* car = (LegoCar*) p_object;
	LegoFloat delta = *(LegoFloat*) &p_delta;
	if ((car->m_driveFlags & 1) != 0) {
		car->m_driveFlags |= 8;
	}
	else {
		car->m_driveFlags &= ~8;
	}
	car->m_driveFlags &= ~3;
	GameObject* racer = car->m_racer;
	if (car->m_startTime < 4.0f && CarField<LegoS32>(racer, 0x68) == 2 && g_gameController.m_raceManager != NULL) {
		if (CarField<LegoS32>(g_gameController.m_raceManager, 0x58) >= 2) {
			car->m_startTime += delta;
		}
	}
	else {
		car->m_startTime = 5.0f;
	}

	if (racer != NULL) {
		CopyRacerModelValues(racer, car);
		if (((LegoRacer*) racer)->CanUseShield() == 1) {
			CopyRacerTint(racer, ObjectBinding(car));
		}
		for (LegoS32 index = 0; index < 4; index++) {
			GameObject* wheel = car->m_wheels[index];
			CopyRacerModelValues(car->m_racer, wheel);
			if (((LegoRacer*) car->m_racer)->CanUseShield() == 1) {
				CopyRacerTint(car->m_racer, ObjectBinding(wheel));
			}
		}
	}

	void* sound = CarField<void*>(car->m_racer, 0x11c);
	if (sound == NULL || CarField<LegoU32>(sound, 0x46530) == 1) {
		car->UpdateEngineSounds();
	}
	if (car->m_stallTime > 0.0f) {
		car->m_stallTime -= delta;
	}
	else {
		car->m_stallTime = 0.0f;
	}
	if (car->m_stallTime > 0.0f) {
		LegoU32 moving = 1;
		if (car->m_steering == 0.0f) {
			moving = 0;
		}
		if (car->m_drive != 0.0f) {
			moving = 1;
		}
		if (car->m_boost != 0.0f) {
			moving = 1;
		}
		ClearStateMotion(&car->m_physical);
		return moving;
	}

	racer = car->m_racer;
	const LegoU8* control = (const LegoU8*) ((LegoRacer*) racer)->GetCharacterControllerInput(0);
	LegoU8 buttons = control[1];
	const Vector3* velocity = &car->m_physical.m_linearVelocity;
	LegoFloat speed = (LegoFloat) sqrt(
		velocity->m_x * velocity->m_x + velocity->m_y * velocity->m_y + velocity->m_z * velocity->m_z
	);
	LegoFloat slowness = 0.0f;
	if (speed < 28.0f) {
		slowness = (28.0f - speed) * 0.035714287f;
	}
	LegoFloat oldSteering = car->m_steering;
	// Retail multiplies by the maximum steering before the stick value; VC6
	// moved the integer conversion forward, which rounds differently.
	LegoFloat steeringRange = KeepFloatOrder((slowness * 0.3f + 0.5f) * car->m_maxSteering);
	car->m_steering = steeringRange * (LegoFloat) (LegoS32) (signed char) control[2] * 0.007874016f;
	if ((CarField<LegoU32>(racer, 0xd8) & 1) == 1) {
		car->m_steering = 0.0f;
	}
	LegoFloat oldDrive = car->m_drive;
	if ((car->m_controlFlags & 2) == 2) {
		car->m_drive = 0.0f;
	}
	else {
		// slowness * 10000 + 10000 as retail; VC6 factored it into
		// (slowness + 1) * 10000, which rounds differently.
		LegoFloat maximum = KeepFloatOrder(slowness * 10000.0f) + 10000.0f;
		car->m_maxDrive = maximum;
		LegoFloat limit = (car->m_boost + 1.0f) * maximum;
		LegoFloat pedal = (LegoFloat) ((buttons >> 2) & 1) * 0.1f + (LegoFloat) (buttons & 1) * -0.1f;
		LegoFloat boost = CarField<LegoFloat>(racer, 0x194);
		LegoFloat multiplier = car->m_speedScale + 1.0f;
		if (boost != 0.0f) {
			multiplier += boost + boost;
			car->m_driveFlags |= 4;
		}
		else {
			car->m_driveFlags &= ~4;
		}
		limit *= multiplier;
		LegoFloat step = car->m_driveRate * multiplier * pedal * limit;
		if ((car->m_drive > 0.0f && step < 0.0f) || (car->m_drive < 0.0f && step > 0.0f)) {
			car->m_drive = 0.0f;
		}
		LegoFloat throttle = step + car->m_drive;
		car->m_drive = throttle;
		if (pedal == 0.0f) {
			car->m_drive = throttle * 0.75f;
		}
		if (car->m_drive > limit) {
			car->m_drive = limit;
		}
		if (-limit > car->m_drive) {
			car->m_drive = -limit;
		}
		if (boost > 0.0f && car->m_drive != 0.0f) {
			AddNormalRacerLeanTime((LegoNormalRacer*) racer, NULL, delta);
		}
	}
	LegoFloat oldBoost = car->m_boost;
	car->m_boost = car->m_boost - 0.1f * delta;
	if (car->m_boost < 0.0f) {
		car->m_boost = 0.0f;
	}
	LegoFloat speedFraction = 1.0f;
	if (speed < 28.0f) {
		speedFraction = speed * 0.035714287f;
	}
	car->m_drive = (2.0f - speedFraction * car->m_racerGrip[1]) * car->m_drive * 0.5f;
	if ((car->m_controlFlags & 4) == 4) {
		car->m_brake = car->m_maxBrake;
	}
	else {
		car->m_brake = (LegoFloat) ((buttons >> 1) & 1) * car->m_maxBrake;
	}
	if (car->m_brake != 0.0f) {
		car->m_drive = 0.0f;
	}
	LegoFloat scale = CarField<LegoFloat>(car->m_racer, 0x128);
	car->m_drive = scale * car->m_drive;
	car->m_brake = scale * car->m_brake;
	LegoU32 changed = 1;
	if (car->m_drive == oldDrive) {
		changed = 0;
	}
	if (car->m_steering != oldSteering) {
		changed = 1;
	}
	if (oldBoost != car->m_boost) {
		changed = 1;
	}

	car->UpdateGroundContact();
	if (car->m_pitContactTime > 0.0f) {
		car->m_pitContactTime -= delta;
		if (car->m_pitContactTime < 0.0f) {
			car->m_pitContactTime = 0.0f;
		}
	}
	if (car->m_pitHumTime > 0.0f) {
		car->m_pitHumTime -= delta;
		if (!(car->m_pitHumTime > 0.0f)) {
			car->m_pitHumTime = 0.0f;
			StopSound(car->m_pitHumSound);
		}
		SetSoundGains(car->m_pitHumSound, c_pitHumGain / c_pitHumDuration * car->m_pitHumTime);
	}
	if (car->m_bumpTime > 0.0f) {
		car->m_bumpTime -= delta;
		if (car->m_bumpTime < 0.0f) {
			car->m_bumpTime = 0.0f;
		}
	}
	car->UpdateMaxWheelSpin();
	car->UpdateMaxRearSlip();
	// Retail also calls the empty function at 0x00479030 here.
	car->UpdateEffects(speed);
	racer = car->m_racer;
	if ((CarField<LegoU32>(racer, 0xd8) & 4) != 0 && car->m_wheelsOnGround != 0 &&
		CarField<LegoS16>(racer, 0xf4) != 100) {
		((LegoRacer*) racer)->m_rage.Reset();
		CarField<LegoU32>(car->m_racer, 0xd8) &= ~4;
	}
	return changed;
}

// Slot +0x24. While the racer is upside down (+0xd8 bit 2) the car is held
// to the ground along the wheels' contact normals instead of gravity; the
// bonus game uses its own gravity for player 0.
// Retail 0x00442f20 (inside the inventory entry at 0x004425a0).
static LegoU32 __fastcall ApplyLegoCarForces(GameObject* p_object, void*)
{
	LegoCar* car = (LegoCar*) p_object;
	GameObject* racer = car->m_racer;
	CarField<LegoS16>(racer, 0xf4) = 0;
	CarField<LegoFloat>(racer, 0xe8) = 1.0f;
	CarField<LegoFloat>(racer, 0xe4) = 1.0f;
	PhysicalLifecycleState* state = &car->m_physical;
	if ((CarField<LegoU32>(racer, 0xd8) & 4) != 0) {
		LegoFloat hold = CarField<LegoFloat>(racer, 0xfc);
		Vector3 normal;
		normal.m_x = 0.0f;
		normal.m_y = 1.0f;
		normal.m_z = 0.0f;
		LegoS32 contacts = 0;
		for (LegoS32 index = 0; index < 4; index++) {
			CarWheel* wheel = car->m_wheels[index];
			if (wheel->m_surfaceFrames != 0) {
				contacts++;
				normal.Add(&wheel->m_contactNormal);
			}
		}
		if (contacts == 0) {
			normal = CarField<Vector3>(racer, 0x104);
		}
		else if (contacts > 1) {
			normal.Normalize();
		}
		CarField<Vector3>(car->m_racer, 0x104) = normal;
		LegoFloat damping = g_physicalLifecycleScaledGravity;
		state->m_torque.m_x = damping * state->m_angularMomentum.m_x;
		state->m_torque.m_y = damping * state->m_angularMomentum.m_y;
		state->m_torque.m_z = damping * state->m_angularMomentum.m_z;
		state->m_force.m_x = damping * state->m_linearMomentum.m_x;
		state->m_force.m_y = damping * state->m_linearMomentum.m_y;
		state->m_force.m_z = damping * state->m_linearMomentum.m_z;
		LegoFloat gravity = g_physicalLifecycleGravity * state->m_mass;
		LegoFloat pull = gravity * hold;
		state->m_force.m_x += pull * normal.m_x;
		state->m_force.m_y += normal.m_y * pull;
		state->m_force.m_z += pull * normal.m_z;
		state->m_force.m_y += (1.0f - hold) * gravity;
		return 0;
	}
	if (g_gameController.m_state == 6 && CarField<LegoS32>(racer, 0x58) == 0) {
		LegoFloat damping = g_physicalLifecycleScaledGravity;
		state->m_torque.m_x = damping * state->m_angularMomentum.m_x;
		state->m_torque.m_y = damping * state->m_angularMomentum.m_y;
		state->m_torque.m_z = damping * state->m_angularMomentum.m_z;
		state->m_force.m_x = damping * state->m_linearMomentum.m_x;
		state->m_force.m_y = damping * state->m_linearMomentum.m_y;
		state->m_force.m_z = damping * state->m_linearMomentum.m_z;
		typedef LegoFloat(__fastcall * GetGravity)(GameObject*, void*);
		GameObject* bonus = g_gameController.m_bonusGameManager;
		LegoFloat bonusGravity = (*(GetGravity*) ((const LegoU8*) bonus->m_vtable + 0x74))(bonus, NULL);
		state->m_force.m_y += bonusGravity * state->m_mass;
		return 0;
	}
	return ApplyPhysicalLifecycleDampingAndGravity(state, NULL);
}

// Slot +0x20. A car with no throttle, every input released and almost no
// speed is stopped dead (flag 8) before it moves.
// Retail 0x004431a0 (inside the inventory entry at 0x004425a0).
static LegoU32 __fastcall MoveLegoCar(GameObject* p_object, void*)
{
	LegoCar* car = (LegoCar*) p_object;
	car->m_controlFlags &= ~8;
	PhysicalLifecycleState* state = &car->m_physical;
	if (car->m_drive == 0.0f && (car->m_wheelContacts & 0xf0) == 0xf0) {
		const Vector3* velocity = &state->m_linearVelocity;
		if (velocity->m_x * velocity->m_x + velocity->m_y * velocity->m_y + velocity->m_z * velocity->m_z < 0.15f) {
			Vector3 zero;
			zero.m_x = 0.0f;
			zero.m_y = 0.0f;
			zero.m_z = 0.0f;
			state->m_linearVelocity = zero;
			state->m_linearMomentum = zero;
			state->m_force = zero;
			state->m_torque = zero;
			state->m_angularMomentum = zero;
			state->m_worldAngularVelocity = zero;
			car->m_controlFlags |= 8;
		}
	}
	return IntegrateFoyerModelRenderMotion(car, NULL);
}

// The parts of the car template below, kept as function-local statics.
// Their types have (empty) destructors: retail registers one with atexit for
// each part.
struct LegoCarBodyParameters : AtomPhysicsParameters {
	LegoCarBodyParameters(
		const Vector3& p_position,
		const Quaternion& p_orientation,
		LegoFloat p_contactFriction,
		LegoFloat p_contactResponse,
		LegoU32 p_propertyIndex
	)
		: AtomPhysicsParameters(p_position, p_orientation, p_contactFriction, p_contactResponse, p_propertyIndex)
	{
	}
	~LegoCarBodyParameters() {}
};

struct LegoCarPhysicalParameters : PhysicalLifecycleParameters {
	LegoCarPhysicalParameters(const AtomPhysicsParameters& p_body, LegoFloat p_mass, const Vector3& p_inertia)
		: PhysicalLifecycleParameters(p_body, p_mass, p_inertia)
	{
	}
	~LegoCarPhysicalParameters() {}
};

// Three handling values the car reads through LegoCarTemplate::m_tuning.
struct LegoCarTuning {
	LegoCarTuning(LegoFloat p_first, LegoFloat p_second, LegoFloat p_third)
	{
		m_values[0] = p_first;
		m_values[1] = p_second;
		m_values[2] = p_third;
	}
	~LegoCarTuning() {}

	LegoFloat m_values[3];
};

// PS2 cLegoCar::CreateALegoCar: builds the car template (retail keeps it and
// its parts as function-local statics, guard 0x0056e290) and creates a
// "cLegoCar". As in retail the start position is taken from the first call
// only.
// STUB: LEGORACERS2 0x00443360
GameObject* LegoCar::CreateALegoCar(GameObject* p_racer, const LegoChar* p_name, const Vector3* p_position)
{
	// Retail 0x0056d4f8.
	static LegoCarBodyParameters body =
		LegoCarBodyParameters(*p_position, QuaternionValue(Vector3Value(0.0f, 0.0f, 0.0f), 1.0f), 0.05f, 0.0f, 0);
	// Retail 0x0056e258.
	static LegoCarPhysicalParameters physical =
		LegoCarPhysicalParameters(body, 1000.0f, Vector3Value(0.001f, 0.001f, 0.001f));
	// Retail 0x0056d370.
	static CarBaseTemplate model = CarBaseTemplate(
		FoyerModelRenderTemplate(
			GameObjectTemplate(0, "NoName", ""),
			physical,
			"game data\\objects\\bricks\\arctic\\Chassis\\arctic buggy chassis.MD2"
		),
		10000.0f,
		1.0f,
		0.8f,
		1.0f,
		2000.0f
	);
	// Retail 0x0056d868.
	static LegoCarTuning tuning = LegoCarTuning(2.4f, 2.4f, 0.7f);
	// Retail 0x0056d758.
	static LegoCarTemplate car = LegoCarTemplate(model, p_racer, NULL, tuning.m_values);

	GameControllerItemBlock* configuration = (GameControllerItemBlock*) ((LegoU8*) g_gameControllerSession +
																		  CarField<LegoS32>(p_racer, 0x58) * 0x344 +
																		  0x6c);
	model.m_model.m_base.m_first = CharBuffer24(p_name);
	car.m_model.m_base.m_first = CharBuffer24(p_name);
	model.m_maxDrive = 10000.0f;
	car.m_configuration = configuration;
	car.m_racer = p_racer;
	return g_gameObjectFactoryRegistry
		.ObjectFactory(CharBuffer24("cLegoCar").m_data, sizeof(LegoCarTemplate), (GameObjectTemplate*) &car, TRUE);
}

// Slot +0x04: the car sits at the racer's offset (+0x130) and turn (+0x13c)
// within the parent's transform.
// Retail 0x004436e0 (inside the inventory entry at 0x00443360).
static void __fastcall ApplyLegoCarChildTransform(GameObject* p_object, void*, LegoU32 p_position, LegoU32 p_rotation)
{
	LegoCar* car = (LegoCar*) p_object;
	GameObject* racer = car->m_racer;
	Vector3 position = *(const Vector3*) p_position;
	position.Add(&CarField<Vector3>(racer, 0x130));
	Quaternion rotation = *(const Quaternion*) p_rotation;
	rotation.MultiplyRight(&CarField<Quaternion>(racer, 0x13c));
	car->GameObject::ApplyChildTransform(&position.m_x, &rotation.m_x);
}

// Pushes the car along its forward axis.
// STUB: LEGORACERS2 0x00443790
void LegoCar::ApplyForwardImpulse(LegoFloat p_strength)
{
	LegoFloat impulse = 25.0f * p_strength * m_physical.m_mass;
	Matrix3 rotation = *StateRotation(&m_physical);
	m_physical.m_linearMomentum.m_x += rotation.m_values[0][2] * impulse;
	m_physical.m_linearMomentum.m_y += rotation.m_values[1][2] * impulse;
	m_physical.m_linearMomentum.m_z += rotation.m_values[2][2] * impulse;
}

// STUB: LEGORACERS2 0x00443830
void LegoCar::GetRearWheelsCentre(Vector3* p_result)
{
	*p_result = *ObjectPosition(m_wheels[2]);
	const Vector3* other = ObjectPosition(m_wheels[3]);
	p_result->m_x = (other->m_x + p_result->m_x) * 0.5f;
	p_result->m_y = (other->m_y + p_result->m_y) * 0.5f;
	p_result->m_z = (other->m_z + p_result->m_z) * 0.5f;
}

// The rear wheels' attach points (+0xd4) on the car, averaged.
// STUB: LEGORACERS2 0x004438b0
void LegoCar::GetRearWheelsLocalCentre(Vector3* p_result)
{
	*p_result = CarField<Vector3>(m_wheels[2], 0xd4);
	Vector3 other = CarField<Vector3>(m_wheels[3], 0xd4);
	p_result->m_x = (other.m_x + p_result->m_x) * 0.5f;
	p_result->m_y = (other.m_y + p_result->m_y) * 0.5f;
	p_result->m_z = (other.m_z + p_result->m_z) * 0.5f;
}

// Adds how far the rear axle would move if the car took p_orientation on
// top of its own.
// STUB: LEGORACERS2 0x00443930
void LegoCar::AddRearAxleOffset(Vector3* p_result, const Quaternion* p_orientation)
{
	Vector3 local;
	GetRearWheelsLocalCentre(&local);
	Matrix3 turn;
	turn.FUN_004a4d30(&p_orientation->m_x);
	local.FUN_004a4e00(&turn);
	Matrix3 rotation;
	rotation.FUN_004a4d30(&StateOrientation(&m_physical)->m_x);
	local.FUN_004a4e00(&rotation);
	Vector3 centre;
	GetRearWheelsCentre(&centre);
	const Vector3* position = StatePosition(&m_physical);
	centre.m_x = centre.m_x - position->m_x - local.m_x;
	centre.m_y = centre.m_y - position->m_y - local.m_y;
	centre.m_z = centre.m_z - position->m_z - local.m_z;
	p_result->m_x += centre.m_x;
	p_result->m_y += centre.m_y;
	p_result->m_z += centre.m_z;
}

// Slot +0x3c: hands what the car touched on to its racer; a pit surface
// starts the pit hum and repairs.
// STUB: LEGORACERS2 0x004439f0
void __fastcall ProcessLegoCarMessage(GameObject* p_object, void*, LegoU32 p_name, LegoU32 p_value)
{
	LegoCar* car = (LegoCar*) p_object;
	const LegoChar* name = (const LegoChar*) p_name;
	if (SameMessage(name, &g_hitPickupEventName)) {
		SendRacerMessage(car->m_racer, &g_hitPickupEventName, p_value);
		return;
	}
	if (SameMessage(name, &g_hitRacerEventName)) {
		SendRacerMessage(car->m_racer, &g_hitRacerEventName, p_value);
		return;
	}
	if (SameMessage(name, &g_hitGoldenBrickEventName)) {
		SendRacerMessage(car->m_racer, &g_hitGoldenBrickEventName, p_value);
		return;
	}
	if (SameMessage(name, &g_hitBonusVortexEventName)) {
		SendRacerMessage(car->m_racer, &g_hitBonusVortexEventName, p_value);
		return;
	}
	if (SameMessage(name, &g_hitByCorkScrewEventName)) {
		SendRacerMessage(car->m_racer, &g_hitByCorkScrewEventName, p_value);
	}
	if (SameMessage(name, &g_hitBySlizerEventName)) {
		SendRacerMessage(car->m_racer, &g_hitBySlizerEventName, p_value);
	}
	if (SameMessage(name, &g_hitByBloodhoundEventName)) {
		SendRacerMessage(car->m_racer, &g_hitByBloodhoundEventName, p_value);
	}
	if (SameMessage(name, &g_hitBonusPickupEventName)) {
		SendRacerMessage(car->m_racer, &g_hitBonusPickupEventName, p_value);
	}
	if (SameMessage(name, &g_hitIceSpikeEventName)) {
		SendRacerMessage(car->m_racer, &g_hitIceSpikeEventName, p_value);
	}
	if (SameMessage(name, &g_pitSurfaceContactEventName)) {
		car->StartPitHum(*(const LegoFloat*) p_value);
	}
}

// Slot +0x44 (PS2 cLegoRacer::ProcessNormalRacerCamera through the car):
// eases the camera distance towards 5 (8 while boosting) times the car's
// size and runs the racer's follow camera.
// Retail 0x00443c00 (inside the inventory entry at 0x004439f0).
static LegoU32 __fastcall UpdateLegoCarCamera(GameObject* p_object, void*, LegoU32 p_camera, LegoU32 p_updated)
{
	LegoCar* car = (LegoCar*) p_object;
	LegoFloat factor = 5.0f;
	if ((car->m_driveFlags & 4) != 0) {
		factor = 8.0f;
	}
	LegoFloat height = car->m_cameraDistanceTarget;
	LegoFloat target = factor * height;
	if (target > car->m_cameraDistance) {
		car->m_cameraDistance += g_currentSimulationStep * 10.0f;
		if (car->m_cameraDistance > target) {
			car->m_cameraDistance = target;
		}
	}
	else if (target < car->m_cameraDistance) {
		car->m_cameraDistance -= g_currentSimulationStep * 3.0f;
		if (car->m_cameraDistance < target) {
			car->m_cameraDistance = target;
		}
	}
	LegoRacerProcessNormalRacerCamera(
		car->m_racer,
		NULL,
		(GameObject*) p_camera,
		(LegoU32*) p_updated,
		car->m_cameraDistance,
		height
	);
	return 1;
}

// Tilts the car towards the ground while it has fewer than four wheels
// down: with two or three along their contact normals, with fewer back
// upright facing its direction of travel. m_groundState counts frames in
// each state (0 airborne, 1 two or more wheels down: retail uses 1 for both
// the four-wheel and the partial case).
// STUB: LEGORACERS2 0x00443cd0
void LegoCar::UpdateGroundContact()
{
	if ((CarField<LegoU32>(m_racer, 0xd8) & 4) != 0) {
		return;
	}
	LegoS32 contacts = 0;
	Vector3 normal;
	normal.m_x = 0.0f;
	normal.m_y = 0.0f;
	normal.m_z = 0.0f;
	for (LegoS32 index = 0; index < 4; index++) {
		CarWheel* wheel = m_wheels[index];
		if (wheel->m_groundObject != NULL) {
			contacts++;
			Vector3 contactNormal = wheel->m_contactNormal;
			normal.m_x += contactNormal.m_x;
			normal.m_y += contactNormal.m_y;
			normal.m_z += contactNormal.m_z;
		}
	}
	PhysicalLifecycleState* state = &m_physical;
	m_wheelsOnGround = contacts;
	const Matrix3* rotation = StateRotation(state);
	Vector3 zero = {0.0f, 0.0f, 0.0f};
	Vector3 forward;
	forward.m_x = rotation->m_values[0][2];
	forward.m_y = rotation->m_values[1][2];
	forward.m_z = rotation->m_values[2][2];
	Quaternion target;
	target.m_x = zero.m_x;
	target.m_y = zero.m_y;
	target.m_z = zero.m_z;
	target.m_w = 1.0f;
	Quaternion current = *StateOrientation(state);
	LegoBool32 reversing = FALSE;
	Vector3 direction = forward;
	Vector3 velocity = m_physical.m_linearVelocity;
	if (velocity.m_z * forward.m_z + velocity.m_y * forward.m_y + velocity.m_x * forward.m_x < 0.0f) {
		reversing = TRUE;
	}
	Vector3 up;
	up.m_x = 0.0f;
	up.m_y = 1.0f;
	up.m_z = 0.0f;
	if (contacts == 4) {
		if (m_groundState == 1) {
			m_groundStateFrames++;
		}
		else {
			m_groundState = 1;
			m_groundStateFrames = 0;
		}
		return;
	}
	m_physical.m_angularMomentum.m_x *= 0.8f;
	m_physical.m_angularMomentum.m_y *= 0.8f;
	m_physical.m_angularMomentum.m_z *= 0.8f;
	m_physical.m_worldAngularVelocity.m_x *= 0.8f;
	m_physical.m_worldAngularVelocity.m_y *= 0.8f;
	m_physical.m_worldAngularVelocity.m_z *= 0.8f;
	m_physical.m_torque.m_x *= 0.8f;
	m_physical.m_torque.m_y *= 0.8f;
	m_physical.m_torque.m_z *= 0.8f;
	if (contacts < 2) {
		if (m_groundState == -1) {
			return;
		}
		if (m_groundState == 0) {
			m_groundStateFrames++;
			direction = m_uprightAxis;
		}
		else {
			m_groundState = 0;
			m_groundStateFrames = 0;
			m_groundOrientation = current;
			direction.m_x = velocity.m_x;
			direction.m_y = 0.0f;
			direction.m_z = velocity.m_z;
			if (direction.m_x == 0.0f && direction.m_z == 0.0f) {
				direction.m_x = forward.m_x;
				direction.m_y = 0.0f;
				direction.m_z = forward.m_z;
			}
			if (reversing) {
				direction.m_x *= -1.0f;
				direction.m_y = 0.0f;
				direction.m_z *= -1.0f;
			}
			m_uprightAxis = direction;
		}
		GameObject* racer = m_racer;
		if ((CarField<LegoU32>(racer, 0xd8) & 4) != 0) {
			up = CarField<Vector3>(racer, 0x104);
		}
		else if (g_gameControllerSession->m_unk0x48 != 0) {
			Vector3 position = *StatePosition(state);
			Vector3 surface;
			Vector3 surfaceNormal;
			if (((Terrain*) g_gameControllerSession->m_unk0x48)->ProjectToSurface(&position, &surface, &surfaceNormal)) {
				up = surfaceNormal;
			}
		}
		Vector3 origin;
		origin.m_x = 0.0f;
		origin.m_y = 0.0f;
		origin.m_z = 0.0f;
		target.LookAt(&direction, &origin, &up, 0);
		LegoFloat upright = up.m_z * rotation->m_values[2][1] + up.m_y * rotation->m_values[1][1] +
							up.m_x * rotation->m_values[0][1];
		if (upright < 0.0f) {
			upright = 0.0f;
		}
		current.Interpolate(&target, &current, (1.0f - upright) * 0.08f);
		SetStateOrientation(state, &current);
		return;
	}

	if (m_groundState == 1) {
		m_groundStateFrames++;
	}
	else {
		m_groundState = 1;
		m_groundStateFrames = 0;
	}
	if (forward.m_z * velocity.m_z + forward.m_y * velocity.m_y + forward.m_x * velocity.m_x < 0.3f) {
		return;
	}
	// (x * x + z * z) + y * y, retail's grouping (VC6 regroups the sum).
	LegoFloat lengthSquared = KeepFloatOrder(normal.m_x * normal.m_x + normal.m_z * normal.m_z) + normal.m_y * normal.m_y;
	LegoFloat length = (LegoFloat) sqrt(lengthSquared);
	if (length < 0.01f) {
		return;
	}
	LegoFloat inverse = 1.0f / length;
	normal.m_x *= inverse;
	normal.m_y *= inverse;
	normal.m_z *= inverse;
	Vector3 origin;
	origin.m_x = 0.0f;
	origin.m_y = 0.0f;
	origin.m_z = 0.0f;
	target.LookAt(&forward, &origin, &normal, 0);
	current.Interpolate(&target, &current, 0.08f);
	SetStateOrientation(state, &current);
}

// The fastest wheel spin, at least 12 (the engine's idle).
// STUB: LEGORACERS2 0x00444280
void LegoCar::UpdateMaxWheelSpin()
{
	if (m_unk0x204 != 0) {
		m_maxWheelSpin = 0.0f;
		return;
	}
	LegoFloat maximum = 0.0f;
	for (LegoS32 index = 0; index < 4; index++) {
		LegoFloat spin = AbsoluteFloat(m_wheels[index]->m_spinSpeed);
		if (spin < 12.0f) {
			spin = 12.0f;
		}
		if (spin > maximum) {
			maximum = spin;
		}
	}
	m_maxWheelSpin = maximum;
}

// The larger slip of the two rear wheels (drives the skid sound).
// FUNCTION: LEGORACERS2 0x00444310
void LegoCar::UpdateMaxRearSlip()
{
	if (m_unk0x204 != 0) {
		m_maxRearSlip = 0.0f;
		return;
	}
	LegoFloat maximum = 0.0f;
	for (LegoS32 index = 2; index < 4; index++) {
		LegoFloat slip = m_wheels[index]->m_slipSpeed;
		if (slip > maximum) {
			maximum = slip;
		}
	}
	m_maxRearSlip = maximum;
}

static inline void HideAndDetach(GameObject* p_object)
{
	HideGameObject(p_object);
	if ((p_object->m_flags & 2) != 2) {
		p_object->m_flags |= 2;
	}
	if ((p_object->m_flags & 4) != 4) {
		p_object->m_flags |= 4;
	}
	DetachCollisionProxy(ObjectCollisionProxy(p_object));
}

// Hides the car and its wheels, takes them out of the collision world and
// silences them.
// STUB: LEGORACERS2 0x00444370
void LegoCar::DisableCollisions()
{
	HideAndDetach(this);
	for (LegoS32 index = 0; index < 4; index++) {
		HideAndDetach(m_wheels[index]);
	}
	StopSounds();
}

// Shows the car and its wheels again (hover chassis keep their wheels
// hidden), puts them back in the collision world at the racer's position
// and stuns the car for four simulation steps.
// STUB: LEGORACERS2 0x00444440
void LegoCar::EnableCollisions()
{
	ShowGameObject(this);
	if ((m_flags & 2) != 0) {
		m_flags &= ~2;
	}
	if ((m_flags & 4) != 0) {
		m_flags &= ~4;
	}
	AttachCollisionProxy(ObjectCollisionProxy(this));
	for (LegoS32 index = 0; index < 4; index++) {
		GameObject* wheel = m_wheels[index];
		if (m_layout->m_kind <= 8) {
			ShowGameObject(wheel);
		}
		if ((wheel->m_flags & 2) != 0) {
			wheel->m_flags &= ~2;
		}
		if ((wheel->m_flags & 4) != 0) {
			wheel->m_flags &= ~4;
		}
		AttachCollisionProxy(ObjectCollisionProxy(wheel));
	}
	typedef const void*(__fastcall * GetTransform)(GameObject*, void*);
	const LegoU8* racerSlots = (const LegoU8*) m_racer->m_vtable;
	SetStateOrientation(&m_physical, (const Quaternion*) (*(GetTransform*) (racerSlots + 0x58))(m_racer, NULL));
	racerSlots = (const LegoU8*) m_racer->m_vtable;
	SetStatePosition(&m_physical, (const Vector3*) (*(GetTransform*) (racerSlots + 0x54))(m_racer, NULL));
	DecompThiscallVoid(&g_legoCarDispatch.m_setStallTime, this, g_simulationStepSeconds * 4.0f);
}

// Takes damage off the chassis itself; at zero every brick falls off with
// the "ChassisBroken" sound.
// FUNCTION: LEGORACERS2 0x00444530
void LegoCar::DamageChassis(LegoFloat p_amount)
{
	m_health -= p_amount;
	if (!(m_health > 0.0f)) {
		m_health = 0.0f;
		m_brickManager->DetachAllBricks(5.0f);
		PlaySound(m_brokenSound);
	}
}

// FUNCTION: LEGORACERS2 0x00444580
void LegoCar::AddHealth(LegoFloat p_amount)
{
	m_health += p_amount;
}

// Full health; every loose brick flies back in, 0.3 s apart.
// FUNCTION: LEGORACERS2 0x004445a0
void LegoCar::RestoreAllBricks()
{
	LegoFloat time = 3.0f;
	m_health = m_maxHealth;
	LegoBool32 more;
	do {
		more = m_brickManager->ReattachLastBrick(time);
		time += 0.3f;
	} while (more);
}

// "PIT SURFACE CONTACT": the pit hum plays while the car stays in the pits
// and the car repairs by p_amount every 0.1 s.
// FUNCTION: LEGORACERS2 0x004445e0
void LegoCar::StartPitHum(LegoFloat p_amount)
{
	if (m_pitHumTime == 0.0f) {
		PlaySound(m_pitHumSound);
	}
	m_pitHumTime = c_pitHumDuration;
	if (m_pitContactTime == 0.0f) {
		m_pitContactTime = 0.1f;
		m_pitRepairRate = p_amount;
		Repair(p_amount);
	}
}

// Adds health; the chassis is repaired first, then bricks fly back in, one
// per m_healthPerBrick, 0.1 s apart.
// FUNCTION: LEGORACERS2 0x00444650
void LegoCar::Repair(LegoFloat p_amount)
{
	if (m_health == m_maxHealth) {
		return;
	}
	if (m_health < m_chassisHealth) {
		LegoFloat chassis = p_amount;
		if (p_amount + m_health > m_chassisHealth) {
			chassis = m_chassisHealth - m_health;
		}
		AddHealth(chassis);
		p_amount -= chassis;
	}
	if (p_amount == 0.0f) {
		return;
	}
	LegoFloat start = m_health;
	LegoFloat health = start + p_amount;
	if (health > m_maxHealth) {
		health = m_maxHealth;
	}
	LegoFloat current = start - m_chassisHealth;
	LegoFloat goal = health - m_chassisHealth;
	LegoFloat threshold = (LegoFloat) m_brickManager->m_attachedCount * m_healthPerBrick;
	LegoFloat delay = 3.0f;
	while (current != goal) {
		LegoFloat step = goal - current;
		if (step > m_healthPerBrick) {
			step = m_healthPerBrick;
		}
		current += step;
		if (current > threshold) {
			m_brickManager->ReattachLastBrick(delay);
			threshold += m_healthPerBrick;
			delay += 0.1f;
		}
	}
	m_health = health;
}

// Takes damage: bricks fall off first, one per m_healthPerBrick; what is
// left over damages the chassis. Not while being repaired in the pits.
// FUNCTION: LEGORACERS2 0x004447f0
void LegoCar::Damage(LegoFloat p_amount)
{
	if (!(m_health > 0.0f)) {
		return;
	}
	if (m_pitContactTime != 0) {
		return;
	}
	LegoFloat health = m_health - p_amount;
	LegoFloat chassis = 0.0f;
	if (!(m_health < m_chassisHealth)) {
		LegoFloat current;
		if (health < m_chassisHealth) {
			chassis = m_chassisHealth - health;
			health = m_chassisHealth;
		}
		current = m_health - m_chassisHealth;
		LegoFloat goal = health - m_chassisHealth;
		LegoFloat threshold = (LegoFloat) (m_brickManager->m_attachedCount - 1) * m_healthPerBrick;
		if (current != goal) {
			do {
				LegoFloat step = current - goal;
				if (step > m_healthPerBrick) {
					step = m_healthPerBrick;
				}
				current -= step;
				if (!(current > threshold)) {
					m_brickManager->DetachFirstBrick(5.0f);
					threshold -= m_healthPerBrick;
				}
			} while (current != goal);
		}
		m_health = health;
	}
	else {
		chassis = p_amount;
	}
	if (chassis != 0) {
		DamageChassis(chassis);
	}
}

// Knocks the bricks off and lets them fly back in.
// FUNCTION: LEGORACERS2 0x00444960
void LegoCar::RepairChassisDamage()
{
	if (m_health < m_chassisHealth) {
		return;
	}
	LegoFloat amount = m_health - m_chassisHealth;
	Damage(amount);
	Repair(amount);
}

// Physical-state slot +0x4c: stops the car, its wheels and the boost.
// FUNCTION: LEGORACERS2 0x004449a0
void __fastcall ClearLegoCarMotion(PhysicalLifecycleState* p_state, void*)
{
	DecompThiscallFunctionVoid(&ClearCarMotion, p_state);
	LegoCar* car = CarFromState(p_state);
	for (LegoS32 index = 0; index < 4; index++) {
		ClearObjectMotion(car->m_wheels[index]);
	}
	car->m_boost = 0.0f;
}

// Slot +0x54 (cCar's 0x004c7ca0 only sets the time): also stops the car.
// Retail 0x004449e0 (inside the inventory entry at 0x004449a0).
static void __fastcall SetLegoCarStunTime(GameObject* p_object, void*, LegoFloat p_time)
{
	LegoCar* car = (LegoCar*) p_object;
	car->m_stallTime = p_time;
	ClearStateMotion(&car->m_physical);
}

// Physical-state slot +0x3c: the contact impulse shrinks with the car's
// size; a hard hit by a moving body knocks a brick off, and a hard bump
// sets the bump that the racer's handling reads, or (bonus game) tells
// the other racer or the bonus game.
// Retail 0x00444a00 (inside the inventory entry at 0x004449a0).
static void __fastcall RespondToLegoCarContact(
	PhysicalLifecycleState* p_state,
	void*,
	CollisionContact* p_contact,
	LegoFloat* p_response
)
{
	LegoCar* car = CarFromState(p_state);
	PhysicalLifecycleState* other = (PhysicalLifecycleState*) p_contact->m_first;
	if (p_contact->m_first == *(GameLifecycleComponent**) ((LegoU8*) p_state - 4)) {
		other = (PhysicalLifecycleState*) p_contact->m_second;
	}
	LegoFloat scale = 1.0f / car->m_shellManager->m_radius;
	if (scale > 1.0f) {
		scale = 1.0f;
	}
	else if (scale < 0.2f) {
		scale = 0.2f;
	}
	for (LegoS32 index = 5; index < 11; index++) {
		p_response[index] *= scale;
	}
	LegoFloat share = 1.0f;
	if (IsStateActive(other)) {
		LegoFloat otherMass = other->m_mass;
		LegoFloat total = car->m_physical.m_mass + otherMass;
		if (total > 0.1f) {
			share = otherMass / total;
		}
	}
	LegoFloat impact = (LegoFloat) sqrt(p_contact->m_relativeVelocity.Dot(&p_contact->m_relativeVelocity)) * share;
	GameObject* racer = car->m_racer;
	if (CarField<LegoS32>(racer, 0x1b4) != -1 && IsStateActive(other) && impact > 20.0f) {
		((LegoRacer*) racer)->ActivateShield(5.0f);
	}
	LegoU32 gameState = g_gameController.m_state;
	if (gameState != 6 && impact < 20.0f) {
		return;
	}
	if (gameState == 3) {
		return;
	}
	if (car->m_bumpTime != 0.0f) {
		return;
	}
	Vector3 normal = p_contact->m_normal;
	Vector3 velocity = car->m_physical.m_linearVelocity;
	LegoFloat speed = (LegoFloat) sqrt(velocity.m_x * velocity.m_x + velocity.m_y * velocity.m_y + velocity.m_z * velocity.m_z);
	if (speed < 0.001f) {
		return;
	}
	normal.Normalize();
	LegoFloat inverse = 1.0f / speed;
	velocity.m_x *= inverse;
	velocity.m_y *= inverse;
	velocity.m_z *= inverse;
	LegoFloat closing = (normal.m_z * velocity.m_z + normal.m_y * velocity.m_y + velocity.m_x * normal.m_x) * impact * -1.0f;
	LegoBool32 againstBody = FALSE;
	if (!IsStateActive(other)) {
		if (closing < 20.0f) {
			return;
		}
		impact = closing;
	}
	else {
		if (gameState != 6 && impact < 30.0f) {
			return;
		}
		againstBody = TRUE;
	}
	if (gameState == 6) {
		if (CarField<LegoS32>(car->m_racer, 0x68) != 1) {
			return;
		}
		if (againstBody) {
			GameObject* owner = other->m_base.m_owner;
			DecompThiscallVoid(&owner->m_vtable->m_action0x3c, owner, (LegoU32) &g_hitRacerEventName, (LegoU32) 0);
			return;
		}
		typedef void(__fastcall * BonusImpact)(GameObject*, void*, LegoFloat);
		GameObject* bonus = g_gameController.m_bonusGameManager;
		(*(BonusImpact*) ((const LegoU8*) bonus->m_vtable + 0x70))(bonus, NULL, impact);
		return;
	}
	LegoS32 mode = g_gameControllerSession->m_mode;
	if (mode == 5) {
		return;
	}
	LegoFloat strength = 1.0f / 20.0f * impact;
	if (mode == 6 || mode == 7) {
		strength *= 1.0f - car->m_unk0x220 * 0.9f;
	}
	car->m_bumpStrength = strength;
	car->m_bumpTime = 0.2f;
	car->m_bumpDirection = p_contact->m_normal;
}

// Physical-state slot +0x34: "HIT A RACER" to whatever the car touched.
// Retail 0x00444d30 (inside the inventory entry at 0x004449a0).
static LegoU32 __fastcall SendLegoCarRacerContact(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact)
{
	LegoCar* car = CarFromState(p_state);
	GameObject* owner = p_contact->m_first->m_owner;
	if (owner == car) {
		owner = p_contact->m_second->m_owner;
	}
	DecompThiscallVoid(&owner->m_vtable->m_action0x3c, owner, (LegoU32) &g_hitRacerEventName, (LegoU32) car->m_racer);
	return 0;
}

// STUB: LEGORACERS2 0x00444d70
LegoFloat LegoCar::GetGripScale()
{
	LegoFloat grip = (1.0f - CarField<LegoFloat>(m_racer, 0x110)) * *m_racerGrip + m_unk0x21c * 0.5f;
	if (grip > 1.2f) {
		grip = 1.2f;
	}
	return grip;
}

// Engine idle and rev pitches and volumes follow the fastest wheel; the
// skid follows the rear slip (not for chassis kind 13), the whoosh and
// boom the racer's boost (+0x194).
// STUB: LEGORACERS2 0x00444db0
void LegoCar::UpdateEngineSounds()
{
	LegoFloat revVolume = 0.8f;
	LegoFloat spin = m_maxWheelSpin;
	LegoFloat slip = m_maxRearSlip;
	LegoFloat skid = m_skidGain;
	LegoFloat rev = spin * 0.0125f;
	LegoFloat idleVolume = 0.8f - rev;
	LegoS32 kind = m_engineKind;
	LegoFloat revPitch;
	if (kind == 1 || kind == 2) {
		SetSoundPitch(m_idleSound, spin * 0.011764706f + 0.75f);
		revPitch = rev + 0.6f;
	}
	else if (kind == 0) {
		rev = spin * 0.011111111f;
		SetSoundPitch(m_idleSound, rev + 0.7f);
		revPitch = rev + 0.3f;
	}
	else if (kind == 6) {
		idleVolume = 0.0f;
		revVolume = m_startTime * 0.1f * 0.2f + spin * 0.016666668f;
		SetSoundPitch(m_idleSound, spin * 0.011764706f + 0.8f);
		revPitch = spin * 0.011111111f + 0.5f;
	}
	else {
		if (kind == 5) {
			idleVolume = m_startTime * 0.2f * 0.2f + spin * 0.005f;
			revVolume = m_startTime * 0.1f * 0.2f + spin * 0.0078125f;
		}
		SetSoundPitch(m_idleSound, spin * 0.011764706f + 0.8f);
		revPitch = rev + 0.5f;
	}
	SetSoundPitch(m_revSound, revPitch);
	SetSoundGains(m_idleSound, idleVolume);
	SetSoundGains(m_revSound, revVolume);
	PlaySound(m_idleSound);
	PlaySound(m_revSound);

	if (m_layout->m_kind != 13) {
		if (slip < 3.0f) {
			if (skid > 0.0f) {
				skid -= 0.2f;
			}
			else {
				StopSound(m_skidSound);
			}
		}
		else {
			if (skid < 0.6f) {
				skid += 0.1f;
			}
			else {
				skid = 0.6f;
			}
			SetSoundPitch(m_skidSound, (slip - 3.0f) * 0.0009765625f + 0.8f);
			SetSoundGains(m_skidSound, skid + 0.4f);
			PlaySound(m_skidSound);
		}
	}
	m_skidGain = skid;

	LegoFloat boost = CarField<LegoFloat>(m_racer, 0x194);
	if (boost > 0.0f) {
		if (m_whooshGain == 0.0f && boost > 0.25f) {
			PlaySound(m_boomSound);
		}
		m_whooshGain += 0.1f;
		if (m_whooshGain > 1.0f) {
			m_whooshGain = 1.0f;
		}
	}
	else {
		m_whooshGain -= 0.1f;
		if (m_whooshGain < 0.0f) {
			m_whooshGain = 0.0f;
		}
	}
	if (m_whooshGain > 0.0f) {
		PlaySound(m_whooshSound);
		SetSoundGains(m_whooshSound, m_whooshGain * 0.7f);
	}
	else {
		StopSound(m_whooshSound);
	}
}

// FUNCTION: LEGORACERS2 0x00445160
void LegoCar::StopSounds()
{
	StopSound(m_idleSound);
	StopSound(m_revSound);
	StopSound(m_skidSound);
	StopSound(m_whooshSound);
	StopSound(m_pitHumSound);
	m_skidGain = 0.0f;
}

// Every fourth movement step: plays the impact sound and rumble gathered by
// the contact handler, and drives the racer's force-feedback object
// (racer +0x1f0) from the boost, the front wheels' grip and the speed.
// STUB: LEGORACERS2 0x00445640
void LegoCar::UpdateEffects(LegoFloat p_speed)
{
	GameObject* racer = m_racer;
	const LegoFloat* grip = &CarField<LegoFloat>(racer, 0xe4);
	LegoFloat frontGrip = 0.0f;
	if (m_groundState == 0) {
		grip = NULL;
	}
	else {
		for (LegoS32 index = 0; index < 2; index++) {
			CarWheel* wheel = m_wheels[index];
			if (wheel != NULL && wheel->m_inContact == 1) {
				frontGrip += 0.5f;
			}
		}
	}
	LegoFloat steerFeel = 0.0f;
	LegoFloat roadFeel = 0.0f;
	if (grip != NULL) {
		steerFeel = frontGrip * grip[1];
		roadFeel = frontGrip * grip[0];
	}
	typedef void(__fastcall * FeedbackAction)(void*, void*);
	typedef void(__fastcall * FeedbackValue)(void*, void*, LegoFloat);
	typedef void(__fastcall * FeedbackPair)(void*, void*, LegoFloat, LegoFloat);
	if ((g_gameMovementSequence & 3) == 0) {
		if (m_impactSpeed > 0.0f) {
			LegoFloat strength = m_impactSpeed;
			void* feedback = CarField<void*>(racer, 0x1f0);
			if (feedback != NULL && !(strength < 5.0f)) {
				strength = (strength - 5.0f) * 0.022222223f;
				if (strength > 1.0f) {
					strength = 1.0f;
				}
				GameFloatRandom* random = &GetGameRandomState()->m_floatStreams[1];
				random->m_frame = random->m_frame * random->m_multiplier + random->m_increment;
				LegoU32 bits = (random->m_mantissaMask & random->m_frame) | random->m_state;
				if (*(LegoFloat*) &bits - 1.0f > 0.5f) {
					strength *= -1.0f;
				}
				void* rumble = CarField<void*>(racer, 0x1f0);
				(*(FeedbackValue*) (*(LegoU8**) rumble + 0x34))(rumble, NULL, strength);
			}
			if (m_impactSound != 0) {
				if (g_gameMovementSequence - m_lastImpactSequence > 3) {
					((CollisionSfxManager*) g_gameController.m_collisionSfxManager)
						->PlayImpact(m_impactSound, &m_physical.m_position, m_impactGain);
					m_lastImpactSequence = g_gameMovementSequence;
				}
				m_impactSound = 0;
			}
		}
		m_impactSpeed = 0.0f;
		m_impactGain = 0.0f;
	}
	racer = m_racer;
	void* feedback = CarField<void*>(racer, 0x1f0);
	if (feedback != NULL) {
		if (CarField<LegoFloat>(racer, 0x194) > 0.0f) {
			(*(FeedbackAction*) (*(LegoU8**) feedback + 0x54))(feedback, NULL);
			CarField<LegoU32>(racer, 0x1ec) = 0;
		}
		else if (CarField<LegoU32>(racer, 0x1ec) == 0) {
			(*(FeedbackPair*) (*(LegoU8**) feedback + 0x38))(feedback, NULL, 100.0f, 0.5f);
			CarField<LegoU32>(racer, 0x1ec) = 1;
		}
	}
	if ((g_gameMovementSequence & 3) != 0) {
		return;
	}
	feedback = CarField<void*>(m_racer, 0x1f0);
	if (feedback != NULL) {
		LegoFloat feel = steerFeel;
		if (feel < 0.2f) {
			feel = 0.2f;
		}
		LegoFloat value = (p_speed / feel - 100.0f) * -0.01010101f;
		if (value > 0.5f) {
			value = 0.5f;
		}
		else if (value < 0.0f) {
			value = 0.0f;
		}
		(*(FeedbackValue*) (*(LegoU8**) feedback + 0x30))(feedback, NULL, value);
	}
	if ((g_gameMovementSequence & 3) != 0) {
		return;
	}
	feedback = CarField<void*>(m_racer, 0x1f0);
	if (feedback != NULL) {
		LegoFloat feel = roadFeel;
		if (feel < 0.1f) {
			feel = 0.1f;
		}
		LegoFloat value = (feel * p_speed - 1.0f) * 0.05263158f;
		if (value > 1.0f) {
			value = 1.0f;
		}
		else if (value < 0.0f) {
			value = 0.0f;
		}
		(*(FeedbackValue*) (*(LegoU8**) feedback + 0x2c))(feedback, NULL, value);
	}
}

// Physical-state slot +0x10: gathers the impact for UpdateEffects (closing
// speed shared by mass with a moving body) and the surface's impact sound.
// Retail 0x00445990 (inside the inventory entry at 0x00445640).
void __fastcall HandleLegoCarImpact(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact)
{
	LegoCar* car = CarFromState(p_state);
	PhysicalLifecycleState* other = (PhysicalLifecycleState*) p_contact->m_second;
	if (p_contact->m_second == *(GameLifecycleComponent**) ((LegoU8*) p_state - 4)) {
		other = (PhysicalLifecycleState*) p_contact->m_first;
	}
	LegoFloat closing = -p_contact->m_normal.Dot(&p_contact->m_relativeVelocity);
	car->m_impactGain += closing;
	LegoFloat speed;
	if (IsStateActive(other)) {
		LegoFloat otherMass = other->m_mass;
		speed = otherMass / (car->m_physical.m_mass + otherMass) * closing;
	}
	else {
		speed = closing;
	}
	car->m_impactSpeed += speed;
	struct ContactMaterial {
		Vector3 m_values;
		LegoU32 m_color;
		LegoS16 m_kind;
		LegoU16 m_flags;
	} material;
	material.m_values.m_x = 1.0f;
	material.m_values.m_y = 0.0f;
	material.m_values.m_z = 0.0f;
	material.m_color = 0;
	material.m_kind = 0;
	material.m_flags = 2;
	typedef void(__fastcall * GetMaterial)(PhysicalLifecycleState*, void*, ContactMaterial*, const Vector3*, LegoFloat);
	(*(GetMaterial*) ((const LegoU8*) other->m_base.m_vtable + 0x0c))(
		other,
		NULL,
		&material,
		&car->m_physical.m_position,
		1.0f
	);
	if (material.m_kind > 0) {
		car->m_impactSound = material.m_kind;
	}
}

// Finds the binding's first texture record whose auxiliary resource is
// "TRACKS" and registers (1) or removes its animation.
// STUB: LEGORACERS2 0x00445a80
void LegoCar::RegisterTrackTextures(LegoU32 p_register, GameObjectModelBinding* p_binding)
{
	ModelResource* model = (ModelResource*) p_binding->m_model;
	for (LegoS32 group = 0; group < model->m_groupCount; group++) {
		const LegoU8* groupRecord = (const LegoU8*) model->m_groups + group * 0x14;
		LegoS32 count = *(const LegoS32*) (groupRecord + 8);
		const LegoU8* record = *(const LegoU8* const*) (groupRecord + 0x10);
		for (; count > 0; count--, record += 0x3c) {
			const LegoU8* resource =
				(const LegoU8*) g_displayRenderer->GetAuxiliaryResource(*(const LegoS16*) (record + 4));
			if (resource == NULL || strcmp((const LegoChar*) resource + 0x4c, "TRACKS") != 0) {
				continue;
			}
			if (p_register == 1) {
				g_gameController.RegisterTrackTextureAnimation(p_binding, this != NULL ? &m_physical : NULL, *(const LegoS16*) (record + 0x20));
			}
			else {
				g_gameController.UnregisterTrackTextureAnimation(p_binding);
			}
			return;
		}
	}
}

// Retail 0x00445ba0 (physical-state slot +0x2c; inside the inventory entry at 0x00445a80).
static LegoU32 __fastcall MoveLegoCarLifecycle(PhysicalLifecycleState* p_state, void*)
{
	return MoveLegoCar(CarFromState(p_state), NULL);
}

// Retail 0x00445bb0 (physical-state slot +0x30; inside the inventory entry at 0x00445a80).
static LegoU32 __fastcall ApplyLegoCarLifecycleForces(PhysicalLifecycleState* p_state, void*)
{
	return ApplyLegoCarForces(CarFromState(p_state), NULL);
}

// Retail 0x00445bc0 (physical-state slot +0x48; inside the inventory entry at 0x00445a80).
static GameObject* __fastcall DestroyLegoCarLifecycle(PhysicalLifecycleState* p_state, void*, LegoU32 p_flags)
{
	return DestroyLegoCar(CarFromState(p_state), NULL, p_flags);
}
