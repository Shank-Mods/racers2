#include "scene/camera/controllercamera.h"

#include "audio/reverb/reverbmanager.h"
#include "frontend/foyer/controllerfoyertaskmanager.h"
#include "game/controller/gamecontroller.h"
#include "game/modes/battlemanager.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/race/legoracer.h"
#include "game/session/gamecontrollersession.h"
#include "math/floatabs.h"
#include "physics/dynamics/physicallifecycle.h"

#include <math.h>

LegoU32 __fastcall GetControllerTaskActionStatus(void*, void*, LegoU32);

// Metres per second to miles per hour. Retail reads it from memory (defined
// after the camera update), so its products are not folded.
extern const LegoFloat g_cameraMilesPerHour;

template <class T>
static T& CameraField(void* p_object, LegoU32 p_offset)
{
	return *(T*) ((LegoU8*) p_object + p_offset);
}

static inline PhysicalLifecycleState* CameraTransform(GameObject* p_object)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58);
}

static inline const Vector3* CameraObjectPosition(GameObject* p_object)
{
	PhysicalLifecycleState* transform = CameraTransform(p_object);
	return DecompThiscall(&CameraTransform(p_object)->GetTransformDispatch()->m_position, transform);
}

static inline const Matrix3* CameraObjectRotation(GameObject* p_object)
{
	PhysicalLifecycleState* transform = CameraTransform(p_object);
	return DecompThiscall(&CameraTransform(p_object)->GetTransformDispatch()->m_rotation, transform);
}

// The object the camera follows (+0x1e8); retail reads it again at each use.
static inline GameObject* CameraSubject(void* p_controller)
{
	return CameraField<GameObject*>(p_controller, 0x1e8);
}

// The scene's environment flags (secondary manager +0x17c, +0x178).
static inline LegoU32 CameraEnvironmentFlags()
{
	return CameraField<LegoU32>(CameraField<void*>(g_gameController.m_secondaryManager, 0x17c), 0x178);
}

// The camera's offset from its target (+0x168).
static inline void SetCameraOffset(void* p_controller, const Vector3* p_position, const Vector3* p_target)
{
	Vector3* offset = &CameraField<Vector3>(p_controller, 0x168);
	*offset = *p_position;
	offset->m_x = offset->m_x - p_target->m_x;
	offset->m_y = offset->m_y - p_target->m_y;
	offset->m_z = offset->m_z - p_target->m_z;
}

