#if 0
// DirectShow base classes (STRMBASE.lib) as linked by retail: the DirectX 8.0
// SDK sample samples/multimedia/directshow/baseclasses built with VC6 SP5 and the
// sample's Release flags. tools/build.py builds and links the same library
// (tools/strmbase.py); see docs/library-identification.md. Library rows are
// excluded from the game totals (compare.py --nolib) and reported separately.
// Generated from a walk of retail 0x0049b940-0x004a2120 against the built
// library; identical folded bodies take the name of a neighbouring class.

// LIBRARY: LEGORACERS2 0x0049b940
// ??0CBaseRenderer@@QAE@ABU_GUID@@PADPAUIUnknown@@PAJ@Z

// LIBRARY: LEGORACERS2 0x0049ba30
// ??_GCBaseRenderer@@UAEPAXI@Z

// LIBRARY: LEGORACERS2 0x0049ba50
// ??1CBaseRenderer@@UAE@XZ

// LIBRARY: LEGORACERS2 0x0049bb20
// ?GetMediaPositionInterface@CBaseRenderer@@UAEJABU_GUID@@PAPAX@Z

// LIBRARY: LEGORACERS2 0x0049bc50
// ?NonDelegatingQueryInterface@CBaseRenderer@@UAGJABU_GUID@@PAPAX@Z

// LIBRARY: LEGORACERS2 0x0049bcb0
// ?SourceThreadCanWait@CBaseRenderer@@UAEJH@Z

// LIBRARY: LEGORACERS2 0x0049bce0
// ?WaitForRenderTime@CBaseRenderer@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049bd50
// ?WaitForReceiveToComplete@CBaseRenderer@@QAEXXZ

// LIBRARY: LEGORACERS2 0x0049bdc0
// ?GetState@CBaseRenderer@@UAGJKPAW4_FilterState@@@Z

// LIBRARY: LEGORACERS2 0x0049be10
// ?CompleteStateChange@CBaseRenderer@@UAEJW4_FilterState@@@Z

// LIBRARY: LEGORACERS2 0x0049be80
// ?Stop@CBaseRenderer@@UAGJXZ

// LIBRARY: LEGORACERS2 0x0049bf50
// ?Pause@CBaseRenderer@@UAGJXZ

// LIBRARY: LEGORACERS2 0x0049c040
// ??1CCritSec@@QAE@XZ

// LIBRARY: LEGORACERS2 0x0049c050
// ??1CAutoLock@@QAE@XZ

// LIBRARY: LEGORACERS2 0x0049c060
// ?Run@CBaseRenderer@@UAGJ_J@Z

// LIBRARY: LEGORACERS2 0x0049c170
// ?GetPin@CBaseRenderer@@UAEPAVCBasePin@@H@Z

// LIBRARY: LEGORACERS2 0x0049c230
// ?FindPin@CBaseRenderer@@UAGJPBGPAPAUIPin@@@Z

// LIBRARY: LEGORACERS2 0x0049c2a0
// ?EndOfStream@CBaseRenderer@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049c2e0
// ?BeginFlush@CBaseRenderer@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049c320
// ?EndFlush@CBaseRenderer@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049c340
// ?CompleteConnect@CBaseRenderer@@UAEJPAUIPin@@@Z

// LIBRARY: LEGORACERS2 0x0049c360
// ?Inactive@CBaseRenderer@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049c380
// ?BreakConnect@CBaseRenderer@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049c3f0
// ?GetSampleTimes@CBaseRenderer@@UAEJPAUIMediaSample@@PA_J1@Z

// LIBRARY: LEGORACERS2 0x0049c450
// ?ShouldDrawSampleNow@CBaseRenderer@@UAEJPAUIMediaSample@@PA_J1@Z

// LIBRARY: LEGORACERS2 0x0049c470
// ?CancelNotification@CBaseRenderer@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049c4a0
// ?ScheduleSample@CBaseRenderer@@UAEHPAUIMediaSample@@@Z

// LIBRARY: LEGORACERS2 0x0049c530
// ?Render@CBaseRenderer@@UAEJPAUIMediaSample@@@Z

// LIBRARY: LEGORACERS2 0x0049c580
// ?HaveCurrentSample@CBaseRenderer@@UAEHXZ

// LIBRARY: LEGORACERS2 0x0049c5b0
// ?GetCurrentSample@CBaseRenderer@@UAEPAUIMediaSample@@XZ

// LIBRARY: LEGORACERS2 0x0049c610
// ?PrepareReceive@CBaseRenderer@@UAEJPAUIMediaSample@@@Z

// LIBRARY: LEGORACERS2 0x0049c780
// ?Receive@CBaseRenderer@@UAEJPAUIMediaSample@@@Z

// LIBRARY: LEGORACERS2 0x0049c8e0
// ?ClearPendingSample@CBaseRenderer@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049c950
// ?EndOfStreamTimer@@YGXIIKKK@Z

