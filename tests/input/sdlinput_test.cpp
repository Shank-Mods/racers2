// The SDL2 input backend (LEGO Racers 2/src/platform/host/hostinputsdl.cpp)
// against the real SDL2: events are injected with SDL_PushEvent and SDL's
// virtual joysticks (SDL 2.24 or later), pumped through SDL's own queue and
// handed to the backend as the application backend's pump does
// (hostappsdl.cpp), then read back through the DirectInput-shaped interface
// the game uses (platform/host/hostinput.h). Covers: keyboard (scancode to
// DIK, focus and acquisition), mouse, a game controller (sticks, triggers,
// buttons, D-pad, axis ranges), hot-plugging (unplug, re-plug into the same
// slot, a second controller), a controller made from a plain joystick by
// SDL_GameControllerAddMapping, and rumble from the force-feedback effects.
//
// Built and run by tests/test_input_sdl.py (modern MSVC, the SDL2 Visual C++
// package). Prints "checks N failures M"; the exit code is the failures.
#include "hostsdl.h"
#include "platform/host/hostinput.h"
#include "platform/host/hostthread.h"

#include <stdio.h>
#include <string.h>

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(condition)                                                                                               \
	do {                                                                                                               \
		++g_checks;                                                                                                    \
		if (!(condition)) {                                                                                            \
			++g_failures;                                                                                              \
			printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                                \
		}                                                                                                              \
	} while (0)

// ---------------------------------------------------------------------------
// The host layer's locks (hostthread.h) through SDL's recursive mutex.

HostMutex* HostCreateMutex()
{
	return (HostMutex*) SDL_CreateMutex();
}

void HostDestroyMutex(HostMutex* p_mutex)
{
	SDL_DestroyMutex((SDL_mutex*) p_mutex);
}

void HostLockMutex(HostMutex* p_mutex)
{
	SDL_LockMutex((SDL_mutex*) p_mutex);
}

void HostUnlockMutex(HostMutex* p_mutex)
{
	SDL_UnlockMutex((SDL_mutex*) p_mutex);
}

// ---------------------------------------------------------------------------
// Helpers.

// What hostappsdl.cpp's pump does: every queued event to the backend, then
// its per-pump update (rumble).
static int Pump()
{
	SDL_Event event;
	int count = 0;
	while (SDL_PollEvent(&event)) {
		HostSdlInputEvent(&event);
		++count;
	}
	HostSdlInputUpdate();
	return count;
}

static void PushWindowEvent(Uint8 p_event)
{
	SDL_Event event;
	memset(&event, 0, sizeof(event));
	event.type = SDL_WINDOWEVENT;
	event.window.event = p_event;
	SDL_PushEvent(&event);
}

static void PushKey(SDL_Scancode p_scancode, int p_down)
{
	SDL_Event event;
	memset(&event, 0, sizeof(event));
	event.type = p_down ? SDL_KEYDOWN : SDL_KEYUP;
	event.key.state = p_down ? SDL_PRESSED : SDL_RELEASED;
	event.key.keysym.scancode = p_scancode;
	event.key.keysym.sym = SDL_GetKeyFromScancode(p_scancode);
	SDL_PushEvent(&event);
}

struct PadEnumeration {
	int m_count;
	DIDEVICEINSTANCEA m_devices[8];
};

static BOOL CALLBACK CollectPad(LPCDIDEVICEINSTANCEA p_instance, LPVOID p_user)
{
	PadEnumeration* found = (PadEnumeration*) p_user;
	if (found->m_count < 8) {
		found->m_devices[found->m_count] = *p_instance;
	}
	++found->m_count;
	return DIENUM_CONTINUE;
}

static PadEnumeration ListPads(HostInput* p_input)
{
	PadEnumeration found;
	memset(&found, 0, sizeof(found));
	CHECK(HostInputEnumDevices(p_input, DI8DEVCLASS_GAMECTRL, CollectPad, &found, DIEDFL_ATTACHEDONLY) == DI_OK);
	return found;
}

