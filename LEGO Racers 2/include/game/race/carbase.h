#ifndef LR2_CARBASE_H
#define LR2_CARBASE_H

#include "game/objects/gamemanager.h"
#include "physics/dynamics/physicallifecycle.h"
#include "scene/objects/foyermodelrender.h"

#include <stddef.h>

// Construction record of a car: a physical model template followed by the
// control limits. Retail's are function-local statics; the type has an
// (empty) destructor, which retail registers with atexit.
struct CarBaseTemplate {
	CarBaseTemplate(
		const FoyerModelRenderTemplate& p_model,
		LegoFloat p_maxDrive,
		LegoFloat p_driveRate,
		LegoFloat p_maxSteering,
		LegoFloat p_steeringRate,
		LegoFloat p_maxBrake
	)
		: m_model(p_model), m_maxDrive(p_maxDrive), m_driveRate(p_driveRate), m_maxSteering(p_maxSteering),
		  m_steeringRate(p_steeringRate), m_maxBrake(p_maxBrake)
	{
	}
	~CarBaseTemplate() {}

	FoyerModelRenderTemplate m_model;
	LegoFloat m_maxDrive;     // 0xf0
	LegoFloat m_driveRate;    // 0xf4
	LegoFloat m_maxSteering;  // 0xf8
	LegoFloat m_steeringRate; // 0xfc
	LegoFloat m_maxBrake;     // 0x100
};
DECOMP_SIZE_ASSERT(CarBaseTemplate, 0x104);

// The car base ("cCar", type 9; PS2 Car), 0x1b8 bytes: a physical model object
// (the same base as a character head) that reads its controller into a drive,
// steering and brake value. Its wheels (WheelObject, or the racer's
// "Car x Wheel x") are children that read those values back through
// GetCarSteering, GetCarDrive and GetCarBrake, and report their ground
// contact in m_wheelContacts. LegoCar derives from it.
struct CarBase : GameObject {
	LegoFloat GetCarSteering(LegoFloat p_scale);
	LegoFloat GetCarDrive(LegoFloat p_scale, LegoFloat p_wheelSpin);
	LegoFloat GetCarBrake(LegoFloat p_scale);
	LegoBool32 PollCarHornButton();
	PhysicalLifecycleState m_physical;   // 0x058
	undefined m_unk0x180[0x18c - 0x180]; // 0x180, the model base
	LegoFloat m_drive;                   // 0x18c, +-m_maxDrive
	LegoFloat m_steering;                // 0x190, +-m_maxSteering
	LegoFloat m_brake;                   // 0x194, 0 or m_maxBrake
	LegoFloat m_maxSteering;             // 0x198, template +0xf8
	LegoFloat m_steeringRate;            // 0x19c, template +0xfc
	LegoFloat m_maxDrive;                // 0x1a0, template +0xf0
	LegoFloat m_driveRate;               // 0x1a4, template +0xf4
	LegoFloat m_maxBrake;                // 0x1a8, template +0x100
	// Bit 0: ignore the controller; bit 1: no drive; bit 2: brake held; bit 3
	// (read by the racer's wheels): no sideways grip.
	LegoU32 m_controlFlags;  // 0x1ac
	LegoFloat m_stallTime;   // 0x1b0, seconds the car is held still
	LegoU32 m_wheelContacts; // 0x1b4, one bit per wheel on the ground

	CarBase(GameObjectTemplate* p_template);
	~CarBase();
};
DECOMP_SIZE_ASSERT(CarBase, 0x1b8);
DECOMP_STATIC_ASSERT(offsetof(CarBase, m_physical) == 0x58);
DECOMP_STATIC_ASSERT(offsetof(CarBase, m_drive) == 0x18c);
DECOMP_STATIC_ASSERT(offsetof(CarBase, m_wheelContacts) == 0x1b4);

struct CarBaseDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getAllocationSize)(GameObject*, void*);  // 0x50
	void(__fastcall* m_setStallTime)(GameObject*, void*, LegoFloat); // 0x54
};
DECOMP_SIZE_ASSERT(CarBaseDispatch, 0x58);

extern const CarBaseDispatch g_carBaseDispatch;
extern const PhysicalLifecycleDispatch g_carBaseLifecycleDispatch;

void __fastcall InitializeCarBase(GameObject* p_object, void*);
LegoU32 __fastcall UpdateCarBaseControls(GameObject* p_object, void*, LegoFloat p_step);
void __fastcall ClearCarMotion(PhysicalLifecycleState* p_state, void*);

#endif // LR2_CARBASE_H
