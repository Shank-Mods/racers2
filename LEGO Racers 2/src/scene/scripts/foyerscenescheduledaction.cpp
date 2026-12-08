#include "scene/scripts/foyerscenescheduledaction.h"

#include "frontend/foyer/controllerfoyertaskmanager.h"
#include "game/objects/gameobjectrenderprep.h"
#include "scene/scripts/foyersceneactionhelpers.h"

#include <math.h>

typedef LegoU32(__fastcall* FoyerSceneActionCallback)(FoyerSceneScheduledAction*, void*, LegoFloat);
typedef LegoFloat(__fastcall* FoyerSceneProgressCallback)(FoyerSceneScheduledAction*, void*, LegoFloat);

LegoU32 __fastcall ApplySceneTargetOffset(FoyerSceneScheduledAction*, void*, LegoFloat);
LegoU32 __fastcall InterpolateSceneTargetOffset(FoyerSceneScheduledAction*, void*, LegoFloat);
LegoU32 __fastcall ApplyTimedSceneTargetOffset(FoyerSceneScheduledAction*, void*, LegoFloat);
LegoU32 __fastcall UpdateSceneTargetDistance(FoyerSceneScheduledAction*, void*, LegoFloat);
LegoU32 __fastcall UpdateSceneTargetDistanceFromSource(FoyerSceneScheduledAction*, void*, LegoFloat);
LegoU32 __fastcall InterpolateSceneTargetPosition(FoyerSceneScheduledAction*, void*, LegoFloat);
LegoU32 __fastcall ApplyTimedSceneTargetPosition(FoyerSceneScheduledAction*, void*, LegoFloat);
LegoU32 __fastcall ComposeSceneTargetRotation(FoyerSceneScheduledAction*, void*, LegoFloat);
LegoU32 __fastcall GetFinalSceneActionState(FoyerSceneScheduledAction*, void*, LegoFloat);

LegoFloat __stdcall InputZeroAxis(LegoU32);
LegoFloat __fastcall ProgressCurrentValue(FoyerSceneScheduledAction*, void*, LegoFloat);
LegoFloat __fastcall ProgressEaseIn(FoyerSceneScheduledAction*, void*, LegoFloat);
LegoFloat __fastcall ProgressEaseOut(FoyerSceneScheduledAction*, void*, LegoFloat);
LegoFloat __fastcall ProgressEaseInOut(FoyerSceneScheduledAction*, void*, LegoFloat);
LegoFloat __fastcall ProgressEaseOutIn(FoyerSceneScheduledAction*, void*, LegoFloat);
LegoFloat __fastcall ProgressElapsed(FoyerSceneScheduledAction*, void*, LegoFloat);
LegoFloat __fastcall ProgressAngle(FoyerSceneScheduledAction*, void*, LegoFloat);
LegoFloat __fastcall ProgressScaledAngle(FoyerSceneScheduledAction*, void*, LegoFloat);

// The main 16-entry dispatch view overlaps the nine-entry progress view at
// 0x532530 (indexed by the "$zoom" mode, DEFAULT_SIZE 7 and CUSTOM_SIZE 8).
// One backing array preserves the shared pointer storage.
// Retail callback pointer table: 0x00532508; all 19 slots are verified.
extern const FoyerSceneActionCallback g_foyerSceneActionCallbacks[19] = {
	(FoyerSceneActionCallback) &GetFinalSceneActionState,
	&ApplySceneTargetOffset,
	&InterpolateSceneTargetOffset,
	&ApplyTimedSceneTargetOffset,
	&UpdateSceneTargetDistance,
	&UpdateSceneTargetDistanceFromSource,
	&InterpolateSceneTargetPosition,
	(FoyerSceneActionCallback) &GetFinalSceneActionState,
	&ApplyTimedSceneTargetPosition,
	&ComposeSceneTargetRotation,
	(FoyerSceneActionCallback) &InputZeroAxis,
	(FoyerSceneActionCallback) &ProgressCurrentValue,
	(FoyerSceneActionCallback) &ProgressEaseIn,
	(FoyerSceneActionCallback) &ProgressEaseOut,
	(FoyerSceneActionCallback) &ProgressEaseInOut,
	(FoyerSceneActionCallback) &ProgressEaseOutIn,
	(FoyerSceneActionCallback) &ProgressElapsed,
	(FoyerSceneActionCallback) &ProgressAngle,
	(FoyerSceneActionCallback) &ProgressScaledAngle,
};

