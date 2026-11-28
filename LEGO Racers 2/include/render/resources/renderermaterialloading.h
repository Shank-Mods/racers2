#ifndef LR2_RENDERERMATERIALLOADING_H
#define LR2_RENDERERMATERIALLOADING_H

#include "render/core/renderer.h"

// The seven words callers pass to the material loader at 0x004be050; they are
// the arguments of RendererAuxiliaryResourceRecord::InitializeMaterial in order.
struct RendererMaterialProperties {
	LegoU32 m_mode;            // 0x00
	LegoU32 m_color0;          // 0x04
	LegoU32 m_color1;          // 0x08
	LegoU32 m_color2;          // 0x0c
	LegoFloat m_color1Scale;   // 0x10
	LegoFloat m_powerScale;    // 0x14
	LegoFloat m_modeFactor;    // 0x18
};
DECOMP_SIZE_ASSERT(RendererMaterialProperties, 0x1c);

LegoS32 __fastcall LoadRendererMaterial(
	DisplayRenderer* p_renderer,
	void*,
	const RendererMaterialProperties* p_properties,
	LegoU32 p_resourceType
);

#endif // LR2_RENDERERMATERIALLOADING_H
