// The race HUD (PS2 HUDManager and HUD): lap, place, timer, speed, power bar,
// weapon roulette, map dots, the checkpoint arrow and the end-of-race texts.
// See game/race/racehud.h for the two objects' layouts and states.
//
// All of this is a behavioural reconstruction from the retail code; the
// annotated functions are STUB because they have not been measured. Several
// HUD routines that predate this file live elsewhere under older names:
// ConfigureFoyerSceneObjectForController (0x0042f490, attaches a racer),
// ResetFoyerSceneObjectForExit (0x0042f600), SetFoyerSceneObjectLayer
// (0x004302c0), ClearFoyerSceneObjectOverlays (0x00432d90),
// PrepareFoyerSceneSelection (0x00433050), ResetFoyerSceneStateObjects
// (0x00433090) in frontend/foyer/foyermanagerstate.cpp, and
// GetSecondaryProgressLayoutPosition (0x0042dd40, a position of the table),
// RefreshSecondaryProgressWidget (0x00430090) and RefreshSecondaryModeWidgets
// (0x00433130) in frontend/secondary/secondarymanagerlifecycle.cpp.

#include "game/race/racehud.h"

#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "core/strings/charbuffer128.h"
#include "core/strings/charbuffer24.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "frontend/preview/cardisplay.h"
#include "frontend/resources/controllereventrecords.h"
#include "game/character/charactervisual.h"
#include "game/character/charactervisualbehavior.h"
#include "game/controller/gamecontroller.h"
#include "game/controller/gamecontrollerconfig.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/race/racemanager.h"
#include "game/race/racesupport.h"
#include "game/session/gamecontrollersession.h"
#include "game/session/gamecontrollersessionqueries.h"
#include "game/state/gamerandom.h"
#include "game/weapons/weaponcommon.h"
#include "game/weapons/weaponsmanager.h"
#include "game/world/checkpoints.h"
#include "io/files/winfile.h"
#include "io/text/token.h"
#include "math/floatpair.h"
#include "math/floatround.h"
#include "math/matrix3.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "network/networkapplayer.h"
#include "physics/dynamics/physicallifecycle.h"
#include "render/core/renderer.h"
#include "render/fonts/bitmapfontset.h"
#include "scene/objects/foyermodelrender.h"
#include "scene/terrain/terrain.h"

#include <math.h>
#include <new.h>
#include <stdio.h>
#include <string.h>
#include "game/modes/battlemanager.h"
#include "game/modes/bonusgamemanager.h"

// Defined with the older names listed above.
const LegoFloat* __fastcall GetSecondaryProgressLayoutPosition(const void*, void*, LegoU32); // 42dd40
void __fastcall RefreshSecondaryProgressWidget(void*, void*);                                // 430090
void ClearFoyerSceneObjectOverlays(GameObject*);                                             // 432d90
GameObject* __cdecl FindGameObjectByName(const LegoChar*, LegoU32, const LegoU32*);          // 4a37f0
LegoU32 __fastcall CountFoyerTrackAndBonusProgress(const LegoU32*, void*);                   // 410cb0
void* __fastcall FUN_0040b840(void*, void*);                                                 // 40b840

// In game/modes/bonusgamemanager.cpp.
void __fastcall SetBonusGameHudObjects(GameObject*, void*, const void*); // 497a90
// In frontend/resources/controllerhudtextures.cpp.
void __fastcall OverlayTextureManagerLoadHUDTextures(ControllerEventRecordTable*, void*, LegoU32); // 4342a0
void __fastcall ReleaseRaceHudTextures(ControllerEventRecordTable*, void*, LegoU32); // 434b20

extern LegoFloat g_currentSimulationStep;

// "mm:ss:hh" text; defined in frontend/secondary/secondarymenugeometry.cpp
// (0x004c1650, 0x004c16a0).
struct MenuTimeText {
	LegoChar m_text[9];
	MenuTimeText(LegoFloat, LegoChar);
	void FillDigits(LegoChar);
	void SetSeconds(LegoFloat);
};

// Retail passes the writable empty string at 0x00553888; its extent is unknown.
static LegoChar g_raceHudEmptyName[8] = "";

// The HUD's file-scope values, each built by its own start-up routine
// (markers in core/runtime/staticinitializers.h).
extern const LegoFloat g_raceHudSafeAreaFraction;
extern const LegoFloat g_raceHudArrowFlySpeed;
extern const LegoFloat g_raceHudFadeSeconds;

// Half the border outside the 92.5% safe area, kept twice; never read.
// GLOBAL: LEGORACERS2 0x0056bb50
static LegoFloat g_raceHudSafeMargin = (1.0f - g_raceHudSafeAreaFraction) * 0.5f;
// GLOBAL: LEGORACERS2 0x0056bb48
static FloatPair g_raceHudSafeMargins(g_raceHudSafeMargin, g_raceHudSafeMargin);

// The checkpoint arrow's place relative to the camera (one screen, split
// modes 1 and 2), its target offset and its offset in a race.
// GLOBAL: LEGORACERS2 0x0056bb78
static Vector3Value g_raceHudArrowOffset(0.0f, 11.0f, 20.0f);
// GLOBAL: LEGORACERS2 0x0056bbd0
static Vector3Value g_raceHudArrowOffsetHigh(0.0f, 15.0f, 20.0f);
// GLOBAL: LEGORACERS2 0x0056bbe0
static Vector3Value g_raceHudArrowOffsetLow(0.0f, 5.0f, 20.0f);
// GLOBAL: LEGORACERS2 0x0056bd18
static Vector3Value g_raceHudArrowRaceOffset(0.0f, 7.0f, -3.0f);
// GLOBAL: LEGORACERS2 0x0056bbc0
static Vector3Value g_raceHudArrowTargetOffset(0.0f, 8.0f, 0.0f);
// GLOBAL: LEGORACERS2 0x0056bc70
static LegoFloat g_raceHudArrowTravelRate = 1.0f / g_raceHudArrowFlySpeed;
// GLOBAL: LEGORACERS2 0x0056bc78
static LegoFloat g_raceHudFadeRate = 1.0f / g_raceHudFadeSeconds;

// Retail rounds with fistp in the current (round-to-nearest) mode.
static inline LegoS32 RoundRaceHudValue(LegoFloat p_value)
{
	LegoS32 result;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld p_value
		fistp result
	}
#else
	result = RoundToNearestEvenInt(p_value);
#endif
	return result;
}

static inline ControllerEventRecordTable* GetRaceHudRecords()
{
	return g_gameController.m_unk0x90;
}

static inline BitmapFont* GetRaceHudFont()
{
	return g_gameController.m_fontSet->m_fonts[3];
}

static inline const LegoFloat* GetRaceHudPosition(const RaceHudManager* p_manager, LegoU32 p_index)
{
	return GetSecondaryProgressLayoutPosition(&p_manager->m_positions, NULL, p_index);
}

static inline const LegoFloat* GetRaceHudPosition(const RaceHud* p_hud, LegoU32 p_index)
{
	return GetRaceHudPosition(p_hud->m_manager, p_index);
}

static inline RaceManager* GetRaceHudRaceManager()
{
	return (RaceManager*) g_gameController.m_raceManager;
}

static inline RaceRacer* GetRaceHudSessionRacer(GameControllerSession* p_session, LegoS32 p_index)
{
	return (RaceRacer*) p_session->m_unk0x28[p_index];
}

// The secondary manager's view flags: 0x400 a fixed camera, 0x800 mirrored.
static inline LegoU32 GetRaceHudViewFlags()
{
	LegoU8* manager = (LegoU8*) g_gameController.m_secondaryManager;
	LegoU8* view = *(LegoU8**) (manager + 0x17c);
	return *(LegoU32*) (view + 0x178);
}

// The embedded physical state of a model object (+0x58) and its slots.
struct RaceHudTransformDispatch {
	undefined m_unk0x00[0x14];
	const Vector3*(__fastcall* m_position)(void*, void*);                // 0x14
	const Matrix3*(__fastcall* m_rotation)(void*, void*);                // 0x18
	const Quaternion*(__fastcall* m_orientation)(void*, void*);          // 0x1c
	void(__fastcall* m_setPosition)(void*, void*, const Vector3*);       // 0x20
	void(__fastcall* m_setOrientation)(void*, void*, const Quaternion*); // 0x24
};

static inline void* GetRaceHudObjectState(GameObject* p_object)
{
	return (LegoU8*) p_object + 0x58;
}

static inline const RaceHudTransformDispatch* GetRaceHudTransform(void* p_state)
{
	return *(const RaceHudTransformDispatch**) p_state;
}

static inline const Vector3* GetRaceHudStatePosition(void* p_state)
{
	return DecompThiscall(&GetRaceHudTransform(p_state)->m_position, p_state);
}

static inline const Matrix3* GetRaceHudStateRotation(void* p_state)
{
	return DecompThiscall(&GetRaceHudTransform(p_state)->m_rotation, p_state);
}

static inline const Vector3* GetRaceHudObjectPosition(GameObject* p_object)
{
	return GetRaceHudStatePosition(GetRaceHudObjectState(p_object));
}

static inline BattleManager* GetRaceHudBattleManager()
{
	return (BattleManager*) g_gameController.m_battleManager;
}

static inline GameObject* GetRaceHudRacerMobile(RaceRacer* p_racer)
{
	return p_racer->m_mobile;
}

// The 21 words GlobalOverlaySprite::Initialize copies from +0x04.
struct RaceHudSpriteParameters {
	LegoFloat m_left;
	LegoFloat m_top;
	LegoFloat m_right;
	LegoFloat m_bottom;
	LegoFloat m_clip[4];
	LegoFloat m_tileWidth;
	LegoFloat m_tileHeight;
	LegoU32 m_color;
	ControllerEventRecord m_texture;
	LegoU32 m_type;
	LegoU32 m_unk0x48;
	LegoU32 m_alignment;
	LegoU32 m_unk0x50;
	LegoS32 m_listId;
};
DECOMP_SIZE_ASSERT(RaceHudSpriteParameters, 0x54);

// The 13 words GlobalOverlayRecord::InitializeFromParameters copies to +0x208.
struct RaceHudTextParameters {
	BitmapFont* m_font;
	LegoU32 m_color;
	LegoFloat m_position[2];
	LegoFloat m_clip[4];
	LegoU32 m_animationFlags;
	LegoS32 m_listId;
	LegoFloat m_scale;
	LegoFloat m_elapsed;
	LegoU32 m_type;
};
DECOMP_SIZE_ASSERT(RaceHudTextParameters, 0x34);

static void SetRaceHudSpriteRectangle(
	RaceHudSpriteParameters* p_parameters,
	const LegoFloat* p_position,
	const LegoFloat* p_size
)
{
	p_parameters->m_left = p_position[0];
	p_parameters->m_top = p_position[1];
	p_parameters->m_right = p_position[0] + p_size[0];
	p_parameters->m_bottom = p_position[1] + p_size[1];
}

static inline GlobalOverlaySprite* AllocateRaceHudSprite(const RaceHudSpriteParameters* p_parameters, LegoS32 p_listId)
{
	GlobalOverlaySprite* sprite = g_globalOverlayManager.AllocateSprite((const LegoU32*) p_parameters);
	sprite->SetVisible(0);
	sprite->SetList(p_listId);
	return sprite;
}

static inline void SetRaceHudSpriteTexture(GlobalOverlaySprite* p_sprite, const ControllerEventRecord* p_record)
{
	memcpy(&p_sprite->m_texture, p_record, sizeof(ControllerEventRecord));
}

// Places the map from the track's "cMapMarker1".."cMapMarker20" objects (the
// first three for this track give the origin and the two axis ends; without
// them the terrain bounds are used) and sizes the map sprite to the track's
// aspect. PS2 HUDManager::CalcMapParameters.
// PS2 cHUDManager::CalcMapParameters.
// STUB: LEGORACERS2 0x0042d270
void __fastcall HUDManagerCalcMapParameters(RaceHudManager* p_manager, void*)
{
	GameObject* markers[4];
	markers[0] = NULL;
	markers[1] = NULL;
	markers[2] = NULL;
	markers[3] = NULL;
	GameControllerSession* session = GetGameControllerSession();
	LegoS32 number = 0;
	while (TRUE) {
		LegoChar name[32] = "cMapMarker";
		++number;
		sprintf(name, "cMapMarker%d", number);
		CharBuffer24 markerName(name);
		GameObject* marker = FindGameObjectByName(markerName.m_data, 0, NULL);
		if (marker != NULL && *(LegoS32*) ((LegoU8*) marker + 0x64) == session->m_track) {
			markers[*(LegoS32*) ((LegoU8*) marker + 0x68) - 1] = marker;
		}
		if (number >= 20) {
			break;
		}
		LegoS32 index;
		for (index = 0; index < 4; ++index) {
			if (markers[index] == NULL) {
				break;
			}
		}
		if (index >= 4) {
			break;
		}
	}

	Terrain* terrain = (Terrain*) session->m_unk0x48;
	Vector3 origin;
	Vector3 across;
	Vector3 down;
	origin.m_x = 0.0f;
	origin.m_z = 0.0f;
	across.m_x = 1.0f;
	across.m_z = 1.0f;
	down.m_x = 2.0f;
	down.m_z = 2.0f;
	if (terrain != NULL) {
		Vector3 bound;
		origin = *terrain->GetMinimumBounds(&bound);
		down = *terrain->GetMaximumBounds(&bound);
		across.m_x = origin.m_x;
		across.m_z = down.m_z;
	}
	if (markers[0] != NULL) {
		origin = *(const Vector3*) ((LegoU8*) markers[0] + 0x58);
	}
	if (markers[1] != NULL) {
		across = *(const Vector3*) ((LegoU8*) markers[1] + 0x58);
	}
	if (markers[2] != NULL) {
		down = *(const Vector3*) ((LegoU8*) markers[2] + 0x58);
	}

	p_manager->m_mapOrigin[0] = origin.m_x;
	p_manager->m_mapOrigin[1] = origin.m_z;
	LegoFloat dx = down.m_x - across.m_x;
	LegoFloat dz = down.m_z - across.m_z;
	LegoFloat width = (LegoFloat) sqrt(dz * dz + 0.0f * 0.0f + dx * dx);
	dx = origin.m_x - across.m_x;
	dz = origin.m_z - across.m_z;
	LegoFloat height = (LegoFloat) sqrt(dz * dz + 0.0f * 0.0f + dx * dx);
	LegoFloat ux = down.m_x - origin.m_x;
	LegoFloat uz = down.m_z - origin.m_z;
	LegoFloat inverse = 1.0f / (uz * uz + ux * ux);
	p_manager->m_mapAxis[0] = (ux * width - uz * height) * inverse;
	p_manager->m_mapAxis[1] = (ux * height + uz * width) * inverse;
	LegoFloat ratio = height / width;

	const LegoFloat* size = GetRaceHudPosition(p_manager, g_gameController.m_state == 5 ? 0x42 : 0xf);
	p_manager->m_mapSize[0] = size[0];
	p_manager->m_mapSize[1] = size[1];
	LegoFloat aspect = p_manager->m_mapSize[1] / p_manager->m_mapSize[0];
	LegoFloat scale = 0.75f;
	if (session->m_unk0x1c == 1) {
		scale = 0.375f;
	}
	else if (session->m_unk0x1c == 2) {
		scale = 1.5f;
	}
	if (scale * aspect < ratio) {
		p_manager->m_mapSize[0] = scale * p_manager->m_mapSize[1] / ratio;
	}
	else {
		p_manager->m_mapSize[1] = ratio * p_manager->m_mapSize[0] / scale;
	}
	p_manager->m_mapScale[0] = p_manager->m_mapSize[0] / width;
	p_manager->m_mapScale[1] = p_manager->m_mapSize[1] / height;
}

