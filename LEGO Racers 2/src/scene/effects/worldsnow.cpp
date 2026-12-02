#include "audio/reverb/reverbmanager.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/state/gamerandom.h"
#include "math/matrix3.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "physics/dynamics/physicallifecycle.h"
#include "physics/timing/simulationtiming.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "scene/camera/gamecameraregistry.h"
#include "scene/effects/effectsystems.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <math.h>
#include <new.h>
#include <stddef.h>
#include <string.h>

// Snow ("cWorldSnow", type 9; PS2 WorldSnow), the Arctic weather. It has the
// shape of cWorldRain (worldrain.cpp): every active camera (at most four) gets
// its own snow system, sharing the record's flake count between them and
// scaling it with the detail level the same way.
//
// A snow system takes its flakes from the particle pool (half drawn with
// snowflake1, half with snowflake2) and keeps them in a 50-unit box 25 units
// ahead of its camera, wrapping flakes that leave the box to the other side.
// Each flake drifts with its own small random velocity plus a shared wind
// that now and then turns towards a new random direction. The snow fades in
// while the camera is outdoors and out while it is not, and flakes land on
// the camera lens as spinning overlay sprites when it drives into the snow
// or looks up into it.

static const LegoS32 c_worldSnowCameras = 4;
static const LegoS32 c_worldSnowLensFlakes = 15;

// Retail .rdata 0x00532acc.
static const LegoFloat c_worldSnowPi = 3.14159274f;

// The record of a snow object.
struct WorldSnowTemplate {
	GameObjectTemplate m_base; // 0x00
	LegoS32 m_flakeCount;      // 0x34, flakes in all; each camera gets a share
	LegoU32 m_straightFall;    // 0x38, see WorldSnowSystem::m_straightFall
};
DECOMP_SIZE_ASSERT(WorldSnowTemplate, 0x3c);

// A snowflake on the camera lens: one overlay sprite (snowflake1, mode 2)
// that slides down as it swells and shrinks at random, spins, and fades with
// its life.
struct WorldSnowLensFlake {
	LegoFloat RandomPosition();
	void Start(LegoFloat p_aspect);

	GlobalOverlaySprite* m_sprite; // 0x00
	LegoS32 m_age;                 // 0x04, updates since the size target was chosen
	LegoS32 m_size;                // 0x08, moves one step a frame towards m_targetSize
	LegoS32 m_targetSize;          // 0x0c, 2..3
	LegoS32 m_life;                // 0x10, updates left; also the sprite's brightness
	LegoU32 m_active;              // 0x14
	LegoFloat m_spin;              // 0x18, -1..1, scales the turn per update
};
DECOMP_SIZE_ASSERT(WorldSnowLensFlake, 0x1c);

// One camera's snow (table 0x00532ad8, derived from the effect system base
// 0x00532a3c).
struct WorldSnowSystem {
	WorldSnowSystem(WorldSnowTemplate* p_template, GameObject* p_camera);
	LegoFloat RandomOffset();
	void RandomVelocity(Vector3* p_velocity);
	void ScatterFlakes();

	const EffectSystemDispatch* m_vtable;                    // 0x00
	GameObject* m_camera;                                    // 0x04
	EffectParticle** m_flakes;                               // 0x08, particle pool records
	LegoS32 m_count;                                         // 0x0c, always even
	LegoS32 m_textures[2];                                   // 0x10: snowflake1, snowflake2
	Vector3 m_center;                                        // 0x18, middle of the box the flakes fill
	Vector3 m_lastEye;                                       // 0x24, camera position at the last update
	Vector3 m_wind;                                          // 0x30, part of every flake's velocity
	Vector3 m_windStep;                                      // 0x3c, added to m_wind while a gust lasts
	LegoS32 m_gustTimer;                                     // 0x48, -300 when a new gust may start
	LegoU32 m_straightFall;                                  // 0x4c, see below
	LegoU32 m_outdoors;                                      // 0x50
	LegoFloat m_intensity;                                   // 0x54, 0..1
	LegoFloat m_lensFlakeAspect;                             // 0x58, camera +0x1b8 over +0x1bc
	WorldSnowLensFlake m_lensFlakes[c_worldSnowLensFlakes]; // 0x5c
};
DECOMP_SIZE_ASSERT(WorldSnowSystem, 0x200);
DECOMP_STATIC_ASSERT(offsetof(WorldSnowSystem, m_center) == 0x18);
DECOMP_STATIC_ASSERT(offsetof(WorldSnowSystem, m_gustTimer) == 0x48);
DECOMP_STATIC_ASSERT(offsetof(WorldSnowSystem, m_lensFlakeAspect) == 0x58);
DECOMP_STATIC_ASSERT(offsetof(WorldSnowSystem, m_lensFlakes) == 0x5c);

