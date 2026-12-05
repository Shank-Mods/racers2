#ifndef LR2_HOSTNETWORKTYPES_H
#define LR2_HOSTNETWORKTYPES_H

// Host layer, network play (the game's DirectPlay 8 session code,
// game/recording/controllerrecordingservice.cpp; docs/platform-layer.md,
// docs/network-mode.md).
//
// With LR2_HOST_NETWORK_DPLAY (hostconfig.h: Windows without SDL) this is
// the DirectX 8 SDK's <dplay8.h> and <dplobby8.h>, and HostNetworkCreate is
// retail's CoCreateInstance. Otherwise this header declares the DirectPlay 8
// records the game reads (SDK layout) and the interface methods it calls,
// implemented by src/platform/host/hostnetworkudp.cpp:
// - LR2_HOST_NETWORK_UDP: the subset of DirectPlay 8 the game uses (host,
//   find sessions, join, send to one player or everyone, player list,
//   leave), over one UDP socket per copy, with its own reliable channel;
// - neither: HostNetworkCreate fails, so ControllerRecordingService::
//   Initialize returns FALSE before any of those methods could run (the
//   game then offers no network sessions, as retail does when DirectPlay is
//   missing).
// The objects keep COM's first three slots (QueryInterface, AddRef,
// Release): the game releases addresses through IUnknown*.

#include "platform/host/hostwintypes.h"

#if LR2_HOST_NETWORK_DPLAY
#include "directplay8.h"

// Retail's CoCreateInstance(clsid, NULL, CLSCTX_INPROC_SERVER, iid, object).
inline HRESULT HostNetworkCreate(REFCLSID p_class, REFIID p_interface, void** p_object)
{
	return CoCreateInstance(p_class, NULL, 1, p_interface, p_object);
}

#else

#if !defined(_WIN32)
typedef unsigned short WCHAR;
typedef void* PVOID;
typedef BYTE* PBYTE;
typedef WCHAR* PWSTR;
typedef DWORD* PDWORD;
typedef GUID CLSID;
typedef const GUID& REFCLSID;
#ifndef STDMETHODCALLTYPE
#define STDMETHODCALLTYPE
#endif
struct IUnknown {
	virtual HRESULT STDMETHODCALLTYPE QueryInterface(const GUID& p_interface, void** p_object) = 0;
	virtual ULONG STDMETHODCALLTYPE AddRef() = 0;
	virtual ULONG STDMETHODCALLTYPE Release() = 0;
};
#endif

typedef DWORD DPNID;
typedef DWORD DPNHANDLE;
typedef HRESULT(WINAPI* PFNDPNMESSAGEHANDLER)(PVOID, DWORD, PVOID);

#define DPN_OK S_OK
#define DPNSUCCESS_PENDING ((HRESULT) 0x0015800eL)
#define DPNERR_BUFFERTOOSMALL ((HRESULT) 0x80158100L)
#define DPNERR_GENERIC E_FAIL
#define DPNINFO_NAME 0x0001

#define DPN_MSGID_OFFSET 0xFFFF0000
#define DPN_MSGID_CONNECT_COMPLETE (DPN_MSGID_OFFSET | 0x0005)
#define DPN_MSGID_CREATE_PLAYER (DPN_MSGID_OFFSET | 0x0007)
#define DPN_MSGID_DESTROY_PLAYER (DPN_MSGID_OFFSET | 0x0009)
#define DPN_MSGID_ENUM_HOSTS_QUERY (DPN_MSGID_OFFSET | 0x000a)
#define DPN_MSGID_ENUM_HOSTS_RESPONSE (DPN_MSGID_OFFSET | 0x000b)
#define DPN_MSGID_HOST_MIGRATE (DPN_MSGID_OFFSET | 0x000d)
#define DPN_MSGID_INDICATE_CONNECT (DPN_MSGID_OFFSET | 0x000e)
#define DPN_MSGID_RECEIVE (DPN_MSGID_OFFSET | 0x0011)
#define DPN_MSGID_SEND_COMPLETE (DPN_MSGID_OFFSET | 0x0014)
#define DPN_MSGID_TERMINATE_SESSION (DPN_MSGID_OFFSET | 0x0016)

// Records (the SDK's layout).
typedef struct _DPN_APPLICATION_DESC {
	DWORD dwSize;
	DWORD dwFlags;
	GUID guidInstance;
	GUID guidApplication;
	DWORD dwMaxPlayers;
	DWORD dwCurrentPlayers;
	WCHAR* pwszSessionName;
	WCHAR* pwszPassword;
	PVOID pvReservedData;
	DWORD dwReservedDataSize;
	PVOID pvApplicationReservedData;
	DWORD dwApplicationReservedDataSize;
} DPN_APPLICATION_DESC;

