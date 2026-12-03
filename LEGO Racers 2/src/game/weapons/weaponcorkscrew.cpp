#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "core/strings/charbuffer128.h"
#include "frontend/preview/cardisplay.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameeventnames.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/race/legocar.h"
#include "game/race/legonormalracer.h"
#include "game/race/legoracer.h"
#include "game/weapons/weaponcommon.h"
#include "game/weapons/weaponcorkscrew.h"
#include "input/controller/inputcontrollermanager.h"
#include "input/devices/inputdevice.h"
#include "input/service/inputdispatch.h"
#include "math/quaternion.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisionservice.h"
#include "render/core/renderer.h"
#include "scene/camera/controllercamera.h"
#include "scene/effects/effectexplosions.h"
#include "scene/effects/effectsmanager.h"
#include "scene/effects/skideffects.h"
#include "scene/objects/foyermodelrender.h"

#include <math.h>
#include <new.h>
#include <stdlib.h>
#include <string.h>

// The model object's removal, shared with the pits (game/world/checkpoints.cpp).
void __fastcall RemoveThePits(GameObject*, void*);

extern LegoFloat g_currentSimulationStep; // 0x005790d4, gamemovement.cpp
struct CharacterCollisionParticleManager;
void __fastcall AddCharacterCollisionParticle(
	CharacterCollisionParticleManager*,
	void*,
	const Vector3*,
	const LegoU32*,
	LegoFloat,
	LegoU32
);                                                                                                 // 470ad0
LegoS32 __fastcall GetModelPointSortKey(DisplayRenderer*, void*, const Vector3*);                  // 4bdf00
 // 4a5b90

// Retail passes the writable empty string at 0x00553888; its extent is unknown.
static LegoChar g_corkscrewEmptyName[8] = "";

void __fastcall UpdateFoyerSceneTargetOscillation(void*, void*); // 4d7460

// ---------------------------------------------------------------------------
// The spinner: a 0x90-byte GameObject of type 0xd00 (table 0x00536b2c) that
// turns its parent object about an axis. The foyer scene code already calls
// its helper at 0x004d7460 "target oscillation". Field meanings beyond the
// axis and speed are not established.
struct SceneSpinnerTemplate {
	GameObjectTemplate m_base; // 0x00
	Vector3 m_axis;            // 0x34
	LegoFloat m_speed;         // 0x40
	Vector3 m_unk0x44;         // 0x44
	LegoFloat m_unk0x50;       // 0x50
	LegoFloat m_unk0x54;       // 0x54
	LegoFloat m_unk0x58;       // 0x58
};
DECOMP_SIZE_ASSERT(SceneSpinnerTemplate, 0x5c);

struct SceneSpinner : GameObject {
	Vector3 m_axis;                   // 0x58
	LegoFloat m_speed;                // 0x64
	LegoFloat m_stepAngle;            // 0x68, written by 0x004d7460
	Quaternion m_step;                // 0x6c, the turn per step
	LegoS32 m_unk0x7c;                // 0x7c, slide direction (+1 / -1, 0 = none)
	LegoFloat m_unk0x80;              // 0x80
	Vector3 m_unk0x84;                // 0x84
};
DECOMP_SIZE_ASSERT(SceneSpinner, 0x90);

void __fastcall SceneSpinnerInitialize(GameObject*, void*);
// Retail 0x004d7680 (slot +0x18; inside the inventory entry at 0x004d7460).
// Turns the parent by the step rotation, slides it back and forth along the
// record's vector between 0 and the limit, and gives an active parent body
// the matching spin and slide velocities.
static LegoU32 __fastcall SceneSpinnerUpdate(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	typedef const Quaternion*(__fastcall * GetOrientation)(GameLifecycleComponent*, void*);
	typedef void(__fastcall * SetOrientation)(GameLifecycleComponent*, void*, const Quaternion*);
	typedef void(__fastcall * SetPosition)(GameLifecycleComponent*, void*, const Vector3*);
	typedef LegoBool32(__fastcall * IsActive)(GameLifecycleComponent*, void*, LegoU32);

	SceneSpinner* spinner = (SceneSpinner*) p_object;
	if (spinner->m_parent == NULL) {
		return 1;
	}
	GameLifecycleComponent* physical = spinner->m_parent->m_lifecycle0x54;
	if (physical == NULL) {
		return 1;
	}
	const void* const* slots = (const void* const*) physical->m_vtable;
	Quaternion orientation = *((GetOrientation) slots[0x1c / 4])(physical, NULL);
	orientation.MultiplyRight(&spinner->m_step);
	orientation.Normalize();
	((SetOrientation) slots[0x24 / 4])(physical, NULL, &orientation);

	const SceneSpinnerTemplate* settings = (const SceneSpinnerTemplate*) spinner->m_template;
	LegoS32 direction = spinner->m_unk0x7c;
	if (direction != 0) {
		LegoFloat delta = (LegoFloat) direction * settings->m_unk0x54 * p_elapsed;
		LegoFloat offset = spinner->m_unk0x80 + delta;
		spinner->m_unk0x80 = offset;
		if (offset < 0.0f || offset > settings->m_unk0x50) {
			spinner->m_unk0x7c = -direction;
			spinner->m_unk0x80 = offset - delta;
		}
		Vector3 position;
		position.m_x = spinner->m_unk0x84.m_x + spinner->m_unk0x80 * settings->m_unk0x44.m_x;
		position.m_y = spinner->m_unk0x84.m_y + spinner->m_unk0x80 * settings->m_unk0x44.m_y;
		position.m_z = spinner->m_unk0x84.m_z + spinner->m_unk0x80 * settings->m_unk0x44.m_z;
		((SetPosition) slots[0x20 / 4])(physical, NULL, &position);
	}

	GameLifecycleComponent* parentPhysical = spinner->m_parent->m_lifecycle0x54;
	if (((IsActive) ((const void* const*) parentPhysical->m_vtable)[0])(parentPhysical, NULL, 0) != FALSE) {
		Vector3* linearVelocity = (Vector3*) ((LegoU8*) physical + 0xc0);
		Vector3* angularVelocity = (Vector3*) ((LegoU8*) physical + 0xcc);
		LegoFloat spin = 3.14159265f * 2.0f * (1.0f / 60.0f) * settings->m_speed;
		*angularVelocity = settings->m_axis;
		angularVelocity->m_x *= spin;
		angularVelocity->m_y *= spin;
		angularVelocity->m_z *= spin;
		*linearVelocity = settings->m_unk0x44;
		LegoFloat slide = (LegoFloat) spinner->m_unk0x7c * settings->m_unk0x54;
		linearVelocity->m_x *= slide;
		linearVelocity->m_y *= slide;
		linearVelocity->m_z *= slide;
	}
	return 1;
}

