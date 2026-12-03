#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameeventnames.h"
#include "game/race/legoracer.h"
#include "game/weapons/weaponcommon.h"
#include "game/weapons/weaponcorkscrew.h"
#include "memory/memoryheap.h"
#include "render/core/colorbytes.h"
#include "render/core/renderer.h"
#include "scene/effects/effectexplosions.h"
#include "scene/effects/effectsmanager.h"

#include "frontend/preview/cardisplay.h"
#include "game/race/legonormalracer.h"
#include "math/matrix3.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "physics/collision/collisioncontacts.h"
#include "physics/collision/collisionservice.h"
#include "render/models/modelrendering.h"
#include "scene/camera/controllercamera.h"
#include "scene/effects/effectsystems.h"
#include "scene/scripts/foyerscenecirclepool.h"
#include "math/floatround.h"

#include <math.h>
#include <stddef.h>

// The model object's removal, shared with the pits (game/world/checkpoints.cpp).
void __fastcall RemoveThePits(GameObject*, void*);

// The slizer (kind 5, PS2 WeaponSlizer): a spinning disk with a trail. It is
// fired forwards (or backwards while button 0x40 is held), follows the ground
// under its disk sensor, bounces off what it hits and explodes after five
// seconds, fifty bounces or 1000 units from its owner.

GameObject* __fastcall ConstructDiskSensor(void*, void*); // 48d590

// One point of the trail, written every update at the disk's position.
struct SlizerTrailPoint {
	Vector3 m_center; // 0x00
	Vector3 m_left;   // 0x0c, centre - side * width
	Vector3 m_right;  // 0x18, centre + side * width
	Vector3 m_side;   // 0x24, 1.8 across the direction of travel
	LegoFloat m_width; // 0x30, grows by 0.35 per second
	LegoFloat m_alpha; // 0x34, fades by 1 per second
};
DECOMP_SIZE_ASSERT(SlizerTrailPoint, 0x38);

// The slizer weapon's layout (0x2cb8 bytes). The base weapon fields come
// from weaponclasses.cpp; the body is the foyer model's physical state.
struct WeaponSlizer : GameObject {
	PhysicalLifecycleState m_body;           // 0x58
	LegoU32 m_kind;                          // 0x180, 5
	LegoU32 m_state;                         // 0x184, 5 charging, 4 flying
	LegoU32 m_unk0x188;                      // 0x188
	LegoFloat m_activeTime;                  // 0x18c, base weapon timer
	LegoRacer* m_owner;                      // 0x190
	LegoFloat m_flightTime;                  // 0x194, also the charge time
	LegoFloat m_spinAngle;                   // 0x198
	LegoFloat m_spinPhase;                   // 0x19c, 0..0.6 seconds
	LegoU32 m_launched;                      // 0x1a0
	Vector3 m_launchDirection;               // 0x1a4
	Vector3 m_up;                            // 0x1b0, eased towards m_targetUp
	LegoFloat m_speed;                       // 0x1bc, 80 falling to 70
	Vector3 m_targetVelocity;                // 0x1c0
	Vector3 m_targetUp;                      // 0x1cc, the ground normal under the sensor
	LegoS32 m_bounces;                       // 0x1d8
	GameObject* m_sensor;                    // 0x1dc
	EffectParticle* m_particles[0x30];       // 0x1e0, sparks from the particle pool
	LegoS32 m_particleCounter;               // 0x2a0
	SlizerTrailPoint m_trail[0x40];          // 0x2a4
	ExplosionQuad m_trailQuads[0x40];        // 0x10a4
	LegoS32 m_trailHead;                     // 0x2ca4
	AudioSourceRecord* m_fireSound;          // 0x2ca8, SL_FIRE
	AudioSourceRecord* m_flySound;           // 0x2cac, SL_FLY
	AudioSourceRecord* m_bounceSound;        // 0x2cb0, SL_BOUNCE
	AudioSourceRecord* m_explodeSound;       // 0x2cb4, SL_EXPLODE
};
DECOMP_STATIC_ASSERT(offsetof(WeaponSlizer, m_body) == 0x58);
DECOMP_STATIC_ASSERT(offsetof(WeaponSlizer, m_state) == 0x184);
DECOMP_STATIC_ASSERT(offsetof(WeaponSlizer, m_launchDirection) == 0x1a4);
DECOMP_STATIC_ASSERT(offsetof(WeaponSlizer, m_sensor) == 0x1dc);
DECOMP_STATIC_ASSERT(offsetof(WeaponSlizer, m_trail) == 0x2a4);
DECOMP_STATIC_ASSERT(offsetof(WeaponSlizer, m_trailQuads) == 0x10a4);
DECOMP_STATIC_ASSERT(offsetof(WeaponSlizer, m_explodeSound) == 0x2cb4);

// DiskSensor is declared in game/weapons/weaponcorkscrew.h.

extern LegoFloat g_currentSimulationStep; // 0x005790d4, game/runtime/gamemovement.cpp
 // 4a5b90
LegoU32 __fastcall UpdateWeapon(GameObject*, void*, LegoFloat); // 481470
void __fastcall FireWeapon(GameObject*, void*, void*);           // 4814b0
void __fastcall StopWeapon(GameObject*, void*);                  // 481500

// The slizer's tuning (defined at the end of the file, read from memory):
// one spin takes 0.6 s; it flies at 80, slowing towards 70, for 5 s.
extern const LegoFloat g_slizerSpinTime;
extern const LegoFloat g_slizerTopSpeed;
extern const LegoFloat g_slizerEndSpeed;
extern const LegoFloat g_slizerFlightTime;

