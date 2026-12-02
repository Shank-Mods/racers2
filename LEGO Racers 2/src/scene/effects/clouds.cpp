#include "core/strings/charbuffer128.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/state/gamerandom.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "render/buffers/rendererbuffer.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/models/modelrendering.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <math.h>
#include <new.h>
#include <string.h>

// A cloud layer ("cClouds", type 9). Up to three layers of flat textured
// quads float at fixed heights inside a square of half-size m_extent around
// the world origin, all drifting in roughly one random direction and
// wrapping around at the edges. Each quad is bent down with its distance from
// the camera (so the layer looks like a dome), fades out towards the edge of
// the visible range and fades out when the camera comes within 100 units
// below it. The quads are drawn as sorted draws of kind 3. Lower detail
// settings (renderer level below 8) thin the layers out by 10% per level.

static const LegoS32 c_cloudLayers = 3;

// Retail .rdata 0x005329a0.
static const LegoFloat c_cloudsPi = 3.14159274f;

// The record of a cloud layer object.
struct CloudsTemplate {
	GameObjectTemplate m_base;           // 0x000
	LegoS32 m_counts[c_cloudLayers];     // 0x034, quads in each layer (thinned by the detail level)
	LegoFloat m_speeds[c_cloudLayers];   // 0x040, drift per update
	LegoFloat m_heights[c_cloudLayers];  // 0x04c
	LegoFloat m_maximumWidth;            // 0x058, half-width of a quad; the smallest is 7/8 of it
	LegoFloat m_maximumDepth;            // 0x05c, half-depth of a quad; the smallest is 7/8 of it
	LegoFloat m_extent;                  // 0x060, half-size of the square the quads wrap around in
	undefined m_unk0x64[0x70 - 0x64];    // 0x064, not read by the cloud code
	CharBuffer128 m_textureNames[2];     // 0x070, odd and even quads; empty leaves the texture at -1
	LegoU32 m_additive;                  // 0x170, nonzero draws the quads in mode 6 instead of 2
	LegoFloat m_intensities[c_cloudLayers]; // 0x174, brightness of each layer
};
DECOMP_SIZE_ASSERT(CloudsTemplate, 0x180);
DECOMP_STATIC_ASSERT(offsetof(CloudsTemplate, m_maximumWidth) == 0x58);
DECOMP_STATIC_ASSERT(offsetof(CloudsTemplate, m_textureNames) == 0x70);
DECOMP_STATIC_ASSERT(offsetof(CloudsTemplate, m_additive) == 0x170);

// One corner of a cloud quad, as the renderer's kind-3 sorted draw reads it.
struct CloudsCorner {
	Vector3 m_position; // 0x00
	LegoU32 m_color;    // 0x0c
	LegoFloat m_u;      // 0x10
	LegoFloat m_v;      // 0x14
};
DECOMP_SIZE_ASSERT(CloudsCorner, 0x18);

// The textured quad handed to the renderer (the same layout as the explosion
// quads).
struct CloudsQuad {
	CloudsQuad();

	LegoU32 m_unk0x00;          // 0x00, 2 from the constructor
	LegoU32 m_mode;             // 0x04, 2, or 6 for an additive layer
	LegoU16 m_unk0x08;          // 0x08, 0 from the constructor
	undefined m_unk0x0a[2];     // 0x0a
	LegoS32 m_texture;          // 0x0c
	CloudsCorner m_corners[4];  // 0x10: (-x, -z), (+x, -z), (-x, +z), (+x, +z)
};
DECOMP_SIZE_ASSERT(CloudsQuad, 0x70);

// One cloud.
struct CloudsCloud {
	LegoFloat m_halfWidth;  // 0x00
	LegoFloat m_halfDepth;  // 0x04
	LegoFloat m_intensity;  // 0x08, the layer's brightness
	Vector3 m_position;     // 0x0c, centre; also the draw sort point
	Vector3 m_velocity;     // 0x18, added every update
	CloudsQuad m_quad;      // 0x24
};
DECOMP_SIZE_ASSERT(CloudsCloud, 0x94);
DECOMP_STATIC_ASSERT(offsetof(CloudsCloud, m_quad) == 0x24);

