#include "core/application/application.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/race/racesupport.h"
#include "memory/memoryheap.h"

#include <new.h>
#include <stdio.h>
#include <string.h>

GameObject* __cdecl FindGameObjectByName(const LegoChar* p_name, LegoU32 p_unused, const LegoU32* p_typeMask); // 4a37f0
void __fastcall ToggleGameObjectFlag(LegoU32* p_mask, void*, LegoU32 p_bitIndex);                              // 4a3a60
void __fastcall FUN_004b60c0(void* p_this, void*, void* p_entry); // registers an AI section with its supervisor

// The computer cars' route data. A track has one AI supervisor per layer
// ("cAISupervisor", type 8) and many AI sections ("cAISection", type 9); each
// section names its supervisor and registers itself there by index during
// setup. The supervisor's setup runs first (objects are set up in type order)
// and clears the section table. Neither class has its own per-frame update.

// One saved AI section record: a GameObjectTemplate (whose second name is the
// supervisor's name), then the section's data.
struct AISectionTemplate {
	GameObjectTemplate m_base;   // 0x00
	LegoU32 m_index;             // 0x34
	LegoU32 m_unk0x38[8];        // 0x38
	LegoU32 m_unk0x58[8];        // 0x58
	LegoU16 m_unk0x78;           // 0x78
	LegoU16 m_unk0x7a;           // 0x7a
	LegoU32 m_unk0x7c;           // 0x7c
	LegoU32 m_records[8][9];     // 0x80, eight 0x24-byte records
};
DECOMP_SIZE_ASSERT(AISectionTemplate, 0x1a0);

struct AISection : GameObject {
	AISection(AISectionTemplate* p_template);

	GameObject* m_supervisor; // 0x58
	LegoU32 m_index;          // 0x5c, its slot in the supervisor (1-based)
	LegoU32 m_unk0x60[8];     // 0x60
	LegoU32 m_unk0x80[8];     // 0x80
	LegoU16 m_unk0xa0;        // 0xa0
	LegoU16 m_unk0xa2;        // 0xa2
	LegoU32 m_unk0xa4;        // 0xa4
	LegoU32 m_records[8][9];  // 0xa8
};
DECOMP_SIZE_ASSERT(AISection, 0x1c8);

struct AISupervisorTemplate {
	GameObjectTemplate m_base; // 0x00
	LegoU32 m_unk0x34;         // 0x34
	LegoU32 m_unk0x38;         // 0x38
	LegoU32 m_unk0x3c;         // 0x3c
	LegoU32 m_unk0x40;         // 0x40
};

struct AISupervisor : GameObject {
	AISupervisor(AISupervisorTemplate* p_template);

	LegoU32 m_unk0x58;          // 0x58, template +0x40
	AISection* m_sections[256]; // 0x5c, section index n is at [n - 1]
	LegoU32 m_unk0x45c;         // 0x45c, template +0x3c
	LegoU32 m_unk0x460;         // 0x460, template +0x38
	undefined m_unk0x464[0x864 - 0x464];
	LegoU32 m_unk0x864;         // 0x864, template +0x34
	undefined m_unk0x868[0x888 - 0x868];
	LegoS32 m_objectCount;      // 0x888, AI objects (cars) added by 0x004b60d0
	GameObject* m_objects[32];  // 0x88c
};
DECOMP_SIZE_ASSERT(AISupervisor, 0x90c);

struct AIObjectDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getAllocationSize)(GameObject*, void*);
};
DECOMP_SIZE_ASSERT(AIObjectDispatch, 0x54);

static LegoU32 __fastcall GetAISectionAllocationSize(GameObject*, void*);
static void __fastcall InitializeAISection(GameObject* p_object, void*);
static LegoU32 __fastcall GetAISupervisorAllocationSize(GameObject*, void*);
static void __fastcall InitializeAISupervisor(GameObject* p_object, void*);

// Shared retail bodies reused by these tables: 0x004047a0 (xor eax, eax;
// ret 4) and 0x004ba110 (mov eax, 3; ret). The rebuild points the latter at
// GetFileStorageMode, which has the same bytes; the linker folds the two, and
// a second copy here would flip which name the report keeps.
LegoBool32 __stdcall IsCollisionSweepPositionClear(CollisionProxy* p_proxy);
LegoS32 GetFileStorageMode();

