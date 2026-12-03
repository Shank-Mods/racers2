#include "decomp.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/objects/gameobjectview.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"

#include <stddef.h>

// STUB: LEGORACERS2 0x004ba810
void GameObjectView::SetGameObjectViewport(LegoS32 p_left, LegoS32 p_top, LegoS32 p_width, LegoS32 p_height)
{
	DisplayRenderer* renderer = g_displayRenderer;
	const RendererMainDispatch* dispatch = (const RendererMainDispatch*) renderer->m_vtable;
	DecompThiscallVoid(&dispatch->m_updateViewport, renderer, m_viewportIndex, p_left, p_top, p_width, p_height);
	m_viewportLeft = p_left;
	m_viewportTop = p_top;
	m_projectionWidth = p_width;
	m_projectionHeight = p_height;
}
