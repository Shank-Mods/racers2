#include "game/runtime/gamerender.h"

#include "game/objects/gamemanager.h"
#include "math/quaternion.h"
#include "math/vector3.h"

#include <stddef.h>

namespace
{

struct GameObjectTransformDispatch {
	typedef void(__fastcall* Apply)(GameObject*, void*, const Vector3*, const Quaternion*);
	void* m_unk0x00;
	Apply m_applyTransform;
};

DECOMP_STATIC_ASSERT(offsetof(GameObjectTransformDispatch, m_applyTransform) == 0x04);

} // namespace

// FUNCTION: LEGORACERS2 0x004a5780
void Quaternion::Interpolate(const Quaternion* p_first, const Quaternion* p_second, LegoFloat p_factor)
{
	Quaternion target = *p_second;
	LegoFloat dot = target.m_z * p_first->m_z;
	dot += target.m_y * p_first->m_y;
	dot += target.m_x * p_first->m_x;
	dot += target.m_w * p_first->m_w;
	if (!(dot >= 0.0f)) {
		target.m_x *= -1.0f;
		target.m_y *= -1.0f;
		target.m_z *= -1.0f;
		target.m_w *= -1.0f;
	}

	Vector3* position = (Vector3*) this;
	position->FUN_004a4ce0((const Vector3*) p_first, (const Vector3*) &target, p_factor);
	m_w = p_factor * p_first->m_w + (1.0f - p_factor) * target.m_w;
	Normalize();
}
// STUB: LEGORACERS2 0x004aa7b0
void GameManager::UpdateComponents(LegoFloat p_frameDelta)
{
	LegoBool32 interpolate = (p_frameDelta != 0.0f && p_frameDelta == p_frameDelta) ? TRUE : FALSE;

	GameObject** current = g_gameObjectsByType;
	for (LegoU32 remaining = (LegoU32) g_gameObjectsByTypeCount; remaining != 0; --remaining, ++current) {
		GameObject* object = *current;
		LegoU32 flags = object->m_flags;
		if ((flags & 0x00000008) != 0 || ((flags >> 1) & 0x00000008) != 0) {
			continue;
		}

		void* component = object->m_lifecycle0x54;
		if (component == NULL) {
			continue;
		}

		const GameObjectComponentDispatch* componentDispatch = (const GameObjectComponentDispatch*) *(void**) component;
		Vector3 previousPosition;
		Quaternion previousOrientation;
		DecompThiscallVoid(&componentDispatch->m_getTransforms, component, &previousPosition, &previousOrientation);

		flags = object->m_flags;
		if ((flags & 0x02000000) != 0) {
			object->m_flags = flags & 0xfdffffff;
			void* orientation = DecompThiscall(&componentDispatch->m_getOrientation, component);
			void* position = DecompThiscall(&componentDispatch->m_getPosition, component);
			((const GameObjectTransformDispatch*) object->m_vtable)
				->m_applyTransform(object, NULL, (const Vector3*) position, (const Quaternion*) orientation);
			DecompThiscallVoid(&componentDispatch->m_finishTransform, component);
			continue;
		}

		if (interpolate) {
			const Vector3* position = (const Vector3*) DecompThiscall(&componentDispatch->m_getPosition, component);
			Vector3 interpolatedPosition;
			interpolatedPosition.FUN_004a4ce0(&previousPosition, position, p_frameDelta);

			const Quaternion* orientation = (const Quaternion*) DecompThiscall(&componentDispatch->m_getOrientation, component);
			Quaternion interpolatedOrientation;
			interpolatedOrientation.Interpolate(&previousOrientation, orientation, p_frameDelta);
			((const GameObjectTransformDispatch*) object->m_vtable)
				->m_applyTransform(object, NULL, &interpolatedPosition, &interpolatedOrientation);
		}
		else {
			void* previousOrientation = DecompThiscall(&componentDispatch->m_getOrientation, component);
			const Vector3* position = (const Vector3*) DecompThiscall(&componentDispatch->m_getPosition, component);
			((const GameObjectTransformDispatch*) object->m_vtable)
				->m_applyTransform(object, NULL, position, (const Quaternion*) previousOrientation);
		}
	}
}
// The animation colour for a hue (0..359 degrees) at full alpha: the usual
// hue/saturation/value sectors, with saturation and value in 0..1024 fixed
// point. A hue outside 0..359 gives grey at the saturation level.
// STUB: LEGORACERS2 0x004be460
LegoU32* __stdcall BuildAnimationHueColor(LegoU32* p_color, LegoS32 p_degrees, LegoS32 p_saturation, LegoS32 p_value)
{
	LegoS32 sector = p_degrees / 60;
	LegoS32 fraction = p_degrees * 1024 / 60;
	LegoS32 green;
	sector *= 1024;
	fraction -= sector;
	LegoS32 rising;
	LegoS32 lowest = (1024 - p_saturation) * p_value / 1024;
	LegoS32 falling = (1024 - fraction * p_saturation / 1024) * p_value / 1024;
	LegoS32 red;
	rising = (1024 - (1024 - fraction) * p_saturation / 1024) * p_value / 1024;
	LegoS32 blue;
	switch (sector) {
	case 0x000:
		red = p_value;
		green = rising;
		blue = lowest;
		break;
	case 0x400:
		red = falling;
		green = p_value;
		blue = lowest;
		break;
	case 0x800:
		red = lowest;
		green = p_value;
		blue = rising;
		break;
	case 0xc00:
		red = lowest;
		green = falling;
		blue = p_value;
		break;
	case 0x1000:
		red = rising;
		blue = p_value;
		green = lowest;
		break;
	case 0x1400:
		red = p_value;
		green = lowest;
		blue = falling;
		break;
	default:
		red = p_saturation;
		green = p_saturation;
		blue = p_saturation;
		break;
	}

	LegoU8 bytes[4];
	bytes[LR2_WORD_BYTE(0)] = (LegoU8) (blue >> 2);
	bytes[LR2_WORD_BYTE(2)] = (LegoU8) (red >> 2);
	bytes[LR2_WORD_BYTE(1)] = (LegoU8) (green >> 2);
	bytes[LR2_WORD_BYTE(3)] = 0xff;
	*p_color = *(LegoU32*) bytes;
	return p_color;
}
