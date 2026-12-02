#include "frontend/menu/menumanagerresources.h"
#include "frontend/overlay/globaloverlayglyph.h"
#include "frontend/resources/controllereventrecords.h"
#include "frontend/secondary/secondarymanager.h"
#include "game/controller/gamecontrollerinitialization.h"
#include "render/fonts/bitmapfontset.h"

// FUNCTION: LEGORACERS2 0x0040a170
void GameController::LoadControllerSceneResources(LegoU32 p_mode)
{
	m_fontSet->Initialize(p_mode != 0);
	ApplyFonts();
	((GlobalOverlayGlyphReplacementManagerView*) m_unk0xb4)->LoadIconTextures();
	((SecondaryManager*) m_secondaryManager)->LoadAudioResources(p_mode);
	((ControllerEventRecordTable*) g_gameController.m_unk0x90)->LoadHudTextures();
	((MenuManager*) m_menuManager)->LoadResources(p_mode == 0);
}

// FUNCTION: LEGORACERS2 0x0040a1d0
void GameController::ReleaseControllerSceneResources(LegoU32 p_mode)
{
	((MenuManager*) m_menuManager)->ReleaseResources(p_mode == 0);
	((ControllerEventRecordTable*) g_gameController.m_unk0x90)->ReleaseHudTextures();
	((SecondaryManager*) m_secondaryManager)->ReleaseAudioResources();
	((GlobalOverlayGlyphReplacementManagerView*) m_unk0xb4)->ReleaseIconTextures();
	m_fontSet->Release(p_mode != 0);
}