// GLOBAL: LEGORACERS2 0x00536b2c
static const GameObjectDispatchView g_sceneSpinnerDispatch = {
	&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&SceneSpinnerInitialize,
	&GameObjectBaseTrue,
	(GameObjectDispatchView::ValueArgument) &SceneSpinnerUpdate,
	&GameObjectBaseRemove,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&GameObjectBaseDrawChild,
	&GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

// ---------------------------------------------------------------------------
// Templates. Retail fills each in a start-up initialiser.
// GLOBAL: LEGORACERS2 0x00573a80
static SceneSpinnerTemplate g_corkscrewSpinnerTemplate;
// GLOBAL: LEGORACERS2 0x00573eb8
static FoyerModelRenderTemplate g_corkscrewDrillTemplate;
// GLOBAL: LEGORACERS2 0x00576000
static FoyerModelRenderTemplate g_diskSensorTemplate;

inline void FillCorkscrewModelTemplate(
	FoyerModelRenderTemplate* p_template,
	LegoU32 p_flags,
	LegoFloat p_z,
	LegoFloat p_friction,
	const LegoChar* p_modelPath
)
{
	p_template->m_base.m_flags = p_flags;
	p_template->m_base.m_first = CharBuffer24("NoName");
	p_template->m_base.m_second = CharBuffer24(g_corkscrewEmptyName);
	p_template->m_physical.m_position.m_x = 0.0f;
	p_template->m_physical.m_position.m_y = 0.0f;
	p_template->m_physical.m_position.m_z = p_z;
	p_template->m_physical.m_orientation.m_x = 0.0f;
	p_template->m_physical.m_orientation.m_y = 0.0f;
	p_template->m_physical.m_orientation.m_z = 0.0f;
	p_template->m_physical.m_orientation.m_w = 1.0f;
	p_template->m_physical.m_contactFriction = p_friction;
	p_template->m_physical.m_contactResponse = 0.5f;
	p_template->m_physical.m_propertyIndex = 0;
	p_template->m_physical.m_mass = 1.0f;
	p_template->m_physical.m_inertia.m_x = 1.0f;
	p_template->m_physical.m_inertia.m_y = 1.0f;
	p_template->m_physical.m_inertia.m_z = 1.0f;
	CharBuffer128 path(p_modelPath);
	memcpy(p_template->m_path, path.m_data, sizeof(p_template->m_path));
	p_template->m_childFlags &= ~1;
	p_template->m_childFlags &= ~2;
	p_template->m_childFlags &= 3;
}

// Axis (0, 0, 1) and speed 600; everything else zero.
// STUB: LEGORACERS2 0x004835e0
static void InitializeCorkscrewSpinnerTemplate()
{
	g_corkscrewSpinnerTemplate.m_base.m_flags = 0;
	g_corkscrewSpinnerTemplate.m_base.m_first = CharBuffer24("NoName");
	g_corkscrewSpinnerTemplate.m_base.m_second = CharBuffer24(g_corkscrewEmptyName);
	g_corkscrewSpinnerTemplate.m_axis.m_x = 0.0f;
	g_corkscrewSpinnerTemplate.m_axis.m_y = 0.0f;
	g_corkscrewSpinnerTemplate.m_axis.m_z = 1.0f;
	g_corkscrewSpinnerTemplate.m_speed = 600.0f;
	g_corkscrewSpinnerTemplate.m_unk0x44.m_x = 0.0f;
	g_corkscrewSpinnerTemplate.m_unk0x44.m_y = 0.0f;
	g_corkscrewSpinnerTemplate.m_unk0x44.m_z = 0.0f;
	g_corkscrewSpinnerTemplate.m_unk0x50 = 0.0f;
	g_corkscrewSpinnerTemplate.m_unk0x54 = 0.0f;
	g_corkscrewSpinnerTemplate.m_unk0x58 = 0.0f;
}

// STUB: LEGORACERS2 0x004836e0
static void InitializeCorkscrewDrillTemplate()
{
	FillCorkscrewModelTemplate(
		&g_corkscrewDrillTemplate,
		0,
		2.67f,
		0.0f,
		"game data\\common\\weapons\\corkscrew\\models\\corkscrew_drill.md2"
	);
}

// Weapon slot +0x54. Retail loads 0 from 0x00533660 and adds 4.5 from
// 0x0053365c. The meaning of the value is not established (the bloodhound
// returns 1.2).
// Retail 0x00483ad0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoFloat __fastcall GetWeaponCorkscrewSlot0x54Value(GameObject*, void*)
{
	return 0.0f + 4.5f;
}


// Slot +0x00 (scalar deleting destructor).
// FUNCTION: LEGORACERS2 0x00483ae0
GameObject* __fastcall DestroyWeaponCorkscrew(GameObject* p_weapon, void*, LegoU32 p_flags)
{
	((WeaponCorkscrew*) p_weapon)->Destruct();
	if (p_flags & 1) {
		FreeHeapMemory(p_weapon);
	}
	return p_weapon;
}

// Puts the class tables back and runs the model object's destructor. The
// child objects are destroyed by RemoveWeaponCorkscrew, not here.
// FUNCTION: LEGORACERS2 0x00483b00
void WeaponCorkscrew::Destruct()
{
	SetWeaponTables(this, &g_weaponCorkscrewObjectDispatch, &g_weaponCorkscrewLifecycleDispatch);
	((FoyerModelRenderObject*) this)->Destruct();
}

void __fastcall UpdateCorkscrewFurrow(WeaponCorkscrew*, void*, const Vector3*, LegoU32);
void __fastcall EndCorkscrewFurrow(WeaponCorkscrew*, void*);
void __fastcall UpdateCorkscrewTrail(WeaponCorkscrew*, void*);
void __fastcall PlaceDiskSensor(GameObject*, void*, const Vector3*, const Vector3*, const Vector3*);
LegoU32 __fastcall GetDiskSensorHit(GameObject*, void*, CollisionContact*);

inline void PlayCorkscrewSound(AudioSourceRecord* p_sound)
{
	DecompThiscallVoid(&p_sound->m_vtable->m_resetPlaybackState, p_sound);
}

inline void StopCorkscrewSound(AudioSourceRecord* p_sound)
{
	DecompThiscallVoid(&p_sound->m_vtable->m_clearSourceFlag, p_sound);
}

// The explosion (retail writes these calls in line): a ring in the trail and
// flash colours and a fireball at the corkscrew and, after a contact on a
// renderer of detail 4 or more, boulders thrown from one unit higher.
static inline void SpawnCorkscrewExplosion(WeaponCorkscrew* p_weapon)
{
	const Vector3* position = &p_weapon->m_physical.m_position;
	EffectExplosions* explosions = ((EffectsManager*) g_gameController.m_effectsManager)->m_explosions;
	explosions->AddRing(position, 1.0f, 15.0f, 2.65f, 0.0f, p_weapon->m_trailColor, p_weapon->m_flashColor, NULL);
	explosions->AddFireball(position, 1.0f);
	if (p_weapon->m_exploded != 0 && g_displayRenderer->m_unk0x4d0 >= 4) {
		Vector3 above;
		above.m_x = position->m_x;
		above.m_y = position->m_y + 1.0f;
		above.m_z = position->m_z;
		explosions->Spawn(&above, 1.0f, e_explosionBoulders);
	}
}

// Slot +0x1c: removes the children and the collision, releases the trail
// textures, destroys the sensor, spinner and drill and releases the sounds.
// The pointers are left in place, as in retail.
// STUB: LEGORACERS2 0x004845b0
void __fastcall RemoveWeaponCorkscrew(GameObject* p_object, void*)
{
	WeaponCorkscrew* weapon = (WeaponCorkscrew*) p_object;
	DetachCollisionProxy(weapon->m_physical.m_base.m_collisionProxy);
	DetachCollisionProxy(weapon->m_sensor->m_physical.m_base.m_collisionProxy);
	DecompThiscallVoid(&weapon->m_spinner->m_vtable->m_remove, weapon->m_spinner);
	DecompThiscallVoid(&weapon->m_drill->m_vtable->m_remove, weapon->m_drill);
	DecompThiscallVoid(&weapon->m_sensor->m_vtable->m_remove, weapon->m_sensor);
	DecompThiscallFunctionVoid(&RemoveThePits, weapon);
	for (LegoS32 texture = 3; texture >= 0; texture--) {
		g_displayRenderer->ReleaseTextureResourceReference(weapon->m_trailTextures[texture], 1);
	}
	if (weapon->m_sensor != NULL) {
		DecompThiscall(&weapon->m_sensor->m_vtable->m_destroy, weapon->m_sensor, 1);
	}
	if (weapon->m_spinner != NULL) {
		DecompThiscall(&weapon->m_spinner->m_vtable->m_destroy, weapon->m_spinner, 1);
	}
	if (weapon->m_drill != NULL) {
		DecompThiscall(&weapon->m_drill->m_vtable->m_destroy, weapon->m_drill, 1);
	}
	AudioService* audio = GetAudioService(1);
	for (LegoS32 sound = 3; sound >= 0; sound--) {
		DecompThiscallVoid(&audio->m_vtable->m_releaseSource, audio, weapon->m_sounds[sound]);
	}
}

// Weapon slot +0x58: hands the weapon to a racer (base version), puts it in
// the racer's collision group, removes all collision and sets the colours.
// Retail 0x004846c0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall GiveWeaponCorkscrew(GameObject* p_object, void*, void* p_racer)
{
	WeaponCorkscrew* weapon = (WeaponCorkscrew*) p_object;
	FireWeapon(weapon, NULL, p_racer);
	weapon->m_physical.m_parentValue = weapon->m_owner->m_unk0x60;
	DetachCollisionProxy(weapon->m_physical.m_base.m_collisionProxy);
	DetachCollisionProxy(GetObjectState(weapon->m_drill)->m_base.m_collisionProxy);
	DetachCollisionProxy(weapon->m_sensor->m_physical.m_base.m_collisionProxy);
	weapon->m_trailColor = 0x8080ffff;
	weapon->m_flashColor = 0x8010ffff;
	weapon->m_phase = WeaponCorkscrew::e_phaseIdle;
}

// Weapon slot +0x5c: launches the corkscrew. It shows itself and the drill,
// takes the racer's axes (up, and forward times 1500 as its thrust) and the
// car's momentum, turns collision on and starts the launch and flight sounds.
// Retail scales the car's own velocity by the corkscrew's mass in place
// before copying it; that is kept.
// Retail 0x00484750. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall FireWeaponCorkscrew(GameObject* p_object, void*)
{
	WeaponCorkscrew* weapon = (WeaponCorkscrew*) p_object;
	weapon->m_state = 4;
	weapon->m_flightTime = 0.0f;
	weapon->m_speed = 50.0f;
	weapon->m_phase = WeaponCorkscrew::e_phaseLaunch;
	ShowWeaponObject(weapon);
	ClearWeaponObjectFlag(weapon, 2);
	ShowWeaponObject(weapon->m_drill);
	ClearWeaponObjectFlag(weapon->m_drill, 2);
	ClearWeaponObjectFlag(weapon->m_sensor, 2);
	ClearWeaponObjectFlag(weapon->m_sensor, 4);
	weapon->m_launchOffset.m_z = 0.0f;
	weapon->m_launchOffset.m_x = 0.0f;
	weapon->m_launchOffset.m_y = 2.0f;

	Matrix3 axes;
	axes.FUN_004a4d30(&GetRacerOrientation(weapon->m_owner)->m_x);
	weapon->m_up.m_x = axes.m_values[0][1];
	weapon->m_up.m_y = axes.m_values[1][1];
	weapon->m_up.m_z = axes.m_values[2][1];
	weapon->m_thrust.m_x = axes.m_values[0][2];
	weapon->m_thrust.m_y = axes.m_values[1][2];
	weapon->m_thrust.m_z = axes.m_values[2][2];
	weapon->m_thrust.m_x *= 1500.0f;
	weapon->m_thrust.m_y *= 1500.0f;
	weapon->m_thrust.m_z *= 1500.0f;

	LegoFloat mass = weapon->m_physical.m_mass;
	Vector3* carVelocity = &GetObjectState(weapon->m_owner->m_mobile)->m_linearVelocity;
	carVelocity->m_x *= mass;
	carVelocity->m_y *= mass;
	carVelocity->m_z *= mass;
	weapon->m_physical.m_linearMomentum = *carVelocity;

	AttachCollisionProxy(weapon->m_physical.m_base.m_collisionProxy);
	AttachCollisionProxy(weapon->m_sensor->m_physical.m_base.m_collisionProxy);
	weapon->m_unk0x1f0 = 0;
	weapon->m_surfaceUp = weapon->m_up;
	PlayCorkscrewSound(weapon->m_sounds[0]);
	PlayCorkscrewSound(weapon->m_sounds[1]);
	AudioSourceRecord* fly = weapon->m_sounds[1];
	DecompThiscallVoid(&fly->m_vtable->m_setPlaybackGains, fly, 0.0f, 0.0f);
	weapon->m_trailFrame = 0;
	weapon->m_buttonReleased = 0;
}

// Weapon slot +0x60: hides the corkscrew, drill and sensor, removes their
// collision, returns to the base state and stops the flight and drill sounds.
// STUB: LEGORACERS2 0x00484960
void __fastcall StopWeaponCorkscrew(GameObject* p_object, void*)
{
	WeaponCorkscrew* weapon = (WeaponCorkscrew*) p_object;
	DetachCollisionProxy(weapon->m_physical.m_base.m_collisionProxy);
	DetachCollisionProxy(weapon->m_sensor->m_physical.m_base.m_collisionProxy);
	HideWeaponObject(weapon);
	SetWeaponObjectFlag(weapon, 2);
	HideWeaponObject(weapon->m_drill);
	SetWeaponObjectFlag(weapon->m_drill, 2);
	HideWeaponObject(weapon->m_sensor);
	SetWeaponObjectFlag(weapon->m_sensor, 2);
	StopWeapon(weapon, NULL);
	StopCorkscrewSound(weapon->m_sounds[1]);
	StopCorkscrewSound(weapon->m_sounds[3]);
	weapon->m_phase = WeaponCorkscrew::e_phaseIdle;
}

// The racer's force-feedback device, as LegoRacer::Initialize finds it.
static inline InputDeviceRecord* FindCorkscrewRumbleDevice(LegoRacer* p_racer)
{
	if (p_racer->m_control != 1) {
		return NULL;
	}
	InputController* controller = g_inputControllerManager->FindOrCreateController((LegoU32) p_racer, 0, FALSE, TRUE);
	if (controller == NULL) {
		return NULL;
	}
	InputDeviceRecord* device = controller->GetControllerInputDevice();
	if (device == NULL) {
		return NULL;
	}
	return DecompThiscall(&device->m_vtable->isActive, device) ? device : NULL;
}

static inline void SetCorkscrewRumble(InputDeviceRecord* p_device, LegoFloat p_strength)
{
	typedef void(__fastcall * SetRumble)(InputDeviceRecord*, void*, LegoFloat);
	DecompThiscallVoid((const SetRumble*) &p_device->m_vtable->VTable0x34, p_device, p_strength);
}

// Slot +0x18. The flight sound fades in over the first half second. Phase 1
// takes the racer's orientation, phase 2 keeps the corkscrew at the racer
// (the launch offset rising by 0.1 a frame) until half a second has passed
// and then launches it, and phase 3 turns it to the surface, lets a held fire
// button carry the racer along behind it, explodes it after five seconds or
// on contact and slows it from 50 to 40 over four seconds.
// Retail 0x00484a60. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 __fastcall UpdateWeaponCorkscrew(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	WeaponCorkscrew* weapon = (WeaponCorkscrew*) p_object;
	LegoU32 result = UpdateWeapon(weapon, NULL, p_elapsed);
	((LegoRacer*) (weapon->m_owner))->GetCharacterControllerInput(0);
	InputDeviceRecord* rumble = FindCorkscrewRumbleDevice(weapon->m_owner);

	AudioSourceRecord* fly = weapon->m_sounds[1];
	weapon->m_flightTime += p_elapsed;
	if (weapon->m_flightTime <= 0.5f) {
		LegoFloat gain = weapon->m_flightTime + 0.5f;
		DecompThiscallVoid(&fly->m_vtable->m_setPlaybackGains, fly, gain, gain);
		fly = weapon->m_sounds[1];
		DecompThiscallVoid(&fly->m_vtable->m_setMaximumGain, fly, 1.5f - weapon->m_flightTime);
	}
	else {
		DecompThiscallVoid(&fly->m_vtable->m_setPlaybackGains, fly, 1.0f, 1.0f);
		fly = weapon->m_sounds[1];
		DecompThiscallVoid(&fly->m_vtable->m_setMaximumGain, fly, 1.0f);
	}

	PhysicalLifecycleState* state = &weapon->m_physical;
	switch (weapon->m_phase) {
	case WeaponCorkscrew::e_phaseLaunch:
		SetStateOrientation(state, GetRacerOrientation(weapon->m_owner));
		weapon->m_phase = WeaponCorkscrew::e_phaseRiseUp;
		if (rumble != NULL) {
			SetCorkscrewRumble(rumble, 1.0f);
		}
		weapon->m_sensor->m_physical.m_parentValue = weapon->m_owner->m_unk0x60;
		// Fall through.
	case WeaponCorkscrew::e_phaseRiseUp: {
		// Retail writes the position field directly, not through the slot.
		Vector3* position = &state->m_position;
		*position = weapon->m_launchOffset;
		Matrix3 racerAxes;
		racerAxes.FUN_004a4d30(&GetRacerOrientation(weapon->m_owner)->m_x);
		position->FUN_004a4e00(&racerAxes);
		const Vector3* racerPosition = GetRacerPosition(weapon->m_owner);
		position->m_x += racerPosition->m_x;
		position->m_y = racerPosition->m_y + position->m_y;
		position->m_z = racerPosition->m_z + position->m_z;
		weapon->m_launchOffset.m_y += 0.1f;
		if (weapon->m_flightTime < 0.5f) {
			return 1;
		}
		if (rumble != NULL) {
			SetCorkscrewRumble(rumble, 0.5f);
		}
		state->m_linearMomentum.m_x += p_elapsed * weapon->m_thrust.m_x;
		state->m_linearMomentum.m_y += p_elapsed * weapon->m_thrust.m_y;
		state->m_linearMomentum.m_z += p_elapsed * weapon->m_thrust.m_z;
		LegoFloat inverseMass = state->m_inverseMass;
		state->m_linearVelocity.m_x = inverseMass * state->m_linearMomentum.m_x;
		state->m_linearVelocity.m_y = inverseMass * state->m_linearMomentum.m_y;
		state->m_linearVelocity.m_z = inverseMass * state->m_linearMomentum.m_z;
		weapon->m_phase = WeaponCorkscrew::e_phaseDrilling;
		weapon->m_targetVelocity = state->m_linearVelocity;
		weapon->m_exploded = 0;
		Vector3 ahead;
		ahead.m_x = p_elapsed * state->m_linearVelocity.m_x + position->m_x;
		ahead.m_y = p_elapsed * state->m_linearVelocity.m_y + position->m_y;
		ahead.m_z = p_elapsed * state->m_linearVelocity.m_z + position->m_z;
		PlaceDiskSensor(weapon->m_sensor, NULL, &ahead, &weapon->m_up, &state->m_linearVelocity);
	}
		// Fall through.
	case WeaponCorkscrew::e_phaseDrilling: {
		const LegoU8* controls = (const LegoU8*) ((LegoRacer*) (weapon->m_owner))->GetCharacterControllerInput(0);
		LegoU32 buttons = ((LegoU32) controls[0] << 8) | controls[1];

		// Turn the up vector towards the surface, keep it in the corkscrew's
		// own y-z plane and rebuild the orientation from it.
		Vector3* up = &weapon->m_up;
		up->m_x += (weapon->m_surfaceUp.m_x - up->m_x) * p_elapsed * 10.0f;
		up->m_y += (weapon->m_surfaceUp.m_y - up->m_y) * p_elapsed * 10.0f;
		up->m_z += (weapon->m_surfaceUp.m_z - up->m_z) * p_elapsed * 10.0f;
		up->Normalize();
		Matrix3 axes = *GetStateRotation(state);
		up->FUN_004a4e50(&axes);
		up->m_x = 0.0f;
		up->FUN_004a4e00(&axes);
		up->Normalize();
		Vector3 forward;
		forward.m_x = axes.m_values[0][2];
		forward.m_y = axes.m_values[1][2];
		forward.m_z = axes.m_values[2][2];
		Vector3 side;
		side.m_x = forward.m_z * up->m_y - forward.m_y * up->m_z;
		side.m_y = forward.m_x * up->m_z - forward.m_z * up->m_x;
		side.m_z = forward.m_y * up->m_x - forward.m_x * up->m_y;
		side.Normalize();
		Matrix3 turned;
		turned.m_values[0][0] = side.m_x;
		turned.m_values[1][0] = side.m_y;
		turned.m_values[2][0] = side.m_z;
		turned.m_values[0][1] = up->m_x;
		turned.m_values[1][1] = up->m_y;
		turned.m_values[2][1] = up->m_z;
		turned.m_values[0][2] = side.m_y * up->m_z - side.m_z * up->m_y;
		turned.m_values[1][2] = side.m_z * up->m_x - side.m_x * up->m_z;
		turned.m_values[2][2] = side.m_x * up->m_y - side.m_y * up->m_x;
		Quaternion orientation;
		orientation.FromMatrix(&turned);
		SetStateOrientation(state, &orientation);

		if (buttons & 8) {
			// Holding fire carries the racer two units behind the corkscrew.
			if (weapon->m_flightTime > 0.6 && weapon->m_buttonReleased == 0) {
				Quaternion carried = *GetStateOrientation(state);
				Vector3 behind;
				behind.m_x = 0.0f;
				behind.m_y = 0.0f;
				behind.m_z = -2.0f;
				behind.FUN_004a4e00(&axes);
				const Vector3* position = GetStatePosition(state);
				behind.m_x += position->m_x;
				behind.m_y += position->m_y;
				behind.m_z += position->m_z;
				const LegoRacerDispatch* racer = GetWeaponRacerDispatch(weapon->m_owner);
				DecompThiscallVoid(&racer->m_setPosition, weapon->m_owner, &behind, 0);
				racer = GetWeaponRacerDispatch(weapon->m_owner);
				DecompThiscallVoid(&racer->m_setOrientation, weapon->m_owner, &carried, 0);
			}
		}
		else {
			weapon->m_buttonReleased = 1;
			if (weapon->m_owner->m_action == 1) {
				LegoCar* car = (LegoCar*) ((LegoNormalRacer*) weapon->m_owner)->m_car;
				car->m_bumpTime = 0.5f;
			}
		}

		if (weapon->m_flightTime > 5.0f || weapon->m_exploded != 0) {
			EndCorkscrewFurrow(weapon, NULL);
			StopWeaponThroughTable(weapon);
			SpawnCorkscrewExplosion(weapon);
			PlayCorkscrewSound(weapon->m_sounds[2]);
		}
		LegoFloat slowdown = weapon->m_flightTime < 4.0f ? weapon->m_flightTime : 4.0f;
		weapon->m_speed = 50.0f - slowdown * 2.5f;
		UpdateCorkscrewTrail(weapon, NULL);
		return 1;
	}
	}
	return result;
}

