#include "frontend/foyer/controllertaskstate.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gamemanager.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/race/legoracer.h"
#include "game/session/gamecontrollersession.h"
#include "game/state/gamerandom.h"
#include "memory/memoryheap.h"
#include "scene/scripts/foyersceneactionhelpers.h"
#include "scene/scripts/foyersceneactionsbase.h"
#include "scene/scripts/foyersceneaudiotarget.h"
#include "scene/scripts/foyerscenescheduledaction.h"

#include <float.h>
#include <new>
#include <string.h>

struct ControllerTaskSourceDispatch {
	void(__fastcall* m_destroy)(void*, void*, LegoU32);
	void(__fastcall* m_unknown0x04)(GameObject*, void*);
	void(__fastcall* m_unknown0x08)(GameObject*, void*);
	LegoU32(__fastcall* m_getCount)(GameObject*, void*);
	GameObject*(__fastcall* m_getSceneChild)(GameObject*, void*, LegoU32);
	// Fills up to p_capacity candidate shots for viewport p_viewport; returns the count.
	LegoU32(__fastcall* m_prepare)(GameObject*, void*, LegoU32 p_viewport, LegoU32 p_capacity, ControllerTaskShot*);
};

struct ControllerTaskManagerView {
	GameObject m_object;
	void* m_taskState;
};

struct ControllerTaskManagerTemplateStorage {
	GameObjectTemplate m_template;
};

// GLOBAL: LEGORACERS2 0x0056f950
static ControllerTaskManagerTemplateStorage g_controllerTaskManagerTemplateStorage;
static LegoU32 g_controllerTaskManagerTemplateInitialized;

// GLOBAL: LEGORACERS2 0x0056f988
static ControllerTaskManagerView* g_controllerTaskManager;

// GLOBAL: LEGORACERS2 0x0056fb34
static const ControllerTaskSourceDispatch* g_controllerTaskSourceVtable;

static void __fastcall DestroyControllerTaskSource(void*, void*, LegoU32);
static void __fastcall ControllerTaskSourceNoOp(void*, void*);
static LegoU32 __fastcall GetControllerTaskSourceCount(GameObject*, void*);
static GameObject* __fastcall GetControllerTaskSceneChild(GameObject*, void*, LegoU32);
static LegoU32 __fastcall PrepareControllerTaskSource(GameObject*, void*, LegoU32, LegoU32, ControllerTaskShot*);
static void* __fastcall InitializeControllerTaskSource(void*, void*);
static void InitializeControllerTaskRecord(LegoU32*);
static FoyerSceneScheduledAction* __fastcall InitializeControllerTaskInputRecord(FoyerSceneScheduledAction*, void*);
static void InitializeControllerTaskManagerSourceRecords(LegoU8*);
static void __fastcall SortControllerTaskSources(ControllerTaskState*, void*);
static void __fastcall InitializeIdleControllerTaskAction(ControllerTaskState*, void*, LegoU32);
static void __fastcall SelectControllerTaskAction(ControllerTaskState*, void*, LegoU32);
static void __fastcall RefreshControllerTaskRecord(ControllerTaskState*, void*, ControllerTaskShot*);
static LegoBool32 __fastcall IsControllerTaskSourceCompatible(ControllerTaskState*, void*, LegoU32, const ControllerTaskShot*);
LegoU32 __fastcall GetControllerTaskTypeForTarget(GameObject*, void*);
static GameObject* __fastcall DestroyControllerTaskManager(GameObject*, void*, LegoU32);
static void __fastcall InitializeControllerTaskManager(GameObject*, void*);
static void __fastcall RemoveControllerTaskManager(GameObject*, void*);
static LegoU32 __fastcall UpdateControllerTaskManager(GameObject*, void*, LegoU32);
static void __fastcall ReleaseControllerTaskManagerState(ControllerTaskManagerView*);

// Retail dispatch table at 0x00532488.
// GLOBAL: LEGORACERS2 0x00532488
extern const ControllerTaskSourceDispatch g_controllerTaskSourceDispatch = {
	&DestroyControllerTaskSource,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&GetControllerTaskSourceCount,
	&GetControllerTaskSceneChild,
	&PrepareControllerTaskSource
};

