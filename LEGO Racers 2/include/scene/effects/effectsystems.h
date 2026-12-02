#ifndef LR2_EFFECTSYSTEMS_H
#define LR2_EFFECTSYSTEMS_H

#include "decomp.h"
#include "game/objects/gamemanager.h"
#include "math/vector3.h"
#include "scene/effects/effectexplosions.h"
#include "types.h"

#include <stddef.h>

// The effect systems EffectsManager owns. Most share a five-slot dispatch
// table (base table 0x00532a3c is all pure-virtual stubs). The effects
// manager calls slot 0 to set a system up, +0x04 every update, +0x08 every
// draw and +0x10 to shut it down. Slot +0x0c is not called from recovered code.
// The update slot returns a value; call it through EffectUpdateSlot.
// Class names follow the PS2 symbols where one is known for the table.
typedef void(__fastcall* EffectSystemSlot)(void*, void*);

struct EffectSystemDispatch {
	EffectSystemSlot m_initialize; // 0x00
	EffectSystemSlot m_update;     // 0x04
	EffectSystemSlot m_draw;       // 0x08
	EffectSystemSlot m_slot0x0c;   // 0x0c
	EffectSystemSlot m_shutdown;   // 0x10
};
DECOMP_SIZE_ASSERT(EffectSystemDispatch, 0x14);
typedef LegoU32(__fastcall* EffectUpdateSlot)(void*, void*);
#define EFFECT_UPDATE_SLOT(p_slot) ((const EffectUpdateSlot*) (p_slot))
// Table initialisers store update functions (which return a value) and the
// one-argument slot +0x0c through these casts.
#define EFFECT_SLOT(p_function) ((EffectSystemSlot) (p_function))

extern const EffectSystemDispatch g_effectSmokeDispatch;
extern const EffectSystemDispatch g_effectSparklesDispatch;
extern const EffectSystemDispatch g_effectSkidmarksDispatch;
extern const EffectSystemDispatch g_effectSkidmarks1Dispatch;
extern const EffectSystemDispatch g_effectSkidmarks2Dispatch;
extern const EffectSystemDispatch g_effectDustPuffsDispatch;
extern const EffectSystemDispatch g_effectFlaresDispatch;

// One textured sprite frame: a texture and two UV corners. Whole-texture
// frames use (0,1) and (1,0).
struct EffectSpriteFrame {
	EffectSpriteFrame() { m_texture = 0; }

	LegoS32 m_texture;    // 0x00
	LegoFloat m_uv[2][2]; // 0x04
};
DECOMP_SIZE_ASSERT(EffectSpriteFrame, 0x14);

// A record of the particle pool (FoyerSceneCirclePool), as far as the effect
// update routines show it. The systems keep pointers to records the pool owns.
struct EffectParticle {
	Vector3 m_velocity;               // 0x00, added to the position every update
	LegoU32 m_baseColor;              // 0x0c, four colour bytes
	Vector3 m_position;               // 0x10
	LegoU32 m_color;                  // 0x1c, base colour scaled by the current fade
	EffectSpriteFrame m_frame;        // 0x20, its texture is a sprite batch argument
	LegoFloat m_unk0x34;              // 0x34, sprite batch argument
	LegoFloat m_width;                // 0x38, sprite batch argument; smoke grows it
	LegoFloat m_height;               // 0x3c, smoke grows it
	LegoS32 m_rotationStep;           // 0x40, 0..255; flares set it from the screen position
	undefined m_unk0x44[0x48 - 0x44]; // 0x44
	LegoU32 m_unk0x48;                // 0x48, sprite batch argument
	LegoFloat m_time;                 // 0x4c
	LegoFloat m_duration;             // 0x50
	LegoS32 m_state;                  // 0x54, smoke: 1 waiting, 2 fading
};
DECOMP_STATIC_ASSERT(offsetof(EffectParticle, m_time) == 0x4c);

// Multiplies each of the four colour bytes by p_scale / 256, in the byte
// order retail uses (2, 1, 0, 3).
inline LegoU32 ScaleEffectColor(LegoU32 p_color, LegoU32 p_scale)
{
	LegoU8* bytes = (LegoU8*) &p_color;
	bytes[2] = (LegoU8) ((bytes[2] * p_scale) >> 8);
	bytes[1] = (LegoU8) ((bytes[1] * p_scale) >> 8);
	bytes[0] = (LegoU8) ((bytes[0] * p_scale) >> 8);
	bytes[3] = (LegoU8) ((bytes[3] * p_scale) >> 8);
	return p_color;
}

