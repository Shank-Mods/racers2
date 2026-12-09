#include "frontend/overlay/textboxmanager.h"

#include "audio/service/audioservice.h"
#include "core/strings/charbuffer24.h"
#include "frontend/dialogue/npctextmanager.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/session/gamecontrollerplayers.h"
#include "game/session/gamecontrollersession.h"
#include "game/state/gamerandom.h"
#include "math/floatround.h"
#include "memory/memoryheap.h"
#include "render/fonts/bitmapfontset.h"

#include <new>
#include <stdio.h>

void* __fastcall SelectPauseTargetData(GameObject*, void*, LegoU32 p_mode);

namespace
{
}

// GLOBAL: LEGORACERS2 0x0056c020
TextBoxFormattingState g_textBoxFormattingState;

namespace
{
// The overlay text records (+0xa8..+0xb8) and sprites (+0x7c..+0xa4), released
// from the last to the first as retail does.
inline void ReleaseTextBoxOverlays(GameObject* p_object)
{
	LegoU8* bytes = (LegoU8*) p_object;
	LegoS32 offset;
	for (offset = 0xb8; offset >= 0xac; offset -= 4) {
		GlobalOverlayRecord** record = (GlobalOverlayRecord**) (bytes + offset);
		if (*record != NULL) {
			(*record)->Release();
			*record = NULL;
		}
	}
	GlobalOverlayRecord** record = (GlobalOverlayRecord**) (bytes + 0xa8);
	if (*record != NULL) {
		(*record)->Release();
		*record = NULL;
	}
	for (offset = 0xa4; offset >= 0x7c; offset -= 4) {
		GlobalOverlaySprite** sprite = (GlobalOverlaySprite**) (bytes + offset);
		if (*sprite != NULL) {
			(*sprite)->Release();
			*sprite = NULL;
		}
	}
}

LegoS32 ConvertTextBoxTimeToInteger(LegoFloat p_time)
{
	LegoS32 result;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld p_time
		fistp result
	}
#else
	result = RoundToNearestEvenInt(p_time);
#endif
	return result;
}
} // namespace

// GLOBAL: LEGORACERS2 0x00530a68
extern const TextBoxManagerDispatch g_textBoxManagerDispatch = {
	&TextBoxManagerDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&TextBoxManagerInitialize,
	&GameObjectBaseTrue,
	&GameObjectBaseZeroOneArgument,
	&TextBoxManagerRemove,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&GameObjectBaseDrawChild,
	&GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument,
	&TextBoxManagerGetObjectSize,
};

// GLOBAL: LEGORACERS2 0x00530a10
extern const NestedTextBoxManagerDispatch g_nestedTextBoxManagerDispatch = {
	&NestedTextBoxManagerDestroy, &GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,          &GameObjectBaseNoOp,
	&TextBoxInitialiseObject,     &GameObjectBaseZero,
	&NestedTextBoxManagerUpdate,  &TextBoxShutDownObject,
	&GameObjectBaseZero,          &GameObjectBaseZero,
	&GameObjectBaseNoOp,          &GameObjectBaseNoOp,
	&GameObjectBaseDrawChild,     &GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,          &GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,          &GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,  &GameObjectBaseNoOpOneArgument,
	&TextBoxGetObjectSize,
};

// STUB: LEGORACERS2 0x00437970
NestedTextBoxManagerPrefix::NestedTextBoxManagerPrefix(GameObjectTemplate* p_template)
	: GameObject(e_gameObjectClass9, p_template, NULL)
{
	m_active = 0;
	m_selected = -1;
	m_unk0x60 = 0;
	m_unk0x68 = 0;
	m_scale = 1.0f;
	m_voice = NULL;
	m_selectedResource = -1;
	m_resourceElapsed = 0.0f;
	m_vtable = (const GameObjectDispatchView*) &g_nestedTextBoxManagerDispatch;
	LegoU32 i;
	for (i = 0; i < 11; ++i) {
		m_sprites0x7c[i] = NULL;
	}
	m_record0xa8 = NULL;
	for (i = 0; i < 4; ++i) {
		m_records0xac[i] = NULL;
	}
}