// World position to an offset from the map sprite's centre, clamped to it.
// The second coordinate is x * axis1 - z * axis0, as retail computes it.
// STUB: LEGORACERS2 0x0042d5f0
void RaceHudManager::MapPosition(const Vector3* p_position, LegoFloat* p_result)
{
	LegoFloat x = p_position->m_x - m_mapOrigin[0];
	LegoFloat z = p_position->m_z - m_mapOrigin[1];
	p_result[0] = x * m_mapAxis[0] + z * m_mapAxis[1];
	p_result[1] = x * m_mapAxis[1] - z * m_mapAxis[0];
	p_result[0] = m_mapScale[0] * p_result[0];
	p_result[1] = m_mapScale[1] * p_result[1];
	if (p_result[0] < 0.0f) {
		p_result[0] = 0.0f;
	}
	else if (p_result[0] > m_mapSize[0]) {
		p_result[0] = m_mapSize[0];
	}
	if (p_result[1] < 0.0f) {
		p_result[1] = 0.0f;
	}
	else if (p_result[1] > m_mapSize[1]) {
		p_result[1] = m_mapSize[1];
	}
	p_result[0] = p_result[0] - m_mapSize[0] * 0.5f;
	p_result[1] = p_result[1] - m_mapSize[1] * 0.5f;
}

// Moves the map dots (sprites 18..) to every racer; this HUD's racer is red.
// In battle the dots use the racers themselves and this racer is blue.
// STUB: LEGORACERS2 0x0042d6e0
void RaceHud::UpdateMapDots()
{
	GameControllerSession* session = GetGameControllerSession();
	LegoFloat position[2];
	LegoU32 color;
	if (g_gameController.m_state != 5) {
		CheckPointSupervisor* supervisor = GetRaceHudRaceManager()->m_checkPoints;
		CheckPointRacer* record = supervisor->m_racers;
		for (LegoS32 index = 0; index < session->m_unk0x18; ++index, ++record) {
			RaceRacer* racer = GetRaceHudSessionRacer(session, index);
			GlobalOverlaySprite* dot = m_sprites[18 + index];
			LegoU32* network = (LegoU32*) racer->m_ghost;
			if (network != NULL && *(LegoU32*) ((LegoU8*) network + 0x46530) == 2 && network[0] == 0) {
				dot->SetVisible(0);
				continue;
			}
			dot->SetVisible(1);
			if (index >= supervisor->m_racerCount || record == NULL) {
				continue;
			}
			Vector3 location = *GetRaceHudObjectPosition(record->m_racer);
			m_manager->MapPosition(&location, position);
			const LegoFloat* centre = GetRaceHudPosition(this, 0xe);
			position[0] = position[0] + centre[0];
			position[1] = position[1] + centre[1];
			dot->SetPosition(position);
			color = record == m_progress ? 0xff0000ff : 0xffffffff;
			dot->SetColor(&color);
		}
		return;
	}

	for (LegoS32 racerIndex = 0; racerIndex < session->m_unk0x18; ++racerIndex) {
		GameObject* racer = (GameObject*) session->m_unk0x28[racerIndex];
		typedef const Vector3*(__fastcall * PositionSlot)(GameObject*, void*);
		PositionSlot* slots = (PositionSlot*) racer->m_vtable;
		Vector3 location = *DecompThiscall(&slots[0x54 / 4], racer);
		m_manager->MapPosition(&location, position);
		const LegoFloat* centre = GetRaceHudPosition(this, 0x3a);
		position[0] = position[0] + centre[0];
		position[1] = position[1] + centre[1];
		m_sprites[18 + racerIndex]->SetPosition(position);
		color = m_racer == (RaceRacer*) racer ? 0xffff0000 : 0xffffffff;
		m_sprites[18 + racerIndex]->SetColor(&color);
	}
}

// Reads the positions file for the current split mode and language.
// PS2 HUDPositions::InitialiseHUDPositions.
// FUNCTION: LEGORACERS2 0x0042d9c0
void __fastcall InitializeRaceHudPositions(RaceHudPositions* p_positions, void*)
{
	CharBuffer128 path;
	p_positions->GetHUDPosFileName(path.m_data);
	p_positions->ReadHUDPositionsFromFile(path.m_data);
}

// "game data\HUD\Positions\HUD Positions[ SplitH][ <language>].txt".
// PS2 HUDPositions::GetHUDPosFileName.
// PS2 cHUDPositions::GetHUDPosFileName.
// STUB: LEGORACERS2 0x0042da00
void RaceHudPositions::GetHUDPosFileName(LegoChar* p_path)
{
	// Retail 0x0056bb58.
	static LegoChar split[16];
	// Retail 0x0056bb68.
	static LegoChar language[16];
	split[0] = 0;
	language[0] = 0;
	switch (GetGameControllerSession()->m_unk0x1c) {
	case 1:
		strcpy(split, " SplitH");
		break;
	}
	switch (GetGameControllerSettings()->m_language) {
	case 0:
		strcpy(language, " Danish");
		break;
	case 1:
		strcpy(language, " Dutch");
		break;
	case 4:
		strcpy(language, " French");
		break;
	case 5:
		strcpy(language, " German");
		break;
	case 6:
		strcpy(language, " Italian");
		break;
	case 7:
		strcpy(language, " Spanish");
		break;
	case 8:
		strcpy(language, " Swedish");
		break;
	}
	sprintf(p_path, "game data\\HUD\\Positions\\HUD Positions%s%s.txt", split, language);
}

// One entry per line with at least one number: up to two numbers, then an
// optional "POS" word. "//" ends a line. FUN_0045dcb0 moves the file cursor
// past a line and says whether it holds tokens; the tokens are then read
// with a second cursor from the line's start (retail keeps the copy at
// [esp+0x20], 0x0042dbbb). PS2 HUDPositions::ReadHUDPositionsFromFile.
// PS2 cHUDPositions::ReadHUDPositionsFromFile.
// STUB: LEGORACERS2 0x0042db40
void RaceHudPositions::ReadHUDPositionsFromFile(const LegoChar* p_path)
{
	WinFile file(p_path, 0, NULL);
	DWORD size = file.GetManagedSize();
	LegoChar* data = (LegoChar*) GetMemoryHeap()->Allocate(size, "HUD positions read-in");
	file.Read(data, size, 1);
	LegoChar* end = data + size - 1;
	LegoChar* cursor = data;
	LegoS32 entry = 0;
	LegoFloat* value = m_values[0];
	LegoU32* flag = m_isPosition;
	while (cursor < end) {
		LegoChar* line = cursor;
		if (FUN_0045dcb0(&cursor, end) != 0) {
			continue;
		}
		LegoS32 numbers = 0;
		while (TRUE) {
			LegoChar token[256];
			token[0] = 0;
			FUN_0045de20(&line, end, token, FALSE, TRUE, TRUE);
			LegoChar first = token[0];
			if (first == 0) {
				break;
			}
			if (first == '/') {
				if (token[1] == '/') {
					break;
				}
			}
			else if (first >= '0' && first <= '9') {
				LegoFloat number = this->ParseRaceHudPositionNumber(token);
				if (numbers == 0) {
					value[0] = number;
				}
				else if (numbers == 1) {
					value[1] = number;
				}
				++numbers;
				continue;
			}
			*flag = strncmp(token, "POS", 3) == 0 ? 1 : 0;
			break;
		}
		if (numbers > 0) {
			++entry;
			value += 2;
			++flag;
			if (entry >= 73) {
				break;
			}
		}
	}
	GetMemoryHeap()->Free(data);
}

// FUNCTION: LEGORACERS2 0x0042dcb0
LegoFloat RaceHudPositions::ParseRaceHudPositionNumber(const LegoChar* p_text)
{
	LegoFloat whole = 0.0f;
	while (*p_text != '.' && *p_text != 0 && *p_text >= '0' && *p_text <= '9') {
		LegoS32 digit = *p_text - '0';
		whole = whole * 10.0f + (LegoFloat) digit;
		p_text += 1;
	}
	LegoFloat fraction = 0.0f;
	LegoFloat scale = 1.0f;
	if (*p_text == '.') {
		p_text += 1;
		while (*p_text != 0 && *p_text >= '0' && *p_text <= '9') {
			LegoS32 fractionDigit = *p_text - '0';
			scale *= 0.1f;
			fraction = fraction + (LegoFloat) fractionDigit * scale;
			p_text++;
		}
	}
	return fraction + whole;
}

struct RaceHudDispatch {
	GameObjectDispatchView m_object;
	GameObjectDispatchView::Value m_size;
};
GameObject* __fastcall DestroyRaceHud(GameObject*, void*, LegoU32);
void __fastcall InitializeRaceHud(GameObject*, void*);
LegoU32 __fastcall HUDUpdateObject(GameObject*, void*, LegoFloat);
void __fastcall HUDShutDownObject(GameObject*, void*);
// Retail slot +0x50 is 0x004472f0, shared with LegoNormalRacer (both are 0x208
// bytes); defined in game/race/legonormalracer.cpp.
LegoU32 __fastcall GetLegoNormalRacerSize(GameObject*, void*);
// GLOBAL: LEGORACERS2 0x00530788
static const RaceHudDispatch g_raceHudDispatch = {
	{&DestroyRaceHud,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeRaceHud,
	 &GameObjectBaseTrue,
	 (LegoU32(__fastcall*)(GameObject*, void*, LegoU32)) &HUDUpdateObject,
	 &HUDShutDownObject,
	 &GameObjectBaseZero,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseDrawChild,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 &GameObjectBaseNoOpOneArgument},
	&GetLegoNormalRacerSize
};

// The template's +0x34 is the owning manager.
struct RaceHudTemplate {
	GameObjectTemplate m_base;
	RaceHudManager* m_manager;
};
DECOMP_SIZE_ASSERT(RaceHudTemplate, 0x38);

// PS2 HUD::HUD.
// STUB: LEGORACERS2 0x0042dfa0
RaceHud* __fastcall ConstructRaceHud(void* p_storage, void*, GameObjectTemplate* p_template)
{
	RaceHud* hud = (RaceHud*) new (p_storage) GameObject(e_gameObjectClass9, p_template, NULL);
	hud->m_state = 7;
	*(LegoU32*) &hud->m_time = 0;
	hud->m_racer = NULL;
	hud->m_manager = ((RaceHudTemplate*) p_template)->m_manager;
	hud->m_progress = NULL;
	hud->m_camera = NULL;
	hud->m_arrow = NULL;
	*(LegoU32*) &hud->m_arrowTime = 0;
	hud->m_arrowMode = 0;
	hud->m_arrowTarget = 0;
	*(LegoU32*) &hud->m_power = 0;
	*(LegoU32*) &hud->m_weaponTime = 0;
	*(LegoU32*) &hud->m_weaponFlashTime = 0;
	hud->m_weaponFlashCount = 0;
	hud->m_spinSound = NULL;
	hud->m_weaponState = -1;
	hud->m_vtable = &g_raceHudDispatch.m_object;
	memset(hud->m_texts, 0, sizeof(hud->m_texts));
	memset(hud->m_sprites, 0, sizeof(hud->m_sprites));
	return hud;
}

