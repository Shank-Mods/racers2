#include "decomp.h"
#include "frontend/foyer/controllertaskstate.h"
#include "game/objects/gamemanager.h"
#include "math/vector3.h"
#include "physics/dynamics/physicallifecycle.h"
#include "types.h"

// A cinematic camera (FoyerSceneAudioTarget). Its dispatch table extends the
// GameObject table by slot +0x50, which tests whether the camera can see a
// point (TestFoyerSceneTargetPosition: within sqrt(12000) units, at least
// sqrt(40) away, and in front of the camera).
struct CinematicCameraDispatch {
	GameObjectDispatchView m_object;
	LegoBool32(__fastcall* m_canSee)(GameObject*, void*, const Vector3*); // 0x50
};

struct CinematicCameraView : GameObject {
	Vector3 m_position; // 0x58
};
DECOMP_STATIC_ASSERT(offsetof(CinematicCameraView, m_position) == 0x58);

inline static LegoBool32 CinematicCameraCanSee(GameObject* p_camera, const Vector3* p_point)
{
	return ((const CinematicCameraDispatch*) p_camera->m_vtable)->m_canSee(p_camera, NULL, p_point);
}

inline static LegoFloat DistanceSquared(const Vector3& p_first, const Vector3& p_second)
{
	LegoFloat x = p_first.m_x - p_second.m_x;
	LegoFloat y = p_first.m_y - p_second.m_y;
	LegoFloat z = p_first.m_z - p_second.m_z;
	return x * x + y * y + z * z;
}

static LegoU32 __fastcall ClassifyControllerTaskTargetDistance(ControllerTaskState*, void*, LegoFloat);

// The nearest registered cinematic camera that can see the shot's racer now
// and, while the racer's body is active, where it will be in 1.5 seconds at
// its current velocity. Records the distance classes of both positions for
// the zoom curve. Distances are squared; 12000 is the cameras' squared range.
// STUB: LEGORACERS2 0x0045bdd0
GameObject* __fastcall FindControllerTaskCandidateTarget(ControllerTaskState* p_state, void*, ControllerTaskShot* p_shot)
{
	PhysicalLifecycleState* subject = p_shot->m_subject;
	LegoFloat bestDistance = 12000.0f;
	LegoFloat bestPredictedDistance = 12000.0f;
	GameObject* bestCamera = NULL;
	LegoS32 i;
	for (i = 0; i < p_state->m_cameraCount; ++i) {
		Vector3 position = *DecompThiscall(&subject->GetTransformDispatch()->m_position, subject);
		GameObject* camera = p_state->m_cameras[i];
		Vector3 predicted;
		LegoFloat distance;
		if (!CinematicCameraCanSee(camera, &position)) {
			continue;
		}
		predicted = position;
		if (DecompThiscall(&subject->GetTransformDispatch()->m_isActive, subject, 0)) {
			predicted.m_x += subject->m_linearVelocity.m_x * 1.5f;
			predicted.m_y += subject->m_linearVelocity.m_y * 1.5f;
			predicted.m_z += subject->m_linearVelocity.m_z * 1.5f;
			if (!CinematicCameraCanSee(camera, &predicted)) {
				continue;
			}
		}
		const Vector3& cameraPosition = ((CinematicCameraView*) camera)->m_position;
		distance = DistanceSquared(cameraPosition, position);
		if (distance < bestDistance) {
			bestDistance = distance;
			bestPredictedDistance = DistanceSquared(cameraPosition, predicted);
			bestCamera = camera;
		}
	}
	p_state->m_cameraDistanceClass =
		DecompThiscallFunction(&ClassifyControllerTaskTargetDistance, p_state, bestDistance);
	p_state->m_predictedDistanceClass =
		DecompThiscallFunction(&ClassifyControllerTaskTargetDistance, p_state, bestPredictedDistance);
	return bestCamera;
}

// 0 below 60% of the squared camera range, 1 below 85%, else 2.
// STUB: LEGORACERS2 0x0045c1d0
static LegoU32 __fastcall ClassifyControllerTaskTargetDistance(ControllerTaskState*, void*, LegoFloat p_distanceSquared)
{
	LegoFloat limit = 12000.0f;
	if (p_distanceSquared < limit * 0.6f) {
		return 0;
	}
	return p_distanceSquared >= limit * 0.85f ? 2 : 1;
}

// 0x0045d460 is GetScheduledActionContextValue (foyersceneactionhelpers.cpp).
