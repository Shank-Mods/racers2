#include "frontend/menu/menumanager.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "frontend/overlay/screenprinter.h"
#include "game/controller/gamecontroller.h"
#include "game/controller/gamecontrollerinitialization.h"
#include "render/fonts/bitmapfontset.h"

// FUNCTION: LEGORACERS2 0x0040a230
void GameController::ApplyFonts()
{
	((MenuManager*) m_menuManager)->ApplyFonts();
	((ScreenPrinter*) m_screenPrinter)->ApplyFont();
}

// FUNCTION: LEGORACERS2 0x0041c6d0
void MenuManager::ApplyFonts()
{
	BitmapFont* regular = g_gameController.m_fontSet->m_fonts[2];
	BitmapFont* alternate = g_gameController.m_fontSet->m_fonts[1];
	for (LegoS32 i = 0; i < 14; ++i) {
		BitmapFont* font = i == 6 ? alternate : regular;
		if (m_overlayRecords[i] != NULL) {
			((GlobalOverlayRecord*) m_overlayRecords[i])->SetFont(font);
		}
	}
}

// FUNCTION: LEGORACERS2 0x004b3e40
void GlobalOverlayRecord::SetFont(BitmapFont* p_font)
{
	m_font = p_font;
}
