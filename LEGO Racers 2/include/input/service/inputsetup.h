#ifndef LR2_INPUTSETUP_H
#define LR2_INPUTSETUP_H

#include "input/devices/inputhandles.h"
#include "types.h"

LegoBool32 CheckDirectInputResult(InputDeviceHandle p_device, HRESULT p_result, const LegoChar* p_ignoredMessage);
BOOL CALLBACK EnumerateMouseAxisObject(LPCDIDEVICEOBJECTINSTANCEA p_object, LPVOID p_context);

#endif // LR2_INPUTSETUP_H
