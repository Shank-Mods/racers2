#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "memory/memoryheap.h"

#include <new.h>
#include <string.h>

// The world's layer list (class "cLayerManager"), the first object the world
// creates from its saved file. It holds ten named layers, each a 256-bit mask
// of the object layers it loads (read by CopyControllerSceneTypeMask); it has
// no setup of its own.
struct LayerManager : public GameObject {
	LayerManager(GameObjectTemplate* p_template);

	LegoU32 m_layerMasks[10][8];      // 0x58
	CharBuffer24 m_layerNames[10];    // 0x198
};
DECOMP_SIZE_ASSERT(LayerManager, 0x288);

// The saved record: a GameObjectTemplate, then the masks at +0x2f8 and the
// names at +0x438.
static const LegoU32 g_layerMasksOffset = 0x2f8;
static const LegoU32 g_layerNamesOffset = 0x438;

// Retail 0x004e6600: slot +0x50 of the layer manager's table.
static LegoU32 __fastcall GetLayerManagerSize(GameObject*, void*)
{
	return sizeof(LayerManager);
}

// Retail table 0x00536bf0: the plain GameObject table plus the size slot at
// +0x50 (21 slots).
static const GameObjectSizedDispatchView g_layerManagerDispatch = {GAME_OBJECT_BASE_DISPATCH_INITIALIZER, &GetLayerManagerSize};

// Retail builds the type word (9 << 8) with GameObjectType's constructor (0x00401410).
// STUB: LEGORACERS2 0x004e6540
LayerManager::LayerManager(GameObjectTemplate* p_template) : GameObject(e_gameObjectClass9, p_template, NULL)
{
	memset(m_layerMasks, 0, sizeof(m_layerMasks));
	m_vtable = &g_layerManagerDispatch.m_base;
	const LegoU8* source = (const LegoU8*) p_template;
	for (LegoS32 layer = 0; layer < 10; layer++) {
		memcpy(m_layerMasks[layer], source + g_layerMasksOffset + layer * 0x20, 0x20);
		m_layerNames[layer] = *(const CharBuffer24*) (source + g_layerNamesOffset + layer * sizeof(CharBuffer24));
	}
}

static const LegoChar* __fastcall GetLayerManagerFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004e6510 (inside the inventory entry at 0x004e64f0).
static GameObject* __fastcall ConstructLayerManager(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(LayerManager));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) LayerManager(p_template);
}

// Retail table 0x00536be0.
// GLOBAL: LEGORACERS2 0x00536be0
static const GameObjectFactoryDispatch g_layerManagerFactoryDispatch = {
	&GetLayerManagerFactoryClassName,
	&ConstructLayerManager,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct LayerManagerFactoryRegistration : GameObjectFactoryEntry {
	LayerManagerFactoryRegistration() : GameObjectFactoryEntry("cLayerManager")
	{
		m_vtable = &g_layerManagerFactoryDispatch;
	}
};

// Registered by the static initializer at 0x004e64f0.
// GLOBAL: LEGORACERS2 0x0067dd20
static LayerManagerFactoryRegistration g_layerManagerFactoryRegistration;
