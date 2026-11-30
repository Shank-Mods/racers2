// The builders' scrolling picker (PS2 cScrollingMenu): showing it, moving
// between entries and categories, the scroll animations and drawing a row.
// Drafted from the retail disassembly; nothing here has been run yet.

#include "frontend/preview/selectiongrid.h"

#include "frontend/overlay/globaloverlaymanager.h"
#include "frontend/preview/cardisplay.h"
#include "frontend/preview/secondaryselectionlabel.h"
#include "frontend/preview/secondaryselectionwidgets.h"
#include "frontend/secondary/secondarymanager.h"
#include "frontend/secondary/secondarymanagerleases.h"
#include "frontend/widgets/menuwidget.h"
#include "game/character/characterpartpreset.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/objects/gameobjectrenderprep.h"
#include "math/matrix3.h"
#include "math/quaternion.h"
#include "physics/dynamics/physicallifecycle.h"
#include "render/device/displayconfig.h"
#include "render/fonts/bitmapfontset.h"

#include <math.h>
#include <stdio.h>

void __fastcall SetSelectionGridTextVisible(GlobalOverlayRecord*, void*, LegoU32);
LegoU32 __fastcall FUN_00467ea0(void* p_this, void*, LegoS32 p_index);

// Layout of a row, in screen fractions (retail .rdata 0x5326a4-0x5326bc).
static const LegoFloat g_gridIconSize = 0.08f;
static const LegoFloat g_gridSelectedIconSize = 0.115f;
static const LegoFloat g_gridIconGap = 0.07f;
static const LegoFloat g_gridCentreZone = 0.03f;
static const LegoFloat g_gridRowY = 0.19f;
static const LegoFloat g_gridAspect = 4.0f / 3.0f;
static const LegoFloat g_gridModelSpacing = 13.5f; // world units per screen width

// The 3D entries are placed around a point far from the menu scene and seen
// by the grid's own camera. Retail sets these from start-up initializers
// (0x00460570, 0x004605a0, 0x00460600, 0x00460630, 0x00460660).
static const Vector3 g_gridSceneCentre = {100.0f, -100.0f, 0.0f};  // 0x570cc8
static const Vector3 g_gridCameraOffset = {-6.25f, 5.0f, 0.0f};    // 0x570cd8
static const Vector3 g_gridCameraUp = {0.0f, 1.0f, 0.0f};          // 0x570c70
static const LegoFloat g_gridViewport[4] = {0.0f, 0.13f, 1.0f, 0.12f}; // 0x570c88, 0x570c58

struct SelectionGridCameraView {
	undefined m_prefix[0x1a4];
	LegoFloat m_fieldOfView;
};

// fistp in the default round-to-nearest mode; only exact halves can differ.
static LegoS32 RoundGridPixel(LegoFloat p_value)
{
	return (LegoS32) (p_value < 0.0f ? p_value - 0.5f : p_value + 0.5f);
}

static PhysicalLifecycleState* GetGridObjectState(GameObject* p_object)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58);
}

static const Vector3* GetGridObjectPosition(GameObject* p_object)
{
	PhysicalLifecycleState* state = GetGridObjectState(p_object);
	return DecompThiscall(&state->GetTransformDispatch()->m_position, state);
}

static void SetGridObjectPosition(GameObject* p_object, const Vector3* p_position)
{
	PhysicalLifecycleState* state = GetGridObjectState(p_object);
	DecompThiscallVoid(&state->GetTransformDispatch()->m_setPosition, state, p_position);
}

static void SetGridObjectOrientation(GameObject* p_object, const Quaternion* p_orientation)
{
	typedef void(__fastcall * SetOrientation)(PhysicalLifecycleState*, void*, const Quaternion*);
	PhysicalLifecycleState* state = GetGridObjectState(p_object);
	const SetOrientation* slot = (const SetOrientation*) ((const LegoU8*) state->m_base.m_vtable + 0x24);
	DecompThiscallVoid(slot, state, p_orientation);
}

// Flag 8 hides a game object; 0x2000000 marks it as just shown.
static void ShowGridObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 0) {
		p_object->m_flags &= ~8;
		p_object->m_flags |= 0x2000000;
	}
}

static void HideGridObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 8) {
		p_object->m_flags |= 8;
	}
}

static void __fastcall SetUpSelectionGridCamera(SelectionGrid*, void*);
static void __fastcall EnsureSelectionGridEntryEnabled(SelectionGrid*, void*);
static SelectionGridEntry* __fastcall FindSelectionGridEntry(SelectionGrid*, void*, LegoS32, LegoU32, LegoU32);
static void __fastcall DrawSelectionGridRow(SelectionGrid*, void*, LegoS32, SelectionGridEntry*, LegoFloat, LegoFloat);
static void __fastcall AnimateSelectionGridPrevious(SelectionGrid*, void*);
static void __fastcall AnimateSelectionGridNext(SelectionGrid*, void*);
static void __fastcall AnimateSelectionGridParent(SelectionGrid*, void*);
static void __fastcall AnimateSelectionGridChild(SelectionGrid*, void*);
static void __fastcall AnimateSelectionGridLabelFade(SelectionGrid*, void*);
static void __fastcall FadeSelectionGridLabels(SelectionGrid*, void*, LegoFloat);
static void __fastcall GetSelectionGridCarCentre(SelectionGrid*, void*, const void*, Vector3*);
static void __fastcall MakeSelectionGridYaw(SelectionGrid*, void*, Quaternion*, LegoS32);