// STUB: LEGORACERS2 0x0045cab0
LegoU32 FoyerSceneScheduledAction::Dispatch(LegoFloat p_elapsed)
{
	return g_foyerSceneActionCallbacks[m_callbackIndex](this, NULL, p_elapsed * m_callbackScale);
}

// STUB: LEGORACERS2 0x0045cb70
void __fastcall UpdateFoyerSceneScheduledActionProgress(FoyerSceneScheduledAction* p_action, void*, LegoFloat p_value)
{
	// Every zoom mode (0-8) has a curve; retail does not check the index.
	LegoFloat output = ((FoyerSceneProgressCallback*) &g_foyerSceneActionCallbacks[10]
	)[p_action->m_interpolationIndex](p_action, NULL, p_value);
	if (output < 20.0f) {
		output = 20.0f;
	}
	else if (output > 100.0f) {
		output = 100.0f;
	}
	if (p_action->m_firstUpdate == 0) {
		output = (output - p_action->m_startValue) * 0.01f + p_action->m_startValue;
	}
	p_action->m_startValue = output;
	*(LegoFloat*) ((LegoU8*) p_action->m_owner + 0x1a4) = output;
}

// Retail 0x0045cbe0 is byte-identical to InputZeroAxis at 0x004aeff0.
// Both ignore their inputs and return float zero with RET 4.

// FUNCTION: LEGORACERS2 0x0045cbf0
LegoFloat __fastcall ProgressCurrentValue(FoyerSceneScheduledAction* p_action, void*, LegoFloat)
{
	return p_action->m_output;
}

// STUB: LEGORACERS2 0x0045cc00
LegoFloat __fastcall ProgressEaseIn(FoyerSceneScheduledAction* p_action, void*, LegoFloat p_argument)
{
	LegoFloat phase;
	if (p_action->m_elapsed <= p_action->m_endThreshold) {
		phase = p_action->m_inverseEndDuration * p_action->m_elapsed;
	}
	else {
		phase = 1.0f;
	}
	return (20.0f - 14.0f * phase) * atanf(p_action->m_referenceDistance / p_argument) * (180.0f / 3.1415927410125732f);
}

// STUB: LEGORACERS2 0x0045cc50
LegoFloat __fastcall ProgressEaseOut(FoyerSceneScheduledAction* p_action, void*, LegoFloat p_argument)
{
	LegoFloat phase;
	if (p_action->m_elapsed <= p_action->m_startTime) {
		phase = p_action->m_inverseStartDuration * p_action->m_elapsed;
	}
	else {
		phase = 1.0f;
	}
	return (20.0f - 14.0f * phase) * atanf(p_action->m_referenceDistance / p_argument) * (180.0f / 3.1415927410125732f);
}

// STUB: LEGORACERS2 0x0045cca0
LegoFloat __fastcall ProgressEaseInOut(FoyerSceneScheduledAction* p_action, void*, LegoFloat p_argument)
{
	LegoFloat phase;
	if (p_action->m_endThreshold <= p_action->m_elapsed) {
		if (p_action->m_startTime <= p_action->m_elapsed) {
			phase = 0.0f;
		}
		else {
			phase = (p_action->m_startTime - p_action->m_elapsed) * p_action->m_inverseEndDuration;
		}
	}
	else {
		phase = 1.0f;
	}
	return (20.0f - 14.0f * phase) * atanf(p_action->m_referenceDistance / p_argument) * (180.0f / 3.1415927410125732f);
}

// STUB: LEGORACERS2 0x0045cd10
LegoFloat __fastcall ProgressEaseOutIn(FoyerSceneScheduledAction* p_action, void*, LegoFloat p_argument)
{
	LegoFloat phase;
	if (p_action->m_startTime <= p_action->m_elapsed) {
		phase = 0.0f;
	}
	else {
		phase = (p_action->m_startTime - p_action->m_elapsed) * p_action->m_inverseStartDuration;
	}
	return (20.0f - 14.0f * phase) * atanf(p_action->m_referenceDistance / p_argument) * (180.0f / 3.1415927410125732f);
}

