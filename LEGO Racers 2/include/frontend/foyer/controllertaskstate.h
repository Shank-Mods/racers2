#ifndef LR2_CONTROLLERTASKSTATE_H
#define LR2_CONTROLLERTASKSTATE_H

#include "decomp.h"
#include "scene/scripts/foyerscenescheduledaction.h"
#include "types.h"

#include <stddef.h>

struct GameObject;
struct PhysicalLifecycleState;

// The cinematic director's ("TV camera") state, allocated by the controller
// task manager (0xc20 bytes, manager +0x58). PS2 name: CinematicDirector.
//
// Every race frame the source fills m_shots with one candidate shot per racer
// (PrepareControllerTaskSource), they are sorted by priority, and the first
// one for which a cinematic camera can see the racer becomes the running shot
// of the viewport (copied into FoyerSceneScheduledAction + 0x1c).

// Shot kinds; the value is the scheduled action's callback index.
enum ControllerTaskShotKind {
	c_shotUndecided = 0, // cinematic camera not classified yet
	c_shotFixedCamera = 2, // stands at the cinematic camera, looks at the car
	c_shotChaseCamera = 4, // behind the car (bumper view when occluded)
	c_shotSplineCamera = 8 // rides the camera's "cine_spline<n>"
};

// One candidate shot: 23 words, the layout of FoyerSceneScheduledAction from
// its +0x1c (callback index) to +0x78.
struct ControllerTaskShot {
	LegoU32 m_kind;     // 0x00, ControllerTaskShotKind
	LegoS32 m_priority; // 0x04, GetControllerTaskTypeForTarget; 8 = viewport's own racer
	LegoU32 m_zoomCurve; // 0x08, field-of-view callback (0 = undecided)
	undefined m_unk0x0c[0x14 - 0x0c];
	PhysicalLifecycleState* m_rotationSource; // 0x14
	LegoU32 m_state;                          // 0x18, 10 by default
	undefined m_unk0x1c[0x34 - 0x1c];
	PhysicalLifecycleState* m_subject; // 0x34, the racer's mobile body (mobile + 0x58)
	undefined m_unk0x38[0x48 - 0x38];
	void* m_cameraPath; // 0x48, the camera's spline context when it has one
	undefined m_unk0x4c[0x50 - 0x4c];
	GameObject* m_camera;  // 0x50, the cinematic camera (FoyerSceneAudioTarget)
	LegoFloat m_startTime; // 0x54, earliest switch to another shot
	LegoFloat m_endTime;   // 0x58
};
DECOMP_SIZE_ASSERT(ControllerTaskShot, 0x5c);
DECOMP_STATIC_ASSERT(offsetof(ControllerTaskShot, m_subject) == 0x34);
DECOMP_STATIC_ASSERT(offsetof(ControllerTaskShot, m_camera) == 0x50);

struct ControllerTaskSource;

struct ControllerTaskState {
	ControllerTaskSource* m_source;              // 0x000
	FoyerSceneScheduledAction m_viewports[4];    // 0x004, status word first
	LegoS32 m_viewportCount;                     // 0x404
	GameObject* m_cameras[64];                   // 0x408, registered cinematic cameras
	LegoS32 m_cameraCount;                       // 0x508
	undefined m_unk0x50c[0x610 - 0x50c];
	ControllerTaskShot m_shots[16];              // 0x610
	ControllerTaskShot* m_sortedShots[16];       // 0xbd0, highest priority first
	LegoS32 m_shotCount;                         // 0xc10
	LegoU32 m_shotRunning;                       // 0xc14, the current shot is past its start time
	LegoU32 m_cameraDistanceClass;               // 0xc18, 0 near, 1 mid, 2 far
	LegoU32 m_predictedDistanceClass;            // 0xc1c, same for the position 1.5 s ahead
};
DECOMP_SIZE_ASSERT(ControllerTaskState, 0xc20);
DECOMP_STATIC_ASSERT(offsetof(ControllerTaskState, m_viewportCount) == 0x404);
DECOMP_STATIC_ASSERT(offsetof(ControllerTaskState, m_cameraCount) == 0x508);
DECOMP_STATIC_ASSERT(offsetof(ControllerTaskState, m_shots) == 0x610);
DECOMP_STATIC_ASSERT(offsetof(ControllerTaskState, m_sortedShots) == 0xbd0);
DECOMP_STATIC_ASSERT(offsetof(ControllerTaskState, m_shotRunning) == 0xc14);

// The running shot of a viewport lives inside its scheduled action.
inline ControllerTaskShot* GetViewportShot(FoyerSceneScheduledAction* p_viewport)
{
	return (ControllerTaskShot*) ((LegoU8*) p_viewport + 0x1c);
}

GameObject* __fastcall FindControllerTaskCandidateTarget(ControllerTaskState*, void*, ControllerTaskShot*);

#endif // LR2_CONTROLLERTASKSTATE_H
