#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "memory/memoryheap.h"
#include "scene/effects/effectsmanager.h"
#include "scene/effects/effectsystems.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <string.h>

// A firework launch point ("cFireWork"). The record makes no object of its
// own: its factory hands the point (and the word after it) to the effects
// manager's four fireworks (EffectFireworks, effectsystems.cpp) and returns 1,
// which the world loader (LoadWorldLayer) takes as "no object made".

struct FireWorkTemplate {
	GameObjectTemplate m_base; // 0x00
	Vector3 m_position;        // 0x34
	LegoU32 m_parameter;       // 0x40, kept at FireWork +0x46c; its meaning is not traced
};
DECOMP_STATIC_ASSERT(offsetof(FireWorkTemplate, m_parameter) == 0x40);

// Moves the firework to p_position and resets its state. The first time
// it also takes its 256 ember records from the particle pool, each with the
// ember sprite frame.
// STUB: LEGORACERS2 0x004759a0
void FireWork::Place(const Vector3* p_position)
{
	m_unk0x468 = 0;
	m_unk0x04 = *p_position;
	m_unk0x2c = 0;
	m_unk0x38 = 0;
	m_unk0x30 = 0;
	if (m_records[0] != NULL) {
		return;
	}
	void** slot = m_records;
	for (LegoS32 index = 0; index < 0x100; index++, slot++) {
		EffectParticle* particle = (EffectParticle*) g_foyerSceneCirclePool.AllocateRecord();
		*slot = particle;
		if (particle != NULL) {
			LegoU32* words = (LegoU32*) particle;
			particle->m_time = 0.0f;
			particle->m_duration = 0.0f;
			particle->m_state = 0;
			words[0x58 / 4] = 0;
			words[0x5c / 4] = 0;
			particle->m_unk0x48 = 4;
			particle->m_unk0x34 = 1.0f;
			particle->m_frame = m_ember;
		}
	}
}

// Places the first firework whose +0x468 word is clear; does nothing when
// all four are taken.
// STUB: LEGORACERS2 0x00475b40
void EffectFireworks::Add(const Vector3* p_position, LegoU32 p_parameter)
{
	for (LegoS32 index = 0; index < 4; index++) {
		FireWork* firework = (FireWork*) m_fireworks[index];
		if (firework->m_unk0x468 == 0) {
			firework->m_unk0x46c = p_parameter;
			firework->Place(p_position);
			return;
		}
	}
}

static const LegoChar* __fastcall GetFireWorkFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x00474300 (factory slot +0x04; inside the inventory entry at 0x004742e0).
static GameObject* __fastcall ConstructFireWork(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	FireWorkTemplate* data = (FireWorkTemplate*) p_template;
	((EffectsManager*) g_gameController.m_effectsManager)->m_fireworks->Add(&data->m_position, data->m_parameter);
	return (GameObject*) 1;
}

// Retail table 0x00532ed4.
static const GameObjectFactoryDispatch g_fireWorkFactoryDispatch = {
	&GetFireWorkFactoryClassName,
	&ConstructFireWork,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct FireWorkFactoryRegistration : GameObjectFactoryEntry {
	FireWorkFactoryRegistration() : GameObjectFactoryEntry("cFireWork") { m_vtable = &g_fireWorkFactoryDispatch; }
};

// Registered by the static initializer at 0x004742e0.
// GLOBAL: LEGORACERS2 0x00572180
static FireWorkFactoryRegistration g_fireWorkFactoryRegistration;