// Slot +0x30: the model, then while drilling the eight trail quads as sorted
// draws of kind 3, keyed by their first corner.
// STUB: LEGORACERS2 0x00485110
void __fastcall DrawWeaponCorkscrew(GameObject* p_object, void*)
{
	WeaponCorkscrew* weapon = (WeaponCorkscrew*) p_object;
	GameObjectBaseDrawChild(weapon, NULL);
	if (weapon->m_phase != WeaponCorkscrew::e_phaseDrilling) {
		return;
	}
	for (LegoS32 index = 0; index < 8; index++) {
		ExplosionQuad* quad = &weapon->m_trail[index];
		LegoS32 key = GetModelPointSortKey(g_displayRenderer, NULL, (const Vector3*) &quad->m_corners[0]);
		QueueWeaponDraw(3, quad, key);
	}
}

// Draws the furrow the drill leaves: a new furrow (width 1.5, colour bytes
// 10 10 10 20) or the next piece of the current one (the same colour when
// p_faint, else 80 80 80 ff). Either way the drill sound plays.
// STUB: LEGORACERS2 0x00485160
void __fastcall UpdateCorkscrewFurrow(WeaponCorkscrew* p_weapon, void*, const Vector3* p_position, LegoU32 p_faint)
{
	Vector3 position = *p_position;
	EffectSkidmarks* furrows = ((EffectsManager*) g_gameController.m_effectsManager)->m_furrows;
	LegoU32 color;
	if (p_weapon->m_skidMark == -1) {
		color = 0x20101010;
		p_weapon->m_skidMark = furrows->StartSkidmark(1.5f, &position, &p_weapon->m_skidNormal, &color);
	}
	else {
		color = p_faint != 0 ? 0x20101010 : 0xff808080;
		furrows->ContinueSkidmark(p_weapon->m_skidMark, &position, &p_weapon->m_skidNormal, &color);
	}
	PlayCorkscrewSound(p_weapon->m_sounds[3]);
}

