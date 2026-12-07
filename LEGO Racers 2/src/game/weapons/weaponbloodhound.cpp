#include "audio/service/audioservice.h"
#include "frontend/preview/cardisplay.h"
#include "game/ai/aisupervisor.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameeventnames.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/race/racemanager.h"
#include "game/session/gamecontrollersession.h"
#include "game/weapons/weaponbloodhound.h"
#include "game/weapons/weaponcommon.h"
#include "game/world/checkpoints.h"
#include "physics/collision/collisionservice.h"
#include "render/core/colorbytes.h"
#include "render/core/renderer.h"
#include "scene/effects/effectsmanager.h"
#include "scene/effects/effectsystems.h"
#include "scene/objects/foyermodelrender.h"

#include <math.h>
#include <string.h>

// The model object's removal, shared with the pits (game/world/checkpoints.cpp).
void __fastcall RemoveThePits(GameObject*, void*);

// The bloodhound's routines (kind 3, PS2 WeaponBloodhound). Its constructor
// and setup are in weaponclasses.cpp; its tables come from weapontables.cpp.

extern LegoFloat g_currentSimulationStep; // 0x005790d4, gamemovement.cpp

// The turn limits per step (weaponclasses.cpp, filled by the constructor):
// 4 degrees while following the route, 8 while homing.
extern LegoFloat g_weapon0x4f0Cosine4; // 0x005737b8
extern LegoFloat g_weapon0x4f0Sine4;   // 0x005737bc
extern LegoFloat g_weapon0x4f0Cosine8; // 0x005737c0
extern LegoFloat g_weapon0x4f0Sine8;   // 0x005737c4

// The lift after launch: 4.5 upwards, slowing to nothing over 1.2 s (named
// constants in retail .rdata, defined at the end of the file).
extern const LegoFloat g_bloodhoundLiftSpeed;
extern const LegoFloat g_bloodhoundLiftTime;

// Start-up values (static initializers 0x004816b0, 0x004816e0, 0x00481710,
// 0x00481740).
// The lift speed's change per second.
// GLOBAL: LEGORACERS2 0x00573228
static LegoFloat g_bloodhoundLiftDeceleration = -(g_bloodhoundLiftSpeed / g_bloodhoundLiftTime);
// The fly loop starts fading in a second before the lift ends.
// GLOBAL: LEGORACERS2 0x00573790
static LegoFloat g_bloodhoundVolumeDelay = g_bloodhoundLiftTime - 1.0f;
// The flare's and the burst's offset from the missile, in its own axes.
// GLOBAL: LEGORACERS2 0x005736f8
static Vector3Value g_bloodhoundFlareOffset(0.0f, 0.3f, -2.2f);
// The burst colour.
// GLOBAL: LEGORACERS2 0x005737b4
static LegoU32 g_bloodhoundBurstColor = MakeColorWord(0xf8, 0x83, 0x28, 0xff);

// The flare request AddEffectFlare takes (thrustermobile.cpp has the same
// definition).
struct EffectFlareRequest {
	Vector3 m_position;   // 0x00, world position, or the offset in m_object's axes
	GameObject* m_object; // 0x0c, object the flare follows, or NULL
	LegoU32 m_color;      // 0x10, B, G, R, A
	LegoFloat m_size;     // 0x14
	LegoS32 m_kind;       // 0x18, flare texture 0..2
};

LegoS32 __fastcall AddEffectFlare(EffectFlares* p_flares, void*, const EffectFlareRequest* p_request); // 477170
                    // 477350
void* __fastcall SelectPauseTargetData(GameObject*, void*, LegoU32 p_mode); // 44a520, the racer's control edges

void __fastcall SelectBloodhoundTarget(WeaponBloodhound*, void*, LegoU32);
LegoU32 __fastcall FollowBloodhoundRoute(WeaponBloodhound*, void*);
LegoU32 __fastcall HomeBloodhound(WeaponBloodhound*, void*);

static inline EffectFlares* GetBloodhoundFlares()
{
	return ((EffectsManager*) g_gameController.m_effectsManager)->m_flares;
}

static inline void PlayBloodhoundSound(AudioSourceRecord* p_sound)
{
	DecompThiscallVoid(&p_sound->m_vtable->m_resetPlaybackState, p_sound);
}

