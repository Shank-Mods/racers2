#include "frontend/resources/controllereventrecords.h"
#include "game/session/gamecontrollersession.h"
#include "render/core/renderer.h"

#include <stdio.h>
#include <string.h>

// GLOBAL: LEGORACERS2 0x0056be90
static LegoChar g_hudMapPath[128];

// GLOBAL: LEGORACERS2 0x0056bfb0
static LegoChar g_hudMapWorld[16];

// PS2 OverlayTextureManager::LoadHUDTextures. The argument (the HUD
// manager's mode) is not read. The panels of "HUD Graphics 1" (a 256-pixel
// texture) are records 0..5, 21..27 and 29; the digits 0..9 (each loading
// its font texture again) 30..39; the gold brick 6, the weapon icons 7..14,
// the weapon timers 15..20 and the map 28 are whole textures. Retail uses
// the record's own SetFullRegion for the last four timers and the map.
// PS2 cOverlayTextureManager::LoadHUDTextures.
// STUB: LEGORACERS2 0x004342a0
void __fastcall OverlayTextureManagerLoadHUDTextures(ControllerEventRecordTable* p_records, void*, LegoU32)
{
	if (p_records->m_flags & 1) {
		return;
	}
	LegoS32 texture;
	p_records->m_flags |= 1;
	texture = g_displayRenderer->CreateTextureResource("Game Data\\HUD\\HUD Graphics 1.tga", 0, -1, 1, 1);
	p_records->m_records[0].m_index = texture;
	p_records->SetPixelTextureRegion(0, 0, 70, 74, 0, 0.00390625f, 0.00390625f);
	p_records->m_records[1].m_index = texture;
	p_records->SetPixelTextureRegion(70, 0, 140, 74, 1, 0.00390625f, 0.00390625f);
	p_records->m_records[2].m_index = texture;
	p_records->SetPixelTextureRegion(0, 77, 72, 149, 2, 0.00390625f, 0.00390625f);
	p_records->m_records[3].m_index = texture;
	p_records->SetPixelTextureRegion(72, 76, 144, 148, 3, 0.00390625f, 0.00390625f);
	p_records->m_records[4].m_index = texture;
	p_records->SetPixelTextureRegion(0, 149, 75, 225, 4, 0.00390625f, 0.00390625f);
	p_records->m_records[5].m_index = texture;
	p_records->SetPixelTextureRegion(76, 149, 151, 224, 5, 0.00390625f, 0.00390625f);
	p_records->m_records[29].m_index = texture;
	p_records->SetPixelTextureRegion(27, 237, 38, 248, 29, 0.00390625f, 0.00390625f);
	p_records->m_records[21].m_index = texture;
	p_records->SetPixelTextureRegion(151, 0, 200, 52, 21, 0.00390625f, 0.00390625f);
	p_records->m_records[22].m_index = texture;
	p_records->SetPixelTextureRegion(204, 1, 253, 53, 22, 0.00390625f, 0.00390625f);
	p_records->m_records[23].m_index = texture;
	p_records->SetPixelTextureRegion(148, 53, 197, 105, 23, 0.00390625f, 0.00390625f);
	p_records->m_records[24].m_index = texture;
	p_records->SetPixelTextureRegion(202, 54, 251, 106, 24, 0.00390625f, 0.00390625f);
	p_records->m_records[25].m_index = texture;
	p_records->SetPixelTextureRegion(147, 108, 196, 160, 25, 0.00390625f, 0.00390625f);
	p_records->m_records[26].m_index = texture;
	p_records->SetPixelTextureRegion(205, 106, 254, 158, 26, 0.00390625f, 0.00390625f);
	p_records->m_records[27].m_index = texture;
	p_records->SetPixelTextureRegion(167, 172, 248, 246, 27, 0.00390625f, 0.00390625f);
	p_records->m_records[31].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\Fonts\\numbers1.tga", 0, -1, 1, 1);
	p_records->SetPixelTextureRegion(4, 6, 60, 56, 31, 0.00390625f, 0.015625f);
	p_records->m_records[32].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\Fonts\\numbers1.tga", 0, -1, 1, 1);
	p_records->SetPixelTextureRegion(66, 6, 122, 56, 32, 0.00390625f, 0.015625f);
	p_records->m_records[33].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\Fonts\\numbers1.tga", 0, -1, 1, 1);
	p_records->SetPixelTextureRegion(124, 6, 180, 56, 33, 0.00390625f, 0.015625f);
	p_records->m_records[34].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\Fonts\\numbers1.tga", 0, -1, 1, 1);
	p_records->SetPixelTextureRegion(184, 6, 240, 56, 34, 0.00390625f, 0.015625f);
	p_records->m_records[35].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\Fonts\\numbers2.tga", 0, -1, 1, 1);
	p_records->SetPixelTextureRegion(8, 6, 66, 54, 35, 0.00390625f, 0.015625f);
	p_records->m_records[36].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\Fonts\\numbers2.tga", 0, -1, 1, 1);
	p_records->SetPixelTextureRegion(70, 6, 126, 56, 36, 0.00390625f, 0.015625f);
	p_records->m_records[37].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\Fonts\\numbers2.tga", 0, -1, 1, 1);
	p_records->SetPixelTextureRegion(129, 6, 185, 56, 37, 0.00390625f, 0.015625f);
	p_records->m_records[38].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\Fonts\\numbers2.tga", 0, -1, 1, 1);
	p_records->SetPixelTextureRegion(190, 6, 246, 56, 38, 0.00390625f, 0.015625f);
	p_records->m_records[39].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\Fonts\\numbers3.tga", 0, -1, 1, 1);
	p_records->SetPixelTextureRegion(5, 6, 61, 56, 39, 0.0078125f, 0.015625f);
	p_records->m_records[30].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\Fonts\\numbers3.tga", 0, -1, 1, 1);
	p_records->SetPixelTextureRegion(66, 6, 122, 56, 30, 0.0078125f, 0.015625f);
	p_records->m_records[6].m_index =
		g_displayRenderer
			->CreateTextureResource("Game Data\\HUD\\Pause menu system\\pa gold brick icon.tga", 0, -1, 1, 1);
	p_records->SetFullTextureRegion(6);
	p_records->m_records[7].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Weapon icon targas\\no weapon.tga", 0, -1, 1, 1);
	p_records->SetFullTextureRegion(7);
	p_records->m_records[8].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Weapon icon targas\\nemesis.tga", 0, -1, 1, 1);
	p_records->SetFullTextureRegion(8);
	p_records->m_records[9].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Weapon icon targas\\shockwave.tga", 0, -1, 1, 1);
	p_records->SetFullTextureRegion(9);
	p_records->m_records[10].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Weapon icon targas\\bloodhound.tga", 0, -1, 1, 1);
	p_records->SetFullTextureRegion(10);
	p_records->m_records[11].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Weapon icon targas\\corkscrew.tga", 0, -1, 1, 1);
	p_records->SetFullTextureRegion(11);
	p_records->m_records[12].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Weapon icon targas\\slizer disc.tga", 0, -1, 1, 1);
	p_records->SetFullTextureRegion(12);
	p_records->m_records[13].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Weapon icon targas\\thunderball.tga", 0, -1, 1, 1);
	p_records->SetFullTextureRegion(13);
	p_records->m_records[14].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Weapon icon targas\\stealth.tga", 0, -1, 1, 1);
	p_records->SetFullTextureRegion(14);
	p_records->m_records[15].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Weapon icon targas\\timer 01.tga", 0, -1, 1, 1);
	p_records->SetFullTextureRegion(15);
	p_records->m_records[16].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Weapon icon targas\\timer 02.tga", 0, -1, 1, 1);
	p_records->SetFullTextureRegion(16);
	p_records->m_records[17].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Weapon icon targas\\timer 03.tga", 0, -1, 1, 1);
	p_records->m_records[17].SetFullRegion();
	p_records->m_records[18].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Weapon icon targas\\timer 04.tga", 0, -1, 1, 1);
	p_records->m_records[18].SetFullRegion();
	p_records->m_records[19].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Weapon icon targas\\timer 05.tga", 0, -1, 1, 1);
	p_records->m_records[19].SetFullRegion();
	p_records->m_records[20].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Weapon icon targas\\timer 06.tga", 0, -1, 1, 1);
	p_records->m_records[20].SetFullRegion();

	GameControllerSession* session = GetGameControllerSession();
	if (session->m_mode != 3) {
		switch (session->m_selectedMode) {
		case 1:
			strcpy(g_hudMapWorld, "arctic");
			break;
		case 2:
			strcpy(g_hudMapWorld, "adventure");
			break;
		case 3:
			strcpy(g_hudMapWorld, "mars");
			break;
		case 4:
			strcpy(g_hudMapWorld, "carcraze");
			break;
		default:
			strcpy(g_hudMapWorld, "sandy");
			break;
		}
		sprintf(g_hudMapPath, "Game Data\\HUD\\Maps\\%s%d.tga", g_hudMapWorld, session->m_track);
	}
	else {
		sprintf(g_hudMapPath, "Game Data\\HUD\\Bonus Games\\Map.tga");
	}
	p_records->m_records[28].m_index = g_displayRenderer->CreateTextureResource(g_hudMapPath, 0, -1, 1, 1);
	p_records->m_records[28].SetFullRegion();
}

