#include "frontend/menu/menumanager.h"
#include "frontend/menu/menumanagercurrentaction.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "frontend/widgets/menuwidget.h"
#include "game/pause/globalpause.h"

extern LegoU32 g_menuChoiceColorA;
extern LegoU32 g_menuChoiceColorB;
void __fastcall ApplySavedAudioLevels(void*, void*);
void __fastcall BeginMenuManagerMode(MenuManager*, void*, LegoU32, LegoU32);
static void __fastcall ClearGlobalPauseEnterRequest(GlobalPauseController*, void*);

// STUB: LEGORACERS2 0x0041dcc0
void MenuManager::PopSecondaryMenuActions(LegoU32 p_update, LegoS32 p_count)
{
	LegoS32 depth = m_unk0x198;
	if (depth < (LegoS32) p_count) {
		return;
	}
	if (p_update != 0) {
		DecompThiscallFunctionVoid(&UpdateMenuManagerCurrentAction, this);
	}
	m_unk0x1a8 = 1;
	*(LegoU32*) m_unk0x1ac = 0;
	depth = (LegoS32) m_unk0x198 - p_count;
	m_unk0x198 = depth;
	LegoU8* frame = (LegoU8*) this + depth * 0x14;
	if (depth > 0 && *(LegoU32*) (frame + 0x60) == 0) {
		m_unk0x1a0 = *(LegoU32*) (frame + 0x44);
	}
	else {
		m_unk0x1a0 = -1;
	}
}

// STUB: LEGORACERS2 0x0041dd30
void MenuManager::PopMenuManagerAction()
{
	LegoU8* menu = (LegoU8*) this;
	LegoS32* depth = (LegoS32*) (menu + 0x198);
	do {
		if (*depth < 1) {
			return;
		}
		--*depth;
	} while (*(LegoU32*) (menu + 0x60 + *depth * 0x14) == 0);
}

// FUNCTION: LEGORACERS2 0x0041dd80
void MenuManager::ResetSecondaryMenuAction(LegoU32 p_action)
{
	ClearDisplay(1);
	PopMenuManagerAction();
	DecompThiscallFunctionVoid(&BeginMenuManagerMode, this, p_action, 0);
}

// STUB: LEGORACERS2 0x0041de70
void __fastcall BeginMenuTransition(GameObject* p_object, void*, LegoU32 p_pop)
{
	MenuManager* menu = (MenuManager*) p_object;
	menu->ClearDisplay(1);
	if (p_pop != 0) {
		menu->PopMenuManagerAction();
	}
	menu->m_unk0x1a8 = 1;
	*(LegoU32*) menu->m_unk0x1ac = 0;
	menu->m_unk0x1a0 = -1;
	DecompThiscallFunctionVoid(&ClearGlobalPauseEnterRequest, &g_globalPauseController);
}

// STUB: LEGORACERS2 0x00420be0
void MenuManager::ClearDisplay(LegoU32 p_update)
{
	if (p_update != 0) {
		DecompThiscallFunctionVoid(&UpdateMenuManagerCurrentAction, this);
	}
	else if (
		m_unk0x19c == 13 || m_unk0x19c == 14 || m_unk0x19c == 39 || m_unk0x19c == 38
	) {
		ApplySavedAudioLevels(NULL, NULL);
	}
	for (LegoU32 i = 0; i < 14; ++i) {
		GlobalOverlayRecord* record = (GlobalOverlayRecord*) m_overlayRecords[i];
		LegoU32 white = -1;
		record->SetColor(&white);
		record->m_animationFlags &= ~0x40u;
	}
	for (LegoU32 j = 0; j < 14; ++j) {
		((GlobalOverlayRecord*) m_overlayRecords[j])->InitializeTextByIndex(-1, 0, 0.0f);
	}
	if (m_transitionCover != NULL) {
		m_transitionCover->SetVisible(0);
	}
	for (LegoU32 k = 0; k < 18; ++k) {
		MenuWidgetBase* widget = m_widgets[k];
		if (widget != NULL) {
			DecompThiscallVoid(&widget->m_vtable->m_reset, widget);
		}
	}
}

// FUNCTION: LEGORACERS2 0x004bb970
static void __fastcall ClearGlobalPauseEnterRequest(GlobalPauseController* p_pause, void*)
{
	p_pause->m_enterRequested = 0;
}
