#include "game/world/killspheresupervisor.h"

#include "core/application/application.h"
#include "core/strings/charbuffer24.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "render/debug/editorview.h"
#include "render/debug/visualisation.h"

#include <new.h>
#include <string.h>

struct KillSphere : GameObject {
	Vector3 m_position;        // 0x58
	LegoFloat m_radius;        // 0x64
	LegoFloat m_radiusSquared; // 0x68
	LegoU8 m_layer;            // 0x6c
};
DECOMP_SIZE_ASSERT(KillSphere, 0x70);

struct KillBox : GameObject {
	Vector3 m_position;   // 0x58
	Vector3 m_size;       // 0x64
	Vector3 m_halfSize;   // 0x70
	LegoU8 m_layer;       // 0x7c
	Vector3* m_debugMesh; // 0x80, development mode only: the 8 world-space corners

	LegoBool32 Contains(const Vector3* p_position) const;
};
DECOMP_SIZE_ASSERT(KillBox, 0x84);

static LegoU32 __fastcall KillSphereSupervisorAllocationSize(GameObject*, void*);
static void __fastcall InitializeKillSphereSupervisor(GameObject*, void*);
static void __fastcall RemoveKillSphereSupervisor(GameObject*, void*);

// GLOBAL: LEGORACERS2 0x00535d18
const KillSphereSupervisorDispatch g_killSphereSupervisorDispatch = {
	{
		&GameObjectBaseDestroy,
		&GameObjectBaseApplyChildTransform,
		&GameObjectBaseNoOp,
		&GameObjectBaseNoOp,
		&InitializeKillSphereSupervisor,
		&GameObjectBaseZero,
		&GameObjectBaseZeroOneArgument,
		&RemoveKillSphereSupervisor,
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
		&GameObjectBaseNoOpOneArgument,
	},
	&KillSphereSupervisorAllocationSize,
};

// Retail 0x0048e510 is slot +0x50 of the ThunderBall weapon table (object size
// 0x258), which this body equals; the linker folds the two in the rebuild, so
// the claim is verified by bytes (reccmp/folded-functions.csv).
// FUNCTION: LEGORACERS2 0x0048e510 FOLDED
static LegoU32 __fastcall KillSphereSupervisorAllocationSize(GameObject*, void*)
{
	return sizeof(KillSphereSupervisor);
}

// True when the point is strictly inside the box on all three axes.
// FUNCTION: LEGORACERS2 0x004b53a0
LegoBool32 KillBox::Contains(const Vector3* p_position) const
{
	Vector3 offset = *p_position;
	offset.m_x -= m_position.m_x;
	offset.m_y -= m_position.m_y;
	offset.m_z -= m_position.m_z;
	if (offset.m_x < 0.0f) {
		offset.m_x = -offset.m_x;
	}
	if (offset.m_y < 0.0f) {
		offset.m_y = -offset.m_y;
	}
	if (offset.m_z < 0.0f) {
		offset.m_z = -offset.m_z;
	}
	if (offset.m_x < m_halfSize.m_x && offset.m_y < m_halfSize.m_y && offset.m_z < m_halfSize.m_z) {
		return TRUE;
	}
	return FALSE;
}

// FUNCTION: LEGORACERS2 0x004b5460
KillSphereSupervisor::KillSphereSupervisor(GameObjectTemplate* p_template)
	: GameObject(e_gameObjectClass8, p_template, NULL)
{
	m_vtable = &g_killSphereSupervisorDispatch.m_base;
}

// STUB: LEGORACERS2 0x004b5490
void KillSphereSupervisor::Initialize()
{
	memset(m_firstObjects, 0, sizeof(m_firstObjects));
	memset(m_secondObjects, 0, sizeof(m_secondObjects));
	GameObject::Initialize();
}