static const DIDEVICEINSTANCEA* FindPad(const PadEnumeration* p_pads, const char* p_name)
{
	for (int i = 0; i < p_pads->m_count && i < 8; ++i) {
		if (strcmp(p_pads->m_devices[i].tszProductName, p_name) == 0) {
			return &p_pads->m_devices[i];
		}
	}
	return NULL;
}

// Rumble requests arriving at a virtual controller.
struct RumbleLog {
	int m_calls;
	Uint16 m_low;
	Uint16 m_high;
};

static int SDLCALL RecordRumble(void* p_user, Uint16 p_low, Uint16 p_high)
{
	RumbleLog* log = (RumbleLog*) p_user;
	++log->m_calls;
	log->m_low = p_low;
	log->m_high = p_high;
	return 0;
}

// A virtual Xbox-layout controller (SDL maps it automatically); returns its
// device index.
static int AttachVirtualPad(const char* p_name, RumbleLog* p_rumble)
{
	SDL_VirtualJoystickDesc description;
	memset(&description, 0, sizeof(description));
	description.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
	description.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
	description.naxes = SDL_CONTROLLER_AXIS_MAX;
	description.nbuttons = SDL_CONTROLLER_BUTTON_MAX;
	description.name = p_name;
	description.userdata = p_rumble;
	description.Rumble = p_rumble != NULL ? RecordRumble : NULL;
	return SDL_JoystickAttachVirtualEx(&description);
}

static SDL_Joystick* OpenVirtual(int p_index)
{
	SDL_Joystick* joystick = SDL_JoystickOpen(p_index);
	CHECK(joystick != NULL);
	// Triggers rest at the bottom of their range (a virtual axis starts at 0,
	// the middle).
	SDL_JoystickSetVirtualAxis(joystick, SDL_CONTROLLER_AXIS_TRIGGERLEFT, -32768);
	SDL_JoystickSetVirtualAxis(joystick, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -32768);
	return joystick;
}

// ---------------------------------------------------------------------------
// Tests.

