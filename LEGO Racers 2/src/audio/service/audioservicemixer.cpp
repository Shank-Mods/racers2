#include "audio/service/audioservice.h"
#include "audio/sources/audiochannelreload.h"
#include "core/debug/diagnostics.h"

#if LR2_PLATFORM_LAYER
// Portable builds: the CD line's volume through the host layer
// (docs/platform-layer.md, stage 4), which names the step that failed;
// reported with retail's messages.
#include "platform/host/hostaudio.h"

static void ReportCdVolumeResult(LegoS32 p_result, const LegoChar* p_valueMessage)
{
	switch (p_result) {
	case e_hostCdVolumeCapsFailed:
		ReportFatalError("Unable to open mixer device (CAPS)");
		break;
	case e_hostCdVolumeOpenFailed:
	case e_hostCdVolumeControlsFailed:
		ReportFatalError("Unable to open mixer device (OPEN)");
		break;
	case e_hostCdVolumeLineFailed:
		ReportFatalError("Unable to get line info - CDSETVOL");
		break;
	case e_hostCdVolumeGetFailed:
		ReportFatalError("Unable to get volume from mixer device");
		break;
	case e_hostCdVolumeSetFailed:
		ReportFatalError(p_valueMessage);
		break;
	case e_hostCdVolumeCloseFailed:
		ReportFatalError("Unable to close mixer device");
		break;
	}
}
#endif

// FUNCTION: LEGORACERS2 0x004eedf0
void AudioService::SetMixerVolume(LegoFloat p_volume, LegoU32 p_unused)
{
	if (m_initializationFailed != 0 || m_shutdown != 0) {
		return;
	}
	if (p_volume > 1.0f || p_volume < 0.0f) {
		ReportFatalError("FPU precision prob %f", (double) p_volume);
	}
	if (m_usesDigitalAudio != 0) {
		this->SetDigitalMusicGain(p_volume, p_unused);
		return;
	}
#if LR2_PLATFORM_LAYER
	// Retail checks the range between reading and writing the control.
	LegoU32 volume = (LegoU32) (p_volume * 65535.0f);
	if (volume > 0xffff) {
		ReportFatalError("Range check failed %u", volume);
	}
	ReportCdVolumeResult(HostCdAudioVolume(TRUE, &volume), "Unable to set volume from mixer device");
#else
	HMIXER mixer = NULL;
	UINT devices = mixerGetNumDevs();
	if (devices == 0 || devices > 1) {
		return;
	}
	MIXERCAPSA capabilities;
	for (UINT i = 0; i < devices; ++i) {
		if (mixerGetDevCapsA(i, &capabilities, sizeof(capabilities)) != MMSYSERR_NOERROR) {
			ReportFatalError("Unable to open mixer device (CAPS)");
			return;
		}
	}
	if (mixerOpen(&mixer, 0, 0, 0, 0x10000) != MMSYSERR_NOERROR) {
		ReportFatalError("Unable to open mixer device (OPEN)");
	}
	MIXERLINEA line;
	line.dwComponentType = MIXERLINE_COMPONENTTYPE_SRC_COMPACTDISC;
	line.cbStruct = sizeof(line);
	if (mixerGetLineInfoA((HMIXEROBJ) mixer, &line, MIXER_GETLINEINFOF_COMPONENTTYPE) != MMSYSERR_NOERROR) {
		ReportFatalError("Unable to get line info - CDSETVOL");
	}
	MIXERCONTROLA control;
	MIXERLINECONTROLSA lineControls;
	lineControls.cbStruct = sizeof(lineControls);
	lineControls.dwLineID = line.dwLineID;
	lineControls.dwControlType = MIXERCONTROL_CONTROLTYPE_VOLUME;
	lineControls.cbmxctrl = sizeof(control);
	lineControls.pamxctrl = &control;
	if (mixerGetLineControlsA((HMIXEROBJ) mixer, &lineControls, MIXER_GETLINECONTROLSF_ONEBYTYPE) != MMSYSERR_NOERROR) {
		ReportFatalError("Unable to open mixer device (OPEN)");
	}
	DWORD volume;
	MIXERCONTROLDETAILS details;
	details.cbStruct = sizeof(details);
	details.dwControlID = control.dwControlID;
	details.cChannels = 1;
	details.cMultipleItems = 0;
	details.cbDetails = sizeof(volume);
	details.paDetails = &volume;
	if (mixerGetControlDetailsA((HMIXEROBJ) mixer, &details, MIXER_GETCONTROLDETAILSF_VALUE) != MMSYSERR_NOERROR) {
		ReportFatalError("Unable to get volume from mixer device");
	}
	volume = (DWORD) (p_volume * 65535.0f);
	if (volume > 0xffff) {
		ReportFatalError("Range check failed %u", volume);
	}
	if (mixerSetControlDetails((HMIXEROBJ) mixer, &details, MIXER_SETCONTROLDETAILSF_VALUE) != MMSYSERR_NOERROR) {
		ReportFatalError("Unable to set volume from mixer device");
	}
	if (mixerClose(mixer) != MMSYSERR_NOERROR) {
		ReportFatalError("Unable to close mixer device");
	}
#endif
}

