#include "audio/service/audioservice.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/race/legoracer.h"
#include "game/weapons/weaponcommon.h"
#include "game/weapons/weaponslothelpers.h"
#include "math/matrix3.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/draw/rendererdrawpacketview.h"
#include "render/models/modelrendering.h"
#include "render/resources/rendererrecords.h"
#include "scene/effects/effectsmanager.h"
#include "scene/effects/effectsystems.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <math.h>

// The shockwave (kind 2, PS2 WeaponShockwave). Deployed, it gathers a cloud
// of snowflakes into its owner's car for three seconds while six rings close
// in, then bursts: every other racer is hit (kind 2) eight times, once every
// quarter second, and the weapon stops a second later.
//   +0x184  state (5 while deployed)          +0x188  phase: 1 start, 2 gathering, 3 burst
//   +0x190  the racer that fired it           +0x194  the snowflake cloud (below)
//   +0x5b0  snowflake texture                 +0x5b4  the ring (weaponclasses.cpp) and
//                                                     its six queued draws
//   +0x670  six ring radii                    +0x688  six ring phases (1/256 turns)
//   +0x6a0  ring speed                        +0x6a4  seconds in the phase
//   +0x6a8  seconds since the last hit        +0x6ac  hits so far
//   +0x6b0  the SWCharge, SWFire and SWRumble sound records

void __fastcall InitializeFoyerSceneSecondaryFxTransition(void*, void*, LegoU32, LegoU32, LegoU32); // 46ff90

// The ring part at +0x5b4. Identical to the definition in weaponclasses.cpp,
// which owns its set-up and vertex routines.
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

// One queued ring draw (the ring's m_unk0x10 counts them).
struct ShockwaveRingDraw {
	Vector3 m_position; // 0x00
	LegoU32 m_phase;    // 0x0c
	LegoFloat m_alpha;  // 0x10
	LegoFloat m_radius; // 0x14
	LegoFloat m_height; // 0x18
};
DECOMP_SIZE_ASSERT(ShockwaveRingDraw, 0x1c);

struct ShockwaveRingPart {
	ShockwaveRing m_ring;           // 0x00
	ShockwaveRingDraw m_draws[6];   // 0x14
};
DECOMP_SIZE_ASSERT(ShockwaveRingPart, 0xbc);

// A snowflake: a record of the particle pool. Its relative position sits where
// the other effects keep their timers.
struct ShockwaveSnowflake {
	Vector3 m_velocity;               // 0x00, toward the centre, per update
	LegoU32 m_baseColor;              // 0x0c
	Vector3 m_position;               // 0x10, drawn
	LegoU32 m_color;                  // 0x1c
	EffectSpriteFrame m_frame;        // 0x20
	LegoFloat m_unk0x34;              // 0x34, sprite batch argument
	LegoFloat m_width;                // 0x38
	LegoFloat m_height;               // 0x3c
	undefined m_unk0x40[0x48 - 0x40]; // 0x40
	LegoU32 m_spriteFlags;            // 0x48, sprite batch argument
	Vector3 m_offset;                 // 0x4c, relative to the cloud's centre
};
DECOMP_STATIC_ASSERT(offsetof(ShockwaveSnowflake, m_offset) == 0x4c);

// The snowflake cloud at +0x194 (retail table 0x00533b84).
struct ShockwaveSnowCloud {
	const void* m_vtable;                  // 0x000
	ShockwaveSnowflake* m_flakes[250];     // 0x004
	LegoS32 m_count;                       // 0x3ec
	LegoS32 m_texture;                     // 0x3f0
	Vector3 m_angles;                      // 0x3f4, spin of the cloud
	Vector3 m_position;                    // 0x400
	Vector3 m_applied;                     // 0x40c, offset already added to the flakes
	LegoFloat m_spin;                      // 0x418, added to the spin every update
};
DECOMP_SIZE_ASSERT(ShockwaveSnowCloud, 0x41c);

