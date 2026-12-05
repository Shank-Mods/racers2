// Host layer, SDL2 backend of the input interface (docs/platform-layer.md,
// stage 3; interface in platform/host/hostinput.h).
//
// It behaves as DirectInput 8 does for the calls the game makes, so the
// game's device records work unchanged:
//
// - keyboard (GUID_SysKeyboard): SDL key events by scancode, mapped to DIK
//   codes (HostInputUsbKeyToDik) in the 256-byte state; foreground only
//   (DISCL_FOREGROUND): with the window in the background reads fail and
//   the game clears its keys, as with DirectInput;
// - mouse (GUID_SysMouse): relative motion and wheel (120 per notch) summed
//   between reads, buttons left, right, middle, X1;
// - game controllers (SDL_GameController, enumerated as DI8DEVCLASS_GAMECTRL
//   devices): DIJOYSTATE through HostInputFillJoystickState (sticks, both
//   triggers on Z, 14 buttons, the D-pad also as POV 0), axis ranges from
//   DIPROP_RANGE; hot-plug: a controller that is unplugged reads as
//   detached (the game zeroes its state), and one plugged in takes the
//   first empty slot, so re-plugging a pad (or swapping it) during play
//   works. A controller first connected after start-up gets a slot too, but
//   the game only lists the devices it enumerated at start-up.
// - force feedback: constant forces drive the low-frequency (left) motor,
//   periodic effects (sine, square) the high-frequency (right) one, scaled
//   by magnitude and gain, for the effect's duration; spring and friction
//   (wheel effects) and envelopes are accepted and ignored.
//
// Events arrive on the main thread (hostappsdl.cpp's pump calls
// HostSdlInputEvent); the game reads its devices on the input timer thread.
// The state in between is guarded by one lock.
// The retail-matching build compiles this file to an empty object (no
// headers either, so no start-up code).
#include "portable.h"

#if LR2_PLATFORM_LAYER

#include "platform/host/hostinput.h"

#if LR2_HOST_SDL

#include "hostsdl.h"
#include "platform/host/hostthread.h"

#include <stdlib.h>
#include <string.h>

#define HOST_SDL_PAD_SLOTS 8
#define HOST_SDL_RUMBLE_REFRESH 500 // ms: open-ended rumble is renewed this often
#define HOST_SDL_RUMBLE_SPAN 1000   // ms: and asked for this long each time

enum HostSdlDeviceKind {
	HOST_SDL_KEYBOARD = 1,
	HOST_SDL_MOUSE,
	HOST_SDL_PAD
};

enum HostSdlEffectKind {
	HOST_SDL_EFFECT_CONSTANT, // low-frequency motor
	HOST_SDL_EFFECT_PERIODIC, // high-frequency motor
	HOST_SDL_EFFECT_CONDITION // no rumble
};

struct HostSdlPad {
	SDL_GameController* m_controller; // NULL: slot empty (unplugged)
	SDL_JoystickID m_instance;
	LegoBool32 m_used; // has had a controller (its slot keeps its number)
	LegoBool32 m_canRumble;
	HostPadState m_state;
	CHAR m_name[MAX_PATH];
	Uint16 m_rumbleLow;
	Uint16 m_rumbleHigh;
	Uint32 m_rumbleSentAt;
	LegoBool32 m_rumbleOpenEnded;
};

struct HostInput {
	LegoBool32 m_controllers; // the game controller subsystem started
};

struct HostInputDevice {
	HostSdlDeviceKind m_kind;
	LegoS32 m_pad; // HOST_SDL_PAD: slot
	DWORD m_cooperativeLevel;
	DWORD m_dataSize; // 0 until SetDataFormat
	LegoBool32 m_acquired;
	LegoBool32 m_actuatorsOff;
	HostPadRanges m_ranges;
	HostInputEffect* m_effects;
	HostInputDevice* m_next;
};

struct HostInputEffect {
	HostInputDevice* m_device; // NULL once the device is released
	HostSdlEffectKind m_kind;
	DWORD m_magnitude; // 0 .. DI_FFNOMINALMAX
	DWORD m_gain;      // 0 .. DI_FFNOMINALMAX
	DWORD m_duration;  // microseconds or INFINITE
	LegoBool32 m_playing;
	Uint32 m_startedAt; // SDL_GetTicks
	HostInputEffect* m_next;
};

static HostInput s_input;
static LegoBool32 s_created = FALSE;
static HostMutex* s_lock = NULL;
static HostInputDevice* s_devices = NULL;
static LegoBool32 s_hasFocus = FALSE;
static BYTE s_keys[256];
static LONG s_mouseX = 0;
static LONG s_mouseY = 0;
static LONG s_mouseWheel = 0;
static BYTE s_mouseButtons[4];
static HostSdlPad s_pads[HOST_SDL_PAD_SLOTS];

static void HostSdlLock()
{
	if (s_lock != NULL) {
		HostLockMutex(s_lock);
	}
}

static void HostSdlUnlock()
{
	if (s_lock != NULL) {
		HostUnlockMutex(s_lock);
	}
}

// Instance GUIDs of the controller slots: "LR2" + slot, so a GUID the game
// hands back to HostInputCreateDevice names the slot.
static GUID HostSdlPadGuid(LegoS32 p_slot)
{
	GUID guid;
	memset(&guid, 0, sizeof(guid));
	guid.Data1 = 0x4c523250; // 'LR2P'
	guid.Data2 = 0x5344;     // 'SD'
	guid.Data3 = 0x4c00;     // 'L'
	guid.Data4[7] = (BYTE) p_slot;
	return guid;
}

static LegoS32 HostSdlPadFromGuid(REFGUID p_guid)
{
	for (LegoS32 slot = 0; slot < HOST_SDL_PAD_SLOTS; ++slot) {
		GUID guid = HostSdlPadGuid(slot);
		if (IsEqualGUID(p_guid, guid)) {
			return slot;
		}
	}
	return -1;
}