static void TestKeyboard(HostInput* p_input)
{
	HostInputDevice* keyboard = NULL;
	BYTE keys[256];
	CHECK(HostInputCreateDevice(p_input, GUID_SysKeyboard, &keyboard) == DI_OK && keyboard != NULL);
	CHECK(HostInputDeviceSetCooperativeLevel(keyboard, NULL, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE) == DI_OK);
	CHECK(HostInputDeviceSetDataFormat(keyboard, &c_dfDIKeyboard) == DI_OK);
	// No window has the focus yet: a foreground device cannot be acquired.
	CHECK(HostInputDeviceAcquire(keyboard) == DIERR_OTHERAPPHASPRIO);
	PushWindowEvent(SDL_WINDOWEVENT_FOCUS_GAINED);
	Pump();
	CHECK(HostInputDeviceAcquire(keyboard) == DI_OK);
	CHECK(HostInputDeviceGetState(keyboard, sizeof(keys), keys) == DI_OK);
	{
		int down = 0;
		for (int i = 0; i < 256; ++i) {
			down += keys[i] != 0;
		}
		CHECK(down == 0);
	}

	// The keys the game's default bindings and menus use.
	struct {
		SDL_Scancode m_scancode;
		int m_dik;
	} keyTable[] = {
		{SDL_SCANCODE_UP, DIK_UP},
		{SDL_SCANCODE_DOWN, DIK_DOWN},
		{SDL_SCANCODE_LEFT, DIK_LEFT},
		{SDL_SCANCODE_RIGHT, DIK_RIGHT},
		{SDL_SCANCODE_RETURN, DIK_RETURN},
		{SDL_SCANCODE_ESCAPE, DIK_ESCAPE},
		{SDL_SCANCODE_SPACE, DIK_SPACE},
		{SDL_SCANCODE_LCTRL, DIK_LCONTROL},
		{SDL_SCANCODE_RCTRL, DIK_RCONTROL},
		{SDL_SCANCODE_LSHIFT, DIK_LSHIFT},
		{SDL_SCANCODE_LALT, DIK_LMENU},
		{SDL_SCANCODE_A, DIK_A},
		{SDL_SCANCODE_Z, DIK_Z},
		{SDL_SCANCODE_1, DIK_1},
		{SDL_SCANCODE_F1, DIK_F1},
		{SDL_SCANCODE_F10, DIK_F10},
		{SDL_SCANCODE_KP_8, DIK_NUMPAD8},
		{SDL_SCANCODE_KP_ENTER, DIK_NUMPADENTER},
		{SDL_SCANCODE_TAB, DIK_TAB},
		{SDL_SCANCODE_BACKSPACE, DIK_BACK},
	};
	for (size_t i = 0; i < sizeof(keyTable) / sizeof(keyTable[0]); ++i) {
		PushKey(keyTable[i].m_scancode, 1);
		Pump();
		CHECK(HostInputDeviceGetState(keyboard, sizeof(keys), keys) == DI_OK);
		if (keys[keyTable[i].m_dik] != 0x80) {
			printf("key scancode %d: DIK 0x%02x not down\n", (int) keyTable[i].m_scancode, keyTable[i].m_dik);
		}
		CHECK(keys[keyTable[i].m_dik] == 0x80);
		PushKey(keyTable[i].m_scancode, 0);
		Pump();
		CHECK(HostInputDeviceGetState(keyboard, sizeof(keys), keys) == DI_OK && keys[keyTable[i].m_dik] == 0);
	}

	// Two keys at once (steer and accelerate).
	PushKey(SDL_SCANCODE_UP, 1);
	PushKey(SDL_SCANCODE_LEFT, 1);
	Pump();
	CHECK(HostInputDeviceGetState(keyboard, sizeof(keys), keys) == DI_OK);
	CHECK(keys[DIK_UP] == 0x80 && keys[DIK_LEFT] == 0x80);

	// Focus lost: the keys are released and the device unacquired, as
	// DirectInput does for foreground devices.
	PushWindowEvent(SDL_WINDOWEVENT_FOCUS_LOST);
	Pump();
	CHECK(HostInputDeviceGetState(keyboard, sizeof(keys), keys) == DIERR_NOTACQUIRED);
	CHECK(HostInputDeviceAcquire(keyboard) == DIERR_OTHERAPPHASPRIO);
	PushWindowEvent(SDL_WINDOWEVENT_FOCUS_GAINED);
	Pump();
	CHECK(HostInputDeviceAcquire(keyboard) == DI_OK);
	CHECK(HostInputDeviceGetState(keyboard, sizeof(keys), keys) == DI_OK);
	CHECK(keys[DIK_UP] == 0 && keys[DIK_LEFT] == 0);
	PushKey(SDL_SCANCODE_UP, 0);
	PushKey(SDL_SCANCODE_LEFT, 0);
	Pump();
	HostInputDeviceUnacquire(keyboard);
	HostInputDeviceRelease(keyboard);
}

static void TestMouse(HostInput* p_input)
{
	HostInputDevice* mouse = NULL;
	DIMOUSESTATE state;
	DIDATAFORMAT format = c_dfDIKeyboard;
	SDL_Event event;
	format.dwDataSize = sizeof(DIMOUSESTATE);
	CHECK(HostInputCreateDevice(p_input, GUID_SysMouse, &mouse) == DI_OK);
	CHECK(HostInputDeviceSetCooperativeLevel(mouse, NULL, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE) == DI_OK);
	CHECK(HostInputDeviceSetDataFormat(mouse, &format) == DI_OK);
	CHECK(HostInputDeviceAcquire(mouse) == DI_OK);

	memset(&event, 0, sizeof(event));
	event.type = SDL_MOUSEMOTION;
	event.motion.xrel = 5;
	event.motion.yrel = -3;
	SDL_PushEvent(&event);
	event.motion.xrel = 2;
	event.motion.yrel = 1;
	SDL_PushEvent(&event);
	memset(&event, 0, sizeof(event));
	event.type = SDL_MOUSEWHEEL;
	event.wheel.y = 1;
	SDL_PushEvent(&event);
	memset(&event, 0, sizeof(event));
	event.type = SDL_MOUSEBUTTONDOWN;
	event.button.button = SDL_BUTTON_RIGHT;
	SDL_PushEvent(&event);
	Pump();
	CHECK(HostInputDeviceGetState(mouse, sizeof(state), &state) == DI_OK);
	CHECK(state.lX == 7 && state.lY == -2 && state.lZ == 120);
	CHECK(state.rgbButtons[0] == 0 && state.rgbButtons[1] == 0x80);
	// Relative: the movement is read once.
	CHECK(HostInputDeviceGetState(mouse, sizeof(state), &state) == DI_OK);
	CHECK(state.lX == 0 && state.lY == 0 && state.lZ == 0 && state.rgbButtons[1] == 0x80);
	event.type = SDL_MOUSEBUTTONUP;
	SDL_PushEvent(&event);
	Pump();
	CHECK(HostInputDeviceGetState(mouse, sizeof(state), &state) == DI_OK && state.rgbButtons[1] == 0);
	HostInputDeviceRelease(mouse);
}

