#include "scene/effects/skideffects.h"

#include "render/buffers/rendererbuffer.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/draw/rendererdrawpacketview.h"

#include <math.h>

// The trails of the skid mark systems (EffectsManager +0x6c skid marks,
// +0x70 corkscrew furrows, +0x74 ice cracks). A trail keeps its last edge;
// each new point makes a quad from that edge to an edge across the new point
// (perpendicular to the step and the ground normal), written straight into
// the system's vertex buffer at the trail's quad. The texture runs along the
// trail at four repeats per width for skid marks and furrows, one for ice.

LegoBool32 __fastcall WriteSkidQuad(SkidQuadVertices* p_quad, void*, RendererDrawPacketView* p_batch);
LegoBool32 __fastcall ComputeSkidSegment(
	EffectSkidmarkQuad* p_trail,
	void*,
	const Vector3* p_position,
	const Vector3* p_normal,
	Vector3* p_side,
	Vector3* p_step
);
LegoBool32 __fastcall ExtendSkidTrail(
	EffectSkidmarkQuad* p_trail,
	void*,
	SkidQuadVertices* p_quad,
	const Vector3* p_position,
	const Vector3* p_normal,
	const LegoU32* p_color,
	EffectSkidmarks* p_marks
);
void __fastcall ResetSkidTrail(EffectSkidmarkQuad* p_trail, void*);
LegoS32 __fastcall GetSkidQuadCount(EffectSkidmarks* p_marks, void*);
LegoFloat __fastcall GetSkidTextureScale(EffectSkidmarks* p_marks, void*);
static LegoS32 __fastcall NextSkidQuad(EffectSkidmarks* p_marks, void*);

// Writes one quad's four vertices; a quad without length is skipped.
// STUB: LEGORACERS2 0x00479bc0
LegoBool32 __fastcall WriteSkidQuad(SkidQuadVertices* p_quad, void*, RendererDrawPacketView* p_batch)
{
	LegoFloat dx = p_quad->m_positions[3].m_x - p_quad->m_positions[0].m_x;
	LegoFloat dy = p_quad->m_positions[3].m_y - p_quad->m_positions[0].m_y;
	LegoFloat dz = p_quad->m_positions[3].m_z - p_quad->m_positions[0].m_z;
	if (dz * dz + dy * dy + dx * dx < 0.0001f) {
		return FALSE;
	}
	RendererVertexBuffer* vertices = p_batch->m_vertices;
	LegoS32 first = p_quad->m_quad << 2;
	const RendererVertexBufferDispatch* dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	if (DecompThiscall(&dispatch->m_lock, vertices, first, 4, 1, 0) == 0) {
		return FALSE;
	}
	dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	DecompThiscallVoid(&dispatch->m_setCursor, vertices, first);
	for (LegoS32 corner = 0; corner < 4; corner++) {
		dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		DecompThiscallVoid(&dispatch->m_setCurrentPosition, vertices, &p_quad->m_positions[corner]);
		dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		DecompThiscallVoid(&dispatch->m_setCurrentColor, vertices, &p_quad->m_colors[corner]);
		dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		DecompThiscallVoid(
			&dispatch->m_setCurrentTextureCoordinate,
			vertices,
			0,
			(RendererTextureCoordinate*) p_quad->m_uv[corner]
		);
		dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		DecompThiscallVoid(&dispatch->m_advanceCursor, vertices);
	}
	dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	DecompThiscallVoid(&dispatch->m_unlock, vertices, 1);
	return TRUE;
}

// The step from the trail's last point to p_position and the half-width side
// vector across it; fails on a step parallel to the normal. A trail's first
// segment also sets its first edge.
// STUB: LEGORACERS2 0x00479ca0
LegoBool32 __fastcall ComputeSkidSegment(
	EffectSkidmarkQuad* p_trail,
	void*,
	const Vector3* p_position,
	const Vector3* p_normal,
	Vector3* p_side,
	Vector3* p_step
)
{
	*p_step = *p_position;
	p_step->m_x -= p_trail->m_center.m_x;
	p_step->m_y -= p_trail->m_center.m_y;
	p_step->m_z -= p_trail->m_center.m_z;
	LegoFloat sideX = p_normal->m_z * p_step->m_y - p_step->m_z * p_normal->m_y;
	LegoFloat sideY = p_step->m_z * p_normal->m_x - p_normal->m_z * p_step->m_x;
	p_side->m_x = sideX;
	p_side->m_y = sideY;
	p_side->m_z = p_step->m_x * p_normal->m_y - p_normal->m_x * p_step->m_y;
	LegoFloat length = (LegoFloat) sqrt(p_side->m_z * p_side->m_z + sideY * sideY + sideX * sideX);
	if (length < 0.0001f) {
		return FALSE;
	}
	LegoFloat inverse = 1.0f / length;
	sideX = inverse * sideX;
	p_side->m_x = sideX;
	sideY = inverse * sideY;
	p_side->m_y = sideY;
	p_side->m_z = inverse * p_side->m_z;
	LegoFloat half = p_trail->m_width * 0.5f;
	p_side->m_x = sideX * half;
	p_side->m_y = sideY * half;
	p_side->m_z = p_side->m_z * half;
	if (p_trail->m_side.m_x * p_trail->m_side.m_x + p_trail->m_side.m_y * p_trail->m_side.m_y +
			p_trail->m_side.m_z * p_trail->m_side.m_z <
		0.00001f) {
		p_trail->m_left = p_trail->m_center;
		p_trail->m_right = p_trail->m_center;
		p_trail->m_left.m_x -= p_side->m_x;
		p_trail->m_left.m_y -= p_side->m_y;
		p_trail->m_left.m_z -= p_side->m_z;
		p_trail->m_right.m_x += p_side->m_x;
		p_trail->m_right.m_y += p_side->m_y;
		p_trail->m_right.m_z += p_side->m_z;
	}
	p_trail->m_center = *p_position;
	p_trail->m_side = *p_side;
	p_trail->m_step = *p_step;
	return TRUE;
}

