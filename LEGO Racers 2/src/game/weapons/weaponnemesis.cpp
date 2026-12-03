#include "audio/service/audioservice.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/race/legonormalracer.h"
#include "game/race/legoracer.h"
#include "game/weapons/weaponcommon.h"
#include "game/weapons/weaponslothelpers.h"
#include "math/matrix3.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "physics/collision/collisionservice.h"
#include "physics/dynamics/physicallifecycle.h"
#include "render/core/renderer.h"
#include "scene/camera/controllercamera.h"
#include "scene/effects/effectexplosions.h"
#include "scene/effects/effectsmanager.h"
#include "scene/effects/effectsystems.h"

#include <math.h>
#include <string.h>

// The Nemesis weapon (kind 1, PS2 WeaponNemesis): a tornado. Deployed, it
// rides three units behind its owner's car, growing for two seconds and then
// holding for six while the fire button stays down; letting go leaves it
// where it is for six seconds. It then shrinks away over three seconds. While
// out it swirls every other racer within 30 units around it, pulls loose
// objects in and lifts them; when the six held seconds run out the owner's car
// is thrown up.
//   +0x184  state (5 while deployed)      +0x188  phase: 2 growing, 3 held, 4 left, 5 fading
//   +0x190  the racer that fired it       +0x194  seconds in the phase
//   +0x198  centre                        +0x1a4  size (1.3 at most)
//   +0x1a8  size change per second        +0x1ac  texture animation timer
//   +0x1b0  texture animation frame (0..15)
//   +0x1b4, +0x1b8, +0x1bc  wobble angles
//   +0x1c0  seven whisp angles            +0x1dc  ExplosionQuad[7][16] (the funnel)
//   +0x32dc sixteen funnel textures       +0x331c ExplosionQuad[7][6] (the whisps)
//   +0x457c six whisp textures            +0x4594 bit 0: rides on the owner's car
//   +0x4598 the Grow, Loop, Fade and Drop sound records

extern LegoFloat g_currentSimulationStep; // 5790d4

enum {
	e_nemesisGrowSound = 0,
	e_nemesisLoopSound = 1,
	e_nemesisFadeSound = 2,
	e_nemesisDropSound = 3
};

// Read from memory by retail, so declared here and defined after their users.
// The car AI reads g_nemesisHoldTime too (declared in weaponsmanager.h).
extern const LegoFloat g_nemesisReach;
extern const LegoFloat g_nemesisGrowTime;
extern const LegoFloat g_nemesisHoldTime;
extern const LegoFloat g_nemesisFadeTime;
static const LegoFloat g_nemesisMaximumSize = 1.3f;

// One over the reach and a sixteenth of a turn, set at start-up (markers in
// core/runtime/staticinitializers.h).
// GLOBAL: LEGORACERS2 0x005753f8
static LegoFloat g_nemesisInverseReach = 1.0f / g_nemesisReach;
// GLOBAL: LEGORACERS2 0x00575260
static LegoFloat g_nemesisRingStep = (g_pi + g_pi) * 0.0625f;

// Scratch geometry rebuilt by every draw (retail function-local statics:
// 0x00575268, 0x00574a28 and 0x005744e0).
static Vector3 g_nemesisRingCentres[8];
static Vector3 g_nemesisFunnelPoints[8][16];
static Vector3 g_nemesisWhispPoints[7][14];

// The sphere query's buffer (retail 0x00575698): its first word holds the
// capacity going in; the query returns the physical states it found.
union NemesisQueryEntry {
	LegoU32 m_capacity;
	GameLifecycleComponent* m_component;
};
static NemesisQueryEntry g_nemesisNearbyObjects[0x80];

static inline LegoS32& NemesisPhase(GameObject* p_weapon)
{
	return WeaponField<LegoS32>(p_weapon, 0x188);
}

static inline LegoFloat& NemesisTime(GameObject* p_weapon)
{
	return WeaponField<LegoFloat>(p_weapon, 0x194);
}

