#include "frontend/input/menuinputbindings.h"
#include "frontend/menu/menumanagerresources.h"
#include "frontend/menu/menunetworkstatus.h"
#include "frontend/preview/menucarpreviewselector.h"
#include "frontend/preview/menucharacterpreviewselector.h"
#include "frontend/widgets/menuintegerselector.h"
#include "frontend/widgets/menulabelselector.h"
#include "frontend/widgets/menurangeslider.h"
#include "frontend/widgets/menutextentry.h"
#include "frontend/widgets/menutoggle.h"
#include "frontend/widgets/menutrackselector.h"
#include "game/controller/gamecontroller.h"
#include "memory/memoryheap.h"
#include "render/fonts/bitmapfontset.h"

#include <new.h>

namespace
{
inline void AssignFrontendWidget(MenuManager* p_manager, LegoS32 p_index, MenuWidgetBase* p_widget, BitmapFont* p_font)
{
	p_manager->m_widgets[p_index] = p_widget;
	DecompThiscallVoid(&p_widget->m_vtable->m_setFont, p_widget, p_font);
}
} // namespace

// STUB: LEGORACERS2 0x0041c890
void MenuManager::CreateFrontendMenuWidgets()
{
	BitmapFont* font = g_gameController.m_fontSet->m_fonts[2];
	void* storage;
	LegoS32 index;
	for (index = 3; index < 7; ++index) {
		storage = AllocateHeapMemory(sizeof(MenuRangeSlider));
		AssignFrontendWidget(this, index, storage == NULL ? NULL : new (storage) MenuRangeSlider, font);
	}
	storage = AllocateHeapMemory(sizeof(MenuToggle));
	AssignFrontendWidget(this, 7, storage == NULL ? NULL : new (storage) MenuToggle, font);
	storage = AllocateHeapMemory(sizeof(MenuIntegerSelector));
	AssignFrontendWidget(this, 8, storage == NULL ? NULL : new (storage) MenuIntegerSelector, font);
	storage = AllocateHeapMemory(sizeof(MenuLabelSelector));
	AssignFrontendWidget(this, 9, storage == NULL ? NULL : new (storage) MenuLabelSelector, font);
	storage = AllocateHeapMemory(sizeof(MenuCharacterPreviewSelector));
	AssignFrontendWidget(this, 10, storage == NULL ? NULL : new (storage) MenuCharacterPreviewSelector, font);
	storage = AllocateHeapMemory(sizeof(MenuCarPreviewSelector));
	AssignFrontendWidget(this, 11, storage == NULL ? NULL : new (storage) MenuCarPreviewSelector, font);
	storage = AllocateHeapMemory(sizeof(MenuTextEntry));
	AssignFrontendWidget(this, 12, storage == NULL ? NULL : new (storage) MenuTextEntry, font);
	storage = AllocateHeapMemory(sizeof(MenuInputBindingWidget));
	AssignFrontendWidget(this, 13, storage == NULL ? NULL : new (storage) MenuInputBindingWidget, font);
	for (index = 14; index < 17; ++index) {
		storage = AllocateHeapMemory(sizeof(MenuNetworkStatusWidget));
		AssignFrontendWidget(this, index, storage == NULL ? NULL : new (storage) MenuNetworkStatusWidget, font);
	}
	storage = AllocateHeapMemory(sizeof(MenuTrackSelector));
	AssignFrontendWidget(this, 17, storage == NULL ? NULL : new (storage) MenuTrackSelector, font);
}

// FUNCTION: LEGORACERS2 0x0041cab0
void MenuManager::DestroyFrontendMenuWidgets()
{
	for (LegoS32 index = 17; index >= 3; --index) {
		MenuWidgetBase* widget = m_widgets[index];
		if (widget != NULL) {
			DecompThiscallVoid(&widget->m_vtable->m_unk0x08, widget);
			widget = m_widgets[index];
			if (widget != NULL) {
				widget->RestoreBaseDispatch();
				FreeHeapMemory(widget);
			}
			m_widgets[index] = NULL;
		}
	}
}
