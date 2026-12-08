#include "frontend/resources/controllereventrecords.h"
#include "render/core/renderer.h"

// Not used here: with this header's declarations seen first, VC6 breaks a
// tie in its register choice (ECX/EDX for the region constants below) the
// way retail's build did. The header that does this moves with unrelated
// header edits (gamecontroller.h until round 10 added GetZOrder to renderer.h).
#include "game/session/gamecontrollersession.h"

// The NPC face portraits of the text boxes. In a file of their own: VC6's
// register choice in LoadCharacterFaceTextures changed with unrelated edits
// to the large secondarymanagerlifecycle.cpp and the headers it includes.

// Which of the thirteen face atlases a world's characters use.
// FUNCTION: LEGORACERS2 0x00434e70
LegoU32 __stdcall GetSecondaryPortraitAtlasMask(LegoS32 p_world)
{
	switch (p_world) {
	case 0:
		return 0xfc;
	case 1:
		return 0x380;
	case 2:
		return 0x1083;
	case 3:
		return 0x1c00;
	case 4:
		return 0xa0a;
	default:
		return 0x90;
	}
}

// Each atlas holds up to four 128-pixel faces (left/right, top/bottom).
// Frame 12's second face replaces record 81 (frame 8's second face).
// PS2 cOverlayTextureManager::LoadCharacterFaceTextures.
// FUNCTION: LEGORACERS2 0x00434ed0
void ControllerEventRecordTable::LoadCharacterFaceTextures(LegoS32 p_world)
{
	if ((m_flags & 4) != 0) {
		return;
	}
	m_flags |= 4;
	LegoU32 mask = GetSecondaryPortraitAtlasMask(p_world);
	LegoS32 texture;
	if ((mask & 0x0001) != 0) {
		texture =
			g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Text box faces\\face frame 01.tga", 0, -1, 1, 1);
		m_records[50].m_index = texture;
		SetPixelTextureRegion(0, 0, 127, 127, 50, 0.00390625f, 0.00390625f);
		m_records[51].m_index = texture;
		SetPixelTextureRegion(128, 0, 255, 127, 51, 0.00390625f, 0.00390625f);
		m_records[52].m_index = texture;
		SetPixelTextureRegion(0, 128, 127, 255, 52, 0.00390625f, 0.00390625f);
		m_records[53].m_index = texture;
		SetPixelTextureRegion(128, 128, 255, 255, 53, 0.00390625f, 0.00390625f);
	}
	if ((mask & 0x0002) != 0) {
		texture =
			g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Text box faces\\face frame 02.tga", 0, -1, 1, 1);
		m_records[54].m_index = texture;
		SetPixelTextureRegion(0, 0, 127, 127, 54, 0.00390625f, 0.00390625f);
		m_records[55].m_index = texture;
		SetPixelTextureRegion(128, 0, 255, 127, 55, 0.00390625f, 0.00390625f);
		m_records[56].m_index = texture;
		SetPixelTextureRegion(0, 128, 127, 255, 56, 0.00390625f, 0.00390625f);
		m_records[57].m_index = texture;
		SetPixelTextureRegion(128, 128, 255, 255, 57, 0.00390625f, 0.00390625f);
	}
	if ((mask & 0x0004) != 0) {
		texture =
			g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Text box faces\\face frame 03.tga", 0, -1, 1, 1);
		m_records[58].m_index = texture;
		SetPixelTextureRegion(0, 0, 127, 127, 58, 0.00390625f, 0.00390625f);
		m_records[59].m_index = texture;
		SetPixelTextureRegion(128, 0, 255, 127, 59, 0.00390625f, 0.00390625f);
		m_records[60].m_index = texture;
		SetPixelTextureRegion(0, 128, 127, 255, 60, 0.00390625f, 0.00390625f);
		m_records[61].m_index = texture;
		SetPixelTextureRegion(128, 128, 255, 255, 61, 0.00390625f, 0.00390625f);
	}
	if ((mask & 0x0008) != 0) {
		texture =
			g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Text box faces\\face frame 04.tga", 0, -1, 1, 1);
		m_records[62].m_index = texture;
		SetPixelTextureRegion(0, 0, 127, 127, 62, 0.00390625f, 0.00390625f);
		m_records[63].m_index = texture;
		SetPixelTextureRegion(128, 0, 255, 127, 63, 0.00390625f, 0.00390625f);
		m_records[64].m_index = texture;
		SetPixelTextureRegion(0, 128, 127, 255, 64, 0.00390625f, 0.00390625f);
		m_records[65].m_index = texture;
		SetPixelTextureRegion(128, 128, 255, 255, 65, 0.00390625f, 0.00390625f);
	}
	if ((mask & 0x0010) != 0) {
		texture =
			g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Text box faces\\face frame 05.tga", 0, -1, 1, 1);
		m_records[66].m_index = texture;
		SetPixelTextureRegion(0, 0, 127, 127, 66, 0.00390625f, 0.00390625f);
		m_records[67].m_index = texture;
		SetPixelTextureRegion(128, 0, 255, 127, 67, 0.00390625f, 0.00390625f);
		m_records[68].m_index = texture;
		SetPixelTextureRegion(0, 128, 127, 255, 68, 0.00390625f, 0.00390625f);
		m_records[69].m_index = texture;
		SetPixelTextureRegion(128, 128, 255, 255, 69, 0.00390625f, 0.00390625f);
	}
	if ((mask & 0x0020) != 0) {
		texture =
			g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Text box faces\\face frame 06.tga", 0, -1, 1, 1);
		m_records[70].m_index = texture;
		SetPixelTextureRegion(0, 0, 127, 127, 70, 0.00390625f, 0.00390625f);
		m_records[71].m_index = texture;
		SetPixelTextureRegion(128, 0, 255, 127, 71, 0.00390625f, 0.00390625f);
		m_records[72].m_index = texture;
		SetPixelTextureRegion(0, 128, 127, 255, 72, 0.00390625f, 0.00390625f);
		m_records[73].m_index = texture;
		SetPixelTextureRegion(128, 128, 255, 255, 73, 0.00390625f, 0.00390625f);
	}
	if ((mask & 0x0040) != 0) {
		texture =
			g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Text box faces\\face frame 07.tga", 0, -1, 1, 1);
		m_records[74].m_index = texture;
		SetPixelTextureRegion(0, 0, 127, 127, 74, 0.00390625f, 0.00390625f);
		m_records[75].m_index = texture;
		SetPixelTextureRegion(128, 0, 255, 127, 75, 0.00390625f, 0.00390625f);
		m_records[76].m_index = texture;
		SetPixelTextureRegion(0, 128, 127, 255, 76, 0.00390625f, 0.00390625f);
		m_records[77].m_index = texture;
		SetPixelTextureRegion(128, 128, 255, 255, 77, 0.00390625f, 0.00390625f);
	}
	if ((mask & 0x0080) != 0) {
		texture =
			g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Text box faces\\face frame 08.tga", 0, -1, 1, 1);
		m_records[78].m_index = texture;
		SetPixelTextureRegion(0, 0, 127, 127, 78, 0.00390625f, 0.00390625f);
		m_records[79].m_index = texture;
		SetPixelTextureRegion(128, 0, 255, 127, 79, 0.00390625f, 0.00390625f);
		m_records[80].m_index = texture;
		SetPixelTextureRegion(0, 128, 127, 255, 80, 0.00390625f, 0.00390625f);
		m_records[81].m_index = texture;
		SetPixelTextureRegion(128, 128, 255, 255, 81, 0.00390625f, 0.00390625f);
	}
	if ((mask & 0x0100) != 0) {
		texture =
			g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Text box faces\\face frame 09.tga", 0, -1, 1, 1);
		m_records[82].m_index = texture;
		SetPixelTextureRegion(0, 0, 127, 127, 82, 0.00390625f, 0.00390625f);
		m_records[83].m_index = texture;
		SetPixelTextureRegion(128, 0, 255, 127, 83, 0.00390625f, 0.00390625f);
		m_records[84].m_index = texture;
		SetPixelTextureRegion(0, 128, 127, 255, 84, 0.00390625f, 0.00390625f);
		m_records[85].m_index = texture;
		SetPixelTextureRegion(128, 128, 255, 255, 85, 0.00390625f, 0.00390625f);
	}
	if ((mask & 0x0200) != 0) {
		texture =
			g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Text box faces\\face frame 10.tga", 0, -1, 1, 1);
		m_records[86].m_index = texture;
		SetPixelTextureRegion(0, 0, 127, 127, 86, 0.00390625f, 0.00390625f);
		m_records[87].m_index = texture;
		SetPixelTextureRegion(128, 0, 255, 127, 87, 0.00390625f, 0.00390625f);
		m_records[88].m_index = texture;
		SetPixelTextureRegion(0, 128, 127, 255, 88, 0.00390625f, 0.00390625f);
		m_records[89].m_index = texture;
		SetPixelTextureRegion(128, 128, 255, 255, 89, 0.00390625f, 0.00390625f);
	}
	if ((mask & 0x0400) != 0) {
		texture =
			g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Text box faces\\face frame 11.tga", 0, -1, 1, 1);
		m_records[90].m_index = texture;
		SetPixelTextureRegion(0, 0, 127, 127, 90, 0.00390625f, 0.00390625f);
		m_records[91].m_index = texture;
		SetPixelTextureRegion(128, 0, 255, 127, 91, 0.00390625f, 0.00390625f);
		m_records[92].m_index = texture;
		SetPixelTextureRegion(0, 128, 127, 255, 92, 0.00390625f, 0.00390625f);
		m_records[93].m_index = texture;
		SetPixelTextureRegion(128, 128, 255, 255, 93, 0.00390625f, 0.00390625f);
	}
	if ((mask & 0x0800) != 0) {
		texture =
			g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Text box faces\\face frame 12.tga", 0, -1, 1, 1);
		m_records[94].m_index = texture;
		SetPixelTextureRegion(0, 0, 127, 127, 94, 0.00390625f, 0.00390625f);
		m_records[81].m_index = texture;
		SetPixelTextureRegion(128, 0, 255, 127, 81, 0.00390625f, 0.00390625f);
		m_records[95].m_index = texture;
		SetPixelTextureRegion(0, 128, 127, 255, 95, 0.00390625f, 0.00390625f);
		m_records[96].m_index = texture;
		SetPixelTextureRegion(128, 128, 255, 255, 96, 0.00390625f, 0.00390625f);
	}
	if ((mask & 0x1000) != 0) {
		texture =
			g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Text box faces\\face frame 13.tga", 0, -1, 1, 1);
		m_records[97].m_index = texture;
		SetPixelTextureRegion(0, 0, 127, 127, 97, 0.00390625f, 0.00390625f);
		m_records[98].m_index = texture;
		SetPixelTextureRegion(128, 0, 255, 127, 98, 0.00390625f, 0.00390625f);
		m_records[99].m_index = texture;
		SetPixelTextureRegion(0, 128, 127, 255, 99, 0.00390625f, 0.00390625f);
	}
}