static inline Vector3& NemesisCentre(GameObject* p_weapon)
{
	return WeaponField<Vector3>(p_weapon, 0x198);
}

static inline LegoFloat& NemesisSize(GameObject* p_weapon)
{
	return WeaponField<LegoFloat>(p_weapon, 0x1a4);
}

static inline LegoFloat& NemesisSizeRate(GameObject* p_weapon)
{
	return WeaponField<LegoFloat>(p_weapon, 0x1a8);
}

static inline LegoFloat* NemesisWhispAngles(GameObject* p_weapon)
{
	return &WeaponField<LegoFloat>(p_weapon, 0x1c0);
}

static inline LegoU32& NemesisFlags(GameObject* p_weapon)
{
	return WeaponField<LegoU32>(p_weapon, 0x4594);
}

static inline AudioSourceRecord* NemesisSound(GameObject* p_weapon, LegoS32 p_index)
{
	return (&WeaponField<AudioSourceRecord*>(p_weapon, 0x4598))[p_index];
}

// Three units behind p_position, turned by the owner's orientation.
static inline void PlaceBehindOwner(GameObject* p_weapon, const LegoFloat p_position[3], Vector3* p_result)
{
	Vector3 offset;
	offset.m_x = 0.0f;
	offset.m_y = 0.0f;
	offset.m_z = -3.0f;
	Matrix3 rotation;
	rotation.FUN_004a4d30(&GetRacerOrientation(GetWeaponOwner(p_weapon))->m_x);
	offset.FUN_004a4e00(&rotation);
	p_result->m_x = p_position[0] + offset.m_x;
	p_result->m_y = p_position[1] + offset.m_y;
	p_result->m_z = p_position[2] + offset.m_z;
}

static inline void SetQuadCorner(ExplosionQuad* p_quad, LegoS32 p_corner, const Vector3* p_position)
{
	memcpy(p_quad->m_corners[p_corner].m_unk0x00, p_position, sizeof(Vector3));
}

// Slot +0x54: the weapon's full duration, 3 + 6 + 2 seconds.
// Retail 0x00486c40. Not annotated: the address is inside the inventory entry
// at 0x00486b90.
LegoFloat __fastcall GetWeaponNemesisDuration(GameObject*, void*)
{
	return g_nemesisFadeTime + g_nemesisHoldTime + g_nemesisGrowTime;
}

// Slot +0x1c: removes the model object and releases the four sounds and the
// 6 whisp and 16 funnel textures.
// STUB: LEGORACERS2 0x00487690
void __fastcall RemoveWeaponNemesis(GameObject* p_weapon, void*)
{
	DecompThiscallFunctionVoid(&RemoveThePits, p_weapon);
	AudioService* audio = GetAudioService(1);
	for (LegoS32 sound = 0; sound < 4; sound++) {
		ReleaseWeaponSound(audio, NemesisSound(p_weapon, sound));
	}
	LegoS32 index;
	LegoS32* whispTextures = &WeaponField<LegoS32>(p_weapon, 0x457c);
	for (index = 5; index >= 0; index--) {
		g_displayRenderer->ReleaseTextureResourceReference(whispTextures[index], 1);
	}
	LegoS32* textures = &WeaponField<LegoS32>(p_weapon, 0x32dc);
	for (index = 0xf; index >= 0; index--) {
		g_displayRenderer->ReleaseTextureResourceReference(textures[index], 1);
	}
}

