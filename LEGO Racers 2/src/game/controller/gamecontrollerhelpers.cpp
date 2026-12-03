#include "audio/service/audioservice.h"
#include "core/strings/charbuffer24.h"
#include "frontend/foyer/controllerfoyerlifecycle.h"
#include "frontend/foyer/controllerfoyertaskmanager.h"
#include "frontend/foyer/foyermanager.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/session/gamecontrollerplayers.h"
#include "game/session/gamecontrollersession.h"
#include "game/session/gamecontrollersessionqueries.h"
#include "game/state/gamerandom.h"
#include "game/race/racemanager.h"
#include "game/world/legoworld.h"
#include "input/controller/inputcontrollermanager.h"
#include "input/service/inputdeviceservice.h"
#include "memory/heapaddresswalk.h"
#include "memory/memoryheap.h"
#include "network/networkdeferred.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "game/session/storysession.h"
#include "scene/effects/controllersceneobject.h"
#include "scene/effects/effectsmanager.h"

#include <new.h>
#include <stdio.h>

struct ControllerModeMenuDispatch {
	void(__fastcall* m_destroy)(void*, void*, LegoU32);
	undefined m_unk0x04[0x0c];
	void(__fastcall* m_initialize)(void*, void*);
	undefined m_unk0x14[0x08];
	void(__fastcall* m_update)(void*, void*);
};
DECOMP_STATIC_ASSERT(offsetof(ControllerModeMenuDispatch, m_update) == 0x1c);

                    // 40a170
               // 408bf0
void* __cdecl GetControllerTaskManager();                                                         // 45ba20
void __fastcall ResetActiveTextBoxManager(GameObject*, void*);                                    // 439030
void __fastcall ClearTextBoxManagerResources(GameObject*, void*);                                 // 438540
void __cdecl ResetControllerInputState();                                                         // 47e3b0
void __cdecl ResetControllerTaskOverlayState();                                                   // 45ba70
                               // 4091e0
                          // 409550
                 // 40a1d0
void* __fastcall ConstructControllerHudManager(void*, void*, GameObjectTemplate*);                // 432e40
#include "game/race/legoracer.h"
#include "frontend/resources/controllerloadingprogress.h"
void __fastcall SetControllerBodyInputEnabled(void*, void*, LegoU32);
                  // 409440
GameObject* __cdecl FindGameObjectByName(const LegoChar*, LegoU32, const LegoU32*);
void RequestDeferredWindowDestruction();

struct ControllerFoyerModeView : GameObject {
	undefined m_prefix[0xe8 - 0x58];
	LegoU32 m_isExploreMode;
};

struct ControllerManagerSceneStateView : GameObject {
	undefined m_prefix[0x64 - 0x58];
	LegoU32 m_currentOverlay;
};

struct ControllerSceneObjectStateView {
	undefined m_prefix[0x58];
	LegoU32 m_active;
	LegoU32 m_sceneToken;
};

struct ControllerHudTemplateView {
	GameObjectTemplate m_base;
	LegoU32 m_bonusMode;
};
DECOMP_STATIC_ASSERT(offsetof(ControllerHudTemplateView, m_bonusMode) == 0x34);

struct RaceManagerSceneView : GameObject {
	undefined m_prefix0x58[0x64 - 0x58];
	void* m_checkpointSupervisor;
	void* m_aiSupervisor;
};
DECOMP_STATIC_ASSERT(offsetof(RaceManagerSceneView, m_checkpointSupervisor) == 0x64);
DECOMP_STATIC_ASSERT(offsetof(RaceManagerSceneView, m_aiSupervisor) == 0x68);

union ControllerTemplateStorage {
	LegoU32 m_alignment;
	LegoU8 m_bytes[sizeof(GameObjectTemplate)];
};

union ControllerHudTemplateStorage {
	LegoU32 m_alignment;
	LegoU8 m_bytes[sizeof(ControllerHudTemplateView)];
};

static GameObjectTemplate* InitializeControllerTemplate(
	ControllerTemplateStorage* p_storage,
	LegoU32 p_flags,
	const LegoChar* p_first,
	const LegoChar* p_second
)
{
	GameObjectTemplate* result = (GameObjectTemplate*) p_storage->m_bytes;
	new (&result->m_first) CharBuffer24(p_first);
	new (&result->m_second) CharBuffer24(p_second);
	result->m_flags = p_flags;
	return result;
}