// LIBRARY: LEGORACERS2 0x0049c960
// ?TimerCallback@CBaseRenderer@@QAEXXZ

// LIBRARY: LEGORACERS2 0x0049c9c0
// ?SendEndOfStream@CBaseRenderer@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049ca80
// ?NotifyEndOfStream@CBaseRenderer@@QAEJXZ

// LIBRARY: LEGORACERS2 0x0049cb30
// ?ResetEndOfStream@CBaseRenderer@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049cb70
// ?ResetEndOfStreamTimer@CBaseRenderer@@QAEXXZ

// LIBRARY: LEGORACERS2 0x0049cb90
// ?StartStreaming@CBaseRenderer@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049cc40
// ?StopStreaming@CBaseRenderer@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049ccb0
// ?SetRepaintStatus@CBaseRenderer@@QAEXH@Z

// LIBRARY: LEGORACERS2 0x0049cce0
// ??0CRendererInputPin@@QAE@PAVCBaseRenderer@@PAJPBG@Z

// LIBRARY: LEGORACERS2 0x0049cd30
// ??_GCRendererInputPin@@UAEPAXI@Z

// LIBRARY: LEGORACERS2 0x0049cd50
// ??1CRendererInputPin@@UAE@XZ

// LIBRARY: LEGORACERS2 0x0049cd60
// ?EndOfStream@CRendererInputPin@@UAGJXZ

// LIBRARY: LEGORACERS2 0x0049ce00
// ?BeginFlush@CRendererInputPin@@UAGJXZ

// LIBRARY: LEGORACERS2 0x0049cea0
// ?EndFlush@CRendererInputPin@@UAGJXZ

// LIBRARY: LEGORACERS2 0x0049cf40
// ?Receive@CRendererInputPin@@UAGJPAUIMediaSample@@@Z

// LIBRARY: LEGORACERS2 0x0049cf60
// ?BreakConnect@CRendererInputPin@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049cf80
// ?CompleteConnect@CRendererInputPin@@UAEJPAUIPin@@@Z

// LIBRARY: LEGORACERS2 0x0049cfb0
// ?QueryId@CRendererInputPin@@UAGJPAPAG@Z

// LIBRARY: LEGORACERS2 0x0049cff0
// ?CheckMediaType@CRendererInputPin@@UAEJPBVCMediaType@@@Z

// LIBRARY: LEGORACERS2 0x0049d010
// ?Active@CRendererInputPin@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049d020
// ?Inactive@CRendererInputPin@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049d030
// ?SetMediaType@CRendererInputPin@@UAEJPBVCMediaType@@@Z

// LIBRARY: LEGORACERS2 0x0049d060
// ?QueryInternalConnections@CBasePin@@UAGJPAPAUIPin@@PAK@Z

// LIBRARY: LEGORACERS2 0x0049d070
// ??0CBaseVideoRenderer@@QAE@ABU_GUID@@PADPAUIUnknown@@PAJ@Z

// LIBRARY: LEGORACERS2 0x0049d110
// ??_GCBaseVideoRenderer@@UAEPAXI@Z

// LIBRARY: LEGORACERS2 0x0049d130
// ??1CBaseVideoRenderer@@UAE@XZ

// LIBRARY: LEGORACERS2 0x0049d160
// ?ResetStreamingTimes@CBaseVideoRenderer@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049d220
// ?QueryInterface@CBaseVideoRenderer@@UAGJABU_GUID@@PAPAX@Z

// LIBRARY: LEGORACERS2 0x0049d240
// ?OnStartStreaming@CBaseVideoRenderer@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049d250
// ?OnStopStreaming@CBaseVideoRenderer@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049d270
// ?PreparePerformanceData@CBaseVideoRenderer@@QAEXHH@Z

// LIBRARY: LEGORACERS2 0x0049d290
// ?RecordFrameLateness@CBaseVideoRenderer@@UAEXHH@Z

// LIBRARY: LEGORACERS2 0x0049d3b0
// ?ThrottleWait@CBaseVideoRenderer@@QAEXXZ

// LIBRARY: LEGORACERS2 0x0049d3e0
// ?OnDirectRender@CBaseVideoRenderer@@UAEXPAUIMediaSample@@@Z

// LIBRARY: LEGORACERS2 0x0049d420
// ?OnRenderStart@CBaseVideoRenderer@@UAEXPAUIMediaSample@@@Z

// LIBRARY: LEGORACERS2 0x0049d450
// ?OnRenderEnd@CBaseVideoRenderer@@UAEXPAUIMediaSample@@@Z

// LIBRARY: LEGORACERS2 0x0049d4b0
// ?SetSink@CBaseVideoRenderer@@UAGJPAUIQualityControl@@@Z