// Shows the label of the selected entry, or the category title when the entry
// has none, on the label that is not currently showing.
static void ShowSelectionGridEntryLabel(SelectionGrid* p_grid)
{
	p_grid->m_activeLabel = p_grid->m_activeLabel == 0;
	LegoS32 text = p_grid->m_currentEntry->m_labelString;
	if (text == -1) {
		text = p_grid->m_categories[p_grid->m_currentCategory].m_titleString;
	}
	SecondarySelectionLabel* label = p_grid->m_labels[p_grid->m_activeLabel];
	SetSecondarySelectionLabelText(label, NULL, text, 0, 0.0f);
	SetSelectionGridTextVisible(label->m_record, NULL, 1);
}

static void StartSelectionGridScroll(SelectionGrid* p_grid, LegoU32 p_state, LegoFloat p_duration)
{
	p_grid->m_scrollState = p_state;
	p_grid->m_scrollTime = p_duration;
	p_grid->m_scrollRate = 1.0f / p_duration;
}

// p_backgroundOnly shows just the background sprites (the car builder's
// garage screens); otherwise the row, labels and arrows start on category 0.
// STUB: LEGORACERS2 0x00460e20
void __fastcall ShowSelectionGrid(SelectionGrid* p_grid, void*, LegoS32 p_backgroundTexture, LegoU32 p_backgroundOnly)
{
	FindSecondarySprite(&p_grid->m_spriteSet, NULL, "icon_background")->SetTexture(p_backgroundTexture);
	ShowSecondarySpriteSet(&p_grid->m_spriteSet, NULL);
	p_grid->m_rowHidden = 1;
	if (p_backgroundOnly != 0) {
		return;
	}
	SetSelectionGridTextVisible(p_grid->m_labels[0]->m_record, NULL, 1);
	SetSelectionGridTextVisible(p_grid->m_labels[1]->m_record, NULL, 1);
	for (LegoS32 arrow = 0; arrow < 2; ++arrow) {
		p_grid->m_arrows[arrow]->SetVisible(1);
	}
	p_grid->m_rowHidden = 0;
	p_grid->m_currentCategory = 0;
	p_grid->m_previousCategory = -1;
	SelectionGridCategory& category = p_grid->m_categories[0];
	p_grid->m_currentEntry = category.m_selected[category.m_currentList];
	LegoS32 text = p_grid->m_currentEntry->m_labelString;
	if (text == -1) {
		text = category.m_titleString;
	}
	SetSecondarySelectionLabelText(p_grid->m_labels[0], NULL, text, 0, 0.0f);
	p_grid->m_activeLabel = 0;
	p_grid->m_scrollTime = 0.0f;
	p_grid->m_scrollDistance = 1.0f;
	p_grid->m_scrollState = e_selectionGridIdle;
	p_grid->m_queuedMove = e_selectionGridIdle;
	SetUpSelectionGridCamera(p_grid, NULL);
}

// The grid's camera renders the 3D entries into a strip across the row.
// STUB: LEGORACERS2 0x00460fd0
static void __fastcall SetUpSelectionGridCamera(SelectionGrid* p_grid, void*)
{
	if (p_grid->m_cameraLease == -1) {
		p_grid->m_cameraLease = AcquireMenuPreviewCamera(
			(SecondaryManager*) g_gameController.m_secondaryManager,
			NULL,
			(void**) &p_grid->m_camera
		);
	}
	LegoFloat width = (LegoFloat) (LegoS32) g_displayConfiguration->m_width;
	LegoFloat height = (LegoFloat) (LegoS32) g_displayConfiguration->m_height;
	LegoS32 viewportHeight = RoundGridPixel(g_gridViewport[3] * height);
	LegoS32 viewportWidth = RoundGridPixel(g_gridViewport[2] * width);
	LegoS32 viewportTop = RoundGridPixel(g_gridViewport[1] * height);
	LegoS32 viewportLeft = RoundGridPixel(g_gridViewport[0] * width);
	SetGameObjectViewport(p_grid->m_camera, NULL, viewportLeft, viewportTop, viewportWidth, viewportHeight);
	((SelectionGridCameraView*) p_grid->m_camera)->m_fieldOfView = 80.0f;
	UpdateGameObjectRenderGeometry(p_grid->m_camera, NULL);
	Vector3 eye = g_gridSceneCentre;
	eye.m_x += g_gridCameraOffset.m_x;
	eye.m_y += g_gridCameraOffset.m_y;
	eye.m_z += g_gridCameraOffset.m_z;
	Vector3 target = g_gridSceneCentre;
	SetGameObjectLookAt(p_grid->m_camera, NULL, &eye, &target, &g_gridCameraUp);
}

// Cross-fades to the other label over 0.2 s (the label text is unchanged).
// STUB: LEGORACERS2 0x00461150
void __fastcall StartSelectionGridLabelFade(SelectionGrid* p_grid, void*)
{
	if (p_grid->m_scrollState != e_selectionGridIdle) {
		return;
	}
	p_grid->m_activeLabel = p_grid->m_activeLabel == 0;
	StartSelectionGridScroll(p_grid, e_selectionGridLabelFade, 0.2f);
	SetSelectionGridTextVisible(p_grid->m_labels[0]->m_record, NULL, 1);
	SetSelectionGridTextVisible(p_grid->m_labels[1]->m_record, NULL, 1);
}

