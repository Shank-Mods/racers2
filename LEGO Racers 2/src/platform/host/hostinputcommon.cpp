// Host layer, input: the parts every backend shares (docs/platform-layer.md,
// stage 3; interface in platform/host/hostinput.h):
//
// - the USB HID keyboard usage (= SDL2 scancode) to DirectInput key code
//   table, so the game's keyboard state, its saved key bindings and the
//   fork's key scripts keep DirectInput's numbering on every system;
// - a game controller's state in DIJOYSTATE form (axes scaled to the ranges
//   the game set, triggers on one axis, the D-pad as POV and buttons);
// - off Windows, the DirectInput data formats and GUIDs the game names
//   (on Windows they come from dinput8.lib and dxguid.lib).
// The retail-matching build compiles this file to an empty object (no
// headers either, so no start-up code).
#include "portable.h"

#if LR2_PLATFORM_LAYER

#include "platform/host/hostinput.h"

#include <string.h>

// USB HID usage page 7 (keyboard) -> DIK. The usage numbers are SDL2's
// SDL_Scancode values (SDL_scancode.h takes them from the same table).
struct HostUsbKey {
	LegoU16 m_usage;
	LegoU8 m_dik;
};

static const HostUsbKey s_usbKeys[] = {
	{4, DIK_A},
	{5, DIK_B},
	{6, DIK_C},
	{7, DIK_D},
	{8, DIK_E},
	{9, DIK_F},
	{10, DIK_G},
	{11, DIK_H},
	{12, DIK_I},
	{13, DIK_J},
	{14, DIK_K},
	{15, DIK_L},
	{16, DIK_M},
	{17, DIK_N},
	{18, DIK_O},
	{19, DIK_P},
	{20, DIK_Q},
	{21, DIK_R},
	{22, DIK_S},
	{23, DIK_T},
	{24, DIK_U},
	{25, DIK_V},
	{26, DIK_W},
	{27, DIK_X},
	{28, DIK_Y},
	{29, DIK_Z},
	{30, DIK_1},
	{31, DIK_2},
	{32, DIK_3},
	{33, DIK_4},
	{34, DIK_5},
	{35, DIK_6},
	{36, DIK_7},
	{37, DIK_8},
	{38, DIK_9},
	{39, DIK_0},
	{40, DIK_RETURN},
	{41, DIK_ESCAPE},
	{42, DIK_BACK},
	{43, DIK_TAB},
	{44, DIK_SPACE},
	{45, DIK_MINUS},
	{46, DIK_EQUALS},
	{47, DIK_LBRACKET},
	{48, DIK_RBRACKET},
	{49, DIK_BACKSLASH},
	{50, DIK_BACKSLASH}, // non-US # (the ISO key left of Return has scan code 0x2b too)
	{51, DIK_SEMICOLON},
	{52, DIK_APOSTROPHE},
	{53, DIK_GRAVE},
	{54, DIK_COMMA},
	{55, DIK_PERIOD},
	{56, DIK_SLASH},
	{57, DIK_CAPITAL},
	{58, DIK_F1},
	{59, DIK_F2},
	{60, DIK_F3},
	{61, DIK_F4},
	{62, DIK_F5},
	{63, DIK_F6},
	{64, DIK_F7},
	{65, DIK_F8},
	{66, DIK_F9},
	{67, DIK_F10},
	{68, DIK_F11},
	{69, DIK_F12},
	{70, DIK_SYSRQ}, // Print Screen
	{71, DIK_SCROLL},
	{72, DIK_PAUSE},
	{73, DIK_INSERT},
	{74, DIK_HOME},
	{75, DIK_PRIOR},
	{76, DIK_DELETE},
	{77, DIK_END},
	{78, DIK_NEXT},
	{79, DIK_RIGHT},
	{80, DIK_LEFT},
	{81, DIK_DOWN},
	{82, DIK_UP},
	{83, DIK_NUMLOCK},
	{84, DIK_DIVIDE},
	{85, DIK_MULTIPLY},
	{86, DIK_SUBTRACT},
	{87, DIK_ADD},
	{88, DIK_NUMPADENTER},
	{89, DIK_NUMPAD1},
	{90, DIK_NUMPAD2},
	{91, DIK_NUMPAD3},
	{92, DIK_NUMPAD4},
	{93, DIK_NUMPAD5},
	{94, DIK_NUMPAD6},
	{95, DIK_NUMPAD7},
	{96, DIK_NUMPAD8},
	{97, DIK_NUMPAD9},
	{98, DIK_NUMPAD0},
	{99, DIK_DECIMAL},
	{100, DIK_OEM_102}, // non-US backslash (ISO key left of Z)
	{101, DIK_APPS},    // Application (context menu)
	{102, DIK_POWER},
	{103, DIK_NUMPADEQUALS},
	{104, DIK_F13},
	{105, DIK_F14},
	{106, DIK_F15},
	{127, DIK_MUTE},
	{128, DIK_VOLUMEUP},
	{129, DIK_VOLUMEDOWN},
	{133, DIK_NUMPADCOMMA},
	{135, DIK_ABNT_C1},   // International 1: Ro (Japanese), / ? (Brazilian)
	{136, DIK_KANA},      // International 2: Katakana/Hiragana
	{137, DIK_YEN},       // International 3
	{138, DIK_CONVERT},   // International 4: Henkan
	{139, DIK_NOCONVERT}, // International 5: Muhenkan
	{148, DIK_KANJI},     // LANG5: Zenkaku/Hankaku
	{154, DIK_SYSRQ},     // SysReq
	{224, DIK_LCONTROL},
	{225, DIK_LSHIFT},
	{226, DIK_LMENU},
	{227, DIK_LWIN},
	{228, DIK_RCONTROL},
	{229, DIK_RSHIFT},
	{230, DIK_RMENU},
	{231, DIK_RWIN},
	// SDL2's consumer keys (above the HID keyboard page).
	{258, DIK_NEXTTRACK},    // SDL_SCANCODE_AUDIONEXT
	{259, DIK_PREVTRACK},    // SDL_SCANCODE_AUDIOPREV
	{260, DIK_MEDIASTOP},    // SDL_SCANCODE_AUDIOSTOP
	{261, DIK_PLAYPAUSE},    // SDL_SCANCODE_AUDIOPLAY
	{262, DIK_MUTE},         // SDL_SCANCODE_AUDIOMUTE
	{263, DIK_MEDIASELECT},  // SDL_SCANCODE_MEDIASELECT
	{265, DIK_MAIL},         // SDL_SCANCODE_MAIL
	{266, DIK_CALCULATOR},   // SDL_SCANCODE_CALCULATOR
	{267, DIK_MYCOMPUTER},   // SDL_SCANCODE_COMPUTER
	{268, DIK_WEBSEARCH},    // SDL_SCANCODE_AC_SEARCH
	{269, DIK_WEBHOME},      // SDL_SCANCODE_AC_HOME
	{270, DIK_WEBBACK},      // SDL_SCANCODE_AC_BACK
	{271, DIK_WEBFORWARD},   // SDL_SCANCODE_AC_FORWARD
	{272, DIK_WEBSTOP},      // SDL_SCANCODE_AC_STOP
	{273, DIK_WEBREFRESH},   // SDL_SCANCODE_AC_REFRESH
	{274, DIK_WEBFAVORITES}, // SDL_SCANCODE_AC_BOOKMARKS
	{282, DIK_SLEEP},        // SDL_SCANCODE_SLEEP
};

