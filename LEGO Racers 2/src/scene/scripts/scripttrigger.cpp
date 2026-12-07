#include "core/strings/charbuffer128.h"
#include "frontend/foyer/foyerselectionhelpers.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/session/storysession.h"
#include "input/controller/inputcontrollermanager.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "render/core/renderer.h"
#include "scene/effects/controllersceneobject.h"
#include "scene/scripts/foyerscene.h"

#include <new.h>
#include <string.h>

void __fastcall LoadFoyerScene(FoyerSceneResourceView*, void*, GameObject*, LegoU32); // 47fa00
LegoS32 __fastcall GetModelPointSortKey(DisplayRenderer*, void*, const Vector3*);    // 4bdf00

// A script trigger ("cScriptTrigger", type 0xb; PS2 ScriptTrigger): a sphere
// in the foyer. While the player stands inside it a button prompt shows, and
// pressing the button runs the first script (or, when the story does not
// allow it yet, the second).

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
	void Activate();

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

// FUNCTION: LEGORACERS2 0x0047ea80
void __fastcall RemoveScriptTrigger(GameObject* p_object, void*)
{
	ScriptTrigger* trigger = (ScriptTrigger*) p_object;
	trigger->Remove();
	ReleaseFoyerSceneResource(&trigger->m_secondScript);
	ReleaseFoyerSceneResource(&trigger->m_script);
}

extern LegoU32 g_unk0x00572f94;

typedef const LegoFloat*(__fastcall* ScriptTriggerGetVector)(void*, void*);

// Position of an object through its transform's slot +0x14.
static const LegoFloat* GetScriptTriggerPosition(void* p_transform)
{
	return (*(ScriptTriggerGetVector*) (*(LegoU8**) p_transform + 0x14))(p_transform, NULL);
}

// Retail 0x0047eab0 (slot +0x18; inside the inventory entry at 0x0047ea80).
// Nothing happens unless the trigger manager is on, nothing blocks the
// triggers (0x00572f94), the secondary manager is in the foyer (state 9) and
// the player can move. Waiting (state 0): with the player inside the sphere
// and the trigger's object shown, button 0x2000 starts the script, otherwise
// the prompt shows. Running (1): wait for the script to end. Cooling down (2):
// 3 seconds before the trigger works again. Returns 1 while it is busy.
static LegoU32 __fastcall UpdateScriptTrigger(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	ScriptTrigger* trigger = (ScriptTrigger*) p_object;
	GameObject* manager = GetControllerSceneObject();
	if (*(LegoU32*) ((LegoU8*) manager + 0x58) == 0 || g_unk0x00572f94 != 0) {
		return 0;
	}
	if (*(LegoU32*) ((LegoU8*) g_gameController.m_secondaryManager + 0x58) != 9) {
		return 0;
	}
	LegoU8* player = *(LegoU8**) ((LegoU8*) manager + 0x5c);
	if (*(LegoU32*) (player + 0x68) != 1 || *(LegoU32*) (player + 0x64) != 1) {
		return 0;
	}

	// Inside the sphere: the player's figure (+0x1e8) is within the radius.
	LegoU8* figure = *(LegoU8**) (player + 0x1e8);
	const LegoFloat* position = GetScriptTriggerPosition(figure + 0x58);
	LegoFloat dx = trigger->m_position.m_x - position[0];
	LegoFloat dy = trigger->m_position.m_y - position[1];
	LegoFloat dz = trigger->m_position.m_z - position[2];
	LegoBool32 inside = dx * dx + dy * dy + dz * dz < trigger->m_radiusSquared;

	switch (trigger->m_state) {
	case 0: {
		trigger->m_showPrompt = 0;
		GameObject* object = GetFoyerSceneTriggerObject((FoyerSceneResource*) trigger->m_scriptResource, NULL);
		if (!inside || !object->IsVisible()) {
			return 0;
		}
		LegoU32 input = 0;
		g_inputControllerManager->GetControllerInputForOwner((LegoU32) player, &input, 0, 1);
		if ((LR2_LE_WORD(input) & 0x2000) != 0) {
			trigger->Activate();
			return 1;
		}
		trigger->m_showPrompt = 1;
		return 0;
	}
	case 1:
		if (IsFoyerSceneRunning(trigger->m_running, NULL)) {
			return 0;
		}
		trigger->m_state = 2;
		trigger->m_cooldown = 0.0f;
		return 1;
	case 2:
		trigger->m_cooldown += p_elapsed;
		if (trigger->m_cooldown > 3.0f) {
			trigger->m_state = 0;
		}
		return 1;
	default:
		return 0;
	}
}

// Runs the trigger's script. A script tied to the story ("$story") plays only
// when the story allows it; otherwise the second script plays instead.
// PS2 ScriptTrigger::Activate.
// STUB: LEGORACERS2 0x0047ec70
void ScriptTrigger::Activate()
{
	StorySession* story = (StorySession*) g_gameController.m_unk0x8c;
	FoyerSceneResourceView* script = m_scriptResource;
	LegoS32 storyValue = script->m_unk0xad8;
	GameObject* player = *(GameObject**) ((LegoU8*) GetControllerSceneObject() + 0x5c);
	if (storyValue != 0 && !story->PlayStoryContinuationScript(storyValue)) {
		script = m_secondResource;
		if (script == NULL) {
			return;
		}
	}
	DecompThiscallFunctionVoid(&LoadFoyerScene, script, player, 1);
	m_state = 1;
	m_running = script;
}

// Retail 0x0047ed20 (slot +0x30; inside the inventory entry at 0x0047ec70):
// queues the trigger manager's button prompt 3 units above the trigger's
// object, unless the manager is hidden (flags 8 or 0x10).
static void __fastcall DrawScriptTrigger(GameObject* p_object, void*)
{
	ScriptTrigger* trigger = (ScriptTrigger*) p_object;
	if (trigger->m_showPrompt == 0) {
		return;
	}
	GameObject* manager = GetControllerSceneObject();
	if ((manager->m_flags & 0x18) != 0) {
		return;
	}
	GameObject* object = GetFoyerSceneTriggerObject((FoyerSceneResource*) trigger->m_scriptResource, NULL);
	const LegoFloat* objectPosition = GetScriptTriggerPosition(object->m_lifecycle0x54);
	Vector3 position;
	position.m_x = objectPosition[0];
	position.m_y = objectPosition[1] + 3.0f;
	position.m_z = objectPosition[2];

	LegoU8* prompt = *(LegoU8**) ((LegoU8*) GetControllerSceneObject() + 0x7c);
	*(Vector3*) (prompt + 0x10) = position;
	LegoS32 sortKey = GetModelPointSortKey(g_displayRenderer, NULL, &position);
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[1];
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
	(*(const Insert*) queue->m_vtable)(queue, NULL, 2, 0, (LegoU32) prompt, sortKey);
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