// FUNCTION: LEGORACERS2 0x0042e040
GameObject* __fastcall DestroyRaceHud(GameObject* p_object, void*, LegoU32 p_flags)
{
	((RaceHud*) p_object)->Destruct();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// FUNCTION: LEGORACERS2 0x0042e060
void RaceHud::Destruct()
{
	m_vtable = &g_raceHudDispatch.m_object;
	GameObject::~GameObject();
}

// The 3D checkpoint arrow (0x194 bytes): a foyer model object plus the fields
// set up below (see its constructor).
struct RaceHudArrow : FoyerModelRenderObject {
	RaceHudArrow(GameObjectType p_type, GameObjectTemplate* p_template);

	LegoU32 m_unk0x180;
	LegoU32 m_unk0x184;
	LegoU32 m_unk0x188;
	LegoS32 m_material; // 0x18c, -1 until set up
	LegoU32 m_atCamera; // 0x190
};
DECOMP_SIZE_ASSERT(RaceHudArrow, 0x194);

// Creates the checkpoint arrow (race and foyer HUDs), the 17 text records,
// the HUD sprites and the "Power spin" sound. PS2 HUD::InitialiseObject.
// Retail 0x0042e070 (inside the inventory entry at 0x0042e060).
void __fastcall InitializeRaceHud(GameObject* p_object, void*)
{
	RaceHud* hud = (RaceHud*) p_object;
	hud->GameObject::Initialize();
	RaceHudManager* manager = hud->m_manager;
	GameControllerSession* session = GetGameControllerSession();

	if (manager->m_mode == 0 || manager->m_mode == 2) {
		LegoChar arrowName[64];
		sprintf(arrowName, "%s CPArrow", hud->m_first.m_data);
		CharBuffer128 arrowPath("game data\\HUD\\3D arrow\\3d arrow.md2");
		FoyerModelRenderTemplate arrowTemplate;
		arrowTemplate.m_base.m_flags = 0x200e;
		arrowTemplate.m_base.m_first = CharBuffer24(arrowName);
		arrowTemplate.m_base.m_second = CharBuffer24(g_raceHudEmptyName);
		arrowTemplate.m_physical.m_position.m_x = 0.0f;
		arrowTemplate.m_physical.m_position.m_y = 0.0f;
		arrowTemplate.m_physical.m_position.m_z = 0.0f;
		arrowTemplate.m_physical.m_orientation.m_x = 0.0f;
		arrowTemplate.m_physical.m_orientation.m_y = 0.0f;
		arrowTemplate.m_physical.m_orientation.m_z = 0.0f;
		arrowTemplate.m_physical.m_orientation.m_w = 1.0f;
		arrowTemplate.m_physical.m_contactFriction = 0.0f;
		arrowTemplate.m_physical.m_contactResponse = 0.0f;
		arrowTemplate.m_physical.m_propertyIndex = 0;
		arrowTemplate.m_physical.m_mass = 1.0f;
		arrowTemplate.m_physical.m_inertia.m_x = 1.0f;
		arrowTemplate.m_physical.m_inertia.m_y = 1.0f;
		arrowTemplate.m_physical.m_inertia.m_z = 1.0f;
		memcpy(arrowTemplate.m_path, arrowPath.m_data, sizeof(arrowTemplate.m_path));
		arrowTemplate.m_childFlags = 0;
		hud->m_arrow = new RaceHudArrow(e_gameObjectClass9, &arrowTemplate.m_base);
		hud->m_arrow->m_vtable->m_initialize(hud->m_arrow, NULL);
		hud->m_arrow->m_flags |= 0x400000;
	}

	RaceHudTextParameters text;
	text.m_font = GetRaceHudFont();
	text.m_color = 0x00ffffff;
	text.m_position[0] = 0.0f; // retail leaves these two words uninitialised
	text.m_position[1] = 0.0f;
	text.m_clip[0] = 0.0f;
	text.m_clip[1] = 0.0f;
	text.m_clip[2] = 1.0f;
	text.m_clip[3] = 1.0f;
	text.m_animationFlags = 0;
	text.m_listId = 0;
	text.m_scale = 1.0f;
	text.m_elapsed = 0.0f;
	text.m_type = 0;
	for (LegoS32 textIndex = 0; textIndex < 17; ++textIndex) {
		hud->m_texts[textIndex] = g_globalOverlayManager.AllocateRecord((const LegoU32*) &text, -1);
	}

	ControllerEventRecordTable* records = GetRaceHudRecords();
	RaceHudSpriteParameters sprite;
	sprite.m_tileWidth = 0.0f; // retail leaves the tile size uninitialised
	sprite.m_tileHeight = 0.0f;
	sprite.m_color = 0xffffffff;
	FUN_0040b840(&sprite.m_texture, NULL);
	sprite.m_left = 0.0f;
	sprite.m_top = 0.0f;
	sprite.m_right = 0.0f;
	sprite.m_bottom = 0.0f;
	sprite.m_clip[0] = 0.0f;
	sprite.m_clip[1] = 0.0f;
	sprite.m_clip[2] = 1.0f;
	sprite.m_clip[3] = 1.0f;
	sprite.m_type = 0;
	sprite.m_unk0x48 = 0;
	sprite.m_alignment = 0;
	sprite.m_unk0x50 = 0;
	sprite.m_listId = 0;

	// 0..2: the place, lap and time panels.
	static const LegoU32 panelRecords[3] = {1, 3, 5};
	for (LegoS32 panel = 0; panel < 3; ++panel) {
		SetRaceHudSpriteRectangle(&sprite, GetRaceHudPosition(hud, panel * 2), GetRaceHudPosition(hud, panel * 2 + 1));
		sprite.m_color = 0x00ffffff;
		sprite.m_texture = records->m_records[panelRecords[panel]];
		sprite.m_unk0x48 = 7;
		sprite.m_type = 0;
		sprite.m_alignment = 0;
		hud->m_sprites[panel] = AllocateRaceHudSprite(&sprite, 2);
	}

	// 3..8: the power bar's cells (five are used).
	LegoFloat step[2];
	const LegoFloat* cell = GetRaceHudPosition(hud, 7);
	step[0] = cell[0] * 0.2f;
	step[1] = cell[1];
	const LegoFloat* start = GetRaceHudPosition(hud, 6);
	sprite.m_left = start[0];
	sprite.m_right = start[0] + step[0];
	sprite.m_top = start[1];
	sprite.m_bottom = start[1] + step[1];
	sprite.m_color = 0x00ffffff;
	sprite.m_texture = records->m_records[21];
	sprite.m_unk0x48 = 7;
	sprite.m_type = 0;
	sprite.m_alignment = 0;
	for (LegoS32 power = 0; power < 6; ++power) {
		hud->m_sprites[3 + power] = AllocateRaceHudSprite(&sprite, 2);
		sprite.m_left = sprite.m_left + step[0];
		sprite.m_right = sprite.m_right + step[0];
	}
	*(LegoU32*) &hud->m_shownSpeed = 0;
	hud->m_speedHoldTime = 1.0f;

	// 10..12: the speed digits.
	cell = GetRaceHudPosition(hud, 0x13);
	step[0] = cell[0] * 0.333333343f;
	step[1] = cell[1];
	start = GetRaceHudPosition(hud, 0x12);
	sprite.m_left = start[0];
	sprite.m_right = start[0] + step[0];
	sprite.m_top = start[1];
	sprite.m_bottom = start[1] + step[1];
	sprite.m_texture = records->m_records[30];
	for (LegoS32 digit = 0; digit < 3; ++digit) {
		hud->m_sprites[10 + digit] = AllocateRaceHudSprite(&sprite, 1);
		sprite.m_left = step[0] + sprite.m_left;
		sprite.m_right = step[0] + sprite.m_right;
	}

	// 9: the gold brick of the story mode.
	if (session->m_unk0x04 != 0) {
		SetRaceHudSpriteRectangle(&sprite, GetRaceHudPosition(hud, 8), GetRaceHudPosition(hud, 9));
		sprite.m_texture = records->m_records[6];
		sprite.m_color = 0x00ffffff;
		sprite.m_unk0x48 = 7;
		sprite.m_type = 0;
		sprite.m_alignment = 0;
		hud->m_sprites[9] = AllocateRaceHudSprite(&sprite, 2);
	}

	if (manager->m_mode == 0) {
		// 13: the place digit.
		SetRaceHudSpriteRectangle(
			&sprite,
			GetRaceHudPosition(hud, session->m_mode == 3 ? 0x3b : 0x14),
			GetRaceHudPosition(hud, 0x15)
		);
		sprite.m_texture = records->m_records[31];
		hud->m_sprites[13] = AllocateRaceHudSprite(&sprite, 1);

		// 14, 15: the weapon roulette's two icons.
		SetRaceHudSpriteRectangle(&sprite, GetRaceHudPosition(hud, 0xc), GetRaceHudPosition(hud, 0xd));
		sprite.m_texture = records->m_records[7];
		sprite.m_color = 0x00ffffff;
		sprite.m_unk0x48 = 7;
		sprite.m_type = 0;
		sprite.m_alignment = 1;
		hud->m_sprites[14] = AllocateRaceHudSprite(&sprite, 2);
		hud->m_sprites[15] = AllocateRaceHudSprite(&sprite, 2);

		// 16: the target marker.
		LegoFloat origin[2];
		origin[0] = 0.0f;
		origin[1] = 0.0f;
		SetRaceHudSpriteRectangle(&sprite, origin, GetRaceHudPosition(hud, 0x11));
		sprite.m_texture = records->m_records[27];
		sprite.m_unk0x48 = 7;
		sprite.m_alignment = 1;
		hud->m_sprites[16] = AllocateRaceHudSprite(&sprite, 2);

		// 17: the map.
		if (session->m_mode != 3) {
			SetRaceHudSpriteRectangle(&sprite, GetRaceHudPosition(hud, 0xe), GetRaceHudPosition(hud, 0xf));
		}
		else {
			SetRaceHudSpriteRectangle(&sprite, GetRaceHudPosition(hud, 0x41), GetRaceHudPosition(hud, 0x42));
		}
		sprite.m_color = 0x00ffffff;
		sprite.m_texture = records->m_records[28];
		sprite.m_unk0x48 = 7;
		sprite.m_type = 0;
		sprite.m_alignment = 1;
		hud->m_sprites[17] = AllocateRaceHudSprite(&sprite, 2);

		// 18..25: the map dots, 26..33: the other racers' weapon icons.
		SetRaceHudSpriteRectangle(&sprite, origin, GetRaceHudPosition(hud, 0x10));
		sprite.m_color = 0x00ffffff;
		sprite.m_texture = records->m_records[29];
		sprite.m_unk0x48 = 7;
		sprite.m_type = 0;
		sprite.m_alignment = 1;
		for (LegoS32 dot = 0; dot < 8; ++dot) {
			hud->m_sprites[18 + dot] = AllocateRaceHudSprite(&sprite, 3);
		}
		sprite.m_unk0x48 = 7;
		sprite.m_alignment = 1;
		for (LegoS32 icon = 0; icon < 8; ++icon) {
			hud->m_sprites[26 + icon] = AllocateRaceHudSprite(&sprite, 2);
		}
	}

	if (manager->m_mode == 1) {
		// 34..58: the bonus game's own sprites, handed to the bonus manager.
		RaceHudSpriteParameters bonus;
		bonus.m_tileWidth = 0.0f;
		bonus.m_tileHeight = 0.0f;
		bonus.m_clip[0] = 0.0f;
		bonus.m_clip[1] = 0.0f;
		bonus.m_clip[2] = 1.0f;
		bonus.m_clip[3] = 1.0f;
		bonus.m_type = 0;
		bonus.m_unk0x48 = 0;
		bonus.m_alignment = 0;
		bonus.m_unk0x50 = 0;
		bonus.m_listId = 0;
		SetRaceHudSpriteRectangle(&bonus, GetRaceHudPosition(hud, 0x41), GetRaceHudPosition(hud, 0x42));
		// Retail reads the path through the pointer at 0x0053fc4c.
		static const LegoChar* const bonusMapPath = "Game Data\\HUD\\Bonus Games\\map.tga";
		bonus.m_texture.m_u = 0.0f;
		bonus.m_texture.m_v = 1.0f;
		bonus.m_texture.m_uEnd = 1.0f;
		bonus.m_texture.m_vEnd = 0.0f;
		LegoS32 bonusTexture = g_displayRenderer->CreateTextureResource(bonusMapPath, 0, -1, 1, 1);
		bonus.m_texture.m_index = bonusTexture;
		bonus.m_unk0x48 = 7;
		bonus.m_color = 0x00ffffff;
		hud->m_sprites[34] = g_globalOverlayManager.AllocateSprite((const LegoU32*) &bonus);
		hud->m_sprites[34]->SetVisible(0);
		bonus.m_unk0x48 = 0;
		bonus.m_color = 0xffffffff;
		for (LegoS32 piece = 0; piece < 24; ++piece) {
			hud->m_sprites[35 + piece] = g_globalOverlayManager.AllocateSprite((const LegoU32*) &bonus);
			hud->m_sprites[35 + piece]->SetList(2);
			hud->m_sprites[35 + piece]->SetVisible(0);
		}
		hud->m_sprites[57]->SetList(3);
		struct {
			GlobalOverlaySprite** m_pieces;
			GlobalOverlaySprite* m_map;
			GlobalOverlaySprite** m_markers;
			GlobalOverlaySprite* m_marker;
			GlobalOverlaySprite* m_last;
			GlobalOverlaySprite* m_first;
			GlobalOverlayRecord* m_text;
			LegoS32 m_texture;
		} objects;
		objects.m_pieces = &hud->m_sprites[36];
		objects.m_map = hud->m_sprites[34];
		objects.m_markers = &hud->m_sprites[41];
		objects.m_marker = hud->m_sprites[57];
		objects.m_last = hud->m_sprites[58];
		objects.m_first = hud->m_sprites[35];
		objects.m_text = hud->m_texts[6];
		objects.m_texture = bonusTexture;
		SetBonusGameHudObjects(g_gameController.m_bonusGameManager, NULL, &objects);
	}

	AudioService* audio = GetAudioService(1);
	CharBuffer24 soundName("Power spin");
	// Retail: function-local statics at 0x0056bc98 (path) and 0x0056bd38
	// (template), guard byte 0x0056bd30.
	static CharBuffer128 soundPath("Game Data\\sounds\\front end\\Powrspin.vag");
	static AudioSourceTemplate sound = MakeAudioSourceTemplate(hud->m_first, soundName, soundPath);
	sound.m_flags[1] = 0;
	DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &sound, (LegoU32) hud, 0);
	hud->m_spinSound = DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) hud, (LPCSTR) soundName.m_data);
}

void __fastcall InitializeRaceHudArrow(GameObject*, void*);
void __fastcall RemoveRaceHudArrow(GameObject*, void*);
void __fastcall DrawRaceHudArrow(GameObject*, void*);

// Retail table 0x00530830 (20 slots). Its destroy slot is the character head's,
// whose destructor puts the head tables back before the shared clean-up.
// GLOBAL: LEGORACERS2 0x00530830
static const GameObjectDispatchView g_raceHudArrowDispatch = {
	&DestroyCharacterVisualHead,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeRaceHudArrow,
	&GameObjectBaseTrue,
	&GameObjectBaseZeroOneArgument,
	&RemoveRaceHudArrow,
	&IntegrateFoyerModelRenderMotion,
	&ApplyFoyerModelRenderForces,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&DrawRaceHudArrow,
	&GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	(GameObjectDispatchView::Update) &UpdateFoyerModelRenderRegion
};

// Retail table 0x005307e0: the same slots as the character head's.
#define RACE_HUD_ARROW_CALLBACK(p_function) ((void(__cdecl*)())(p_function))
// GLOBAL: LEGORACERS2 0x005307e0
static const PhysicalLifecycleDispatch g_raceHudArrowLifecycleDispatch = {
	{RACE_HUD_ARROW_CALLBACK(&IsLifecycleActive),
	 RACE_HUD_ARROW_CALLBACK(&GetLifecycleParentValue),
	 RACE_HUD_ARROW_CALLBACK(&GameObjectBaseTrue),
	 RACE_HUD_ARROW_CALLBACK(&CarDisplayLifecycleCopyTargetData),
	 RACE_HUD_ARROW_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 RACE_HUD_ARROW_CALLBACK(&GetLifecyclePosition),
	 RACE_HUD_ARROW_CALLBACK(&GetLifecycleRotation),
	 RACE_HUD_ARROW_CALLBACK(&GetLifecycleOrientation),
	 RACE_HUD_ARROW_CALLBACK(&SetLifecyclePosition),
	 RACE_HUD_ARROW_CALLBACK(&SetLifecycleOrientation),
	 RACE_HUD_ARROW_CALLBACK(&GetLifecycleParent),
	 RACE_HUD_ARROW_CALLBACK(&IntegrateFoyerLifecycleMotion),
	 RACE_HUD_ARROW_CALLBACK(&ApplyFoyerLifecycleForces),
	 RACE_HUD_ARROW_CALLBACK(&GameObjectBaseZeroOneArgument),
	 RACE_HUD_ARROW_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 RACE_HUD_ARROW_CALLBACK(&GameObjectBaseNoOpTwoArguments),
	 RACE_HUD_ARROW_CALLBACK(&CaptureLifecycleTransform),
	 RACE_HUD_ARROW_CALLBACK(&GetCapturedLifecycleTransform),
	 RACE_HUD_ARROW_CALLBACK(&DestroyCharacterVisualHeadLifecycle),
	 RACE_HUD_ARROW_CALLBACK(&ClearLifecycleMotion)}
};
#undef RACE_HUD_ARROW_CALLBACK

// The 3D checkpoint arrow: the character head's model object (0x18c bytes)
// plus its overlay material (+0x18c, -1 until set up) and a flag (+0x190) that
// draws it at the camera.
// FUNCTION: LEGORACERS2 0x0042f140
RaceHudArrow::RaceHudArrow(GameObjectType p_type, GameObjectTemplate* p_template)
	: FoyerModelRenderObject(p_type, p_template)
{
	m_unk0x184 = 1;
	m_unk0x180 = 0;
	m_unk0x188 = 0;
	m_atCamera = 0;
	m_material = -1;
	m_vtable = &g_raceHudArrowDispatch;
	*(const PhysicalLifecycleDispatch**) ((LegoU8*) this + 0x58) = &g_raceHudArrowLifecycleDispatch;
}

// PS2 HUD::ShutDownObject.
// PS2 cHUD::ShutDownObject.
// FUNCTION: LEGORACERS2 0x0042f3f0
void __fastcall HUDShutDownObject(GameObject* p_object, void*)
{
	RaceHud* hud = (RaceHud*) p_object;
	AudioService* audio = GetAudioService(1);
	if (hud->m_spinSound != NULL) {
		DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, hud->m_spinSound);
		hud->m_spinSound = NULL;
	}
	for (LegoS32 sprite = 58; sprite >= 0; --sprite) {
		if (hud->m_sprites[sprite] != NULL) {
			hud->m_sprites[sprite]->Release();
			hud->m_sprites[sprite] = NULL;
		}
	}
	for (LegoS32 text = 16; text >= 0; --text) {
		hud->m_texts[text]->Release();
		hud->m_texts[text] = NULL;
	}
	if (hud->m_arrow != NULL) {
		DecompThiscallVoid(&hud->m_arrow->m_vtable->m_remove, hud->m_arrow);
		if (hud->m_arrow != NULL) {
			DecompThiscall(&hud->m_arrow->m_vtable->m_destroy, hud->m_arrow, 1);
		}
	}
	hud->GameObject::Remove();
}


static void SetRaceHudText(
	GlobalOverlayRecord* p_text,
	BitmapFont* p_font,
	LegoS32 p_string,
	const LegoFloat* p_position
)
{
	p_text->SetFont(p_font);
	p_text->InitializeTextByIndex(p_string, 1, 0.0f);
	p_text->SetPosition(p_position, 0xffffffff);
	p_text->SetList(4);
}

