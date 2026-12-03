#ifndef LR2_SECONDARYSELECTIONWIDGETS_H
#define LR2_SECONDARYSELECTIONWIDGETS_H
#include "decomp.h"
#include "types.h"
class BitmapFont;
struct GlobalOverlaySprite;
// A sprite colour as bytes (blue, green, red, alpha: a D3DCOLOR in memory).
struct SecondarySpriteColor {
	LegoU8 m_blue;
	LegoU8 m_green;
	LegoU8 m_red;
	LegoU8 m_alpha;
};

struct SecondarySelectionSpriteDefinition {
	const LegoChar* m_name;
	LegoFloat m_rectangle[4];
	LegoFloat m_tileSize[2];
	SecondarySpriteColor m_color;
	const LegoChar* m_texturePath;
	LegoFloat m_textureRegion[4];
	LegoU32 m_unk0x34, m_unk0x38, m_unk0x3c;
	LegoS32 m_list;
};
DECOMP_SIZE_ASSERT(SecondarySelectionSpriteDefinition, 0x44);
struct SecondarySelectionCategoryDefinition {
	LegoU32 m_values[4];
};
DECOMP_SIZE_ASSERT(SecondarySelectionCategoryDefinition, 0x10);
struct SecondarySelectionItemDefinition {
	LegoU32 m_values[17];
};
DECOMP_SIZE_ASSERT(SecondarySelectionItemDefinition, 0x44);
void __fastcall DefineSecondarySelectionCategory(void*, void*, const SecondarySelectionCategoryDefinition*);
#endif
