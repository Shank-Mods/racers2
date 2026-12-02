#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/state/gamerandom.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "physics/timing/simulationtiming.h"
#include "render/core/renderer.h"
#include "render/models/modelresourcecache.h"
#include "render/models/modelresourceloading.h"
#include "scene/effects/effectexplosions.h"
#include "scene/effects/effectsmanager.h"

#include <math.h>
#include <new.h>
#include <stddef.h>
#include <string.h>

// A volcano vent that throws burning boulders ("cBoulderSpitter", type 9;
// PS2 BoulderSpitter). At random intervals it launches a boulder of the
// explosion manager (EffectExplosions::LaunchBoulder) from a random point
// within m_radius of its position, with its own rock model (rock2.md2). A
// quarter of the throws come after half a second; the others after half to
// one and a half times the record's interval. Lower detail settings (renderer
// level below 5) lengthen the interval. Nothing is thrown while the game's
// random state is off.

// Retail .rdata 0x00532bc0.
static const LegoFloat c_boulderSpitterPi = 3.14159274f;

// The record of a boulder spitter.
struct BoulderSpitterTemplate {
	GameObjectTemplate m_base;        // 0x00
	undefined m_unk0x34[0x44 - 0x34]; // 0x34, not read by the spitter code
	Vector3 m_position;               // 0x44, centre of the area the boulders start in
	LegoFloat m_radius;               // 0x50, radius of that area
	LegoFloat m_speed;                // 0x54, launch speed
	LegoFloat m_pitchSpread;          // 0x58, largest random tilt of the throw
	LegoFloat m_interval;             // 0x5c, seconds between throws, on average
};
DECOMP_SIZE_ASSERT(BoulderSpitterTemplate, 0x60);
DECOMP_STATIC_ASSERT(offsetof(BoulderSpitterTemplate, m_position) == 0x44);
DECOMP_STATIC_ASSERT(offsetof(BoulderSpitterTemplate, m_interval) == 0x5c);

struct BoulderSpitter : GameObject {
	BoulderSpitter(BoulderSpitterTemplate* p_template);

	BoulderSpitterTemplate m_data; // 0x58, copy of the record
	LegoFloat m_timer;             // 0xb8, milliseconds since the last throw
	LegoFloat m_nextTime;          // 0xbc, milliseconds until the next throw
	ModelResource* m_model;        // 0xc0, rock2.md2
};
DECOMP_SIZE_ASSERT(BoulderSpitter, 0xc4);
DECOMP_STATIC_ASSERT(offsetof(BoulderSpitter, m_data) == 0x58);
DECOMP_STATIC_ASSERT(offsetof(BoulderSpitter, m_timer) == 0xb8);
DECOMP_STATIC_ASSERT(offsetof(BoulderSpitter, m_model) == 0xc0);

// Two pi, set by the static initializer at 0x0046f730. The spitter code itself
// recomputes it in line.
// GLOBAL: LEGORACERS2 0x00571c5c
LegoFloat g_boulderSpitterTwoPi = c_boulderSpitterPi * 2.0f;

void __fastcall InitializeBoulderSpitter(GameObject* p_object, void*);
LegoU32 __fastcall UpdateBoulderSpitter(GameObject* p_object, void*, LegoU32);
void __fastcall RemoveBoulderSpitter(GameObject* p_object, void*);

