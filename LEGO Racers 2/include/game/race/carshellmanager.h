#ifndef LR2_CARSHELLMANAGER_H
#define LR2_CARSHELLMANAGER_H

#include "math/vector3.h"

class CollisionProxy;
struct CarBrick;
struct LegoCar;

// The car's combined collision shape (PS2 cCarShellManager, 0x34 bytes, held
// at LegoCar +0x29c). It keeps one proxy per brick plus the chassis's own
// shell, merges them into one collision resource that the car's proxy uses,
// and the radius of that shape. CarBrickManager creates it in its setup and
// adds and removes bricks as they come and go.
struct CarShellManager {
	CarShellManager();                                       // 0x004451b0
	~CarShellManager();                                      // 0x004451e0
	void CheckInitialised();                                 // 0x00445210
	void CreateBrickProxies(CarBrick** p_bricks, LegoS32 p_count); // 0x00445240
	void FreeBrickProxies();                                 // 0x004452e0
	void Initialise(LegoCar* p_car);                         // 0x004452f0
	void ShutDown();                                         // 0x004453f0
	void RemoveBrick(LegoS32 p_index);                       // 0x00445450
	void AddBrick(LegoS32 p_index, CarBrick* p_brick);       // 0x004454b0
	void UpdateRadius();                                     // 0x00445560

	LegoS32 m_count;                 // 0x00, bricks plus one
	CollisionProxy** m_proxies;      // 0x04, the last entry is m_shellProxy
	CollisionProxy* m_carProxy;      // 0x08, the car's own proxy
	void* m_chassisCollision;        // 0x0c, the chassis model's collision data
	CollisionProxy* m_shellProxy;    // 0x10
	void* m_resource;                // 0x14, the merged collision resource
	Vector3 m_minimum;               // 0x18, (-2, 0, -2)
	Vector3 m_maximum;               // 0x24, (2, 3, 2)
	LegoFloat m_radius;              // 0x30
};
DECOMP_SIZE_ASSERT(CarShellManager, 0x34);

#endif // LR2_CARSHELLMANAGER_H
