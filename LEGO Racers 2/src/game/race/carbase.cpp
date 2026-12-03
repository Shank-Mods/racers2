#include "game/race/carbase.h"

#include "audio/service/audioservice.h"
#include "core/application/application.h"
#include "core/strings/charbuffer128.h"
#include "core/strings/charbuffer24.h"
#include "frontend/preview/cardisplay.h"
#include "game/character/charactervisual.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "input/controller/inputcontrollermanager.h"
#include "math/floatabs.h"
#include "memory/memoryheap.h"
#include "physics/dynamics/wheelobject.h"
#include "scene/objects/foyertemplateinstance.h"

#include <math.h>
#include <new.h>
#include <string.h>

void ReleaseFoyerModelRenderBase(GameObject* p_object);
extern const GameObjectDispatchView g_characterVisualHeadDispatch;
extern const PhysicalLifecycleDispatch g_characterVisualHeadLifecycleDispatch;

// The car base ("cCar"). Each frame (slot +0x18) it reads its controller:
// the stick (byte 2) moves the steering at m_steeringRate towards
// +-m_maxSteering and lets it settle by half each frame when centred; the
// accelerate and reverse buttons (byte 1, bits 2 and 0) move the drive the
// same way (settling by a quarter); the brake button (bit 1) applies
// m_maxBrake and cancels the drive. While m_stallTime runs the car is held.

static LegoU32 __fastcall GetCarBaseSize(GameObject*, void*);
static void __fastcall SetCarStallTime(GameObject* p_object, void*, LegoFloat p_time);

// GLOBAL: LEGORACERS2 0x005366d0
extern const CarBaseDispatch g_carBaseDispatch = {
	{&DestroyCharacterVisualHead,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeCarBase,
	 &GameObjectBaseTrue,
	 (GameObjectDispatchView::ValueArgument) &UpdateCarBaseControls,
	 &CarDisplayModelRemove,
	 &IntegrateFoyerModelRenderMotion,
	 &ApplyFoyerModelRenderForces,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &DrawFoyerModelRenderObject,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GetFoyerTemplateObjectCategory,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 (GameObjectDispatchView::Update) &UpdateFoyerModelRenderRegion},
	&GetCarBaseSize,
	&SetCarStallTime
};

#define CAR_CALLBACK(p_function) ((void(__cdecl*)())(p_function))
// GLOBAL: LEGORACERS2 0x00536680
extern const PhysicalLifecycleDispatch g_carBaseLifecycleDispatch = {
	{CAR_CALLBACK(&IsLifecycleActive),
	 CAR_CALLBACK(&GetLifecycleParentValue),
	 CAR_CALLBACK(&GameObjectBaseZero), // 0x08 can sleep: 0x00403910, never
	 CAR_CALLBACK(&CarDisplayLifecycleCopyTargetData),
	 CAR_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 CAR_CALLBACK(&GetLifecyclePosition),
	 CAR_CALLBACK(&GetLifecycleRotation),
	 CAR_CALLBACK(&GetLifecycleOrientation),
	 CAR_CALLBACK(&SetLifecyclePosition),
	 CAR_CALLBACK(&SetLifecycleOrientation),
	 CAR_CALLBACK(&GetLifecycleParent),
	 CAR_CALLBACK(&IntegrateFoyerLifecycleMotion),
	 CAR_CALLBACK(&ApplyFoyerLifecycleForces),
	 CAR_CALLBACK(&GameObjectBaseZeroOneArgument),
	 CAR_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 CAR_CALLBACK(&GameObjectBaseNoOpTwoArguments),
	 CAR_CALLBACK(&CaptureLifecycleTransform),
	 CAR_CALLBACK(&GetCapturedLifecycleTransform),
	 CAR_CALLBACK(&DestroyCharacterVisualHeadLifecycle),
	 CAR_CALLBACK(&ClearCarMotion)}
};
#undef CAR_CALLBACK

// The four wheel positions of the debug car, in the car's space.
static const Vector3 g_carBaseDebugWheelOffsets[4] = {
	{0.7f, -0.28f, 1.07f},
	{-0.7f, -0.28f, 1.07f},
	{0.7f, -0.28f, -1.07f},
	{-0.7f, -0.28f, -1.07f}
};

