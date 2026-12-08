#include "game/world/checkpoints.h"

#include "core/application/application.h"
#include "core/strings/charbuffer24.h"
#include "decompconstruct.h"
#include "floatorder.h"
#include "frontend/preview/cardisplay.h"
#include "game/objects/gameeventnames.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectflags.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/objects/gametemplateinstance.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisioncontacts.h"
#include "physics/collision/collisionservice.h"
#include "render/debug/editorview.h"
#include "render/debug/visualisation.h"

#include <math.h>
#include <new.h>
#include <stdio.h>
#include <string.h>

// Race progress objects placed on a track:
//   "cMapMarker"            a position shown on the map (type 9, no behaviour)
//   "cThePits"              the pit model; a car touching it gets the
//                           "PIT SURFACE CONTACT" event (PS2 ThePits)
//   "cCheckPoint"           a gate polygon with up to four following gates
//   "cCheckPointSupervisor" counts laps, progress and places for every racer
//                           crossing its gates (PS2 CheckPointSupervisor)
// The supervisor creates a "Lap Timer Manager" holding eight "Lap Timer"
// objects, one per racer, which record lap and best times.
//
// Retail callers outside this file: the race manager stops/resets (0x0040bd35,
// 0x0040bdb4), starts (0x0040bdbc) and restarts (0x0040e791) the supervisor;
// racers are added at 0x00448e14 and swapped at 0x00449707; 0x00431148 reads
// a racer's direction to its next gate. The game controller finds the
// supervisor as "CP Supervisor Track %d" and writes +0x60 and +0x64.

__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_address);
GameObject* __cdecl FindGameObjectByName(const LegoChar* p_name, LegoU32 p_unused, const LegoU32* p_typeMask);
void __fastcall ToggleGameObjectFlag(LegoU32* p_mask, void*, LegoU8 p_bitIndex);
// Factory slot +0x08 is retail 0x004ba110 (returns 3). It has the same bytes as
// GetFileStorageMode, which the linker folds it into, so that is used here.
LegoS32 GetFileStorageMode();
const Vector3* __fastcall CarDisplayLifecycleGetPosition(void*, void*);
const LegoFloat* __fastcall CarDisplayLifecycleGetAuxiliaryVector(void*, void*);
const LegoFloat* __fastcall CarDisplayLifecycleGetRotation(void*, void*);
void __fastcall CarDisplayLifecycleSetPosition(void*, void*, const Vector3*);
void __fastcall CarDisplayLifecycleSetRotation(void*, void*, const LegoFloat*);

// Retail passes the writable empty string at 0x00553888; its extent is unknown.
static LegoChar g_checkPointEmptyName[8] = "";

// Every target (transform/lifecycle) dispatch has the position getter at +0x14.
static inline const Vector3* GetTargetPosition(void* p_target)
{
	return (*(const GameTemplateInstanceTargetDispatch**) p_target)->m_getPosition(p_target, NULL);
}

static inline LegoFloat FrameToFloat(LegoU32 p_frame)
{
	return *(LegoFloat*) &p_frame;
}

struct SizedObjectDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getAllocationSize)(GameObject*, void*);
};

// The model object's target dispatch (20 slots).
struct TrackModelTargetDispatch {
	void(__cdecl* m_slots[20])();
};
DECOMP_SIZE_ASSERT(TrackModelTargetDispatch, 0x50);

// Mirrors CarDisplayModelObject (frontend/preview/cardisplay.cpp).
struct TrackModelObject : GameObject {
	const void* m_targetDispatch; // 0x58
	GameObject* m_targetOwner;    // 0x5c
	CollisionProxy* m_collision;  // 0x60
	LegoU32 m_targetState;        // 0x64
	LegoFloat m_rotation[4];      // 0x68
	LegoFloat m_position[3];      // 0x78
	LegoFloat m_rotationMatrix[9]; // 0x84
	LegoFloat m_scale[3];         // 0xa8

	void ConstructModel(GameObjectTemplate* p_template)
	{
		DECOMP_CONSTRUCT(this, CarDisplayModelObject, (e_gameObjectClass9, p_template));
	}
	GameObjectModelBinding* GetBinding() { return (GameObjectModelBinding*) m_unk0x48; }
};
DECOMP_SIZE_ASSERT(TrackModelObject, 0xb4);

static const LegoChar* __fastcall GetCheckPointFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

struct CheckPointFactoryRegistration : GameObjectFactoryEntry {
	CheckPointFactoryRegistration(const LegoChar* p_className, const GameObjectFactoryDispatch* p_dispatch)
		: GameObjectFactoryEntry(p_className)
	{
		m_vtable = p_dispatch;
	}
};

#define CHECKPOINT_CALLBACK(p_function) ((void(__cdecl*)())(p_function))

// ---------------------------------------------------------------------------
// cMapMarker

struct MapMarker : GameObject {
	Vector3 m_position; // 0x58, record +0x34
	LegoU32 m_unk0x64;  // 0x64, record +0x40
	LegoU32 m_unk0x68;  // 0x68, record +0x44
};
DECOMP_SIZE_ASSERT(MapMarker, 0x6c);

// Retail 0x0042d260 (slot +0x50; inside the inventory entry at 0x0042d1c0).
static LegoU32 __fastcall GetMapMarkerSize(GameObject*, void*)
{
	return sizeof(MapMarker);
}

// Retail table 0x005306c4.
static const SizedObjectDispatch g_mapMarkerDispatch = {GAME_OBJECT_BASE_DISPATCH_INITIALIZER, &GetMapMarkerSize};

// Retail 0x0042d1e0 (inside the inventory entry at 0x0042d1c0). The record is
// always kept (flag 4). Retail builds the object inline and briefly stores
// an intermediate table (0x0052f848) before its own.
static GameObject* __fastcall ConstructMapMarker(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	if ((p_template->m_flags & 4) != 4) {
		p_template->m_flags |= 4;
	}
	MapMarker* marker = (MapMarker*) AllocateHeapMemory(sizeof(MapMarker));
	if (marker == NULL) {
		return NULL;
	}
	new (marker) GameObject(0x900, p_template, NULL);
	const LegoU8* source = (const LegoU8*) p_template;
	marker->m_position = *(const Vector3*) (source + 0x34);
	marker->m_unk0x64 = *(const LegoU32*) (source + 0x40);
	marker->m_unk0x68 = *(const LegoU32*) (source + 0x44);
	marker->m_vtable = &g_mapMarkerDispatch.m_base;
	return marker;
}

