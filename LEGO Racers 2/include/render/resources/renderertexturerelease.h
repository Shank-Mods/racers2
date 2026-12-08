#ifndef LR2_RENDERERTEXTURERELEASE_H
#define LR2_RENDERERTEXTURERELEASE_H

#include "render/resources/rendererrecords.h"

// Kept out of rendererrecords.h: the extra inline body in every unit that
// includes the records flips a register tie in LoadMenuBoxTextures.

// Releases the primary (0) or secondary (1) texture. Retail tests flag 8 of
// +0x9c first (a byte compare) and releases the handle in either branch. It
// is in line in the texture-record loops; retail's out-of-line copy is
// called once by RefreshTextureFormats, where our draft still expands it.
// STUB: LEGORACERS2 0x004dbfb0
inline void RendererTextureRecord::ReleaseTexture(LegoU32 p_slot)
{
	RenderBaseTextureHandle* texture = &m_primaryTexture + p_slot;
	if (*texture != NULL) {
		if ((m_flags0x9c & 8) == 8) {
			(*texture)->Release();
		}
		else {
			(*texture)->Release();
		}
		*texture = NULL;
	}
}

#endif // LR2_RENDERERTEXTURERELEASE_H