static ControllerHudTemplateView* InitializeControllerHudTemplate(
	ControllerHudTemplateStorage* p_storage,
	LegoU32 p_bonusMode
)
{
	ControllerHudTemplateView* result = (ControllerHudTemplateView*) p_storage->m_bytes;
	new (&result->m_base.m_first) CharBuffer24("HUD_Manager");
	new (&result->m_base.m_second) CharBuffer24("");
	result->m_base.m_flags = 2;
	result->m_bonusMode = p_bonusMode;
	return result;
}

struct ControllerNetworkStateView : GameObject {
	LegoU32 m_unk0x58;
	LegoU32 m_state;
};

// STUB: LEGORACERS2 0x00408710
void GameController::PrepareControllerSelection()
{
	const RendererMainDispatch* rendererDispatch = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	LegoU32 selectionQuality = g_gameController.m_unk0x348;
	DecompThiscallVoid(&rendererDispatch->m_setTextureQuality, g_displayRenderer, selectionQuality);
	DecompThiscall(&rendererDispatch->m_setDeviceResourceMode, g_displayRenderer, 0);

	ControllerLoadingProgress* selectionProgress = (ControllerLoadingProgress*) g_gameController.m_unk0xd4;
	selectionProgress->InitializeControllerSelectionProgress(0);
	if (DecompThiscall(&rendererDispatch->m_setDeviceResourceMode, g_displayRenderer, 2) == 0) {
		RequestDeferredWindowDestruction();
	}
	selectionProgress->UpdateControllerSelectionProgress(1);
	DecompThiscall(&rendererDispatch->m_setDeviceResourceMode, g_displayRenderer, 1);
	LoadControllerSceneResources(0);
	selectionProgress->SetControllerSelectionProgressValue(0.05f);
	selectionProgress->UpdateControllerSelectionProgress(0);
	CreateControllerCameras();
	selectionProgress->SetControllerSelectionProgressValue(0.06f);
	selectionProgress->UpdateControllerSelectionProgress(0);
	this->CreateInGameManagers(0.06f, 0.2f);
	GetControllerTaskManager();
	GetControllerSceneObject();
	selectionProgress->SetControllerSelectionProgressValue(0.21f);
	selectionProgress->UpdateControllerSelectionProgress(0);

	void* storage = AllocateHeapMemory(0x345c);
	void* modeMenu = NULL;
	if (storage != NULL) {
		void* modeTemplate =
			BuildControllerModeTemplate(GetGameControllerSession()->m_selectedMode);
		modeMenu = new (storage) LegoWorld((const CharBuffer128*) modeTemplate);
	}
	m_unk0xdc = (LegoU32) modeMenu;
	ControllerModeMenuDispatch* dispatch = (ControllerModeMenuDispatch*) *(void**) modeMenu;
	dispatch->m_initialize(modeMenu, NULL);

	selectionProgress->SetControllerSelectionProgressValue(0.22f);
	selectionProgress->UpdateControllerSelectionProgress(0);
	m_unk0xe0 = GetGameControllerSession()->m_selectedMode;
}

// STUB: LEGORACERS2 0x00408850
void GameController::ResetControllerSelection()
{
	DecompThiscallFunctionVoid(&ResetActiveTextBoxManager, m_textBoxManager);

	void* modeMenu = (void*) m_unk0xdc;
	if (modeMenu != NULL) {
		ControllerModeMenuDispatch* dispatch = (ControllerModeMenuDispatch*) *(void**) modeMenu;
		dispatch->m_update(modeMenu, NULL);
		modeMenu = (void*) m_unk0xdc;
		if (modeMenu != NULL) {
			dispatch = (ControllerModeMenuDispatch*) *(void**) modeMenu;
			dispatch->m_destroy(modeMenu, NULL, 1);
		}
		m_unk0xdc = 0;
	}

	ResetControllerInputState();
	ResetControllerTaskOverlayState();
	this->RefreshControllerSelection();
	this->ResetControllerSelectionWidgets();
	ReleaseControllerSceneResources(0);
	m_unk0xe0 = -1;
	g_inputService->m_vtable->poll(g_inputService, NULL, 0);

	LegoU32 controllerInput[2] = {0, 0};
	g_inputControllerManager->GetControllerInputForOwner((LegoU32) this, controllerInput, 0, 1);

	AudioService* audio = GetAudioService(TRUE);
	DecompThiscallVoid(&audio->m_vtable->m_update, audio, 0xffffffff);
	audio = GetAudioService(TRUE);
	DecompThiscallVoid(&audio->m_vtable->m_unk0x50, audio, 0);
}

struct GameControllerSceneChildrenView {
	GameObject* m_children[3];
};

DECOMP_SIZE_ASSERT(GameControllerSceneChildrenView, 0x0c);

