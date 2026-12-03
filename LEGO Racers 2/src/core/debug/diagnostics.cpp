#include "core/debug/diagnostics.h"

#include "core/application/application.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#if LR2_PLATFORM_LAYER
// Portable builds: the message box through the host layer
// (docs/platform-layer.md, stage 2).
#include "platform/host/hostapp.h"
#else
#include <windows.h>
#endif

// GLOBAL: LEGORACERS2 0x006843b0
LegoBool32 g_diagnosticDialogAccepted = FALSE;

// STUB: LEGORACERS2 0x004ab2a0
void ReportFatalError(const LegoChar* p_format, ...)
{
	LegoChar message[256];
	va_list arguments;
	va_start(arguments, p_format);
	vsprintf(message, p_format, arguments);
	va_end(arguments);
	if (strlen(message) > sizeof(message)) {
		ReportFatalError("TempString too small in Fatal()");
	}
	// Retail's DBUG-file logging is disabled by the shipped storage mode (3).
	ShowDiagnosticDialog(message);
	DebugBreak();
}

// STUB: LEGORACERS2 0x004ab3b0
void PrintDiagnostic(const LegoChar* p_format, ...)
{
	LegoChar message[256];
	va_list arguments;
	va_start(arguments, p_format);
	vsprintf(message, p_format, arguments);
	va_end(arguments);
	if (strlen(message) > sizeof(message)) {
		ReportFatalError("TempString too small in MyPrintf()");
	}
	GetApplication()->NotifyDiagnostic(message);
}

// FUNCTION: LEGORACERS2 0x004e7b50
LegoBool32 ShowDiagnosticDialog(const LegoChar* p_message)
{
#if LR2_PLATFORM_LAYER
	LegoBool32 accepted = HostShowMessageBox(p_message, "Error", 0x11041) == IDOK;
#else
	LegoBool32 accepted = MessageBox(NULL, p_message, "Error", 0x11041) == IDOK;
#endif
	g_diagnosticDialogAccepted = accepted;
	return accepted;
}