void __fastcall StartShockwaveSnowCloud(ShockwaveSnowCloud*, void*, LegoFloat p_elapsed, LegoFloat p_duration);
LegoU32 __fastcall UpdateShockwaveSnowCloud(ShockwaveSnowCloud*, void*, LegoFloat p_time, LegoFloat p_duration);
void __fastcall QueueShockwaveSnowCloudDraw(ShockwaveSnowCloud*, void*, const Vector3* p_position);
void __fastcall DrawShockwaveSnowCloud(ShockwaveSnowCloud*, void*, void*);
void __fastcall ShutdownShockwaveSnowCloud(ShockwaveSnowCloud*, void*);
LegoU32 __fastcall ResetShockwaveRingDraws(ShockwaveRingPart*, void*);
void __fastcall DrawShockwaveRing(ShockwaveRingPart*, void*, ShockwaveRingDraw* p_draw);
void __fastcall ShutdownShockwaveRing(ShockwaveRingPart*, void*);
void __fastcall QueueShockwaveRingDraw(
	ShockwaveRingPart*,
	void*,
	LegoFloat p_radius,
	LegoFloat p_height,
	LegoFloat p_fade,
	LegoU32 p_phase,
	const Vector3* p_position
);
LegoFloat __fastcall GetShockwaveRingFade(GameObject*, void*, LegoFloat p_radius);
void __fastcall HitRacersWithShockwave(GameObject* p_weapon, void*);

// The parts' tables, as retail has them (0x00533b84 and 0x00533b70).
// ConstructWeaponShockwave (weaponclasses.cpp) installs them. The draw list
// calls slot +0x0c of a queued part.
static void __fastcall ShockwavePartNoOp(void*, void*)
{
}

static LegoU32 __fastcall ShockwavePartTrue(void*, void*)
{
	return 1;
}

static void __fastcall InitializeShockwaveRingPart(ShockwaveRingPart* p_part, void*)
{
	p_part->m_ring.Initialize();
}

struct ShockwaveSnowCloudDispatch {
	void(__fastcall* m_initialize)(ShockwaveSnowCloud*, void*); // 0x00
	LegoU32(__fastcall* m_update)(ShockwaveSnowCloud*, void*);  // 0x04
	void(__fastcall* m_slot0x08)(ShockwaveSnowCloud*, void*);   // 0x08
	void(__fastcall* m_draw)(ShockwaveSnowCloud*, void*, void*); // 0x0c
	void(__fastcall* m_shutdown)(ShockwaveSnowCloud*, void*);   // 0x10
};

struct ShockwaveRingDispatch {
	void(__fastcall* m_initialize)(ShockwaveRingPart*, void*);                    // 0x00
	LegoU32(__fastcall* m_update)(ShockwaveRingPart*, void*);                     // 0x04
	void(__fastcall* m_slot0x08)(ShockwaveRingPart*, void*);                      // 0x08
	void(__fastcall* m_draw)(ShockwaveRingPart*, void*, ShockwaveRingDraw*);      // 0x0c
	void(__fastcall* m_shutdown)(ShockwaveRingPart*, void*);                      // 0x10
	void(__fastcall* m_slot0x14)(ShockwaveRingPart*, void*);                      // 0x14
	LegoU32(__fastcall* m_slot0x18)(ShockwaveRingPart*, void*);                   // 0x18
	void(__fastcall* m_slot0x1c)(ShockwaveRingPart*, void*);                      // 0x1c
};

extern const ShockwaveSnowCloudDispatch g_shockwaveSnowCloudDispatch;
// GLOBAL: LEGORACERS2 0x00533b84
const ShockwaveSnowCloudDispatch g_shockwaveSnowCloudDispatch = {
	(void(__fastcall*)(ShockwaveSnowCloud*, void*)) & ShockwavePartNoOp,
	(LegoU32(__fastcall*)(ShockwaveSnowCloud*, void*)) & ShockwavePartTrue,
	(void(__fastcall*)(ShockwaveSnowCloud*, void*)) & ShockwavePartNoOp,
	&DrawShockwaveSnowCloud,
	&ShutdownShockwaveSnowCloud
};

extern const ShockwaveRingDispatch g_shockwaveRingDispatch;
// GLOBAL: LEGORACERS2 0x00533b70
const ShockwaveRingDispatch g_shockwaveRingDispatch = {
	&InitializeShockwaveRingPart,
	&ResetShockwaveRingDraws,
	(void(__fastcall*)(ShockwaveRingPart*, void*)) & ShockwavePartNoOp,
	&DrawShockwaveRing,
	&ShutdownShockwaveRing,
	(void(__fastcall*)(ShockwaveRingPart*, void*)) & ShockwavePartNoOp,
	(LegoU32(__fastcall*)(ShockwaveRingPart*, void*)) & ShockwavePartTrue,
	(void(__fastcall*)(ShockwaveRingPart*, void*)) & ShockwavePartNoOp
};