typedef struct _DPN_BUFFER_DESC {
	DWORD dwBufferSize;
	BYTE* pBufferData;
} DPN_BUFFER_DESC;

typedef struct _DPN_PLAYER_INFO {
	DWORD dwSize;
	DWORD dwInfoFlags;
	PWSTR pwszName;
	PVOID pvData;
	DWORD dwDataSize;
	DWORD dwPlayerFlags;
} DPN_PLAYER_INFO;

typedef struct _DPN_SERVICE_PROVIDER_INFO {
	DWORD dwFlags;
	GUID guid;
	WCHAR* pwszName;
	PVOID pvReserved;
	DWORD dwReserved;
} DPN_SERVICE_PROVIDER_INFO;

struct HostNetworkPeerState; // hostnetworkudp.cpp

// An address: a service provider and, for a found session, where it is.
struct IDirectPlay8Address : IUnknown {
	IDirectPlay8Address();
	virtual ~IDirectPlay8Address() {}
	virtual HRESULT STDMETHODCALLTYPE QueryInterface(const GUID& p_interface, void** p_object);
	virtual ULONG STDMETHODCALLTYPE AddRef();
	virtual ULONG STDMETHODCALLTYPE Release();
	HRESULT SetSP(const GUID* p_provider);
	HRESULT Duplicate(IDirectPlay8Address** p_copy);

	LONG m_references;
	GUID m_provider;
	DWORD m_ipv4;  // host byte order; 0 when none
	DWORD m_port;  // 0 when none
};

struct IDirectPlay8Peer : IUnknown {
	IDirectPlay8Peer();
	virtual ~IDirectPlay8Peer();
	virtual HRESULT STDMETHODCALLTYPE QueryInterface(const GUID& p_interface, void** p_object);
	virtual ULONG STDMETHODCALLTYPE AddRef();
	virtual ULONG STDMETHODCALLTYPE Release();
	HRESULT Initialize(PVOID p_context, PFNDPNMESSAGEHANDLER p_handler, DWORD p_flags);
	HRESULT EnumServiceProviders(
		const GUID* p_provider,
		const GUID* p_application,
		DPN_SERVICE_PROVIDER_INFO* p_output,
		DWORD* p_bytes,
		DWORD* p_count,
		DWORD p_flags
	);
	HRESULT EnumHosts(
		DPN_APPLICATION_DESC* p_application,
		IDirectPlay8Address* p_host,
		IDirectPlay8Address* p_device,
		PVOID p_userData,
		DWORD p_userDataSize,
		DWORD p_enumCount,
		DWORD p_retryInterval,
		DWORD p_timeOut,
		PVOID p_context,
		DPNHANDLE* p_handle,
		DWORD p_flags
	);
	HRESULT CancelAsyncOperation(DPNHANDLE p_handle, DWORD p_flags);
	HRESULT Connect(
		const DPN_APPLICATION_DESC* p_application,
		IDirectPlay8Address* p_host,
		IDirectPlay8Address* p_device,
		const void* p_security,
		const void* p_credentials,
		const void* p_connectData,
		DWORD p_connectDataSize,
		void* p_playerContext,
		void* p_asyncContext,
		DPNHANDLE* p_handle,
		DWORD p_flags
	);
	HRESULT SendTo(
		DPNID p_target,
		const DPN_BUFFER_DESC* p_buffers,
		DWORD p_bufferCount,
		DWORD p_timeOut,
		void* p_context,
		DPNHANDLE* p_handle,
		DWORD p_flags
	);
	HRESULT GetSendQueueInfo(DPNID p_player, DWORD* p_messages, DWORD* p_bytes, DWORD p_flags);
	HRESULT Host(
		const DPN_APPLICATION_DESC* p_application,
		IDirectPlay8Address** p_devices,
		DWORD p_deviceCount,
		const void* p_security,
		const void* p_credentials,
		void* p_playerContext,
		DWORD p_flags
	);
	HRESULT SetPeerInfo(const DPN_PLAYER_INFO* p_info, PVOID p_context, DPNHANDLE* p_handle, DWORD p_flags);
	HRESULT GetPeerInfo(DPNID p_player, DPN_PLAYER_INFO* p_info, DWORD* p_bytes, DWORD p_flags);
	HRESULT Close(DWORD p_flags);
	HRESULT TerminateSession(void* p_data, DWORD p_bytes, DWORD p_flags);

	LONG m_references;
	HostNetworkPeerState* m_state;
};