// FUNCTION: LEGORACERS2 0x00434b00
void ControllerEventRecord::SetFullRegion()
{
	m_u = 0.0f;
	m_v = 1.0f;
	m_uEnd = 1.0f;
	m_vEnd = 0.0f;
}

// FUNCTION: LEGORACERS2 0x00434b20
void __fastcall ReleaseRaceHudTextures(ControllerEventRecordTable* p_records, void*, LegoU32)
{
	if ((p_records->m_flags & 1) == 0) {
		return;
	}
	p_records->m_flags &= ~1u;
	g_displayRenderer->ReleaseTextureResourceReference(p_records->m_records[0].m_index, 1);
	for (LegoS32 digit = 39; digit >= 30; --digit) {
		g_displayRenderer->ReleaseTextureResourceReference(p_records->m_records[digit].m_index, 1);
	}
	g_displayRenderer->ReleaseTextureResourceReference(p_records->m_records[6].m_index, 1);
	for (LegoS32 icon = 7; icon < 21; ++icon) {
		g_displayRenderer->ReleaseTextureResourceReference(p_records->m_records[icon].m_index, 1);
	}
	g_displayRenderer->ReleaseTextureResourceReference(p_records->m_records[28].m_index, 1);
}

// PS2 cOverlayTextureManager::LoadTextBoxTextures.
// STUB: LEGORACERS2 0x00434bc0
void ControllerEventRecordTable::LoadTextBoxTextures()
{
	if ((m_flags & 2) != 0) {
		return;
	}
	m_flags |= 2;
	LegoS32 texture = g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Text Box\\text box.tga", 0, -1, 1, 1);
	m_records[40].m_index = texture;
	SetPixelTextureRegion(5, 5, 27, 27, 40, 0.015625f, 0.015625f);
	m_records[41].m_index = texture;
	SetPixelTextureRegion(36, 5, 58, 27, 41, 0.015625f, 0.015625f);
	m_records[42].m_index = texture;
	SetPixelTextureRegion(36, 36, 58, 58, 42, 0.015625f, 0.015625f);
	m_records[43].m_index = texture;
	SetPixelTextureRegion(5, 36, 27, 58, 43, 0.015625f, 0.015625f);
	m_records[44].m_index = texture;
	SetPixelTextureRegion(30, 5, 33, 27, 44, 0.015625f, 0.015625f);
	m_records[45].m_index = texture;
	SetPixelTextureRegion(36, 30, 58, 33, 45, 0.015625f, 0.015625f);
	m_records[46].m_index = texture;
	SetPixelTextureRegion(30, 36, 33, 58, 46, 0.015625f, 0.015625f);
	m_records[47].m_index = texture;
	SetPixelTextureRegion(5, 30, 27, 33, 47, 0.015625f, 0.015625f);
	m_records[48].m_index = texture;
	SetPixelTextureRegion(21, 21, 42, 42, 48, 0.015625f, 0.015625f);
	m_records[49].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Text Box\\text box arrow.tga", 0, -1, 1, 1);
	SetFullTextureRegion(49);
}

// FUNCTION: LEGORACERS2 0x00434e30
void ControllerEventRecordTable::ReleaseHudTextures()
{
	ControllerEventRecordTable* resources = this;
	if ((resources->m_flags & 2) != 0) {
		resources->m_flags &= ~2u;
		g_displayRenderer->ReleaseTextureResourceReference(resources->m_records[40].m_index, 1);
		g_displayRenderer->ReleaseTextureResourceReference(resources->m_records[49].m_index, 1);
	}
}
