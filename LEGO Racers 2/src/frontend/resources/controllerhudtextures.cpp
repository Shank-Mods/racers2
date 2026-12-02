#include "frontend/resources/controllereventrecords.h"
#include "game/session/gamecontrollersession.h"
#include "render/core/renderer.h"

#include <stdio.h>
#include <string.h>

// The race HUD's textures (flag 1 of the record table): the panels of "HUD
// Graphics 1" (records 0..5, 21..27, 29), the gold brick (6), the weapon
// icons (7..14), the weapon timers (15..20), the map (28) and the digits
// 0..9 (30..39). Retail writes every record in line, loading each texture just
// before the records that use it; the same values are listed here.
struct RaceHudTextureRegion {
	LegoU8 m_record;
	LegoU8 m_texture;
	LegoFloat m_u;
	LegoFloat m_v;
	LegoFloat m_uEnd;
	LegoFloat m_vEnd;
};

static const LegoChar* const g_raceHudTexturePaths[26] = {
	"Game Data\\HUD\\HUD Graphics 1.tga",
	"Game Data\\Fonts\\numbers1.tga",
	"Game Data\\Fonts\\numbers1.tga",
	"Game Data\\Fonts\\numbers1.tga",
	"Game Data\\Fonts\\numbers1.tga",
	"Game Data\\Fonts\\numbers2.tga",
	"Game Data\\Fonts\\numbers2.tga",
	"Game Data\\Fonts\\numbers2.tga",
	"Game Data\\Fonts\\numbers2.tga",
	"Game Data\\Fonts\\numbers3.tga",
	"Game Data\\Fonts\\numbers3.tga",
	"Game Data\\HUD\\Pause menu system\\pa gold brick icon.tga",
	"Game Data\\HUD\\Weapon icon targas\\no weapon.tga",
	"Game Data\\HUD\\Weapon icon targas\\nemesis.tga",
	"Game Data\\HUD\\Weapon icon targas\\shockwave.tga",
	"Game Data\\HUD\\Weapon icon targas\\bloodhound.tga",
	"Game Data\\HUD\\Weapon icon targas\\corkscrew.tga",
	"Game Data\\HUD\\Weapon icon targas\\slizer disc.tga",
	"Game Data\\HUD\\Weapon icon targas\\thunderball.tga",
	"Game Data\\HUD\\Weapon icon targas\\stealth.tga",
	"Game Data\\HUD\\Weapon icon targas\\timer 01.tga",
	"Game Data\\HUD\\Weapon icon targas\\timer 02.tga",
	"Game Data\\HUD\\Weapon icon targas\\timer 03.tga",
	"Game Data\\HUD\\Weapon icon targas\\timer 04.tga",
	"Game Data\\HUD\\Weapon icon targas\\timer 05.tga",
	"Game Data\\HUD\\Weapon icon targas\\timer 06.tga",
};