// The factory. Outside development mode the car is also fitted with four
// "Rob's Mini" wheels at fixed offsets (front pair steering, rear pair
// driving and braking), all reporting contact on bit 0.
// Retail 0x004c7800 (factory slot +0x04; inside the inventory entry at 0x004c77e0).
static GameObject* __fastcall ConstructCarBase(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	GetApplication()->IsDevelopmentMode();
	void* storage = AllocateHeapMemory(sizeof(CarBase));
	CarBase* car;
	if (storage != NULL) {
		car = new (storage) CarBase(p_template);
	}
	else {
		car = NULL;
	}
	if (GetApplication()->IsDevelopmentMode()) {
		return car;
	}

	const FoyerModelRenderTemplate* source = (const FoyerModelRenderTemplate*) p_template;
	for (LegoU32 index = 0; index < 4; index++) {
		WheelObjectTemplate wheel;
		wheel.m_model.m_base.m_flags = 0;
		wheel.m_model.m_base.m_first = CharBuffer24("NoName");
		wheel.m_model.m_base.m_second = CharBuffer24("");
		PhysicalLifecycleParameters* physical = &wheel.m_model.m_physical;
		Matrix3 rotation;
		rotation.FUN_004a4d30(&source->m_physical.m_orientation.m_x);
		physical->m_position = g_carBaseDebugWheelOffsets[index];
		physical->m_position.FUN_004a4e00(&rotation);
		physical->m_position.m_x += source->m_physical.m_position.m_x;
		physical->m_position.m_y += source->m_physical.m_position.m_y;
		physical->m_position.m_z += source->m_physical.m_position.m_z;
		physical->m_orientation.m_x = 0.0f;
		physical->m_orientation.m_y = 0.0f;
		physical->m_orientation.m_z = 0.0f;
		physical->m_orientation.m_w = 1.0f;
		physical->m_contactFriction = 0.5f;
		physical->m_contactResponse = 0.5f;
		physical->m_propertyIndex = 0;
		physical->m_mass = 20.0f;
		physical->m_inertia.m_x = 1.0f;
		physical->m_inertia.m_y = 1.0f;
		physical->m_inertia.m_z = 1.0f;
		CharBuffer128 path("Game Data\\Objects\\Cars\\Rob's Mini\\Mini Wheel.md2");
		memcpy(wheel.m_model.m_path, &path, sizeof(wheel.m_model.m_path));
		wheel.m_model.m_childFlags = 0;
		wheel.m_radius = 0.375f;
		wheel.m_springRate = 50000.0f;
		wheel.m_damping = 7000.0f;
		wheel.m_restLength = 0.3f;
		wheel.m_contactHeightScale = 0.75f;
		wheel.m_grip = 2.5f;
		wheel.m_spinResponse = 0.02f;
		wheel.m_axisFlags = 1;
		wheel.m_suspensionAxis.m_x = 0.0f;
		wheel.m_suspensionAxis.m_y = 1.0f;
		wheel.m_suspensionAxis.m_z = 0.0f;
		wheel.m_axle.m_x = 1.0f;
		wheel.m_axle.m_y = 0.0f;
		wheel.m_axle.m_z = 0.0f;
		if (index < 2) {
			wheel.m_steeringScale = 1.0f;
			wheel.m_brakeScale = 0.0f;
			wheel.m_driveScale = 0.0f;
		}
		else {
			wheel.m_steeringScale = 0.0f;
			wheel.m_brakeScale = 1.0f;
			wheel.m_driveScale = 4.0f;
		}
		void* wheelStorage = AllocateHeapMemory(sizeof(WheelObject));
		WheelObject* object;
		if (wheelStorage != NULL) {
			object = new (wheelStorage) WheelObject((GameObjectTemplate*) &wheel);
		}
		else {
			object = NULL;
		}
		object->SetParent(car, 0);
	}
	return car;
}

// Called by LegoCar's constructor.
// STUB: LEGORACERS2 0x004c7c60
CarBase::CarBase(GameObjectTemplate* p_template) : GameObject(e_gameObjectClass9, p_template, (LegoU8*) this + 0x58)
{
	InitializeCharacterVisualHeadBase(this, p_template);
	m_vtable = &g_carBaseDispatch.m_base;
	*(const PhysicalLifecycleDispatch**) &m_physical = &g_carBaseLifecycleDispatch;
}