// The explosion at the bloodhound: a fireball and sparks, scale 1.5 (retail
// calls the explosion spawner 0x004741d0 in line here).
static inline void SpawnBloodhoundExplosion(WeaponBloodhound* p_weapon)
{
	EffectExplosions* explosions = ((EffectsManager*) g_gameController.m_effectsManager)->m_explosions;
	explosions->Spawn(&p_weapon->m_physical.m_position, 1.5f, e_explosionFireball | e_explosionSparks);
}

// Sets a flare's colour to its original colour scaled by p_brightness
// (0..1): every colour byte is multiplied by the rounded brightness * 255
// and divided by 256. The original colour is the word at entry +0x14.
// STUB: LEGORACERS2 0x004773a0
void EffectFlares::SetEffectFlareBrightness(LegoS32 p_index, LegoFloat p_brightness)
{
	EffectFlares::Entry* entry = &m_entries[p_index];
	LegoU32 color;
	memcpy(&color, entry->m_unk0x14, sizeof(color));
	LegoS32 level = RoundWeaponFloat(p_brightness * 255.0f);
	((EffectParticle*) entry->m_record)->m_color = ScaleWeaponColor(color, level);
}

// Weapon slot +0x54. The meaning of the value is not established (the
// corkscrew returns 4.5).
// Retail 0x004819e0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoFloat __fastcall GetWeaponBloodhoundSlot0x54Value(GameObject*, void*)
{
	return g_bloodhoundLiftTime;
}

// Slot +0x1c: gives the model binding back, removes the model, releases the
// sounds and the burst textures.
// STUB: LEGORACERS2 0x00482100
void __fastcall RemoveWeaponBloodhound(GameObject* p_object, void*)
{
	WeaponBloodhound* weapon = (WeaponBloodhound*) p_object;
	((GameObjectModelBinding*) weapon->m_unk0x48)->ReleaseCharacterVisualModelBinding(0, 0, 1);
	DecompThiscallFunctionVoid(&RemoveThePits, weapon);
	AudioService* audio = GetAudioService(1);
	for (LegoS32 sound = 2; sound >= 0; sound--) {
		DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, weapon->m_sounds[sound]);
	}
	for (LegoS32 texture = 2; texture >= 0; texture--) {
		g_displayRenderer->ReleaseTextureResourceReference(weapon->m_burstTextures[texture], 1);
	}
}

// Weapon slot +0x58: hands the weapon to a racer (base version), puts it in
// the racer's collision group and picks the first target.
// Retail 0x00482180. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall GiveWeaponBloodhound(GameObject* p_object, void*, void* p_racer)
{
	WeaponBloodhound* weapon = (WeaponBloodhound*) p_object;
	FireWeapon(weapon, NULL, p_racer);
	weapon->m_physical.m_parentValue = weapon->m_owner->m_unk0x60;
	weapon->m_target = NULL;
	weapon->m_phase = WeaponBloodhound::e_phaseMount;
	SelectBloodhoundTarget(weapon, NULL, 1);
	weapon->m_flare = -1;
}

// Weapon slot +0x5c: shows the missile on the car with the car's velocity,
// up axis and orientation, adds its (dark) flare and starts the launch and
// flight sounds.
// Retail 0x004821d0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall FireWeaponBloodhound(GameObject* p_object, void*)
{
	WeaponBloodhound* weapon = (WeaponBloodhound*) p_object;
	// The base slot +0x5c (0x00479030) does nothing.
	GameObjectBaseNoOp(weapon, NULL);
	weapon->m_state = 4;
	ShowWeaponObject(weapon);
	ClearWeaponObjectFlag(weapon, 2);
	weapon->m_phaseTime = 0.0f;
	weapon->m_liftSpeed = 0.0f;
	weapon->m_volume = 0.0f;
	weapon->m_burstLevel = 0.0f;
	weapon->m_flicker = 0;

	PhysicalLifecycleState* car = GetObjectState(weapon->m_owner->m_mobile);
	PhysicalLifecycleState* state = &weapon->m_physical;
	state->m_linearVelocity = car->m_linearVelocity;
	const Matrix3* axes = GetStateRotation(car);
	weapon->m_up.m_x = axes->m_values[0][1];
	weapon->m_up.m_y = axes->m_values[1][1];
	weapon->m_up.m_z = axes->m_values[2][1];
	const Vector3* velocity = &state->m_linearVelocity;
	weapon->m_speed = (LegoFloat) sqrt(
		velocity->m_x * velocity->m_x + velocity->m_y * velocity->m_y + velocity->m_z * velocity->m_z
	);
	SetStateOrientation(state, GetStateOrientation(car));
	state->m_rotation.FUN_004a4d30(&state->m_orientation.m_x);
	SetStatePosition(state, GetRacerPosition(weapon->m_owner));

	EffectFlares* flares = GetBloodhoundFlares();
	EffectFlareRequest request;
	request.m_position = g_bloodhoundFlareOffset;
	request.m_object = weapon;
	request.m_color = 0xffffffff;
	request.m_size = 0.5f;
	request.m_kind = 0;
	weapon->m_flare = AddEffectFlare(flares, NULL, &request);
	if (weapon->m_flare != -1) {
		flares->SetEffectFlareBrightness(weapon->m_flare, 0.0f);
	}
	PlayBloodhoundSound(weapon->m_sounds[0]);
	PlayBloodhoundSound(weapon->m_sounds[1]);
	AudioSourceRecord* fly = weapon->m_sounds[1];
	DecompThiscallVoid(&fly->m_vtable->m_setPlaybackGains, fly, 1.0f, 1.0f);
}

