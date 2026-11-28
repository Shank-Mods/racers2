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

GameObject* __fastcall EffectsManagerDestroy(GameObject*, void*, LegoU32);
void __fastcall EffectsManagerInitialize(GameObject*, void*);
void __fastcall EffectsManagerRemove(GameObject*, void*);
LegoU32 __fastcall EffectsManagerUpdate(GameObject*, void*, LegoU32);
void __fastcall EffectsManagerDraw(GameObject*, void*);
// Unfinished boundaries; see controllerdeferred.cpp.
void __fastcall UpdateEffectUnk0x684(void*, void*, LegoU32); // 46fb50
void __fastcall UpdateEffectRandomVectors(void*, void*);     // 47b260

// GLOBAL: LEGORACERS2 0x00532c88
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

// FUNCTION: LEGORACERS2 0x00470cd0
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
		m_flares = new (AllocateHeapMemory(sizeof(EffectFlares))) EffectFlares;
		DecompThiscallVoid(&m_flares->m_vtable->m_initialize, m_flares);
		m_flameTrails = new (AllocateHeapMemory(sizeof(EffectFlameTrails))) EffectFlameTrails;
		DecompThiscallVoid(&m_flameTrails->m_vtable->m_initialize, m_flameTrails);
		m_explosions = new (AllocateHeapMemory(sizeof(EffectExplosions))) EffectExplosions;
	}
	GameObject::Initialize();
	m_explosions->Initialize();
	m_skidmarks->Reset();
	m_iceCracks->Reset();
	m_furrows->Reset();
	ClearCharacterCollisionParticles((CharacterCollisionParticleManager*) m_dustPuffs, NULL);
}

void __fastcall EffectsManagerRemove(GameObject* p_object, void*)
{
	((EffectsManager*) p_object)->Remove();
}

// Shuts every effect system down and frees it, roughly in reverse order of
// creation.
// FUNCTION: LEGORACERS2 0x00470f50
void EffectsManager::Remove()
{
	m_explosions->Shutdown();
	FreeHeapMemory(m_explosions);
	DecompThiscallVoid(&m_flameTrails->m_vtable->m_shutdown, m_flameTrails);
	FreeHeapMemory(m_flameTrails);
	DecompThiscallVoid(&m_flares->m_vtable->m_shutdown, m_flares);
	FreeHeapMemory(m_flares);
	m_fireworks->Shutdown();
	EffectFireworks* fireworks = m_fireworks;
	if (fireworks != NULL) {
		fireworks->Free();
		FreeHeapMemory(fireworks);
	}
	m_geysers->Shutdown();
	EffectGeysers* geysers = m_geysers;
	if (geysers != NULL) {
		geysers->Free();
		FreeHeapMemory(geysers);
	}
	DecompThiscallVoid(&m_dustPuffs->m_vtable->m_shutdown, m_dustPuffs);
	FreeHeapMemory(m_dustPuffs);
	DecompThiscallVoid(&m_iceCracks->m_vtable->m_shutdown, m_iceCracks);
	FreeHeapMemory(m_iceCracks);
	DecompThiscallVoid(&m_furrows->m_vtable->m_shutdown, m_furrows);
	FreeHeapMemory(m_furrows);
	DecompThiscallVoid(&m_skidmarks->m_vtable->m_shutdown, m_skidmarks);
	FreeHeapMemory(m_skidmarks);
	SecondaryFxManagerDraw((GameObject*) m_unk0x68, NULL);
	FreeHeapMemory(m_unk0x68);
	DecompThiscallVoid(&m_sparkles->m_vtable->m_shutdown, m_sparkles);
	FreeHeapMemory(m_sparkles);
	DecompThiscallVoid(&m_smoke->m_vtable->m_shutdown, m_smoke);
	FreeHeapMemory(m_smoke);
	FreeHeapMemory(m_randomVectors);
	GameObject::Remove();
}

LegoU32 __fastcall EffectsManagerUpdate(GameObject* p_object, void*, LegoU32 p_elapsed)
{
	return ((EffectsManager*) p_object)->Update(p_elapsed);
}

// STUB: LEGORACERS2 0x00471080
LegoU32 EffectsManager::Update(LegoU32 p_elapsed)
{
	UpdateEffectRandomVectors(m_randomVectors, NULL);
	DecompThiscall(EFFECT_UPDATE_SLOT(&m_smoke->m_vtable->m_update), m_smoke);
	DecompThiscall(EFFECT_UPDATE_SLOT(&m_sparkles->m_vtable->m_update), m_sparkles);
	m_explosions->Update();
	UpdateEffectUnk0x684(m_unk0x68, NULL, p_elapsed);
	DecompThiscall(EFFECT_UPDATE_SLOT(&m_skidmarks->m_vtable->m_update), m_skidmarks);
	DecompThiscall(EFFECT_UPDATE_SLOT(&m_furrows->m_vtable->m_update), m_furrows);
	DecompThiscall(EFFECT_UPDATE_SLOT(&m_iceCracks->m_vtable->m_update), m_iceCracks);
	DecompThiscall(EFFECT_UPDATE_SLOT(&m_flares->m_vtable->m_update), m_flares);
	m_geysers->Update();
	m_fireworks->Update();
	DecompThiscall(EFFECT_UPDATE_SLOT(&m_flameTrails->m_vtable->m_update), m_flameTrails);
	return 1;
}

void __fastcall EffectsManagerDraw(GameObject* p_object, void*)
{
	((EffectsManager*) p_object)->Draw();
}

// FUNCTION: LEGORACERS2 0x00471100
void EffectsManager::Draw()
{
	DecompThiscallVoid(&m_smoke->m_vtable->m_draw, m_smoke);
	DecompThiscallVoid(&m_sparkles->m_vtable->m_draw, m_sparkles);
	m_explosions->Draw();
	DecompThiscallVoid(&m_skidmarks->m_vtable->m_draw, m_skidmarks);
	DecompThiscallVoid(&m_furrows->m_vtable->m_draw, m_furrows);
	DecompThiscallVoid(&m_iceCracks->m_vtable->m_draw, m_iceCracks);
	DecompThiscallVoid(&m_flares->m_vtable->m_draw, m_flares);
	m_geysers->Draw();
	m_fireworks->Draw();
	DecompThiscallVoid(&m_flameTrails->m_vtable->m_draw, m_flameTrails);
}
