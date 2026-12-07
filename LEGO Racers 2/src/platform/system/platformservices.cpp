#include "platform/system/platformservices.h"

#include "core/application/application.h"
#include "input/controller/inputcontrollermanager.h"
#include "input/service/inputdeviceservice.h"
#include "physics/timing/simulationtiming.h"
#include "render/core/renderer.h"

// FUNCTION: LEGORACERS2 0x004f6310
LegoBool32 InitializePlatformServices()
{
	if (g_displayRenderer->InitializeResources() == FALSE) {
		return FALSE;
	}
	if (DecompThiscallTable(g_inputService->m_vtable, &InputServiceDispatch::initialize, g_inputService) == FALSE) {
		return FALSE;
	}
	Application* application = GetApplication();
	LegoU32 pollMultiplier = DecompThiscallTable(application->m_vtable, &ApplicationDispatch::m_value0x74, application);
	g_inputControllerManager->InitializeTiming(g_simulationFrameRate, pollMultiplier);
	return TRUE;
}
