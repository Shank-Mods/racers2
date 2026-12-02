#include "render/core/renderer.h"

// FUNCTION: LEGORACERS2 0x004dc7f0
void DisplayRenderer::SetDepthState(LegoU32 p_enabled)
{
	if (p_enabled == 1) {
		ApplyCachedRenderState(D3DRS_ZENABLE, 1);
		ApplyCachedRenderState(D3DRS_ZWRITEENABLE, 1);
		ApplyCachedRenderState(D3DRS_ZFUNC, 4);
	}
	else {
		ApplyCachedRenderState(D3DRS_ZENABLE, 0);
		ApplyCachedRenderState(D3DRS_ZWRITEENABLE, 0);
	}
}

// STUB: LEGORACERS2 0x004dccc0
void DisplayRenderer::SetAlphaBlendMode(LegoU32 p_mode)
{
	if (m_useBlendModeOverride == 1) {
		p_mode = m_blendModeOverride;
	}

	if (p_mode == 0) {
		ApplyCachedRenderState(D3DRS_ALPHABLENDENABLE, 0);
		ApplyCachedRenderState(D3DRS_ALPHATESTENABLE, 1);
		ApplyCachedRenderState(D3DRS_ZWRITEENABLE, 1);
		return;
	}

	// Retail writes the blend pair in place except for mode 5, and the
	// closing states through the out-of-line cache call.
	switch (p_mode) {
	case 1:
	case 7:
		ApplyCachedRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		ApplyCachedRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		break;
	case 2:
		ApplyCachedRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
		ApplyCachedRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCCOLOR);
		break;
	case 3:
		ApplyCachedRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		ApplyCachedRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
		break;
	case 4:
		ApplyCachedRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
		ApplyCachedRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
		break;
	case 5:
		SetCachedRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
		SetCachedRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		break;
	case 6:
		ApplyCachedRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
		ApplyCachedRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCCOLOR);
		break;
	}

	SetCachedRenderState(D3DRS_ALPHABLENDENABLE, 1);
	SetCachedRenderState(D3DRS_ALPHATESTENABLE, 0);
	SetCachedRenderState(D3DRS_ZWRITEENABLE, 0);
}