// FUNCTION: LEGORACERS2 0x004095b0
void GameController::PrepareControllerSceneChildren()
{
	GameControllerSceneChildrenView* view = (GameControllerSceneChildrenView*) m_cameras;
	for (LegoS32 index = 0; index < 3; ++index) {
		GameObject* child = view->m_children[index];
		if (child != NULL) {
			((GameObjectView*) child)->UpdateGameObjectRenderGeometry();
		}
	}
}

// STUB: LEGORACERS2 0x004095e0
void GameController::PrepareFoyerControllerScene()
{
	ControllerFoyerModeView* foyerManager = (ControllerFoyerModeView*) m_foyerManager;
	const LegoChar* title = (foyerManager->m_isExploreMode != 0) ? "Explore" : "Foyer";
	CharBuffer24 titleBuffer(title);
	DecompThiscallFunctionVoid(&LoadWorldLayer, (LegoWorld*) m_unk0xdc, &titleBuffer, 1);

	ControllerLoadingProgress* selectionProgress = (ControllerLoadingProgress*) g_gameController.m_unk0xd4;
	selectionProgress->SetControllerSelectionProgressValue(0.25f);
	selectionProgress->UpdateControllerSelectionProgress(0);
	((LegoWorld*) m_unk0xdc)->InitializeWorldObjects(0.25f, 0.8f);

	ControllerHudTemplateStorage hudTemplateStorage;
	ControllerHudTemplateView* hudTemplate = InitializeControllerHudTemplate(&hudTemplateStorage, 2);
	void* hudStorage = AllocateHeapMemory(0x3f4);
	GameObject* hudManager = (hudStorage == NULL)
								 ? NULL
								 : (GameObject*) DecompThiscallFunction(&ConstructControllerHudManager, hudStorage, &hudTemplate->m_base);
	m_unk0x88 = hudManager;
	DecompThiscallVoid(&hudManager->m_vtable->m_initialize, hudManager);
	hudManager->m_flags |= 0x400000;

	selectionProgress->SetControllerSelectionProgressValue(0.9f);
	selectionProgress->UpdateControllerSelectionProgress(0);
	GameControllerSession* session = GetGameControllerSession();
	StartupPlayerSettings* playerSettings = (StartupPlayerSettings*) ((LegoU8*) session + 0x4c);
	playerSettings[0].m_unk0x10 = 0;
	session->m_unk0x28[0] = (LegoU32) CreateARacer(0);
	((ControllerManagerSceneStateView*) m_foyerManager)->m_currentOverlay = session->m_unk0x28[0];

	selectionProgress->SetControllerSelectionProgressValue(0.95f);
	selectionProgress->UpdateControllerSelectionProgress(0);
	DecompThiscallFunctionVoid(&SetControllerFaceTexturesLoaded, this, 1);
	selectionProgress->SetControllerSelectionProgressValue(0.97f);
	selectionProgress->UpdateControllerSelectionProgress(0);
	if (foyerManager->m_isExploreMode == 0) {
		DecompThiscallFunctionVoid(&PreloadOtherFoyerSceneResources, (FoyerManager*) m_foyerManager, m_unk0xe0);
	}

	ControllerSceneObjectStateView* sceneObject = (ControllerSceneObjectStateView*) GetControllerSceneObject();
	sceneObject->m_active = 1;
	sceneObject->m_sceneToken = session->m_unk0x28[0];
	selectionProgress->SetControllerSelectionProgressValue(0.99f);
	selectionProgress->UpdateControllerSelectionProgress(0);

	LegoU32 sceneInput = DecompThiscallFunction(&IsControllerBodyInputEnabled, m_unk0x8c);
	void* inputOwner = ((EffectsManager*) m_effectsManager)->m_fireworks;
	DecompThiscallFunctionVoid(&SetControllerBodyInputEnabled, inputOwner, sceneInput);
	selectionProgress->SetControllerSelectionProgressValue(1.0f);
	selectionProgress->UpdateControllerSelectionProgress(0);
	selectionProgress->FinalizeControllerSelectionProgress();

	const RendererMainDispatch* rendererDispatch = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	if (DecompThiscall(&rendererDispatch->m_setDeviceResourceMode, g_displayRenderer, 2) == 0) {
		RequestDeferredWindowDestruction();
	}
	UpdateControllerScene();
	g_gameController.m_unk0x348 = DecompThiscall(&g_displayRenderer->m_vtable->m_textureQuality, g_displayRenderer);

	AudioService* audio = GetAudioService(TRUE);
	DecompThiscallVoid(&audio->m_vtable->m_unk0x38, audio);
	MemoryHeap* heap = GetMemoryHeap();
	heap->WalkAddressRange();
}