// Weapon slot +0x60: hides the missile, stops the flight sound, removes the
// flare, forgets the target and returns to the base state.
// STUB: LEGORACERS2 0x00482380
void __fastcall StopWeaponBloodhound(GameObject* p_object, void*)
{
	WeaponBloodhound* weapon = (WeaponBloodhound*) p_object;
	HideWeaponObject(weapon);
	SetWeaponObjectFlag(weapon, 2);
	AudioSourceRecord* fly = weapon->m_sounds[1];
	DecompThiscallVoid(&fly->m_vtable->m_clearSourceFlag, fly);
	if (weapon->m_flare != -1) {
		(GetBloodhoundFlares())->RemoveEffectFlare(weapon->m_flare);
		weapon->m_flare = -1;
	}
	weapon->m_target = NULL;
	DecompThiscallFunctionVoid(&StopWeapon, weapon);
}

// Slot +0x18. Before firing, the owner can change the target; the result
// reports whether the weapon is still held or the target changed. Once fired
// it runs the phases (see WeaponBloodhound) and sets the flicker for the
// next draw: 0.7..1 times the fly loop gain.
// Retail 0x00482400. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 __fastcall UpdateWeaponBloodhound(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	WeaponBloodhound* weapon = (WeaponBloodhound*) p_object;
	LegoU32 running = UpdateWeapon(weapon, NULL, p_elapsed);
	if ((LegoS32) weapon->m_state < 4) {
		LegoRacer* previous = weapon->m_target;
		SelectBloodhoundTarget(weapon, NULL, 0);
		if (running == 0 && weapon->m_target == previous) {
			return 0;
		}
		return 1;
	}

	PhysicalLifecycleState* state = &weapon->m_physical;
	switch (weapon->m_phase) {
	case WeaponBloodhound::e_phaseMount: {
		PhysicalLifecycleState* car = GetObjectState(weapon->m_owner->m_mobile);
		Vector3 position = *GetStatePosition(car);
		Quaternion orientation = *GetStateOrientation(GetObjectState(weapon->m_owner->m_mobile));
		position.m_x += weapon->m_up.m_x;
		position.m_y += weapon->m_up.m_y;
		position.m_z += weapon->m_up.m_z;
		SetStatePosition(state, &position);
		SetStateOrientation(state, &orientation);
		state->m_rotation.FUN_004a4d30(&state->m_orientation.m_x);
		weapon->m_liftSpeed = g_bloodhoundLiftSpeed;
		AIObject* ai = (AIObject*) GetAISupervisorObject(
			((RaceManager*) g_gameController.m_raceManager)->m_aiSupervisor,
			NULL,
			weapon->m_owner->m_mobile
		);
		weapon->m_section = ai->m_section;
		weapon->m_record = (LegoS32) ai->m_unk0x6c;
		weapon->m_phase = WeaponBloodhound::e_phaseLift;
	}
		// Fall through.
	case WeaponBloodhound::e_phaseLift: {
		if (weapon->m_phaseTime > g_bloodhoundVolumeDelay) {
			weapon->m_volume += p_elapsed;
			if (weapon->m_volume > 1.0f) {
				weapon->m_volume = 1.0f;
			}
		}
		AudioSourceRecord* fly = weapon->m_sounds[1];
		DecompThiscallVoid(&fly->m_vtable->m_setPlaybackGains, fly, weapon->m_volume, weapon->m_volume);
		if (weapon->m_liftSpeed <= 0.0f) {
			weapon->m_liftSpeed = 0.0f;
		}
		else {
			weapon->m_liftSpeed += g_bloodhoundLiftDeceleration * p_elapsed;
		}
		SetStateOrientation(state, GetStateOrientation(GetObjectState(weapon->m_owner->m_mobile)));
		state->m_rotation.FUN_004a4d30(&state->m_orientation.m_x);
		weapon->m_phaseTime += p_elapsed;
		if (weapon->m_phaseTime > g_bloodhoundLiftTime) {
			((LegoWeapon*) weapon)->WakeWeaponCollision();
			Vector3 zero;
			zero.m_x = 0.0f;
			zero.m_y = 0.0f;
			zero.m_z = 0.0f;
			state->m_linearVelocity = zero;
			weapon->m_liftSpeed = 0.0f;
			weapon->m_phaseTime = 0.0f;
			weapon->m_phase = WeaponBloodhound::e_phaseFollowRoute;
		}
		break;
	}
	case WeaponBloodhound::e_phaseFollowRoute: {
		LegoU32 nearTarget = FollowBloodhoundRoute(weapon, NULL);
		if (weapon->m_phaseTime > 2.0f && nearTarget != 0) {
			weapon->m_phase = WeaponBloodhound::e_phaseHome;
		}
		weapon->m_phaseTime += p_elapsed;
		if (weapon->m_phaseTime > 45.0f) {
			weapon->m_phase = WeaponBloodhound::e_phaseExplode;
		}
		break;
	}
	case WeaponBloodhound::e_phaseHome:
		if (HomeBloodhound(weapon, NULL) != 0) {
			weapon->m_phase = WeaponBloodhound::e_phaseExplode;
		}
		weapon->m_phaseTime += p_elapsed;
		if (weapon->m_phaseTime > 45.0f) {
			weapon->m_phase = WeaponBloodhound::e_phaseExplode;
		}
		break;
	case WeaponBloodhound::e_phaseExplode:
		SpawnBloodhoundExplosion(weapon);
		PlayBloodhoundSound(weapon->m_sounds[2]);
		StopWeaponThroughTable(weapon);
		break;
	}

	weapon->m_flicker = 1;
	LegoFloat flicker = NextWeaponRandom(&GetGameRandomState()->m_floatStreams[1]);
	weapon->m_burstLevel = (flicker * 0.3f + 0.7f) * weapon->m_volume;
	return 1;
}