// LIBRARY: LEGORACERS2 0x0049d4c0
// ?Notify@CBaseVideoRenderer@@UAGJPAUIBaseFilter@@UtagQuality@@@Z

// LIBRARY: LEGORACERS2 0x0049d500
// ?SendQuality@CBaseVideoRenderer@@UAEJ_J0@Z

// LIBRARY: LEGORACERS2 0x0049d680
// ?ShouldDrawSampleNow@CBaseVideoRenderer@@UAEJPAUIMediaSample@@PA_J1@Z

// LIBRARY: LEGORACERS2 0x0049dae0
// ?ScheduleSample@CBaseVideoRenderer@@UAEHPAUIMediaSample@@@Z

// LIBRARY: LEGORACERS2 0x0049db10
// ?get_FramesDroppedInRenderer@CBaseVideoRenderer@@UAGJPAH@Z

// LIBRARY: LEGORACERS2 0x0049db50
// ?get_FramesDrawn@CBaseVideoRenderer@@UAGJPAH@Z

// LIBRARY: LEGORACERS2 0x0049db90
// ?get_AvgFrameRate@CBaseVideoRenderer@@UAGJPAH@Z

// LIBRARY: LEGORACERS2 0x0049dc10
// ?get_AvgSyncOffset@CBaseVideoRenderer@@UAGJPAH@Z

// LIBRARY: LEGORACERS2 0x0049dca0
// ?isqrt@@YAHH@Z

// LIBRARY: LEGORACERS2 0x0049dd00
// ?GetStdDev@CBaseVideoRenderer@@QAEJHPAH_J1@Z

// LIBRARY: LEGORACERS2 0x0049ddd0
// ?get_DevSyncOffset@CBaseVideoRenderer@@UAGJPAH@Z

// LIBRARY: LEGORACERS2 0x0049de00
// ?get_Jitter@CBaseVideoRenderer@@UAGJPAH@Z

// LIBRARY: LEGORACERS2 0x0049de30
// ?NonDelegatingQueryInterface@CBaseVideoRenderer@@UAGJABU_GUID@@PAPAX@Z

// LIBRARY: LEGORACERS2 0x0049dec0
// ?JoinFilterGraph@CBaseVideoRenderer@@UAGJPAUIFilterGraph@@PBG@Z

// LIBRARY: LEGORACERS2 0x0049df10
// ?QueryInterface@CBaseVideoRenderer@@W3AGJABU_GUID@@PAPAX@Z

// LIBRARY: LEGORACERS2 0x0049df20
// ?AddRef@CBaseVideoRenderer@@W3AGKXZ

// LIBRARY: LEGORACERS2 0x0049df30
// ?QueryInterface@CBaseInputPin@@WIM@AGJABU_GUID@@PAPAX@Z

// LIBRARY: LEGORACERS2 0x0049df40
// ?AddRef@CBaseInputPin@@WIM@AGKXZ

// LIBRARY: LEGORACERS2 0x0049df50
// ?Release@CBaseInputPin@@WIM@AGKXZ

// LIBRARY: LEGORACERS2 0x0049df60
// _CreateMemoryAllocator@4

// Differs from the DX8.0 sample source (see library-identification.md).
// LIBRARY: LEGORACERS2 0x0049df80
// ?NonDelegatingQueryInterface@CBaseFilter@@UAGJABU_GUID@@PAPAX@Z

// LIBRARY: LEGORACERS2 0x0049e070
// ??0CBaseFilter@@QAE@PBDPAUIUnknown@@PAVCCritSec@@ABU_GUID@@@Z

// Differs from the DX8.0 sample source (see library-identification.md).
// LIBRARY: LEGORACERS2 0x0049e0d0
// ??1CBaseFilter@@UAE@XZ

// LIBRARY: LEGORACERS2 0x0049e150
// ?GetClassID@CBaseFilter@@UAGJPAU_GUID@@@Z

// LIBRARY: LEGORACERS2 0x0049e190
// ?SetSyncSource@CBaseFilter@@UAGJPAUIReferenceClock@@@Z

// LIBRARY: LEGORACERS2 0x0049e200
// ?GetSyncSource@CBaseFilter@@UAGJPAPAUIReferenceClock@@@Z

// LIBRARY: LEGORACERS2 0x0049e290
// ?Stop@CBaseFilter@@UAGJXZ

// LIBRARY: LEGORACERS2 0x0049e340
// ??1CUnknown@@UAE@XZ

// LIBRARY: LEGORACERS2 0x0049e350
// ?Pause@CBaseFilter@@UAGJXZ

// LIBRARY: LEGORACERS2 0x0049e400
// ?Run@CBaseFilter@@UAGJ_J@Z

// LIBRARY: LEGORACERS2 0x0049e4f0
// ?StreamTime@CBaseFilter@@UAEJAAVCRefTime@@@Z