// FUNCTION: LEGORACERS2 0x00485240
void __fastcall EndCorkscrewFurrow(WeaponCorkscrew* p_weapon, void*)
{
	if (p_weapon->m_skidMark == -1) {
		return;
	}
	(((EffectsManager*) g_gameController.m_effectsManager)->m_furrows)->EndSkidmark(&p_weapon->m_skidMark);
	StopCorkscrewSound(p_weapon->m_sounds[3]);
}

// Resets the eight trail quads at +0x22c: first trail texture, white corners,
// v running from 1 at the first two corners to 0 at the last two.
// STUB: LEGORACERS2 0x00485270
void __fastcall ResetCorkscrewTrail(GameObject* p_weapon, void*)
{
	LegoS32 texture = WeaponField<LegoS32>(p_weapon, 0x218);
	ExplosionQuad* quad = &WeaponField<ExplosionQuad>(p_weapon, 0x22c);
	for (LegoS32 index = 0; index < 8; index++, quad++) {
		quad->m_unk0x04 = 2;
		quad->m_texture = texture;
		quad->m_corners[0].m_u = 0.0f;
		quad->m_corners[1].m_u = 1.0f;
		quad->m_corners[2].m_u = 0.0f;
		quad->m_corners[3].m_u = 1.0f;
		quad->m_corners[0].m_v = 1.0f;
		quad->m_corners[1].m_v = 1.0f;
		quad->m_corners[2].m_v = 0.0f;
		quad->m_corners[3].m_v = 0.0f;
		quad->m_corners[0].m_color = 0xffffffff;
		quad->m_corners[1].m_color = 0xffffffff;
		quad->m_corners[2].m_color = 0xffffffff;
		quad->m_corners[3].m_color = 0xffffffff;
	}
}

