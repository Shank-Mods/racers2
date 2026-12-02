#include "audio/service/audioservice.h"
#include "core/application/application.h"
#include "game/controller/gamecontrollerconfig.h"
#include "game/controller/gamecontrollerinitialization.h"
#include "game/state/gamepreferences.h"
#include "platform/timing/systemclock.h"
#include "render/core/renderer.h"
#include "render/core/rendererdispatch.h"

void __fastcall ApplySavedAudioLevels(void*, void*);
void __fastcall ApplySavedAudioQuality(void*, void*);

// GLOBAL: LEGORACERS2 0x0053ee68
const LegoU32 g_controllerDefaultWords[25] = {2, 3, 3, 3, 0, 2, 3, 3, 3, 2, 3, 2, 2,
											  2, 2, 3, 3, 3, 3, 3, 3, 4, 3, 4, 3};

// STUB: LEGORACERS2 0x0040a970
void GameController::InitializeGameControllerDefaults()
{
	GameControllerSettings* settings = (GameControllerSettings*) ((LegoU8*) this + 0x130);
	Application* application = GetApplication();
	settings->m_version = DecompThiscall(&application->m_vtable->m_float0x0c, application);
	m_settingsCookie = 0xf00cf00c;
	GameControllerName name;
	g_gameControllerSettings->SetPlayerName(name.SetNarrowText("1UP"), 0);
	g_gameControllerSettings->SetPlayerName(name.SetNarrowText("2UP"), 1);
	for (LegoS32 i = 0; i < 25; ++i) {
		settings->m_defaultWords[i] = g_controllerDefaultWords[i];
	}
	settings->m_unk0x90 = 1;
	settings->m_unk0x94 = 1;
	settings->m_musicGain = 0.8f;
	settings->m_effectGain = 0.8f;
	settings->m_audioQuality = 1;
	settings->m_unk0xa4 = 1;
	settings->m_unk0xa8 = 0;
	settings->m_unk0xac = 0;
	settings->m_language = 2;
	application = GetApplication();
	if (DecompThiscall(&application->m_vtable->m_value0x7c, application)) {
		settings->m_language = 3;
	}
	settings->m_unk0xa8 = 1;
	settings->m_unk0xac = 1;
	LegoS32 language;
	if (AccessGameLanguagePreference(0, &language)) {
		settings->m_language = language;
	}
	m_unk0x340 = 8;
	m_unk0x344 = 3;
	SystemClock* clock = GetSystemClock();
	LegoS32 calibration = (LegoS32) DecompThiscall(&clock->m_vtable->m_getCalibration, clock);
	DisplayRenderer* renderer = g_displayRenderer;
	if (DecompThiscall(&renderer->m_vtable->m_usesHardwareVertexProcessing, renderer) == 1) {
		calibration += 10;
	}
	if (calibration < 10) {
		calibration = 10;
	}
	else if (calibration > 46) {
		calibration = 46;
	}
	m_unk0x348 = 0;
	m_unk0x34c = 0;
	m_graphicsQuality = (calibration - 10) / 4 + 1;
	for (LegoS32 j = 0; j < 4; ++j) {
		m_unk0x80bc[j] = 0;
	}
	m_unk0x80cc = 0;
	for (LegoS32 k = 0; k < 5; ++k) {
		m_unk0x80d0[k] = 1;
	}
	for (LegoS32 profile = 0; profile < 2; ++profile) {
		InitializeControllerBindingProfile(&m_pairGroups[profile], 1, profile);
	}
	m_selection.UnlockWorld(0);
	m_selection.UnlockDefaults(1, 0);
	for (LegoS32 item = 0; item < 40; ++item) {
		*(LegoU32*) ((LegoU8*) this + 0xa7c + item * 0x2f4) = 0;
	}
	for (LegoS32 block = 0; block < 2; ++block) {
		for (LegoS32 word = 0; word < 4; ++word) {
			m_blockState[block][word] = (LegoU32) -1;
		}
	}
	DecompThiscallFunctionVoid(&StartControllerMusic, this, 0, -1);
	DecompThiscallFunctionVoid(&ApplySavedAudioLevels, this);
	DecompThiscallFunctionVoid(&ApplySavedAudioQuality, this);
	AudioService* audio = GetAudioService(TRUE);
	DecompThiscallVoid(&audio->m_vtable->m_setParameters, audio, 0.0f, 0.0f);
}