// EffectsManager +0x5c, built at 0x0047b230. The smoke update reads +0x00 as
// the current drift and +0x0c as the previous one and applies the difference
// to every particle, so this is a shared wind; the rest is unknown.
struct EffectRandomVectors {
	EffectRandomVectors();

	void Update();

	Vector3 m_current;                // 0x00
	Vector3 m_previous;               // 0x0c
	Vector3 m_gust;                   // 0x18, a tenth of it is added to m_current every update
	undefined m_unk0x24[0x30 - 0x24]; // 0x24
	LegoFloat m_strength;             // 0x30, 5.0f
	LegoFloat m_intervalScale;        // 0x34, 0.5f
	LegoFloat m_timer;                // 0x38, seconds until the next gust is chosen
};
DECOMP_SIZE_ASSERT(EffectRandomVectors, 0x3c);

// EffectsManager +0x58, table 0x00532d28. Named for its texture (smoke1.tga);
// no PS2 name is mapped to its functions.
struct EffectSmoke {
	EffectSmoke()
	{
		m_count = 0;
		m_vtable = &g_effectSmokeDispatch;
	}
	void Initialize();
	void Shutdown();

	const EffectSystemDispatch* m_vtable; // 0x00
	void* m_records[256];                 // 0x04, particle pool records
	LegoS32 m_count;                      // 0x404
	LegoS32 m_texture;                    // 0x408
};
DECOMP_SIZE_ASSERT(EffectSmoke, 0x40c);

// Adds one smoke puff (0x004706d0, which forwards to the smoke add
// 0x00470430, named AddFoyerSceneSecondaryFxCircle). p_duration is the fade
// time in seconds (0: 3 s, starting 2-6 s in). Returns 0 when the system or
// the particle pool is full.
LegoU32 __fastcall AddEffectSmokePuff(
	EffectSmoke* p_smoke,
	void*,
	const Vector3* p_position,
	LegoFloat p_duration,
	LegoU32 p_color
);

// EffectsManager +0x60, table 0x00532d14 (PS2 EffectSparkles).
struct EffectSparkles {
	EffectSparkles()
	{
		m_count = 0;
		m_vtable = &g_effectSparklesDispatch;
	}
	void Initialize();

	const EffectSystemDispatch* m_vtable; // 0x00
	void* m_records[500];                 // 0x04, extent inferred from the count's offset
	LegoS32 m_count;                      // 0x7d4
	LegoS32 m_texture;                    // 0x7d8
};
DECOMP_SIZE_ASSERT(EffectSparkles, 0x7dc);

// Adds a brick-loss sparkle at p_position (p_object is the EffectSparkles).
void __fastcall AddEffectsBrickSparkle(void* p_object, void*, const Vector3* p_position); // 47ac40

// One camera shake of EffectUnk0x684: a strength that fades over its time
// (kinds 2 and 4 keep it constant) and a damped random offset. Kinds 3 and 4
// are local: they weaken with distance from m_position and vanish past
// m_radius.
struct EffectCameraShake {
	LegoS32 m_kind;            // 0x00
	Vector3 m_position;        // 0x04
	LegoFloat m_duration;      // 0x10
	LegoFloat m_timeLeft;      // 0x14, removed when it drops below zero
	LegoFloat m_radius;        // 0x18
	LegoFloat m_strength;      // 0x1c
	LegoFloat m_current;       // 0x20, the strength this frame
	Vector3 m_offset;          // 0x24, random walk, damped by 0.8 every frame
	LegoU32 m_unk0x30;         // 0x30, the last argument of AddEffectCameraShake
};
DECOMP_SIZE_ASSERT(EffectCameraShake, 0x34);

// EffectsManager +0x68: the camera shakes. Every update moves each racer's
// camera (racer +0xa8, offset at camera +0x330) by the sum of the shakes and
// starts a player's force feedback when a shake begins. It has no dispatch
// table and its setup call resolves to an empty function.
struct EffectUnk0x684 {
	void AddEffectCameraShake(
		LegoS32 p_kind,
		const Vector3* p_position,
		LegoFloat p_duration,
		LegoFloat p_radius,
		LegoFloat p_strength,
		LegoU32 p_unk0x30
	);
	EffectCameraShake* AllocateEffectCameraShake();
	void RemoveEffectCameraShake(LegoS32 p_index);
	EffectUnk0x684() { m_count = 0; }

	EffectCameraShake m_shakes[32]; // 0x00
	LegoS32 m_count;                // 0x680
};
DECOMP_SIZE_ASSERT(EffectUnk0x684, 0x684);

