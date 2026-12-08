#include "frontend/resources/controllereventrecords.h"
#include "render/core/renderer.h"

// The menu box atlases are 128-pixel squares cut into nine pieces (the
// corners from top left clockwise, the edges from the top, the middle), in
// records 179.. (blue) and 188.. (red). Mode 1 (the character builder) adds
// the builder and tab pieces as whole textures (206..232), mode 2 (pause)
// the pause box pieces (197..205). Retail writes the regions in line until
// VC6's inline budget runs out, then calls SetFullTextureRegion.
// PS2 cOverlayTextureManager::LoadMenuBoxTextures.
// STUB: LEGORACERS2 0x004360d0
void ControllerEventRecordTable::LoadMenuBoxTextures(LegoU32 p_mode)
{
	if ((m_flags & 0x20) != 0) {
		return;
	}
	m_flags |= 0x20;
	LegoS32 texture = g_displayRenderer->CreateTextureResource(
		"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Standard\\Menu Box Blue.tga",
		0,
		-1,
		1,
		1
	);
	m_records[179].m_index = texture;
	SetPixelTextureRegion(0, 0, 63, 63, 179, 0.0078125f, 0.0078125f);
	m_records[180].m_index = texture;
	SetPixelTextureRegion(64, 0, 127, 63, 180, 0.0078125f, 0.0078125f);
	m_records[181].m_index = texture;
	SetPixelTextureRegion(64, 64, 127, 127, 181, 0.0078125f, 0.0078125f);
	m_records[182].m_index = texture;
	SetPixelTextureRegion(0, 64, 63, 127, 182, 0.0078125f, 0.0078125f);
	m_records[183].m_index = texture;
	SetPixelTextureRegion(62, 0, 65, 63, 183, 0.0078125f, 0.0078125f);
	m_records[184].m_index = texture;
	SetPixelTextureRegion(64, 62, 127, 65, 184, 0.0078125f, 0.0078125f);
	m_records[185].m_index = texture;
	SetPixelTextureRegion(62, 64, 65, 127, 185, 0.0078125f, 0.0078125f);
	m_records[186].m_index = texture;
	SetPixelTextureRegion(0, 62, 63, 65, 186, 0.0078125f, 0.0078125f);
	m_records[187].m_index = texture;
	SetPixelTextureRegion(62, 62, 65, 65, 187, 0.0078125f, 0.0078125f);
	if (p_mode == 1) {
		texture = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Standard\\Menu Box Red.tga",
			0,
			-1,
			1,
			1
		);
		m_records[188].m_index = texture;
		SetPixelTextureRegion(0, 0, 63, 63, 188, 0.0078125f, 0.0078125f);
		m_records[189].m_index = texture;
		SetPixelTextureRegion(64, 0, 127, 63, 189, 0.0078125f, 0.0078125f);
		m_records[190].m_index = texture;
		SetPixelTextureRegion(64, 64, 127, 127, 190, 0.0078125f, 0.0078125f);
		m_records[191].m_index = texture;
		SetPixelTextureRegion(0, 64, 63, 127, 191, 0.0078125f, 0.0078125f);
		m_records[192].m_index = texture;
		SetPixelTextureRegion(62, 0, 65, 63, 192, 0.0078125f, 0.0078125f);
		m_records[193].m_index = texture;
		SetPixelTextureRegion(64, 62, 127, 65, 193, 0.0078125f, 0.0078125f);
		m_records[194].m_index = texture;
		SetPixelTextureRegion(62, 64, 65, 127, 194, 0.0078125f, 0.0078125f);
		m_records[195].m_index = texture;
		SetPixelTextureRegion(0, 62, 63, 65, 195, 0.0078125f, 0.0078125f);
		m_records[196].m_index = texture;
		SetPixelTextureRegion(62, 62, 65, 65, 196, 0.0078125f, 0.0078125f);
		m_records[206].m_index =
			g_displayRenderer
				->CreateTextureResource("Game Data\\Frontend\\Ch Builder Bits\\ch top left.tga", 0, -1, 1, 1);
		SetFullTextureRegion(206);
		m_records[207].m_index =
			g_displayRenderer
				->CreateTextureResource("Game Data\\Frontend\\Ch Builder Bits\\ch top right.tga", 0, -1, 1, 1);
		SetFullTextureRegion(207);
		m_records[208].m_index =
			g_displayRenderer
				->CreateTextureResource("Game Data\\Frontend\\Ch Builder Bits\\ch bottom right.tga", 0, -1, 1, 1);
		SetFullTextureRegion(208);
		m_records[209].m_index =
			g_displayRenderer
				->CreateTextureResource("Game Data\\Frontend\\Ch Builder Bits\\ch bottom left.tga", 0, -1, 1, 1);
		SetFullTextureRegion(209);
		m_records[210].m_index =
			g_displayRenderer
				->CreateTextureResource("Game Data\\Frontend\\Ch Builder Bits\\ch top mid.tga", 0, -1, 1, 1);
		SetFullTextureRegion(210);
		m_records[211].m_index =
			g_displayRenderer->CreateTextureResource("Game Data\\Frontend\\Ch Builder Bits\\ch right.tga", 0, -1, 1, 1);
		SetFullTextureRegion(211);
		m_records[212].m_index =
			g_displayRenderer
				->CreateTextureResource("Game Data\\Frontend\\Ch Builder Bits\\ch bottom mid.tga", 0, -1, 1, 1);
		SetFullTextureRegion(212);
		m_records[213].m_index =
			g_displayRenderer->CreateTextureResource("Game Data\\Frontend\\Ch Builder Bits\\ch left.tga", 0, -1, 1, 1);
		SetFullTextureRegion(213);
		m_records[214].m_index =
			g_displayRenderer
				->CreateTextureResource("Game Data\\Frontend\\Ch Builder Bits\\ch middle.tga", 0, -1, 1, 1);
		SetFullTextureRegion(214);
		m_records[215].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Top left.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(215);
		m_records[216].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Top right.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(216);
		m_records[217].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Bottom right.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(217);
		m_records[218].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Bottom left.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(218);
		m_records[219].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Top.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(219);
		m_records[220].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Right.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(220);
		m_records[221].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Bottom.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(221);
		m_records[222].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Left.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(222);
		m_records[223].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Middle.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(223);
		m_records[224].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Top left.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(224);
		m_records[225].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Top right.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(225);
		m_records[226].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Bottom right.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(226);
		m_records[227].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Bottom left.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(227);
		m_records[228].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Top.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(228);
		m_records[229].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Right.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(229);
		m_records[230].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Bottom.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(230);
		m_records[231].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Left.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(231);
		m_records[232].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Middle.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(232);
	}
	else if (p_mode == 2) {
		m_records[197].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Top left.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(197);
		m_records[198].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Top right.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(198);
		m_records[199].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Bottom right.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(199);
		m_records[200].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Bottom left.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(200);
		m_records[201].m_index =
			g_displayRenderer
				->CreateTextureResource("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Top.tga", 0, -1, 1, 1);
		SetFullTextureRegion(201);
		m_records[202].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Right.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(202);
		m_records[203].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Bottom.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(203);
		m_records[204].m_index =
			g_displayRenderer
				->CreateTextureResource("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Left.tga", 0, -1, 1, 1);
		SetFullTextureRegion(204);
		m_records[205].m_index = g_displayRenderer->CreateTextureResource(
			"Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Middle.tga",
			0,
			-1,
			1,
			1
		);
		SetFullTextureRegion(205);
	}
}

// STUB: LEGORACERS2 0x00436af0
void ControllerEventRecordTable::ReleaseControllerBuilderTextures(LegoU32 p_mode)
{
	if ((m_flags & 0x20) == 0) {
		return;
	}
	m_flags &= ~0x20u;
	if (p_mode == 1) {
		for (LegoS32 i = 232; i >= 206; --i) {
			g_displayRenderer->ReleaseTextureResourceReference(m_records[i].m_index, 1);
		}
		g_displayRenderer->ReleaseTextureResourceReference(m_records[188].m_index, 1);
	}
	else if (p_mode == 2) {
		for (LegoS32 j = 205; j >= 197; --j) {
			g_displayRenderer->ReleaseTextureResourceReference(m_records[j].m_index, 1);
		}
	}
	g_displayRenderer->ReleaseTextureResourceReference(m_records[179].m_index, 1);
}
