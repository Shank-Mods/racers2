#ifndef LR2_SKIDEFFECTS_H
#define LR2_SKIDEFFECTS_H

#include "scene/effects/effectsystems.h"

struct RendererDrawPacketView;

// One quad of a skid mark trail as written to the vertex buffer: the
// previous edge (left, right) and the new one, their colours and texture
// coordinates (u is 0 on the left and 1 on the right).
struct SkidQuadVertices {
	LegoS32 m_quad;           // 0x00
	Vector3 m_positions[4];   // 0x04
	LegoU32 m_colors[4];      // 0x34
	LegoFloat m_uv[4][2];     // 0x44
};
DECOMP_SIZE_ASSERT(SkidQuadVertices, 0x64);

// Trails are opened with StartSkidmark (a handle, or -1 when all trails are
// in use), extended each frame with ContinueSkidmark and closed with
// EndSkidmark, which sets the handle back to -1. Every fourth system frame
// a trail moves on to a new quad; in between it stretches the current one.
LegoS32 __fastcall StartSkidmark(
	EffectSkidmarks* p_marks,
	void*,
	LegoFloat p_width,
	const Vector3* p_position,
	const Vector3* p_normal,
	const LegoU32* p_color
);
void __fastcall ContinueSkidmark(
	EffectSkidmarks* p_marks,
	void*,
	LegoS32 p_handle,
	const Vector3* p_position,
	const Vector3* p_normal,
	const LegoU32* p_color
);
void __fastcall EndSkidmark(EffectSkidmarks* p_marks, void*, LegoS32* p_handle);

#endif // LR2_SKIDEFFECTS_H
