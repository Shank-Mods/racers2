#ifndef LR2_GAMELIGHT_H
#define LR2_GAMELIGHT_H

// Off Windows (and in the render-types check, LR2_HOST_RENDER_OWN_TYPES) the
// Direct3D records come from the host layer (docs/renderer-port.md). Tested
// without portable.h, which this header does not include first.
#if defined(_WIN32) && !(defined(LR2_HOST_RENDER_OWN_TYPES) && LR2_HOST_RENDER_OWN_TYPES)
#include "directx8.h"
#else
#include "platform/host/hostrendertypes.h"
#endif
#include "game/objects/gamemanager.h"
#include "math/vector3.h"

struct GameLightProperties {
	void ReleaseSecondaryLightProperties();
	void AllocateSecondaryLightProperties();
	D3DCOLORVALUE m_ambient;
	D3DCOLORVALUE m_diffuse;
	D3DCOLORVALUE m_specular;
	LegoS32 m_enabled;
	LegoU32 m_unk0x34;
	LegoS32 m_lightIndex;
	void SetEnabled(LegoS32 p_enabled);
};
DECOMP_SIZE_ASSERT(GameLightProperties, 0x3c);
DECOMP_STATIC_ASSERT(offsetof(GameLightProperties, m_enabled) == 0x30);
DECOMP_STATIC_ASSERT(offsetof(GameLightProperties, m_lightIndex) == 0x38);

// The observed prefix extends through the direction, without a complete
// allocation-size claim for the game object.
struct GameDirectionalLight : GameObject {
	GameLightProperties m_properties;
	Vector3 m_direction;
	void UpdateRendererLight();
};
DECOMP_STATIC_ASSERT(offsetof(GameDirectionalLight, m_properties) == 0x58);
DECOMP_STATIC_ASSERT(offsetof(GameDirectionalLight, m_direction) == 0x94);

// A point light. Its range is also the radius passed to the renderer.
struct GamePointLight : GameObject {
	GameLightProperties m_properties; // 0x58
	Vector3 m_position;               // 0x94
	LegoFloat m_range;                // 0xa0
	LegoU32 m_unk0xa4;                // 0xa4
	LegoFloat m_attenuation;          // 0xa8, linear term
	LegoU32 m_unk0xac;                // 0xac
	void UpdateRendererLight();
};
DECOMP_SIZE_ASSERT(GamePointLight, 0xb0);
DECOMP_STATIC_ASSERT(offsetof(GamePointLight, m_position) == 0x94);

// A spot light ("cSpotLight"): a point light with a direction and a cone.
struct GameSpotLight : GameObject {
	GameLightProperties m_properties; // 0x58
	Vector3 m_position;               // 0x94
	Vector3 m_direction;              // 0xa0, normalized at construction
	LegoFloat m_range;                // 0xac
	LegoU32 m_unk0xb0;                // 0xb0
	LegoFloat m_attenuation;          // 0xb4, linear term
	LegoU32 m_unk0xb8;                // 0xb8
	LegoFloat m_theta;                // 0xbc, inner cone angle
	LegoFloat m_phi;                  // 0xc0, outer cone angle
	LegoFloat m_falloff;              // 0xc4
	void UpdateRendererLight();
};
DECOMP_SIZE_ASSERT(GameSpotLight, 0xc8);
DECOMP_STATIC_ASSERT(offsetof(GameSpotLight, m_direction) == 0xa0);

struct GameAmbientLight {
	undefined m_prefix[0x8c];
	LegoU8 m_color[4];
	void ApplyToRenderer();
};
DECOMP_STATIC_ASSERT(offsetof(GameAmbientLight, m_color) == 0x8c);

void __cdecl CopyGameLightProperties(D3DLIGHT8*, const GameLightProperties*);

#endif
