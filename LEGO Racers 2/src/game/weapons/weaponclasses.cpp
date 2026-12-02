#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gamemanager.h"
#include "game/weapons/weaponsmanager.h"
#include "physics/collision/collisionservice.h"
#include "math/scalarutil.h"
#include "memory/memoryheap.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/draw/rendererdrawpacketview.h"
#include "scene/effects/effectexplosions.h"
#include "game/weapons/weaponcommon.h"
#include "game/weapons/weapontables.h"
#include "scene/objects/foyermodelrender.h"

#include "game/objects/gameobjectmodelbinding.h"
#include "render/models/modelresource.h"

#include <math.h>
#include <new.h>

extern LegoFloat g_spriteSineTable[256];
extern LegoU32 g_spriteSineTableInitialized;

// The weapon classes. Every weapon is a foyer model object (a GameObject with
// a physical state at +0x58) of type 0xb00 with a weapon kind at +0x180; the
// nine classes add their own storage and tables. Only the constructors are
// recovered, so the classes are described by offsets here until their other
// code shows what the fields are. Their tables come from weapontables.cpp.
//
// Several classes hold arrays of quads (0x70 bytes: a word 2, a zero word at
// +0x08 and four 0x18-byte corners whose constructor is empty), the same
// record the explosion quad set uses.

// Base weapon fields: +0x184 state (0 idle, 2 active, 3 expired), +0x18c
// seconds left while active, +0x190 the argument it was fired with.

// The base weapon constructor. Retail builds the type word with the
// unrecovered helper at 0x00401410.
// STUB: LEGORACERS2 0x004813c0
GameObject* __fastcall ConstructWeapon(GameObject* p_weapon, void*, GameObjectTemplate* p_template)
{
	ConstructFoyerModelRenderObject(p_weapon, NULL, 0xb00, p_template);
	WeaponField<LegoU32>(p_weapon, 0x184) = 0;
	SetWeaponTables(p_weapon, &g_weaponBaseObjectDispatch, &g_weaponBaseLifecycleDispatch);
	return p_weapon;
}

struct ModelShadowData;
void __fastcall ConfigureCharacterShadowBounds(ModelShadowData*, void*, ModelBounds*, LegoFloat, LegoFloat);
void __fastcall ReleaseCharacterVisualModelBinding(GameObjectModelBinding*, void*, LegoU32, LegoU32, LegoU32);

// Kind 3: the bloodhound. Eight 0x58-byte records at +0x1f8 (a zero word, a zero word at
// +0x08 and three 0x18-byte corners). Also fills four statics with the cosine
// and sine of 4 and 8 degrees.
// GLOBAL: LEGORACERS2 0x005737b8
LegoFloat g_weapon0x4f0Cosine4;
// GLOBAL: LEGORACERS2 0x005737bc
LegoFloat g_weapon0x4f0Sine4;
// GLOBAL: LEGORACERS2 0x005737c0
LegoFloat g_weapon0x4f0Cosine8;
// GLOBAL: LEGORACERS2 0x005737c4
LegoFloat g_weapon0x4f0Sine8;

// Shared weapon setup: the model object's setup, then idle state, flag 4 and
// no collision. PS2 LegoWeapon::InitialiseObject.
// STUB: LEGORACERS2 0x00481410
void __fastcall InitializeWeapon(GameObject* p_weapon, void*)
{
	InitializeFoyerModelRenderObject(p_weapon, NULL);
	WeaponField<LegoU32>(p_weapon, 0x184) = 0;
	WeaponField<LegoU32>(p_weapon, 0x190) = 0;
	if ((p_weapon->m_flags & 4) != 4) {
		p_weapon->m_flags |= 4;
	}
	SleepWeaponCollision(p_weapon, NULL);
}

// PS2 LegoWeapon::SleepWeaponCollision.
// FUNCTION: LEGORACERS2 0x00481450
void __fastcall SleepWeaponCollision(GameObject* p_weapon, void*)
{
	CollisionProxy* proxy = WeaponField<CollisionProxy*>(p_weapon, 0x60);
	if (proxy != NULL) {
		DetachCollisionProxy(proxy);
	}
}

// The reverse of SleepWeaponCollision: puts the weapon's collision proxy back
// into the collision service. Used by fired weapons that hit things.
// FUNCTION: LEGORACERS2 0x00481460
void __fastcall WakeWeaponCollision(GameObject* p_weapon, void*)
{
	CollisionProxy* proxy = WeaponField<CollisionProxy*>(p_weapon, 0x60);
	if (proxy != NULL) {
		AttachCollisionProxy(proxy);
	}
}

// Base update slot (+0x18): counts an active weapon's time down and marks it
// expired. Returns 1 only while active.
// STUB: LEGORACERS2 0x00481470
LegoU32 __fastcall UpdateWeapon(GameObject* p_weapon, void*, LegoFloat p_elapsed)
{
	if (WeaponField<LegoU32>(p_weapon, 0x184) != 2) {
		return 0;
	}
	WeaponField<LegoFloat>(p_weapon, 0x18c) -= p_elapsed;
	if (WeaponField<LegoFloat>(p_weapon, 0x18c) <= 0.0f) {
		WeaponField<LegoU32>(p_weapon, 0x184) = 3;
	}
	return 1;
}

// Base slot +0x58: activates the weapon for five seconds, records it in the
// manager's active list and clears flag 4.
// STUB: LEGORACERS2 0x004814b0
void __fastcall FireWeapon(GameObject* p_weapon, void*, void* p_owner)
{
	WeaponField<LegoU32>(p_weapon, 0x184) = 2;
	WeaponField<LegoFloat>(p_weapon, 0x18c) = 5.0f;
	WeaponField<void*>(p_weapon, 0x190) = p_owner;
	((WeaponsManager*) g_gameController.m_weaponsManager)->AddActiveWeapon(p_weapon, p_owner);
	if (p_weapon->m_flags & 4) {
		p_weapon->m_flags &= ~4;
	}
}