// FUNCTION: LEGORACERS2 0x004b54c0
void KillSphereSupervisor::Remove()
{
	for (LegoS32 index = 0; index < 64; ++index) {
		if (m_firstObjects[index] != NULL) {
			DecompThiscallVoid(&m_firstObjects[index]->m_vtable->m_remove, m_firstObjects[index]);
		}
	}
	for (LegoS32 second = 0; second < 64; ++second) {
		if (m_secondObjects[second] != NULL) {
			DecompThiscallVoid(&m_secondObjects[second]->m_vtable->m_remove, m_secondObjects[second]);
		}
	}
	GameObject::Remove();
}

// Spheres register in the first list and boxes in the second, each in the
// first free slot; removal clears every slot holding the object.
// FUNCTION: LEGORACERS2 0x004b5510
void KillSphereSupervisor::AddSphere(GameObject* p_sphere)
{
	for (LegoS32 index = 0; index < 64; index++) {
		if (m_firstObjects[index] == NULL) {
			m_firstObjects[index] = p_sphere;
			index = 64;
		}
	}
}

// FUNCTION: LEGORACERS2 0x004b5540
void KillSphereSupervisor::AddBox(GameObject* p_box)
{
	for (LegoS32 index = 0; index < 64; index++) {
		if (m_secondObjects[index] == NULL) {
			m_secondObjects[index] = p_box;
			index = 64;
		}
	}
}

// FUNCTION: LEGORACERS2 0x004b5570
void KillSphereSupervisor::RemoveSphere(GameObject* p_sphere)
{
	for (LegoS32 index = 0; index < 64; index++) {
		if (m_firstObjects[index] == p_sphere) {
			m_firstObjects[index] = NULL;
		}
	}
}

// FUNCTION: LEGORACERS2 0x004b5590
void KillSphereSupervisor::RemoveBox(GameObject* p_box)
{
	for (LegoS32 index = 0; index < 64; index++) {
		if (m_secondObjects[index] == p_box) {
			m_secondObjects[index] = NULL;
		}
	}
}

// True when the point is inside any registered kill sphere (closer to its
// centre than the radius) or kill box. A racer's update hands its AI object
// back to the track (slot +0x60) when its mobile is in one.
// STUB: LEGORACERS2 0x004b55c0
LegoBool32 KillSphereSupervisor::Contains(const Vector3* p_position)
{
	LegoBool32 inside = FALSE;
	for (LegoS32 index = 0; index < 64 && inside == FALSE; index++) {
		KillSphere* sphere = (KillSphere*) m_firstObjects[index];
		if (sphere != NULL) {
			LegoFloat x = p_position->m_x - sphere->m_position.m_x;
			LegoFloat y = p_position->m_y - sphere->m_position.m_y;
			LegoFloat z = p_position->m_z - sphere->m_position.m_z;
			if (z * z + y * y + x * x < sphere->m_radiusSquared) {
				inside = TRUE;
			}
		}
	}
	for (LegoS32 second = 0; second < 64 && inside == FALSE; second++) {
		KillBox* box = (KillBox*) m_secondObjects[second];
		if (box != NULL && box->Contains(p_position)) {
			inside = TRUE;
		}
	}
	return inside;
}

GameObject* __fastcall ConstructKillSphereSupervisor(void* p_storage, void*, GameObjectTemplate* p_template)
{
	return new (p_storage) KillSphereSupervisor(p_template);
}

static void __fastcall InitializeKillSphereSupervisor(GameObject* p_object, void*)
{
	((KillSphereSupervisor*) p_object)->Initialize();
}

static void __fastcall RemoveKillSphereSupervisor(GameObject* p_object, void*)
{
	((KillSphereSupervisor*) p_object)->Remove();
}

// Retail: mov eax, dword ptr [esp + 4] ; mov edx, dword ptr [eax + 0x5c] ; mov dword ptr [ecx + edx*4 + 0x58], eax ; ret 4
// FUNCTION: LEGORACERS2 0x004b60c0
void __fastcall FUN_004b60c0(void* p_this, void*, void* p_entry)
{
	*(void**) ((LegoU8*) p_this + *(LegoS32*) ((LegoU8*) p_entry + 0x5c) * 4 + 0x58) = p_entry;
}

