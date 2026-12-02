#include "audio/output/audioprovider.h"
#include "core/debug/diagnostics.h"

#include <stdarg.h>
#include <stdio.h>

// FUNCTION: LEGORACERS2 0x00503180
const LegoChar* __cdecl GetDirectSoundErrorText(HRESULT p_result)
{
	switch (p_result) {
	case (HRESULT) 0x80004002: // DSERR_NOINTERFACE
		return "The requested COM interface is not available.";
	case (HRESULT) 0x80004001: // DSERR_UNSUPPORTED
		return "The function called is not supported at this time.";
	case (HRESULT) 0x80004005: // DSERR_GENERIC
		return "An undetermined error occurred inside the DirectSound subsystem.";
	case (HRESULT) 0x80040110: // DSERR_NOAGGREGATION
		return "The object does not support aggregation.";
	case (HRESULT) 0x80070005: // DSERR_ACCESSDENIED
		return "Access is denied";
	case (HRESULT) 0x80070057: // DSERR_INVALIDPARAM
		return "An invalid parameter was passed to the returning function.";
	case (HRESULT) 0x8007000e: // DSERR_OUTOFMEMORY
		return "The DirectSound subsystem could not allocate sufficient memory to complete the caller's request.";
	case (HRESULT) 0x8878000a: // DSERR_ALLOCATED
		return "The request failed because resources, such as a priority level, were already in use by another "
			   "caller.";
	case (HRESULT) 0x8878001e: // DSERR_CONTROLUNAVAIL
		return "The control (volume, pan, and so forth) requested by the caller is not available.";
	case (HRESULT) 0x88780032: // DSERR_INVALIDCALL
		return "This function is not valid for the current state of this object.";
	case (HRESULT) 0x88780082: // DSERR_ALREADYINITIALIZED
		return "The object is already initialized.";
	case (HRESULT) 0x88780064: // DSERR_BADFORMAT
		return "The specified wave format is not supported.";
	case (HRESULT) 0x88780078: // DSERR_NODRIVER
		return "No sound driver is available for use.";
	case (HRESULT) 0x88780046: // DSERR_PRIOLEVELNEEDED
		return "The caller does not have the priority level required for the function to succeed.";
	case (HRESULT) 0x88780096: // DSERR_BUFFERLOST
		return "The buffer memory has been lost and must be restored.";
	case (HRESULT) 0x887800a0: // DSERR_OTHERAPPHASPRIO
		return "Another application has a higher priority level, preventing this call from succeeding";
	case (HRESULT) 0x887800aa: // DSERR_UNINITIALIZED
		return "The IDirectSound::Initialize method has not been called or has not been called successfully "
			   "before other methods were called.";
	case DS_OK:
		return "The request completed successfully.";
	case (HRESULT) 0x0878000a: // DS_NO_VIRTUALIZATION
		return "The function completed successfully, but we had to substitute the 3D algorithm";
	default:
		return "Unknown DirectSound error";
	}
}

// Prints "<message>:0x<code>:<DirectSound description>" to the debug output.
// FUNCTION: LEGORACERS2 0x005032f0
void __cdecl ReportDirectSoundError(HRESULT p_result, const LegoChar* p_format, ...)
{
	LegoChar message[0x200];
	va_list arguments;
	va_start(arguments, p_format);
	vsprintf(message, p_format, arguments);
	va_end(arguments);
	PrintDiagnostic("%s:0x%08x:%s", message, p_result, GetDirectSoundErrorText(p_result));
}