extern const void* g_controllerTaskSourceRemovedDispatch[4] = {
	(void*) &DestroyControllerTaskSource,
	(void*) &ControllerTaskSourceNoOp,
	(void*) &ControllerTaskSourceNoOp,
	(void*) &ControllerTaskSourceNoOp
};

// Retail dispatch table at 0x0053241c.
extern const GameObjectDispatchView g_controllerTaskManagerDispatch = {
	&DestroyControllerTaskManager,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeControllerTaskManager,
	&GameObjectBaseZero,
	&UpdateControllerTaskManager,
	&RemoveControllerTaskManager,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&GameObjectBaseDrawChild,
	&GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

// The CRT invokes this initializer before controller access, matching the
// retail template-construction hook at 0x0045b8c0.
void __cdecl InitializeControllerTaskManagerTemplate()
{
	if ((g_controllerTaskManagerTemplateInitialized & 1) == 0) {
		GameObjectTemplate* objectTemplate = &g_controllerTaskManagerTemplateStorage.m_template;
		new (objectTemplate) GameObjectTemplate;
		objectTemplate->m_flags = 10;
		objectTemplate->m_first = CharBuffer24("NoName");
		objectTemplate->m_second = CharBuffer24("");
		g_controllerTaskManagerTemplateInitialized |= 1;
	}
}

struct ControllerTaskManagerTemplateStartup {
	ControllerTaskManagerTemplateStartup() { InitializeControllerTaskManagerTemplate(); }
};
static ControllerTaskManagerTemplateStartup g_controllerTaskManagerTemplateStartup;

// STUB: LEGORACERS2 0x0045b920
static ControllerTaskManagerView* ConstructControllerTaskManager(ControllerTaskManagerView* p_manager)
{
	LegoU8* state;
	LegoS32 i;
	InitializeControllerTaskManagerTemplate();
	new (&p_manager->m_object) GameObject(0x900, &g_controllerTaskManagerTemplateStorage.m_template, NULL);
	p_manager->m_object.m_vtable = &g_controllerTaskManagerDispatch;
	state = (LegoU8*) AllocateHeapMemory(0xc20);
	if (state != NULL) {
		for (i = 0; i < 4; ++i) {
			DecompThiscallFunction(
				&InitializeControllerTaskInputRecord,
				(FoyerSceneScheduledAction*) (state + 4 + i * 0x100)
			);
		}
		for (i = 0; i < 16; ++i) {
			InitializeControllerTaskRecord((LegoU32*) (state + 0x610 + i * 0x5c));
		}
	}
	p_manager->m_taskState = state;
	if (state != NULL) {
		*(LegoU32*) state = 0;
		*(LegoU32*) (state + 0x508) = 0;
	}
	return p_manager;
}

// FUNCTION: LEGORACERS2 0x0045b9b0
static GameObject* __fastcall DestroyControllerTaskManager(GameObject* p_object, void*, LegoU32 p_flags)
{
	ReleaseControllerTaskManagerState((ControllerTaskManagerView*) p_object);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// STUB: LEGORACERS2 0x0045b9d0
static void __fastcall ReleaseControllerTaskManagerState(ControllerTaskManagerView* p_manager)
{
	LegoS32 i;
	LegoU8* state = (LegoU8*) p_manager->m_taskState;
	p_manager->m_object.m_vtable = &g_controllerTaskManagerDispatch;
	if (state != NULL) {
		for (i = 0; i < 4; ++i) {
			((void(__fastcall*)(void*, void*)) & GameObjectBaseNoOp)(state + 4 + i * 0x100, NULL);
		}
		FreeHeapMemory(state);
		p_manager->m_taskState = NULL;
	}
	p_manager->m_object.~GameObject();
}

// STUB: LEGORACERS2 0x0045ba20
void* __cdecl GetControllerTaskManager()
{
	if (g_controllerTaskManager == NULL) {
		g_controllerTaskManager = (ControllerTaskManagerView*) AllocateHeapMemory(0x5c);
		if (g_controllerTaskManager == NULL) {
			return NULL;
		}
		ConstructControllerTaskManager(g_controllerTaskManager);
		DecompThiscallFunctionVoid(&InitializeControllerTaskManager, (GameObject*) g_controllerTaskManager);
		g_controllerTaskManager->m_object.m_flags |= 0x400000;
	}
	return g_controllerTaskManager;
}

// FUNCTION: LEGORACERS2 0x0045ba70
void __cdecl ResetControllerTaskOverlayState()
{
	if (g_controllerTaskManager != NULL) {
		GameObject* manager = &g_controllerTaskManager->m_object;
		DecompThiscallVoid(&manager->m_vtable->m_remove, manager);
		if (g_controllerTaskManager != NULL) {
			manager = &g_controllerTaskManager->m_object;
			DecompThiscall(&manager->m_vtable->m_destroy, manager, 1);
		}
		g_controllerTaskManager = NULL;
	}
}

// STUB: LEGORACERS2 0x0045baa0
static void __fastcall InitializeControllerTaskManager(GameObject* p_object, void*)
{
	ControllerTaskManagerView* manager = (ControllerTaskManagerView*) p_object;
	LegoU8* state = (LegoU8*) manager->m_taskState;
	LegoU32* interfaceObject;
	LegoU32 count;
	LegoU32 i;
	if ((p_object->m_flags & 0x800000) == 0 && state != NULL) {
		interfaceObject = (LegoU32*) AllocateHeapMemory(8);
		if (interfaceObject != NULL) {
			DecompThiscallFunction(&InitializeControllerTaskSource, interfaceObject);
			interfaceObject[1] = 0;
		}
		*(LegoU32*) state = (LegoU32) interfaceObject;
		if (interfaceObject != NULL) {
			g_controllerTaskSourceVtable = &g_controllerTaskSourceDispatch;
		}
	}
	p_object->GameObject::Initialize();
	if (state == NULL || *(LegoU32*) state == 0) {
		return;
	}
	count = GetControllerTaskSourceCount(NULL, NULL);
	InitializeControllerTaskManagerSourceRecords(state);
	for (i = 0; i < 16; ++i) {
		*(LegoU32*) (state + 0xbd0 + i * 4) = (LegoU32) (state + 0x610 + i * 0x5c);
	}
}

// STUB: LEGORACERS2 0x0045bb20
static void __fastcall RemoveControllerTaskManager(GameObject* p_object, void*)
{
	ControllerTaskManagerView* manager = (ControllerTaskManagerView*) p_object;
	LegoU8* state = (LegoU8*) manager->m_taskState;
	p_object->GameObject::Remove();
	if (state == NULL || *(LegoU32*) state == 0) {
		return;
	}
	DecompThiscallFunctionVoid(&DestroyControllerTaskSource, (void*) *(LegoU32*) state, 1);
	*(LegoU32*) state = 0;
}

// STUB: LEGORACERS2 0x0045bb90
static void InitializeControllerTaskManagerSourceRecords(LegoU8* p_state)
{
	LegoU32 count = GetControllerTaskSourceCount(NULL, NULL);
	LegoU32 i;
	*(LegoU32*) (p_state + 0x404) = count;
	for (i = 0; i < count; ++i) {
		LegoU32* actionWords = (LegoU32*) (p_state + 0x20 + i * 0x100);
		GameObject* source = GetControllerTaskSceneChild(NULL, NULL, i);
		*(LegoU32*) (p_state + 8 + i * 0x100) = (LegoU32) source;
		memcpy(actionWords, g_foyerSceneActionDefaults, 23 * sizeof(LegoU32));
		*(LegoU32*) (p_state + 4 + i * 0x100) = 0;
	}
}

// STUB: LEGORACERS2 0x0045bc10
void __fastcall SetControllerTaskActionStatus(void* p_manager, void*, LegoU32 p_index, LegoU32 p_status)
{
	LegoU8* state = (LegoU8*) ((ControllerTaskManagerView*) p_manager)->m_taskState;
	LegoU8* record;
	LegoU8* target;
	LegoU32* flags;
	if (state == NULL || p_index >= 4) {
		return;
	}
	record = state + 4 + p_index * 0x100;
	if (*(LegoU32*) record == p_status) {
		return;
	}
	*(LegoU32*) record = p_status;
	target = (LegoU8*) *(LegoU32*) (record + 4);
	if (p_status == 0) {
		flags = (LegoU32*) (target + 8);
		*flags &= ~4u;
		*(LegoFloat*) (target + 0x1a4) = *(LegoFloat*) (record + 0x0c);
		return;
	}
	*(LegoU32*) (record + 0x0c) = 0x42c80000;
	flags = (LegoU32*) (target + 8);
	*flags |= 4u;
	memcpy(record + 0x1c, g_foyerSceneActionDefaults, 23 * sizeof(LegoU32));
	*(LegoU32*) (record + 0x1c) = 0;
	*(LegoU32*) (record + 0x90) = 1;
}

// STUB: LEGORACERS2 0x0045bcc0
void __fastcall SetControllerTaskActionRecord(void* p_manager, void*, LegoU32 p_index, const LegoU32* p_words)
{
	LegoU8* taskState = (LegoU8*) ((ControllerTaskManagerView*) p_manager)->m_taskState;
	if (taskState == NULL || p_index >= 4 || p_words == NULL) {
		return;
	}
	LegoU8* inputRecord = taskState + p_index * 0x100;
	memcpy(inputRecord + 0x20, p_words, 23 * sizeof(LegoU32));
	DecompThiscallFunctionVoid(
		&InitializeFoyerSceneScheduledActionRecord,
		(FoyerSceneScheduledAction*) (inputRecord + 4)
	);
}

// Runs each viewport's shot. Status 1 is the automatic director: when the
// shot passes its start time (1) or ends (2) a new shot is chosen. Status 2
// plays a shot set from outside without choosing.
// STUB: LEGORACERS2 0x0045bcf0
static LegoU32 __fastcall UpdateControllerTaskManager(GameObject* p_object, void*, LegoU32 p_delta)
{
	ControllerTaskState* state = (ControllerTaskState*) ((ControllerTaskManagerView*) p_object)->m_taskState;
	LegoFloat elapsed = *(LegoFloat*) &p_delta;
	LegoU32 changed = 0;
	LegoS32 index;
	for (index = 0; index < state->m_viewportCount; ++index) {
		FoyerSceneScheduledAction* viewport = &state->m_viewports[index];
		LegoU32 status = *(LegoU32*) viewport->m_opaque0x00;
		if (status == 1) {
			state->m_shotRunning = 0;
			changed = 1;
			LegoU32 result = viewport->Dispatch(elapsed);
			if (result == 1) {
				state->m_shotRunning = 1;
			}
			else if (result != 2) {
				continue;
			}
			DecompThiscallFunctionVoid(&SelectControllerTaskAction, state, index);
		}
		else if (status == 2) {
			changed = 1;
			viewport->Dispatch(elapsed);
		}
	}
	return changed;
}

// A shot may replace the viewport's running shot unless it uses the same
// cinematic camera.
// FUNCTION: LEGORACERS2 0x0045bda0
static LegoBool32 __fastcall IsControllerTaskSourceCompatible(
	ControllerTaskState* p_state,
	void*,
	LegoU32 p_index,
	const ControllerTaskShot* p_shot
)
{
	GameObject* current = GetViewportShot(&p_state->m_viewports[p_index])->m_camera;
	return current == NULL || current != p_shot->m_camera;
}

// Insertion sort of the candidate shots, highest priority first.
// STUB: LEGORACERS2 0x0045bfb0
static void __fastcall SortControllerTaskSources(ControllerTaskState* p_state, void*)
{
	LegoS32 i;
	for (i = 1; i < p_state->m_shotCount; ++i) {
		ControllerTaskShot* shot = p_state->m_sortedShots[i];
		LegoS32 j = i;
		while (j > 0 && shot->m_priority > p_state->m_sortedShots[j - 1]->m_priority) {
			p_state->m_sortedShots[j] = p_state->m_sortedShots[j - 1];
			--j;
		}
		p_state->m_sortedShots[j] = shot;
	}
}

// Picks the viewport's next shot: the highest-priority racer that a
// cinematic camera other than the current one can see. While the current
// shot is still running only higher-priority racers may interrupt it. The
// search stops at the first priority 10 or 8 racer; with nothing chosen the
// director falls back to the chase camera.
// STUB: LEGORACERS2 0x0045c010
static void __fastcall SelectControllerTaskAction(ControllerTaskState* p_state, void*, LegoU32 p_index)
{
	FoyerSceneScheduledAction* viewport = &p_state->m_viewports[p_index];
	ControllerTaskSource* source = p_state->m_source;
	LegoS32 i;
	if (source == NULL) {
		return; // not in retail; the source only goes away in RemoveControllerTaskManager
	}
	const ControllerTaskSourceDispatch* dispatch = *(const ControllerTaskSourceDispatch**) source;
	p_state->m_shotCount = DecompThiscall(&dispatch->m_prepare, (GameObject*) source, p_index, 16, p_state->m_shots);
	DecompThiscallFunctionVoid(&SortControllerTaskSources, p_state);
	for (i = 0; i < p_state->m_shotCount; ++i) {
		ControllerTaskShot* shot = p_state->m_sortedShots[i];
		if (p_state->m_shotRunning == 1 && shot->m_priority <= GetViewportShot(viewport)->m_priority) {
			return;
		}
		GameObject* camera = shot->m_camera;
		if (camera == NULL) {
			camera = FindControllerTaskCandidateTarget(p_state, NULL, shot);
		}
		if (camera != NULL) {
			shot->m_camera = camera;
			RefreshControllerTaskRecord(p_state, NULL, shot);
			if (IsControllerTaskSourceCompatible(p_state, NULL, p_index, shot)) {
				*GetViewportShot(viewport) = *shot;
				DecompThiscallFunctionVoid(&InitializeFoyerSceneScheduledActionRecord, viewport);
				return;
			}
		}
		if (shot->m_priority == 10 || shot->m_priority == 8) {
			break;
		}
	}
	if (p_state->m_shotRunning == 0 || p_state->m_sortedShots[0]->m_priority == 10) {
		DecompThiscallFunctionVoid(&InitializeIdleControllerTaskAction, p_state, p_index);
	}
}

// The fallback shot: the chase camera on the top candidate's racer, held
// until another shot takes over.
// STUB: LEGORACERS2 0x0045c100
static void __fastcall InitializeIdleControllerTaskAction(ControllerTaskState* p_state, void*, LegoU32 p_index)
{
	FoyerSceneScheduledAction* viewport = &p_state->m_viewports[p_index];
	ControllerTaskShot* shot = GetViewportShot(viewport);
	if (shot->m_kind != c_shotChaseCamera) {
		memcpy(shot, g_foyerSceneActionDefaults, sizeof(ControllerTaskShot));
		shot->m_rotationSource = p_state->m_sortedShots[0]->m_subject;
		shot->m_kind = c_shotChaseCamera;
		shot->m_zoomCurve = 1;
		shot->m_startTime = 1.5f;
		shot->m_endTime = FLT_MAX;
		DecompThiscallFunctionVoid(&InitializeFoyerSceneScheduledActionRecord, viewport);
	}
}

// The camera zoom curve (FoyerSceneScheduledAction::m_interpolationIndex) by
// distance class of the chosen camera to the car and to its look point (3 x
// 3). Retail 0x00543610: every entry is 7, the angle curve.
static const LegoU32 g_controllerTaskZoomCurves[9] = {7, 7, 7, 7, 7, 7, 7, 7, 7};

// Classifies a new shot once its camera is known: a camera with a spline
// rides it, any other stands still. Spline shots and shots of other kinds
// keep their zoom curve; a fixed camera without one gets it from the
// distance classes.
// STUB: LEGORACERS2 0x0045c160
static void __fastcall RefreshControllerTaskRecord(ControllerTaskState* p_state, void*, ControllerTaskShot* p_shot)
{
	if (p_shot->m_kind == c_shotUndecided) {
		void* spline = DecompThiscallFunction(&GetFoyerSceneTargetSpline, p_shot->m_camera);
		if (spline != NULL) {
			p_shot->m_cameraPath = spline;
			p_shot->m_kind = c_shotSplineCamera;
			p_shot->m_zoomCurve = 1;
			return;
		}
		p_shot->m_kind = c_shotFixedCamera;
		if (p_shot->m_zoomCurve == 0) {
			p_shot->m_zoomCurve =
				g_controllerTaskZoomCurves[p_state->m_cameraDistanceClass * 3 + p_state->m_predictedDistanceClass];
		}
	}
	else if (p_shot->m_kind == c_shotSplineCamera) {
		p_shot->m_zoomCurve = 1;
	}
}

// FUNCTION: LEGORACERS2 0x0045c210
LegoU32 __fastcall GetControllerTaskActionStatus(void* p_manager, void*, LegoU32 p_index)
{
	LegoU8* state = *(LegoU8**) ((LegoU8*) p_manager + 0x58);
	return *(LegoU32*) (state + p_index * 0x100 + 4);
}

// FUNCTION: LEGORACERS2 0x0045c330
static void* __fastcall InitializeControllerTaskSource(void* p_source, void*)
{
	*(const ControllerTaskSourceDispatch**) p_source = &g_controllerTaskSourceDispatch;
	return p_source;
}

static void __fastcall ControllerTaskSourceNoOp(void*, void*)
{
}

static LegoU32 __fastcall ControllerTaskSourceZero(GameObject*, void*)
{
}

// STUB: LEGORACERS2 0x0045c340
static void __fastcall DestroyControllerTaskSource(void* p_source, void*, LegoU32 p_free)
{
	*(const void**) p_source = (const void*) g_controllerTaskSourceRemovedDispatch;
	if ((p_free & 1) != 0) {
		FreeHeapMemory(p_source);
	}
}

// Two viewports when the session's mode word is 1 (split screen), else one.
// FUNCTION: LEGORACERS2 0x0045c360
static LegoU32 __fastcall GetControllerTaskSourceCount(GameObject*, void*)
{
	return GetGameControllerSession()->m_unk0x00 == 1 ? 2 : 1;
}

// FUNCTION: LEGORACERS2 0x0045c370
static GameObject* __fastcall GetControllerTaskSceneChild(GameObject*, void*, LegoU32 p_index)
{
	LegoU32* children = (LegoU32*) ((LegoU8*) &g_gameController + 0xe4);
	return (GameObject*) children[p_index];
}

// One candidate shot per racer in the session. A racer driven from the
// viewport's own controller is raised to priority 8. Shots of priority 9 may
// switch away after 1.5 s; the others after 1.5 to 4.5 s (one random draw
// per call), and all end after 7.5 s.
// STUB: LEGORACERS2 0x0045c380
static LegoU32 __fastcall PrepareControllerTaskSource(
	GameObject*,
	void*,
	LegoU32 p_viewport,
	LegoU32,
	ControllerTaskShot* p_shots
)
{
	GameFloatRandom* random = &GetGameRandomState()->m_floatStreams[1];
	GameControllerSession* session = GetGameControllerSession();
	LegoU32 randomBits;
	LegoFloat randomDelay;
	LegoS32 count = (LegoS32) session->m_unk0x18;
	LegoS32 i;
	random->m_frame = random->m_multiplier * random->m_frame + random->m_increment;
	randomBits = (random->m_mantissaMask & random->m_frame) | random->m_state;
	randomDelay = (*(LegoFloat*) &randomBits - 1.0f) * 3.0f;
	for (i = 0; i < count; ++i) {
		LegoRacer* racer = (LegoRacer*) session->m_unk0x28[i];
		ControllerTaskShot* shot = &p_shots[i];
		LegoS32 priority;
		memcpy(shot, g_foyerSceneActionDefaults, sizeof(ControllerTaskShot));
		priority = (LegoS32) DecompThiscallFunction(&GetControllerTaskTypeForTarget, (GameObject*) racer);
		if ((LegoU32) racer->m_controllerIndex == p_viewport && priority < 8) {
			priority = 8;
		}
		shot->m_subject =
			racer->m_mobile != NULL ? (PhysicalLifecycleState*) ((LegoU8*) racer->m_mobile + 0x58) : NULL;
		shot->m_priority = priority;
		shot->m_endTime = 7.5f;
		shot->m_startTime = priority == 9 ? 1.5f : randomDelay + 1.5f;
	}
	return (LegoU32) count;
}

inline static void InitializeControllerTaskRecord(LegoU32* p_record)
{
	InitializeFoyerSceneActionDefaultRecord(p_record);
}

// STUB: LEGORACERS2 0x0045c6b0
static FoyerSceneScheduledAction* __fastcall InitializeControllerTaskInputRecord(
	FoyerSceneScheduledAction* p_record,
	void*
)
{
	LegoU8* bytes = (LegoU8*) p_record;
	p_record->m_owner = NULL;
	p_record->m_unk0x08 = 0;
	InitializeControllerTaskRecord((LegoU32*) GetViewportShot(p_record));
	p_record->m_callbackScale = 1.0f;
	// The chase camera's current and wanted directions (+0xdc, +0xe8).
	((Vector3*) (bytes + 0xdc))->SetValues(0.0f, 0.0f, 1.0f);
	((Vector3*) (bytes + 0xe8))->SetValues(0.0f, 0.0f, 1.0f);
	return p_record;
}