// Base slot +0x60: returns the weapon to idle, removes it from the active
// list, sets flag 4 and removes its collision.
// STUB: LEGORACERS2 0x00481500
void __fastcall StopWeapon(GameObject* p_weapon, void*)
{
	void* owner = WeaponField<void*>(p_weapon, 0x190);
	WeaponField<LegoU32>(p_weapon, 0x184) = 0;
	((WeaponsManager*) g_gameController.m_weaponsManager)->RemoveActiveWeapon(p_weapon, owner);
	if ((p_weapon->m_flags & 4) != 4) {
		p_weapon->m_flags |= 4;
	}
	SleepWeaponCollision(p_weapon, NULL);
}

// STUB: LEGORACERS2 0x00481910
GameObject* __fastcall ConstructWeapon0x4f0(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	for (LegoS32 index = 0; index < 8; index++) {
		WeaponField<LegoU32>(weapon, 0x1f8 + index * 0x58) = 0;
		WeaponField<LegoU16>(weapon, 0x1f8 + index * 0x58 + 8) = 0;
	}
	SetWeaponTables(weapon, &g_weaponBloodhoundObjectDispatch, &g_weaponBloodhoundLifecycleDispatch);
	WeaponField<LegoU32>(weapon, 0x180) = 3;
	LegoFloat degree = 3.14159274f * (1.0f / 180.0f);
	g_weapon0x4f0Cosine4 = (LegoFloat) cos(degree * 4.0f);
	g_weapon0x4f0Sine4 = (LegoFloat) sqrt(1.0f - g_weapon0x4f0Cosine4 * g_weapon0x4f0Cosine4);
	g_weapon0x4f0Cosine8 = (LegoFloat) cos(degree * 8.0f);
	g_weapon0x4f0Sine8 = (LegoFloat) sqrt(1.0f - g_weapon0x4f0Cosine8 * g_weapon0x4f0Cosine8);
	return weapon;
}

// The bloodhound (kind 3, PS2 WeaponBloodhound): a homing missile with an
// engine burst and a small shadow.
//   +0x194, +0x1b4  eight floats each, both set to 0.28 cos(k / 8 turn)
//   +0x1f8          eight engine records (three corners each)
//   +0x4b8          bh_engburst_01..03 textures
//   +0x4e4          the Launch, FlyLoop and Explode sound records
// On the first setup the model's shadow is replaced (the same call the
// character code makes) and sized 1.3 x 1.3. Retail keeps the sound paths and
// templates as function-local statics (0x005731a8..0x00573787).
// STUB: LEGORACERS2 0x004819f0
void __fastcall InitializeWeaponBloodhound(GameObject* p_weapon, void*)
{
	LegoU32 created = 0;
	if ((p_weapon->m_flags & 0x800000) == 0) {
		created = 1;
		LegoChar path[45] = "game data\\common\\textures\\bh_engburst_01.tga";
		LegoS32* textures = &WeaponField<LegoS32>(p_weapon, 0x4b8);
		for (LegoS32 index = 0; index < 3; index++) {
			path[39] = (LegoChar) ('1' + index);
			textures[index] = g_displayRenderer->CreateTextureResource(path, 0, -1, 1, 1);
		}

		AudioService* audio = GetAudioService(1);
		AudioSourceRecord** sounds = &WeaponField<AudioSourceRecord*>(p_weapon, 0x4e4);
		CharBuffer24 names[3];
		names[0] = CharBuffer24("Launch");
		names[1] = CharBuffer24("FlyLoop");
		names[2] = CharBuffer24("Explode");
		static CharBuffer128 launchPath("Game Data\\sounds\\weapons\\csfire.vag");
		static CharBuffer128 flyPath("Game Data\\sounds\\weapons\\loops\\bhfirelp.vag");
		static CharBuffer128 explodePath("Game Data\\sounds\\weapons\\bhhit.vag");
		static AudioSourceTemplate launch = MakeAudioSourceTemplate(p_weapon->m_first, names[0], launchPath);
		static AudioSourceTemplate fly = MakeAudioSourceTemplate(p_weapon->m_first, names[1], flyPath);
		static AudioSourceTemplate explode = MakeAudioSourceTemplate(p_weapon->m_first, names[2], explodePath);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &launch, (LegoU32) p_weapon, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &fly, (LegoU32) p_weapon, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &explode, (LegoU32) p_weapon, 0);
		for (LegoS32 sound = 0; sound < 3; sound++) {
			AudioSourceRecord* record =
				DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_weapon, (LPCSTR) names[sound].m_data);
			sounds[sound] = record;
			DecompThiscallVoid(&record->m_vtable->m_setPlaybackGains, record, 1.0f, 1.0f);
			record = sounds[sound];
			DecompThiscallVoid(&record->m_vtable->m_setMaximumGain, record, 1.0f);
			record = sounds[sound];
			DecompThiscallVoid(&record->m_vtable->m_setFlagsHigh, record, sound == 1 ? 0x5c0 : 0x1c0);
			record = sounds[sound];
			DecompThiscallVoid(&record->m_vtable->m_clearSourceFlag, record);
		}
	}

	InitializeWeapon(p_weapon, NULL);
	if (created == 1) {
		GameObjectModelBinding* binding = (GameObjectModelBinding*) p_weapon->m_unk0x48;
		ReleaseCharacterVisualModelBinding(binding, NULL, created, 0, 0);
		ModelResource* model = (ModelResource*) ((GameObjectModelBinding*) p_weapon->m_unk0x48)->m_model;
		ConfigureCharacterShadowBounds((ModelShadowData*) model->m_unk0x28, NULL, model->m_bounds, 1.3f, 1.3f);
	}
	if ((p_weapon->m_flags & 8) != 8) {
		p_weapon->m_flags |= 8;
	}
	if ((p_weapon->m_flags & 4) != 4) {
		p_weapon->m_flags |= 4;
	}
	if ((p_weapon->m_flags & 2) != 2) {
		p_weapon->m_flags |= 2;
	}

	LegoFloat* first = &WeaponField<LegoFloat>(p_weapon, 0x194);
	LegoFloat* second = &WeaponField<LegoFloat>(p_weapon, 0x1b4);
	LegoFloat step = (3.14159274f + 3.14159274f) * 0.125f;
	LegoFloat angle = 0.0f;
	for (LegoS32 index = 0; index < 8; index++) {
		LegoFloat value = (LegoFloat) cos(angle) * 0.28f;
		second[index] = value;
		first[index] = value;
		angle += step;
	}

	for (LegoS32 record = 0; record < 8; record++) {
		LegoU8* entry = &WeaponField<LegoU8>(p_weapon, 0x1f8 + record * 0x58);
		*(LegoU32*) (entry + 0x04) = 2;
		*(LegoU32*) (entry + 0x1c) = 0xffffffff;
		*(LegoFloat*) (entry + 0x20) = 0.0f;
		*(LegoFloat*) (entry + 0x24) = 1.0f;
		*(LegoU32*) (entry + 0x34) = 0xffffffff;
		*(LegoFloat*) (entry + 0x38) = 1.0f;
		*(LegoFloat*) (entry + 0x3c) = 1.0f;
		*(LegoU32*) (entry + 0x4c) = 0xffffffff;
		*(LegoFloat*) (entry + 0x50) = 1.0f;
		*(LegoFloat*) (entry + 0x54) = 0.0f;
	}
}

