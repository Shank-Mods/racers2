#include "render/resources/renderermaterialloading.h"

#include "io/files/winfile.h"
#include "render/buffers/rendererbufferobjects.h"
#include "render/resources/rendererrecords.h"
#if LR2_SWAP_ON_LOAD
#include "byteorder.h"
#endif

// Reads p_count 16-bit indices from the file at the write position of a
// locked buffer.
// FUNCTION: LEGORACERS2 0x004be020
void RendererIndexBuffer::ReadIndices(WinFile* p_file, LegoS32 p_count)
{
	LegoS32 bytes = p_count * 2;
	p_file->Read(m_writtenEnd, bytes, 1);
#if LR2_SWAP_ON_LOAD
	SwapArray16(m_writtenEnd, (LegoU32) p_count); // .MD2 indices are little-endian u16
#endif
	m_writtenEnd += bytes;
}

// Builds a material record from the caller's properties and returns the
// renderer's shared handle for it. PS2 Renderer::LoadMaterial.
// STUB: LEGORACERS2 0x004be050
LegoS32 DisplayRenderer::LoadRendererMaterial(const RendererMaterialProperties* p_properties, LegoU32 p_resourceType)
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
	return AcquireAuxiliaryResource(&record, p_resourceType);
}