// Moves the target to the next (button 0x100) or previous place (button
// 0x80, or p_force, or no target yet) whose racer is someone else, driving
// and not shielded (LegoRacer::IsWeapon7Active). With two racers or fewer an
// existing target only changes when forced.
// STUB: LEGORACERS2 0x004827c0
void __fastcall SelectBloodhoundTarget(WeaponBloodhound* p_weapon, void*, LegoU32 p_force)
{
	GameControllerSession* session = g_gameControllerSession;
	LegoU32 force;
	if (p_weapon->m_target == NULL) {
		force = 1;
	}
	else {
		force = p_force;
		if (force == 0 && (LegoS32) session->m_unk0x18 <= 2) {
			return;
		}
	}
	const RacerControlEdges* edges = (const RacerControlEdges*) SelectPauseTargetData(p_weapon->m_owner, NULL, 0);
	LegoU32 pressed = edges->m_pressedButtons;
	LegoS32 step;
	if (force != 0 || (pressed & 0x80) != 0) {
		step = -1;
	}
	else if ((pressed & 0x100) != 0) {
		step = 1;
	}
	else {
		return;
	}

	LegoRacer* from = p_weapon->m_target != NULL ? p_weapon->m_target : p_weapon->m_owner;
	LegoS32 place = from->m_progress->m_place;
	session = g_gameControllerSession;
	LegoS32 candidates = (LegoS32) session->m_unk0x18;
	LegoS32 tries = candidates;
	for (;;) {
		LegoS32 count = (LegoS32) session->m_unk0x18;
		place += step;
		if (place < 1) {
			place = count;
		}
		else if (place > count) {
			place = 1;
		}
		tries--;
		LegoS32 index;
		LegoRacer* racer = NULL;
		for (index = 0; index < count; index++) {
			racer = (LegoRacer*) session->m_unk0x28[index];
			if (racer->m_progress->m_place == place) {
				break;
			}
		}
		if (index < count) {
			if (racer != p_weapon->m_owner && racer->m_action == 1 && racer->IsWeapon7Active() == 0) {
				p_weapon->m_target = racer;
				return;
			}
			session = g_gameControllerSession;
			candidates--;
		}
		if (candidates < 0 || tries < 0) {
			return;
		}
	}
}

