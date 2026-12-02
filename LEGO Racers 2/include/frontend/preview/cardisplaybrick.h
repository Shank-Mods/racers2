#ifndef LR2_CAR_DISPLAY_BRICK_H
#define LR2_CAR_DISPLAY_BRICK_H

#include "game/objects/gametemplateinstance.h"
#include "math/vector3.h"

struct ModelResource;

// The transform target every car display model object carries at +0x58.
struct CarDisplayTransformTarget {
	const GameTemplateInstanceTargetDispatch* m_dispatch;
	GameObject* m_owner;
	void* m_collisionProxy;
	LegoU32 m_stateFlags;
	LegoFloat m_rotation[4];
	LegoFloat m_position[3];
	LegoFloat m_rotationMatrix[9];
	LegoFloat m_scale[3];
};
DECOMP_SIZE_ASSERT(CarDisplayTransformTarget, 0x5c);

// One LEGO brick of a shown or built car (PS2 cLegoBrickObject, made by
// LegoBrickUtils::CreateALegoBrick 0x00403fd0). The car display and the brick
// builder each own 36. m_state bits: 0x10 in use, 0x20 picked out in the
// builder, 0x80 hidden, 0x100 held (bobs between its hover height and where
// it would land).
struct CarDisplayNameObject : GameObject {
	CarDisplayTransformTarget m_transform;
	LegoU32 m_state;       // 0xb4
	Vector3 m_modelOrigin; // 0xb8, the model's origin offset for its rotation
	LegoU32 m_unk0xc4;
	LegoU32 m_unk0xc8;
	LegoU32 m_brickType; // 0xcc, index into the brick pool
	LegoU32 m_rotation;  // 0xd0, quarter turns 0-3
	ModelResource* m_displayModel;  // 0xd4
	ModelResource* m_originalModel; // 0xd8
	LegoS32 m_bricksAbove;          // 0xdc, bricks placed on top of this one
	Vector3 m_basePosition;         // 0xe0, the hover position
	LegoFloat m_targetLow;          // 0xec, the landing height
	LegoFloat m_height;             // 0xf0
	LegoU32 m_landingFits;          // 0xf4
	LegoFloat m_velocity;           // 0xf8
	LegoS32 m_phase;                // 0xfc
	LegoFloat m_phaseRemaining;     // 0x100
};
DECOMP_SIZE_ASSERT(CarDisplayNameObject, 0x104);
DECOMP_STATIC_ASSERT(offsetof(CarDisplayNameObject, m_state) == 0xb4);
DECOMP_STATIC_ASSERT(offsetof(CarDisplayNameObject, m_brickType) == 0xcc);
DECOMP_STATIC_ASSERT(offsetof(CarDisplayNameObject, m_bricksAbove) == 0xdc);
DECOMP_STATIC_ASSERT(offsetof(CarDisplayNameObject, m_basePosition) == 0xe0);
DECOMP_STATIC_ASSERT(offsetof(CarDisplayNameObject, m_phaseRemaining) == 0x100);

void __fastcall TranslateCarDisplayBrick(CarDisplayNameObject*, void*, const Vector3*);
void __fastcall SetCarDisplayBrickPosition(CarDisplayNameObject*, void*, const Vector3*);
void PrepareCarDisplayObject(GameObject* p_object);
void MarkCarDisplayObjectForRemoval(GameObject* p_object);
void __fastcall HighlightCarDisplayBrick(CarDisplayNameObject*, void*);
void UpdateCarDisplayRemovalState(GameObject* p_object);
void __fastcall StartCarDisplayBrickDrop(CarDisplayNameObject*, void*, const Vector3*, const Vector3*, LegoU32);
void __fastcall UpdateCarDisplayBrickDrop(CarDisplayNameObject*, void*, const Vector3*, const Vector3*, LegoU32);
void __fastcall StopCarDisplayBrickDrop(CarDisplayNameObject*, void*);
void __fastcall AssignCarDisplayModelResource(GameObject*, void*, LegoU32, LegoU32, void*);
void* __fastcall FindCarDisplayModelResource(const LegoU8*, void*, LegoU32, LegoU32);

#endif