// SDL_GameControllerButton -> HostPadButton (-1: not reported; GUIDE is the
// system's menu button).
static LegoS32 HostSdlPadButton(LegoS32 p_button)
{
	switch (p_button) {
	case SDL_CONTROLLER_BUTTON_A:
		return HOST_PAD_BUTTON_A;
	case SDL_CONTROLLER_BUTTON_B:
		return HOST_PAD_BUTTON_B;
	case SDL_CONTROLLER_BUTTON_X:
		return HOST_PAD_BUTTON_X;
	case SDL_CONTROLLER_BUTTON_Y:
		return HOST_PAD_BUTTON_Y;
	case SDL_CONTROLLER_BUTTON_BACK:
		return HOST_PAD_BUTTON_BACK;
	case SDL_CONTROLLER_BUTTON_START:
		return HOST_PAD_BUTTON_START;
	case SDL_CONTROLLER_BUTTON_LEFTSTICK:
		return HOST_PAD_BUTTON_LEFT_STICK;
	case SDL_CONTROLLER_BUTTON_RIGHTSTICK:
		return HOST_PAD_BUTTON_RIGHT_STICK;
	case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
		return HOST_PAD_BUTTON_LEFT_SHOULDER;
	case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
		return HOST_PAD_BUTTON_RIGHT_SHOULDER;
	case SDL_CONTROLLER_BUTTON_DPAD_UP:
		return HOST_PAD_BUTTON_DPAD_UP;
	case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
		return HOST_PAD_BUTTON_DPAD_DOWN;
	case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
		return HOST_PAD_BUTTON_DPAD_LEFT;
	case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
		return HOST_PAD_BUTTON_DPAD_RIGHT;
	}
	return -1;
}

static void HostSdlSetPadButton(HostSdlPad* p_pad, LegoS32 p_sdlButton, LegoBool32 p_down)
{
	LegoS32 button = HostSdlPadButton(p_sdlButton);
	if (button < 0) {
		return;
	}
	if (p_down) {
		p_pad->m_state.m_buttons |= 1u << button;
	}
	else {
		p_pad->m_state.m_buttons &= ~(1u << button);
	}
}

static void HostSdlSetPadAxis(HostSdlPad* p_pad, LegoS32 p_sdlAxis, LegoS32 p_value)
{
	// SDL_GameControllerAxis has HostPadAxis' order.
	if (p_sdlAxis >= 0 && p_sdlAxis < HOST_PAD_AXIS_COUNT) {
		p_pad->m_state.m_axes[p_sdlAxis] = p_value;
	}
}

static HostSdlPad* HostSdlFindPad(SDL_JoystickID p_instance)
{
	for (LegoS32 slot = 0; slot < HOST_SDL_PAD_SLOTS; ++slot) {
		if (s_pads[slot].m_controller != NULL && s_pads[slot].m_instance == p_instance) {
			return &s_pads[slot];
		}
	}
	return NULL;
}

// Opens joystick p_index as a game controller in a free slot: one that had
// a controller before (a re-plugged pad keeps the game's device), else a new
// one. Main thread.
static void HostSdlOpenPad(int p_index)
{
	if (!SDL_IsGameController(p_index)) {
		return;
	}
	SDL_GameController* controller = SDL_GameControllerOpen(p_index);
	if (controller == NULL) {
		return;
	}
	SDL_JoystickID instance = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller));

	HostSdlLock();
	if (HostSdlFindPad(instance) != NULL) {
		// Already open (SDL reports the controllers present at start-up as
		// added too); SDL counts opens, so give this one back.
		HostSdlUnlock();
		SDL_GameControllerClose(controller);
		return;
	}
	LegoS32 slot = -1;
	for (LegoS32 i = 0; i < HOST_SDL_PAD_SLOTS && slot < 0; ++i) {
		if (s_pads[i].m_used && s_pads[i].m_controller == NULL) {
			slot = i;
		}
	}
	for (LegoS32 i = 0; i < HOST_SDL_PAD_SLOTS && slot < 0; ++i) {
		if (!s_pads[i].m_used) {
			slot = i;
		}
	}
	if (slot < 0) {
		HostSdlUnlock();
		SDL_GameControllerClose(controller);
		return;
	}

	HostSdlPad* pad = &s_pads[slot];
	memset(pad, 0, sizeof(*pad));
	pad->m_controller = controller;
	pad->m_instance = instance;
	pad->m_used = TRUE;
	// Whether it has motors. Asking for no rumble is no test: SDL answers 0
	// without asking the driver when the motors are already at that level,
	// so every pad would claim force feedback (found by
	// tests/test_input_sdl.py with a virtual pad without motors). Before SDL
	// 2.0.18 (no SDL_GameControllerHasRumble), a 1 ms pulse at the lowest
	// strength, then off.
#if SDL_VERSION_ATLEAST(2, 0, 18)
	pad->m_canRumble = SDL_GameControllerHasRumble(controller) == SDL_TRUE;
#else
	pad->m_canRumble = SDL_GameControllerRumble(controller, 1, 0, 1) == 0;
	SDL_GameControllerRumble(controller, 0, 0, 0);
#endif
	const char* name = SDL_GameControllerName(controller);
	strncpy(pad->m_name, name != NULL ? name : "Game controller", sizeof(pad->m_name) - 1);
	for (LegoS32 axis = 0; axis < HOST_PAD_AXIS_COUNT; ++axis) {
		HostSdlSetPadAxis(pad, axis, SDL_GameControllerGetAxis(controller, (SDL_GameControllerAxis) axis));
	}
	for (LegoS32 button = SDL_CONTROLLER_BUTTON_A; button <= SDL_CONTROLLER_BUTTON_DPAD_RIGHT; ++button) {
		HostSdlSetPadButton(pad, button, SDL_GameControllerGetButton(controller, (SDL_GameControllerButton) button));
	}
	HostSdlUnlock();
}