// Slot +0x24 (physical +0x30 through 0x00483520): before the route phase the
// force is cleared; afterwards force and torque damp the momentum by the
// normalised step.
// FUNCTION: LEGORACERS2 0x004828f0
LegoU32 __fastcall ApplyWeaponBloodhoundForces(GameObject* p_object, void*)
{
	WeaponBloodhound* weapon = (WeaponBloodhound*) p_object;
	PhysicalLifecycleState* state = &weapon->m_physical;
	if (weapon->m_phase < WeaponBloodhound::e_phaseFollowRoute) {
		Vector3 zero;
		zero.m_x = 0.0f;
		zero.m_y = 0.0f;
		zero.m_z = 0.0f;
		state->m_force = zero;
		return 0;
	}
	LegoFloat damping = g_physicalLifecycleScaledGravity;
	state->m_torque.m_x = damping * state->m_angularMomentum.m_x;
	state->m_torque.m_y = damping * state->m_angularMomentum.m_y;
	state->m_torque.m_z = damping * state->m_angularMomentum.m_z;
	damping = g_physicalLifecycleScaledGravity;
	state->m_force.m_x = damping * state->m_linearMomentum.m_x;
	state->m_force.m_y = damping * state->m_linearMomentum.m_y;
	state->m_force.m_z = damping * state->m_linearMomentum.m_z;
	return 0;
}

// Slot +0x20 (physical +0x2c through 0x00483510): while lifting, the missile
// moves with the car plus its up axis times the lift speed, without forces
// or spin. Then the model object's own integration runs.
// STUB: LEGORACERS2 0x004829a0
LegoU32 __fastcall IntegrateWeaponBloodhoundMotion(GameObject* p_object, void*)
{
	WeaponBloodhound* weapon = (WeaponBloodhound*) p_object;
	if ((LegoS32) weapon->m_state >= 4 && weapon->m_phase == WeaponBloodhound::e_phaseLift) {
		PhysicalLifecycleState* state = &weapon->m_physical;
		LegoFloat lift = weapon->m_liftSpeed;
		state->m_linearVelocity = GetObjectState(weapon->m_owner->m_mobile)->m_linearVelocity;
		state->m_linearVelocity.m_x += lift * weapon->m_up.m_x;
		state->m_linearVelocity.m_y += lift * weapon->m_up.m_y;
		state->m_linearVelocity.m_z += lift * weapon->m_up.m_z;
		Vector3 zero;
		zero.m_x = 0.0f;
		zero.m_y = 0.0f;
		zero.m_z = 0.0f;
		state->m_force = zero;
		state->m_torque = zero;
		state->m_angularMomentum = zero;
		state->m_worldAngularVelocity = zero;
	}
	return DecompThiscallFunction(&IntegrateFoyerModelRenderMotion, weapon);
}

