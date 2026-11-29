#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gamemanager.h"
#include "game/weapons/weaponcommon.h"
#include "game/weapons/weapontables.h"
#include "memory/memoryheap.h"
#include "physics/dynamics/physicallifecycle.h"
#include "render/core/renderer.h"
#include "render/fonts/bitmapfontset.h"
#include "scene/effects/controllersceneobject.h"

#include <new.h>

LegoS32 __fastcall GetModelPointSortKey(DisplayRenderer*, void*, const Vector3*); // 4bdf00

// The bonus game manager (PS2 BonusGameManager), stored in GameController
// +0xbc. One class per world; they share the base setup below and differ in
// the pickup model (+0xdc) and their own slots +0x54..+0x60. The tables come
// from weapontables.cpp (generated), where every unrecovered slot is a guard.
//   +0xdc   pickup model path        +0xe4  BONUS_SCORE, BONUS_GUARD and
//   +0xf8   state (8 after setup)           TIMER_WARN sound records
//   +0x100  score text record        +0x128 cleared by the constructor
// The pause and character code already read the state at +0xf8.

// Retail passes the writable empty string at 0x00553888; its extent is unknown.
static LegoChar g_bonusEmptyName[8] = "";

template <class T>
inline T& BonusField(GameObject* p_manager, LegoU32 p_offset)
{
	return *(T*) ((LegoU8*) p_manager + p_offset);
}

inline void SetBonusTable(GameObject* p_manager, const WeaponObjectDispatch* p_table)
{
	p_manager->m_vtable = (const GameObjectDispatchView*) p_table;
}

GameObject* __fastcall ConstructBonusGameManager(void*, void*);

// STUB: LEGORACERS2 0x00495480
GameObject* ConstructDinoBonusGame(void* p_storage, void*)
{
	GameObject* manager = ConstructBonusGameManager(p_storage, NULL);
	SetBonusTable(manager, &g_weaponBonusDinoObjectDispatch);
	BonusField<const LegoChar*>(manager, 0xdc) = "game data\\common\\models\\pickups\\bonus_dino.md2";
	return manager;
}

// STUB: LEGORACERS2 0x00495680
GameObject* ConstructArcticBonusGame(void* p_storage, void*)
{
	GameObject* manager = ConstructBonusGameManager(p_storage, NULL);
	SetBonusTable(manager, &g_weaponBonusArcticObjectDispatch);
	BonusField<const LegoChar*>(manager, 0xdc) = "game data\\common\\models\\pickups\\bonus_arctic.md2";
	return manager;
}

// GLOBAL: LEGORACERS2 0x00578218
static GameObjectTemplate g_bonusGameTemplate;

// STUB: LEGORACERS2 0x004966a0
static void InitializeBonusGameTemplate()
{
	g_bonusGameTemplate.m_flags = 2;
	g_bonusGameTemplate.m_first = CharBuffer24("NoName");
	g_bonusGameTemplate.m_second = CharBuffer24(g_bonusEmptyName);
}

struct BonusGameTemplateStartup {
	BonusGameTemplateStartup() { InitializeBonusGameTemplate(); }
};
static BonusGameTemplateStartup g_bonusGameTemplateStartup;

// Retail builds the type word with the unrecovered helper at 0x00401410.
// STUB: LEGORACERS2 0x00496700
GameObject* __fastcall ConstructBonusGameManager(void* p_storage, void*)
{
	GameObject* manager = new (p_storage) GameObject(0x900, &g_bonusGameTemplate, NULL);
	BonusField<LegoU32>(manager, 0x128) = 0;
	SetBonusTable(manager, &g_weaponBonusGameObjectDispatch);
	return manager;
}

GameObject* ConstructSandyBonusGame(void*, void*);
GameObject* ConstructArcticBonusGame(void*, void*);
GameObject* ConstructDinoBonusGame(void*, void*);
GameObject* ConstructMarsBonusGame(void*, void*);
GameObject* ConstructXalaxBonusGame(void*, void*);

// Creates the bonus game manager for the world (0 sandy, 1 arctic, 2 dino,
// 3 mars, anything else xalax) and runs its setup. As in retail, a failed
// allocation is not checked before the setup call.
// STUB: LEGORACERS2 0x00496760
GameObject* __cdecl CreateBonusGameManager(LegoS32 p_world)
{
	GameObject* manager = NULL;
	void* storage;
	switch (p_world) {
	case 0:
		storage = AllocateHeapMemory(0x208);
		if (storage != NULL) {
			manager = ConstructSandyBonusGame(storage, NULL);
		}
		break;
	case 1:
		storage = AllocateHeapMemory(0x168);
		if (storage != NULL) {
			manager = ConstructArcticBonusGame(storage, NULL);
		}
		break;
	case 2:
		storage = AllocateHeapMemory(0x15c);
		if (storage != NULL) {
			manager = ConstructDinoBonusGame(storage, NULL);
		}
		break;
	case 3:
		storage = AllocateHeapMemory(0x15c);
		if (storage != NULL) {
			manager = ConstructMarsBonusGame(storage, NULL);
		}
		break;
	default:
		storage = AllocateHeapMemory(0x15c);
		if (storage != NULL) {
			manager = ConstructXalaxBonusGame(storage, NULL);
		}
		break;
	}
	DecompThiscallVoid(&manager->m_vtable->m_initialize, manager);
	return manager;
}

