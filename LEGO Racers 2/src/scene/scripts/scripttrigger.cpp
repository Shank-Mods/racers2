#include "core/strings/charbuffer128.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "scene/effects/controllersceneobject.h"
#include "scene/scripts/foyerscene.h"

#include <new.h>
#include <string.h>

__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_address);
LegoU32 __fastcall IsFoyerSceneTransitionComplete(FoyerSceneResourceView*, void*);

// A script trigger ("cScriptTrigger", type 0xb; PS2 ScriptTrigger): a sphere
// in the foyer. While the player stands inside it a button prompt shows, and
// pressing the button runs the first script. The second script is loaded
// alongside it. Stage one: construction, setup, shutdown and the update's
// outer checks. Everything that only runs in the foyer with the trigger
// manager active (the update's body 0x0047eb13, Activate 0x0047ec70 and the
// prompt drawing 0x0047ed20) is a guard.

struct ScriptTriggerTemplate {
	GameObjectTemplate m_base;   // 0x000
	Vector3 m_position;          // 0x034
	LegoFloat m_radius;          // 0x040
	CharBuffer128 m_script;      // 0x044
	CharBuffer128 m_secondScript; // 0x0c4
	LegoU32 m_enabled;           // 0x144
};

struct ScriptTrigger : GameObject {
	ScriptTrigger(ScriptTriggerTemplate* p_template);
	void RefreshFlags();

	Vector3 m_position;                   // 0x058
	LegoFloat m_radiusSquared;            // 0x064
	CharBuffer128 m_script;               // 0x068
	FoyerSceneResourceView* m_scriptResource; // 0x0e8
	CharBuffer128 m_secondScript;         // 0x0ec
	FoyerSceneResourceView* m_secondResource; // 0x16c
	FoyerSceneResourceView* m_running;    // 0x170
	LegoU32 m_state;                      // 0x174, 0 waiting, 1 running, 2 cooling down
	LegoU32 m_enabled;                    // 0x178
	LegoU32 m_showPrompt;                 // 0x17c
	LegoFloat m_cooldown;                 // 0x180
	LegoU32 m_unk0x184;                   // 0x184
};
DECOMP_SIZE_ASSERT(ScriptTrigger, 0x188);
DECOMP_STATIC_ASSERT(offsetof(ScriptTrigger, m_scriptResource) == 0xe8);
DECOMP_STATIC_ASSERT(offsetof(ScriptTrigger, m_secondResource) == 0x16c);

void __fastcall InitializeScriptTrigger(GameObject* p_object, void*);
void __fastcall RemoveScriptTrigger(GameObject* p_object, void*);
static LegoU32 __fastcall UpdateScriptTrigger(GameObject* p_object, void*, LegoFloat p_elapsed);
static void __fastcall DrawScriptTrigger(GameObject* p_object, void*);

