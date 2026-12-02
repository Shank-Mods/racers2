#include "game/controller/gamecontroller.h"
#include "input/controller/inputcontroller.h"

namespace
{
inline LegoU32 GetControllerBindingControlKind(LegoU32 p_kind, LegoU32 p_alternate)
{
	if (p_kind == 1) {
		return (p_alternate != 0 ? 3 : 0) + 2;
	}
	if (p_kind == 2) {
		return (p_alternate != 0 ? 3 : 0) + 1;
	}
	return 6;
}
} // namespace

// STUB: LEGORACERS2 0x0040ad60
void GameControllerPairGroups::ConfigureControllerInputBindings(InputController* p_controller)
{
	p_controller->m_bindingCount = 0;
	ControllerBinding binding;
	binding.m_deviceType = m_enabled;
	binding.m_deviceIndex = m_enabled == 3 ? m_index : 0;
	if (m_enabled == 3) {
		binding.m_unk0x00 = 0;
		binding.m_unk0x04 = 0;
		binding.m_controlKind = m_unk0x08 != 0 ? 3 : 0;
		binding.m_controlIndex = 0;
		p_controller->AppendBinding(&binding);
	}
	else {
		for (LegoS32 i = 0; i < 2; ++i) {
			binding.m_unk0x00 = (i & 1) + 1;
			binding.m_unk0x04 = (i >> 1) & 1;
			binding.m_controlKind =
				GetControllerBindingControlKind(m_pairs[i].m_first, m_unk0x08);
			binding.m_controlIndex = m_pairs[i].m_second;
			p_controller->AppendBinding(&binding);
		}
	}
	const GameControllerPair* actions =
		m_enabled == 1 ? m_firstGroups : m_secondGroups;
	binding.m_unk0x00 = 3;
	for (LegoS32 j = 0; j < 9; ++j) {
		binding.m_unk0x04 = j;
		binding.m_controlIndex = actions[j].m_second;
		binding.m_controlKind = GetControllerBindingControlKind(actions[j].m_first, m_unk0x08);
		p_controller->AppendBinding(&binding);
	}
	LegoU32 finalControl = (LegoU32) p_controller;
	if (m_enabled == 1) {
		finalControl = 1;
	}
	else if (m_enabled == 3) {
		finalControl = 8;
	}
	binding.m_controlIndex = finalControl & 0xff;
	binding.m_unk0x04 = 9;
	binding.m_unk0x00 = 3;
	binding.m_controlKind = 6;
	p_controller->AppendBinding(&binding);
}