void __fastcall UpdateEffectUnk0x684(void* p_object, void*, LegoU32 p_elapsed); // 46fb50
// Starts a shake of the given kind at p_position (0x00470000); nothing
// happens when all 32 shakes are in use.

// EffectsManager +0x6c, +0x70 and +0x74 (PS2 EffectSkidmarks). Kind 0 uses
// table 0x00533100; kinds 1 and 2 are derived classes that add no code of
// their own to the constructor (tables 0x00532d00 and 0x00532cec). The setup
// routine picks textures by kind: 0 skid marks, 1 corkscrew furrows, 2 ice
// cracks.
struct RendererDrawPacketView;

// One 0x50-byte trail of a skid mark system (see scene/effects/skideffects.h):
// the last edge drawn, the trail's half-width side vector and the quad it is
// writing.
struct EffectSkidmarkQuad {
	void ResetSkidTrail();
	LegoBool32 ComputeSkidSegment(const Vector3* p_position, const Vector3* p_normal, Vector3* p_side, Vector3* p_step);
	EffectSkidmarkQuad();

	LegoFloat m_width;    // 0x00
	Vector3 m_left;       // 0x04, the last edge's left end
	Vector3 m_right;      // 0x10, the last edge's right end
	LegoU32 m_color;      // 0x1c, cleared byte by byte like the vertex colours
	Vector3 m_center;     // 0x20, the last point added
	Vector3 m_side;       // 0x2c, half the width across the trail
	Vector3 m_step;       // 0x38, the last point's distance from the one before
	LegoU32 m_active;     // 0x44
	LegoS32 m_quad;       // 0x48, the quad being written
	LegoFloat m_textureV; // 0x4c, texture distance at the last edge
};
DECOMP_SIZE_ASSERT(EffectSkidmarkQuad, 0x50);

struct EffectSkidmarks {
	LegoS32 NextSkidQuad();
	LegoS32 GetSkidQuadCount();
	LegoFloat GetSkidTextureScale();
	void EndSkidmark(LegoS32* p_handle);
	void ContinueSkidmark(LegoS32 p_handle, const Vector3* p_position, const Vector3* p_normal, const LegoU32* p_color);
	LegoS32 StartSkidmark(
		LegoFloat p_width,
		const Vector3* p_position,
		const Vector3* p_normal,
		const LegoU32* p_color
	);
	EffectSkidmarks(LegoS32 p_kind, LegoS32 p_maxQuads, LegoS32 p_unk0x14);
	void Reset();
	void Initialize();
	LegoBool32 IsInitialized();

	const EffectSystemDispatch* m_vtable; // 0x00
	EffectSkidmarkQuad* m_quads;          // 0x04, m_unk0x14 trails
	LegoU32 m_unk0x08;                    // 0x08
	LegoU32 m_unk0x0c;                    // 0x0c
	LegoS32 m_maxQuads;                   // 0x10
	LegoS32 m_unk0x14;                    // 0x14
	LegoS32 m_quadMask;                   // 0x18, m_maxQuads - 1
	RendererDrawPacketView* m_batch;      // 0x1c
	LegoS32 m_material;                   // 0x20
	LegoS32 m_texture;                    // 0x24
	LegoS32 m_secondTexture;              // 0x28
	LegoS32 m_kind;                       // 0x2c
	LegoU32 m_unk0x30;                    // 0x30
};
DECOMP_SIZE_ASSERT(EffectSkidmarks, 0x34);

struct EffectSkidmarks1 : EffectSkidmarks {
	EffectSkidmarks1(LegoS32 p_kind, LegoS32 p_maxQuads, LegoS32 p_unk0x14)
		: EffectSkidmarks(p_kind, p_maxQuads, p_unk0x14)
	{
		m_vtable = &g_effectSkidmarks1Dispatch;
	}
};

struct EffectSkidmarks2 : EffectSkidmarks {
	EffectSkidmarks2(LegoS32 p_kind, LegoS32 p_maxQuads, LegoS32 p_unk0x14)
		: EffectSkidmarks(p_kind, p_maxQuads, p_unk0x14)
	{
		m_vtable = &g_effectSkidmarks2Dispatch;
	}
};

// EffectsManager +0x78, table 0x00532c68 (PS2 EffectDustPuffs). The layout is
// the one charactercollisioneffects.cpp calls CharacterCollisionParticleManager.
struct EffectDustPuffs {
	EffectDustPuffs();
	void Initialize();
	LegoBool32 IsInitialized();

