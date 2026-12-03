#ifndef LR2_WEAPONSLOTHELPERS_H
#define LR2_WEAPONSLOTHELPERS_H

#include "audio/service/audioservice.h"
#include "game/race/legoracer.h"
#include "game/session/gamecontrollersession.h"
#include "game/state/gamerandom.h"
#include "input/controller/inputcontrollermanager.h"
#include "input/devices/inputdevice.h"
#include "game/weapons/weaponcommon.h"
#include "render/core/renderer.h"
#include "math/floatround.h"

// Helpers shared by the Nemesis, Shockwave, Stealth and ThunderBall slot
// routines (weaponnemesis.cpp, weaponshockwave.cpp, weaponstealth.cpp,
// weaponthunderball.cpp). Retail writes all of these out in line.

// Flag 8 hides an object; clearing it also raises flag 0x2000000. Retail
// tests the flag again after changing it (one visibility setter written out
// in line); the second test after hiding can never pass.
inline void HideWeaponObject(GameObject* p_weapon)
{
	if ((p_weapon->m_flags & 8) != 8) {
		p_weapon->m_flags |= 8;
		if ((p_weapon->m_flags & 8) == 0) {
			p_weapon->m_flags |= 0x2000000;
		}
	}
}

inline void ShowWeaponObject(GameObject* p_weapon)
{
	if ((p_weapon->m_flags & 8) != 0) {
		p_weapon->m_flags &= ~8;
		if ((p_weapon->m_flags & 8) == 0) {
			p_weapon->m_flags |= 0x2000000;
		}
	}
}

// Calls a weapon's own Stop slot (+0x60) through its table.
inline void CallWeaponStopSlot(GameObject* p_weapon)
{
	typedef void(__fastcall * Action)(GameObject*, void*);
	const WeaponObjectDispatch* dispatch = (const WeaponObjectDispatch*) p_weapon->m_vtable;
	DecompThiscallVoid((const Action*) &dispatch->m_slots[0x60 / 4], p_weapon);
}

// The racer a weapon was fired by (base weapon +0x190).
inline LegoRacer* GetWeaponOwner(GameObject* p_weapon)
{
	return WeaponField<LegoRacer*>(p_weapon, 0x190);
}

// The weapon's own physical state (+0x58).
inline PhysicalLifecycleState* GetWeaponPhysical(GameObject* p_weapon)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_weapon + 0x58);
}

// Physical-state slot +0x14: the world position of a model object.
inline const Vector3* GetObjectPhysicalPosition(GameObject* p_object)
{
	PhysicalLifecycleState* state = (PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58);
	return DecompThiscall(&state->GetTransformDispatch()->m_position, state);
}

// Physical-state slot +0x20.
inline void SetObjectPhysicalPosition(GameObject* p_object, const Vector3* p_position)
{
	PhysicalLifecycleState* state = (PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58);
	DecompThiscallVoid(&state->GetTransformDispatch()->m_setPosition, state, p_position);
}

// The world position of the racer's car (or whatever it drives).
inline const Vector3* GetRacerMobilePosition(LegoRacer* p_racer)
{
	return GetObjectPhysicalPosition(p_racer->m_mobile);
}

// Racer slot +0x80: a weapon hit.
inline void HitRacer(LegoRacer* p_racer, LegoS32 p_kind, LegoFloat p_strength, const void* p_hit)
{
	const LegoRacerDispatch* dispatch = (const LegoRacerDispatch*) p_racer->m_vtable;
	DecompThiscallVoid(&dispatch->m_hit, p_racer, p_kind, p_strength, p_hit);
}

// Racer slot +0x54 and +0x58.
inline const Vector3* GetRacerPosition(LegoRacer* p_racer)
{
	const LegoRacerDispatch* dispatch = (const LegoRacerDispatch*) p_racer->m_vtable;
	return DecompThiscall(&dispatch->m_position, p_racer);
}

inline const Quaternion* GetRacerOrientation(LegoRacer* p_racer)
{
	const LegoRacerDispatch* dispatch = (const LegoRacerDispatch*) p_racer->m_vtable;
	return DecompThiscall(&dispatch->m_orientation, p_racer);
}