// FUNCTION: LEGORACERS2 0x0045cd60
LegoFloat __fastcall ProgressAngle(FoyerSceneScheduledAction* p_action, void*, LegoFloat p_argument)
{
	return atanf(p_action->m_referenceDistance / p_argument) * (180.0f / g_pi) * 6.0f;
}

// "$zoom CUSTOM_SIZE <value>": the angle the followed body fills, times the
// script's value (DEFAULT_SIZE uses 6).
// FUNCTION: LEGORACERS2 0x0045cd90
LegoFloat __fastcall ProgressScaledAngle(FoyerSceneScheduledAction* p_action, void*, LegoFloat p_argument)
{
	return atanf(p_action->m_referenceDistance / p_argument) * (180.0f / g_pi) * p_action->m_valueAt0x28;
}

// FUNCTION: LEGORACERS2 0x0045cdb0
LegoFloat __fastcall ProgressElapsed(FoyerSceneScheduledAction* p_action, void*, LegoFloat)
{
	return p_action->m_valueAt0x28;
}

// STUB: LEGORACERS2 0x0045cdc0
LegoU32 __fastcall ApplySceneTargetOffset(FoyerSceneScheduledAction* p_action, void*, LegoFloat p_elapsed)
{
	Vector3 up = {0.0f, 1.0f, 0.0f};
	Vector3* targetPosition = (Vector3*) ((LegoU8*) p_action->m_sceneTarget + 0x58);
	Vector3* lookAtPosition = (Vector3*) ((LegoU8*) p_action->m_sceneTarget + 0x70);
	DecompThiscallFunction(&SetGameObjectLookAt, p_action->m_owner, targetPosition, lookAtPosition, &up);
	*(LegoFloat*) ((LegoU8*) p_action->m_owner + 0x1a4) = p_action->m_output;
	return DecompThiscallFunction(&UpdateScheduledActionState, p_action, p_elapsed);
}

// STUB: LEGORACERS2 0x0045ce20
LegoU32 __fastcall InterpolateSceneTargetOffset(FoyerSceneScheduledAction* p_action, void*, LegoFloat p_elapsed)
{
	DecompThiscallFunctionVoid(&UpdateScheduledActionTarget, p_action, p_elapsed);
	Vector3 up = {0.0f, 1.0f, 0.0f};
	Vector3* targetPosition = (Vector3*) ((LegoU8*) p_action->m_sceneTarget + 0x58);
	DecompThiscallFunction(
		&SetGameObjectLookAt,
		p_action->m_owner,
		targetPosition,
		(Vector3*) ((LegoU8*) p_action + 0xac),
		&up
	);
	Vector3 delta = *(Vector3*) ((LegoU8*) p_action + 0xac);
	delta.m_x -= targetPosition->m_x;
	delta.m_y -= targetPosition->m_y;
	delta.m_z -= targetPosition->m_z;
	DecompThiscallFunctionVoid(
		&UpdateFoyerSceneScheduledActionProgress,
		p_action,
		sqrtf(delta.m_x * delta.m_x + delta.m_y * delta.m_y + delta.m_z * delta.m_z)
	);
	return DecompThiscallFunction(&UpdateScheduledActionState, p_action, p_elapsed);
}

// STUB: LEGORACERS2 0x0045ced0
LegoU32 __fastcall ApplyTimedSceneTargetOffset(FoyerSceneScheduledAction* p_action, void*, LegoFloat p_elapsed)
{
	Vector3 target = *(Vector3*) ((LegoU8*) p_action->m_sceneTarget + 0x58);
	Vector3* direction =
		UpdateScheduledPathPoint(p_action->m_source, NULL, p_action->m_phaseScale * p_action->m_elapsed);
	Vector3 up = {0.0f, 1.0f, 0.0f};
	DecompThiscallFunction(&SetGameObjectLookAt, p_action->m_owner, &target, direction, &up);
	*(LegoFloat*) ((LegoU8*) p_action->m_owner + 0x1a4) = p_action->m_output;
	return DecompThiscallFunction(&UpdateScheduledActionState, p_action, p_elapsed);
}

