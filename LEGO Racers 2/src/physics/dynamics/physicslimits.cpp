#include "types.h"

// All three locations are unbacked BSS, initialized by the retail CRT callbacks.
// GLOBAL: LEGORACERS2 0x005790d8
LegoFloat g_maximumAngularSpeed;

// GLOBAL: LEGORACERS2 0x005790dc
LegoFloat g_maximumLinearSpeedSquared;

// GLOBAL: LEGORACERS2 0x00579124
LegoFloat g_maximumAngularSpeedSquared;

// Read from memory, as retail does: pi from this unit's read-only data
// (defined below) and the 331 speed limit shared with the lifecycle code.
extern const LegoFloat g_physicsLimitPi;
extern const volatile LegoFloat g_physicalLifecycleStepDivisor;

// FUNCTION: LEGORACERS2 0x004a5f50
void InitializeMaximumAngularSpeed()
{
	g_maximumAngularSpeed = g_physicsLimitPi * 20.0f;
}

// FUNCTION: LEGORACERS2 0x004a5f80
void InitializeMaximumAngularSpeedSquared()
{
	g_maximumAngularSpeedSquared = g_maximumAngularSpeed * g_maximumAngularSpeed;
}

// FUNCTION: LEGORACERS2 0x004a5fb0
void InitializeMaximumLinearSpeedSquared()
{
	g_maximumLinearSpeedSquared = g_physicalLifecycleStepDivisor * g_physicalLifecycleStepDivisor;
}

// Preserve the dependencies of the three consecutive CRT initialization entries.
struct PhysicsLimitInitialization {
	PhysicsLimitInitialization()
	{
		InitializeMaximumAngularSpeed();
		InitializeMaximumAngularSpeedSquared();
		InitializeMaximumLinearSpeedSquared();
	}
};
static PhysicsLimitInitialization g_physicsLimitInitialization;

// GLOBAL: LEGORACERS2 0x00535370
extern const LegoFloat g_physicsLimitPi = 3.1415927f;