// Kind 4: the corkscrew. Eight quads at +0x22c.
// STUB: LEGORACERS2 0x00483a50
GameObject* __fastcall ConstructWeaponCorkscrew(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	ConstructWeaponQuads(weapon, 0x22c, 8);
	SetWeaponTables(weapon, &g_weaponCorkscrewObjectDispatch, &g_weaponCorkscrewLifecycleDispatch);
	WeaponField<LegoU32>(weapon, 0x180) = 4;
	WeaponField<LegoS32>(weapon, 0x218) = -1;
	return weapon;
}

// Kind 9: the ice spikes. Sixteen 0x84-byte records at +0x198, each built by the small
// constructor at 0x00485d00 with a zero argument (the argument, then a zero
// word at +0x08) followed by three 0x18-byte corners.
// Set once the shared spike shape below has been built.
// GLOBAL: LEGORACERS2 0x005740a0
LegoU32 g_icespikeShapeReady;

// One spike per sixteenth of a turn: the tip (0, 5, 0), two base points on a
// circle of radius 2.4 and a midpoint at height 2.5 on a circle of radius 1.2.
// GLOBAL: LEGORACERS2 0x005741c0
Vector3 g_icespikeShape[16][4];

// STUB: LEGORACERS2 0x00485c90
GameObject* __fastcall ConstructWeapon0x9f8(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	for (LegoS32 index = 0; index < 0x10; index++) {
		WeaponField<LegoU32>(weapon, 0x198 + index * 0x84) = 0;
		WeaponField<LegoU16>(weapon, 0x198 + index * 0x84 + 8) = 0;
	}
	SetWeaponTables(weapon, &g_weaponIcespikesObjectDispatch, &g_weaponIcespikesLifecycleDispatch);
	WeaponField<LegoU32>(weapon, 0x180) = 9;
	g_icespikeShapeReady = 0;
	return weapon;
}

// The ice spikes (kind 9, PS2 WeaponIcespikes): sixteen white quads with the
// ice crystal texture, and the shared spike shape built on first use.
//   +0x194  texture    +0x198  sixteen records (three corners each)
// STUB: LEGORACERS2 0x00485d40
void __fastcall InitializeWeaponIcespikes(GameObject* p_weapon, void*)
{
	if ((p_weapon->m_flags & 0x800000) == 0) {
		LegoS32 texture =
			g_displayRenderer->CreateTextureResource("game data\\arctic\\textures\\icecrystal.tga", 0, -1, 1, 1);
		WeaponField<LegoS32>(p_weapon, 0x194) = texture;
		for (LegoS32 record = 0; record < 0x10; record++) {
			LegoU8* entry = &WeaponField<LegoU8>(p_weapon, 0x198 + record * 0x84);
			*(LegoU32*) (entry + 0x04) = 2;
			*(LegoFloat*) (entry + 0x20) = 0.0f;
			*(LegoFloat*) (entry + 0x38) = 1.0f;
			*(LegoFloat*) (entry + 0x3c) = 1.0f;
			*(LegoFloat*) (entry + 0x50) = 1.0f;
			*(LegoFloat*) (entry + 0x24) = 1.0f;
			*(LegoFloat*) (entry + 0x54) = 0.0f;
			*(LegoU32*) (entry + 0x1c) = 0xffffffff;
			*(LegoU32*) (entry + 0x34) = 0xffffffff;
			*(LegoU32*) (entry + 0x4c) = 0xffffffff;
			*(LegoS32*) (entry + 0x0c) = WeaponField<LegoS32>(p_weapon, 0x194);
		}
		if (g_icespikeShapeReady == 0) {
			g_icespikeShapeReady = 1;
			LegoFloat step = (3.14159274f + 3.14159274f) * 0.0625f;
			LegoFloat halfStep = step * 0.5f;
			LegoFloat innerRadius = 2.4f * 0.5f;
			LegoFloat angle = 0.0f;
			for (LegoS32 spike = 0; spike < 0x10; spike++) {
				Vector3* shape = g_icespikeShape[spike];
				shape[0].m_x = 0.0f;
				shape[0].m_y = 5.0f;
				shape[0].m_z = 0.0f;
				LegoFloat next = angle + step;
				shape[1].m_x = (LegoFloat) cos(angle) * 2.4f;
				shape[1].m_y = 0.0f;
				shape[1].m_z = (LegoFloat) sin(angle) * 2.4f;
				shape[2].m_x = (LegoFloat) cos(next) * 2.4f;
				shape[2].m_y = 0.0f;
				shape[2].m_z = (LegoFloat) sin(next) * 2.4f;
				LegoFloat middle = halfStep + angle;
				shape[3].m_x = (LegoFloat) cos(middle) * innerRadius;
				shape[3].m_y = 5.0f * 0.5f;
				shape[3].m_z = (LegoFloat) sin(middle) * innerRadius;
				angle = next;
			}
		}
	}
	InitializeWeapon(p_weapon, NULL);
	if ((p_weapon->m_flags & 8) != 8) {
		p_weapon->m_flags |= 8;
	}
	if ((p_weapon->m_flags & 4) != 4) {
		p_weapon->m_flags |= 4;
	}
	if ((p_weapon->m_flags & 2) != 2) {
		p_weapon->m_flags |= 2;
	}
}

