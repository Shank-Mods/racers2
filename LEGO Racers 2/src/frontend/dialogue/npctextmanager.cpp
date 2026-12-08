#include "frontend/dialogue/npctextmanager.h"

#include "decompthiscallwide.h"
#include "frontend/foyer/foyerselectionhelpers.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "frontend/overlay/textboxmanager.h"
#include "frontend/preview/secondarycarselector.h"
#include "frontend/secondary/secondarymanager.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/session/gamecontrollersession.h"
#include "io/localization/localizedstringtable.h"
#include "memory/memoryheap.h"

#include <string.h>

// GLOBAL: LEGORACERS2 0x00530a04
LegoFloat g_npcTextCharacterInterval = 0.1f;

LegoBool32 __fastcall FindNpcTextStringByName(LocalizedStringTable*, void*, const LegoChar*, const LegoU16**);
const LegoFloat* __fastcall GetSecondaryProgressLayoutPosition(const void* p_array, void*, LegoU32 p_index);

void __fastcall InitializeNestedNpcTextBox(
	NestedTextBoxManagerPrefix*,
	void*,
	const LegoU16*,
	const LegoU32*,
	const LegoU32*,
	LegoU32,
	LegoU32,
	LegoU32,
	LegoU32
); // 00437dc0

// STUB: LEGORACERS2 0x00438fd0
GameObject* __fastcall ConfigureNpcTextBox(
	GameObject* p_manager,
	void*,
	const LegoU16* p_text,
	const LegoU32* p_firstMetrics,
	const LegoU32* p_secondMetrics,
	LegoU32 p_mode,
	LegoU32 p_textStyle,
	LegoU32 p_flags,
	LegoU32 p_style
)
{
	TextBoxManager* manager = (TextBoxManager*) p_manager;
	NestedTextBoxManagerPrefix* nested = (NestedTextBoxManagerPrefix*) manager->m_nestedManager;
	if (nested->m_active != 0) {
		return NULL;
	}

	DecompThiscallFunctionVoid(
		&InitializeNestedNpcTextBox,
		nested,
		p_text,
		p_firstMetrics,
		p_secondMetrics,
		p_mode,
		p_textStyle,
		p_flags,
		p_style
	);
	return (GameObject*) nested;
}

// FUNCTION: LEGORACERS2 0x00439050
static void __fastcall SetNpcTextCharacterInterval(GameObject* p_object, void*, LegoFloat p_interval)
{
	GameObject* nested = ((TextBoxManager*) p_object)->m_nestedManager;
	*(LegoFloat*) ((LegoU8*) nested + 0x18dc) = p_interval;
}

// FUNCTION: LEGORACERS2 0x00439060
LegoFloat __fastcall GetNpcTextCharacterInterval(GameObject*, void*)
{
	return g_npcTextCharacterInterval;
}

struct NpcTextManagerDispatch {
	GameObjectDispatchView m_object;
	GameObjectDispatchView::Value m_size;
};
static GameObject* __fastcall DestroyNpcTextManager(GameObject*, void*, LegoU32);
LegoU32 __fastcall GetNpcTextManagerSize(GameObject*, void*);
static void __fastcall NPCTextManagerInitialiseObject(GameObject*, void*);
static LegoU32 __fastcall UpdateNpcTextManager(GameObject*, void*, LegoU32);
// Retail object table0x00532628, complete21slotinventory.
// GLOBAL: LEGORACERS2 0x00532628
extern const NpcTextManagerDispatch g_npcTextManagerDispatch = {
	{&DestroyNpcTextManager,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &NPCTextManagerInitialiseObject,
	 &GameObjectBaseTrue,
	 &UpdateNpcTextManager,
	 &GameObjectBaseRemove,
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
	 &GameObjectBaseNoOpOneArgument},
	&GetNpcTextManagerSize
};
// FUNCTION: LEGORACERS2 0x0045f9e0
NpcTextManager::NpcTextManager(GameObjectTemplate* p_template) : GameObject(e_gameObjectClass9, p_template, NULL)
{
	m_nestedTextManager = NULL;
	m_selectedIndex = -1;
	m_unk0x6c = 0;
	m_vtable = &g_npcTextManagerDispatch.m_object;
}
// FUNCTION: LEGORACERS2 0x0045fa20
LegoU32 __fastcall GetNpcTextManagerSize(GameObject*, void*)
{
	return 0x70;
}
// FUNCTION: LEGORACERS2 0x0045fa30
static GameObject* __fastcall DestroyNpcTextManager(GameObject* p_object, void*, LegoU32 p_flags)
{
	((NpcTextManager*) p_object)->~NpcTextManager();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}