	const EffectSystemDispatch* m_vtable; // 0x00
	void* m_records[512];                 // 0x04
	LegoU32 m_removedCount;               // 0x804
	LegoU32 m_nextIndex;                  // 0x808
	LegoS32 m_texture;                    // 0x80c
};
DECOMP_SIZE_ASSERT(EffectDustPuffs, 0x810);

// Any object whose first word is an effect-system dispatch table.
struct EffectSystemObject {
	const EffectSystemDispatch* m_vtable;
};

// A geyser (PS2 GeyserObject), table 0x00532f80. Its draw-list slot +0x0c is
// not recovered.
struct GeyserObject {
	void StartGeyserObject(const Vector3* p_position, LegoU32 p_color, LegoFloat p_launchSpeed);
	GeyserObject();
	void Initialize();
	LegoU32 Update();

	const EffectSystemDispatch* m_vtable; // 0x00
	LegoFloat m_unk0x04;                  // 0x04, 4.0f: a droplet's lifetime in seconds
	LegoU32 m_unk0x08;                    // 0x08, phase: 0 resting, 1 rising, 2 erupting, 3 dying down
	Vector3 m_position;                   // 0x0c, the vent; also the draw sort key
	undefined m_unk0x18[0x24 - 0x18];     // 0x18
	LegoU32 m_dropletColor;               // 0x24, every droplet's base colour (the cGeyser record's)
	LegoFloat m_unk0x28;                  // 0x28, launch speed at full strength
	LegoFloat m_unk0x2c;                  // 0x2c, strength, 0..1
	LegoFloat m_unk0x30;                  // 0x30, eruption time left
	LegoFloat m_unk0x34;                  // 0x34, rest time left
	void* m_unk0x38[0x80];                // 0x38, particle pool records, cleared by the setup routine
	EffectSpriteFrame m_frames[4];              // 0x238
	LegoS32 m_textures[4];                // 0x288
};
DECOMP_SIZE_ASSERT(GeyserObject, 0x298);

struct AudioSourceRecord;

// A firework (PS2 FireWork), table 0x00532ee4. The constructor, setup,
// placement, update and render are in fireworks.cpp and effectsystems.cpp.
// After its launch delay a rocket climbs from the launch point leaving a
// trail of sparks, then bursts into 256 coloured stars; the bursts cycle
// through three kinds (stars, stars with sparks, stars that crackle).
struct FireWork {
	FireWork();
	void Initialize();
	void SpawnTrailSpark(Vector3 p_position);
	void Place(const Vector3* p_position);

	const EffectSystemDispatch* m_vtable; // 0x00
	Vector3 m_unk0x04;                    // 0x04, the launch point
	Vector3 m_position;                   // 0x10, the rocket
	Vector3 m_velocity;                   // 0x1c, the rocket's, per update
	LegoU32 m_color;                      // 0x28, colour bytes of the next burst
	LegoU32 m_unk0x2c;                    // 0x2c, burst kind 0..2, cleared by Place
	LegoU32 m_unk0x30;                    // 0x30, 1 when the burst's stars may crackle
	undefined m_unk0x34[0x38 - 0x34];     // 0x34
	LegoU32 m_unk0x38;                    // 0x38, next record for a trail spark
	AudioSourceRecord* m_sounds[5];       // 0x3c: launch, squeal, two explosions, crackle
	void* m_records[0x100];               // 0x50, particle pool records
	EffectSpriteFrame m_ember;                  // 0x450, ember texture and UV corners
	LegoS32 m_emberTexture;               // 0x464
	LegoU32 m_unk0x468;                   // 0x468, state: 0 free, 1 waiting, 2 climbing, 3 coasting, 4 burst, 5 burning out
	LegoU32 m_unk0x46c;                   // 0x46c, the record's word at +0x40: the launch delay (float bits)
};
DECOMP_SIZE_ASSERT(FireWork, 0x470);

extern const EffectSystemDispatch g_effectSystemBaseDispatch;
extern const EffectSystemDispatch g_geyserObjectDispatch;
extern const EffectSystemDispatch g_fireWorkDispatch;

// EffectsManager +0x7c: eight 0x298-byte objects (PS2 GeyserObject).
struct EffectGeysers {
	EffectGeysers();
	void Free();
	void Initialize();
	void Shutdown();
	LegoU32 Update();
	void Draw();

	LegoU32 m_unk0x00;                // 0x00
	EffectSystemObject* m_geysers[8]; // 0x04
};
DECOMP_SIZE_ASSERT(EffectGeysers, 0x24);