// Values derived at start-up (markers in core/runtime/staticinitializers.h).
// GLOBAL: LEGORACERS2 0x00576218
static LegoFloat g_slizerSpinRate = 1.0f / g_slizerSpinTime;
// GLOBAL: LEGORACERS2 0x00576360
static Vector3Value g_slizerLaunchOffset(0.0f, 1.5f, 0.0f);
// GLOBAL: LEGORACERS2 0x00576220
static LegoU32 g_slizerSparkColor = MakeColorWord(0xf0, 0xe0, 0x20, 0xff);
// GLOBAL: LEGORACERS2 0x00576358
static LegoFloat g_slizerSpeedDrop = g_slizerTopSpeed - g_slizerEndSpeed;
// The speed drops over the first 80% of the flight.
// GLOBAL: LEGORACERS2 0x0057621c
static LegoFloat g_slizerSlowdownTime = g_slizerFlightTime * 0.8f;
// GLOBAL: LEGORACERS2 0x00576488
static LegoFloat g_slizerSlowdownRate = 1.0f / g_slizerSlowdownTime;
// GLOBAL: LEGORACERS2 0x00576210
static LegoFloat g_slizerLaunchImpulse = g_slizerTopSpeed * 30.0f;

static inline WeaponSlizer* AsSlizer(GameObject* p_weapon)
{
	return (WeaponSlizer*) p_weapon;
}

static inline GameObject* SlizerFromBody(PhysicalLifecycleState* p_body)
{
	return (GameObject*) ((LegoU8*) p_body - offsetof(WeaponSlizer, m_body));
}

static inline const LegoNormalRacerDispatch* RacerSlots(LegoRacer* p_racer)
{
	return (const LegoNormalRacerDispatch*) p_racer->m_vtable;
}

static inline PhysicalLifecycleState* ObjectBody(GameObject* p_object)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58);
}

static inline const Vector3* BodyPosition(PhysicalLifecycleState* p_body)
{
	return p_body->GetTransformDispatch()->m_position(p_body, NULL);
}

// Physical-state slot +0x24.
static inline void SetBodyOrientation(PhysicalLifecycleState* p_body, const Quaternion* p_orientation)
{
	typedef void(__fastcall * SetOrientation)(PhysicalLifecycleState*, void*, const Quaternion*);
	((SetOrientation) ((const PhysicalLifecycleDispatch*) p_body->m_base.m_vtable)->m_slots[0x24 / 4])(
		p_body,
		NULL,
		p_orientation
	);
}

// Weapon slot +0x60 (stop), called through the table as retail does.
static inline void CallWeaponStop(GameObject* p_weapon)
{
	typedef void(__fastcall * Action)(GameObject*, void*);
	((Action) ((const WeaponObjectDispatch*) p_weapon->m_vtable)->m_slots[0x60 / 4])(p_weapon, NULL);
}

static inline void PlaySlizerSound(AudioSourceRecord* p_sound)
{
	DecompThiscallVoid(&p_sound->m_vtable->m_resetPlaybackState, p_sound);
}

// The renderer's first sorted draw list: kind 2 draws a particle record,
// kind 3 a quad.
static inline void QueueSlizerDraw(LegoU32 p_kind, void* p_resource, LegoS32 p_sortKey)
{
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, void*, LegoS32);
	(*(const Insert*) queue->m_vtable)(queue, NULL, p_kind, 0, p_resource, p_sortKey);
}

static inline Vector3* QuadCornerPosition(ExplosionQuadCorner* p_corner)
{
	return (Vector3*) p_corner->m_unk0x00;
}

// The particle record's draw flag (+0x58, past the fields EffectParticle names).
static inline LegoU32& ParticleVisible(EffectParticle* p_particle)
{
	return *(LegoU32*) ((LegoU8*) p_particle + 0x58);
}

// Retail converts with fistp (round to nearest).
static inline LegoS32 RoundSlizerFloat(LegoFloat p_value)
{
	return RoundFloatToInt(p_value);
}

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

void __fastcall RemoveWeaponSlizerSounds(GameObject*, void*);
void __fastcall FreeWeaponSlizerParticles(GameObject*, void*);
void __fastcall AllocateWeaponSlizerParticles(GameObject*, void*);
void __fastcall ResetWeaponSlizerTrail(GameObject*, void*);
void __fastcall UpdateWeaponSlizerTrail(GameObject*, void*, LegoFloat);
LegoFloat __fastcall GetWeaponSlizerLaunchAngle(GameObject*, void*);
void __fastcall PlaceDiskSensor(GameObject*, void*, const Vector3*, const Vector3*, const Vector3*);
LegoU32 __fastcall GetDiskSensorHit(GameObject*, void*, CollisionContact*);

// Slot +0x1c: removes the sensor, the sounds and the sparks, releases the
// shared textures and removes the model, then destroys the sensor.
// STUB: LEGORACERS2 0x0048ba20
void __fastcall RemoveWeaponSlizer(GameObject* p_weapon, void*)
{
	WeaponSlizer* slizer = AsSlizer(p_weapon);
	GameObject* sensor = slizer->m_sensor;
	DecompThiscallVoid(&sensor->m_vtable->m_remove, sensor);
	DecompThiscallFunctionVoid(&RemoveWeaponSlizerSounds, p_weapon);
	DecompThiscallFunctionVoid(&FreeWeaponSlizerParticles, p_weapon);
	for (LegoS32 index = 0; index < 2; index++) {
		if (g_slizerTextures.m_textures[index] != -1) {
			g_displayRenderer->ReleaseTextureResourceReference(g_slizerTextures.m_textures[index], 1);
			g_slizerTextures.m_textures[index] = -1;
		}
	}
	DecompThiscallFunctionVoid(&RemoveThePits, p_weapon);
	sensor = slizer->m_sensor;
	if (sensor != NULL) {
		DecompThiscall(&sensor->m_vtable->m_destroy, sensor, 1);
	}
}

