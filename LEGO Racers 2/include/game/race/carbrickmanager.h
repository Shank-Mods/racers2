#ifndef LR2_CARBRICKMANAGER_H
#define LR2_CARBRICKMANAGER_H

#include "game/objects/gamemanager.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "physics/dynamics/physicallifecycle.h"

struct LegoCar;
struct CarBrickManager;

// One brick of a car's build (0x14 bytes, in the car configuration after a
// 0x24-byte header whose first word is the brick count). The last record
// is the chassis.
struct CarBrickRecord {
	Vector3 m_offset;      // 0x00, position on the car
	LegoS32 m_brickId;     // 0x0c, brick pool entry
	LegoS32 m_orientation; // 0x10, quarter turns about the vertical axis
};
DECOMP_SIZE_ASSERT(CarBrickRecord, 0x14);

struct CarBrickConfiguration {
	LegoS32 m_count;                  // 0x00
	undefined m_unk0x04[0x24 - 0x04]; // 0x04
	CarBrickRecord m_records[1];      // 0x24, m_count records
};

// A brick on a car ("LegoBrick%d", 0x1c0 bytes): a physical model object
// that follows the car while attached, flies in when the pits add it and
// tumbles off and fades when knocked loose. Object table 0x0053150c,
// physical-state table 0x005314bc.
struct CarBrick : GameObject {
	PhysicalLifecycleState m_physical; // 0x058
	LegoFloat m_modelFade;             // 0x180
	LegoU32 m_modelUnk0x184;           // 0x184
	LegoU32 m_modelUnk0x188;           // 0x188
	CarBrickManager* m_manager;        // 0x18c, template +0xf0
	const CarBrickRecord* m_record;    // 0x190, template +0xf4
	Vector3 m_pendingForce;            // 0x194
	Vector3 m_pendingVelocity;         // 0x1a0
	LegoU32 m_pendingFlags;            // 0x1ac; 1 = force, 2 = velocity
	LegoU32 m_state;                   // 0x1b0, CarBrickState
	LegoFloat m_offTime;               // 0x1b4, seconds since knocked off
	LegoFloat m_attachTime;            // 0x1b8, flight time left when added
	LegoU32 m_unk0x1bc;                // 0x1bc

	CarBrick(GameObjectTemplate* p_template); // 0x0043f870
	const Quaternion* GetOrientation(); // 0x00440070
	void ClearPendingMotion();          // 0x0043ffe0
};
DECOMP_SIZE_ASSERT(CarBrick, 0x1c0);
DECOMP_STATIC_ASSERT(offsetof(CarBrick, m_manager) == 0x18c);
DECOMP_STATIC_ASSERT(offsetof(CarBrick, m_state) == 0x1b0);

enum CarBrickState {
	c_carBrickAttached = 1,  // on the car and drawn with it
	c_carBrickFlyingIn = 2,  // being added; attaches when m_attachTime runs out
	c_carBrickKnockedOff = 4, // loose and moving on its own
	c_carBrickGone = 8,      // faded out
	c_carBrickRecycled = 0x10 // pushed out of the loose-brick ring; fade now
};

// A car's bricks (PS2 cCarBrickManager, 0x78 bytes, LegoCar +0x298, type
// 0xa00, object table 0x00531460). Setup makes one CarBrick per brick and
// puts the chassis model on the car itself, then creates the car's
// CarShellManager. The update lands the bricks that the pits are adding.
struct CarBrickManager : GameObject {
	LegoCar* m_car;                             // 0x58, template +0x38
	const CarBrickConfiguration* m_configuration; // 0x5c, template +0x34
	LegoS32 m_brickCount;                       // 0x60, bricks without the chassis
	CarBrick** m_bricks;                        // 0x64
	void* m_savedCarModel;                      // 0x68, the car binding's model before setup
	LegoU32 m_unk0x6c;                          // 0x6c
	LegoS32 m_attachedCount;                    // 0x70
	LegoU32 m_unk0x74;                          // 0x74

	CarBrickManager(GameObjectTemplate* p_template); // 0x0043eb40
	void DetachAllBricks(LegoFloat p_unused);        // 0x0043f4a0
	LegoBool32 DetachFirstBrick(LegoFloat p_unused); // 0x0043f4e0
	LegoBool32 ReattachLastBrick(LegoFloat p_time);  // 0x0043f520
	void DetachBrick(LegoS32 p_index, LegoFloat p_unused); // 0x0043f560
	void AttachBrick(LegoS32 p_index, LegoFloat p_time);   // 0x0043f710
};
DECOMP_SIZE_ASSERT(CarBrickManager, 0x78);

// Construction template of the brick manager (LegoCar setup fills it).
struct CarBrickManagerTemplate {
	GameObjectTemplate m_base;                    // 0x00
	const CarBrickConfiguration* m_configuration; // 0x34
	LegoCar* m_car;                               // 0x38
};
DECOMP_SIZE_ASSERT(CarBrickManagerTemplate, 0x3c);

#endif // LR2_CARBRICKMANAGER_H