// FUNCTION: LEGORACERS2 0x0045fa50
NpcTextManager::~NpcTextManager()
{
	m_vtable = &g_npcTextManagerDispatch.m_object;
}
// PS2 cNPCTextManager::InitialiseObject.
// FUNCTION: LEGORACERS2 0x0045fa60
static void __fastcall NPCTextManagerInitialiseObject(GameObject* p_object, void*)
{
	p_object->Initialize();
	((NpcTextManager*) p_object)->m_nestedTextManager = g_gameController.m_textBoxManager;
}
// STUB: LEGORACERS2 0x0045fa80
static LegoU32 __fastcall UpdateNpcTextManager(GameObject* p_object, void*, LegoU32 p_frame)
{
	NpcTextManager* manager = (NpcTextManager*) p_object;
	if (manager->m_selectedIndex == -1 || !(manager->m_value >= 0.0f)) {
		return 0;
	}
	union {
		LegoU32 m_word;
		LegoFloat m_float;
	} elapsed;
	elapsed.m_word = p_frame;
	manager->m_value = manager->m_value - elapsed.m_float * *(const LegoFloat*) &manager->m_unk0x68;
	if (!(manager->m_value > 0.0f)) {
		DecompThiscallFunctionVoid(&ClearSecondaryNpcTextMode, p_object, manager->m_selectedIndex);
	}
	return 1;
}

// Shows the help line of a front-end screen in the NPC text box, positioned
// and worded for that screen: 0 and 1 and 4 fixed texts, 2 the character
// builder (by its stage), 3 the car builder (by its step and flags). A
// non-zero p_mode does nothing. p_duration -1 keeps the text up.
// STUB: LEGORACERS2 0x0045faf0
void __fastcall ShowNpcHelpText(
	GameObject* p_object,
	void*,
	LegoU32 p_mode,
	LegoU32 p_screen,
	LegoFloat p_duration,
	LegoU32 p_player
)
{
	if (p_mode != 0) {
		return;
	}
	NpcTextManager* manager = (NpcTextManager*) p_object;
	LegoFloat position[2] = {0.0f, 0.0f};
	LegoFloat size[2] = {0.0f, 0.0f};
	LegoU32 fixedPosition = 0;
	LegoS32 stringIndex;
	switch (p_screen) {
	case 0:
		stringIndex = 0x35;
		position[0] = 0.2f;
		position[1] = 0.2f;
		size[0] = 0.6f;
		size[1] = 0.0f;
		break;
	case 1:
	case 4: {
		stringIndex = p_screen == 1 ? 0x34 : 0x8a;
		const void* layout = (LegoU8*) g_gameController.m_unk0x88 + 0x64;
		const LegoFloat* first = DecompThiscallFunction(&GetSecondaryProgressLayoutPosition, layout, 10);
		position[0] = first[0];
		position[1] = first[1];
		const LegoFloat* second = DecompThiscallFunction(&GetSecondaryProgressLayoutPosition, layout, 11);
		size[0] = second[0];
		size[1] = second[1];
		break;
	}
	case 2: {
		LegoS32 stage = *(LegoS32*) ((SecondaryManager*) g_gameController.m_secondaryManager)->m_characterSelection;
		if ((LegoU32) stage > 5) {
			return;
		}
		stringIndex = 0x36 + stage;
		position[0] = 0.45f;
		position[1] = 0.8f;
		size[0] = 0.5f;
		size[1] = 0.0f;
		fixedPosition = 1;
		break;
	}
	case 3: {
		LegoU32 flags;
		switch (GetSecondaryCarBuilderHelpStep(
			((SecondaryManager*) g_gameController.m_secondaryManager)->m_carSelection,
			NULL,
			&flags
		)) {
		case 0:
			stringIndex = 0x3c;
			if (g_gameControllerSession->m_unk0x04 != 0) {
				switch (g_gameControllerSession->m_selectedMode) {
				case 1:
					stringIndex = 0x214;
					break;
				case 2:
					stringIndex = 0x212;
					break;
				case 3:
					stringIndex = 0x213;
					break;
				case 4:
					stringIndex = 0x215;
					break;
				}
			}
			break;
		case 1:
			stringIndex = (flags & 0x10) != 0 ? 0x3e : 0x3d;
			break;
		case 2:
			stringIndex = (flags & 0x20) != 0 ? 0x40 : 0x3f;
			break;
		case 3:
			stringIndex = (flags & 0x80) != 0 ? 0x44 : 0x43;
			break;
		case 4:
			stringIndex = (flags & 0x400) != 0 ? 0x46 : 0x45;
			break;
		case 5:
			stringIndex = (flags & 0x800) != 0 ? 0x48 : 0x47;
			break;
		case 6:
			stringIndex = (flags & 0x800) != 0 ? 0x4a : 0x49;
			break;
		case 7:
			stringIndex = (flags & 4) != 0 ? 0x4b : 0x41;
			break;
		case 8:
			stringIndex = 0x219;
			break;
		case 9:
			stringIndex = 0x21a;
			break;
		case 10:
			stringIndex = (flags & 4) != 0 ? 0x4c : 0x42;
			break;
		default:
			return;
		}
		position[0] = 0.15f;
		position[1] = 0.8275f;
		size[0] = 0.7f;
		size[1] = 0.0f;
		fixedPosition = 1;
		break;
	}
	default:
		return;
	}
	DecompThiscallFunctionVoid(&ClearFoyerNpcText, p_object);
	const LegoU16* text = NULL;
	g_gameController.m_localizedStrings->GetString(stringIndex, &text);
	manager->m_value = p_duration;
	manager->m_selectedIndex = 0;
	manager->m_textObject = ConfigureNpcTextBox(
		manager->m_nestedTextManager,
		NULL,
		text,
		(const LegoU32*) position,
		(const LegoU32*) size,
		0,
		fixedPosition,
		2,
		p_player
	);
}

