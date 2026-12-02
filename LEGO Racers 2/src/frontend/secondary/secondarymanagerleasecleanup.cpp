#include "frontend/secondary/secondarymanagerleases.h"
#include "game/character/charactervisual.h"
#include "game/objects/gameanimatedobject.h"
#include "scene/lighting/gamelight.h"

// STUB: LEGORACERS2 0x004291e0
void SecondaryManager::ReleasePreviewCharacter(void** p_output, LegoS32)
{
	m_unk0x130 = -1;
	*p_output = NULL;
	CharacterVisual* character = (CharacterVisual*) m_unk0x12c;
	character->PrepareForHiddenPreview();
	((GameAnimatedObject*) character->m_body)->SetAnimationTransformEnabled(0);
}

// FUNCTION: LEGORACERS2 0x00429320
void SecondaryManager::ReleaseMenuPreviewLight(void** p_output, LegoS32 p_key)
{
	for (LegoS32 index = 0; index < 3; ++index) {
		if (m_moreResourceIds[index] == p_key) {
			m_moreResourceIds[index] = -1;
			*p_output = NULL;
			((GameDirectionalLight*) m_moreResourcePointers[index])->m_properties.SetEnabled(0);
			return;
		}
	}
}
