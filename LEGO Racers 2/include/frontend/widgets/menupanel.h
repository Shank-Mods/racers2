#ifndef LR2_MENUPANEL_H
#define LR2_MENUPANEL_H

#include "frontend/overlay/globaloverlaymanager.h"
#include "math/floatpair.h"

struct MenuPanel {
	LegoU32 m_listId;
	GlobalOverlaySprite* m_sprites[9];
	GlobalOverlaySprite* m_shadows[9];
	LegoS32 m_contextType; // 0x4c
	void* m_context;
	LegoU32 m_transition;
	LegoFloat m_velocity[2];
	LegoFloat m_remaining;
	LegoS32 m_selection;
	LegoS32 m_style;
	LegoS32 m_targetStyle;
	LegoFloat m_position[2];
	LegoFloat m_targetPosition[2];
	LegoFloat m_size[2];
	LegoFloat m_targetSize[2];
	LegoU32 m_translucent;
	LegoU32 m_targetTranslucent;
	GlobalOverlaySprite* m_secondarySprites[9]; // 0x98
	GlobalOverlaySprite* m_secondaryShadows[9]; // 0xbc
	LegoU32 m_hasSecondary;
	LegoU32 m_targetHasSecondary;
	LegoFloat m_secondaryPosition[2];
	LegoFloat m_targetSecondaryPosition[2];
	LegoFloat m_secondarySize[2];
	LegoFloat m_targetSecondarySize[2];

	MenuPanel();
	void Initialize();
	void Release();
	void Activate(LegoS32 p_contextType, void* p_context);
	void AllocateSprites(LegoU32 p_primary, LegoU32 p_secondary);
	void ReleaseSprites();
	void BeginClosing();
	void Deactivate();
	void Update(LegoFloat p_elapsed);
	void UpdateClipping();
	void ResetGeometry();
	void SetTransitionVelocity(LegoU32 p_transition);
	void UpdateSpriteGeometry(LegoS32 p_style, const LegoFloat*, const LegoFloat*, LegoU32 p_secondary);
	LegoS32 QuerySelection(LegoS32* p_style, LegoU32* p_hasSecondary);
	LegoBool32 QueryTargetGeometry(LegoS32, LegoFloat*, LegoFloat*, LegoFloat*, LegoFloat*, LegoU32*);
};
DECOMP_SIZE_ASSERT(MenuPanel, 0x108);
DECOMP_STATIC_ASSERT(offsetof(MenuPanel, m_contextType) == 0x4c);
DECOMP_STATIC_ASSERT(offsetof(MenuPanel, m_size) == 0x80);
DECOMP_STATIC_ASSERT(offsetof(MenuPanel, m_secondarySprites) == 0x98);
DECOMP_STATIC_ASSERT(offsetof(MenuPanel, m_secondarySize) == 0xf8);

// Panel layout and transition timing (screen fractions and seconds), each
// set by its own start-up routine (defined in menupanel.cpp).
extern FloatPair g_menuPanelBorder;
extern FloatPair g_menuPanelPadding;
extern FloatPair g_menuPanelLargeBorder;
extern FloatPair g_menuPanelLargePadding;
extern FloatPair g_menuPanelSmallBorder;
extern FloatPair g_menuPanelSmallPadding;
extern FloatPair g_menuPanelSecondaryBorder;
extern FloatPair g_menuPanelSecondaryInset;
extern FloatPair g_menuPanelSecondaryOffset;
extern FloatPair g_menuPanelShadowOffset;
extern LegoFloat g_menuPanelCloseDuration;
extern LegoFloat g_menuPanelResizeDuration;
extern LegoFloat g_menuPanelTotalDuration;
extern LegoFloat g_menuPanelCloseEnd;
extern LegoFloat g_menuPanelOpenStart;
extern LegoFloat g_menuPanelOpenEnd;

#endif
