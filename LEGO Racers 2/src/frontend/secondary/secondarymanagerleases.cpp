#include "frontend/secondary/secondarymanagerleases.h"

#include "game/state/gamerandom.h"

struct MenuPreviewCameraLeaseView {
	undefined m_prefix[0x1c0];
	LegoU32 m_enabled;
};
DECOMP_STATIC_ASSERT(offsetof(MenuPreviewCameraLeaseView, m_enabled) == 0x1c0);

static inline LegoS32 GenerateMenuPreviewLeaseKey()
{
	GameIntegerRandom& stream = GetGameRandomState()->m_integerStreams[1];
	stream.m_state = stream.m_multiplier * stream.m_state + stream.m_increment;
	return stream.m_state == 0xffffffff ? 0 : (LegoS32) stream.m_state;
}

// STUB: LEGORACERS2 0x004290b0
LegoS32 SecondaryManager::AcquirePreviewCamera(void** p_output)
{
	LegoS32 index = 0;
	while (index < 3) {
		if (m_resourceIds[index] == -1) {
			m_resourceIds[index] = GenerateMenuPreviewLeaseKey();
			*p_output = m_resourcePointers[index];
			LegoS32 result = m_resourceIds[index];
			return result;
		}
		index++;
	}
	return -1;
}

// FUNCTION: LEGORACERS2 0x00429130
void SecondaryManager::ReleasePreviewCamera(void** p_output, LegoS32 p_key)
{
	LegoS32 index;
	for (index = 0; index < 3; ++index) {
		if (m_resourceIds[index] == p_key) {
			break;
		}
	}
	if (index < 3) {
		m_resourceIds[index] = -1;
		*p_output = NULL;
		((MenuPreviewCameraLeaseView*) m_resourcePointers[index])->m_enabled = 0;
	}
}

// STUB: LEGORACERS2 0x00429180
LegoS32 SecondaryManager::AcquireMenuPreviewCharacter(void** p_output)
{
	if (m_unk0x130 != -1) {
		return -1;
	}
	m_unk0x130 = GenerateMenuPreviewLeaseKey();
	*p_output = (void*) m_unk0x12c;
	return m_unk0x130;
}

// STUB: LEGORACERS2 0x00429220
LegoS32 SecondaryManager::AcquireMenuPreviewAmbient(void** p_output)
{
	if (m_unk0x138 != -1) {
		return -1;
	}
	m_unk0x138 = GenerateMenuPreviewLeaseKey();
	*p_output = m_unk0x134;
	return m_unk0x138;
}

// FUNCTION: LEGORACERS2 0x00429280
void SecondaryManager::ReleaseMenuPreviewAmbient(void** p_output, LegoS32)
{
	m_unk0x138 = -1;
	*p_output = NULL;
}

// STUB: LEGORACERS2 0x004292a0
LegoS32 SecondaryManager::AcquireMenuPreviewLight(void** p_output)
{
	for (LegoS32 index = 0; index < 3; ++index) {
		if (m_moreResourceIds[index] == -1) {
			m_moreResourceIds[index] = GenerateMenuPreviewLeaseKey();
			*p_output = m_moreResourcePointers[index];
			return m_moreResourceIds[index];
		}
	}
	LegoS32 result = -1;
	return result;
}