static const RaceHudTextureRegion g_raceHudTextureRegions[] = {
	{0, 0, 0.00191406254f, 0.998085916f, 0.271523446f, 0.712851584f},
	{1, 0, 0.275351554f, 0.998085916f, 0.544960916f, 0.712851584f},
	{2, 0, 0.00191406254f, 0.697304666f, 0.279335946f, 0.419882804f},
	{3, 0, 0.283164054f, 0.701210916f, 0.560585916f, 0.423789054f},
	{4, 0, 0.00191406254f, 0.416054696f, 0.291054696f, 0.123007812f},
	{5, 0, 0.298789054f, 0.416054696f, 0.587929666f, 0.126914069f},
	{6, 11, 0.0f, 1.0f, 1.0f, 0.0f},
	{7, 12, 0.0f, 1.0f, 1.0f, 0.0f},
	{8, 13, 0.0f, 1.0f, 1.0f, 0.0f},
	{9, 14, 0.0f, 1.0f, 1.0f, 0.0f},
	{10, 15, 0.0f, 1.0f, 1.0f, 0.0f},
	{11, 16, 0.0f, 1.0f, 1.0f, 0.0f},
	{12, 17, 0.0f, 1.0f, 1.0f, 0.0f},
	{13, 18, 0.0f, 1.0f, 1.0f, 0.0f},
	{14, 19, 0.0f, 1.0f, 1.0f, 0.0f},
	{15, 20, 0.0f, 1.0f, 1.0f, 0.0f},
	{16, 21, 0.0f, 1.0f, 1.0f, 0.0f},
	{21, 0, 0.591757834f, 0.998085916f, 0.779335916f, 0.798789084f},
	{22, 0, 0.798789084f, 0.994179666f, 0.986367166f, 0.794882834f},
	{23, 0, 0.580039084f, 0.791054666f, 0.767617166f, 0.591757834f},
	{24, 0, 0.790976584f, 0.787148416f, 0.978554666f, 0.587851584f},
	{25, 0, 0.576132834f, 0.576210916f, 0.763710916f, 0.376914054f},
	{26, 0, 0.802695334f, 0.584023416f, 0.990273416f, 0.384726554f},
	{27, 0, 0.654257834f, 0.326210946f, 0.966835916f, 0.0409765616f},
	{29, 0, 0.107382812f, 0.0723046884f, 0.146523431f, 0.0331640616f},
	{30, 10, 0.519453108f, 0.898593724f, 0.949296892f, 0.132656246f},
	{31, 1, 0.0175390616f, 0.898593724f, 0.232460931f, 0.132656246f},
	{32, 2, 0.259726554f, 0.898593724f, 0.474648446f, 0.132656246f},
	{33, 3, 0.486289054f, 0.898593724f, 0.701210916f, 0.132656246f},
	{34, 4, 0.720664084f, 0.898593724f, 0.935585916f, 0.132656246f},
	{35, 5, 0.0331640616f, 0.898593724f, 0.255898446f, 0.163906246f},
	{36, 6, 0.275351554f, 0.898593724f, 0.490273446f, 0.132656246f},
	{37, 7, 0.505820334f, 0.898593724f, 0.720742166f, 0.132656246f},
	{38, 8, 0.744101584f, 0.898593724f, 0.959023416f, 0.132656246f},
	{39, 9, 0.0428906232f, 0.898593724f, 0.472734362f, 0.132656246f},
};

