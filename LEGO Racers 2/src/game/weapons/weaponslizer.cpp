#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "game/weapons/weaponcommon.h"
#include "memory/memoryheap.h"
#include "render/core/renderer.h"
#include "scene/effects/effectexplosions.h"

// The slizer (kind 5, PS2 WeaponSlizer): a spinning disk with a trail.
//   +0x1a0   cleared             +0x1dc   sensor object (see weaponcorkscrew.cpp)
//   +0x1e0   0x30 cleared words  +0x10a4  sixty-four trail quads
//   +0x2ca8  the SL_FIRE, SL_FLY, SL_BOUNCE and SL_EXPLODE sound records

GameObject* __fastcall ConstructDiskSensor(void*, void*); // 48d590

// Retail 0x00548c78: two texture paths and their textures, loaded once for
// all slizers. Initialised data in retail; not labelled here because the
// paths are pointers to string literals.
static struct {
	const LegoChar* m_paths[2];
	LegoS32 m_textures[2];
} g_slizerTextures = {
	{"game data\\common\\effects\\common\\textures\\star.tga",
	 "game data\\common\\effects\\common\\textures\\disc trail\\trail01.tga"},
	{-1, -1}
};

// The four sound templates. Retail fills each in its own start-up
// initialiser; all use the owner name "noname" and the usual settings.
static AudioSourceTemplate g_slizerFlySound;     // 0x00576228
static AudioSourceTemplate g_slizerBounceSound;  // 0x00576370
static AudioSourceTemplate g_slizerFireSound;    // 0x005760f8
static AudioSourceTemplate g_slizerExplodeSound; // 0x00576580

void __fastcall LoadSlizerSounds(GameObject*, void*);

// Retail 0x0048b8d0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall InitializeWeaponSlizer(GameObject* p_weapon, void*)
{
	GameObject** sensor = &WeaponField<GameObject*>(p_weapon, 0x1dc);
	if ((p_weapon->m_flags & 0x800000) == 0) {
		if (g_slizerTextures.m_textures[0] == -1) {
			g_slizerTextures.m_textures[0] =
				g_displayRenderer->CreateTextureResource(g_slizerTextures.m_paths[0], 0, -1, 1, 1);
		}
		if (g_slizerTextures.m_textures[1] == -1) {
			g_slizerTextures.m_textures[1] =
				g_displayRenderer->CreateTextureResource(g_slizerTextures.m_paths[1], 0, -1, 1, 1);
		}
		LoadSlizerSounds(p_weapon, NULL);
		void* storage = AllocateHeapMemory(0x1a0);
		GameObject* object = (storage != NULL) ? ConstructDiskSensor(storage, NULL) : NULL;
		*sensor = object;
		object->m_flags |= 0x400000;
	}
	InitializeWeapon(p_weapon, NULL);
	GameObject* object = *sensor;
	DecompThiscallVoid(&object->m_vtable->m_initialize, object);
	if ((p_weapon->m_flags & 8) != 8) {
		p_weapon->m_flags |= 8;
		if ((p_weapon->m_flags & 8) == 0) {
			p_weapon->m_flags |= 0x2000000;
		}
	}
	if ((p_weapon->m_flags & 4) != 4) {
		p_weapon->m_flags |= 4;
	}
	if ((p_weapon->m_flags & 2) != 2) {
		p_weapon->m_flags |= 2;
	}
	p_weapon->m_flags = (p_weapon->m_flags & 0xffe09fff) | 0x8000;

	LegoS32 texture = g_slizerTextures.m_textures[1];
	ExplosionQuad* quad = &WeaponField<ExplosionQuad>(p_weapon, 0x10a4);
	for (LegoS32 index = 0; index < 0x40; index++, quad++) {
		quad->m_texture = texture;
		quad->m_corners[0].m_u = 0.0f;
		quad->m_corners[1].m_u = 1.0f;
		quad->m_corners[2].m_u = 0.0f;
		quad->m_corners[3].m_u = 1.0f;
		quad->m_corners[0].m_v = 1.0f;
		quad->m_corners[1].m_v = 1.0f;
		quad->m_corners[2].m_v = 0.0f;
		quad->m_corners[3].m_v = 0.0f;
		quad->m_unk0x04 = 2;
	}
	LegoU32* cleared = &WeaponField<LegoU32>(p_weapon, 0x1e0);
	for (LegoS32 word = 0; word < 0x30; word++) {
		cleared[word] = 0;
	}
	WeaponField<LegoU32>(p_weapon, 0x1a0) = 0;
}

// STUB: LEGORACERS2 0x0048ce60
static void InitializeSlizerFlySound()
{
	g_slizerFlySound = MakeAudioSourceTemplate(
		CharBuffer24("noname"),
		CharBuffer24("SL_FLY"),
		CharBuffer128("game data\\sounds\\weapons\\loops\\slfly.vag")
	);
}

// STUB: LEGORACERS2 0x0048cf90
static void InitializeSlizerBounceSound()
{
	g_slizerBounceSound = MakeAudioSourceTemplate(
		CharBuffer24("noname"),
		CharBuffer24("SL_BOUNCE"),
		CharBuffer128("game data\\sounds\\weapons\\slbounce.vag")
	);
}

// STUB: LEGORACERS2 0x0048d0c0
static void InitializeSlizerFireSound()
{
	g_slizerFireSound = MakeAudioSourceTemplate(
		CharBuffer24("noname"),
		CharBuffer24("SL_FIRE"),
		CharBuffer128("game data\\sounds\\weapons\\slfire.vag")
	);
}

// STUB: LEGORACERS2 0x0048d1f0
static void InitializeSlizerExplodeSound()
{
	g_slizerExplodeSound = MakeAudioSourceTemplate(
		CharBuffer24("noname"),
		CharBuffer24("SL_EXPLODE"),
		CharBuffer128("game data\\sounds\\weapons\\slhit.vag")
	);
}

struct SlizerSoundStartup {
	SlizerSoundStartup()
	{
		InitializeSlizerFlySound();
		InitializeSlizerBounceSound();
		InitializeSlizerFireSound();
		InitializeSlizerExplodeSound();
	}
};
static SlizerSoundStartup g_slizerSoundStartup;

// Registers the four sounds and keeps their records. PS2
// WeaponSlizer::LoadSounds.
// STUB: LEGORACERS2 0x0048d310
void __fastcall LoadSlizerSounds(GameObject* p_weapon, void*)
{
	AudioService* audio = GetAudioService(1);
	DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &g_slizerFlySound, (LegoU32) p_weapon, 0);
	DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &g_slizerBounceSound, (LegoU32) p_weapon, 0);
	DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &g_slizerFireSound, (LegoU32) p_weapon, 0);
	DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &g_slizerExplodeSound, (LegoU32) p_weapon, 0);
	CharBuffer24 fly("SL_FLY");
	WeaponField<AudioSourceRecord*>(p_weapon, 0x2cac) =
		DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_weapon, (LPCSTR) fly.m_data);
	CharBuffer24 bounce("SL_BOUNCE");
	WeaponField<AudioSourceRecord*>(p_weapon, 0x2cb0) =
		DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_weapon, (LPCSTR) bounce.m_data);
	CharBuffer24 fire("SL_FIRE");
	WeaponField<AudioSourceRecord*>(p_weapon, 0x2ca8) =
		DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_weapon, (LPCSTR) fire.m_data);
	CharBuffer24 explode("SL_EXPLODE");
	WeaponField<AudioSourceRecord*>(p_weapon, 0x2cb4) =
		DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_weapon, (LPCSTR) explode.m_data);
}
