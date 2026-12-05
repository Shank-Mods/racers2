#ifndef LR2_HOSTNETWORKTYPES_H
#define LR2_HOSTNETWORKTYPES_H

// Host layer, network play (the game's DirectPlay 8 session code,
// game/recording/controllerrecordingservice.cpp; docs/platform-layer.md).
//
// With LR2_HOST_NETWORK_DPLAY (hostconfig.h: Windows without SDL) this is
// the DirectX 8 SDK's <dplay8.h> and <dplobby8.h>, and HostNetworkCreate is
// retail's CoCreateInstance. Otherwise there is no network backend yet:
// this header declares the DirectPlay 8 records the game reads (SDK layout)
// and the interfaces' methods it calls, and HostNetworkCreate fails, so
// ControllerRecordingService::Initialize returns FALSE before any of those
// methods could run (the game then offers no network sessions, as retail
// does when DirectPlay is missing). A real backend (sockets) replaces this.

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
struct IUnknown {
	ULONG Release() { return 0; }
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

// The interfaces: the methods the game calls, each failing (never reached:
// HostNetworkCreate gives no objects).
struct IDirectPlay8Address {
	ULONG Release() { return 0; }
	HRESULT SetSP(const GUID*) { return DPNERR_GENERIC; }
	HRESULT Duplicate(IDirectPlay8Address** p_copy)
	{
		*p_copy = NULL;
		return DPNERR_GENERIC;
	}
};

struct IDirectPlay8Peer {
	ULONG Release() { return 0; }
	HRESULT Initialize(PVOID, PFNDPNMESSAGEHANDLER, DWORD) { return DPNERR_GENERIC; }
	HRESULT EnumServiceProviders(const GUID*, const GUID*, DPN_SERVICE_PROVIDER_INFO*, DWORD*, DWORD*, DWORD)
	{
		return DPNERR_GENERIC;
	}
	HRESULT EnumHosts(
		DPN_APPLICATION_DESC*,
		IDirectPlay8Address*,
		IDirectPlay8Address*,
		PVOID,
		DWORD,
		DWORD,
		DWORD,
		DWORD,
		PVOID,
		DPNHANDLE*,
		DWORD
	)
	{
		return DPNERR_GENERIC;
	}
	HRESULT CancelAsyncOperation(DPNHANDLE, DWORD) { return DPNERR_GENERIC; }
	HRESULT Connect(
		const DPN_APPLICATION_DESC*,
		IDirectPlay8Address*,
		IDirectPlay8Address*,
		const void*,
		const void*,
		const void*,
		DWORD,
		void*,
		void*,
		DPNHANDLE*,
		DWORD
	)
	{
		return DPNERR_GENERIC;
	}
	HRESULT SendTo(DPNID, const DPN_BUFFER_DESC*, DWORD, DWORD, void*, DPNHANDLE*, DWORD) { return DPNERR_GENERIC; }
	HRESULT GetSendQueueInfo(DPNID, DWORD*, DWORD*, DWORD) { return DPNERR_GENERIC; }
	HRESULT Host(const DPN_APPLICATION_DESC*, IDirectPlay8Address**, DWORD, const void*, const void*, void*, DWORD)
	{
		return DPNERR_GENERIC;
	}
	HRESULT SetPeerInfo(const DPN_PLAYER_INFO*, PVOID, DPNHANDLE*, DWORD) { return DPNERR_GENERIC; }
	HRESULT GetPeerInfo(DPNID, DPN_PLAYER_INFO*, DWORD*, DWORD) { return DPNERR_GENERIC; }
	HRESULT Close(DWORD) { return DPNERR_GENERIC; }
	HRESULT TerminateSession(void*, DWORD, DWORD) { return DPNERR_GENERIC; }
};

struct IDirectPlay8LobbiedApplication {
	ULONG Release() { return 0; }
	HRESULT Initialize(PVOID, PFNDPNMESSAGEHANDLER, DPNHANDLE*, DWORD) { return DPNERR_GENERIC; }
	HRESULT Close(DWORD) { return DPNERR_GENERIC; }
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

// No network backend: no objects.
inline HRESULT HostNetworkCreate(const GUID&, const GUID&, void** p_object)
{
	*p_object = NULL;
	return E_NOINTERFACE;
}

#endif // LR2_HOST_NETWORK_DPLAY

#endif // LR2_HOSTNETWORKTYPES_H
