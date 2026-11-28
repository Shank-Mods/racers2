#include "audio/sources/collisionsfxmanager.h"
#include "core/strings/charbuffer128.h"
#include "core/strings/charbuffer24.h"
#include "frontend/secondary/secondarybrickresources.h"
#include "game/controller/gamecontroller.h"
#include "game/session/gamecontrollerplayers.h"
#include "game/session/gamecontrollersession.h"
#include "game/weapons/weaponsmanager.h"
#include "memory/memoryheap.h"
#include "scene/effects/effectsmanager.h"

#include "core/application/commandline.h"

#include <new.h>
#include <stdio.h>
#include <string.h>

void __fastcall UpdateControllerSelectionProgress(void*, void*, LegoU32);     // 4339e0
void __fastcall SetControllerSelectionProgressValue(void*, void*, LegoFloat); // 502a10
void __fastcall InitializeSecondaryVoiceResources(void*, void*, LegoS32);     // 460190
void __fastcall LoadSecondaryControllerPreview(void*, void*, LegoU32);        // 435b40
GameObject* __cdecl CreateBonusGameManager(LegoS32);                          // 496760

// Retail passes the writable empty string at 0x00553888; its extent is unknown.
static LegoChar g_controllerManagerEmptyName[8] = "";

// The saved world file for a world: "/levelname" on the command line wins,
// otherwise 1 arctic, 2 dino, 3 mars, 4 carcraze and anything else sandy.
// The result is a function-local static (retail 0x0055e060, guard byte
// 0x0055e108). PS2 GameManager::GetWorldName.
// STUB: LEGORACERS2 0x00408910
void* __fastcall BuildControllerModeTemplate(GameController*, void*, LegoS32 p_world)
{
	LegoChar name[64];
	if (FUN_004b4a60((LegoChar*) "/levelname")) {
		FUN_004b4a80((LegoChar*) "/levelname", name, sizeof(name));
	}
	else {
		const LegoChar* world;
		switch (p_world) {
		case 1:
			world = "arctic";
			break;
		case 2:
			world = "dino";
			break;
		case 3:
			world = "mars";
			break;
		case 4:
			world = "carcraze";
			break;
		default:
			world = "sandy";
			break;
		}
		strcpy(name, world);
	}
	static CharBuffer128 path;
	sprintf(path.m_data, "Game Data\\Saved Worlds\\%s.wrl", name);
	return &path;
}