// PS2 cLegoRacer::ProcessNormalRacerCamera.
// STUB: LEGORACERS2 0x00449750
LegoU32 __fastcall LegoRacerProcessNormalRacerCamera(
	void* p_controller,
	void*,
	GameObject* p_camera,
	LegoU32* p_updated,
	LegoFloat p_distance,
	LegoFloat p_height
)
{
	void* manager = GetControllerTaskManager();
	if (DecompThiscallFunction(&GetControllerTaskActionStatus, manager, CameraField<LegoU32>(p_controller, 0x58)) == 1) {
		return 0;
	}
	Vector3 position;
	Vector3 target;
	Vector3 up;
	if ((CameraEnvironmentFlags() & 0x400) != 0) {
		target = *CameraObjectPosition(CameraSubject(p_controller));
		LegoU32 overhead = ((ReverbManager*) g_gameController.m_reverbManager)->FindVolume(&target) == NULL &&
						   (CameraField<LegoU32>(p_controller, 0xd8) & 4) == 0;
		if (overhead != CameraField<LegoU32>(p_controller, 0x1bc)) {
			if (++CameraField<LegoS32>(p_controller, 0x1c0) >= 5) {
				CameraField<LegoU32>(p_controller, 0x1c0) = 0;
				CameraField<LegoU32>(p_controller, 0x1bc) = CameraField<LegoU32>(p_controller, 0x1bc) == 0;
				CameraField<LegoU32>(p_controller, 0xac) = 1;
			}
		}
		else if (CameraField<LegoS32>(p_controller, 0x1c0) > 0) {
			--CameraField<LegoS32>(p_controller, 0x1c0);
		}
		if (CameraField<LegoU32>(p_controller, 0x1bc) != 0) {
			up.m_x = -1.0f;
			up.m_y = up.m_z = 0.0f;
			if (g_gameControllerSession->m_mode != 4 && g_gameControllerSession->m_mode != 3) {
				LegoS32 mode = g_gameControllerSession->m_selectedMode;
				if (mode == 3) {
					up.m_x = 1.0f;
				}
				else if (mode == 1 || mode == 2 || mode == 4) {
					up.m_x = 0.0f;
					up.m_z = 1.0f;
				}
			}
			position = target;
			const Vector3* velocity = &CameraField<Vector3>(CameraSubject(p_controller), 0x118);
			p_distance = (LegoFloat) sqrt(velocity->Dot(velocity)) * g_cameraMilesPerHour * 0.4f + 24.0f;
			if (g_gameControllerSession->m_selectedMode == 2 && p_distance > 32.0f) {
				p_distance = 32.0f;
			}
			position.m_y += p_distance;
			DecompThiscallFunction(&SetGameObjectLookAt, p_camera, &position, &target, &up);
			const Matrix3* rotation = CameraObjectRotation(CameraSubject(p_controller));
			LegoFloat x = rotation->m_values[2][0] * p_distance * 0.5f;
			LegoFloat z = rotation->m_values[0][0] * p_distance * 0.6666600108146667f;
			if (g_gameControllerSession->m_unk0x00 == 1) {
				x *= 0.5f;
				z *= 0.5f;
			}
			if ((CameraField<LegoU32>(p_controller, 0xd8) & 0x100) == 0) {
				position.m_x -= x;
				position.m_z += z;
			}
			else {
				position.m_x += x;
				position.m_z -= z;
			}
			if (CameraField<LegoU32>(p_controller, 0xac) == 0) {
				Vector3* previous = &CameraField<Vector3>(p_controller, 0x180);
				position.m_x = position.m_x * 0.1f;
				position.m_y = position.m_y * 0.1f;
				position.m_z = position.m_z * 0.1f;
				previous->m_x = previous->m_x * 0.9f;
				previous->m_y = previous->m_y * 0.9f;
				previous->m_z = previous->m_z * 0.9f;
				position.m_x = position.m_x + previous->m_x;
				position.m_y = position.m_y + previous->m_y;
				position.m_z = position.m_z + previous->m_z;
			}
			else {
				CameraField<LegoU32>(p_controller, 0xac) = 0;
			}
			PhysicalLifecycleState* transform = CameraTransform(p_camera);
			DecompThiscallVoid(&CameraTransform(p_camera)->GetTransformDispatch()->m_setPosition, transform, &position);
			CameraField<Vector3>(p_controller, 0x180) = position;
			CameraField<Vector3>(p_controller, 0x180) = *CameraObjectPosition(p_camera);
			SetCameraOffset(p_controller, &position, &target);
			*p_updated = 1;
			return 1;
		}
	}
	if (g_gameControllerSession->m_unk0x00 == 1) {
		p_height *= 0.7f;
	}
	if ((g_gameController.m_state == 4 && CameraField<LegoS32>(g_gameController.m_raceManager, 0x58) < 2) ||
		(g_gameController.m_state == 5 &&
		 ((BattleManager*) g_gameController.m_battleManager)->m_state < BattleManager::e_stateFighting)) {
		p_distance *= 1.5f;
		p_height = 0.0f;
	}
	target = *CameraObjectPosition(CameraSubject(p_controller));
	const Matrix3* rotation = CameraObjectRotation(CameraSubject(p_controller));
	Vector3 forward;
	forward.m_x = rotation->m_values[0][2];
	forward.m_y = rotation->m_values[1][2];
	forward.m_z = rotation->m_values[2][2];
	Vector3 vertical;
	vertical.m_x = rotation->m_values[0][1];
	vertical.m_y = rotation->m_values[1][1];
	vertical.m_z = rotation->m_values[2][1];
	up.m_x = up.m_z = 0.0f;
	up.m_y = 1.0f;
	if ((CameraField<LegoU32>(p_controller, 0xd8) & 4) != 0) {
		LegoFloat blend = CameraField<LegoFloat>(p_controller, 0xfc);
		if (blend == 1.0f) {
			up = vertical;
		}
		else {
			up.m_x = vertical.m_x * blend + 0.0f;
			up.m_y = vertical.m_y * blend + (1.0f - blend);
			up.m_z = vertical.m_z * blend + 0.0f;
			up.Normalize();
		}
	}
	// The fallback (look along -z) is only for a forward axis equal to the up
	// vector, within 0.0001 in every component; any larger difference keeps
	// the car's forward axis (retail 0x00449c3a-0x00449c9e jumps to the keep
	// branch as soon as one difference is above the tolerance).
	if (!(AbsoluteFloat(up.m_x - forward.m_x) > 0.0001f) && !(AbsoluteFloat(up.m_y - forward.m_y) > 0.0001f) &&
		!(AbsoluteFloat(up.m_z - forward.m_z) > 0.0001f)) {
		forward.m_x = forward.m_y = 0.0f;
		forward.m_z = -1.0f;
	}
	else {
		CameraField<Vector3>(p_controller, 0x174) = forward;
	}
	target.m_x = up.m_x * 3.0f + target.m_x;
	target.m_y = up.m_y * 3.0f + target.m_y;
	target.m_z = up.m_z * 3.0f + target.m_z;
	LegoFloat height = p_distance * p_height * 0.5f;
	position.m_x = vertical.m_x * height + -p_distance * forward.m_x + target.m_x;
	position.m_y = vertical.m_y * height + -p_distance * forward.m_y + target.m_y;
	position.m_z = vertical.m_z * height + -p_distance * forward.m_z + target.m_z;
	Vector3 previous = CameraField<Vector3>(p_controller, 0x180);
	if (CameraField<LegoU32>(p_controller, 0xac) == 0) {
		const Vector3* velocity = &CameraField<Vector3>(CameraSubject(p_controller), 0x118);
		position.m_x = position.m_x - previous.m_x;
		position.m_y = position.m_y - previous.m_y;
		position.m_z = position.m_z - previous.m_z;
		LegoFloat factor = 0.04f;
		LegoFloat speed = forward.m_z * velocity->m_z + forward.m_y * velocity->m_y + forward.m_x * velocity->m_x;
		if (speed < 0.0f) {
			factor = speed * -0.01f;
			if (factor > 0.4f) {
				factor = 0.4f;
			}
			factor += 0.04f;
		}
		position.m_x = position.m_x * factor;
		position.m_y = position.m_y * factor;
		position.m_z = position.m_z * factor;
		position.m_x = previous.m_x + position.m_x;
		position.m_y = position.m_y + previous.m_y;
		position.m_z = position.m_z + previous.m_z;
		position.m_x = position.m_x - target.m_x;
		position.m_y = position.m_y - target.m_y;
		position.m_z = position.m_z - target.m_z;
		LegoFloat length =
			(LegoFloat) sqrt(position.m_x * position.m_x + position.m_y * position.m_y + position.m_z * position.m_z);
		LegoFloat limit = p_distance * 1.5f;
		if (length > limit) {
			LegoFloat scale = limit / length;
			position.m_x = position.m_x * scale;
			position.m_y = position.m_y * scale;
			position.m_z = position.m_z * scale;
		}
		position.m_x = position.m_x + target.m_x;
		position.m_y = position.m_y + target.m_y;
		position.m_z = position.m_z + target.m_z;
	}
	else {
		CameraField<LegoU32>(p_controller, 0xac) = 0;
	}
	DecompThiscallFunction(&SetGameObjectLookAt, p_camera, &position, &target, &up);
	CameraField<Vector3>(p_controller, 0x180) = *CameraObjectPosition(p_camera);
	if ((CameraField<LegoU32>(p_controller, 0xd8) & 0x100) != 0) {
		position.m_x = up.m_x * 3.0f + target.m_x;
		position.m_y = up.m_y * 3.0f + target.m_y;
		position.m_z = up.m_z * 3.0f + target.m_z;
		target.m_x -= forward.m_x * 10.0f;
		target.m_y -= forward.m_y * 10.0f;
		target.m_z -= forward.m_z * 10.0f;
		DecompThiscallFunction(&SetGameObjectLookAt, p_camera, &position, &target, &up);
	}
	LegoU32 flags = CameraEnvironmentFlags();
	if ((flags & 0x1000) != 0 && (flags & 0x400) == 0) {
		const Vector3* velocity = &CameraField<Vector3>(CameraSubject(p_controller), 0x118);
		LegoFloat speed =
			(LegoFloat) sqrt(velocity->m_x * velocity->m_x + velocity->m_y * velocity->m_y + velocity->m_z * velocity->m_z) *
			g_cameraMilesPerHour * 0.007692307699471712f;
		if (speed > 1.0f) {
			speed = 1.0f;
		}
		LegoFloat fieldOfView = CameraField<LegoFloat>(p_controller, 0x12c) * 0.75f + (speed * 50.0f + 90.0f) * 0.25f;
		CameraField<LegoFloat>(p_controller, 0x12c) = fieldOfView;
		CameraField<LegoFloat>(p_camera, 0x1a4) = fieldOfView;
	}
	else {
		CameraField<LegoFloat>(p_camera, 0x1a4) = 90.0f;
	}
	SetCameraOffset(p_controller, &position, &target);
	*p_updated = 1;
	return 1;
}

// GLOBAL: LEGORACERS2 0x0053189c
const LegoFloat g_cameraMilesPerHour = 2.237414598464966f;

// The control data the racer acts on: the player's, for a player (control 1
// or 3) or when p_forceLive is set, otherwise the AI's.
// STUB: LEGORACERS2 0x0044a4f0
const LegoU32* LegoRacer::GetCharacterControllerInput(LegoU32 p_forceLive)
{
	LegoU32 mode = m_control;
	return &CameraField<LegoU32>(this, p_forceLive != 0 || mode == 1 || mode == 3 ? 0xb0 : 0xc4);
}