// m_straightFall: when 1, flakes fall straight down at 0.1 a frame and gusts
// fall at 0.15 instead of 0.1. The constructor copies it from the record but
// the setup slot clears it again, so in retail it is always 0 at run time.

// The object has the same layout as WorldRain up to its record copy, so the
// rain object's update (0x0046d6f0) and draw (0x0046ead0) bodies serve both.
struct WorldSnow : GameObject {
	WorldSnow(WorldSnowTemplate* p_template);

	WorldSnowSystem* m_systems[c_worldSnowCameras]; // 0x58
	LegoS32 m_count;                                // 0x68, cameras with snow
	WorldSnowTemplate m_data;                       // 0x6c, copy of the record; the flake count per camera after setup
};
DECOMP_SIZE_ASSERT(WorldSnow, 0xa8);
DECOMP_STATIC_ASSERT(offsetof(WorldSnow, m_systems) == 0x58);
DECOMP_STATIC_ASSERT(offsetof(WorldSnow, m_count) == 0x68);
DECOMP_STATIC_ASSERT(offsetof(WorldSnow, m_data) == 0x6c);

// Two pi, set by the static initializer at 0x0046d7e0. The snow code does not
// read it.
// GLOBAL: LEGORACERS2 0x00571b98
LegoFloat g_worldSnowTwoPi = c_worldSnowPi * 2.0f;

void __fastcall InitializeWorldSnowSystem(void* p_object, void*);
LegoU32 __fastcall UpdateWorldSnowSystem(void* p_object, void*);
void __fastcall DrawWorldSnowSystem(void* p_object, void*);
void __fastcall RenderWorldSnowSystem(void* p_object, void*, LegoU32);
void __fastcall ShutdownWorldSnowSystem(void* p_object, void*);

// Retail table 0x00532ad8.
static const EffectSystemDispatch g_worldSnowSystemDispatch = {
	&InitializeWorldSnowSystem,
	EFFECT_SLOT(&UpdateWorldSnowSystem),
	&DrawWorldSnowSystem,
	EFFECT_SLOT(&RenderWorldSnowSystem),
	&ShutdownWorldSnowSystem
};

void __fastcall InitializeWorldSnow(GameObject* p_object, void*);
void __fastcall RemoveWorldSnow(GameObject* p_object, void*);

// Shared with cWorldRain (worldrain.cpp): they only walk m_count and
// m_systems, which sit at the same offsets in both objects.
LegoU32 __fastcall UpdateWorldRain(GameObject* p_object, void*, LegoU32);
void __fastcall DrawWorldRain(GameObject* p_object, void*);

// Retail table 0x00532af4. The update slot (0x0046d6f0) and the draw slot
// (0x0046ead0) are the rain object's.
static const GameObjectDispatchView g_worldSnowDispatch = {
	&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeWorldSnow,
	&GameObjectBaseZero,
	&UpdateWorldRain,
	&RemoveWorldSnow,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&DrawWorldRain,
	&GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

// Retail converts with fistp in the FPU's current rounding mode (round to
// nearest, ties to even, by default); this rounds ties up instead.
static LegoS32 RoundWorldSnowValue(LegoFloat p_value)
{
	return (LegoS32) floor(p_value + 0.5f);
}

static inline GameFloatRandom* WorldSnowRandomStream()
{
	return &GetGameRandomState()->m_floatStreams[1];
}

// A value in [0, 1) from the second float stream; retail writes this out in
// line at most uses.
static inline LegoFloat NextWorldSnowRandom()
{
	GameFloatRandom* stream = WorldSnowRandomStream();
	stream->m_frame = stream->m_multiplier * stream->m_frame + stream->m_increment;
	LegoU32 bits = (stream->m_mantissaMask & stream->m_frame) | stream->m_state;
	LegoFloat value;
	memcpy(&value, &bits, sizeof(value));
	return value - 1.0f;
}

static inline PhysicalLifecycleState* WorldSnowCameraState(GameObject* p_camera)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_camera + 0x58);
}

static inline const Vector3* GetWorldSnowCameraPosition(GameObject* p_camera)
{
	PhysicalLifecycleState* state = WorldSnowCameraState(p_camera);
	return state->GetTransformDispatch()->m_position(state, NULL);
}

static inline const Matrix3* GetWorldSnowCameraRotation(GameObject* p_camera)
{
	PhysicalLifecycleState* state = WorldSnowCameraState(p_camera);
	return state->GetTransformDispatch()->m_rotation(state, NULL);
}

