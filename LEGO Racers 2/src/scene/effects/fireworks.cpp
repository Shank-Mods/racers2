#include "audio/service/audioservice.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/state/gamerandom.h"
#include "memory/memoryheap.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "scene/effects/effectexplosions.h"
#include "scene/effects/effectsmanager.h"
#include "scene/effects/effectsystems.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <math.h>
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

// The firework's view of a particle pool record: a trail spark or a star.
struct FireWorkSpark {
	Vector3 m_velocity;               // 0x00
	undefined m_unk0x0c[0x10 - 0x0c]; // 0x0c
	Vector3 m_position;               // 0x10
	LegoU8 m_color[4];                // 0x1c: blue, green, red, alpha
	LegoS32 m_texture;                // 0x20, the ember sprite (set by Place)
	undefined m_unk0x24[0x34 - 0x24]; // 0x24
	LegoFloat m_unk0x34;              // 0x34, sprite batch argument
	LegoFloat m_width;                // 0x38
	LegoFloat m_height;               // 0x3c
	undefined m_unk0x40[0x48 - 0x40]; // 0x40
	LegoU32 m_unk0x48;                // 0x48, sprite batch argument
	LegoFloat m_time;                 // 0x4c, how long a star stays dark before it dies or crackles
	LegoS32 m_state;                  // 0x50: 0 dead, 1 brightening, 2 fading, 3 crackle flash
	LegoFloat m_size;                 // 0x54
	LegoU32 m_star;                   // 0x58: 1 burst star, 0 trail spark
};
DECOMP_STATIC_ASSERT(offsetof(FireWorkSpark, m_star) == 0x58);

struct CharacterCollisionParticleManager;
void __fastcall AddCharacterCollisionParticle(CharacterCollisionParticleManager*, void*, const Vector3*, const LegoU32*, LegoFloat, LegoU32); // 470ad0
extern LegoFloat g_currentSimulationStep; // 0x005790d4, game/runtime/gamemovement.cpp

// The game's second integer stream (retail writes it out in line).
inline LegoU32 NextFireWorkInteger()
{
	GameIntegerRandom* stream = &GetGameRandomState()->m_integerStreams[1];
	stream->m_state = stream->m_state * stream->m_multiplier + stream->m_increment;
	return stream->m_state;
}

// The game's second float stream, in [1, 2) (retail writes it out in line).
inline LegoFloat NextFireWorkUnit()
{
	GameFloatRandom* stream = &GetGameRandomState()->m_floatStreams[1];
	stream->m_frame = stream->m_frame * stream->m_multiplier + stream->m_increment;
	LegoU32 bits = (stream->m_frame & stream->m_mantissaMask) | stream->m_state;
	return *(LegoFloat*) &bits;
}

// A random offset in -0.15..0.15 from a [1, 2) unit.
inline LegoFloat FireWorkJitter(LegoFloat p_unit)
{
	return (p_unit - 1.0f) * 0.3f - 0.15f;
}

inline void PlayFireWorkSound(AudioSourceRecord* p_sound)
{
	DecompThiscallVoid(&p_sound->m_vtable->m_resetPlaybackState, p_sound);
}

inline void PlaceFireWorkSound(AudioSourceRecord* p_sound, const Vector3* p_position)
{
	DecompThiscallVoid(
		&p_sound->m_vtable->m_setSourceVector,
		p_sound,
		*(const LegoU32*) &p_position->m_x,
		*(const LegoU32*) &p_position->m_y,
		*(const LegoU32*) &p_position->m_z
	);
}

inline void MoveFireWorkSound(AudioSourceRecord* p_sound, LegoU32 p_x, LegoU32 p_y, LegoU32 p_z)
{
	DecompThiscallVoid(&p_sound->m_vtable->m_setSourceRanges, p_sound, p_x, p_y, p_z);
}

// Starts a trail spark (orange, with a random amount of green) at
// p_position, in the next record of the ring.
// STUB: LEGORACERS2 0x00474db0
void FireWork::SpawnTrailSpark(Vector3 p_position)
{
	FireWorkSpark* spark = (FireWorkSpark*) m_records[m_unk0x38];
	m_unk0x38++;
	LegoU8 green = (LegoU8) (NextFireWorkInteger() & 0x7f);
	if ((LegoS32) m_unk0x38 >= 0x100) {
		m_unk0x38 = 0;
	}
	LegoU8 color[4];
	color[0] = 0x34;
	color[1] = green;
	color[2] = 0xfc;
	color[3] = 0xff;
	if (spark != NULL) {
		*(LegoU32*) spark->m_color = *(LegoU32*) color;
		spark->m_star = 0;
		spark->m_time = g_currentSimulationStep;
		spark->m_position = p_position;
		spark->m_velocity.m_x = 0.0f;
		spark->m_velocity.m_y = 0.0f;
		spark->m_velocity.m_z = 0.0f;
		spark->m_state = 1;
		spark->m_size = 0.15f;
	}
}