// Slot +0x58: hands the slizer to a racer with collisions off, a fresh set of
// sparks and an empty trail.
// Retail 0x0048baa0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall GiveWeaponSlizerToRacer(GameObject* p_weapon, void*, void* p_owner)
{
	FireWeapon(p_weapon, NULL, p_owner);
	DetachCollisionProxy(WeaponField<CollisionProxy*>(p_weapon, 0x60));
	DetachCollisionProxy(WeaponField<CollisionProxy*>(AsSlizer(p_weapon)->m_sensor, 0x60));
	AllocateWeaponSlizerParticles(p_weapon, NULL);
	ResetWeaponSlizerTrail(p_weapon, NULL);
}

// Slot +0x5c: starts charging (state 5); the update launches it.
// Retail 0x0048bae0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall FireWeaponSlizer(GameObject* p_weapon, void*)
{
	WeaponSlizer* slizer = AsSlizer(p_weapon);
	slizer->m_state = 5;
	slizer->m_flightTime = 0.0f;
	slizer->m_spinPhase = 0.0f;
	slizer->m_spinAngle = 0.0f;
}

// Launches the disk along the owner's car's forward axis (turned half round
// when the launch angle says so), adding the car's velocity, from 1.5 above
// the owner. Shows the disk and its sensor, turns their collisions on in the
// owner's collision group and plays the fire and fly sounds.
// STUB: LEGORACERS2 0x0048bb00
void __fastcall LaunchWeaponSlizer(GameObject* p_weapon, void*)
{
	WeaponSlizer* slizer = AsSlizer(p_weapon);
	PhysicalLifecycleState* carBody = ObjectBody(slizer->m_owner->m_mobile);
	const Matrix3* carRotation = DecompThiscall(&carBody->GetTransformDispatch()->m_rotation, carBody);
	slizer->m_launchDirection.m_x = carRotation->m_values[0][2];
	slizer->m_launchDirection.m_y = carRotation->m_values[1][2];
	slizer->m_launchDirection.m_z = carRotation->m_values[2][2];
	slizer->m_up.m_x = carRotation->m_values[0][1];
	slizer->m_up.m_y = carRotation->m_values[1][1];
	slizer->m_up.m_z = carRotation->m_values[2][1];
	slizer->m_body.m_linearVelocity = slizer->m_launchDirection;
	LegoFloat angle = DecompThiscallFunction(&GetWeaponSlizerLaunchAngle, p_weapon);
	if (angle != 0.0f) {
		RotateVectorAboutAxis(&slizer->m_launchDirection, &slizer->m_up, angle, 0);
	}
	LegoFloat impulse = g_currentSimulationStep * g_slizerLaunchImpulse;
	slizer->m_launchDirection.m_x *= impulse;
	slizer->m_launchDirection.m_y *= impulse;
	slizer->m_launchDirection.m_z *= impulse;

	// Retail scales the car's own velocity by the disk's mass in place.
	Vector3* carVelocity = &ObjectBody(slizer->m_owner->m_mobile)->m_linearVelocity;
	LegoFloat mass = slizer->m_body.m_mass;
	carVelocity->m_x *= mass;
	carVelocity->m_y *= mass;
	carVelocity->m_z *= mass;
	slizer->m_body.m_linearMomentum = *carVelocity;
	slizer->m_body.m_linearMomentum.m_x += slizer->m_launchDirection.m_x;
	slizer->m_body.m_linearMomentum.m_y += slizer->m_launchDirection.m_y;
	slizer->m_body.m_linearMomentum.m_z += slizer->m_launchDirection.m_z;
	slizer->m_body.m_linearVelocity = slizer->m_body.m_linearMomentum;
	slizer->m_targetVelocity = slizer->m_body.m_linearMomentum;

	slizer->m_body.m_position = *RacerSlots(slizer->m_owner)->m_getPosition(slizer->m_owner, NULL);
	Vector3 offset = g_slizerLaunchOffset;
	Matrix3 ownerRotation;
	ownerRotation.FUN_004a4d30(&RacerSlots(slizer->m_owner)->m_getOrientation(slizer->m_owner, NULL)->m_x);
	offset.FUN_004a4e00(&ownerRotation);
	slizer->m_body.m_position.m_x += offset.m_x;
	slizer->m_body.m_position.m_y += offset.m_y;
	slizer->m_body.m_position.m_z += offset.m_z;
	SetBodyOrientation(&slizer->m_body, RacerSlots(slizer->m_owner)->m_getOrientation(slizer->m_owner, NULL));
	slizer->m_targetUp = slizer->m_up;

	if (p_weapon->m_flags & 8) {
		p_weapon->m_flags &= ~8;
		if ((p_weapon->m_flags & 8) == 0) {
			p_weapon->m_flags |= 0x2000000;
		}
	}
	if (p_weapon->m_flags & 2) {
		p_weapon->m_flags &= ~2;
	}
	if (slizer->m_sensor->m_flags & 2) {
		slizer->m_sensor->m_flags &= ~2;
	}
	slizer->m_launched = 1;
	slizer->m_state = 4;
	AttachCollisionProxy(WeaponField<CollisionProxy*>(p_weapon, 0x60));
	AttachCollisionProxy(WeaponField<CollisionProxy*>(slizer->m_sensor, 0x60));
	slizer->m_body.m_parentValue = slizer->m_owner->m_unk0x60;
	ObjectBody(slizer->m_sensor)->m_parentValue = slizer->m_owner->m_unk0x60;

	Vector3 ahead;
	LegoFloat step = g_currentSimulationStep;
	ahead.m_x = slizer->m_body.m_position.m_x + step * slizer->m_body.m_linearVelocity.m_x;
	ahead.m_y = slizer->m_body.m_position.m_y + step * slizer->m_body.m_linearVelocity.m_y;
	ahead.m_z = slizer->m_body.m_position.m_z + step * slizer->m_body.m_linearVelocity.m_z;
	PlaceDiskSensor(slizer->m_sensor, NULL, &ahead, &slizer->m_up, &slizer->m_body.m_linearVelocity);
	slizer->m_bounces = 0;
	slizer->m_flightTime = 0.0f;
	slizer->m_speed = g_slizerTopSpeed;
	PlaySlizerSound(slizer->m_fireSound);
	PlaySlizerSound(slizer->m_flySound);
}

