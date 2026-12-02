#include "frontend/menu/menumanagerresources.h"
#include "frontend/overlay/globaloverlayglyph.h"
#include "frontend/resources/controllereventrecords.h"
#include "frontend/secondary/secondarymanager.h"
#include "game/controller/gamecontrollerinitialization.h"
#include "render/fonts/bitmapfontset.h"

// FUNCTION: LEGORACERS2 0x0040a170
void __fastcall LoadControllerSceneResources(GameController* p_controller, void*, LegoU32 p_mode)
{
	p_controller->m_fontSet->Initialize(p_mode != 0);
	p_controller->ApplyFonts();
	((GlobalOverlayGlyphReplacementManagerView*) p_controller->m_unk0xb4)->LoadIconTextures();
	((SecondaryManager*) p_controller->m_secondaryManager)->LoadAudioResources(p_mode);
	((ControllerEventRecordTable*) g_gameController.m_unk0x90)->LoadHudTextures();
	((MenuManager*) p_controller->m_menuManager)->LoadResources(p_mode == 0);
}

// FUNCTION: LEGORACERS2 0x0040a1d0
void __fastcall ReleaseControllerSceneResources(GameController* p_controller, void*, LegoU32 p_mode)
{
	((MenuManager*) p_controller->m_menuManager)->ReleaseResources(p_mode == 0);
	((ControllerEventRecordTable*) g_gameController.m_unk0x90)->ReleaseHudTextures();
	((SecondaryManager*) p_controller->m_secondaryManager)->ReleaseAudioResources();
	((GlobalOverlayGlyphReplacementManagerView*) p_controller->m_unk0xb4)->ReleaseIconTextures();
	p_controller->m_fontSet->Release(p_mode != 0);
}