// Creates the managers a race, battle or bonus game needs and advances the
// loading bar from p_progressStart to p_progressEnd as it goes: the effects
// manager (+0xa4), weapons manager (+0xac), brick pool (+0xa0), the NPC voice
// lines, each human player's portrait, the bonus game manager (+0xbc) and the
// collision sound manager (+0xd0). PS2 GameManager::CreateInGameManagers.
//
// Retail inlines the brick pool's constructor; this draft calls the copy the
// menu already uses. It also builds each template through a temporary copy.
// STUB: LEGORACERS2 0x00408bf0
void __fastcall CreateInGameManagers(
	GameController* p_controller,
	void*,
	LegoFloat p_progressStart,
	LegoFloat p_progressEnd
)
{
	LegoFloat range = p_progressEnd - p_progressStart;

	GameObjectTemplate effectsTemplate;
	effectsTemplate.m_flags = 2;
	effectsTemplate.m_first = CharBuffer24("Effects Manager");
	effectsTemplate.m_second = CharBuffer24(g_controllerManagerEmptyName);
	EffectsManager* effects = (EffectsManager*) AllocateHeapMemory(sizeof(EffectsManager));
	if (effects != NULL) {
		effects = new (effects) EffectsManager(&effectsTemplate);
	}
	p_controller->m_effectsManager = effects;
	effects->m_flags |= 0x400000;
	GameObject* object = p_controller->m_effectsManager;
	DecompThiscallVoid(&object->m_vtable->m_initialize, object);
	SetControllerSelectionProgressValue(p_controller->m_unk0xd4, NULL, range * 0.1f + p_progressStart);
	UpdateControllerSelectionProgress(p_controller->m_unk0xd4, NULL, 0);

	GameObjectTemplate weaponsTemplate;
	weaponsTemplate.m_flags = 2;
	weaponsTemplate.m_first = CharBuffer24("Weapons Manager");
	weaponsTemplate.m_second = CharBuffer24(g_controllerManagerEmptyName);
	WeaponsManager* weapons = (WeaponsManager*) AllocateHeapMemory(sizeof(WeaponsManager));
	if (weapons != NULL) {
		weapons = new (weapons) WeaponsManager(&weaponsTemplate);
	}
	p_controller->m_weaponsManager = weapons;
	weapons->m_flags |= 0x400000;
	object = p_controller->m_weaponsManager;
	DecompThiscallVoid(&object->m_vtable->m_initialize, object);
	LegoFloat poolProgressStart = range * 0.2f + p_progressStart;
	SetControllerSelectionProgressValue(p_controller->m_unk0xd4, NULL, poolProgressStart);
	UpdateControllerSelectionProgress(p_controller->m_unk0xd4, NULL, 0);

	// One car configuration per player slot; the pool loads only the bricks
	// those cars use.
	StartupPlayerSettings* players = (StartupPlayerSettings*) ((LegoU8*) g_gameControllerSession + 0x4c);
	void* playerCars[8];
	LegoS32 player;
	for (player = 0; player < 8; player++) {
		playerCars[player] = &players[player].m_carConfiguration;
	}
	SecondaryCarResourceTemplate poolTemplate;
	poolTemplate.m_base.m_flags = 2;
	poolTemplate.m_base.m_first = CharBuffer24("NoName");
	poolTemplate.m_base.m_second = CharBuffer24(g_controllerManagerEmptyName);
	poolTemplate.m_allBricksPath = g_secondaryAllBrickPath;
	poolTemplate.m_genericBricksPath = CharBuffer128(g_controllerManagerEmptyName);
	poolTemplate.m_worldBricksPath = CharBuffer128(g_controllerManagerEmptyName);
	poolTemplate.m_defaultCars = playerCars;
	poolTemplate.m_defaultCarCount = g_gameControllerSession->m_unk0x18;
	poolTemplate.m_savedCars = NULL;
	poolTemplate.m_savedCarCount = 0;
	poolTemplate.m_loadMode = 0;
	poolTemplate.m_createDisplay = 0;
	poolTemplate.m_progressStart = poolProgressStart;
	poolTemplate.m_progressEnd = range * 0.7f + p_progressStart;
	GameObject* pool = ConstructSecondaryCarResources(&poolTemplate);
	p_controller->m_brickPool = pool;
	DecompThiscallVoid(&pool->m_vtable->m_initialize, pool);

	InitializeSecondaryVoiceResources(p_controller->m_npcTextManager, NULL, g_gameControllerSession->m_selectedMode);
	SetControllerSelectionProgressValue(p_controller->m_unk0xd4, NULL, range * 0.75f + p_progressStart);
	UpdateControllerSelectionProgress(p_controller->m_unk0xd4, NULL, 0);

	void* portraits = g_gameController.m_unk0x90;
	for (player = 0; player < (LegoS32) g_gameControllerSession->m_unk0x18; player++) {
		players = (StartupPlayerSettings*) ((LegoU8*) g_gameControllerSession + 0x4c);
		if (players[player].m_unk0x0c == 1) {
			LoadSecondaryControllerPreview(portraits, NULL, (LegoU32) players[player].m_unk0x324);
		}
	}
	SetControllerSelectionProgressValue(p_controller->m_unk0xd4, NULL, range * 0.8f + p_progressStart);
	UpdateControllerSelectionProgress(p_controller->m_unk0xd4, NULL, 0);

	p_controller->m_bonusGameManager = CreateBonusGameManager(g_gameControllerSession->m_selectedMode);
	SetControllerSelectionProgressValue(p_controller->m_unk0xd4, NULL, range * 0.9f + p_progressStart);
	UpdateControllerSelectionProgress(p_controller->m_unk0xd4, NULL, 0);

	GameObjectTemplate collisionTemplate;
	collisionTemplate.m_flags = 2;
	collisionTemplate.m_first = CharBuffer24("CollSFX Manager");
	collisionTemplate.m_second = CharBuffer24(g_controllerManagerEmptyName);
	CollisionSfxManager* collisionSounds = (CollisionSfxManager*) AllocateHeapMemory(sizeof(CollisionSfxManager));
	if (collisionSounds != NULL) {
		collisionSounds = new (collisionSounds) CollisionSfxManager(&collisionTemplate);
	}
	p_controller->m_collisionSfxManager = collisionSounds;
	DecompThiscallVoid(&collisionSounds->m_vtable->m_initialize, collisionSounds);
	SetControllerSelectionProgressValue(p_controller->m_unk0xd4, NULL, range + p_progressStart);
	UpdateControllerSelectionProgress(p_controller->m_unk0xd4, NULL, 0);
}
