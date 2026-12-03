#ifndef LEGORACERS2_QUATERNION_H
#define LEGORACERS2_QUATERNION_H

#include "decomp.h"
#include "math/vector3.h"
#include "types.h"

class PackedQuaternion;
class Matrix3;
class Vector3;

class Quaternion {
public:
	void SetQuaternionFromTwoVectors(const Vector3* p_from, const Vector3* p_to);
	LegoFloat m_x; // 0x00
	LegoFloat m_y; // 0x04
	LegoFloat m_z; // 0x08
	LegoFloat m_w; // 0x0c

	LegoFloat Normalize();
	Quaternion* MultiplyRight(const Quaternion* p_right);
	Quaternion* Decode(const PackedQuaternion* p_source);
	Quaternion* FromMatrix(const Matrix3* p_matrix);
	// Faces from p_origin towards p_target.
	void LookAt(const Vector3* p_target, const Vector3* p_origin, const Vector3* p_up, LegoU32 p_preserveSide);
	void FromDirection(const Vector3* p_direction, Vector3* p_up, LegoU32 p_preserveSide);
	void Interpolate(const Quaternion* p_first, const Quaternion* p_second, LegoFloat p_factor);
};

DECOMP_SIZE_ASSERT(Quaternion, 0x10);

// A quaternion built from four components: assigning one copies a
// temporary, as retail does (`q = QuaternionValue(0, 0, 0, 1)`).
class QuaternionValue : public Quaternion {
public:
	QuaternionValue(LegoFloat p_x, LegoFloat p_y, LegoFloat p_z, LegoFloat p_w)
	{
		m_x = p_x;
		m_y = p_y;
		m_z = p_z;
		m_w = p_w;
	}
	// Retail's Quaternion(const Vector&, float): vector part and scalar part.
	QuaternionValue(const Vector3& p_vector, LegoFloat p_w)
	{
#if LR2_MSVC_X86_TRICKS
		// Retail copies the vector part as a whole Vector (its quaternion
		// holds one); component stores change how VC6 lays out the temporaries.
		*(Vector3*) this = p_vector;
#else
		m_x = p_vector.m_x;
		m_y = p_vector.m_y;
		m_z = p_vector.m_z;
#endif
		m_w = p_w;
	}
};

#endif // LEGORACERS2_QUATERNION_H