// -pi (fire backwards) while the owner holds button 0x40, else 0.
// FUNCTION: LEGORACERS2 0x0048bee0
LegoFloat __fastcall GetWeaponSlizerLaunchAngle(GameObject* p_weapon, void*)
{
	const RacerControlData* controls =
		(const RacerControlData*) ((LegoRacer*) (AsSlizer(p_weapon)->m_owner))->GetCharacterControllerInput(1);
	if (controls->m_buttons[1] & 0x40) {
		return -g_pi;
	}
	return 0.0f;
}

// Slot +0x60: explodes the disk (when it is within 1000 units of its owner),
// hides it and its sensor, turns their collisions off, returns the weapon to
// idle, frees the sparks and stops the fly loop.
// Retail 0x0048bf10 (inside the inventory entry at 0x0048bee0). Not annotated.
void __fastcall StopWeaponSlizer(GameObject* p_weapon, void*)
{
	WeaponSlizer* slizer = AsSlizer(p_weapon);
	const Vector3* ownerPosition = RacerSlots(slizer->m_owner)->m_getPosition(slizer->m_owner, NULL);
	Vector3 offset = *BodyPosition(&slizer->m_body);
	offset.m_x -= ownerPosition->m_x;
	offset.m_y -= ownerPosition->m_y;
	offset.m_z -= ownerPosition->m_z;
	if (offset.Dot(&offset) < 1000000.0f) {
		// A fireball and 256 red sparks at the disk.
		const Vector3* position = &slizer->m_body.m_position;
		EffectExplosions* explosions = ((EffectsManager*) g_gameController.m_effectsManager)->m_explosions;
		explosions->AddFireball(position, 1.0f);
		explosions->AddSparks(position, 1.5f, 3.0f, 0x100, 0x00ff4040, 1.0f);
		PlaySlizerSound(slizer->m_explodeSound);
	}
	if ((p_weapon->m_flags & 8) != 8) {
		p_weapon->m_flags |= 8;
		if ((p_weapon->m_flags & 8) == 0) {
			p_weapon->m_flags |= 0x2000000;
		}
	}
	if ((p_weapon->m_flags & 2) != 2) {
		p_weapon->m_flags |= 2;
	}
	if ((slizer->m_sensor->m_flags & 2) != 2) {
		slizer->m_sensor->m_flags |= 2;
	}
	DetachCollisionProxy(WeaponField<CollisionProxy*>(p_weapon, 0x60));
	DetachCollisionProxy(WeaponField<CollisionProxy*>(slizer->m_sensor, 0x60));
	StopWeapon(p_weapon, NULL);
	FreeWeaponSlizerParticles(p_weapon, NULL);
	DecompThiscallVoid(&slizer->m_flySound->m_vtable->m_clearSourceFlag, slizer->m_flySound);
}