// Opens a trail at p_position (the normal is not used).
// STUB: LEGORACERS2 0x00479f30
static void __fastcall StartSkidTrail(
	EffectSkidmarkQuad* p_trail,
	void*,
	LegoFloat p_width,
	const Vector3* p_position,
	const Vector3*,
	const LegoU32* p_color,
	EffectSkidmarks* p_marks
)
{
	p_trail->m_width = p_width;
	p_trail->m_left = *p_position;
	p_trail->m_right = *p_position;
	p_trail->m_color = *p_color;
	p_trail->m_center = *p_position;
	p_trail->m_side.m_x = 0.0f;
	p_trail->m_side.m_y = 0.0f;
	p_trail->m_side.m_z = 0.0f;
	p_trail->m_active = 1;
	p_trail->m_step.m_x = 0.0f;
	p_trail->m_step.m_y = 0.0f;
	p_trail->m_step.m_z = 0.0f;
	p_trail->m_quad = NextSkidQuad(p_marks, NULL);
}

// Builds the quad from the trail's last edge to the edge across p_position;
// on every fourth system frame that edge becomes the trail's last edge and
// the trail moves on to a new quad.
// STUB: LEGORACERS2 0x0047a000
LegoBool32 __fastcall ExtendSkidTrail(
	EffectSkidmarkQuad* p_trail,
	void*,
	SkidQuadVertices* p_quad,
	const Vector3* p_position,
	const Vector3* p_normal,
	const LegoU32* p_color,
	EffectSkidmarks* p_marks
)
{
	Vector3 step;
	Vector3 side;
	p_quad->m_quad = p_trail->m_quad;
	if (!ComputeSkidSegment(p_trail, NULL, p_position, p_normal, &side, &step)) {
		return FALSE;
	}
	LegoFloat distanceSquared = step.m_y * step.m_y + step.m_z * step.m_z + step.m_x * step.m_x;
	LegoFloat scale = GetSkidTextureScale(p_marks, NULL);
	LegoFloat distance = (LegoFloat) sqrt(distanceSquared);
	LegoFloat textureV = scale * (distance / p_trail->m_width) + p_trail->m_textureV;
	p_quad->m_positions[0] = p_trail->m_left;
	p_quad->m_positions[1] = p_trail->m_right;
	p_quad->m_positions[2] = *p_position;
	p_quad->m_positions[3] = *p_position;
	p_quad->m_positions[2].m_x -= side.m_x;
	p_quad->m_positions[2].m_y -= side.m_y;
	p_quad->m_positions[2].m_z -= side.m_z;
	p_quad->m_positions[3].m_x += side.m_x;
	p_quad->m_positions[3].m_y += side.m_y;
	p_quad->m_positions[3].m_z += side.m_z;
	p_quad->m_colors[0] = p_trail->m_color;
	p_quad->m_colors[1] = p_trail->m_color;
	p_quad->m_colors[2] = *p_color;
	p_quad->m_colors[3] = *p_color;
	p_quad->m_uv[0][0] = 0.0f;
	p_quad->m_uv[0][1] = p_trail->m_textureV;
	p_quad->m_uv[1][0] = 1.0f;
	p_quad->m_uv[1][1] = p_trail->m_textureV;
	p_quad->m_uv[2][0] = 0.0f;
	p_quad->m_uv[2][1] = textureV;
	p_quad->m_uv[3][0] = 1.0f;
	p_quad->m_uv[3][1] = textureV;
	if ((p_marks->m_unk0x30 & 3) == 0) {
		p_trail->m_right = p_quad->m_positions[3];
		p_trail->m_left = p_quad->m_positions[2];
		p_trail->m_color = p_quad->m_colors[2];
		p_trail->m_textureV = textureV;
		p_trail->m_quad = NextSkidQuad(p_marks, NULL);
		return TRUE;
	}
	p_quad->m_quad = p_trail->m_quad;
	return TRUE;
}