// Retail shuts the parts down through their tables' slot +0x10.
static inline void ShutdownSnowCloudPart(ShockwaveSnowCloud* p_cloud)
{
	const ShockwaveSnowCloudDispatch* dispatch = (const ShockwaveSnowCloudDispatch*) p_cloud->m_vtable;
	DecompThiscallVoid(&dispatch->m_shutdown, p_cloud);
}

static inline void ShutdownRingPart(ShockwaveRingPart* p_ring)
{
	const ShockwaveRingDispatch* dispatch = (const ShockwaveRingDispatch*) p_ring->m_ring.m_vtable;
	DecompThiscallVoid(&dispatch->m_shutdown, p_ring);
}

// GLOBAL: LEGORACERS2 0x00533aac
static const LegoFloat g_shockwaveGatherTime = 3.0f;
// GLOBAL: LEGORACERS2 0x00533ab0
static const LegoFloat g_shockwaveBurstTime = 4.0f;
// A sixteenth of the burst, set at start-up.
// GLOBAL: LEGORACERS2 0x00575cec
static LegoFloat g_shockwaveHitInterval = g_shockwaveBurstTime * 0.0625f;

static inline ShockwaveSnowCloud* GetShockwaveSnowCloud(GameObject* p_weapon)
{
	return &WeaponField<ShockwaveSnowCloud>(p_weapon, 0x194);
}

static inline ShockwaveRingPart* GetShockwaveRing(GameObject* p_weapon)
{
	return &WeaponField<ShockwaveRingPart>(p_weapon, 0x5b4);
}

static inline LegoFloat* ShockwaveRadii(GameObject* p_weapon)
{
	return &WeaponField<LegoFloat>(p_weapon, 0x670);
}

static inline LegoU32* ShockwavePhases(GameObject* p_weapon)
{
	return &WeaponField<LegoU32>(p_weapon, 0x688);
}

static inline AudioSourceRecord* ShockwaveSound(GameObject* p_weapon, LegoS32 p_index)
{
	return (&WeaponField<AudioSourceRecord*>(p_weapon, 0x6b0))[p_index];
}

enum {
	e_shockwaveChargeSound = 0,
	e_shockwaveFireSound = 1,
	e_shockwaveRumbleSound = 2
};

static inline LegoU32 ShockwaveFloatBits(LegoFloat p_value)
{
	union {
		LegoFloat m_value;
		LegoU32 m_bits;
	} value;
	value.m_value = p_value;
	return value.m_bits;
}

// The owner's car position, as its model was last placed.
static inline Vector3 GetShockwaveCarPosition(GameObject* p_weapon)
{
	GameObjectModelBinding* binding = (GameObjectModelBinding*) GetWeaponOwner(p_weapon)->m_mobile->m_unk0x48;
	Vector3 position;
	position.m_x = binding->m_position[0];
	position.m_y = binding->m_position[1];
	position.m_z = binding->m_position[2];
	return position;
}

// Slot +0x54: the weapon's full duration, 4 + 3 seconds.
// Retail 0x00489b50. Not annotated: the address is inside the inventory entry
// at 0x00489ae0.
LegoFloat __fastcall GetWeaponShockwaveDuration(GameObject*, void*)
{
	return g_shockwaveBurstTime + g_shockwaveGatherTime;
}

// Slot +0x1c: removes the model object and releases the three sounds, the
// snowflake texture, the ring and the snowflakes.
// FUNCTION: LEGORACERS2 0x0048a1e0
void __fastcall RemoveWeaponShockwave(GameObject* p_weapon, void*)
{
	DecompThiscallFunctionVoid(&RemoveThePits, p_weapon);
	AudioService* audio = GetAudioService(1);
	ReleaseWeaponSound(audio, ShockwaveSound(p_weapon, e_shockwaveRumbleSound));
	ReleaseWeaponSound(audio, ShockwaveSound(p_weapon, e_shockwaveFireSound));
	ReleaseWeaponSound(audio, ShockwaveSound(p_weapon, e_shockwaveChargeSound));
	g_displayRenderer->ReleaseTextureResourceReference(WeaponField<LegoS32>(p_weapon, 0x5b0), 1);
	ShutdownRingPart(GetShockwaveRing(p_weapon));
	ShutdownSnowCloudPart(GetShockwaveSnowCloud(p_weapon));
}

