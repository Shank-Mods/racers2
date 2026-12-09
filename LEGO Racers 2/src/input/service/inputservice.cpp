#include "core/runtime/startup.h"
#include "input/devices/inputformats.h"
#include "input/devices/inputjoystick.h"
#include "input/devices/inputkeyboard.h"
#include "input/devices/inputmouse.h"
#include "input/service/inputdeviceservice.h"
#include "input/service/inputdispatch.h"
#include "input/service/inputsetup.h"
#include "memory/memoryheap.h"
#include "platform/window/nativewindow.h"

#if LR2_PLATFORM_LAYER
#include "platform/host/hostapp.h"
#endif

#include <new.h>

LegoBool32 __fastcall InvokeInputServicePoll(InputDeviceService* p_service, void*, LegoU32 p_state)
{
	return p_service->PollDevices(p_state);
}
LegoBool32 __fastcall InvokeInputServiceInitialize(InputDeviceService* p_service, void*)
{
	return p_service->Initialize();
}
void __fastcall InvokeInputServiceShutdown(InputDeviceService* p_service, void*)
{
	p_service->Shutdown();
}
void __fastcall InvokeInputServiceRefresh(InputDeviceService* p_service, void*)
{
	p_service->RefreshDevices();
}
InputDeviceRecord* __fastcall InvokeInputServiceFind(
	InputDeviceService* p_service,
	void*,
	LegoU32 p_index,
	LegoU32 p_type
)
{
	return p_service->FindDeviceByType(p_index, p_type);
}

// These five bridges preserve the observed game ABI.
// GLOBAL: LEGORACERS2 0x00535914
const InputServiceDispatch g_inputServiceDispatch = {
	InvokeInputServicePoll,
	InvokeInputServiceInitialize,
	InvokeInputServiceShutdown,
	InvokeInputServiceRefresh,
	InvokeInputServiceFind,
};

// GLOBAL: LEGORACERS2 0x00653080
InputDeviceService g_inputDeviceService;

// GLOBAL: LEGORACERS2 0x00549e80
InputDeviceService* g_inputService = &g_inputDeviceService;

// Inline: retail's start-up routine for g_inputDeviceService (0x004aece0)
// writes only these three fields.
inline InputDeviceService::InputDeviceService()
{
	m_vtable = &g_inputServiceDispatch;
	m_directInput = NULL;
	m_deviceCount = 0;
}

// These constructors are inlined in retail 0x004aed30. Device pointers,
// capability blocks, names and input state remain uninitialized until the
// corresponding DirectInput setup/read, as in the original allocation path.
inline MouseInputDevice::MouseInputDevice()
{
	m_isAvailable = FALSE;
	m_vtable = &g_mouseInputDispatch;
	m_deviceType = 2;
}

inline KeyboardInputDevice::KeyboardInputDevice()
{
	m_isAvailable = FALSE;
	m_vtable = &g_keyboardInputDispatch;
	m_deviceType = 1;
}