static void HostSdlClosePad(SDL_JoystickID p_instance)
{
	HostSdlLock();
	HostSdlPad* pad = HostSdlFindPad(p_instance);
	SDL_GameController* controller = NULL;
	if (pad != NULL) {
		controller = pad->m_controller;
		pad->m_controller = NULL;
		pad->m_instance = -1;
		memset(&pad->m_state, 0, sizeof(pad->m_state));
		pad->m_rumbleLow = 0;
		pad->m_rumbleHigh = 0;
		pad->m_rumbleOpenEnded = FALSE;
		// Devices on this slot lose acquisition, as an unplugged DirectInput
		// device does.
		for (HostInputDevice* device = s_devices; device != NULL; device = device->m_next) {
			if (device->m_kind == HOST_SDL_PAD && device->m_pad == (LegoS32) (pad - s_pads)) {
				device->m_acquired = FALSE;
			}
		}
	}
	HostSdlUnlock();
	if (controller != NULL) {
		SDL_GameControllerClose(controller);
	}
}

// Focus lost: what DirectInput does to foreground devices.
static void HostSdlLoseFocus()
{
	s_hasFocus = FALSE;
	memset(s_keys, 0, sizeof(s_keys));
	memset(s_mouseButtons, 0, sizeof(s_mouseButtons));
	s_mouseX = 0;
	s_mouseY = 0;
	s_mouseWheel = 0;
	for (HostInputDevice* device = s_devices; device != NULL; device = device->m_next) {
		if (device->m_cooperativeLevel & DISCL_FOREGROUND) {
			device->m_acquired = FALSE;
		}
	}
}

static LegoS32 HostSdlMouseButton(LegoS32 p_button)
{
	switch (p_button) {
	case SDL_BUTTON_LEFT:
		return 0;
	case SDL_BUTTON_RIGHT:
		return 1;
	case SDL_BUTTON_MIDDLE:
		return 2;
	case SDL_BUTTON_X1:
		return 3;
	}
	return -1;
}

void HostSdlInputEvent(const SDL_Event* p_event)
{
	if (!s_created) {
		return;
	}
	switch (p_event->type) {
	case SDL_CONTROLLERDEVICEADDED:
		HostSdlOpenPad(p_event->cdevice.which);
		return;
	case SDL_CONTROLLERDEVICEREMOVED:
		HostSdlClosePad((SDL_JoystickID) p_event->cdevice.which);
		return;
	}

	HostSdlLock();
	switch (p_event->type) {
	case SDL_WINDOWEVENT:
		if (p_event->window.event == SDL_WINDOWEVENT_FOCUS_GAINED) {
			s_hasFocus = TRUE;
		}
		else if (p_event->window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
			HostSdlLoseFocus();
		}
		break;
	case SDL_KEYDOWN:
	case SDL_KEYUP: {
		LegoU8 dik = HostInputUsbKeyToDik((LegoU32) p_event->key.keysym.scancode);
		if (dik != 0) {
			s_keys[dik] = p_event->type == SDL_KEYDOWN ? 0x80 : 0;
		}
		break;
	}
	case SDL_MOUSEMOTION:
		s_mouseX += p_event->motion.xrel;
		s_mouseY += p_event->motion.yrel;
		break;
	case SDL_MOUSEBUTTONDOWN:
	case SDL_MOUSEBUTTONUP: {
		LegoS32 button = HostSdlMouseButton(p_event->button.button);
		if (button >= 0) {
			s_mouseButtons[button] = p_event->type == SDL_MOUSEBUTTONDOWN ? 0x80 : 0;
		}
		break;
	}
	case SDL_MOUSEWHEEL: {
		LONG notches = p_event->wheel.y;
		if (p_event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED) {
			notches = -notches;
		}
		s_mouseWheel += notches * 120; // WHEEL_DELTA
		break;
	}
	case SDL_CONTROLLERAXISMOTION: {
		HostSdlPad* pad = HostSdlFindPad(p_event->caxis.which);
		if (pad != NULL) {
			HostSdlSetPadAxis(pad, p_event->caxis.axis, p_event->caxis.value);
		}
		break;
	}
	case SDL_CONTROLLERBUTTONDOWN:
	case SDL_CONTROLLERBUTTONUP: {
		HostSdlPad* pad = HostSdlFindPad(p_event->cbutton.which);
		if (pad != NULL) {
			HostSdlSetPadButton(pad, p_event->cbutton.button, p_event->type == SDL_CONTROLLERBUTTONDOWN);
		}
		break;
	}
	}
	HostSdlUnlock();
}

// Rumble: the strongest playing effect of each kind drives its motor.
// Called with the lock held.
static void HostSdlUpdateRumble(HostInputDevice* p_device)
{
	if (p_device == NULL || p_device->m_kind != HOST_SDL_PAD) {
		return;
	}
	HostSdlPad* pad = &s_pads[p_device->m_pad];
	if (pad->m_controller == NULL || !pad->m_canRumble) {
		return;
	}
	Uint32 now = SDL_GetTicks();
	DWORD low = 0;
	DWORD high = 0;
	Uint32 longest = 0;
	LegoBool32 openEnded = FALSE;
	for (HostInputEffect* effect = p_device->m_effects; effect != NULL; effect = effect->m_next) {
		if (!effect->m_playing || effect->m_kind == HOST_SDL_EFFECT_CONDITION) {
			continue;
		}
		Uint32 remaining = HOST_SDL_RUMBLE_SPAN;
		if (effect->m_duration != INFINITE) {
			Uint32 total = effect->m_duration / 1000;
			Uint32 elapsed = now - effect->m_startedAt;
			if (elapsed >= total) {
				effect->m_playing = FALSE;
				continue;
			}
			remaining = total - elapsed;
		}
		else {
			openEnded = TRUE;
		}
		DWORD strength = (DWORD) ((HostU64) effect->m_magnitude * effect->m_gain / DI_FFNOMINALMAX);
		if (strength > DI_FFNOMINALMAX) {
			strength = DI_FFNOMINALMAX;
		}
		if (effect->m_kind == HOST_SDL_EFFECT_CONSTANT) {
			low = strength > low ? strength : low;
		}
		else {
			high = strength > high ? strength : high;
		}
		longest = remaining > longest ? remaining : longest;
	}
	if (p_device->m_actuatorsOff) {
		low = 0;
		high = 0;
	}
	Uint16 lowMotor = (Uint16) (low * 65535 / DI_FFNOMINALMAX);
	Uint16 highMotor = (Uint16) (high * 65535 / DI_FFNOMINALMAX);
	if (lowMotor == 0 && highMotor == 0) {
		longest = 0;
	}
	if (openEnded && longest < HOST_SDL_RUMBLE_SPAN) {
		longest = HOST_SDL_RUMBLE_SPAN;
	}
	if (lowMotor == pad->m_rumbleLow && highMotor == pad->m_rumbleHigh &&
		((lowMotor == 0 && highMotor == 0) || !openEnded || now - pad->m_rumbleSentAt < HOST_SDL_RUMBLE_REFRESH)) {
		return;
	}
	SDL_GameControllerRumble(pad->m_controller, lowMotor, highMotor, longest);
	pad->m_rumbleLow = lowMotor;
	pad->m_rumbleHigh = highMotor;
	pad->m_rumbleSentAt = now;
	pad->m_rumbleOpenEnded = openEnded;
}