// Snow falls only while the camera is outdoors: not in a covered terrain
// region (terrain +0x0c is 1 there) and outside every reverb area.
static inline void RefreshWorldSnowOutdoors(WorldSnowSystem* p_snow)
{
	void* terrain = g_unk0x0067bafc;
	if (terrain != NULL) {
		p_snow->m_outdoors = *(LegoU32*) ((LegoU8*) terrain + 0x0c) != 1;
	}
	if (p_snow->m_outdoors == 1) {
		p_snow->m_outdoors =
			((ReverbManager*) g_gameController.m_reverbManager)->CameraHasNoVolume(p_snow->m_camera);
	}
}

// Four equal colour bytes.
static inline LegoU32 WorldSnowGrey(LegoU8 p_value)
{
	LegoU32 color;
	LegoU8* bytes = (LegoU8*) &color;
	bytes[3] = p_value;
	bytes[0] = p_value;
	bytes[1] = p_value;
	bytes[2] = p_value;
	return color;
}

// The lens sprite's turn is a float kept in the overlay word at +0x44 (the
// field GlobalOverlaySprite calls m_type); SetType stores the word as given.
static inline LegoFloat GetWorldSnowSpriteTurn(const GlobalOverlaySprite* p_sprite)
{
	LegoFloat turn;
	memcpy(&turn, &p_sprite->m_type, sizeof(turn));
	return turn;
}

static inline void SetWorldSnowSpriteTurn(GlobalOverlaySprite* p_sprite, LegoFloat p_turn)
{
	LegoU32 word;
	memcpy(&word, &p_turn, sizeof(word));
	p_sprite->SetType(word);
}

// A lens position, -0.12 to 1.08 of the screen. Retail calls it on the lens
// flake but does not read it.
// STUB: LEGORACERS2 0x0046d7f0
LegoFloat WorldSnowLensFlake::RandomPosition()
{
	return (NextWorldSnowRandom() - 0.1f) * 1.2f;
}

// STUB: LEGORACERS2 0x0046d830
WorldSnowSystem::WorldSnowSystem(WorldSnowTemplate* p_template, GameObject* p_camera)
{
	m_vtable = &g_effectSystemBaseDispatch;
	m_flakes = NULL;
	m_count = 0;
	for (LegoS32 index = 0; index < c_worldSnowLensFlakes; index++) {
		m_lensFlakes[index].m_sprite = NULL;
	}
	m_vtable = &g_worldSnowSystemDispatch;
	m_count = p_template->m_flakeCount & ~1;
	m_straightFall = p_template->m_straightFall;
	m_camera = p_camera;
}

// Puts the flake on the lens at a random place, 0.05 to 0.08 of the screen
// wide (and p_aspect times that high), at a random turn, with a life of 150
// to 250 updates and a random spin.
// STUB: LEGORACERS2 0x0046d880
void WorldSnowLensFlake::Start(LegoFloat p_aspect)
{
	LegoFloat size = NextWorldSnowRandom() * 0.03f + 0.05f;
	LegoFloat first = RandomPosition();
	LegoFloat second = RandomPosition();
	LegoFloat position[2];
	position[0] = second;
	position[1] = first;
	m_sprite->SetPosition(position);
	LegoFloat extent[2];
	extent[0] = size;
	extent[1] = size * p_aspect;
	m_sprite->SetSize(extent);
	SetWorldSnowSpriteTurn(m_sprite, NextWorldSnowRandom() * (c_worldSnowPi + c_worldSnowPi));
	m_life = RoundWorldSnowValue(NextWorldSnowRandom() * 100.0f + 150.0f);
	LegoFloat spin = NextWorldSnowRandom();
	m_size = 0;
	m_age = 0;
	m_targetSize = 0;
	m_spin = (spin + spin) - 1.0f;
}

// An offset of -25 to 25 units. Retail calls it on the system but does not
// read it.
// STUB: LEGORACERS2 0x0046d9e0
LegoFloat WorldSnowSystem::RandomOffset()
{
	return (NextWorldSnowRandom() - 0.5f) * 50.0f;
}

