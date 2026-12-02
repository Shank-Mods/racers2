#ifndef LR2_RENDERERRESOURCECALLBACKS_H
#define LR2_RENDERERRESOURCECALLBACKS_H

#include "render/resources/rendererrecords.h"
#include "types.h"

class DisplayRenderer;

void __fastcall RegisterResourceCallback(
	DisplayRenderer* p_renderer,
	void* p_edx,
	const LegoChar* p_path,
	RendererAuxiliaryResourceCallback p_callback
);

#endif // LR2_RENDERERRESOURCECALLBACKS_H