// The lobby connection (a lobby program starting the game): never one here.
struct IDirectPlay8LobbiedApplication : IUnknown {
	IDirectPlay8LobbiedApplication();
	virtual ~IDirectPlay8LobbiedApplication() {}
	virtual HRESULT STDMETHODCALLTYPE QueryInterface(const GUID& p_interface, void** p_object);
	virtual ULONG STDMETHODCALLTYPE AddRef();
	virtual ULONG STDMETHODCALLTYPE Release();
	HRESULT Initialize(PVOID p_context, PFNDPNMESSAGEHANDLER p_handler, DPNHANDLE* p_handle, DWORD p_flags);
	HRESULT Close(DWORD p_flags);

	LONG m_references;
};

// Messages (the SDK's layout).
typedef struct _DPNMSG_CONNECT_COMPLETE {
	DWORD dwSize;
	DPNHANDLE hAsyncOp;
	PVOID pvUserContext;
	HRESULT hResultCode;
	PVOID pvApplicationReplyData;
	DWORD dwApplicationReplyDataSize;
} DPNMSG_CONNECT_COMPLETE;

typedef struct _DPNMSG_CREATE_PLAYER {
	DWORD dwSize;
	DPNID dpnidPlayer;
	PVOID pvPlayerContext;
} DPNMSG_CREATE_PLAYER;

typedef struct _DPNMSG_DESTROY_PLAYER {
	DWORD dwSize;
	DPNID dpnidPlayer;
	PVOID pvPlayerContext;
	DWORD dwReason;
} DPNMSG_DESTROY_PLAYER;

typedef struct _DPNMSG_ENUM_HOSTS_RESPONSE {
	DWORD dwSize;
	IDirectPlay8Address* pAddressSender;
	IDirectPlay8Address* pAddressDevice;
	const DPN_APPLICATION_DESC* pApplicationDescription;
	PVOID pvResponseData;
	DWORD dwResponseDataSize;
	PVOID pvUserContext;
	DWORD dwRoundTripLatencyMS;
} DPNMSG_ENUM_HOSTS_RESPONSE;

typedef struct _DPNMSG_HOST_MIGRATE {
	DWORD dwSize;
	DPNID dpnidNewHost;
	PVOID pvPlayerContext;
} DPNMSG_HOST_MIGRATE;

typedef struct _DPNMSG_RECEIVE {
	DWORD dwSize;
	DPNID dpnidSender;
	PVOID pvPlayerContext;
	PBYTE pReceiveData;
	DWORD dwReceiveDataSize;
	DPNHANDLE hBufferHandle;
} DPNMSG_RECEIVE;

typedef struct _DPNMSG_SEND_COMPLETE {
	DWORD dwSize;
	DPNHANDLE hAsyncOp;
	PVOID pvUserContext;
	HRESULT hResultCode;
	DWORD dwSendTime;
} DPNMSG_SEND_COMPLETE;

// The class and interface identifiers (the SDK's values; only compared).
static const GUID CLSID_DirectPlay8Peer =
	{0x286f484d, 0x375e, 0x4458, {0xa2, 0x72, 0xb1, 0x38, 0xe2, 0xf8, 0x0a, 0x6a}};
static const GUID IID_IDirectPlay8Peer = {0x5102dacf, 0x241b, 0x11d3, {0xae, 0xa7, 0x00, 0x60, 0x97, 0xb0, 0x14, 0x11}};
static const GUID CLSID_DirectPlay8LobbiedApplication =
	{0x667955ad, 0x6b3b, 0x43ca, {0xb9, 0x49, 0xbc, 0x69, 0xb5, 0xba, 0xff, 0x7f}};
static const GUID IID_IDirectPlay8LobbiedApplication =
	{0x819074a3, 0x016c, 0x11d3, {0xae, 0x14, 0x00, 0x60, 0x97, 0xb0, 0x14, 0x11}};
static const GUID CLSID_DirectPlay8Address =
	{0x934a9523, 0xa3ca, 0x4bc5, {0xad, 0xa0, 0xd6, 0xd9, 0x5d, 0x97, 0x94, 0x21}};
static const GUID IID_IDirectPlay8Address =
	{0x83783300, 0x4063, 0x4c8a, {0x9d, 0xb3, 0x82, 0x83, 0x0a, 0x7f, 0xeb, 0x31}};

// Creates a peer, an address or the lobby connection (hostnetworkudp.cpp);
// fails without LR2_HOST_NETWORK_UDP.
HRESULT HostNetworkCreate(const GUID& p_class, const GUID& p_interface, void** p_object);

#endif // LR2_HOST_NETWORK_DPLAY

#endif // LR2_HOSTNETWORKTYPES_H
