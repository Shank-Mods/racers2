#include "math/packedquaternion.h"

#include "math/floatround.h"
#include "math/quaternion.h"

// FUNCTION length: 0xb1 bytes (0x004a5380-0x004a5430).
// FUNCTION: LEGORACERS2 0x004a5380
PackedQuaternion* PackedQuaternion::Pack(const Quaternion* p_quaternion)
{
	m_fields.m_x = RoundFloatToInt(p_quaternion->m_x * 511.0f);
	m_fields.m_y = RoundFloatToInt(p_quaternion->m_y * 511.0f);
	m_fields.m_z = RoundFloatToInt(p_quaternion->m_z * 511.0f);
	m_fields.m_negativeW = p_quaternion->m_w < 0.0f;
	return this;
}