// Slot +0x5c: deploys the weapon and starts the charge sound.
// Retail 0x0048a260. Not annotated: the address is inside the inventory entry
// at 0x0048a1e0.
void __fastcall DeployWeaponShockwave(GameObject* p_weapon, void*)
{
	WeaponField<LegoU32>(p_weapon, 0x184) = 5;
	ShowWeaponObject(p_weapon);
	WeaponField<LegoS32>(p_weapon, 0x188) = 1;
	WeaponField<LegoFloat>(p_weapon, 0x6a4) = 0.0f;
	WeaponField<LegoFloat>(p_weapon, 0x6a8) = 0.0f;
	WeaponField<LegoS32>(p_weapon, 0x6ac) = 0;
	PlayWeaponSound(ShockwaveSound(p_weapon, e_shockwaveChargeSound));
}

// Slot +0x60: hides and stops the weapon and frees the snowflakes.
// FUNCTION: LEGORACERS2 0x0048a2b0
void __fastcall StopWeaponShockwave(GameObject* p_weapon, void*)
{
	HideWeaponObject(p_weapon);
	DecompThiscallFunctionVoid(&StopWeapon, p_weapon);
	ShutdownSnowCloudPart(GetShockwaveSnowCloud(p_weapon));
}

// Slot +0x18: runs the phases. Returns the base update's result until the
// weapon is deployed, then 1.
// Retail 0x0048a2f0. Not annotated: the address is inside the inventory entry
// at 0x0048a2b0.
LegoU32 __fastcall UpdateWeaponShockwave(GameObject* p_weapon, void*, LegoFloat p_elapsed)
{
	LegoU32 result = DecompThiscallFunction(&UpdateWeapon, p_weapon, p_elapsed);
	if ((LegoS32) WeaponField<LegoU32>(p_weapon, 0x184) < 5) {
		return result;
	}
	LegoFloat* radii = ShockwaveRadii(p_weapon);
	LegoU32* phases = ShockwavePhases(p_weapon);
	LegoFloat& speed = WeaponField<LegoFloat>(p_weapon, 0x6a0);
	LegoFloat& time = WeaponField<LegoFloat>(p_weapon, 0x6a4);
	ShockwaveSnowCloud* cloud = GetShockwaveSnowCloud(p_weapon);
	LegoS32 ring;

	switch (WeaponField<LegoS32>(p_weapon, 0x188)) {
	case 1:
		for (ring = 0; ring < 6; ring++) {
			radii[ring] = (LegoFloat) ring * 10.0f + 80.0f;
			phases[ring] = 0;
		}
		speed = 0.75f;
		StartShockwaveSnowCloud(cloud, NULL, p_elapsed, g_shockwaveGatherTime);
		UpdateShockwaveSnowCloud(cloud, NULL, 0.0f, g_shockwaveGatherTime);
		WeaponField<LegoS32>(p_weapon, 0x188) = 2;
		break;
	case 2:
		// The rings close in, the odd ones turning one way and the even
		// ones the other; until 70% of the gathering time a ring that
		// reaches the middle starts again 60 units further out.
		time += p_elapsed;
		for (ring = 0; ring < 6; ring++) {
			phases[ring] += (ring & 1) != 0 ? 1 : -1;
			if (time < g_shockwaveGatherTime * 0.7f) {
				radii[ring] -= speed;
				if (radii[ring] < 5.0f) {
					radii[ring] += 60.0f;
				}
			}
			else if (radii[ring] > 5.0f) {
				radii[ring] -= speed;
			}
		}
		speed *= 1.01f;
		UpdateShockwaveSnowCloud(cloud, NULL, time, g_shockwaveGatherTime);
		if (!(time < g_shockwaveGatherTime)) {
			WeaponField<LegoS32>(p_weapon, 0x188) = 3;
			time = 0.0f;
			EffectsManager* effects = (EffectsManager*) g_gameController.m_effectsManager;
			InitializeFoyerSceneSecondaryFxTransition(
				effects->m_unk0x68,
				NULL,
				ShockwaveFloatBits(4.0f),
				ShockwaveFloatBits(10.0f),
				0
			);
			// A yellow and orange ring that follows the car (its
			// position argument, one unit up from the origin, is not used
			// then) and a yellow flash that dims with the camera's distance
			// from where the car is now.
			GameObjectModelBinding* binding =
				(GameObjectModelBinding*) GetWeaponOwner(p_weapon)->m_mobile->m_unk0x48;
			Vector3 ringPosition;
			ringPosition.m_x = 0.0f;
			ringPosition.m_y = 1.0f;
			ringPosition.m_z = 0.0f;
			effects->m_explosions->AddRing(
				&ringPosition,
				2.5f,
				15.0f,
				3.0f,
				0.01f,
				0xffffff00,
				0xffff4000,
				(const Vector3*) binding->m_position
			);
			Vector3 carPosition = GetShockwaveCarPosition(p_weapon);
			effects->m_explosions->AddFlash(0xffffff00, &carPosition, 2.0f, 500.0f);
			ShutdownSnowCloudPart(cloud);
			PlayWeaponSound(ShockwaveSound(p_weapon, e_shockwaveFireSound));
		}
		break;
	case 3: {
		for (ring = 0; ring < 6; ring++) {
			phases[ring] += (ring & 1) != 0 ? 1 : -1;
			if (radii[ring] > 5.0f) {
				radii[ring] -= speed;
			}
		}
		speed *= 1.01f;
		LegoS32 hits = WeaponField<LegoS32>(p_weapon, 0x6ac);
		if (hits < 8) {
			if (hits == 2) {
				PlayWeaponSound(ShockwaveSound(p_weapon, e_shockwaveRumbleSound));
			}
			LegoFloat& sinceHit = WeaponField<LegoFloat>(p_weapon, 0x6a8);
			sinceHit += p_elapsed;
			if (!(sinceHit < g_shockwaveHitInterval)) {
				HitRacersWithShockwave(p_weapon, NULL);
				sinceHit -= g_shockwaveHitInterval;
			}
		}
		time += p_elapsed;
		if (!(time < g_shockwaveBurstTime)) {
			CallWeaponStopSlot(p_weapon);
		}
		break;
	}
	}
	return 1;
}

