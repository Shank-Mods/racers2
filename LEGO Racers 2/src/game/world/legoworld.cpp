#include "game/world/legoworld.h"

#include "core/application/application.h"
#include "core/application/applicationdispatch.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "io/files/winfile.h"
#include "memory/memoryheap.h"
#include "render/core/renderer.h"

#include <stdio.h>
#include <string.h>

void __fastcall InitializeLegoWorld(GameObject*, void*);
void __fastcall RemoveLegoWorld(GameObject*, void*);

// The world's object table; only setup and removal differ from a plain
// GameObject. Retail table 0x00534ac8 (not annotated: datacmp reports the
// shared no-op slots under other names).
extern const GameObjectDispatchView g_legoWorldDispatch = {
	&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeLegoWorld,
	&GameObjectBaseZero,
	&GameObjectBaseZeroOneArgument,
	&RemoveLegoWorld,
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

// Retail builds the type word (1 << 8) with the helper at 0x00401410 and
// passes through an intermediate table at 0x00534b18 before the final one.
// STUB: LEGORACERS2 0x0049ae10
LegoWorld::LegoWorld(const CharBuffer128* p_path) : GameObject(0x100, NULL, NULL)
{
	m_path = *p_path;
	m_recordCount = 0;
	m_layerManager = NULL;
	m_unk0x32e4 = 0;
	m_unk0x32f0 = 0;
	m_vtable = &g_legoWorldDispatch;
}

// Retail formats the heap label into the global buffer at 0x0057865c.
static LegoChar g_legoWorldHeapLabel[160];

// Reads the world file and keeps its records, then creates the record named
// "ceLayerManager" and runs its setup. AI quads are never kept; records
// flagged 0x0c000000 are kept only when the renderer's +0x4d0 value is above
// one. Kept records lose flag 0x01000000; dropped ones gain it.
// PS2 LegoWorld::InitialiseObject.
// STUB: LEGORACERS2 0x0049ae80
void __fastcall InitializeLegoWorld(GameObject* p_object, void*)
{
	LegoWorld* world = (LegoWorld*) p_object;
	if ((world->m_flags & 0x800000) == 0) {
		Application* application = GetApplication();
		LegoU32 bytes = application->m_vtable->m_value0x64(application, NULL) * sizeof(GameObject*);
		world->m_objectList = (GameObject**) GetMemoryHeap()->Allocate(bytes, "cObject Pointer List");
		world->m_sortedList = (GameObject**) GetMemoryHeap()->Allocate(bytes, "cObject Pointer sorted List");
	}
	world->GameObject::Initialize();

	LegoU8* layerData = NULL;
	LegoU8* layerRecord;
	LegoU32 layerSize;
	WinFile file(world->m_path.m_data, 0, NULL);
	DWORD fileSize = file.GetManagedSize();
	sprintf(g_legoWorldHeapLabel, "Loading world %s", world->m_path.m_data);
	LegoU8* contents = (LegoU8*) GetMemoryHeap()->AllocateFromEnd(fileSize, g_legoWorldHeapLabel);
	file.Read(contents, fileSize, 1);

	LegoU8* end = contents + fileSize;
	LegoU8* record;
	for (record = contents + 8; record < end;) {
		LegoU32 size = *(LegoU32*) (record + 0x20);
		LegoU32* flags = (LegoU32*) (record + 0x24);
		LegoBool32 keep;
		if (strcmp((const LegoChar*) record + 4, "cAIQuad") == 0) {
			keep = FALSE;
		}
		else if ((*flags & 0xc000000) == 0) {
			keep = TRUE;
		}
		else {
			keep = g_displayRenderer->m_unk0x4d0 > 1;
		}
		if (keep) {
			*flags &= ~0x1000000;
		}
		else {
			*flags |= 0x1000000;
		}
		record += 0x24 + size;
	}

	LegoU8* copy = (LegoU8*) GetMemoryHeap()->Allocate(fileSize, g_legoWorldHeapLabel);
	world->m_records = copy;
	for (record = contents + 8; record < end;) {
		LegoU32 size = *(LegoU32*) (record + 0x20);
		LegoU8* next = record + 0x24 + size;
		if ((*(LegoU32*) (record + 0x24) & 0x1000000) == 0) {
			memcpy(copy, record, size + 0x24);
			world->m_recordTable[world->m_recordCount] = copy;
			// The template's own name, not the class name.
			if (strcmp((const LegoChar*) record + 0x28, "ceLayerManager") == 0) {
				layerData = copy + 0x24;
				layerRecord = copy;
				layerSize = size;
			}
			copy += size + 0x24;
			world->m_recordCount++;
		}
		record = next;
	}
	GetMemoryHeap()->Free(contents);

	// As in retail, a world without a layer manager is not handled.
	world->m_layerManager = g_gameObjectFactoryRegistry.ConstructByClassName(
		(const LegoChar*) layerRecord + 4,
		layerSize,
		(GameObjectTemplate*) layerData,
		TRUE
	);
	DecompThiscallVoid(&world->m_layerManager->m_vtable->m_initialize, world->m_layerManager);
}

// STUB: LEGORACERS2 0x0049b120
void __fastcall RemoveLegoWorld(GameObject* p_object, void*)
{
	LegoWorld* world = (LegoWorld*) p_object;
	GameObject* layerManager = world->m_layerManager;
	if (layerManager != NULL) {
		DecompThiscallVoid(&layerManager->m_vtable->m_remove, layerManager);
		if (world->m_layerManager != NULL) {
			DecompThiscall(&world->m_layerManager->m_vtable->m_destroy, world->m_layerManager, (LegoU32) 1);
		}
	}
	GetMemoryHeap()->Free(world->m_records);
	world->GameObject::Remove();
	GetMemoryHeap()->Free(world->m_sortedList);
	GetMemoryHeap()->Free(world->m_objectList);
}