// Retail keeps the three sound templates as function-local statics
// (0x00578260, 0x00578380, 0x005784d0, guard byte 0x00578258) and clears
// their second flag word every time.
static AudioSourceTemplate MakeBonusSound(const LegoChar* p_name, const LegoChar* p_path)
{
	AudioSourceTemplate source = MakeAudioSourceTemplate(CharBuffer24("noname"), CharBuffer24(p_name), CharBuffer128(p_path));
	return source;
}

// The shared setup: a centred score text record in the second font and the
// three sounds. PS2 BonusGameManager::InitialiseObject.
// Retail 0x00496860. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall InitializeBonusGameManager(GameObject* p_manager, void*)
{
	if ((p_manager->m_flags & 0x800000) == 0) {
		LegoU32 parameters[13];
		for (LegoS32 word = 0; word < 13; word++) {
			parameters[word] = 0;
		}
		parameters[1] = 0xffffffff;
		parameters[6] = 0x3f800000;
		parameters[7] = 0x3f800000;
		parameters[10] = 0x3f800000;
		GlobalOverlayRecord* record = g_globalOverlayManager.AllocateRecord(parameters, -1);
		BonusField<GlobalOverlayRecord*>(p_manager, 0x100) = record;
		LegoFloat position[2];
		position[0] = 0.5f;
		position[1] = 0.5f;
		record->SetPosition(position, 0xffffffff);
		BonusField<GlobalOverlayRecord*>(p_manager, 0x100)->SetFont(g_gameController.m_fontSet->m_fonts[1]);

		static AudioSourceTemplate score = MakeBonusSound("BONUS_SCORE", "game data\\sounds\\common\\checkpt.vag");
		static AudioSourceTemplate guard = MakeBonusSound("BONUS_GUARD", "game data\\sounds\\weapons\\ststeal.vag");
		static AudioSourceTemplate warn = MakeBonusSound("TIMER_WARN", "game data\\sounds\\common\\timeout.vag");
		score.m_flags[1] = 0;
		guard.m_flags[1] = 0;
		warn.m_flags[1] = 0;
		AudioService* audio = GetAudioService(1);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &score, (LegoU32) p_manager, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &guard, (LegoU32) p_manager, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &warn, (LegoU32) p_manager, 0);
		CharBuffer24 scoreName("BONUS_SCORE");
		BonusField<AudioSourceRecord*>(p_manager, 0xe4) =
			DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_manager, (LPCSTR) scoreName.m_data);
		CharBuffer24 guardName("BONUS_GUARD");
		BonusField<AudioSourceRecord*>(p_manager, 0xe8) =
			DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_manager, (LPCSTR) guardName.m_data);
		CharBuffer24 warnName("TIMER_WARN");
		BonusField<AudioSourceRecord*>(p_manager, 0xec) =
			DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_manager, (LPCSTR) warnName.m_data);
	}
	p_manager->GameObject::Initialize();
	BonusField<LegoU32>(p_manager, 0xf8) = 8;
}

// PS2 BonusGameManager::ShutDownObject (slot +0x1c): stops the three sounds,
// frees the score text and the class's textures (slot +0x64).
// STUB: LEGORACERS2 0x00496e10
void __fastcall RemoveBonusGameManager(GameObject* p_manager, void*)
{
	p_manager->GameObject::Remove();
	AudioService* audio = GetAudioService(1);
	audio->m_vtable->m_releaseSource(audio, NULL, BonusField<AudioSourceRecord*>(p_manager, 0xec));
	audio->m_vtable->m_releaseSource(audio, NULL, BonusField<AudioSourceRecord*>(p_manager, 0xe8));
	audio->m_vtable->m_releaseSource(audio, NULL, BonusField<AudioSourceRecord*>(p_manager, 0xe4));
	BonusField<GlobalOverlayRecord*>(p_manager, 0x100)->Release();
	typedef void(__fastcall * ReleaseTextures)(GameObject*, void*);
	((ReleaseTextures) ((void* const*) p_manager->m_vtable)[0x64 / 4])(p_manager, NULL);
}

// The bonus game manager's update slot: runs the current state. Setup leaves
// the state at 8, so outside a bonus game (every race) it does nothing. The
// state routines (0 intro 0x004972a0, 1 0x00497300, 2 the manager's slot
// +0x7c, 3 end pause 0x004978b0, 4 outro 0x004979d0, 6 post-award menu
// 0x00497a50) are bonus-game only and not recovered.
// Retail 0x00496e70 (inside the inventory entry at 0x00496e10).
LegoU32 __fastcall UpdateBonusGameManager(GameObject* p_manager, void*, LegoU32)
{
	switch (BonusField<LegoU32>(p_manager, 0xf8)) {
	case 0:
		ReportUnfinishedFunction(0x004972a0);
	case 1:
		ReportUnfinishedFunction(0x00497300);
	case 2:
		ReportUnfinishedFunction(0x00496e70);
	case 3:
		ReportUnfinishedFunction(0x004978b0);
	case 4:
		ReportUnfinishedFunction(0x004979d0);
	case 6:
		ReportUnfinishedFunction(0x00497a50);
	default:
		return 0;
	}
}

