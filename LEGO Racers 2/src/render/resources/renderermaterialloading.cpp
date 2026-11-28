#include "render/resources/renderermaterialloading.h"

#include "render/resources/rendererrecords.h"

// Builds a material record from the caller's properties and returns the
// renderer's shared handle for it. PS2 Renderer::LoadMaterial.
// STUB: LEGORACERS2 0x004be050
LegoS32 __fastcall LoadRendererMaterial(
	DisplayRenderer* p_renderer,
	void*,
	const RendererMaterialProperties* p_properties,
	LegoU32 p_resourceType
)
{
	RendererAuxiliaryResourceRecord record;
	record.m_mode = 0;
	record.m_callback = NULL;
	record.m_path[0] = 0;
	record.InitializeMaterial(
		p_properties->m_mode,
		p_properties->m_color0,
		p_properties->m_color1,
		p_properties->m_color2,
		p_properties->m_color1Scale,
		p_properties->m_powerScale,
		p_properties->m_modeFactor
	);
	return p_renderer->AcquireAuxiliaryResource(&record, p_resourceType);
}
