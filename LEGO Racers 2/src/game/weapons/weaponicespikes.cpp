#include "core/strings/charbuffer24.h"
#include "game/objects/gameeventnames.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/race/legoracer.h"
#include "game/weapons/weaponhelpers.h"
#include "math/quaternion.h"
#include "physics/collision/collisioncontacts.h"

// The model object's removal, shared with the pits (game/world/checkpoints.cpp).
void __fastcall RemoveThePits(GameObject*, void*);

// The ice spikes (kind 9, PS2 WeaponIcespikes), the berg racer's weapon.
// Fired, a spike model rises out of the ground at the racer's feet, stands
// for five seconds and sinks again. A racer that drives into it is sent
// "HIT AN ICE SPIKE" and the spike shatters into sixteen falling, spinning
// triangles built from the shared spike shape (weaponclasses.cpp).
// The constructor and setup are in weaponclasses.cpp.

// One shard: a three-corner quad record (drawn as sorted kind 3), its pivot,
// velocity and spin about the x axis.
struct IceSpikeShard {
	LegoU32 m_unk0x00;                // 0x00, 2 from the constructor
	LegoU32 m_drawMode;               // 0x04, 2 from the setup
	LegoU16 m_unk0x08;                // 0x08
	undefined m_unk0x0a[2];           // 0x0a
	LegoS32 m_texture;                // 0x0c
	ExplosionQuadCorner m_corners[3]; // 0x10
	Vector3 m_position;               // 0x58
	Vector3 m_unk0x64;                // 0x64
	Vector3 m_velocity;               // 0x70
	LegoFloat m_spinSine;             // 0x7c
	LegoFloat m_spinCosine;           // 0x80
};
DECOMP_SIZE_ASSERT(IceSpikeShard, 0x84);

struct WeaponIcespikes : LegoWeapon {
	LegoU32 PlaceIceSpikes();
	LegoS32 m_texture;            // 0x194
	IceSpikeShard m_shards[16];   // 0x198
	LegoFloat m_height;           // 0x9d8, how far the spike stands out of the ground
	Vector3 m_base;               // 0x9dc, the spike's ground point
	Vector3 m_top;                // 0x9e8, the base raised by m_height: the model's position
	LegoU32 m_shardColor;         // 0x9f4
};
DECOMP_SIZE_ASSERT(WeaponIcespikes, 0x9f8);
DECOMP_STATIC_ASSERT(offsetof(WeaponIcespikes, m_height) == 0x9d8);
DECOMP_STATIC_ASSERT(offsetof(WeaponIcespikes, m_shardColor) == 0x9f4);

// Phases once fired (m_phase).
enum {
	e_icespikesPlaced = 1,
	e_icespikesRising = 2,
	e_icespikesStanding = 3,
	e_icespikesSinking = 4,
	e_icespikesShattered = 5
};

extern Vector3 g_icespikeShape[16][4]; // weaponclasses.cpp

void __fastcall ShatterIceSpikes(GameObject*, void*);

// Retail 0x0043e9b0 and 0x0043e9c0: the berg racer's ground point and ground
// normal (two vectors in the object at racer +0x1f4). The berg racer is not
// recovered, so they are read by offset here.
static const Vector3* GetBergRacerGroundPoint(LegoRacer* p_racer)
{
	LegoU8* mobile = *(LegoU8**) ((LegoU8*) p_racer + 0x1f4);
	return (const Vector3*) (mobile + 0x2dc);
}

static const Vector3* GetBergRacerGroundNormal(LegoRacer* p_racer)
{
	LegoU8* mobile = *(LegoU8**) ((LegoU8*) p_racer + 0x1f4);
	return (const Vector3*) (mobile + 0x2ac);
}

// Weapon slot +0x54 of the slizer, oil slick and ice spikes: the time the
// race HUD bases its weapon flash on.
// Retail 0x00485d30. Not annotated: the address is missing from the tracked
// function inventory (see docs/fork-notes.md).
LegoFloat __fastcall GetWeaponFlashTimeOne(GameObject*, void*)
{
	return 1.0f;
}