// LIBRARY: LEGORACERS2 0x0049e530
// ?EnumPins@CBaseFilter@@UAGJPAPAUIEnumPins@@@Z

// LIBRARY: LEGORACERS2 0x0049e5c0
// ?QueryFilterInfo@CBaseFilter@@UAGJPAU_FilterInfo@@@Z

// LIBRARY: LEGORACERS2 0x0049e610
// ?JoinFilterGraph@CBaseFilter@@UAGJPAUIFilterGraph@@PBG@Z

// LIBRARY: LEGORACERS2 0x0049e6f0
// ?QueryVendorInfo@CBaseFilter@@UAGJPAPAG@Z

// LIBRARY: LEGORACERS2 0x0049e700
// ?NotifyEvent@CBaseFilter@@QAEJJJJ@Z

// LIBRARY: LEGORACERS2 0x0049e760
// ?GetPinVersion@CBaseFilter@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049e770
// ?Register@CBaseFilter@@UAGJXZ

// LIBRARY: LEGORACERS2 0x0049e7e0
// ?Unregister@CBaseFilter@@UAGJXZ

// LIBRARY: LEGORACERS2 0x0049e860
// ??0CEnumPins@@QAE@PAVCBaseFilter@@PAV0@@Z

// LIBRARY: LEGORACERS2 0x0049e920
// ??_GCEnumPins@@UAEPAXI@Z

// LIBRARY: LEGORACERS2 0x0049e940
// ??1?$CGenericList@VCBasePin@@@@QAE@XZ

// LIBRARY: LEGORACERS2 0x0049e950
// ??1CEnumPins@@UAE@XZ

// LIBRARY: LEGORACERS2 0x0049e9b0
// ?QueryInterface@CEnumPins@@UAGJABU_GUID@@PAPAX@Z

// LIBRARY: LEGORACERS2 0x0049ea10
// ?AddRef@CEnumPins@@UAGKXZ

// LIBRARY: LEGORACERS2 0x0049ea30
// ?Release@CEnumPins@@UAGKXZ

// LIBRARY: LEGORACERS2 0x0049ea60
// ?Clone@CEnumPins@@UAGJPAPAUIEnumPins@@@Z

// LIBRARY: LEGORACERS2 0x0049eb10
// ?Next@CEnumPins@@UAGJKPAPAUIPin@@PAK@Z

// LIBRARY: LEGORACERS2 0x0049ec20
// ?Skip@CEnumPins@@UAGJK@Z

// LIBRARY: LEGORACERS2 0x0049ec60
// ?Reset@CEnumPins@@UAGJXZ

// LIBRARY: LEGORACERS2 0x0049ec90
// ?Refresh@CEnumPins@@AAGJXZ

// LIBRARY: LEGORACERS2 0x0049ecc0
// ??0CEnumMediaTypes@@QAE@PAVCBasePin@@PAV0@@Z

// LIBRARY: LEGORACERS2 0x0049ed20
// ??_GCEnumMediaTypes@@UAEPAXI@Z

// LIBRARY: LEGORACERS2 0x0049ed40
// ??1CEnumMediaTypes@@UAE@XZ

// LIBRARY: LEGORACERS2 0x0049ed60
// ?QueryInterface@CEnumMediaTypes@@UAGJABU_GUID@@PAPAX@Z

// LIBRARY: LEGORACERS2 0x0049edc0
// ?AddRef@CEnumMediaTypes@@UAGKXZ

// LIBRARY: LEGORACERS2 0x0049ede0
// ?Release@CEnumMediaTypes@@UAGKXZ

// LIBRARY: LEGORACERS2 0x0049ee10
// ?Clone@CEnumMediaTypes@@UAGJPAPAUIEnumMediaTypes@@@Z

// LIBRARY: LEGORACERS2 0x0049eec0
// ?Next@CEnumMediaTypes@@UAGJKPAPAU_AMMediaType@@PAK@Z

// LIBRARY: LEGORACERS2 0x0049f040
// ?Skip@CEnumMediaTypes@@UAGJK@Z

// LIBRARY: LEGORACERS2 0x0049f110
// ?Reset@CEnumMediaTypes@@UAGJXZ

// LIBRARY: LEGORACERS2 0x0049f130
// ??0CBasePin@@QAE@PADPAVCBaseFilter@@PAVCCritSec@@PAJPBGW4_PinDirection@@@Z

// Differs from the DX8.0 sample source (see library-identification.md).
// LIBRARY: LEGORACERS2 0x0049f220
// ??1CBasePin@@UAE@XZ

// LIBRARY: LEGORACERS2 0x0049f290
// ?Free@CMemAllocator@@MAEXXZ

// LIBRARY: LEGORACERS2 0x0049f2a0
// ?NonDelegatingQueryInterface@CBasePin@@UAGJABU_GUID@@PAPAX@Z