// Slot +0x04 (PS2 FireWork::Update). Waits out the launch delay, launches a
// rocket in a random colour, lets it climb, burst and burn out, then starts
// again; every update also moves the rocket (leaving trail sparks and
// smoke), keeps the five sounds at the rocket and the launch point, and
// moves, brightens and fades the sparks. Returns 0 while there is nothing
// to do.
// Retail 0x00474e70 (slot +0x04; inside the inventory entry at 0x00474db0).
LegoU32 __fastcall FireWorkUpdate(void* p_object, void*)
{
	FireWork* firework = (FireWork*) p_object;
	void** record = firework->m_records;
	if (*record == NULL) {
		return 0;
	}
	EffectsManager* effects = (EffectsManager*) g_gameController.m_effectsManager;
	Vector3 launch;
	launch.m_x = FireWorkJitter(NextFireWorkUnit());
	launch.m_y = 0.0f;
	launch.m_z = FireWorkJitter(NextFireWorkUnit());

	switch (firework->m_unk0x468) {
	case 1:
		// Waiting: count the delay down, then launch.
		if (*(LegoFloat*) &firework->m_unk0x46c > 0.0f) {
			*(LegoFloat*) &firework->m_unk0x46c -= g_currentSimulationStep;
			return 0;
		}
		switch (NextFireWorkInteger() & 3) {
		case 0:
			firework->m_color = 0xffc0c0c0;
			break;
		case 1:
			firework->m_color = 0xffc0c040;
			break;
		case 2:
			firework->m_color = 0xff40c040;
			break;
		case 3:
			firework->m_color = 0xffc04040;
			break;
		}
		PlayFireWorkSound(firework->m_sounds[0]);
		PlayFireWorkSound(firework->m_sounds[1]);
		firework->m_position = firework->m_unk0x04;
		firework->m_velocity = launch;
		firework->m_unk0x468++;
		// fall through
	case 2:
	case 3:
		// Climbing speeds up to 1.545 a step, then the rocket coasts until
		// it starts to fall.
		if (firework->m_unk0x468 == 2) {
			if (firework->m_velocity.m_y < 1.545f) {
				firework->m_velocity.m_y += 0.045f;
			}
			else {
				firework->m_unk0x468 = 3;
			}
		}
		if (!(firework->m_velocity.m_y < 0.0f)) {
			break;
		}
		firework->m_unk0x468++;
		// fall through
	case 4: {
		// The burst: kinds 0 and 2 throw 256 stars (16 rings of 16), kind 1
		// asks the explosions for sparks instead and relaunches at once.
		LegoBool32 stars = FALSE;
		switch (firework->m_unk0x2c) {
		case 0:
			PlayFireWorkSound(firework->m_sounds[2]);
			firework->m_unk0x30 = 0;
			firework->m_unk0x2c = 1;
			stars = TRUE;
			break;
		case 1:
			PlayFireWorkSound(firework->m_sounds[2]);
			PlayFireWorkSound(firework->m_sounds[3]);
			firework->m_unk0x2c = 2;
			effects->m_explosions->AddSparks(&firework->m_position, 4.0f, 12.0f, 0x200, firework->m_color, 3.0f);
			firework->m_unk0x468 = 1;
			break;
		case 2:
			PlayFireWorkSound(firework->m_sounds[3]);
			firework->m_unk0x30 = 1;
			firework->m_unk0x2c = 0;
			stars = TRUE;
			break;
		}
		if (stars) {
			const LegoFloat around = 3.1415927f * 2.0f * 0.0625f;
			const LegoFloat down = 3.1415927f * 0.0625f;
			for (LegoS32 ring = 0; ring < 0x10; ring++) {
				LegoFloat polar = ring * down;
				LegoFloat radius = (LegoFloat) sin(polar);
				NextFireWorkInteger();
				for (LegoS32 step = 0; step < 0x20; step++) {
					if (((step ^ ring) & 1) != 0) {
						continue;
					}
					LegoFloat unit = NextFireWorkUnit();
					LegoFloat azimuth = step * around;
					Vector3 direction;
					direction.m_x = (LegoFloat) sin(azimuth) * radius;
					direction.m_y = -(LegoFloat) cos(polar);
					direction.m_z = -((LegoFloat) cos(azimuth) * radius);
					direction.Normalize();
					FireWorkSpark* star = (FireWorkSpark*) *record;
					*(LegoU32*) star->m_color = LR2_LE_WORD(firework->m_color);
					star->m_position = firework->m_position;
					record++;
					star->m_velocity = direction;
					LegoFloat age = unit - 1.0f;
					star->m_time = age + age;
					star->m_state = 1;
					star->m_size = 0.5f;
					star->m_star = 1;
				}
			}
			firework->m_unk0x468++;
		}
	}
		// fall through
	case 5: {
		// Burning out: wait for every spark to die.
		void** slot = firework->m_records;
		LegoS32 index;
		for (index = 0; index < 0x100; index++, slot++) {
			if (((FireWorkSpark*) *slot)->m_state != 0) {
				break;
			}
		}
		if (index == 0x100) {
			firework->m_unk0x468 = 1;
		}
		break;
	}
	}

	if (firework->m_unk0x468 != 0 && (LegoS32) firework->m_unk0x468 < 4) {
		// The rocket: fall a little, move, puff smoke and fill the way
		// travelled with four jittered trail sparks.
		firework->m_velocity.m_y -= 0.025f;
		Vector3 previous = firework->m_position;
		firework->m_position.m_x += firework->m_velocity.m_x;
		firework->m_position.m_y += firework->m_velocity.m_y;
		firework->m_position.m_z += firework->m_velocity.m_z;
		Vector3 point = firework->m_position;
		LegoFloat smokeSize = (NextFireWorkUnit() - 1.0f) * 0.3f + 0.2f;
		LegoU32 smokeColor = 0x80808080;
		AddCharacterCollisionParticle(
			(CharacterCollisionParticleManager*) effects->m_dustPuffs,
			NULL,
			&point,
			&smokeColor,
			0.1f,
			*(LegoU32*) &smokeSize
		);
		Vector3 back;
		back.m_x = previous.m_x - firework->m_position.m_x;
		back.m_y = previous.m_y - firework->m_position.m_y;
		back.m_z = previous.m_z - firework->m_position.m_z;
		LegoFloat length = (LegoFloat) sqrt(back.m_x * back.m_x + back.m_y * back.m_y + back.m_z * back.m_z);
		back.Normalize();
		LegoFloat travelled = 0.0f;
		if (0.0f < length) {
			LegoFloat stride = length * 0.25f;
			do {
				LegoFloat jitterX = NextFireWorkUnit();
				LegoFloat jitterZ = NextFireWorkUnit();
				firework->SpawnTrailSpark(point);
				point.m_x = back.m_x + (FireWorkJitter(jitterX) + point.m_x);
				point.m_z = FireWorkJitter(jitterZ) + point.m_z;
				point.m_y += back.m_y;
				point.m_z += back.m_z;
				travelled += stride;
			} while (travelled < length);
		}
		PlaceFireWorkSound(firework->m_sounds[0], &firework->m_position);
		PlaceFireWorkSound(firework->m_sounds[1], &firework->m_position);
		PlaceFireWorkSound(firework->m_sounds[2], &firework->m_unk0x04);
		PlaceFireWorkSound(firework->m_sounds[3], &firework->m_unk0x04);
		PlaceFireWorkSound(firework->m_sounds[4], &firework->m_unk0x04);
		const LegoU32* velocity = (const LegoU32*) &firework->m_velocity;
		MoveFireWorkSound(firework->m_sounds[0], velocity[0], velocity[1], velocity[2]);
		MoveFireWorkSound(firework->m_sounds[1], velocity[0], velocity[1], velocity[2]);
		MoveFireWorkSound(firework->m_sounds[2], 0, 0, 0);
		MoveFireWorkSound(firework->m_sounds[3], 0, 0, 0);
		MoveFireWorkSound(firework->m_sounds[4], 0, 0, 0);
	}

	// The sparks: trail sparks turn yellow and fade fast; stars brighten,
	// fade slowly, then stay dark for their time and die, or (in a
	// crackling burst, one in four) flash white with a puff of smoke.
	void** slot = firework->m_records;
	for (LegoS32 index = 0; index < 0x100; index++, slot++) {
		FireWorkSpark* spark = (FireWorkSpark*) *slot;
		if (spark == NULL || spark->m_state == 0) {
			continue;
		}
		LegoS32 red = spark->m_color[2];
		LegoS32 green = spark->m_color[1];
		LegoS32 blue = spark->m_color[0];
		Vector3 velocity = spark->m_velocity;
		Vector3 next;
		next.m_x = velocity.m_x + spark->m_position.m_x;
		next.m_y = velocity.m_y + spark->m_position.m_y;
		next.m_z = velocity.m_z + spark->m_position.m_z;
		switch (spark->m_state) {
		case 1: {
			LegoU32 rising = 0;
			if (spark->m_star == 0) {
				green += 0x10;
			}
			else {
				red += 4;
				green += 4;
				blue += 4;
			}
			if (spark->m_size < 0.3f) {
				spark->m_size += 0.04f;
			}
			if (red < 0xff) {
				rising++;
			}
			else {
				red = 0xff;
			}
			if (green < 0xff) {
				rising++;
			}
			else {
				green = 0xff;
			}
			if (blue < 0xff) {
				rising++;
			}
			else {
				blue = 0xff;
			}
			if (rising < 3) {
				spark->m_state = 2;
			}
			break;
		}
		case 2: {
			LegoS32 lit = 0;
			if (spark->m_star == 0) {
				red -= 0x10;
				green -= 0x10;
				blue -= 0x10;
			}
			else {
				red -= 2;
				green -= 2;
				blue -= 2;
			}
			if (spark->m_size > 0.0f) {
				spark->m_size -= 0.001f;
			}
			if (red > 0) {
				lit = 1;
			}
			else {
				red = 0;
			}
			if (green > 0) {
				lit++;
			}
			else {
				green = 0;
			}
			if (blue > 0) {
				lit++;
			}
			else {
				blue = 0;
			}
			if (lit != 0) {
				break;
			}
			spark->m_time -= g_currentSimulationStep;
			if (!(spark->m_time < 0.0f)) {
				break;
			}
			if (firework->m_unk0x30 != 0 && spark->m_star == 1 && (NextFireWorkInteger() & 3) == 0) {
				spark->m_state++;
				red = 0xfa;
				green = 0xfa;
				blue = 0xfa;
				spark->m_size = 2.0f;
				if ((index & 1) != 0) {
					PlayFireWorkSound(firework->m_sounds[4]);
				}
				LegoU32 flashColor = 0x40404040;
				AddCharacterCollisionParticle(
					(CharacterCollisionParticleManager*) effects->m_dustPuffs,
					NULL,
					&spark->m_position,
					&flashColor,
					1.0f,
					0x3f800000
				);
				spark->m_time = 0.0f;
			}
			else {
				spark->m_state = 0;
				spark->m_time = 0.0f;
			}
			break;
		}
		case 3:
			spark->m_size -= 0.2f;
			red -= 0x19;
			green -= 0x19;
			blue -= 0x19;
			if (spark->m_size <= 0.0f) {
				spark->m_state = 0;
			}
			break;
		}
		if (spark->m_star == 0) {
			velocity.m_y -= 0.0005f;
		}
		else {
			velocity.m_x *= 0.975f;
			velocity.m_z *= 0.975f;
			velocity.m_y = velocity.m_y * 0.975f - 0.005f;
		}
		spark->m_position = next;
		spark->m_width = spark->m_size;
		spark->m_height = spark->m_size;
		spark->m_velocity = velocity;
		spark->m_color[2] = (LegoU8) red;
		spark->m_color[1] = (LegoU8) green;
		spark->m_color[0] = (LegoU8) blue;
	}
	return 1;
}