// STUB: LEGORACERS2 0x0045cf70
LegoU32 __fastcall UpdateSceneTargetDistance(FoyerSceneScheduledAction* p_action, void*, LegoFloat p_elapsed)
{
	Vector3 targetPosition;
	Vector3 up = {0.0f, 1.0f, 0.0f};
	if (p_action->m_state == 8) {
		DecompThiscallFunctionVoid(&UpdateScheduledActionFinalCamera, p_action);
		return DecompThiscallFunction(&UpdateScheduledActionState, p_action, p_elapsed);
	}
	UpdateScheduledActionTarget(p_action, NULL, p_elapsed);
	DecompThiscallFunctionVoid(&UpdateScheduledActionRotation, p_action, &targetPosition, p_elapsed);
	void* taskManager = GetControllerTaskManager();
	LegoU8* taskState = *(LegoU8**) ((LegoU8*) taskManager + 0x58);
	LegoU32 taskStateId = *(LegoU32*) (taskState + 4);
	if (taskStateId == 1) {
		if (DecompThiscallFunction(&IsScheduledActionOccluded, p_action, &targetPosition) != 0) {
			p_action->m_state = 8;
			p_action->m_firstUpdate = 1;
			p_action->m_endTime += 2.0f;
			DecompThiscallFunctionVoid(&UpdateScheduledActionFinalCamera, p_action);
			return DecompThiscallFunction(&UpdateScheduledActionState, p_action, p_elapsed);
		}
	}
	DecompThiscallFunction(
		&SetGameObjectLookAt,
		p_action->m_owner,
		&targetPosition,
		(Vector3*) ((LegoU8*) p_action + 0xac),
		&up
	);
	Vector3 delta = targetPosition;
	Vector3* offset = (Vector3*) ((LegoU8*) p_action + 0xac);
	delta.m_x -= offset->m_x;
	delta.m_y -= offset->m_y;
	delta.m_z -= offset->m_z;
	DecompThiscallFunctionVoid(
		&UpdateFoyerSceneScheduledActionProgress,
		p_action,
		sqrtf(delta.m_x * delta.m_x + delta.m_y * delta.m_y + delta.m_z * delta.m_z)
	);
	return DecompThiscallFunction(&UpdateScheduledActionState, p_action, p_elapsed);
}

// STUB: LEGORACERS2 0x0045d0a0
LegoU32 __fastcall UpdateSceneTargetDistanceFromSource(FoyerSceneScheduledAction* p_action, void*, LegoFloat p_elapsed)
{
	Vector3 sourcePosition;
	Vector3 targetPosition;
	Vector3 up = {0.0f, 1.0f, 0.0f};
	DecompThiscallFunctionVoid(&UpdateScheduledActionTarget, p_action, p_elapsed);
	UpdateScheduledActionRotation(p_action, NULL, &sourcePosition, p_elapsed);
	DecompThiscallFunction(
		&SetGameObjectLookAt,
		p_action->m_owner,
		&sourcePosition,
		(Vector3*) ((LegoU8*) p_action + 0xac),
		&up
	);
	targetPosition = *(Vector3*) ((LegoU8*) p_action + 0xac);
	targetPosition.m_x -= sourcePosition.m_x;
	targetPosition.m_y -= sourcePosition.m_y;
	targetPosition.m_z -= sourcePosition.m_z;
	DecompThiscallFunctionVoid(
		&UpdateFoyerSceneScheduledActionProgress,
		p_action,
		sqrtf(
			targetPosition.m_x * targetPosition.m_x + targetPosition.m_y * targetPosition.m_y +
			targetPosition.m_z * targetPosition.m_z
		)
	);
	return DecompThiscallFunction(&UpdateScheduledActionState, p_action, p_elapsed);
}

// STUB: LEGORACERS2 0x0045d160
LegoU32 __fastcall InterpolateSceneTargetPosition(FoyerSceneScheduledAction* p_action, void*, LegoFloat p_elapsed)
{
	void* targetTransform = *(void**) ((LegoU8*) p_action + 0x30);
	void** targetVtable = *(void***) targetTransform;
	Vector3 origin =
		*(Vector3*) ((const Vector3*(__fastcall*) (void*, void*) ) targetVtable[0x14 / 4])(targetTransform, NULL);
	Vector3 pointOnPath =
		*UpdateScheduledPathPoint(p_action->m_source, NULL, p_action->m_phaseScale * p_action->m_elapsed);
	// The camera stands m_progress units from the origin towards the path
	// point and looks at that point.
	Vector3 direction = pointOnPath;
	direction.m_x -= origin.m_x;
	direction.m_y -= origin.m_y;
	direction.m_z -= origin.m_z;
	direction.Normalize();
	origin.m_x += direction.m_x * p_action->m_progress;
	origin.m_y += direction.m_y * p_action->m_progress;
	origin.m_z += direction.m_z * p_action->m_progress;
	Vector3 up = {0.0f, 1.0f, 0.0f};
	DecompThiscallFunction(&SetGameObjectLookAt, p_action->m_owner, &origin, &pointOnPath, &up);
	*(LegoFloat*) ((LegoU8*) p_action->m_owner + 0x1a4) = p_action->m_output;
	return DecompThiscallFunction(&UpdateScheduledActionState, p_action, p_elapsed);
}

