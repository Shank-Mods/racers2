#include "scene/effects/effectsmanager.h"

#include "game/objects/gameobjectdispatch.h"
#include "memory/memoryheap.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <new.h>

extern FoyerSceneCirclePool g_foyerSceneCirclePool;
void __fastcall SecondaryFxManagerDraw(GameObject*, void*);     // 479030, an empty function
struct CharacterCollisionParticleManager;
void __fastcall ClearCharacterCollisionParticles(CharacterCollisionParticleManager*, void*); // 4707c0
// Unfinished boundaries; see controllerdeferred.cpp.
void __fastcall InitializeEffectExplosions(void*, void*);  // 473250
void* __fastcall ConstructEffectFlameTrails(void*, void*); // 475c90

GameObject* __fastcall EffectsManagerDestroy(GameObject*, void*, LegoU32);
void __fastcall EffectsManagerInitialize(GameObject*, void*);
// Unfinished boundaries; see controllerdeferred.cpp.
void __fastcall EffectsManagerRemove(GameObject*, void*);             // 470f50
LegoU32 __fastcall EffectsManagerUpdate(GameObject*, void*, LegoU32); // 471080
void __fastcall EffectsManagerDraw(GameObject*, void*);               // 471100

// Retail table 0x00532c88. It is not labelled as data until the four
// unfinished slots hold recovered functions.
extern const GameObjectDispatchView g_effectsManagerDispatch = {
	&EffectsManagerDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&EffectsManagerInitialize,
	&GameObjectBaseTrue,
	&EffectsManagerUpdate,
	&EffectsManagerRemove,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&EffectsManagerDraw,
	&GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

// Retail builds the type word with the unrecovered helper at 0x00401410.
// STUB: LEGORACERS2 0x00470c80
EffectsManager::EffectsManager(GameObjectTemplate* p_template) : GameObject(0x900, p_template, NULL)
{
	m_vtable = &g_effectsManagerDispatch;
}

// FUNCTION: LEGORACERS2 0x00470cb0
GameObject* __fastcall EffectsManagerDestroy(GameObject* p_object, void*, LegoU32 p_flags)
{
	((EffectsManager*) p_object)->~EffectsManager();
	if (p_flags & 1) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// STUB: LEGORACERS2 0x00470cd0
EffectsManager::~EffectsManager()
{
	m_vtable = &g_effectsManagerDispatch;
}

void __fastcall EffectsManagerInitialize(GameObject* p_object, void*)
{
	((EffectsManager*) p_object)->Initialize();
}

// Allocates and sets up the effect systems in retail order. The call on
// m_unk0x68 resolves to the empty function at 0x00479030.
// STUB: LEGORACERS2 0x00470ce0
void EffectsManager::Initialize()
{
	if ((m_flags & 0x800000) == 0) {
		if (((GameObject*) &g_foyerSceneCirclePool)->m_flags & 1) {
			g_foyerSceneCirclePool.Initialize();
		}
		m_randomVectors = new (AllocateHeapMemory(sizeof(EffectRandomVectors))) EffectRandomVectors;
		m_smoke = new (AllocateHeapMemory(sizeof(EffectSmoke))) EffectSmoke;
		DecompThiscallVoid(&m_smoke->m_vtable->m_initialize, m_smoke);
		m_sparkles = new (AllocateHeapMemory(sizeof(EffectSparkles))) EffectSparkles;
		DecompThiscallVoid(&m_sparkles->m_vtable->m_initialize, m_sparkles);
		m_unk0x68 = new (AllocateHeapMemory(sizeof(EffectUnk0x684))) EffectUnk0x684;
		SecondaryFxManagerDraw((GameObject*) m_unk0x68, NULL);
		m_skidmarks = new (AllocateHeapMemory(sizeof(EffectSkidmarks))) EffectSkidmarks(0, 0x200, 0x20);
		DecompThiscallVoid(&m_skidmarks->m_vtable->m_initialize, m_skidmarks);
		m_furrows = new (AllocateHeapMemory(sizeof(EffectSkidmarks1))) EffectSkidmarks1(1, 0x80, 0x10);
		DecompThiscallVoid(&m_furrows->m_vtable->m_initialize, m_furrows);
		m_iceCracks = new (AllocateHeapMemory(sizeof(EffectSkidmarks2))) EffectSkidmarks2(2, 0x80, 0x10);
		DecompThiscallVoid(&m_iceCracks->m_vtable->m_initialize, m_iceCracks);
		m_dustPuffs = new (AllocateHeapMemory(sizeof(EffectDustPuffs))) EffectDustPuffs;
		DecompThiscallVoid(&m_dustPuffs->m_vtable->m_initialize, m_dustPuffs);
		m_geysers = new (AllocateHeapMemory(sizeof(EffectGeysers))) EffectGeysers;
		m_geysers->Initialize();
		m_fireworks = new (AllocateHeapMemory(sizeof(EffectFireworks))) EffectFireworks;
		m_fireworks->Initialize();
		m_unk0x84 = new (AllocateHeapMemory(sizeof(EffectUnk0x1818))) EffectUnk0x1818;
		DecompThiscallVoid(&m_unk0x84->m_vtable->m_initialize, m_unk0x84);
		void* flameTrails = AllocateHeapMemory(0x4440);
		m_flameTrails =
			(flameTrails != NULL) ? (EffectSystemObject*) ConstructEffectFlameTrails(flameTrails, NULL) : NULL;
		DecompThiscallVoid(&m_flameTrails->m_vtable->m_initialize, m_flameTrails);
		m_explosions = new (AllocateHeapMemory(sizeof(EffectExplosions))) EffectExplosions;
	}
	GameObject::Initialize();
	InitializeEffectExplosions(m_explosions, NULL);
	m_skidmarks->Reset();
	m_iceCracks->Reset();
	m_furrows->Reset();
	ClearCharacterCollisionParticles((CharacterCollisionParticleManager*) m_dustPuffs, NULL);
}
