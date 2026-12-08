#ifndef LR2_GAMEOBJECTFLAGS_H
#define LR2_GAMEOBJECTFLAGS_H

#include "game/objects/gamemanager.h"

// In-line GameObject flag helpers that retail writes out in place. Flag 8
// hides an object; a change of it that leaves the object shown also raises
// 0x2000000 (when hiding, that test cannot pass, but retail's code keeps it).
// A constant flag argument makes VC6 compare the low byte (`cmp dl, 8`).

inline void HideGameObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 8) {
		p_object->m_flags |= 8;
		if ((p_object->m_flags & 8) == 0) {
			p_object->m_flags |= 0x2000000;
		}
	}
}

inline void ShowGameObject(GameObject* p_object)
{
	if (p_object->m_flags & 8) {
		p_object->m_flags &= ~8;
		if ((p_object->m_flags & 8) == 0) {
			p_object->m_flags |= 0x2000000;
		}
	}
}

inline void SetGameObjectFlag(GameObject* p_object, LegoU32 p_flag)
{
	if ((p_object->m_flags & p_flag) != p_flag) {
		p_object->m_flags |= p_flag;
	}
}

inline void ClearGameObjectFlag(GameObject* p_object, LegoU32 p_flag)
{
	if (p_object->m_flags & p_flag) {
		p_object->m_flags &= ~p_flag;
	}
}

#endif // LR2_GAMEOBJECTFLAGS_H
