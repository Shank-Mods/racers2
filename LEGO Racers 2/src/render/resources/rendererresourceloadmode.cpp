#include "render/core/renderer.h"
#include "render/models/modelresourcereferences.h"
#include "render/resources/rendererrecords.h"

#include <string.h>

namespace
{
struct RendererLoadableResource {
	struct Dispatch {
		void* m_unk0x00;
		LegoU32(__fastcall* m_load)(RendererLoadableResource*, void*);
	};
	const Dispatch* m_vtable;
	LegoU16 m_id;
	LegoU16 m_flags;
};
DECOMP_STATIC_ASSERT(offsetof(RendererLoadableResource, m_flags) == 6);
} // namespace

// FUNCTION: LEGORACERS2 0x004c14f0
void DisplayRenderer::SetResourceLoadMode(LegoU32 p_mode)
{
	m_resourceLoadMode = p_mode;
	if (p_mode == 0) {
		for (LegoS32 index = 0; index < m_resourceReferenceCount; ++index) {
			RendererLoadableResource* resource = (RendererLoadableResource*) m_resourceReferences[index].m_resource;
			if ((resource->m_flags & 2) == 2) {
				DecompThiscall(&resource->m_vtable->m_load, resource);
			}
		}
	}
}

// The face markers the sky box textures end with ("<name>_RT.TGA" and so on).
static const LegoChar* const g_skyBoxFaceMarkers[6] = {"_RT.", "_LF.", "_DN.", "_UP.", "_BK.", "_FR."};

// Called by the sky box setup: finds, among the model's textures, the one for
// each of the six faces. Only when every face is found does the renderer use
// the sky box (m_unk0x4dc) and its cube texture.
// STUB: LEGORACERS2 0x004c1540
void DisplayRenderer::SetSkyBoxTextures(const ModelResourceReferences* p_resources, LegoS32 p_cubeTexture)
{
	LegoS32* faceTexture = m_cachedTextureRecordIds;
	for (LegoS32 face = 0; face < 6; face++, faceTexture++) {
		LegoS32 texture;
		for (texture = 0; texture < p_resources->m_textureCount; texture++) {
			RendererTextureRecord* record = m_vtable->m_getTextureRecord(this, NULL, p_resources->GetTexture(texture));
			if (record == NULL) {
				continue;
			}
			LegoS32 length = strlen(record->m_resourcePath);
			const LegoChar* end = record->m_resourcePath + length;
			if (length <= 7) {
				continue;
			}
			LegoS32 index;
			for (index = 0; index < 4; index++) {
				if (end[index - 7] != g_skyBoxFaceMarkers[face][index]) {
					break;
				}
			}
			if (index == 4) {
				*faceTexture = p_resources->GetTexture(texture);
				break;
			}
		}
		if (texture == p_resources->m_textureCount) {
			m_unk0x4dc = 0;
			return;
		}
	}
	m_unk0x4dc = 1;
	m_unk0x4f8 = p_cubeTexture;
}