// Fades the label out to an empty one over 0.2 s.
// STUB: LEGORACERS2 0x004611c0
void __fastcall ClearSelectionGridLabel(SelectionGrid* p_grid, void*)
{
	p_grid->m_activeLabel = p_grid->m_activeLabel == 0;
	SecondarySelectionLabel* label = p_grid->m_labels[p_grid->m_activeLabel];
	SetSecondarySelectionLabelText(label, NULL, -1, 0, 0.0f);
	SetSelectionGridTextVisible(label->m_record, NULL, 1);
	StartSelectionGridScroll(p_grid, e_selectionGridLabelFade, 0.2f);
}

// STUB: LEGORACERS2 0x00461230
void __fastcall HideSelectionGridArrows(SelectionGrid* p_grid, void*)
{
	for (LegoS32 arrow = 0; arrow < 2; ++arrow) {
		p_grid->m_arrows[arrow]->SetVisible(0);
	}
	p_grid->m_rowHidden = 1;
}

// Moves to the previous selectable entry of the row, skipping locked ones
// (the scroll then covers twice the distance). Returns FALSE when there is
// none, or when a scroll is running (the move is then queued).
static LegoBool32 SelectNeighbourGridEntry(SelectionGrid* p_grid, LegoBool32 p_next)
{
	if (p_grid->m_scrollState != e_selectionGridIdle) {
		if (p_grid->m_queuedMove == e_selectionGridIdle) {
			p_grid->m_queuedMove = p_next ? e_selectionGridNext : e_selectionGridPrevious;
		}
		return FALSE;
	}
	SelectionGridCategory& category = p_grid->m_categories[p_grid->m_currentCategory];
	SelectionGridEntry* old = p_grid->m_currentEntry;
	LegoU32 list = category.m_currentList;
	LegoU32 bit = 1 << list;
	LegoBool32 skipped = FALSE;
	SelectionGridEntry* entry = p_next ? old->m_next[list] : old->m_previous[list];
	for (;;) {
		if (entry == NULL) {
			return FALSE;
		}
		LegoS32 lock = entry->m_lockValues[list];
		if (lock >= 0) {
			skipped = TRUE;
		}
		if ((entry->m_worldMask & bit) != 0 && lock < 0) {
			break;
		}
		entry = p_next ? entry->m_next[list] : entry->m_previous[list];
	}
	p_grid->m_currentEntry = entry;
	if (entry->m_labelString != -1 || old->m_labelString != -1) {
		ShowSelectionGridEntryLabel(p_grid);
	}
	p_grid->m_arrows[p_next ? 1 : 0]->SetTexture(p_grid->m_arrowTextures[1]);
	StartSelectionGridScroll(p_grid, p_next ? e_selectionGridNext : e_selectionGridPrevious, 0.3f);
	p_grid->m_scrollDistance = skipped ? 2.0f : 1.0f;
	return TRUE;
}

// STUB: LEGORACERS2 0x00461410
LegoBool32 __fastcall SelectPreviousGridEntry(SelectionGrid* p_grid, void*)
{
	return SelectNeighbourGridEntry(p_grid, FALSE);
}

// STUB: LEGORACERS2 0x004615a0
LegoBool32 __fastcall SelectNextGridEntry(SelectionGrid* p_grid, void*)
{
	return SelectNeighbourGridEntry(p_grid, TRUE);
}

// Back to the parent row, passing over rows with at most one entry.
// STUB: LEGORACERS2 0x00461740
void __fastcall SelectParentGridCategory(SelectionGrid* p_grid, void*)
{
	if (p_grid->m_scrollState != e_selectionGridIdle) {
		if (p_grid->m_queuedMove == e_selectionGridIdle) {
			p_grid->m_queuedMove = e_selectionGridParent;
		}
		return;
	}
	SelectionGridCategory& category = p_grid->m_categories[p_grid->m_currentCategory];
	if (category.m_parentCategory == -1) {
		return;
	}
	p_grid->m_previousCategory = p_grid->m_currentCategory;
	p_grid->m_previousEntry = p_grid->m_currentEntry;
	category.m_selected[category.m_currentList] = p_grid->m_currentEntry;
	do {
		LegoS32 parent = p_grid->m_categories[p_grid->m_currentCategory].m_parentCategory;
		if (parent == -1) {
			break;
		}
		p_grid->m_currentCategory = parent;
	} while (p_grid->m_categories[p_grid->m_currentCategory]
				 .m_totalCounts[p_grid->m_categories[p_grid->m_currentCategory].m_currentList] <= 1);
	SelectionGridCategory& current = p_grid->m_categories[p_grid->m_currentCategory];
	p_grid->m_currentEntry = current.m_selected[current.m_currentList];
	EnsureSelectionGridEntryEnabled(p_grid, NULL);
	ShowSelectionGridEntryLabel(p_grid);
	StartSelectionGridScroll(p_grid, e_selectionGridParent, 0.4f);
	p_grid->m_scrollDistance = 1.0f;
}