// Slot +0x5c: deploys the tornado two units above the owner, riding on the
// car, with random whisp angles; the grow and loop sounds start.
// Retail 0x00487730. Not annotated: the address is inside the inventory entry
// at 0x00487690.
void __fastcall DeployWeaponNemesis(GameObject* p_weapon, void*)
{
	WeaponField<LegoU32>(p_weapon, 0x184) = 5;
	ShowWeaponObject(p_weapon);
	if ((p_weapon->m_flags & 2) != 0) {
		p_weapon->m_flags &= ~2u;
	}
	NemesisPhase(p_weapon) = 1;
	NemesisTime(p_weapon) = 0.0f;
	NemesisCentre(p_weapon) = *GetRacerPosition(GetWeaponOwner(p_weapon));
	NemesisSize(p_weapon) = 0.0f;
	WeaponField<LegoFloat>(p_weapon, 0x1b4) = 0.0f;
	WeaponField<LegoFloat>(p_weapon, 0x1b8) = 0.0f;
	WeaponField<LegoFloat>(p_weapon, 0x1bc) = 0.0f;
	WeaponField<LegoFloat>(p_weapon, 0x1ac) = 0.0f;
	WeaponField<LegoS32>(p_weapon, 0x1b0) = 0;
	NemesisCentre(p_weapon).m_y += 2.0f;
	NemesisSizeRate(p_weapon) = 0.4f / g_nemesisGrowTime;
	LegoFloat* whispAngles = NemesisWhispAngles(p_weapon);
	for (LegoS32 whisp = 6; whisp >= 0; whisp--) {
		whispAngles[whisp] = WeaponRandomUnit() * (3.14159274f + 3.14159274f);
	}
	NemesisFlags(p_weapon) = 1;
	PlayWeaponSound(NemesisSound(p_weapon, e_nemesisGrowSound));
	PlayWeaponSound(NemesisSound(p_weapon, e_nemesisLoopSound));
}

// Slot +0x60: hides and stops the weapon and stops the loop sound.
// FUNCTION: LEGORACERS2 0x00487860
void __fastcall StopWeaponNemesis(GameObject* p_weapon, void*)
{
	HideWeaponObject(p_weapon);
	if ((p_weapon->m_flags & 2) != 2) {
		p_weapon->m_flags |= 2;
	}
	DecompThiscallFunctionVoid(&StopWeapon, p_weapon);
	StopWeaponSound(NemesisSound(p_weapon, e_nemesisLoopSound));
}