// Slot +0x30: queues the six rings (a unit above the car) and the snowflakes.
// Retail 0x0048a650. Not annotated: the address is inside the inventory entry
// at 0x0048a2b0.
void __fastcall QueueWeaponShockwaveDraw(GameObject* p_weapon, void*)
{
	if (WeaponField<LegoU32>(p_weapon, 0x184) != 5 || WeaponField<LegoS32>(p_weapon, 0x188) == 1) {
		return;
	}
	Vector3 carPosition = GetShockwaveCarPosition(p_weapon);
	Vector3 ringPosition = carPosition;
	ringPosition.m_y += 1.0f;
	ShockwaveRingPart* ring = GetShockwaveRing(p_weapon);
	const LegoFloat* radii = ShockwaveRadii(p_weapon);
	const LegoU32* phases = ShockwavePhases(p_weapon);
	for (LegoS32 index = 0; index < 6; index++) {
		LegoFloat radius = radii[index];
		LegoFloat height = (radius * 0.0125f * 0.5f + 0.5f) * 30.0f;
		LegoFloat fade = GetShockwaveRingFade(p_weapon, NULL, radius);
		QueueShockwaveRingDraw(ring, NULL, radius, height, fade, phases[index], &ringPosition);
	}
	QueueShockwaveSnowCloudDraw(GetShockwaveSnowCloud(p_weapon), NULL, &carPosition);
}

// Hits every other racer with kind 2 and counts the hit.
// STUB: LEGORACERS2 0x0048a730
void __fastcall HitRacersWithShockwave(GameObject* p_weapon, void*)
{
	for (LegoS32 index = 0; index < GetSessionRacerCount(); index++) {
		LegoRacer* racer = GetSessionRacer(index);
		// Retail has no NULL test here.
		if (racer != NULL && racer != GetWeaponOwner(p_weapon)) {
			HitRacer(racer, WeaponField<LegoS32>(p_weapon, 0x180), 0.0f, NULL);
		}
	}
	WeaponField<LegoS32>(p_weapon, 0x6ac)++;
}

