#include "frontend/overlay/globaloverlaymanager.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectrenderprep.h"
#include "math/floatround.h"
#include "math/matrix3.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisionqueries.h"
#include "physics/collision/collisionservice.h"
#include "physics/timing/simulationtiming.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "scene/camera/gamecameraregistry.h"
#include "scene/effects/effectsystems.h"

#include <math.h>
#include <new.h>
#include <string.h>

// A lens flare from the sun ("cSunFlare", type 13; PS2 SunFlare). The sun is
// a fixed point 8192 units from the world origin along the record's
// direction. When it projects in front of the camera, 21 overlay sprites are
// spread along the line from the sun's screen position through the screen
// centre; a 22nd covers the whole screen and whitens it when the sun is near
// the centre. The flare fades in over 150 ms while the sun is visible (not
// behind scenery) and out over 150 ms when it is not. Only drawn at the
// higher detail settings with a single camera.

static const LegoS32 c_sunFlareElements = 21;

struct SunFlareTemplate {
	GameObjectTemplate m_base; // 0x00
	Quaternion m_direction;    // 0x34, turns +Z towards the sun
};

struct SunFlare : GameObject {
	SunFlare(SunFlareTemplate* p_template);

	Quaternion m_direction;                                // 0x58
	LegoFloat m_maximumIntensity;                          // 0x68, 1.0
	LegoFloat m_intensity;                                 // 0x6c
	LegoS32 m_textures[4];                                 // 0x70: big flare and three small ones
	GlobalOverlaySprite* m_sprites[c_sunFlareElements + 1]; // 0x80, the last is the whiteout
	LegoFloat m_sizes[c_sunFlareElements][2];              // 0xd8, in screen heights
	LegoU32 m_colors[c_sunFlareElements];                  // 0x180
	LegoU32 m_visible;                                     // 0x1d4, set by the draw slot
	LegoS32 m_cameraCount;                                 // 0x1d8
};
DECOMP_SIZE_ASSERT(SunFlare, 0x1dc);
DECOMP_STATIC_ASSERT(offsetof(SunFlare, m_sprites) == 0x80);
DECOMP_STATIC_ASSERT(offsetof(SunFlare, m_sizes) == 0xd8);
DECOMP_STATIC_ASSERT(offsetof(SunFlare, m_colors) == 0x180);
DECOMP_STATIC_ASSERT(offsetof(SunFlare, m_visible) == 0x1d4);

// Retail .data 0x005471a0: each element's size (width and height).
static LegoFloat g_sunFlareSizes[c_sunFlareElements] = {
	0.333333343f, 0.0666666701f, 0.0555555560f, 0.0f,          0.0133333337f, 0.0500000007f, 0.0666666701f,
	0.0666666701f, 0.0500000007f, 0.0133333337f, 0.0f,          0.0555555560f, 0.0666666701f, 0.0399999991f,
	0.0f,          0.0500000007f, 0.0133333337f, 0.0399999991f, 0.0250000004f, 0.0f,          0.0133333337f
};

// Retail .data 0x005471f4: each element's texture (an index into m_textures).
static LegoS32 g_sunFlareTextureIndices[c_sunFlareElements] = {
	0, 1, 2, 1, 3, 2, 1, 1, 2, 3, 1, 2, 1, 1, 1, 1, 3, 1, 1, 1, 1
};

// Each element's colour. Retail keeps these as a function-local static of the
// setup routine (0x00571bc4, guard byte 0x00571bc0) filled in line.
static const LegoU32 g_sunFlareColors[c_sunFlareElements] = {
	0xffffff80, 0xffd08040, 0xffa08040, 0x00000000, 0xffffffb0, 0xffc08040, 0xff808020,
	0xff808020, 0xffc08040, 0xffffffb0, 0x00000000, 0xffa08040, 0xffd08040, 0xff808040,
	0x00000000, 0xff808040, 0xffffffb0, 0xff808040, 0xff808020, 0x00000000, 0xff808040
};

struct SunFlareDispatch {
	GameObjectDispatchView m_base;
	const void*(__fastcall* m_getTypeAddress)(GameObject*, void*); // 0x50
};
DECOMP_SIZE_ASSERT(SunFlareDispatch, 0x54);

void __fastcall InitializeSunFlare(GameObject* p_object, void*);
LegoU32 __fastcall UpdateSunFlare(GameObject* p_object, void*, LegoU32);
void __fastcall RemoveSunFlare(GameObject* p_object, void*);
void __fastcall DrawSunFlare(GameObject* p_object, void*);