// Into p_category, or with -1 into the row the selected entry leads to,
// passing over rows with at most one entry. Outside the character builder
// (secondary manager state 6) the entered row remembers where it came from.
// STUB: LEGORACERS2 0x004618d0
void __fastcall SelectChildGridCategory(SelectionGrid* p_grid, void*, LegoS32 p_category)
{
	if (p_grid->m_scrollState != e_selectionGridIdle) {
		if (p_grid->m_queuedMove == e_selectionGridIdle) {
			p_grid->m_queuedMove = e_selectionGridChild;
		}
		return;
	}
	if (p_category == -1) {
		SelectionGridEntry* entry = p_grid->m_currentEntry;
		LegoU32 list = p_grid->m_categories[p_grid->m_currentCategory].m_currentList;
		if ((entry->m_worldMask & (1 << list)) == 0 || entry->m_nextCategory == -1) {
			return;
		}
	}
	p_grid->m_previousCategory = p_grid->m_currentCategory;
	p_grid->m_previousEntry = p_grid->m_currentEntry;
	SelectionGridCategory& category = p_grid->m_categories[p_grid->m_currentCategory];
	category.m_selected[category.m_currentList] = p_grid->m_currentEntry;
	// Retail repeats an explicit p_category until it reaches a row with more
	// than one entry, so an explicit row with one entry would never finish.
	for (;;) {
		LegoS32 next = p_category != -1 ? p_category : p_grid->m_currentEntry->m_nextCategory;
		if (next == -1) {
			break;
		}
		if (((SecondaryManager*) g_gameController.m_secondaryManager)->m_state != 6 && p_category == -1) {
			p_grid->m_categories[next].m_parentCategory = p_grid->m_currentCategory;
		}
		p_grid->m_currentCategory = next;
		SelectionGridCategory& current = p_grid->m_categories[next];
		p_grid->m_currentEntry = current.m_selected[current.m_currentList];
		if (current.m_totalCounts[current.m_currentList] > 1) {
			break;
		}
	}
	EnsureSelectionGridEntryEnabled(p_grid, NULL);
	ShowSelectionGridEntryLabel(p_grid);
	StartSelectionGridScroll(p_grid, e_selectionGridChild, 0.4f);
	p_grid->m_scrollDistance = 1.0f;
}

// If the selected entry is locked or not in the current list, takes the
// next usable one after it, else the nearest one before it.
// STUB: LEGORACERS2 0x00461aa0
static void __fastcall EnsureSelectionGridEntryEnabled(SelectionGrid* p_grid, void*)
{
	LegoU32 list = p_grid->m_categories[p_grid->m_currentCategory].m_currentList;
	LegoU32 bit = 1 << list;
	SelectionGridEntry* entry;
	for (entry = p_grid->m_currentEntry; entry != NULL; entry = entry->m_next[list]) {
		if ((entry->m_worldMask & bit) != 0 && entry->m_lockValues[list] < 0) {
			p_grid->m_currentEntry = entry;
			return;
		}
	}
	for (entry = p_grid->m_currentEntry; entry != NULL; entry = entry->m_previous[list]) {
		if ((entry->m_worldMask & bit) != 0 && entry->m_lockValues[list] < 0) {
			p_grid->m_currentEntry = entry;
			return;
		}
	}
}

// Selects the entry of type p_type (-1: the one after the current selection)
// in a row's list, and makes it current when that row is showing.
// STUB: LEGORACERS2 0x00461b80
void __fastcall SetSelectionGridDefault(SelectionGrid* p_grid, void*, LegoS32 p_category, LegoS32 p_type, LegoU32 p_list)
{
	SelectionGridCategory& category = p_grid->m_categories[p_category];
	if (category.m_counts[p_list] == 0) {
		return;
	}
	SelectionGridEntry* entry;
	if (p_type == -1) {
		entry = category.m_selected[p_list]->m_next[p_list];
	}
	else {
		entry = FindSelectionGridEntry(p_grid, NULL, p_category, p_type, p_list);
	}
	category.m_selected[p_list] = entry;
	if (p_grid->m_currentCategory == p_category) {
		p_grid->m_currentEntry = entry;
	}
}

// STUB: LEGORACERS2 0x00461be0
void __fastcall SetSelectionGridList(SelectionGrid* p_grid, void*, LegoS32 p_category, LegoU32 p_list)
{
	SelectionGridCategory& category = p_grid->m_categories[p_category];
	if (category.m_counts[p_list] != 0) {
		category.m_currentList = p_list;
	}
}

// Adds or removes every entry of type p_type in a row's list, keeping the
// enabled count in step.
// STUB: LEGORACERS2 0x00461c20
void __fastcall SetSelectionGridItemEnabled(
	SelectionGrid* p_grid,
	void*,
	LegoS32 p_category,
	LegoU32 p_type,
	LegoU32 p_enabled,
	LegoU32 p_list
)
{
	SelectionGridCategory& category = p_grid->m_categories[p_category];
	LegoS32 step = p_enabled != 0 ? 1 : -1;
	SelectionGridEntry* entry = category.m_first[p_list];
	for (LegoS32 index = 0; index < category.m_counts[p_list]; ++index) {
		if (entry->m_type == p_type) {
			LegoU32 bit = 1 << p_list;
			LegoU32 enabled = (entry->m_worldMask & bit) != 0;
			if (p_enabled != enabled) {
				category.m_totalCounts[p_list] += step;
			}
			if (p_enabled != 0) {
				entry->m_worldMask |= bit;
			}
			else {
				entry->m_worldMask &= ~bit;
			}
		}
		entry = entry->m_next[p_list];
	}
}

