#ifndef LR2_WEAPONDRAFTHELPERS_H
#define LR2_WEAPONDRAFTHELPERS_H

#include "game/objects/gamemanager.h"
#include "game/race/legoracer.h"
#include "game/state/gamerandom.h"
#include "game/weapons/weapontables.h"
#include "math/matrix3.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "physics/collision/collisioncontacts.h"
#include "physics/dynamics/physicallifecycle.h"
#include "render/buffers/rendererbuffer.h"
#include "render/core/renderer.h"
#include "scene/effects/effectexplosions.h"
#include "math/floatround.h"

// Small helpers shared by the corkscrew and bloodhound drafts. Retail writes
// all of these out in line.

// The base weapon routines (weaponclasses.cpp).
LegoU32 __fastcall UpdateWeapon(GameObject*, void*, LegoFloat); // 481470
void __fastcall FireWeapon(GameObject*, void*, void*);          // 4814b0
void __fastcall StopWeapon(GameObject*, void*);                 // 481500

// Flag 8 hides an object; clearing it also raises flag 0x2000000. Retail
// also tests for 0x2000000 after setting flag 8, which cannot apply.
inline void HideWeaponObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 8) {
		p_object->m_flags |= 8;
		if ((p_object->m_flags & 8) == 0) {
			p_object->m_flags |= 0x2000000;
		}
	}
}

inline void ShowWeaponObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 0) {
		p_object->m_flags &= ~8;
		if ((p_object->m_flags & 8) == 0) {
			p_object->m_flags |= 0x2000000;
		}
	}
}

inline void SetWeaponObjectFlag(GameObject* p_object, LegoU32 p_flag)
{
	if ((p_object->m_flags & p_flag) != p_flag) {
		p_object->m_flags |= p_flag;
	}
}

inline void HideWeaponFlags(LegoU32& p_flags)
{
	if ((p_flags & 8) != 8) {
		p_flags |= 8;
		if ((p_flags & 8) == 0) {
			p_flags |= 0x2000000;
		}
	}
}

inline void SetWeaponFlags(LegoU32& p_flags, LegoU32 p_flag)
{
	if ((p_flags & p_flag) != p_flag) {
		p_flags |= p_flag;
	}
}

inline void ShowWeaponFlags(LegoU32& p_flags)
{
	if ((p_flags & 8) != 0) {
		p_flags &= ~8;
		if ((p_flags & 8) == 0) {
			p_flags |= 0x2000000;
		}
	}
}

inline void ClearWeaponFlags(LegoU32& p_flags, LegoU32 p_flag)
{
	if ((p_flags & p_flag) != 0) {
		p_flags &= ~p_flag;
	}
}

inline void ClearWeaponObjectFlag(GameObject* p_object, LegoU32 p_flag)
{
	if ((p_object->m_flags & p_flag) != 0) {
		p_object->m_flags &= ~p_flag;
	}
}

// The physical-state slots the weapons use (table at the state's +0x00).
inline const Vector3* GetStatePosition(PhysicalLifecycleState* p_state)
{
	return DecompThiscall(&p_state->GetTransformDispatch()->m_position, p_state);
}

inline const Matrix3* GetStateRotation(PhysicalLifecycleState* p_state)
{
	return DecompThiscall(&p_state->GetTransformDispatch()->m_rotation, p_state);
}

inline const Quaternion* GetStateOrientation(PhysicalLifecycleState* p_state)
{
	return DecompThiscall(&p_state->GetTransformDispatch()->m_orientation, p_state);
}

inline void SetStatePosition(PhysicalLifecycleState* p_state, const Vector3* p_position)
{
	DecompThiscallVoid(&p_state->GetTransformDispatch()->m_setPosition, p_state, p_position);
}

inline void SetStateOrientation(PhysicalLifecycleState* p_state, const Quaternion* p_orientation)
{
	typedef void(__fastcall * SetOrientation)(PhysicalLifecycleState*, void*, const Quaternion*);
	const SetOrientation* slot = (const SetOrientation*) ((const LegoU8*) p_state->m_base.m_vtable + 0x24);
	DecompThiscallVoid(slot, p_state, p_orientation);
}