LegoU8 HostInputUsbKeyToDik(LegoU32 p_usage)
{
	for (size_t i = 0; i < sizeof(s_usbKeys) / sizeof(s_usbKeys[0]); ++i) {
		if (s_usbKeys[i].m_usage == p_usage) {
			return s_usbKeys[i].m_dik;
		}
	}
	return 0;
}

void HostInputResetPadRanges(HostPadRanges* p_ranges)
{
	for (LegoS32 i = 0; i < 6; ++i) {
		p_ranges->m_min[i] = 0;
		p_ranges->m_max[i] = 65535;
	}
}

// -32768..32767 to the axis' range, as DirectInput scales a device's
// logical range to the one the program asked for.
static LONG HostScalePadAxis(LegoS32 p_value, const HostPadRanges* p_ranges, LegoS32 p_axis)
{
	if (p_value < -32768) {
		p_value = -32768;
	}
	if (p_value > 32767) {
		p_value = 32767;
	}
	HostS64 span = (HostS64) p_ranges->m_max[p_axis] - (HostS64) p_ranges->m_min[p_axis];
	HostS64 scaled = (HostS64) p_ranges->m_min[p_axis] + ((HostS64) (p_value + 32768) * span + 32767) / 65535;
	return (LONG) scaled;
}

void HostInputFillJoystickState(const HostPadState* p_pad, const HostPadRanges* p_ranges, DIJOYSTATE* p_state)
{
	memset(p_state, 0, sizeof(*p_state));
	p_state->lX = HostScalePadAxis(p_pad->m_axes[HOST_PAD_AXIS_LEFT_X], p_ranges, 0);
	p_state->lY = HostScalePadAxis(p_pad->m_axes[HOST_PAD_AXIS_LEFT_Y], p_ranges, 1);
	// One axis for both triggers, as Windows' Xbox controller driver reports
	// them to DirectInput: the left trigger towards the maximum, the right
	// towards the minimum, the middle at rest. The game's half-axis bindings
	// (accelerate on one half, brake on the other) then work as on Windows.
	LegoS32 triggers = p_pad->m_axes[HOST_PAD_AXIS_TRIGGER_LEFT] - p_pad->m_axes[HOST_PAD_AXIS_TRIGGER_RIGHT];
	p_state->lZ = HostScalePadAxis(triggers, p_ranges, 2);
	p_state->lRx = HostScalePadAxis(p_pad->m_axes[HOST_PAD_AXIS_RIGHT_X], p_ranges, 3);
	p_state->lRy = HostScalePadAxis(p_pad->m_axes[HOST_PAD_AXIS_RIGHT_Y], p_ranges, 4);
	p_state->lRz = HostScalePadAxis(0, p_ranges, 5);

	for (LegoS32 button = 0; button < HOST_PAD_BUTTON_COUNT; ++button) {
		if (p_pad->m_buttons & (1u << button)) {
			p_state->rgbButtons[button] = 0x80;
		}
	}

	// POV 0 from the D-pad, in hundredths of a degree clockwise from up;
	// 0xffffffff centred.
	LegoBool32 up = (p_pad->m_buttons & (1u << HOST_PAD_BUTTON_DPAD_UP)) != 0;
	LegoBool32 down = (p_pad->m_buttons & (1u << HOST_PAD_BUTTON_DPAD_DOWN)) != 0;
	LegoBool32 left = (p_pad->m_buttons & (1u << HOST_PAD_BUTTON_DPAD_LEFT)) != 0;
	LegoBool32 right = (p_pad->m_buttons & (1u << HOST_PAD_BUTTON_DPAD_RIGHT)) != 0;
	if (up && down) {
		up = down = FALSE;
	}
	if (left && right) {
		left = right = FALSE;
	}
	DWORD pov = 0xffffffff;
	if (up) {
		pov = right ? 4500 : (left ? 31500 : 0);
	}
	else if (down) {
		pov = right ? 13500 : (left ? 22500 : 18000);
	}
	else if (right) {
		pov = 9000;
	}
	else if (left) {
		pov = 27000;
	}
	p_state->rgdwPOV[0] = pov;
	p_state->rgdwPOV[1] = 0xffffffff;
	p_state->rgdwPOV[2] = 0xffffffff;
	p_state->rgdwPOV[3] = 0xffffffff;
}

