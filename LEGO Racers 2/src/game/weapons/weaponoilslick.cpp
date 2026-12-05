#include "game/race/legocar.h"
#include "game/race/legonormalracer.h"
#include "game/race/legoracer.h"
#include "game/session/gamecontrollersession.h"
#include "game/weapons/weaponhelpers.h"
#include "scene/terrain/terrain.h"

// The oil slick (kind 8, PS2 WeaponOilslick). Fired, it lies on the ground
// under its racer for twenty seconds, fading over the last ten; any other
// driving racer within 3.5 units has its slip timer (+0x110) set to 1.
// The constructor and setup are in weaponclasses.cpp.
struct WeaponOilslick : LegoWeapon {
	LegoU32 PlaceOilslick();
	LegoS32 m_texture;   // 0x194
	ExplosionQuad m_quad; // 0x198, 3.5 units either side of the centre
	Vector3 m_center;    // 0x208, on the ground, lifted 0.1 along the normal
	Vector3 m_normal;    // 0x214
};
DECOMP_SIZE_ASSERT(WeaponOilslick, 0x220);
DECOMP_STATIC_ASSERT(offsetof(WeaponOilslick, m_quad) == 0x198);
DECOMP_STATIC_ASSERT(offsetof(WeaponOilslick, m_center) == 0x208);

// Phases once fired (m_phase): 1 placed this frame (not drawn yet), 2 lying.
enum {
	e_oilslickPlaced = 1,
	e_oilslickLying = 2
};

// Retail 0x00533910, 0x00533914 and 0x00533918.
extern const LegoFloat g_oilslickLifetime;
extern const LegoFloat g_oilslickFadeTime;
extern const LegoFloat g_oilslickRadius;

// Set by the start-up initialiser below.
// GLOBAL: LEGORACERS2 0x005758d8
static LegoFloat g_oilslickRadiusSquared;


// FUNCTION: LEGORACERS2 0x00488950
void InitializeOilslickRadiusSquared()
{
	g_oilslickRadiusSquared = g_oilslickRadius * g_oilslickRadius;
}

struct OilslickStartup {
	OilslickStartup() { InitializeOilslickRadiusSquared(); }
};
static OilslickStartup g_oilslickStartup;

// Slot +0x58: the base hand-over, then straight to "asked to fire" (state 3)
// so the next fire request drops it. Icespikes use the same slot.
// Retail 0x00488b00. Not annotated: the address is missing from the tracked
// function inventory (see docs/fork-notes.md).
void __fastcall GiveDroppedWeaponToRacer(GameObject* p_weapon, void*, void* p_owner)
{
	FireWeapon(p_weapon, NULL, p_owner);
	((LegoWeapon*) p_weapon)->m_state = 3;
}

// Slot +0x5c: drops the slick under the racer and shows it. A racer that is
// not a car racer on the ground, or a track without terrain, stops it at once.
// STUB: LEGORACERS2 0x00488b20
void __fastcall FireOilslick(GameObject* p_weapon, void*)
{
	WeaponOilslick* slick = (WeaponOilslick*) p_weapon;
	slick->m_state = 4;
	slick->m_phase = e_oilslickPlaced;
	if (p_weapon->m_flags & 4) {
		p_weapon->m_flags &= ~4;
	}
	ShowWeaponObject(p_weapon);
	if (((WeaponOilslick*) p_weapon)->PlaceOilslick() == 0) {
		StopWeaponThroughTable(p_weapon);
	}
}

// Slot +0x60: the base stop, then hidden (flag 8) with flag 4 set.
// FUNCTION: LEGORACERS2 0x00488b70
void __fastcall StopOilslick(GameObject* p_weapon, void*)
{
	DecompThiscallFunctionVoid(&StopWeapon, p_weapon);
	if ((p_weapon->m_flags & 4) != 4) {
		p_weapon->m_flags |= 4;
	}
	HideWeaponObject(p_weapon);
}

// Slot +0x18. Once fired: counts the slick's life, fades its quad from grey
// level 255 over the last ten seconds and stops it after twenty; gives every
// other driving racer whose car is within the radius a full slip timer.
// Returns the base update's result before the slick is fired, else 1.
// STUB: LEGORACERS2 0x00488bb0
LegoU32 __fastcall UpdateOilslick(GameObject* p_weapon, void*, LegoFloat p_elapsed)
{
	LegoFloat dx;
	LegoFloat dy;
	WeaponOilslick* slick = (WeaponOilslick*) p_weapon;
	LegoU32 result = UpdateWeapon(p_weapon, NULL, p_elapsed);
	LegoRacer* racer;
	if (slick->m_state < 4) {
		return result;
	}

	if (slick->m_phase != e_oilslickLying) {
		slick->m_timer = 0.0f;
		slick->m_phase = e_oilslickLying;
	}
	else {
		slick->m_timer += p_elapsed;
		if (slick->m_timer > g_oilslickLifetime - g_oilslickFadeTime) {
			LegoS32 corner = 0;
			LegoFloat level = (1.0f - (slick->m_timer - g_oilslickFadeTime) * (1.0f / g_oilslickLifetime)) * 255.0f;
			LegoU32 color = WeaponGreyColor(WeaponColorByte(level));
			while (corner < 4) {
				slick->m_quad.m_corners[corner].m_color = color;
				corner++;
			}
			if (slick->m_timer >= g_oilslickLifetime) {
				StopWeaponThroughTable(p_weapon);
			}
		}
	}

	LegoS32 count = (LegoS32) g_gameControllerSession->m_unk0x18;
	for (LegoS32 index = 0; index < count; index++) {
		racer = (LegoRacer*) g_gameControllerSession->m_unk0x28[index];
		if (racer->m_action != 1 || racer == slick->m_owner) {
			continue;
		}
		PhysicalLifecycleState* body = (PhysicalLifecycleState*) ((LegoU8*) racer->m_mobile + 0x58);
		const Vector3* position = body->GetTransformDispatch()->m_position(body, NULL);
		dx = position->m_x - slick->m_center.m_x;
		dy = position->m_y - slick->m_center.m_y;
		LegoFloat dz = position->m_z - slick->m_center.m_z;
		if (dz * dz + (dx * dx + dy * dy) <= g_oilslickRadiusSquared && racer->m_unk0x110 < 1.0f) {
			racer->m_unk0x110 = 1.0f;
		}
	}
	return 1;
}