// Sets the texts and sprites for the state just entered: 1 (the HUD fades
// in) or 4 (the race is over: the place, the race time and the lap times).
// STUB: LEGORACERS2 0x0042f620
void RaceHud::ShowRaceHudDisplay()
{
	GameControllerSession* session = GetGameControllerSession();
	RaceHudManager* manager = m_manager;
	if (m_state == 4) {
		if (manager->m_mode != 0 || g_gameController.m_state != 4 || GetRaceHudRaceManager()->m_replay != 0) {
			return;
		}
		LegoS32 place = m_progress->m_place;
		BitmapFont* font = GetRaceHudFont();
		LegoS32 placeString = place + 0x2b;
		LegoS32 message = -1;
		if (place > 3 || place == session->m_unk0x18) {
			message = 0x24;
		}
		else if (place == 1) {
			message = 0x21;
		}
		else if (place == 2) {
			message = 0x22;
		}
		else if (place == 3) {
			message = 0x23;
		}
		if (message != -1) {
			m_texts[0]->SetFont(font);
			m_texts[0]->InitializeTextByIndex(message, 1, 0.0f);
			m_texts[0]->SetScale(GetRaceHudPosition(this, 0x32)[0]);
			m_texts[0]->SetPosition(GetRaceHudPosition(this, 0x31), 0xffffffff);
			m_texts[0]->SetList(4);
		}
		if (placeString != -1) {
			SetRaceHudText(m_texts[1], font, placeString, GetRaceHudPosition(this, 0x33));
		}
		if (session->m_unk0x00 == 2) {
			this->ShowRaceHudNetworkResults();
			return;
		}
		SetRaceHudText(m_texts[3], font, 0x25, GetRaceHudPosition(this, 0x34));
		SetRaceHudText(m_texts[4], font, 0x26, GetRaceHudPosition(this, 0x36));
		LegoFloat scale = session->m_unk0x00 == 1 ? 0.8f : 1.0f;
		LapTimer* timer = m_progress->m_timer;
		MenuTimeText time(timer->m_raceFraction + timer->m_raceSeconds, ':');
		m_texts[5]->SetFont(font);
		m_texts[5]->SetScale(scale);
		m_texts[5]->InitializeNarrowText(time.m_text, 0xd, 0.0f);
		m_texts[5]->SetPosition(GetRaceHudPosition(this, 0x35), 0xffffffff);
		m_texts[5]->SetList(4);
		const LegoFloat* laps = timer->m_lapTimes;
		LegoS32 lapCount = timer->m_lapTimeCount;
		if (lapCount > 9) {
			lapCount = 9;
		}
		const LegoFloat* first = GetRaceHudPosition(this, 0x37);
		LegoFloat position[2];
		position[0] = first[0];
		position[1] = first[1];
		LegoFloat spacing = session->m_unk0x00 == 1 ? 0.055f : 0.04f;
		for (LegoS32 lap = 0; lap < lapCount; ++lap) {
			GlobalOverlayRecord* text = m_texts[6 + lap];
			time.SetSeconds(laps[lap]);
			text->SetFont(font);
			text->SetScale(scale);
			text->InitializeNarrowText(time.m_text, 0xd, 0.0f);
			text->SetPosition(position, 0xffffffff);
			text->SetList(4);
			position[1] = position[1] + spacing;
		}
		return;
	}
	if (m_state != 1) {
		return;
	}

	BitmapFont* font = GetRaceHudFont();
	m_texts[0]->SetFont(font);
	m_texts[0]->SetList(4);
	m_texts[0]->InitializeTextByIndex(0x20, 0, 0.0f);
	m_texts[0]->SetPosition(GetRaceHudPosition(this, 0x27), 0xffffffff);
	m_texts[0]->SetScale(GetRaceHudPosition(this, 0x28)[0]);
	UpdateRaceHudSpeed();
	LegoFloat scale = GetRaceHudPosition(this, 0x2c)[0];
	m_texts[1]->SetScale(scale);
	m_texts[2]->SetScale(scale);
	m_texts[3]->SetScale(scale);
	RefreshSecondaryProgressWidget(this, NULL);
	if (manager->m_mode != 1 && session->m_mode != 5) {
		for (LegoS32 cell = 0; cell < 5; ++cell) {
			m_sprites[3 + cell]->SetVisible(1);
		}
		UpdateRaceHudPowerBar(0.0f);
	}
	if (session->m_unk0x04 != 0) {
		m_sprites[9]->SetVisible(1);
		m_texts[16]->SetFont(font);
		m_texts[16]->SetList(4);
		const LegoFloat* brick = GetRaceHudPosition(this, 8);
		LegoFloat position[2];
		position[0] = brick[0];
		position[1] = brick[1];
		const LegoFloat* offset = GetRaceHudPosition(this, 0x2d);
		position[0] = position[0] + offset[0];
		position[1] = position[1] + offset[1];
		m_texts[16]->SetPosition(position, 0xffffffff);
		m_texts[16]->SetScale(GetRaceHudPosition(this, 0x2e)[0]);
		UpdateRaceHudBrickCount();
	}

	ControllerEventRecordTable* records = GetRaceHudRecords();
	if (manager->m_mode == 0 && g_gameController.m_state == 4) {
		LegoS32 index;
		for (index = 4; index < 10; ++index) {
			m_texts[index]->SetFont(font);
		}
		for (index = 4; index < 10; ++index) {
			m_texts[index]->SetList(4);
		}
		m_texts[4]->InitializeTextByIndex(0x1d, 0, 0.0f);
		m_texts[6]->InitializeTextByIndex(0x1e, 0, 0.0f);
		m_texts[8]->InitializeTextByIndex(0x1f, 0, 0.0f);
		for (index = 4; index < 10; ++index) {
			m_texts[index]->SetPosition(GetRaceHudPosition(this, 0x14 + index), 0xffffffff);
		}
		LegoFloat timeScale = GetRaceHudPosition(this, 0x1e)[0];
		for (index = 4; index < 10; ++index) {
			m_texts[index]->SetScale(timeScale);
		}
		this->UpdateRaceHudTimes();
		UpdateRecordText();

		LegoFloat lapScale = GetRaceHudPosition(this, 0x20)[0];
		GlobalOverlayRecord* lapLabel = m_texts[6];
		LegoFloat lapPosition[2];
		lapPosition[0] = lapLabel->m_positionX;
		lapPosition[1] = lapLabel->m_positionY;
		LegoFloat gap = font->m_unk0x28 * font->m_scaleX * lapScale;
		lapPosition[0] = lapLabel->m_measuredWidth + lapPosition[0] + (gap + gap);
		m_texts[10]->SetFont(font);
		m_texts[10]->SetList(4);
		m_texts[10]->SetPosition(lapPosition, 0xffffffff);
		m_texts[10]->SetScale(lapScale);
		UpdateRaceHudLapText();

		m_texts[11]->SetFont(font);
		m_texts[11]->SetList(4);
		m_texts[11]->SetPosition(GetRaceHudPosition(this, 0x21), 0xffffffff);
		m_texts[11]->SetScale(GetRaceHudPosition(this, 0x22)[0]);
		UpdateRaceHudPlace();

		m_sprites[17]->SetPosition(GetRaceHudPosition(this, 0xe));
		m_sprites[17]->SetSize(manager->m_mapSize);
		m_sprites[17]->SetVisible(1);
		UpdateMapDots();
		for (LegoS32 dot = 0; dot < session->m_unk0x18; ++dot) {
			m_sprites[18 + dot]->SetAlpha(0);
		}
		if (session->m_mode == 5) {
			return;
		}
		m_sprites[14]->SetVisible(1);
		SetRaceHudSpriteTexture(m_sprites[14], &records->m_records[7]);
		m_sprites[14]->SetAlpha(0xff);
		m_sprites[15]->SetVisible(1);
		SetRaceHudSpriteTexture(m_sprites[15], &records->m_records[7]);
		m_sprites[15]->SetAlpha(0);
		return;
	}
	if (g_gameController.m_state == 5) {
		m_sprites[17]->SetPosition(GetRaceHudPosition(this, 0x3a));
		m_sprites[17]->SetSize(manager->m_mapSize);
		m_sprites[17]->SetVisible(1);
		UpdateMapDots();
		for (LegoS32 battleDot = 0; battleDot < session->m_unk0x18; ++battleDot) {
			m_sprites[18 + battleDot]->SetVisible(1);
			m_sprites[18 + battleDot]->SetAlpha(0);
		}
		m_sprites[14]->SetVisible(1);
		SetRaceHudSpriteTexture(m_sprites[14], &records->m_records[7]);
		m_sprites[14]->SetAlpha(0xff);
		m_sprites[15]->SetVisible(1);
		SetRaceHudSpriteTexture(m_sprites[15], &records->m_records[7]);
		m_sprites[15]->SetAlpha(0);
		m_texts[11]->SetFont(font);
		m_texts[11]->SetList(4);
		m_texts[11]->SetPosition(GetRaceHudPosition(this, 0x3c), 0xffffffff);
		m_texts[11]->SetScale(GetRaceHudPosition(this, 0x22)[0]);
		UpdateRaceHudPlace();
		return;
	}
	if (g_gameController.m_state == 6) {
		m_texts[4]->SetFont(font);
		m_texts[5]->SetFont(font);
		m_texts[4]->SetList(4);
		m_texts[5]->SetList(4);
		m_texts[4]->InitializeTextByIndex(0x89, 0, 0.0f);
		m_texts[4]->SetPosition(GetRaceHudPosition(this, 0x3f), 0xffffffff);
		m_texts[5]->SetPosition(GetRaceHudPosition(this, 0x3d), 0xffffffff);
		m_texts[4]->SetScale(GetRaceHudPosition(this, 0x40)[0]);
		m_texts[5]->SetScale(GetRaceHudPosition(this, 0x3e)[0]);
		this->UpdateRaceHudBonusTime();
	}
}

// The HUD's frame update; returns 1 when it did any work. PS2 HUD::Update.
// PS2 cHUD::UpdateObject.
// STUB: LEGORACERS2 0x00430300
LegoU32 __fastcall HUDUpdateObject(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	RaceHud* hud = (RaceHud*) p_object;
	LegoU32 result = 0;

	switch (hud->m_state) {
	case 0:
		if (g_gameController.m_state == 4) {
			if (GetRaceHudRaceManager()->m_state == 1) {
				if (*(LegoS32*) ((LegoU8*) GetRaceHudRaceManager()->m_startOfRace + 0x58) <= 2) {
					return result;
				}
			}
			else if (GetRaceHudRaceManager()->m_state != 2) {
				return result;
			}
		}
		*(LegoU32*) &hud->m_time = 0;
		if (GetRaceHudRaceManager() != NULL && GetRaceHudRaceManager()->m_replay != 0) {
			hud->m_state = 6;
		}
		else {
			hud->m_state = 1;
		}
		hud->ShowRaceHudDisplay();
		return result;

	case 1: {
		hud->m_time = p_elapsed + hud->m_time;
		LegoFloat fade = hud->m_time * g_raceHudFadeRate;
		if (!(fade < 1.0f)) {
			fade = 1.0f;
			*(LegoU32*) &hud->m_time = 0;
			hud->m_state = 2;
			GameObject* arrow = hud->m_arrow;
			if (arrow != NULL && (arrow->m_flags & 8) != 0) {
				arrow->m_flags = (arrow->m_flags & ~8u) | 0x2000000;
			}
		}
		for (LegoS32 text = 0; text < 17; ++text) {
			if (hud->m_texts[text] != NULL) {
				hud->m_texts[text]->SetAlpha((LegoU8) RoundRaceHudValue(fade * 255.0f));
			}
		}
		for (LegoS32 sprite = 0; sprite < 59; ++sprite) {
			if (hud->m_sprites[sprite] == NULL) {
				continue;
			}
			if (sprite == 0x22) {
				hud->m_sprites[0x22]->SetAlpha((LegoU8) RoundRaceHudValue(fade * 128.0f));
			}
			else {
				hud->m_sprites[sprite]->SetAlpha((LegoU8) RoundRaceHudValue(fade * 255.0f));
			}
		}
		return result;
	}

	case 2:
		hud->m_time = p_elapsed + hud->m_time;
		if (hud->m_manager->m_mode == 0 && g_gameController.m_state == 4) {
			LegoS32 lights = *(LegoS32*) ((LegoU8*) GetRaceHudRaceManager()->m_startOfRace + 0x58);
			if (lights > 2 && lights < 5) {
				hud->UpdateRaceHudArrow(p_elapsed);
				break;
			}
			if (lights != 5) {
				break;
			}
		}
		hud->m_state = 3;
		*(LegoU32*) &hud->m_time = 0;
		break;

	case 3:
		hud->m_time = p_elapsed + hud->m_time;
		if (hud->m_manager->m_mode == 0 && g_gameController.m_state == 4) {
			LegoS32 lap = hud->UpdateRaceHudLapText();
			if (lap > GetGameControllerSession()->m_unk0x14) {
				ClearFoyerSceneObjectOverlays(hud);
				hud->m_state = 4;
				*(LegoU32*) &hud->m_time = 0;
				hud->ShowRaceHudDisplay();
				break;
			}
			hud->UpdateRaceHudTimes();
			hud->UpdateRaceHudPlace();
			hud->UpdateRaceHudSpeed();
			hud->UpdateRaceHudArrow(p_elapsed);
			hud->UpdateMapDots();
			hud->UpdateRaceHudPowerBar(p_elapsed);
			hud->UpdateRaceHudBrickCount();
			hud->UpdateRaceHudWeapon(p_elapsed);
			hud->UpdateRaceHudOpponentWeapons();
			hud->UpdateRaceHudTarget();
			hud->UpdateRaceHudBestLapMessage(p_elapsed);
			break;
		}
		if (g_gameController.m_state == 5) {
			if (GetRaceHudBattleManager()->m_state < BattleManager::e_stateOver) {
				if (GetGameControllerSession()->m_unk0x18 == 2) {
					hud->UpdateRaceHudArrow(p_elapsed);
				}
				hud->UpdateMapDots();
				hud->UpdateRaceHudSpeed();
				hud->UpdateRaceHudPowerBar(p_elapsed);
				hud->UpdateRaceHudWeapon(p_elapsed);
				hud->UpdateRaceHudPlace();
			}
			else {
				ClearFoyerSceneObjectOverlays(hud);
				hud->m_state = 4;
			}
			break;
		}
		if (g_gameController.m_state == 6) {
			hud->UpdateRaceHudSpeed();
			hud->UpdateRaceHudBonusTime();
			hud->UpdateRaceHudBrickCount();
			((BonusGameManager*) g_gameController.m_bonusGameManager)->UpdateBonusGameHud();
			break;
		}
		hud->UpdateRaceHudSpeed();
		hud->UpdateRaceHudPowerBar(p_elapsed);
		hud->UpdateRaceHudBrickCount();
		hud->UpdateRaceHudArrow(p_elapsed);
		break;

	case 4: {
		hud->m_time = p_elapsed + hud->m_time;
		if (hud->m_manager->m_mode != 0) {
			break;
		}
		LegoU32 finished;
		if (GetGameControllerSession()->m_unk0x00 == 2 && g_gameController.m_state == 4) {
			hud->ShowRaceHudNetworkResults();
		}
		if (GetGameControllerSession()->m_unk0x00 == 2 && g_gameController.m_state != 4) {
			finished = GetRaceHudBattleManager()->m_state == BattleManager::e_stateResults;
		}
		else if (g_gameController.m_state == 4) {
			finished = GetRaceHudRaceManager()->m_state == 6;
			if (GetRaceHudRaceManager()->m_replay != 0) {
				break;
			}
		}
		else {
			finished = GetRaceHudBattleManager()->m_state == BattleManager::e_stateResults;
		}
		if (finished) {
			GlobalOverlayRecord* prompt = hud->m_texts[2];
			prompt->SetFont(GetRaceHudFont());
			prompt->InitializeTextByIndex(0x2b, 1, 0.0f);
			prompt->SetScale(GetRaceHudPosition(hud, 0x39)[0]);
			prompt->SetPosition(GetRaceHudPosition(hud, 0x38), 0xffffffff);
			prompt->SetList(4);
			hud->m_state = 5;
			*(LegoU32*) &hud->m_time = 0;
		}
		break;
	}

	case 6: {
		if (hud->m_manager->m_mode != 0) {
			return result;
		}
		if (hud->m_progress->m_lap <= GetGameControllerSession()->m_unk0x14) {
			return result;
		}
		ClearFoyerSceneObjectOverlays(hud);
		hud->m_state = 4;
		*(LegoU32*) &hud->m_time = 0;
		hud->ShowRaceHudDisplay();
		for (LegoS32 replayText = 0; replayText < 17; ++replayText) {
			if (hud->m_texts[replayText] != NULL) {
				hud->m_texts[replayText]->SetAlpha(0xff);
			}
		}
		break;
	}

	default:
		return result;
	}
	result = 1;
	return result;
}

