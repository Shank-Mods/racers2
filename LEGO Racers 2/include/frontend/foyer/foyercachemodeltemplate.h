#ifndef LR2_FOYERCACHEMODELTEMPLATE_H
#define LR2_FOYERCACHEMODELTEMPLATE_H

#include "core/strings/charbuffer128.h"
#include "core/strings/charbuffer24.h"
#include "game/objects/gamemanager.h"

#include <string.h>

// A skinned model's object template (0x1f0 bytes): the foyer asset cache's
// models and the walking bosses' bodies.
struct FoyerCacheModelTemplate : GameObjectTemplate {
	LegoU32 m_properties[14];
	CharBuffer128 m_modelPath;
	LegoU32 m_modelFlags;
	CharBuffer128 m_animationPath;
	CharBuffer128 m_skinPath;
};
DECOMP_SIZE_ASSERT(FoyerCacheModelTemplate, 0x1f0);
DECOMP_STATIC_ASSERT(offsetof(FoyerCacheModelTemplate, m_modelPath) == 0x6c);
DECOMP_STATIC_ASSERT(offsetof(FoyerCacheModelTemplate, m_animationPath) == 0xf0);
DECOMP_STATIC_ASSERT(offsetof(FoyerCacheModelTemplate, m_skinPath) == 0x170);

inline void InitializeFoyerCacheModelTemplate(
	FoyerCacheModelTemplate* p_template,
	LegoU32 p_flags,
	const LegoChar* p_name,
	LegoFloat p_property7,
	LegoFloat p_property8,
	LegoFloat p_property10,
	LegoFloat p_scale,
	const LegoChar* p_model,
	const LegoChar* p_animation,
	const LegoChar* p_skin
)
{
	p_template->m_flags = p_flags;
	p_template->m_first = CharBuffer24(p_name);
	p_template->m_second = CharBuffer24("");
	memset(p_template->m_properties, 0, sizeof(p_template->m_properties));
	LegoFloat* values = (LegoFloat*) p_template->m_properties;
	values[6] = 1.0f;
	values[7] = p_property7;
	values[8] = p_property8;
	values[10] = p_property10;
	values[11] = values[12] = values[13] = p_scale;
	p_template->m_modelPath = CharBuffer128(p_model);
	p_template->m_modelFlags = 1;
	p_template->m_animationPath = CharBuffer128(p_animation);
	p_template->m_skinPath = CharBuffer128(p_skin);
}

// The Mars boss's body template (retail 0x0056e2a0, filled by the static
// initializer at 0x00445ce0); frontend/foyer/foyerassetcache.cpp.
GameObjectTemplate* GetMechRacerBodyTemplate();

#endif // LR2_FOYERCACHEMODELTEMPLATE_H
