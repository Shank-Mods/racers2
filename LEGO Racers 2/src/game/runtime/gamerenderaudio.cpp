#include "game/runtime/gamerenderaudio.h"

#include "render/buffers/rendererbufferobjects.h"
#include "render/models/modelresource.h"

// The rest of this retail unit (0x004e83c0-0x004e8e90) is in
// render/debug/visualisation.cpp, which also holds its globals.
extern VizSource g_vizVertexSource;
extern VizSource g_vizTriangleSource;

// Called after every frame is presented: restores the visualisation defaults
// and empties the shared mesh for the next frame.
// FUNCTION: LEGORACERS2 0x004e8830
void VizFinishFrame()
{
	if (!IsVizActive()) {
		return;
	}

	VizResetState(1);
	g_vizVertexSource.Set(0, NULL, 0);
	g_vizTriangleSource.Set(0, NULL, 0);
	if (g_vizModel != NULL) {
		ModelPrimitiveTextureRecord* mesh = g_vizModel->m_groups->m_primitives;
		RendererIndexBuffer* indices = mesh->m_indexBuffer;
		mesh->m_primitiveCount = 0;
		mesh->m_vertexCount = 0;
		indices->m_writtenEnd = indices->m_data;
	}
}