// Slot +0x30: once fired and lifting, draws the model, sets the flare's
// brightness and, while the fly loop is audible, lays the engine burst: a
// fan of eight triangles from a ring of radius 0.28 around the flare offset
// to a tip 3 * brightness behind it, in the model's current axes. After an
// update the triangles pick random burst textures. They are queued as sorted
// draws of kind 3 with key 100.
// STUB: LEGORACERS2 0x00482b00
void __fastcall DrawWeaponBloodhound(GameObject* p_object, void*)
{
	WeaponBloodhound* weapon = (WeaponBloodhound*) p_object;
	if ((LegoS32) weapon->m_state < 4 || weapon->m_phase <= WeaponBloodhound::e_phaseMount) {
		return;
	}
	DecompThiscallFunctionVoid(&GameObjectBaseDrawChild, weapon);
	GameObjectModelBinding* binding = (GameObjectModelBinding*) weapon->m_unk0x48;
	Vector3 origin;
	origin.m_x = binding->m_position[0];
	origin.m_y = binding->m_position[1];
	origin.m_z = binding->m_position[2];
	LegoFloat orientation[4];
	memcpy(orientation, binding->m_rotation, sizeof(orientation));
	LegoU32 color = ScaleWeaponColor(g_bloodhoundBurstColor, RoundWeaponFloat(weapon->m_burstLevel * 255.0f));
	if (weapon->m_flare != -1) {
		(GetBloodhoundFlares())->SetEffectFlareBrightness(weapon->m_flare, weapon->m_burstLevel);
	}

	if (weapon->m_volume > 0.0f) {
		LegoS32 index = 0;
		WeaponBurstTriangle* previous = &weapon->m_burst[7];
		while (index < 8) {
			WeaponBurstTriangle* triangle = &weapon->m_burst[index];
			Vector3 rim;
			rim.m_x = weapon->m_burstRing[index];
			rim.m_y = g_bloodhoundFlareOffset.m_y + weapon->m_burstRing[index + 2];
			rim.m_z = g_bloodhoundFlareOffset.m_z;
			Vector3 tip;
			tip.m_x = 0.0f;
			tip.m_y = g_bloodhoundFlareOffset.m_y;
			tip.m_z = g_bloodhoundFlareOffset.m_z - weapon->m_burstLevel * 3.0f;
			Matrix3 axes;
			axes.FUN_004a4d30(orientation);
			rim.FUN_004a4e00(&axes);
			Matrix3 tipAxes;
			tipAxes.FUN_004a4d30(orientation);
			tip.FUN_004a4e00(&tipAxes);
			triangle->m_corners[0].m_color = color;
			triangle->m_corners[1].m_color = color;
			triangle->m_corners[2].m_color = color;
			Vector3* first = (Vector3*) &triangle->m_corners[0];
			first->m_y = origin.m_y + rim.m_y;
			first->m_z = origin.m_z + rim.m_z;
			first->m_x = rim.m_x + origin.m_x;
			Vector3* last = (Vector3*) &triangle->m_corners[2];
			last->m_z = tip.m_z + origin.m_z;
			last->m_y = origin.m_y + tip.m_y;
			last->m_x = tip.m_x + origin.m_x;
			*(Vector3*) &previous->m_corners[1] = *first;
			if (weapon->m_flicker != 0) {
				LegoFloat pick = NextWeaponRandom(&GetGameRandomState()->m_floatStreams[1]) * 3.0f;
				LegoS32 texture = RoundWeaponFloat(pick);
				if (texture > 2) {
					texture = 0;
				}
				triangle->m_texture = weapon->m_burstTextures[texture];
			}
			index++;
			previous = triangle;
		}
		LegoS32 queued = 0;
		while (queued < 8) {
			QueueWeaponDraw(3, &weapon->m_burst[queued], 100);
			queued += 1;
		}
	}
	weapon->m_flicker = 0;
}

// Route phase: advances the missile's place on the AI route (towards the
// target's car when there is one), turns its up axis square to the route and
// steers at a point two units above and two units ahead of the route point.
// Returns 1 when the target's car is within 50 units. A target that has
// flag 0x80 set is dropped.
// STUB: LEGORACERS2 0x00482de0
LegoU32 __fastcall FollowBloodhoundRoute(WeaponBloodhound* p_weapon, void*)
{
	AISupervisor* supervisor = (AISupervisor*) ((RaceManager*) g_gameController.m_raceManager)->m_aiSupervisor;
	GameObject* targetCar = NULL;
	if (p_weapon->m_target != NULL) {
		if (p_weapon->m_target->m_racerFlags & 0x80) {
			p_weapon->m_target = NULL;
		}
		else {
			targetCar = p_weapon->m_target->m_mobile;
		}
	}
	PhysicalLifecycleState* state = &p_weapon->m_physical;
	Vector3 position = *GetStatePosition(state);
	Vector3 heading;
	heading.m_x = state->m_rotation.m_values[0][2];
	heading.m_y = state->m_rotation.m_values[1][2];
	heading.m_z = state->m_rotation.m_values[2][2];
	supervisor->AdvanceAIRoutePosition(
		&p_weapon->m_section,
		&p_weapon->m_record,
		&position,
		&heading,
		TRUE,
		FALSE,
		targetCar
	);
	const AIRouteRecord* record = &p_weapon->m_section->m_records[p_weapon->m_record];
	Vector3 point = record->m_position;
	Vector3 direction = record->m_direction;

	Vector3* up = &p_weapon->m_up;
	Vector3 side;
	side.m_x = direction.m_z * up->m_y - direction.m_y * up->m_z;
	side.m_y = direction.m_x * up->m_z - direction.m_z * up->m_x;
	side.m_z = direction.m_y * up->m_x - direction.m_x * up->m_y;
	side.Normalize();
	up->m_z = side.m_y * direction.m_x - direction.m_y * side.m_x;
	up->m_x = side.m_z * direction.m_y - side.m_y * direction.m_z;
	up->m_y = direction.m_z * side.m_x - side.m_z * direction.m_x;
	up->Normalize();

	Vector3 aim;
	aim.m_x = direction.m_x * 2.0f + (up->m_x * 2.0f + point.m_x);
	aim.m_y = direction.m_y * 2.0f + (up->m_y * 2.0f + point.m_y);
	aim.m_z = direction.m_z * 2.0f + (up->m_z * 2.0f + point.m_z);
	p_weapon->SteerBloodhound(&aim, 0);

	if (targetCar != NULL) {
		Vector3 offset = *GetStatePosition(GetObjectState(targetCar));
		const Vector3* current = GetStatePosition(state);
		offset.m_x -= current->m_x;
		offset.m_y -= current->m_y;
		offset.m_z -= current->m_z;
		if (offset.m_x * offset.m_x + offset.m_y * offset.m_y + offset.m_z * offset.m_z < 2500.0f) {
			return 1;
		}
	}
	return 0;
}

