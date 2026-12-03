#ifndef LR2_GAMEFRAME_H
#define LR2_GAMEFRAME_H

#include "physics/timing/simulationscheduler.h"

#include <stdlib.h>

// GLOBAL marker in gameframe.cpp: bit 0 is set once the scheduler is set up.
extern LegoU8 g_simulationSchedulerInitialized;
void ApplicationNoOp();

// The simulation scheduler, set up (and registered with atexit) on first use.
// Retail writes this lazy initialization out in line at every use.
inline SimulationScheduler* GetInitializedSimulationScheduler()
{
	if ((g_simulationSchedulerInitialized & 1) == 0) {
		g_simulationSchedulerInitialized |= 1;
		g_simulationScheduler.Reset(0);
		atexit(ApplicationNoOp);
	}
	return &g_simulationScheduler;
}
void AdvanceGameFrame();

#endif // LR2_GAMEFRAME_H
