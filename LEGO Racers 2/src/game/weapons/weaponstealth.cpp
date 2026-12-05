#include "audio/service/audioservice.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameeventnames.h"
#include "game/race/legoracer.h"
#include "game/weapons/weaponcommon.h"
#include "game/weapons/weaponslothelpers.h"
#include "game/weapons/weaponsmanager.h"
#include "memory/memoryheap.h"
#include "scene/objects/foyermodelrender.h"

#include <math.h>
#include <string.h>

// The stealth weapon (kind 7, PS2 WeaponStealth) makes its owner invisible:
// it flickers the racer's alpha (LegoRacer::m_ghostAlpha) up over three
// seconds, holds it for five and fades it back out in half a second. While
// it is held, touching another racer ("HIT A RACER") steals that racer's
// weapon and ends the stealth at once.
//   +0x184  state (5 while deployed)     +0x188  phase: 0 fade in, 1 hold, 2 fade out
//   +0x194  seconds in the phase         +0x198  flicker step (0..7)
//   +0x19c  alpha the step starts from   +0x1a0  alpha the step goes to
//   +0x1a4  the stolen weapon            +0x1a8  Stealth Loop, +0x1ac Stealth Steal

struct StealthFlickerStep {
	LegoFloat m_time;  // fraction of the three-second fade-in
	LegoFloat m_alpha; // racer alpha reached at that time
};

// Retail 0x00533d64 (eight pairs; the last alpha is never read).
static const StealthFlickerStep g_stealthFlicker[8] = {
	{0.0f, 0.0f},
	{0.0f, 0.85f},
	{0.167f, 0.5f},
	{0.333f, 0.95f},
	{0.5f, 0.75f},
	{0.667f, 1.0f},
	{0.833f, 0.9f},
	{1.0f, 0.9f},
};

// GLOBAL: LEGORACERS2 0x00533d58
static const LegoFloat g_stealthFadeInTime = 3.0f;
// GLOBAL: LEGORACERS2 0x00533d5c
static const LegoFloat g_stealthHoldTime = 5.0f;
// GLOBAL: LEGORACERS2 0x00533d60
static const LegoFloat g_stealthFadeOutTime = 0.5f;

// The fade rates, set at start-up.
// GLOBAL: LEGORACERS2 0x00576920
static LegoFloat g_stealthFadeInRate = 1.0f / g_stealthFadeInTime;
// GLOBAL: LEGORACERS2 0x005766d8
static LegoFloat g_stealthFadeOutRate = 1.0f / g_stealthFadeOutTime;

static inline LegoU32& StealthPhase(GameObject* p_weapon)
{
	return WeaponField<LegoU32>(p_weapon, 0x188);
}

static inline LegoFloat& StealthTime(GameObject* p_weapon)
{
	return WeaponField<LegoFloat>(p_weapon, 0x194);
}

static inline AudioSourceRecord* StealthLoopSound(GameObject* p_weapon)
{
	return WeaponField<AudioSourceRecord*>(p_weapon, 0x1a8);
}

static inline AudioSourceRecord* StealthStealSound(GameObject* p_weapon)
{
	return WeaponField<AudioSourceRecord*>(p_weapon, 0x1ac);
}

static inline WeaponsManager* GetStealthWeaponsManager()
{
	return (WeaponsManager*) g_gameController.m_weaponsManager;
}

void __fastcall DestructWeaponStealth(GameObject* p_weapon, void*);
LegoFloat __fastcall BlendStealthAlpha(GameObject*, void*, LegoFloat p_from, LegoFloat p_to, LegoFloat p_fraction);