// Kind 1: the Nemesis weapon. 0x70 quads at +0x1dc and 0x2a quads at +0x331c.
// STUB: LEGORACERS2 0x00486b90
GameObject* __fastcall ConstructWeapon0x45a8(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	ConstructWeaponQuads(weapon, 0x1dc, 0x70);
	ConstructWeaponQuads(weapon, 0x331c, 0x2a);
	SetWeaponTables(weapon, &g_weaponNemesisObjectDispatch, &g_weaponNemesisLifecycleDispatch);
	WeaponField<LegoU32>(weapon, 0x180) = 1;
	return weapon;
}

// The Nemesis weapon (kind 1, PS2 WeaponNemesis): a tornado drawn as a grid
// of 7 x 16 quads with sixteen "test" textures and a grid of 7 x 6 "whisp"
// quads, with four sounds.
//   +0x1dc   ExplosionQuad[7][16]      +0x32dc  sixteen textures
//   +0x331c  ExplosionQuad[7][6]       +0x457c  six whisp textures
//   +0x4598  the Grow, Loop, Fade and Drop sound records
// Retail keeps the sound names, paths and templates as function-local statics
// (0x00574978..0x005758d7, guard bytes 0x00575028 and 0x00575898) and fills
// them in line.
// STUB: LEGORACERS2 0x00486c60
void __fastcall InitializeWeaponNemesis(GameObject* p_weapon, void*)
{
	LegoS32 index;
	LegoS32* textures = &WeaponField<LegoS32>(p_weapon, 0x32dc);
	LegoS32* whispTextures = &WeaponField<LegoS32>(p_weapon, 0x457c);
	AudioSourceRecord** sounds = &WeaponField<AudioSourceRecord*>(p_weapon, 0x4598);

	if ((p_weapon->m_flags & 0x800000) == 0) {
		LegoChar path[60] = "game data\\common\\effects\\common\\textures\\tornado\\test01.tga";
		for (index = 1; index - 1 < 0x10; index++) {
			path[53] = (LegoChar) (index / 10 + '0');
			path[54] = (LegoChar) (index % 10 + '0');
			textures[index - 1] = g_displayRenderer->CreateTextureResource(path, 0, -1, 1, 1);
		}
		LegoChar whispPath[61] = "game data\\common\\effects\\common\\textures\\tornado\\whisp01.tga";
		for (index = 1; index - 1 < 6; index++) {
			whispPath[54] = (LegoChar) (index / 10 + '0');
			whispPath[55] = (LegoChar) (index % 10 + '0');
			whispTextures[index - 1] = g_displayRenderer->CreateTextureResource(whispPath, 0, -1, 1, 1);
		}

		AudioService* audio = GetAudioService(1);
		static CharBuffer24 growName("Grow");
		static CharBuffer24 loopName("Loop");
		static CharBuffer24 fadeName("Fade");
		static CharBuffer24 dropName("Drop");
		static CharBuffer128 growPath("Game Data\\sounds\\weapons\\ncharge.vag");
		static CharBuffer128 loopPath("Game Data\\sounds\\common\\looped\\cavewind.vag");
		static CharBuffer128 fadePath("Game Data\\sounds\\weapons\\ndissap.vag");
		static CharBuffer128 dropPath("Game Data\\sounds\\weapons\\ndrop.vag");
		static AudioSourceTemplate grow = MakeAudioSourceTemplate(p_weapon->m_first, growName, growPath);
		static AudioSourceTemplate loop = MakeAudioSourceTemplate(p_weapon->m_first, loopName, loopPath);
		static AudioSourceTemplate fade = MakeAudioSourceTemplate(p_weapon->m_first, fadeName, fadePath);
		static AudioSourceTemplate drop = MakeAudioSourceTemplate(p_weapon->m_first, dropName, dropPath);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &grow, (LegoU32) p_weapon, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &loop, (LegoU32) p_weapon, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &fade, (LegoU32) p_weapon, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &drop, (LegoU32) p_weapon, 0);
		sounds[0] = DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_weapon, (LPCSTR) growName.m_data);
		sounds[1] = DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_weapon, (LPCSTR) loopName.m_data);
		sounds[2] = DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_weapon, (LPCSTR) fadeName.m_data);
		sounds[3] = DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_weapon, (LPCSTR) dropName.m_data);
		for (index = 0; index < 4; index++) {
			AudioSourceRecord* sound = sounds[index];
			DecompThiscallVoid(&sound->m_vtable->m_setPlaybackGains, sound, 1.0f, 1.0f);
			sound = sounds[index];
			DecompThiscallVoid(&sound->m_vtable->m_setMaximumGain, sound, 1.0f);
			sound = sounds[index];
			DecompThiscallVoid(&sound->m_vtable->m_setFlagsHigh, sound, index == 1 ? 0x5c0 : 0x1c0);
			sound = sounds[index];
			DecompThiscallVoid(&sound->m_vtable->m_clearSourceFlag, sound);
		}
	}

	InitializeWeapon(p_weapon, NULL);
	if ((p_weapon->m_flags & 8) != 8) {
		p_weapon->m_flags |= 8;
	}
	if ((p_weapon->m_flags & 4) != 4) {
		p_weapon->m_flags |= 4;
	}
	if ((p_weapon->m_flags & 2) != 2) {
		p_weapon->m_flags |= 2;
	}

	// Colour bytes 0x30, 0x90, 0xff, 0xff for the tornado, fully transparent
	// along its last row's far edge.
	const LegoU32 tornadoColor = 0xffff9030;
	const LegoU32 clearColor = 0;
	ExplosionQuad* quad = &WeaponField<ExplosionQuad>(p_weapon, 0x1dc);
	LegoS32 corner;
	for (LegoS32 row = 0; row < 7; row++) {
		for (LegoS32 column = 0; column < 0x10; column++, quad++) {
			quad->m_texture = textures[0];
			quad->m_corners[0].m_u = 0.0f;
			quad->m_corners[1].m_u = 1.0f;
			quad->m_corners[2].m_u = 0.0f;
			quad->m_corners[3].m_u = 1.0f;
			quad->m_corners[0].m_v = 0.0f;
			quad->m_corners[1].m_v = 0.0f;
			quad->m_corners[2].m_v = 1.0f;
			quad->m_corners[3].m_v = 1.0f;
			quad->m_unk0x04 = 2;
			for (corner = 0; corner < 4; corner++) {
				quad->m_corners[corner].m_color = tornadoColor;
			}
		}
	}
	quad = &WeaponField<ExplosionQuad>(p_weapon, 0x1dc + 6 * 0x10 * sizeof(ExplosionQuad));
	for (index = 0; index < 0x10; index++, quad++) {
		quad->m_corners[2].m_color = clearColor;
		quad->m_corners[3].m_color = clearColor;
	}

	// Colour bytes 0xff, 0x70, 0x70, 0xff for the whisps, transparent along
	// the first column's near edge and the last column's far edge.
	const LegoU32 whispColor = 0xff7070ff;
	quad = &WeaponField<ExplosionQuad>(p_weapon, 0x331c);
	for (LegoS32 whispRow = 0; whispRow < 7; whispRow++) {
		for (LegoS32 whisp = 0; whisp < 6; whisp++, quad++) {
			quad->m_texture = whispTextures[whisp];
			quad->m_corners[0].m_u = 0.0f;
			quad->m_corners[1].m_u = 1.0f;
			quad->m_corners[2].m_u = 0.0f;
			quad->m_corners[3].m_u = 1.0f;
			quad->m_corners[0].m_v = 0.0f;
			quad->m_corners[1].m_v = 0.0f;
			quad->m_corners[2].m_v = 1.0f;
			quad->m_corners[3].m_v = 1.0f;
			quad->m_unk0x04 = 2;
			for (corner = 0; corner < 4; corner++) {
				quad->m_corners[corner].m_color = whispColor;
			}
			if (whisp == 0) {
				quad->m_corners[0].m_color = clearColor;
				quad->m_corners[2].m_color = clearColor;
			}
			else if (whisp == 5) {
				quad->m_corners[1].m_color = clearColor;
				quad->m_corners[3].m_color = clearColor;
			}
		}
	}
	p_weapon->m_flags = (p_weapon->m_flags & 0xffe09fff) | 0x8000;
}

