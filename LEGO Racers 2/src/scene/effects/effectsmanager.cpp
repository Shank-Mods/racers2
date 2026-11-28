#include "scene/effects/effectsmanager.h"

#include "game/objects/gameobjectdispatch.h"
#include "memory/memoryheap.h"

GameObject* __fastcall EffectsManagerDestroy(GameObject*, void*, LegoU32);
// Unfinished boundaries; see controllerdeferred.cpp.
void __fastcall EffectsManagerInitialize(GameObject*, void*);         // 470ce0
void __fastcall EffectsManagerRemove(GameObject*, void*);             // 470f50
LegoU32 __fastcall EffectsManagerUpdate(GameObject*, void*, LegoU32); // 471080
void __fastcall EffectsManagerDraw(GameObject*, void*);               // 471100

// Retail table 0x00532c88. It is not labelled as data until the four
// unfinished slots hold recovered functions.
extern const GameObjectDispatchView g_effectsManagerDispatch = {
	&EffectsManagerDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&EffectsManagerInitialize,
	&GameObjectBaseTrue,
	&EffectsManagerUpdate,
	&EffectsManagerRemove,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&EffectsManagerDraw,
	&GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

// Retail builds the type word with the unrecovered helper at 0x00401410.
// STUB: LEGORACERS2 0x00470c80
EffectsManager::EffectsManager(GameObjectTemplate* p_template) : GameObject(0x900, p_template, NULL)
{
	m_vtable = &g_effectsManagerDispatch;
}

// FUNCTION: LEGORACERS2 0x00470cb0
GameObject* __fastcall EffectsManagerDestroy(GameObject* p_object, void*, LegoU32 p_flags)
{
	((EffectsManager*) p_object)->~EffectsManager();
	if (p_flags & 1) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// STUB: LEGORACERS2 0x00470cd0
EffectsManager::~EffectsManager()
{
	m_vtable = &g_effectsManagerDispatch;
}