void HostSdlInputUpdate()
{
	if (!s_created) {
		return;
	}
	HostSdlLock();
	for (HostInputDevice* device = s_devices; device != NULL; device = device->m_next) {
		if (device->m_kind == HOST_SDL_PAD && device->m_effects != NULL) {
			HostSdlUpdateRumble(device);
		}
	}
	HostSdlUnlock();
}

// Test aid, no retail counterpart: LR2_SDL_VIRTUAL_PADS=<n> (1..4) attaches
// n of SDL's virtual game controllers ("LR2 Virtual Pad 1" ...; SDL 2.24 or
// later) before the controllers are enumerated, so a run on a machine
// without a pad shows how the game lists SDL devices (Controls menu). The
// pads stay at rest and have no motors. docs/wip/platform-layer.md, stage 7b.
static void HostSdlAttachVirtualPads()
{
#if SDL_VERSION_ATLEAST(2, 24, 0)
	static const char* const names[] =
		{"LR2 Virtual Pad 1", "LR2 Virtual Pad 2", "LR2 Virtual Pad 3", "LR2 Virtual Pad 4"};
	const char* text = getenv("LR2_SDL_VIRTUAL_PADS");
	LegoS32 count = text != NULL ? atoi(text) : 0;
	for (LegoS32 i = 0; i < count && i < 4; ++i) {
		SDL_VirtualJoystickDesc description;
		memset(&description, 0, sizeof(description));
		description.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
		description.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
		description.naxes = SDL_CONTROLLER_AXIS_MAX;
		description.nbuttons = SDL_CONTROLLER_BUTTON_MAX;
		description.name = names[i];
		SDL_JoystickAttachVirtualEx(&description);
	}
#endif
}

// The DirectInput object.

HRESULT HostInputCreate(HINSTANCE, HostInput** p_input)
{
	if (!s_created) {
		memset(&s_input, 0, sizeof(s_input));
		memset(s_keys, 0, sizeof(s_keys));
		memset(s_mouseButtons, 0, sizeof(s_mouseButtons));
		memset(s_pads, 0, sizeof(s_pads));
		s_lock = HostCreateMutex();
		s_created = TRUE;
		s_hasFocus = SDL_GetKeyboardFocus() != NULL;
		s_input.m_controllers = SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) == 0;
		if (s_input.m_controllers) {
			HostSdlAttachVirtualPads();
			int count = SDL_NumJoysticks();
			for (int i = 0; i < count; ++i) {
				HostSdlOpenPad(i);
			}
		}
	}
	*p_input = &s_input;
	return DI_OK;
}

void HostInputRelease(HostInput* p_input)
{
	if (p_input != &s_input || !s_created) {
		return;
	}
	for (LegoS32 slot = 0; slot < HOST_SDL_PAD_SLOTS; ++slot) {
		if (s_pads[slot].m_controller != NULL) {
			HostSdlClosePad(s_pads[slot].m_instance);
		}
	}
	if (s_input.m_controllers) {
		SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
	}
	s_created = FALSE;
	if (s_lock != NULL) {
		HostDestroyMutex(s_lock);
		s_lock = NULL;
	}
}

HRESULT HostInputCreateDevice(HostInput* p_input, REFGUID p_guid, HostInputDevice** p_device)
{
	*p_device = NULL;
	if (p_input != &s_input || !s_created) {
		return DIERR_NOTINITIALIZED;
	}
	HostSdlDeviceKind kind;
	LegoS32 slot = -1;
	if (IsEqualGUID(p_guid, GUID_SysKeyboard)) {
		kind = HOST_SDL_KEYBOARD;
	}
	else if (IsEqualGUID(p_guid, GUID_SysMouse)) {
		kind = HOST_SDL_MOUSE;
	}
	else {
		slot = HostSdlPadFromGuid(p_guid);
		if (slot < 0 || !s_pads[slot].m_used) {
			return DIERR_DEVICENOTREG;
		}
		kind = HOST_SDL_PAD;
	}
	HostInputDevice* device = (HostInputDevice*) calloc(1, sizeof(HostInputDevice));
	if (device == NULL) {
		return DIERR_OUTOFMEMORY;
	}
	device->m_kind = kind;
	device->m_pad = slot;
	HostInputResetPadRanges(&device->m_ranges);
	HostSdlLock();
	device->m_next = s_devices;
	s_devices = device;
	HostSdlUnlock();
	*p_device = device;
	return DI_OK;
}

HRESULT HostInputEnumDevices(
	HostInput* p_input,
	DWORD p_deviceClass,
	LPDIENUMDEVICESCALLBACKA p_callback,
	LPVOID p_user,
	DWORD
)
{
	if (p_input != &s_input || p_callback == NULL) {
		return DIERR_INVALIDPARAM;
	}
	// Only game controllers are listed (the game asks for nothing else; the
	// keyboard and mouse are opened by their fixed GUIDs).
	if (p_deviceClass != DI8DEVCLASS_GAMECTRL && p_deviceClass != DI8DEVCLASS_ALL) {
		return DI_OK;
	}
	for (LegoS32 slot = 0; slot < HOST_SDL_PAD_SLOTS; ++slot) {
		DIDEVICEINSTANCEA instance;
		memset(&instance, 0, sizeof(instance));
		HostSdlLock();
		LegoBool32 attached = s_pads[slot].m_controller != NULL;
		if (attached) {
			instance.dwSize = sizeof(instance);
			instance.guidInstance = HostSdlPadGuid(slot);
			instance.guidProduct = instance.guidInstance;
			instance.dwDevType = DI8DEVTYPE_GAMEPAD | (DI8DEVTYPEGAMEPAD_STANDARD << 8);
			strncpy(instance.tszInstanceName, s_pads[slot].m_name, sizeof(instance.tszInstanceName) - 1);
			strncpy(instance.tszProductName, s_pads[slot].m_name, sizeof(instance.tszProductName) - 1);
		}
		HostSdlUnlock();
		if (attached && p_callback(&instance, p_user) == DIENUM_STOP) {
			break;
		}
	}
	return DI_OK;
}