// Slot +0x18: animates the tornado and runs its phases. Returns the base
// update's result until the weapon is deployed, then 1.
// Retail 0x004878b0. Not annotated: the address is inside the inventory entry
// at 0x00487860.
LegoU32 __fastcall UpdateWeaponNemesis(GameObject* p_weapon, void*, LegoFloat p_elapsed)
{
	LegoU32 result = DecompThiscallFunction(&UpdateWeapon, p_weapon, p_elapsed);
	if ((LegoS32) WeaponField<LegoU32>(p_weapon, 0x184) < 5) {
		return result;
	}
	WeaponField<LegoFloat>(p_weapon, 0x1b8) += p_elapsed + p_elapsed;
	WeaponField<LegoFloat>(p_weapon, 0x1b4) += p_elapsed;
	WeaponField<LegoFloat>(p_weapon, 0x1bc) += p_elapsed * 2.6f;
	LegoFloat& frameTimer = WeaponField<LegoFloat>(p_weapon, 0x1ac);
	frameTimer += p_elapsed * 15.0f;
	if (frameTimer > 1.0f) {
		frameTimer -= 1.0f;
		LegoS32& frame = WeaponField<LegoS32>(p_weapon, 0x1b0);
		frame++;
		if (frame > 0xf) {
			frame = 0;
		}
	}

	LegoRacer* owner = GetWeaponOwner(p_weapon);
	if ((NemesisFlags(p_weapon) & 1) != 0) {
		const Vector3* carPosition = GetRacerMobilePosition(owner);
		PlaceBehindOwner(p_weapon, &carPosition->m_x, &NemesisCentre(p_weapon));
	}
	LegoFloat* whispAngles = NemesisWhispAngles(p_weapon);
	for (LegoS32 whisp = 6; whisp >= 0; whisp--) {
		whispAngles[whisp] += (LegoFloat) (whisp + 6) * p_elapsed * 1.1f;
	}

	LegoFloat& time = NemesisTime(p_weapon);
	LegoFloat& size = NemesisSize(p_weapon);
	LegoFloat& rate = NemesisSizeRate(p_weapon);
	switch (NemesisPhase(p_weapon)) {
	case 3:
		time += p_elapsed;
		if (time > g_nemesisHoldTime) {
			// The held time is over: throw the owner's car up.
			LegoNormalRacerHit hit;
			hit.m_kind = 1;
			hit.m_scale = 15.0f;
			hit.m_direction.m_x = 0.0f;
			hit.m_direction.m_y = 0.0f;
			hit.m_direction.m_z = 0.0f;
			HitRacer(owner, WeaponField<LegoS32>(p_weapon, 0x180), 0.0f, &hit);
			NemesisPhase(p_weapon) = 5;
			time = 0.0f;
			rate = size / g_nemesisFadeTime;
		}
		if ((((const LegoU8*) ((LegoRacer*) owner)->GetCharacterControllerInput(0))[1] & 8) == 0) {
			NemesisFlags(p_weapon) &= ~1u;
			NemesisPhase(p_weapon) = 4;
			PlayWeaponSound(NemesisSound(p_weapon, e_nemesisDropSound));
		}
		break;
	case 4:
		time += p_elapsed;
		if (size < g_nemesisMaximumSize) {
			size += p_elapsed * rate;
			if (size > g_nemesisMaximumSize) {
				size = g_nemesisMaximumSize;
			}
		}
		if (time > g_nemesisHoldTime) {
			NemesisPhase(p_weapon) = 5;
			time = 0.0f;
			rate = size / g_nemesisFadeTime;
		}
		break;
	case 5:
		if (time == 0.0f) {
			PlayWeaponSound(NemesisSound(p_weapon, e_nemesisFadeSound));
		}
		time += p_elapsed;
		size -= p_elapsed * rate;
		if (time > g_nemesisFadeTime) {
			CallWeaponStopSlot(p_weapon);
		}
		break;
	default:
		NemesisPhase(p_weapon) = 2;
		// Fall through.
	case 2:
		time += p_elapsed;
		size += p_elapsed * rate;
		if (time > g_nemesisGrowTime) {
			NemesisPhase(p_weapon) = 3;
			time = 0.0f;
		}
		break;
	}

	LegoFloat scale = size / g_nemesisMaximumSize;
	AudioSourceRecord* loop = NemesisSound(p_weapon, e_nemesisLoopSound);
	LegoFloat gain = (scale + 1.0f) * 0.5f;
	DecompThiscallVoid(&loop->m_vtable->m_setMaximumGain, loop, scale * 1.5f + 0.5f);
	DecompThiscallVoid(&loop->m_vtable->m_setPlaybackGains, loop, gain, gain);

	// A smoke puff (orange-brown 0xffff9030, fading over 1.5 x size seconds)
	// at a random point of the box around the tornado's base: size across,
	// 1.5 x size high.
	LegoFloat high = size * 0.5f;
	LegoFloat low = -high;
	Vector3 puff = NemesisCentre(p_weapon);
	puff.m_x += (high - low) * WeaponRandomUnit() + low;
	puff.m_y += WeaponRandomUnit() * (size * 1.5f);
	puff.m_z += (high - low) * WeaponRandomUnit() + low;
	EffectsManager* effects = (EffectsManager*) g_gameController.m_effectsManager;
	AddEffectSmokePuff(effects->m_smoke, NULL, &puff, size * 1.5f, 0xffff9030);

	SetObjectPhysicalPosition(p_weapon, &NemesisCentre(p_weapon));
	return 1;
}