// Retail 0x0046da20 (slot 0; inside the inventory entry at 0x0046d9e0).
// Loads the two flake textures, takes as many particle pool records as it
// can up to the flake count (keeping an even number), scatters them, and
// creates the lens flake sprites (all hidden).
void __fastcall InitializeWorldSnowSystem(void* p_object, void*)
{
	WorldSnowSystem* snow = (WorldSnowSystem*) p_object;

	// The sprite parameters (GlobalOverlaySprite from +0x04): rectangle,
	// clip rectangle, tile size, colour, texture, UV rectangle, turn, mode,
	// two more words, alignment, one more word. Retail leaves the tile size
	// unset; it is cleared here.
	LegoU32 parameters[21];
	LegoFloat* values = (LegoFloat*) parameters;
	values[0] = 0.0f;
	values[1] = 0.0f;
	values[2] = 0.0f;
	values[3] = 0.0f;
	values[4] = 0.0f;
	values[5] = 0.0f;
	values[6] = 1.0f;
	values[7] = 1.0f;
	parameters[8] = 0;
	parameters[9] = 0;
	parameters[10] = 0xffffffff;
	parameters[11] = 0;
	parameters[16] = 0;
	parameters[17] = 0;
	parameters[18] = 0;
	parameters[19] = 0;
	parameters[20] = 0;

	snow->m_center.m_x = 0.0f;
	snow->m_center.m_y = 0.0f;
	snow->m_center.m_z = 0.0f;
	snow->m_lastEye.m_x = 0.0f;
	snow->m_lastEye.m_y = 0.0f;
	snow->m_lastEye.m_z = 0.0f;
	snow->m_gustTimer = -300;
	snow->m_straightFall = 0;
	snow->m_outdoors = 1;
	snow->m_intensity = 1.0f;
	snow->m_wind.m_x = 0.0f;
	snow->m_wind.m_y = -0.1f;
	snow->m_wind.m_z = 0.0f;
	LegoU8* camera = (LegoU8*) snow->m_camera;
	snow->m_lensFlakeAspect = (LegoFloat) *(LegoS32*) (camera + 0x1b8) / *(LegoS32*) (camera + 0x1bc);
	snow->m_textures[0] = g_displayRenderer->CreateTextureResource(
		"game data\\arctic\\textures\\snowflakes\\snowflake1.tga",
		0,
		-1,
		1,
		1
	);
	snow->m_textures[1] = g_displayRenderer->CreateTextureResource(
		"game data\\arctic\\textures\\snowflakes\\snowflake2.tga",
		0,
		-1,
		1,
		1
	);

	snow->m_flakes =
		(EffectParticle**) GetMemoryHeap()->Allocate(snow->m_count * sizeof(EffectParticle*), "Snow particles");
	LegoS32 taken = 0;
	while (taken < snow->m_count) {
		EffectParticle* flake = (EffectParticle*) g_foyerSceneCirclePool.AllocateRecord();
		if (flake == NULL) {
			break;
		}
		snow->m_flakes[taken++] = flake;
	}
	if (taken & 1) {
		taken--;
		g_foyerSceneCirclePool.FreeRecord(snow->m_flakes[taken]);
	}
	snow->m_count = taken;
	snow->ScatterFlakes();

	// The lens flakes: whole-texture snowflake1 sprites, mode 2, alignment 3.
	parameters[11] = (LegoU32) snow->m_textures[0];
	values[12] = 0.0f;
	values[13] = 0.0f;
	values[14] = 1.0f;
	values[15] = 1.0f;
	parameters[10] = 0xffffffff;
	parameters[18] = 0;
	parameters[17] = 2;
	parameters[19] = 3;
	WorldSnowLensFlake* lens = snow->m_lensFlakes;
	for (LegoS32 index = 0; index < c_worldSnowLensFlakes; index++, lens++) {
		values[0] = 0.0f;
		values[1] = 0.0f;
		values[2] = 0.05f;
		values[3] = 0.0f + 0.05f;
		parameters[16] = 0;
		lens->m_sprite = g_globalOverlayManager.AllocateSprite(parameters);
		lens->m_sprite->SetVisible(0);
		lens->m_active = 0;
	}
}