namespace
{
inline void PrepareNestedTextBoxManagerForDestruction(GameObject* p_object)
{
	p_object->m_vtable = (const GameObjectDispatchView*) &g_nestedTextBoxManagerDispatch;
	p_object->GameObject::~GameObject();
}
} // namespace

// PS2 cTextBox::GetObjectSize.
// FUNCTION: LEGORACERS2 0x004379f0
LegoU32 __fastcall TextBoxGetObjectSize(GameObject*, void*)
{
	return 0x18e0;
}

// FUNCTION: LEGORACERS2 0x00437a00
GameObject* __fastcall NestedTextBoxManagerDestroy(GameObject* p_object, void*, LegoU32 p_flags)
{
	DecompThiscallFunctionVoid(&NestedTextBoxManagerDestructor, p_object);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// FUNCTION: LEGORACERS2 0x00437a20
void __fastcall NestedTextBoxManagerDestructor(GameObject* p_object, void*)
{
	PrepareNestedTextBoxManagerForDestruction(p_object);
}

// PS2 cTextBox::InitialiseObject.
// FUNCTION: LEGORACERS2 0x00437a30
void __fastcall TextBoxInitialiseObject(GameObject* p_object, void*)
{
	p_object->GameObject::Initialize();
	*(LegoFloat*) ((LegoU8*) p_object + 0x18dc) = g_npcTextCharacterInterval;
}

// PS2 cTextBox::ShutDownObject.
// STUB: LEGORACERS2 0x00437a50
void __fastcall TextBoxShutDownObject(GameObject* p_object, void*)
{
	// Only the overlays: retail leaves the speaker's voice resource and the
	// active speaker (+0x58) alone here, unlike ClearTextBoxManagerResources.
	ReleaseTextBoxOverlays(p_object);
	p_object->GameObject::Remove();
}

// STUB: LEGORACERS2 0x00437ac0
LegoU32 __fastcall NestedTextBoxManagerUpdate(GameObject* p_object, void*, LegoFloat p_elapsedSeconds)
{
	LegoU8* bytes = (LegoU8*) p_object;
	if (*(LegoU32*) (bytes + 0x58) == 0) {
		return 0;
	}

	((NestedTextBoxManagerPrefix*) p_object)->UpdateVoiceResource(p_elapsedSeconds);
	if (*(LegoU32*) (bytes + 0x60) != 0) {
		return 0;
	}

	LegoFloat* accumulatedTime = (LegoFloat*) (bytes + 0x18d4);
	LegoFloat* duration = (LegoFloat*) (bytes + 0x18d8);
	*accumulatedTime = p_elapsedSeconds * *(LegoFloat*) (bytes + 0x6c) + *accumulatedTime;
	if (*accumulatedTime >= 0.6f && ((NestedTextBoxManagerPrefix*) p_object)->HasActivePauseTarget()) {
		*accumulatedTime = 0.0f;
		*duration = 0.0f;
	}

	const LegoS32 numSlots = *(LegoS32*) (bytes + 0x18c0);
	const LegoS32 textCount = *(LegoS32*) (bytes + 0x18c4);
	const LegoS32 cursor = *(LegoS32*) (bytes + 0x18c8);
	if (cursor >= textCount && *accumulatedTime >= *duration) {
		*(LegoU32*) (bytes + 0x60) = 1;
		*(LegoFloat*) (bytes + 0x18dc) = 0.1f;
		return 1;
	}

	if (!(*accumulatedTime >= *duration)) {
		if (cursor < textCount) {
			const LegoS32 rounded = ConvertTextBoxTimeToInteger(*accumulatedTime * 100.0f);
			GlobalOverlaySprite* sprite = *(GlobalOverlaySprite**) (bytes + 0xa4);
			sprite->SetVisible(((LegoU32) rounded & 0x7f) < 0x40);
		}
		return 1;
	}

	const LegoS32 newSlot = ((*(LegoS32*) (bytes + 0xbc) + 1) % numSlots);
	*accumulatedTime -= *duration;
	BitmapFont* font = g_gameController.m_fontSet->m_fonts[0];
	const LegoFloat lineHeight = font->m_unk0x20 * font->m_scaleY;

	for (LegoS32 i = 1; i < numSlots; ++i) {
		const LegoS32 sourceIndex = cursor - i;
		if (sourceIndex < 0) {
			break;
		}
		LegoS32 recordIndex = newSlot - i;
		if (recordIndex < 0) {
			recordIndex += numSlots;
		}
		GlobalOverlayRecord* record = *(GlobalOverlayRecord**) (bytes + 0xac + recordIndex * 4);
		const LegoU16* text = (const LegoU16*) (bytes + 0xc0 + sourceIndex * 0x100);
		record->InitializeText(text, 0, 0.0f);
	}

	if (cursor >= numSlots) {
		for (LegoS32 i = 0; i < numSlots; ++i) {
			if (i != newSlot) {
				// The older lines move up by one line.
				const LegoFloat offset[2] = {0.0f, -lineHeight};
				GlobalOverlayRecord* record = *(GlobalOverlayRecord**) (bytes + 0xac + i * 4);
				record->Translate(offset);
			}
		}
	}

	LegoS32 visibleLine = cursor;
	if (visibleLine >= numSlots) {
		visibleLine = numSlots - 1;
	}
	const LegoFloat position[2] = {
		g_textBoxFormattingState.m_horizontalOrigin + g_textBoxFormattingState.m_leftOffset +
			*(LegoFloat*) (bytes + 0x18cc) + g_textBoxFormattingState.m_rightOffset,
		(LegoFloat) (visibleLine + 1) * lineHeight + g_textBoxFormattingState.m_topOffset +
			*(LegoFloat*) (bytes + 0x18d0),
	};
	GlobalOverlayRecord* currentRecord = *(GlobalOverlayRecord**) (bytes + 0xac + newSlot * 4);
	currentRecord->SetPosition(position, 0xffffffff);

	const LegoU16* currentText = (const LegoU16*) (bytes + 0xc0 + cursor * 0x100);
	currentRecord->InitializeText(currentText, 0, 0.0f);
	const LegoFloat characterDuration = *(LegoFloat*) (bytes + 0x18dc);
	*duration = (LegoFloat) currentRecord->GetTextLength() * characterDuration;
	// The typewriter effect's time per character.
	currentRecord->InitializeText(currentText, 0x10, characterDuration / *(LegoFloat*) (bytes + 0x6c));
	*(LegoS32*) (bytes + 0xbc) = newSlot;
	*(LegoS32*) (bytes + 0x18c8) = cursor + 1;
	if (cursor + 1 >= textCount) {
		(*(GlobalOverlaySprite**) (bytes + 0xa4))->SetVisible(0);
	}
	else {
		const LegoS32 rounded = ConvertTextBoxTimeToInteger(*accumulatedTime * 100.0f);
		(*(GlobalOverlaySprite**) (bytes + 0xa4))->SetVisible(((LegoU32) rounded & 0x7f) < 0x40);
	}
	return 1;
}

// STUB: LEGORACERS2 0x00438540
void __fastcall ClearTextBoxManagerResources(GameObject* p_object, void*)
{
	*(GameObject**) ((LegoU8*) p_object + 0x58) = NULL;
	DecompThiscallFunctionVoid(&ReleaseTextBoxManagerResource, p_object);
	ReleaseTextBoxOverlays(p_object);
}

// STUB: LEGORACERS2 0x00438be0
LegoBool32 NestedTextBoxManagerPrefix::HasActivePauseTarget()
{
	if (g_gameController.m_state != 1) {
		return FALSE;
	}

	LegoU8* session = (LegoU8*) GetGameControllerSession();
	const LegoS32 playerCount = *(LegoS32*) (session + 0x18);
	for (LegoS32 i = 0; i < playerCount; ++i) {
		if (*(LegoU32*) (session + 0x58 + i * 0x344) == 1) {
			GameObject* object = *(GameObject**) (session + 0x28 + i * sizeof(GameObject*));
			const LegoU8* pauseData = (const LegoU8*) DecompThiscallFunction(&SelectPauseTargetData, object, 0);
			if ((*(const LegoU32*) (pauseData + 8) & 8) != 0) {
				return TRUE;
			}
		}
	}
	return FALSE;
}

// FUNCTION: LEGORACERS2 0x00438c90
void __fastcall ReleaseTextBoxManagerResource(GameObject* p_object, void*)
{
	NestedTextBoxManagerPrefix* manager = (NestedTextBoxManagerPrefix*) p_object;
	if (manager->m_voice != NULL) {
		DecompThiscallVoid(&manager->m_voice->m_vtable->m_clearSourceFlag, manager->m_voice);
		manager->m_voice = NULL;
	}
	manager->m_resourceElapsed = 0.0f;
}

// STUB: LEGORACERS2 0x00438cb0
void NestedTextBoxManagerPrefix::UpdateVoiceResource(LegoFloat p_elapsedSeconds)
{
	if (m_unk0x64 == 1 || m_selected <= -1 || g_npcTextSpeakers[m_selected].m_voiceCategory == -1) {
		DecompThiscallFunctionVoid(&ReleaseTextBoxManagerResource, this);
		return;
	}

	if (m_voice != NULL) {
		m_resourceElapsed += p_elapsedSeconds;
		if (!(m_resourceElapsed >= 0.05f)) {
			return;
		}

		AudioService* audio = GetAudioService(1);
		LegoU32 sourceId = DecompThiscall(&m_voice->m_vtable->m_getIndex, m_voice);
		if (DecompThiscall(&audio->m_vtable->m_isSourcePlaying, audio, sourceId) != 0) {
			return;
		}
		DecompThiscallFunctionVoid(&ReleaseTextBoxManagerResource, this);
	}

	if (m_unk0x60 != 0) {
		return;
	}

	m_voice = DecompThiscallFunction(&SelectTextBoxVoice, this, m_selected, &m_selectedResource);
	DecompThiscallVoid(&m_voice->m_vtable->m_setMaximumGain, m_voice, m_scale);
	DecompThiscallVoid(&m_voice->m_vtable->m_resetPlaybackState, m_voice);
}

namespace
{
struct TextBoxVoiceCategory {
	LegoU32 m_variantCount;
	const LegoChar* m_voiceName;
};

const TextBoxVoiceCategory g_textBoxVoiceCategoryInfo[6] = {
	{7, "JibberBerg"},
	{10, "JibberGenFemale"},
	{8, "JibberGenMale"},
	{10, "JibberMartian"},
	{10, "JibberWarrior"},
	{6, "JibberAngry"},
};
} // namespace

// STUB: LEGORACERS2 0x00438d60
AudioSourceRecord* __fastcall SelectTextBoxVoice(
	NestedTextBoxManagerPrefix* p_manager,
	void*,
	LegoS32 p_voiceIndex,
	LegoS32* p_previousVoiceIndex
)
{
	LegoS32 category;
	if (p_manager->m_unk0x64 == 2) {
		category = 5;
	}
	else if (p_voiceIndex == 0x3d || p_voiceIndex == 0x3e) {
		const LegoU32 playerIndex = (LegoU32) (p_voiceIndex - 0x3d);
		const StartupPlayerSettings* player =
			(const StartupPlayerSettings*) ((const LegoU8*) GetGameControllerSession() + 0x4c +
											playerIndex * sizeof(StartupPlayerSettings));
		category = player->m_unk0x334 != 0 ? 2 : 1;
	}
	else {
		category = g_npcTextSpeakers[p_voiceIndex].m_voiceCategory;
	}

	const TextBoxVoiceCategory* info = &g_textBoxVoiceCategoryInfo[category];
	LegoU32 count = info->m_variantCount;
	if (*p_previousVoiceIndex >= 0) {
		--count;
	}

	GameIntegerRandom* random = &GetGameRandomState()->m_integerStreams[1];
	random->m_state = random->m_state * random->m_multiplier + random->m_increment;
	const LegoS32 scaled = (LegoS32) (((random->m_state >> 8) * count));
	LegoS32 selected = scaled >> 24;
	if (*p_previousVoiceIndex >= 0 && selected >= *p_previousVoiceIndex) {
		++selected;
	}
	*p_previousVoiceIndex = selected;

	CharBuffer24 resourceName;
	sprintf(resourceName.m_data, "%s%d", info->m_voiceName, selected + 1);
	AudioService* audio = GetAudioService(1);
	return DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) g_gameController.m_npcTextManager, resourceName.m_data);
}