// Takes a held weapon (state 3) away from its racer: the weapon goes to state
// 1 and the manager forgets its owner. Returns 1 if the weapon was taken.
// STUB: LEGORACERS2 0x00481540
LegoU32 __fastcall TakeWeaponFromOwner(GameObject* p_weapon, void*)
{
	if (WeaponField<LegoU32>(p_weapon, 0x184) != 3) {
		return 0;
	}
	WeaponField<LegoU32>(p_weapon, 0x184) = 1;
	(GetStealthWeaponsManager())->ClearWeaponOwnerEntry(p_weapon, WeaponField<void*>(p_weapon, 0x190));
	return 1;
}

// Hands a taken weapon (state 1) to p_owner: it becomes held (state 3) again.
// FUNCTION: LEGORACERS2 0x00481570
void __fastcall GiveWeaponToOwner(GameObject* p_weapon, void*, void* p_owner)
{
	if (WeaponField<LegoU32>(p_weapon, 0x184) != 1) {
		return;
	}
	WeaponField<LegoU32>(p_weapon, 0x184) = 3;
	WeaponField<void*>(p_weapon, 0x190) = p_owner;
	(GetStealthWeaponsManager())->SetWeaponOwnerEntry(p_weapon, p_owner);
}

// Slot +0x54: the weapon's full duration, 0.5 + 5 + 3 seconds.
// Retail 0x0048db90. Not annotated: the address is inside the inventory entry
// at 0x0048db50.
LegoFloat __fastcall GetWeaponStealthDuration(GameObject*, void*)
{
	return g_stealthFadeOutTime + g_stealthHoldTime + g_stealthFadeInTime;
}

// Slot +0x00.
// FUNCTION: LEGORACERS2 0x0048dbb0
GameObject* __fastcall DestroyWeaponStealth(GameObject* p_weapon, void*, LegoU32 p_flags)
{
	DecompThiscallFunctionVoid(&DestructWeaponStealth, p_weapon);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_weapon);
	}
	return p_weapon;
}

// FUNCTION: LEGORACERS2 0x0048dbd0
void __fastcall DestructWeaponStealth(GameObject* p_weapon, void*)
{
	SetWeaponTables(p_weapon, &g_weaponStealthObjectDispatch, &g_weaponStealthLifecycleDispatch);
	((FoyerModelRenderObject*) p_weapon)->Destruct();
}

// Slot +0x1c: removes the model object and releases both sounds.
// FUNCTION: LEGORACERS2 0x0048dfe0
void __fastcall RemoveWeaponStealth(GameObject* p_weapon, void*)
{
	DecompThiscallFunctionVoid(&RemoveThePits, p_weapon);
	AudioService* audio = GetAudioService(1);
	ReleaseWeaponSound(audio, StealthStealSound(p_weapon));
	ReleaseWeaponSound(audio, StealthLoopSound(p_weapon));
}

// Slot +0x58 of the Nemesis, Shockwave and Stealth tables: fires the weapon
// with the base routine.
// Retail 0x0048e020. Not annotated: the address is inside the inventory entry
// at 0x0048dfe0.
void __fastcall FireDeployableWeapon(GameObject* p_weapon, void*, void* p_owner)
{
	DecompThiscallFunctionVoid(&FireWeapon, p_weapon, p_owner);
}

// Slot +0x5c: deploys the weapon. The owner starts invisible (alpha 0) and is
// marked stealthed (racer flag 0x80); the loop sound starts.
// Retail 0x0048e030. Not annotated: the address is inside the inventory entry
// at 0x0048dfe0.
void __fastcall DeployWeaponStealth(GameObject* p_weapon, void*)
{
	LegoRacer* owner = GetWeaponOwner(p_weapon);
	WeaponField<LegoU32>(p_weapon, 0x184) = 5;
	StealthPhase(p_weapon) = 0;
	owner->m_ghostAlpha = 0.0f;
	owner->m_racerFlags |= 0x80;
	StealthTime(p_weapon) = 0.0f;
	WeaponField<LegoS32>(p_weapon, 0x198) = 0;
	WeaponField<LegoFloat>(p_weapon, 0x19c) = 0.0f;
	WeaponField<LegoFloat>(p_weapon, 0x1a0) = 0.0f;
	WeaponField<GameObject*>(p_weapon, 0x1a4) = NULL;
	PlayWeaponSound(StealthLoopSound(p_weapon));
}