// Kind 8: the oil slick. One quad at +0x198.
// STUB: LEGORACERS2 0x00488970
GameObject* __fastcall ConstructWeapon0x220(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	WeaponField<LegoU32>(weapon, 0x198) = 2;
	WeaponField<LegoU16>(weapon, 0x1a0) = 0;
	SetWeaponTables(weapon, &g_weaponOilslickObjectDispatch, &g_weaponOilslickLifecycleDispatch);
	WeaponField<LegoU32>(weapon, 0x180) = 8;
	return weapon;
}

// The shockwave has two embedded parts with their own tables (retail
// 0x00533b84 at +0x194 and 0x00533b70 at +0x5b4). Only the second part's
// setup is recovered; every other slot stops the game and reports the table.

// The part at +0x5b4 draws the shockwave ring: 33 segments of three vertices
// (99 in all) joined by four triangles per segment.
struct ShockwaveRing {
	void Initialize();
	void FillVertices(
		RendererVertexBuffer* p_vertices,
		LegoFloat p_radius,
		LegoFloat p_height,
		LegoU32 p_bufferPolicy,
		LegoU32 p_phase
	);

	const void* m_vtable;             // 0x00
	RendererDrawPacketView* m_packet; // 0x04
	LegoS32 m_texture;                // 0x08
	LegoS32 m_material;               // 0x0c
	LegoU32 m_unk0x10;                // 0x10
};
static void __fastcall UnfinishedShockwavePart0x194Slot(void*, void*)
{
	ReportUnfinishedFunction(0x00533b84);
}
static void __fastcall UnfinishedShockwavePart0x5b4Slot(void*, void*)
{
	ReportUnfinishedFunction(0x00533b70);
}
typedef void(__fastcall* ShockwavePartSlot)(void*, void*);
static const ShockwavePartSlot g_shockwavePart0x194Dispatch[5] = {
	&UnfinishedShockwavePart0x194Slot,
	&UnfinishedShockwavePart0x194Slot,
	&UnfinishedShockwavePart0x194Slot,
	&UnfinishedShockwavePart0x194Slot,
	&UnfinishedShockwavePart0x194Slot
};
static void __fastcall ShockwaveRingInitialize(void*, void*);
static const ShockwavePartSlot g_shockwavePart0x5b4Dispatch[6] = {
	&ShockwaveRingInitialize,
	&UnfinishedShockwavePart0x5b4Slot,
	&UnfinishedShockwavePart0x5b4Slot,
	&UnfinishedShockwavePart0x5b4Slot,
	&UnfinishedShockwavePart0x5b4Slot,
	&UnfinishedShockwavePart0x5b4Slot
};