#define AI_OBJECT_DISPATCH(p_initialize, p_isActive, p_update, p_size)                                             \
	{{&GameObjectBaseDestroy,                                                                                        \
	  &GameObjectBaseApplyChildTransform,                                                                            \
	  &GameObjectBaseNoOp,                                                                                           \
	  &GameObjectBaseNoOp,                                                                                           \
	  (p_initialize),                                                                                                \
	  (p_isActive),                                                                                                  \
	  (p_update),                                                                                                    \
	  &GameObjectBaseRemove,                                                                                         \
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

// Retail table 0x00535d6c.
static const AIObjectDispatch g_aiSectionDispatch =
	AI_OBJECT_DISPATCH(&InitializeAISection, &GameObjectBaseTrue, &GameObjectBaseZeroOneArgument, &GetAISectionAllocationSize);

// Retail table 0x00535e14.
static const AIObjectDispatch g_aiSupervisorDispatch = AI_OBJECT_DISPATCH(
	&InitializeAISupervisor,
	&GameObjectBaseZero,
	(GameObjectDispatchView::ValueArgument) &IsCollisionSweepPositionClear,
	&GetAISupervisorAllocationSize
);

#undef AI_OBJECT_DISPATCH

static void CopyAISectionData(AISection* p_section, const AISectionTemplate* p_template)
{
	p_section->m_index = p_template->m_index;
	p_section->m_unk0xa0 = p_template->m_unk0x78;
	p_section->m_unk0xa2 = p_template->m_unk0x7a;
	p_section->m_unk0xa4 = p_template->m_unk0x7c;
}

// STUB: LEGORACERS2 0x004b5680
AISection::AISection(AISectionTemplate* p_template) : GameObject(0x900, &p_template->m_base, NULL)
{
	CopyAISectionData(this, p_template);
	m_vtable = &g_aiSectionDispatch.m_base;
}

// Retail 0x004b56d0 (inside the inventory entry at 0x004b5680).
static LegoU32 __fastcall GetAISectionAllocationSize(GameObject*, void*)
{
	return sizeof(AISection);
}

// Retail 0x004b56e0 (slot +0x10; inside the inventory entry at 0x004b5680).
// Outside development mode the section finds its supervisor by name, on its
// own layer (or any layer for layer 0xfc), and registers itself there.
static void __fastcall InitializeAISection(GameObject* p_object, void*)
{
	AISection* section = (AISection*) p_object;
	section->Initialize();
	AISectionTemplate* source = (AISectionTemplate*) section->m_template;
	CopyAISectionData(section, source);
	for (LegoS32 index = 0; index < 8; index++) {
		section->m_unk0x60[index] = source->m_unk0x38[index];
		section->m_unk0x80[index] = source->m_unk0x58[index];
	}
	for (LegoS32 record = 0; record < 8; record++) {
		memcpy(section->m_records[record], source->m_records[record], sizeof(section->m_records[record]));
	}
	if (GetApplication()->IsDevelopmentMode() != FALSE) {
		return;
	}
	LegoU8 layer = (LegoU8) (source->m_base.m_flags >> 5);
	LegoU32 mask[8];
	LegoU32 fill = layer == 0xfc ? 0xffffffff : 0;
	for (LegoS32 word = 0; word < 8; word++) {
		mask[word] = fill;
	}
	if (layer != 0xfc) {
		ToggleGameObjectFlag(mask, NULL, layer);
	}
	section->m_supervisor = FindGameObjectByName(source->m_base.m_second.m_data, 1, mask);
	FUN_004b60c0(section->m_supervisor, NULL, section);
}

static void CopyAISupervisorData(AISupervisor* p_supervisor, const AISupervisorTemplate* p_template)
{
	p_supervisor->m_unk0x58 = p_template->m_unk0x40;
	p_supervisor->m_unk0x45c = p_template->m_unk0x3c;
	p_supervisor->m_unk0x460 = p_template->m_unk0x38;
	p_supervisor->m_unk0x864 = p_template->m_unk0x34;
	p_supervisor->m_objectCount = 0;
}

// STUB: LEGORACERS2 0x004b5ff0
AISupervisor::AISupervisor(AISupervisorTemplate* p_template) : GameObject(0x800, &p_template->m_base, NULL)
{
	CopyAISupervisorData(this, p_template);
	m_vtable = &g_aiSupervisorDispatch.m_base;
}

// Retail 0x004b6050 (inside the inventory entry at 0x004b5ff0).
static LegoU32 __fastcall GetAISupervisorAllocationSize(GameObject*, void*)
{
	return sizeof(AISupervisor);
}

// STUB: LEGORACERS2 0x004b6060
static void __fastcall InitializeAISupervisor(GameObject* p_object, void*)
{
	((AISupervisor*) p_object)->Initialize();
	AISupervisor* supervisor = (AISupervisor*) p_object;
	CopyAISupervisorData(supervisor, (const AISupervisorTemplate*) supervisor->m_template);
	memset(supervisor->m_objects, 0, sizeof(supervisor->m_objects));
	memset(supervisor->m_sections, 0, sizeof(supervisor->m_sections));
}

// Hands the AI object driving p_old to p_new and clears its 32 route
// records. PS2 AISupervisor::ChangeRegisteredObject.
// STUB: LEGORACERS2 0x004b61b0
void __fastcall ChangeAISupervisorObject(void* p_supervisor, void*, GameObject* p_old, GameObject* p_new)
{
	GameObject* object = GetAISupervisorObject(p_supervisor, NULL, p_old);
	if (object != NULL) {
		LegoU8* bytes = (LegoU8*) object;
		*(GameObject**) (bytes + 0x58) = p_new;
		LegoU32* record = (LegoU32*) (bytes + 0x74);
		LegoU32* end = (LegoU32*) (bytes + 0x1f4);
		while (record != end) {
			record[0] = 0;
			record[1] = 0;
			record[2] = 0;
			record += 3;
		}
		*end = 0;
	}
}

// The AI object whose mobile (+0x58) is p_mobile, or NULL. PS2
// AISupervisor::GetAIObject.
// STUB: LEGORACERS2 0x004b61f0
GameObject* __fastcall GetAISupervisorObject(void* p_supervisor, void*, GameObject* p_mobile)
{
	AISupervisor* supervisor = (AISupervisor*) p_supervisor;
	LegoS32 index;
	for (index = 0; index < 32; index++) {
		GameObject* object = supervisor->m_objects[index];
		if (object != NULL && *(GameObject**) ((LegoU8*) object + 0x58) == p_mobile) {
			return supervisor->m_objects[index];
		}
	}
	return NULL;
}

static const LegoChar* __fastcall GetAIFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004b6c80 (inside the inventory entry at 0x004b6c60).
static GameObject* __fastcall ConstructAISupervisor(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(AISupervisor));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) AISupervisor((AISupervisorTemplate*) p_template);
}