static HostInputDevice* OpenPadDevice(HostInput* p_input, const DIDEVICEINSTANCEA* p_instance)
{
	HostInputDevice* device = NULL;
	CHECK(HostInputCreateDevice(p_input, p_instance->guidInstance, &device) == DI_OK && device != NULL);
	if (device == NULL) {
		return NULL;
	}
	CHECK(HostInputDeviceSetCooperativeLevel(device, NULL, DISCL_BACKGROUND | DISCL_EXCLUSIVE) == DI_OK);
	CHECK(HostInputDeviceSetDataFormat(device, &c_dfDIJoystick) == DI_OK);
	return device;
}

static void TestController(HostInput* p_input)
{
	RumbleLog rumble;
	memset(&rumble, 0, sizeof(rumble));
	PadEnumeration before = ListPads(p_input);
	CHECK(before.m_count == 0); // the test disables SDL's real joystick drivers

	// Plugged in while running: SDL_CONTROLLERDEVICEADDED.
	int index = AttachVirtualPad("LR2 Test Pad", &rumble);
	CHECK(index >= 0);
	CHECK(SDL_IsGameController(index));
	SDL_Joystick* joystick = OpenVirtual(index);
	Pump();
	PadEnumeration pads = ListPads(p_input);
	CHECK(pads.m_count == 1);
	const DIDEVICEINSTANCEA* listed = FindPad(&pads, "LR2 Test Pad");
	CHECK(listed != NULL);
	if (listed == NULL) {
		return;
	}
	CHECK(GET_DIDEVICE_TYPE(listed->dwDevType) == DI8DEVTYPE_GAMEPAD);
	DIDEVICEINSTANCEA instance = *listed;
	HostInputDevice* device = OpenPadDevice(p_input, &instance);
	if (device == NULL) {
		return;
	}
	DIDEVCAPS caps;
	memset(&caps, 0, sizeof(caps));
	caps.dwSize = sizeof(caps);
	CHECK(HostInputDeviceGetCapabilities(device, &caps) == DI_OK);
	CHECK(caps.dwAxes == HOST_PAD_DI_AXES && caps.dwButtons == HOST_PAD_DI_BUTTONS && caps.dwPOVs == 1);
	CHECK((caps.dwFlags & DIDC_FORCEFEEDBACK) != 0); // the virtual pad has rumble

	// The game's axis range (DIPROP_RANGE by offset, as InputJoystickDevice).
	DIPROPRANGE range;
	memset(&range, 0, sizeof(range));
	range.diph.dwSize = sizeof(range);
	range.diph.dwHeaderSize = sizeof(range.diph);
	range.diph.dwHow = DIPH_DEVICE;
	range.lMin = -1000;
	range.lMax = 1000;
	CHECK(HostInputDeviceSetProperty(device, DIPROP_RANGE, &range.diph) == DI_OK);
	CHECK(HostInputDeviceAcquire(device) == DI_OK);

	DIJOYSTATE state;
	CHECK(HostInputDeviceGetState(device, sizeof(state), &state) == DI_OK);
	CHECK(state.lX == 0 && state.lY == 0 && state.lZ == 0 && state.rgbButtons[0] == 0);
	CHECK(state.rgdwPOV[0] == 0xffffffff);

	// Left stick right and up, A and Start, D-pad up+right, right trigger.
	SDL_JoystickSetVirtualAxis(joystick, SDL_CONTROLLER_AXIS_LEFTX, 32767);
	SDL_JoystickSetVirtualAxis(joystick, SDL_CONTROLLER_AXIS_LEFTY, -32768);
	SDL_JoystickSetVirtualAxis(joystick, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 32767);
	SDL_JoystickSetVirtualButton(joystick, SDL_CONTROLLER_BUTTON_A, 1);
	SDL_JoystickSetVirtualButton(joystick, SDL_CONTROLLER_BUTTON_START, 1);
	SDL_JoystickSetVirtualButton(joystick, SDL_CONTROLLER_BUTTON_DPAD_UP, 1);
	SDL_JoystickSetVirtualButton(joystick, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 1);
	CHECK(Pump() > 0);
	CHECK(HostInputDeviceGetState(device, sizeof(state), &state) == DI_OK);
	CHECK(state.lX == 1000 && state.lY == -1000);
	CHECK(state.lZ == -1000); // the right trigger: the shared Z axis' minimum
	CHECK(state.rgbButtons[HOST_PAD_BUTTON_A] == 0x80 && state.rgbButtons[HOST_PAD_BUTTON_START] == 0x80);
	CHECK(state.rgbButtons[HOST_PAD_BUTTON_B] == 0);
	CHECK(state.rgbButtons[HOST_PAD_BUTTON_DPAD_UP] == 0x80 && state.rgbButtons[HOST_PAD_BUTTON_DPAD_RIGHT] == 0x80);
	CHECK(state.rgdwPOV[0] == 4500);
	SDL_JoystickSetVirtualAxis(joystick, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -32768);
	SDL_JoystickSetVirtualAxis(joystick, SDL_CONTROLLER_AXIS_TRIGGERLEFT, 32767);
	SDL_JoystickSetVirtualButton(joystick, SDL_CONTROLLER_BUTTON_A, 0);
	SDL_JoystickSetVirtualButton(joystick, SDL_CONTROLLER_BUTTON_DPAD_UP, 0);
	Pump();
	CHECK(HostInputDeviceGetState(device, sizeof(state), &state) == DI_OK);
	CHECK(state.lZ == 1000 && state.rgbButtons[HOST_PAD_BUTTON_A] == 0 && state.rgdwPOV[0] == 9000);

	// Rumble: a constant force drives the low-frequency motor.
	DICONSTANTFORCE constant = {DI_FFNOMINALMAX / 2};
	DWORD axes[1] = {DIJOFS_X};
	LONG direction[1] = {0};
	DIEFFECT effect;
	memset(&effect, 0, sizeof(effect));
	effect.dwSize = sizeof(effect);
	effect.dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
	effect.dwDuration = INFINITE;
	effect.dwGain = DI_FFNOMINALMAX;
	effect.cAxes = 1;
	effect.rgdwAxes = axes;
	effect.rglDirection = direction;
	effect.cbTypeSpecificParams = sizeof(constant);
	effect.lpvTypeSpecificParams = &constant;
	HostInputEffect* force = NULL;
	CHECK(HostInputDeviceCreateEffect(device, GUID_ConstantForce, &effect, &force) == DI_OK && force != NULL);
	int callsBefore = rumble.m_calls;
	CHECK(HostInputEffectSetParameters(force, &effect, DIEP_START) == DI_OK);
	Pump();
	CHECK(rumble.m_calls > callsBefore && rumble.m_low >= 32767 && rumble.m_low <= 32768 && rumble.m_high == 0);
	CHECK(HostInputEffectStop(force) == DI_OK);
	Pump();
	CHECK(rumble.m_low == 0 && rumble.m_high == 0);

	// Unplugged: the device reads as lost and cannot be acquired; the slot
	// stays listed no more.
	SDL_JoystickClose(joystick);
	CHECK(SDL_JoystickDetachVirtual(index) == 0);
	Pump();
	CHECK(
		HostInputDeviceGetState(device, sizeof(state), &state) == DIERR_NOTACQUIRED ||
		HostInputDeviceGetState(device, sizeof(state), &state) == DIERR_INPUTLOST
	);
	CHECK(HostInputDeviceAcquire(device) == DIERR_INPUTLOST);
	CHECK(ListPads(p_input).m_count == 0);
	// The effect outlives the pad without crashing.
	CHECK(HostInputEffectSetParameters(force, &effect, DIEP_START) == DI_OK);
	Pump();

	// Plugged back in: the same slot (same GUID), so the game's device works
	// again after re-acquiring, with its range kept.
	memset(&rumble, 0, sizeof(rumble));
	index = AttachVirtualPad("LR2 Test Pad", &rumble);
	CHECK(index >= 0);
	joystick = OpenVirtual(index);
	Pump();
	pads = ListPads(p_input);
	CHECK(pads.m_count == 1 && pads.m_count >= 1 && IsEqualGUID(pads.m_devices[0].guidInstance, instance.guidInstance));
	CHECK(HostInputDeviceAcquire(device) == DI_OK);
	SDL_JoystickSetVirtualAxis(joystick, SDL_CONTROLLER_AXIS_LEFTX, -32768);
	SDL_JoystickSetVirtualButton(joystick, SDL_CONTROLLER_BUTTON_B, 1);
	Pump();
	CHECK(HostInputDeviceGetState(device, sizeof(state), &state) == DI_OK);
	CHECK(state.lX == -1000 && state.rgbButtons[HOST_PAD_BUTTON_B] == 0x80);

	// A second controller takes the next slot; both are listed.
	int second = AttachVirtualPad("LR2 Second Pad", NULL);
	CHECK(second >= 0);
	SDL_Joystick* secondJoystick = OpenVirtual(second);
	Pump();
	pads = ListPads(p_input);
	CHECK(pads.m_count == 2 && FindPad(&pads, "LR2 Second Pad") != NULL);
	if (FindPad(&pads, "LR2 Second Pad") != NULL) {
		DIDEVICEINSTANCEA secondInstance = *FindPad(&pads, "LR2 Second Pad");
		CHECK(!IsEqualGUID(secondInstance.guidInstance, instance.guidInstance));
		HostInputDevice* secondDevice = OpenPadDevice(p_input, &secondInstance);
		if (secondDevice != NULL) {
			memset(&caps, 0, sizeof(caps));
			caps.dwSize = sizeof(caps);
			CHECK(HostInputDeviceGetCapabilities(secondDevice, &caps) == DI_OK);
			CHECK((caps.dwFlags & DIDC_FORCEFEEDBACK) == 0); // no motors
			CHECK(HostInputDeviceAcquire(secondDevice) == DI_OK);
			SDL_JoystickSetVirtualButton(secondJoystick, SDL_CONTROLLER_BUTTON_Y, 1);
			Pump();
			CHECK(HostInputDeviceGetState(secondDevice, sizeof(state), &state) == DI_OK);
			CHECK(state.rgbButtons[HOST_PAD_BUTTON_Y] == 0x80 && state.rgbButtons[HOST_PAD_BUTTON_B] == 0);
			CHECK(HostInputDeviceGetState(device, sizeof(state), &state) == DI_OK);
			CHECK(state.rgbButtons[HOST_PAD_BUTTON_Y] == 0 && state.rgbButtons[HOST_PAD_BUTTON_B] == 0x80);
			HostInputDeviceRelease(secondDevice);
		}
	}
	SDL_JoystickClose(secondJoystick);
	SDL_JoystickDetachVirtual(second);
	HostInputEffectRelease(force);
	HostInputDeviceRelease(device);
	SDL_JoystickClose(joystick);
	SDL_JoystickDetachVirtual(SDL_NumJoysticks() - 1);
	Pump();
}