// The oil slick (kind 8, PS2 WeaponOilslick): one white quad with the oil
// slick texture.
//   +0x194  texture    +0x198  the quad (its +0x04 word is 5 here)
// STUB: LEGORACERS2 0x004889f0
void __fastcall InitializeWeaponOilslick(GameObject* p_weapon, void*)
{
	if ((p_weapon->m_flags & 0x800000) == 0) {
		WeaponField<LegoS32>(p_weapon, 0x194) = g_displayRenderer->CreateTextureResource(
			"game data\\common\\effects\\common\\textures\\oilslick.tga",
			0,
			-1,
			1,
			1
		);
	}
	InitializeWeapon(p_weapon, NULL);
	ExplosionQuad* quad = &WeaponField<ExplosionQuad>(p_weapon, 0x198);
	quad->m_corners[0].m_u = 0.0f;
	quad->m_texture = WeaponField<LegoS32>(p_weapon, 0x194);
	quad->m_corners[1].m_u = 1.0f;
	quad->m_corners[3].m_u = 1.0f;
	quad->m_corners[2].m_v = 1.0f;
	quad->m_corners[3].m_v = 1.0f;
	quad->m_corners[2].m_u = 0.0f;
	quad->m_corners[0].m_v = 0.0f;
	quad->m_corners[1].m_v = 0.0f;
	quad->m_unk0x04 = 5;
	quad->m_corners[0].m_color = 0xffffffff;
	quad->m_corners[1].m_color = 0xffffffff;
	quad->m_corners[2].m_color = 0xffffffff;
	quad->m_corners[3].m_color = 0xffffffff;
	if ((p_weapon->m_flags & 8) != 8) {
		p_weapon->m_flags |= 8;
	}
	if ((p_weapon->m_flags & 4) != 4) {
		p_weapon->m_flags |= 4;
	}
	if ((p_weapon->m_flags & 2) != 2) {
		p_weapon->m_flags |= 2;
	}
}

// Kind 2. PS2 WeaponShockwave.
// STUB: LEGORACERS2 0x00489ae0
GameObject* __fastcall ConstructWeaponShockwave(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	WeaponField<LegoS32>(weapon, 0x584) = -1;
	WeaponField<LegoU32>(weapon, 0x580) = 0;
	WeaponField<const ShockwavePartSlot*>(weapon, 0x194) = g_shockwavePart0x194Dispatch;
	WeaponField<LegoU32>(weapon, 0x5b8) = 0;
	WeaponField<LegoU32>(weapon, 0x5c4) = 0;
	WeaponField<const ShockwavePartSlot*>(weapon, 0x5b4) = g_shockwavePart0x5b4Dispatch;
	SetWeaponTables(weapon, &g_weaponShockwaveObjectDispatch, &g_weaponShockwaveLifecycleDispatch);
	WeaponField<LegoU32>(weapon, 0x180) = 2;
	return weapon;
}

// Sets up the ring, the snowflake texture and the three sounds, then the
// shared weapon state. PS2 WeaponShockwave::InitialiseObject.
//   +0x584 and +0x5b0  the snowflake texture
//   +0x6ac             cleared
//   +0x6b0             the SWCharge, SWFire and SWRumble sound records
// Retail keeps the sound names, paths and templates as function-local statics
// (0x00575ab8..0x00575fff, guard byte 0x00575d08).
// Retail 0x00489b60. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall InitializeWeaponShockwave(GameObject* p_weapon, void*)
{
	if ((p_weapon->m_flags & 0x800000) == 0) {
		ShockwaveRing* ring = &WeaponField<ShockwaveRing>(p_weapon, 0x5b4);
		DecompThiscallVoid((const ShockwavePartSlot*) ring->m_vtable, ring);
		LegoS32 texture = g_displayRenderer
							  ->CreateTextureResource("game data\\arctic\\textures\\snowflakes\\snowflake2.tga", 0, -1, 1, 1);
		WeaponField<LegoS32>(p_weapon, 0x5b0) = texture;
		WeaponField<LegoS32>(p_weapon, 0x584) = texture;

		AudioService* audio = GetAudioService(1);
		AudioSourceRecord** sounds = &WeaponField<AudioSourceRecord*>(p_weapon, 0x6b0);
		static CharBuffer24 chargeName("SWCharge");
		static CharBuffer24 fireName("SWFire");
		static CharBuffer24 rumbleName("SWRumble");
		static CharBuffer128 chargePath("Game Data\\sounds\\weapons\\swcharge.vag");
		static CharBuffer128 firePath("Game Data\\sounds\\weapons\\swfire.vag");
		static CharBuffer128 rumblePath("Game Data\\sounds\\weapons\\swrumble.vag");
		static AudioSourceTemplate charge = MakeAudioSourceTemplate(p_weapon->m_first, chargeName, chargePath);
		static AudioSourceTemplate fire = MakeAudioSourceTemplate(p_weapon->m_first, fireName, firePath);
		static AudioSourceTemplate rumble = MakeAudioSourceTemplate(p_weapon->m_first, rumbleName, rumblePath);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &charge, (LegoU32) p_weapon, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &fire, (LegoU32) p_weapon, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &rumble, (LegoU32) p_weapon, 0);
		sounds[0] = DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_weapon, (LPCSTR) chargeName.m_data);
		sounds[1] = DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_weapon, (LPCSTR) fireName.m_data);
		sounds[2] = DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_weapon, (LPCSTR) rumbleName.m_data);
		for (LegoS32 index = 0; index < 3; index++) {
			AudioSourceRecord* sound = sounds[index];
			DecompThiscallVoid(&sound->m_vtable->m_setPlaybackGains, sound, 1.0f, 1.0f);
			sound = sounds[index];
			DecompThiscallVoid(&sound->m_vtable->m_setMaximumGain, sound, 1.0f);
			sound = sounds[index];
			DecompThiscallVoid(&sound->m_vtable->m_setFlagsHigh, sound, 0x140);
			sound = sounds[index];
			DecompThiscallVoid(&sound->m_vtable->m_clearSourceFlag, sound);
		}
	}
	InitializeWeapon(p_weapon, NULL);
	if ((p_weapon->m_flags & 8) != 8) {
		p_weapon->m_flags |= 8;
	}
	if ((p_weapon->m_flags & 4) != 4) {
		p_weapon->m_flags |= 4;
	}
	WeaponField<LegoU32>(p_weapon, 0x6ac) = 0;
}