// Slot +0x1c of the oil slick and the ice spikes: the model object's removal,
// then releases the texture at +0x194.
// FUNCTION: LEGORACERS2 0x00485f90
void __fastcall RemoveWeaponWithTexture(GameObject* p_weapon, void*)
{
	DecompThiscallFunctionVoid(&RemoveThePits, p_weapon);
	g_displayRenderer->ReleaseTextureResourceReference(WeaponField<LegoS32>(p_weapon, 0x194), 1);
}

// Slot +0x5c: puts the spike under the racer, shows it, makes it solid and
// keeps it from colliding with its own racer (the racer's collision group,
// +0x60, goes into the body's group word at +0xf4). A failed placement
// stops it at once.
// STUB: LEGORACERS2 0x00485fb0
void __fastcall FireIceSpikes(GameObject* p_weapon, void*)
{
	WeaponIcespikes* spikes = (WeaponIcespikes*) p_weapon;
	spikes->m_state = 4;
	if (((WeaponIcespikes*) p_weapon)->PlaceIceSpikes() == 0) {
		StopWeaponThroughTable(p_weapon);
		return;
	}
	spikes->m_phase = e_icespikesPlaced;
	if (p_weapon->m_flags & 4) {
		p_weapon->m_flags &= ~4;
	}
	ShowWeaponObject(p_weapon);
	if (p_weapon->m_flags & 2) {
		p_weapon->m_flags &= ~2;
	}
	spikes->m_body.m_parentValue = spikes->m_owner->m_unk0x60;
	spikes->WakeWeaponCollision();
}

// Slot +0x60: the base stop, then flags 4, 8 (hidden) and 2.
// FUNCTION: LEGORACERS2 0x00486030
void __fastcall StopIceSpikes(GameObject* p_weapon, void*)
{
	DecompThiscallFunctionVoid(&StopWeapon, p_weapon);
	if ((p_weapon->m_flags & 4) != 4) {
		p_weapon->m_flags |= 4;
	}
	HideWeaponObject(p_weapon);
	if ((p_weapon->m_flags & 2) != 2) {
		p_weapon->m_flags |= 2;
	}
}

// Slot +0x18. Once fired the spike rises 5 units in half a second (its base
// shaking by up to 0.05 sideways), stands five seconds and sinks over two,
// then stops. Shattered, its shards fly and spin for 1.4 seconds, fading
// out over the last 0.4. Every frame the model is moved to the top point
// worked out from the previous frame's height. Returns the base update's
// result before firing, else 1.
// The spike timings, size and shatter spreads are named constants in retail
// (0x0053373c..0x0053375c), read from memory; defined at the end of the file.
extern const LegoFloat g_iceSpikesRiseTime;
extern const LegoFloat g_iceSpikesStandTime;
extern const LegoFloat g_iceSpikesSinkTime;
extern const LegoFloat g_iceSpikesShatterTime;
extern const LegoFloat g_iceSpikesHeight;
extern const LegoFloat g_iceSpikesBuryDepth;
extern const LegoFloat g_iceSpikesCornerJitter;
extern const LegoFloat g_iceSpikesShardSpeed;
extern const LegoFloat g_iceSpikesShardSpin;

