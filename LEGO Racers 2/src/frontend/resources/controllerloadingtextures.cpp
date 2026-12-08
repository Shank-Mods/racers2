#include "core/strings/charbuffer128.h"
#include "frontend/resources/controllereventrecords.h"
#include "frontend/resources/controllerloadingprogress.h"
#include "game/controller/gamecontrollerconfig.h"
#include "render/core/renderer.h"

#include <stdio.h>
#include <string.h>

// PS2 cOverlayTextureManager::LoadLoadingScreenTextures.
// FUNCTION: LEGORACERS2 0x00437430
void ControllerEventRecordTable::LoadLoadingScreenTextures(LegoS32 p_mode)
{
	ControllerEventRecordTable* records = this;
	if ((records->m_flags & 0x200) == 0) {
		records->m_flags |= 0x200;
		CharBuffer128 path;
		const LegoChar* world;
		switch (p_mode) {
		case 0:
			world = "Sandy bay";
			break;
		case 1:
			world = "Arctic";
			break;
		case 2:
			world = "Dino Valley";
			break;
		case 3:
			world = "Mars";
			break;
		case 4:
			world = "xalax";
			break;
		default:
			world = "Frontend";
			break;
		}
		sprintf(
			path.m_data,
			"Game Data\\Frontend\\Frontend bits\\Loading Screens\\Backgrounds\\%s\\Loading %s 01.tga",
			"PC",
			world
		);
		LegoS32 length = strlen(path.m_data);
		LegoS32 index;
		for (index = 0; index < 4; ++index) {
			path.m_data[length - 5] = (LegoChar) ('1' + index);
			records->m_records[270 + index].m_index =
				g_displayRenderer->CreateTextureResource(path.m_data, 0, -1, 1, 1);
			records->SetFullTextureRegion(270 + index);
		}
		sprintf(path.m_data, "Game Data\\Frontend\\Frontend bits\\Loading Screens\\Loading bar %s.tga", world);
		// The bar's left end, middle and right end (64-pixel texture).
		records->m_records[274].m_index = g_displayRenderer->CreateTextureResource(path.m_data, 0, -1, 1, 1);
		records->SetPixelTextureRegion(0, 0, 30, 63, 274, 0.015625f, 0.015625f);
		records->m_records[275].m_index = g_displayRenderer->CreateTextureResource(path.m_data, 0, -1, 1, 1);
		records->SetPixelTextureRegion(31, 0, 32, 63, 275, 0.015625f, 0.015625f);
		records->m_records[276].m_index = g_displayRenderer->CreateTextureResource(path.m_data, 0, -1, 1, 1);
		records->SetPixelTextureRegion(33, 0, 63, 63, 276, 0.015625f, 0.015625f);
		const LegoChar* language;
		switch (GetGameControllerSettings()->m_language) {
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
		sprintf(
			path.m_data,
			"Game Data\\Frontend\\Frontend bits\\Loading Screens\\Loading languages\\Loading word %s.tga",
			language
		);
		records->m_records[277].m_index = g_displayRenderer->CreateTextureResource(path.m_data, 0, -1, 1, 1);
		records->SetFullTextureRegion(277);
		sprintf(path.m_data, "Game Data\\Frontend\\Frontend bits\\Loading Screens\\equaliser %s.tga", world);
		// Two bands of the equaliser (64-pixel texture).
		records->m_records[278].m_index = g_displayRenderer->CreateTextureResource(path.m_data, 0, -1, 1, 1);
		records->SetPixelTextureRegion(0, 6, 63, 18, 278, 0.015625f, 0.015625f);
		records->m_records[279].m_index = g_displayRenderer->CreateTextureResource(path.m_data, 0, -1, 1, 1);
		records->SetPixelTextureRegion(0, 18, 63, 20, 279, 0.015625f, 0.015625f);
	}
}

// FUNCTION: LEGORACERS2 0x00437770
void ControllerEventRecordTable::ReleaseLoadingTextures(LegoS32)
{
	ControllerEventRecordTable* records = this;
	if ((records->m_flags & 0x200) != 0) {
		records->m_flags &= ~0x200u;
		for (LegoS32 index = 279; index >= 270; --index) {
			g_displayRenderer->ReleaseTextureResourceReference(records->m_records[index].m_index, 1);
		}
	}
}