// EffectsManager +0x80: four 0x470-byte objects (PS2 FireWork) and the flag
// SetControllerBodyInputEnabled (0x00475b80) copies into each of them.
struct EffectFireworks {
	EffectFireworks();
	void Free();
	void Initialize();
	void Shutdown();
	LegoU32 Update();
	void Draw();
	void Add(const Vector3* p_position, LegoU32 p_parameter);

	EffectSystemObject* m_fireworks[4]; // 0x00
	LegoU32 m_enabled;                  // 0x10
};
DECOMP_SIZE_ASSERT(EffectFireworks, 0x14);

// EffectsManager +0x84, table 0x00532cd8. Named for its three flare textures;
// no PS2 name is mapped to its functions.
struct EffectFlares {
	void SetEffectFlareBrightness(LegoS32 p_index, LegoFloat p_brightness);
	void RemoveEffectFlare(LegoS32 p_index);
	struct Entry {
		void* m_record;       // 0x00, particle pool record
		GameObject* m_object; // 0x04, object the flare follows, or NULL
		Vector3 m_offset;     // 0x08, in the object's own axes
		undefined m_unk0x14[0x18 - 0x14];
	};

	EffectFlares()
	{
		m_count = 0;
		m_vtable = &g_effectFlaresDispatch;
	}
	void Initialize();
	void Shutdown();
	void SetTextureLoaded(LegoS32 p_kind, LegoBool32 p_load);
	void UpdateEntryPosition(Entry* p_entry);

	const EffectSystemDispatch* m_vtable; // 0x00
	Entry m_entries[0x100];               // 0x04
	LegoS32 m_count;                      // 0x1804
	LegoS32 m_textures[3];                // 0x1808: bh_flare, light_flare, floaty_flare
	LegoU32 m_unk0x1814;                  // 0x1814
};
DECOMP_SIZE_ASSERT(EffectFlares, 0x1818);

// EffectsManager +0x88, table 0x00532f40 (PS2 EffectFlameTrails). The eight
// textures are animation frames: m_frame is a 16.16 fixed-point cursor that
// wraps at m_frameLimit (eight frames).
// Despite the PS2 name, in a race these are the white speed streaks behind
// the rear wheels (carwheel.cpp adds them through AddCharacterFootstepTrail,
// characterfootsteptrail.cpp, which sees the same layout as CharacterTrail).
// A trail that fills up continues in a new one: m_links[0] is the trail it
// continues, m_links[1] the trail that continues it.
struct EffectFlameTrails {
	EffectFlameTrails();
	void Initialize();
	void Reset();

	const EffectSystemDispatch* m_vtable; // 0x00
	LegoS32 m_trailCount;                 // 0x04
	struct Point {
		Vector3 m_position; // 0x00
		LegoFloat m_length; // 0x0c, distance from the previous point
		Vector3 m_edge;     // 0x10, half the ribbon's width, sideways (y unused)
		LegoFloat m_life;   // 0x1c, seconds left; the update counts it down to zero
	};
	struct Trail {
		Point m_points[0x10];       // 0x00, the constructor is empty
		undefined4 m_unk0x200;      // 0x200, 1 while growing, 2 once closed
		LegoS16 m_pointCount;       // 0x204
		LegoS16 m_style;            // 0x206, 1 or 2: the ribbon's height in 0.75 units
		LegoFloat m_textureOffset;  // 0x208, texture u at the first point
		LegoFloat m_startFade;      // 0x20c, 0.05 a unit of distance from the oldest point
		LegoFloat m_headFade;       // 0x210, 0.2 a unit of distance to the newest point; set by the render
		void* m_owner;              // 0x214
		Trail* m_links[2];          // 0x218, see above
	} m_trails[0x20];               // 0x08
	LegoS32 m_textures[8];           // 0x4408
	RendererDrawPacketView* m_batch; // 0x4428
	LegoS32 m_material;              // 0x442c
	LegoS32 m_frame;                 // 0x4430
	LegoS32 m_frameStep;             // 0x4434
	LegoS32 m_frameLimit;            // 0x4438
	LegoU32 m_fadesDirty;            // 0x443c, set when a point is added; the render recomputes m_endFade
};
DECOMP_SIZE_ASSERT(EffectFlameTrails, 0x4440);
extern const EffectSystemDispatch g_effectFlameTrailsDispatch;

LegoBool32 __cdecl IsEffectQuadCountPowerOfTwo(LegoS32 p_count);

#endif // LR2_EFFECTSYSTEMS_H