// Ring slot +0x04: forgets the queued draws.
// Retail 0x0048aa00. Not annotated: the address is inside the inventory entry
// at 0x0048a730.
LegoU32 __fastcall ResetShockwaveRingDraws(ShockwaveRingPart* p_part, void*)
{
	p_part->m_ring.m_unk0x10 = 0;
	return 1;
}

// Ring slot +0x0c, called back by the draw list: the ring at one queued
// radius, height and turn, tinted by its fade, unlit and unrotated.
// Retail 0x0048aa10. Not annotated: the address is inside the inventory entry
// at 0x0048a730.
void __fastcall DrawShockwaveRing(ShockwaveRingPart* p_part, void*, ShockwaveRingDraw* p_draw)
{
	ShockwaveRing* ring = &p_part->m_ring;
	ring->m_unk0x10 = 0;
	ring->FillVertices(ring->m_packet->m_vertices, p_draw->m_radius, p_draw->m_height, 1, p_draw->m_phase);
	RendererAuxiliaryResourceRecord* material = g_displayRenderer->GetAuxiliaryResource(ring->m_material);
	material->m_scaledColor1[0] = p_draw->m_alpha;
	material->m_scaledColor1[1] = p_draw->m_alpha;
	material->m_scaledColor1[2] = 0.0f;
	material->m_scaledColor1[3] = p_draw->m_alpha;
	Quaternion orientation;
	orientation.m_x = 0.0f;
	orientation.m_y = 0.0f;
	orientation.m_z = 0.0f;
	orientation.m_w = 1.0f;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_setWorldQuaternion, g_displayRenderer, &orientation, &p_draw->m_position);
	Vector3 origin;
	origin.m_x = 0.0f;
	origin.m_y = 0.0f;
	origin.m_z = 0.0f;
	LegoU32 lights[3] = {0, 0, 0};
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_selectLights, g_displayRenderer, &origin, 0.0f, 0, lights);
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_drawRendererPacket, g_displayRenderer, ring->m_packet);
}

// Ring slot +0x10: releases the draw packet, texture and material.
// STUB: LEGORACERS2 0x0048ab40
void __fastcall ShutdownShockwaveRing(ShockwaveRingPart* p_part, void*)
{
	ShockwaveRing* ring = &p_part->m_ring;
	RendererDrawPacketView* packet = ring->m_packet;
	if (packet != NULL) {
		packet->ReleaseRendererDrawPacket();
		FreeHeapMemory(packet);
		// Retail leaves the freed pointer in place.
		ring->m_packet = NULL;
	}
	g_displayRenderer->ReleaseTextureResourceReference(ring->m_texture, 1);
	g_displayRenderer->ReleaseAuxiliaryResource(ring->m_material);
}

// Queues one ring draw (sorted draw kind 4: the list calls the ring's slot
// +0x0c with the record) unless it is invisible or six are queued.
// STUB: LEGORACERS2 0x0048ad00
void __fastcall QueueShockwaveRingDraw(
	ShockwaveRingPart* p_part,
	void*,
	LegoFloat p_radius,
	LegoFloat p_height,
	LegoFloat p_fade,
	LegoU32 p_phase,
	const Vector3* p_position
)
{
	LegoFloat alpha = p_fade * 0.5f;
	LegoU32 count = p_part->m_ring.m_unk0x10;
	if (alpha == 0.0f || (LegoS32) count >= 6) {
		return;
	}
	ShockwaveRingDraw* draw = &p_part->m_draws[count];
	draw->m_radius = p_radius;
	draw->m_alpha = alpha;
	draw->m_phase = p_phase;
	draw->m_position = *p_position;
	draw->m_height = p_height;
	LegoS32 sortKey = DecompThiscallFunction(&GetModelPointSortKey, g_displayRenderer, p_position);
	QueueSortedDraw(4, draw, p_part, sortKey);
	p_part->m_ring.m_unk0x10++;
}

// How strongly a ring of the given radius shows: not at all beyond 80 or
// inside 5, fully at 20, fading linearly either side.
// FUNCTION: LEGORACERS2 0x0048ada0
LegoFloat __fastcall GetShockwaveRingFade(GameObject*, void*, LegoFloat p_radius)
{
	if (p_radius > 80.0f) {
		return 0.0f;
	}
	if (p_radius < 5.0f) {
		return 0.0f;
	}
	if (p_radius > 20.0f) {
		return 1.0f - (p_radius - 20.0f) * (1.0f / 60.0f);
	}
	return 1.0f - (20.0f - p_radius) * (1.0f / 15.0f);
}