// STUB: LEGORACERS2 0x004ef060
void AudioService::GetMixerVolume(LegoFloat* p_volumeA, LegoFloat* p_volumeB)
{
	if (m_initializationFailed != 0 || m_shutdown != 0) {
		return;
	}
	if (m_usesDigitalAudio != 0) {
		this->GetDigitalMusicGain(p_volumeA, p_volumeB);
		return;
	}
#if LR2_PLATFORM_LAYER
	LegoU32 channelValue = 0;
	LegoS32 result = HostCdAudioVolume(FALSE, &channelValue);
	if (result == e_hostCdVolumeNoMixer) {
		return;
	}
	ReportCdVolumeResult(result, "");
	LegoFloat value = (LegoFloat) channelValue * (1.0f / 65535.0f);
	*p_volumeA = value;
	*p_volumeB = value;
	if (1.0f < *p_volumeA || *p_volumeA < 0.0f) {
		ReportFatalError("FPU precision prob %f", (double) *p_volumeA);
	}
#else
	HMIXER mixer = NULL;
	UINT devices = mixerGetNumDevs();
	if (devices == 0 || devices > 1) {
		return;
	}
	MIXERCAPSA capabilities;
	UINT i = 0;
	while (i < devices) {
		if (mixerGetDevCapsA(i, &capabilities, sizeof(capabilities)) != MMSYSERR_NOERROR) {
			ReportFatalError("Unable to open mixer device (CAPS)");
			return;
		}
		i += 1;
	}
	if (mixerOpen(&mixer, 0, 0, 0, 0x10000) != MMSYSERR_NOERROR) {
		ReportFatalError("Unable to open mixer device (OPEN)");
	}
	MIXERLINEA line;
	line.dwComponentType = MIXERLINE_COMPONENTTYPE_SRC_COMPACTDISC;
	line.cbStruct = sizeof(line);
	if (mixerGetLineInfoA((HMIXEROBJ) mixer, &line, MIXER_GETLINEINFOF_COMPONENTTYPE) != MMSYSERR_NOERROR) {
		ReportFatalError("Unable to get line info - CDSETVOL");
	}
	MIXERCONTROLA control;
	MIXERLINECONTROLSA lineControls;
	lineControls.cbStruct = sizeof(lineControls);
	lineControls.dwLineID = line.dwLineID;
	lineControls.dwControlType = MIXERCONTROL_CONTROLTYPE_VOLUME;
	lineControls.cbmxctrl = sizeof(control);
	lineControls.pamxctrl = &control;
	if (mixerGetLineControlsA((HMIXEROBJ) mixer, &lineControls, MIXER_GETLINECONTROLSF_ONEBYTYPE) != MMSYSERR_NOERROR) {
		ReportFatalError("Unable to open mixer device (OPEN)");
	}
	DWORD channelValues[3];
	MIXERCONTROLDETAILS details;
	details.cbStruct = sizeof(details);
	details.dwControlID = control.dwControlID;
	details.cChannels = line.cChannels;
	details.cMultipleItems = control.cMultipleItems;
	details.cbDetails = sizeof(channelValues[0]);
	details.paDetails = channelValues;
	if (mixerGetControlDetailsA((HMIXEROBJ) mixer, &details, MIXER_GETCONTROLDETAILSF_VALUE) != MMSYSERR_NOERROR) {
		ReportFatalError("Unable to get volume from mixer device");
	}
	LegoFloat value = (LegoFloat) channelValues[0] * (1.0f / 65535.0f);
	*p_volumeA = value;
	*p_volumeB = value;
	if (*p_volumeA > 1.0f || *p_volumeA < 0.0f) {
		ReportFatalError("FPU precision prob %f", (double) *p_volumeA);
	}
	if (mixerClose(mixer) != MMSYSERR_NOERROR) {
		ReportFatalError("Unable to close mixer device");
	}
#endif
}
