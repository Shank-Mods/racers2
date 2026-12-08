#ifndef LR2_SELECTIONGRID_H
#define LR2_SELECTIONGRID_H

// The builders' scrolling picker (PS2 cScrollingMenu): rows of icons, brick
// models or car displays, one row per category. The character builder embeds
// one at +0x410 and the car builder at +0x490.

#include "decomp.h"
#include "math/vector3.h"
#include "types.h"

#include <stddef.h>

class BitmapFont;
struct GameObject;
struct GlobalOverlayRecord;
struct GlobalOverlaySprite;
struct MenuNavigationState;
struct ModelResource;
struct SecondarySelectionLabel;

struct SecondarySelectionSpriteDefinition;
struct SecondarySpriteSet {
	GlobalOverlaySprite* FindSecondarySprite(const LegoChar* p_name);
	void HideSecondarySpriteSet();
	void InitializeSecondarySpriteSet(const SecondarySelectionSpriteDefinition* p_definitions, LegoS32 p_count);
	void ReleaseSecondarySpriteSet();
	void ShowSecondarySpriteSet();
	GlobalOverlaySprite* m_sprites[128];
	const LegoChar* m_names[128];
	LegoS32 m_count;
};
DECOMP_SIZE_ASSERT(SecondarySpriteSet, 0x404);

// How an entry is drawn (item definition word 6).
enum SelectionGridDisplayKind {
	e_selectionGridSprite = 0,
	e_selectionGridModel = 1,
	e_selectionGridCarDisplay = 2
};

// The grid keeps five independent "lists" (orderings) per category; the
// m_previous/m_next links, counts and selections are kept per list.
struct SelectionGridEntry {
	SelectionGridEntry* m_previous[5];
	SelectionGridEntry* m_next[5]; // 0x14
	LegoS32 m_texture;             // 0x28
	ModelResource* m_model;        // 0x2c
	const void* m_visualData;      // 0x30, car display record
	LegoU32 m_displayKind;         // 0x34, SelectionGridDisplayKind
	LegoS32 m_labelString;         // 0x38, string shown under the row, -1 for the category title
	LegoU32 m_type;                // 0x3c, the item's value within its category
	LegoS32 m_nextCategory;        // 0x40, category entered on accept, -1 for none
	LegoU32 m_worldMask;           // 0x44, bit n: the entry is in list n
	LegoS32 m_wheelPreset;         // 0x48, g_characterPartPresets index or -1
	LegoFloat m_scale;             // 0x4c
	LegoS32 m_angle;               // 0x50, yaw in degrees
	Vector3 m_offset;              // 0x54
	LegoS32 m_lockValues[5];       // 0x60, per list; -1 selectable, else a count drawn on the icon
};
DECOMP_SIZE_ASSERT(SelectionGridEntry, 0x74);

struct SelectionGridCategory {
	LegoS32 m_parentCategory; // 0x00, -1 for the first row
	LegoS32 m_counts[5];      // 0x04
	LegoS32 m_totalCounts[5]; // 0x18, enabled entries
	LegoU32 m_currentList;    // 0x2c
	SelectionGridEntry* m_selected[5];
	SelectionGridEntry* m_first[5];
	SelectionGridEntry* m_last[5];
	LegoS32 m_titleString; // 0x6c
	LegoU32 m_wrap;        // 0x70
};
DECOMP_SIZE_ASSERT(SelectionGridCategory, 0x74);

// Scroll animations (m_scrollState / m_queuedMove).
enum SelectionGridScroll {
	e_selectionGridIdle = 0,
	e_selectionGridPrevious = 1,
	e_selectionGridNext = 2,
	e_selectionGridParent = 3,
	e_selectionGridChild = 4,
	e_selectionGridLabelFade = 5
};