// Lays the eight trail quads behind the corkscrew in its own axes: squares
// of half size 0.75 shrinking by 0.09 each, starting two units behind and
// spaced by a random 16..47 / 256. All use the texture of the current frame,
// which advances 0..7 (two frames per texture).
// One trail corner: (p_x, p_y, p_depth) in the drill's axes, moved to its
// position.
static inline void SetCorkscrewTrailCorner(
	WeaponCorkscrew* p_weapon,
	ExplosionQuadCorner* p_corner,
	const Matrix3* p_axes,
	LegoFloat p_x,
	LegoFloat p_y,
	LegoFloat p_depth
)
{
	Vector3 point;
	point.m_x = p_x;
	point.m_y = p_y;
	point.m_z = p_depth;
	point.FUN_004a4e00(p_axes);
	point.m_x = point.m_x + p_weapon->m_physical.m_position.m_x;
	point.m_y = point.m_y + p_weapon->m_physical.m_position.m_y;
	point.m_z = point.m_z + p_weapon->m_physical.m_position.m_z;
	*(Vector3*) p_corner = point;
}

// STUB: LEGORACERS2 0x004852e0
void __fastcall UpdateCorkscrewTrail(WeaponCorkscrew* p_weapon, void*)
{
	Matrix3 axes = *GetStateRotation(&p_weapon->m_physical);
	LegoS32 random = rand();
	LegoFloat depth = -2.0f;
	LegoFloat half = 0.75f;
	LegoFloat spacing = (LegoFloat) ((random & 0x1f) + 0x10) * (1.0f / 256.0f);
	for (LegoS32 index = 0; index < 8; index++) {
		ExplosionQuad* quad = &p_weapon->m_trail[index];
		quad->m_texture = p_weapon->m_trailTextures[p_weapon->m_trailFrame >> 1];
		LegoFloat negativeHalf = -half;
		SetCorkscrewTrailCorner(p_weapon, &quad->m_corners[0], &axes, negativeHalf, half, depth);
		SetCorkscrewTrailCorner(p_weapon, &quad->m_corners[1], &axes, half, half, depth);
		SetCorkscrewTrailCorner(p_weapon, &quad->m_corners[2], &axes, negativeHalf, negativeHalf, depth);
		SetCorkscrewTrailCorner(p_weapon, &quad->m_corners[3], &axes, half, negativeHalf, depth);
		depth -= spacing;
		half -= 0.09f;
	}
	p_weapon->m_trailFrame++;
	if (p_weapon->m_trailFrame == 8) {
		p_weapon->m_trailFrame = 0;
	}
}

// Slot +0x24 (physical +0x30 through 0x004859f0): while drilling, clears the
// forces and spin. If the sensor found a surface, the corkscrew is steered
// towards a point 1.2 units above it at its current speed and the furrow is
// drawn where the sensor's beam meets it; otherwise the furrow ends, the
// corkscrew keeps its velocity and is marked to explode.
// Retail 0x00485520. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 __fastcall ApplyWeaponCorkscrewForces(GameObject* p_object, void*)
{
	WeaponCorkscrew* weapon = (WeaponCorkscrew*) p_object;
	if (weapon->m_phase != WeaponCorkscrew::e_phaseDrilling) {
		return 0;
	}
	PhysicalLifecycleState* state = &weapon->m_physical;
	Vector3 zero;
	zero.m_x = 0.0f;
	zero.m_y = 0.0f;
	zero.m_z = 0.0f;
	state->m_torque = zero;
	state->m_worldAngularVelocity = zero;
	state->m_angularMomentum = zero;
	state->m_force = zero;

	CollisionContact hit;
	DiskSensor* sensor = weapon->m_sensor;
	if (GetDiskSensorHit(sensor, NULL, &hit) == 0) {
		EndCorkscrewFurrow(weapon, NULL);
		weapon->m_exploded = 1;
		weapon->m_targetVelocity = state->m_linearVelocity;
		return 0;
	}
	weapon->m_surfaceUp = hit.m_normal;
	LegoFloat clearance = hit.m_penetration - 1.2f;
	Vector3 target = *GetStatePosition(&sensor->m_physical);
	target.m_x += -clearance * sensor->m_direction.m_x;
	target.m_y += -clearance * sensor->m_direction.m_y;
	target.m_z += -clearance * sensor->m_direction.m_z;
	target.m_x -= state->m_position.m_x;
	target.m_y -= state->m_position.m_y;
	target.m_z -= state->m_position.m_z;
	target.Normalize();
	weapon->m_targetVelocity.m_x = weapon->m_speed * target.m_x;
	weapon->m_targetVelocity.m_y = target.m_y * weapon->m_speed;
	weapon->m_targetVelocity.m_z = target.m_z * weapon->m_speed;

	Vector3 contact = *GetStatePosition(&sensor->m_physical);
	contact.m_x += -hit.m_penetration * sensor->m_direction.m_x;
	contact.m_y += -hit.m_penetration * sensor->m_direction.m_y;
	contact.m_z += -hit.m_penetration * sensor->m_direction.m_z;
	weapon->m_skidNormal = weapon->m_surfaceUp;
	UpdateCorkscrewFurrow(weapon, NULL, &contact, 0);
	return 0;
}

