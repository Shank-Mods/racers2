#ifndef LR2_HOSTINPUT_H
#define LR2_HOSTINPUT_H

// Host layer: input devices and force feedback (docs/platform-layer.md,
// stage 3). Replaces the DirectInput 8 calls under InputDeviceService and
// the keyboard, mouse and joystick device records (input/).
//
// The interface is DirectInput 8's own subset, as plain functions on opaque
// handles: the game's device records, its force-feedback descriptions and
// its result checks keep DirectInput's records, flags and HRESULTs
// (platform/host/hostinputtypes.h), so every call site is a one-for-one
// translation of retail's call and behaves the same.
//
//   HostInput        the DirectInput object (IDirectInput8A)
//   HostInputDevice  a device (IDirectInputDevice8A): the keyboard
//                    (GUID_SysKeyboard, 256 DIK bytes), the mouse
//                    (GUID_SysMouse, DIMOUSESTATE, relative axes) or a game
//                    controller (enumerated, DIJOYSTATE)
//   HostInputEffect  a force-feedback effect (IDirectInputEffect)
//
// Backends:
//   hostinputdinput.cpp  Windows (not SDL): DirectInput 8 itself, retail's
//                        calls with retail's arguments, so the portable
//                        Windows build reads devices as the matching one
//                        and the fork's /inputscript hook (merged into the
//                        keyboard state by the keyboard-read bridge) works
//                        unchanged.
//   hostinputsdl.cpp     LR2_HOST_SDL: keyboard from SDL scancodes mapped to
//                        DIK codes, the mouse, SDL game controllers as
//                        DIJOYSTATE devices, rumble for the force-feedback
//                        effects, hot-plug (docs/platform-layer.md lists the
//                        mapping).
// Backend-neutral helpers (hostinputcommon.cpp): the USB/SDL scancode to
// DIK table and the controller-to-DIJOYSTATE mapping, shared with future
// backends (the Wii: WPAD/PAD).

#include "platform/host/hostconfig.h"
#include "platform/host/hostinputtypes.h"
#include "platform/host/hostwintypes.h"

typedef struct HostInput HostInput;
typedef struct HostInputDevice HostInputDevice;
typedef struct HostInputEffect HostInputEffect;

// The DirectInput object (DirectInput8Create with DIRECTINPUT_VERSION and
// IID_IDirectInput8A). *p_input is NULL on failure.
HRESULT HostInputCreate(HINSTANCE p_instance, HostInput** p_input);
void HostInputRelease(HostInput* p_input);
// GUID_SysKeyboard, GUID_SysMouse or an enumerated device's guidInstance.
HRESULT HostInputCreateDevice(HostInput* p_input, REFGUID p_guid, HostInputDevice** p_device);
// Calls p_callback for each device of a class (DI8DEVCLASS_*) until it
// returns DIENUM_STOP; p_flags DIEDFL_*.
HRESULT HostInputEnumDevices(
	HostInput* p_input,
	DWORD p_deviceClass,
	LPDIENUMDEVICESCALLBACKA p_callback,
	LPVOID p_user,
	DWORD p_flags
);

// Devices.
HRESULT HostInputDeviceSetCooperativeLevel(HostInputDevice* p_device, HWND p_window, DWORD p_flags);
HRESULT HostInputDeviceSetDataFormat(HostInputDevice* p_device, LPCDIDATAFORMAT p_format);
// Calls p_callback for each object (axis, button...) of the kinds in
// p_flags (DIDFT_*), until it returns DIENUM_STOP.
HRESULT HostInputDeviceEnumObjects(
	HostInputDevice* p_device,
	LPDIENUMDEVICEOBJECTSCALLBACKA p_callback,
	LPVOID p_user,
	DWORD p_flags
);
HRESULT HostInputDeviceGetCapabilities(HostInputDevice* p_device, LPDIDEVCAPS p_capabilities);
HRESULT HostInputDeviceGetDeviceInfo(HostInputDevice* p_device, LPDIDEVICEINSTANCEA p_info);
HRESULT HostInputDeviceSetProperty(HostInputDevice* p_device, REFGUID p_property, LPCDIPROPHEADER p_header);
HRESULT HostInputDeviceAcquire(HostInputDevice* p_device);
HRESULT HostInputDeviceUnacquire(HostInputDevice* p_device);
HRESULT HostInputDevicePoll(HostInputDevice* p_device);
// The device's state in its data format (relative mouse axes: movement since
// the last read).
HRESULT HostInputDeviceGetState(HostInputDevice* p_device, DWORD p_size, LPVOID p_state);
HRESULT HostInputDeviceGetForceFeedbackState(HostInputDevice* p_device, LPDWORD p_state);
HRESULT HostInputDeviceSendForceFeedbackCommand(HostInputDevice* p_device, DWORD p_command);
void HostInputDeviceRelease(HostInputDevice* p_device);