// Fades the snow towards full while outdoors (over 120 updates at 30 per
// second) and out otherwise (over 15), turns the wind towards a random new
// direction now and then (over 200 updates), and, while the snow shows,
// wraps the flakes into the box, swaps each flake's share of the old wind
// for the new one, moves it and colours it with the intensity. Then starts
// lens flakes while the camera drives into the snow or faces up into it and
// ages the lens flakes.
// STUB: LEGORACERS2 0x0046dcd0
LegoU32 __fastcall UpdateWorldSnowSystem(void* p_object, void*)
{
	WorldSnowSystem* snow = (WorldSnowSystem*) p_object;
	LegoU32 startLensFlake = 0;
	Vector3 high = snow->m_center;
	Vector3 low = snow->m_center;
	Vector3 oldWind = snow->m_wind;
	RefreshWorldSnowOutdoors(snow);
	if (snow->m_outdoors == 1) {
		snow->m_intensity = g_simulationFrameRateScale * (1.0f / 120.0f) + snow->m_intensity;
		if (snow->m_intensity > 1.0f) {
			snow->m_intensity = 1.0f;
		}
	}
	else {
		snow->m_intensity = snow->m_intensity - g_simulationFrameRateScale * (1.0f / 15.0f);
		if (snow->m_intensity < 0.0f) {
			snow->m_intensity = 0.0f;
		}
	}
	LegoU32 color = WorldSnowGrey((LegoU8) RoundWorldSnowValue(snow->m_intensity * 255.0f));
	high.m_x = high.m_x + 25.0f;
	high.m_y = high.m_y + 25.0f;
	high.m_z = high.m_z + 25.0f;
	low.m_x = low.m_x - 25.0f;
	low.m_y = low.m_y - 25.0f;
	low.m_z = low.m_z - 25.0f;

	if (snow->m_gustTimer == -300) {
		if (GetFoyerSceneRandomUnit(WorldSnowRandomStream(), NULL) > 0.995f) {
			LegoFloat fall = snow->m_straightFall == 1 ? -0.15f : -0.1f;
			LegoFloat first = (GetFoyerSceneRandomUnit(WorldSnowRandomStream(), NULL) - 0.5f) * 0.2f;
			LegoFloat second = (GetFoyerSceneRandomUnit(WorldSnowRandomStream(), NULL) - 0.5f) * 0.2f;
			snow->m_windStep.m_x = first;
			snow->m_windStep.m_y = fall;
			snow->m_windStep.m_z = second;
			snow->m_windStep.m_x = snow->m_windStep.m_x - snow->m_wind.m_x;
			snow->m_windStep.m_y = snow->m_windStep.m_y - snow->m_wind.m_y;
			snow->m_windStep.m_z = snow->m_windStep.m_z - snow->m_wind.m_z;
			snow->m_gustTimer = 200;
			snow->m_windStep.m_x = snow->m_windStep.m_x * 0.005f;
			snow->m_windStep.m_y = snow->m_windStep.m_y * 0.005f;
			snow->m_windStep.m_z = snow->m_windStep.m_z * 0.005f;
		}
	}
	else {
		snow->m_gustTimer--;
		if (snow->m_gustTimer > 0) {
			snow->m_wind.m_x = snow->m_windStep.m_x + snow->m_wind.m_x;
			snow->m_wind.m_y = snow->m_windStep.m_y + snow->m_wind.m_y;
			snow->m_wind.m_z = snow->m_windStep.m_z + snow->m_wind.m_z;
		}
	}

	LegoS32 index;
	if (snow->m_intensity > 0.0f) {
		EffectParticle** flakes = snow->m_flakes;
		for (index = 0; index < snow->m_count; index++, flakes++) {
			EffectParticle* flake = *flakes;
			if (flake->m_position.m_x > high.m_x) {
				flake->m_position.m_x = flake->m_position.m_x - 50.0f;
			}
			else if (flake->m_position.m_x < low.m_x) {
				flake->m_position.m_x = flake->m_position.m_x + 50.0f;
			}
			if (flake->m_position.m_y > high.m_y) {
				flake->m_position.m_y = flake->m_position.m_y - 50.0f;
			}
			else if (flake->m_position.m_y < low.m_y) {
				flake->m_position.m_y = flake->m_position.m_y + 50.0f;
			}
			if (flake->m_position.m_z > high.m_z) {
				flake->m_position.m_z = flake->m_position.m_z - 50.0f;
			}
			else if (flake->m_position.m_z < low.m_z) {
				flake->m_position.m_z = flake->m_position.m_z + 50.0f;
			}
			flake->m_velocity.m_x = flake->m_velocity.m_x - oldWind.m_x;
			flake->m_velocity.m_y = flake->m_velocity.m_y - oldWind.m_y;
			flake->m_velocity.m_z = flake->m_velocity.m_z - oldWind.m_z;
			flake->m_velocity.m_x = flake->m_velocity.m_x + snow->m_wind.m_x;
			flake->m_velocity.m_y = flake->m_velocity.m_y + snow->m_wind.m_y;
			flake->m_velocity.m_z = flake->m_velocity.m_z + snow->m_wind.m_z;
			flake->m_position.m_x = flake->m_velocity.m_x + flake->m_position.m_x;
			flake->m_position.m_y = flake->m_velocity.m_y + flake->m_position.m_y;
			flake->m_position.m_z = flake->m_velocity.m_z + flake->m_position.m_z;
			flake->m_color = color;
		}
	}

	if (snow->m_camera != NULL) {
		const Vector3* eye = GetWorldSnowCameraPosition(snow->m_camera);
		Vector3 moved;
		moved.m_x = eye->m_x - snow->m_lastEye.m_x;
		moved.m_y = eye->m_y - snow->m_lastEye.m_y;
		moved.m_z = eye->m_z - snow->m_lastEye.m_z;
		snow->m_lastEye = *GetWorldSnowCameraPosition(snow->m_camera);
		LegoFloat speed = (LegoFloat) sqrt(moved.m_x * moved.m_x + moved.m_y * moved.m_y + moved.m_z * moved.m_z);
		Matrix3 rotation = *GetWorldSnowCameraRotation(snow->m_camera);
		Vector3 forward;
		forward.m_x = rotation.m_values[0][2];
		forward.m_y = rotation.m_values[1][2];
		forward.m_z = rotation.m_values[2][2];
		if (speed > 0.005f) {
			if (moved.m_z * forward.m_z + moved.m_y * forward.m_y + moved.m_x * forward.m_x > 0.0f) {
				LegoFloat chance = NextWorldSnowRandom();
				LegoFloat clamped = speed < 1.0f ? speed : 1.0f;
				if (chance > 1.0f - clamped * 0.5f) {
					startLensFlake = 1;
				}
			}
		}
		else if (forward.m_z * snow->m_wind.m_z + forward.m_y * snow->m_wind.m_y + forward.m_x * snow->m_wind.m_x < 0.0f) {
			if (NextWorldSnowRandom() > 0.95f) {
				startLensFlake = 1;
			}
		}
	}

	WorldSnowLensFlake* lens = snow->m_lensFlakes;
	for (index = 0; index < c_worldSnowLensFlakes; index++, lens++) {
		if (lens->m_active == 1) {
			LegoS32 age = lens->m_age;
			lens->m_age = age + 1;
			if (age >= 30) {
				lens->m_targetSize = RoundWorldSnowValue(NextWorldSnowRandom() * 0.8f) + 2;
				lens->m_age = 0;
			}
			if (lens->m_size < lens->m_targetSize) {
				lens->m_size++;
			}
			else if (lens->m_size > lens->m_targetSize) {
				lens->m_size--;
			}
			LegoFloat offset[2];
			offset[0] = 0.0f;
			offset[1] = lens->m_size * 0.000125f;
			lens->m_sprite->Translate(offset);
			SetWorldSnowSpriteTurn(
				lens->m_sprite,
				lens->m_size * (1.0f / 256.0f) * lens->m_spin + GetWorldSnowSpriteTurn(lens->m_sprite)
			);
			lens->m_life--;
			if (lens->m_life <= 0) {
				lens->m_active = 0;
			}
		}
		else if (startLensFlake == 1) {
			startLensFlake = 0;
			if (snow->m_outdoors == 1) {
				lens->Start(snow->m_lensFlakeAspect);
				lens->m_active = 1;
			}
		}
		LegoU32 lensColor = WorldSnowGrey((LegoU8) lens->m_life);
		lens->m_sprite->SetColor(&lensColor);
	}
	return 1;
}