// Retail's car has no destructor of its own: the head's (slot +0x00 is
// DestroyCharacterVisualHead).
CarBase::~CarBase()
{
	m_vtable = &g_characterVisualHeadDispatch;
	*(const PhysicalLifecycleDispatch**) &m_physical = &g_characterVisualHeadLifecycleDispatch;
	ReleaseFoyerModelRenderBase(this);
}

// Retail 0x004c7c90 (slot +0x50; inside the inventory entry at 0x004c7c60).
static LegoU32 __fastcall GetCarBaseSize(GameObject*, void*)
{
	return sizeof(CarBase);
}

// Retail 0x004c7ca0 (slot +0x54; inside the inventory entry at 0x004c7c60).
static void __fastcall SetCarStallTime(GameObject* p_object, void*, LegoFloat p_time)
{
	((CarBase*) p_object)->m_stallTime = p_time;
}

// Slot +0x10.
// FUNCTION: LEGORACERS2 0x004c7cb0
void __fastcall InitializeCarBase(GameObject* p_object, void*)
{
	CarBase* car = (CarBase*) p_object;
	DecompThiscallFunctionVoid(&InitializeFoyerModelRenderObject, car);
	const CarBaseTemplate* record = (const CarBaseTemplate*) car->m_template;
	car->m_maxSteering = record->m_maxSteering;
	car->m_steeringRate = record->m_steeringRate;
	car->m_maxDrive = record->m_maxDrive;
	car->m_driveRate = record->m_driveRate;
	car->m_maxBrake = record->m_maxBrake;
	car->m_drive = 0.0f;
	car->m_steering = 0.0f;
	car->m_brake = 0.0f;
	car->m_stallTime = 0.0f;
	car->m_controlFlags = 0;
	car->m_wheelContacts = 0;
}

// Slot +0x18: returns whether the drive or the steering changed.
// Retail 0x004c7d20 (inside the inventory entry at 0x004c7cb0).
LegoU32 __fastcall UpdateCarBaseControls(GameObject* p_object, void*, LegoFloat p_step)
{
	CarBase* car = (CarBase*) p_object;
	LegoU32 changed = 0;
	if (car->m_stallTime > 0.0f) {
		car->m_stallTime -= p_step;
	}
	else {
		car->m_stallTime = 0.0f;
	}
	if (car->m_stallTime > 0.0f) {
		LegoFloat drive = car->m_drive;
		LegoFloat steering = car->m_steering;
		typedef void(__fastcall * ClearMotion)(PhysicalLifecycleState*, void*);
		((ClearMotion) ((const PhysicalLifecycleDispatch*) car->m_physical.m_base.m_vtable)->m_slots[19])(
			&car->m_physical,
			NULL
		);
		if (steering != 0.0f) {
			changed = 1;
		}
		else if (drive != 0.0f) {
			changed = 1;
		}
		return changed;
	}

	union {
		LegoU32 m_word;
		LegoU8 m_bytes[4];
	} input;
	input.m_bytes[2] = 0;
	input.m_bytes[3] = 0;
	input.m_bytes[0] = 0;
	input.m_bytes[1] = 0;
	LegoU8 buttons = 0;
	if ((car->m_controlFlags & 1) == 0) {
		g_inputControllerManager->GetControllerInputForOwner((LegoU32) car, &input.m_word, 0, 0);
		buttons = input.m_bytes[1];
	}

	LegoFloat stick = (LegoFloat) (LegoS8) input.m_bytes[2] * (1.0f / 127.0f);
	LegoFloat previousSteering = car->m_steering;
	LegoFloat steering = stick * car->m_steeringRate + car->m_steering;
	car->m_steering = steering;
	if (stick == 0.0f) {
		car->m_steering = steering * 0.5f;
	}
	if (car->m_steering > car->m_maxSteering) {
		car->m_steering = car->m_maxSteering;
	}
	if (-car->m_maxSteering > car->m_steering) {
		car->m_steering = -car->m_maxSteering;
	}

	LegoU32 flags = car->m_controlFlags;
	LegoFloat previousDrive = car->m_drive;
	if ((flags & 2) == 2) {
		car->m_drive = 0.0f;
	}
	else {
		LegoFloat pedal = (LegoFloat) ((buttons >> 2) & 1) * 0.1f + (LegoFloat) (buttons & 1) * -0.1f;
		LegoFloat drive = car->m_driveRate * car->m_maxDrive * pedal + car->m_drive;
		car->m_drive = drive;
		if (pedal == 0.0f) {
			car->m_drive = drive * 0.75f;
		}
		if (car->m_drive > car->m_maxDrive) {
			car->m_drive = car->m_maxDrive;
		}
		if (-car->m_maxDrive > car->m_drive) {
			car->m_drive = -car->m_maxDrive;
		}
	}
	if ((flags & 4) == 4) {
		car->m_brake = car->m_maxBrake;
	}
	else {
		car->m_brake = (LegoFloat) ((buttons >> 1) & 1) * car->m_maxBrake;
	}
	if (car->m_brake != 0.0f) {
		car->m_drive = 0.0f;
	}
	if (previousDrive != car->m_drive) {
		changed = 1;
	}
	if (car->m_steering != previousSteering) {
		changed = 1;
	}
	return changed;
}