static const void* __fastcall GetSunFlareTypeAddress(GameObject* p_object, void*)
{
	// Retail 0x0040ec90 is the shared LEA EAX,[ECX+4]; RET body.
	return &p_object->m_type;
}

// GLOBAL: LEGORACERS2 0x00532b60
static const SunFlareDispatch g_sunFlareDispatch = {
	{&GameObjectBaseDestroy,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeSunFlare,
	 &GameObjectBaseZero,
	 &UpdateSunFlare,
	 &RemoveSunFlare,
	 &GameObjectBaseZero,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &DrawSunFlare,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 &GameObjectBaseNoOpOneArgument},
	&GetSunFlareTypeAddress
};

// Retail converts through the x87 FPU in its current rounding mode.
static inline LegoS32 RoundSunFlareValue(LegoFloat p_value)
{
	LegoS32 result;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld p_value
		fistp result
	}
#else
	result = RoundToNearestEvenInt(p_value);
#endif
	return result;
}

static inline LegoFloat SunFlareAbs(LegoFloat p_value)
{
	LegoU32 bits = *(LegoU32*) &p_value & 0x7fffffff;
	return *(LegoFloat*) &bits;
}

// Four equal colour bytes.
static LegoU32 SunFlareGrey(LegoU8 p_value)
{
	LegoU32 color;
	LegoU8* bytes = (LegoU8*) &color;
	bytes[3] = p_value;
	bytes[0] = p_value;
	bytes[1] = p_value;
	bytes[2] = p_value;
	return color;
}

// FUNCTION: LEGORACERS2 0x0046ebc0
SunFlare::SunFlare(SunFlareTemplate* p_template) : GameObject(e_gameObjectClass13, &p_template->m_base, NULL)
{
	m_vtable = &g_sunFlareDispatch.m_base;
	m_direction = p_template->m_direction;
}

// Retail 0x0046ec10 (slot +0x10; inside the inventory entry at 0x0046ebc0).
// Loads the four flare textures and allocates the 22 overlay sprites, all
// hidden: 21 flare elements drawn additively (sprite mode 4) and the
// screen-sized whiteout, untextured (mode 2).
void __fastcall InitializeSunFlare(GameObject* p_object, void*)
{
	SunFlare* flare = (SunFlare*) p_object;
	// Retail passes this to CountActiveGameCameras in ECX; the recovered
	// counter reads the registry directly.
	GetGameManager();
	flare->Initialize();
	flare->m_textures[0] = g_displayRenderer->CreateTextureResource(
		"game data\\common\\effects\\common\\textures\\flares\\big_flare.tga",
		0,
		-1,
		1,
		1
	);
	flare->m_textures[1] = g_displayRenderer->CreateTextureResource(
		"game data\\common\\effects\\common\\textures\\flares\\sml_flare.tga",
		0,
		-1,
		1,
		1
	);
	flare->m_textures[2] = g_displayRenderer->CreateTextureResource(
		"game data\\common\\effects\\common\\textures\\flares\\sml_flare2.tga",
		0,
		-1,
		1,
		1
	);
	flare->m_textures[3] = g_displayRenderer->CreateTextureResource(
		"game data\\common\\effects\\common\\textures\\flares\\sml_flare3.tga",
		0,
		-1,
		1,
		1
	);

	// The sprite parameters (GlobalOverlaySprite from +0x04): rectangle,
	// clip rectangle, tile size, colour, texture, UV rectangle, type, mode,
	// alignment, two more words and the list. Retail leaves the tile size
	// unset.
	LegoU32 parameters[21];
	LegoFloat* values = (LegoFloat*) parameters;
	memset(parameters, 0, sizeof(parameters));
	values[6] = 1.0f;
	values[7] = 1.0f;
	values[14] = 1.0f;
	values[15] = 1.0f;
	LegoS32 index;
	for (index = 0; index < c_sunFlareElements; index++) {
		flare->m_sizes[index][0] = g_sunFlareSizes[index];
		flare->m_sizes[index][1] = g_sunFlareSizes[index];
		flare->m_colors[index] = g_sunFlareColors[index];
		parameters[10] = 0;
		parameters[11] = (LegoU32) flare->m_textures[g_sunFlareTextureIndices[index]];
		parameters[16] = 0;
		parameters[17] = 4;
		parameters[18] = 1;
		GlobalOverlaySprite* sprite = g_globalOverlayManager.AllocateSprite(parameters);
		flare->m_sprites[index] = sprite;
		sprite->SetVisible(0);
	}

	values[0] = 0.0f;
	values[1] = 0.0f;
	values[2] = 1.0f;
	values[3] = 1.0f;
	parameters[10] = 0;
	parameters[11] = (LegoU32) -1;
	values[12] = 0.0f;
	values[13] = 0.0f;
	values[14] = 1.0f;
	values[15] = 1.0f;
	parameters[16] = 0;
	parameters[17] = 2;
	parameters[18] = 0;
	GlobalOverlaySprite* whiteout = g_globalOverlayManager.AllocateSprite(parameters);
	flare->m_sprites[c_sunFlareElements] = whiteout;
	whiteout->SetVisible(0);

	flare->m_maximumIntensity = 1.0f;
	flare->m_intensity = 0.0f;
	flare->m_visible = 0;
	flare->m_cameraCount = CountActiveGameCameras();
}

