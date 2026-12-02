#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"

// Two physics joint classes ("cForceSpring", "cForceUniJoint") that the PC
// game registers but never builds: their factories' construct slot is the
// shared two-argument "return 0" body (0x004038f0), so asking for either
// class yields no object. LegoWorld's loader (legoworld.cpp) only skips
// results of 1, so a record of either class would leave a NULL in the world's
// object list, in retail as here.

static const LegoChar* __fastcall GetForceJointFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

typedef GameObject*(__fastcall* ForceJointConstruct)(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate*);

// Retail table 0x00537208.
// GLOBAL: LEGORACERS2 0x00537208
static const GameObjectFactoryDispatch g_forceSpringFactoryDispatch = {
	&GetForceJointFactoryClassName,
	(ForceJointConstruct) &GameObjectBaseZeroTwoArguments,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

// Retail table 0x00537218.
// GLOBAL: LEGORACERS2 0x00537218
static const GameObjectFactoryDispatch g_forceUniJointFactoryDispatch = {
	&GetForceJointFactoryClassName,
	(ForceJointConstruct) &GameObjectBaseZeroTwoArguments,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct ForceJointFactoryRegistration : GameObjectFactoryEntry {
	ForceJointFactoryRegistration(const LegoChar* p_className, const GameObjectFactoryDispatch* p_dispatch)
		: GameObjectFactoryEntry(p_className)
	{
		m_vtable = p_dispatch;
	}
};

// Registered by the static initializer at 0x004fbfe0.
// GLOBAL: LEGORACERS2 0x006f99b0
static ForceJointFactoryRegistration g_forceSpringFactoryRegistration = ForceJointFactoryRegistration("cForceSpring", &g_forceSpringFactoryDispatch);

// Registered by the static initializer at 0x004fc010.
// GLOBAL: LEGORACERS2 0x006f9990
static ForceJointFactoryRegistration g_forceUniJointFactoryRegistration = ForceJointFactoryRegistration("cForceUniJoint", &g_forceUniJointFactoryDispatch);