// Slot +0x24 (and physical-state slot +0x30): while deployed, swirls every
// other racer within 30 units around the tornado (raising its dizziness,
// LegoRacer +0x110) and pulls the loose objects within 30 units in and up.
// Otherwise the usual damping and gravity.
// Retail 0x00487e20. Not annotated: the address is inside the inventory entry
// at 0x00487860.
LegoU32 __fastcall ApplyWeaponNemesisForces(GameObject* p_weapon, void*)
{
	PhysicalLifecycleState* physical = GetWeaponPhysical(p_weapon);
	if ((LegoS32) WeaponField<LegoU32>(p_weapon, 0x184) < 5) {
		return ApplyPhysicalLifecycleDampingAndGravity(physical, NULL);
	}
	const Vector3* centre = &NemesisCentre(p_weapon);
	LegoFloat reachSquared = g_nemesisReach * g_nemesisReach;
	g_nemesisNearbyObjects[0].m_capacity = 0x80;

	LegoRacer* owner = GetWeaponOwner(p_weapon);
	for (LegoS32 index = 0; index < GetSessionRacerCount(); index++) {
		LegoRacer* racer = GetSessionRacer(index);
		// Retail has no NULL test here.
		if (racer == owner || racer == NULL) {
			continue;
		}
		const Vector3* position = GetRacerMobilePosition(racer);
		Vector3 offset;
		offset.m_x = position->m_x - centre->m_x;
		offset.m_y = position->m_y - centre->m_y;
		offset.m_z = position->m_z - centre->m_z;
		LegoFloat distanceSquared = offset.m_x * offset.m_x + offset.m_y * offset.m_y + offset.m_z * offset.m_z;
		if (distanceSquared > reachSquared) {
			continue;
		}
		racer->m_unk0x110 += 0.05f;
		if (racer->m_unk0x110 > 1.0f) {
			racer->m_unk0x110 = 1.0f;
		}
		LegoFloat strength = (g_nemesisReach - (LegoFloat) sqrt(distanceSquared)) * g_nemesisInverseReach;
		LegoNormalRacerHit hit;
		hit.m_direction.m_x = offset.m_z;
		hit.m_direction.m_y = 0.0f;
		hit.m_direction.m_z = -offset.m_x;
		hit.m_direction.Normalize();
		hit.m_kind = 0;
		hit.m_scale = strength * 0.8f;
		HitRacer(racer, WeaponField<LegoS32>(p_weapon, 0x180), 0.0f, &hit);
	}

	LegoU32 found = g_collisionProxyService->m_vtable->m_querySphere(
		g_collisionProxyService,
		NULL,
		centre,
		g_nemesisReach,
		&g_nemesisNearbyObjects[0].m_capacity
	);
	for (LegoU32 entry = 0; entry < found; entry++) {
		PhysicalLifecycleState* state = (PhysicalLifecycleState*) g_nemesisNearbyObjects[entry].m_component;
		const Vector3* position = DecompThiscall(&state->GetTransformDispatch()->m_position, state);
		Vector3 offset;
		offset.m_x = position->m_x - centre->m_x;
		offset.m_y = position->m_y - centre->m_y;
		offset.m_z = position->m_z - centre->m_z;
		if (offset.m_x * offset.m_x + offset.m_y * offset.m_y + offset.m_z * offset.m_z > reachSquared) {
			continue;
		}
		GameObject* object = state->m_base.m_owner;
		PhysicalLifecycleState* body = (PhysicalLifecycleState*) ((LegoU8*) object + 0x58);
		LegoS32 kind = (LegoS32) DecompThiscall(&body->GetTransformDispatch()->m_value0x04, body);
		if ((kind >= 0x400 && (kind & 0x7f) != 2) || kind == -4) {
			continue;
		}
		position = GetObjectPhysicalPosition(object);
		offset.m_x = position->m_x - centre->m_x;
		offset.m_y = position->m_y - centre->m_y;
		offset.m_z = position->m_z - centre->m_z;
		LegoFloat distance = (LegoFloat) sqrt(offset.Dot(&offset));
		LegoFloat closeness = (g_nemesisReach - distance) * g_nemesisInverseReach;
		LegoFloat lift = closeness + closeness;
		LegoFloat swirl = closeness - 0.3f;
		if (swirl < 0.0f) {
			swirl = 0.0f;
		}
		if (lift > 1.0f) {
			lift = lift > 1.5f ? 1.0f - (lift - 1.0f) : 1.0f;
		}
		if (lift < 0.0f) {
			lift = 0.0f;
		}
		LegoFloat perStep = 1.0f / g_currentSimulationStep;
		LegoFloat inverse = 1.0f / distance;
		Vector3 radial;
		radial.m_x = offset.m_x * inverse * perStep;
		radial.m_y = 0.0f;
		radial.m_z = offset.m_z * inverse * perStep;
		Vector3 force;
		force.m_x = radial.m_x * lift * -10.0f + radial.m_z * swirl * 2.0f;
		force.m_z = radial.m_z * lift * -10.0f - radial.m_x * swirl * 2.0f;

		GameObject* awake = body->m_base.m_owner;
		if ((awake->m_flags & 2) != 0) {
			awake->m_flags &= ~2u;
		}
		force.m_x *= 0.2f;
		force.m_z *= 0.2f;
		// Retail reads the tornado's own mass here.
		force.m_y = -(physical->m_mass * g_physicalLifecycleGravity);
		body->m_force.m_x += force.m_x;
		body->m_force.m_y += force.m_y;
		body->m_force.m_z += force.m_z;
	}
	return 0;
}