// The drive torque for a wheel spinning at p_wheelSpin: the drive divided by
// the spin speed (at least 12), times the wheel's share.
// FUNCTION: LEGORACERS2 0x004c7fd0
LegoFloat CarBase::GetCarDrive(LegoFloat p_scale, LegoFloat p_wheelSpin)
{
	LegoFloat speed = AbsoluteFloat(p_wheelSpin);
	if (speed < 12.0f) {
		speed = 12.0f;
	}
	return m_drive / speed * p_scale;
}

// FUNCTION: LEGORACERS2 0x004c8010
LegoFloat CarBase::GetCarSteering(LegoFloat p_scale)
{
	return p_scale * m_steering;
}

// FUNCTION: LEGORACERS2 0x004c8020
LegoFloat CarBase::GetCarBrake(LegoFloat p_scale)
{
	return p_scale * m_brake;
}

// The debug horn (controller byte 1, bit 3) plays the car's "Bill" and
// "Frank" sounds; WheelObject knocks itself off the car when it is pressed.
// STUB: LEGORACERS2 0x004c8030
LegoBool32 CarBase::PollCarHornButton()
{
	union {
		LegoU32 m_word;
		LegoU8 m_bytes[4];
	} input;
	input.m_bytes[2] = 0;
	input.m_bytes[3] = 0;
	input.m_bytes[0] = 0;
	input.m_bytes[1] = 0;
	g_inputControllerManager->GetControllerInputForOwner((LegoU32) this, &input.m_word, 0, 0);
	if ((input.m_bytes[1] & 8) == 0) {
		return FALSE;
	}
	AudioService* audio = GetAudioService(1);
	CharBuffer24 first("Bill");
	AudioSourceRecord* source = DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) this, first.m_data);
	DecompThiscallVoid(&source->m_vtable->m_clearSourceFlag, source);
	audio = GetAudioService(1);
	CharBuffer24 second("Frank");
	source = DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) this, second.m_data);
	DecompThiscallVoid(&source->m_vtable->m_clearSourceFlag, source);
	return TRUE;
}

// Lifecycle slot +0x4c: stops the body and the drive.
// STUB: LEGORACERS2 0x004c80d0
void __fastcall ClearCarMotion(PhysicalLifecycleState* p_state, void*)
{
	DecompThiscallFunctionVoid(&ClearLifecycleMotion, p_state);
	((CarBase*) ((LegoU8*) p_state - offsetof(CarBase, m_physical)))->m_drive = 0.0f;
}

static const LegoChar* __fastcall GetCarBaseFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail table 0x00536670.
// GLOBAL: LEGORACERS2 0x00536670
static const GameObjectFactoryDispatch g_carBaseFactoryDispatch = {
	&GetCarBaseFactoryClassName,
	&ConstructCarBase,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct CarBaseFactoryRegistration : GameObjectFactoryEntry {
	CarBaseFactoryRegistration() : GameObjectFactoryEntry("cCar") { m_vtable = &g_carBaseFactoryDispatch; }
};

// Registered by the static initializer at 0x004c77e0.
// GLOBAL: LEGORACERS2 0x0067b648
static CarBaseFactoryRegistration g_carBaseFactoryRegistration;