// ---------------------------------------------------------------------------
// Kill zones: a car entering one is put back on the track. Spheres
// ("cKillSphere") and boxes ("cKillBox") register with the
// "KillSphereSupervisor" the game controller creates. Their per-frame slot
// only draws debug shapes in development mode.

GameObject* __cdecl FindGameObjectByName(const LegoChar* p_name, LegoU32 p_unused, const LegoU32* p_typeMask);
LegoU32 __fastcall IsGameObjectDevelopmentOnly(const LegoU32* p_flags, void*);
LegoU32 __fastcall GetNpcTextManagerSize(GameObject*, void*);

// Unit cube corners for the kill box debug mesh.
// GLOBAL: LEGORACERS2 0x00679cc8
Vector3 g_killBoxCorners[8];

// Retail 0x004b4f20 (a static initialiser, the start of that inventory entry).
struct KillBoxCornersInitializer {
	KillBoxCornersInitializer()
	{
		static const LegoFloat c_corners[8][3] = {
			{-1.0f, -1.0f, -1.0f},
			{1.0f, -1.0f, -1.0f},
			{1.0f, -1.0f, 1.0f},
			{-1.0f, -1.0f, 1.0f},
			{-1.0f, 1.0f, -1.0f},
			{1.0f, 1.0f, -1.0f},
			{1.0f, 1.0f, 1.0f},
			{-1.0f, 1.0f, 1.0f},
		};
		for (LegoS32 corner = 0; corner < 8; corner++) {
			g_killBoxCorners[corner].m_x = c_corners[corner][0];
			g_killBoxCorners[corner].m_y = c_corners[corner][1];
			g_killBoxCorners[corner].m_z = c_corners[corner][2];
		}
	}
};
static KillBoxCornersInitializer g_killBoxCornersInitializer;

// Two triangles per face of the corners above.
// GLOBAL: LEGORACERS2 0x0054a14c
LegoU16 g_killBoxIndices[36] = {0, 1, 2, 2, 3, 0, 6, 5, 4, 7, 6, 4, 2, 6, 7, 2, 7, 3,
								4, 5, 1, 0, 4, 1, 5, 6, 2, 5, 2, 1, 4, 3, 7, 0, 3, 4};

// Kill zones are drawn opaque in light blue (PS2 colour 0x80, 0xc8, 0xff
// with alpha 0x80).
inline static void SetKillZoneVizStyle()
{
	VizSetTransparent(0);
	VizColour colour;
	colour.m_green = 0xc8;
	colour.m_red = 0x80;
	colour.m_alpha = 0x80;
	colour.m_blue = 0xff;
	VizSetColour(&colour);
}

static inline KillSphereSupervisor* FindKillSphereSupervisor()
{
	CharBuffer24 name("KillSphereSupervisor");
	return (KillSphereSupervisor*) FindGameObjectByName(name.m_data, 0, NULL);
}

// Retail 0x004b5020 (slot +0x10; inside the inventory entry at 0x004b4f20).
static void __fastcall InitializeKillSphere(GameObject* p_object, void*)
{
	if ((p_object->m_flags & 0x800000) == 0) {
		if (GetApplication()->IsDevelopmentMode() == FALSE) {
			p_object->m_flags |= 4;
			FindKillSphereSupervisor()->AddSphere(p_object);
		}
		else {
			p_object->m_flags &= ~4u;
		}
	}
	p_object->Initialize();
}

// Retail 0x004b50a0 (slot +0x1c).
static void __fastcall RemoveKillSphere(GameObject* p_object, void*)
{
	p_object->Remove();
	if (GetApplication()->IsDevelopmentMode() == FALSE) {
		KillSphereSupervisor* supervisor = FindKillSphereSupervisor();
		if (supervisor != NULL) {
			supervisor->RemoveSphere(p_object);
		}
	}
}