// Slot +0x18. Charging (state 5): launches once the owner lets go of button
// 0x800 or after a second. Flying (state 4): spins the disk 1/0.6 turns per
// second about its up axis, eases the up axis towards the ground normal,
// updates the trail and slows from 80 to 70 over four seconds; stops after
// five seconds or 1000 units from the owner's car.
// Retail 0x0048c060 (inside the inventory entry at 0x0048bee0). Not annotated.
LegoU32 __fastcall UpdateWeaponSlizer(GameObject* p_weapon, void*, LegoFloat p_elapsed)
{
	WeaponSlizer* slizer = AsSlizer(p_weapon);
	LegoU32 result = UpdateWeapon(p_weapon, NULL, p_elapsed);
	if (slizer->m_state == 5) {
		slizer->m_flightTime += p_elapsed;
		const RacerControlData* controls =
			(const RacerControlData*) ((LegoRacer*) (slizer->m_owner))->GetCharacterControllerInput(0);
		if ((controls->m_buttons[1] & 8) == 0 || slizer->m_flightTime > 1.0f) {
			LaunchWeaponSlizer(p_weapon, NULL);
		}
		return 1;
	}
	if (slizer->m_state != 4) {
		return result;
	}

	slizer->m_spinPhase += p_elapsed;
	if (slizer->m_spinPhase > g_slizerSpinTime) {
		slizer->m_spinPhase -= g_slizerSpinTime;
	}
	slizer->m_spinAngle = g_pi * g_slizerSpinRate * slizer->m_spinPhase * 2.0f;
	Vector3* up = &slizer->m_up;
	up->m_x += (slizer->m_targetUp.m_x - up->m_x) * p_elapsed * 10.0f;
	up->m_y += (slizer->m_targetUp.m_y - up->m_y) * p_elapsed * 10.0f;
	up->m_z += (slizer->m_targetUp.m_z - up->m_z) * p_elapsed * 10.0f;
	up->Normalize();

	// Turn a horizontal axis by the spin angle about the up axis and build
	// the orientation whose columns are that axis, up and their cross product.
	LegoFloat sine = (LegoFloat) sin(slizer->m_spinAngle);
	LegoFloat cosine = (LegoFloat) cos(slizer->m_spinAngle);
	Vector3 axis;
	axis.m_x = cosine * up->m_y;
	axis.m_y = sine * up->m_z - cosine * up->m_x;
	axis.m_z = -(sine * up->m_y);
	axis.Normalize();
	Vector3 third;
	third.m_x = axis.m_y * up->m_z - axis.m_z * up->m_y;
	third.m_y = axis.m_z * up->m_x - axis.m_x * up->m_z;
	third.m_z = axis.m_x * up->m_y - axis.m_y * up->m_x;
	Matrix3 rotation;
	rotation.m_values[0][0] = axis.m_x;
	rotation.m_values[1][0] = axis.m_y;
	rotation.m_values[2][0] = axis.m_z;
	rotation.m_values[0][1] = up->m_x;
	rotation.m_values[1][1] = up->m_y;
	rotation.m_values[2][1] = up->m_z;
	rotation.m_values[0][2] = third.m_x;
	rotation.m_values[1][2] = third.m_y;
	rotation.m_values[2][2] = third.m_z;
	Quaternion orientation;
	orientation.FromMatrix(&rotation);
	SetBodyOrientation(&slizer->m_body, &orientation);
	UpdateWeaponSlizerTrail(p_weapon, NULL, p_elapsed);

	slizer->m_flightTime += p_elapsed;
	if (slizer->m_flightTime > g_slizerFlightTime) {
		CallWeaponStop(p_weapon);
	}
	PhysicalLifecycleState* carBody = ObjectBody(slizer->m_owner->m_mobile);
	const Vector3* carPosition = BodyPosition(carBody);
	Vector3 offset = *BodyPosition(&slizer->m_body);
	offset.m_x -= carPosition->m_x;
	offset.m_y -= carPosition->m_y;
	offset.m_z -= carPosition->m_z;
	if (offset.m_x * offset.m_x + offset.m_y * offset.m_y + offset.m_z * offset.m_z > 1000000.0f) {
		CallWeaponStop(p_weapon);
	}
	LegoFloat slowdown = slizer->m_flightTime < g_slizerSlowdownTime ? slizer->m_flightTime : g_slizerSlowdownTime;
	slizer->m_speed = g_slizerTopSpeed - g_slizerSpeedDrop * g_slizerSlowdownRate * slowdown;
	return 1;
}

// Slot +0x30: draws the model, the visible sparks (sorted draw kind 2) and
// one quad per live trail point (kind 3), joined to the previous point
// unless that one has faded or is the newest.
// Retail 0x0048c340 (inside the inventory entry at 0x0048bee0). Not annotated.
void __fastcall DrawWeaponSlizer(GameObject* p_weapon, void*)
{
	WeaponSlizer* slizer = AsSlizer(p_weapon);
	p_weapon->DrawChild();
	for (LegoS32 index = 0; index < 0x30; index++) {
		EffectParticle* particle = slizer->m_particles[index];
		if (particle != NULL && ParticleVisible(particle) != 0) {
			LegoS32 sortKey = GetModelPointSortKey(g_displayRenderer, NULL, &particle->m_position);
			QueueSlizerDraw(2, particle, sortKey);
		}
	}
	for (LegoS32 point = 0; point < 0x40; point++) {
		SlizerTrailPoint* current = &slizer->m_trail[point];
		ExplosionQuad* quad = &slizer->m_trailQuads[point];
		if (current->m_alpha <= 0.0f) {
			continue;
		}
		LegoU8 level = (LegoU8) (LegoS32) (current->m_alpha * 255.0f);
		LegoU32 color = level | (level << 8) | (level << 16) | ((LegoU32) level << 24);
		*QuadCornerPosition(&quad->m_corners[0]) = current->m_left;
		*QuadCornerPosition(&quad->m_corners[1]) = current->m_right;
		quad->m_corners[0].m_color = color;
		quad->m_corners[1].m_color = color;
		LegoS32 previousIndex = point != 0 ? point - 1 : 0x3f;
		SlizerTrailPoint* previous = &slizer->m_trail[previousIndex];
		if (previous->m_alpha != 0.0f && previousIndex != slizer->m_trailHead) {
			*QuadCornerPosition(&quad->m_corners[2]) = previous->m_left;
			*QuadCornerPosition(&quad->m_corners[3]) = previous->m_right;
		}
		else {
			*QuadCornerPosition(&quad->m_corners[2]) = current->m_left;
			*QuadCornerPosition(&quad->m_corners[3]) = current->m_right;
		}
		quad->m_corners[2].m_color = color;
		quad->m_corners[3].m_color = color;
		LegoS32 sortKey = GetModelPointSortKey(g_displayRenderer, NULL, QuadCornerPosition(&quad->m_corners[0]));
		QueueSlizerDraw(3, quad, sortKey);
	}
}

