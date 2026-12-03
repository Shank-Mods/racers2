#include "render/resources/rendererresourcecallbacks.h"

#include "render/core/renderer.h"

#include <string.h>

LegoBool32 RendererAuxiliaryResourceRecord::ClearAuxiliaryResourceCallback(RendererAuxiliaryResourceCallback p_callback)
{
	if (m_path[0] == '\0' || m_callback != p_callback) {
		return FALSE;
	}
	m_callback = NULL;
	return TRUE;
}

// FUNCTION: LEGORACERS2 0x004c10d0
void DisplayRenderer::RegisterResourceCallback(const LegoChar* p_path, RendererAuxiliaryResourceCallback p_callback)
{
	m_resourceLookup[m_resourceLookupCount].m_callback = p_callback;
	strcpy(m_resourceLookup[m_resourceLookupCount].m_path, p_path);
	m_resourceLookupCount++;

	RendererAuxiliaryResourceRecord* record = FindAuxiliaryResource(p_path);
	if (record != NULL) {
		record->SetCallback(p_callback);
	}
}

// STUB: LEGORACERS2 0x004c1150
void DisplayRenderer::UnregisterResourceCallback(RendererAuxiliaryResourceCallback p_callback)
{
	LegoS32 index = 0;
	while (index < m_resourceLookupCount && m_resourceLookup[index].m_callback != p_callback) {
		index++;
	}
	if (index >= m_resourceLookupCount) {
		return;
	}

	RendererResourceLookupEntry* entry = &m_resourceLookup[index];
	RendererAuxiliaryResourceRecord* record = FindAuxiliaryResource(entry->m_path);
	if (record != NULL) {
		record->ClearAuxiliaryResourceCallback(p_callback);
	}

	LegoS32 newCount = --m_resourceLookupCount;
	if (index < newCount) {
		m_resourceLookup[index] = m_resourceLookup[newCount];
	}
}