// Slot +0x60: hides and stops the weapon and makes its owner visible again.
// FUNCTION: LEGORACERS2 0x0048e090
void __fastcall StopWeaponStealth(GameObject* p_weapon, void*)
{
	HideWeaponObject(p_weapon);
	if ((p_weapon->m_flags & 2) != 2) {
		p_weapon->m_flags |= 2;
	}
	DecompThiscallFunctionVoid(&StopWeapon, p_weapon);
	if (GetWeaponOwner(p_weapon) != NULL) {
		GetWeaponOwner(p_weapon)->m_ghostAlpha = 0.0f;
		GetWeaponOwner(p_weapon)->m_unk0x80 = 1;
	}
	// Retail clears the owner's flag outside the test.
	GetWeaponOwner(p_weapon)->m_racerFlags &= ~0x80u;
	StopWeaponSound(StealthLoopSound(p_weapon));
	StopWeaponSound(StealthStealSound(p_weapon));
}

// Slot +0x18: follows the owner and runs the three phases. Returns the base
// update's result until the weapon is deployed, then 1.
// Retail 0x0048e120. Not annotated: the address is inside the inventory entry
// at 0x0048e090.
LegoU32 __fastcall UpdateWeaponStealth(GameObject* p_weapon, void*, LegoFloat p_elapsed)
{
	LegoU32 result = DecompThiscallFunction(&UpdateWeapon, p_weapon, p_elapsed);
	if ((LegoS32) WeaponField<LegoU32>(p_weapon, 0x184) < 5) {
		return result;
	}
	LegoRacer* owner = GetWeaponOwner(p_weapon);
	SetObjectPhysicalPosition(p_weapon, GetRacerPosition(owner));

	LegoFloat& time = StealthTime(p_weapon);
	LegoS32& step = WeaponField<LegoS32>(p_weapon, 0x198);
	LegoFloat& from = WeaponField<LegoFloat>(p_weapon, 0x19c);
	LegoFloat& to = WeaponField<LegoFloat>(p_weapon, 0x1a0);
	GameObject*& stolen = WeaponField<GameObject*>(p_weapon, 0x1a4);

	switch (StealthPhase(p_weapon)) {
	case 0:
		time += p_elapsed;
		if (time > g_stealthFadeInTime * g_stealthFlicker[step + 1].m_time) {
			do {
				step++;
				if (step > 6) {
					StealthPhase(p_weapon) = 1;
					time = 0.0f;
					to = 0.9f;
					from = 0.9f;
					break;
				}
				from = g_stealthFlicker[step - 1].m_alpha;
				to = g_stealthFlicker[step].m_alpha;
				if (step == 6) {
					owner->m_unk0x80 = 0;
					// Retail stores the camera object here; the racer field is
					// declared as a word.
					owner->m_unk0x84 = (LegoU32) owner->m_camera;
				}
			} while (g_stealthFadeInTime * g_stealthFlicker[step + 1].m_time < time);
		}
		if (step <= 6) {
			LegoFloat fraction = (time * g_stealthFadeInRate - g_stealthFlicker[step].m_time) /
								 (g_stealthFlicker[step + 1].m_time - g_stealthFlicker[step].m_time);
			owner->m_ghostAlpha = BlendStealthAlpha(p_weapon, NULL, from, to, fraction);
		}
		break;
	case 1:
		time += p_elapsed;
		if (time > g_stealthHoldTime) {
			StealthPhase(p_weapon) = 2;
			time = 0.0f;
			from = owner->m_ghostAlpha;
			to = 0.0f;
			owner->m_unk0x80 = 1;
		}
		break;
	case 2: {
		time += p_elapsed;
		LegoFloat alpha = BlendStealthAlpha(p_weapon, NULL, from, to, time * g_stealthFadeOutRate);
		if (time > g_stealthFadeOutTime) {
			alpha = 0.0f;
			CallWeaponStopSlot(p_weapon);
			if (stolen != NULL) {
				GiveWeaponToOwner(stolen, NULL, GetWeaponOwner(p_weapon));
			}
		}
		GetWeaponOwner(p_weapon)->m_ghostAlpha = alpha;
		break;
	}
	}
	return 1;
}