// Mouse input: 1 or 2 for a click on the left or right arrow, 3 for a click
// on the centre icon, else 0. Hovering highlights the pointer.
// STUB: LEGORACERS2 0x00461cc0
LegoU32 __fastcall CheckSelectionGridPointer(SelectionGrid* p_grid, void*, MenuNavigationState* p_navigation)
{
	if (p_navigation == NULL || p_navigation->m_active == 0) {
		return 0;
	}
	p_navigation->ReadDirectionInput(0);
	LegoU32 clicked = p_navigation->m_verticalFlags & 1;
	LegoU32 result = 0;
	for (LegoS32 arrow = 0; arrow < 2; ++arrow) {
		if (p_navigation->IsSpriteUnderPointer(p_grid->m_arrows[arrow])) {
			p_navigation->ReadDirectionInput(1);
			if (clicked != 0) {
				result = (arrow != 0) + 1;
			}
		}
	}
	LegoFloat half = g_gridSelectedIconSize * 0.5f;
	LegoFloat left = 0.5f - half;
	LegoFloat right = g_gridSelectedIconSize + left;
	LegoFloat top = g_gridRowY - half;
	LegoFloat bottom = g_gridSelectedIconSize + top;
	LegoFloat pointer[2];
	p_navigation->GetPointerPosition(pointer);
	if (pointer[0] >= left && pointer[0] <= right && pointer[1] >= top && pointer[1] <= bottom) {
		p_navigation->ReadDirectionInput(1);
		if (clicked != 0) {
			return 3;
		}
	}
	return result;
}

// Hides the sprites, models, car displays and count labels this frame's
// drawing did not use.
static void HideUnusedSelectionGridParts(SelectionGrid* p_grid)
{
	LegoS32 index;
	for (index = p_grid->m_spritesUsed; index < 32; ++index) {
		p_grid->m_sprites[index]->SetVisible(0);
	}
	for (index = p_grid->m_modelsUsed; index < 50; ++index) {
		if (p_grid->m_models[index] != NULL) {
			HideGridObject(p_grid->m_models[index]);
		}
	}
	for (index = p_grid->m_displaysUsed; index < 8; ++index) {
		if (p_grid->m_displays[index] != NULL) {
			ResetCarDisplay((CarDisplay*) p_grid->m_displays[index]);
		}
	}
	for (index = p_grid->m_countRecordsUsed; index < 8; ++index) {
		if (p_grid->m_countRecords[index] != NULL) {
			p_grid->m_countRecords[index]->Release();
			p_grid->m_countRecords[index] = NULL;
		}
	}
}

// Runs the scroll animation; once it has finished, draws the row at rest and
// starts a queued move. Returns TRUE when the grid is at rest (ready for input).
// STUB: LEGORACERS2 0x00461de0
LegoBool32 __fastcall UpdateSelectionGrid(SelectionGrid* p_grid, void*, LegoFloat p_elapsed)
{
	for (LegoS32 label = 0; label < 2; ++label) {
		UpdateSecondarySelectionLabel(p_grid->m_labels[label], NULL, p_elapsed);
	}
	p_grid->m_spritesUsed = 0;
	p_grid->m_modelsUsed = 0;
	p_grid->m_displaysUsed = 0;
	p_grid->m_countRecordsUsed = 0;
	if (p_grid->m_scrollTime > p_elapsed) {
		p_grid->m_scrollTime -= p_elapsed;
		switch (p_grid->m_scrollState) {
		case e_selectionGridPrevious:
			AnimateSelectionGridPrevious(p_grid, NULL);
			break;
		case e_selectionGridNext:
			AnimateSelectionGridNext(p_grid, NULL);
			break;
		case e_selectionGridParent:
			AnimateSelectionGridParent(p_grid, NULL);
			break;
		case e_selectionGridChild:
			AnimateSelectionGridChild(p_grid, NULL);
			break;
		case e_selectionGridLabelFade:
			AnimateSelectionGridLabelFade(p_grid, NULL);
			break;
		}
		// A label fade leaves the row as it was drawn last.
		if (p_grid->m_scrollState != e_selectionGridLabelFade) {
			HideUnusedSelectionGridParts(p_grid);
		}
		return FALSE;
	}
	if (p_grid->m_rowHidden == 0) {
		DrawSelectionGridRow(p_grid, NULL, p_grid->m_currentCategory, p_grid->m_currentEntry, 0.0f, 0.0f);
	}
	HideUnusedSelectionGridParts(p_grid);
	SetSelectionGridTextVisible(p_grid->m_labels[p_grid->m_activeLabel == 0]->m_record, NULL, 0);
	p_grid->m_scrollState = e_selectionGridIdle;
	for (LegoS32 arrow = 0; arrow < 2; ++arrow) {
		p_grid->m_arrows[arrow]->SetTexture(p_grid->m_arrowTextures[0]);
	}
	switch (p_grid->m_queuedMove) {
	case e_selectionGridPrevious:
		SelectPreviousGridEntry(p_grid, NULL);
		break;
	case e_selectionGridNext:
		SelectNextGridEntry(p_grid, NULL);
		break;
	case e_selectionGridParent:
		SelectParentGridCategory(p_grid, NULL);
		break;
	case e_selectionGridChild:
		SelectChildGridCategory(p_grid, NULL, -1);
		break;
	}
	p_grid->m_queuedMove = e_selectionGridIdle;
	return TRUE;
}

// STUB: LEGORACERS2 0x00462310
static SelectionGridEntry* __fastcall FindSelectionGridEntry(
	SelectionGrid* p_grid,
	void*,
	LegoS32 p_category,
	LegoU32 p_type,
	LegoU32 p_list
)
{
	SelectionGridCategory& category = p_grid->m_categories[p_category];
	SelectionGridEntry* entry = category.m_first[p_list];
	for (LegoS32 index = 0; index < category.m_counts[p_list]; ++index) {
		if (entry->m_type == p_type) {
			return entry;
		}
		entry = entry->m_next[p_list];
	}
	return NULL;
}