#if !defined(_WIN32)

// DirectInput's GUID values (dinput.h), so a GUID read from a file or
// compared by value means the same thing on every system.
const GUID IID_IDirectInput8A = {0xBF798030, 0x483A, 0x4DA2, {0xAA, 0x99, 0x5D, 0x64, 0xED, 0x36, 0x97, 0x00}};
const GUID GUID_XAxis = {0xA36D02E0, 0xC9F3, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
const GUID GUID_YAxis = {0xA36D02E1, 0xC9F3, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
const GUID GUID_ZAxis = {0xA36D02E2, 0xC9F3, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
const GUID GUID_RxAxis = {0xA36D02F4, 0xC9F3, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
const GUID GUID_RyAxis = {0xA36D02F5, 0xC9F3, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
const GUID GUID_RzAxis = {0xA36D02E3, 0xC9F3, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
const GUID GUID_Slider = {0xA36D02E4, 0xC9F3, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
const GUID GUID_Button = {0xA36D02F0, 0xC9F3, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
const GUID GUID_Key = {0x55728220, 0xD33C, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
const GUID GUID_POV = {0xA36D02F2, 0xC9F3, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
const GUID GUID_SysMouse = {0x6F1D2B60, 0xD5A0, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
const GUID GUID_SysKeyboard = {0x6F1D2B61, 0xD5A0, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
const GUID GUID_ConstantForce = {0x13541C20, 0x8E33, 0x11D0, {0x9A, 0xD0, 0x00, 0xA0, 0xC9, 0xA0, 0x6E, 0x35}};
const GUID GUID_Square = {0x13541C22, 0x8E33, 0x11D0, {0x9A, 0xD0, 0x00, 0xA0, 0xC9, 0xA0, 0x6E, 0x35}};
const GUID GUID_Sine = {0x13541C23, 0x8E33, 0x11D0, {0x9A, 0xD0, 0x00, 0xA0, 0xC9, 0xA0, 0x6E, 0x35}};
const GUID GUID_Spring = {0x13541C27, 0x8E33, 0x11D0, {0x9A, 0xD0, 0x00, 0xA0, 0xC9, 0xA0, 0x6E, 0x35}};
const GUID GUID_Friction = {0x13541C2A, 0x8E33, 0x11D0, {0x9A, 0xD0, 0x00, 0xA0, 0xC9, 0xA0, 0x6E, 0x35}};

// The predefined formats. Only their sizes matter to the non-DirectInput
// backends, which know each device's layout; the object lists are left
// out (DirectInput's own c_dfDIKeyboard lists 256 keys, c_dfDIJoystick 44
// objects).
const DIDATAFORMAT c_dfDIKeyboard = {sizeof(DIDATAFORMAT), sizeof(DIOBJECTDATAFORMAT), DIDF_RELAXIS, 256, 0, NULL};
const DIDATAFORMAT c_dfDIJoystick =
	{sizeof(DIDATAFORMAT), sizeof(DIOBJECTDATAFORMAT), DIDF_ABSAXIS, sizeof(DIJOYSTATE), 0, NULL};

#endif // !_WIN32

#endif // LR2_PLATFORM_LAYER