// For the camera being drawn: shows the live lens flakes and queues the snow
// on the renderer's first sorted draw list (kind 4, sort key 1); the list
// later calls slot +0x0c. Other cameras hide the lens flakes.
// Retail 0x0046e340 (slot +0x08; inside the inventory entry at 0x0046dcd0).
void __fastcall DrawWorldSnowSystem(void* p_object, void*)
{
	WorldSnowSystem* snow = (WorldSnowSystem*) p_object;
	WorldSnowLensFlake* lens = snow->m_lensFlakes;
	LegoS32 index;
	if (snow->m_camera != g_unk0x00679ef0) {
		for (index = 0; index < c_worldSnowLensFlakes; index++, lens++) {
			lens->m_sprite->SetVisible(0);
		}
		return;
	}
	for (index = 0; index < c_worldSnowLensFlakes; index++, lens++) {
		lens->m_sprite->SetVisible(lens->m_active);
	}
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
	DecompThiscallVoid((const Insert*) queue->m_vtable, queue, 4, 0, (LegoU32) snow, 1);
}

// Moves the box 25 units ahead of the camera (scattering the flakes again
// after a jump of more than 12.5 units) and, while the snow shows, draws the
// flakes as two sprite batches between texture operations 5 and 6: the first
// half with snowflake1, the second with snowflake2. Each batch takes its
// mode and size from the first flake.
// Retail 0x0046e3a0 (slot +0x0c; inside the inventory entry at 0x0046dcd0).
void __fastcall RenderWorldSnowSystem(void* p_object, void*, LegoU32)
{
	WorldSnowSystem* snow = (WorldSnowSystem*) p_object;
	if (snow->m_count <= 0) {
		return;
	}
	const Matrix3* rotation = GetWorldSnowCameraRotation(snow->m_camera);
	Vector3 ahead;
	ahead.m_x = rotation->m_values[0][2] * 25.0f;
	ahead.m_y = rotation->m_values[1][2] * 25.0f;
	ahead.m_z = rotation->m_values[2][2] * 25.0f;
	Vector3 center = *GetWorldSnowCameraPosition(snow->m_camera);
	center.m_x = center.m_x + ahead.m_x;
	center.m_y = center.m_y + ahead.m_y;
	center.m_z = center.m_z + ahead.m_z;
	Vector3 shift = snow->m_center;
	snow->m_center = center;
	shift.m_x = shift.m_x - center.m_x;
	shift.m_y = shift.m_y - center.m_y;
	shift.m_z = shift.m_z - center.m_z;
	if ((LegoFloat) sqrt(shift.Dot(&shift)) > 12.5f) {
		snow->ScatterFlakes();
	}
	if (!(snow->m_intensity > 0.0f)) {
		return;
	}

	Quaternion orientation;
	orientation.m_x = 0.0f;
	orientation.m_y = 0.0f;
	orientation.m_z = 0.0f;
	orientation.m_w = 1.0f;
	Vector3 origin;
	origin.m_x = 0.0f;
	origin.m_y = 0.0f;
	origin.m_z = 0.0f;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_setWorldQuaternion, g_displayRenderer, &orientation, &origin);
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 5);
	EffectParticle** flake = snow->m_flakes;
	for (LegoS32 half = 0; half < 2; half++) {
		LegoS32 texture = half == 0 ? snow->m_textures[0] : snow->m_textures[1];
		EffectParticle** end = flake + (snow->m_count >> 1);
		EffectParticle* first = snow->m_flakes[0];
		renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		DecompThiscallVoid(
			&renderer->m_beginSpriteBatch,
			g_displayRenderer,
			texture,
			first->m_unk0x48,
			first->m_width,
			first->m_unk0x34
		);
		for (; flake < end; flake++) {
			renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
			DecompThiscallVoid(&renderer->m_drawSpriteGeometry, g_displayRenderer, (RendererSpriteRecord*) *flake);
		}
	}
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyTextureOperation, g_displayRenderer, 6);
}