// Where a 3D entry drawn at screen x sits in the grid scene, pulled toward or
// pushed from the camera so that it appears p_zoom times its size.
static void GetSelectionGridScenePosition(
	SelectionGrid* p_grid,
	LegoFloat p_x,
	LegoFloat p_yOffset,
	LegoFloat p_zoom,
	Vector3* p_position
)
{
	*p_position = g_gridSceneCentre;
	p_position->m_z = g_gridSceneCentre.m_z - (p_x - 0.5f) * g_gridModelSpacing;
	p_position->m_y = g_gridSceneCentre.m_y - g_gridModelSpacing * p_yOffset;
	const Vector3* camera = GetGridObjectPosition(p_grid->m_camera);
	Vector3 away;
	away.m_x = (p_position->m_x - camera->m_x) * p_zoom;
	away.m_y = (p_position->m_y - camera->m_y) * p_zoom;
	away.m_z = (p_position->m_z - camera->m_z) * p_zoom;
	p_position->m_x += away.m_x;
	p_position->m_y += away.m_y;
	p_position->m_z += away.m_z;
}

// The four wheels of a chassis entry, placed from its part preset.
static void DrawSelectionGridWheels(
	SelectionGrid* p_grid,
	const SelectionGridEntry* p_entry,
	const Vector3* p_position,
	const Quaternion* p_orientation
)
{
	const CharacterPartPreset& preset = g_characterPartPresets[p_entry->m_wheelPreset];
	void* wheel = (void*) FUN_00467ea0(
		((SecondaryManager*) g_gameController.m_secondaryManager)->m_carSelection,
		NULL,
		preset.m_kind
	);
	if (wheel == NULL) {
		return;
	}
	Quaternion turned = {0.0f, 1.0f, 0.0f, 0.0f}; // half a turn about y
	turned.MultiplyRight(p_orientation);
	for (LegoS32 index = 0; index < 4; ++index) {
		GameObject* part = p_grid->m_models[p_grid->m_modelsUsed++];
		((GameObjectModelBinding*) part->m_unk0x48)->m_model = wheel;
		// Corners, as (x, z) signs of the half extent: kinds 2-8 take
		// (+,+) (-,+) (+,-) (-,-), the other kinds (-,+) (+,+) (-,-) (+,-).
		LegoBool32 positiveX;
		LegoBool32 positiveZ;
		if ((LegoS32) preset.m_kind >= 2 && (LegoS32) preset.m_kind <= 8) {
			positiveX = index == 0 || index == 2;
			positiveZ = index < 2;
		}
		else {
			positiveX = index == 1 || index == 3;
			positiveZ = index < 2;
		}
		Vector3 offset;
		offset.m_x = positiveX ? preset.m_second.m_x + preset.m_first.m_x : preset.m_first.m_x - preset.m_second.m_x;
		offset.m_y = preset.m_first.m_y;
		offset.m_z = positiveZ ? preset.m_second.m_z + preset.m_first.m_z : preset.m_first.m_z - preset.m_second.m_z;
		Matrix3 rotation;
		rotation.FUN_004a4d30(&p_orientation->m_x);
		offset.FUN_004a4e00(&rotation);
		offset.m_x += p_position->m_x;
		offset.m_y += p_position->m_y;
		offset.m_z += p_position->m_z;
		SetGridObjectPosition(part, &offset);
		SetGridObjectOrientation(part, (index & 1) != 0 ? p_orientation : &turned);
		if ((LegoS32) preset.m_kind <= 8) {
			ShowGridObject(part);
		}
		else {
			HideGridObject(part);
		}
	}
}

static void DrawSelectionGridCount(SelectionGrid* p_grid, LegoS32 p_count, LegoFloat p_x, LegoFloat p_rowY)
{
	GlobalOverlayRecord*& slot = p_grid->m_countRecords[p_grid->m_countRecordsUsed];
	if (slot == NULL) {
		LegoU32 parameters[13];
		parameters[0] = (LegoU32) g_gameController.m_fontSet->m_fonts[1];
		parameters[1] = 0xffffffff;
		parameters[2] = 0; // left uninitialised by retail; the position is set below
		parameters[3] = 0;
		parameters[4] = 0;
		parameters[5] = 0;
		parameters[6] = 0x3f800000;
		parameters[7] = 0x3f800000;
		parameters[8] = 0;
		parameters[9] = 3;
		parameters[10] = 0x3f800000;
		parameters[11] = 0;
		parameters[12] = 0;
		slot = g_globalOverlayManager.AllocateRecord(parameters, -1);
	}
	GlobalOverlayRecord* record = p_grid->m_countRecords[p_grid->m_countRecordsUsed++];
	LegoChar text[24];
	sprintf(text, "%d", p_count);
	record->SetScale(0.7f);
	LegoFloat position[2];
	position[0] = p_x;
	position[1] = p_rowY - 0.04f;
	record->SetPosition(position, 0xffffffff);
	record->InitializeNarrowText(text, 9, 0.0f);
}

