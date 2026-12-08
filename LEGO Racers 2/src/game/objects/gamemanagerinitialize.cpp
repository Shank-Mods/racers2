#include "core/application/application.h"
#include "core/debug/diagnostics.h"
#include "game/objects/gamemanager.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisionservice.h"

// GLOBAL: LEGORACERS2 0x00549bb0
LegoU32 g_gameObjectInitializationValue = 100;

void ResetGameObjectInitializationValue();
static void InitializeSecondaryStaticSubsystems();

// Original 0x0049a490. Its constructed static dispatch targets have no
// observable effects; see docs/work-game-manager-static-passes.md.
inline static void InitializeRegisteredStaticSubsystems()
{
	// The 31 indirect slot-8 calls in retail resolve to 0x00403910, a bare
	// `xor eax,eax; ret`; the leading 0x00479030 call is a bare `ret`.
	// Their results are discarded, so this pass has no observable effects.
}

// PS2 cObjectList::ReallocList.
// STUB: LEGORACERS2 0x004a3170
void GameManager::ReallocList(LegoS32 p_capacity)
{
	if (g_gameObjectRegistryUsesStaticStorage == 0) {
		if (p_capacity == 0) {
			return;
		}
	}
	else if (p_capacity == 0) {
		Application* application = GetApplication();
		p_capacity = (LegoS32) DecompThiscall(&application->m_vtable->m_value0x64, application);
	}

	LegoU32 allocationSize = (LegoU32) p_capacity * sizeof(GameObject*);
	MemoryHeap* heap = GetMemoryHeap();
	GameObject** newObjects = (GameObject**) heap->Allocate(allocationSize, "Main Object List");

	for (LegoS32 i = 0; i < g_gameObjectCount; i++) {
		newObjects[i] = g_gameObjects[i];
	}

	if (g_gameObjectRegistryUsesStaticStorage == 0) {
		heap->Free(g_gameObjects);
	}

	g_gameObjectRegistryUsesStaticStorage = 0;
	g_gameObjects = newObjects;
	g_gameObjectCapacity = p_capacity;

	if (g_gameObjectsByType != NULL) {
		heap->Free(g_gameObjectsByType);
	}
	if (g_gameObjectsWithActiveComponents != NULL) {
		heap->Free(g_gameObjectsWithActiveComponents);
	}

	g_gameObjectsByType = (GameObject**) heap->Allocate(allocationSize, "Main physical List");
	g_gameObjectsWithActiveComponents = (GameObject**) heap->Allocate(allocationSize, "Main collidable List");
	g_gameObjectWorkListsValid = 0;
}

// PS2 cObjectList::EnsureHeirarchyOrder.
// STUB: LEGORACERS2 0x004a33d0
void GameManager::EnsureHeirarchyOrder()
{
	if (g_gameObjectCount <= 0) {
		g_gameObjectWorkListsValid = 0;
		return;
	}

	for (LegoS32 childIndex = 0; childIndex < g_gameObjectCount; childIndex++) {
		GameObject* child = g_gameObjects[childIndex];
		GameObject* parent = *(GameObject**) ((LegoU8*) child + 0x40);
		if (parent == NULL || parent->m_type > child->m_type) {
			continue;
		}

		LegoS32 parentIndex = 0;
		for (; parentIndex < childIndex; parentIndex++) {
			if (g_gameObjects[parentIndex] == parent) {
				break;
			}
		}
		if (parentIndex < childIndex) {
			continue;
		}

		// Walk a pointer rather than index the list: VC6 strength-reduces
		// g_gameObjects[parentIndex] from childIndex + 1 to a pointer one
		// byte (not one entry) past the child, so the indexed loop never
		// finds the parent.
		GameObject** candidate = &g_gameObjects[childIndex];
		for (parentIndex = childIndex + 1; parentIndex < g_gameObjectCount; parentIndex++) {
			candidate++;
			if (*candidate == parent) {
				break;
			}
		}
		if (parentIndex == g_gameObjectCount) {
			ReportFatalError("failed to find the parent object in the list!");
		}

		--childIndex;
		g_gameObjects[childIndex + 1] = parent;
		g_gameObjects[parentIndex] = child;
	}

	g_gameObjectWorkListsValid = 0;
}