// The network race's results: every racer's name and race time by place.
// STUB: LEGORACERS2 0x004307a0
void RaceHud::ShowRaceHudNetworkResults()
{
	GameControllerSession* session = GetGameControllerSession();
	LegoS32 count = session->m_unk0x18;
	const LegoFloat* namePosition = GetRaceHudPosition(this, 0x35);
	LegoFloat names[2];
	names[0] = namePosition[0];
	names[1] = namePosition[1];
	const LegoFloat* timePosition = GetRaceHudPosition(this, 0x37);
	LegoFloat times[2];
	times[0] = timePosition[0];
	times[1] = timePosition[1];
	CheckPointSupervisor* supervisor = GetRaceHudRaceManager()->m_checkPoints;
	BitmapFont* font = GetRaceHudFont();
	NetworkAppLayer* network = (NetworkAppLayer*) g_gameController.m_networkApp;
	const LegoU16* name = NULL;
	CheckPointRacer* placed = NULL;
	for (LegoS32 place = 0; place < count; ++place) {
		for (LegoS32 racerIndex = 0; racerIndex < count; ++racerIndex) {
			RaceRacer* racer = GetRaceHudSessionRacer(session, racerIndex);
			GameObject* mobile = racer->m_mobile;
			CheckPointRacer* record = NULL;
			for (LegoS32 recordIndex = 0; recordIndex < supervisor->m_racerCount; ++recordIndex) {
				if (supervisor->m_racers[recordIndex].m_racer == mobile) {
					record = &supervisor->m_racers[recordIndex];
					break;
				}
			}
			// Retail reads +0x3c of a missing record (address 0x3c) as well.
			if (record->m_place != place + 1) {
				continue;
			}
			placed = record;
			name = NULL;
			for (LegoS32 player = 0; player < 8; ++player) {
				if ((LegoU32) network->m_players[player].m_key == racer->m_networkId) {
					name = network->m_players[player].m_name.m_text;
					break;
				}
			}
		}
		GlobalOverlayRecord* nameText = m_texts[3 + place];
		nameText->SetFont(font);
		nameText->InitializeText(name, 1, 0.0f);
		nameText->SetPosition(names, 0xffffffff);
		nameText->SetList(4);
		names[1] = names[1] + 0.05f;
		MenuTimeText time(placed->m_timer->m_raceFraction + placed->m_timer->m_raceSeconds, ':');
		GlobalOverlayRecord* timeText = m_texts[11 + place];
		timeText->SetFont(font);
		timeText->InitializeNarrowText(time.m_text, 5, 0.0f);
		timeText->SetPosition(times, 0xffffffff);
		timeText->SetList(4);
		times[1] = times[1] + 0.05f;
	}
}

// "lap/laps" (the lap alone in mode 5); returns the lap.
// STUB: LEGORACERS2 0x004309c0
LegoS32 RaceHud::UpdateRaceHudLapText()
{
	// Retail 0x0056bd24.
	static LegoChar lapText[12];
	LegoS32 lap = m_progress->m_lap;
	GameControllerSession* session = GetGameControllerSession();
	LegoS32 numbers = session->m_mode == 5 ? 1 : 2;
	LegoChar* out = lapText;
	for (LegoS32 number = 0; number < numbers; ++number) {
		LegoS32 value;
		if (number == 0) {
			value = lap;
		}
		else {
			*out++ = '/';
			value = session->m_unk0x14;
		}
		LegoS32 digits[3];
		digits[0] = 0;
		digits[1] = 0;
		digits[2] = 0;
		for (LegoS32 count = 0; count < 3; ++count) {
			digits[count] = value % 10;
			value = value / 10;
			if (value == 0) {
				break;
			}
		}
		LegoBool32 started = FALSE;
		for (LegoS32 digit = 2; digit >= 0; --digit) {
			if (digits[digit] != 0 || started || digit == 0) {
				started = TRUE;
				*out++ = (LegoChar) (digits[digit] + '0');
			}
		}
	}
	*out = 0;
	m_texts[10]->InitializeNarrowText(lapText, 0xc, 0.0f);
	return lap;
}

// The race time (text 5), the lap time (text 7) and the best lap (text 9).
// STUB: LEGORACERS2 0x00430ad0
void RaceHud::UpdateRaceHudTimes()
{
	LapTimer* timer = m_progress->m_timer;
	MenuTimeText time(0.0f, ':');
	GetRaceHudPosition(this, 0x1e);
	LegoS32 kind = 0;
	if (kind < 3) {
		LegoFloat seconds;
		LegoS32 text;
		do {
			if (kind != 1) {
				if (kind != 2) {
					seconds = timer->m_raceSeconds + timer->m_raceFraction;
					text = 5;
				}
				else {
					text = 9;
					seconds = timer->m_bestCount == 0 ? 0.0f : timer->m_bestTimes[0];
				}
			}
			else {
				seconds = timer->m_lapFraction + timer->m_lapSeconds;
				text = 7;
			}
			time.SetSeconds(seconds);
			m_texts[text]->InitializeNarrowText(time.m_text, 0xc, 0.0f);
			kind += 1;
		} while (kind < 3);
	}
}

// The bonus game's clock (text 5).
// STUB: LEGORACERS2 0x00430b80
void RaceHud::UpdateRaceHudBonusTime()
{
	MenuTimeText time(0.0f, ':');
	time.SetSeconds(*(LegoFloat*) ((LegoU8*) g_gameController.m_bonusGameManager + 0x64));
	m_texts[5]->InitializeNarrowText(time.m_text, 4, 0.0f);
	m_texts[5]->SetScale(GetRaceHudPosition(this, 0x3e)[0]);
}

extern const LegoFloat g_raceHudBestLapMessageSeconds;

// Mode 5: "best lap" for 3.83 seconds after a lap faster than the last best.
// STUB: LEGORACERS2 0x00430bf0
void RaceHud::UpdateRaceHudBestLapMessage(LegoFloat p_elapsed)
{
	if (GetGameControllerSession()->m_mode != 5) {
		return;
	}
	if (m_bestLapMessageTime < 0.0f) {
		CheckPointRacer* progress = m_racer->m_progress;
		if ((progress->m_events & 4) == 0 || (progress->m_events & 8) == 0) {
			return;
		}
		LegoFloat lap = progress->m_timer->m_lastLap;
		if (!(m_bestLap < 0.0f) && !(lap < m_bestLap)) {
			return;
		}
		m_bestLap = lap;
		GlobalOverlayRecord* text = m_texts[14];
		m_bestLapMessageTime = g_raceHudBestLapMessageSeconds;
		text->SetFont(GetRaceHudFont());
		text->SetList(4);
		text->SetScale(GetRaceHudPosition(this, 0x26)[0]);
		text->InitializeTextByIndex(0x140, 0x49, 0.0f);
		text->SetPosition(GetRaceHudPosition(this, 0x25), 0xffffffff);
		return;
	}
	m_bestLapMessageTime = m_bestLapMessageTime - p_elapsed;
	if (m_bestLapMessageTime < 0.0f) {
		m_texts[14]->InitializeTextByIndex(-1, 0, 0.0f);
		UpdateRecordText();
	}
}

// Mode 5: the track record holder and time (texts 12 and 13).
// PS2 HUD::SetRecordText.
// STUB: LEGORACERS2 0x00430d20
void RaceHud::UpdateRecordText()
{
	GameControllerSession* session = GetGameControllerSession();
	if (session->m_mode != 5) {
		return;
	}
	BitmapFont* font = GetRaceHudFont();
	GlobalOverlayRecord* holder = m_texts[12];
	GlobalOverlayRecord* record = m_texts[13];
	holder->SetFont(font);
	record->SetFont(font);
	holder->SetList(4);
	record->SetList(4);
	const LegoFloat* left = GetRaceHudPosition(this, 0x23);
	LegoFloat holderPosition[2];
	holderPosition[0] = left[0];
	holderPosition[1] = left[1];
	const LegoFloat* right = GetRaceHudPosition(this, 0x24);
	LegoFloat recordPosition[2];
	recordPosition[0] = right[0];
	recordPosition[1] = right[1];
	holder->SetPosition(holderPosition, 0xffffffff);
	record->SetPosition(recordPosition, 0xffffffff);
	LegoFloat scale = GetRaceHudPosition(this, 0x1e)[0];
	holder->SetScale(scale);
	record->SetScale(scale);
	GameControllerScore score =
		*GetControllerTrackScore((LegoU8*) GetGameControllerSettings() + 0x244, NULL, session->m_selectedMode, session->m_track);
	MenuTimeText time(score.m_value, ':');
	record->InitializeNarrowText(time.m_text, 0xc, 0.0f);
	holder->InitializeText(score.m_name.m_text, 8, 0.0f);
	LegoFloat width = holder->m_measuredWidth;
	LegoFloat room = recordPosition[0] - holderPosition[0] - 0.01f;
	if (width > room) {
		scale = room / width * scale;
	}
	holder->SetScale(scale);
	holder->InitializeTextByIndex(-1, 0, 0.0f);
	if (!(score.m_value < 0.0f)) {
		holder->InitializeText(score.m_name.m_text, 8, 0.0f);
	}
}

// The place digit (sprite 13) and its suffix (text 11).
// STUB: LEGORACERS2 0x00430ee0
void RaceHud::UpdateRaceHudPlace()
{
	GameControllerSession* session = GetGameControllerSession();
	if (session->m_mode == 5) {
		return;
	}
	LegoS32 place;
	if (session->m_mode == 3) {
		place = GetRaceHudBattleManager()->GetRacerPlace(m_racer);
	}
	else {
		place = m_progress->m_place;
	}
	SetRaceHudSpriteTexture(m_sprites[13], &GetRaceHudRecords()->m_records[30 + place]);
	m_sprites[13]->SetVisible(1);
	m_texts[11]->InitializeTextByIndex(GetRaceHudPlaceStringIndex(place), 8, 0.0f);
}

extern const LegoFloat g_raceHudMetresPerSecondToMph;

// The speedometer: the racer's speed in miles per hour, updated once it has
// changed for 0.15 seconds, as three digits (sprites 10..12).
// STUB: LEGORACERS2 0x00430f60
void RaceHud::UpdateRaceHudSpeed()
{
	GlobalOverlaySprite* sprite;
	RaceRacer* racer = m_racer;
	const Vector3* velocity = (const Vector3*) ((LegoU8*) racer->m_mobile + 0x118);
	LegoFloat speed = (LegoFloat) sqrt(velocity->m_x * velocity->m_x + velocity->m_y * velocity->m_y + velocity->m_z * velocity->m_z) * g_raceHudMetresPerSecondToMph;
	if (speed < m_shownSpeed || speed > m_shownSpeed) {
		m_speedHoldTime = g_currentSimulationStep + m_speedHoldTime;
	}
	else {
		*(LegoU32*) &m_speedHoldTime = 0;
	}
	if (m_speedHoldTime > 0.15f) {
		m_shownSpeed = speed;
		*(LegoU32*) &m_speedHoldTime = 0;
	}
	LegoS32 value;
	if (racer->m_action < 4) {
		value = RoundRaceHudValue(m_shownSpeed);
	}
	else {
		value = 0;
	}
	LegoS32 digit = 2;
	ControllerEventRecordTable* records = GetRaceHudRecords();
	while (digit >= 0) {
		sprite = m_sprites[10 + digit];
		digit -= 1;
		SetRaceHudSpriteTexture(sprite, &records->m_records[30 + value % 10]);
		sprite->SetVisible(1);
		value = value / 10;
	}
}

// Flag 8 hides a game object; showing it again also raises flag 0x2000000.
// Retail's helper also tests for that after hiding, which cannot apply.
static inline void HideRaceHudObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 8) {
		p_object->m_flags |= 8;
		if ((p_object->m_flags & 8) == 0) {
			p_object->m_flags |= 0x2000000;
		}
	}
}

static inline void ShowRaceHudObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 0) {
		p_object->m_flags &= ~8u;
		if ((p_object->m_flags & 8) == 0) {
			p_object->m_flags |= 0x2000000;
		}
	}
}

static inline void* GetRaceHudLifecycle(GameObject* p_object)
{
	return p_object->m_lifecycle0x54;
}

static inline const Vector3* GetRaceHudSplitArrowOffset(GameControllerSession* p_session, const Vector3* p_default)
{
	switch (p_session->m_unk0x1c) {
	case 0:
		return &g_raceHudArrowOffset;
	case 1:
		return &g_raceHudArrowOffsetLow;
	case 2:
		return &g_raceHudArrowOffsetHigh;
	}
	return p_default;
}

extern const LegoFloat g_raceHudArrowFlySpeed;

extern const LegoFloat g_raceHudArrowTimeRate;

extern const LegoFloat g_raceHudArrowBobAtTarget;

extern const LegoFloat g_raceHudArrowBobInFront;