// Draws a row centred on p_entry: first rightward from it, then leftward,
// until the row leaves the screen. Entries near the centre grow from the icon
// size to the selected size.
// STUB: LEGORACERS2 0x004626e0
static void __fastcall DrawSelectionGridRow(
	SelectionGrid* p_grid,
	void*,
	LegoS32 p_category,
	SelectionGridEntry* p_entry,
	LegoFloat p_xOffset,
	LegoFloat p_yOffset
)
{
	LegoFloat rowY = g_gridRowY + p_yOffset;
	LegoFloat startX = p_xOffset + 0.5f;
	LegoFloat x = startX;
	LegoFloat spacing = g_gridIconGap + g_gridIconSize;
	LegoU32 list = p_grid->m_categories[p_category].m_currentList;
	LegoU32 bit = 1 << list;
	SelectionGridEntry* entry = p_entry;
	LegoBool32 leftward = FALSE;
	LegoBool32 done = FALSE;
	for (;;) {
		if (x > -0.1f && x < 1.1f) {
			LegoFloat size = g_gridIconSize;
			if (0.5f - g_gridCentreZone <= x && x <= g_gridCentreZone + 0.5f) {
				LegoFloat distance = (LegoFloat) fabs(x - 0.5f);
				size = (g_gridCentreZone - distance) * (1.0f / g_gridCentreZone) *
						   (g_gridSelectedIconSize - g_gridIconSize) +
					   g_gridIconSize;
			}
			// How much larger than an icon this entry is, 0 to 1.
			LegoFloat growth = (size - g_gridIconSize) * (1.0f / (g_gridSelectedIconSize - g_gridIconSize));
			switch (entry->m_displayKind) {
			case e_selectionGridSprite: {
				GlobalOverlaySprite* sprite = p_grid->m_sprites[p_grid->m_spritesUsed++];
				LegoFloat position[2];
				position[0] = x;
				position[1] = rowY;
				sprite->SetPosition(position);
				sprite->SetTexture(entry->m_texture);
				LegoFloat dimensions[2];
				dimensions[0] = size;
				dimensions[1] = g_gridAspect * size;
				sprite->SetSize(dimensions);
				sprite->SetVisible(1);
				break;
			}
			case e_selectionGridModel: {
				GameObject* model = p_grid->m_models[p_grid->m_modelsUsed++];
				((GameObjectModelBinding*) model->m_unk0x48)->m_model = entry->m_model;
				LegoFloat zoom = (1.0f - (1.0f - 1.0f / 1.5f) * growth) * entry->m_scale - 1.0f;
				Vector3 position;
				GetSelectionGridScenePosition(p_grid, x, p_yOffset, zoom, &position);
				position.m_x += entry->m_offset.m_x;
				position.m_y += entry->m_offset.m_y;
				position.m_z += entry->m_offset.m_z;
				SetGridObjectPosition(model, &position);
				Quaternion orientation;
				MakeSelectionGridYaw(p_grid, NULL, &orientation, entry->m_angle);
				SetGridObjectOrientation(model, &orientation);
				ShowGridObject(model);
				if (entry->m_wheelPreset != -1) {
					DrawSelectionGridWheels(p_grid, entry, &position, &orientation);
				}
				break;
			}
			case e_selectionGridCarDisplay: {
				CarDisplay* display = (CarDisplay*) p_grid->m_displays[p_grid->m_displaysUsed++];
				LegoFloat zoom = (1.0f - (1.0f - 1.0f / 1.5f) * growth) * 8.0f * entry->m_scale - 1.0f;
				Vector3 position;
				GetSelectionGridScenePosition(p_grid, x, p_yOffset, zoom, &position);
				Vector3 centre;
				GetSelectionGridCarCentre(p_grid, NULL, entry->m_visualData, &centre);
				position.m_x += centre.m_x + entry->m_offset.m_x;
				position.m_y += centre.m_y + entry->m_offset.m_y;
				position.m_z += centre.m_z + entry->m_offset.m_z;
				Quaternion orientation;
				MakeSelectionGridYaw(p_grid, NULL, &orientation, entry->m_angle);
				ApplyCarDisplayChoice(
					display,
					NULL,
					(const LegoU32*) entry->m_visualData,
					&position.m_x,
					&orientation.m_x,
					0
				);
				break;
			}
			}
			if (entry->m_lockValues[list] >= 0) {
				DrawSelectionGridCount(p_grid, entry->m_lockValues[list], x, rowY);
			}
		}

		// Step to the next entry in the current direction, turning back at
		// the right edge or the end of a non-wrapping row.
		LegoFloat limit = 1.1f - spacing;
		LegoBool32 found = FALSE;
		while (!found) {
			if (x > limit || (!leftward && entry == NULL)) {
				x = startX;
				leftward = TRUE;
				entry = p_entry;
			}
			if (leftward && entry == NULL) {
				done = TRUE;
				break;
			}
			if (leftward) {
				x -= spacing;
				entry = entry->m_previous[list];
			}
			else {
				x += spacing;
				entry = entry->m_next[list];
			}
			while (entry != NULL && (entry->m_worldMask & bit) == 0) {
				entry = leftward ? entry->m_previous[list] : entry->m_next[list];
			}
			found = entry != NULL;
		}
		if (x < -0.1f || done) {
			return;
		}
	}
}

// Scroll animations. t runs from 1 down to 0 over the scroll.
// STUB: LEGORACERS2 0x00463060
static void __fastcall AnimateSelectionGridPrevious(SelectionGrid* p_grid, void*)
{
	LegoFloat t = p_grid->m_scrollRate * p_grid->m_scrollTime;
	LegoFloat x = -((g_gridIconGap + g_gridIconSize) * p_grid->m_scrollDistance * t);
	DrawSelectionGridRow(p_grid, NULL, p_grid->m_currentCategory, p_grid->m_currentEntry, x, 0.0f);
	FadeSelectionGridLabels(p_grid, NULL, t);
}