// Retail 0x004b50f0 (slot +0x18): draws the sphere in development mode.
static LegoU32 __fastcall UpdateKillSphere(GameObject* p_object, void*, LegoU32)
{
	KillSphere* sphere = (KillSphere*) p_object;
	if (GetApplication()->IsDevelopmentMode() != FALSE && IsGameObjectDevelopmentOnly(&sphere->m_flags, NULL) == 0) {
		SetKillZoneVizStyle();
		VizDrawSphere(&sphere->m_position, sphere->m_radius);
	}
	return 0;
}

// Retail 0x004b5150 (slot +0x10). Development mode also builds a debug mesh.
static void __fastcall InitializeKillBox(GameObject* p_object, void*)
{
	KillBox* box = (KillBox*) p_object;
	if ((box->m_flags & 0x800000) == 0) {
		// Development mode builds the box's corners in world space for
		// UpdateKillBox and leaves the box out of the supervisor.
		if (GetApplication()->IsDevelopmentMode() != FALSE) {
			box->m_debugMesh =
				(Vector3*) GetMemoryHeap()->Allocate(sizeof(g_killBoxCorners), "KillBox Vis Mesh vertices");
			memcpy(box->m_debugMesh, g_killBoxCorners, sizeof(g_killBoxCorners));
			for (LegoS32 corner = 0; corner < 8; corner++) {
				Vector3* position = &box->m_debugMesh[corner];
				position->m_x *= box->m_size.m_x * 0.5f;
				position->m_y *= box->m_size.m_y * 0.5f;
				position->m_z *= box->m_size.m_z * 0.5f;
				position->m_x += box->m_position.m_x;
				position->m_y += box->m_position.m_y;
				position->m_z += box->m_position.m_z;
			}
			if (box->m_flags & 4) {
				box->m_flags &= ~4u;
			}
		}
		if (GetApplication()->IsDevelopmentMode() == FALSE) {
			box->m_flags |= 4;
			FindKillSphereSupervisor()->AddBox(box);
		}
	}
	box->Initialize();
	box->m_halfSize = box->m_size;
	box->m_halfSize.m_x *= 0.5f;
	box->m_halfSize.m_y *= 0.5f;
	box->m_halfSize.m_z *= 0.5f;
}

// Retail 0x004b52b0 (slot +0x1c).
static void __fastcall RemoveKillBox(GameObject* p_object, void*)
{
	KillBox* box = (KillBox*) p_object;
	box->Remove();
	if (GetApplication()->IsDevelopmentMode() == FALSE) {
		KillSphereSupervisor* supervisor = FindKillSphereSupervisor();
		if (supervisor != NULL) {
			supervisor->RemoveBox(box);
		}
	}
	else if (box->m_debugMesh != NULL) {
		GetMemoryHeap()->Free(box->m_debugMesh);
	}
}

// Retail 0x004b5330 (slot +0x18): draws the box in development mode.
static LegoU32 __fastcall UpdateKillBox(GameObject* p_object, void*, LegoU32)
{
	KillBox* box = (KillBox*) p_object;
	if (GetApplication()->IsDevelopmentMode() != FALSE && IsGameObjectDevelopmentOnly(&box->m_flags, NULL) == 0) {
		SetKillZoneVizStyle();
		VizAddWorldMesh(box->m_debugMesh, g_killBoxIndices, 8, 12);
	}
	return 0;
}

// Retail 0x004b6f30.
static LegoU32 __fastcall GetKillBoxSize(GameObject*, void*)
{
	return sizeof(KillBox);
}