// LIBRARY: LEGORACERS2 0x0049f330
// ?NonDelegatingAddRef@CBasePin@@UAGKXZ

// LIBRARY: LEGORACERS2 0x0049f350
// ?NonDelegatingRelease@CBasePin@@UAGKXZ

// LIBRARY: LEGORACERS2 0x0049f370
// ?Connect@CBasePin@@UAGJPAUIPin@@PBU_AMMediaType@@@Z

// LIBRARY: LEGORACERS2 0x0049f480
// ?AttemptConnection@CBasePin@@IAEJPAUIPin@@PBVCMediaType@@@Z

// LIBRARY: LEGORACERS2 0x0049f540
// ?TryMediaTypes@CBasePin@@IAEJPAUIPin@@PBVCMediaType@@PAUIEnumMediaTypes@@@Z

// LIBRARY: LEGORACERS2 0x0049f620
// ?AgreeMediaType@CBasePin@@IAEJPAUIPin@@PBVCMediaType@@@Z

// LIBRARY: LEGORACERS2 0x0049f700
// ?SetMediaType@CBasePin@@UAEJPBVCMediaType@@@Z

// LIBRARY: LEGORACERS2 0x0049f720
// ?CheckConnect@CBasePin@@UAEJPAUIPin@@@Z

// LIBRARY: LEGORACERS2 0x0049f750
// ?ReceiveConnection@CBasePin@@UAGJPAUIPin@@PBU_AMMediaType@@@Z

// LIBRARY: LEGORACERS2 0x0049f8c0
// ?Disconnect@CBasePin@@UAGJXZ

// LIBRARY: LEGORACERS2 0x0049f950
// ?DisconnectInternal@CBasePin@@IAGJXZ

// LIBRARY: LEGORACERS2 0x0049f990
// ?ConnectedTo@CBasePin@@UAGJPAPAUIPin@@@Z

// LIBRARY: LEGORACERS2 0x0049f9c0
// ?ConnectionMediaType@CBasePin@@UAGJPAU_AMMediaType@@@Z

// LIBRARY: LEGORACERS2 0x0049fa70
// ?QueryPinInfo@CBasePin@@UAGJPAU_PinInfo@@@Z

// LIBRARY: LEGORACERS2 0x0049fae0
// ?QueryDirection@CBasePin@@UAGJPAW4_PinDirection@@@Z

// LIBRARY: LEGORACERS2 0x0049fb00
// ?QueryAccept@CBasePin@@UAGJPBU_AMMediaType@@@Z

// LIBRARY: LEGORACERS2 0x0049fb30
// ?EnumMediaTypes@CBasePin@@UAGJPAPAUIEnumMediaTypes@@@Z

// LIBRARY: LEGORACERS2 0x0049fbc0
// ?GetMediaType@CBasePin@@UAEJHPAVCMediaType@@@Z

// LIBRARY: LEGORACERS2 0x0049fbd0
// ?GetMediaTypeVersion@CBasePin@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049fbe0
// ?Run@CBasePin@@UAEJ_J@Z

// LIBRARY: LEGORACERS2 0x0049fbf0
// ?SetSink@CBasePin@@UAGJPAUIQualityControl@@@Z

// LIBRARY: LEGORACERS2 0x0049fc20
// ?NewSegment@CBasePin@@UAGJ_J0N@Z

// LIBRARY: LEGORACERS2 0x0049fc60
// ??0CBaseInputPin@@QAE@PADPAVCBaseFilter@@PAVCCritSec@@PAJPBG@Z

// LIBRARY: LEGORACERS2 0x0049fcc0
// ??1CBaseInputPin@@UAE@XZ

// LIBRARY: LEGORACERS2 0x0049fd20
// ?NonDelegatingQueryInterface@CBaseInputPin@@UAGJABU_GUID@@PAPAX@Z

// LIBRARY: LEGORACERS2 0x0049fd80
// ?GetAllocator@CBaseInputPin@@UAGJPAPAUIMemAllocator@@@Z

// LIBRARY: LEGORACERS2 0x0049fe10
// ?NotifyAllocator@CBaseInputPin@@UAGJPAUIMemAllocator@@H@Z

// LIBRARY: LEGORACERS2 0x0049fe90
// ?BreakConnect@CBaseInputPin@@UAEJXZ

// LIBRARY: LEGORACERS2 0x0049fed0
// ?Receive@CBaseInputPin@@UAGJPAUIMediaSample@@@Z

// LIBRARY: LEGORACERS2 0x004a0030
// ?ReceiveMultiple@CBaseInputPin@@UAGJPAPAUIMediaSample@@JPAJ@Z

// LIBRARY: LEGORACERS2 0x004a0080
// ?ReceiveCanBlock@CBaseInputPin@@UAGJXZ

// LIBRARY: LEGORACERS2 0x004a0140
// ?BeginFlush@CBaseInputPin@@UAGJXZ