// Slot +0x24 (and the body's apply-forces slot): while flying, clears the
// body's turning and forces and steers towards the point 1.2 above the
// ground the sensor found, at the current speed; with no ground under the
// sensor the target velocity is the current one.
// STUB: LEGORACERS2 0x0048c540
LegoU32 __fastcall ApplyWeaponSlizerForces(GameObject* p_weapon, void*)
{
	WeaponSlizer* slizer = AsSlizer(p_weapon);
	if (slizer->m_state != 4) {
		return 1;
	}
	Vector3 zero;
	zero.m_x = 0.0f;
	zero.m_y = 0.0f;
	zero.m_z = 0.0f;
	slizer->m_body.m_torque = zero;
	slizer->m_body.m_worldAngularVelocity = zero;
	slizer->m_body.m_angularMomentum = zero;
	slizer->m_body.m_force = zero;
	CollisionContact hit;
	if (GetDiskSensorHit(slizer->m_sensor, NULL, &hit) == 0) {
		slizer->m_targetVelocity = slizer->m_body.m_linearVelocity;
		return 1;
	}
	slizer->m_targetUp = hit.m_normal;
	LegoFloat depth = hit.m_penetration - 1.2f;
	DiskSensor* sensor = (DiskSensor*) slizer->m_sensor;
	Vector3 target = *BodyPosition(&sensor->m_physical);
	target.m_x += -depth * sensor->m_direction.m_x;
	target.m_y += -depth * sensor->m_direction.m_y;
	target.m_z += -depth * sensor->m_direction.m_z;
	target.m_x -= slizer->m_body.m_position.m_x;
	target.m_y -= slizer->m_body.m_position.m_y;
	target.m_z -= slizer->m_body.m_position.m_z;
	target.Normalize();
	LegoFloat speed = slizer->m_speed;
	slizer->m_targetVelocity.m_x = speed * target.m_x;
	slizer->m_targetVelocity.m_y = speed * target.m_y;
	slizer->m_targetVelocity.m_z = speed * target.m_z;
	return 1;
}

// Slot +0x20 (and the body's integrate slot): while flying, moves the
// velocity a tenth of a step's worth towards the target, moves the disk and
// places the sensor one step ahead. Returns 0 when not flying.
// STUB: LEGORACERS2 0x0048c740
LegoU32 __fastcall IntegrateWeaponSlizerMotion(GameObject* p_weapon, void*)
{
	WeaponSlizer* slizer = AsSlizer(p_weapon);
	if (slizer->m_state != 4) {
		return 0;
	}
	Vector3* velocity = &slizer->m_body.m_linearVelocity;
	Vector3 change;
	change.m_x = slizer->m_targetVelocity.m_x - velocity->m_x;
	change.m_y = slizer->m_targetVelocity.m_y - velocity->m_y;
	change.m_z = slizer->m_targetVelocity.m_z - velocity->m_z;
	LegoFloat rate = g_currentSimulationStep * 10.0f;
	velocity->m_x += rate * change.m_x;
	velocity->m_y += change.m_y * rate;
	velocity->m_z += change.m_z * rate;
	LegoFloat step = g_currentSimulationStep;
	slizer->m_body.m_position.m_x += step * velocity->m_x;
	slizer->m_body.m_position.m_y += step * velocity->m_y;
	slizer->m_body.m_position.m_z += step * velocity->m_z;
	slizer->m_body.m_linearMomentum = *velocity;
	Vector3 ahead;
	step = g_currentSimulationStep;
	ahead.m_x = step * velocity->m_x + slizer->m_body.m_position.m_x;
	ahead.m_y = step * velocity->m_y + slizer->m_body.m_position.m_y;
	ahead.m_z = step * velocity->m_z + slizer->m_body.m_position.m_z;
	PlaceDiskSensor(slizer->m_sensor, NULL, &ahead, &slizer->m_up, velocity);
	return 1;
}

static const CharBuffer24* GetSlizerHitMessage()
{
	return &g_hitBySlizerEventName;
}

// Body slot +0x3c (contact): while flying, tells the other participant it was
// hit by the slizer, then counts the bounce: the fiftieth stops the disk,
// the others play the bounce sound.
// STUB: LEGORACERS2 0x0048c880
void __fastcall WeaponSlizerLifecycleContact(
	PhysicalLifecycleState* p_body,
	void*,
	CollisionContact* p_contact,
	LegoU32
)
{
	GameObject* weapon = SlizerFromBody(p_body);
	WeaponSlizer* slizer = AsSlizer(weapon);
	if (slizer->m_state != 4) {
		return;
	}
	GameObject* other = p_contact->m_first->m_owner;
	if (other == weapon) {
		other = p_contact->m_second->m_owner;
	}
	DecompThiscallVoid(&other->m_vtable->m_action0x3c, other, (LegoU32) GetSlizerHitMessage(), (LegoU32) weapon);
	if (slizer->m_state != 4) {
		return;
	}
	slizer->m_bounces++;
	if (slizer->m_bounces == 0x32) {
		CallWeaponStop(weapon);
		return;
	}
	PlaySlizerSound(slizer->m_bounceSound);
}

// Body slot +0x34: 1 unless the disk is flying.
// Retail 0x0048c8f0 (inside the inventory entry at 0x0048c880). Not annotated.
LegoU32 __fastcall WeaponSlizerLifecycleIsIdle(PhysicalLifecycleState* p_body, void*, LegoU32)
{
	return AsSlizer(SlizerFromBody(p_body))->m_state != 4;
}

