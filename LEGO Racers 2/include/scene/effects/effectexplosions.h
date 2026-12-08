#ifndef LR2_EFFECTEXPLOSIONS_H
#define LR2_EFFECTEXPLOSIONS_H

#include "decomp.h"
#include "game/objects/gamemanager.h"
#include "math/vector3.h"
#include "render/draw/quadpacketflags.h"
#include "types.h"

#include <stddef.h>

struct AudioSourceRecord;
struct GlobalOverlaySprite;

// The explosion manager (PS2 ExplosionManager, EffectsManager +0x64) owns seven
// pools of small effect elements. Every element starts with a six-slot
// dispatch table (abstract base 0x00532db0) and an in-use flag. The manager
// calls slot 0 to set an element up, +0x04 every update (a zero result
// releases the element), +0x08 every draw, +0x10 to shut it down and +0x14 to
// reset it. Slot +0x0c takes one stack argument; the renderer's sorted draw
// list calls it for an element its draw slot queued with kind 4. Element
// names are working names taken from what the recovered code does.
typedef void(__fastcall* ExplosionElementSlot)(void*, void*);

struct ExplosionElementDispatch {
	ExplosionElementSlot m_initialize; // 0x00
	ExplosionElementSlot m_update;     // 0x04, returns a value; see EFFECT_UPDATE_SLOT
	ExplosionElementSlot m_draw;       // 0x08
	ExplosionElementSlot m_slot0x0c;   // 0x0c, takes one stack argument
	ExplosionElementSlot m_shutdown;   // 0x10
	ExplosionElementSlot m_reset;      // 0x14
};
DECOMP_SIZE_ASSERT(ExplosionElementDispatch, 0x18);

struct ExplosionElement {
	ExplosionElement();

	const ExplosionElementDispatch* m_vtable; // 0x00
	LegoU32 m_inUse;                          // 0x04
};
DECOMP_SIZE_ASSERT(ExplosionElement, 0x08);

// Pool 0: 0x20 elements, table 0x00532de0. One animated sprite (a 4x4 texture
// sheet played once), the fireball of an explosion.
struct ExplosionSprite : ExplosionElement {
	void Start(const Vector3* p_position, LegoFloat p_frameTime, LegoS32 p_frameCount, LegoS32 p_texture);

	void* m_record;                   // 0x08, particle pool record; cleared by slot 0 (0x00471180)
	Vector3 m_position;               // 0x0c, used for the draw sort key
	LegoS32 m_age;                    // 0x18, updates so far
	LegoS32 m_lifetime;               // 0x1c, updates until the record is freed
	LegoS32 m_cursor;                 // 0x20, 16.16 fixed-point cell of a 4x4 texture sheet
	LegoS32 m_cursorStep;             // 0x24
	LegoS32 m_cursorLimit;            // 0x28
	LegoS32 m_texture;                // 0x2c
};
DECOMP_SIZE_ASSERT(ExplosionSprite, 0x30);

// Pool 1: 8 elements, table 0x00532dc8. Up to 1000 sparks thrown out from one
// point; they slow down, fall and twinkle (sixteen brightness phases).
struct ExplosionParticleBurst : ExplosionElement {
	void Initialize();
	void Start(
		const Vector3* p_position,
		LegoFloat p_speed,
		LegoFloat p_lifetime,
		LegoS32 p_texture,
		LegoS32 p_count,
		LegoU32 p_color,
		LegoFloat p_size
	);

	void* m_records[1000];   // 0x08
	LegoS32 m_count;         // 0xfa8
	Vector3 m_center;        // 0xfac, the start point; also the culling centre
	LegoFloat m_age;         // 0xfb8, updates so far
	LegoFloat m_lifetime;    // 0xfbc, updates until the sparks are freed
	LegoFloat m_phase;       // 0xfc0, twinkle angle (radians)
	LegoFloat m_phaseStep;   // 0xfc4, 4 pi a second
	LegoU32 m_color;         // 0xfc8, alpha forced to 0xff
};
DECOMP_SIZE_ASSERT(ExplosionParticleBurst, 0xfcc);