// Slot +0x20 (physical +0x2c through 0x004859e0): while drilling, moves the
// velocity a tenth of the way per 1/100 s step towards the target velocity,
// moves the corkscrew, drops a dust puff half a unit below it and places the
// sensor one step ahead.
// Retail 0x004857b0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 __fastcall IntegrateWeaponCorkscrewMotion(GameObject* p_object, void*)
{
	WeaponCorkscrew* weapon = (WeaponCorkscrew*) p_object;
	if (weapon->m_phase != WeaponCorkscrew::e_phaseDrilling) {
		return 0;
	}
	// Retail draws this from the first float stream (0 while the random state
	// is off) and passes it to the dust puff, which ignores that argument.
	GameRandomState* random = GetGameRandomState();
	LegoFloat jitter = random->m_unk0x48 == 0 ? 0.0f : NextWeaponRandom(&random->m_floatStreams[0]) * 0.5f;

	PhysicalLifecycleState* state = &weapon->m_physical;
	Vector3* velocity = &state->m_linearVelocity;
	Vector3 change;
	change.m_x = weapon->m_targetVelocity.m_x - velocity->m_x;
	change.m_y = weapon->m_targetVelocity.m_y - velocity->m_y;
	change.m_z = weapon->m_targetVelocity.m_z - velocity->m_z;
	LegoFloat rate = g_currentSimulationStep * 10.0f;
	velocity->m_x += rate * change.m_x;
	velocity->m_y += change.m_y * rate;
	velocity->m_z += change.m_z * rate;
	Vector3* position = &state->m_position;
	LegoFloat step = g_currentSimulationStep;
	position->m_x += step * velocity->m_x;
	position->m_y += step * velocity->m_y;
	position->m_z += step * velocity->m_z;
	state->m_linearMomentum = *velocity;

	Vector3 puff = *position;
	puff.m_y -= 0.5f;
	LegoU32 color = 0x80808080;
	union {
		LegoFloat m_value;
		LegoU32 m_bits;
	} unused;
	unused.m_value = jitter + 0.5f;
	AddCharacterCollisionParticle(
		(CharacterCollisionParticleManager*) ((EffectsManager*) g_gameController.m_effectsManager)->m_dustPuffs,
		NULL,
		&puff,
		&color,
		0.5f,
		unused.m_bits
	);

	step = g_currentSimulationStep;
	Vector3 ahead;
	ahead.m_x = step * velocity->m_x + position->m_x;
	ahead.m_y = step * velocity->m_y + position->m_y;
	ahead.m_z = step * velocity->m_z + position->m_z;
	PlaceDiskSensor(weapon->m_sensor, NULL, &ahead, &weapon->m_up, velocity);
	return 1;
}

// Physical slot +0x3c: any reported contact marks the corkscrew to explode.
// Retail 0x00485980. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall WeaponCorkscrewLifecycleContact(PhysicalLifecycleState* p_state, void*, LegoU32, LegoU32)
{
	((WeaponCorkscrew*) GetStateObject(p_state))->m_exploded = 1;
}

// Physical slot +0x34: tells the other object "HIT BY CORK SCREW"; the
// contact is ignored (1) only against an active object whose state flag 0 is
// clear.
// Retail 0x00485990. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 __fastcall WeaponCorkscrewLifecycleCollide(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact)
{
	// Retail passes its global 0x00576fc8; receivers compare the text.
	GameObject* weapon = GetStateObject(p_state);
	GameObject* other = GetOtherContactObject(p_contact, weapon);
	SendWeaponMessage(other, &g_hitByCorkScrewEventName, weapon);
	GameLifecycleComponent* lifecycle = other->m_lifecycle0x54;
	if (DecompThiscall(&lifecycle->m_vtable->m_isActive, lifecycle, 0) == 0) {
		return 0;
	}
	return ~other->m_lifecycle0x54->m_stateFlags & 1;
}

// Physical slot +0x2c.
// Retail 0x004859e0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 __fastcall WeaponCorkscrewLifecycleIntegrate(PhysicalLifecycleState* p_state, void*)
{
	return IntegrateWeaponCorkscrewMotion(GetStateObject(p_state), NULL);
}

// Physical slot +0x30.
// Retail 0x004859f0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 __fastcall WeaponCorkscrewLifecycleApplyForces(PhysicalLifecycleState* p_state, void*)
{
	return ApplyWeaponCorkscrewForces(GetStateObject(p_state), NULL);
}

// Physical slot +0x48.
// Retail 0x00485a00. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
GameObject* __fastcall WeaponCorkscrewLifecycleDestroy(PhysicalLifecycleState* p_state, void*, LegoU32 p_flags)
{
	return DestroyWeaponCorkscrew(GetStateObject(p_state), NULL, p_flags);
}

// STUB: LEGORACERS2 0x0048d410
static void InitializeDiskSensorTemplate()
{
	FillCorkscrewModelTemplate(
		&g_diskSensorTemplate,
		2,
		0.0f,
		0.5f,
		"game data\\common\\weapons\\slizer disk\\disk sensor.md2"
	);
}

// ---------------------------------------------------------------------------
struct CorkscrewTemplateStartup {
	CorkscrewTemplateStartup()
	{
		InitializeCorkscrewSpinnerTemplate();
		InitializeCorkscrewDrillTemplate();
		InitializeDiskSensorTemplate();
	}
};
static CorkscrewTemplateStartup g_corkscrewTemplateStartup;

GameObject* __fastcall ConstructSceneSpinner(void*, void*, SceneSpinnerTemplate*);
GameObject* __fastcall ConstructDiskSensor(void*, void*);