// Takes 0x30 spark records from the particle pool: the star texture, size
// 0.0125, colour 0xfff0e020, hidden until the trail places them.
// STUB: LEGORACERS2 0x0048c910
void __fastcall AllocateWeaponSlizerParticles(GameObject* p_weapon, void*)
{
	WeaponSlizer* slizer = AsSlizer(p_weapon);
	EffectSpriteFrame frame;
	frame.m_texture = g_slizerTextures.m_textures[0];
	frame.m_uv[0][0] = 0.0f;
	frame.m_uv[0][1] = 1.0f;
	frame.m_uv[1][0] = 1.0f;
	frame.m_uv[1][1] = 0.0f;
	for (LegoS32 index = 0; index < 0x30; index++) {
		EffectParticle* particle = (EffectParticle*) g_foyerSceneCirclePool.AllocateRecord();
		if (particle != NULL) {
			particle->m_unk0x48 = 2;
			particle->m_baseColor = g_slizerSparkColor;
			particle->m_width = 0.0125f;
			particle->m_height = 0.0125f;
			particle->m_frame = frame;
			ParticleVisible(particle) = 0;
			particle->m_duration = 1.0f;
		}
		slizer->m_particles[index] = particle;
	}
	slizer->m_particleCounter = 0;
}

// Clears every trail point's alpha and the trail head.
// FUNCTION: LEGORACERS2 0x0048c9f0
void __fastcall ResetWeaponSlizerTrail(GameObject* p_weapon, void*)
{
	WeaponSlizer* slizer = AsSlizer(p_weapon);
	for (LegoS32 index = 0; index < 0x40; index++) {
		slizer->m_trail[index].m_alpha = 0.0f;
	}
	slizer->m_trailHead = 0;
}

// Returns the spark records to the particle pool.
// FUNCTION: LEGORACERS2 0x0048ca20
void __fastcall FreeWeaponSlizerParticles(GameObject* p_weapon, void*)
{
	WeaponSlizer* slizer = AsSlizer(p_weapon);
	for (LegoS32 index = 0; index < 0x30; index++) {
		g_foyerSceneCirclePool.FreeRecord(slizer->m_particles[index]);
		slizer->m_particles[index] = NULL;
	}
}

