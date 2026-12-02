#include "audio/service/audioservice.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"

#include <string.h>

// A placed track sound (class "Sound"). The saved record is a
// GameObjectTemplate followed by an AudioSourceTemplate; the factory hands
// that to the audio service as a source with no owner and creates no object.
// It returns 1, which the world loader (LoadWorldLayer) skips.

static const LegoChar* __fastcall GetWorldSoundFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004ff930 (inside the inventory entry at 0x004ff910). Records with
// an empty owner name are ignored.
static GameObject* __fastcall ConstructWorldSound(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	const LegoChar* source = (const LegoChar*) p_template + sizeof(GameObjectTemplate);
	if (strlen(source) != 0) {
		AudioService* audio = GetAudioService(TRUE);
		audio->m_vtable->m_addSource(audio, NULL, (const LegoU32*) source, 0, 1);
	}
	return (GameObject*) 1;
}

// Retail table 0x00537320.
// GLOBAL: LEGORACERS2 0x00537320
static const GameObjectFactoryDispatch g_worldSoundFactoryDispatch = {
	&GetWorldSoundFactoryClassName,
	&ConstructWorldSound,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct WorldSoundFactoryRegistration : GameObjectFactoryEntry {
	WorldSoundFactoryRegistration() : GameObjectFactoryEntry("Sound") { m_vtable = &g_worldSoundFactoryDispatch; }
};

// Registered by the static initializer at 0x004ff910.
// GLOBAL: LEGORACERS2 0x006f9ae0
static WorldSoundFactoryRegistration g_worldSoundFactoryRegistration;