// Retail table 0x00532bcc. Slot +0x30 (draw) is the empty function: the
// spitter itself is invisible.
static const GameObjectDispatchView g_boulderSpitterDispatch = {
	&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeBoulderSpitter,
	&GameObjectBaseTrue,
	&UpdateBoulderSpitter,
	&RemoveBoulderSpitter,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

// A value in [0, 1) from the first float stream, or 0 while the game's random
// state is off. Retail writes this out in line at every use.
static inline LegoFloat NextBoulderSpitterRandom()
{
	GameRandomState* random = GetGameRandomState();
	if (random->m_unk0x48 == 0) {
		return 0.0f;
	}
	GameFloatRandom* stream = &random->m_floatStreams[0];
	stream->m_frame = stream->m_multiplier * stream->m_frame + stream->m_increment;
	LegoU32 bits = (stream->m_mantissaMask & stream->m_frame) | stream->m_state;
	return *(LegoFloat*) &bits - 1.0f;
}

// The next value of the first integer stream, or 0 while the random state is
// off. Retail writes this out in line.
static inline LegoU32 NextBoulderSpitterInteger()
{
	GameRandomState* random = GetGameRandomState();
	if (random->m_unk0x48 == 0) {
		return 0;
	}
	GameIntegerRandom* stream = &random->m_integerStreams[0];
	stream->m_state = stream->m_state * stream->m_multiplier + stream->m_increment;
	return stream->m_state;
}

// Retail first default-constructs the record copy (flags 0, the empty name
// and "NoName"), then overwrites all of it. It builds the type word with
// GameObjectType's constructor (0x00401410).
// STUB: LEGORACERS2 0x0046f740
BoulderSpitter::BoulderSpitter(BoulderSpitterTemplate* p_template)
	: GameObject(e_gameObjectClass9, &p_template->m_base, NULL)
{
	m_vtable = &g_boulderSpitterDispatch;
	memcpy(&m_data, p_template, sizeof(m_data));
}

// Retail 0x0046f7d0 (slot +0x10; inside the inventory entry at 0x0046f740).
// Loads the rock model (unless object flag 0x800000 is set) and, below
// renderer level 5, stretches the interval by 5 / level.
void __fastcall InitializeBoulderSpitter(GameObject* p_object, void*)
{
	BoulderSpitter* spitter = (BoulderSpitter*) p_object;
	if (!(spitter->m_flags & 0x800000)) {
		spitter->m_model = LoadModelResource("game data\\common\\effects\\explosions\\models\\rock2.md2", 1, 0, 0);
		LegoS32 level = g_displayRenderer->m_unk0x4d0;
		if (level < 5) {
			spitter->m_data.m_interval = 5.0f / level * spitter->m_data.m_interval;
		}
	}
	spitter->Initialize();
	spitter->m_timer = 0.0f;
	spitter->m_nextTime = 0.0f;
}

// Retail 0x0046f840 (slot +0x18; inside the inventory entry at 0x0046f740).
// Counts the milliseconds and throws a boulder when the wait is over, then
// picks the next wait.
LegoU32 __fastcall UpdateBoulderSpitter(GameObject* p_object, void*, LegoU32)
{
	BoulderSpitter* spitter = (BoulderSpitter*) p_object;
	spitter->m_timer = g_simulationStepMilliseconds + spitter->m_timer;
	if (spitter->m_timer < spitter->m_nextTime || GetGameRandomState()->m_unk0x48 == 0) {
		return 0;
	}
	spitter->m_timer = spitter->m_timer - spitter->m_nextTime;
	if ((NextBoulderSpitterInteger() & 3) == 0) {
		spitter->m_nextTime = 500.0f;
	}
	else {
		LegoFloat interval = spitter->m_data.m_interval;
		LegoFloat spread = NextBoulderSpitterRandom() * interval;
		spitter->m_nextTime = (spitter->m_data.m_interval * 0.5f + spread) * 1000.0f;
	}
	LegoFloat heading = NextBoulderSpitterRandom() * (c_boulderSpitterPi + c_boulderSpitterPi);
	LegoFloat distance = NextBoulderSpitterRandom() * spitter->m_data.m_radius;
	Vector3 position = spitter->m_data.m_position;
	position.m_x = (LegoFloat) sin(heading) * distance + position.m_x;
	position.m_z = (LegoFloat) cos(heading) * distance + position.m_z;
	((EffectsManager*) g_gameController.m_effectsManager)
		->m_explosions->LaunchBoulder(&position, spitter->m_data.m_speed, spitter->m_data.m_pitchSpread, spitter->m_model);
	return 0;
}

// FUNCTION: LEGORACERS2 0x0046fa20
void __fastcall RemoveBoulderSpitter(GameObject* p_object, void*)
{
	BoulderSpitter* spitter = (BoulderSpitter*) p_object;
	spitter->Remove();
	g_modelResourceCache.Release(spitter->m_model);
	spitter->m_model = NULL;
}

static const LegoChar* __fastcall GetBoulderSpitterFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x0046fa80 (factory slot +0x04; inside the inventory entry at 0x0046fa60).
static GameObject* __fastcall ConstructBoulderSpitter(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(BoulderSpitter));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) BoulderSpitter((BoulderSpitterTemplate*) p_template);
}

// Retail table 0x00532c20.
// GLOBAL: LEGORACERS2 0x00532c20
static const GameObjectFactoryDispatch g_boulderSpitterFactoryDispatch = {
	&GetBoulderSpitterFactoryClassName,
	&ConstructBoulderSpitter,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct BoulderSpitterFactoryRegistration : GameObjectFactoryEntry {
	BoulderSpitterFactoryRegistration() : GameObjectFactoryEntry("cBoulderSpitter")
	{
		m_vtable = &g_boulderSpitterFactoryDispatch;
	}
};

// Registered by the static initializer at 0x0046fa60.
// GLOBAL: LEGORACERS2 0x00571c40
static BoulderSpitterFactoryRegistration g_boulderSpitterFactoryRegistration;