// Retail 0x0046f0a0 (slot +0x18; inside the inventory entry at 0x0046ebc0).
// Fades the intensity towards the maximum while the sun is visible and
// towards zero while it is not, over 150 ms either way.
LegoU32 __fastcall UpdateSunFlare(GameObject* p_object, void*, LegoU32)
{
	SunFlare* flare = (SunFlare*) p_object;
	LegoFloat step = 1.0f / (150.0f / g_simulationStepMilliseconds) * flare->m_maximumIntensity;
	if (flare->m_visible == 0) {
		if (flare->m_intensity > 0.0f) {
			flare->m_intensity -= step;
		}
		if (flare->m_intensity < 0.0f) {
			flare->m_intensity = 0.0f;
		}
		return 0;
	}
	if (flare->m_intensity < flare->m_maximumIntensity) {
		flare->m_intensity = step + flare->m_intensity;
	}
	if (flare->m_intensity > flare->m_maximumIntensity) {
		flare->m_intensity = flare->m_maximumIntensity;
	}
	return 0;
}

// Projects the sun, decides whether it is visible and lays out the sprites.
// The renderer's slot +0xac (a screen-point visibility query; the DX8
// renderer answers 0) is asked first; otherwise a segment from the camera to
// the sun is tested against the collision world. The first element (the sun
// itself) dims with the distance from the screen centre; the others also
// vanish towards the edges. The whiteout shows from three quarters of the
// first element's brightness.
// STUB: LEGORACERS2 0x0046f130
void __fastcall DrawSunFlare(GameObject* p_object, void*)
{
	SunFlare* flare = (SunFlare*) p_object;
	if (g_displayRenderer->m_unk0x4d0 < 5 || g_displayRenderer->m_unk0x4d4 < 4 || flare->m_cameraCount != 1) {
		return;
	}
	LegoU8* camera = (LegoU8*) g_unk0x00679ef0;
	LegoFloat aspect = (LegoFloat) *(LegoS32*) (camera + 0x1bc) / *(LegoS32*) (camera + 0x1b8);
	void* terrain = g_unk0x0067bafc;
	Vector3 sun;
	sun.m_x = 0.0f;
	sun.m_y = 0.0f;
	sun.m_z = 8192.0f;
	LegoS32 index;
	for (index = 0; index < c_sunFlareElements + 1; index++) {
		flare->m_sprites[index]->SetVisible(0);
	}
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_applyDefaultWorldTransform, g_displayRenderer);
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_updateTransformCache, g_displayRenderer);

	Matrix3 matrix;
	matrix.FUN_004a4d30(&flare->m_direction.m_x);
	sun.FUN_004a4e00(&matrix);
	flare->m_visible = 0;
	Vector3 screen;
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	if (!(DecompThiscall(&renderer->m_transformProjectedPoint, g_displayRenderer, &sun, &screen) > 0.0f)) {
		return;
	}
	LegoFloat absX = SunFlareAbs(screen.m_x);
	LegoFloat absY = SunFlareAbs(screen.m_y);
	LegoFloat largest = absY < absX ? absX : absY;
	LegoFloat brightness = 1.0f - largest * 0.5f;
	if (!(brightness > 0.0f)) {
		return;
	}

	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	if (DecompThiscall(
			&renderer->m_rejectUnknownDrawRequest,
			g_displayRenderer,
			*(LegoU32*) &screen.m_x,
			*(LegoU32*) &screen.m_y,
			(LegoU32) &flare->m_visible
		) == 0) {
		void* positionOwner = camera + 0x58;
		typedef const Vector3*(__fastcall * GetPosition)(void*, void*);
		const Vector3* eye = (*(GetPosition**) positionOwner)[5](positionOwner, NULL);
		CollisionQueryResult result;
		LegoU32 hits = g_collisionProxyService->m_vtable->m_querySegment(g_collisionProxyService, NULL, eye, &sun, &result);
		flare->m_visible = hits != 1;
	}
	if (terrain != NULL && *(LegoU32*) ((LegoU8*) terrain + 0x0c) == 1) {
		flare->m_visible = 0;
	}

	if (!(flare->m_intensity > 0.0f)) {
		return;
	}
	brightness = brightness * flare->m_intensity;
	absX = SunFlareAbs(screen.m_x);
	absY = SunFlareAbs(screen.m_y);
	largest = absY < absX ? absX : absY;
	LegoFloat glow = 0.0f;
	if ((1.0f - largest) * flare->m_intensity > 0.0f) {
		glow = (1.0f - largest) * flare->m_intensity;
	}
	LegoU32 scale = SunFlareGrey((LegoU8) RoundSunFlareValue(brightness * 255.0f));
	LegoU32 glowScale = SunFlareGrey((LegoU8) RoundSunFlareValue(glow * 255.0f));

	// Element k sits k eighths of the way from the sun through the centre.
	LegoFloat offsetX = screen.m_x * 0.5f;
	LegoFloat offsetY = screen.m_y * -0.5f;
	LegoFloat stepX = offsetX * 0.0625f + offsetX * 0.0625f;
	LegoFloat stepY = offsetY * 0.0625f + offsetY * 0.0625f;
	LegoFloat positions[c_sunFlareElements][2];
	positions[0][0] = offsetX + 0.5f;
	positions[0][1] = offsetY + 0.5f;
	for (index = 1; index < c_sunFlareElements; index++) {
		positions[index][0] = positions[index - 1][0] - stepX;
		positions[index][1] = positions[index - 1][1] - stepY;
	}

	for (index = 0; index < c_sunFlareElements; index++) {
		const LegoU8* factor = (const LegoU8*) &scale;
		LegoU32 color = flare->m_colors[index];
		LegoU8* bytes = (LegoU8*) &color;
		bytes[2] = (LegoU8) ((factor[2] * bytes[2]) >> 8);
		bytes[1] = (LegoU8) ((factor[1] * bytes[1]) >> 8);
		bytes[0] = (LegoU8) ((factor[0] * bytes[0]) >> 8);
		bytes[3] = (LegoU8) ((factor[3] * bytes[3]) >> 8);
		LegoFloat size[2];
		size[0] = (flare->m_sizes[index][0] + flare->m_sizes[index][0]) * aspect;
		size[1] = flare->m_sizes[index][1] + flare->m_sizes[index][1];
		GlobalOverlaySprite* sprite = flare->m_sprites[index];
		sprite->SetPosition(positions[index]);
		sprite->SetSize(size);
		sprite->SetColor(&color);
		sprite->SetVisible(1);
		scale = glowScale;
	}

	if (brightness > 0.75f) {
		LegoU32 alpha = RoundSunFlareValue((brightness - 0.75f) * 4.0f * 255.0f) & 0xff;
		LegoU32 color = ScaleEffectColor(flare->m_colors[0], alpha);
		GlobalOverlaySprite* whiteout = flare->m_sprites[c_sunFlareElements];
		whiteout->SetColor(&color);
		whiteout->SetVisible(1);
	}
}