// PS2 OverlayTextureManager::LoadHUDTextures. The argument (the HUD
// manager's mode) is not read.
// STUB: LEGORACERS2 0x004342a0
void __fastcall LoadRaceHudTextures(ControllerEventRecordTable* p_records, void*, LegoU32)
{
	if ((p_records->m_flags & 1) != 0) {
		return;
	}
	p_records->m_flags |= 1;
	LegoS32 textures[26];
	LegoU32 index;
	for (index = 0; index < 22; ++index) {
		textures[index] = g_displayRenderer->CreateTextureResource(g_raceHudTexturePaths[index], 0, -1, 1, 1);
	}
	for (index = 0; index < sizeof(g_raceHudTextureRegions) / sizeof(g_raceHudTextureRegions[0]); ++index) {
		const RaceHudTextureRegion* region = &g_raceHudTextureRegions[index];
		ControllerEventRecord* record = &p_records->m_records[region->m_record];
		record->m_index = textures[region->m_texture];
		record->m_u = region->m_u;
		record->m_v = region->m_v;
		record->m_uEnd = region->m_uEnd;
		record->m_vEnd = region->m_vEnd;
	}
	for (LegoU32 timer = 22; timer < 26; ++timer) {
		ControllerEventRecord* timerRecord = &p_records->m_records[timer - 5];
		timerRecord->m_index = g_displayRenderer->CreateTextureResource(g_raceHudTexturePaths[timer], 0, -1, 1, 1);
		timerRecord->SetFullRegion();
	}

	// Retail 0x0056be90.
	static LegoChar mapPath[128];
	GameControllerSession* session = GetGameControllerSession();
	if (session->m_mode == 3) {
		sprintf(mapPath, "Game Data\\HUD\\Bonus Games\\Map.tga");
	}
	else {
		// Retail 0x0056bfb0.
		static LegoChar world[16];
		switch (session->m_selectedMode) {
		case 1:
			strcpy(world, "arctic");
			break;
		case 2:
			strcpy(world, "adventure");
			break;
		case 3:
			strcpy(world, "mars");
			break;
		case 4:
			strcpy(world, "carcraze");
			break;
		default:
			strcpy(world, "sandy");
			break;
		}
		sprintf(mapPath, "Game Data\\HUD\\Maps\\%s%d.tga", world, session->m_track);
	}
	p_records->m_records[28].m_index = g_displayRenderer->CreateTextureResource(mapPath, 0, -1, 1, 1);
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

// STUB: LEGORACERS2 0x00434bc0
void __fastcall LoadControllerHudTextures(void* p_storage, void*)
{
	ControllerEventRecordTable* resources = (ControllerEventRecordTable*) p_storage;
	if ((resources->m_flags & 2) != 0) {
		return;
	}
	resources->m_flags |= 2;
	LegoS32 texture = g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Text Box\\text box.tga", 0, -1, 1, 1);
	resources->m_records[40].m_index = texture;
	resources->m_records[40].m_u = 0.0857812464f;
	resources->m_records[40].m_v = 0.914218724f;
	resources->m_records[40].m_uEnd = 0.414218754f;
	resources->m_records[40].m_vEnd = 0.585781276f;
	resources->m_records[41].m_index = texture;
	resources->m_records[41].m_u = 0.570156276f;
	resources->m_records[41].m_v = 0.914218724f;
	resources->m_records[41].m_uEnd = 0.898593724f;
	resources->m_records[41].m_vEnd = 0.585781276f;
	resources->m_records[42].m_index = texture;
	resources->m_records[42].m_u = 0.570156276f;
	resources->m_records[42].m_v = 0.429843754f;
	resources->m_records[42].m_uEnd = 0.898593724f;
	resources->m_records[42].m_vEnd = 0.101406246f;
	resources->m_records[43].m_index = texture;
	resources->m_records[43].m_u = 0.0857812464f;
	resources->m_records[43].m_v = 0.429843754f;
	resources->m_records[43].m_uEnd = 0.414218754f;
	resources->m_records[43].m_vEnd = 0.101406246f;
	resources->m_records[44].m_index = texture;
	resources->m_records[44].m_u = 0.476406246f;
	resources->m_records[44].m_v = 0.914218724f;
	resources->m_records[44].m_uEnd = 0.507968724f;
	resources->m_records[44].m_vEnd = 0.585781276f;
	resources->m_records[45].m_index = texture;
	resources->m_records[45].m_u = 0.570156276f;
	resources->m_records[45].m_v = 0.523593724f;
	resources->m_records[45].m_uEnd = 0.898593724f;
	resources->m_records[45].m_vEnd = 0.492031246f;
	resources->m_records[46].m_index = texture;
	resources->m_records[46].m_u = 0.476406246f;
	resources->m_records[46].m_v = 0.429843754f;
	resources->m_records[46].m_uEnd = 0.507968724f;
	resources->m_records[46].m_vEnd = 0.101406246f;
	resources->m_records[47].m_index = texture;
	resources->SetPixelTextureRegion(5, 30, 27, 33, 47, 0.015625f, 0.015625f);
	resources->m_records[48].m_index = texture;
	resources->SetPixelTextureRegion(21, 21, 42, 42, 48, 0.015625f, 0.015625f);
	resources->m_records[49].m_index =
		g_displayRenderer->CreateTextureResource("Game Data\\HUD\\Text Box\\text box arrow.tga", 0, -1, 1, 1);
	resources->SetFullTextureRegion(49);
}

// FUNCTION: LEGORACERS2 0x00434d90
void ControllerEventRecordTable::SetPixelTextureRegion(
	LegoS32 p_left,
	LegoS32 p_top,
	LegoS32 p_right,
	LegoS32 p_bottom,
	LegoU32 p_index,
	LegoFloat p_scaleU,
	LegoFloat p_scaleV
)
{
	m_records[p_index].m_u = (p_left + 0.49f) * p_scaleU;
	m_records[p_index].m_v = 1.0f - (p_top + 0.49f) * p_scaleV;
	m_records[p_index].m_uEnd = (p_right - 0.49f) * p_scaleU;
	m_records[p_index].m_vEnd = 1.0f - (p_bottom - 0.49f) * p_scaleV;
}

// FUNCTION: LEGORACERS2 0x00434e00
void ControllerEventRecordTable::SetFullTextureRegion(LegoU32 p_index)
{
	m_records[p_index].m_u = 0.0f;
	m_records[p_index].m_v = 1.0f;
	m_records[p_index].m_uEnd = 1.0f;
	m_records[p_index].m_vEnd = 0.0f;
}

// FUNCTION: LEGORACERS2 0x00434e30
void __fastcall ReleaseControllerHudTextures(void* p_storage, void*)
{
	ControllerEventRecordTable* resources = (ControllerEventRecordTable*) p_storage;
	if ((resources->m_flags & 2) != 0) {
		resources->m_flags &= ~2u;
		g_displayRenderer->ReleaseTextureResourceReference(resources->m_records[40].m_index, 1);
		g_displayRenderer->ReleaseTextureResourceReference(resources->m_records[49].m_index, 1);
	}
}
