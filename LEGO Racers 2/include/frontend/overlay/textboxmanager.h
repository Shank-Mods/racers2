#ifndef LR2_TEXTBOXMANAGER_H
#define LR2_TEXTBOXMANAGER_H

#include "game/objects/gamemanager.h"

struct GlobalOverlayRecord;
struct GlobalOverlaySprite;
struct AudioSourceRecord;

struct TextBoxFormattingState {
	LegoFloat m_horizontalOrigin;    // +0x00
	LegoFloat m_verticalOrigin;      // +0x04
	LegoFloat m_borderSize[2];       // +0x08
	LegoU16 m_normalizedText[0x100]; // +0x10, 256 UTF-16 code units
	LegoFloat m_characterInterval;   // +0x210
	LegoU16 m_expandedSequence[78];  // +0x214
	LegoFloat m_rightOffset;         // +0x2b0
	LegoFloat m_topOffset;           // +0x2b4
	LegoFloat m_leftOffset;          // +0x2b8
	LegoFloat m_portraitHeight;      // +0x2bc
};

DECOMP_STATIC_ASSERT(offsetof(TextBoxFormattingState, m_normalizedText) == 0x10);
DECOMP_STATIC_ASSERT(offsetof(TextBoxFormattingState, m_rightOffset) == 0x2b0);
DECOMP_STATIC_ASSERT(sizeof(TextBoxFormattingState) == 0x2c0);
extern TextBoxFormattingState g_textBoxFormattingState;

// Construction parameters of the text box managers (PS2
// sInitTextBoxManager): an object template copied from the base one.
struct TextBoxManagerTemplate : GameObjectTemplate {
	TextBoxManagerTemplate(const GameObjectTemplate& p_base) : GameObjectTemplate(p_base) {}
};

struct TextBoxManager : GameObject {
	void ResetActive();
	void UpdateFade(LegoFloat p_fade);
	TextBoxManager(GameObjectTemplate* p_template);
	void Initialize();
	void Remove();
	GameObject* m_nestedManager; // 0x58
};

DECOMP_SIZE_ASSERT(TextBoxManager, 0x5c);
DECOMP_STATIC_ASSERT(offsetof(TextBoxManager, m_nestedManager) == 0x58);

struct NestedTextBoxManagerPrefix : GameObject {
	LegoBool32 HasActivePauseTarget();
	void UpdateVoiceResource(LegoFloat p_elapsedSeconds);
	NestedTextBoxManagerPrefix(GameObjectTemplate* p_template);
	LegoU32 m_active;   // 0x58
	LegoS32 m_selected; // 0x5c
	LegoU32 m_unk0x60;
	LegoU32 m_unk0x64;
	LegoU32 m_unk0x68;
	LegoFloat m_scale; // 0x6c
	// 0x70, the speaking voice. m_unk0x70 is its old name, still used by
	// frontend/dialogue/npctextsetup.cpp; drop it once that file is updated.
	union {
		AudioSourceRecord* m_voice;
		LegoU32 m_unk0x70;
	};
	LegoS32 m_selectedResource;  // 0x74
	LegoFloat m_resourceElapsed; // 0x78
	GlobalOverlaySprite* m_sprites0x7c[11];
	GlobalOverlayRecord* m_record0xa8;
	GlobalOverlayRecord* m_records0xac[4];
};

struct TextBoxManagerDispatch {
	GameObjectDispatchView::Destroy m_destroy;
	GameObjectDispatchView::TwoArguments m_applyTransform;
	GameObjectDispatchView::Action m_action0x08;
	GameObjectDispatchView::Action m_action0x0c;
	GameObjectDispatchView::Action m_initialize;
	GameObjectDispatchView::Value m_isActive;
	GameObjectDispatchView::ValueArgument m_update;
	GameObjectDispatchView::Action m_remove;
	GameObjectDispatchView::Value m_value0x20;
	GameObjectDispatchView::Value m_value0x24;
	GameObjectDispatchView::Action m_action0x28;
	GameObjectDispatchView::Action m_action0x2c;
	GameObjectDispatchView::Action m_drawChild;
	GameObjectDispatchView::Update m_action0x34;
	GameObjectDispatchView::Value m_value0x38;
	GameObjectDispatchView::TwoArguments m_action0x3c;
	GameObjectDispatchView::Value m_value0x40;
	GameObjectDispatchView::ValueTwoArguments m_value0x44;
	GameObjectDispatchView::Update m_updateRegion;
	GameObjectDispatchView::Update m_action0x4c;
	GameObjectDispatchView::Value m_objectSize;
};

struct NestedTextBoxManagerDispatch {
	typedef LegoU32(__fastcall* UpdateFloat)(GameObject*, void*, LegoFloat);
	GameObjectDispatchView::Destroy m_destroy;
	GameObjectDispatchView::TwoArguments m_applyTransform;
	GameObjectDispatchView::Action m_action0x08;
	GameObjectDispatchView::Action m_action0x0c;
	GameObjectDispatchView::Action m_initialize;
	GameObjectDispatchView::Value m_isActive;
	UpdateFloat m_update;
	GameObjectDispatchView::Action m_remove;
	GameObjectDispatchView::Value m_value0x20;
	GameObjectDispatchView::Value m_value0x24;
	GameObjectDispatchView::Action m_action0x28;
	GameObjectDispatchView::Action m_action0x2c;
	GameObjectDispatchView::Action m_drawChild;
	GameObjectDispatchView::Update m_action0x34;
	GameObjectDispatchView::Value m_value0x38;
	GameObjectDispatchView::TwoArguments m_action0x3c;
	GameObjectDispatchView::Value m_value0x40;
	GameObjectDispatchView::ValueTwoArguments m_value0x44;
	GameObjectDispatchView::Update m_updateRegion;
	GameObjectDispatchView::Update m_action0x4c;
	GameObjectDispatchView::Value m_objectSize;
};

DECOMP_SIZE_ASSERT(TextBoxManagerDispatch, 0x54);
DECOMP_SIZE_ASSERT(NestedTextBoxManagerDispatch, 0x54);
extern const TextBoxManagerDispatch g_textBoxManagerDispatch;
extern const NestedTextBoxManagerDispatch g_nestedTextBoxManagerDispatch;

GameObject* __fastcall TextBoxManagerDestroy(GameObject*, void*, LegoU32 p_flags);
void __fastcall TextBoxManagerInitialize(GameObject*, void*);
void __fastcall TextBoxManagerRemove(GameObject*, void*);
LegoU32 __fastcall TextBoxManagerGetObjectSize(GameObject*, void*);
GameObject* __fastcall NestedTextBoxManagerDestroy(GameObject*, void*, LegoU32 p_flags);
void __fastcall NestedTextBoxManagerDestructor(GameObject*, void*);
void __fastcall TextBoxInitialiseObject(GameObject*, void*);
void __fastcall TextBoxShutDownObject(GameObject*, void*);
LegoU32 __fastcall TextBoxGetObjectSize(GameObject*, void*);
LegoU32 __fastcall NestedTextBoxManagerUpdate(GameObject*, void*, LegoFloat p_elapsedSeconds);
void __fastcall ClearTextBoxManagerResources(GameObject*, void*);
void __fastcall ReleaseTextBoxManagerResource(GameObject*, void*);
AudioSourceRecord* __fastcall SelectTextBoxVoice(
	NestedTextBoxManagerPrefix*,
	void*,
	LegoS32 p_voiceIndex,
	LegoS32* p_previousVoiceIndex
);

#endif // LR2_TEXTBOXMANAGER_H