// A joystick SDL does not know as a controller is not listed. A mapping
// (SDL_GameControllerAddMapping, as an SDL_GAMECONTROLLERCONFIG line or a
// gamecontrollerdb.txt named by SDL_GAMECONTROLLERCONFIG_FILE gives at
// start-up) makes it one when it is plugged in. SDL2 announces nothing for
// a joystick that is already attached when its mapping is added (no
// SDL_CONTROLLERDEVICEADDED), so the mapping comes first, as at start-up.
static int AttachOddJoystick()
{
	SDL_VirtualJoystickDesc description;
	memset(&description, 0, sizeof(description));
	description.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
	description.type = SDL_JOYSTICK_TYPE_UNKNOWN;
	description.naxes = 4;
	description.nbuttons = 12;
	description.vendor_id = 0x1234;
	description.product_id = 0x5678;
	description.name = "LR2 Odd Joystick";
	return SDL_JoystickAttachVirtualEx(&description);
}

static void TestMapping(HostInput* p_input)
{
	int index = AttachOddJoystick();
	CHECK(index >= 0);
	Pump();
	CHECK(!SDL_IsGameController(index));
	CHECK(ListPads(p_input).m_count == 0);
	char guid[64];
	char mapping[512];
	SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(index), guid, sizeof(guid));
	CHECK(SDL_JoystickDetachVirtual(index) == 0);
	Pump();

	// Its button 3 is "A", button 0 "B", axes 1/0 the left stick, axes 2/3
	// the triggers.
	sprintf(
		mapping,
		"%s,LR2 Mapped Wheel,a:b3,b:b0,x:b1,y:b2,start:b9,back:b8,leftx:a1,lefty:a0,lefttrigger:a2,righttrigger:a3,"
		"dpup:b4,dpdown:b5,dpleft:b6,dpright:b7,platform:Windows,",
		guid
	);
	CHECK(SDL_GameControllerAddMapping(mapping) == 1);
	index = AttachOddJoystick();
	CHECK(index >= 0);
	SDL_Joystick* joystick = SDL_JoystickOpen(index);
	Pump();
	CHECK(SDL_IsGameController(index));
	PadEnumeration pads = ListPads(p_input);
	const DIDEVICEINSTANCEA* listed = FindPad(&pads, "LR2 Mapped Wheel");
	CHECK(pads.m_count == 1 && listed != NULL);
	if (listed != NULL) {
		DIDEVICEINSTANCEA instance = *listed;
		HostInputDevice* device = OpenPadDevice(p_input, &instance);
		if (device != NULL) {
			DIJOYSTATE state;
			CHECK(HostInputDeviceAcquire(device) == DI_OK);
			SDL_JoystickSetVirtualButton(joystick, 3, 1);
			SDL_JoystickSetVirtualAxis(joystick, 1, 32767); // leftx
			Pump();
			CHECK(HostInputDeviceGetState(device, sizeof(state), &state) == DI_OK);
			CHECK(state.rgbButtons[HOST_PAD_BUTTON_A] == 0x80 && state.rgbButtons[HOST_PAD_BUTTON_B] == 0);
			CHECK(state.lX == 65535); // DirectInput's default range 0..65535
			HostInputDeviceRelease(device);
		}
	}
	SDL_JoystickClose(joystick);
	SDL_JoystickDetachVirtual(index);
	Pump();
	CHECK(ListPads(p_input).m_count == 0);
}