// Moves the 3D arrow that points at the next checkpoint (in battle at the
// other racer, in mode 7 at the character's look target). It sits in front
// of the camera (mode 0) and flies to the target when that is close and in
// view (1, then 2), and back again (3, then 0).
// STUB: LEGORACERS2 0x004310a0
void RaceHud::UpdateRaceHudArrow(LegoFloat p_elapsed)
{
	Matrix3 view;
	Vector3 eye;
	if ((GetRaceHudViewFlags() & 0x400) != 0) {
		view = *GetRaceHudStateRotation(GetRaceHudObjectState(m_racer->m_mobile));
		eye = *GetRaceHudObjectPosition(m_racer->m_mobile);
	}
	else {
		view = *GetRaceHudStateRotation(GetRaceHudObjectState(m_camera));
		eye = *GetRaceHudObjectPosition(m_camera);
	}

	Vector3 direction;
	LegoFloat distance;
	LegoS32 target;
	Vector3 targetPosition;
	Matrix3 targetRotation;
	LegoFloat reach;
	GameObject* arrow = m_arrow;
	switch (GetGameControllerSession()->m_mode) {
	case 3: {
		RaceRacer* opponent = (RaceRacer*) GetRaceHudBattleManager()->FindOpponent(m_racer);
		direction = *GetRaceHudObjectPosition(opponent->m_mobile);
		const Vector3* own = GetRaceHudObjectPosition(m_racer->m_mobile);
		direction.m_x = direction.m_x - own->m_x;
		direction.m_y = direction.m_y - own->m_y;
		direction.m_z = direction.m_z - own->m_z;
		Vector3 unit = direction;
		distance = unit.Normalize();
		target = 1;
		targetPosition = *GetRaceHudObjectPosition(opponent->m_mobile);
		targetRotation = *GetRaceHudStateRotation(GetRaceHudLifecycle(opponent->m_mobile));
		LegoU8* model = *(LegoU8**) ((LegoU8*) opponent->m_mobile->m_unk0x48 + 8);
		reach = *(LegoFloat*) (model + 8);
		break;
	}
	case 7: {
		if (!DecompThiscallFunction(&GetCharacterRaceLookTarget, g_gameController.m_foyerManager, &targetPosition)) {
			HideRaceHudObject(arrow);
			return;
		}
		direction = targetPosition;
		const Vector3* racerPosition = GetRaceHudObjectPosition(m_racer->m_mobile);
		direction.m_x = direction.m_x - racerPosition->m_x;
		direction.m_y = direction.m_y - racerPosition->m_y;
		direction.m_z = direction.m_z - racerPosition->m_z;
		distance = (LegoFloat) sqrt(direction.Dot(&direction));
		target = 1;
		targetRotation = *GetRaceHudStateRotation(GetRaceHudLifecycle(m_racer->m_mobile));
		reach = 0.0f;
		ShowRaceHudObject(arrow);
		break;
	}
	default: {
		direction = *m_progress->GetDirectionToNext();
		distance = m_progress->m_nextDistance;
		target = m_progress->m_nextCheckPoint;
		GameObject* checkPoint = (GameObject*) GetRaceHudRaceManager()->m_checkPoints->GetCheckPoint(target);
		targetRotation = *GetRaceHudStateRotation(GetRaceHudObjectState(checkPoint));
		targetPosition = *(const Vector3*) ((LegoU8*) checkPoint + 0x168);
		reach = *(LegoFloat*) ((LegoU8*) checkPoint + 0x174);
		break;
	}
	}

	LegoS32 mode;
	if (g_gameController.m_state == 4 && GetRaceHudRaceManager()->m_state != 2) {
		mode = 0;
	}
	else if ((GetRaceHudViewFlags() & 0x400) != 0) {
		mode = 0;
	}
	else if (distance > 100.0f) {
		mode = 0;
	}
	else {
		Vector3 forward;
		forward.m_x = view.m_values[0][2];
		forward.m_y = view.m_values[1][2];
		forward.m_z = view.m_values[2][2];
		LegoFloat facing;
		LegoFloat limit;
		if (distance < reach) {
			Vector3 axis;
			axis.m_x = targetRotation.m_values[0][2];
			axis.m_y = targetRotation.m_values[1][2];
			axis.m_z = targetRotation.m_values[2][2];
			if (direction.m_z * axis.m_z + direction.m_y * axis.m_y + direction.m_x * axis.m_x < 0.0f) {
				axis.m_x = -axis.m_x;
				axis.m_y = -axis.m_y;
				axis.m_z = -axis.m_z;
			}
			facing = forward.m_z * axis.m_z + forward.m_y * axis.m_y + forward.m_x * axis.m_x;
			limit = 0.0f;
		}
		else {
			facing = direction.m_z * forward.m_z + direction.m_y * forward.m_y + forward.m_x * direction.m_x;
			limit = 0.65f;
		}
		mode = facing < limit ? 0 : 2;
	}

	if (m_arrowTarget != target) {
		m_arrowTarget = target;
		if (m_arrowMode == 2 && mode == 2) {
			mode = 1;
		}
	}
	LegoBool32 changed = FALSE;
	if (m_arrowMode != mode) {
		m_arrowMode = mode != 0 ? 1 : 3;
		changed = TRUE;
	}

	LegoBool32 bob = TRUE;
	LegoFloat amplitude = 0.0f;
	Vector3 position;
	Vector3 side;
	Vector3 up;
	Vector3 ahead;
	void* arrowState = GetRaceHudObjectState(arrow);
	if (m_arrowMode == 0) {
		amplitude = g_raceHudArrowBobInFront;
		Vector3 none = {0.0f, 0.0f, 0.0f}; // retail leaves the offset unset for other split modes
		position = *GetRaceHudSplitArrowOffset(GetGameControllerSession(), &none);
		if ((GetRaceHudViewFlags() & 0x400) != 0) {
			position.m_x = view.m_values[0][2];
			position.m_z = view.m_values[2][2];
			position.m_y = 0.0f;
			LegoFloat reachOut = GetGameControllerSession()->m_unk0x00 == 1 ? 12.0f : 25.0f;
			position.m_z = position.m_z * reachOut;
			position.m_x = eye.m_x + position.m_x * reachOut;
			position.m_y = eye.m_y;
		}
		else {
			position.FUN_004a4e00(&view);
			position.m_x = eye.m_x + position.m_x;
			position.m_y = eye.m_y + position.m_y;
		}
		position.m_z = eye.m_z + position.m_z;
		if ((GetRaceHudViewFlags() & 0x400) != 0) {
			up.m_x = 0.0f;
			up.m_y = 1.0f;
			up.m_z = 0.0f;
		}
		else {
			up.m_x = view.m_values[0][1];
			up.m_y = view.m_values[1][1];
			up.m_z = view.m_values[2][1];
		}
		LegoFloat along = direction.m_z * up.m_z + direction.m_y * up.m_y + direction.m_x * up.m_x;
		ahead.m_x = direction.m_x - up.m_x * along;
		ahead.m_y = direction.m_y - up.m_y * along;
		ahead.m_z = direction.m_z - along * up.m_z;
		if (ahead.m_z * ahead.m_z + ahead.m_x * ahead.m_x + ahead.m_y * ahead.m_y > 0.001f) {
			ahead.Normalize();
		}
		else {
			ahead.m_x = view.m_values[0][2];
			ahead.m_y = view.m_values[1][2];
			ahead.m_z = view.m_values[2][2];
		}
		side.m_z = ahead.m_y * up.m_x - ahead.m_x * up.m_y;
		side.m_x = ahead.m_z * up.m_y - ahead.m_y * up.m_z;
		side.m_y = ahead.m_x * up.m_z - ahead.m_z * up.m_x;
	}
	else if (m_arrowMode == 2) {
		amplitude = g_raceHudArrowBobAtTarget;
		if (g_gameController.m_state == 4) {
			position = *GetRaceHudStatePosition(arrowState);
		}
		else {
			position = g_raceHudArrowTargetOffset;
			position.FUN_004a4e00(&targetRotation);
			position.m_x = targetPosition.m_x + position.m_x;
			position.m_y = targetPosition.m_y + position.m_y;
			position.m_z = targetPosition.m_z + position.m_z;
		}
		up.m_x = view.m_values[0][2];
		up.m_z = view.m_values[2][2];
		up.m_y = 0.0f;
		if (up.m_z * up.m_z + up.m_x * up.m_x > 0.001f) {
			up.Normalize();
		}
		else {
			up.m_x = 0.0f;
			up.m_y = 0.0f;
			up.m_z = 1.0f;
		}
		ahead.m_x = 0.0f;
		ahead.m_y = -1.0f;
		ahead.m_z = 0.0f;
		side.m_x = up.m_z;
		side.m_y = 0.0f;
		side.m_z = -up.m_x;
	}
	else {
		bob = FALSE;
		Vector3 destination;
		if (m_arrowMode == 1) {
			destination = g_gameController.m_state == 4 ? g_raceHudArrowRaceOffset : g_raceHudArrowTargetOffset;
			destination.FUN_004a4e00(&targetRotation);
			destination.m_x = targetPosition.m_x + destination.m_x;
			destination.m_y = targetPosition.m_y + destination.m_y;
			destination.m_z = targetPosition.m_z + destination.m_z;
		}
		else {
			Vector3 none = {0.0f, 0.0f, 0.0f}; // retail leaves the offset unset for other split modes
			destination = *GetRaceHudSplitArrowOffset(GetGameControllerSession(), &none);
			destination.FUN_004a4e00(&view);
			destination.m_x = destination.m_x + eye.m_x;
			destination.m_y = eye.m_y + destination.m_y;
			destination.m_z = eye.m_z + destination.m_z;
		}
		position = *GetRaceHudStatePosition(arrowState);
		if (changed) {
			Vector3 travel;
			travel.m_x = destination.m_x - position.m_x;
			travel.m_y = destination.m_y - position.m_y;
			travel.m_z = destination.m_z - position.m_z;
			LegoFloat length = (LegoFloat) sqrt(travel.m_x * travel.m_x + travel.m_z * travel.m_z + travel.m_y * travel.m_y);
			if (length > 0.001f) {
				travel.Normalize();
			}
			else {
				travel.m_x = 0.0f;
				travel.m_y = 0.0f;
				travel.m_z = 0.0f;
			}
			m_arrowVelocity = travel;
			m_arrowVelocity.m_x = g_raceHudArrowFlySpeed * m_arrowVelocity.m_x;
			m_arrowVelocity.m_y = g_raceHudArrowFlySpeed * m_arrowVelocity.m_y;
			m_arrowVelocity.m_z = g_raceHudArrowFlySpeed * m_arrowVelocity.m_z;
			m_arrowTime = length * g_raceHudArrowTravelRate;
		}
		position.m_x = m_arrowVelocity.m_x * p_elapsed + position.m_x;
		position.m_y = m_arrowVelocity.m_y * p_elapsed + position.m_y;
		position.m_z = m_arrowVelocity.m_z * p_elapsed + position.m_z;
		m_arrowTime = m_arrowTime - p_elapsed;
		if (!(m_arrowTime > 0.0f)) {
			*(LegoU32*) &m_arrowTime = 0;
			m_arrowMode = m_arrowMode == 1 ? 2 : 0;
		}
		up.m_x = 0.0f;
		up.m_y = 1.0f;
		up.m_z = 0.0f;
		ahead = targetPosition;
		const Vector3* current = GetRaceHudStatePosition(arrowState);
		ahead.m_x = ahead.m_x - current->m_x;
		ahead.m_y = ahead.m_y - current->m_y;
		ahead.m_z = ahead.m_z - current->m_z;
		ahead.m_y = 0.0f;
		if (ahead.m_z * ahead.m_z + ahead.m_x * ahead.m_x > 0.001f) {
			ahead.Normalize();
		}
		else {
			ahead.m_x = 0.0f;
			ahead.m_y = 0.0f;
			ahead.m_z = 1.0f;
		}
		side.m_x = ahead.m_z;
		side.m_y = 0.0f;
		side.m_z = -ahead.m_x;
	}

	Matrix3 frame;
	frame.m_values[0][0] = side.m_x;
	frame.m_values[1][0] = side.m_y;
	frame.m_values[2][0] = side.m_z;
	frame.m_values[0][1] = up.m_x;
	frame.m_values[1][1] = up.m_y;
	frame.m_values[2][1] = up.m_z;
	frame.m_values[0][2] = ahead.m_x;
	frame.m_values[1][2] = ahead.m_y;
	frame.m_values[2][2] = ahead.m_z;
	Quaternion orientation;
	orientation.FromMatrix(&frame);
	Quaternion current = *DecompThiscall(&GetRaceHudTransform(arrowState)->m_orientation, arrowState);
	orientation.Interpolate(&current, &orientation, 0.9f);
	if (bob) {
		m_arrowTime = g_raceHudArrowTimeRate * p_elapsed + m_arrowTime;
		Vector3 wobble;
		wobble.m_x = 0.0f;
		wobble.m_y = 0.0f;
		wobble.m_z = (LegoFloat) sin(m_arrowTime) * amplitude;
		Matrix3 rotation;
		rotation.FUN_004a4d30(&orientation.m_x);
		wobble.FUN_004a4e00(&rotation);
		position.m_x = wobble.m_x + position.m_x;
		position.m_y = wobble.m_y + position.m_y;
		position.m_z = wobble.m_z + position.m_z;
	}
	DecompThiscallVoid(&GetRaceHudTransform(arrowState)->m_setPosition, arrowState, &position);
	DecompThiscallVoid(&GetRaceHudTransform(arrowState)->m_setOrientation, arrowState, &orientation);
	*(LegoU32*) ((LegoU8*) arrow + 0x190) = m_arrowMode == 0;
}

extern const LegoFloat g_raceHudPowerBarRate;

// The power bar: five cells (sprites 3..7) filled up to the racer's +0x190,
// which the bar follows at one unit per second; sprite 8 is the empty rest of
// the partly filled cell.
// STUB: LEGORACERS2 0x00431f10
void RaceHud::UpdateRaceHudPowerBar(LegoFloat p_elapsed)
{
	if (GetGameControllerSession()->m_mode == 5) {
		return;
	}
	LegoFloat target = *(LegoFloat*) ((LegoU8*) m_racer + 0x190);
	if (target > m_power) {
		m_power = g_raceHudPowerBarRate * p_elapsed + m_power;
		if (m_power > target) {
			m_power = target;
		}
	}
	else if (target < m_power) {
		m_power = m_power - g_raceHudPowerBarRate * p_elapsed;
		if (m_power < target) {
			m_power = target;
		}
	}
	LegoFloat remaining = m_power;
	const LegoFloat* origin = GetRaceHudPosition(this, 6);
	LegoFloat position[2];
	position[0] = origin[0];
	position[1] = origin[1];
	const LegoFloat* cell = GetRaceHudPosition(this, 7);
	LegoFloat size[2];
	size[0] = cell[0] * 0.2f;
	size[1] = cell[1];
	GlobalOverlaySprite* rest = m_sprites[8];
	rest->SetVisible(0);
	ControllerEventRecordTable* records = GetRaceHudRecords();
	for (LegoS32 index = 0; index < 5; ++index) {
		GlobalOverlaySprite* sprite = m_sprites[3 + index];
		if (!(remaining < 0.2f)) {
			sprite->SetSize(size);
			SetRaceHudSpriteTexture(sprite, &records->m_records[22 + index]);
		}
		else if (!(remaining > 0.0f)) {
			sprite->SetSize(size);
			SetRaceHudSpriteTexture(sprite, &records->m_records[21]);
		}
		else {
			LegoFloat fraction = remaining * 5.0f;
			LegoFloat filled[2];
			filled[0] = fraction * size[0];
			filled[1] = size[1];
			sprite->SetSize(filled);
			ControllerEventRecord full = records->m_records[22 + index];
			full.m_uEnd = full.m_u + (full.m_uEnd - full.m_u) * fraction;
			SetRaceHudSpriteTexture(sprite, &full);
			LegoFloat edge[2];
			edge[0] = fraction * size[0] + position[0];
			edge[1] = position[1];
			rest->SetPosition(edge);
			LegoFloat empty[2];
			empty[0] = size[0] - filled[0];
			empty[1] = size[1];
			rest->SetSize(empty);
			ControllerEventRecord blank = records->m_records[21];
			blank.m_u = (blank.m_uEnd - blank.m_u) * fraction + blank.m_u;
			SetRaceHudSpriteTexture(rest, &blank);
			rest->SetVisible(1);
		}
		sprite->SetVisible(1);
		position[0] = position[0] + size[0];
		remaining = remaining - 0.2f;
	}
}

