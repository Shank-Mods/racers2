#ifndef LEGORACERS2_PACKEDQUATERNION_H
#define LEGORACERS2_PACKEDQUATERNION_H

#include "decomp.h"
#include "types.h"

class Quaternion;

// A unit quaternion in 32 bits: x, y and z as signed 10-bit multiples of
// 1/511 and the sign of w (w itself is rebuilt from the other three).
class PackedQuaternion {
public:
	union {
		LegoU32 m_bits;
		struct {
			LegoS32 m_x : 10;
			LegoS32 m_y : 10;
			LegoS32 m_z : 10;
			LegoU32 m_negativeW : 2;
		} m_fields;
	};

	PackedQuaternion* Pack(const Quaternion* p_quaternion);
};

#endif // LEGORACERS2_PACKEDQUATERNION_H