// The corkscrew (kind 4): a rocket with a spinning drill, a sensor object and
// a trail of eight quads.
//   +0x1dc  vector (0, 1, 0)        +0x1f4  drill model object
//   +0x1f8  spinner                 +0x204  -1
//   +0x208  sensor object           +0x218  four trail textures
//   +0x22c  eight trail quads       +0x5ac  Launch, FlyLoop, Explode, Drill sounds
// The child objects are named after the weapon: "<name>Drill" for the drill
// and "<name>DrillSPN" for the spinner, whose second name is the drill's name
// (so it finds the drill as its parent). Retail keeps the sound paths and
// templates as function-local statics (0x005737c8..0x00573e97).
// Retail 0x00483b20. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall InitializeWeaponCorkscrew(GameObject* p_weapon, void*)
{
	strcpy(g_corkscrewDrillTemplate.m_base.m_second.m_data, p_weapon->m_first.m_data);
	strcpy(g_corkscrewDrillTemplate.m_base.m_first.m_data, p_weapon->m_first.m_data);
	strcat(g_corkscrewDrillTemplate.m_base.m_first.m_data, "Drill");
	strcpy(g_corkscrewSpinnerTemplate.m_base.m_second.m_data, g_corkscrewDrillTemplate.m_base.m_first.m_data);
	strcpy(g_corkscrewSpinnerTemplate.m_base.m_first.m_data, g_corkscrewDrillTemplate.m_base.m_first.m_data);
	strcat(g_corkscrewSpinnerTemplate.m_base.m_first.m_data, "SPN");

	GameObject** drill = &WeaponField<GameObject*>(p_weapon, 0x1f4);
	GameObject** spinner = &WeaponField<GameObject*>(p_weapon, 0x1f8);
	GameObject** sensor = &WeaponField<GameObject*>(p_weapon, 0x208);

	if ((p_weapon->m_flags & 0x800000) == 0) {
		AudioService* audio = GetAudioService(1);
		AudioSourceRecord** sounds = &WeaponField<AudioSourceRecord*>(p_weapon, 0x5ac);
		CharBuffer24 names[4];
		names[0] = CharBuffer24("Launch");
		names[1] = CharBuffer24("FlyLoop");
		names[2] = CharBuffer24("Explode");
		names[3] = CharBuffer24("Drill");
		static CharBuffer128 launchPath("Game Data\\sounds\\weapons\\csfire.vag");
		static CharBuffer128 flyPath("Game Data\\sounds\\weapons\\loops\\CSfly.vag");
		static CharBuffer128 explodePath("Game Data\\sounds\\weapons\\bhhit.vag");
		static CharBuffer128 drillPath("Game Data\\sounds\\weapons\\loops\\CSDrill.vag");
		static AudioSourceTemplate launch = MakeAudioSourceTemplate(p_weapon->m_first, names[0], launchPath);
		static AudioSourceTemplate fly = MakeAudioSourceTemplate(p_weapon->m_first, names[1], flyPath);
		static AudioSourceTemplate explode = MakeAudioSourceTemplate(p_weapon->m_first, names[2], explodePath);
		static AudioSourceTemplate drillSound = MakeAudioSourceTemplate(p_weapon->m_first, names[3], drillPath);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &launch, (LegoU32) p_weapon, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &fly, (LegoU32) p_weapon, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &explode, (LegoU32) p_weapon, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &drillSound, (LegoU32) p_weapon, 0);
		for (LegoS32 index = 0; index < 4; index++) {
			AudioSourceRecord* sound =
				DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_weapon, (LPCSTR) names[index].m_data);
			sounds[index] = sound;
			DecompThiscallVoid(&sound->m_vtable->m_setPlaybackGains, sound, 1.0f, 1.0f);
			sound = sounds[index];
			DecompThiscallVoid(&sound->m_vtable->m_setMaximumGain, sound, 1.0f);
			sound = sounds[index];
			DecompThiscallVoid(&sound->m_vtable->m_setFlagsHigh, sound, (index & 1) ? 0x5c0 : 0x1c0);
			sound = sounds[index];
			DecompThiscallVoid(&sound->m_vtable->m_clearSourceFlag, sound);
		}

		GameObject* object = (GameObject*) AllocateHeapMemory(0x180);
		if (object != NULL) {
			object =
				ConstructFoyerModelRenderObject(object, NULL, e_gameObjectClass12, &g_corkscrewDrillTemplate.m_base);
		}
		*drill = object;
		object->m_flags |= 0x400000;

		void* storage = AllocateHeapMemory(sizeof(SceneSpinner));
		object = (storage != NULL) ? ConstructSceneSpinner(storage, NULL, &g_corkscrewSpinnerTemplate) : NULL;
		*spinner = object;
		object->m_flags |= 0x400000;

		LegoS32* trailTextures = &WeaponField<LegoS32>(p_weapon, 0x218);
		if (trailTextures[0] == -1) {
			trailTextures[0] = g_displayRenderer
								   ->CreateTextureResource("Game data\\common\\textures\\corkscrew_trail_01.tga", 0, -1, 1, 1);
			trailTextures[1] = g_displayRenderer
								   ->CreateTextureResource("Game data\\common\\textures\\corkscrew_trail_02.tga", 0, -1, 1, 1);
			trailTextures[2] = g_displayRenderer
								   ->CreateTextureResource("Game data\\common\\textures\\corkscrew_trail_03.tga", 0, -1, 1, 1);
			trailTextures[3] = g_displayRenderer
								   ->CreateTextureResource("Game data\\common\\textures\\corkscrew_trail_04.tga", 0, -1, 1, 1);
		}

		storage = AllocateHeapMemory(0x1a0);
		object = (storage != NULL) ? ConstructDiskSensor(storage, NULL) : NULL;
		*sensor = object;
		object->m_flags |= 0x400000;
	}

	InitializeWeapon(p_weapon, NULL);
	GameObject* object = *sensor;
	DecompThiscallVoid(&object->m_vtable->m_initialize, object);
	if ((p_weapon->m_flags & 8) != 8) {
		p_weapon->m_flags |= 8;
	}
	if ((p_weapon->m_flags & 4) != 4) {
		p_weapon->m_flags |= 4;
	}
	if ((p_weapon->m_flags & 2) != 2) {
		p_weapon->m_flags |= 2;
	}
	DetachCollisionProxy(WeaponField<CollisionProxy*>(p_weapon, 0x60));
	DetachCollisionProxy(WeaponField<CollisionProxy*>(*sensor, 0x60));
	p_weapon->m_flags = (p_weapon->m_flags & 0xffe09fff) | 0x8000;
	object = *drill;
	DecompThiscallVoid(&object->m_vtable->m_initialize, object);
	object = *spinner;
	DecompThiscallVoid(&object->m_vtable->m_initialize, object);
	if (((*drill)->m_flags & 8) != 8) {
		(*drill)->m_flags |= 8;
	}
	if (((*drill)->m_flags & 4) != 4) {
		(*drill)->m_flags |= 4;
	}
	if (((*drill)->m_flags & 2) != 2) {
		(*drill)->m_flags |= 2;
	}
	if (((*sensor)->m_flags & 2) != 2) {
		(*sensor)->m_flags |= 2;
	}
	if (((*sensor)->m_flags & 4) != 4) {
		(*sensor)->m_flags |= 4;
	}
	Vector3* up = &WeaponField<Vector3>(p_weapon, 0x1dc);
	up->m_x = 0.0f;
	up->m_y = 1.0f;
	up->m_z = 0.0f;
	WeaponField<LegoS32>(p_weapon, 0x204) = -1;
	ResetCorkscrewTrail(p_weapon, NULL);
}

// The sensor object: a 0x1a0-byte foyer model object of type 0xb00 built from
// the disk sensor template (tables 0x00533cf4 and 0x00533ca4). Retail builds
// the type word with GameObjectType's constructor (0x00401410).
// STUB: LEGORACERS2 0x0048d590
GameObject* __fastcall ConstructDiskSensor(void* p_storage, void*)
{
	GameObject* sensor = (GameObject*) p_storage;
	ConstructFoyerModelRenderObject(sensor, NULL, e_gameObjectClass11, &g_diskSensorTemplate.m_base);
	SetWeaponTables(sensor, &g_weaponDiskSensorObjectDispatch, &g_weaponDiskSensorLifecycleDispatch);
	return sensor;
}


// Slot +0x00 (scalar deleting destructor).
// FUNCTION: LEGORACERS2 0x0048d5c0
GameObject* __fastcall DestroyDiskSensor(GameObject* p_sensor, void*, LegoU32 p_flags)
{
	((DiskSensor*) p_sensor)->Destruct();
	if (p_flags & 1) {
		FreeHeapMemory(p_sensor);
	}
	return p_sensor;
}

// FUNCTION: LEGORACERS2 0x0048d5e0
void DiskSensor::Destruct()
{
	SetWeaponTables(this, &g_weaponDiskSensorObjectDispatch, &g_weaponDiskSensorLifecycleDispatch);
	((FoyerModelRenderObject*) this)->Destruct();
}

// Reshapes the sensor's collision box into a beam; see collisionshapes.cpp.
void __fastcall SetCollisionProxyBeam(CollisionProxy*, void*, const Vector3*, const Vector3*, LegoFloat);

// Sets the sensor up as a model object, hides it and makes its collision
// shape a beam from its origin pointing down with half length 10.
// Retail 0x0048d600. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall InitializeDiskSensor(GameObject* p_sensor, void*)
{
	InitializeFoyerModelRenderObject(p_sensor, NULL);
	if ((p_sensor->m_flags & 2) != 2) {
		p_sensor->m_flags |= 2;
	}
	if ((p_sensor->m_flags & 8) != 8) {
		p_sensor->m_flags |= 8;
	}
	if ((p_sensor->m_flags & 4) != 4) {
		p_sensor->m_flags |= 4;
	}
	DetachCollisionProxy(WeaponField<CollisionProxy*>(p_sensor, 0x60));
	Vector3 down;
	down.m_x = 0.0f;
	down.m_y = -1.0f;
	down.m_z = 0.0f;
	Vector3 origin;
	origin.m_x = 0.0f;
	origin.m_y = 0.0f;
	origin.m_z = 0.0f;
	SetCollisionProxyBeam(WeaponField<CollisionProxy*>(p_sensor, 0x60), NULL, &origin, &down, 10.0f);
	p_sensor->m_flags = (p_sensor->m_flags & 0xffe03fff) | 0x2000;
}