// Story mode: the gold bricks found, "n/35" (text 16).
// FUNCTION: LEGORACERS2 0x004321f0
void RaceHud::UpdateRaceHudBrickCount()
{
	if (GetGameControllerSession()->m_unk0x04 == 0) {
		return;
	}
	LegoU8* foyer = (LegoU8*) g_gameController.m_unk0x8c;
	LegoU32 progress[2];
	progress[0] = *(LegoU32*) (foyer + 0x1df4);
	progress[1] = *(LegoU32*) (foyer + 0x1df8);
	LegoU32 found = DecompThiscallFunction(&CountFoyerTrackAndBonusProgress, progress);
	CharBuffer24 text;
	sprintf(text.m_data, "%d/%d", found, 0x23);
	m_texts[16]->InitializeNarrowText(text.m_data, 0xc, 0.0f);
}

static inline LegoU32& GetRaceHudWeaponField(GameObject* p_weapon, LegoU32 p_offset)
{
	return *(LegoU32*) ((LegoU8*) p_weapon + p_offset);
}

extern const LegoFloat g_raceHudWeaponFlashMinimum;

// A tenth of the weapon's +0x54 time, at least 0.3 s, over six.
// FUNCTION: LEGORACERS2 0x00432260
LegoFloat RaceHud::GetRaceHudWeaponFlashInterval(GameObject* p_weapon)
{
	LegoFloat time = 0.0f;
	if (p_weapon != NULL) {
		typedef LegoFloat(__fastcall * TimeSlot)(GameObject*, void*);
		const TimeSlot* slots = (const TimeSlot*) p_weapon->m_vtable;
		time = DecompThiscall(&slots[0x54 / 4], p_weapon);
	}
	if (time < g_raceHudWeaponFlashMinimum) {
		time = g_raceHudWeaponFlashMinimum;
	}
	return time * 0.166666672f;
}

// FUNCTION: LEGORACERS2 0x004322a0
LegoFloat RaceHud::GetRaceHudWeaponFlashPeriod(GameObject* p_weapon)
{
	LegoFloat period = g_raceHudWeaponFlashMinimum + g_raceHudWeaponFlashMinimum;
	LegoFloat interval = this->GetRaceHudWeaponFlashInterval(p_weapon);
	LegoFloat count = (LegoFloat) RoundRaceHudValue(1.0f / period * interval);
	if (count < 1e-05f) {
		return 0.0f;
	}
	return ((interval - count * period) / count + period) * 0.5f;
}

extern const LegoFloat g_raceHudWeaponSpinIntervalLimit;

extern const LegoFloat g_raceHudWeaponSpinAlpha;
extern const LegoFloat g_raceHudWeaponSpinIntervalStart;

extern const LegoFloat g_raceHudWeaponFadeInRate;

extern const LegoFloat g_raceHudWeaponFlashAlpha;

extern const LegoFloat g_raceHudWeaponFlashGrowth;


// The weapon roulette (sprites 14 and 15): spins through the icons while
// the racer's weapon is being chosen (weapon state 2), stops on it, flashes
// the timer icons once it is fired, then fades.
// STUB: LEGORACERS2 0x00432310
void RaceHud::UpdateRaceHudWeapon(LegoFloat p_elapsed)
{
	if (GetGameControllerSession()->m_mode == 5) {
		return;
	}
	GameObject* weapon = ((WeaponsManager*) g_gameController.m_weaponsManager)->FindRacerWeapon(m_racer);
	LegoS32 kind = 0;
	LegoS32 status = -1;
	if (weapon != NULL) {
		kind = GetRaceHudWeaponField(weapon, 0x180);
		switch (GetRaceHudWeaponField(weapon, 0x184)) {
		case 2:
			status = 0;
			break;
		case 3:
			status = 1;
			break;
		case 4:
			status = -1;
			break;
		case 5:
			status = 2;
			break;
		}
	}
	LegoS32 icon = -1;
	LegoS32 previous = -1;
	LegoFloat previousAlpha = 0.0f;
	LegoFloat scale[2];
	scale[0] = 1.0f;
	scale[1] = 1.0f;
	LegoFloat alpha;
	LegoBool32 setTextures = TRUE;
	switch (m_weaponState) {
	case 0: {
		LegoS32 spins = m_weaponSpins;
		if (spins > 10) {
			m_weaponSpinInterval = p_elapsed * 0.1f + m_weaponSpinInterval;
			if (m_weaponSpinInterval > g_raceHudWeaponSpinIntervalLimit) {
				m_weaponSpinInterval = g_raceHudWeaponSpinIntervalLimit;
			}
		}
		LegoBool32 stop = FALSE;
		if (status != 0 && m_weaponTime > m_weaponSpinInterval) {
			if (m_weaponShown == kind) {
				alpha = 1.0f;
				icon = kind + 7;
				m_weaponState = 1;
				*(LegoU32*) &m_weaponTime = 0;
				break;
			}
			stop = TRUE;
		}
		if (m_weaponTime > m_weaponSpinInterval) {
			LegoS32 shown = m_weaponShown;
			*(LegoU32*) &m_weaponTime = 0;
			m_weaponSpins = spins + 1;
			previous = shown + 7;
			previousAlpha = g_raceHudWeaponSpinAlpha;
			if (stop) {
				m_weaponShown = kind;
			}
			else {
				LegoS32 choices = shown != 0 ? 6 : 7;
				GameIntegerRandom* random = &GetGameRandomState()->m_integerStreams[1];
				random->m_state = random->m_state * random->m_multiplier + random->m_increment;
				LegoS32 pick = (((LegoS32) (random->m_state >> 8) * choices) >> 24) + 1;
				if (pick >= shown && shown != 0) {
					++pick;
				}
				m_weaponShown = pick;
			}
			icon = m_weaponShown + 7;
			alpha = 0.0f;
			AudioSourceRecord* sound = m_spinSound;
			if (sound != NULL) {
				DecompThiscallVoid(&sound->m_vtable->m_clearSourceFlag, sound);
				DecompThiscallVoid(&m_spinSound->m_vtable->m_resetPlaybackState, m_spinSound);
			}
			break;
		}
		LegoFloat fade = g_raceHudWeaponSpinAlpha / m_weaponSpinInterval * m_weaponTime;
		previousAlpha = g_raceHudWeaponSpinAlpha - fade;
		alpha = fade;
		m_weaponTime = p_elapsed + m_weaponTime;
		setTextures = FALSE;
		break;
	}
	case 1:
		if (status != 1) {
			m_weaponState = 2;
			*(LegoU32*) &m_weaponTime = 0;
			m_weaponFlashCount = 0;
			*(LegoU32*) &m_weaponFlashTime = 0;
			m_weaponFlashInterval = this->GetRaceHudWeaponFlashInterval(weapon);
			m_weaponFlashPeriod = GetRaceHudWeaponFlashPeriod(weapon);
			if (m_weaponFlashPeriod > 0.0f) {
				m_weaponFlashRate = 1.0f / m_weaponFlashPeriod;
			}
		}
		alpha = 1.0f;
		setTextures = FALSE;
		break;
	case 2: {
		LegoBool32 cycled = FALSE;
		if (m_weaponFlashPeriod + m_weaponFlashPeriod < m_weaponTime) {
			*(LegoU32*) &m_weaponTime = 0;
			m_weaponFlashCycles = m_weaponFlashCycles + 1;
			cycled = TRUE;
			if (status != 2) {
				*(LegoU32*) &m_weaponFlashTime = 0;
				m_weaponFlashInterval = g_raceHudWeaponFlashMinimum;
				m_weaponFlashPeriod = g_raceHudWeaponFlashMinimum;
				m_weaponFlashRate = 1.0f / g_raceHudWeaponFlashMinimum;
			}
		}
		if (!(m_weaponFlashTime > 0.0f) && m_weaponFlashCount <= 6) {
			LegoS32 count = m_weaponFlashCount;
			icon = count == 6 ? 7 : count + 0xf;
			previous = count == 0 ? m_weaponShown + 7 : count + 0xe;
			m_weaponFlashTime = m_weaponFlashInterval;
			m_weaponFlashCount = count + 1;
			m_weaponFlashCycles = 0;
		}
		LegoFloat phase = m_weaponFlashRate * m_weaponTime * 0.5f;
		LegoFloat pulse = phase + phase;
		if (pulse > 1.0f) {
			pulse = 2.0f - pulse;
		}
		LegoFloat grow = (g_raceHudWeaponFlashGrowth - 1.0f) * pulse + 1.0f;
		scale[0] = grow;
		scale[1] = grow;
		if (m_weaponFlashCycles == 0) {
			alpha = g_raceHudWeaponFlashAlpha * phase;
			previousAlpha = (1.0f - phase) * g_raceHudWeaponFlashAlpha;
		}
		else {
			previousAlpha = 0.0f;
			alpha = 0.7f;
		}
		m_weaponFlashTime = m_weaponFlashTime - p_elapsed;
		m_weaponTime = p_elapsed + m_weaponTime;
		if (m_weaponFlashCount > 6 && cycled) {
			m_weaponState = 3;
			*(LegoU32*) &m_weaponTime = 0;
			*(LegoU32*) &m_weaponFlashTime = 0;
		}
		break;
	}
	case 3:
		if (m_weaponTime > 0.2f) {
			alpha = 1.0f;
			m_weaponState = -1;
			*(LegoU32*) &m_weaponTime = 0;
		}
		else {
			alpha = m_weaponTime * g_raceHudWeaponFadeInRate * (1.0f - g_raceHudWeaponFlashAlpha) + g_raceHudWeaponFlashAlpha;
			m_weaponTime = p_elapsed + m_weaponTime;
		}
		setTextures = FALSE;
		break;
	default:
		alpha = 1.0f;
		icon = 7;
		if (status != -1) {
			m_weaponState = 0;
			m_weaponTime = 100.0f;
			m_weaponShown = 0;
			m_weaponSpins = 0;
			m_weaponSpinInterval = g_raceHudWeaponSpinIntervalStart;
		}
		break;
	}

	ControllerEventRecordTable* records = GetRaceHudRecords();
	if (setTextures) {
		if (icon != -1) {
			SetRaceHudSpriteTexture(m_sprites[14], &records->m_records[icon]);
		}
		if (previous != -1) {
			SetRaceHudSpriteTexture(m_sprites[15], &records->m_records[previous]);
		}
	}
	m_sprites[14]->SetAlpha((LegoU8) (LegoS32) (alpha * 255.0f));
	m_sprites[15]->SetAlpha((LegoU8) (LegoS32) (previousAlpha * 255.0f));
	const LegoFloat* base = GetRaceHudPosition(this, 0xd);
	LegoFloat first[2];
	first[0] = base[0] * scale[0];
	first[1] = base[1] * scale[0];
	LegoFloat second[2];
	second[0] = base[0] * scale[1];
	second[1] = base[1] * scale[1];
	m_sprites[14]->SetSize(first);
	m_sprites[15]->SetSize(second);
}


extern const LegoFloat g_raceHudTargetMinimumDepth;

extern const LegoFloat g_raceHudTargetIconLift;

extern const LegoFloat g_raceHudTargetIconScale;

extern const LegoFloat g_raceHudTargetMaximumDepth;

// While this racer aims a targeting weapon (kind 7, state 5), shows every
// other racer's held weapon (state 3) above it (sprites 26..).
// STUB: LEGORACERS2 0x004328d0
void RaceHud::UpdateRaceHudOpponentWeapons()
{
	LegoBool32 hide = FALSE;
	WeaponsManager* weapons = (WeaponsManager*) g_gameController.m_weaponsManager;
	LegoFloat depth;
	GameObject* own = weapons->FindRacerWeapon(m_racer);
	if (own != 0) {
		if (GetRaceHudWeaponField(own, 0x180) != 7) {
			hide = TRUE;
		}
	}
	if (own == NULL || GetRaceHudWeaponField(own, 0x184) != 5 || GetRaceHudWeaponField(own, 0x188) != 1) {
		hide = TRUE;
	}
	GameControllerSession* session = GetGameControllerSession();
	ControllerEventRecordTable* records = GetRaceHudRecords();
	for (LegoS32 index = 0; session->m_unk0x18 > index; index++) {
		RaceRacer* racer = GetRaceHudSessionRacer(session, index);
		if (racer == m_racer) {
			continue;
		}
		GlobalOverlaySprite* icon = m_sprites[26 + index];
		LegoU32 visible = 0;
		if (!hide) {
			GameObject* weapon = weapons->FindRacerWeapon(racer);
			if (weapon && GetRaceHudWeaponField(weapon, 0x184) == 3) {
				LegoFloat screen[2];
				if (ProjectRaceHudPoint(racer->m_mobile, screen, &depth)) {
					LegoFloat clamped = depth;
					if (clamped < g_raceHudTargetMinimumDepth) {
						clamped = g_raceHudTargetMinimumDepth;
					}
					else if (clamped > g_raceHudTargetMaximumDepth) {
						clamped = g_raceHudTargetMaximumDepth;
					}
					LegoFloat scale = g_raceHudTargetMinimumDepth * g_raceHudTargetIconScale / clamped;
					screen[1] = screen[1] - g_raceHudTargetIconLift * scale;
					icon->SetPosition(screen);
					const LegoFloat* base = GetRaceHudPosition(this, 0xd);
					LegoFloat size[2];
					size[0] = base[0] * scale;
					size[1] = base[1] * scale;
					icon->SetSize(size);
					visible = 1;
					SetRaceHudSpriteTexture(icon, &records->m_records[GetRaceHudWeaponField(weapon, 0x180) + 7]);
					icon->SetAlpha(0x7f);
				}
			}
		}
		icon->SetVisible(visible);
	}
}

// The target marker (sprite 16) and "target: <place>" (text 15) for a
// weapon that has picked a target (its slot +0x64).
// STUB: LEGORACERS2 0x00432ae0
void RaceHud::UpdateRaceHudTarget()
{
	GlobalOverlaySprite* marker = m_sprites[16];
	GameObject* weapon = ((WeaponsManager*) g_gameController.m_weaponsManager)->FindRacerWeapon(m_racer);
	m_texts[15]->InitializeTextByIndex(-1, 0, 0.0f);
	LegoU32 visible = 0;
	if (weapon != NULL) {
		typedef LegoU32(__fastcall * TargetSlot)(GameObject*, void*, RaceRacer**);
		const TargetSlot* slots = (const TargetSlot*) weapon->m_vtable;
		RaceRacer* target;
		if (DecompThiscall(&slots[0x64 / 4], weapon, &target) != 0) {
			LegoFloat screen[2];
			LegoFloat depth;
			if (ProjectRaceHudPoint(target->m_mobile, screen, &depth)) {
				marker->SetPosition(screen);
				visible = 1;
			}
			LegoS32 place = target->m_progress->m_place;
			if (place >= 1 && place <= 8) {
				LegoChar number[16];
				sprintf(number, ": %d", place);
				LegoS32 suffix = GetRaceHudPlaceStringIndex(place);
				GlobalOverlayRecord* text = m_texts[15];
				text->SetFont(GetRaceHudFont());
				text->SetList(4);
				text->SetScale(GetRaceHudPosition(this, 0x30)[0]);
				text->InitializeTextByIndex(0x347, 8, 0.0f);
				text->AppendNarrowText(number, 0);
				text->AppendTextByIndex(suffix, 0);
				text->SetPosition(GetRaceHudPosition(this, 0x2f), 0xffffffff);
			}
		}
	}
	marker->SetVisible(visible);
}

