#include "game/session/gamecontrollersessionqueries.h"
LegoU32 __fastcall GetFoyerModeProgressValue(const LegoU32*, void*, LegoU32);

#include "game/controller/gamecontrollerconfig.h"
#include "game/session/gamecontrollersession.h"
#include "game/session/storymanager.h"

#include <string.h>
LegoU32 __fastcall CountFoyerTrackAndBonusProgress(const LegoU32*, void*);

// FUNCTION: LEGORACERS2 0x0040afc0
GameControllerScore* __fastcall GetControllerTrackScore(void* p_scores, void*, LegoU32 p_world, LegoU32 p_track)
{
	return (GameControllerScore*) ((LegoU8*) p_scores + (p_world * 5 + p_track) * 0x18 - 0x18);
}

// FUNCTION: LEGORACERS2 0x0040afe0
GameControllerScore* __fastcall GetControllerWorldScore(void* p_scores, void*, LegoU32 p_world, LegoU32 p_index)
{
	return (GameControllerScore*) ((LegoU8*) p_scores + (p_index + p_world * 2 + 0x32) * 0x18);
}

// PS2 StoryData::GetCarCreationData: a player's car for one car set.
// FUNCTION: LEGORACERS2 0x00410bf0
GameControllerItemBlock* StoryManager::GetPlayerCar(LegoU32 p_player, LegoU32 p_carSet)
{
	return &m_current.m_cars[p_player * 5 + p_carSet];
}

// FUNCTION: LEGORACERS2 0x00410c10
const LegoU32* __fastcall GetSecondarySessionCharacter(void* p_state, void*, LegoU32 p_player, LegoU32* p_kind)
{
	*p_kind = *(LegoU32*) ((LegoU8*) p_state + 0x50 + p_player * 4);
	return (const LegoU32*) ((LegoU8*) p_state + (p_player + 3) * 0x10);
}

// FUNCTION: LEGORACERS2 0x00410f10
void __fastcall IncrementSecondaryModeProgress(LegoU32* p_progress, void*, LegoU32 p_mode)
{
	LegoU32 value = DecompThiscallFunction(&GetFoyerModeProgressValue, p_progress, p_mode);
	if ((LegoS32) value < 10) {
		LegoU32 shift = p_mode * 5;
		p_progress[0] = (p_progress[0] & ~(0xf << shift)) | (((value + 1) & 0xf) << shift);
	}
}

// FUNCTION: LEGORACERS2 0x00411690
void StoryManager::StartLoadedAdventure()
{
	memcpy(&m_current, &m_saved, sizeof(StorySession));
	for (LegoS32 player = 0; player < m_current.m_playerCount; ++player) {
		g_gameControllerSettings->SetPlayerName(&m_current.m_names[player], player);
	}
	g_gameControllerSession->m_selectedMode = m_current.m_unk0x1de0;
	g_gameControllerSession->m_mode = 7;
	m_current.m_mode = 0;
}

// FUNCTION: LEGORACERS2 0x00411760
LegoBool32 StoryManager::IsControllerBodyInputEnabled()
{
	GameControllerSession* session = GetGameControllerSession();
	if (session->m_unk0x04 == 0) {
		return FALSE;
	}
	if (session->m_selectedMode != 0) {
		return FALSE;
	}
	if (m_current.m_unk0x1e00 == 0) {
		return FALSE;
	}
	return (LegoS32) DecompThiscallFunction(&CountFoyerTrackAndBonusProgress, (const LegoU32*) &m_current.m_unk0x1df4) >= 35;
}