// Devices.

static DWORD HostSdlDataSize(const HostInputDevice* p_device)
{
	switch (p_device->m_kind) {
	case HOST_SDL_KEYBOARD:
		return sizeof(s_keys);
	case HOST_SDL_MOUSE:
		return sizeof(DIMOUSESTATE);
	case HOST_SDL_PAD:
		return sizeof(DIJOYSTATE);
	}
	return 0;
}

HRESULT HostInputDeviceSetCooperativeLevel(HostInputDevice* p_device, HWND, DWORD p_flags)
{
	if (p_device == NULL) {
		return DIERR_INVALIDPARAM;
	}
	p_device->m_cooperativeLevel = p_flags;
	return DI_OK;
}

HRESULT HostInputDeviceSetDataFormat(HostInputDevice* p_device, LPCDIDATAFORMAT p_format)
{
	if (p_device == NULL || p_format == NULL) {
		return DIERR_INVALIDPARAM;
	}
	if (p_device->m_acquired) {
		return DIERR_ACQUIRED;
	}
	// The game's formats: c_dfDIKeyboard, its own mouse format (DIMOUSESTATE)
	// and c_dfDIJoystick.
	if (p_format->dwDataSize != HostSdlDataSize(p_device)) {
		return DIERR_INVALIDPARAM;
	}
	p_device->m_dataSize = p_format->dwDataSize;
	return DI_OK;
}

static BOOL HostSdlReportObject(
	LPDIENUMDEVICEOBJECTSCALLBACKA p_callback,
	LPVOID p_user,
	DWORD p_filter,
	const GUID& p_type,
	DWORD p_offset,
	DWORD p_objectType,
	DWORD p_flags,
	const char* p_name
)
{
	if (p_filter != DIDFT_ALL && (p_objectType & p_filter & 0xff) == 0) {
		return DIENUM_CONTINUE;
	}
	DIDEVICEOBJECTINSTANCEA object;
	memset(&object, 0, sizeof(object));
	object.dwSize = sizeof(object);
	object.guidType = p_type;
	object.dwOfs = p_offset;
	object.dwType = p_objectType;
	object.dwFlags = p_flags;
	strncpy(object.tszName, p_name, sizeof(object.tszName) - 1);
	return p_callback(&object, p_user);
}

HRESULT HostInputDeviceEnumObjects(
	HostInputDevice* p_device,
	LPDIENUMDEVICEOBJECTSCALLBACKA p_callback,
	LPVOID p_user,
	DWORD p_flags
)
{
	if (p_device == NULL || p_callback == NULL) {
		return DIERR_INVALIDPARAM;
	}
	static const char* const s_mouseNames[] = {"X-axis", "Y-axis", "Wheel"};
	static const char* const s_buttonNames[] = {"Left button", "Right button", "Middle button", "Button 4"};
	static const char* const s_padAxisNames[] = {"X-axis", "Y-axis", "Z-axis (triggers)", "X-rotation", "Y-rotation"};
	static const GUID* const s_padAxisTypes[] = {&GUID_XAxis, &GUID_YAxis, &GUID_ZAxis, &GUID_RxAxis, &GUID_RyAxis};

	if (p_device->m_kind == HOST_SDL_MOUSE) {
		const GUID* axes[] = {&GUID_XAxis, &GUID_YAxis, &GUID_ZAxis};
		for (DWORD axis = 0; axis < 3; ++axis) {
			if (HostSdlReportObject(
					p_callback,
					p_user,
					p_flags,
					*axes[axis],
					axis * sizeof(LONG),
					DIDFT_RELAXIS | DIDFT_MAKEINSTANCE(axis),
					0,
					s_mouseNames[axis]
				) == DIENUM_STOP) {
				return DI_OK;
			}
		}
		for (DWORD button = 0; button < 4; ++button) {
			if (HostSdlReportObject(
					p_callback,
					p_user,
					p_flags,
					GUID_Button,
					3 * sizeof(LONG) + button,
					DIDFT_PSHBUTTON | DIDFT_MAKEINSTANCE(button),
					0,
					s_buttonNames[button]
				) == DIENUM_STOP) {
				return DI_OK;
			}
		}
	}
	else if (p_device->m_kind == HOST_SDL_PAD) {
		HostSdlLock();
		LegoBool32 rumble = s_pads[p_device->m_pad].m_canRumble;
		HostSdlUnlock();
		for (DWORD axis = 0; axis < HOST_PAD_DI_AXES; ++axis) {
			// X and Y carry the force (the game counts these actuators and
			// gives its effects that many axes).
			LegoBool32 actuator = rumble && axis < 2;
			if (HostSdlReportObject(
					p_callback,
					p_user,
					p_flags,
					*s_padAxisTypes[axis],
					axis * sizeof(LONG),
					DIDFT_ABSAXIS | DIDFT_MAKEINSTANCE(axis) | (actuator ? DIDFT_FFACTUATOR : 0),
					actuator ? DIDOI_FFACTUATOR : 0,
					s_padAxisNames[axis]
				) == DIENUM_STOP) {
				return DI_OK;
			}
		}
		if (HostSdlReportObject(
				p_callback,
				p_user,
				p_flags,
				GUID_POV,
				8 * sizeof(LONG),
				DIDFT_POV | DIDFT_MAKEINSTANCE(0),
				0,
				"D-pad"
			) == DIENUM_STOP) {
			return DI_OK;
		}
		for (DWORD button = 0; button < HOST_PAD_DI_BUTTONS; ++button) {
			char name[16];
			strcpy(name, "Button 00");
			name[7] = (char) ('0' + (button + 1) / 10);
			name[8] = (char) ('0' + (button + 1) % 10);
			if (HostSdlReportObject(
					p_callback,
					p_user,
					p_flags,
					GUID_Button,
					12 * sizeof(LONG) + button,
					DIDFT_PSHBUTTON | DIDFT_MAKEINSTANCE(button),
					0,
					name
				) == DIENUM_STOP) {
				return DI_OK;
			}
		}
	}
	// The keyboard's 256 keys are not listed (the game never asks).
	return DI_OK;
}

