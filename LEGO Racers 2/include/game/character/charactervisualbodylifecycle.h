#ifndef LR2_CHARACTERVISUALBODYLIFECYCLE_H
#define LR2_CHARACTERVISUALBODYLIFECYCLE_H

#include "scene/objects/foyertemplateinstance.h"

extern const FoyerTemplateInstanceDispatch g_characterVisualBodyDispatch;
extern const PhysicalLifecycleDispatch g_characterVisualBodyLifecycleDispatch;

// A surface's contact material (also the racer's current surface, and the
// "Car x Wheel x" wheels' ground). m_kind 100 marks a surface that holds the
// wheels to it.
struct CharacterContactMaterial {
	Vector3 m_values; // m_z is the dust brightness
	LegoU32 m_color;
	LegoU16 m_kind;
	LegoU16 m_flags;
};
DECOMP_SIZE_ASSERT(CharacterContactMaterial, 0x14);

const CharacterContactMaterial* __fastcall GetCharacterContactMaterial(PhysicalLifecycleState* p_state, void*);
LegoFloat __fastcall GetCharacterCollisionSpeed(const Vector3* p_velocity, void*);
LegoU32* __fastcall ReorderCharacterCollisionColor(LegoU32* p_output, void*, const LegoU32* p_input);

#endif