#define KILL_ZONE_DISPATCH(p_initialize, p_update, p_remove, p_size)                                                \
	{{&GameObjectBaseDestroy,                                                                                        \
	  &GameObjectBaseApplyChildTransform,                                                                            \
	  &GameObjectBaseNoOp,                                                                                           \
	  &GameObjectBaseNoOp,                                                                                           \
	  (p_initialize),                                                                                                \
	  &GameObjectBaseTrue,                                                                                           \
	  (p_update),                                                                                                    \
	  (p_remove),                                                                                                    \
	  &GameObjectBaseZero,                                                                                           \
	  &GameObjectBaseZero,                                                                                           \
	  &GameObjectBaseNoOp,                                                                                           \
	  &GameObjectBaseNoOp,                                                                                           \
	  &GameObjectBaseDrawChild,                                                                                      \
	  &GameObjectBaseNoOpOneArgument,                                                                                \
	  &GameObjectBaseZero,                                                                                           \
	  &GameObjectBaseNoOpTwoArguments,                                                                               \
	  &GameObjectBaseZero,                                                                                           \
	  &GameObjectBaseZeroTwoArguments,                                                                               \
	  &GameObjectBaseUpdateRegion,                                                                                   \
	  &GameObjectBaseNoOpOneArgument},                                                                               \
	 (p_size)}

// Retail tables 0x00535ea8 (sphere) and 0x00535f0c (box).
static const KillSphereSupervisorDispatch g_killSphereDispatch =
	KILL_ZONE_DISPATCH(&InitializeKillSphere, &UpdateKillSphere, &RemoveKillSphere, &GetNpcTextManagerSize);
static const KillSphereSupervisorDispatch g_killBoxDispatch =
	KILL_ZONE_DISPATCH(&InitializeKillBox, &UpdateKillBox, &RemoveKillBox, &GetKillBoxSize);

#undef KILL_ZONE_DISPATCH

static const LegoChar* __fastcall GetKillZoneFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004b6df0 (inside the inventory entry at 0x004b6dd0).
static GameObject* __fastcall ConstructKillSphere(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	if ((p_template->m_flags & 4) != 4) {
		p_template->m_flags |= 4;
	}
	KillSphere* sphere = (KillSphere*) AllocateHeapMemory(sizeof(KillSphere));
	if (sphere == NULL) {
		return NULL;
	}
	new (sphere) GameObject(0x900, p_template, NULL);
	sphere->m_vtable = &g_killSphereDispatch.m_base;
	const LegoU8* source = (const LegoU8*) p_template;
	sphere->m_position = *(const Vector3*) (source + 0x34);
	sphere->m_radius = *(const LegoFloat*) (source + 0x40);
	sphere->m_radiusSquared = sphere->m_radius * sphere->m_radius;
	sphere->m_layer = (LegoU8) (p_template->m_flags >> 5);
	return sphere;
}

// Retail 0x004b6ea0 (inside the inventory entry at 0x004b6e80).
static GameObject* __fastcall ConstructKillBox(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	if ((p_template->m_flags & 4) != 4) {
		p_template->m_flags |= 4;
	}
	KillBox* box = (KillBox*) AllocateHeapMemory(sizeof(KillBox));
	if (box == NULL) {
		return NULL;
	}
	new (box) GameObject(0x900, p_template, NULL);
	box->m_debugMesh = NULL;
	box->m_vtable = &g_killBoxDispatch.m_base;
	const LegoU8* source = (const LegoU8*) p_template;
	box->m_position = *(const Vector3*) (source + 0x34);
	box->m_size = *(const Vector3*) (source + 0x40);
	box->m_layer = (LegoU8) (p_template->m_flags >> 5);
	return box;
}

// Retail 0x004b6f70 (inside the inventory entry at 0x004b6f50).
static GameObject* __fastcall ConstructKillSphereSupervisorFromFactory(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	void* storage = AllocateHeapMemory(sizeof(KillSphereSupervisor));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) KillSphereSupervisor(p_template);
}

