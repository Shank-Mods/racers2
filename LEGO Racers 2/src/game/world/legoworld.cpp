#include "game/world/legoworld.h"

#include "core/application/application.h"
#include "core/application/applicationdispatch.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "io/files/winfile.h"
#include "memory/memoryheap.h"
#include "render/core/renderer.h"
#include "render/debug/editorview.h"

#include <stdio.h>
#include <string.h>
#include "frontend/resources/controllerloadingprogress.h"
#if LR2_SWAP_ON_LOAD
#include "io/files/assetbyteorder.h"
#endif

void __fastcall LegoWorldInitialiseObject(GameObject*, void*);
void __fastcall RemoveLegoWorld(GameObject*, void*);

// The world's object table; only setup and removal differ from a plain
// GameObject. Retail table 0x00534ac8 (not annotated: datacmp reports the
// shared no-op slots under other names).
// GLOBAL: LEGORACERS2 0x00534ac8
extern const GameObjectDispatchView g_legoWorldDispatch = {
	&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&LegoWorldInitialiseObject,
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

// Retail builds the type word (1 << 8) with GameObjectType's constructor (0x00401410) and
// passes through an intermediate table at 0x00534b18 before the final one.
// STUB: LEGORACERS2 0x0049ae10
LegoWorld::LegoWorld(const CharBuffer128* p_path) : GameObject(e_gameObjectClass1, NULL, NULL)
{
	m_path = *p_path;
	m_recordCount = 0;
	m_layerManager = NULL;
	m_objectCount = 0;
	m_labelCount = 0;
	m_vtable = &g_legoWorldDispatch;
}

// Retail formats the heap label into this global buffer.
// GLOBAL: LEGORACERS2 0x0057865c
static LegoChar g_legoWorldHeapLabel[160];

// Fork code, not in retail ("/editorview" and "/devmode"; see
// render/debug/editorview.h). Retail's world loader drops every "cAIQuad"
// record, in development mode too, so the AI quads (and their editor model)
// never exist on the PC. With the editor models wanted, the quad records are
// kept again, as long as the world's record table (3200 entries) has room
// for them after every other kept record. Runs after retail's keep pass.
static LR2_FORCEINLINE void KeepEditorAIQuadRecords(LegoU8* p_first, LegoU8* p_end)
{
	if (ShouldBuildEditorModels() == FALSE) {
		return;
	}
	const LegoU32 capacity = sizeof(((LegoWorld*) NULL)->m_recordTable) / sizeof(LegoU8*);
	LegoU32 kept = 0;
	LegoU8* record;
	for (record = p_first; record < p_end; record += 0x24 + *(LegoU32*) (record + 0x20)) {
		if ((*(LegoU32*) (record + 0x24) & 0x1000000) == 0) {
			kept++;
		}
	}
	LegoS32 quadsKept = 0;
	LegoS32 quadsDropped = 0;
	for (record = p_first; record < p_end; record += 0x24 + *(LegoU32*) (record + 0x20)) {
		if (strcmp((const LegoChar*) record + 4, "cAIQuad") != 0) {
			continue;
		}
		if (kept < capacity) {
			*(LegoU32*) (record + 0x24) &= ~0x1000000;
			kept++;
			quadsKept++;
		}
		else {
			quadsDropped++;
		}
	}
	NoteEditorAIQuadRecords(quadsKept, quadsDropped);
}

// Reads the world file and keeps its records, then creates the record named
// "ceLayerManager" and runs its setup. AI quads are never kept (the fork
// keeps them for its editor models: KeepEditorAIQuadRecords); records
// flagged 0x0c000000 are kept only when the renderer's +0x4d0 value is above
// one. Kept records lose flag 0x01000000; dropped ones gain it.
// PS2 LegoWorld::InitialiseObject.
// PS2 cLegoWorld::InitialiseObject.
// STUB: LEGORACERS2 0x0049ae80
void __fastcall LegoWorldInitialiseObject(GameObject* p_object, void*)
{
	LegoWorld* world = (LegoWorld*) p_object;
	if ((world->m_flags & 0x800000) == 0) {
		Application* application = GetApplication();
		LegoU32 bytes = DecompThiscall(&application->m_vtable->m_value0x64, application) * sizeof(GameObject*);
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
#if LR2_SWAP_ON_LOAD
	// Every record once, in place, before the keep pass reads sizes and flags
	// (classes without a known layout yet: only size and flags).
	SwapWorldFile(contents, fileSize);
#endif

	LegoU8* end = contents + fileSize;
	LegoU8* record;
	for (record = contents + 8; record < end;) {
		LegoU32 size = *(LegoU32*) (record + 0x20);
		LegoU32* flags = (LegoU32*) (record + 0x24);
		LegoBool32 keep;
		if (strcmp((const LegoChar*) record + 4, "cAIQuad") != 0) {
			if ((*flags & 0xc000000) != 0) {
				keep = g_displayRenderer->m_unk0x4d0 > 1;
			}
			else {
				keep = TRUE;
			}
		}
		else {
			keep = FALSE;
		}
		if (keep) {
			*flags &= ~0x1000000;
		}
		else {
			*flags |= 0x1000000;
		}
		record += 0x24 + size;
	}
	KeepEditorAIQuadRecords(contents + 8, end); // fork code, not in retail (see below)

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
	world->m_layerManager =
		g_gameObjectFactoryRegistry
			.ObjectFactory((const LegoChar*) layerRecord + 4, layerSize, (GameObjectTemplate*) layerData, TRUE);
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
	MemoryHeap* heap = GetMemoryHeap();
	heap->Free(world->m_records);
	world->GameObject::Remove();
	GetMemoryHeap()->Free(world->m_sortedList);
	GetMemoryHeap()->Free(world->m_objectList);
}

struct ControllerSceneMaskService;
LegoBool32 __fastcall CopyControllerSceneTypeMask(ControllerSceneMaskService*, void*, const CharBuffer24*, LegoU32*); // 4e6610
LegoBool32 __fastcall IsGameObjectFlagSelected(const LegoU32*, void*, LegoU32);                                       // 4a3a20
void __fastcall ToggleGameObjectFlag(LegoU32*, void*, LegoU32);                                                       // 4a3a60

// The 256-bit layer mask of a loaded layer, from the layer manager. Bit 0xfd
// is then set or cleared to match the layer's selected flag.
static inline void GetWorldLayerMask(LegoWorld* p_world, const LegoWorldLabel* p_layer, LegoU32* p_mask)
{
	for (LegoS32 word = 0; word < 8; word++) {
		p_mask[word] = 0;
	}
	DecompThiscallFunction(
		&CopyControllerSceneTypeMask,
		(ControllerSceneMaskService*) p_world->m_layerManager,
		&p_layer->m_name,
		p_mask
	);
	if (DecompThiscallFunction(&IsGameObjectFlagSelected, p_mask, 0xfd) != p_layer->m_selected) {
		DecompThiscallFunctionVoid(&ToggleGameObjectFlag, p_mask, 0xfd);
	}
}

// Adds a layer and creates, by class name, every kept record whose layer
// (bits 5..12 of its template flags) is in the layer's mask. The factory's
// result 1 marks a record that made no object. PS2 LegoWorld::LoadLayer
// (low confidence).
// STUB: LEGORACERS2 0x0049b190
void __fastcall LoadWorldLayer(LegoWorld* p_world, void*, const CharBuffer24* p_name, LegoU32 p_selected)
{
	LegoWorldLabel* layer = &p_world->m_labels[p_world->m_labelCount];
	layer->m_name = *p_name;
	layer->m_firstObject = p_world->m_objectCount;
	layer->m_selected = p_selected;
	LegoU32 mask[8];
	GetWorldLayerMask(p_world, layer, mask);
	for (LegoS32 index = 0; index < (LegoS32) p_world->m_recordCount; index++) {
		LegoU8* record = p_world->m_recordTable[index];
		GameObjectTemplate* data = (GameObjectTemplate*) (record + 0x24);
		if (DecompThiscallFunction(&IsGameObjectFlagSelected, mask, (LegoU8) (data->m_flags >> 5))) {
			GameObject* object =
				g_gameObjectFactoryRegistry
					.ObjectFactory((const LegoChar*) record + 4, *(LegoU32*) (record + 0x20), data, TRUE);
			p_world->m_objectList[p_world->m_objectCount] = object;
			if (object != (GameObject*) 1) {
				p_world->m_objectCount++;
			}
		}
	}
	layer->m_objectCount = p_world->m_objectCount - layer->m_firstObject;
	p_world->m_labelCount++;
}

// Sorts the created objects by type (insertion sort on the type word's high
// bits), then, layer by layer, runs the setup of every object on the layer
// and moves the loading bar evenly from p_progressStart to p_progressEnd.
// STUB: LEGORACERS2 0x0049b340
void LegoWorld::InitializeWorldObjects(LegoFloat p_progressStart, LegoFloat p_progressEnd)
{
	LegoS32 index = 0;
	GameObject** sorted;
	LegoS32 type;
	while (index < (LegoS32) m_objectCount) {
		m_sortedList[index] = m_objectList[index];
		index++;
	}
	index = 0;
	while (index < (LegoS32) m_objectCount) {
		GameObject** slot = &m_sortedList[index];
		GameObject* object = *slot;
		LegoS32 scan = index;
		type = (LegoS32) object->m_type >> 8;
		while (scan > 0 && type < ((LegoS32) slot[-1]->m_type >> 8)) {
			*slot = slot[-1];
			scan--;
			slot--;
		}
		*slot = object;
		index++;
	}

	LegoFloat step = p_progressEnd - p_progressStart;
	LegoU32 count = m_objectCount;
	if (count != 0) {
		step = step / (LegoS32) count;
	}
	LegoS32 remaining = m_labelCount;
	LegoFloat progress = p_progressStart;
	void* loadingBar = g_gameController.m_unk0xd4;
	LegoWorldLabel* layer = m_labels;
	while (remaining > 0) {
		LegoU32 mask[8];
		GetWorldLayerMask(this, layer, mask);
		sorted = m_sortedList;
		LegoS32 left = m_objectCount;
		while (left > 0) {
			GameObject* object = *sorted;
			if (IsGameObjectFlagSelected(mask, NULL, object->m_flags >> 5)) {
				DecompThiscallVoid(&object->m_vtable->m_initialize, object);
				progress += step;
				((ControllerLoadingProgress*) loadingBar)->SetControllerSelectionProgressValue(progress);
				((ControllerLoadingProgress*) loadingBar)->UpdateControllerSelectionProgress(0);
			}
			left--;
			sorted++;
		}
		remaining--;
		layer++;
	}
}

// The plain "World" base class's setup (PS2 World::InitialiseObject): reads
// the world file record by record into a scratch buffer and creates each
// record's object at once, skipping records whose layer byte is 0xff.
// LegoWorld replaces this slot (LegoWorldInitialiseObject), and the base table
// 0x00534b18 is only installed during LegoWorld's construction, so retail
// never runs it. Retail also reads each 0x20-byte record header into a
// 0x18-byte local and so overwrites its own return address; the draft uses
// a buffer of the full header size instead.
// Retail 0x004e63b0 (inside the inventory entry at 0x004e63a0).
void __fastcall InitializeWorldBase(GameObject* p_object, void*)
{
	LegoWorld* world = (LegoWorld*) p_object;
	world->GameObject::Initialize();
	WinFile file(world->m_path.m_data, 0, NULL);
	LegoU32 size;
	LegoU32 unused;
	file.Read(&size, 4, 1);
	file.Read(&unused, 4, 1);

	// Each record: a 0x20-byte header (a word, then the class name), its
	// size, then the object template.
	LegoChar header[0x20];
	while (file.Read(header, 0x20, 0)) {
		file.Read(&size, 4, 1);
		// 128 KB scratch for one record, allocated on first use (retail
		// storage 0x0067dd10, guard bit 0 of 0x0067dd18).
		static LegoU8* s_scratch = (LegoU8*) GetMemoryHeap()->Allocate(
			0x20000,
			"Load Temp Buffer this memory can be reclaimed with double ended memory system"
		);
		file.Read(s_scratch, size, 1);
		GameObjectTemplate* data = (GameObjectTemplate*) s_scratch;
		if ((LegoU8) (*(LegoU32*) data >> 5) != 0xff) {
			g_gameObjectFactoryRegistry.ObjectFactory(header + 4, size, data, TRUE);
		}
	}
}