static void __fastcall ShockwaveRingInitialize(void* p_object, void*)
{
	((ShockwaveRing*) p_object)->Initialize();
}

// Loads the ring's material (mode 4, as the flame trails use) and texture and
// builds its draw packet: 0x63 vertices, 0x180 indices.
// Retail 0x0048a7a0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void ShockwaveRing::Initialize()
{
	m_unk0x10 = 0;
	RendererAuxiliaryResourceRecord record;
	for (LegoS32 component = 0; component < 4; component++) {
		record.m_color0[component] = 0.0f;
		record.m_color1[component] = 0.0f;
		record.m_color2[component] = 0.0f;
		record.m_scaledColor1[component] = 1.0f;
	}
	record.m_callback = NULL;
	record.m_path[0] = 0;
	record.m_power = 0.0f;
	record.m_modeFactor = 0.0f;
	record.m_mode = 4;
	m_material = g_displayRenderer->AcquireAuxiliaryResource(&record, 0);
	m_texture = g_displayRenderer->CreateTextureResource(
		"Game Data\\Common\\Effects\\Common\\Textures\\shockwave\\shock0001.tga",
		0,
		-1,
		1,
		1
	);

	RendererDrawPacketView* packet = (RendererDrawPacketView*) AllocateHeapMemory(sizeof(RendererDrawPacketView));
	if (packet != NULL) {
		packet->m_primitiveCount = 0;
		packet->m_vertexCount = 0;
		packet->m_auxiliaryRecord = 0;
		packet->m_flags = 0;
		packet->m_payload = NULL;
		packet->m_vertices = NULL;
		packet->m_indices = NULL;
		new (&packet->m_defaults) RendererDefaultRecord;
	}
	m_packet = packet;
	packet->m_vertexCount = 0x63;
	m_packet->m_primitiveCount = 0x80;
	m_packet->m_auxiliaryRecord = (LegoS16) m_material;
	m_packet->m_flags |= 0x20;
	RendererDefaultRecord* defaults = &m_packet->m_defaults;
	defaults->m_unk0x00 = 0;
	defaults->m_unk0x04 = 0;
	defaults->m_unk0x07 = 1;
	defaults = &m_packet->m_defaults;
	LegoS32 texture = m_texture;
	if ((LegoS16) defaults->m_unk0x04 < 4) {
		RendererDefaultSlot* slot = &defaults->m_slots[(LegoS16) defaults->m_unk0x04];
		defaults->m_unk0x04++;
		slot->m_value = 0;
		slot->m_mask = (LegoU16) texture;
		slot->m_kind = 0;
		slot->m_flags = 3;
		defaults->m_unk0x00 |= 1;
	}
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	m_packet->m_vertices = DecompThiscall(&renderer->m_createVertexBuffer, g_displayRenderer, 9, 0x63, 1, 1);
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	m_packet->m_indices = DecompThiscall(&renderer->m_createIndexBuffer, g_displayRenderer, 0, 0x180);
	FillVertices(m_packet->m_vertices, 1.0f, 1.0f, 0, 0);

	RendererIndexBuffer* indices = m_packet->m_indices;
	const RendererIndexBufferDispatch* indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
	if (DecompThiscall(&indexDispatch->m_lock, indices, 0, 0, 1) == 1) {
		LegoU16* output = (LegoU16*) m_packet->m_indices->m_data;
		LegoS32 base = 0;
		for (LegoS32 segment = 0x20; segment != 0; segment--) {
			for (LegoS32 strip = 2; strip != 0; strip--) {
				*output++ = (LegoU16) base;
				*output++ = (LegoU16) (base + 1);
				*output++ = (LegoU16) (base + 3);
				*output++ = (LegoU16) (base + 1);
				*output++ = (LegoU16) (base + 4);
				*output++ = (LegoU16) (base + 3);
				base++;
			}
			base++;
		}
		indices = m_packet->m_indices;
		indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
		DecompThiscallVoid(&indexDispatch->m_unlock, indices, 1, 1);
	}
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_prepareDrawPlan, g_displayRenderer, (RendererStagePlanRequest*) m_packet);
}

// Writes the ring's 99 vertices: 33 points around a circle of p_radius,
// starting p_phase/256 of a turn round, each as three vertices from
// +p_height/2 down to -p_height/2. u advances a quarter per segment and v a
// half per vertex. The circle uses the renderer's 256-entry sine table. The
// buffer policy is set to p_bufferPolicy for the write and back to 0 after.
// STUB: LEGORACERS2 0x0048ab80
void ShockwaveRing::FillVertices(
	RendererVertexBuffer* p_vertices,
	LegoFloat p_radius,
	LegoFloat p_height,
	LegoU32 p_bufferPolicy,
	LegoU32 p_phase
)
{
	LegoFloat halfHeight = p_height * 0.5f;
	LegoFloat drop = -((halfHeight + halfHeight) * 0.5f);
	LegoU32 phase = p_phase & 0xff;
	const RendererVertexBufferDispatch* dispatch = (const RendererVertexBufferDispatch*) p_vertices->m_vtable;
	DecompThiscallVoid(&dispatch->m_setBufferPolicy, p_vertices, p_bufferPolicy);
	dispatch = (const RendererVertexBufferDispatch*) p_vertices->m_vtable;
	if (DecompThiscall(&dispatch->m_lock, p_vertices, 0, 0, 1, 0) == 1) {
		dispatch = (const RendererVertexBufferDispatch*) p_vertices->m_vtable;
		DecompThiscallVoid(&dispatch->m_setCursor, p_vertices, 0);
		RendererTextureCoordinate coordinate;
		coordinate.m_u = 0.0f;
		for (LegoS32 segment = 0x21; segment != 0; segment--) {
			if (g_spriteSineTableInitialized == 0) {
				BuildSineTable(g_spriteSineTable, 0x100);
				g_spriteSineTableInitialized = 1;
			}
			Vector3 position;
			position.m_x = g_spriteSineTable[phase] * p_radius;
			LegoS32 quarter = phase + 0x40;
			if (quarter > 0xff) {
				quarter -= 0x100;
			}
			if (g_spriteSineTableInitialized == 0) {
				BuildSineTable(g_spriteSineTable, 0x100);
				g_spriteSineTableInitialized = 1;
			}
			position.m_z = g_spriteSineTable[quarter] * p_radius;
			coordinate.m_v = 0.0f;
			LegoFloat height = halfHeight;
			for (LegoS32 vertex = 3; vertex != 0; vertex--) {
				position.m_y = height;
				dispatch = (const RendererVertexBufferDispatch*) p_vertices->m_vtable;
				DecompThiscallVoid(&dispatch->m_setCurrentPosition, p_vertices, &position);
				dispatch = (const RendererVertexBufferDispatch*) p_vertices->m_vtable;
				DecompThiscallVoid(&dispatch->m_setCurrentTextureCoordinate, p_vertices, 0, &coordinate);
				dispatch = (const RendererVertexBufferDispatch*) p_vertices->m_vtable;
				DecompThiscallVoid(&dispatch->m_advanceCursor, p_vertices);
				height += drop;
				coordinate.m_v += 0.5f;
			}
			coordinate.m_u += 0.25f;
			phase = (phase + 8) & 0xff;
		}
		dispatch = (const RendererVertexBufferDispatch*) p_vertices->m_vtable;
		DecompThiscallVoid(&dispatch->m_unlock, p_vertices, 1);
	}
	dispatch = (const RendererVertexBufferDispatch*) p_vertices->m_vtable;
	DecompThiscallVoid(&dispatch->m_setBufferPolicy, p_vertices, 0);
}