// Retail table 0x00533260.
static const GameObjectDispatchView g_scriptTriggerDispatch = {
	&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeScriptTrigger,
	&GameObjectBaseTrue,
	(GameObjectDispatchView::ValueArgument) &UpdateScriptTrigger,
	&RemoveScriptTrigger,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&DrawScriptTrigger,
	&GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

// The trigger is drawn (flag 2), loses flag 8 for flag 0x2000000, and flag 4
// says it is switched off.
void ScriptTrigger::RefreshFlags()
{
	if ((m_flags & 2) != 2) {
		m_flags |= 2;
	}
	if ((m_flags & 8) != 0) {
		m_flags &= ~8;
		m_flags |= 0x2000000;
	}
	LegoU32 disabled = m_enabled == 0;
	if (((m_flags >> 2) & 1) != disabled) {
		m_flags = (m_flags & ~4) | ((disabled & 1) << 2);
	}
}

// STUB: LEGORACERS2 0x0047e8d0
ScriptTrigger::ScriptTrigger(ScriptTriggerTemplate* p_template) : GameObject(0xb00, &p_template->m_base, NULL)
{
	m_position = p_template->m_position;
	m_radiusSquared = p_template->m_radius * p_template->m_radius;
	m_script = p_template->m_script;
	m_secondScript = p_template->m_secondScript;
	m_running = NULL;
	m_state = 0;
	m_showPrompt = 0;
	m_enabled = p_template->m_enabled;
	m_vtable = &g_scriptTriggerDispatch;
	if ((m_flags & 8) != 0) {
		m_flags &= ~8;
		m_flags |= 0x2000000;
	}
	if ((m_flags & 2) != 2) {
		m_flags |= 2;
	}
	if (m_radiusSquared < 0.1f) {
		m_enabled = 0;
	}
	LegoU32 disabled = m_enabled == 0;
	if (((m_flags >> 2) & 1) != disabled) {
		m_flags = (m_flags & ~4) | ((disabled & 1) << 2);
	}
}

// Loads both scripts unless the record is editor-only (flag 0x800000); a
// script with nothing to run switches the trigger off.
// STUB: LEGORACERS2 0x0047e9d0
void __fastcall InitializeScriptTrigger(GameObject* p_object, void*)
{
	ScriptTrigger* trigger = (ScriptTrigger*) p_object;
	if ((trigger->m_flags & 0x800000) == 0) {
		trigger->m_scriptResource = FindOrCreateFoyerSceneResource(&trigger->m_script);
		if (*(LegoU32*) ((LegoU8*) trigger->m_scriptResource + 0x68) == 0) {
			trigger->m_enabled = 0;
		}
		trigger->m_secondResource = FindOrCreateFoyerSceneResource(&trigger->m_secondScript);
	}
	trigger->Initialize();
	trigger->RefreshFlags();
}

// STUB: LEGORACERS2 0x0047ea80
void __fastcall RemoveScriptTrigger(GameObject* p_object, void*)
{
	ScriptTrigger* trigger = (ScriptTrigger*) p_object;
	trigger->Remove();
	ReleaseFoyerSceneResource(&trigger->m_secondScript);
	ReleaseFoyerSceneResource(&trigger->m_script);
}

extern LegoU32 g_unk0x00572f94;

// Retail 0x0047eab0 (slot +0x18; inside the inventory entry at 0x0047ea80).
// Nothing happens unless the trigger manager is on, nothing blocks the
// triggers (0x00572f94) and the secondary manager is in the foyer (state 9).
static LegoU32 __fastcall UpdateScriptTrigger(GameObject*, void*, LegoFloat)
{
	GameObject* manager = GetControllerSceneObject();
	if (*(LegoU32*) ((LegoU8*) manager + 0x58) == 0 || g_unk0x00572f94 != 0) {
		return 0;
	}
	if (*(LegoU32*) ((LegoU8*) g_gameController.m_secondaryManager + 0x58) != 9) {
		return 0;
	}
	ReportUnfinishedFunction(0x0047eab0);
}

// Retail 0x0047ed20 (slot +0x30): draws the button prompt above the player.
static void __fastcall DrawScriptTrigger(GameObject* p_object, void*)
{
	if (((ScriptTrigger*) p_object)->m_showPrompt != 0) {
		ReportUnfinishedFunction(0x0047ed20);
	}
}

static const LegoChar* __fastcall GetScriptTriggerFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x0047ee00 (inside the inventory entry at 0x0047ede0).
static GameObject* __fastcall ConstructScriptTrigger(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(ScriptTrigger));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) ScriptTrigger((ScriptTriggerTemplate*) p_template);
}

// Retail table 0x005332b0.
static const GameObjectFactoryDispatch g_scriptTriggerFactoryDispatch = {
	&GetScriptTriggerFactoryClassName,
	&ConstructScriptTrigger,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct ScriptTriggerFactoryRegistration : GameObjectFactoryEntry {
	ScriptTriggerFactoryRegistration() : GameObjectFactoryEntry("cScriptTrigger") { m_vtable = &g_scriptTriggerFactoryDispatch; }
};

// Registered by the static initializer at 0x0047ede0.
// GLOBAL: LEGORACERS2 0x00572d20
static ScriptTriggerFactoryRegistration g_scriptTriggerFactoryRegistration;
