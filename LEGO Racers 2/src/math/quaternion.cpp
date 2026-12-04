#include "math/quaternion.h"

#include "math/packedquaternion.h"

#include <math.h>

// FUNCTION length: 0x66 bytes (0x004a5310-0x004a5375).
// FUNCTION: LEGORACERS2 0x004a5310
LegoFloat Quaternion::Normalize()
{
	LegoFloat magnitude = (LegoFloat) sqrt(m_w * m_w + (m_y * m_y + m_x * m_x + m_z * m_z));

	if (magnitude == 0.0f) {
		return 0.0f;
	}

	LegoFloat reciprocal = 1.0f / magnitude;
	m_x *= reciprocal;
	m_y *= reciprocal;
	m_z *= reciprocal;
	m_w *= reciprocal;
	return magnitude;
}

// FUNCTION length: 0xb7 bytes (0x004a5440-0x004a54f6).
// STUB: LEGORACERS2 0x004a5440
Quaternion* Quaternion::Decode(const PackedQuaternion* p_source)
{
	const LegoFloat componentScale = 0.001956947147846222f;
	m_x = p_source->m_fields.m_x * componentScale;
	m_y = p_source->m_fields.m_y * componentScale;
	LegoFloat w;

	m_z = componentScale * p_source->m_fields.m_z;
	LegoFloat squaredW = 1.0f - (m_z * m_z + (m_y * m_y + m_x * m_x));
	if (!(squaredW > 0.0f)) {
		w = 0.0f;
		m_w = w;
		Normalize();
		return this;
	}

	w = (LegoFloat) sqrt(squaredW);
	if (p_source->m_fields.m_negativeW != 0) {
		w = -w;
	}
	m_w = w;

	Normalize();
	return this;
}
