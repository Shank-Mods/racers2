#include "input/service/inputdeviceservice.h"
#include "memory/memoryheap.h"

// STUB: LEGORACERS2 0x004af000
LegoBool32 InputDeviceService::PollDevices(LegoU32 p_inputState)
{
	for (LegoS32 i = 0; i < (LegoS32) m_deviceCount; i++) {
		InputDeviceRecord* device = m_devices[i];
		if (DecompThiscall(&device->m_vtable->isActive, device)) {
			device = m_devices[i];
			DecompThiscallVoid(&device->m_vtable->performAction, device, p_inputState);
		}
	}
	return TRUE;
}

// FUNCTION: LEGORACERS2 0x004af050
void InputDeviceService::Shutdown()
{
	for (LegoU32 i = 0; i < m_deviceCount; i++) {
		InputDeviceRecord* device = m_devices[i];
		DecompThiscallVoid(&device->m_vtable->cleanup, device);
		FreeHeapMemory(m_devices[i]);
	}
#if LR2_PLATFORM_LAYER
	HostInputRelease(m_directInput);
#else
	m_directInput->Release();
#endif
}

// FUNCTION: LEGORACERS2 0x004af170
void InputDeviceService::RefreshDevices()
{
	for (LegoU32 i = 0; i < m_deviceCount; i++) {
		InputDeviceRecord* device = m_devices[i];
		if (device->m_isAvailable) {
			DecompThiscall(&device->m_vtable->readState, device, 1);
		}
	}
}
