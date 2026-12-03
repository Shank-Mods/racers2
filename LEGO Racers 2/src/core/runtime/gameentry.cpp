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

#include <objbase.h>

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
	wsprintf(name, "Saracen II %lu", GetCurrentProcessId());
	return name;
}

// STUB: LEGORACERS2 0x004c3040
int WINAPI RunGameInstance(HINSTANCE p_instance, HINSTANCE p_previous, LPSTR p_commandLine, int p_showCommand)
{
	// Retail names the mutex "Saracen II"; fork test option "/allowmultiple", see above.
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
		SetCurrentDirectory("..\\");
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

	GetAsyncKeyState(VK_F10);
	MSG message;
	PeekMessage(&message, NULL, 0, 0, PM_NOREMOVE);
	g_messageLoopActive = 1;
	while (message.message != WM_QUIT) {
		application = GetApplication();
		BOOL received;
		if (DecompThiscall(&application->m_vtable->m_pollMessages, application) == FALSE) {
			received = GetMessage(&message, NULL, 0, 0);
		}
		else {
			received = PeekMessage(&message, NULL, 0, 0, PM_REMOVE);
		}
		LegoBool32 update;
		if (received != FALSE) {
			application = GetApplication();
			if (DecompThiscall(&application->m_vtable->m_dispatchMessage, application, &message) != FALSE) {
				TranslateMessage(&message);
				DispatchMessage(&message);
			}
			application = GetApplication();
			update = DecompThiscall(&application->m_vtable->m_updateAfterMessage, application);
		}
		else {
			update = TRUE;
		}
		if (update != FALSE && g_messageLoopActive != 0) {
			if ((GetAsyncKeyState(VK_F10) & 1) != 0) {
				CaptureScreenshot();
			}
			AdvanceGameFrame();
		}
		if (g_deferredWindowDestruction == 1) {
			StopNativeGame();
			DestroyWindow(g_mainWindow);
			g_deferredWindowDestruction = 0;
		}
	}
	CoUninitialize();
	return (int) message.wParam;
}
