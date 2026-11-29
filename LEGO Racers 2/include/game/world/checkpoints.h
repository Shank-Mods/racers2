#ifndef LR2_CHECKPOINTS_H
#define LR2_CHECKPOINTS_H

#include "game/objects/gamemanager.h"
#include "math/vector3.h"

// The race progress objects shared with the race manager. The gate and the
// lap timer manager stay local to game/world/checkpoints.cpp.

struct CheckPoint;
struct LapTimer;

// A racer's progress as tracked by the supervisor. Every racer keeps a
// pointer to its record at +0x120.
struct CheckPointRacer {
	GameObject* m_racer;            // 0x00
	Vector3 m_position;             // 0x04, the racer's position last frame
	LegoS32 m_checkPoint;           // 0x10, last gate crossed (0 before the start)
	LegoS32 m_nextCheckPoint;       // 0x14, the nearest following gate
	LegoFloat m_nextDistance;       // 0x18
	Vector3 m_toNext;               // 0x1c, racer to that gate's centre
	LegoBool32 m_toNextNormalized;  // 0x28
	LegoS32 m_lap;                  // 0x2c, 0 before the start line
	LegoS32 m_lapLimit;             // 0x30
	LegoFloat m_progress;           // 0x34, 0..1 around the lap
	LegoU32 m_events;               // 0x38, this frame: 1 gate, 2 start, 4 lap, 8 best lap
	LegoS32 m_place;                // 0x3c, 1-based
	LapTimer* m_timer;              // 0x40

	CheckPointRacer* Construct(GameObject* p_racer, LegoS32 p_checkPoint);
	Vector3* GetDirectionToNext();
	void Reset();
	void CompleteLap(LegoS32 p_lapCount, LegoBool32 p_endless);
};
DECOMP_SIZE_ASSERT(CheckPointRacer, 0x44);

// "cCheckPointSupervisor" (PS2 CheckPointSupervisor): counts laps, progress
// and places for every racer crossing its gates. The race manager keeps it
// at +0x64.
struct CheckPointSupervisor : GameObject {
	CheckPointSupervisor(GameObjectTemplate* p_template);
	~CheckPointSupervisor();

	GameObject* m_lapTimers;        // 0x058, the "Lap Timer Manager"
	LegoBool32 m_restart;           // 0x05c, skips one update's gate tests
	LegoS32 m_lapCount;             // 0x060, written by the game controller
	LegoBool32 m_endless;           // 0x064, written by the game controller (mode 5)
	LegoS32 m_checkPointCount;      // 0x068, record +0x38
	CheckPoint* m_checkPoints[50];  // 0x06c, by index - 1
	LegoS32 m_startCheckPoint;      // 0x134, record +0x34
	LegoS32 m_racerCount;           // 0x138
	LegoS32 m_placedRacerCount;     // 0x13c
	CheckPointRacer m_racers[8];    // 0x140
	LegoS32 m_finishedCount;        // 0x360
	LegoU32 m_unk0x364;             // 0x364

	CheckPoint* GetCheckPoint(LegoS32 p_index) { return m_checkPoints[p_index - 1]; }
	void Restart();
	void RegisterCheckPoint(CheckPoint* p_checkPoint);
	CheckPointRacer* AddRacer(GameObject* p_racer, LegoBool32 p_placed);
	void ChangeRacer(GameObject* p_racer, GameObject* p_replacement);
	void StopTimers();
	void StartTimers();
	LegoFloat ComputeProgress(LegoS32 p_current, LegoS32 p_next, LegoFloat p_distance, LegoBool32 p_crossed);
	void DrawDebug();
};
DECOMP_SIZE_ASSERT(CheckPointSupervisor, 0x368);
DECOMP_STATIC_ASSERT(offsetof(CheckPointSupervisor, m_lapCount) == 0x60);
DECOMP_STATIC_ASSERT(offsetof(CheckPointSupervisor, m_startCheckPoint) == 0x134);
DECOMP_STATIC_ASSERT(offsetof(CheckPointSupervisor, m_racers) == 0x140);

// "Lap Timer": one racer's race, lap and best times.
struct LapTimer : GameObject {
	LapTimer(GameObjectTemplate* p_template);
	~LapTimer();

	LegoBool32 m_paused;     // 0x58
	LegoFloat m_raceSeconds; // 0x5c, whole seconds
	LegoFloat m_raceFraction; // 0x60
	LegoFloat m_lapSeconds;  // 0x64, whole seconds
	LegoFloat m_lapFraction; // 0x68
	LegoFloat m_lastLap;     // 0x6c
	LegoU32 m_unk0x70;       // 0x70
	LegoS32 m_lapCapacity;   // 0x74
	LegoS32 m_lapTimeCount;  // 0x78
	LegoFloat* m_lapTimes;   // 0x7c
	LegoS32 m_bestCapacity;  // 0x80
	LegoS32 m_bestCount;     // 0x84
	LegoFloat* m_bestTimes;  // 0x88, ascending

	LegoBool32 CompleteLap();
};
DECOMP_SIZE_ASSERT(LapTimer, 0x8c);

#endif