// FUNCTION: LEGORACERS2 0x0045d270
LegoU32 __fastcall GetFinalSceneActionState(FoyerSceneScheduledAction*, void*, LegoFloat)
{
	return 2;
}

// STUB: LEGORACERS2 0x0045d280
LegoU32 __fastcall ApplyTimedSceneTargetPosition(FoyerSceneScheduledAction* p_action, void*, LegoFloat p_elapsed)
{
	DecompThiscallFunctionVoid(&UpdateScheduledActionTarget, p_action, p_elapsed);
	void* target = p_action->m_sceneTarget;
	void** vtable = *(void***) target;
	Vector3 targetPosition;
	if (((LegoU32(__fastcall*)(void*, void*)) vtable[0x54 / 4])(target, NULL) != 0) {
		// With a "cine_track" the camera keeps level with the car: the wanted
		// distance along the spline is the car's progress along the track
		// times the spline length, and the camera eases towards it.
		LegoFloat trackProgress =
			DecompThiscallFunction(&GetSceneTargetProgress, target, (const Vector3*) ((LegoU8*) p_action + 0x94));
		LegoFloat wanted = trackProgress * *(LegoFloat*) ((LegoU8*) p_action + 0xfc);
		*(LegoFloat*) ((LegoU8*) p_action + 0xf4) = wanted;
		LegoFloat* current = (LegoFloat*) ((LegoU8*) p_action + 0xf8);
		*current = (wanted - *current) * p_elapsed * 2.0f + *current;
		LegoS32 segmentIndex; // output only
		DecompThiscallFunctionVoid(
			&EvaluateScheduledPathAtDistance,
			p_action->m_target,
			&targetPosition,
			*current,
			&segmentIndex
		);
	}
	else {
		targetPosition =
			*UpdateScheduledPathPoint(p_action->m_target, NULL, p_action->m_phaseScale * p_action->m_elapsed);
	}
	Vector3 up = {0.0f, 1.0f, 0.0f};
	DecompThiscallFunction(
		&SetGameObjectLookAt,
		p_action->m_owner,
		&targetPosition,
		(Vector3*) ((LegoU8*) p_action + 0xac),
		&up
	);
	Vector3 delta = *(Vector3*) ((LegoU8*) p_action + 0xac);
	delta.m_x -= targetPosition.m_x;
	delta.m_y -= targetPosition.m_y;
	delta.m_z -= targetPosition.m_z;
	DecompThiscallFunctionVoid(
		&UpdateFoyerSceneScheduledActionProgress,
		p_action,
		sqrtf(delta.m_x * delta.m_x + delta.m_y * delta.m_y + delta.m_z * delta.m_z)
	);
	return DecompThiscallFunction(&UpdateScheduledActionState, p_action, p_elapsed);
}

// STUB: LEGORACERS2 0x0045d3b0
LegoU32 __fastcall ComposeSceneTargetRotation(FoyerSceneScheduledAction* p_action, void*, LegoFloat p_elapsed)
{
	Vector3 first = *UpdateScheduledPathPoint(p_action->m_target, NULL, p_action->m_elapsed * p_action->m_phaseScale);
	Vector3 second = *UpdateScheduledPathPoint(p_action->m_source, NULL, p_action->m_elapsed * p_action->m_phaseScale);
	Vector3 up = {0.0f, 1.0f, 0.0f};
	DecompThiscallFunction(&SetGameObjectLookAt, p_action->m_owner, &first, &second, &up);
	*(LegoFloat*) ((LegoU8*) p_action->m_owner + 0x1a4) = p_action->m_output;
	return DecompThiscallFunction(&UpdateScheduledActionState, p_action, p_elapsed);
}
