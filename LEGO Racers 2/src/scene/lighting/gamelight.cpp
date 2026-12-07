#include "memory/memoryblock.h"
#include "scene/lighting/gamelight.h"

#include "render/core/renderer.h"

#include <string.h>

// STUB: LEGORACERS2 0x004bed30
void GameLightProperties::SetEnabled(LegoS32 p_enabled)
{
	DisplayRenderer* renderer = GetStaticDisplayRenderer();
	RendererLightRecord* record = renderer->GetLightRecord(m_lightIndex);
	if (p_enabled == 1) {
		if ((record->m_flags & 8) == 0) {
			renderer->m_device->LightEnable(record->m_deviceIndex, TRUE);
			record->m_flags |= 8;
		}
		record->m_flags |= 2;
		m_enabled = 1;
	}
	else {
		if ((record->m_flags & 8) != 0) {
			renderer->m_device->LightEnable(record->m_deviceIndex, FALSE);
			record->m_flags &= ~8;
		}
		record->m_flags &= ~2;
		m_enabled = p_enabled;
	}
}

// STUB: LEGORACERS2 0x004bedb0
void GameAmbientLight::ApplyToRenderer()
{
	LegoFloat color[4];
	for (LegoU32 index = 0; index < 4; ++index) {
		color[index] = (LegoFloat) m_color[index] * 0.003921568859368563f;
	}
	GetStaticDisplayRenderer()->SetAmbientColorFloats(color);
}

// STUB: LEGORACERS2 0x004bee30
void GamePointLight::UpdateRendererLight()
{
	DisplayRenderer* renderer = GetStaticDisplayRenderer();
	D3DLIGHT8* light;
	renderer->GetLightData(m_properties.m_lightIndex, &light);
	CopyGameLightProperties(light, this != NULL ? &m_properties : NULL);
	light->Type = D3DLIGHT_POINT;
	light->Range = m_range;
	light->Attenuation0 = 0.0f;
	light->Attenuation1 = m_attenuation;
	light->Attenuation2 = 0.0f;
	light->Falloff = 1.0f;
	Vector3 direction = {0, 0, 0};
	renderer->UpdateLightPose(m_properties.m_lightIndex, &m_position, &direction, m_range);
}

// STUB: LEGORACERS2 0x004beef0
void __cdecl CopyGameLightProperties(D3DLIGHT8* p_light, const GameLightProperties* p_properties)
{
	FillMemoryBlock(p_light, 0, sizeof(*p_light));
	p_light->Ambient.r = p_properties->m_ambient.r;
	p_light->Ambient.g = p_properties->m_ambient.g;
	p_light->Ambient.b = p_properties->m_ambient.b;
	p_light->Diffuse.r = p_properties->m_diffuse.r;
	p_light->Diffuse.g = p_properties->m_diffuse.g;
	p_light->Diffuse.b = p_properties->m_diffuse.b;
	p_light->Specular.r = p_properties->m_specular.r;
	p_light->Specular.g = p_properties->m_specular.g;
	p_light->Specular.b = p_properties->m_specular.b;
}

// FUNCTION: LEGORACERS2 0x004bef60
void GameDirectionalLight::UpdateRendererLight()
{
	DisplayRenderer* renderer = GetStaticDisplayRenderer();
	D3DLIGHT8* light;
	renderer->GetLightData(m_properties.m_lightIndex, &light);
	CopyGameLightProperties(light, this != NULL ? &m_properties : NULL);
	light->Type = D3DLIGHT_DIRECTIONAL;
	Vector3 position = {0, 0, 0};
	renderer->UpdateLightPose(m_properties.m_lightIndex, &position, &m_direction, 2147483648.0f);
}

// FUNCTION: LEGORACERS2 0x004befe0
void GameSpotLight::UpdateRendererLight()
{
	DisplayRenderer* renderer = GetStaticDisplayRenderer();
	D3DLIGHT8* light;
	renderer->GetLightData(m_properties.m_lightIndex, &light);
	CopyGameLightProperties(light, this != NULL ? &m_properties : NULL);
	light->Type = D3DLIGHT_SPOT;
	light->Range = m_range;
	light->Attenuation0 = 0.0f;
	light->Attenuation1 = m_attenuation;
	light->Attenuation2 = 0.0f;
	light->Theta = m_theta;
	light->Phi = m_phi;
	light->Falloff = m_falloff;
	renderer->UpdateLightPose(m_properties.m_lightIndex, &m_position, &m_direction, m_range);
}
