#include "core/strings/charbuffer128.h"
#include "frontend/resources/controllereventrecords.h"
#include "game/controller/gamecontrollerconfig.h"
#include "render/core/renderer.h"

#include <stdio.h>

// The dial, its pointer and arrows and the sound icon (records 164..170);
// in the pause menu (mode 0) also the slider pieces, keys and the
// "Loading" word in the game's language (171..178). The partial regions are
// pixels of 64-pixel textures.
// PS2 cOverlayTextureManager::LoadMenuTextures.
// FUNCTION: LEGORACERS2 0x00435c40
void ControllerEventRecordTable::LoadMenuTextures(LegoU32 p_mode)
{
	if ((m_flags & 0x10) != 0) {
		return;
	}
	m_flags |= 0x10;
	m_records[164].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Pause menu system\\pa dial.tga", 0, -1, 1, 1);
	SetFullTextureRegion(164);
	m_records[165].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Pause menu system\\pa dial pointer.tga", 0, -1, 1, 1);
	SetFullTextureRegion(165);
	m_records[166].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Pause menu system\\pa dial low.tga", 0, -1, 1, 1);
	SetFullTextureRegion(166);
	m_records[167].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Pause menu system\\pa dial high.tga", 0, -1, 1, 1);
	SetFullTextureRegion(167);
	m_records[168].m_index =
		g_displayRenderer
			->CreateTextureResource("Game Data\\HUD\\Pause menu system\\pa adjust arrow left.tga", 0, -1, 1, 1);
	SetPixelTextureRegion(16, 13, 45, 50, 168, 0.015625f, 0.015625f);
	m_records[169].m_index =
		g_displayRenderer
			->CreateTextureResource("Game Data\\HUD\\Pause menu system\\pa adjust arrow right.tga", 0, -1, 1, 1);
	SetPixelTextureRegion(17, 13, 46, 50, 169, 0.015625f, 0.015625f);
	m_records[170].m_index =
		g_displayRenderer
			->CreateTextureResource("Game Data\\Frontend\\Frontend bits\\Misc\\sound icon.tga", 0, -1, 1, 1);
	SetFullTextureRegion(170);
	if (p_mode == 0) {
		m_records[171].m_index =
			g_displayRenderer
				->CreateTextureResource("Game Data\\Frontend\\Frontend bits\\Misc\\Slider Base.tga", 0, -1, 1, 1);
		SetPixelTextureRegion(0, 0, 19, 63, 171, 0.015625f, 0.015625f);
		m_records[172].m_index =
			g_displayRenderer
				->CreateTextureResource("Game Data\\Frontend\\Frontend bits\\Misc\\Slider Base.tga", 0, -1, 1, 1);
		SetPixelTextureRegion(30, 0, 33, 63, 172, 0.015625f, 0.015625f);
		m_records[173].m_index =
			g_displayRenderer
				->CreateTextureResource("Game Data\\Frontend\\Frontend bits\\Misc\\Slider Base.tga", 0, -1, 1, 1);
		SetPixelTextureRegion(44, 0, 63, 63, 173, 0.015625f, 0.015625f);
		m_records[174].m_index =
			g_displayRenderer
				->CreateTextureResource("Game Data\\Frontend\\Frontend bits\\Misc\\Slider Inactive.tga", 0, -1, 1, 1);
		SetFullTextureRegion(174);
		m_records[175].m_index =
			g_displayRenderer
				->CreateTextureResource("Game Data\\Frontend\\Frontend bits\\Misc\\space bar.tga", 0, -1, 1, 1);
		SetFullTextureRegion(175);
		m_records[176].m_index =
			g_displayRenderer
				->CreateTextureResource("Game Data\\Frontend\\Ch Builder Bits\\backspace.tga", 0, -1, 1, 1);
		SetFullTextureRegion(176);
		m_records[177].m_index =
			g_displayRenderer->CreateTextureResource("Game Data\\Frontend\\Ch Builder bits\\tick.tga", 0, -1, 1, 1);
		SetFullTextureRegion(177);
		const LegoChar* language;
		switch (g_gameControllerSettings->m_language) {
		case 0:
			language = "Danish";
			break;
		case 1:
			language = "Dutch";
			break;
		case 4:
			language = "French";
			break;
		case 5:
			language = "German";
			break;
		case 6:
			language = "Italian";
			break;
		case 7:
			language = "Spanish";
			break;
		case 8:
			language = "Swedish";
			break;
		default:
			language = "English";
			break;
		}
		CharBuffer128 path;
		sprintf(
			path.m_data,
			"Game Data\\Frontend\\Frontend bits\\Misc\\Loading languages\\Loading word %s.tga",
			language
		);
		m_records[178].m_index = g_displayRenderer->CreateTextureResource(path.m_data, 0, -1, 1, 1);
		SetFullTextureRegion(178);
	}
}

// FUNCTION: LEGORACERS2 0x00436070
void ControllerEventRecordTable::ReleaseControllerPauseMenuTextures(LegoU32 p_mode)
{
	if ((m_flags & 0x10) != 0) {
		m_flags &= ~0x10u;
		if (p_mode == 0) {
			for (LegoS32 i = 178; i >= 171; --i) {
				g_displayRenderer->ReleaseTextureResourceReference(m_records[i].m_index, 1);
			}
		}
		for (LegoS32 j = 170; j >= 164; --j) {
			g_displayRenderer->ReleaseTextureResourceReference(m_records[j].m_index, 1);
		}
	}
}