// STUB: LEGORACERS2 0x00486080
LegoU32 __fastcall UpdateIceSpikes(GameObject* p_weapon, void*, LegoFloat p_elapsed)
{
	WeaponIcespikes* spikes = (WeaponIcespikes*) p_weapon;
	LegoU32 result = DecompThiscallFunction(&UpdateWeapon, p_weapon, p_elapsed);
	if (spikes->m_state < 4) {
		return result;
	}

	spikes->m_top = spikes->m_base;
	spikes->m_top.m_y += spikes->m_height;
	switch (spikes->m_phase) {
	case e_icespikesRising:
		spikes->m_timer += p_elapsed;
		spikes->m_height = 1.0f / g_iceSpikesRiseTime * spikes->m_timer * g_iceSpikesHeight;
		if (spikes->m_timer > g_iceSpikesRiseTime) {
			spikes->m_timer = 0.0f;
			spikes->m_phase = e_icespikesStanding;
			spikes->m_height = g_iceSpikesHeight;
		}
		spikes->m_base.m_x += NextWeaponRandomSpread(0.05f);
		spikes->m_base.m_z += NextWeaponRandomSpread(0.05f);
		break;
	case e_icespikesStanding:
		spikes->m_timer += p_elapsed;
		if (spikes->m_timer > g_iceSpikesStandTime) {
			spikes->m_timer = 0.0f;
			spikes->m_phase = e_icespikesSinking;
		}
		break;
	case e_icespikesSinking:
		spikes->m_timer += p_elapsed;
		spikes->m_height = (1.0f - 1.0f / g_iceSpikesSinkTime * spikes->m_timer) * g_iceSpikesHeight;
		if (spikes->m_timer > g_iceSpikesSinkTime) {
			StopWeaponThroughTable(p_weapon);
		}
		break;
	case e_icespikesShattered: {
		spikes->m_timer += p_elapsed;
		LegoFloat timer = spikes->m_timer;
		spikes->m_height = (1.0f - 2.0f / g_iceSpikesSinkTime * timer) * g_iceSpikesHeight;
		if (spikes->m_height < 0.0f) {
			spikes->m_height = 0.0f;
		}
		if (timer > g_iceSpikesShatterTime) {
			StopWeaponThroughTable(p_weapon);
		}
		LegoFloat level = 2.0f - 2.0f / g_iceSpikesSinkTime * spikes->m_timer;
		if (level > 1.0f) {
			level = 1.0f;
		}
		spikes->m_shardColor = WeaponGreyColor(WeaponColorByte(level * 255.0f));

		// Retail keeps each shard's step in the body's linear velocity
		// (+0x118) while it works; the last shard's step is left there.
		Vector3* step = &spikes->m_body.m_linearVelocity;
		for (LegoS32 index = 0; index < 16; index++) {
			IceSpikeShard* shard = &spikes->m_shards[index];
			step->m_x = shard->m_velocity.m_x * p_elapsed;
			step->m_y = shard->m_velocity.m_y * p_elapsed;
			step->m_z = shard->m_velocity.m_z * p_elapsed;
			Vector3 pivot = shard->m_position;
			LegoFloat sine = shard->m_spinSine;
			LegoFloat cosine = shard->m_spinCosine;
			for (LegoS32 corner = 0; corner < 3; corner++) {
				Vector3* position = WeaponCornerPosition(&shard->m_corners[corner]);
				LegoFloat dx = position->m_x - pivot.m_x;
				LegoFloat dy = position->m_y - pivot.m_y;
				LegoFloat dz = position->m_z - pivot.m_z;
				LegoFloat turnedY = dy * cosine - dz * sine;
				LegoFloat turnedZ = dz * cosine + dy * sine;
				position->m_x = dx + pivot.m_x + step->m_x;
				position->m_y = pivot.m_y + turnedY + step->m_y;
				position->m_z = pivot.m_z + turnedZ + step->m_z;
			}
			shard->m_position.m_x = step->m_x + shard->m_position.m_x;
			shard->m_position.m_y = step->m_y + shard->m_position.m_y;
			shard->m_position.m_z = step->m_z + shard->m_position.m_z;
			shard->m_velocity.m_y += g_physicalLifecycleGravity * p_elapsed;
			for (LegoS32 colored = 0; colored < 3; colored++) {
				shard->m_corners[colored].m_color = spikes->m_shardColor;
			}
		}
		break;
	}
	default:
		spikes->m_timer = 0.0f;
		spikes->m_phase = e_icespikesRising;
		break;
	}

	PhysicalLifecycleState* body = &spikes->m_body;
	DecompThiscallVoid(&body->GetTransformDispatch()->m_setPosition, body, &spikes->m_top);
	return 1;
}