// STUB: LEGORACERS2 0x004aed30
LegoBool32 InputDeviceService::Initialize()
{
#if LR2_PLATFORM_LAYER
	HostSetActiveWindow(g_mainWindow);
	g_lastDirectInputResult = HostInputCreate(g_hInstance, &m_directInput);
#else
	SetActiveWindow(g_mainWindow);
	g_lastDirectInputResult =
		DirectInput8Create(g_hInstance, DIRECTINPUT_VERSION, IID_IDirectInput8A, (void**) &m_directInput, NULL);
#endif
	if (g_lastDirectInputResult != DI_OK) {
		return FALSE;
	}

	void* storage = AllocateHeapMemory(sizeof(KeyboardInputDevice));
	m_firstDevice = storage ? new (storage) KeyboardInputDevice : NULL;
#if LR2_PLATFORM_LAYER
	InputDeviceHandle device;
	g_lastDirectInputResult = HostInputCreateDevice(m_directInput, GUID_SysKeyboard, &device);
	m_firstDevice->m_device = device;
	CheckDirectInputResult(device, g_lastDirectInputResult, "CreateDevice");
	g_lastDirectInputResult = HostInputDeviceSetCooperativeLevel(
		m_firstDevice->m_device,
		g_mainWindow,
		DISCL_FOREGROUND | DISCL_NONEXCLUSIVE
	);
	CheckDirectInputResult(device, g_lastDirectInputResult, "IDirectInputDevice8_SetCooperativeLevel");
	g_lastDirectInputResult = HostInputDeviceSetDataFormat(m_firstDevice->m_device, &c_dfDIKeyboard);
	CheckDirectInputResult(device, g_lastDirectInputResult, "IDirectInputDevice8_SetDataFormat");
	RegisterDevice(m_firstDevice);

	storage = AllocateHeapMemory(sizeof(MouseInputDevice));
	m_secondDevice = storage ? new (storage) MouseInputDevice : NULL;
	g_lastDirectInputResult = HostInputCreateDevice(m_directInput, GUID_SysMouse, &device);
	m_secondDevice->m_device = device;
	CheckDirectInputResult(device, g_lastDirectInputResult, "SetDeviceObject");
	g_lastDirectInputResult = HostInputDeviceSetCooperativeLevel(
		m_secondDevice->m_device,
		g_mainWindow,
		DISCL_FOREGROUND | DISCL_NONEXCLUSIVE
	);
	CheckDirectInputResult(device, g_lastDirectInputResult, "IDirectInputDevice8_SetCooperativeLevel");
	g_lastDirectInputResult = HostInputDeviceSetDataFormat(m_secondDevice->m_device, &g_mouseInputDataFormat);
	CheckDirectInputResult(device, g_lastDirectInputResult, "IDirectInputDevice8_SetDataFormat");
	RegisterDevice(m_secondDevice);
	g_lastDirectInputResult =
		HostInputDeviceEnumObjects(m_secondDevice->m_device, EnumerateMouseAxisObject, m_secondDevice, DIDFT_ALL);
	CheckDirectInputResult(device, g_lastDirectInputResult, "IDirectInputDevice8_EnumObjects");

	g_lastDirectInputResult =
		HostInputEnumDevices(m_directInput, DI8DEVCLASS_GAMECTRL, EnumerateJoystickDevice, NULL, DIEDFL_ATTACHEDONLY);
	CheckDirectInputResult(device, g_lastDirectInputResult, "IDirectInput_EnumDevices");
#else
	LPDIRECTINPUTDEVICE8A device;
	g_lastDirectInputResult = m_directInput->CreateDevice(GUID_SysKeyboard, &device, NULL);
	m_firstDevice->m_device = device;
	CheckDirectInputResult(device, g_lastDirectInputResult, "CreateDevice");
	g_lastDirectInputResult =
		m_firstDevice->m_device->SetCooperativeLevel(g_mainWindow, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
	CheckDirectInputResult(device, g_lastDirectInputResult, "IDirectInputDevice8_SetCooperativeLevel");
	g_lastDirectInputResult = m_firstDevice->m_device->SetDataFormat(&c_dfDIKeyboard);
	CheckDirectInputResult(device, g_lastDirectInputResult, "IDirectInputDevice8_SetDataFormat");
	RegisterDevice(m_firstDevice);

	storage = AllocateHeapMemory(sizeof(MouseInputDevice));
	m_secondDevice = storage ? new (storage) MouseInputDevice : NULL;
	g_lastDirectInputResult = m_directInput->CreateDevice(GUID_SysMouse, &device, NULL);
	m_secondDevice->m_device = device;
	CheckDirectInputResult(device, g_lastDirectInputResult, "SetDeviceObject");
	g_lastDirectInputResult =
		m_secondDevice->m_device->SetCooperativeLevel(g_mainWindow, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
	CheckDirectInputResult(device, g_lastDirectInputResult, "IDirectInputDevice8_SetCooperativeLevel");
	g_lastDirectInputResult = m_secondDevice->m_device->SetDataFormat(&g_mouseInputDataFormat);
	CheckDirectInputResult(device, g_lastDirectInputResult, "IDirectInputDevice8_SetDataFormat");
	RegisterDevice(m_secondDevice);
	g_lastDirectInputResult =
		m_secondDevice->m_device->EnumObjects(EnumerateMouseAxisObject, m_secondDevice, DIDFT_ALL);
	CheckDirectInputResult(device, g_lastDirectInputResult, "IDirectInputDevice8_EnumObjects");

	g_lastDirectInputResult =
		m_directInput->EnumDevices(DI8DEVCLASS_GAMECTRL, EnumerateJoystickDevice, NULL, DIEDFL_ATTACHEDONLY);
	CheckDirectInputResult(device, g_lastDirectInputResult, "IDirectInput_EnumDevices");
#endif
	m_firstDevice->m_isAvailable = TRUE;
	m_secondDevice->m_isAvailable = TRUE;
	LegoU32 index = 0;
	InputDeviceRecord* record =
		DecompThiscallTable(g_inputService->m_vtable, &InputServiceDispatch::findDevice, g_inputService, index, 3);
	while (record != NULL) {
		record->m_isAvailable = TRUE;
		record = DecompThiscallTable(
			g_inputService->m_vtable,
			&InputServiceDispatch::findDevice,
			g_inputService,
			++index,
			3
		);
	}

	AcquireAvailableDevices();
	return TRUE;
}
