#ifndef LR2_SECONDARYCHARACTERSELECTOR_H
#define LR2_SECONDARYCHARACTERSELECTOR_H

#include "decomp.h"
#include "frontend/preview/selectiongrid.h"
#include "types.h"

#include <stddef.h>

class BitmapFont;
struct GlobalOverlayRecord;
struct GlobalOverlaySprite;
struct SecondaryManagerMediaState;

// The character builder (PS2 cCharacterBuilderManager), owned by the
// secondary manager (+0x70). Stages 0-3 pick the face, hat, torso and legs,
// stage 4 asks for confirmation, stage 5 is the finished pose.
struct SelectionGridChoice;
struct SecondaryCharacterSelector {
	SecondaryCharacterSelector* Construct(); // 0x00463ec0
	void Destroy();                          // 0x00463f20
	void BeginSecondaryCharacterSelection(LegoU32 p_player);
	void LoadSecondaryCharacterSelector(BitmapFont* p_font);
	void ReleaseSecondaryCharacterSelector();
	LegoS32 UpdateSecondaryCharacterSelection(LegoFloat p_elapsed, SecondaryManagerMediaState* p_input);
	void FinishSecondaryCharacterSelection();
	void ClipSecondaryCharacterPartPicture(GlobalOverlaySprite* p_sprite);
	void UpdateSecondaryCharacterPartSlide(LegoFloat p_elapsed);
	void StartSecondaryCharacterPartSlide(LegoU32 p_direction, LegoFloat p_duration);
	void ApplySecondaryCharacterPart(const SelectionGridChoice* p_choice);
	LegoS32 AcceptSecondaryCharacterChoice(const SelectionGridChoice* p_choice);
	void SetUpSecondaryCharacterLighting();
	void SetUpSecondaryCharacterFigure();
	void SetUpSecondaryCharacterCamera();
	void ReleaseSecondaryCharacterPreview();
	void ReleaseSecondaryCharacterLighting();
	void ReleaseSecondaryCharacterCamera();
	void InitializeSecondaryCharacterSelectorGrid();
	LegoS32 m_state; // 0x00, the stage; -1 when closed
	LegoS32 m_player;
	BitmapFont* m_font;
	LegoU8 m_spriteSet[0x404]; // 0x0c, SecondarySpriteSet
	SelectionGrid m_grid;      // 0x410
	void* m_previewCharacter;  // 0x271c, CharacterVisual
	LegoS32 m_characterLease;
	void* m_previewCamera;
	LegoS32 m_cameraLease;
	void* m_previewAmbient;
	LegoS32 m_ambientLease;
	void* m_previewLights[2];
	LegoS32 m_lightLeases[2];
	// The two part pictures beside the figure slide when the part changes.
	LegoU32 m_slideDirection;        // 0x2744, 1-4 (right, left, up, down)
	LegoU32 m_pendingSlideDirection; // 0x2748
	LegoFloat m_slideTime;           // 0x274c, counts down
	LegoFloat m_slideDuration;       // 0x2750
	LegoFloat m_slideRate;           // 0x2754
	LegoFloat m_slideDelay;          // 0x2758, before the slide starts
	GlobalOverlaySprite* m_sprites[2]; // 0x275c, incoming and outgoing picture
	LegoS32 m_partTextures[2];         // 0x2764
	LegoS32 m_backgroundTexture;       // 0x276c
	BitmapFont* m_overlayFont;
	GlobalOverlayRecord* m_textRecords[5]; // 0x2774: title, its shadow, two more, player name
	// The builder offers the last eight parts of each bodypart list; these are
	// the indices of the first of them (torso, legs, head, face).
	LegoS32 m_partBases[4]; // 0x2788
	LegoS32 m_parts[4];     // 0x2798: head, face, torso, legs (bodypart indices)
	LegoU32 m_faceFlag;     // 0x27a8, set for the first five faces
	LegoU32 m_partPending;  // 0x27ac, apply the selected part on the next update
	LegoFloat m_finishTime; // 0x27b0
};
DECOMP_SIZE_ASSERT(SecondaryCharacterSelector, 0x27b4);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCharacterSelector, m_grid) == 0x410);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCharacterSelector, m_previewCharacter) == 0x271c);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCharacterSelector, m_slideDirection) == 0x2744);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCharacterSelector, m_sprites) == 0x275c);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCharacterSelector, m_textRecords) == 0x2774);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCharacterSelector, m_parts) == 0x2798);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCharacterSelector, m_finishTime) == 0x27b0);


#endif