// Takes the bonus HUD's map, marker and score objects from the race HUD
// (eight words: two sprite arrays, five sprites/texts and the map texture)
// and calls three of the bonus manager's own setup slots. Bonus games only;
// not recovered yet.
// STUB: LEGORACERS2 0x00497a90
void __fastcall SetBonusGameHudObjects(GameObject*, void*, const void*)
{
	ReportUnfinishedFunction(0x00497a90);
}

// Frees the bonus HUD's textures (slot +0x64) once SetBonusGameHudObjects
// has taken them (+0x128 set).
// STUB: LEGORACERS2 0x00498070
void __fastcall ReleaseBonusGameTextures(GameObject* p_manager, void*)
{
	if (BonusField<LegoU32>(p_manager, 0x128) == 0) {
		return;
	}
	g_displayRenderer->ReleaseTextureResourceReference(BonusField<LegoS32>(p_manager, 0x14c), 1);
	g_displayRenderer->ReleaseTextureResourceReference(BonusField<LegoS32>(p_manager, 0x150), 1);
	g_displayRenderer->ReleaseTextureResourceReference(BonusField<LegoS32>(p_manager, 0x154), 1);
	g_displayRenderer->ReleaseTextureResourceReference(BonusField<LegoS32>(p_manager, 0x84), 1);
	g_displayRenderer->ReleaseTextureResourceReference(BonusField<LegoS32>(p_manager, 0x80), 1);
	g_displayRenderer->ReleaseTextureResourceReference(BonusField<LegoS32>(p_manager, 0x124), 1);
}

// The bonus HUD's per-frame update (0x00497d20 and the manager's slots
// +0x84 and +0x88). Bonus games only; not recovered yet.
// STUB: LEGORACERS2 0x00498100
void __fastcall UpdateBonusGameHud(GameObject*, void*)
{
	ReportUnfinishedFunction(0x00498100);
}

// STUB: LEGORACERS2 0x004982c0
GameObject* ConstructXalaxBonusGame(void* p_storage, void*)
{
	GameObject* manager = ConstructBonusGameManager(p_storage, NULL);
	SetBonusTable(manager, &g_weaponBonusXalaxObjectDispatch);
	BonusField<const LegoChar*>(manager, 0xdc) = "game data\\common\\models\\pickups\\bonus_xalax.md2";
	return manager;
}

// STUB: LEGORACERS2 0x00498420
GameObject* ConstructMarsBonusGame(void* p_storage, void*)
{
	GameObject* manager = ConstructBonusGameManager(p_storage, NULL);
	SetBonusTable(manager, &g_weaponBonusMarsObjectDispatch);
	BonusField<const LegoChar*>(manager, 0xdc) = "game data\\common\\models\\pickups\\bonus_mars.md2";
	return manager;
}

// The sandy bonus game has no pickup model; +0x204 starts at -1.
// STUB: LEGORACERS2 0x004985e0
GameObject* ConstructSandyBonusGame(void* p_storage, void*)
{
	GameObject* manager = ConstructBonusGameManager(p_storage, NULL);
	SetBonusTable(manager, &g_weaponBonusSandyObjectDispatch);
	BonusField<const LegoChar*>(manager, 0xdc) = NULL;
	BonusField<LegoS32>(manager, 0x204) = -1;
	return manager;
}
// The sandy bonus game's draw slot (+0x30): while a target is marked (+0x204,
// an index into the targets from +0x98), the controller scene's marker is
// placed 3 units above it and queued in the ordered draw list.
// Retail 0x00499450 (not in the function inventory).
void __fastcall DrawSandyBonusGame(GameObject* p_manager, void*)
{
	LegoS32 target = BonusField<LegoS32>(p_manager, 0x204);
	if (target == -1) {
		return;
	}
	GameObject* object = BonusField<GameObject*>(p_manager, 0x98 + target * 4);
	PhysicalLifecycleState* state = (PhysicalLifecycleState*) object->m_lifecycle0x54;
	Vector3 position = *state->GetTransformDispatch()->m_position(state, NULL);
	position.m_y = 3.0f + position.m_y;
	LegoU8* marker = (LegoU8*) ((ControllerSceneObject*) GetControllerSceneObject())->m_secondaryObject;
	*(Vector3*) (marker + 0x10) = position;
	LegoS32 sortKey = GetModelPointSortKey(g_displayRenderer, NULL, &position);
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, void*, LegoS32);
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[1];
	DecompThiscallVoid((const Insert*) queue->m_vtable, queue, 2, 0, (void*) marker, sortKey);
}