// Retail 0x004b6cb0: names a new supervisor after its layer (editor use).
static LegoU32 __fastcall NameAISupervisor(
	GameObjectFactoryEntry*,
	void*,
	LegoU32 p_template,
	LegoU32,
	LegoU32 p_mode,
	LegoU32
)
{
	if ((LegoS32) p_mode >= 2) {
		return 0;
	}
	GameObjectTemplate* source = (GameObjectTemplate*) p_template;
	sprintf(source->m_first.m_data, "AI Supervisor Layer %i", (source->m_flags >> 5) & 0xff);
	return 1;
}

// Retail table 0x00535e68.
static const GameObjectFactoryDispatch g_aiSupervisorFactoryDispatch = {
	&GetAIFactoryClassName,
	&ConstructAISupervisor,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GetFileStorageMode,
	&NameAISupervisor
};

// The saved record is always kept (flag 4) before the section is built.
// STUB: LEGORACERS2 0x004b6d20
static GameObject* __fastcall ConstructAISection(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	if ((p_template->m_flags & 4) != 4) {
		p_template->m_flags |= 4;
	}
	void* storage = AllocateHeapMemory(sizeof(AISection));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) AISection((AISectionTemplate*) p_template);
}

// Retail table 0x00535e78.
static const GameObjectFactoryDispatch g_aiSectionFactoryDispatch = {
	&GetAIFactoryClassName,
	&ConstructAISection,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct AISupervisorFactoryRegistration : GameObjectFactoryEntry {
	AISupervisorFactoryRegistration() : GameObjectFactoryEntry("cAISupervisor") { m_vtable = &g_aiSupervisorFactoryDispatch; }
};

struct AISectionFactoryRegistration : GameObjectFactoryEntry {
	AISectionFactoryRegistration() : GameObjectFactoryEntry("cAISection") { m_vtable = &g_aiSectionFactoryDispatch; }
};

// Registered by the static initializer at 0x004b6c60.
// GLOBAL: LEGORACERS2 0x00679c28
static AISupervisorFactoryRegistration g_aiSupervisorFactoryRegistration;

// Registered by the static initializer at 0x004b6d00.
// GLOBAL: LEGORACERS2 0x00679c08
static AISectionFactoryRegistration g_aiSectionFactoryRegistration;