// Slot +0x30: queues the funnel and whisp quads (sorted draw kind 3) once
// the tornado has started. The funnel is eight rings stacked on a wobbling
// spine, each half again as wide as the one below; the whisps are ribbons
// swirling round the lower seven.
// Retail 0x004882e0. Not annotated: the address is inside the inventory entry
// at 0x00487860.
void __fastcall QueueWeaponNemesisDraw(GameObject* p_weapon, void*)
{
	if (WeaponField<LegoU32>(p_weapon, 0x184) != 5 || NemesisPhase(p_weapon) == 1) {
		return;
	}
	Vector3 centre;
	if ((NemesisFlags(p_weapon) & 1) != 0) {
		GameObjectModelBinding* binding = (GameObjectModelBinding*) GetWeaponOwner(p_weapon)->m_mobile->m_unk0x48;
		PlaceBehindOwner(p_weapon, binding->m_position, &centre);
	}
	else {
		centre = *GetObjectPhysicalPosition(p_weapon);
	}

	LegoFloat size = NemesisSize(p_weapon);
	LegoFloat spread = size / 0.4f;
	if (spread > 1.0f) {
		spread = 1.0f;
	}
	LegoS32 ring;
	for (ring = 0; ring < 8; ring++) {
		LegoFloat lean = (LegoFloat) (ring + 1) * spread * 0.2f;
		LegoFloat angle = (LegoFloat) ring * 0.6f + WeaponField<LegoFloat>(p_weapon, 0x1b4);
		g_nemesisRingCentres[ring].m_x = centre.m_x + (LegoFloat) cos(angle) * lean;
		g_nemesisRingCentres[ring].m_y = centre.m_y + (LegoFloat) ring * size * 0.8f;
		g_nemesisRingCentres[ring].m_z = centre.m_z + (LegoFloat) sin(angle) * lean;
	}

	const LegoFloat whispStep = 3.14159274f * (1.0f / 180.0f) * 15.0f;
	const LegoFloat* whispAngles = NemesisWhispAngles(p_weapon);
	LegoFloat radius = size;
	for (ring = 0; ring < 8; ring++) {
		const Vector3* ringCentre = &g_nemesisRingCentres[ring];
		LegoFloat ringRadius = radius * 0.3f;
		LegoFloat angle = WeaponField<LegoFloat>(p_weapon, 0x1b8);
		LegoFloat wobble = WeaponField<LegoFloat>(p_weapon, 0x1bc);
		for (LegoS32 point = 0; point < 0x10; point++) {
			Vector3* target = &g_nemesisFunnelPoints[ring][point];
			target->m_x = (LegoFloat) cos(angle) * ringRadius + ringCentre->m_x;
			target->m_y = (LegoFloat) cos(wobble) * ringRadius * 0.1f + ringCentre->m_y;
			target->m_z = (LegoFloat) sin(angle) * ringRadius + ringCentre->m_z;
			angle += g_nemesisRingStep;
			wobble += g_nemesisRingStep;
		}
		if (ring != 7) {
			LegoFloat whispRadius = ringRadius * 1.1f + 0.2f;
			LegoFloat whispLift = whispRadius * 0.2f;
			LegoFloat whispAngle = whispAngles[ring];
			LegoFloat whispWobble = WeaponField<LegoFloat>(p_weapon, 0x1bc);
			for (LegoS32 whisp = 0; whisp < 7; whisp++) {
				Vector3* low = &g_nemesisWhispPoints[ring][whisp * 2];
				low->m_x = (LegoFloat) cos(whispAngle) * whispRadius * 1.1f + ringCentre->m_x;
				low->m_y = (LegoFloat) cos(whispWobble) * whispRadius * 0.1f + ringCentre->m_y;
				low->m_z = (LegoFloat) sin(whispAngle) * whispRadius * 1.1f + ringCentre->m_z;
				Vector3* high = low + 1;
				*high = *low;
				high->m_y += whispLift;
				whispAngle += whispStep;
				whispWobble += whispStep;
			}
		}
		radius *= 1.5f;
	}

	const LegoS32* textures = &WeaponField<LegoS32>(p_weapon, 0x32dc);
	LegoS32 frame = WeaponField<LegoS32>(p_weapon, 0x1b0);
	ExplosionQuad* quad = &WeaponField<ExplosionQuad>(p_weapon, 0x1dc);
	for (ring = 0; ring < 7; ring++) {
		for (LegoS32 column = 0; column < 0x10; column++, quad++) {
			LegoS32 next = column + 1 < 0x10 ? column + 1 : 0;
			SetQuadCorner(quad, 0, &g_nemesisFunnelPoints[ring][column]);
			SetQuadCorner(quad, 2, &g_nemesisFunnelPoints[ring + 1][column]);
			SetQuadCorner(quad, 1, &g_nemesisFunnelPoints[ring][next]);
			SetQuadCorner(quad, 3, &g_nemesisFunnelPoints[ring + 1][next]);
			quad->m_texture = textures[(frame + column) & 0xf];
			QueueSortedDraw(3, NULL, quad, 100);
		}
	}
	quad = &WeaponField<ExplosionQuad>(p_weapon, 0x331c);
	for (ring = 0; ring < 7; ring++) {
		for (LegoS32 whisp = 0; whisp < 6; whisp++, quad++) {
			const Vector3* points = &g_nemesisWhispPoints[ring][whisp * 2];
			SetQuadCorner(quad, 0, &points[0]);
			SetQuadCorner(quad, 1, &points[2]);
			SetQuadCorner(quad, 2, &points[1]);
			SetQuadCorner(quad, 3, &points[3]);
			QueueSortedDraw(3, NULL, quad, 100);
		}
	}
}

// Physical-state slot +0x30: the force routine through the physical state.
// Retail 0x00488890. Not annotated: the address is inside the inventory entry
// at 0x00487860.
LegoU32 __fastcall ApplyWeaponNemesisLifecycleForces(PhysicalLifecycleState* p_state, void*)
{
	return ApplyWeaponNemesisForces((GameObject*) ((LegoU8*) p_state - 0x58), NULL);
}

// The nemesis' reach and its grow, hold and fade times (seconds).
// GLOBAL: LEGORACERS2 0x00533830
extern const LegoFloat g_nemesisReach = 30.0f;
// GLOBAL: LEGORACERS2 0x00533834
extern const LegoFloat g_nemesisGrowTime = 2.0f;
// GLOBAL: LEGORACERS2 0x00533838
extern const LegoFloat g_nemesisHoldTime = 6.0f;
// GLOBAL: LEGORACERS2 0x0053383c
extern const LegoFloat g_nemesisFadeTime = 3.0f;