// A smooth step from p_from to p_to: half a sine wave over p_fraction 0..1.
// FUNCTION: LEGORACERS2 0x0048e360
LegoFloat __fastcall BlendStealthAlpha(GameObject*, void*, LegoFloat p_from, LegoFloat p_to, LegoFloat p_fraction)
{
	return (LegoFloat) sin((p_fraction - 0.5f) * g_pi) * ((p_to - p_from) * 0.5f) + (p_from + p_to) * 0.5f;
}

// Slot +0x3c: while the stealth is held, "HIT A RACER" steals the hit
// racer's held weapon and starts the fade-out.
// STUB: LEGORACERS2 0x0048e3a0
void __fastcall WeaponStealthProcessMessage(GameObject* p_weapon, void*, const CharBuffer24* p_name, void* p_value)
{
	if (WeaponField<LegoU32>(p_weapon, 0x184) != 5) {
		return;
	}
	if (strncmp(p_name->m_data, g_hitRacerEventName.m_data, sizeof(p_name->m_data)) != 0) {
		return;
	}
	if (StealthPhase(p_weapon) != 1 || WeaponField<GameObject*>(p_weapon, 0x1a4) != NULL) {
		return;
	}
	GameObject* victim = GetStealthWeaponsManager()->FindRacerWeapon(p_value);
	if (victim == NULL || DecompThiscallFunction(&TakeWeaponFromOwner, victim) == 0) {
		return;
	}
	LegoRacer* owner = GetWeaponOwner(p_weapon);
	WeaponField<GameObject*>(p_weapon, 0x1a4) = victim;
	StealthPhase(p_weapon) = 2;
	StealthTime(p_weapon) = 0.0f;
	WeaponField<LegoFloat>(p_weapon, 0x19c) = owner->m_ghostAlpha;
	WeaponField<LegoFloat>(p_weapon, 0x1a0) = 0.0f;
	owner->m_unk0x80 = 1;
	StopWeaponSound(StealthLoopSound(p_weapon));
	PlayWeaponSound(StealthStealSound(p_weapon));
}

// Physical-state slot +0x48: destroys the weapon through its physical state.
// Retail 0x0048e460. Not annotated: the address is inside the inventory entry
// at 0x0048e3a0.
GameObject* __fastcall DestroyWeaponStealthLifecycle(PhysicalLifecycleState* p_state, void*, LegoU32 p_flags)
{
	return DestroyWeaponStealth((GameObject*) ((LegoU8*) p_state - 0x58), NULL, p_flags);
}

// Clears the owner of p_weapon's entry in the active list. Retail's caller
// also passes the weapon's current owner (ret 8), which is not used.
// FUNCTION: LEGORACERS2 0x00490210
void WeaponsManager::ClearWeaponOwnerEntry(GameObject* p_weapon, void*)
{
	for (LegoS32 index = 0; index < m_activeCount; index++) {
		if (m_active[index].m_weapon == p_weapon) {
			m_active[index].m_owner = NULL;
			return;
		}
	}
}

// Sets the owner of p_weapon's entry in the active list.
// FUNCTION: LEGORACERS2 0x00490250
void WeaponsManager::SetWeaponOwnerEntry(GameObject* p_weapon, void* p_owner)
{
	for (LegoS32 index = 0; index < m_activeCount; index++) {
		if (m_active[index].m_weapon == p_weapon) {
			m_active[index].m_owner = p_owner;
			return;
		}
	}
}
