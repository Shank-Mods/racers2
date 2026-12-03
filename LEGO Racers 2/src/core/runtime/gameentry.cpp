#ifndef _WIN32_DCOM
#define _WIN32_DCOM
#endif

#include "core/runtime/gameentry.h"

#include "audio/service/audioservice.h"
#include "core/application/application.h"
#include "core/application/commandline.h"
#include "core/runtime/startup.h"
#include "memory/memoryheap.h"
#include "platform/system/platformservices.h"
#include "platform/window/gamewindow.h"
#include "platform/window/nativewindow.h"
#include "render/capture/screenshot.h"

#if LR2_PLATFORM_LAYER
// Portable builds: start-up, message loop and process services through the
// host layer (docs/platform-layer.md, stage 2).
#include "platform/host/hostapp.h"

#include <stdio.h>
#else
#include <objbase.h>
#endif

// The actual frame path must link before replacing the temporary entry point.
void AdvanceGameFrame(); // retail 0x004a3aa0
extern LegoBool32 g_heapInitializationSucceeded;

// Fork test option, not in retail: "/allowmultiple" lets a second copy of
// the game start while one is running (retail's "Saracen II" mutex sends it
// to the first window instead), e.g. to try "/network" host and join on one
// PC. The command line is not parsed yet at this point, so the raw text is
// searched. With the option each copy names its mutex after its process id,
// so none finds another's. Both copies share the same save and settings
// files. Without "/allowmultiple" nothing changes.
static const LegoChar* GetInstanceMutexName(LPSTR p_commandLine)
{
	static LegoChar name[32];
	if (p_commandLine == NULL || FUN_004b49e0(p_commandLine, (LegoChar*) "/allowmultiple") == NULL) {
		return "Saracen II";
	}
#if LR2_PLATFORM_LAYER
	sprintf(name, "Saracen II %lu", (unsigned long) HostGetProcessId());
#else
	wsprintf(name, "Saracen II %lu", GetCurrentProcessId());
#endif
	return name;
}

// STUB: LEGORACERS2 0x004c3040
int WINAPI RunGameInstance(HINSTANCE p_instance, HINSTANCE p_previous, LPSTR p_commandLine, int p_showCommand)
{
	// Retail names the mutex "Saracen II"; fork test option "/allowmultiple", see above.
#if LR2_PLATFORM_LAYER
	if (HostClaimSingleInstance(GetInstanceMutexName(p_commandLine)) == FALSE) {
		Application* application = GetApplication();
		const LegoChar* title = DecompThiscall(&application->m_vtable->m_title, application);
		HostActivateOtherInstance("Saracen II", title);
		return 0;
	}

	HostStartProcessServices();
#else
	HANDLE instanceMutex = CreateMutex(NULL, FALSE, GetInstanceMutexName(p_commandLine));
	if (instanceMutex == NULL || GetLastError() == ERROR_ALREADY_EXISTS) {
		Application* application = GetApplication();
		const LegoChar* title = DecompThiscall(&application->m_vtable->m_title, application);
		HWND previousWindow = FindWindow("Saracen II", title);
		if (previousWindow != NULL) {
			if (IsIconic(previousWindow)) {
				ShowWindow(previousWindow, SW_RESTORE);
			}
			SetForegroundWindow(previousWindow);
		}
		return 0;
	}

	SetUnhandledExceptionFilter(FUN_004c32b0);
	CoInitializeEx(NULL, 0);
#endif
	GetMemoryHeap();
	if (g_heapInitializationSucceeded == FALSE) {
		return 0;
	}
	Application* application = GetApplication();
	DecompThiscallVoid(&application->m_vtable->m_beforeStartup, application);
	if (FUN_004b4690(p_instance, GameWindowProc, p_commandLine) == FALSE) {
		return 0;
	}
	if (FUN_004b4a60("/backlevel") != FALSE) {
#if LR2_PLATFORM_LAYER
		HostSetCurrentDirectory("..\\");
#else
		SetCurrentDirectory("..\\");
#endif
	}
	if (InitializePlatformServices() == FALSE) {
		return 0;
	}
	application = GetApplication();
	DecompThiscallVoid(&application->m_vtable->m_afterStartup, application);
	GetAudioService(TRUE);
	if (FUN_004b4a60("/highqualitysound") == FALSE || FUN_004b4a60("/lowqualitysound") == FALSE) {
		if (FUN_004b4a60("/highqualitysound") != FALSE) {
			AudioService* audio = GetAudioService(TRUE);
			DecompThiscallVoid(&audio->m_vtable->m_setQuality, audio, 2);
		}
		else if (FUN_004b4a60("/lowqualitysound") != FALSE) {
			AudioService* audio = GetAudioService(TRUE);
			DecompThiscallVoid(&audio->m_vtable->m_setQuality, audio, 0);
		}
	}

#if LR2_PLATFORM_LAYER
	HostGetAsyncKeyState(VK_F10);
	MSG message;
	HostPeekMessage(&message, FALSE);
#else
	GetAsyncKeyState(VK_F10);
	MSG message;
	PeekMessage(&message, NULL, 0, 0, PM_NOREMOVE);
#endif
	g_messageLoopActive = 1;
	while (message.message != WM_QUIT) {
		application = GetApplication();
		BOOL received;
#if LR2_PLATFORM_LAYER
		if (DecompThiscall(&application->m_vtable->m_pollMessages, application) == FALSE) {
			received = HostWaitMessage(&message);
		}
		else {
			received = HostPeekMessage(&message, TRUE);
		}
#else
		if (DecompThiscall(&application->m_vtable->m_pollMessages, application) == FALSE) {
			received = GetMessage(&message, NULL, 0, 0);
		}
		else {
			received = PeekMessage(&message, NULL, 0, 0, PM_REMOVE);
		}
#endif
		LegoBool32 update;
		if (received != FALSE) {
			application = GetApplication();
			if (DecompThiscall(&application->m_vtable->m_dispatchMessage, application, &message) != FALSE) {
#if LR2_PLATFORM_LAYER
				HostDispatchMessage(&message);
#else
				TranslateMessage(&message);
				DispatchMessage(&message);
#endif
			}
			application = GetApplication();
			update = DecompThiscall(&application->m_vtable->m_updateAfterMessage, application);
		}
		else {
			update = TRUE;
		}
		if (update != FALSE && g_messageLoopActive != 0) {
#if LR2_PLATFORM_LAYER
			if ((HostGetAsyncKeyState(VK_F10) & 1) != 0) {
#else
			if ((GetAsyncKeyState(VK_F10) & 1) != 0) {
#endif
				CaptureScreenshot();
			}
			AdvanceGameFrame();
		}
		if (g_deferredWindowDestruction == 1) {
			StopNativeGame();
#if LR2_PLATFORM_LAYER
			HostDestroyWindow(g_mainWindow);
#else
			DestroyWindow(g_mainWindow);
#endif
			g_deferredWindowDestruction = 0;
		}
	}
#if LR2_PLATFORM_LAYER
	HostStopProcessServices();
#else
	CoUninitialize();
#endif
	return (int) message.wParam;
}