// LIBRARY: LEGORACERS2 0x004a0170
// ?EndFlush@CBaseInputPin@@UAGJXZ

// LIBRARY: LEGORACERS2 0x004a01a0
// ?Notify@CBaseInputPin@@UAGJPAUIBaseFilter@@UtagQuality@@@Z

// LIBRARY: LEGORACERS2 0x004a01c0
// ?CheckStreaming@CBaseInputPin@@UAEJXZ

// LIBRARY: LEGORACERS2 0x004a01f0
// _AMovieSetupRegisterFilter@12

// LIBRARY: LEGORACERS2 0x004a03d0
// ??0CBaseObject@@QAE@PBD@Z

// LIBRARY: LEGORACERS2 0x004a03f0
// ??1CBaseObject@@QAE@XZ

// LIBRARY: LEGORACERS2 0x004a0420
// ?LoadOLEAut32@@YAPAUHINSTANCE__@@XZ

// LIBRARY: LEGORACERS2 0x004a0440
// ??0CUnknown@@QAE@PBDPAUIUnknown@@@Z

// LIBRARY: LEGORACERS2 0x004a0480
// ?NonDelegatingQueryInterface@CUnknown@@UAGJABU_GUID@@PAPAX@Z

// LIBRARY: LEGORACERS2 0x004a04d0
// ?NonDelegatingAddRef@CUnknown@@UAGKXZ

// LIBRARY: LEGORACERS2 0x004a04f0
// ?NonDelegatingRelease@CUnknown@@UAGKXZ

// LIBRARY: LEGORACERS2 0x004a0530
// _GetInterface@8

// LIBRARY: LEGORACERS2 0x004a0560
// ??0CAMEvent@@QAE@H@Z

// LIBRARY: LEGORACERS2 0x004a0580
// ??1CAMEvent@@QAE@XZ

// LIBRARY: LEGORACERS2 0x004a0590
// ?lstrcpyWInternal@@YGPAGPAGPBG@Z

// LIBRARY: LEGORACERS2 0x004a05d0
// ?lstrcpynWInternal@@YGPAGPAGPBGH@Z

// LIBRARY: LEGORACERS2 0x004a0620
// ?lstrcmpWInternal@@YGHPBG0@Z

// LIBRARY: LEGORACERS2 0x004a0670
// ?lstrlenWInternal@@YGHPBG@Z

// LIBRARY: LEGORACERS2 0x004a0690
// ?llMulDiv@@YG_J_J000@Z

// LIBRARY: LEGORACERS2 0x004a0a20
// ?WaitDispatchingMessages@@YGKPAXKPAUHWND__@@I0@Z

// LIBRARY: LEGORACERS2 0x004a0c50
// ??1CBaseDispatch@@QAE@XZ

// LIBRARY: LEGORACERS2 0x004a0c60
// ?GetTypeInfoCount@CBaseDispatch@@QAGJPAI@Z

// LIBRARY: LEGORACERS2 0x004a0c80
// ?GetTypeInfo@CBaseDispatch@@QAGJABU_GUID@@IKPAPAUITypeInfo@@@Z

// LIBRARY: LEGORACERS2 0x004a0d90
// ?GetIDsOfNames@CBaseDispatch@@QAGJABU_GUID@@PAPAGIKPAJ@Z

// LIBRARY: LEGORACERS2 0x004a0de0
// ??0CMediaPosition@@QAE@PBDPAUIUnknown@@@Z

// LIBRARY: LEGORACERS2 0x004a0e10
// ?NonDelegatingQueryInterface@CMediaPosition@@UAGJABU_GUID@@PAPAX@Z

// LIBRARY: LEGORACERS2 0x004a0e60
// ?GetTypeInfoCount@CMediaPosition@@UAGJPAI@Z

// LIBRARY: LEGORACERS2 0x004a0e80
// ?GetTypeInfo@CMediaPosition@@UAGJIKPAPAUITypeInfo@@@Z

// LIBRARY: LEGORACERS2 0x004a0eb0
// ?GetIDsOfNames@CMediaPosition@@UAGJABU_GUID@@PAPAGIKPAJ@Z

// LIBRARY: LEGORACERS2 0x004a0ee0
// ?Invoke@CMediaPosition@@UAGJJABU_GUID@@KGPAUtagDISPPARAMS@@PAUtagVARIANT@@PAUtagEXCEPINFO@@PAI@Z

// LIBRARY: LEGORACERS2 0x004a0f60
// ??0CPosPassThru@@QAE@PBDPAUIUnknown@@PAJPAUIPin@@@Z

// LIBRARY: LEGORACERS2 0x004a0fb0
// ??_GCPosPassThru@@UAEPAXI@Z

// LIBRARY: LEGORACERS2 0x004a0fe0
// ??1CPosPassThru@@UAE@XZ

