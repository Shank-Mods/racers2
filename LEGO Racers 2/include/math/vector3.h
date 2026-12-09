#ifndef LEGORACERS2_VECTOR3_H
#define LEGORACERS2_VECTOR3_H

#include "decomp.h"
#include "types.h"

class Matrix3;

class Vector3 {
public:
	LegoFloat GetCharacterCollisionSpeed() const;
	LegoFloat GetAudioVectorLength() const;
	LegoFloat m_x; // 0x00
	LegoFloat m_y; // 0x04
	LegoFloat m_z; // 0x08

	Vector3* SetValues(LegoFloat p_x, LegoFloat p_y, LegoFloat p_z);
	// SetValues in line. Retail's SetValues is an inline member: most callers
	// expand it, a few (where VC6's inline budget ran out) call the copy at
	// 0x00404100. The rebuild's budget differs, so the source names the two
	// outcomes: Set where retail expands it, SetValues where it calls.
	Vector3* Set(LegoFloat p_x, LegoFloat p_y, LegoFloat p_z)
	{
		m_x = p_x;
		m_y = p_y;
		m_z = p_z;
		return this;
	}
	LegoFloat Dot(const Vector3* p_other) const;
	// FUNCTION: LEGORACERS2 0x0043d1d0
	Vector3* Scale(LegoFloat p_scale)
	{
		m_x = p_scale * m_x;
		m_y = p_scale * m_y;
		m_z = p_scale * m_z;
		return this;
	}
	// FUNCTION: LEGORACERS2 0x0043d200
	Vector3* Add(const Vector3* p_other)
	{
		m_x = p_other->m_x + m_x;
		m_y = p_other->m_y + m_y;
		m_z = p_other->m_z + m_z;
		return this;
	}
	// FUNCTION: LEGORACERS2 0x0043d230
	Vector3* Subtract(const Vector3* p_other)
	{
		m_x = m_x - p_other->m_x;
		m_y = m_y - p_other->m_y;
		m_z = m_z - p_other->m_z;
		return this;
	}
	LegoFloat Normalize();
	void Cross(const Vector3* p_first, const Vector3* p_second);
	void KeepMinimum(const Vector3* p_other);
	void KeepMaximum(const Vector3* p_other);
	void FUN_004a4ce0(const Vector3* p_first, const Vector3* p_second, LegoFloat p_factor);
	// Retail leaves this in EAX; callers discard the return value.
	Vector3* FUN_004a4e00(const Matrix3* p_matrix);
	Vector3* FUN_004a4e50(const Matrix3* p_matrix);

	// this += p_scale * p_vector. An inline helper in retail; its out-of-line
	// copy follows IntersectTerrainTriangle, the first caller that VC6's
	// inline budget left with a call.
	// STUB: LEGORACERS2 0x004f88c0
	Vector3* AddScaled(LegoFloat p_scale, const Vector3* p_vector)
	{
		m_x = p_scale * p_vector->m_x + m_x;
		m_y = p_scale * p_vector->m_y + m_y;
		m_z = p_scale * p_vector->m_z + m_z;
		return this;
	}
};

DECOMP_SIZE_ASSERT(Vector3, 0x0c);

// A Vector3 set by an inline constructor. Retail's file-scope vectors have
// this shape: each gets a start-up routine that stores the three values.
class Vector3Value : public Vector3 {
public:
	Vector3Value() {}
	Vector3Value(LegoFloat p_x, LegoFloat p_y, LegoFloat p_z)
	{
		m_x = p_x;
		m_y = p_y;
		m_z = p_z;
	}
};

// Rotates p_vector in place by p_angle radians about p_axis (normalized first
// when p_normalizeAxis is set). Retail 0x004a5d20.
void __cdecl RotateVectorAboutAxis(
	Vector3* p_vector,
	const Vector3* p_axis,
	LegoFloat p_angle,
	LegoU32 p_normalizeAxis
);

#endif // LEGORACERS2_VECTOR3_H