// Slot +0x30: nothing until the spike starts rising; the model while it
// stands, the sixteen shards (sorted kind 3, fixed key 100) once shattered.
// Retail 0x004864c0. Not annotated: the address is missing from the tracked
// function inventory (see docs/fork-notes.md).
void __fastcall DrawIceSpikes(GameObject* p_weapon, void*)
{
	WeaponIcespikes* spikes = (WeaponIcespikes*) p_weapon;
	if (spikes->m_state != 4 || spikes->m_phase <= e_icespikesPlaced) {
		return;
	}
	if (spikes->m_phase < e_icespikesShattered) {
		GameObjectBaseDrawChild(p_weapon, NULL);
		return;
	}
	for (LegoS32 index = 0; index < 16; index++) {
		QueueWeaponDraw(3, &spikes->m_shards[index], 0x64);
	}
}

// Places the spike at the berg racer's ground point (only racer type 4, and
// only within 8 units of the racer), 7 units under the surface with no
// height, facing +z with the ground normal as its up. Returns 1 when placed.
// STUB: LEGORACERS2 0x00486510
LegoU32 WeaponIcespikes::PlaceIceSpikes()
{
	LegoRacer* owner = m_owner;
	if (owner->m_type != 4) {
		return 0;
	}
	const LegoRacerDispatch* racerDispatch = (const LegoRacerDispatch*) owner->m_vtable;
	Vector3 position = *DecompThiscall(&racerDispatch->m_position, owner);
	Vector3 ground = *GetBergRacerGroundPoint(owner);
	Vector3 up = *GetBergRacerGroundNormal(owner);
	LegoFloat dx = position.m_x - ground.m_x;
	LegoFloat dy = position.m_y - ground.m_y;
	LegoFloat dz = position.m_z - ground.m_z;
	if (dx * dx + dy * dy + dz * dz > 64.0f) {
		return 0;
	}

	PhysicalLifecycleState* body = &m_body;
	m_base = ground;
	m_height = 0.0f;
	m_base.m_y = m_base.m_y - (g_iceSpikesHeight + g_iceSpikesBuryDepth);
	DecompThiscallVoid(&body->GetTransformDispatch()->m_setPosition, body, &m_base);

	// Retail keeps these two as function-local statics (0x005744c0 and
	// 0x005744d0, guard byte 0x0057419c).
	Vector3 forward;
	forward.m_x = 0.0f;
	forward.m_y = 0.0f;
	forward.m_z = 1.0f;
	Vector3 origin;
	origin.m_x = 0.0f;
	origin.m_y = 0.0f;
	origin.m_z = 0.0f;
	Quaternion orientation;
	orientation.LookAt(&forward, &origin, &up, 0);
	// Physical-state slot +0x24 sets the orientation.
	typedef void(__fastcall * SetOrientation)(PhysicalLifecycleState*, void*, const Quaternion*);
	const SetOrientation* slots = (const SetOrientation*) body->GetTransformDispatch();
	DecompThiscallVoid(&slots[0x24 / 4], body, &orientation);
	return 1;
}