// STUB: LEGORACERS2 0x004630c0
static void __fastcall AnimateSelectionGridNext(SelectionGrid* p_grid, void*)
{
	LegoFloat t = p_grid->m_scrollRate * p_grid->m_scrollTime;
	LegoFloat x = (g_gridIconGap + g_gridIconSize) * p_grid->m_scrollDistance * t;
	DrawSelectionGridRow(p_grid, NULL, p_grid->m_currentCategory, p_grid->m_currentEntry, x, 0.0f);
	FadeSelectionGridLabels(p_grid, NULL, t);
}

// Changing rows: for the first 35% the old row slides out vertically while the
// new one comes in; before that both bob on a sine.
static const LegoFloat g_gridRowSwapStart = 0.65f;       // 0x53092c
static const LegoFloat g_gridRowSwapRate = 1.0f / 0.35f; // 0x5326dc

// STUB: LEGORACERS2 0x00463120
static void __fastcall AnimateSelectionGridParent(SelectionGrid* p_grid, void*)
{
	LegoFloat t = p_grid->m_scrollRate * p_grid->m_scrollTime;
	LegoFloat rowHeight = (0.025f + g_gridIconSize) * g_gridAspect;
	LegoFloat fade;
	LegoFloat currentY;
	LegoFloat previousY;
	if (t > g_gridRowSwapStart) {
		fade = (t - g_gridRowSwapStart) * g_gridRowSwapRate;
		currentY = -(rowHeight * fade);
		previousY = (1.0f - fade) * rowHeight;
	}
	else {
		fade = (LegoFloat) sin(t * 3.14159274f * (1.0f / 0.65f)) * 0.03f;
		currentY = fade;
		previousY = rowHeight + fade;
	}
	DrawSelectionGridRow(p_grid, NULL, p_grid->m_currentCategory, p_grid->m_currentEntry, 0.0f, currentY);
	DrawSelectionGridRow(p_grid, NULL, p_grid->m_previousCategory, p_grid->m_previousEntry, 0.0f, previousY);
	// Retail passes the slide fraction (or the bob) as the label fade.
	FadeSelectionGridLabels(p_grid, NULL, fade);
}

// STUB: LEGORACERS2 0x00463200
static void __fastcall AnimateSelectionGridChild(SelectionGrid* p_grid, void*)
{
	LegoFloat t = p_grid->m_scrollRate * p_grid->m_scrollTime;
	LegoFloat rowHeight = (0.025f + g_gridIconSize) * g_gridAspect;
	LegoFloat fade;
	LegoFloat currentY;
	LegoFloat previousY;
	if (t > g_gridRowSwapStart) {
		fade = (t - g_gridRowSwapStart) * g_gridRowSwapRate;
		currentY = rowHeight * fade;
		previousY = -((1.0f - fade) * rowHeight);
	}
	else {
		fade = (LegoFloat) sin(t * 3.14159274f * (1.0f / 0.65f)) * 0.03f;
		currentY = -fade;
		previousY = -(rowHeight + fade);
	}
	DrawSelectionGridRow(p_grid, NULL, p_grid->m_currentCategory, p_grid->m_currentEntry, 0.0f, currentY);
	DrawSelectionGridRow(p_grid, NULL, p_grid->m_previousCategory, p_grid->m_previousEntry, 0.0f, previousY);
	FadeSelectionGridLabels(p_grid, NULL, fade);
}

// STUB: LEGORACERS2 0x004632f0
static void __fastcall AnimateSelectionGridLabelFade(SelectionGrid* p_grid, void*)
{
	FadeSelectionGridLabels(p_grid, NULL, p_grid->m_scrollRate * p_grid->m_scrollTime);
}

// The outgoing label keeps p_fraction of full opacity, the incoming one the rest.
// STUB: LEGORACERS2 0x00463310
static void __fastcall FadeSelectionGridLabels(SelectionGrid* p_grid, void*, LegoFloat p_fraction)
{
	SecondarySelectionLabel* outgoing = p_grid->m_labels[p_grid->m_activeLabel == 0];
	if ((outgoing->m_record->m_flags & 2) == 0) {
		return;
	}
	LegoU8 alpha = (LegoU8) (LegoS32) (p_fraction * 255.0f);
	LegoU32 color = ((LegoU32) alpha << 24) | 0x00ffffff;
	outgoing->m_record->SetColor(&color);
	color = ((LegoU32) (LegoU8) (0xff - alpha) << 24) | 0x00ffffff;
	p_grid->m_labels[p_grid->m_activeLabel]->m_record->SetColor(&color);
}

// The centre of a car display record's bounds (+0x0c minimum, +0x18 maximum),
// with y flipped.
// STUB: LEGORACERS2 0x00463550
static void __fastcall GetSelectionGridCarCentre(SelectionGrid*, void*, const void* p_visualData, Vector3* p_centre)
{
	const LegoFloat* bounds = (const LegoFloat*) ((const LegoU8*) p_visualData + 0x0c);
	p_centre->m_x = (bounds[0] + bounds[3]) * 0.5f;
	p_centre->m_y = (bounds[1] + bounds[4]) * -0.5f;
	p_centre->m_z = (bounds[2] + bounds[5]) * 0.5f;
}

// STUB: LEGORACERS2 0x004637f0
static void __fastcall MakeSelectionGridYaw(SelectionGrid*, void*, Quaternion* p_result, LegoS32 p_degrees)
{
	LegoFloat half = (LegoFloat) (p_degrees % 360) * (1.0f / 360.0f) * (3.14159274f + 3.14159274f) * 0.5f;
	p_result->m_x = 0.0f;
	p_result->m_y = (LegoFloat) sin(half);
	p_result->m_z = 0.0f;
	p_result->m_w = (LegoFloat) cos(half);
}