#define KILL_ZONE_FACTORY(p_construct)                                                                               \
	{&GetKillZoneFactoryClassName,                                                                                   \
	 (p_construct),                                                                                                  \
	 (LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,                                     \
	 &GameObjectFactoryReturnZeroForFourArguments}

// Retail tables 0x00535e98, 0x00535efc and 0x00535f60.
// GLOBAL: LEGORACERS2 0x00535e98
static const GameObjectFactoryDispatch g_killSphereFactoryDispatch = KILL_ZONE_FACTORY(&ConstructKillSphere);
// GLOBAL: LEGORACERS2 0x00535efc
static const GameObjectFactoryDispatch g_killBoxFactoryDispatch = KILL_ZONE_FACTORY(&ConstructKillBox);
// GLOBAL: LEGORACERS2 0x00535f60
static const GameObjectFactoryDispatch g_killSphereSupervisorFactoryDispatch =
	KILL_ZONE_FACTORY(&ConstructKillSphereSupervisorFromFactory);

#undef KILL_ZONE_FACTORY

struct KillZoneFactoryRegistration : GameObjectFactoryEntry {
	KillZoneFactoryRegistration(const LegoChar* p_className, const GameObjectFactoryDispatch* p_dispatch)
		: GameObjectFactoryEntry(p_className)
	{
		m_vtable = p_dispatch;
	}
};

// Registered by the static initializer at 0x004b6dd0.
// GLOBAL: LEGORACERS2 0x00679bc8
static KillZoneFactoryRegistration g_killSphereFactoryRegistration = KillZoneFactoryRegistration("cKillSphere", &g_killSphereFactoryDispatch);

// Registered by the static initializer at 0x004b6e80.
// GLOBAL: LEGORACERS2 0x00679b88
static KillZoneFactoryRegistration g_killBoxFactoryRegistration = KillZoneFactoryRegistration("cKillBox", &g_killBoxFactoryDispatch);

// Registered by the static initializer at 0x004b6f50.
// GLOBAL: LEGORACERS2 0x00679be8
static KillZoneFactoryRegistration g_killSphereSupervisorFactoryRegistration = KillZoneFactoryRegistration("cKillSphereSupervisor", &g_killSphereSupervisorFactoryDispatch);

// Fork code, not in retail ("/editorview", "/showkillzones"; see
// render/debug/editorview.h): adds every kill sphere and kill box to the
// debug visualisation, in the light blue of retail's development-mode
// drawing (UpdateKillSphere, UpdateKillBox). Outside development mode kill
// zones are never updated (flag 4: the supervisor tests them), so
// PrepareDebugVisualisationFrame calls this once per frame instead. The box
// corners are computed here, as development mode's InitializeKillBox does
// into m_debugMesh, which normal play never fills. Answers the number of
// kill zones added (for the "/editorview" log).
LegoS32 AddKillZoneShapes()
{
	LegoS32 zones = 0;
	for (LegoS32 index = 0; index < g_gameObjectCount; index++) {
		GameObject* object = g_gameObjects[index];
		if (IsGameObjectDevelopmentOnly(&object->m_flags, NULL) != 0) {
			continue;
		}
		if (object->m_vtable == &g_killSphereDispatch.m_base) {
			KillSphere* sphere = (KillSphere*) object;
			SetKillZoneVizStyle();
			VizDrawSphere(&sphere->m_position, sphere->m_radius);
			zones++;
		}
		else if (object->m_vtable == &g_killBoxDispatch.m_base) {
			KillBox* box = (KillBox*) object;
			Vector3 corners[8];
			for (LegoS32 corner = 0; corner < 8; corner++) {
				corners[corner].m_x = g_killBoxCorners[corner].m_x * box->m_size.m_x * 0.5f + box->m_position.m_x;
				corners[corner].m_y = g_killBoxCorners[corner].m_y * box->m_size.m_y * 0.5f + box->m_position.m_y;
				corners[corner].m_z = g_killBoxCorners[corner].m_z * box->m_size.m_z * 0.5f + box->m_position.m_z;
			}
			SetKillZoneVizStyle();
			VizAddWorldMesh(corners, g_killBoxIndices, 8, 12);
			zones++;
		}
	}
	return zones;
}