// Force-feedback effects (GUID_ConstantForce, GUID_Sine, GUID_Square,
// GUID_Spring, GUID_Friction). *p_effect is NULL on failure.
HRESULT HostInputDeviceCreateEffect(
	HostInputDevice* p_device,
	REFGUID p_type,
	LPCDIEFFECT p_description,
	HostInputEffect** p_effect
);
// p_flags DIEP_*: which parts of the description to take; DIEP_START starts
// the effect.
HRESULT HostInputEffectSetParameters(HostInputEffect* p_effect, LPCDIEFFECT p_description, DWORD p_flags);
HRESULT HostInputEffectStop(HostInputEffect* p_effect);
HRESULT HostInputEffectUnload(HostInputEffect* p_effect);
void HostInputEffectRelease(HostInputEffect* p_effect);

// Backend-neutral helpers (hostinputcommon.cpp).

// A USB HID keyboard usage (the same numbers as SDL2's SDL_Scancode) to a
// DirectInput key code (DIK_*); 0 for keys DirectInput has no code for.
LegoU8 HostInputUsbKeyToDik(LegoU32 p_usage);

// A game controller in a fixed layout (SDL2's game controller, an Xbox
// pad): what a backend reads, before it is turned into DIJOYSTATE.
enum HostPadAxis {
	HOST_PAD_AXIS_LEFT_X,        // -32768 (left) .. 32767
	HOST_PAD_AXIS_LEFT_Y,        // -32768 (up) .. 32767
	HOST_PAD_AXIS_RIGHT_X,       // -32768 .. 32767
	HOST_PAD_AXIS_RIGHT_Y,       // -32768 .. 32767
	HOST_PAD_AXIS_TRIGGER_LEFT,  // 0 .. 32767
	HOST_PAD_AXIS_TRIGGER_RIGHT, // 0 .. 32767
	HOST_PAD_AXIS_COUNT
};
enum HostPadButton {
	HOST_PAD_BUTTON_A,
	HOST_PAD_BUTTON_B,
	HOST_PAD_BUTTON_X,
	HOST_PAD_BUTTON_Y,
	HOST_PAD_BUTTON_LEFT_SHOULDER,
	HOST_PAD_BUTTON_RIGHT_SHOULDER,
	HOST_PAD_BUTTON_BACK,
	HOST_PAD_BUTTON_START,
	HOST_PAD_BUTTON_LEFT_STICK,
	HOST_PAD_BUTTON_RIGHT_STICK,
	HOST_PAD_BUTTON_DPAD_UP,
	HOST_PAD_BUTTON_DPAD_DOWN,
	HOST_PAD_BUTTON_DPAD_LEFT,
	HOST_PAD_BUTTON_DPAD_RIGHT,
	HOST_PAD_BUTTON_COUNT
};
struct HostPadState {
	LegoS32 m_axes[HOST_PAD_AXIS_COUNT];
	LegoU32 m_buttons; // bit (1 << HostPadButton)
};

// DIJOYSTATE's axes as a controller device reports them (EnumObjects,
// SetProperty by offset): lX, lY, lZ (the two triggers on one axis, as
// Windows' driver for Xbox pads does), lRx, lRy. lRz and the sliders stay
// at rest.
#define HOST_PAD_DI_AXES 5
// Buttons reported (rgbButtons 0..13; the D-pad is both POV 0 and buttons
// 10..13, because the game binds buttons and axes but never reads the POV).
#define HOST_PAD_DI_BUTTONS HOST_PAD_BUTTON_COUNT

// A DIPROP_RANGE per axis offset (lX = 0 ... lRz = 5): what the game set,
// DirectInput's default 0..65535 otherwise.
struct HostPadRanges {
	LegoS32 m_min[6];
	LegoS32 m_max[6];
};
void HostInputResetPadRanges(HostPadRanges* p_ranges);
// Fills a DIJOYSTATE from a controller's state.
void HostInputFillJoystickState(const HostPadState* p_pad, const HostPadRanges* p_ranges, DIJOYSTATE* p_state);

#endif // LR2_HOSTINPUT_H