// Scatters up to 250 snowflakes from the particle pool on a shell of radius
// 10 to 15 round the cloud's centre. Each moves toward a point three units
// from the centre, getting there after p_duration / p_elapsed updates.
// STUB: LEGORACERS2 0x0048ae20
void __fastcall StartShockwaveSnowCloud(ShockwaveSnowCloud* p_cloud, void*, LegoFloat p_elapsed, LegoFloat p_duration)
{
	EffectSpriteFrame frame;
	frame.m_texture = p_cloud->m_texture;
	frame.m_uv[0][0] = 0.0f;
	frame.m_uv[0][1] = 1.0f;
	frame.m_uv[1][0] = 1.0f;
	frame.m_uv[1][1] = 0.0f;
	ShutdownSnowCloudPart(p_cloud);
	p_cloud->m_position.m_x = 0.0f;
	p_cloud->m_position.m_y = 0.0f;
	p_cloud->m_position.m_z = 0.0f;
	p_cloud->m_count = 0;
	p_cloud->m_angles.m_x = 0.0f;
	p_cloud->m_angles.m_y = 0.01f;
	p_cloud->m_angles.m_z = 0.0f;
	p_cloud->m_spin = 0.005f;
	LegoFloat stepScale = 1.0f / (p_duration / p_elapsed);

	for (LegoS32 index = 0; index < 250; index++) {
		ShockwaveSnowflake* flake = (ShockwaveSnowflake*) g_foyerSceneCirclePool.AllocateRecord();
		if (flake == NULL) {
			break;
		}
		LegoFloat around = DecompThiscallFunction(&GetFoyerSceneRandomUnit, &GetGameRandomState()->m_floatStreams[1]) *
						   (3.14159274f + 3.14159274f);
		LegoFloat down = DecompThiscallFunction(&GetFoyerSceneRandomUnit, &GetGameRandomState()->m_floatStreams[1]) *
						 (3.14159274f + 3.14159274f);
		LegoFloat distance = DecompThiscallFunction(&GetFoyerSceneRandomUnit, &GetGameRandomState()->m_floatStreams[1]) * 5.0f + 10.0f;
		Vector3 offset;
		offset.m_x = (LegoFloat) sin(around) * (LegoFloat) sin(down) * distance;
		offset.m_y = -((LegoFloat) cos(down) * distance);
		offset.m_z = (LegoFloat) cos(around) * (LegoFloat) sin(down) * distance;
		flake->m_offset = offset;
		flake->m_color = 0xffff8000;
		flake->m_width = 0.25f;
		flake->m_height = 0.25f;
		flake->m_spriteFlags = 4;
		flake->m_frame = frame;
		Vector3 inner = offset;
		inner.Normalize();
		flake->m_velocity.m_x = (offset.m_x - inner.m_x * 3.0f) * stepScale;
		flake->m_velocity.m_y = (offset.m_y - inner.m_y * 3.0f) * stepScale;
		flake->m_velocity.m_z = (offset.m_z - inner.m_z * 3.0f) * stepScale;
		p_cloud->m_flakes[p_cloud->m_count] = flake;
		p_cloud->m_count++;
	}
}