// Pool 2: 8 elements, table 0x00532e98. A flat ring of twenty-four textured
// quads that grows from its centre and fades out over the second half.
// The corners have an empty constructor that is not expanded in line (retail
// 0x00409190, folded with other empty constructors), so arrays of them are
// built through the compiler's array constructor helper (0x00401020).
struct ExplosionQuadCorner {
	ExplosionQuadCorner();

	undefined m_unk0x00[0x0c]; // 0x00
	LegoU32 m_color;           // 0x0c, four colour bytes
	LegoFloat m_u;             // 0x10
	LegoFloat m_v;             // 0x14
};
DECOMP_SIZE_ASSERT(ExplosionQuadCorner, 0x18);

// A quad packet as DisplayRenderer::DrawQuadPacket reads it (draw-list kind 3).
// The head of a sorted polygon packet (the quads, the bloodhound's burst
// triangles and the ice spike shards). Its constructor takes the first word
// and the flags word clears itself (a member constructor: retail stores the
// kind, pushes the corner array and only then clears the flags, which only
// that shape gives); retail's out-of-line copy is 0x00485d00.
struct ExplosionPacketHeader {
	ExplosionPacketHeader(LegoU32 p_kind) : m_unk0x00(p_kind) {}

	LegoU32 m_unk0x00;       // 0x00, 2 for quads (packet kind: a textured strip of two triangles)
	LegoU32 m_unk0x04;       // 0x04, 4 from the setup routine
	QuadPacketFlags m_flags; // 0x08, cleared by its constructor
	LegoS32 m_texture;       // 0x0c, -1 from the explosion setup; weapons store a texture
};
DECOMP_SIZE_ASSERT(ExplosionPacketHeader, 0x10);

struct ExplosionQuad : ExplosionPacketHeader {
	ExplosionQuad() : ExplosionPacketHeader(2) {}

	ExplosionQuadCorner m_corners[4]; // 0x10
};
DECOMP_SIZE_ASSERT(ExplosionQuad, 0x70);

// A texture coordinate pair whose empty constructor is not expanded in line
// (retail 0x00409190, folded).
struct ExplosionTexCoord {
	ExplosionTexCoord();

	LegoFloat m_u; // 0x00
	LegoFloat m_v; // 0x04
};

// A quad corner with one texture coordinate set (the oil slick's quad): the
// set is an array of one, which retail builds through the array constructor
// helper, once per corner.
struct TexturedQuadCorner {
	undefined m_unk0x00[0x0c];        // 0x00, the position
	LegoU32 m_color;                  // 0x0c, four colour bytes
	ExplosionTexCoord m_texCoords[1]; // 0x10
};
DECOMP_SIZE_ASSERT(TexturedQuadCorner, 0x18);

struct TexturedQuad : ExplosionPacketHeader {
	TexturedQuad() : ExplosionPacketHeader(2) {}

	TexturedQuadCorner m_corners[4]; // 0x10
};
DECOMP_SIZE_ASSERT(TexturedQuad, 0x70);

struct ExplosionRing : ExplosionElement {
	ExplosionRing();
	void Initialize();
	void Start(
		const Vector3* p_position,
		LegoFloat p_maxRadius,
		LegoFloat p_width,
		LegoFloat p_updates,
		LegoFloat p_timeStep,
		LegoFloat p_frameTime,
		LegoS32 p_frameCount,
		const LegoS32* p_textures,
		LegoU32 p_innerColor,
		LegoU32 p_outerColor,
		const Vector3* p_follow
	);