// A model object's physical state sits at +0x58 of the object.
inline PhysicalLifecycleState* GetObjectState(GameObject* p_object)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58);
}

// The weapon slots adjust the physical state back to its object
// ("sub ecx, 0x58").
inline GameObject* GetStateObject(PhysicalLifecycleState* p_state)
{
	return (GameObject*) ((LegoU8*) p_state - 0x58);
}

// Contact callbacks: the object on the other side of a contact.
inline GameObject* GetOtherContactObject(const CollisionContact* p_contact, GameObject* p_self)
{
	GameObject* other = p_contact->m_first->m_owner;
	if (other == p_self) {
		other = p_contact->m_second->m_owner;
	}
	return other;
}

// The racer slots the weapons use.
inline const LegoRacerDispatch* GetWeaponRacerDispatch(LegoRacer* p_racer)
{
	return (const LegoRacerDispatch*) p_racer->m_vtable;
}

inline const Quaternion* GetRacerOrientation(LegoRacer* p_racer)
{
	return DecompThiscall(&GetWeaponRacerDispatch(p_racer)->m_orientation, p_racer);
}

inline const Vector3* GetRacerPosition(LegoRacer* p_racer)
{
	return DecompThiscall(&GetWeaponRacerDispatch(p_racer)->m_position, p_racer);
}

// Sends a message to an object through its slot +0x3c.
inline void SendWeaponMessage(GameObject* p_target, const CharBuffer24* p_name, GameObject* p_weapon)
{
	DecompThiscallVoid(&p_target->m_vtable->m_action0x3c, p_target, (LegoU32) p_name, (LegoU32) p_weapon);
}

// Weapon object table slot +0x60 (stop).
inline void StopWeaponThroughTable(GameObject* p_weapon)
{
	typedef void(__fastcall * Action)(GameObject*, void*);
	const WeaponObjectDispatch* table = (const WeaponObjectDispatch*) p_weapon->m_vtable;
	DecompThiscallVoid((const Action*) &table->m_slots[0x60 / 4], p_weapon);
}

// Advances one float stream of the game's random state and returns a value
// in [0, 1). Retail writes this out in line.
inline LegoFloat NextWeaponRandom(GameFloatRandom* p_stream)
{
	p_stream->m_frame = p_stream->m_multiplier * p_stream->m_frame + p_stream->m_increment;
	union {
		LegoU32 m_bits;
		LegoFloat m_value;
	} number;
	number.m_bits = (p_stream->m_mantissaMask & p_stream->m_frame) | p_stream->m_state;
	return number.m_value - 1.0f;
}

// Queues a sorted draw in the renderer's first lookup table (slot 0:
// kind, 0, object, sort key). Kind 3 draws an ExplosionQuad-style polygon.
inline void QueueWeaponDraw(LegoU32 p_kind, void* p_object, LegoS32 p_sortKey)
{
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	DecompThiscallVoid((const Insert*) queue->m_vtable, queue, p_kind, (LegoU32) 0, (LegoU32) p_object, p_sortKey);
}

// fistp in the default round-to-nearest mode (math/floatround.h).
inline LegoS32 RoundWeaponFloat(LegoFloat p_value)
{
	return RoundFloatToInt(p_value);
}

// Scales each of the four colour bytes by p_level / 256 (p_level clamped
// to 0..255), as the burst and flare code does.
inline LegoU32 ScaleWeaponColor(LegoU32 p_color, LegoS32 p_level)
{
	if (p_level < 0) {
		p_level = 0;
	}
	else if (p_level > 0xff) {
		p_level = 0xff;
	}
	LegoU32 result = 0;
	for (LegoS32 shift = 0; shift < 32; shift += 8) {
		LegoU32 component = (p_color >> shift) & 0xff;
		result |= ((component * (LegoU32) p_level) >> 8) << shift;
	}
	return result;
}

#endif // LR2_WEAPONDRAFTHELPERS_H
