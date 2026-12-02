#include "frontend/menu/menumanagerresources.h"

#include "frontend/overlay/globaloverlaymanager.h"
#include "frontend/secondary/secondarymanager.h"
#include "frontend/widgets/menupanelset.h"
#include "game/controller/gamecontroller.h"

void __fastcall LoadControllerPauseMenuTextures(void*, void*, LegoU32);
void __fastcall ReleaseControllerPauseMenuTextures(void*, void*, LegoU32);

// STUB: LEGORACERS2 0x0041c500
void MenuManager::LoadResources(LegoU32 p_mode)
{
	LoadControllerPauseMenuTextures(g_gameController.m_unk0x90, NULL, p_mode);
	this->CreateMenuManagerWidgets(p_mode);
	SecondaryManager* secondary = (SecondaryManager*) g_gameController.m_secondaryManager;
	((MenuPanelSet*) secondary->m_unk0x84)->Begin((p_mode != 0) + 1);

	LegoU32 parameters[21];
	parameters[0] = parameters[1] = parameters[2] = parameters[3] = 0;
	parameters[4] = parameters[5] = 0;
	parameters[6] = parameters[7] = 0x3f800000;
	// Retail leaves tile width/height (8,9) untouched for this untiled sprite.
	parameters[10] = parameters[11] = 0xffffffff;
	parameters[12] = 0;
	parameters[13] = parameters[14] = 0x3f800000;
	parameters[15] = parameters[16] = parameters[17] = 0;
	parameters[18] = 1;
	parameters[19] = 0;
	parameters[20] = 8;
	m_transitionCover = g_globalOverlayManager.AllocateSprite(parameters);
	m_transitionCover->SetVisible(0);
}

// STUB: LEGORACERS2 0x0041c680
void MenuManager::ReleaseResources(LegoU32 p_mode)
{
	if (m_transitionCover != NULL) {
		m_transitionCover->Release();
		m_transitionCover = NULL;
	}
	SecondaryManager* secondary = (SecondaryManager*) g_gameController.m_secondaryManager;
	((MenuPanelSet*) secondary->m_unk0x84)->End();
	this->DestroyMenuManagerWidgets(p_mode);
	ReleaseControllerPauseMenuTextures(g_gameController.m_unk0x90, NULL, p_mode);
}

// FUNCTION: LEGORACERS2 0x0041c710
void MenuManager::CreateMenuManagerWidgets(LegoU32 p_mode)
{
	CreateCommonMenuWidgets();
	if (p_mode == 0) {
		this->CreateFrontendMenuWidgets();
	}
}

// FUNCTION: LEGORACERS2 0x0041c730
void MenuManager::DestroyMenuManagerWidgets(LegoU32 p_mode)
{
	if (p_mode == 0) {
		this->DestroyFrontendMenuWidgets();
	}
	DestroyCommonMenuWidgets();
}