// Physical slot +0x34. Only contacts where the sensor is the first object
// and the other is static (inactive) count, and only if the other object's
// own contact slot (+0x34 of its physical state) does not answer 1. The
// contact point is taken into the sensor's axes (by the inverse of its
// orientation); the nearest hit by |y| keeps its normal, flipped to face
// along the sensor's direction. Always returns 1.
// Retail 0x0048d6c0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 __fastcall DiskSensorLifecycleCollide(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact)
{
	typedef LegoU32(__fastcall * Collide)(PhysicalLifecycleState*, void*, CollisionContact*);
	DiskSensor* sensor = (DiskSensor*) GetStateObject(p_state);
	if (p_contact->m_first->m_owner != sensor) {
		return 1;
	}
	GameObject* other = p_contact->m_second->m_owner;
	GameLifecycleComponent* lifecycle = other->m_lifecycle0x54;
	if (DecompThiscall(&lifecycle->m_vtable->m_isActive, lifecycle, 0) != 0) {
		return 1;
	}
	PhysicalLifecycleState* otherState = GetObjectState(other);
	const Collide* otherSlot = (const Collide*) ((const LegoU8*) otherState->m_base.m_vtable + 0x34);
	if (DecompThiscall(otherSlot, otherState, p_contact) == 1) {
		return 1;
	}
	sensor->m_hitCount++;
	Vector3 point = p_contact->m_point;
	Quaternion inverse = sensor->m_physical.m_orientation;
	inverse.m_x = -inverse.m_x;
	inverse.m_y = -inverse.m_y;
	inverse.m_z = -inverse.m_z;
	Matrix3 axes;
	axes.FUN_004a4d30(&inverse.m_x);
	point.FUN_004a4e00(&axes);
	LegoFloat distance = (LegoFloat) fabs(point.m_y);
	if (sensor->m_hitDistance <= distance) {
		return 1;
	}
	sensor->m_hitDistance = distance;
	sensor->m_hitNormal = p_contact->m_normal;
	Vector3* normal = &sensor->m_hitNormal;
	if (sensor->m_direction.m_z * normal->m_z + sensor->m_direction.m_y * normal->m_y +
			sensor->m_direction.m_x * normal->m_x <
		0.0f) {
		normal->m_x *= -1.0f;
		normal->m_y *= -1.0f;
		normal->m_z *= -1.0f;
	}
	return 1;
}

// The sensor's 0x0048d830 (forget the hit), 0x0048d880 (read the hit) and
// 0x0048d8d0 (place it) are defined with the slizer (weaponslizer.cpp).

// Physical slot +0x48.
// Retail 0x0048da10. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
GameObject* __fastcall DiskSensorLifecycleDestroy(PhysicalLifecycleState* p_state, void*, LegoU32 p_flags)
{
	return DestroyDiskSensor(GetStateObject(p_state), NULL, p_flags);
}

// STUB: LEGORACERS2 0x004d73f0
GameObject* __fastcall ConstructSceneSpinner(void* p_storage, void*, SceneSpinnerTemplate* p_template)
{
	SceneSpinner* spinner = (SceneSpinner*) p_storage;
	new (spinner) GameObject(e_gameObjectClass13, &p_template->m_base, NULL);
	spinner->m_axis = p_template->m_axis;
	spinner->m_speed = p_template->m_speed;
	spinner->m_unk0x7c = 1;
	spinner->m_unk0x80 = 0.0f;
	spinner->m_unk0x84.m_x = 0.0f;
	spinner->m_unk0x84.m_y = 0.0f;
	spinner->m_unk0x84.m_z = 0.0f;
	spinner->m_vtable = &g_sceneSpinnerDispatch;
	return spinner;
}

// Copies the parent's active state into its physical-state flags, reloads the
// axis and speed from the template and runs the oscillation helper. If the
// template's vector at +0x44 and its two limits are non-trivial, the parent
// is also moved along that vector.
// Retail 0x004d7510. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall SceneSpinnerInitialize(GameObject* p_object, void*)
{
	SceneSpinner* spinner = (SceneSpinner*) p_object;
	spinner->GameObject::Initialize();
	if (spinner->m_parent != NULL) {
		GameLifecycleComponent* physical = spinner->m_parent->m_lifecycle0x54;
		LegoU32 active = 1;
		if (DecompThiscall(&physical->m_vtable->m_isActive, physical, 0) == 0) {
			active = 0;
		}
		physical->m_stateFlags = ((physical->m_stateFlags ^ active) & 1) ^ physical->m_stateFlags;
	}
	SceneSpinnerTemplate* settings = (SceneSpinnerTemplate*) spinner->m_template;
	spinner->m_speed = settings->m_speed;
	spinner->m_axis = settings->m_axis;
	UpdateFoyerSceneTargetOscillation(spinner, NULL);

	settings = (SceneSpinnerTemplate*) spinner->m_template;
	if (settings->m_unk0x50 >= 0.000001f && settings->m_unk0x54 >= 0.000001f &&
		settings->m_unk0x44.m_x * settings->m_unk0x44.m_x + settings->m_unk0x44.m_y * settings->m_unk0x44.m_y +
				settings->m_unk0x44.m_z * settings->m_unk0x44.m_z >=
			0.0000001f) {
		spinner->m_unk0x7c = 1;
	}
	else {
		spinner->m_unk0x7c = 0;
	}
	if (spinner->m_unk0x7c == 0) {
		return;
	}
	spinner->m_unk0x80 = settings->m_unk0x58;
	if (settings->m_unk0x58 > settings->m_unk0x50) {
		spinner->m_unk0x80 = settings->m_unk0x50;
	}
	if (spinner->m_parent == NULL) {
		return;
	}
	GameLifecycleComponent* physical = spinner->m_parent->m_lifecycle0x54;
	if (physical == NULL) {
		return;
	}
	// Physical-state slots +0x14 (get position) and +0x20 (set position).
	typedef const Vector3*(__fastcall* GetPosition)(GameLifecycleComponent*, void*);
	typedef void(__fastcall* SetPosition)(GameLifecycleComponent*, void*, const Vector3*);
	const void* const* slots = (const void* const*) physical->m_vtable;
	const Vector3* current = DecompThiscall((const GetPosition*) &slots[0x14 / 4], physical);
	spinner->m_unk0x84 = *current;
	Vector3 moved = *current;
	const Vector3* direction = &((SceneSpinnerTemplate*) spinner->m_template)->m_unk0x44;
	moved.m_x += spinner->m_unk0x80 * direction->m_x;
	moved.m_y += spinner->m_unk0x80 * direction->m_y;
	moved.m_z += spinner->m_unk0x80 * direction->m_z;
	slots = (const void* const*) physical->m_vtable;
	DecompThiscallVoid((const SetPosition*) &slots[0x20 / 4], physical, &moved);
}

static const LegoChar* __fastcall GetSpinnerFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004d7860 (inside the inventory entry at 0x004d7840): a spinner
// placed on a track ("cSpinner").
static GameObject* __fastcall ConstructSpinner(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(SceneSpinner));
	if (storage == NULL) {
		return NULL;
	}
	return ConstructSceneSpinner(storage, NULL, (SceneSpinnerTemplate*) p_template);
}

// GLOBAL: LEGORACERS2 0x00536b84
static const GameObjectFactoryDispatch g_spinnerFactoryDispatch = {
	&GetSpinnerFactoryClassName,
	&ConstructSpinner,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct SpinnerFactoryRegistration : GameObjectFactoryEntry {
	SpinnerFactoryRegistration() : GameObjectFactoryEntry("cSpinner") { m_vtable = &g_spinnerFactoryDispatch; }
};

// Registered by the static initializer at 0x004d7840.
// GLOBAL: LEGORACERS2 0x0067bb40
static SpinnerFactoryRegistration g_spinnerFactoryRegistration;