int main(int, char**)
{
	// Only the test's virtual devices: SDL's real joystick drivers off, so
	// a pad plugged into the test machine does not change the results.
	SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
	SDL_SetHint(SDL_HINT_JOYSTICK_RAWINPUT, "0");
	SDL_SetHint(SDL_HINT_XINPUT_ENABLED, "0");
	SDL_SetHint(SDL_HINT_DIRECTINPUT_ENABLED, "0");
	SDL_SetHint(SDL_HINT_JOYSTICK_WGI, "0");
	SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
	SDL_SetMainReady();
	if (SDL_Init(SDL_INIT_EVENTS | SDL_INIT_JOYSTICK) != 0) {
		printf("SDL_Init failed: %s\n", SDL_GetError());
		return 1;
	}
	SDL_version linked;
	SDL_GetVersion(&linked);
	printf("SDL %d.%d.%d\n", linked.major, linked.minor, linked.patch);

	HostInput* input = NULL;
	CHECK(HostInputCreate(NULL, &input) == DI_OK && input != NULL);
	Pump();
	TestKeyboard(input);
	TestMouse(input);
	TestController(input);
	TestMapping(input);
	HostInputRelease(input);
	SDL_Quit();
	printf("checks %d failures %d\n", g_checks, g_failures);
	return g_failures;
}