	ExplosionQuad m_quads[0x18]; // 0x08
	Vector3 m_center;            // 0xa88
	LegoFloat m_radius;          // 0xa94, inner edge; grows every update
	LegoFloat m_maxRadius;       // 0xa98, the ring is finished when m_radius reaches it
	LegoFloat m_width;           // 0xa9c, outer edge minus inner edge
	LegoFloat m_growth;          // 0xaa0, added to m_radius every update
	LegoFloat m_time;            // 0xaa4, advanced by m_timeStep; nothing reads it
	LegoFloat m_timeStep;        // 0xaa8
	LegoS32 m_cursor;            // 0xaac, 16.16 index into m_textures
	LegoS32 m_cursorStep;        // 0xab0
	LegoS32 m_cursorLimit;       // 0xab4
	const LegoS32* m_textures;   // 0xab8, animation frames
	LegoU32 m_innerColor;        // 0xabc
	LegoU32 m_outerColor;        // 0xac0
	const Vector3* m_follow;     // 0xac4, when set the ring centre follows this point
};
DECOMP_SIZE_ASSERT(ExplosionRing, 0xac8);
DECOMP_STATIC_ASSERT(offsetof(ExplosionRing, m_center) == 0xa88);
DECOMP_STATIC_ASSERT(offsetof(ExplosionRing, m_follow) == 0xac4);

// Pool 4: 0x20 elements, table 0x00532eb0. One physical boulder model
// (rock.md2) and its "Lava Fire" sound. Launch throws the model and gives it a
// trail of particle sprites: a burning trail (an animated texture sheet, laid
// every half unit the boulder moves) when the frame step is nonzero, otherwise
// a falling trail laid on a timer. The model fades out over its last 60
// updates and is put away when its lifetime ends.
struct ExplosionBoulder : ExplosionElement {
	ExplosionBoulder();
	void Initialize();
	void Launch(
		const Vector3* p_position,
		void* p_model,
		LegoFloat p_frameTime,
		LegoS32 p_frameRows,
		LegoS32 p_texture,
		LegoFloat p_speed,
		LegoFloat p_pitchSpread
	);
	void* EmitParticle();
	void SetParticleFrame(void* p_record);
	void SetActive(LegoU32 p_active);

	void* m_records[0x6e];     // 0x08, particle pool records
	LegoFloat m_age;           // 0x1c0, updates since the launch
	LegoFloat m_lifetime;      // 0x1c4, updates until the boulder is put away
	LegoFloat m_nextEmit;      // 0x1c8, milliseconds; falling trail only
	LegoFloat m_emitInterval;  // 0x1cc, milliseconds
	LegoFloat m_elapsed;       // 0x1d0, milliseconds since the launch
	LegoU32 m_color;           // 0x1d4, trail colour before the fade
	LegoU32 m_unk0x1d8;        // 0x1d8, cleared by Launch
	LegoS32 m_frameStep;       // 0x1dc, 16.16 texture-sheet cursor step; 0 for a falling trail
	LegoS32 m_frameMask;       // 0x1e0, wraps the cursor
	LegoS32 m_texture;         // 0x1e4, trail texture
	Vector3 m_lastEmit;        // 0x1e8, where the last burning-trail sprite was laid
	GameObject* m_object;      // 0x1f4, 0x188-byte model object
	AudioSourceRecord* m_sound; // 0x1f8
};
DECOMP_SIZE_ASSERT(ExplosionBoulder, 0x1fc);
DECOMP_STATIC_ASSERT(offsetof(ExplosionBoulder, m_age) == 0x1c0);
DECOMP_STATIC_ASSERT(offsetof(ExplosionBoulder, m_frameStep) == 0x1dc);
DECOMP_STATIC_ASSERT(offsetof(ExplosionBoulder, m_lastEmit) == 0x1e8);

// Pool 5: one element, table 0x00532d80. A full-screen overlay sprite that
// fades out. With a position it is also dimmed by the camera's distance from
// that point and vanishes beyond m_radius.
struct ExplosionFlash : ExplosionElement {
	void Initialize();
	void Start(
		LegoU32 p_color,
		LegoFloat p_alpha,
		LegoFloat p_alphaStep,
		const Vector3* p_position,
		LegoFloat p_radius
	);

