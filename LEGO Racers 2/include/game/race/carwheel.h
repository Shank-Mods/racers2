#ifndef LR2_CARWHEEL_H
#define LR2_CARWHEEL_H

#include "physics/dynamics/wheelobject.h"

// The skid mark and ice crack trails one racer wheel leaves (0x18 bytes at
// car wheel +0x2b0). The handles are the effect systems' trail indices, -1
// while no trail is open.
struct CarWheelSkid {
	CarWheelSkid(LegoFloat p_width, LegoFloat p_crackWidth, LegoFloat p_minimumSlip, LegoFloat p_fullSlip);
	LegoFloat GetSlipIntensity(LegoFloat p_slip);
	void UpdateSkidMark(const Vector3* p_position, const Vector3* p_normal, const LegoU32* p_color, LegoFloat p_slip);
	void EndSkidMark();
	void EndIceCrack();
	void UpdateIceCrack(const Vector3* p_position, const Vector3* p_normal);

	LegoS32 m_skidMark;      // 0x00
	LegoS32 m_iceCrack;      // 0x04
	LegoFloat m_crackWidth;  // 0x08
	LegoFloat m_width;       // 0x0c
	LegoFloat m_minimumSlip; // 0x10
	LegoFloat m_fullSlip;    // 0x14
};
DECOMP_SIZE_ASSERT(CarWheelSkid, 0x18);

// A racer's wheel ("Car x Wheel x", PS2 LegoCar wheel): a WheelObject whose
// suspension uses the racer's surface, grip and skid marks. LegoCar builds
// four of them with the WheelObject template layout.
struct CarWheel : WheelObject {
	void UpdateSpin(LegoFloat p_length, LegoFloat p_torque);
	Vector3 m_unk0x294;        // 0x294, added to the drawn offset
	Vector3 m_unk0x2a0;        // 0x2a0, subtracted from the drawn offset
	LegoS32 m_surfaceFrames;   // 0x2ac, frames left on a kind-100 surface
	CarWheelSkid m_skid;       // 0x2b0

	CarWheel(GameObjectTemplate* p_template);
};
DECOMP_SIZE_ASSERT(CarWheel, 0x2c8);
DECOMP_STATIC_ASSERT(offsetof(CarWheel, m_surfaceFrames) == 0x2ac);
DECOMP_STATIC_ASSERT(offsetof(CarWheel, m_skid) == 0x2b0);

LegoU32 __fastcall MoveCarWheel(GameObject* p_object, void*);
LegoU32 __fastcall ApplyCarWheelForces(GameObject* p_object, void*);

#endif // LR2_CARWHEEL_H