HRESULT HostInputDeviceGetCapabilities(HostInputDevice* p_device, LPDIDEVCAPS p_capabilities)
{
	if (p_device == NULL || p_capabilities == NULL || p_capabilities->dwSize != sizeof(DIDEVCAPS)) {
		return DIERR_INVALIDPARAM;
	}
	memset(p_capabilities, 0, sizeof(*p_capabilities));
	p_capabilities->dwSize = sizeof(DIDEVCAPS);
	switch (p_device->m_kind) {
	case HOST_SDL_KEYBOARD:
		p_capabilities->dwFlags = DIDC_ATTACHED;
		p_capabilities->dwDevType = DI8DEVTYPE_KEYBOARD | (4 << 8); // DI8DEVTYPEKEYBOARD_PCENH
		p_capabilities->dwButtons = 128;
		break;
	case HOST_SDL_MOUSE:
		p_capabilities->dwFlags = DIDC_ATTACHED;
		p_capabilities->dwDevType = DI8DEVTYPE_MOUSE | (1 << 8); // DI8DEVTYPEMOUSE_UNKNOWN
		p_capabilities->dwAxes = 3;
		p_capabilities->dwButtons = 4;
		break;
	case HOST_SDL_PAD: {
		HostSdlLock();
		const HostSdlPad* pad = &s_pads[p_device->m_pad];
		p_capabilities->dwFlags = pad->m_controller != NULL ? DIDC_ATTACHED : 0;
		if (pad->m_canRumble) {
			p_capabilities->dwFlags |= DIDC_FORCEFEEDBACK;
			p_capabilities->dwFFSamplePeriod = 1000;
			p_capabilities->dwFFMinTimeResolution = 1000;
		}
		HostSdlUnlock();
		p_capabilities->dwDevType = DI8DEVTYPE_GAMEPAD | (DI8DEVTYPEGAMEPAD_STANDARD << 8);
		p_capabilities->dwAxes = HOST_PAD_DI_AXES;
		p_capabilities->dwButtons = HOST_PAD_DI_BUTTONS;
		p_capabilities->dwPOVs = 1;
		break;
	}
	}
	return DI_OK;
}

HRESULT HostInputDeviceGetDeviceInfo(HostInputDevice* p_device, LPDIDEVICEINSTANCEA p_info)
{
	if (p_device == NULL || p_info == NULL || p_info->dwSize != sizeof(DIDEVICEINSTANCEA)) {
		return DIERR_INVALIDPARAM;
	}
	memset(p_info, 0, sizeof(*p_info));
	p_info->dwSize = sizeof(DIDEVICEINSTANCEA);
	const char* name = "";
	switch (p_device->m_kind) {
	case HOST_SDL_KEYBOARD:
		p_info->guidInstance = GUID_SysKeyboard;
		p_info->dwDevType = DI8DEVTYPE_KEYBOARD | (4 << 8);
		name = "Keyboard";
		break;
	case HOST_SDL_MOUSE:
		p_info->guidInstance = GUID_SysMouse;
		p_info->dwDevType = DI8DEVTYPE_MOUSE | (1 << 8);
		name = "Mouse";
		break;
	case HOST_SDL_PAD:
		p_info->guidInstance = HostSdlPadGuid(p_device->m_pad);
		p_info->dwDevType = DI8DEVTYPE_GAMEPAD | (DI8DEVTYPEGAMEPAD_STANDARD << 8);
		name = s_pads[p_device->m_pad].m_name;
		break;
	}
	p_info->guidProduct = p_info->guidInstance;
	HostSdlLock();
	strncpy(p_info->tszInstanceName, name, sizeof(p_info->tszInstanceName) - 1);
	strncpy(p_info->tszProductName, name, sizeof(p_info->tszProductName) - 1);
	HostSdlUnlock();
	return DI_OK;
}

HRESULT HostInputDeviceSetProperty(HostInputDevice* p_device, REFGUID p_property, LPCDIPROPHEADER p_header)
{
	if (p_device == NULL || p_header == NULL) {
		return DIERR_INVALIDPARAM;
	}
	// Properties are small numbers in GUID clothing (MAKEDIPROP).
	if (&p_property == &DIPROP_RANGE) {
		if (p_device->m_kind != HOST_SDL_PAD) {
			return DIERR_UNSUPPORTED; // relative mouse axes have no range
		}
		const DIPROPRANGE* range = (const DIPROPRANGE*) p_header;
		if (p_header->dwSize != sizeof(DIPROPRANGE) || range->lMin >= range->lMax) {
			return DIERR_INVALIDPARAM;
		}
		LegoS32 first = 0;
		LegoS32 last = HOST_PAD_DI_AXES - 1;
		if (p_header->dwHow == DIPH_BYOFFSET) {
			if (p_header->dwObj % sizeof(LONG) != 0 || p_header->dwObj / sizeof(LONG) >= HOST_PAD_DI_AXES) {
				return DIERR_OBJECTNOTFOUND;
			}
			first = last = (LegoS32) (p_header->dwObj / sizeof(LONG));
		}
		else if (p_header->dwHow != DIPH_DEVICE) {
			return DIERR_UNSUPPORTED;
		}
		HostSdlLock();
		for (LegoS32 axis = first; axis <= last; ++axis) {
			p_device->m_ranges.m_min[axis] = range->lMin;
			p_device->m_ranges.m_max[axis] = range->lMax;
		}
		HostSdlUnlock();
		return DI_OK;
	}
	if (&p_property == &DIPROP_AUTOCENTER || &p_property == &DIPROP_DEADZONE) {
		// A pad has no centring spring; the sticks have their own dead zone.
		return p_device->m_kind == HOST_SDL_PAD ? DI_OK : DIERR_UNSUPPORTED;
	}
	return DIERR_UNSUPPORTED;
}

