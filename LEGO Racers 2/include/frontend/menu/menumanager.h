#ifndef LR2_MENUMANAGER_H
#define LR2_MENUMANAGER_H

#include "game/objects/gamemanager.h"

#include <stddef.h>

struct MenuWidgetBase;
struct MenuChoiceSelector;
struct GlobalOverlayRecord;
struct GlobalOverlaySprite;

struct MenuManagerDispatchView {
	GameObjectDispatchView m_gameObject;
	LegoU32(__fastcall* m_getAllocationSize)(GameObject*, void*);
};
DECOMP_SIZE_ASSERT(MenuManagerDispatchView, 0x54);
DECOMP_STATIC_ASSERT(offsetof(MenuManagerDispatchView, m_getAllocationSize) == 0x50);

struct MenuCharacterPreviewChoice;
struct SecondaryManagerMediaSlot;
struct SecondaryManagerMediaState;
struct MenuManager : GameObject {
	void BeginTransition(LegoU32 p_pop);
	void UpdateCurrentAction();
	void BeginChoice(
		const LegoFloat* p_position,
		LegoU32 p_selection,
		LegoU32 p_mode,
		LegoU32 p_left,
		LegoU32 p_right,
		LegoU32 p_widget
	);
	void PushActionState(LegoU32 p_action, LegoU32 p_value, LegoU32 p_state);
	LegoFloat MeasureLocalizedTrackLabelWidth(LegoS32 p_mode, GlobalOverlayRecord* p_record);
	LegoBool32 CanCancel();
	LegoU32 UpdateSecondaryMenuManager(
		LegoFloat p_elapsed,
		LegoU32 p_owner,
		LegoU32 p_manualInputAddress,
		SecondaryManagerMediaState* p_mediaInput
	);
	void UpdateMenuInteractionWidgets(const SecondaryManagerMediaSlot* p_input);
	LegoBool32 ProcessMenuWidgetsInput(const SecondaryManagerMediaSlot* p_input, LegoS32* p_changed, LegoS32* p_sound);
	LegoS32 GetSecondaryNestedMenuAction();
	LegoS32 GetMenuManagerCharacterChoice(LegoU32 p_id, MenuCharacterPreviewChoice* p_output);
	void CompleteSecondaryMenuAction(LegoU32 p_success);
	void SetMenuManagerSelectedInput(LegoU32 p_input);
	LegoS32 GetMenuManagerCarChoice(LegoU32 p_id, LegoU32* p_output);
	LegoBool32 GetMenuEnteredName(LegoS32 p_id, LegoU16** p_text);
	LegoBool32 CommitMenuInputBindings(LegoS32 p_id, LegoU32* p_bindings);
	void UpdateMenuActionBounds();
	void CountMenuActionOptions();
	LegoFloat MeasureMenuActionWidth(LegoFloat p_headerScale, LegoFloat p_secondaryScale);
	void BuildMenuManagerAction(LegoU32 p_action, LegoS32 p_selected);
	LegoU32 UpdateMenuTransition(LegoFloat p_elapsed);
	void DestroyFrontendMenuWidgets();
	void CreateFrontendMenuWidgets();
	void DestroyMenuManagerWidgets(LegoU32 p_mode);
	void CreateMenuManagerWidgets(LegoU32 p_mode);
	void RefreshMenuNetworkList();
	void ResetMenuSelectionWidgets(LegoU32 p_measure);
	void ResetSecondaryMenuAction(LegoU32 p_action);
	void PopMenuManagerAction();
	LegoS32 GetSecondaryPendingMenuAction();
	LegoFloat GetMenuManagerFloatOption(LegoU32 p_id);
	LegoU32 GetMenuManagerInitialValue(LegoU32 p_id);
	void RestoreMenuManagerAction(LegoU32 p_unused, LegoS32 p_action);
	void PopSecondaryMenuActions(LegoU32 p_update, LegoS32 p_count);
	void SetMenuManagerWaitForInput(LegoU32);
	void SetMenuActionInputMask(LegoU32);
	void LayoutMenuOptionWidgets(LegoU32, LegoU32, LegoS32, LegoFloat*, LegoFloat*);
	void HighlightMenuOption(LegoS32, LegoU32);
	LegoU32 GetMenuManagerWordAtNine(LegoU32 p_id);
	LegoU32 GetMenuManagerWordAtEight(LegoU32 p_id);
	LegoFloat GetMenuManagerFloatValue(LegoU32 p_id);
	void DestroyCommonMenuWidgets();
	void CreateCommonMenuWidgets();
	void ClearDisplay(LegoU32);
	LegoU32 GetWordOption(LegoU32 p_id);
	void SetInputEnabled(LegoU32);
	MenuWidgetBase* GetInactiveWidget(LegoU32);
	LegoBool32 IsOptionEnabled(LegoS32);
	void ReleaseResources(LegoU32);
	void LoadResources(LegoU32);
	undefined m_unk0x58[0x140];
	LegoU32 m_unk0x198;
	LegoU32 m_unk0x19c;
	LegoU32 m_unk0x1a0;
	LegoU32 m_unk0x1a4;
	LegoU32 m_unk0x1a8;
	undefined m_unk0x1ac[0x1b8 - 0x1ac];
	LegoFloat m_panelTopLeft[2];         // 0x1b8
	LegoFloat m_panelBottomRight[2];     // 0x1c0
	LegoFloat m_secondaryTopLeft[2];     // 0x1c8
	LegoFloat m_secondaryBottomRight[2]; // 0x1d0
	LegoU32 m_unk0x1d8;
	LegoU32 m_unk0x1dc;
	LegoU32 m_unk0x1e0;
	undefined m_unk0x1e4[4];
	LegoU32 m_unk0x1e8;
	LegoU32 m_unk0x1ec;
	undefined m_unk0x1f0[0x14];
	LegoU32 m_unk0x204;
	LegoU32 m_unk0x208;
	MenuChoiceSelector* m_extraChoiceSelector; // 0x20c
	LegoU32 m_unk0x210;
	LegoU32 m_unk0x214;
	LegoU32 m_unk0x218;
	LegoU32 m_unk0x21c;
	LegoU32 m_unk0x220;
	LegoU32 m_unk0x224;
	LegoU32 m_unk0x228;
	LegoU32 m_unk0x22c;
	void* m_overlayRecords[14];
	GlobalOverlaySprite* m_transitionCover; // 0x268
	MenuWidgetBase* m_widgets[18];          // 0x26c

	MenuManager(GameObjectTemplate* p_template);
	~MenuManager();
	void Initialize();
	void Remove();
	void ApplyFonts();
	LegoBool32 GetPanelRectangle(LegoFloat*, LegoFloat*);
	void GetSecondaryPanelRectangle(LegoFloat*, LegoFloat*);
	void SetPanelClipRectangle(const LegoFloat*, const LegoFloat*);
	void SetSecondaryPanelClipRectangle(const LegoFloat*, const LegoFloat*);
};

DECOMP_SIZE_ASSERT(MenuManager, 0x2b4);
DECOMP_STATIC_ASSERT(offsetof(MenuManager, m_unk0x198) == 0x198);
DECOMP_STATIC_ASSERT(offsetof(MenuManager, m_overlayRecords) == 0x230);
DECOMP_STATIC_ASSERT(offsetof(MenuManager, m_transitionCover) == 0x268);
DECOMP_STATIC_ASSERT(offsetof(MenuManager, m_widgets) == 0x26c);

extern const MenuManagerDispatchView g_menuManagerDispatch;

#endif // LR2_MENUMANAGER_H
