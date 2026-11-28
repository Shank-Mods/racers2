#include "audio/sources/collisionsfxmanager.h"

#include "audio/sources/audiosourcetemplate.h"
#include "game/objects/gameobjectdispatch.h"

#include <stdio.h>

void __fastcall CollisionSfxManagerInitialize(GameObject*, void*);
void __fastcall CollisionSfxManagerRemove(GameObject*, void*);

// GLOBAL: LEGORACERS2 0x00531120
extern const GameObjectDispatchView g_collisionSfxManagerDispatch = {
	&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&CollisionSfxManagerInitialize,
	&GameObjectBaseZero,
	&GameObjectBaseZeroOneArgument,
	&CollisionSfxManagerRemove,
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

// Retail builds the type word with the unrecovered helper at 0x00401410.
// STUB: LEGORACERS2 0x0043c9d0
CollisionSfxManager::CollisionSfxManager(GameObjectTemplate* p_template) : GameObject(0x900, p_template, NULL)
{
	m_soundCount = 0;
	m_vtable = &g_collisionSfxManagerDispatch;
}

// Retail 0x0043ca00. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 CollisionSfxManagerGetObjectSize()
{
	return sizeof(CollisionSfxManager);
}

void __fastcall CollisionSfxManagerInitialize(GameObject* p_object, void*)
{
	((CollisionSfxManager*) p_object)->Initialize();
}

// Registers "Game Data\Sounds\impacts\ColNN.vag" for NN = 01..14 with the
// audio service and keeps each source record.
// Retail 0x0043ca10. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void CollisionSfxManager::Initialize()
{
	if ((m_flags & 0x800000) == 0) {
		m_soundCount = 14;
		AudioService* audio = GetAudioService(1);
		for (LegoS32 number = 1; number - 1 < m_soundCount; number++) {
			LegoChar name[16] = "Colxx";
			name[3] = (LegoChar) (number / 10 + '0');
			name[4] = (LegoChar) (number % 10 + '0');
			LegoChar path[128];
			sprintf(path, "Game Data\\Sounds\\impacts\\%s.vag", name);

			AudioSourceTemplate source;
			source.m_ownerName = m_first;
			source.m_sourceName = CharBuffer24(name);
			source.m_path = CharBuffer128(path);
			source.m_flags[1] = 1;
			source.m_flags[2] = 1;
			source.m_gain[0] = 1.0f;
			source.m_gain[1] = 1.0f;
			source.m_gain[2] = 1.0f;
			source.m_flags[0] = 0;
			source.m_flags[3] = 5;
			source.m_falloff = 30.0f;
			source.m_range = 150.0f;
			for (LegoS32 value = 0; value < 11; value++) {
				source.m_values[value] = 0;
			}
			source.m_empty = CharBuffer24("Empty");
			DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &source, (LegoU32) this, 0);

			CharBuffer24 lookup(name);
			AudioSourceRecord* sound =
				DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) this, (LPCSTR) lookup.m_data);
			m_sounds[number - 1] = sound;
			DecompThiscallVoid(&sound->m_vtable->m_setPlaybackGains, sound, 0.9f, 0.9f);
			sound = m_sounds[number - 1];
			DecompThiscallVoid(&sound->m_vtable->m_setMaximumGain, sound, 1.0f);
			sound = m_sounds[number - 1];
			DecompThiscallVoid(&sound->m_vtable->m_setFlagsHigh, sound, 0x1c0);
		}
	}
	GameObject::Initialize();
}

void __fastcall CollisionSfxManagerRemove(GameObject* p_object, void*)
{
	((CollisionSfxManager*) p_object)->Remove();
}

// FUNCTION: LEGORACERS2 0x0043cc80
void CollisionSfxManager::Remove()
{
	GameObject::Remove();
	AudioService* audio = GetAudioService(1);
	for (LegoS32 index = m_soundCount - 1; index >= 0; index--) {
		DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, m_sounds[index]);
	}
}