HRESULT HostInputDeviceAcquire(HostInputDevice* p_device)
{
	if (p_device == NULL || p_device->m_dataSize == 0) {
		return DIERR_INVALIDPARAM;
	}
	HRESULT result = DI_OK;
	HostSdlLock();
	if ((p_device->m_cooperativeLevel & DISCL_FOREGROUND) && !s_hasFocus) {
		result = DIERR_OTHERAPPHASPRIO;
	}
	else if (p_device->m_kind == HOST_SDL_PAD && s_pads[p_device->m_pad].m_controller == NULL) {
		result = DIERR_INPUTLOST;
	}
	else if (p_device->m_acquired) {
		result = DI_NOEFFECT;
	}
	else {
		p_device->m_acquired = TRUE;
		if (p_device->m_kind == HOST_SDL_MOUSE) {
			// Movement counts from the acquisition.
			s_mouseX = 0;
			s_mouseY = 0;
			s_mouseWheel = 0;
		}
	}
	HostSdlUnlock();
	return result;
}

HRESULT HostInputDeviceUnacquire(HostInputDevice* p_device)
{
	if (p_device == NULL) {
		return DIERR_INVALIDPARAM;
	}
	HostSdlLock();
	HRESULT result = p_device->m_acquired ? DI_OK : DI_NOEFFECT;
	p_device->m_acquired = FALSE;
	HostSdlUnlock();
	return result;
}

HRESULT HostInputDevicePoll(HostInputDevice* p_device)
{
	if (p_device == NULL) {
		return DIERR_INVALIDPARAM;
	}
	// Event driven: nothing to poll (DirectInput says the same of devices
	// that are not polled).
	return p_device->m_acquired ? DI_NOEFFECT : DIERR_NOTACQUIRED;
}

HRESULT HostInputDeviceGetState(HostInputDevice* p_device, DWORD p_size, LPVOID p_state)
{
	if (p_device == NULL || p_state == NULL || p_device->m_dataSize == 0 || p_size != p_device->m_dataSize) {
		return DIERR_INVALIDPARAM;
	}
	HRESULT result = DI_OK;
	HostSdlLock();
	if (!p_device->m_acquired) {
		result = DIERR_NOTACQUIRED;
	}
	else {
		switch (p_device->m_kind) {
		case HOST_SDL_KEYBOARD:
			memcpy(p_state, s_keys, sizeof(s_keys));
			break;
		case HOST_SDL_MOUSE: {
			DIMOUSESTATE* mouse = (DIMOUSESTATE*) p_state;
			mouse->lX = s_mouseX;
			mouse->lY = s_mouseY;
			mouse->lZ = s_mouseWheel;
			memcpy(mouse->rgbButtons, s_mouseButtons, sizeof(mouse->rgbButtons));
			s_mouseX = 0;
			s_mouseY = 0;
			s_mouseWheel = 0;
			break;
		}
		case HOST_SDL_PAD: {
			const HostSdlPad* pad = &s_pads[p_device->m_pad];
			if (pad->m_controller == NULL) {
				p_device->m_acquired = FALSE;
				result = DIERR_INPUTLOST;
			}
			else {
				HostInputFillJoystickState(&pad->m_state, &p_device->m_ranges, (DIJOYSTATE*) p_state);
			}
			break;
		}
		}
	}
	HostSdlUnlock();
	return result;
}

static LegoBool32 HostSdlHasForceFeedback(const HostInputDevice* p_device)
{
	return p_device != NULL && p_device->m_kind == HOST_SDL_PAD && s_pads[p_device->m_pad].m_canRumble;
}

HRESULT HostInputDeviceGetForceFeedbackState(HostInputDevice* p_device, LPDWORD p_state)
{
	if (p_device == NULL || p_state == NULL) {
		return DIERR_INVALIDPARAM;
	}
	HostSdlLock();
	HRESULT result = DI_OK;
	if (!HostSdlHasForceFeedback(p_device)) {
		result = DIERR_UNSUPPORTED;
	}
	else {
		DWORD state = DIGFFS_POWERON | DIGFFS_ACTUATORSON;
		LegoBool32 playing = FALSE;
		for (HostInputEffect* effect = p_device->m_effects; effect != NULL; effect = effect->m_next) {
			playing = playing || effect->m_playing;
		}
		if (p_device->m_effects == NULL) {
			state |= DIGFFS_EMPTY;
		}
		if (!playing) {
			state |= DIGFFS_STOPPED;
		}
		if (p_device->m_actuatorsOff) {
			state = (state & ~DIGFFS_ACTUATORSON) | DIGFFS_ACTUATORSOFF;
		}
		*p_state = state;
	}
	HostSdlUnlock();
	return result;
}

HRESULT HostInputDeviceSendForceFeedbackCommand(HostInputDevice* p_device, DWORD p_command)
{
	if (p_device == NULL) {
		return DIERR_INVALIDPARAM;
	}
	HostSdlLock();
	HRESULT result = DI_OK;
	if (!HostSdlHasForceFeedback(p_device)) {
		result = DIERR_UNSUPPORTED;
	}
	else {
		if (p_command & (DISFFC_RESET | DISFFC_STOPALL)) {
			for (HostInputEffect* effect = p_device->m_effects; effect != NULL; effect = effect->m_next) {
				effect->m_playing = FALSE;
			}
		}
		if (p_command & DISFFC_SETACTUATORSOFF) {
			p_device->m_actuatorsOff = TRUE;
		}
		if (p_command & (DISFFC_SETACTUATORSON | DISFFC_RESET)) {
			p_device->m_actuatorsOff = FALSE;
		}
		HostSdlUpdateRumble(p_device);
	}
	HostSdlUnlock();
	return result;
}

