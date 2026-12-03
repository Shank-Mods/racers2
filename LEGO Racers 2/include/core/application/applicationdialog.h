#ifndef LR2_APPLICATIONDIALOG_H
#define LR2_APPLICATIONDIALOG_H

#include "portable.h"

#if LR2_PLATFORM_LAYER
#include "platform/host/hostwintypes.h"
#else
#include <windows.h>
#endif

INT_PTR ShowApplicationSettingsDialog();
INT_PTR CALLBACK ApplicationSettingsDialogProc(HWND p_window, UINT p_message, WPARAM p_wParam, LPARAM p_lParam);

#endif // LR2_APPLICATIONDIALOG_H