class Quaternion;
struct SecondarySelectionItemDefinition;
// PS2 ScrollingMenu; called SelectionGrid before round 10.
struct ScrollingMenu {
	void AnimateLabelFade();
	void ReleaseCamera();
	SelectionGridEntry* AllocateEntry();
	void EndBuild();
	void HideSecondarySelectionGrid();
	void BeginBuild();
	void ReleaseSecondarySelectionGrid();
	void SetSecondarySelectionGridFont(BitmapFont* p_font);
	void AddSecondarySelectionItem(const SecondarySelectionItemDefinition* p_definition, LegoU32 p_worldMask);
	void GetSelectionGridCarCentre(const void* p_visualData, Vector3* p_centre);
	void MakeSelectionGridYaw(Quaternion* p_result, LegoS32 p_degrees);
	void SetUpSelectionGridCamera();
	void RegisterSelectionGridEntry(LegoU32 p_category, SelectionGridEntry* p_entry, LegoU32 p_worldMask);
	SelectionGridEntry* FindSelectionGridEntry(LegoS32 p_category, LegoU32 p_type, LegoU32 p_list);
	void AnimateSelectionGridPrevious();
	void AnimateSelectionGridParent();
	void AnimateSelectionGridNext();
	void AnimateSelectionGridChild();
	void StartSelectionGridLabelFade();
	void SetSelectionGridList(LegoS32 p_category, LegoU32 p_list);
	LegoU32 CheckSelectionGridPointer(MenuNavigationState* p_navigation);
	LegoBool32 UpdateSelectionGrid(LegoFloat p_elapsed);
	void ShowSelectionGrid(LegoS32 p_backgroundTexture, LegoU32 p_backgroundOnly);
	LegoBool32 SelectNextGridEntry();
	LegoBool32 SelectPreviousGridEntry();
	void SelectParentGridCategory();
	void SetSelectionGridDefault(LegoS32 p_category, LegoS32 p_type, LegoU32 p_list);
	void HideSelectionGridArrows();
	void ClearSelectionGridLabel();
	void DrawRow(LegoS32, SelectionGridEntry*, LegoFloat, LegoFloat);
	void EnsureEntryEnabled();
	void SelectChildCategory(LegoS32 p_category);
	void SetItemEnabled(LegoS32 p_category, LegoU32 p_type, LegoU32 p_enabled, LegoU32 p_list);
	void FadeLabels(LegoFloat);
	SelectionGridCategory m_categories[64];
	SelectionGridEntry* m_entries; // 0x1d00
	LegoS32 m_entryCount;
	LegoU32 m_capacity;
	GlobalOverlaySprite* m_sprites[32]; // 0x1d0c
	LegoS32 m_spritesUsed;              // 0x1d8c, reset every frame
	GameObject* m_models[50];           // 0x1d90
	LegoS32 m_modelsUsed;               // 0x1e58
	LegoU32 m_hasModels;
	void* m_displays[8]; // 0x1e60, CarDisplay
	LegoS32 m_displaysUsed;
	LegoU32 m_hasCarDisplays;
	GlobalOverlayRecord* m_countRecords[8]; // 0x1e88, the numbers on locked entries
	LegoS32 m_countRecordsUsed;             // 0x1ea8
	GlobalOverlaySprite* m_arrows[2];       // 0x1eac
	LegoS32 m_arrowTextures[2];             // 0x1eb4, inactive and active
	void* m_sharedModel;                    // 0x1ebc
	GameObject* m_camera;                   // 0x1ec0
	LegoS32 m_cameraLease;
	SelectionGridEntry* m_currentEntry; // 0x1ec8
	LegoS32 m_currentCategory;          // 0x1ecc
	LegoU32 m_scrollState;              // 0x1ed0
	LegoU32 m_queuedMove;               // 0x1ed4
	LegoFloat m_scrollTime;             // 0x1ed8, counts down
	LegoFloat m_scrollRate;             // 0x1edc, 1 / duration
	LegoFloat m_scrollDistance;         // 0x1ee0, 2 when locked entries were skipped
	SelectionGridEntry* m_previousEntry; // 0x1ee4
	LegoS32 m_previousCategory;          // 0x1ee8
	SecondarySelectionLabel* m_labels[2]; // 0x1eec, cross-faded
	LegoU32 m_activeLabel;                // 0x1ef4
	SecondarySpriteSet m_spriteSet;       // 0x1ef8
	LegoU32 m_unk0x22fc;
	LegoS32 m_texture, m_oldTexture;
	LegoU32 m_rowHidden; // 0x2308
};
DECOMP_SIZE_ASSERT(ScrollingMenu, 0x230c);
DECOMP_STATIC_ASSERT(offsetof(ScrollingMenu, m_sprites) == 0x1d0c);
DECOMP_STATIC_ASSERT(offsetof(ScrollingMenu, m_countRecords) == 0x1e88);
DECOMP_STATIC_ASSERT(offsetof(ScrollingMenu, m_arrows) == 0x1eac);
DECOMP_STATIC_ASSERT(offsetof(ScrollingMenu, m_camera) == 0x1ec0);
DECOMP_STATIC_ASSERT(offsetof(ScrollingMenu, m_scrollState) == 0x1ed0);
DECOMP_STATIC_ASSERT(offsetof(ScrollingMenu, m_labels) == 0x1eec);
DECOMP_STATIC_ASSERT(offsetof(ScrollingMenu, m_spriteSet) == 0x1ef8);
DECOMP_STATIC_ASSERT(offsetof(ScrollingMenu, m_rowHidden) == 0x2308);

// What GetSelectionGridChoice reports about the current entry.
struct SelectionGridChoice {
	LegoS32 m_category;
	LegoS32 m_nextCategory;
	LegoU32 m_type;
	LegoS32 m_texture;
	ModelResource* m_model;
	const void* m_visualData;
	LegoFloat m_scale;
};
DECOMP_SIZE_ASSERT(SelectionGridChoice, 0x1c);

LegoU32 __fastcall GetSelectionGridChoice(void* p_grid, void*, LegoU32* p_choice);

#endif