// STUB: LEGORACERS2 0x00409950
void GameController::PrepareSelectedGameModeScene()
{
	GameRandomState* randomState = GetGameRandomState();
	randomState->m_checkpoint0 = randomState->m_floatStreams[0].m_frame;
	randomState->m_checkpoint1 = randomState->m_integerStreams[0].m_state;
	randomState->m_unk0x48 = 0;

	GameControllerSession* session = GetGameControllerSession();
	if (m_state == 4) {
		ControllerTemplateStorage raceTemplateStorage;
		GameObjectTemplate* raceTemplate = InitializeControllerTemplate(&raceTemplateStorage, 2, "Race Manager", "");
		void* raceStorage = AllocateHeapMemory(0x7c);
		GameObject* raceManager = (raceStorage == NULL) ? NULL : new (raceStorage) RaceManager(raceTemplate);
		m_raceManager = raceManager;
		raceManager->m_flags |= 0x400000;
		DecompThiscallVoid(&raceManager->m_vtable->m_initialize, raceManager);
	}

	ControllerLoadingProgress* selectionProgress = (ControllerLoadingProgress*) g_gameController.m_unk0xd4;
	selectionProgress->SetControllerSelectionProgressValue(0.23f);
	selectionProgress->UpdateControllerSelectionProgress(0);
	CharBuffer24 staticLabel("Static");
	DecompThiscallFunctionVoid(&LoadWorldLayer, (LegoWorld*) m_unk0xdc, &staticLabel, 1);
	selectionProgress->SetControllerSelectionProgressValue(0.24f);
	selectionProgress->UpdateControllerSelectionProgress(0);

	LegoChar modeText[44];
	if (m_state == 4) {
		sprintf(modeText, "Track %d", session->m_track);
	}
	else if (m_state == 5) {
		sprintf(modeText, "Battle");
	}
	else if (m_state == 6) {
		sprintf(modeText, "Bonus");
	}
	CharBuffer24 modeLabel(modeText);
	DecompThiscallFunctionVoid(&LoadWorldLayer, (LegoWorld*) m_unk0xdc, &modeLabel, 0);
	selectionProgress->SetControllerSelectionProgressValue(0.25f);
	selectionProgress->UpdateControllerSelectionProgress(0);
	((LegoWorld*) m_unk0xdc)->InitializeWorldObjects(0.25f, 0.85f);

	ControllerHudTemplateStorage hudTemplateStorage;
	ControllerHudTemplateView* hudTemplateView =
		InitializeControllerHudTemplate(&hudTemplateStorage, (m_state == 6));
	void* hudStorage = AllocateHeapMemory(0x3f4);
	GameObject* hudManager =
		(hudStorage == NULL) ? NULL
							 : (GameObject*) DecompThiscallFunction(&ConstructControllerHudManager, hudStorage, &hudTemplateView->m_base);
	m_unk0x88 = hudManager;
	DecompThiscallVoid(&hudManager->m_vtable->m_initialize, hudManager);
	hudManager->m_flags |= 0x400000;
	selectionProgress->SetControllerSelectionProgressValue(0.9f);
	selectionProgress->UpdateControllerSelectionProgress(0);

	if (m_state != 5) {
		if (m_state == 4) {
			LegoChar supervisorText[24];
			sprintf(supervisorText, "AI Supervisor Track %d", session->m_track);
			void* supervisor = FindGameObjectByName(supervisorText, 1, 0);
			if (m_raceManager != NULL) {
				((RaceManagerSceneView*) m_raceManager)->m_aiSupervisor = supervisor;
			}
		}
		else {
			CharBuffer24 supervisorText("AI Supervisor Bonus");
			void* supervisor = FindGameObjectByName(supervisorText.m_data, 1, 0);
			if (m_raceManager != NULL) {
				((RaceManagerSceneView*) m_raceManager)->m_aiSupervisor = supervisor;
			}
		}
	}

	if (m_state == 4) {
		CharBuffer24 checkpointText;
		sprintf(checkpointText.m_data, "CP Supervisor Track %d", session->m_track);
		void* checkpointSupervisor = FindGameObjectByName(checkpointText.m_data, 1, 0);
		((RaceManagerSceneView*) m_raceManager)->m_checkpointSupervisor = checkpointSupervisor;
		*(LegoU32*) ((LegoU8*) checkpointSupervisor + 0x60) = session->m_unk0x14;
		*(LegoU32*) ((LegoU8*) checkpointSupervisor + 0x64) = (session->m_mode == 5);
		if (session->m_mode == 6) {
			((StorySession*) m_unk0x8c)->UpdateSessionScale();
		}
		else if (session->m_selectedMode == 0) {
			session->m_unk0x20 = 0.35f;
		}
		else if (session->m_selectedMode == 2) {
			session->m_unk0x20 = 0.5f;
		}
		else {
			session->m_unk0x20 = 0.7f;
		}
	}

	LegoS32 activePlayerIndex = 0;
	StartupPlayerSettings* playerSettings = (StartupPlayerSettings*) ((LegoU8*) session + 0x4c);
	for (LegoS32 player = 0; player < (LegoS32) session->m_unk0x18; ++player) {
		if (session->m_unk0x28[player] == 0) {
			if (playerSettings[player].m_unk0x0c == 1) {
				playerSettings[player].m_unk0x10 = activePlayerIndex++;
			}
			else {
				playerSettings[player].m_unk0x10 = -1;
			}
			session->m_unk0x28[player] = (LegoU32) CreateARacer(player);
		}
	}

	selectionProgress->SetControllerSelectionProgressValue(0.95f);
	selectionProgress->UpdateControllerSelectionProgress(0);
	DecompThiscallFunctionVoid(&SetControllerFaceTexturesLoaded, this, 1);
	selectionProgress->SetControllerSelectionProgressValue(0.98f);
	selectionProgress->UpdateControllerSelectionProgress(0);

	ControllerSceneObjectStateView* sceneObject = (ControllerSceneObjectStateView*) GetControllerSceneObject();
	if (session->m_unk0x04 != 0) {
		sceneObject->m_active = 1;
		sceneObject->m_sceneToken = session->m_unk0x28[0];
	}
	else {
		sceneObject->m_active = 0;
	}
	LegoU32 sceneInput = DecompThiscallFunction(&IsControllerBodyInputEnabled, m_unk0x8c);
	void* inputOwner = ((EffectsManager*) m_effectsManager)->m_fireworks;
	DecompThiscallFunctionVoid(&SetControllerBodyInputEnabled, inputOwner, sceneInput);
	if (((ControllerNetworkStateView*) m_networkApp)->m_state != 3) {
		DecompThiscallFunctionVoid(&CompleteNetworkLoading, (NetworkAppLayer*) m_networkApp);
	}

	selectionProgress->SetControllerSelectionProgressValue(1.0f);
	selectionProgress->UpdateControllerSelectionProgress(0);
	selectionProgress->FinalizeControllerSelectionProgress();
	const RendererMainDispatch* rendererDispatch = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	if (DecompThiscall(&rendererDispatch->m_setDeviceResourceMode, g_displayRenderer, 2) == 0) {
		RequestDeferredWindowDestruction();
	}
	this->UpdateControllerScene();
	g_gameController.m_unk0x348 = DecompThiscall(&g_displayRenderer->m_vtable->m_textureQuality, g_displayRenderer);
	if (m_state == 4) {
		((RaceManager*) m_raceManager)->LoadRaceStartSounds();
	}
	AudioService* audio = GetAudioService(TRUE);
	DecompThiscallVoid(&audio->m_vtable->m_unk0x38, audio);
	MemoryHeap* heap = GetMemoryHeap();
	heap->WalkAddressRange();
}

struct TextBoxManagerResetView {
	undefined m_prefix[0x58];
	GameObject* m_nestedManager;
};

struct NestedTextBoxManagerResetView {
	undefined m_prefix[0x58];
	LegoU32 m_active;
};

// FUNCTION: LEGORACERS2 0x00439030
void __fastcall ResetActiveTextBoxManager(GameObject* p_textBoxManager, void*)
{
	GameObject* nestedManager = ((TextBoxManagerResetView*) p_textBoxManager)->m_nestedManager;
	if (((NestedTextBoxManagerResetView*) nestedManager)->m_active != 0) {
		DecompThiscallFunctionVoid(&ClearTextBoxManagerResources, nestedManager);
	}
}

// STUB: LEGORACERS2 0x00475b80
void __fastcall SetControllerBodyInputEnabled(void* p_group, void*, LegoU32 p_enabled)
{
	LegoU8* group = (LegoU8*) p_group;
	*(LegoU32*) (group + 0x10) = p_enabled;
	LegoU32 active = p_enabled != 0;
	for (LegoU32 i = 0; i < 4; ++i) {
		LegoU8* body = ((LegoU8**) group)[i];
		*(LegoU32*) (body + 0x468) = active;
	}
}
