#include "core/application/application.h"
#include "game/objects/gamemanager.h"
#include "input/controller/inputcontrollermanager.h"

// FUNCTION: LEGORACERS2 0x004e6a00
void GameManager::PrepareComponents()
{
	GameObject** current = g_gameObjectsByType;
	LegoU32 remaining = (LegoU32) g_gameObjectsByTypeCount;
	while (remaining > 0) {
		GameLifecycleComponent* component = (*current)->m_lifecycle0x54;
		if (component != NULL) {
			DecompThiscallVoid(&component->m_vtable->m_prepare, component);
		}
		++current;
		--remaining;
	}
}

// FUNCTION: LEGORACERS2 0x004e7ae0
void GameManager::SetControllerFrame(const LegoU32* p_frame)
{
	Application* application = GetApplication();
	if (!DecompThiscallTable(application->m_vtable, &ApplicationDispatch::m_developmentMode, application)) {
		g_inputControllerManager->m_unk0x18 = *p_frame;
	}
}