// Projects an object's position with the HUD's camera: the screen position
// (0..1) and the distance; 0 when it is hidden or level with the camera.
// STUB: LEGORACERS2 0x00432c30
LegoU32 RaceHud::ProjectRaceHudPoint(GameObject* p_object, LegoFloat* p_screen, LegoFloat* p_depth)
{
	DecompThiscallFunctionVoid(&PrepareGameObjectForRendering, m_camera);
	if (!p_object->IsVisible()) {
		return 0;
	}
	void* lifecycle = GetRaceHudLifecycle(p_object);
	if (lifecycle == NULL) {
		return 0;
	}
	Vector3 offset = *GetRaceHudStatePosition(lifecycle);
	void* cameraState = GetRaceHudObjectState(m_camera);
	const Vector3* eye = GetRaceHudStatePosition(cameraState);
	offset.m_x = offset.m_x - eye->m_x;
	offset.m_y = offset.m_y - eye->m_y;
	offset.m_z = offset.m_z - eye->m_z;
	Matrix3 view;
	view.FUN_004a5040(GetRaceHudStateRotation(cameraState));
	Vector3 local = offset;
	local.FUN_004a4e00(&view);
	if (fabs(local.m_z) < (double) 0.001f) {
		return 0;
	}
	LegoFloat inverse = 1.0f / local.m_z;
	LegoFloat x = local.m_x;
	if ((GetRaceHudViewFlags() & 0x800) != 0) {
		x = x * -1.0f;
	}
	p_screen[0] = x * m_projectionX * inverse + 0.5f;
	p_screen[1] = 0.5f - local.m_y * m_projectionY * inverse;
	*p_depth = (LegoFloat) sqrt(offset.m_z * offset.m_z + offset.m_y * offset.m_y + offset.m_x * offset.m_x);
	return 1;
}

// The suffix string of a place ("st", "nd", "rd", "th").
// STUB: LEGORACERS2 0x00432e00
LegoS32 RaceHud::GetRaceHudPlaceStringIndex(LegoS32 p_place)
{
	if (p_place > 3) {
		return 0x27;
	}
	if (p_place == 3) {
		return 0x2a;
	}
	if (p_place == 2) {
		return 0x29;
	}
	if (p_place == 1) {
		return 0x28;
	}
	return -1;
}

struct RaceHudManagerDispatch {
	GameObjectDispatchView m_object;
	GameObjectDispatchView::Value m_size;
};
GameObject* __fastcall DestroyRaceHudManager(GameObject*, void*, LegoU32);
void __fastcall InitializeRaceHudManager(GameObject*, void*);
void __fastcall RemoveRaceHudManager(GameObject*, void*);
LegoU32 __fastcall GetRaceHudManagerSize(GameObject*, void*);
// GLOBAL: LEGORACERS2 0x00530940
static const RaceHudManagerDispatch g_raceHudManagerDispatch = {
	{&DestroyRaceHudManager,       &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,          &GameObjectBaseNoOp,
	 &InitializeRaceHudManager,    &GameObjectBaseTrue,
	 &GameObjectBaseZeroOneArgument, &RemoveRaceHudManager,
	 &GameObjectBaseZero,          &GameObjectBaseZero,
	 &GameObjectBaseNoOp,          &GameObjectBaseNoOp,
	 &GameObjectBaseDrawChild,     &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,          &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,          &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,  &GameObjectBaseNoOpOneArgument},
	&GetRaceHudManagerSize
};

// PS2 HUDManager::HUDManager. The template's +0x34 is the mode.
// STUB: LEGORACERS2 0x00432e40
void* __fastcall ConstructControllerHudManager(void* p_storage, void*, GameObjectTemplate* p_template)
{
	RaceHudManager* manager = (RaceHudManager*) new (p_storage) GameObject(e_gameObjectClass9, p_template, NULL);
	manager->m_mode = *(LegoU32*) ((LegoU8*) p_template + 0x34);
	manager->m_vtable = &g_raceHudManagerDispatch.m_object;
	manager->m_huds[0] = NULL;
	manager->m_huds[1] = NULL;
	return manager;
}

// Retail 0x00432e80 (inside the inventory entry at 0x00432e40).
LegoU32 __fastcall GetRaceHudManagerSize(GameObject*, void*)
{
	return 0x3f4;
}

// FUNCTION: LEGORACERS2 0x00432e90
GameObject* __fastcall DestroyRaceHudManager(GameObject* p_object, void*, LegoU32 p_flags)
{
	((RaceHudManager*) p_object)->Destruct();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// FUNCTION: LEGORACERS2 0x00432eb0
void RaceHudManager::Destruct()
{
	m_vtable = &g_raceHudManagerDispatch.m_object;
	GameObject::~GameObject();
}

// Reads the positions, loads the HUD textures, places the race map and
// creates "HUD 0" (and "HUD 1" for two players). PS2 HUDManager::InitialiseObject.
// Retail 0x00432ec0 (inside the inventory entry at 0x00432eb0).
void __fastcall InitializeRaceHudManager(GameObject* p_object, void*)
{
	RaceHudManager* manager = (RaceHudManager*) p_object;
	manager->GameObject::Initialize();
	InitializeRaceHudPositions(&manager->m_positions, NULL);
	OverlayTextureManagerLoadHUDTextures(GetRaceHudRecords(), NULL, manager->m_mode);
	if (manager->m_mode == 0) {
		HUDManagerCalcMapParameters(manager, NULL);
	}
	RaceHudTemplate hudTemplate;
	hudTemplate.m_base.m_flags = 6;
	hudTemplate.m_base.m_first = CharBuffer24("NoName");
	hudTemplate.m_base.m_second = CharBuffer24(g_raceHudEmptyName);
	hudTemplate.m_manager = manager;
	manager->m_hudCount = GetGameControllerSession()->m_unk0x00 == 1 ? 2 : 1;
	for (LegoS32 index = 0; index < manager->m_hudCount; ++index) {
		LegoChar name[24];
		sprintf(name, "HUD %d", index);
		hudTemplate.m_base.m_first = CharBuffer24(name);
		void* storage = AllocateHeapMemory(0x208);
		GameObject* hud = storage != NULL ? ConstructRaceHud(storage, NULL, &hudTemplate.m_base) : NULL;
		manager->m_huds[index] = hud;
		hud->m_vtable->m_initialize(hud, NULL);
		manager->m_huds[index]->m_flags |= 0x400000;
	}
}

// PS2 HUDManager::ShutDownObject.
// Retail 0x00433000 (inside the inventory entry at 0x00432eb0).
void __fastcall RemoveRaceHudManager(GameObject* p_object, void*)
{
	RaceHudManager* manager = (RaceHudManager*) p_object;
	for (LegoS32 index = manager->m_hudCount - 1; index >= 0; --index) {
		manager->m_huds[index]->m_vtable->m_remove(manager->m_huds[index], NULL);
		if (manager->m_huds[index] != NULL) {
			manager->m_huds[index]->m_vtable->m_destroy(manager->m_huds[index], NULL, 1);
		}
	}
	ReleaseRaceHudTextures(GetRaceHudRecords(), NULL, manager->m_mode);
	manager->GameObject::Remove();
}

// The arrow's overlay material: colour 2.0, specular 0.5, emissive 0.75,
// power 10, mode 7.
// Retail 0x00433160 (inside the inventory entry at 0x00433130).
void __fastcall InitializeRaceHudArrow(GameObject* p_object, void*)
{
	InitializeFoyerModelRenderObject(p_object, NULL);
	RendererAuxiliaryResourceRecord material;
	memset(&material, 0, sizeof(material));
	for (LegoU32 channel = 0; channel < 4; ++channel) {
		material.m_color0[channel] = 0.0f;
		material.m_color1[channel] = 2.0f;
		material.m_color2[channel] = 0.5f;
		material.m_scaledColor1[channel] = 0.75f;
	}
	material.m_power = 10.0f;
	material.m_modeFactor = 0.0f;
	material.m_mode = 7;
	material.m_path[0] = 0;
	material.m_callback = NULL;
	*(LegoS32*) ((LegoU8*) p_object + 0x18c) = g_displayRenderer->AcquireAuxiliaryResource(&material, 1);
}

void __fastcall SetRaceHudArrowOverlay(GameObject*, void*, LegoU32);

// FUNCTION: LEGORACERS2 0x004332b0
void __fastcall RemoveRaceHudArrow(GameObject* p_object, void*)
{
	g_displayRenderer->ReleaseAuxiliaryResource(*(LegoS32*) ((LegoU8*) p_object + 0x18c));
	DecompThiscallFunctionVoid(&CarDisplayModelRemove, p_object);
}

// Draws the arrow; at the camera (+0x190) it is drawn one unit in front of
// the camera being rendered, over the scene.
// Retail 0x004332d0 (inside the inventory entry at 0x004332b0).
void __fastcall DrawRaceHudArrow(GameObject* p_object, void*)
{
	LegoU8* bytes = (LegoU8*) p_object;
	if (*(LegoU32*) (bytes + 0x184) == 0 && g_unk0x00679ef0 != *(void**) (bytes + 0x188)) {
		return;
	}
	if (p_object->IsVisible() != 1) {
		return;
	}
	GameObjectModelBinding* binding = (GameObjectModelBinding*) p_object->m_unk0x48;
	if (*(LegoU32*) (bytes + 0x190) != 1) {
		SetRaceHudArrowOverlay(p_object, NULL, 1);
		binding = (GameObjectModelBinding*) p_object->m_unk0x48;
		binding->m_vtable->m_update(binding, NULL);
		return;
	}
	SetRaceHudArrowOverlay(p_object, NULL, 0);
	binding = (GameObjectModelBinding*) p_object->m_unk0x48;
	LegoFloat* translation = (LegoFloat*) ((LegoU8*) binding->m_bounds + 0x64);
	LegoFloat saved[3];
	saved[0] = translation[0];
	saved[1] = translation[1];
	saved[2] = translation[2];
	LegoU8* camera = (LegoU8*) g_unk0x00679ef0;
	Matrix3 view;
	view.FUN_004a4d30((const LegoFloat*) (camera + 0x194));
	const LegoFloat* eye = (const LegoFloat*) (camera + 0x188);
	translation = (LegoFloat*) ((LegoU8*) ((GameObjectModelBinding*) p_object->m_unk0x48)->m_bounds + 0x64);
	translation[0] = eye[0] + view.m_values[0][2];
	translation[1] = eye[1] + view.m_values[1][2];
	translation[2] = eye[2] + view.m_values[2][2];
	binding = (GameObjectModelBinding*) p_object->m_unk0x48;
	binding->m_vtable->m_update(binding, NULL);
	translation = (LegoFloat*) ((LegoU8*) ((GameObjectModelBinding*) p_object->m_unk0x48)->m_bounds + 0x64);
	translation[0] = saved[0];
	translation[1] = saved[1];
	translation[2] = saved[2];
}

// Gives every primitive of the arrow's model its material and, unless
// p_depthTest, the flag 8 that draws it over the scene.
// STUB: LEGORACERS2 0x00433400
void __fastcall SetRaceHudArrowOverlay(GameObject* p_object, void*, LegoU32 p_depthTest)
{
	LegoU8* model = (LegoU8*) ((GameObjectModelBinding*) p_object->m_unk0x48)->m_model;
	LegoS32 meshCount = *(LegoS32*) (model + 0x20);
	LegoU16 overlay = p_depthTest == 0 ? 8 : 0;
	for (LegoS32 mesh = 0; mesh < meshCount; ++mesh) {
		LegoU8* entry = *(LegoU8**) (model + 0xc) + mesh * 0x14;
		LegoS32 count = *(LegoS32*) (entry + 8);
		LegoU8* primitive = *(LegoU8**) (entry + 0x10);
		for (LegoS32 index = 0; index < count; ++index, primitive += 0x3c) {
			LegoU16* flags = (LegoU16*) (primitive + 6);
			*flags = (LegoU16) ((*flags & 0xfff7) | overlay);
			*(LegoU16*) (primitive + 4) = (LegoU16) *(LegoS32*) ((LegoU8*) p_object + 0x18c);
		}
	}
}

// The fraction of the screen the HUD keeps inside.
// GLOBAL: LEGORACERS2 0x00530728
extern const LegoFloat g_raceHudSafeAreaFraction = 0.925f;

// The HUD's fade time in seconds.
// GLOBAL: LEGORACERS2 0x00530758
extern const LegoFloat g_raceHudFadeSeconds = 1.0f;

// How long the best-lap message stays up.
// GLOBAL: LEGORACERS2 0x0053075c
extern const LegoFloat g_raceHudBestLapMessageSeconds = 3.83f;

// Speedometer unit conversion (m/s to mph).
// GLOBAL: LEGORACERS2 0x00530730
extern const LegoFloat g_raceHudMetresPerSecondToMph = 2.23741460f;

// Checkpoint arrow: flying speed, time rate and bob amplitudes.
// GLOBAL: LEGORACERS2 0x00530744
extern const LegoFloat g_raceHudArrowFlySpeed = 80.0f;

// (read by UpdateRaceHudArrow)
// GLOBAL: LEGORACERS2 0x00530748
extern const LegoFloat g_raceHudArrowTimeRate = 10.0f;

// (read by UpdateRaceHudArrow)
// GLOBAL: LEGORACERS2 0x0053074c
extern const LegoFloat g_raceHudArrowBobInFront = 0.5f;

// (read by UpdateRaceHudArrow)
// GLOBAL: LEGORACERS2 0x00530750
extern const LegoFloat g_raceHudArrowBobAtTarget = 0.2f;

// Power bar fill/drain rate per second.
// GLOBAL: LEGORACERS2 0x00530754
extern const LegoFloat g_raceHudPowerBarRate = 1.0f;

// Weapon roulette: first spin interval, its limit and the outgoing icon's alpha.
// GLOBAL: LEGORACERS2 0x00530760
extern const LegoFloat g_raceHudWeaponSpinIntervalStart = 0.1f;

// (read by UpdateRaceHudWeapon)
// GLOBAL: LEGORACERS2 0x00530764
extern const LegoFloat g_raceHudWeaponSpinIntervalLimit = 0.3f;

// (read by UpdateRaceHudWeapon)
// GLOBAL: LEGORACERS2 0x00530768
extern const LegoFloat g_raceHudWeaponSpinAlpha = 0.7f;

// Weapon timer flash: shortest interval, icon alpha and pulse growth.
// GLOBAL: LEGORACERS2 0x0053076c
extern const LegoFloat g_raceHudWeaponFlashMinimum = 0.3f;

// (read by UpdateRaceHudWeapon)
// GLOBAL: LEGORACERS2 0x00530770
extern const LegoFloat g_raceHudWeaponFlashAlpha = 0.7f;

// (read by UpdateRaceHudWeapon)
// GLOBAL: LEGORACERS2 0x00530774
extern const LegoFloat g_raceHudWeaponFlashGrowth = 1.1f;

// Opponent weapon icons: depth clamp, icon scale and lift.
// GLOBAL: LEGORACERS2 0x00530778
extern const LegoFloat g_raceHudTargetMinimumDepth = 10.0f;

// (read by UpdateRaceHudOpponentWeapons)
// GLOBAL: LEGORACERS2 0x0053077c
extern const LegoFloat g_raceHudTargetMaximumDepth = 200.0f;

// (read by UpdateRaceHudOpponentWeapons)
// GLOBAL: LEGORACERS2 0x00530780
extern const LegoFloat g_raceHudTargetIconScale = 2.0f;

// (read by UpdateRaceHudOpponentWeapons)
// GLOBAL: LEGORACERS2 0x00530784
extern const LegoFloat g_raceHudTargetIconLift = 0.1f;

// Weapon icon fade-in rate after the flash (1 / 0.2 s).
// GLOBAL: LEGORACERS2 0x00530934
extern const LegoFloat g_raceHudWeaponFadeInRate = 5.0f;