// Retail table 0x005306b4.
// GLOBAL: LEGORACERS2 0x005306b4
static const GameObjectFactoryDispatch g_mapMarkerFactoryDispatch = {
	&GetCheckPointFactoryClassName,
	&ConstructMapMarker,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

// Registered by the static initializer at 0x0042d1c0.
// GLOBAL: LEGORACERS2 0x0056bb08
static CheckPointFactoryRegistration g_mapMarkerFactoryRegistration = CheckPointFactoryRegistration("cMapMarker", &g_mapMarkerFactoryDispatch);

// ---------------------------------------------------------------------------
// cThePits

// Built in place on the model object: no C++ constructor or destructor, as
// the base's destructor (0x004a3db0) already runs ~GameObject.
struct ThePits : TrackModelObject {
	ThePits* Construct(GameObjectTemplate* p_template);
	void Destruct();
};
DECOMP_SIZE_ASSERT(ThePits, 0xb4);

GameObject* __fastcall DestroyThePits(GameObject* p_object, void*, LegoU32 p_flags);
void __fastcall InitializeThePits(GameObject* p_object, void*);
static LegoU32 __fastcall GetThePitsSize(GameObject*, void*);
static LegoU32 __fastcall TouchThePits(void* p_target, void*, CollisionContact* p_contact);
static GameObject* __fastcall DestroyThePitsTarget(void* p_target, void*, LegoU32 p_flags);
void __fastcall RemoveThePits(GameObject*, void*);

// GLOBAL: LEGORACERS2 0x00531cf0
static const SizedObjectDispatch g_thePitsDispatch = {
	{&DestroyThePits,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeThePits,
	 &GameObjectBaseTrue,
	 &GameObjectBaseZeroOneArgument,
	 &RemoveThePits,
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
	 &GameObjectBaseNoOpOneArgument},
	&GetThePitsSize
};

// Retail table 0x00531ca0: the model target table with the contact callback
// (+0x34) and its own destroy thunk (+0x48).
// GLOBAL: LEGORACERS2 0x00531ca0
static const TrackModelTargetDispatch g_thePitsTargetDispatch = {
	{CHECKPOINT_CALLBACK(&GameObjectBaseZeroOneArgument),
	 CHECKPOINT_CALLBACK(&GameObjectBaseZero),
	 CHECKPOINT_CALLBACK(&GameObjectBaseTrue),
	 CHECKPOINT_CALLBACK(&CarDisplayLifecycleCopyTargetData),
	 CHECKPOINT_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 CHECKPOINT_CALLBACK(&CarDisplayLifecycleGetPosition),
	 CHECKPOINT_CALLBACK(&CarDisplayLifecycleGetAuxiliaryVector),
	 CHECKPOINT_CALLBACK(&CarDisplayLifecycleGetRotation),
	 CHECKPOINT_CALLBACK(&CarDisplayLifecycleSetPosition),
	 CHECKPOINT_CALLBACK(&CarDisplayLifecycleSetRotation),
	 CHECKPOINT_CALLBACK(&GameObjectBaseZero),
	 CHECKPOINT_CALLBACK(&GameObjectBaseZero),
	 CHECKPOINT_CALLBACK(&GameObjectBaseZero),
	 CHECKPOINT_CALLBACK(&TouchThePits),
	 CHECKPOINT_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 CHECKPOINT_CALLBACK(&GameObjectBaseNoOpTwoArguments),
	 CHECKPOINT_CALLBACK(&GameObjectBaseNoOp),
	 CHECKPOINT_CALLBACK(&GameObjectBaseZeroTwoArguments),
	 CHECKPOINT_CALLBACK(&DestroyThePitsTarget),
	 CHECKPOINT_CALLBACK(&GameObjectBaseNoOp)}
};

// FUNCTION: LEGORACERS2 0x00451b30
ThePits* ThePits::Construct(GameObjectTemplate* p_template)
{
	ConstructModel(p_template);
	m_vtable = &g_thePitsDispatch.m_base;
	m_targetDispatch = &g_thePitsTargetDispatch;
	return this;
}

// Retail 0x00451b60 (slot +0x50; inside the inventory entry at 0x00451b30).
static LegoU32 __fastcall GetThePitsSize(GameObject*, void*)
{
	return sizeof(ThePits);
}

// FUNCTION: LEGORACERS2 0x00451b70
GameObject* __fastcall DestroyThePits(GameObject* p_object, void*, LegoU32 p_flags)
{
	((ThePits*) p_object)->Destruct();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// FUNCTION: LEGORACERS2 0x00451b90
void ThePits::Destruct()
{
	m_vtable = &g_thePitsDispatch.m_base;
	m_targetDispatch = &g_thePitsTargetDispatch;
	DecompThiscallFunctionVoid(&DestructCarDisplayModelObject, this);
}

// The pits always collide with racers (flag 8). Retail's inlined flag setter
// also tests for 0x2000000, which cannot apply once 8 is set.
// FUNCTION: LEGORACERS2 0x00451bb0
void __fastcall InitializeThePits(GameObject* p_object, void*)
{
	DecompThiscallFunctionVoid(&CarDisplayModelInitialize, p_object);
	HideGameObject(p_object);
}

// The pits' remove slot: the model object's removal (a jump to 0x004bcef0).
// Retail's weapons share this function for their remove slot (+0x1c) and
// call it from their own remove routines; their identical copy was folded.
// FUNCTION: LEGORACERS2 0x00451be0
void __fastcall RemoveThePits(GameObject* p_object, void*)
{
	DecompThiscallFunctionVoid(&CarDisplayModelRemove, p_object);
}

// Retail 0x00451bf0 (target slot +0x34; inside the inventory entry at
// 0x00451be0): tells the other participant it is on the pit surface; the
// 0.3 is passed by address and forwarded to the racer's surface setter.
static LegoU32 __fastcall TouchThePits(void* p_target, void*, CollisionContact* p_contact)
{
	GameObject* pits = (GameObject*) ((LegoU8*) p_target - offsetof(TrackModelObject, m_targetDispatch));
	GameObject* other = p_contact->m_first->m_owner;
	if (pits == other) {
		other = p_contact->m_second->m_owner;
	}
	LegoFloat value = 0.3f;
	other->m_vtable->m_action0x3c(other, NULL, (LegoU32) &g_pitSurfaceContactEventName, (LegoU32) &value);
	return 1;
}

// FUNCTION: LEGORACERS2 0x00451c60
GameObject* __fastcall ConstructThePits(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	if ((p_template->m_flags & 4) != 4) {
		p_template->m_flags |= 4;
	}
	void* storage = AllocateHeapMemory(sizeof(ThePits));
	if (storage != NULL) {
		return ((ThePits*) storage)->Construct(p_template);
	}
	return NULL;
}

// Retail 0x00451ca0 (target slot +0x48; inside the inventory entry at 0x00451c60).
static GameObject* __fastcall DestroyThePitsTarget(void* p_target, void*, LegoU32 p_flags)
{
	return DestroyThePits((GameObject*) ((LegoU8*) p_target - offsetof(TrackModelObject, m_targetDispatch)), NULL, p_flags);
}

// Retail table 0x00531d44.
// GLOBAL: LEGORACERS2 0x00531d44
static const GameObjectFactoryDispatch g_thePitsFactoryDispatch = {
	&GetCheckPointFactoryClassName,
	&ConstructThePits,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

// Registered by the static initializer at 0x00451c40.
// GLOBAL: LEGORACERS2 0x0056f698
static CheckPointFactoryRegistration g_thePitsFactoryRegistration = CheckPointFactoryRegistration("cThePits", &g_thePitsFactoryDispatch);

// ---------------------------------------------------------------------------
// Checkpoints

struct CheckPointTemplate {
	GameObjectTemplate m_base;   // 0x000, m_second names the supervisor
	undefined m_model[0xdc - 0x34]; // 0x034, the model object record
	LegoS32 m_index;             // 0x0dc, 1-based
	LegoS32 m_next[4];           // 0x0e0
	LegoFloat m_nextScale[4];    // 0x0f0
	LegoFloat m_progress;        // 0x100
	LegoU8 m_gate[0x94];         // 0x104, CheckPoint::m_pointCount..m_center
	LegoFloat m_radius;          // 0x198
};
DECOMP_SIZE_ASSERT(CheckPointTemplate, 0x19c);

// A gate: a convex polygon (up to ten points) around m_center with normal
// m_normal. A racer crosses it when its last move goes through the polygon
// within m_radius of the centre.
// Built in place like the pits; destroyed by the model object's destroy.
struct CheckPoint : TrackModelObject {
	CheckPoint* Construct(CheckPointTemplate* p_template);

	CheckPointSupervisor* m_supervisor; // 0x0b4
	LegoS32 m_index;                    // 0x0b8
	LegoS32 m_next[4];                  // 0x0bc, following gates (0 = none)
	LegoFloat m_nextScale[4];           // 0x0cc, per-distance progress loss towards m_next
	LegoFloat m_progress;               // 0x0dc, lap fraction at this gate
	LegoS32 m_pointCount;               // 0x0e0
	Vector3 m_points[10];               // 0x0e4
	Vector3 m_normal;                   // 0x15c
	Vector3 m_center;                   // 0x168
	LegoFloat m_radius;                 // 0x174
	void* m_model;                      // 0x178, restored on shutdown
	void* m_highlightModel;             // 0x17c, shown on the leader's next gates

	LegoU32 TestCrossing(CheckPointRacer* p_racer, LegoU32 p_frame, LegoFloat* p_distanceSquared);
};
DECOMP_SIZE_ASSERT(CheckPoint, 0x180);
DECOMP_STATIC_ASSERT(offsetof(CheckPoint, m_pointCount) == 0xe0);
DECOMP_STATIC_ASSERT(offsetof(CheckPoint, m_center) == 0x168);

// Racer record indices by place - 1.
// GLOBAL: LEGORACERS2 0x0067a048
LegoS32 g_checkPointRacerOrder[8];

// Debug gate links (CheckPointSupervisor::DrawDebug). Nothing in retail sets
// it; the fork's "/showcheckpoints" and "/editorview" options do
// (render/debug/editorview.cpp).
// GLOBAL: LEGORACERS2 0x0067a068
LegoU32 g_checkPointDebugDraw;

struct LapTimerTemplate {
	GameObjectTemplate m_base; // 0x00
	LegoS32 m_lapCapacity;     // 0x34
	LegoS32 m_bestCapacity;    // 0x38
};
DECOMP_SIZE_ASSERT(LapTimerTemplate, 0x3c);

struct LapTimerManager : GameObject {
	LapTimerManager(GameObjectTemplate* p_template);

	LapTimer* m_timers[8]; // 0x58
	LegoFloat* m_storage;  // 0x78, 120 times shared by the timers
	LegoS32 m_storageUsed; // 0x7c

	LapTimer* Allocate(LegoS32 p_lapCapacity, LegoS32 p_bestCapacity);
	void AssignStorage(LapTimer* p_timer, LegoS32 p_lapCapacity, LegoS32 p_bestCapacity);
};
DECOMP_SIZE_ASSERT(LapTimerManager, 0x80);

// cCheckPoint dispatch ------------------------------------------------------

void __fastcall InitializeCheckPoint(GameObject* p_object, void*);
static void __fastcall RemoveCheckPoint(GameObject* p_object, void*);
static LegoU32 __fastcall GetCheckPointSize(GameObject*, void*);

// Retail table 0x0053617c. The target table it stores (0x0053612c) has the
// same slots as the model object's, which the base constructor installs.
static const SizedObjectDispatch g_checkPointDispatch = {
	{&CarDisplayModelDestroy,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeCheckPoint,
	 &GameObjectBaseTrue,
	 &GameObjectBaseZeroOneArgument,
	 &RemoveCheckPoint,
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
	 &GameObjectBaseNoOpOneArgument},
	&GetCheckPointSize
};

// The gate finds its supervisor by the record's second name, restricted to
// the record's layer (0xfc = every layer), and registers by index.
// STUB: LEGORACERS2 0x004bb9f0
CheckPoint* CheckPoint::Construct(CheckPointTemplate* p_template)
{
	ConstructModel(&p_template->m_base);
	m_index = p_template->m_index;
	m_progress = p_template->m_progress;
	memcpy(&m_pointCount, p_template->m_gate, sizeof(p_template->m_gate));
	m_radius = p_template->m_radius;
	m_model = NULL;
	m_highlightModel = NULL;
	m_vtable = &g_checkPointDispatch.m_base;
	for (LegoS32 next = 3; next >= 0; next--) {
		m_next[next] = p_template->m_next[next];
	}
	for (LegoS32 scale = 3; scale >= 0; scale--) {
		m_nextScale[scale] = p_template->m_nextScale[scale];
	}
	LegoU8 layer = (LegoU8) (p_template->m_base.m_flags >> 5);
	LegoU32 mask[8];
	memset(mask, layer == 0xfc ? 0xff : 0, sizeof(mask));
	if (layer != 0xfc) {
		DecompThiscallFunctionVoid(&ToggleGameObjectFlag, mask, layer);
	}
	m_supervisor = (CheckPointSupervisor*) FindGameObjectByName(p_template->m_base.m_second.m_data, 1, mask);
	m_supervisor->RegisterCheckPoint(this);
	return this;
}

// Retail 0x004bbb00 (slot +0x50; inside the inventory entry at 0x004bb9f0).
static LegoU32 __fastcall GetCheckPointSize(GameObject*, void*)
{
	return sizeof(CheckPoint);
}

// STUB: LEGORACERS2 0x004bbb10
void __fastcall InitializeCheckPoint(GameObject* p_object, void*)
{
	CheckPoint* gate = (CheckPoint*) p_object;
	DecompThiscallFunctionVoid(&CarDisplayModelInitialize, gate);
	gate->m_flags = (gate->m_flags & 0xffe0bfff) | 0xa000;
	gate->m_model = gate->GetBinding()->m_model;
	gate->m_highlightModel = gate->m_model;
	AttachCollisionProxy(gate->m_collision);
}

// Retail 0x004bbb50 (slot +0x1c; inside the inventory entry at 0x004bbb10).
static void __fastcall RemoveCheckPoint(GameObject* p_object, void*)
{
	CheckPoint* gate = (CheckPoint*) p_object;
	gate->GetBinding()->m_model = gate->m_model;
	CarDisplayModelRemove(gate, NULL);
}

// Returns 1 when the racer's move since last frame (m_position to its current
// position) passes through the plane inside the polygon; the squared distance
// of the racer from the centre is always written.
// STUB: LEGORACERS2 0x004bbb70
LegoU32 CheckPoint::TestCrossing(CheckPointRacer* p_racer, LegoU32, LegoFloat* p_distanceSquared)
{
	GameObject* racer = p_racer->m_racer;
	Vector3 offset = *GetTargetPosition(racer->m_lifecycle0x54);
	offset.Subtract(&m_center);
	LegoFloat distanceSquared = offset.Dot(&offset);
	*p_distanceSquared = distanceSquared;
	if (distanceSquared > m_radius * m_radius) {
		return 0;
	}

	Vector3 previous = p_racer->m_position;
	const Vector3* currentPointer = GetTargetPosition(racer->m_lifecycle0x54);
	Vector3 current = *currentPointer;
	// The sums keep retail's grouping, (y + x) + z (VC6 regroups three-term
	// sums).
	LegoFloat previousSide =
		KeepFloatOrder((m_center.m_y - previous.m_y) * m_normal.m_y + (m_center.m_x - previous.m_x) * m_normal.m_x) +
		(m_center.m_z - previous.m_z) * m_normal.m_z;
	LegoFloat currentSide =
		KeepFloatOrder((m_center.m_y - current.m_y) * m_normal.m_y + (m_center.m_x - current.m_x) * m_normal.m_x) +
		(m_center.m_z - current.m_z) * m_normal.m_z;

	Vector3 hit;
	if (previousSide == 0.0f) {
		if (currentSide == 0.0f) {
			hit.m_x = (current.m_x + previous.m_x) * 0.5f;
			hit.m_y = (previous.m_y + current.m_y) * 0.5f;
			hit.m_z = (previous.m_z + current.m_z) * 0.5f;
		}
		else {
			hit = previous;
		}
	}
	else if (currentSide == 0.0f) {
		hit = *currentPointer;
	}
	else {
		if (!(previousSide < 0.0f && currentSide > 0.0f) && !(previousSide > 0.0f && currentSide < 0.0f)) {
			return 0;
		}
		Vector3 move;
		move.m_x = currentPointer->m_x - previous.m_x;
		move.m_y = currentPointer->m_y - previous.m_y;
		move.m_z = currentPointer->m_z - previous.m_z;
		LegoFloat t =
			previousSide / (KeepFloatOrder(move.m_y * m_normal.m_y + move.m_x * m_normal.m_x) + move.m_z * m_normal.m_z);
		hit.m_x = move.m_x * t + previous.m_x;
		hit.m_y = move.m_y * t + previous.m_y;
		hit.m_z = move.m_z * t + previous.m_z;
	}

	if (m_pointCount > 0) {
		const Vector3* last = &m_points[m_pointCount - 1];
		for (LegoS32 point = 0; point < m_pointCount; point++) {
			Vector3 a;
			a.m_x = last->m_x - hit.m_x;
			a.m_y = last->m_y - hit.m_y;
			a.m_z = last->m_z - hit.m_z;
			Vector3 b;
			b.m_x = m_points[point].m_x - hit.m_x;
			b.m_y = m_points[point].m_y - hit.m_y;
			b.m_z = m_points[point].m_z - hit.m_z;
			LegoFloat crossX = a.m_y * b.m_z - a.m_z * b.m_y;
			LegoFloat crossY = a.m_z * b.m_x - b.m_z * a.m_x;
			LegoFloat crossZ = a.m_x * b.m_y - a.m_y * b.m_x;
			if (KeepFloatOrder(crossY * m_normal.m_y + crossX * m_normal.m_x) + crossZ * m_normal.m_z < 0.0f) {
				return 0;
			}
			last = &m_points[point];
		}
	}
	return 1;
}

// cCheckPointSupervisor dispatch ---------------------------------------------

GameObject* __fastcall DestroyCheckPointSupervisor(GameObject* p_object, void*, LegoU32 p_flags);
static void __fastcall InitializeCheckPointSupervisor(GameObject* p_object, void*);
static LegoU32 __fastcall UpdateCheckPointSupervisor(GameObject* p_object, void*, LegoU32 p_frame);
void __fastcall CheckPointSupervisorShutDownObject(GameObject* p_object, void*);
static LegoU32 __fastcall GetCheckPointSupervisorSize(GameObject*, void*);

// Retail table 0x005361d0. Unlike most tables, slot +0x14 returns 0.
static const SizedObjectDispatch g_checkPointSupervisorDispatch = {
	{&DestroyCheckPointSupervisor,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeCheckPointSupervisor,
	 &GameObjectBaseZero,
	 &UpdateCheckPointSupervisor,
	 &CheckPointSupervisorShutDownObject,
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
	 &GameObjectBaseNoOpOneArgument},
	&GetCheckPointSupervisorSize
};

// STUB: LEGORACERS2 0x004bbf60
CheckPointSupervisor::CheckPointSupervisor(GameObjectTemplate* p_template) : GameObject(0x900, p_template, NULL)
{
	const LegoU8* source = (const LegoU8*) p_template;
	m_lapTimers = NULL;
	m_restart = 1;
	m_lapCount = 1;
	m_endless = 0;
	m_checkPointCount = *(const LegoS32*) (source + 0x38);
	m_startCheckPoint = *(const LegoS32*) (source + 0x34);
	m_racerCount = 0;
	m_placedRacerCount = 0;
	for (LegoS32 racer = 0; racer < 8; racer++) {
		m_racers[racer].Construct(NULL, 0);
	}
	m_finishedCount = 0;
	m_unk0x364 = 0;
	m_vtable = &g_checkPointSupervisorDispatch.m_base;
	memset(m_checkPoints, 0, sizeof(m_checkPoints));
}

// Retail 0x004bbff0 (slot +0x50; inside the inventory entry at 0x004bbf60).
static LegoU32 __fastcall GetCheckPointSupervisorSize(GameObject*, void*)
{
	return sizeof(CheckPointSupervisor);
}

// FUNCTION: LEGORACERS2 0x004bc000
GameObject* __fastcall DestroyCheckPointSupervisor(GameObject* p_object, void*, LegoU32 p_flags)
{
	((CheckPointSupervisor*) p_object)->~CheckPointSupervisor();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// The racer records' destructors are the shared empty function 0x00479030.
// STUB: LEGORACERS2 0x004bc020
CheckPointSupervisor::~CheckPointSupervisor()
{
	m_vtable = &g_checkPointSupervisorDispatch.m_base;
}

// Retail 0x004bc050 (slot +0x10; inside the inventory entry at 0x004bc020).
// Outside development mode the supervisor creates and sets up its lap timers.
static void __fastcall InitializeCheckPointSupervisor(GameObject* p_object, void*)
{
	CheckPointSupervisor* supervisor = (CheckPointSupervisor*) p_object;
	if ((supervisor->m_flags & 0x800000) == 0 && GetApplication()->IsDevelopmentMode() == FALSE) {
		CharBuffer24 empty(g_checkPointEmptyName);
		CharBuffer24 name("Lap Timer Manager");
		GameObjectTemplate timerTemplate;
		timerTemplate.m_flags = 0;
		timerTemplate.m_first = name;
		timerTemplate.m_second = empty;
		void* storage = AllocateHeapMemory(sizeof(LapTimerManager));
		GameObject* timers = storage != NULL ? new (storage) LapTimerManager(&timerTemplate) : NULL;
		supervisor->m_lapTimers = timers;
		timers->m_flags |= 0x400000;
	}
	supervisor->Initialize();
	if (GetApplication()->IsDevelopmentMode() == FALSE) {
		supervisor->m_lapTimers->m_vtable->m_initialize(supervisor->m_lapTimers, NULL);
	}
}

// PS2 cCheckPointSupervisor::ShutDownObject.
// STUB: LEGORACERS2 0x004bc110
void __fastcall CheckPointSupervisorShutDownObject(GameObject* p_object, void*)
{
	CheckPointSupervisor* supervisor = (CheckPointSupervisor*) p_object;
	if (GetApplication()->IsDevelopmentMode() == FALSE) {
		DecompThiscallVoid(&supervisor->m_lapTimers->m_vtable->m_remove, supervisor->m_lapTimers);
	}
	supervisor->Remove();
	if (GetApplication()->IsDevelopmentMode() == FALSE && supervisor->m_lapTimers != NULL) {
		DecompThiscall(&supervisor->m_lapTimers->m_vtable->m_destroy, supervisor->m_lapTimers, 1);
	}
}

// Clears every racer's progress; the next update only records positions.
// FUNCTION: LEGORACERS2 0x004bc160
void CheckPointSupervisor::Restart()
{
	for (LegoS32 racer = 0; racer < m_racerCount; racer++) {
		m_racers[racer].Reset();
	}
	m_finishedCount = 0;
	m_restart = 1;
}

// Retail 0x004bc1c0 (slot +0x18; inside the inventory entry at 0x004bc160).
// For every racer still racing: tests the gates that may follow its last one,
// tracks the nearest, updates progress and laps; then moves one racer up a
// place per frame (a single bubble pass over the places from the first
// unfinished one), highlights the leader's next gates and stores positions.
static LegoU32 __fastcall UpdateCheckPointSupervisor(GameObject* p_object, void*, LegoU32 p_frame)
{
	CheckPointSupervisor* supervisor = (CheckPointSupervisor*) p_object;
	if (supervisor->m_checkPointCount == 0) {
		return 0;
	}
	if (g_checkPointDebugDraw != 0) {
		supervisor->DrawDebug();
	}

	if (supervisor->m_restart == 0) {
		LegoS32 firstUnfinished = 0;
		supervisor->m_finishedCount = 0;
		for (LegoS32 index = 0; index < supervisor->m_racerCount; index++) {
			CheckPointRacer* record = &supervisor->m_racers[index];
			record->m_events = 0;
			if (record->m_lap > record->m_lapLimit) {
				supervisor->m_finishedCount++;
				if (record->m_place >= firstUnfinished) {
					firstUnfinished = record->m_place;
				}
				continue;
			}

			LegoS32 place = record->m_place;
			if (place == 0) {
				place = index + 1;
			}
			g_checkPointRacerOrder[place - 1] = index;

			LegoS32 current = record->m_checkPoint;
			const LegoS32* candidates;
			LegoS32 candidateCount;
			if (current == 0) {
				candidates = &supervisor->m_startCheckPoint;
				candidateCount = 1;
			}
			else {
				candidates = supervisor->GetCheckPoint(current)->m_next;
				candidateCount = 4;
			}

			LegoBool32 crossed = FALSE;
			LegoS32 nearest = 0;
			LegoFloat nearestDistance = 1e12f;
			for (LegoS32 candidate = 0; candidate < candidateCount; candidate++) {
				if (candidates[candidate] == 0) {
					continue;
				}
				LegoFloat distance;
				if (supervisor->GetCheckPoint(candidates[candidate])->TestCrossing(record, p_frame, &distance) != 0) {
					record->m_checkPoint = candidates[candidate];
					record->m_events |= 1;
					crossed = TRUE;
					nearest = candidates[candidate];
					nearestDistance = 0.0f;
					break;
				}
				if (!(distance < 1e12f)) {
					distance = 1e12f;
				}
				if (distance < nearestDistance) {
					nearestDistance = distance;
					nearest = candidates[candidate];
				}
			}

			record->m_nextCheckPoint = nearest;
			record->m_nextDistance = (LegoFloat) sqrt(nearestDistance);
			record->m_toNext = supervisor->GetCheckPoint(nearest)->m_center;
			const Vector3* position = GetTargetPosition((LegoU8*) record->m_racer + 0x58);
			record->m_toNext.m_x -= position->m_x;
			record->m_toNext.m_y -= position->m_y;
			record->m_toNext.m_z -= position->m_z;
			record->m_toNextNormalized = 0;
			record->m_progress = supervisor->ComputeProgress(current, nearest, record->m_nextDistance, crossed);
			if (crossed && nearest == supervisor->m_startCheckPoint) {
				record->CompleteLap(supervisor->m_lapCount, supervisor->m_endless);
			}
		}

		LegoS32 placed = supervisor->m_placedRacerCount;
		if (placed > 0 && firstUnfinished <= placed - 1) {
			LegoS32 slot = firstUnfinished;
			while (slot != placed - 1) {
				LegoS32 ahead = g_checkPointRacerOrder[slot];
				LegoS32 behind = g_checkPointRacerOrder[slot + 1];
				CheckPointRacer* aheadRecord = &supervisor->m_racers[ahead];
				CheckPointRacer* behindRecord = &supervisor->m_racers[behind];
				if ((LegoFloat) aheadRecord->m_lap + aheadRecord->m_progress <
					(LegoFloat) behindRecord->m_lap + behindRecord->m_progress) {
					g_checkPointRacerOrder[slot] = behind;
					g_checkPointRacerOrder[slot + 1] = ahead;
				}
				slot++;
				supervisor->m_racers[g_checkPointRacerOrder[slot - 1]].m_place = slot;
				if (slot > placed - 1) {
					break;
				}
			}
			if (slot == placed - 1) {
				supervisor->m_racers[g_checkPointRacerOrder[slot]].m_place = placed;
			}
		}

		if (supervisor->m_placedRacerCount != 0) {
			for (LegoS32 gate = 1; gate <= supervisor->m_checkPointCount; gate++) {
				CheckPoint* checkPoint = supervisor->GetCheckPoint(gate);
				checkPoint->GetBinding()->m_model = checkPoint->m_model;
			}
			CheckPointRacer* leader = &supervisor->m_racers[0];
			if (leader->m_lap <= supervisor->m_lapCount) {
				const LegoS32* next;
				LegoS32 nextCount;
				if (leader->m_checkPoint == 0) {
					next = &supervisor->m_startCheckPoint;
					nextCount = 1;
				}
				else {
					next = supervisor->GetCheckPoint(leader->m_checkPoint)->m_next;
					nextCount = 4;
				}
				for (LegoS32 highlight = 0; highlight < nextCount; highlight++) {
					if (next[highlight] != 0) {
						CheckPoint* nextGate = supervisor->GetCheckPoint(next[highlight]);
						nextGate->GetBinding()->m_model = nextGate->m_highlightModel;
					}
				}
			}
		}
	}

	for (LegoS32 store = 0; store < supervisor->m_racerCount; store++) {
		CheckPointRacer* stored = &supervisor->m_racers[store];
		if (stored->m_racer != NULL) {
			stored->m_position = *GetTargetPosition((LegoU8*) stored->m_racer + 0x58);
		}
	}
	supervisor->m_restart = 0;
	return 1;
}

// Retail 0x004bc580 is the already matched FUN_004bc580 (cardisplay.cpp),
// which stores the gate at +0x68 + index * 4, the same slot as below.
void __fastcall FUN_004bc580(void* p_this, void*, void* p_entry);
inline void CheckPointSupervisor::RegisterCheckPoint(CheckPoint* p_checkPoint)
{
	FUN_004bc580(this, NULL, p_checkPoint);
}

// Reuses the racer's record or takes the next free one; a new record gets a
// lap timer for up to nine laps and five best laps.
// STUB: LEGORACERS2 0x004bc5a0
CheckPointRacer* CheckPointSupervisor::AddRacer(GameObject* p_racer, LegoBool32 p_placed)
{
	LegoBool32 existing = TRUE;
	CheckPointRacer* record = NULL;
	for (LegoS32 index = 0; index < m_racerCount; index++) {
		if (m_racers[index].m_racer == p_racer) {
			record = &m_racers[index];
			break;
		}
	}
	if (record == NULL) {
		record = &m_racers[m_racerCount];
		existing = FALSE;
	}
	record->m_racer = p_racer;
	if (p_racer != NULL) {
		record->m_position = *GetTargetPosition((LegoU8*) p_racer + 0x58);
	}
	record->m_checkPoint = 0;
	record->m_lap = 0;
	record->m_lapLimit = m_lapCount;
	record->m_progress = 0.0f;
	if (!existing) {
		record->m_place = 0;
		LegoS32 best = m_lapCount / 2 + 1;
		if (best >= 5) {
			best = 5;
		}
		LegoS32 laps = m_lapCount;
		if (laps >= 9) {
			laps = 9;
		}
		record->m_timer = ((LapTimerManager*) m_lapTimers)->Allocate(laps, best);
		m_racerCount++;
		if (p_placed) {
			m_placedRacerCount++;
		}
	}
	return record;
}

// PS2 CheckPointSupervisor::ChangeRegisteredObject.
// STUB: LEGORACERS2 0x004bc690
void CheckPointSupervisor::ChangeRacer(GameObject* p_racer, GameObject* p_replacement)
{
	for (LegoS32 index = 0; index < m_racerCount; index++) {
		if (m_racers[index].m_racer == p_racer) {
			CheckPointRacer* record = &m_racers[index];
			record->m_racer = p_replacement;
			if (p_replacement != NULL) {
				record->m_position = *GetTargetPosition((LegoU8*) p_replacement + 0x58);
			}
			return;
		}
	}
}

// Clears every racer's timer and pauses it.
// STUB: LEGORACERS2 0x004bc700
void CheckPointSupervisor::StopTimers()
{
	for (LegoS32 index = 0; index < m_racerCount; index++) {
		LapTimer* timer = m_racers[index].m_timer;
		if (timer != NULL) {
			timer->m_raceFraction = 0.0f;
			timer->m_raceSeconds = 0.0f;
			timer->m_lapFraction = 0.0f;
			timer->m_lapSeconds = 0.0f;
			timer->m_bestCount = 0;
			timer->m_lapTimeCount = 0;
			if (timer->m_paused == 0) {
				timer->m_paused = 1;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x004bc760
void CheckPointSupervisor::StartTimers()
{
	for (LegoS32 index = 0; index < m_racerCount; index++) {
		LapTimer* timer = m_racers[index].m_timer;
		if (timer != NULL && timer->m_paused != 0) {
			timer->m_paused = 0;
		}
	}
}

// Lap fraction of a racer heading from gate p_current to gate p_next at
// p_distance from it: before the start it falls from 1 by 1/10000 per unit;
// otherwise it runs from the last gate's value to the next one's (1 for the
// start line) as the distance shrinks.
// STUB: LEGORACERS2 0x004bc7a0
LegoFloat CheckPointSupervisor::ComputeProgress(
	LegoS32 p_current,
	LegoS32 p_next,
	LegoFloat p_distance,
	LegoBool32 p_crossed
)
{
	if (p_current == 0) {
		LegoFloat beforeStart = 1.0f - p_distance * 0.0001f;
		if (beforeStart < 0.0f) {
			return 0.0f;
		}
		return beforeStart;
	}
	LegoFloat target = GetCheckPoint(p_next)->m_progress;
	if (p_crossed) {
		return target;
	}
	if (p_next == m_startCheckPoint) {
		target = 1.0f;
	}
	CheckPoint* from = GetCheckPoint(p_current);
	LegoFloat start = from->m_progress;
	LegoS32 link;
	for (link = 0; link < 4; link++) {
		if (from->m_next[link] == p_next) {
			break;
		}
	}
	// Without a link, retail reads the word after the scales: m_progress.
	LegoFloat scale = link < 4 ? from->m_nextScale[link] : from->m_progress;
	LegoFloat closeness = 1.0f - scale * p_distance;
	if (closeness < 0.0f) {
		closeness = 0.0f;
	}
	return (target - start) * closeness + start;
}

// Development mode: a yellow rod (debug visualisation cylinder of radius
// 0.2) from each gate to each of its following gates, 3 units above them.
// Fork change: retail tests development mode only; ShouldDrawDebugShapes
// also lets the fork's "/showcheckpoints" and "/editorview" draw the links.
// STUB: LEGORACERS2 0x004bc860
void CheckPointSupervisor::DrawDebug()
{
	if (m_checkPointCount == 0 || ShouldDrawDebugShapes() == FALSE) {
		return;
	}

	VizColour colour;
	colour.m_blue = 0;
	colour.m_red = 0xff;
	colour.m_green = 0xff;
	colour.m_alpha = 0xff;
	VizSetColour(&colour);
	for (LegoS32 index = 1; index <= m_checkPointCount; index++) {
		CheckPoint* checkPoint = GetCheckPoint(index);
		Vector3 from = *GetTargetPosition(checkPoint->m_lifecycle0x54);
		from.m_y += 3.0f;
		for (LegoS32 link = 0; link < 4; link++) {
			LegoS32 next = checkPoint->m_next[link];
			if (next == 0 || next > m_checkPointCount) {
				continue;
			}
			Vector3 to = *GetTargetPosition(GetCheckPoint(next)->m_lifecycle0x54);
			to.m_y += 3.0f;
			LegoFloat dx = from.m_x - to.m_x;
			LegoFloat dy = from.m_y - to.m_y;
			LegoFloat dz = from.m_z - to.m_z;
			LegoFloat distanceSquared = dz * dz + dy * dy + dx * dx;
			if (distanceSquared >= 0.01f) {
				to.m_x -= from.m_x;
				to.m_y -= from.m_y;
				to.m_z -= from.m_z;
				to.Normalize();
				VizDrawCylinder(&from, &to, 0.2f, (LegoFloat) sqrt(distanceSquared));
			}
		}
	}
}

// STUB: LEGORACERS2 0x004bca20
CheckPointRacer* CheckPointRacer::Construct(GameObject* p_racer, LegoS32 p_checkPoint)
{
	m_checkPoint = p_checkPoint;
	m_racer = p_racer;
	m_nextCheckPoint = 0;
	m_nextDistance = 0.0f;
	m_toNext.m_x = 0.0f;
	m_toNext.m_y = 0.0f;
	m_toNext.m_z = 0.0f;
	m_toNextNormalized = 0;
	m_lap = 0;
	m_progress = 0.0f;
	m_events = 0;
	m_place = 0;
	m_timer = NULL;
	if (p_racer != NULL && m_racer != NULL) {
		m_position = *GetTargetPosition((LegoU8*) m_racer + 0x58);
	}
	return this;
}

// STUB: LEGORACERS2 0x004bca80
Vector3* CheckPointRacer::GetDirectionToNext()
{
	if (m_toNextNormalized == 0) {
		if (m_nextDistance > 0.001f) {
			LegoFloat inverse = 1.0f / m_nextDistance;
			m_toNext.m_x = inverse * m_toNext.m_x;
			m_toNext.m_y = inverse * m_toNext.m_y;
			m_toNext.m_z = inverse * m_toNext.m_z;
			m_toNextNormalized = 1;
		}
		else {
			m_toNextNormalized = 1;
			m_toNext.m_x = 0.0f;
			m_toNext.m_y = 0.0f;
			m_toNext.m_z = 1.0f;
		}
	}
	return &m_toNext;
}

// STUB: LEGORACERS2 0x004bcb10
void CheckPointRacer::Reset()
{
	if (m_racer != NULL) {
		m_position = *GetTargetPosition((LegoU8*) m_racer + 0x58);
	}
	m_checkPoint = 0;
	m_toNext.m_x = 0.0f;
	m_toNext.m_y = 0.0f;
	m_toNext.m_z = 0.0f;
	m_nextDistance = 0.0f;
	m_lap = 0;
	m_progress = 0.0f;
	m_place = 0;
	LapTimer* timer = m_timer;
	if (timer != NULL) {
		timer->m_raceFraction = 0.0f;
		timer->m_raceSeconds = 0.0f;
		timer->m_lapFraction = 0.0f;
		timer->m_lapSeconds = 0.0f;
		timer->m_bestCount = 0;
		timer->m_lapTimeCount = 0;
	}
}

// The first crossing of the start line starts the race (event 2); later ones
// complete a lap (4, and 8 for a best lap). Past the last lap an endless race
// restarts at lap 1; otherwise the timer stops.
// FUNCTION: LEGORACERS2 0x004bcba0
void CheckPointRacer::CompleteLap(LegoS32 p_lapCount, LegoBool32 p_endless)
{
	if (m_lap > 0) {
		m_events |= 4;
		if (m_timer->CompleteLap()) {
			m_events |= 8;
		}
	}
	else {
		m_events |= 2;
	}
	m_lap++;
	if (m_lap > p_lapCount) {
		if (p_endless) {
			m_lap = 1;
		}
		else if (m_timer->m_paused == 0) {
			m_timer->m_paused = 1;
		}
	}
}

// Retail 0x004bcc40 (inside the inventory entry at 0x004bcc20).
static GameObject* __fastcall ConstructCheckPointSupervisor(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	void* storage = AllocateHeapMemory(sizeof(CheckPointSupervisor));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) CheckPointSupervisor(p_template);
}

// Retail 0x004bcc70 (factory slot +0x0c; inside the inventory entry at
// 0x004bcc20): records older than version 2 are renamed by their layer.
static LegoU32 __stdcall PrepareCheckPointSupervisorRecord(void* p_record, LegoU32*, LegoS32 p_version, LegoU32)
{
	if (p_version < 2) {
		GameObjectTemplate* record = (GameObjectTemplate*) p_record;
		sprintf(record->m_first.m_data, "CP Supervisor %i", (record->m_flags >> 5) & 0xff);
		return 1;
	}
	return 0;
}

// Retail table 0x00536228; slot +0x08 is shared with the secondary render owner.
// GLOBAL: LEGORACERS2 0x00536228
static const GameObjectFactoryDispatch g_checkPointSupervisorFactoryDispatch = {
	&GetCheckPointFactoryClassName,
	&ConstructCheckPointSupervisor,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GetFileStorageMode,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*, LegoU32, LegoU32, LegoU32, LegoU32)) &PrepareCheckPointSupervisorRecord
};

// Registered by the static initializer at 0x004bcc20.
// GLOBAL: LEGORACERS2 0x0067a028
static CheckPointFactoryRegistration g_checkPointSupervisorFactoryRegistration = CheckPointFactoryRegistration("cCheckPointSupervisor", &g_checkPointSupervisorFactoryDispatch);

// Retail 0x004bcce0 (inside the inventory entry at 0x004bccc0).
static GameObject* __fastcall ConstructCheckPoint(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(CheckPoint));
	if (storage == NULL) {
		return NULL;
	}
	return ((CheckPoint*) storage)->Construct((CheckPointTemplate*) p_template);
}

// Retail 0x004bcd10 (factory slot +0x0c; inside the inventory entry at
// 0x004bccc0): a version 0 record of 0x3c bytes grows to 0xfc with eight
// empty names after its first 0x3c bytes.
static LegoU32 __stdcall PrepareCheckPointRecord(
	void* p_record,
	LegoU32* p_recordSize,
	LegoU32 p_version,
	LegoU32 p_availableBytes
)
{
	if (p_version != 0 || *p_recordSize != 0x3c || p_availableBytes < 0xfc) {
		return 0;
	}
	CharBuffer24* names = (CharBuffer24*) ((LegoU8*) p_record + 0x3c);
	for (LegoS32 name = 0; name < 8; name++) {
		CharBuffer24 empty;
		names[name] = empty;
	}
	*p_recordSize = 0xfc;
	return 1;
}

// Retail table 0x00536238.
// GLOBAL: LEGORACERS2 0x00536238
static const GameObjectFactoryDispatch g_checkPointFactoryDispatch = {
	&GetCheckPointFactoryClassName,
	&ConstructCheckPoint,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*, LegoU32, LegoU32, LegoU32, LegoU32)) &PrepareCheckPointRecord
};

// Registered by the static initializer at 0x004bccc0.
// GLOBAL: LEGORACERS2 0x0067a008
static CheckPointFactoryRegistration g_checkPointFactoryRegistration = CheckPointFactoryRegistration("cCheckPoint", &g_checkPointFactoryDispatch);

// ---------------------------------------------------------------------------
// Lap timers

GameObject* __fastcall DestroyLapTimer(GameObject* p_object, void*, LegoU32 p_flags);
void __fastcall InitializeLapTimer(GameObject* p_object, void*);
static LegoU32 __fastcall UpdateLapTimer(GameObject* p_object, void*, LegoU32 p_frame);
static LegoU32 __fastcall GetLapTimerSize(GameObject*, void*);

// GLOBAL: LEGORACERS2 0x005363d8
static const SizedObjectDispatch g_lapTimerDispatch = {
	{&DestroyLapTimer,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeLapTimer,
	 &GameObjectBaseZero,
	 &UpdateLapTimer,
	 &GameObjectBaseRemove,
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
	 &GameObjectBaseNoOpOneArgument},
	&GetLapTimerSize
};

// STUB: LEGORACERS2 0x004c17b0
LapTimer::LapTimer(GameObjectTemplate* p_template) : GameObject(0x900, p_template, NULL)
{
	const LapTimerTemplate* source = (const LapTimerTemplate*) p_template;
	m_paused = 1;
	m_raceSeconds = 0.0f;
	m_raceFraction = 0.0f;
	m_lapSeconds = 0.0f;
	m_lapFraction = 0.0f;
	m_lastLap = 0.0f;
	m_unk0x70 = 0;
	m_lapCapacity = source->m_lapCapacity;
	m_lapTimeCount = 0;
	m_lapTimes = NULL;
	m_bestCount = 0;
	m_bestTimes = NULL;
	m_bestCapacity = source->m_bestCapacity;
	m_vtable = &g_lapTimerDispatch.m_base;
}

// Retail 0x004c1820 (slot +0x50; inside the inventory entry at 0x004c17b0).
static LegoU32 __fastcall GetLapTimerSize(GameObject*, void*)
{
	return sizeof(LapTimer);
}

// Retail 0x004c1830 (slot +0x18; inside the inventory entry at 0x004c17b0):
// adds the frame time to the race and lap clocks, carrying whole seconds.
static LegoU32 __fastcall UpdateLapTimer(GameObject* p_object, void*, LegoU32 p_frame)
{
	LapTimer* timer = (LapTimer*) p_object;
	if (timer->m_paused != 0) {
		return 0;
	}
	LegoFloat delta = FrameToFloat(p_frame);
	timer->m_raceFraction += delta;
	while (timer->m_raceFraction > 1.0f) {
		timer->m_raceFraction -= 1.0f;
		timer->m_raceSeconds += 1.0f;
	}
	timer->m_lapFraction += delta;
	while (timer->m_lapFraction > 1.0f) {
		timer->m_lapFraction -= 1.0f;
		timer->m_lapSeconds += 1.0f;
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x004c18c0
GameObject* __fastcall DestroyLapTimer(GameObject* p_object, void*, LegoU32 p_flags)
{
	((LapTimer*) p_object)->~LapTimer();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// The capacities are read again from the record (the manager's stack
// template, still live when the manager sets its timers up).
// FUNCTION: LEGORACERS2 0x004c18e0
void __fastcall InitializeLapTimer(GameObject* p_object, void*)
{
	LapTimer* timer = (LapTimer*) p_object;
	timer->Initialize();
	timer->m_paused = 1;
	timer->m_lastLap = 0.0f;
	timer->m_unk0x70 = 0;
	timer->m_lapTimeCount = 0;
	timer->m_bestCount = 0;
	timer->m_lapTimes = NULL;
	timer->m_bestTimes = NULL;
	const LapTimerTemplate* source = (const LapTimerTemplate*) timer->m_template;
	timer->m_bestCapacity = source->m_bestCapacity;
	timer->m_lapCapacity = source->m_lapCapacity;
}

// FUNCTION: LEGORACERS2 0x004c1920
LapTimer::~LapTimer()
{
	m_vtable = &g_lapTimerDispatch.m_base;
}

// Records the lap time, inserts it among the best times, and returns whether
// it beats the previous best.
// STUB: LEGORACERS2 0x004c1930
LegoBool32 LapTimer::CompleteLap()
{
	LegoFloat lap = m_lapFraction + m_lapSeconds;
	LegoBool32 best = FALSE;
	if (m_bestCount == 0 || lap < m_bestTimes[0]) {
		best = TRUE;
	}
	if (m_lapTimeCount < m_lapCapacity) {
		m_lapTimes[m_lapTimeCount] = lap;
		m_lapTimeCount++;
	}
	if (m_bestCount < m_bestCapacity || (m_bestCount > 0 && lap < m_bestTimes[m_bestCount - 1])) {
		LegoFloat* slot = &m_bestTimes[m_bestCount];
		if (m_bestCount == m_bestCapacity) {
			slot--;
		}
		LegoFloat* before = slot - 1;
		while (before >= m_bestTimes && lap < *before) {
			*slot = *before;
			before--;
			slot--;
		}
		*slot = lap;
		if (m_bestCount < m_bestCapacity) {
			m_bestCount++;
		}
	}
	m_lastLap = lap;
	m_lapSeconds = 0.0f;
	m_lapFraction = 0.0f;
	return best;
}

static void __fastcall InitializeLapTimerManager(GameObject* p_object, void*);
static void __fastcall RemoveLapTimerManager(GameObject* p_object, void*);
static LegoU32 __fastcall GetLapTimerManagerSize(GameObject*, void*);

// Retail table 0x0053642c. Slot +0x14 returns 0.
static const SizedObjectDispatch g_lapTimerManagerDispatch = {
	{&GameObjectBaseDestroy,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeLapTimerManager,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroOneArgument,
	 &RemoveLapTimerManager,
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
	 &GameObjectBaseNoOpOneArgument},
	&GetLapTimerManagerSize
};

// PS2 LapTimerManager.
// STUB: LEGORACERS2 0x004c1a10
LapTimerManager::LapTimerManager(GameObjectTemplate* p_template) : GameObject(0x900, p_template, NULL)
{
	m_storage = NULL;
	m_storageUsed = 0;
	m_vtable = &g_lapTimerManagerDispatch.m_base;
	memset(m_timers, 0, sizeof(m_timers));
}

// Retail 0x004c1a50 (slot +0x50; inside the inventory entry at 0x004c1a10).
static LegoU32 __fastcall GetLapTimerManagerSize(GameObject*, void*)
{
	return sizeof(LapTimerManager);
}

// Retail 0x004c1a60 (slot +0x10; inside the inventory entry at 0x004c1a10):
// creates the time storage and the timers "Lap Timer 0".."Lap Timer 7"
// (owned by the manager, flag 0x400000), then sets the timers up.
static void __fastcall InitializeLapTimerManager(GameObject* p_object, void*)
{
	LapTimerManager* manager = (LapTimerManager*) p_object;
	LapTimerTemplate timerTemplate;
	if ((manager->m_flags & 0x800000) == 0) {
		manager->m_storage = (LegoFloat*) GetMemoryHeap()->Allocate(0x1e0, "LapTimesMemStore");
		GameObjectTemplate base;
		base.m_flags = 0xe;
		base.m_first = CharBuffer24(g_checkPointEmptyName);
		base.m_second = manager->m_first;
		timerTemplate.m_base = base;
		timerTemplate.m_lapCapacity = 0;
		timerTemplate.m_bestCapacity = 0;
		for (LegoS32 index = 0; index < 8; index++) {
			LegoChar name[24];
			sprintf(name, "Lap Timer %d", index);
			timerTemplate.m_base.m_first = CharBuffer24(name);
			void* storage = AllocateHeapMemory(sizeof(LapTimer));
			LapTimer* timer = storage != NULL ? new (storage) LapTimer(&timerTemplate.m_base) : NULL;
			manager->m_timers[index] = timer;
			timer->m_flags |= 0x400000;
		}
	}
	manager->Initialize();
	for (LegoS32 setup = 0; setup < 8; setup++) {
		manager->m_timers[setup]->m_vtable->m_initialize(manager->m_timers[setup], NULL);
	}
}

// Retail 0x004c1b80 (slot +0x1c; inside the inventory entry at 0x004c1a10).
static void __fastcall RemoveLapTimerManager(GameObject* p_object, void*)
{
	LapTimerManager* manager = (LapTimerManager*) p_object;
	LegoS32 index;
	for (index = 7; index >= 0; index--) {
		manager->m_timers[index]->m_vtable->m_remove(manager->m_timers[index], NULL);
	}
	manager->Remove();
	for (index = 7; index >= 0; index--) {
		if (manager->m_timers[index] != NULL) {
			manager->m_timers[index]->m_vtable->m_destroy(manager->m_timers[index], NULL, 1);
		}
	}
	GetMemoryHeap()->Free(manager->m_storage);
}

// Hands out the first free timer (flag 4 or 0x10) with fresh storage.
// STUB: LEGORACERS2 0x004c1be0
LapTimer* LapTimerManager::Allocate(LegoS32 p_lapCapacity, LegoS32 p_bestCapacity)
{
	for (LegoS32 index = 0; index < 8; index++) {
		LapTimer* timer = m_timers[index];
		if ((LegoU8) ((timer->m_flags & 4) | ((timer->m_flags >> 2) & 4)) != 0) {
			AssignStorage(timer, p_lapCapacity, p_bestCapacity);
			timer->m_raceFraction = 0.0f;
			timer->m_raceSeconds = 0.0f;
			timer->m_lapFraction = 0.0f;
			timer->m_lapSeconds = 0.0f;
			timer->m_bestCount = 0;
			timer->m_lapTimeCount = 0;
			if ((timer->m_flags & 4) != 0) {
				timer->m_flags &= ~4u;
			}
			return timer;
		}
	}
	return NULL;
}

// FUNCTION: LEGORACERS2 0x004c1c50
void LapTimerManager::AssignStorage(LapTimer* p_timer, LegoS32 p_lapCapacity, LegoS32 p_bestCapacity)
{
	if (p_lapCapacity > 0) {
		p_timer->m_lapTimes = &m_storage[m_storageUsed];
		m_storageUsed += p_lapCapacity;
	}
	if (p_bestCapacity > 0) {
		p_timer->m_bestTimes = &m_storage[m_storageUsed];
		m_storageUsed += p_bestCapacity;
	}
	p_timer->m_lapCapacity = p_lapCapacity;
	p_timer->m_bestCapacity = p_bestCapacity;
}

#undef CHECKPOINT_CALLBACK

// Fork code, not in retail ("/editorview", "/showcheckpoints"; see
// render/debug/editorview.h): adds the links of every checkpoint supervisor
// (DrawDebug) to the debug visualisation. PrepareDebugVisualisationFrame
// calls this once per drawn frame, so the links show in every frame;
// through the supervisor's update (g_checkPointDebugDraw) they would only be
// added in frames with a simulation step and flicker otherwise. Answers the
// number of supervisors with checkpoints.
LegoS32 AddCheckPointLinkShapes()
{
	LegoS32 supervisors = 0;
	for (LegoS32 index = 0; index < g_gameObjectCount; index++) {
		GameObject* object = g_gameObjects[index];
		if (object->m_vtable != &g_checkPointSupervisorDispatch.m_base) {
			continue;
		}
		CheckPointSupervisor* supervisor = (CheckPointSupervisor*) object;
		if (supervisor->m_checkPointCount != 0) {
			supervisors++;
			supervisor->DrawDebug();
		}
	}
	return supervisors;
}