// Homing phase: steers (with the wider turn) at a point 1.5 above the
// target's car. Within sqrt(3) of it the missile explodes and tells the
// target "HIT BY BLOODHOUND". Returns 1 (explode) only when the target is
// gone.
// STUB: LEGORACERS2 0x00483030
LegoU32 __fastcall HomeBloodhound(WeaponBloodhound* p_weapon, void*)
{
	if (p_weapon->m_target == NULL) {
		return 1;
	}
	Vector3 aim = *GetStatePosition(GetObjectState(p_weapon->m_target->m_mobile));
	aim.m_y += 1.5f;
	p_weapon->SteerBloodhound(&aim, 1);
	Vector3 offset;
	offset.m_x = aim.m_x - p_weapon->m_physical.m_position.m_x;
	offset.m_y = aim.m_y - p_weapon->m_physical.m_position.m_y;
	offset.m_z = aim.m_z - p_weapon->m_physical.m_position.m_z;
	if (offset.m_x * offset.m_x + offset.m_y * offset.m_y + offset.m_z * offset.m_z < 3.0f) {
		// Retail passes its global 0x00576fe0; receivers compare the text.
		p_weapon->m_phase = WeaponBloodhound::e_phaseExplode;
		SendWeaponMessage(p_weapon->m_target, &g_hitByBloodhoundEventName, p_weapon);
	}
	return 0;
}

// Turns the missile towards p_aim, by at most 4 degrees per call (8 when
// p_homing), and sets its velocity along the new heading. The speed drops
// by 30 per second (down to 10) when the aim is off by more than about 45
// degrees (8 when homing) and rises by 15 per second (up to 90) when it is
// within about 32 degrees (8 when homing).
// STUB: LEGORACERS2 0x00483110
void WeaponBloodhound::SteerBloodhound(const Vector3* p_aim, LegoU32 p_homing)
{
	PhysicalLifecycleState* state = &m_physical;
	const Matrix3* axes = GetStateRotation(state);
	Vector3 forward;
	forward.m_x = axes->m_values[0][2];
	forward.m_y = axes->m_values[1][2];
	forward.m_z = axes->m_values[2][2];
	m_aim = *p_aim;
	Vector3 direction = *p_aim;
	const Vector3* position = GetStatePosition(state);
	direction.m_x -= position->m_x;
	direction.m_y -= position->m_y;
	direction.m_z -= position->m_z;
	direction.Normalize();
	LegoFloat alignment = direction.m_z * forward.m_z + direction.m_y * forward.m_y + direction.m_x * forward.m_x;

	LegoFloat cosine;
	LegoFloat sine;
	if (p_homing != 0) {
		cosine = g_weapon0x4f0Cosine8;
		sine = g_weapon0x4f0Sine8;
	}
	else {
		cosine = g_weapon0x4f0Cosine4;
		sine = g_weapon0x4f0Sine4;
	}
	if (alignment < cosine) {
		Vector3 axis;
		axis.m_z = direction.m_y * forward.m_x - direction.m_x * forward.m_y;
		axis.m_x = direction.m_z * forward.m_y - direction.m_y * forward.m_z;
		axis.m_y = forward.m_z * direction.m_x - direction.m_z * forward.m_x;
		axis.Normalize();
		Vector3 across;
		across.m_z = axis.m_x * forward.m_y - axis.m_y * forward.m_x;
		across.m_x = axis.m_y * forward.m_z - axis.m_z * forward.m_y;
		across.m_y = axis.m_z * forward.m_x - forward.m_z * axis.m_x;
		across.Normalize();
		direction.m_x = forward.m_x * cosine + across.m_x * sine;
		direction.m_y = forward.m_y * cosine + across.m_y * sine;
		direction.m_z = forward.m_z * cosine + across.m_z * sine;
	}

	Vector3 origin;
	origin.m_x = 0.0f;
	origin.m_y = 0.0f;
	origin.m_z = 0.0f;
	Vector3 up;
	up.m_x = 0.0f;
	up.m_y = 1.0f;
	up.m_z = 0.0f;
	Quaternion orientation;
	orientation.LookAt(&direction, &origin, &up, 0);
	SetStateOrientation(state, &orientation);
	state->m_rotation.FUN_004a4d30(&state->m_orientation.m_x);

	LegoFloat slowBelow = 0.7f;
	LegoFloat fastAbove = 0.85f;
	if (p_homing != 0) {
		slowBelow = 0.99f;
		fastAbove = 0.99f;
	}
	LegoFloat acceleration = g_currentSimulationStep * 15.0f;
	if (alignment < slowBelow) {
		m_speed = m_speed - (acceleration + acceleration);
		if (m_speed < 10.0f) {
			m_speed = 10.0f;
		}
	}
	else if (alignment > fastAbove) {
		m_speed = acceleration + m_speed;
		if (m_speed > 90.0f) {
			m_speed = 90.0f;
		}
	}
	LegoFloat speed = m_speed;
	state->m_linearVelocity.m_x = speed * direction.m_x;
	state->m_linearVelocity.m_y = direction.m_y * speed;
	state->m_linearVelocity.m_z = direction.m_z * speed;
}

