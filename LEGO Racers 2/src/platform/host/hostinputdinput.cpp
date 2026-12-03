// Host layer, Windows backend of the input interface (docs/platform-layer.md,
// stage 3; interface in platform/host/hostinput.h): DirectInput 8 itself.
// Each function is the DirectInput call that the retail-matching build makes
// directly (input/service, input/devices, input/feedback), with the same
// arguments; the handles are the COM interface pointers. Only compiled into
// portable builds (LR2_PLATFORM_LAYER) on Windows without SDL.
// The retail-matching build compiles this file to an empty object (no
// headers either, so no start-up code).
#include "portable.h"

#if LR2_PLATFORM_LAYER

#include "platform/host/hostinput.h"

#if LR2_HOST_WIN32 && !LR2_HOST_SDL

static LPDIRECTINPUT8A HostDirectInput(HostInput* p_input)
{
	return reinterpret_cast<LPDIRECTINPUT8A>(p_input);
}

static LPDIRECTINPUTDEVICE8A HostDirectInputDevice(HostInputDevice* p_device)
{
	return reinterpret_cast<LPDIRECTINPUTDEVICE8A>(p_device);
}

static LPDIRECTINPUTEFFECT HostDirectInputEffect(HostInputEffect* p_effect)
{
	return reinterpret_cast<LPDIRECTINPUTEFFECT>(p_effect);
}

HRESULT HostInputCreate(HINSTANCE p_instance, HostInput** p_input)
{
	LPDIRECTINPUT8A input = NULL;
	HRESULT result = DirectInput8Create(p_instance, DIRECTINPUT_VERSION, IID_IDirectInput8A, (void**) &input, NULL);
	*p_input = reinterpret_cast<HostInput*>(input);
	return result;
}

void HostInputRelease(HostInput* p_input)
{
	HostDirectInput(p_input)->Release();
}

HRESULT HostInputCreateDevice(HostInput* p_input, REFGUID p_guid, HostInputDevice** p_device)
{
	LPDIRECTINPUTDEVICE8A device;
	HRESULT result = HostDirectInput(p_input)->CreateDevice(p_guid, &device, NULL);
	// Retail stores the pointer whatever the result (DirectInput sets it to
	// NULL on failure).
	*p_device = reinterpret_cast<HostInputDevice*>(device);
	return result;
}

HRESULT HostInputEnumDevices(
	HostInput* p_input,
	DWORD p_deviceClass,
	LPDIENUMDEVICESCALLBACKA p_callback,
	LPVOID p_user,
	DWORD p_flags
)
{
	return HostDirectInput(p_input)->EnumDevices(p_deviceClass, p_callback, p_user, p_flags);
}

HRESULT HostInputDeviceSetCooperativeLevel(HostInputDevice* p_device, HWND p_window, DWORD p_flags)
{
	return HostDirectInputDevice(p_device)->SetCooperativeLevel(p_window, p_flags);
}

HRESULT HostInputDeviceSetDataFormat(HostInputDevice* p_device, LPCDIDATAFORMAT p_format)
{
	return HostDirectInputDevice(p_device)->SetDataFormat(p_format);
}

HRESULT HostInputDeviceEnumObjects(
	HostInputDevice* p_device,
	LPDIENUMDEVICEOBJECTSCALLBACKA p_callback,
	LPVOID p_user,
	DWORD p_flags
)
{
	return HostDirectInputDevice(p_device)->EnumObjects(p_callback, p_user, p_flags);
}

HRESULT HostInputDeviceGetCapabilities(HostInputDevice* p_device, LPDIDEVCAPS p_capabilities)
{
	return HostDirectInputDevice(p_device)->GetCapabilities(p_capabilities);
}

HRESULT HostInputDeviceGetDeviceInfo(HostInputDevice* p_device, LPDIDEVICEINSTANCEA p_info)
{
	return HostDirectInputDevice(p_device)->GetDeviceInfo(p_info);
}

HRESULT HostInputDeviceSetProperty(HostInputDevice* p_device, REFGUID p_property, LPCDIPROPHEADER p_header)
{
	return HostDirectInputDevice(p_device)->SetProperty(p_property, p_header);
}

HRESULT HostInputDeviceAcquire(HostInputDevice* p_device)
{
	return HostDirectInputDevice(p_device)->Acquire();
}

HRESULT HostInputDeviceUnacquire(HostInputDevice* p_device)
{
	return HostDirectInputDevice(p_device)->Unacquire();
}

HRESULT HostInputDevicePoll(HostInputDevice* p_device)
{
	return HostDirectInputDevice(p_device)->Poll();
}

HRESULT HostInputDeviceGetState(HostInputDevice* p_device, DWORD p_size, LPVOID p_state)
{
	return HostDirectInputDevice(p_device)->GetDeviceState(p_size, p_state);
}

HRESULT HostInputDeviceGetForceFeedbackState(HostInputDevice* p_device, LPDWORD p_state)
{
	return HostDirectInputDevice(p_device)->GetForceFeedbackState(p_state);
}

HRESULT HostInputDeviceSendForceFeedbackCommand(HostInputDevice* p_device, DWORD p_command)
{
	return HostDirectInputDevice(p_device)->SendForceFeedbackCommand(p_command);
}

void HostInputDeviceRelease(HostInputDevice* p_device)
{
	HostDirectInputDevice(p_device)->Release();
}

HRESULT HostInputDeviceCreateEffect(
	HostInputDevice* p_device,
	REFGUID p_type,
	LPCDIEFFECT p_description,
	HostInputEffect** p_effect
)
{
	LPDIRECTINPUTEFFECT effect = reinterpret_cast<LPDIRECTINPUTEFFECT>(*p_effect);
	HRESULT result = HostDirectInputDevice(p_device)->CreateEffect(p_type, p_description, &effect, NULL);
	*p_effect = reinterpret_cast<HostInputEffect*>(effect);
	return result;
}

HRESULT HostInputEffectSetParameters(HostInputEffect* p_effect, LPCDIEFFECT p_description, DWORD p_flags)
{
	return HostDirectInputEffect(p_effect)->SetParameters(p_description, p_flags);
}

HRESULT HostInputEffectStop(HostInputEffect* p_effect)
{
	return HostDirectInputEffect(p_effect)->Stop();
}

HRESULT HostInputEffectUnload(HostInputEffect* p_effect)
{
	return HostDirectInputEffect(p_effect)->Unload();
}

void HostInputEffectRelease(HostInputEffect* p_effect)
{
	HostDirectInputEffect(p_effect)->Release();
}

#endif // LR2_HOST_WIN32 && !LR2_HOST_SDL

#endif // LR2_PLATFORM_LAYER