// STUB: LEGORACERS2 0x0047a200
void __fastcall ResetSkidTrail(EffectSkidmarkQuad* p_trail, void*)
{
	p_trail->m_left.m_x = 0.0f;
	p_trail->m_left.m_y = 0.0f;
	p_trail->m_left.m_z = 0.0f;
	p_trail->m_right.m_x = 0.0f;
	p_trail->m_right.m_y = 0.0f;
	p_trail->m_right.m_z = 0.0f;
	p_trail->m_width = 0.0f;
	p_trail->m_center.m_x = 0.0f;
	p_trail->m_center.m_y = 0.0f;
	p_trail->m_center.m_z = 0.0f;
	p_trail->m_active = 0;
	p_trail->m_quad = 0;
	p_trail->m_side.m_x = 0.0f;
	p_trail->m_side.m_y = 0.0f;
	p_trail->m_side.m_z = 0.0f;
	p_trail->m_step.m_x = 0.0f;
	p_trail->m_step.m_y = 0.0f;
	p_trail->m_step.m_z = 0.0f;
	p_trail->m_color = 0;
}

// The quads wrap around the system's buffer (m_quadMask + 1 quads).
// STUB: LEGORACERS2 0x0047a770
static LegoS32 __fastcall NextSkidQuad(EffectSkidmarks* p_marks, void*)
{
	LegoU32 counter = p_marks->m_unk0x0c;
	LegoS32 quad = p_marks->m_quadMask & counter;
	p_marks->m_unk0x0c = counter + 1;
	return quad;
}

// STUB: LEGORACERS2 0x0047a780
LegoS32 __fastcall StartSkidmark(
	EffectSkidmarks* p_marks,
	void*,
	LegoFloat p_width,
	const Vector3* p_position,
	const Vector3* p_normal,
	const LegoU32* p_color
)
{
	LegoS32 count = p_marks->m_unk0x08;
	LegoS32 index;
	for (index = 0; index < count; index++) {
		if (p_marks->m_quads[index].m_active == 0) {
			StartSkidTrail(&p_marks->m_quads[index], NULL, p_width, p_position, p_normal, p_color, p_marks);
			return index;
		}
	}
	if (count >= p_marks->m_unk0x14) {
		return -1;
	}
	StartSkidTrail(&p_marks->m_quads[count], NULL, p_width, p_position, p_normal, p_color, p_marks);
	p_marks->m_unk0x08++;
	return count;
}

// The number of quads written so far, at most the buffer's size.
// FUNCTION: LEGORACERS2 0x0047a810
LegoS32 __fastcall GetSkidQuadCount(EffectSkidmarks* p_marks, void*)
{
	LegoS32 count = (LegoS32) p_marks->m_unk0x0c;
	if (count > p_marks->m_maxQuads) {
		count = p_marks->m_maxQuads;
	}
	return count;
}

// Skipped below renderer detail level 6.
// STUB: LEGORACERS2 0x0047a820
void __fastcall ContinueSkidmark(
	EffectSkidmarks* p_marks,
	void*,
	LegoS32 p_handle,
	const Vector3* p_position,
	const Vector3* p_normal,
	const LegoU32* p_color
)
{
	if (g_displayRenderer->m_unk0x4d0 <= 5) {
		return;
	}
	if (p_handle < 0) {
		return;
	}
	SkidQuadVertices quad;
	if (!ExtendSkidTrail(&p_marks->m_quads[p_handle], NULL, &quad, p_position, p_normal, p_color, p_marks)) {
		return;
	}
	if (!WriteSkidQuad(&quad, NULL, p_marks->m_batch)) {
		return;
	}
	LegoS32 count = GetSkidQuadCount(p_marks, NULL);
	p_marks->m_batch->m_primitiveCount = (LegoU16) (count * 2);
	p_marks->m_batch->m_vertexCount = (LegoU16) (count * 4);
}

// STUB: LEGORACERS2 0x0047a8a0
void __fastcall EndSkidmark(EffectSkidmarks* p_marks, void*, LegoS32* p_handle)
{
	if (*p_handle >= 0) {
		ResetSkidTrail(&p_marks->m_quads[*p_handle], NULL);
		*p_handle = -1;
	}
}

// STUB: LEGORACERS2 0x0047a990
LegoFloat __fastcall GetSkidTextureScale(EffectSkidmarks* p_marks, void*)
{
	switch (p_marks->m_kind) {
	case 0:
	case 1:
		return 4.0f;
	}
	return 1.0f;
}