// Releases the lens flake sprites, returns the flakes to the particle pool
// and frees their list, and releases the two textures.
// STUB: LEGORACERS2 0x0046e5c0
void __fastcall ShutdownWorldSnowSystem(void* p_object, void*)
{
	WorldSnowSystem* snow = (WorldSnowSystem*) p_object;
	WorldSnowLensFlake* lens = snow->m_lensFlakes;
	LegoS32 index;
	for (index = 0; index < c_worldSnowLensFlakes; index++, lens++) {
		lens->m_sprite->Release();
	}
	EffectParticle** flakes = snow->m_flakes;
	for (index = 0; index < snow->m_count; index++, flakes++) {
		g_foyerSceneCirclePool.FreeRecord(*flakes);
	}
	snow->m_count = 0;
	if (snow->m_flakes != NULL) {
		GetMemoryHeap()->Free(snow->m_flakes);
	}
	snow->m_flakes = NULL;
	g_displayRenderer->ReleaseTextureResourceReference(snow->m_textures[1], 1);
	g_displayRenderer->ReleaseTextureResourceReference(snow->m_textures[0], 1);
}

// A flake's own drift: straight down at 0.1 with m_straightFall, otherwise
// up to 0.05 sideways and 0.075 to 0.125 down.
// STUB: LEGORACERS2 0x0046e650
void WorldSnowSystem::RandomVelocity(Vector3* p_velocity)
{
	if (m_straightFall == 1) {
		p_velocity->m_x = 0.0f;
		p_velocity->m_y = -0.1f;
		p_velocity->m_z = 0.0f;
		return;
	}
	LegoFloat first = NextWorldSnowRandom();
	LegoFloat second = NextWorldSnowRandom();
	LegoFloat third = NextWorldSnowRandom();
	p_velocity->m_x = (third - 0.5f) * 0.1f;
	p_velocity->m_y = (second - 0.5f) * 0.05f - 0.1f;
	p_velocity->m_z = (first - 0.5f) * 0.1f;
}

// Sets the intensity to full outdoors or none indoors and scatters every
// flake at random over the 50-unit box around m_center with a new drift,
// coloured with the intensity it had before. The first half of the flakes
// takes snowflake1, the second snowflake2; all are 0.5 units across.
// STUB: LEGORACERS2 0x0046e770
void WorldSnowSystem::ScatterFlakes()
{
	LegoU32 color = WorldSnowGrey((LegoU8) RoundWorldSnowValue(m_intensity * 255.0f));
	RefreshWorldSnowOutdoors(this);
	m_intensity = m_outdoors != 0 ? 1.0f : 0.0f;
	EffectParticle** flakes = m_flakes;
	for (LegoS32 half = 0; half < 2; half++) {
		LegoS32 texture = half == 0 ? m_textures[0] : m_textures[1];
		for (LegoS32 index = 0; index < m_count >> 1; index++, flakes++) {
			EffectParticle* flake = *flakes;
			RandomVelocity(&flake->m_velocity);
			flake->m_color = color;
			flake->m_unk0x48 = 2;
			LegoFloat first = RandomOffset();
			LegoFloat second = RandomOffset();
			LegoFloat third = RandomOffset();
			flake->m_position = m_center;
			flake->m_width = 0.5f;
			flake->m_height = 0.5f;
			flake->m_unk0x34 = 0.04f;
			flake->m_position.m_x = third + flake->m_position.m_x;
			flake->m_position.m_y = second + flake->m_position.m_y;
			flake->m_position.m_z = first + flake->m_position.m_z;
			flake->m_frame.m_texture = texture;
			flake->m_frame.m_uv[0][0] = 0.0f;
			flake->m_frame.m_uv[0][1] = 1.0f;
			flake->m_frame.m_uv[1][0] = 1.0f;
			flake->m_frame.m_uv[1][1] = 0.0f;
		}
	}
}