// LIBRARY: LEGORACERS2 0x004a1050
// ?NonDelegatingQueryInterface@CPosPassThru@@UAGJABU_GUID@@PAPAX@Z

// LIBRARY: LEGORACERS2 0x004a10b0
// ?GetPeer@CPosPassThru@@AAEJPAPAUIMediaPosition@@@Z

// LIBRARY: LEGORACERS2 0x004a1120
// ?GetPeerSeeking@CPosPassThru@@AAEJPAPAUIMediaSeeking@@@Z

// LIBRARY: LEGORACERS2 0x004a1190
// ?GetCapabilities@CPosPassThru@@UAGJPAK@Z

// LIBRARY: LEGORACERS2 0x004a11d0
// ?CheckCapabilities@CPosPassThru@@UAGJPAK@Z

// LIBRARY: LEGORACERS2 0x004a1210
// ?IsFormatSupported@CPosPassThru@@UAGJPBU_GUID@@@Z

// LIBRARY: LEGORACERS2 0x004a1250
// ?QueryPreferredFormat@CPosPassThru@@UAGJPAU_GUID@@@Z

// LIBRARY: LEGORACERS2 0x004a1290
// ?SetTimeFormat@CPosPassThru@@UAGJPBU_GUID@@@Z

// LIBRARY: LEGORACERS2 0x004a12d0
// ?GetTimeFormatA@CPosPassThru@@UAGJPAU_GUID@@@Z

// LIBRARY: LEGORACERS2 0x004a1310
// ?IsUsingTimeFormat@CPosPassThru@@UAGJPBU_GUID@@@Z

// LIBRARY: LEGORACERS2 0x004a1350
// ?ConvertTimeFormat@CPosPassThru@@UAGJPA_JPBU_GUID@@_J1@Z

// LIBRARY: LEGORACERS2 0x004a13a0
// ?SetPositions@CPosPassThru@@UAGJPA_JK0K@Z

// LIBRARY: LEGORACERS2 0x004a13f0
// ?GetPositions@CPosPassThru@@UAGJPA_J0@Z

// LIBRARY: LEGORACERS2 0x004a1430
// ?GetSeekingLongLong@CPosPassThru@@AAEJP8IMediaSeeking@@AGJPA_J@Z0@Z

// LIBRARY: LEGORACERS2 0x004a1470
// ?GetCurrentPosition@CPosPassThru@@UAGJPA_J@Z

// LIBRARY: LEGORACERS2 0x004a14b0
// ?GetStopPosition@CPosPassThru@@UAGJPA_J@Z

// LIBRARY: LEGORACERS2 0x004a14d0
// ?GetDuration@CPosPassThru@@UAGJPA_J@Z

// LIBRARY: LEGORACERS2 0x004a14f0
// ?GetPreroll@CPosPassThru@@UAGJPA_J@Z

// LIBRARY: LEGORACERS2 0x004a1510
// ?GetAvailable@CPosPassThru@@UAGJPA_J0@Z

// LIBRARY: LEGORACERS2 0x004a1550
// ?GetRate@CPosPassThru@@UAGJPAN@Z

// LIBRARY: LEGORACERS2 0x004a1590
// ?SetRate@CPosPassThru@@UAGJN@Z

// LIBRARY: LEGORACERS2 0x004a15f0
// ?get_Duration@CPosPassThru@@UAGJPAN@Z

// LIBRARY: LEGORACERS2 0x004a1630
// ?get_CurrentPosition@CPosPassThru@@UAGJPAN@Z

// LIBRARY: LEGORACERS2 0x004a1670
// ?put_CurrentPosition@CPosPassThru@@UAGJN@Z

// LIBRARY: LEGORACERS2 0x004a16b0
// ?get_StopTime@CPosPassThru@@UAGJPAN@Z

// LIBRARY: LEGORACERS2 0x004a16f0
// ?put_StopTime@CPosPassThru@@UAGJN@Z

// LIBRARY: LEGORACERS2 0x004a1730
// ?get_PrerollTime@CPosPassThru@@UAGJPAN@Z

// LIBRARY: LEGORACERS2 0x004a1770
// ?put_PrerollTime@CPosPassThru@@UAGJN@Z

// LIBRARY: LEGORACERS2 0x004a17b0
// ?get_Rate@CPosPassThru@@UAGJPAN@Z

// LIBRARY: LEGORACERS2 0x004a17f0
// ?put_Rate@CPosPassThru@@UAGJN@Z

// LIBRARY: LEGORACERS2 0x004a1850
// ?CanSeekForward@CPosPassThru@@UAGJPAJ@Z

// LIBRARY: LEGORACERS2 0x004a1890
// ?CanSeekBackward@CPosPassThru@@UAGJPAJ@Z

// LIBRARY: LEGORACERS2 0x004a18d0
// ??0CRendererPosPassThru@@QAE@PBDPAUIUnknown@@PAJPAUIPin@@@Z

