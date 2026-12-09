#include "math/vector3.h"

// FUNCTION: LEGORACERS2 0x00404100
Vector3* Vector3::SetValues(LegoFloat p_x, LegoFloat p_y, LegoFloat p_z)
{
	m_x = p_x;
	m_y = p_y;
	m_z = p_z;
	return this;
}

// FUNCTION: LEGORACERS2 0x00431ef0
LegoFloat Vector3::Dot(const Vector3* p_other) const
{
	return p_other->m_z * m_z + p_other->m_y * m_y + p_other->m_x * m_x;
}