	GlobalOverlaySprite* m_sprite; // 0x08
	LegoFloat m_alpha;             // 0x0c, 0..1
	LegoFloat m_alphaStep;         // 0x10, subtracted every update
	Vector3 m_position;            // 0x14
	LegoU32 m_hasPosition;         // 0x20
	LegoFloat m_radius;            // 0x24
};
DECOMP_SIZE_ASSERT(ExplosionFlash, 0x28);

struct ExplosionPool {
	ExplosionElement* Get(LegoS32 p_index);
	void Shutdown();

	void* m_elements; // 0x00
	LegoS32 m_stride; // 0x04
	LegoS32 m_count;  // 0x08
	LegoS32 m_used;   // 0x0c
};
DECOMP_SIZE_ASSERT(ExplosionPool, 0x10);

// One live effect: the pool it came from and the element.
struct ExplosionActiveEntry {
	ExplosionPool* m_pool;       // 0x00
	ExplosionElement* m_element; // 0x04
};

// The parts of an explosion, as bits of the p_kinds argument of
// EffectExplosions::Spawn.
enum {
	e_explosionFireball = 0x01, // animated explosion sprite
	e_explosionSparks = 0x02,   // 1000 yellow sparks
	e_explosionRing = 0x04,     // a growing ring in random colours
	e_explosionBoulders = 0x10, // five rocks with falling trails
	e_explosionFlash = 0x20     // orange full-screen flash
};

struct EffectExplosions {
	EffectExplosions();
	void ResetPool(LegoS32 p_count, ExplosionPool* p_pool);
	void Initialize();
	LegoU32 Update();
	void Draw();
	void Shutdown();
	ExplosionElement* AcquireElement(ExplosionPool* p_pool);
	void AddFireball(const Vector3* p_position, LegoFloat p_scale);
	void AddSparks(
		const Vector3* p_position,
		LegoFloat p_scale,
		LegoFloat p_seconds,
		LegoS32 p_count,
		LegoU32 p_color,
		LegoFloat p_size
	);
	void AddRing(
		const Vector3* p_position,
		LegoFloat p_scale,
		LegoFloat p_width,
		LegoFloat p_seconds,
		LegoFloat p_timeStep,
		LegoU32 p_innerColor,
		LegoU32 p_outerColor,
		const Vector3* p_follow
	);
	void AddBoulders(const Vector3* p_position, LegoFloat p_scale, LegoS32 p_count, void* p_model);
	void AddFlash(LegoU32 p_color, const Vector3* p_position, LegoFloat p_seconds, LegoFloat p_radius);
	void LaunchBoulder(const Vector3* p_position, LegoFloat p_speed, LegoFloat p_pitchSpread, void* p_model);
	void Spawn(const Vector3* p_position, LegoFloat p_scale, LegoU32 p_kinds);

	ExplosionActiveEntry* m_active; // 0x00, room for m_activeCapacity entries
	LegoS32 m_activeCapacity;       // 0x04
	LegoS32 m_activeCount;          // 0x08
	ExplosionPool m_pools[7];       // 0x0c
	LegoS32 m_ringTextures[16];     // 0x7c, ring01..ring16
	LegoS32 m_explosionTexture;     // 0xbc
	LegoS32 m_fireballTexture;      // 0xc0
	LegoS32 m_snowflakeTexture;     // 0xc4
	void* m_rockModel;              // 0xc8, the boulders' default model, read from the first one
	LegoU32 m_rockTextureApplied;   // 0xcc, set once AddBoulders has given m_rockModel the terrain's rock texture
};
DECOMP_SIZE_ASSERT(EffectExplosions, 0xd0);

#endif // LR2_EFFECTEXPLOSIONS_H