// Adds a trail point at the disk (1.8 across its direction of travel) and
// emits the next spark just ahead of and below it; then fades and grows the
// sparks (spinning them with the disk) and fades and widens the trail.
// STUB: LEGORACERS2 0x0048ca50
void __fastcall UpdateWeaponSlizerTrail(GameObject* p_weapon, void*, LegoFloat p_elapsed)
{
	WeaponSlizer* slizer = AsSlizer(p_weapon);
	slizer->m_trailHead = (slizer->m_trailHead + 1) % 0x40;
	slizer->m_particleCounter++;
	SlizerTrailPoint* point = &slizer->m_trail[slizer->m_trailHead];
	EffectParticle* spark = slizer->m_particles[slizer->m_particleCounter % 0x30];

	Matrix3 rotation;
	rotation.FUN_004a4d30(&slizer->m_body.m_orientation.m_x);
	Vector3 up;
	up.m_x = rotation.m_values[0][1];
	up.m_y = rotation.m_values[1][1];
	up.m_z = rotation.m_values[2][1];
	if (spark != NULL) {
		Vector3 forward;
		forward.m_x = rotation.m_values[0][2];
		forward.m_y = rotation.m_values[1][2];
		forward.m_z = rotation.m_values[2][2];
		const Vector3* position = &slizer->m_body.m_position;
		ParticleVisible(spark) = 1;
		spark->m_position.m_x = position->m_x + forward.m_x;
		spark->m_position.m_y = forward.m_y + (position->m_y - 0.5f);
		spark->m_position.m_z = position->m_z + forward.m_z;
		spark->m_velocity.m_x = forward.m_x;
		spark->m_velocity.m_y = forward.m_y + 0.81525f;
		spark->m_velocity.m_z = forward.m_z;
		spark->m_time = 0.0125f;
		spark->m_duration = 1.0f;
	}
	const Vector3* velocity = &slizer->m_body.m_linearVelocity;
	Vector3 side;
	side.m_x = up.m_y * velocity->m_z - up.m_z * velocity->m_y;
	side.m_y = up.m_z * velocity->m_x - up.m_x * velocity->m_z;
	side.m_z = up.m_x * velocity->m_y - up.m_y * velocity->m_x;
	side.Normalize();
	side.m_x *= 1.8f;
	side.m_y *= 1.8f;
	side.m_z *= 1.8f;
	point->m_center = slizer->m_body.m_position;
	point->m_side = side;
	point->m_width = 1.0f;
	point->m_alpha = 1.0f;

	for (LegoS32 index = 0; index < 0x30; index++) {
		EffectParticle* particle = slizer->m_particles[index];
		if (particle == NULL) {
			continue;
		}
		particle->m_duration -= 1.5f * p_elapsed;
		if (particle->m_duration < 0.0f) {
			particle->m_duration = 0.0f;
		}
		LegoS32 level = RoundSlizerFloat(particle->m_duration * 255.0f);
		if (level < 0) {
			level = 0;
		}
		else if (level > 0xff) {
			level = 0xff;
		}
		particle->m_color = ScaleEffectColor(g_slizerSparkColor, (LegoU32) level);
		LegoFloat size = 0.8f * p_elapsed + particle->m_time;
		particle->m_time = size;
		particle->m_width = size;
		particle->m_height = size;
		LegoFloat move = p_elapsed * 4.0f;
		particle->m_position.m_x += particle->m_velocity.m_x * move;
		particle->m_position.m_y += particle->m_velocity.m_y * move;
		particle->m_position.m_z += particle->m_velocity.m_z * move;
		particle->m_rotationStep =
			RoundSlizerFloat(slizer->m_spinAngle * 0.2f * (256.0f / (3.14159274f + 3.14159274f))) & 0xff;
	}

	for (LegoS32 trail = 0; trail < 0x40; trail++) {
		SlizerTrailPoint* current = &slizer->m_trail[trail];
		current->m_alpha -= 1.0f * p_elapsed;
		if (current->m_alpha < 0.0f) {
			current->m_alpha = 0.0f;
			continue;
		}
		current->m_width -= -0.35f * p_elapsed;
		if (current->m_width < 0.0f) {
			current->m_width = 0.0f;
		}
		LegoFloat width = current->m_width;
		Vector3 across;
		across.m_x = current->m_side.m_x * width;
		across.m_y = current->m_side.m_y * width;
		across.m_z = current->m_side.m_z * width;
		current->m_left = current->m_center;
		current->m_left.m_x -= across.m_x;
		current->m_left.m_y -= across.m_y;
		current->m_left.m_z -= across.m_z;
		current->m_right = current->m_center;
		current->m_right.m_x += across.m_x;
		current->m_right.m_y += across.m_y;
		current->m_right.m_z += across.m_z;
	}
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

// Removes every sound source the slizer registered.
// FUNCTION: LEGORACERS2 0x0048d3e0
void __fastcall RemoveWeaponSlizerSounds(GameObject* p_weapon, void*)
{
	AudioService* audio = GetAudioService(1);
	DecompThiscallVoid(&audio->m_vtable->m_removeSource, audio, (LegoU32) p_weapon);
}

// Forgets the sensor's hit: no hits, zero normal, distance FLT_MAX.
// FUNCTION: LEGORACERS2 0x0048d830
void DiskSensor::ResetDiskSensorHit()
{
	Vector3 zero;
	zero.m_x = 0.0f;
	zero.m_y = 0.0f;
	zero.m_z = 0.0f;
	m_hitDistance = 3.40282347e+38f;
	m_hitNormal = zero;
	m_hitCount = 0;
}

// When the sensor hit something since it was last placed, copies the hit's
// normal and distance into p_hit (m_normal, m_penetration) and returns 1.
// STUB: LEGORACERS2 0x0048d880
LegoU32 __fastcall GetDiskSensorHit(GameObject* p_sensor, void*, CollisionContact* p_hit)
{
	DiskSensor* sensor = (DiskSensor*) p_sensor;
	if (sensor->m_hitCount == 0) {
		return 0;
	}
	p_hit->m_normal = sensor->m_hitNormal;
	p_hit->m_penetration = sensor->m_hitDistance;
	return 1;
}

// Places the sensor beam: its direction is p_up with the part along the
// horizontal side axis of p_forward removed; the sensor sits two units along
// that direction from p_position, turned so its (0, 1, 0) axis points along
// it. Clears the last hit.
// STUB: LEGORACERS2 0x0048d8d0
void __fastcall PlaceDiskSensor(
	GameObject* p_sensor,
	void*,
	const Vector3* p_position,
	const Vector3* p_up,
	const Vector3* p_forward
)
{
	DiskSensor* sensor = (DiskSensor*) p_sensor;
	Vector3 side;
	side.m_x = 0.0f - p_forward->m_z;
	side.m_y = 0.0f;
	side.m_z = p_forward->m_x - 0.0f;
	side.Normalize();
	Vector3 yAxis;
	yAxis.m_x = 0.0f;
	yAxis.m_y = 1.0f;
	yAxis.m_z = 0.0f;
	LegoFloat along = side.m_z * p_up->m_z + side.m_y * p_up->m_y + side.m_x * p_up->m_x;
	Vector3* direction = &sensor->m_direction;
	*direction = *p_up;
	direction->m_x -= side.m_x * along;
	direction->m_y -= side.m_y * along;
	direction->m_z -= along * side.m_z;
	direction->Normalize();
	Vector3* position = &sensor->m_physical.m_position;
	*position = *p_position;
	position->m_x += direction->m_x + direction->m_x;
	position->m_y += direction->m_y + direction->m_y;
	position->m_z += direction->m_z + direction->m_z;
	sensor->m_physical.m_orientation.SetQuaternionFromTwoVectors(&yAxis, direction);
	((DiskSensor*) p_sensor)->ResetDiskSensorHit();
}

// Body slot +0x2c: the integrate slot on the object.
// Retail 0x0048da20 (inside the inventory entry at 0x0048d8d0). Not annotated.
LegoU32 __fastcall WeaponSlizerLifecycleIntegrate(PhysicalLifecycleState* p_body, void*)
{
	return IntegrateWeaponSlizerMotion(SlizerFromBody(p_body), NULL);
}

// Body slot +0x30: the apply-forces slot on the object.
// Retail 0x0048da30 (inside the inventory entry at 0x0048d8d0). Not annotated.
LegoU32 __fastcall WeaponSlizerLifecycleApplyForces(PhysicalLifecycleState* p_body, void*)
{
	return ApplyWeaponSlizerForces(SlizerFromBody(p_body), NULL);
}

// GLOBAL: LEGORACERS2 0x00533bb0
extern const LegoFloat g_slizerSpinTime = 0.6f;

// GLOBAL: LEGORACERS2 0x00533bd4
extern const LegoFloat g_slizerTopSpeed = 80.0f;

// GLOBAL: LEGORACERS2 0x00533bd8
extern const LegoFloat g_slizerEndSpeed = 70.0f;

// GLOBAL: LEGORACERS2 0x00533bdc
extern const LegoFloat g_slizerFlightTime = 5.0f;
