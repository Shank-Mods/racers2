#include "video/moviedirectshow.h"

#if LR2_PLATFORM_LAYER
#include "platform/host/hostconfig.h"
#endif

// Retail's DirectShow movie path: the matching build and portable builds
// with LR2_HOST_MOVIE_DSHOW (platform/host/hostconfig.h); other portable
// builds use the portable player (video/movieportable.cpp) instead.
#if !LR2_PLATFORM_LAYER || LR2_HOST_MOVIE_DSHOW
#include "core/application/commandline.h"
#include "video/moviefilter.h"

#include <control.h>
#include <evcode.h>
#include <objbase.h>
#include <string.h>
#include <strmif.h>
#include <uuids.h>
#include <windows.h>

static const CLSID kFilterGraphClass = {0xe436ebb3, 0x524f, 0x11ce, {0x9f, 0x53, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};
static const IID kGraphBuilderInterface =
	{0x56a868a9, 0x0ad4, 0x11ce, {0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};
static const CLSID kMpegSplitterClass = {0x336475d0, 0x942a, 0x11ce, {0xa8, 0x70, 0x00, 0xaa, 0x00, 0x2f, 0xea, 0xb5}};
static const CLSID kDirectSoundRendererClass =
	{0x79376820, 0x07d0, 0x11cf, {0xa2, 0x4d, 0x00, 0x20, 0xaf, 0xd7, 0x97, 0x67}};
static const IID kBaseFilterInterface = {0x56a86895, 0x0ad4, 0x11ce, {0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};
static const IID kMediaControlInterface =
	{0x56a868b1, 0x0ad4, 0x11ce, {0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};
static const IID kMediaEventInterface = {0x56a868b6, 0x0ad4, 0x11ce, {0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};

// Builds the graph source -> MPEG splitter -> DirectSound renderer (audio)
// and MovieTextureRenderer (video), plays it to the end (Escape skips when
// allowed) and takes it down again, in retail's order. Like retail, the pin
// look-ups and connections are not checked: a movie whose audio cannot be
// connected (no sound device, no audio stream) still plays its pictures.
// STUB: LEGORACERS2 0x00499500
LegoU32 __cdecl PlayMpegMovie(const LegoChar* p_path, LegoBool32 p_allowSkip)
{
	IGraphBuilder* graph = NULL;
	IBaseFilter* splitter = NULL;
	IBaseFilter* audio = NULL;
	MovieTextureRenderer* video;
	IBaseFilter* source = NULL;
	IMediaControl* control = NULL;
	IMediaEvent* events = NULL;
	IEnumPins* audioPins = NULL;
	IPin* pin = NULL;
	PIN_INFO audioPinInfo;
	IPin* splitterInput = NULL;
	IPin* videoInput = NULL;
	IPin* audioInput = NULL;
	IPin* sourceOutput = NULL;
	IPin* splitterAudio = NULL;
	IPin* splitterVideo = NULL;
	HRESULT result;
	WCHAR widePath[MAX_PATH];

	MultiByteToWideChar(CP_ACP, 0, p_path, -1, widePath, MAX_PATH);
	if (FUN_004b4a60("fol") != FALSE) {
		p_allowSkip = TRUE;
	}
	if (FAILED(CoCreateInstance(kFilterGraphClass, NULL, CLSCTX_INPROC_SERVER, kGraphBuilderInterface, (void**) &graph)
		)) {
		return 1;
	}
	if (FAILED(
			CoCreateInstance(kMpegSplitterClass, NULL, CLSCTX_INPROC_SERVER, kBaseFilterInterface, (void**) &splitter)
		)) {
		goto releaseGraph;
	}
	if (FAILED(CoCreateInstance(
			kDirectSoundRendererClass,
			NULL,
			CLSCTX_INPROC_SERVER,
			kBaseFilterInterface,
			(void**) &audio
		))) {
		goto releaseSplitter;
	}
	if (FAILED(graph->AddFilter(splitter, L"MPEGSPLITTER"))) {
		goto releaseAudio;
	}
	if (FAILED(graph->AddFilter(audio, L"ATDAUDIORENDERER"))) {
		goto removeSplitter;
	}

	// The graph holds the only reference to the video renderer: removing it
	// from the graph deletes it. (The constructor always reports S_OK.)
	video = new MovieTextureRenderer(NULL, &result);
	if (video == NULL || FAILED(graph->AddFilter(video, L"ATDTEXTURERENDERER"))) {
		// Fork fix, not retail: retail leaks the renderer here.
		delete video;
		goto removeAudio;
	}
	if (FAILED(graph->AddSourceFilter(widePath, L"SOURCE", &source))) {
		goto removeVideo;
	}

	// The DirectSound renderer's input pin name is looked up at run time.
	memset(&audioPinInfo, 0, sizeof(audioPinInfo));
	if (SUCCEEDED(audio->EnumPins(&audioPins))) {
		while (audioPins->Next(1, &pin, NULL) == S_OK) {
			pin->QueryPinInfo(&audioPinInfo);
			pin->Release();
			// Fork fix, not retail: QueryPinInfo adds a reference to the
			// renderer, which retail never releases (the DirectSound renderer
			// then outlives every movie).
			if (audioPinInfo.pFilter != NULL) {
				audioPinInfo.pFilter->Release();
				audioPinInfo.pFilter = NULL;
			}
			if (audioPinInfo.dir == PINDIR_INPUT) {
				break;
			}
		}
		audioPins->Release();
	}

	// The splitter creates its Audio and Video pins only once its input is
	// connected, so the source is connected first.
	splitter->FindPin(L"Input", &splitterInput);
	video->FindPin(L"In", &videoInput);
	audio->FindPin(audioPinInfo.achName, &audioInput);
	source->FindPin(L"Output", &sourceOutput);
	if (sourceOutput != NULL && splitterInput != NULL) {
		graph->Connect(sourceOutput, splitterInput);
	}
	splitter->FindPin(L"Audio", &splitterAudio);
	splitter->FindPin(L"Video", &splitterVideo);
	if (splitterAudio != NULL && audioInput != NULL) {
		graph->Connect(splitterAudio, audioInput);
	}
	if (splitterVideo != NULL && videoInput != NULL) {
		graph->Connect(splitterVideo, videoInput);
	}

	if (SUCCEEDED(graph->QueryInterface(kMediaControlInterface, (void**) &control))) {
		if (SUCCEEDED(graph->QueryInterface(kMediaEventInterface, (void**) &events))) {
			video->ClearMovieTextures();
			control->Run();
			GetAsyncKeyState(VK_ESCAPE);
			while (IsMoviePlaybackIncomplete(events) == TRUE) {
				Sleep(100);
				if (p_allowSkip == TRUE && (GetAsyncKeyState(VK_ESCAPE) & 1) != 0) {
					break;
				}
			}
			control->Stop();
			events->Release();
		}
		control->Release();
	}

	if (sourceOutput != NULL) {
		sourceOutput->Release();
	}
	if (videoInput != NULL) {
		videoInput->Release();
	}
	if (audioInput != NULL) {
		audioInput->Release();
	}
	if (splitterVideo != NULL) {
		splitterVideo->Release();
	}
	if (splitterAudio != NULL) {
		splitterAudio->Release();
	}
	if (splitterInput != NULL) {
		splitterInput->Release();
	}
	graph->RemoveFilter(source);
	source->Release();
removeVideo:
	graph->RemoveFilter(video);
removeAudio:
	graph->RemoveFilter(audio);
removeSplitter:
	graph->RemoveFilter(splitter);
releaseAudio:
	audio->Release();
releaseSplitter:
	splitter->Release();
releaseGraph:
	graph->Release();
	return 1;
}

// STUB: LEGORACERS2 0x0049a1e0
LegoBool32 __stdcall IsMoviePlaybackIncomplete(IMediaEvent* p_eventSource)
{
	long eventCode = 0;
	long param1;
	long param2;
	p_eventSource->GetEvent(&eventCode, &param1, &param2, 0);
	return eventCode != EC_COMPLETE;
}

#endif // !LR2_PLATFORM_LAYER || LR2_HOST_MOVIE_DSHOW