// Breaks the spike: phase 5, no collision, and each shard set from its
// sixteenth of the spike shape at the top point with every corner moved by
// up to 0.2 per axis, a random velocity (up to 3 sideways, 6 up or down) and
// a spin of up to 0.08 radians per frame.
// STUB: LEGORACERS2 0x00486700
void __fastcall ShatterIceSpikes(GameObject* p_weapon, void*)
{
	LegoFloat z;
	IceSpikeShard* shard;
	WeaponIcespikes* spikes = (WeaponIcespikes*) p_weapon;
	Vector3* position;
	spikes->m_phase = e_icespikesShattered;
	spikes->m_timer = 0.0f;
	spikes->SleepWeaponCollision();
	LegoS32 index = 0;
	while (index < 16) {
		const Vector3* shape = g_icespikeShape[index];
		shard = &spikes->m_shards[index];
		shard->m_position = shape[0];
		shard->m_position.m_x += spikes->m_top.m_x;
		LegoS32 corner;
		shard->m_position.m_y += spikes->m_top.m_y;
		corner = 0;
		shard->m_position.m_z += spikes->m_top.m_z;
		while (corner < 3) {
			Vector3 point = shape[corner];
			point.m_x += NextWeaponRandomSpread(g_iceSpikesCornerJitter);
			point.m_y += NextWeaponRandomSpread(g_iceSpikesCornerJitter);
			z = NextWeaponRandomSpread(g_iceSpikesCornerJitter) + point.m_z;
			position = WeaponCornerPosition(&shard->m_corners[corner]);
			position->m_x = point.m_x + spikes->m_top.m_x;
			position->m_y = point.m_y + spikes->m_top.m_y;
			corner++;
			position->m_z = z + spikes->m_top.m_z;
		}
		shard->m_velocity.m_x = NextWeaponRandomSpread(g_iceSpikesShardSpeed);
		shard->m_velocity.m_y = NextWeaponRandomSpread(g_iceSpikesShardSpeed + g_iceSpikesShardSpeed);
		shard->m_velocity.m_z = NextWeaponRandomSpread(g_iceSpikesShardSpeed);
		LegoFloat spin = NextWeaponRandomSpread(g_iceSpikesShardSpin);
		index++;
		shard->m_spinSine = (LegoFloat) sin(spin);
		shard->m_spinCosine = (LegoFloat) cos(spin);
	}
}

// Physical-state slot +0x34 (contact): when the other object's body is
// active, sends it "HIT AN ICE SPIKE" with the weapon and shatters the
// spike; returns 0 then, 1 when the contact is ignored.
// Retail 0x00486a20. Not annotated: the address is missing from the tracked
// function inventory (see docs/fork-notes.md).
LegoU32 __fastcall IceSpikesLifecycleContact(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact)
{
	GameObject* spikes = (GameObject*) ((LegoU8*) p_state - 0x58);
	GameObject* other = p_contact->m_first->m_owner;
	if (other == spikes) {
		other = p_contact->m_second->m_owner;
	}
	GameLifecycleComponent* lifecycle = other->m_lifecycle0x54;
	if (DecompThiscall(&lifecycle->m_vtable->m_isActive, lifecycle, 0) == 0) {
		return 1;
	}
	other->m_vtable->m_action0x3c(other, NULL, (LegoU32) &g_hitIceSpikeEventName, (LegoU32) spikes);
	ShatterIceSpikes(spikes, NULL);
	return 0;
}

// Defined after their users so the compiler reads them from memory, as retail
// does. Rising takes 0.5 s, the spike stands 5 s and sinks over 2 s; a
// shattered spike is removed after 1.4 s.
// GLOBAL: LEGORACERS2 0x0053373c
extern const LegoFloat g_iceSpikesRiseTime = 0.5f;
// GLOBAL: LEGORACERS2 0x00533740
extern const LegoFloat g_iceSpikesStandTime = 5.0f;
// GLOBAL: LEGORACERS2 0x00533744
extern const LegoFloat g_iceSpikesSinkTime = 2.0f;
// GLOBAL: LEGORACERS2 0x00533748
extern const LegoFloat g_iceSpikesShatterTime = 1.4f;
// The spike height, also read by InitializeWeaponIcespikes (weaponclasses.cpp)
// for the shared spike shape.
// GLOBAL: LEGORACERS2 0x0053374c
extern const LegoFloat g_iceSpikesHeight = 5.0f;
// How far below the ground point a placed spike starts (plus its height).
// GLOBAL: LEGORACERS2 0x00533750
extern const LegoFloat g_iceSpikesBuryDepth = 2.0f;
// GLOBAL: LEGORACERS2 0x00533754
extern const LegoFloat g_iceSpikesCornerJitter = 0.2f;
// GLOBAL: LEGORACERS2 0x00533758
extern const LegoFloat g_iceSpikesShardSpeed = 3.0f;
// GLOBAL: LEGORACERS2 0x0053375c
extern const LegoFloat g_iceSpikesShardSpin = 0.08f;