// The game's first float stream in [0, 1), or 0 while the random state is off.
inline LegoFloat WeaponRandomUnit()
{
	GameRandomState* state = GetGameRandomState();
	if (state->m_unk0x48 == 0) {
		return 0.0f;
	}
	GameFloatRandom* stream = &state->m_floatStreams[0];
	stream->m_frame = stream->m_multiplier * stream->m_frame + stream->m_increment;
	union {
		LegoU32 m_bits;
		LegoFloat m_value;
	} value;
	value.m_bits = (stream->m_mantissaMask & stream->m_frame) | stream->m_state;
	return value.m_value - 1.0f;
}

// Sound record slots +0x34 (start) and +0x38 (stop).
inline void PlayWeaponSound(AudioSourceRecord* p_sound)
{
	DecompThiscallVoid(&p_sound->m_vtable->m_resetPlaybackState, p_sound);
}

inline void StopWeaponSound(AudioSourceRecord* p_sound)
{
	DecompThiscallVoid(&p_sound->m_vtable->m_clearSourceFlag, p_sound);
}

// Audio service slot +0x3c.
inline void ReleaseWeaponSound(AudioService* p_audio, AudioSourceRecord* p_sound)
{
	DecompThiscallVoid(&p_audio->m_vtable->m_releaseSource, p_audio, p_sound);
}

// Queues an object on the renderer's first sorted draw list. The list later
// calls the object's slot +0x0c (kind 4) with p_argument, or draws an
// explosion-style quad (kind 3, p_object is the quad); kind 5 calls a game
// object's slot +0x34.
inline void QueueSortedDraw(LegoU32 p_kind, void* p_argument, void* p_object, LegoS32 p_sortKey)
{
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, void*, void*, LegoS32);
	DecompThiscallVoid((const Insert*) queue->m_vtable, queue, p_kind, p_argument, p_object, p_sortKey);
}

// Rounds with the default FPU mode (to nearest), as retail's fistp does.
inline LegoS32 RoundWeaponValue(LegoFloat p_value)
{
	return RoundFloatToInt(p_value);
}

// The race's racers (GameControllerSession +0x18 and +0x28). The session
// declares the list as words.
inline LegoS32 GetSessionRacerCount()
{
	return (LegoS32) g_gameControllerSession->m_unk0x18;
}

inline LegoRacer* GetSessionRacer(LegoS32 p_index)
{
	return (LegoRacer*) g_gameControllerSession->m_unk0x28[p_index];
}

// A person's controller device when it is active, else NULL (computer racers
// have none). Used for the force-feedback effects.
inline InputDeviceRecord* GetRacerActiveInputDevice(LegoRacer* p_racer)
{
	if (p_racer->m_control != 1) {
		return NULL;
	}
	InputController* controller = g_inputControllerManager->FindOrCreateController((LegoU32) p_racer, 0, FALSE, TRUE);
	if (controller == NULL) {
		return NULL;
	}
	InputDeviceRecord* device = controller->GetControllerInputDevice();
	if (device == NULL || !DecompThiscall(&device->m_vtable->isActive, device)) {
		return NULL;
	}
	return device;
}

// Input device slots +0x28 (start a rumble of the given strength), +0x34
// (a jolt) and +0x48 (stop).
inline void StartDeviceRumble(InputDeviceRecord* p_device, LegoFloat p_strength)
{
	typedef void(__fastcall * Rumble)(InputDeviceRecord*, void*, LegoU32, LegoFloat);
	DecompThiscallVoid((const Rumble*) &p_device->m_vtable->VTable0x28, p_device, 0, p_strength);
}

inline void JoltDevice(InputDeviceRecord* p_device, LegoFloat p_strength)
{
	typedef void(__fastcall * Jolt)(InputDeviceRecord*, void*, LegoFloat);
	DecompThiscallVoid((const Jolt*) &p_device->m_vtable->VTable0x34, p_device, p_strength);
}

inline void StopDeviceRumble(InputDeviceRecord* p_device)
{
	DecompThiscallVoid(&p_device->m_vtable->VTable0x48, p_device);
}

// The base weapon routines (weaponclasses.cpp).
LegoU32 __fastcall UpdateWeapon(GameObject*, void*, LegoFloat); // 481470
void __fastcall FireWeapon(GameObject*, void*, void*);          // 4814b0
void __fastcall StopWeapon(GameObject*, void*);                  // 481500

// The base weapon's Remove slot (+0x1c, retail 0x00451be0, a jump to
// 0x004bcef0): the model object's removal, shared with the pits
// (game/world/checkpoints.cpp).
void __fastcall CarDisplayModelRemove(GameObject* p_object, void*);
void __fastcall RemoveThePits(GameObject* p_object, void*);

#endif // LR2_WEAPONSLOTHELPERS_H