// LIBRARY: LEGORACERS2 0x004a1930
// ?QueryInterface@CPosPassThru@@UAGJABU_GUID@@PAPAX@Z

// LIBRARY: LEGORACERS2 0x004a1950
// ??_GCRendererPosPassThru@@UAEPAXI@Z

// LIBRARY: LEGORACERS2 0x004a1980
// ?AddRef@CPosPassThru@@UAGKXZ

// LIBRARY: LEGORACERS2 0x004a1990
// ??1CRendererPosPassThru@@UAE@XZ

// LIBRARY: LEGORACERS2 0x004a1a10
// ?Release@CPosPassThru@@UAGKXZ

// LIBRARY: LEGORACERS2 0x004a1a20
// ?RegisterMediaTime@CRendererPosPassThru@@QAEJPAUIMediaSample@@@Z

// LIBRARY: LEGORACERS2 0x004a1ad0
// ?GetMediaTime@CPosPassThru@@UAEJPA_J0@Z

// LIBRARY: LEGORACERS2 0x004a1ae0
// ?GetMediaTime@CRendererPosPassThru@@UAEJPA_J0@Z

// LIBRARY: LEGORACERS2 0x004a1ba0
// ?ResetMediaTime@CRendererPosPassThru@@QAEJXZ

// LIBRARY: LEGORACERS2 0x004a1bd0
// ?EOS@CRendererPosPassThru@@QAEJXZ

// LIBRARY: LEGORACERS2 0x004a1c30
// ??_9@$BCI@AG

// LIBRARY: LEGORACERS2 0x004a1c40
// ??_9@$BEM@AG

// LIBRARY: LEGORACERS2 0x004a1c50
// ??_9@$BCM@AG

// LIBRARY: LEGORACERS2 0x004a1c60
// ??_9@$BDA@AG

// LIBRARY: LEGORACERS2 0x004a1c70
// ?QueryInterface@CPosPassThru@@W3AGJABU_GUID@@PAPAX@Z

// LIBRARY: LEGORACERS2 0x004a1c80
// ?AddRef@CPosPassThru@@W3AGKXZ

// LIBRARY: LEGORACERS2 0x004a1c90
// ?Release@CPosPassThru@@W3AGKXZ

// LIBRARY: LEGORACERS2 0x004a1ca0
// ??0CBaseList@@QAE@PAD@Z

// LIBRARY: LEGORACERS2 0x004a1cc0
// ??1CBaseList@@QAE@XZ

// LIBRARY: LEGORACERS2 0x004a1d20
// ?RemoveAll@CBaseList@@QAEXXZ

// LIBRARY: LEGORACERS2 0x004a1d60
// ?GetNextI@CBaseList@@IBEPAXAAPAU__POSITION@@@Z

// LIBRARY: LEGORACERS2 0x004a1d80
// ?GetI@CBaseList@@IBEPAXPAU__POSITION@@@Z

// LIBRARY: LEGORACERS2 0x004a1da0
// ?FindI@CBaseList@@IBEPAU__POSITION@@PAX@Z

// LIBRARY: LEGORACERS2 0x004a1de0
// ?AddTailI@CBaseList@@IAEPAU__POSITION@@PAX@Z

// LIBRARY: LEGORACERS2 0x004a1e50
// ?AddTail@CBaseList@@QAEHPAV1@@Z

// LIBRARY: LEGORACERS2 0x004a1ea0
// ??1CNodeCache@CBaseList@@QAE@XZ

// LIBRARY: LEGORACERS2 0x004a1ec0
// ??1CMediaType@@QAE@XZ

// LIBRARY: LEGORACERS2 0x004a1ed0
// ??0CMediaType@@QAE@XZ

// LIBRARY: LEGORACERS2 0x004a1ee0
// ??4CMediaType@@QAEAAV0@ABU_AMMediaType@@@Z

// LIBRARY: LEGORACERS2 0x004a1f00
// ??4CMediaType@@QAEAAV0@ABV0@@Z

// LIBRARY: LEGORACERS2 0x004a1f20
// ?InitMediaType@CMediaType@@QAEXXZ

// LIBRARY: LEGORACERS2 0x004a1f40
// ?IsPartiallySpecified@CMediaType@@QBEHXZ

// LIBRARY: LEGORACERS2 0x004a1f80
// ?MatchesPartial@CMediaType@@QBEHPBV1@@Z

// LIBRARY: LEGORACERS2 0x004a2050
// ?DeleteMediaType@@YGXPAU_AMMediaType@@@Z

// LIBRARY: LEGORACERS2 0x004a2070
// ?CopyMediaType@@YGXPAU_AMMediaType@@PBU1@@Z

// LIBRARY: LEGORACERS2 0x004a20d0
// ?FreeMediaType@@YGXAAU_AMMediaType@@@Z

#endif