static void __fastcall DestructTextBoxManager(GameObject* p_object, void*);

// STUB: LEGORACERS2 0x00438e50
TextBoxManager::TextBoxManager(GameObjectTemplate* p_template) : GameObject(e_gameObjectClass9, p_template, NULL)
{
	m_nestedManager = NULL;
	m_vtable = (const GameObjectDispatchView*) &g_textBoxManagerDispatch;
}

// FUNCTION: LEGORACERS2 0x00438e80
LegoU32 __fastcall TextBoxManagerGetObjectSize(GameObject*, void*)
{
	return 0x5c;
}

// FUNCTION: LEGORACERS2 0x00438e90
GameObject* __fastcall TextBoxManagerDestroy(GameObject* p_object, void*, LegoU32 p_flags)
{
	DecompThiscallFunctionVoid(&DestructTextBoxManager, p_object);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// The destructor proper: restores the table and runs the base destructor.
// FUNCTION: LEGORACERS2 0x00438eb0
static void __fastcall DestructTextBoxManager(GameObject* p_object, void*)
{
	p_object->m_vtable = (const GameObjectDispatchView*) &g_textBoxManagerDispatch;
	p_object->GameObject::~GameObject();
}

// FUNCTION: LEGORACERS2 0x00438ec0
void TextBoxManager::Initialize()
{
	if ((m_flags & 0x800000) == 0) {
		TextBoxManagerTemplate nestedTemplate(GameObjectTemplate(2));
		{
			LegoChar name[16];
			sprintf(name, "Text Box %d", 0);
			nestedTemplate.m_first = CharBuffer24(name);
		}

		void* storage = AllocateHeapMemory(0x18e0);
		m_nestedManager = storage != NULL ? new (storage) NestedTextBoxManagerPrefix(&nestedTemplate) : NULL;
		DecompThiscallVoid(&m_nestedManager->m_vtable->m_initialize, m_nestedManager);
		LegoU32& flags = m_nestedManager->m_flags;
		flags |= 0x400000;
	}
	GameObject::Initialize();
}

void __fastcall TextBoxManagerInitialize(GameObject* p_object, void*)
{
	((TextBoxManager*) p_object)->Initialize();
}

// STUB: LEGORACERS2 0x00438fa0
void TextBoxManager::Remove()
{
	GameObject::Remove();
	GameObject* nested = m_nestedManager;
	if (nested != NULL) {
		DecompThiscallVoid(&nested->m_vtable->m_remove, nested);
		DecompThiscall(&nested->m_vtable->m_destroy, nested, 1);
		m_nestedManager = NULL;
	}
}

void __fastcall TextBoxManagerRemove(GameObject* p_object, void*)
{
	((TextBoxManager*) p_object)->Remove();
}