void HostInputDeviceRelease(HostInputDevice* p_device)
{
	if (p_device == NULL) {
		return;
	}
	HostSdlLock();
	for (HostInputEffect* effect = p_device->m_effects; effect != NULL; effect = effect->m_next) {
		effect->m_playing = FALSE;
	}
	HostSdlUpdateRumble(p_device);
	for (HostInputEffect* effect = p_device->m_effects; effect != NULL; effect = effect->m_next) {
		effect->m_device = NULL;
	}
	HostInputDevice** link = &s_devices;
	while (*link != NULL && *link != p_device) {
		link = &(*link)->m_next;
	}
	if (*link == p_device) {
		*link = p_device->m_next;
	}
	HostSdlUnlock();
	free(p_device);
}

// Effects.

// Takes the parts of a description that p_flags names. Lock held.
static HRESULT HostSdlApplyEffect(HostInputEffect* p_effect, LPCDIEFFECT p_description, DWORD p_flags)
{
	if (p_flags & DIEP_DURATION) {
		p_effect->m_duration = p_description->dwDuration;
	}
	if (p_flags & DIEP_GAIN) {
		p_effect->m_gain = p_description->dwGain > DI_FFNOMINALMAX ? DI_FFNOMINALMAX : p_description->dwGain;
	}
	if (p_flags & DIEP_TYPESPECIFICPARAMS) {
		const void* parameters = p_description->lpvTypeSpecificParams;
		switch (p_effect->m_kind) {
		case HOST_SDL_EFFECT_CONSTANT:
			if (parameters == NULL || p_description->cbTypeSpecificParams < sizeof(DICONSTANTFORCE)) {
				return DIERR_INVALIDPARAM;
			}
			else {
				LONG magnitude = ((const DICONSTANTFORCE*) parameters)->lMagnitude;
				p_effect->m_magnitude = (DWORD) (magnitude < 0 ? -magnitude : magnitude);
			}
			break;
		case HOST_SDL_EFFECT_PERIODIC:
			if (parameters == NULL || p_description->cbTypeSpecificParams < sizeof(DIPERIODIC)) {
				return DIERR_INVALIDPARAM;
			}
			p_effect->m_magnitude = ((const DIPERIODIC*) parameters)->dwMagnitude;
			break;
		case HOST_SDL_EFFECT_CONDITION:
			break;
		}
		if (p_effect->m_magnitude > DI_FFNOMINALMAX) {
			p_effect->m_magnitude = DI_FFNOMINALMAX;
		}
	}
	if (p_flags & DIEP_START) {
		p_effect->m_playing = TRUE;
		p_effect->m_startedAt = SDL_GetTicks();
	}
	return DI_OK;
}

HRESULT HostInputDeviceCreateEffect(
	HostInputDevice* p_device,
	REFGUID p_type,
	LPCDIEFFECT p_description,
	HostInputEffect** p_effect
)
{
	*p_effect = NULL;
	HostSdlLock();
	LegoBool32 forceFeedback = HostSdlHasForceFeedback(p_device);
	HostSdlUnlock();
	if (!forceFeedback) {
		return DIERR_UNSUPPORTED;
	}
	HostSdlEffectKind kind;
	if (IsEqualGUID(p_type, GUID_ConstantForce)) {
		kind = HOST_SDL_EFFECT_CONSTANT;
	}
	else if (IsEqualGUID(p_type, GUID_Sine) || IsEqualGUID(p_type, GUID_Square)) {
		kind = HOST_SDL_EFFECT_PERIODIC;
	}
	else if (IsEqualGUID(p_type, GUID_Spring) || IsEqualGUID(p_type, GUID_Friction)) {
		kind = HOST_SDL_EFFECT_CONDITION;
	}
	else {
		return DIERR_DEVICENOTREG;
	}
	HostInputEffect* effect = (HostInputEffect*) calloc(1, sizeof(HostInputEffect));
	if (effect == NULL) {
		return DIERR_OUTOFMEMORY;
	}
	effect->m_device = p_device;
	effect->m_kind = kind;
	effect->m_gain = DI_FFNOMINALMAX;
	effect->m_duration = INFINITE;
	HostSdlLock();
	HRESULT result = DI_OK;
	if (p_description != NULL) {
		result = HostSdlApplyEffect(effect, p_description, DIEP_DURATION | DIEP_GAIN | DIEP_TYPESPECIFICPARAMS);
	}
	if (result == DI_OK) {
		effect->m_next = p_device->m_effects;
		p_device->m_effects = effect;
	}
	HostSdlUnlock();
	if (result != DI_OK) {
		free(effect);
		return result;
	}
	*p_effect = effect;
	return DI_OK;
}

HRESULT HostInputEffectSetParameters(HostInputEffect* p_effect, LPCDIEFFECT p_description, DWORD p_flags)
{
	if (p_effect == NULL || p_description == NULL) {
		return DIERR_INVALIDPARAM;
	}
	HostSdlLock();
	HRESULT result = DIERR_INPUTLOST;
	if (p_effect->m_device != NULL) {
		result = HostSdlApplyEffect(p_effect, p_description, p_flags);
		HostSdlUpdateRumble(p_effect->m_device);
	}
	HostSdlUnlock();
	return result;
}

HRESULT HostInputEffectStop(HostInputEffect* p_effect)
{
	if (p_effect == NULL) {
		return DIERR_INVALIDPARAM;
	}
	HostSdlLock();
	p_effect->m_playing = FALSE;
	HostSdlUpdateRumble(p_effect->m_device);
	HostSdlUnlock();
	return DI_OK;
}

HRESULT HostInputEffectUnload(HostInputEffect* p_effect)
{
	return HostInputEffectStop(p_effect);
}

void HostInputEffectRelease(HostInputEffect* p_effect)
{
	if (p_effect == NULL) {
		return;
	}
	HostSdlLock();
	p_effect->m_playing = FALSE;
	HostInputDevice* device = p_effect->m_device;
	if (device != NULL) {
		HostInputEffect** link = &device->m_effects;
		while (*link != NULL && *link != p_effect) {
			link = &(*link)->m_next;
		}
		if (*link == p_effect) {
			*link = p_effect->m_next;
		}
		HostSdlUpdateRumble(device);
	}
	HostSdlUnlock();
	free(p_effect);
}

#endif // LR2_HOST_SDL

#endif // LR2_PLATFORM_LAYER