// Physical slot +0x3c: a contact with the track object (session +0x48),
// with an object outside any collision group or with a racer's group
// (0x400 and above) explodes the missile and tells that object "HIT BY
// BLOODHOUND". Contacts with groups 1..0x3ff are ignored.
// Retail 0x00483460. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall WeaponBloodhoundLifecycleContact(
	PhysicalLifecycleState* p_state,
	void*,
	CollisionContact* p_contact,
	LegoU32
)
{
	typedef LegoU32(__fastcall * GetGroup)(GameLifecycleComponent*, void*);
	WeaponBloodhound* weapon = (WeaponBloodhound*) GetStateObject(p_state);
	GameObject* other = GetOtherContactObject(p_contact, weapon);
	if (other != (GameObject*) g_gameControllerSession->m_unk0x48) {
		GameLifecycleComponent* lifecycle = other->m_lifecycle0x54;
		const GetGroup* slot = (const GetGroup*) ((const LegoU8*) lifecycle->m_vtable + 0x04);
		if (DecompThiscall(slot, lifecycle) != 0) {
			lifecycle = other->m_lifecycle0x54;
			slot = (const GetGroup*) ((const LegoU8*) lifecycle->m_vtable + 0x04);
			if ((LegoS32) DecompThiscall(slot, lifecycle) < 0x400) {
				return;
			}
		}
	}
	// Retail passes its global 0x00576fe0; receivers compare the text.
	weapon->m_phase = WeaponBloodhound::e_phaseExplode;
	SendWeaponMessage(other, &g_hitByBloodhoundEventName, weapon);
}

// Weapon slot +0x64: the chosen target, once the weapon is fired or about to
// be, while its owner is driving.
// Retail 0x004834c0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 __fastcall GetWeaponBloodhoundTarget(GameObject* p_object, void*, LegoRacer** p_target)
{
	WeaponBloodhound* weapon = (WeaponBloodhound*) p_object;
	if (weapon->m_owner->m_action != 1) {
		return 0;
	}
	if ((LegoS32) weapon->m_state <= 2) {
		return 0;
	}
	if (weapon->m_target == NULL) {
		return 0;
	}
	*p_target = weapon->m_target;
	return 1;
}

// Physical slot +0x2c.
// Retail 0x00483510. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 __fastcall WeaponBloodhoundLifecycleIntegrate(PhysicalLifecycleState* p_state, void*)
{
	return IntegrateWeaponBloodhoundMotion(GetStateObject(p_state), NULL);
}

// Physical slot +0x30.
// Retail 0x00483520. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 __fastcall WeaponBloodhoundLifecycleApplyForces(PhysicalLifecycleState* p_state, void*)
{
	return ApplyWeaponBloodhoundForces(GetStateObject(p_state), NULL);
}

// Defined after their users so the compiler reads them from memory, as retail
// does.
// GLOBAL: LEGORACERS2 0x0053356c
extern const LegoFloat g_bloodhoundLiftTime = 1.2f;
// GLOBAL: LEGORACERS2 0x00533570
extern const LegoFloat g_bloodhoundLiftSpeed = 4.5f;