// Moves the snowflakes in, spins the cloud faster and faster about the
// vertical, and fades the four flake colours in over the first quarter of
// p_duration and out over the last tenth.
// STUB: LEGORACERS2 0x0048b0d0
LegoU32 __fastcall UpdateShockwaveSnowCloud(ShockwaveSnowCloud* p_cloud, void*, LegoFloat p_time, LegoFloat p_duration)
{
	ShockwaveSnowflake* flake;
	if (p_cloud->m_count <= 0) {
		return 1;
	}
	LegoU32 colors[4] = {0xffff3000, 0xffff4000, 0xffff5000, 0xffff6000};
	LegoFloat fadeIn = p_duration;
	fadeIn *= 0.25f;
	LegoFloat fade;
	LegoS32 level;
	LegoFloat fadeOut = p_duration;
	fadeOut *= 0.9f;
	fade = p_time < fadeIn ? p_time / fadeIn : p_time < fadeOut ? 1.0f : (p_duration - p_time) / (p_duration - fadeOut);
	level = RoundWeaponValue(fade * 255.0f);
	if (level < 0) {
		level = 0;
	}
	else if (level > 0xff) {
		level = 0xff;
	}
	LegoS32 index = 0;
	if (index < 4) {
		do {
			colors[index] = ScaleEffectColor(colors[index], (LegoU32) level);
			index += 1;
		} while (index < 4);
	}

	p_cloud->m_angles.m_y += p_cloud->m_spin;
	p_cloud->m_spin += 0.0025f;
	Matrix3 rotation;
	rotation.FUN_004a4f60(&p_cloud->m_angles.m_x);
	index = 0;
	while (index < p_cloud->m_count) {
		flake = p_cloud->m_flakes[index];
		flake->m_offset.m_x -= flake->m_velocity.m_x;
		flake->m_offset.m_y -= flake->m_velocity.m_y;
		flake->m_offset.m_z -= flake->m_velocity.m_z;
		const Vector3& offset = flake->m_offset;
		flake->m_position.m_x = (offset.m_x * rotation.m_values[0][0] + rotation.m_values[2][0] * offset.m_z) +
								offset.m_y * rotation.m_values[1][0];
		flake->m_position.m_y = offset.m_y;
		flake->m_position.m_z = offset.m_y * rotation.m_values[1][2] +
								(offset.m_x * rotation.m_values[0][2] + offset.m_z * rotation.m_values[2][2]);
		flake->m_color = colors[index & 3];
		index += 1;
	}
	p_cloud->m_applied.m_x = 0.0f;
	p_cloud->m_applied.m_y = 0.0f;
	p_cloud->m_applied.m_z = 0.0f;
	return 1;
}

// Queues the cloud at p_position (sorted draw kind 4: the list calls the
// cloud's slot +0x0c).
// STUB: LEGORACERS2 0x0048b2e0
void __fastcall QueueShockwaveSnowCloudDraw(ShockwaveSnowCloud* p_cloud, void*, const Vector3* p_position)
{
	p_cloud->m_position = *p_position;
	LegoS32 sortKey = DecompThiscallFunction(&GetModelPointSortKey, g_displayRenderer, &p_cloud->m_position);
	QueueSortedDraw(4, NULL, p_cloud, sortKey);
}

// Cloud slot +0x0c, called back by the draw list: moves the flakes to the
// cloud's position and draws them as one sprite batch.
// Retail 0x0048b330. Not annotated: the address is inside the inventory entry
// at 0x0048b2e0.
void __fastcall DrawShockwaveSnowCloud(ShockwaveSnowCloud* p_cloud, void*, void*)
{
	Vector3 delta;
	delta.m_x = p_cloud->m_position.m_x - p_cloud->m_applied.m_x;
	delta.m_y = p_cloud->m_position.m_y - p_cloud->m_applied.m_y;
	delta.m_z = p_cloud->m_position.m_z - p_cloud->m_applied.m_z;
	if (p_cloud->m_count > 0) {
		const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 5);
		ShockwaveSnowflake* first = p_cloud->m_flakes[0];
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		DecompThiscallVoid(
			&renderer->m_beginSpriteBatch,
			g_displayRenderer,
			p_cloud->m_texture,
			first->m_spriteFlags,
			first->m_width,
			first->m_unk0x34
		);
		for (LegoS32 index = 0; index < p_cloud->m_count; index++) {
			ShockwaveSnowflake* flake = p_cloud->m_flakes[index];
			flake->m_position.m_x += delta.m_x;
			flake->m_position.m_y += delta.m_y;
			flake->m_position.m_z += delta.m_z;
			renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
			DecompThiscallVoid(&renderer->m_drawSpriteGeometry, g_displayRenderer, (RendererSpriteRecord*) flake);
		}
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 6);
	}
	// Retail keeps the delta, not the position; the update resets it.
	p_cloud->m_applied = delta;
}

// Cloud slot +0x10: returns the snowflakes to the particle pool.
// FUNCTION: LEGORACERS2 0x0048b440
void __fastcall ShutdownShockwaveSnowCloud(ShockwaveSnowCloud* p_cloud, void*)
{
	for (LegoS32 index = 0; index < p_cloud->m_count; index++) {
		g_foyerSceneCirclePool.FreeRecord(p_cloud->m_flakes[index]);
		p_cloud->m_flakes[index] = NULL;
	}
	p_cloud->m_count = 0;
}
