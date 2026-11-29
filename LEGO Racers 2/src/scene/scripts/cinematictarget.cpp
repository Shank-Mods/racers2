#include "game/objects/gamemanager.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"

#include <new.h>
#include <stddef.h>

// A point the cinematic cameras look at ("cCinematicTarget", type 9): a plain
// object that only keeps the position from its record. It is always kept
// (flag 4), with flags 8 and 2 set as well.
struct CinematicTargetTemplate {
	GameObjectTemplate m_base; // 0x00
	Vector3 m_position;        // 0x34
};
DECOMP_STATIC_ASSERT(offsetof(CinematicTargetTemplate, m_position) == 0x34);

struct CinematicTarget : GameObject {
	CinematicTarget(GameObjectTemplate* p_template);

	Vector3 m_position; // 0x58
};
DECOMP_SIZE_ASSERT(CinematicTarget, 0x64);

// Retail table 0x00532368, the same slots as the plain game object's.
static const GameObjectDispatchView g_cinematicTargetDispatch = GAME_OBJECT_BASE_DISPATCH_INITIALIZER;

// Retail builds the type word with the unrecovered helper at 0x00401410.
// STUB: LEGORACERS2 0x0045b6f0
CinematicTarget::CinematicTarget(GameObjectTemplate* p_template) : GameObject(0x900, p_template, NULL)
{
	m_position = ((CinematicTargetTemplate*) p_template)->m_position;
	m_vtable = &g_cinematicTargetDispatch;
	if ((m_flags & 4) != 4) {
		m_flags |= 4;
	}
	if ((m_flags & 8) != 8) {
		m_flags |= 8;
	}
	if ((m_flags & 2) != 2) {
		m_flags |= 2;
	}
}

static const LegoChar* __fastcall GetCinematicTargetFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x0045b280 (inside the inventory entry at 0x0045b260).
static GameObject* __fastcall ConstructCinematicTarget(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(CinematicTarget));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) CinematicTarget(p_template);
}

// Retail table 0x00532300.
static const GameObjectFactoryDispatch g_cinematicTargetFactoryDispatch = {
	&GetCinematicTargetFactoryClassName,
	&ConstructCinematicTarget,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct CinematicTargetFactoryRegistration : GameObjectFactoryEntry {
	CinematicTargetFactoryRegistration() : GameObjectFactoryEntry("cCinematicTarget")
	{
		m_vtable = &g_cinematicTargetFactoryDispatch;
	}
};

// Registered by the static initializer at 0x0045b260.
// GLOBAL: LEGORACERS2 0x0056f930
static CinematicTargetFactoryRegistration g_cinematicTargetFactoryRegistration;