struct Clouds : GameObject {
	Clouds(CloudsTemplate* p_template);

	CloudsTemplate m_data;  // 0x058, copy of the record
	CloudsCloud* m_clouds;  // 0x1d8, m_cloudCount of them, layer by layer
	LegoS32 m_cloudCount;   // 0x1dc, total of the (thinned) layer counts
	LegoS32 m_textures[2];  // 0x1e0, from m_textureNames, -1 when not loaded
};
DECOMP_SIZE_ASSERT(Clouds, 0x1e8);
DECOMP_STATIC_ASSERT(offsetof(Clouds, m_data) == 0x58);
DECOMP_STATIC_ASSERT(offsetof(Clouds, m_clouds) == 0x1d8);
DECOMP_STATIC_ASSERT(offsetof(Clouds, m_textures) == 0x1e0);

// Two pi, set by the static initializer at 0x0046a930. The cloud code itself
// recomputes it in line.
// GLOBAL: LEGORACERS2 0x0057165c
LegoFloat g_cloudsTwoPi = c_cloudsPi * 2.0f;

GameObject* __fastcall DestroyClouds(GameObject* p_object, void*, LegoU32 p_flags);
void __fastcall DestructClouds(GameObject* p_object, void*);
void __fastcall InitializeClouds(GameObject* p_object, void*);
LegoU32 __fastcall UpdateClouds(GameObject* p_object, void*, LegoU32);
void __fastcall RemoveClouds(GameObject* p_object, void*);
void __fastcall DrawClouds(GameObject* p_object, void*);