// STUB: LEGORACERS2 0x0045fe80
LegoU32 __cdecl CountNpcTextDisplayCharacters(const LegoU16* p_text)
{
	LegoU32 length = 0;
	while (p_text[length] != 0) {
		++length;
	}
	return length + 5;
}

// STUB: LEGORACERS2 0x0045feb0
void __fastcall SetNpcTextManagerTextByName(
	GameObject* p_object,
	void*,
	LegoU32 p_mode,
	const LegoChar* p_name,
	LegoFloat p_duration,
	LegoU32 p_style
)
{
	NpcTextManager* manager = (NpcTextManager*) p_object;
	LegoU8* controllerTextData = (LegoU8*) g_gameController.m_unk0x88 + 0x64;
	LegoU32 firstMetrics[2];
	LegoU32 secondMetrics[2];
	memcpy(firstMetrics, controllerTextData + 10 * 8, sizeof(firstMetrics));
	memcpy(secondMetrics, controllerTextData + 11 * 8, sizeof(secondMetrics));
	DecompThiscallFunctionVoid(&ClearFoyerNpcText, p_object);
	const LegoU16* text = NULL;
	DecompThiscallFunction(&FindNpcTextStringByName, g_gameController.m_localizedStrings, p_name, &text);
	manager->m_value = p_duration;
	manager->m_selectedIndex = p_mode;
	manager->m_textObject = DecompThiscallFunction(
		&ConfigureNpcTextBox,
		manager->m_nestedTextManager,
		text,
		firstMetrics,
		secondMetrics,
		p_mode,
		manager->m_unk0x6c,
		2,
		p_style
	);
	LegoFloat interval = DecompThiscallFunction(&GetNpcTextCharacterInterval, manager->m_nestedTextManager);
	LegoS32 count = (LegoS32) CountNpcTextDisplayCharacters(text);
	if (p_duration - 0.5f < (LegoFloat) count * interval) {
		DecompThiscallFunctionVoid(
			&SetNpcTextCharacterInterval,
			manager->m_nestedTextManager,
			(p_duration - 0.5f) / (LegoFloat) count
		);
	}
}

// STUB: LEGORACERS2 0x0045ffb0
void __fastcall SetNpcTextManagerText(
	GameObject* p_object,
	void*,
	LegoU32 p_mode,
	LegoS32 p_stringIndex,
	LegoFloat p_value,
	LegoU32 p_style
)
{
	NpcTextManager* manager = (NpcTextManager*) p_object;
	LegoU8* controllerTextData = (LegoU8*) g_gameController.m_unk0x88 + 0x64;
	const LegoU32* firstMetrics = (const LegoU32*) (controllerTextData + 10 * 8);
	const LegoU32* secondMetrics = (const LegoU32*) (controllerTextData + 11 * 8);
	const LegoU16* text = NULL;
	GameObject* textObject;

	DecompThiscallFunctionVoid(&ClearFoyerNpcText, p_object);
	GetLocalizedStringTable()->GetString(p_stringIndex, &text);
	manager->m_value = p_value;
	manager->m_selectedIndex = p_mode;
	textObject = ConfigureNpcTextBox(
		manager->m_nestedTextManager,
		NULL,
		text,
		firstMetrics,
		secondMetrics,
		p_mode,
		manager->m_unk0x6c,
		2,
		p_style
	);
	manager->m_textObject = textObject;
}

// FUNCTION: LEGORACERS2 0x00460050
void __fastcall ClearSecondaryNpcTextMode(GameObject* p_object, void*, LegoU32 p_mode)
{
	if (((NpcTextManager*) p_object)->m_selectedIndex == (LegoS32) p_mode) {
		DecompThiscallFunctionVoid(&ClearFoyerNpcText, p_object);
	}
}

// STUB: LEGORACERS2 0x004b7910
LegoBool32 __fastcall FindNpcTextStringByName(
	LocalizedStringTable* p_table,
	void*,
	const LegoChar* p_name,
	const LegoU16** p_text
)
{
	LegoS32 low = 0;
	LegoS32 high = p_table->m_stringCount - 1;
	LegoS32 found = -1;
	while (low <= high && found == -1) {
		LegoS32 middle = low + ((high - low) >> 1);
		LegoS32 comparison = strcmp(p_name, p_table->m_order[middle].m_key);
		if (comparison == 0) {
			found = p_table->m_order[middle].m_stringIndex;
		}
		else if (comparison < 0) {
			high = middle - 1;
		}
		else {
			low = middle + 1;
		}
	}
	return p_table->GetString(found, p_text);
}