// Slot +0x30: queues the quad (sorted draw kind 3, fixed key 100) while the
// slick lies on the ground.
// Retail 0x00488d60. Not annotated: the address is missing from the tracked
// function inventory (see docs/fork-notes.md).
void __fastcall DrawOilslick(GameObject* p_weapon, void*)
{
	WeaponOilslick* slick = (WeaponOilslick*) p_weapon;
	if (slick->m_state == 4 && slick->m_phase != e_oilslickPlaced) {
		QueueWeaponDraw(3, &slick->m_quad, 0x64);
	}
}

// Puts the slick on the terrain under its racer: only car racers (types 1 and
// 5) whose car touched the ground last frame (drive flag 8), and only when the
// track has terrain. The quad is a square of half-diagonal 3.5 lying in the
// ground plane; returns 1 when placed.
// STUB: LEGORACERS2 0x00488d90
LegoU32 WeaponOilslick::PlaceOilslick()
{
	const LegoRacerDispatch* racerDispatch = (const LegoRacerDispatch*) m_owner->m_vtable;
	Vector3 position = *DecompThiscall(&racerDispatch->m_position, m_owner);
	// Retail starts the surface point from the position.
	Vector3 surface = position;
	if (m_owner->m_type != 1 && m_owner->m_type != 5) {
		return 0;
	}
	LegoCar* car = (LegoCar*) ((LegoNormalRacer*) m_owner)->m_car;
	if ((car->m_driveFlags & 8) == 0) {
		return 0;
	}
	Terrain* terrain = (Terrain*) g_gameControllerSession->m_unk0x48;
	if (terrain == NULL) {
		return 0;
	}
	Vector3 normal;
	terrain->ProjectToSurface(&position, &surface, &normal);
	m_center = normal;
	m_center.m_x = m_center.m_x * 0.1f;
	m_center.m_y = m_center.m_y * 0.1f;
	m_center.m_z = m_center.m_z * 0.1f;
	m_center.m_x = surface.m_x + m_center.m_x;
	m_center.m_y = surface.m_y + m_center.m_y;
	m_center.m_z = surface.m_z + m_center.m_z;
	m_normal = normal;

	// side = reference x normal, with the reference (0, 0, 1), or (0, 1, 0)
	// when the normal has no y part; forward = normal x side.
	LegoFloat referenceY = 0.0f;
	LegoFloat referenceZ = 1.0f;
	if (normal.m_y == 0.0f) {
		referenceZ = 0.0f;
		referenceY = 1.0f;
	}
	Vector3 side;
	side.m_x = referenceY * normal.m_z - referenceZ * normal.m_y;
	side.m_y = normal.m_x * referenceZ;
	side.m_z = -(normal.m_x * referenceY);
	Vector3 forward;
	forward.m_x = side.m_z * normal.m_y - side.m_y * normal.m_z;
	forward.m_y = side.m_x * normal.m_z - side.m_z * normal.m_x;
	forward.m_z = side.m_y * normal.m_x - side.m_x * normal.m_y;
	LegoFloat radius = g_oilslickRadius;
	forward.m_z = radius * forward.m_z;
	forward.m_x = forward.m_x * radius;
	forward.m_y = radius * forward.m_y;
	side.m_y = side.m_y * radius;
	side.m_x = radius * side.m_x;
	side.m_z = side.m_z * radius;

	// Corners: -forward, -side, side, forward (retail negates by multiplying
	// with -1), then moved to the centre.
	*WeaponCornerPosition(&m_quad.m_corners[3]) = forward;
	forward.m_x = forward.m_x * -1.0f;
	forward.m_y = forward.m_y * -1.0f;
	forward.m_z = forward.m_z * -1.0f;
	*WeaponCornerPosition(&m_quad.m_corners[0]) = forward;
	*WeaponCornerPosition(&m_quad.m_corners[2]) = side;
	side.m_x = side.m_x * -1.0f;
	LegoS32 corner = 0;
	side.m_y = side.m_y * -1.0f;
	side.m_z = side.m_z * -1.0f;
	*WeaponCornerPosition(&m_quad.m_corners[1]) = side;
	if (corner < 4) {
		do {
			Vector3* position = WeaponCornerPosition(&m_quad.m_corners[corner]);
			position->m_x = position->m_x + m_center.m_x;
			position->m_y = m_center.m_y + position->m_y;
			position->m_z = position->m_z + m_center.m_z;
			corner++;
		} while (corner < 4);
	}
	return 1;
}

// Defined after their users so the compiler reads them from memory, as retail does.
// GLOBAL: LEGORACERS2 0x00533910
extern const LegoFloat g_oilslickLifetime = 20.0f;
// GLOBAL: LEGORACERS2 0x00533914
extern const LegoFloat g_oilslickFadeTime = 10.0f;
// GLOBAL: LEGORACERS2 0x00533918
extern const LegoFloat g_oilslickRadius = 3.5f;