// GLOBAL: LEGORACERS2 0x005329ac
static const GameObjectDispatchView g_cloudsDispatch = {
	&DestroyClouds,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeClouds,
	&GameObjectBaseZero,
	&UpdateClouds,
	&RemoveClouds,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&DrawClouds,
	&GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

// Retail converts through the x87 FPU in its current rounding mode.
static LegoS32 RoundCloudsValue(LegoFloat p_value)
{
	LegoS32 result;
	__asm {
		fld p_value
		fistp result
	}
	return result;
}

// A value in [0, 1) from the second float stream; retail has this in line.
static inline LegoFloat NextCloudsRandom()
{
	GameFloatRandom* stream = &GetGameRandomState()->m_floatStreams[1];
	stream->m_frame = stream->m_multiplier * stream->m_frame + stream->m_increment;
	LegoU32 bits = (stream->m_mantissaMask & stream->m_frame) | stream->m_state;
	return *(LegoFloat*) &bits - 1.0f;
}

// The current camera's eye position (camera +0x58, slot +0x14).
static inline const Vector3* GetCloudsEyePosition()
{
	void* positionOwner = (LegoU8*) g_unk0x00679ef0 + 0x58;
	typedef const Vector3*(__fastcall * GetPosition)(void*, void*);
	return (*(GetPosition**) positionOwner)[5](positionOwner, NULL);
}

// Copies the record and thins the layers out at the lower detail levels.
// Retail first default-constructs the record copy (flags 0, "NoName", and the
// two empty texture names), then overwrites all of it.
// STUB: LEGORACERS2 0x0046a940
Clouds::Clouds(CloudsTemplate* p_template) : GameObject(0x900, &p_template->m_base, NULL)
{
	m_clouds = NULL;
	m_textures[0] = -1;
	m_textures[1] = -1;
	m_vtable = &g_cloudsDispatch;
	memcpy(&m_data, p_template, sizeof(m_data));
	LegoFloat scale = 1.0f;
	LegoS32 level = g_displayRenderer->m_unk0x4d4;
	if (level < 8) {
		scale = 1.0f - (LegoFloat) (8 - level) * 0.1f;
	}
	m_cloudCount = 0;
	for (LegoS32 layer = 0; layer < c_cloudLayers; layer++) {
		m_data.m_counts[layer] = RoundCloudsValue(m_data.m_counts[layer] * scale);
		m_cloudCount += m_data.m_counts[layer];
	}
}

// STUB: LEGORACERS2 0x0046aa80
GameObject* __fastcall DestroyClouds(GameObject* p_object, void*, LegoU32 p_flags)
{
	DestructClouds(p_object, NULL);
	if (p_flags & 1) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// FUNCTION: LEGORACERS2 0x0046aaa0
void __fastcall DestructClouds(GameObject* p_object, void*)
{
	p_object->m_vtable = &g_cloudsDispatch;
	p_object->GameObject::~GameObject();
}

// Retail 0x0046aab0 (slot +0x10; inside the inventory entry at 0x0046aaa0).
// Loads the two textures and places every cloud at random: anywhere in the
// square at its layer's height, 7/8 to 1 of the maximum size, drifting at
// about the layer's speed. All layers share a random direction; each layer
// turns it by up to 0.35 pi more. Even quads use the second texture, odd
// quads the first.
void __fastcall InitializeClouds(GameObject* p_object, void*)
{
	Clouds* clouds = (Clouds*) p_object;
	GameRandomState* random = GetGameRandomState();
	LegoFloat direction = GetFoyerSceneRandomUnit(&random->m_floatStreams[1], NULL) * (c_cloudsPi * 2.0f);
	LegoFloat maximumWidth = clouds->m_data.m_maximumWidth;
	LegoFloat maximumDepth = clouds->m_data.m_maximumDepth;
	LegoFloat minimumWidth = clouds->m_data.m_maximumWidth - clouds->m_data.m_maximumWidth * 0.125f;
	LegoFloat minimumDepth = clouds->m_data.m_maximumDepth - clouds->m_data.m_maximumDepth * 0.125f;
	clouds->Initialize();
	if (clouds->m_data.m_textureNames[0].m_data[0] != '\0') {
		clouds->m_textures[0] =
			g_displayRenderer->CreateTextureResource(clouds->m_data.m_textureNames[0].m_data, 0, -1, 1, 1);
	}
	if (clouds->m_data.m_textureNames[1].m_data[0] != '\0') {
		clouds->m_textures[1] =
			g_displayRenderer->CreateTextureResource(clouds->m_data.m_textureNames[1].m_data, 0, -1, 1, 1);
	}

	LegoS32 count = clouds->m_cloudCount;
	CloudsCloud* storage = (CloudsCloud*) AllocateHeapMemory(count * sizeof(CloudsCloud));
	if (storage != NULL) {
		for (LegoS32 index = 0; index < count; index++) {
			new (&storage[index].m_quad) CloudsQuad();
		}
	}
	clouds->m_clouds = storage;

	CloudsCloud* cloud = storage;
	for (LegoS32 layer = 0; layer < c_cloudLayers; layer++) {
		random = GetGameRandomState();
		LegoFloat angle =
			GetFoyerSceneRandomUnit(&random->m_floatStreams[1], NULL) * (c_cloudsPi * 0.35f) + direction;
		LegoFloat sine = (LegoFloat) sin(angle);
		LegoFloat cosine = (LegoFloat) cos(angle);
		for (LegoS32 index = 0; index < clouds->m_data.m_counts[layer]; index++) {
			LegoFloat widthRange = maximumWidth - minimumWidth;
			LegoFloat depthRange = maximumDepth - minimumDepth;
			LegoFloat layerSpeed = clouds->m_data.m_speeds[layer];
			LegoFloat speed = NextCloudsRandom() * (layerSpeed * 0.25f) - 0.125f + layerSpeed;
			Vector3 velocity;
			velocity.m_x = speed * sine;
			velocity.m_y = 0.0f;
			velocity.m_z = speed * cosine;
			cloud->m_halfWidth = NextCloudsRandom() * widthRange + minimumWidth;
			cloud->m_halfDepth = NextCloudsRandom() * depthRange + minimumDepth;

			// Retail draws the z position before the x position.
			LegoFloat extent = clouds->m_data.m_extent;
			LegoFloat low = -clouds->m_data.m_extent;
			LegoFloat z = NextCloudsRandom() * (extent - low) + low;
			LegoFloat x = NextCloudsRandom() * (clouds->m_data.m_extent - low) + low;
			cloud->m_position.m_x = x;
			cloud->m_position.m_y = clouds->m_data.m_heights[layer];
			cloud->m_position.m_z = z;
			cloud->m_velocity = velocity;
			cloud->m_intensity = clouds->m_data.m_intensities[layer];

			CloudsQuad* quad = &cloud->m_quad;
			quad->m_mode = clouds->m_data.m_additive != 0 ? 6 : 2;
			quad->m_corners[0].m_color = 0xffffffff;
			quad->m_corners[1].m_color = 0xffffffff;
			quad->m_corners[2].m_color = 0xffffffff;
			quad->m_corners[3].m_color = 0xffffffff;
			quad->m_texture = (index & 1) ? clouds->m_textures[0] : clouds->m_textures[1];
			quad->m_corners[0].m_u = 0.0f;
			quad->m_corners[1].m_u = 1.0f;
			quad->m_corners[2].m_u = 0.0f;
			quad->m_corners[3].m_u = 1.0f;
			quad->m_corners[0].m_v = 0.0f;
			quad->m_corners[1].m_v = 0.0f;
			quad->m_corners[2].m_v = 1.0f;
			quad->m_corners[3].m_v = 1.0f;
			cloud++;
		}
	}
}

// Retail also runs the corners' empty UV constructor (0x00409190) through
// the compiler's array constructor helper (0x00401020).
// STUB: LEGORACERS2 0x0046ae60
CloudsQuad::CloudsQuad()
{
	m_unk0x00 = 2;
	m_unk0x08 = 0;
}

// FUNCTION: LEGORACERS2 0x0046aea0
void __fastcall RemoveClouds(GameObject* p_object, void*)
{
	Clouds* clouds = (Clouds*) p_object;
	if (clouds->m_clouds != NULL) {
		FreeHeapMemory(clouds->m_clouds);
	}
	clouds->m_clouds = NULL;
	g_displayRenderer->ReleaseTextureResourceReference(clouds->m_textures[1], 1);
	g_displayRenderer->ReleaseTextureResourceReference(clouds->m_textures[0], 1);
	clouds->Remove();
}

// Retail 0x0046af00 (slot +0x18; inside the inventory entry at 0x0046aea0).
// Moves every cloud by its velocity and wraps it to the other side of the
// square when it leaves it in x or z.
LegoU32 __fastcall UpdateClouds(GameObject* p_object, void*, LegoU32)
{
	Clouds* clouds = (Clouds*) p_object;
	LegoFloat wrap = clouds->m_data.m_extent + clouds->m_data.m_extent;
	CloudsCloud* cloud = clouds->m_clouds;
	for (LegoS32 index = 0; index < clouds->m_cloudCount; index++) {
		cloud->m_position.m_x = cloud->m_velocity.m_x + cloud->m_position.m_x;
		cloud->m_position.m_y = cloud->m_velocity.m_y + cloud->m_position.m_y;
		cloud->m_position.m_z = cloud->m_velocity.m_z + cloud->m_position.m_z;
		if (-clouds->m_data.m_extent > cloud->m_position.m_x) {
			cloud->m_position.m_x = wrap + cloud->m_position.m_x;
		}
		else if (cloud->m_position.m_x > clouds->m_data.m_extent) {
			cloud->m_position.m_x = cloud->m_position.m_x - wrap;
		}
		if (-clouds->m_data.m_extent > cloud->m_position.m_z) {
			cloud->m_position.m_z = wrap + cloud->m_position.m_z;
		}
		else if (cloud->m_position.m_z > clouds->m_data.m_extent) {
			cloud->m_position.m_z = cloud->m_position.m_z - wrap;
		}
		cloud++;
	}
	return 0;
}

// Queues every cloud within the visible range: the extent less the larger
// maximum quad size, measured flat from the camera. Brightness is 350 at the
// camera falling to 0 at that range, capped at 255 and at 3.5 per unit of
// height above the camera (below 100 units), then scaled by the layer
// intensity. Each corner drops by its squared flat distance from the camera
// over 15 times the range.
// STUB: LEGORACERS2 0x0046afd0
void __fastcall DrawClouds(GameObject* p_object, void*)
{
	Clouds* clouds = (Clouds*) p_object;
	LegoFloat largest = clouds->m_data.m_maximumDepth < clouds->m_data.m_maximumWidth ? clouds->m_data.m_maximumWidth
																					   : clouds->m_data.m_maximumDepth;
	LegoFloat range = clouds->m_data.m_extent - largest;
	LegoFloat rangeSquared = range * range;
	LegoFloat curve = -(1.0f / (range * 15.0f));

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

	CloudsCloud* cloud = clouds->m_clouds;
	for (LegoS32 index = 0; index < clouds->m_cloudCount; index++, cloud++) {
		LegoFloat dx = cloud->m_position.m_x - GetCloudsEyePosition()->m_x;
		LegoFloat dz = cloud->m_position.m_z - GetCloudsEyePosition()->m_z;
		LegoFloat distanceSquared = dz * dz + dx * dx;
		if (!(distanceSquared < rangeSquared)) {
			continue;
		}
		LegoFloat level = (1.0f - 1.0f / rangeSquared * distanceSquared) * 350.0f;
		LegoFloat height = 0.0f;
		if (cloud->m_position.m_y - GetCloudsEyePosition()->m_y > 0.0f) {
			height = cloud->m_position.m_y - GetCloudsEyePosition()->m_y;
		}
		if (height < 100.0f) {
			LegoFloat limit = height * 0.02f * 175.0f;
			if (level > limit) {
				level = limit;
			}
		}
		if (level > 255.0f) {
			level = 255.0f;
		}
		level = level * cloud->m_intensity;
		if (!(level > 0.0f)) {
			continue;
		}

		LegoU32 grey = (LegoU32) RoundCloudsValue(level);
		LegoU32 color = (((grey << 8) | grey) << 8) | grey;
		CloudsQuad* quad = &cloud->m_quad;
		quad->m_corners[0].m_color = color;
		quad->m_corners[1].m_color = color;
		quad->m_corners[2].m_color = color;
		quad->m_corners[3].m_color = color;
		LegoFloat left = cloud->m_position.m_x - cloud->m_halfWidth;
		LegoFloat right = cloud->m_halfWidth + cloud->m_position.m_x;
		quad->m_corners[0].m_position.m_x = left;
		quad->m_corners[1].m_position.m_x = right;
		quad->m_corners[2].m_position.m_x = left;
		quad->m_corners[3].m_position.m_x = right;
		LegoFloat nearZ = cloud->m_position.m_z - cloud->m_halfDepth;
		LegoFloat farZ = cloud->m_position.m_z + cloud->m_halfDepth;
		quad->m_corners[0].m_position.m_z = nearZ;
		quad->m_corners[1].m_position.m_z = nearZ;
		quad->m_corners[2].m_position.m_z = farZ;
		quad->m_corners[3].m_position.m_z = farZ;
		for (LegoS32 corner = 0; corner < 4; corner++) {
			Vector3* position = &quad->m_corners[corner].m_position;
			LegoFloat cornerX = position->m_x - GetCloudsEyePosition()->m_x;
			LegoFloat cornerZ = position->m_z - GetCloudsEyePosition()->m_z;
			position->m_y = cornerZ * cornerZ * curve + cornerX * cornerX * curve + cloud->m_position.m_y;
		}

		LegoS32 sortKey = GetModelPointSortKey(g_displayRenderer, NULL, &cloud->m_position);
		typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, void*, LegoS32);
		RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
		DecompThiscallVoid((const Insert*) queue->m_vtable, queue, 3, 0, (void*) quad, sortKey);
	}
}

static const LegoChar* __fastcall GetCloudsFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x0046b2c0 (factory slot +0x04; inside the inventory entry at 0x0046b2a0).
static GameObject* __fastcall ConstructClouds(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(Clouds));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) Clouds((CloudsTemplate*) p_template);
}

// Retail table 0x00532a08.
static const GameObjectFactoryDispatch g_cloudsFactoryDispatch = {
	&GetCloudsFactoryClassName,
	&ConstructClouds,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct CloudsFactoryRegistration : GameObjectFactoryEntry {
	CloudsFactoryRegistration() : GameObjectFactoryEntry("cClouds") { m_vtable = &g_cloudsFactoryDispatch; }
};

// Registered by the static initializer at 0x0046b2a0.
// GLOBAL: LEGORACERS2 0x00571640
static CloudsFactoryRegistration g_cloudsFactoryRegistration;
