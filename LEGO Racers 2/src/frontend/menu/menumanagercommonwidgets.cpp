#include "frontend/menu/menumanagerresources.h"
#include "frontend/widgets/menuchoiceselector.h"
#include "frontend/widgets/menutextgroup.h"
#include "frontend/widgets/menuvolumeslider.h"
#include "game/controller/gamecontroller.h"
#include "memory/memoryheap.h"
#include "render/fonts/bitmapfontset.h"

#include <new.h>

// STUB: LEGORACERS2 0x0041c750
void MenuManager::CreateCommonMenuWidgets()
{
	BitmapFont* font = g_gameController.m_fontSet->m_fonts[2];
	void* storage = AllocateHeapMemory(sizeof(MenuVolumeSlider));
	MenuWidgetBase* widget = storage == NULL ? NULL : new (storage) MenuVolumeSlider;
	m_widgets[0] = widget;
	widget->m_vtable->m_setFont(widget, NULL, font);
	storage = AllocateHeapMemory(sizeof(MenuChoiceSelector));
	widget = storage == NULL ? NULL : new (storage) MenuChoiceSelector;
	m_widgets[1] = widget;
	widget->m_vtable->m_setFont(widget, NULL, font);
	storage = AllocateHeapMemory(sizeof(MenuTextGroup));
	widget = storage == NULL ? NULL : new (storage) MenuTextGroup;
	m_widgets[2] = widget;
	widget->m_vtable->m_setFont(widget, NULL, font);
	storage = AllocateHeapMemory(sizeof(MenuChoiceSelector));
	MenuChoiceSelector* extra = storage == NULL ? NULL : new (storage) MenuChoiceSelector;
	m_extraChoiceSelector = extra;
	extra->m_vtable->m_setFont(extra, NULL, font);
}

// STUB: LEGORACERS2 0x0041c810
void MenuManager::DestroyCommonMenuWidgets()
{
	MenuChoiceSelector* extra = m_extraChoiceSelector;
	if (extra != NULL) {
		extra->m_vtable->m_unk0x08(extra, NULL);
		extra = m_extraChoiceSelector;
		if (extra != NULL) {
			// Retail41b0c0 installs the derived table, then calls419730.
			extra->m_vtable = &g_menuChoiceSelectorDispatch;
			extra->RestoreBaseDispatch();
			FreeHeapMemory(extra);
		}
		m_extraChoiceSelector = NULL;
	}
	for (LegoS32 i = 2; i >= 0; --i) {
		MenuWidgetBase* widget = m_widgets[i];
		if (widget != NULL) {
			widget->m_vtable->m_unk0x08(widget, NULL);
			widget = m_widgets[i];
			if (widget != NULL) {
				widget->RestoreBaseDispatch();
				FreeHeapMemory(widget);
			}
			m_widgets[i] = NULL;
		}
	}
}