// Slot +0x0c: draws the live sparks as one sprite batch, set up from the
// first live one, between texture operations 5 and 6.
// Retail 0x00475900 (slot +0x0c; inside the inventory entry at 0x004758d0).
void __fastcall FireWorkRender(void* p_object, void*, LegoU32)
{
	FireWork* firework = (FireWork*) p_object;
	void** slot = firework->m_records;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 5);
	LegoS32 index;
	for (index = 0; index < 0x100; index++, slot++) {
		if (*slot != NULL && ((FireWorkSpark*) *slot)->m_state != 0) {
			break;
		}
	}
	if (index < 0x100) {
		FireWorkSpark* first = (FireWorkSpark*) *slot;
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		DecompThiscallVoid(
			&renderer->m_beginSpriteBatch,
			g_displayRenderer,
			first->m_texture,
			first->m_unk0x48,
			first->m_width,
			first->m_unk0x34
		);
		for (; index < 0x100; index++, slot++) {
			FireWorkSpark* spark = (FireWorkSpark*) *slot;
			if (spark != NULL && spark->m_state != 0) {
				renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
				DecompThiscallVoid(&renderer->m_drawSpriteGeometry, g_displayRenderer, (RendererSpriteRecord*) spark);
			}
		}
	}
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 6);
}

// Moves the firework to p_position and resets its state. The first time
// it also takes its 256 ember records from the particle pool, each with the
// ember sprite frame.
// FUNCTION: LEGORACERS2 0x004759a0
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
// GLOBAL: LEGORACERS2 0x00532ed4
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