// Kind 5. PS2 WeaponSlizer. 0x40 quads at +0x10a4.
// STUB: LEGORACERS2 0x0048b850
GameObject* __fastcall ConstructWeaponSlizer(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	ConstructWeaponQuads(weapon, 0x10a4, 0x40);
	SetWeaponTables(weapon, &g_weaponSlizerObjectDispatch, &g_weaponSlizerLifecycleDispatch);
	WeaponField<LegoU32>(weapon, 0x180) = 5;
	return weapon;
}

// Kind 7: the stealth weapon.
// STUB: LEGORACERS2 0x0048db50
GameObject* __fastcall ConstructWeapon0x1b0(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	SetWeaponTables(weapon, &g_weaponStealthObjectDispatch, &g_weaponStealthLifecycleDispatch);
	WeaponField<LegoU32>(weapon, 0x180) = 7;
	return weapon;
}

// The stealth weapon (kind 7): two sounds, the loop at 0.85 gain.
//   +0x1a8  Stealth Loop    +0x1ac  Stealth Steal
// Retail keeps the sound paths and templates as function-local statics
// (0x005766e0..0x00576a47).
// Retail 0x0048dbf0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall InitializeWeaponStealth(GameObject* p_weapon, void*)
{
	if ((p_weapon->m_flags & 0x800000) == 0) {
		AudioService* audio = GetAudioService(1);
		CharBuffer24 loopName("Stealth Loop");
		CharBuffer24 stealName("Stealth Steal");
		static CharBuffer128 loopPath("Game Data\\sounds\\weapons\\loops\\Stealth.vag");
		static CharBuffer128 stealPath("Game Data\\sounds\\weapons\\Ststeal.vag");
		static AudioSourceTemplate loop = MakeAudioSourceTemplate(p_weapon->m_first, loopName, loopPath);
		static AudioSourceTemplate steal = MakeAudioSourceTemplate(p_weapon->m_first, stealName, stealPath);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &loop, (LegoU32) p_weapon, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &steal, (LegoU32) p_weapon, 0);
		AudioSourceRecord** sounds = &WeaponField<AudioSourceRecord*>(p_weapon, 0x1a8);
		sounds[0] = DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_weapon, (LPCSTR) loopName.m_data);
		sounds[1] = DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_weapon, (LPCSTR) stealName.m_data);
		AudioSourceRecord* sound = sounds[0];
		DecompThiscallVoid(&sound->m_vtable->m_setPlaybackGains, sound, 0.85f, 0.85f);
		sound = sounds[0];
		DecompThiscallVoid(&sound->m_vtable->m_setMaximumGain, sound, 1.0f);
		sound = sounds[0];
		DecompThiscallVoid(&sound->m_vtable->m_setFlagsHigh, sound, 0x5c0);
		sound = sounds[0];
		DecompThiscallVoid(&sound->m_vtable->m_clearSourceFlag, sound);
		sound = sounds[1];
		DecompThiscallVoid(&sound->m_vtable->m_setPlaybackGains, sound, 1.0f, 1.0f);
		sound = sounds[1];
		DecompThiscallVoid(&sound->m_vtable->m_setMaximumGain, sound, 1.0f);
		sound = sounds[1];
		DecompThiscallVoid(&sound->m_vtable->m_setFlagsHigh, sound, 0x1c0);
		sound = sounds[1];
		DecompThiscallVoid(&sound->m_vtable->m_clearSourceFlag, sound);
	}
	InitializeWeapon(p_weapon, NULL);
	if ((p_weapon->m_flags & 8) != 8) {
		p_weapon->m_flags |= 8;
	}
	if ((p_weapon->m_flags & 4) != 4) {
		p_weapon->m_flags |= 4;
	}
	if ((p_weapon->m_flags & 2) != 2) {
		p_weapon->m_flags |= 2;
	}
}

// The constructor sets no kind. The PS2 symbols name slot +0x10 of its table
// WeaponThunderBall::Initialise.
// STUB: LEGORACERS2 0x0048e4f0
GameObject* __fastcall ConstructWeapon0x258(void* p_storage, void*, GameObjectTemplate* p_template)
{
	GameObject* weapon = (GameObject*) p_storage;
	ConstructWeapon(weapon, NULL, p_template);
	SetWeaponTables(weapon, &g_weaponThunderBallObjectDispatch, &g_weaponThunderBallLifecycleDispatch);
	return weapon;
}
