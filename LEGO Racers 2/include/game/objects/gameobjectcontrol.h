#ifndef LR2_GAMEOBJECTCONTROL_H
#define LR2_GAMEOBJECTCONTROL_H

#include "decomp.h"
#include "types.h"

// The control word a game object template starts from (PS2 cObjectControl):
// ten fields packed into GameObject::m_flags (bit 3 hidden, bit 22 owned by
// its creator, bit 23 development only). The constructor is out of line
// (0x00404150); retail's default-constructed templates are built from
// GameObjectControl() and the default names.
struct GameObjectControl {
	GameObjectControl(
		LegoU32 p_arg2 = 0,
		LegoU32 p_arg3 = 0,
		LegoU32 p_arg4 = 0,
		LegoU32 p_arg5 = 0,
		LegoU32 p_arg6 = 0,
		LegoU32 p_arg7 = 0,
		LegoU32 p_arg8 = 0,
		LegoU32 p_arg9 = 0,
		LegoU32 p_arg10 = 0,
		LegoU32 p_arg11 = 0
	);
	LegoU32 m_value;
};
DECOMP_SIZE_ASSERT(GameObjectControl, 4);

#endif // LR2_GAMEOBJECTCONTROL_H