// Retail first default-constructs the record copy (flags 0, the empty name
// and "NoName"), then overwrites all of it. It builds the type word with
// GameObjectType's constructor (0x00401410).
// STUB: LEGORACERS2 0x0046e920
WorldSnow::WorldSnow(WorldSnowTemplate* p_template) : GameObject(e_gameObjectClass9, &p_template->m_base, NULL)
{
	m_count = 0;
	m_vtable = &g_worldSnowDispatch;
	memcpy(&m_data, p_template, sizeof(m_data));
}

// Shares the flakes between the active cameras (at most four), scales them
// with the detail level and creates and sets up one snow system per camera.
// STUB: LEGORACERS2 0x0046e9b0
void __fastcall InitializeWorldSnow(GameObject* p_object, void*)
{
	WorldSnow* snow = (WorldSnow*) p_object;
	LegoS32 level = g_displayRenderer->m_unk0x4d0;
	LegoFloat scale = 1.0f;
	// Retail passes the manager to CountActiveGameCameras in ECX; the
	// recovered counter reads the registry directly.
	GameManager* manager = GetGameManager();
	snow->Initialize();
	snow->m_count = CountActiveGameCameras();
	if (snow->m_count > c_worldSnowCameras) {
		snow->m_count = c_worldSnowCameras;
	}
	if (snow->m_count == 0) {
		return;
	}
	LegoS32 perCamera = snow->m_data.m_flakeCount / snow->m_count;
	snow->m_data.m_flakeCount = perCamera;
	if (level <= 6) {
		scale = 1.0f - (LegoFloat) (6 - level) * 0.15f;
	}
	else if (level >= 8) {
		scale = (LegoFloat) (level - 8) * 0.2f + 1.0f;
	}
	snow->m_data.m_flakeCount = RoundWorldSnowValue(perCamera * scale);
	for (LegoS32 index = 0; index < snow->m_count; index++) {
		void* storage = AllocateHeapMemory(sizeof(WorldSnowSystem));
		WorldSnowSystem* system;
		if (storage != NULL) {
			system = new (storage) WorldSnowSystem(&snow->m_data, manager->FindActiveGameCamera(index));
		}
		else {
			system = NULL;
		}
		snow->m_systems[index] = system;
		DecompThiscallVoid(&system->m_vtable->m_initialize, system);
	}
}

// Shuts the snow systems down, last first, and frees them. Retail writes the
// systems' destructor in line: it only puts their own table back.
// Retail 0x0046eb00 (slot +0x1c; inside the inventory entry at 0x0046e9b0).
void __fastcall RemoveWorldSnow(GameObject* p_object, void*)
{
	WorldSnow* snow = (WorldSnow*) p_object;
	for (LegoS32 index = snow->m_count - 1; index >= 0; index--) {
		WorldSnowSystem* system = snow->m_systems[index];
		DecompThiscallVoid(&system->m_vtable->m_shutdown, system);
		system = snow->m_systems[index];
		if (system != NULL) {
			system->m_vtable = &g_worldSnowSystemDispatch;
			FreeHeapMemory(system);
		}
	}
	snow->Remove();
}

static const LegoChar* __fastcall GetWorldSnowFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x0046eb70 (factory slot +0x04; inside the inventory entry at 0x0046eb50).
static GameObject* __fastcall ConstructWorldSnow(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(WorldSnow));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) WorldSnow((WorldSnowTemplate*) p_template);
}

// Retail table 0x00532b44.
// GLOBAL: LEGORACERS2 0x00532b44
static const GameObjectFactoryDispatch g_worldSnowFactoryDispatch = {
	&GetWorldSnowFactoryClassName,
	&ConstructWorldSnow,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct WorldSnowFactoryRegistration : GameObjectFactoryEntry {
	WorldSnowFactoryRegistration() : GameObjectFactoryEntry("cWorldSnow") { m_vtable = &g_worldSnowFactoryDispatch; }
};

// Registered by the static initializer at 0x0046eb50.
// GLOBAL: LEGORACERS2 0x00571ba0
static WorldSnowFactoryRegistration g_worldSnowFactoryRegistration;
