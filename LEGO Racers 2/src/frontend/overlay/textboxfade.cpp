#include "frontend/overlay/textboxfade.h"

#include "audio/service/audioservice.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "frontend/overlay/textboxmanager.h"

namespace
{
inline void SetNestedTextBoxFadeImpl(NestedTextBoxManagerPrefix* p_nested, LegoFloat p_fade)
{
	p_nested->m_scale = p_fade;
	if (p_nested->m_voice != NULL) {
		LegoFloat voiceGain = p_fade == 0.0f ? 1.0f : p_fade;
		DecompThiscallVoid(&p_nested->m_voice->m_vtable->m_setMaximumGain, p_nested->m_voice, voiceGain);
	}

	for (LegoU32 i = 0; i < 4; ++i) {
		GlobalOverlayRecord* record = p_nested->m_records0xac[i];
		if (record != NULL) {
			record->m_elapsed =
				p_fade == 0.0f ? 3.402823466e+38f : *(LegoFloat*) ((LegoU8*) p_nested + 0x18dc) / p_fade;
		}
	}
}

void UpdateTextBoxManagerFadeImpl(TextBoxManager* p_manager, LegoFloat p_fade)
{
	SetNestedTextBoxFadeImpl((NestedTextBoxManagerPrefix*) p_manager->m_nestedManager, p_fade);
}
} // namespace

// FUNCTION: LEGORACERS2 0x00438b50
void __fastcall SetNestedTextBoxFade(NestedTextBoxManagerPrefix* p_nested, void*, LegoFloat p_fade)
{
	SetNestedTextBoxFadeImpl(p_nested, p_fade);
}

// STUB: LEGORACERS2 0x00439040
void TextBoxManager::UpdateFade(LegoFloat p_fade)
{
	UpdateTextBoxManagerFadeImpl(this, p_fade);
}

// FUNCTION: LEGORACERS2 0x0045fad0
void __fastcall SetNpcTextManagerFade(GameObject* p_manager, void*, LegoFloat p_fade)
{
	*(LegoFloat*) ((LegoU8*) p_manager + 0x68) = p_fade;
	((TextBoxManager*) *(void**) ((LegoU8*) p_manager + 0x58))->UpdateFade(p_fade);
}