// Retail 0x0046f670 (slot +0x1c; inside the inventory entry at 0x0046f130).
void __fastcall RemoveSunFlare(GameObject* p_object, void*)
{
	SunFlare* flare = (SunFlare*) p_object;
	LegoS32 index;
	for (index = 0; index < c_sunFlareElements + 1; index++) {
		flare->m_sprites[index]->Release();
	}
	for (index = 3; index >= 0; index--) {
		g_displayRenderer->ReleaseTextureResourceReference(flare->m_textures[index], 1);
	}
	flare->Remove();
}

static const LegoChar* __fastcall GetSunFlareFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x0046f6f0 (factory slot +0x04; inside the inventory entry at 0x0046f6d0).
static GameObject* __fastcall ConstructSunFlare(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(SunFlare));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) SunFlare((SunFlareTemplate*) p_template);
}

// Retail table 0x00532bb0.
// GLOBAL: LEGORACERS2 0x00532bb0
static const GameObjectFactoryDispatch g_sunFlareFactoryDispatch = {
	&GetSunFlareFactoryClassName,
	&ConstructSunFlare,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct SunFlareFactoryRegistration : GameObjectFactoryEntry {
	SunFlareFactoryRegistration() : GameObjectFactoryEntry("cSunFlare") { m_vtable = &g_sunFlareFactoryDispatch; }
};

// Registered by the static initializer at 0x0046f6d0.
// GLOBAL: LEGORACERS2 0x00571c20
static SunFlareFactoryRegistration g_sunFlareFactoryRegistration;
