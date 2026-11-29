#ifndef LR2_EFFECTEXPLOSIONS_H
#define LR2_EFFECTEXPLOSIONS_H

#include "decomp.h"
#include "game/objects/gamemanager.h"
#include "math/vector3.h"
#include "types.h"

#include <stddef.h>

struct AudioSourceRecord;
struct GlobalOverlaySprite;

// The explosion manager (PS2 ExplosionManager, EffectsManager +0x64) owns seven
// pools of small effect elements. Every element starts with a six-slot
// dispatch table (abstract base 0x00532db0) and an in-use flag. The manager
// calls slot 0 to set an element up, +0x04 every update (a zero result
// releases the element), +0x08 every draw, +0x10 to shut it down and +0x14 to
// reset it. Slot +0x0c takes one stack argument and is not called from
// recovered code. Element names are working names taken
// from what the recovered setup code touches.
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

// Pool 0: 0x20 elements, table 0x00532de0.
struct ExplosionElement0x30 : ExplosionElement {
	void* m_record;                   // 0x08, particle pool record; cleared by slot 0 (0x00471180)
	Vector3 m_position;               // 0x0c, used for the draw sort key
	LegoS32 m_age;                    // 0x18, updates so far
	LegoS32 m_lifetime;               // 0x1c, updates until the record is freed
	LegoS32 m_cursor;                 // 0x20, 16.16 fixed-point cell of a 4x4 texture sheet
	LegoS32 m_cursorStep;             // 0x24
	LegoS32 m_cursorLimit;            // 0x28
	LegoS32 m_texture;                // 0x2c
};
DECOMP_SIZE_ASSERT(ExplosionElement0x30, 0x30);

// Pool 1: 8 elements, table 0x00532dc8. Holds up to 1000 particle records.
struct ExplosionParticleBurst : ExplosionElement {
	void Initialize();

	void* m_records[1000];              // 0x08
	LegoS32 m_count;                    // 0xfa8
	undefined m_unk0xfac[0xfcc - 0xfac]; // 0xfac
};
DECOMP_SIZE_ASSERT(ExplosionParticleBurst, 0xfcc);

// Pool 2: 8 elements, table 0x00532e98. Twenty-four quads of four corners.
struct ExplosionQuadCorner {
	undefined m_unk0x00[0x0c]; // 0x00
	LegoU32 m_color;           // 0x0c, four colour bytes
	LegoFloat m_u;             // 0x10
	LegoFloat m_v;             // 0x14
};
DECOMP_SIZE_ASSERT(ExplosionQuadCorner, 0x18);

struct ExplosionQuad {
	LegoU32 m_unk0x00;                // 0x00, 2 from the constructor
	LegoU32 m_unk0x04;                // 0x04, 4 from the setup routine
	LegoU16 m_unk0x08;                // 0x08
	undefined m_unk0x0a[2];           // 0x0a
	LegoS32 m_texture;                // 0x0c, -1 from the explosion setup; weapons store a texture
	ExplosionQuadCorner m_corners[4]; // 0x10
};
DECOMP_SIZE_ASSERT(ExplosionQuad, 0x70);

struct ExplosionQuadSet : ExplosionElement {
	ExplosionQuadSet();
	void Initialize();

	ExplosionQuad m_quads[0x18];      // 0x08
	undefined m_unk0xa88[0xac8 - 0xa88]; // 0xa88
};
DECOMP_SIZE_ASSERT(ExplosionQuadSet, 0xac8);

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

// Pool 5: one element, table 0x00532d80. A full-screen overlay sprite.
struct ExplosionFlash : ExplosionElement {
	void Initialize();

	GlobalOverlaySprite* m_sprite;    // 0x08
	LegoFloat m_alpha;                // 0x0c, 0..1
	LegoFloat m_alphaStep;            // 0x10, subtracted every update
	undefined m_unk0x14[0x28 - 0x14]; // 0x14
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

struct EffectExplosions {
	EffectExplosions();
	void ResetPool(LegoS32 p_count, ExplosionPool* p_pool);
	void Initialize();
	LegoU32 Update();
	void Draw();
	void Shutdown();
	ExplosionElement* AcquireElement(ExplosionPool* p_pool);
	void LaunchBoulder(const Vector3* p_position, LegoFloat p_speed, LegoFloat p_pitchSpread, void* p_model);

	ExplosionActiveEntry* m_active; // 0x00, room for m_activeCapacity entries
	LegoS32 m_activeCapacity;       // 0x04
	LegoS32 m_activeCount;          // 0x08
	ExplosionPool m_pools[7];       // 0x0c
	LegoS32 m_ringTextures[16];     // 0x7c, ring01..ring16
	LegoS32 m_explosionTexture;     // 0xbc
	LegoS32 m_fireballTexture;      // 0xc0
	LegoS32 m_snowflakeTexture;     // 0xc4
	void* m_unk0xc8;                // 0xc8, read from the first boulder's model object
	LegoU32 m_unk0xcc;              // 0xcc
};
DECOMP_SIZE_ASSERT(EffectExplosions, 0xd0);

#endif // LR2_EFFECTEXPLOSIONS_H
