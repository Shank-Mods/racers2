#include "game/session/storysession.h"

#include "frontend/foyer/foyermanager.h"
#include "game/controller/gamecontrollerconfig.h"
#include "game/race/racemanager.h"
#include "game/race/racesupport.h"
#include "game/session/gamecontrollersession.h"

void __fastcall SetSecondarySessionName(void* p_object, void*, const GameControllerName* p_name, LegoS32 p_player);
void __fastcall InitializeGameControllerWord(LegoU32* p_word, void*);
__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_originalAddress);

// STUB: LEGORACERS2 0x00410a30
void StorySession::Reset()
{
	m_active = 1;
	m_magic = 0xb00bface;
	m_playerCount = g_gameControllerSession->m_unk0x00 != 1 ? 1 : 2;

	LegoS32 i;
	for (i = 0; i < m_playerCount; ++i) {
		SetSecondarySessionName(this, NULL, &g_gameControllerSettings->m_names[i], i);
	}
	for (i = 0; i < m_playerCount; ++i) {
		m_characters[i][0] = 0;
		m_characters[i][1] = 0;
		m_characters[i][2] = 0;
		m_characters[i][3] = 0;
	}
	for (i = 0; i < m_playerCount; ++i) {
		m_characterKinds[i] = 1;
	}
	for (i = 0; i < m_playerCount * 5; ++i) {
		*(LegoU32*) &m_cars[i] = 0;
	}

	m_unk0x1de0 = 0;
	m_unk0x1de4 = -1;
	m_mode = 1;
	m_unk0x1dec = 10;
	m_unk0x1df0 = 8;
	m_unk0x1df4.Clear();
	InitializeGameControllerWord(&m_unk0x1dfc, NULL);
	m_unk0x1e00 = 0;
	m_trackLocks.Initialize();
	InitializeGameControllerWord(&m_unk0x1e24, NULL);
	m_unk0x1e28 = 0.0f;
}

// STUB: LEGORACERS2 0x00410c30
void StorySessionPair::Clear()
{
	m_first = 0;
	m_second = 0;
}

// FUNCTION: LEGORACERS2 0x004110e0
void StorySession::ResetForNewGame()
{
	Reset();
	m_trackLocks.UnlockWorld(0);
	m_trackLocks.UnlockTrack(0, 1);
}

// Derives GameControllerSession +0x20 from how early the selected world was
// unlocked, clamped to [0.03, 1]. The meaning of the scale is not yet known.
// FUNCTION: LEGORACERS2 0x00411110
void StorySession::UpdateSessionScale()
{
	LegoS32 order = m_trackLocks.GetWorldUnlockOrder(g_gameControllerSession->m_selectedMode);
	GameControllerSession* session = g_gameControllerSession;
	LegoFloat scale = (LegoFloat) order * 0.14f + 0.3f;
	if (order == 0 && session->m_track == 1) {
		scale = 0.15f;
	}
	scale += m_unk0x1e28;
	if (session->m_selectedMode == 2 && session->m_track == 5) {
		scale -= 0.2f;
	}

	if (scale > 1.0f) {
		session->m_unk0x20 = 1.0f;
	}
	else if (scale < 0.03f) {
		session->m_unk0x20 = 0.03f;
	}
	else {
		session->m_unk0x20 = scale;
	}
}

// Menu action for New Game. Working name kept from the earlier placeholder.
// FUNCTION: LEGORACERS2 0x00411670
void StorySession::StartNewGame()
{
	ResetForNewGame();
	g_gameControllerSession->m_selectedMode = 0;
}

// The credits follow a won race on world 4's fifth track in the story. PS2
// StoryManager::DoINeedToPlayTheCredits.
// STUB: LEGORACERS2 0x004117a0
LegoBool32 StorySession::IsCreditsDue()
{
	GameControllerSession* session = g_gameControllerSession;
	if (session->m_unk0x04 == 0) {
		return FALSE;
	}
	if (session->m_selectedMode != 4) {
		return FALSE;
	}
	if (session->m_track != 5) {
		return FALSE;
	}
	if (g_gameController.m_state != 4) {
		return FALSE;
	}
	GameObject* winner = ((RaceManager*) g_gameController.m_raceManager)->m_winner;
	if (winner == NULL) {
		return FALSE;
	}
	return ((RaceRacer*) winner)->m_player == 1;
}

// A script trigger whose script carries a "$story" value asks whether that
// story scene may play now: values 1 and 2 only as the next step of the
// story (which they then advance), 3 to 6 once the story has reached them.
// Playing it tells the foyer manager. PS2 StoryManager::PlayStoryContinuationScript.
// STUB: LEGORACERS2 0x004119b0
LegoBool32 StorySession::PlayStoryContinuationScript(LegoS32 p_story)
{
	if (g_gameControllerSession->m_unk0x04 == 0) {
		return FALSE;
	}
	switch (p_story) {
	case 1:
	case 2:
		if (p_story != m_unk0x1de4) {
			return FALSE;
		}
		m_unk0x1de4 = p_story + 1;
		break;
	case 3:
	case 4:
	case 5:
	case 6:
		if (p_story > m_unk0x1de4) {
			return FALSE;
		}
		break;
	default:
		return FALSE;
	}
	NotifyFoyerStorySceneStarted(g_gameController.m_foyerManager, NULL, p_story);
	return TRUE;
}

// Story mode: records a player's win (track and world progress, boss and
// reward unlocks). Only story races (session mode 6) reach it; not
// recovered yet.
// STUB: LEGORACERS2 0x00411b10
void StorySession::RecordRaceResult(GameObject*)
{
	ReportUnfinishedFunction(0x00411b10);
}