// STUB: LEGORACERS2 0x004a3580
void GameManager::InitializeRegisteredObjects()
{
	ReallocList(0);
	EnsureHeirarchyOrder();
	ResetGameObjectInitializationValue();

	for (LegoS32 i = 0; i < g_gameObjectCount; i++) {
		GameObject* object = g_gameObjects[i];
		if ((object->m_flags & 1) != 0) {
			Application* application = GetApplication();
			typedef void(__cdecl * ApplicationInitializeCallback)(Application*, void*);
			ApplicationInitializeCallback callback =
				(ApplicationInitializeCallback) application->m_vtable->m_action0x10;
			callback(application, (LegoU8*) object + 0x10);

			typedef void(__fastcall * ObjectInitializeCallback)(GameObject*, void*);
			ObjectInitializeCallback objectCallback =
				(ObjectInitializeCallback) * (void**) ((LegoU8*) object->m_vtable + 0x10);
			objectCallback(object, NULL);
		}
	}

	m_unk0x00 = 1;
	InitializeSecondaryStaticSubsystems();
	InitializeRegisteredStaticSubsystems();
}

// Sets the objects up again for a race restart: every active object that
// was set up from saved data (0x800000) and is not owned by another object
// (0x400000) is marked for setup (flag 1), then every marked active object
// is set up as in InitializeRegisteredObjects. PS2
// ObjectList::ReInitialiseAllObjects.
// STUB: LEGORACERS2 0x004a35f0
void GameManager::ReinitializeAllObjects()
{
	ReallocList(0);
	EnsureHeirarchyOrder();
	DecompThiscallVoid(&g_collisionProxyService->m_vtable->m_detachAll, g_collisionProxyService);
	ResetGameObjectInitializationValue();
	LegoS32 index;
	for (index = 0; index < g_gameObjectCount; index++) {
		GameObject* object = g_gameObjects[index];
		if (object->m_vtable->m_isActive(object, NULL) != 0) {
			LegoU32 flags = object->m_flags;
			LegoBool32 mark = TRUE;
			if ((flags & 1) != 0) {
				mark = FALSE;
			}
			if ((flags & 0x800000) == 0) {
				mark = FALSE;
			}
			if ((flags & 0x400000) == 0 && mark && (object->m_flags & 1) != 1) {
				object->m_flags = (object->m_flags & ~1u) ^ 1;
			}
		}
	}
	LegoS32 setup;
	for (setup = 0; setup < g_gameObjectCount; setup++) {
		GameObject* object = g_gameObjects[setup];
		if ((object->m_flags & 1) != 0 && object->m_vtable->m_isActive(object, NULL) != 0) {
			Application* application = GetApplication();
			typedef void(__cdecl * ApplicationInitializeCallback)(Application*, void*);
			ApplicationInitializeCallback callback = (ApplicationInitializeCallback) application->m_vtable->m_action0x10;
			callback(application, (LegoU8*) object + 0x10);
			DecompThiscallVoid(&object->m_vtable->m_initialize, object);
		}
	}
}

// FUNCTION: LEGORACERS2 0x004a6190
void ResetGameObjectInitializationValue()
{
	Application* application = GetApplication();
	if (!DecompThiscallTable(application->m_vtable, &ApplicationDispatch::m_developmentMode, application)) {
		g_gameObjectInitializationValue = 100;
	}
}

// Original 0x004e7080. Its constructed static dispatch targets have no
// observable effects; see docs/work-game-manager-static-passes.md.
static void InitializeSecondaryStaticSubsystems()
{
	// Retail walks 25 pointer globals and calls each object's slot +8. The
	// complete PE vtable inventory is: 21 targets at 0x00403910 (return 0),
	// two at 0x0049a730 (return 2), one at 0x00403920 (return 1), and one at
	// 0x004ba110 (return 3). Every result is discarded; none of those callees
	// writes memory. The leading 0x00479030 target is also a bare `ret`.
}
