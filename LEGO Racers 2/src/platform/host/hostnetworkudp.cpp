// Host layer, network play without DirectPlay (docs/network-mode.md,
// docs/platform-layer.md stage 10; platform/host/hostnetworktypes.h).
//
// The game's network code (game/recording/controllerrecordingservice.cpp)
// talks to DirectPlay 8. Portable builds give it the part of DirectPlay 8
// it uses, over one UDP socket per copy of the game:
//
// - Host: the session lives on UDP port LR2_NET_PORT (default 2302, as
//   DirectPlay 8). The host answers "who is there" queries while the game
//   accepts them (its ENUM_HOSTS_QUERY handler), and admits players while
//   it accepts them (INDICATE_CONNECT).
// - Find sessions (EnumHosts): a query every second to 127.0.0.1, to the
//   addresses in LR2_NET_HOSTS ("a.b.c.d[:port],..."; the menus have no
//   address field) and, with LR2_NET_LAN=1, to the LAN broadcast address.
// - Join (Connect): the host gives the new player its id and the list of
//   players with their addresses, and tells the others; every copy sends
//   to every other directly (DirectPlay 8's peer-to-peer mesh).
// - Messages: "guaranteed" ones go through a reliable, ordered channel per
//   pair of players (sequence numbers, acknowledgements, resent every
//   100 ms); the others are single datagrams. Sending to everyone also
//   delivers to the sender unless "no loopback" is asked, as DirectPlay.
// - Departure: a player that leaves (Close) or is silent for 8 s is
//   destroyed on every copy; when the host goes, the session ends.
//
// The game's message handler runs on this file's network thread, as it
// runs on DirectPlay's threads in retail; the game queues what it must
// handle on its own thread.
//
// Sockets are bound to 127.0.0.1 unless LR2_NET_LAN=1 (then to every
// interface, which the system's firewall may ask the user about). The
// wire format is this file's own; it is not DirectPlay's. Payloads are the
// game's messages unchanged (native byte order: copies on machines of
// different byte order cannot play together). LR2_NET_LOG names a file
// for a trace.
//
// Without LR2_HOST_NETWORK_UDP (consoles for now) HostNetworkCreate fails
// and the game offers no network play. The retail-matching build and the
// DirectPlay build compile this file to an empty object.
#if defined(_WIN32) && defined(LR2_PORTABLE)
#include <winsock2.h> // before <windows.h> (hostwintypes.h)
#endif

#include "portable.h"

#if LR2_PLATFORM_LAYER

#include "platform/host/hostconfig.h"

#if !LR2_HOST_NETWORK_DPLAY

#include "platform/host/hostnetworktypes.h"

#include <stdlib.h>
#include <string.h>

// --- Address objects (both variants) ---------------------------------------

IDirectPlay8Address::IDirectPlay8Address() : m_references(1), m_ipv4(0), m_port(0)
{
	memset(&m_provider, 0, sizeof(m_provider));
}

HRESULT STDMETHODCALLTYPE IDirectPlay8Address::QueryInterface(const GUID&, void** p_object)
{
	*p_object = NULL;
	return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE IDirectPlay8Address::AddRef()
{
	return (ULONG) ++m_references;
}

ULONG STDMETHODCALLTYPE IDirectPlay8Address::Release()
{
	LONG count = --m_references;
	if (count <= 0) {
		delete this;
		return 0;
	}
	return (ULONG) count;
}

HRESULT IDirectPlay8Address::SetSP(const GUID* p_provider)
{
	m_provider = *p_provider;
	return DPN_OK;
}

HRESULT IDirectPlay8Address::Duplicate(IDirectPlay8Address** p_copy)
{
	IDirectPlay8Address* copy = new IDirectPlay8Address();
	copy->m_provider = m_provider;
	copy->m_ipv4 = m_ipv4;
	copy->m_port = m_port;
	*p_copy = copy;
	return DPN_OK;
}

// --- Lobby connection (both variants): never launched by a lobby ----------

IDirectPlay8LobbiedApplication::IDirectPlay8LobbiedApplication() : m_references(1)
{
}

HRESULT STDMETHODCALLTYPE IDirectPlay8LobbiedApplication::QueryInterface(const GUID&, void** p_object)
{
	*p_object = NULL;
	return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE IDirectPlay8LobbiedApplication::AddRef()
{
	return (ULONG) ++m_references;
}

ULONG STDMETHODCALLTYPE IDirectPlay8LobbiedApplication::Release()
{
	LONG count = --m_references;
	if (count <= 0) {
		delete this;
		return 0;
	}
	return (ULONG) count;
}

HRESULT IDirectPlay8LobbiedApplication::Initialize(PVOID, PFNDPNMESSAGEHANDLER, DPNHANDLE* p_handle, DWORD)
{
	if (p_handle != NULL) {
		*p_handle = 0; // not started by a lobby
	}
	return DPN_OK;
}

HRESULT IDirectPlay8LobbiedApplication::Close(DWORD)
{
	return DPN_OK;
}

#if LR2_HOST_NETWORK_UDP

#include "platform/host/hostclock.h"
#include "platform/host/hostthread.h"

#include <stdarg.h>
#include <stdio.h>

#if defined(_WIN32)
#include <ws2tcpip.h>
typedef SOCKET HostSocket;
#define HOST_INVALID_SOCKET INVALID_SOCKET
#define HostCloseSocket closesocket
typedef int HostSockLen;
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
typedef int HostSocket;
#define HOST_INVALID_SOCKET (-1)
#define HostCloseSocket close
typedef socklen_t HostSockLen;
#endif

// DirectPlay 8 values this file implements (the SDK's).
#define DPNID_ALL_PLAYERS_GROUP 0
#define DPNSEND_SYNC 0x80000000
#define DPNSEND_NOCOMPLETE 0x0002
#define DPNSEND_GUARANTEED 0x0008
#define DPNSEND_NOLOOPBACK 0x0020
#define DPNPLAYER_LOCAL 0x0002
#define DPNPLAYER_HOST 0x0004
#define DPNERR_INVALIDPLAYER ((HRESULT) 0x80158390L)
#define DPNERR_HOSTREJECTEDCONNECTION ((HRESULT) 0x80158260L)
#define DPNERR_NORESPONSE ((HRESULT) 0x80158430L)
#define DPNERR_NOCONNECTION ((HRESULT) 0x80158360L)
#define DPNERR_INVALIDPARAM E_INVALIDARG
#define DPNERR_NOTREADY ((HRESULT) 0x80158440L)

typedef struct _DPNMSG_ENUM_HOSTS_QUERY {
	DWORD dwSize;
	IDirectPlay8Address* pAddressSender;
	IDirectPlay8Address* pAddressDevice;
	PVOID pvReceivedData;
	DWORD dwReceivedDataSize;
	DWORD dwMaxResponseDataSize;
	PVOID pvResponseData;
	DWORD dwResponseDataSize;
	PVOID pvResponseContext;
} DPNMSG_ENUM_HOSTS_QUERY;

typedef struct _DPNMSG_INDICATE_CONNECT {
	DWORD dwSize;
	PVOID pvUserConnectData;
	DWORD dwUserConnectDataSize;
	PVOID pvReplyData;
	DWORD dwReplyDataSize;
	PVOID pvReplyContext;
	PVOID pvPlayerContext;
	IDirectPlay8Address* pAddressPlayer;
	IDirectPlay8Address* pAddressDevice;
} DPNMSG_INDICATE_CONNECT;

typedef struct _DPNMSG_TERMINATE_SESSION {
	DWORD dwSize;
	HRESULT hResultCode;
	PVOID pvTerminateData;
	DWORD dwTerminateDataSize;
} DPNMSG_TERMINATE_SESSION;

// TCP/IP's provider id: the game looks for it (EnumerateServiceProviders).
static const GUID g_tcpProvider = {0xebfe7ba0, 0xd162, 0x11d2, {0xae, 0x0f, 0x00, 0x60, 0x97, 0xb0, 0x14, 0x11}};
static WCHAR g_tcpProviderName[] = {'U', 'D', 'P', ' ', '(', 'T', 'C', 'P', '/', 'I', 'P', ')', 0};
static WCHAR g_deviceName[] = {'D', 'e', 'f', 'a', 'u', 'l', 't', 0};

// --- Wire format --------------------------------------------------------
//
// Every datagram: "L2", version, kind, then big-endian words: session token
// (0 before joining), sender id (0 when none), and for kinds that need it
// a sequence number; then the kind's body.

enum {
	e_wireVersion = 1,
	e_maxDatagram = 1400,
	e_maxPlayers = 8,
	e_nameChars = 32,
	e_maxPayload = e_maxDatagram - 16,
	e_defaultPort = 2302,
	e_resendMs = 100,
	e_giveUpMs = 10000,
	e_pingMs = 500,
	e_silentMs = 8000,
	e_enumMs = 1000,
	e_connectRetryMs = 500,
	e_connectGiveUpMs = 6000,
	e_unackedLimit = 256
};

enum WireKind {
	e_kindEnumQuery = 1,    // body: application guid
	e_kindEnumResponse = 2, // body: instance, application, max, current, name
	e_kindConnect = 3,      // body: application, instance, nonce, name
	e_kindAccept = 4,       // body: nonce, your id, host id, count, players
	e_kindReject = 5,       // body: nonce
	e_kindReliable = 6,     // seq; body: inner kind byte + inner body
	e_kindAck = 7,          // seq: the highest in-order sequence received
	e_kindUnreliable = 8,   // body: game data
	e_kindPing = 9,
	e_kindLeave = 10,    // the sender leaves
	e_kindTerminate = 11 // the host ends the session
};

enum InnerKind {
	e_innerData = 1,      // game data
	e_innerAddPlayer = 2, // id, address, name
	e_innerRemovePlayer = 3
};

struct WireWriter {
	LegoU8 m_bytes[e_maxDatagram];
	LegoU32 m_size;
	LegoBool32 m_overflow;

	WireWriter() : m_size(0), m_overflow(FALSE) {}
	void Byte(LegoU32 p_value)
	{
		if (m_size + 1 > sizeof(m_bytes)) {
			m_overflow = TRUE;
			return;
		}
		m_bytes[m_size++] = (LegoU8) p_value;
	}
	void Word(LegoU32 p_value)
	{
		Byte(p_value >> 24);
		Byte(p_value >> 16);
		Byte(p_value >> 8);
		Byte(p_value);
	}
	void Bytes(const void* p_data, LegoU32 p_size)
	{
		if (m_size + p_size > sizeof(m_bytes)) {
			m_overflow = TRUE;
			return;
		}
		memcpy(m_bytes + m_size, p_data, p_size);
		m_size += p_size;
	}
	void Guid(const GUID& p_guid)
	{
		Word(p_guid.Data1);
		Byte(p_guid.Data2 >> 8);
		Byte(p_guid.Data2);
		Byte(p_guid.Data3 >> 8);
		Byte(p_guid.Data3);
		Bytes(p_guid.Data4, 8);
	}
	void Name(const WCHAR* p_name)
	{
		LegoU32 length = 0;
		while (p_name != NULL && p_name[length] != 0 && length < e_nameChars - 1) {
			++length;
		}
		Byte(length);
		for (LegoU32 index = 0; index < length; ++index) {
			Byte(p_name[index] >> 8);
			Byte(p_name[index]);
		}
	}
};

struct WireReader {
	const LegoU8* m_bytes;
	LegoU32 m_size;
	LegoU32 m_offset;
	LegoBool32 m_short;

	WireReader(const LegoU8* p_bytes, LegoU32 p_size) : m_bytes(p_bytes), m_size(p_size), m_offset(0), m_short(FALSE) {}
	LegoU32 Byte()
	{
		if (m_offset + 1 > m_size) {
			m_short = TRUE;
			return 0;
		}
		return m_bytes[m_offset++];
	}
	LegoU32 Word()
	{
		LegoU32 value = Byte() << 24;
		value |= Byte() << 16;
		value |= Byte() << 8;
		return value | Byte();
	}
	void Guid(GUID* p_guid)
	{
		p_guid->Data1 = (DWORD) Word();
		p_guid->Data2 = (WORD) ((Byte() << 8) | Byte());
		p_guid->Data3 = (WORD) ((Byte() << 8) | Byte());
		for (LegoS32 index = 0; index < 8; ++index) {
			p_guid->Data4[index] = (LegoU8) Byte();
		}
	}
	void Name(WCHAR* p_name)
	{
		LegoU32 length = Byte();
		if (length > e_nameChars - 1) {
			length = e_nameChars - 1;
		}
		for (LegoU32 index = 0; index < length; ++index) {
			LegoU32 high = Byte();
			p_name[index] = (WCHAR) ((high << 8) | Byte());
		}
		p_name[length] = 0;
	}
	const LegoU8* Rest(LegoU32* p_size)
	{
		*p_size = m_offset <= m_size ? m_size - m_offset : 0;
		return m_bytes + m_offset;
	}
};

// --- Peer state ---------------------------------------------------------

struct PendingSend {
	PendingSend* m_next;
	LegoU32 m_sequence;
	LegoU32 m_firstSent;
	LegoU32 m_lastSent;
	LegoU32 m_size; // the whole datagram
	LegoU32 m_payloadSize;
	LegoU8 m_bytes[e_maxDatagram];
};

struct HeldReceive {
	HeldReceive* m_next;
	LegoU32 m_sequence;
	LegoU32 m_size; // inner kind + body
	LegoU8 m_bytes[e_maxDatagram];
};

struct RemotePlayer {
	DPNID m_id;
	LegoU32 m_ipv4;
	LegoU32 m_port;
	WCHAR m_name[e_nameChars];
	LegoU32 m_lastHeard;
	LegoU32 m_lastSentTo;
	LegoU32 m_nextSendSequence;
	LegoU32 m_nextReceiveSequence;
	PendingSend* m_unacked;
	LegoU32 m_unackedCount;
	LegoU32 m_unackedBytes;
	HeldReceive* m_held;
};

// An event for the game's handler, delivered by the network thread (or by
// Close) without the state lock held.
struct NetworkEvent {
	NetworkEvent* m_next;
	DWORD m_id;
	union {
		DPNMSG_CREATE_PLAYER m_create;
		DPNMSG_DESTROY_PLAYER m_destroy;
		DPNMSG_CONNECT_COMPLETE m_connect;
		DPNMSG_SEND_COMPLETE m_sendComplete;
		DPNMSG_TERMINATE_SESSION m_terminate;
		DPNMSG_RECEIVE m_receive;
	} m_message;
	LegoU32 m_size;
	LegoU8 m_data[1]; // receive data follows
};

struct HostNetworkPeerState {
	PVOID m_context;
	PFNDPNMESSAGEHANDLER m_handler;
	HostMutex* m_lock;
	HostThread* m_thread;
	volatile LegoS32 m_stop;
	HostSocket m_socket;
	LegoBool32 m_lan;
	LegoU32 m_basePort;
	LegoU32 m_boundPort;
	FILE* m_log;

	// Session.
	LegoS32 m_role; // 0 none, 1 host, 2 joining, 3 joined
	LegoU32 m_token;
	DPNID m_myId;
	DPNID m_hostId;
	DPNID m_nextId;
	WCHAR m_myName[e_nameChars];
	WCHAR m_sessionName[e_nameChars * 2];
	GUID m_application;
	GUID m_instance;
	LegoU32 m_maxPlayers;
	RemotePlayer m_players[e_maxPlayers]; // the others
	LegoS32 m_playerCount;

	// Finding sessions.
	LegoBool32 m_enumerating;
	DPNHANDLE m_enumHandle;
	PVOID m_enumContext;
	LegoU32 m_lastEnum;
	GUID m_enumApplication;

	// Joining.
	DPNHANDLE m_connectHandle;
	PVOID m_connectContext;
	LegoU32 m_connectNonce;
	LegoU32 m_connectIpv4;
	LegoU32 m_connectPort;
	LegoU32 m_connectStarted;
	LegoU32 m_connectLastSent;

	// Accepted joins (a lost acceptance is sent again for the same nonce).
	LegoU32 m_acceptedNonce[e_maxPlayers];
	DPNID m_acceptedId[e_maxPlayers];

	LegoU32 m_nextHandle;
	NetworkEvent* m_events;
	NetworkEvent* m_lastEvent;
};

static LegoBool32 g_socketsStarted = FALSE;

static void Trace(HostNetworkPeerState* p_state, const LegoChar* p_format, ...)
{
	if (p_state->m_log == NULL) {
		return;
	}
	va_list arguments;
	va_start(arguments, p_format);
	fprintf(p_state->m_log, "[%u] ", (unsigned) HostReadMilliseconds());
	vfprintf(p_state->m_log, p_format, arguments);
	fputc('\n', p_state->m_log);
	fflush(p_state->m_log);
	va_end(arguments);
}

static LegoU32 ReadEnvironmentNumber(const LegoChar* p_name, LegoU32 p_default)
{
	const LegoChar* text = getenv(p_name);
	if (text == NULL || *text == '\0') {
		return p_default;
	}
	return (LegoU32) strtoul(text, NULL, 0);
}

static LegoU32 NewToken()
{
	LegoU32 value = HostReadMilliseconds() * 2654435761u;
	value ^= (LegoU32) (size_t) &value;
	value ^= (LegoU32) rand() << 16;
	return value != 0 ? value : 1;
}

// --- Sockets ------------------------------------------------------------

static LegoBool32 StartSockets()
{
#if defined(_WIN32)
	if (!g_socketsStarted) {
		WSADATA data;
		if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
			return FALSE;
		}
	}
#endif
	g_socketsStarted = TRUE;
	return TRUE;
}

static void FillAddress(sockaddr_in* p_address, LegoU32 p_ipv4, LegoU32 p_port)
{
	memset(p_address, 0, sizeof(*p_address));
	p_address->sin_family = AF_INET;
	p_address->sin_addr.s_addr = htonl(p_ipv4);
	p_address->sin_port = htons((unsigned short) p_port);
}

// Opens the socket on p_port (0: any free port). Locked.
static LegoBool32 OpenSocket(HostNetworkPeerState* p_state, LegoU32 p_port)
{
	if (p_state->m_socket != HOST_INVALID_SOCKET) {
		return p_port == 0 || p_port == p_state->m_boundPort;
	}
	HostSocket handle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (handle == HOST_INVALID_SOCKET) {
		return FALSE;
	}
	sockaddr_in address;
	FillAddress(&address, p_state->m_lan ? INADDR_ANY : INADDR_LOOPBACK, p_port);
	if (bind(handle, (sockaddr*) &address, sizeof(address)) != 0) {
		Trace(p_state, "bind to port %u failed", (unsigned) p_port);
		HostCloseSocket(handle);
		return FALSE;
	}
	HostSockLen length = sizeof(address);
	getsockname(handle, (sockaddr*) &address, &length);
	p_state->m_boundPort = ntohs(address.sin_port);
#if defined(_WIN32)
	u_long nonBlocking = 1;
	ioctlsocket(handle, FIONBIO, &nonBlocking);
	// No "connection reset" errors from receive after a datagram to a port
	// nobody listens on (a copy that has quit).
	BOOL reportReset = FALSE;
	DWORD returned = 0;
	WSAIoctl(handle, SIO_UDP_CONNRESET, &reportReset, sizeof(reportReset), NULL, 0, &returned, NULL, NULL);
#else
	fcntl(handle, F_SETFL, fcntl(handle, F_GETFL, 0) | O_NONBLOCK);
#endif
	if (p_state->m_lan) {
		int enable = 1;
		setsockopt(handle, SOL_SOCKET, SO_BROADCAST, (const char*) &enable, sizeof(enable));
	}
	p_state->m_socket = handle;
	Trace(p_state, "socket on port %u%s", (unsigned) p_state->m_boundPort, p_state->m_lan ? " (LAN)" : "");
	return TRUE;
}

static void SendDatagram(
	HostNetworkPeerState* p_state,
	LegoU32 p_ipv4,
	LegoU32 p_port,
	const LegoU8* p_bytes,
	LegoU32 p_size
)
{
	if (p_state->m_socket == HOST_INVALID_SOCKET) {
		return;
	}
	sockaddr_in address;
	FillAddress(&address, p_ipv4, p_port);
	sendto(p_state->m_socket, (const char*) p_bytes, (int) p_size, 0, (const sockaddr*) &address, sizeof(address));
}

static void BeginDatagram(WireWriter* p_writer, HostNetworkPeerState* p_state, LegoU32 p_kind, LegoU32 p_token)
{
	p_writer->Byte('L');
	p_writer->Byte('2');
	p_writer->Byte(e_wireVersion);
	p_writer->Byte(p_kind);
	p_writer->Word(p_token);
	p_writer->Word(p_state->m_myId);
}

// --- Events -------------------------------------------------------------

static NetworkEvent* NewEvent(DWORD p_id, LegoU32 p_dataSize)
{
	NetworkEvent* event = (NetworkEvent*) calloc(1, sizeof(NetworkEvent) + p_dataSize);
	event->m_id = p_id;
	event->m_size = p_dataSize;
	return event;
}

// Locked.
static void PostEvent(HostNetworkPeerState* p_state, NetworkEvent* p_event)
{
	p_event->m_next = NULL;
	if (p_state->m_lastEvent != NULL) {
		p_state->m_lastEvent->m_next = p_event;
	}
	else {
		p_state->m_events = p_event;
	}
	p_state->m_lastEvent = p_event;
}

static void PostCreatePlayer(HostNetworkPeerState* p_state, DPNID p_id)
{
	NetworkEvent* event = NewEvent(DPN_MSGID_CREATE_PLAYER, 0);
	event->m_message.m_create.dwSize = sizeof(DPNMSG_CREATE_PLAYER);
	event->m_message.m_create.dpnidPlayer = p_id;
	PostEvent(p_state, event);
}

static void PostDestroyPlayer(HostNetworkPeerState* p_state, DPNID p_id, DWORD p_reason)
{
	NetworkEvent* event = NewEvent(DPN_MSGID_DESTROY_PLAYER, 0);
	event->m_message.m_destroy.dwSize = sizeof(DPNMSG_DESTROY_PLAYER);
	event->m_message.m_destroy.dpnidPlayer = p_id;
	event->m_message.m_destroy.dwReason = p_reason;
	PostEvent(p_state, event);
}

static void PostReceive(HostNetworkPeerState* p_state, DPNID p_sender, const LegoU8* p_data, LegoU32 p_size)
{
	NetworkEvent* event = NewEvent(DPN_MSGID_RECEIVE, p_size);
	memcpy(event->m_data, p_data, p_size);
	event->m_message.m_receive.dwSize = sizeof(DPNMSG_RECEIVE);
	event->m_message.m_receive.dpnidSender = p_sender;
	event->m_message.m_receive.pReceiveData = event->m_data;
	event->m_message.m_receive.dwReceiveDataSize = p_size;
	PostEvent(p_state, event);
}

static void PostConnectComplete(HostNetworkPeerState* p_state, HRESULT p_result)
{
	NetworkEvent* event = NewEvent(DPN_MSGID_CONNECT_COMPLETE, 0);
	event->m_message.m_connect.dwSize = sizeof(DPNMSG_CONNECT_COMPLETE);
	event->m_message.m_connect.hAsyncOp = p_state->m_connectHandle;
	event->m_message.m_connect.pvUserContext = p_state->m_connectContext;
	event->m_message.m_connect.hResultCode = p_result;
	PostEvent(p_state, event);
}

static void PostTerminate(HostNetworkPeerState* p_state, HRESULT p_result)
{
	NetworkEvent* event = NewEvent(DPN_MSGID_TERMINATE_SESSION, 0);
	event->m_message.m_terminate.dwSize = sizeof(DPNMSG_TERMINATE_SESSION);
	event->m_message.m_terminate.hResultCode = p_result;
	PostEvent(p_state, event);
}

// Delivers the queued events (not locked: the handler may call back).
static void DeliverEvents(HostNetworkPeerState* p_state)
{
	for (;;) {
		HostLockMutex(p_state->m_lock);
		NetworkEvent* event = p_state->m_events;
		if (event != NULL) {
			p_state->m_events = event->m_next;
			if (p_state->m_events == NULL) {
				p_state->m_lastEvent = NULL;
			}
		}
		HostUnlockMutex(p_state->m_lock);
		if (event == NULL) {
			return;
		}
		if (p_state->m_log != NULL) {
			DWORD detail = 0;
			if (event->m_id == DPN_MSGID_RECEIVE && event->m_size >= 12) {
				memcpy(&detail, event->m_data + 8, 4); // the game's first word, after its packet header
			}
			else if (event->m_id == DPN_MSGID_CREATE_PLAYER || event->m_id == DPN_MSGID_DESTROY_PLAYER) {
				detail = event->m_message.m_create.dpnidPlayer;
			}
			else if (event->m_id == DPN_MSGID_CONNECT_COMPLETE) {
				detail = (DWORD) event->m_message.m_connect.hResultCode;
			}
			if (event->m_id != DPN_MSGID_SEND_COMPLETE) {
				Trace(p_state, "event %04x %08x", (unsigned) (event->m_id & 0xffff), (unsigned) detail);
			}
		}
		if (p_state->m_handler != NULL) {
			p_state->m_handler(p_state->m_context, event->m_id, &event->m_message);
		}
		free(event);
	}
}

// --- Players ------------------------------------------------------------

static RemotePlayer* FindPlayer(HostNetworkPeerState* p_state, DPNID p_id)
{
	for (LegoS32 index = 0; index < p_state->m_playerCount; ++index) {
		if (p_state->m_players[index].m_id == p_id) {
			return &p_state->m_players[index];
		}
	}
	return NULL;
}

static RemotePlayer* FindPlayerByAddress(HostNetworkPeerState* p_state, LegoU32 p_ipv4, LegoU32 p_port)
{
	for (LegoS32 index = 0; index < p_state->m_playerCount; ++index) {
		RemotePlayer* player = &p_state->m_players[index];
		if (player->m_ipv4 == p_ipv4 && player->m_port == p_port) {
			return player;
		}
	}
	return NULL;
}

static RemotePlayer* AddPlayer(
	HostNetworkPeerState* p_state,
	DPNID p_id,
	LegoU32 p_ipv4,
	LegoU32 p_port,
	const WCHAR* p_name
)
{
	if (p_state->m_playerCount >= e_maxPlayers) {
		return NULL;
	}
	RemotePlayer* player = &p_state->m_players[p_state->m_playerCount++];
	memset(player, 0, sizeof(*player));
	player->m_id = p_id;
	player->m_ipv4 = p_ipv4;
	player->m_port = p_port;
	for (LegoS32 index = 0; index < e_nameChars - 1 && p_name != NULL && p_name[index] != 0; ++index) {
		player->m_name[index] = p_name[index];
	}
	player->m_lastHeard = HostReadMilliseconds();
	player->m_nextSendSequence = 1;
	player->m_nextReceiveSequence = 1;
	return player;
}

static void FreePlayerQueues(RemotePlayer* p_player)
{
	while (p_player->m_unacked != NULL) {
		PendingSend* next = p_player->m_unacked->m_next;
		free(p_player->m_unacked);
		p_player->m_unacked = next;
	}
	while (p_player->m_held != NULL) {
		HeldReceive* next = p_player->m_held->m_next;
		free(p_player->m_held);
		p_player->m_held = next;
	}
	p_player->m_unackedCount = 0;
	p_player->m_unackedBytes = 0;
}

static void RemovePlayerAt(HostNetworkPeerState* p_state, LegoS32 p_index)
{
	FreePlayerQueues(&p_state->m_players[p_index]);
	for (LegoS32 index = p_index; index + 1 < p_state->m_playerCount; ++index) {
		p_state->m_players[index] = p_state->m_players[index + 1];
	}
	--p_state->m_playerCount;
}

// --- Sending ------------------------------------------------------------

// Locked. Queues and sends one reliable datagram to a player.
static LegoBool32 SendReliable(
	HostNetworkPeerState* p_state,
	RemotePlayer* p_player,
	LegoU32 p_inner,
	const LegoU8* p_body,
	LegoU32 p_size
)
{
	if (p_player->m_unackedCount >= e_unackedLimit) {
		return FALSE;
	}
	WireWriter writer;
	BeginDatagram(&writer, p_state, e_kindReliable, p_state->m_token);
	LegoU32 sequence = p_player->m_nextSendSequence++;
	writer.Word(sequence);
	writer.Byte(p_inner);
	writer.Bytes(p_body, p_size);
	if (writer.m_overflow) {
		return FALSE;
	}
	PendingSend* pending = (PendingSend*) malloc(sizeof(PendingSend));
	pending->m_next = NULL;
	pending->m_sequence = sequence;
	pending->m_firstSent = pending->m_lastSent = HostReadMilliseconds();
	pending->m_size = writer.m_size;
	pending->m_payloadSize = p_size;
	memcpy(pending->m_bytes, writer.m_bytes, writer.m_size);
	PendingSend** tail = &p_player->m_unacked;
	while (*tail != NULL) {
		tail = &(*tail)->m_next;
	}
	*tail = pending;
	++p_player->m_unackedCount;
	p_player->m_unackedBytes += p_size;
	p_player->m_lastSentTo = pending->m_lastSent;
	SendDatagram(p_state, p_player->m_ipv4, p_player->m_port, writer.m_bytes, writer.m_size);
	return TRUE;
}

static void SendUnreliable(HostNetworkPeerState* p_state, RemotePlayer* p_player, const LegoU8* p_body, LegoU32 p_size)
{
	WireWriter writer;
	BeginDatagram(&writer, p_state, e_kindUnreliable, p_state->m_token);
	writer.Bytes(p_body, p_size);
	if (writer.m_overflow) {
		return;
	}
	p_player->m_lastSentTo = HostReadMilliseconds();
	SendDatagram(p_state, p_player->m_ipv4, p_player->m_port, writer.m_bytes, writer.m_size);
}

static void SendSimple(HostNetworkPeerState* p_state, RemotePlayer* p_player, LegoU32 p_kind, LegoU32 p_word)
{
	WireWriter writer;
	BeginDatagram(&writer, p_state, p_kind, p_state->m_token);
	writer.Word(p_word);
	p_player->m_lastSentTo = HostReadMilliseconds();
	SendDatagram(p_state, p_player->m_ipv4, p_player->m_port, writer.m_bytes, writer.m_size);
}

static void WritePlayerEntry(WireWriter* p_writer, DPNID p_id, LegoU32 p_ipv4, LegoU32 p_port, const WCHAR* p_name)
{
	p_writer->Word(p_id);
	p_writer->Word(p_ipv4);
	p_writer->Word(p_port);
	p_writer->Name(p_name);
}

// The host tells everyone (but the new player) about a new player.
static void AnnouncePlayer(HostNetworkPeerState* p_state, RemotePlayer* p_new)
{
	WireWriter body;
	WritePlayerEntry(&body, p_new->m_id, p_new->m_ipv4, p_new->m_port, p_new->m_name);
	for (LegoS32 index = 0; index < p_state->m_playerCount; ++index) {
		RemotePlayer* player = &p_state->m_players[index];
		if (player != p_new) {
			SendReliable(p_state, player, e_innerAddPlayer, body.m_bytes, body.m_size);
		}
	}
}

// Locked: a player is gone (left, silent, removed by the host).
static void DropPlayer(HostNetworkPeerState* p_state, DPNID p_id, LegoBool32 p_tellOthers)
{
	for (LegoS32 index = 0; index < p_state->m_playerCount; ++index) {
		if (p_state->m_players[index].m_id != p_id) {
			continue;
		}
		Trace(p_state, "player %08x gone", (unsigned) p_id);
		RemovePlayerAt(p_state, index);
		PostDestroyPlayer(p_state, p_id, 0);
		if (p_tellOthers && p_state->m_role == 1) {
			WireWriter body;
			body.Word(p_id);
			for (LegoS32 other = 0; other < p_state->m_playerCount; ++other) {
				SendReliable(p_state, &p_state->m_players[other], e_innerRemovePlayer, body.m_bytes, body.m_size);
			}
		}
		return;
	}
}

// Locked: the session ends here (the host left, or was silent).
static void EndSession(HostNetworkPeerState* p_state, HRESULT p_reason)
{
	while (p_state->m_playerCount > 0) {
		DPNID id = p_state->m_players[p_state->m_playerCount - 1].m_id;
		RemovePlayerAt(p_state, p_state->m_playerCount - 1);
		PostDestroyPlayer(p_state, id, 0);
	}
	if (p_state->m_myId != 0) {
		PostDestroyPlayer(p_state, p_state->m_myId, 0);
	}
	PostTerminate(p_state, p_reason);
	p_state->m_role = 0;
	p_state->m_myId = 0;
	p_state->m_hostId = 0;
	p_state->m_token = 0;
}

// --- Receiving ----------------------------------------------------------

static void HandleReliableInner(
	HostNetworkPeerState* p_state,
	RemotePlayer* p_from,
	const LegoU8* p_bytes,
	LegoU32 p_size
)
{
	if (p_size < 1) {
		return;
	}
	WireReader reader(p_bytes + 1, p_size - 1);
	switch (p_bytes[0]) {
	case e_innerData:
		PostReceive(p_state, p_from->m_id, p_bytes + 1, p_size - 1);
		break;
	case e_innerAddPlayer: {
		if (p_from->m_id != p_state->m_hostId) {
			break;
		}
		DPNID id = reader.Word();
		LegoU32 ipv4 = reader.Word();
		LegoU32 port = reader.Word();
		WCHAR name[e_nameChars];
		reader.Name(name);
		if (!reader.m_short && id != p_state->m_myId && FindPlayer(p_state, id) == NULL &&
			AddPlayer(p_state, id, ipv4, port, name) != NULL) {
			Trace(p_state, "player %08x joined at port %u", (unsigned) id, (unsigned) port);
			PostCreatePlayer(p_state, id);
		}
		break;
	}
	case e_innerRemovePlayer:
		if (p_from->m_id == p_state->m_hostId) {
			DPNID id = reader.Word();
			if (id == p_state->m_myId) {
				EndSession(p_state, DPNERR_NOCONNECTION);
			}
			else {
				DropPlayer(p_state, id, FALSE);
			}
		}
		break;
	}
}

static void HandleReliable(
	HostNetworkPeerState* p_state,
	RemotePlayer* p_from,
	LegoU32 p_sequence,
	const LegoU8* p_bytes,
	LegoU32 p_size
)
{
	if (p_sequence >= p_from->m_nextReceiveSequence && p_sequence < p_from->m_nextReceiveSequence + 1024) {
		if (p_sequence == p_from->m_nextReceiveSequence) {
			LegoU32 playerId = p_from->m_id;
			++p_from->m_nextReceiveSequence;
			HandleReliableInner(p_state, p_from, p_bytes, p_size);
			// The handler may have removed players: find this one again.
			p_from = FindPlayer(p_state, playerId);
			while (p_from != NULL) {
				HeldReceive** link = &p_from->m_held;
				while (*link != NULL && (*link)->m_sequence != p_from->m_nextReceiveSequence) {
					link = &(*link)->m_next;
				}
				if (*link == NULL) {
					break;
				}
				HeldReceive* held = *link;
				*link = held->m_next;
				++p_from->m_nextReceiveSequence;
				HandleReliableInner(p_state, p_from, held->m_bytes, held->m_size);
				free(held);
				p_from = FindPlayer(p_state, playerId);
			}
		}
		else {
			LegoBool32 known = FALSE;
			for (HeldReceive* held = p_from->m_held; held != NULL; held = held->m_next) {
				known |= held->m_sequence == p_sequence;
			}
			if (!known && p_size <= e_maxDatagram) {
				HeldReceive* held = (HeldReceive*) malloc(sizeof(HeldReceive));
				held->m_sequence = p_sequence;
				held->m_size = p_size;
				memcpy(held->m_bytes, p_bytes, p_size);
				held->m_next = p_from->m_held;
				p_from->m_held = held;
			}
		}
	}
	if (p_from != NULL) {
		SendSimple(p_state, p_from, e_kindAck, p_from->m_nextReceiveSequence - 1);
	}
}

static void HandleAck(RemotePlayer* p_from, LegoU32 p_sequence)
{
	while (p_from->m_unacked != NULL && p_from->m_unacked->m_sequence <= p_sequence) {
		PendingSend* done = p_from->m_unacked;
		p_from->m_unacked = done->m_next;
		--p_from->m_unackedCount;
		p_from->m_unackedBytes -= done->m_payloadSize;
		free(done);
	}
}

static void SendEnumResponse(HostNetworkPeerState* p_state, LegoU32 p_ipv4, LegoU32 p_port)
{
	WireWriter writer;
	BeginDatagram(&writer, p_state, e_kindEnumResponse, 0);
	writer.Guid(p_state->m_instance);
	writer.Guid(p_state->m_application);
	writer.Word(p_state->m_maxPlayers);
	writer.Word((LegoU32) p_state->m_playerCount + 1);
	writer.Name(p_state->m_sessionName);
	SendDatagram(p_state, p_ipv4, p_port, writer.m_bytes, writer.m_size);
}

static void SendAccept(HostNetworkPeerState* p_state, LegoU32 p_nonce, DPNID p_id, LegoU32 p_ipv4, LegoU32 p_port)
{
	WireWriter writer;
	BeginDatagram(&writer, p_state, e_kindAccept, p_state->m_token);
	writer.Word(p_nonce);
	writer.Word(p_id);
	writer.Word(p_state->m_hostId);
	writer.Byte((LegoU32) p_state->m_playerCount);                       // the others, the new one included
	WritePlayerEntry(&writer, p_state->m_myId, 0, 0, p_state->m_myName); // the host: reply address
	for (LegoS32 index = 0; index < p_state->m_playerCount; ++index) {
		RemotePlayer* player = &p_state->m_players[index];
		if (player->m_id != p_id) {
			WritePlayerEntry(&writer, player->m_id, player->m_ipv4, player->m_port, player->m_name);
		}
	}
	SendDatagram(p_state, p_ipv4, p_port, writer.m_bytes, writer.m_size);
}

// Locked; the handler is called for the two questions the game answers at
// once (ENUM_HOSTS_QUERY, INDICATE_CONNECT), so the lock is let go then.
static void HandleDatagram(
	HostNetworkPeerState* p_state,
	const LegoU8* p_bytes,
	LegoU32 p_size,
	LegoU32 p_ipv4,
	LegoU32 p_port
)
{
	WireReader reader(p_bytes, p_size);
	if (reader.Byte() != 'L' || reader.Byte() != '2' || reader.Byte() != e_wireVersion) {
		return;
	}
	LegoU32 kind = reader.Byte();
	LegoU32 token = reader.Word();
	DPNID sender = reader.Word();
	if (reader.m_short) {
		return;
	}
	LegoU32 now = HostReadMilliseconds();

	switch (kind) {
	case e_kindEnumQuery: {
		GUID application;
		reader.Guid(&application);
		if (p_state->m_role != 1 || reader.m_short ||
			memcmp(&application, &p_state->m_application, sizeof(GUID)) != 0) {
			return;
		}
		DPNMSG_ENUM_HOSTS_QUERY query;
		memset(&query, 0, sizeof(query));
		query.dwSize = sizeof(query);
		HostUnlockMutex(p_state->m_lock);
		HRESULT answer = p_state->m_handler(p_state->m_context, DPN_MSGID_ENUM_HOSTS_QUERY, &query);
		HostLockMutex(p_state->m_lock);
		if (answer == DPN_OK && p_state->m_role == 1) {
			SendEnumResponse(p_state, p_ipv4, p_port);
		}
		return;
	}
	case e_kindEnumResponse: {
		if (!p_state->m_enumerating) {
			return;
		}
		DPN_APPLICATION_DESC application;
		memset(&application, 0, sizeof(application));
		application.dwSize = sizeof(application);
		reader.Guid(&application.guidInstance);
		reader.Guid(&application.guidApplication);
		application.dwMaxPlayers = reader.Word();
		application.dwCurrentPlayers = reader.Word();
		WCHAR name[e_nameChars];
		reader.Name(name);
		if (reader.m_short || memcmp(&application.guidApplication, &p_state->m_enumApplication, sizeof(GUID)) != 0) {
			return;
		}
		application.pwszSessionName = name;
		IDirectPlay8Address* host = new IDirectPlay8Address();
		host->m_provider = g_tcpProvider;
		host->m_ipv4 = p_ipv4;
		host->m_port = p_port;
		IDirectPlay8Address* device = new IDirectPlay8Address();
		device->m_provider = g_tcpProvider;
		DPNMSG_ENUM_HOSTS_RESPONSE response;
		memset(&response, 0, sizeof(response));
		response.dwSize = sizeof(response);
		response.pAddressSender = host;
		response.pAddressDevice = device;
		response.pApplicationDescription = &application;
		response.pvUserContext = p_state->m_enumContext;
		HostUnlockMutex(p_state->m_lock);
		p_state->m_handler(p_state->m_context, DPN_MSGID_ENUM_HOSTS_RESPONSE, &response);
		HostLockMutex(p_state->m_lock);
		host->Release();
		device->Release();
		return;
	}
	case e_kindConnect: {
		GUID application;
		GUID instance;
		reader.Guid(&application);
		reader.Guid(&instance);
		LegoU32 nonce = reader.Word();
		WCHAR name[e_nameChars];
		reader.Name(name);
		if (p_state->m_role != 1 || reader.m_short ||
			memcmp(&application, &p_state->m_application, sizeof(GUID)) != 0) {
			return;
		}
		for (LegoS32 index = 0; index < e_maxPlayers; ++index) {
			if (p_state->m_acceptedNonce[index] == nonce && nonce != 0) {
				RemotePlayer* player = FindPlayer(p_state, p_state->m_acceptedId[index]);
				if (player != NULL) {
					SendAccept(p_state, nonce, player->m_id, p_ipv4, p_port); // the first was lost
				}
				return;
			}
		}
		LegoBool32 full = (LegoU32) p_state->m_playerCount + 1 >= p_state->m_maxPlayers ||
						  p_state->m_playerCount >= e_maxPlayers ||
						  FindPlayerByAddress(p_state, p_ipv4, p_port) != NULL;
		HRESULT answer = E_FAIL;
		if (!full) {
			DPNMSG_INDICATE_CONNECT indication;
			memset(&indication, 0, sizeof(indication));
			indication.dwSize = sizeof(indication);
			HostUnlockMutex(p_state->m_lock);
			answer = p_state->m_handler(p_state->m_context, DPN_MSGID_INDICATE_CONNECT, &indication);
			HostLockMutex(p_state->m_lock);
		}
		if (answer != DPN_OK || p_state->m_role != 1) {
			WireWriter writer;
			BeginDatagram(&writer, p_state, e_kindReject, 0);
			writer.Word(nonce);
			SendDatagram(p_state, p_ipv4, p_port, writer.m_bytes, writer.m_size);
			Trace(p_state, "join from port %u refused", (unsigned) p_port);
			return;
		}
		DPNID id = p_state->m_nextId++;
		RemotePlayer* player = AddPlayer(p_state, id, p_ipv4, p_port, name);
		if (player == NULL) {
			return;
		}
		for (LegoS32 index = e_maxPlayers - 1; index > 0; --index) {
			p_state->m_acceptedNonce[index] = p_state->m_acceptedNonce[index - 1];
			p_state->m_acceptedId[index] = p_state->m_acceptedId[index - 1];
		}
		p_state->m_acceptedNonce[0] = nonce;
		p_state->m_acceptedId[0] = id;
		Trace(p_state, "player %08x joins from port %u", (unsigned) id, (unsigned) p_port);
		SendAccept(p_state, nonce, id, p_ipv4, p_port);
		AnnouncePlayer(p_state, player);
		PostCreatePlayer(p_state, id);
		return;
	}
	case e_kindAccept: {
		LegoU32 nonce = reader.Word();
		if (p_state->m_role != 2 || nonce != p_state->m_connectNonce) {
			return;
		}
		DPNID myId = reader.Word();
		DPNID hostId = reader.Word();
		LegoU32 count = reader.Byte();
		if (reader.m_short || count > e_maxPlayers) {
			return;
		}
		p_state->m_token = token;
		p_state->m_myId = myId;
		p_state->m_hostId = hostId;
		p_state->m_playerCount = 0;
		for (LegoU32 index = 0; index < count; ++index) {
			DPNID id = reader.Word();
			LegoU32 ipv4 = reader.Word();
			LegoU32 port = reader.Word();
			WCHAR name[e_nameChars];
			reader.Name(name);
			if (reader.m_short) {
				break;
			}
			if (id == hostId) {
				ipv4 = p_ipv4; // the host: where the acceptance came from
				port = p_port;
			}
			AddPlayer(p_state, id, ipv4, port, name);
		}
		p_state->m_role = 3;
		Trace(
			p_state,
			"joined as %08x, host %08x, %d others",
			(unsigned) myId,
			(unsigned) hostId,
			p_state->m_playerCount
		);
		// The host first, the others in joining order, then me (the same
		// order as on the host, so the game numbers its players alike).
		for (LegoS32 index = 0; index < p_state->m_playerCount; ++index) {
			PostCreatePlayer(p_state, p_state->m_players[index].m_id);
		}
		PostCreatePlayer(p_state, myId);
		PostConnectComplete(p_state, DPN_OK);
		return;
	}
	case e_kindReject: {
		if (p_state->m_role == 2 && reader.Word() == p_state->m_connectNonce) {
			p_state->m_role = 0;
			Trace(p_state, "join refused");
			PostConnectComplete(p_state, DPNERR_HOSTREJECTEDCONNECTION);
		}
		return;
	}
	}

	// Session traffic: from a known player of this session.
	if (token == 0 || token != p_state->m_token || p_state->m_role < 1 || p_state->m_role == 2) {
		return;
	}
	RemotePlayer* from = FindPlayer(p_state, sender);
	if (from == NULL) {
		return;
	}
	from->m_lastHeard = now;
	switch (kind) {
	case e_kindReliable: {
		LegoU32 sequence = reader.Word();
		LegoU32 size;
		const LegoU8* body = reader.Rest(&size);
		if (!reader.m_short) {
			HandleReliable(p_state, from, sequence, body, size);
		}
		break;
	}
	case e_kindAck:
		HandleAck(from, reader.Word());
		break;
	case e_kindUnreliable: {
		LegoU32 size;
		const LegoU8* body = reader.Rest(&size);
		PostReceive(p_state, from->m_id, body, size);
		break;
	}
	case e_kindLeave:
		DropPlayer(p_state, sender, TRUE);
		break;
	case e_kindTerminate:
		if (sender == p_state->m_hostId) {
			Trace(p_state, "the host ended the session");
			EndSession(p_state, DPN_OK);
		}
		break;
	}
}

// Locked: resends, keep-alives, silent players, session searches and joins.
static void RunTimers(HostNetworkPeerState* p_state)
{
	LegoU32 now = HostReadMilliseconds();
	if (p_state->m_role == 1 || p_state->m_role == 3) {
		for (LegoS32 index = 0; index < p_state->m_playerCount; ++index) {
			RemotePlayer* player = &p_state->m_players[index];
			LegoBool32 lost = now - player->m_lastHeard > e_silentMs;
			for (PendingSend* pending = player->m_unacked; pending != NULL && !lost; pending = pending->m_next) {
				if (now - pending->m_firstSent > e_giveUpMs) {
					lost = TRUE;
				}
				else if (now - pending->m_lastSent >= e_resendMs) {
					pending->m_lastSent = now;
					player->m_lastSentTo = now;
					SendDatagram(p_state, player->m_ipv4, player->m_port, pending->m_bytes, pending->m_size);
				}
			}
			if (lost) {
				DPNID id = player->m_id;
				if (id == p_state->m_hostId) {
					Trace(p_state, "lost the host");
					EndSession(p_state, DPNERR_NOCONNECTION);
					return;
				}
				DropPlayer(p_state, id, TRUE);
				--index;
				continue;
			}
			if (now - player->m_lastSentTo >= e_pingMs) {
				SendSimple(p_state, player, e_kindPing, 0);
			}
		}
	}
	if (p_state->m_enumerating && now - p_state->m_lastEnum >= e_enumMs) {
		p_state->m_lastEnum = now;
		WireWriter writer;
		BeginDatagram(&writer, p_state, e_kindEnumQuery, 0);
		writer.Guid(p_state->m_enumApplication);
		SendDatagram(p_state, INADDR_LOOPBACK, p_state->m_basePort, writer.m_bytes, writer.m_size);
		if (p_state->m_lan) {
			SendDatagram(p_state, INADDR_BROADCAST, p_state->m_basePort, writer.m_bytes, writer.m_size);
		}
		const LegoChar* hosts = getenv("LR2_NET_HOSTS");
		while (hosts != NULL && *hosts != '\0') {
			LegoChar item[64];
			LegoU32 length = 0;
			while (hosts[length] != '\0' && hosts[length] != ',' && length < sizeof(item) - 1) {
				item[length] = hosts[length];
				++length;
			}
			item[length] = '\0';
			hosts += length;
			if (*hosts == ',') {
				++hosts;
			}
			LegoU32 port = p_state->m_basePort;
			LegoChar* colon = strchr(item, ':');
			if (colon != NULL) {
				*colon = '\0';
				port = (LegoU32) strtoul(colon + 1, NULL, 10);
			}
			unsigned long ipv4 = inet_addr(item);
			if (ipv4 != INADDR_NONE) {
				SendDatagram(p_state, ntohl((LegoU32) ipv4), port, writer.m_bytes, writer.m_size);
			}
		}
	}
	if (p_state->m_role == 2) {
		if (now - p_state->m_connectStarted > e_connectGiveUpMs) {
			p_state->m_role = 0;
			Trace(p_state, "no answer from the host");
			PostConnectComplete(p_state, DPNERR_NORESPONSE);
		}
		else if (now - p_state->m_connectLastSent >= e_connectRetryMs) {
			p_state->m_connectLastSent = now;
			WireWriter writer;
			BeginDatagram(&writer, p_state, e_kindConnect, 0);
			writer.Guid(p_state->m_application);
			writer.Guid(p_state->m_instance);
			writer.Word(p_state->m_connectNonce);
			writer.Name(p_state->m_myName);
			SendDatagram(p_state, p_state->m_connectIpv4, p_state->m_connectPort, writer.m_bytes, writer.m_size);
		}
	}
}

static LegoU32 NetworkThread(void* p_user)
{
	HostNetworkPeerState* state = (HostNetworkPeerState*) p_user;
	LegoU8 buffer[2048];
	while (state->m_stop == 0) {
		HostLockMutex(state->m_lock);
		HostSocket handle = state->m_socket;
		HostUnlockMutex(state->m_lock);
		if (handle == HOST_INVALID_SOCKET) {
			HostSleep(10);
		}
		else {
			fd_set readable;
			FD_ZERO(&readable);
			FD_SET(handle, &readable);
			timeval wait;
			wait.tv_sec = 0;
			wait.tv_usec = 10000;
			select((int) handle + 1, &readable, NULL, NULL, &wait);
			HostLockMutex(state->m_lock);
			for (;;) {
				sockaddr_in from;
				HostSockLen length = sizeof(from);
				int received = recvfrom(state->m_socket, (char*) buffer, sizeof(buffer), 0, (sockaddr*) &from, &length);
				if (received <= 0) {
					break; // nothing more now (or an ICMP "port unreachable" on Windows)
				}
				HandleDatagram(state, buffer, (LegoU32) received, ntohl(from.sin_addr.s_addr), ntohs(from.sin_port));
				if (state->m_socket == HOST_INVALID_SOCKET) {
					break;
				}
			}
			HostUnlockMutex(state->m_lock);
		}
		HostLockMutex(state->m_lock);
		RunTimers(state);
		HostUnlockMutex(state->m_lock);
		DeliverEvents(state);
	}
	return 0;
}

// --- The peer -----------------------------------------------------------

IDirectPlay8Peer::IDirectPlay8Peer() : m_references(1)
{
	m_state = (HostNetworkPeerState*) calloc(1, sizeof(HostNetworkPeerState));
	m_state->m_socket = HOST_INVALID_SOCKET;
	m_state->m_lock = HostCreateMutex();
	m_state->m_nextHandle = 0x100;
	const LegoChar* log = getenv("LR2_NET_LOG");
	if (log != NULL && *log != '\0') {
		m_state->m_log = fopen(log, "a");
	}
}

IDirectPlay8Peer::~IDirectPlay8Peer()
{
	Close(0);
	if (m_state->m_log != NULL) {
		fclose(m_state->m_log);
	}
	HostDestroyMutex(m_state->m_lock);
	free(m_state);
}

HRESULT STDMETHODCALLTYPE IDirectPlay8Peer::QueryInterface(const GUID&, void** p_object)
{
	*p_object = NULL;
	return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE IDirectPlay8Peer::AddRef()
{
	return (ULONG) ++m_references;
}

ULONG STDMETHODCALLTYPE IDirectPlay8Peer::Release()
{
	LONG count = --m_references;
	if (count <= 0) {
		delete this;
		return 0;
	}
	return (ULONG) count;
}

HRESULT IDirectPlay8Peer::Initialize(PVOID p_context, PFNDPNMESSAGEHANDLER p_handler, DWORD)
{
	HostNetworkPeerState* state = m_state;
	if (p_handler == NULL) {
		return DPNERR_INVALIDPARAM;
	}
	if (state->m_thread != NULL) {
		return DPNERR_GENERIC; // DPNERR_ALREADYINITIALIZED
	}
	if (!StartSockets()) {
		return DPNERR_GENERIC;
	}
	state->m_context = p_context;
	state->m_handler = p_handler;
	state->m_lan = ReadEnvironmentNumber("LR2_NET_LAN", 0) != 0;
	state->m_basePort = ReadEnvironmentNumber("LR2_NET_PORT", e_defaultPort);
	state->m_stop = 0;
	state->m_thread = HostCreateThread(NetworkThread, state, 0);
	return state->m_thread != NULL ? DPN_OK : DPNERR_GENERIC;
}

HRESULT IDirectPlay8Peer::EnumServiceProviders(
	const GUID* p_provider,
	const GUID*,
	DPN_SERVICE_PROVIDER_INFO* p_output,
	DWORD* p_bytes,
	DWORD* p_count,
	DWORD
)
{
	// One provider (TCP/IP: what the game looks for) with one device.
	DWORD needed = sizeof(DPN_SERVICE_PROVIDER_INFO);
	if (p_output == NULL || *p_bytes < needed) {
		*p_bytes = needed;
		*p_count = 1;
		return DPNERR_BUFFERTOOSMALL;
	}
	memset(p_output, 0, needed);
	if (p_provider == NULL) {
		p_output->guid = g_tcpProvider;
		p_output->pwszName = g_tcpProviderName;
	}
	else {
		if (memcmp(p_provider, &g_tcpProvider, sizeof(GUID)) != 0) {
			*p_count = 0;
			return DPNERR_GENERIC; // DPNERR_DOESNOTEXIST
		}
		p_output->guid = g_tcpProvider;
		p_output->pwszName = g_deviceName;
	}
	*p_count = 1;
	return DPN_OK;
}

HRESULT IDirectPlay8Peer::EnumHosts(
	DPN_APPLICATION_DESC* p_application,
	IDirectPlay8Address*,
	IDirectPlay8Address*,
	PVOID,
	DWORD,
	DWORD,
	DWORD,
	DWORD,
	PVOID p_context,
	DPNHANDLE* p_handle,
	DWORD
)
{
	HostNetworkPeerState* state = m_state;
	if (state->m_thread == NULL) {
		return DPNERR_NOTREADY;
	}
	HostLockMutex(state->m_lock);
	if (state->m_role == 1 || !OpenSocket(state, 0)) {
		HostUnlockMutex(state->m_lock);
		return DPNERR_GENERIC;
	}
	state->m_enumerating = TRUE;
	state->m_enumApplication = p_application->guidApplication;
	state->m_enumContext = p_context;
	state->m_enumHandle = state->m_nextHandle++;
	state->m_lastEnum = HostReadMilliseconds() - e_enumMs; // ask at once
	if (p_handle != NULL) {
		*p_handle = state->m_enumHandle;
	}
	HostUnlockMutex(state->m_lock);
	return DPNSUCCESS_PENDING;
}

HRESULT IDirectPlay8Peer::CancelAsyncOperation(DPNHANDLE p_handle, DWORD)
{
	HostNetworkPeerState* state = m_state;
	HostLockMutex(state->m_lock);
	if (p_handle == 0 || p_handle == state->m_enumHandle) {
		state->m_enumerating = FALSE;
	}
	if ((p_handle == 0 || p_handle == state->m_connectHandle) && state->m_role == 2) {
		state->m_role = 0;
		PostConnectComplete(state, E_ABORT); // DPNERR_USERCANCEL
	}
	HostUnlockMutex(state->m_lock);
	return DPN_OK;
}

HRESULT IDirectPlay8Peer::Connect(
	const DPN_APPLICATION_DESC* p_application,
	IDirectPlay8Address* p_host,
	IDirectPlay8Address*,
	const void*,
	const void*,
	const void*,
	DWORD,
	void*,
	void* p_asyncContext,
	DPNHANDLE* p_handle,
	DWORD
)
{
	HostNetworkPeerState* state = m_state;
	if (state->m_thread == NULL || p_host == NULL || p_host->m_port == 0) {
		return DPNERR_INVALIDPARAM;
	}
	HostLockMutex(state->m_lock);
	if (state->m_role != 0 || !OpenSocket(state, 0)) {
		HostUnlockMutex(state->m_lock);
		return DPNERR_GENERIC;
	}
	state->m_enumerating = FALSE;
	state->m_role = 2;
	state->m_application = p_application->guidApplication;
	state->m_instance = p_application->guidInstance;
	state->m_connectHandle = state->m_nextHandle++;
	state->m_connectContext = p_asyncContext;
	state->m_connectNonce = NewToken();
	state->m_connectIpv4 = p_host->m_ipv4;
	state->m_connectPort = p_host->m_port;
	state->m_connectStarted = HostReadMilliseconds();
	state->m_connectLastSent = state->m_connectStarted - e_connectRetryMs; // at once
	if (p_handle != NULL) {
		*p_handle = state->m_connectHandle;
	}
	Trace(state, "joining port %u", (unsigned) p_host->m_port);
	HostUnlockMutex(state->m_lock);
	return DPNSUCCESS_PENDING;
}

HRESULT IDirectPlay8Peer::SendTo(
	DPNID p_target,
	const DPN_BUFFER_DESC* p_buffers,
	DWORD p_bufferCount,
	DWORD,
	void* p_context,
	DPNHANDLE* p_handle,
	DWORD p_flags
)
{
	HostNetworkPeerState* state = m_state;
	LegoU8 data[e_maxPayload];
	LegoU32 size = 0;
	for (DWORD index = 0; index < p_bufferCount; ++index) {
		if (size + p_buffers[index].dwBufferSize > sizeof(data)) {
			return DPNERR_INVALIDPARAM; // DirectPlay would split it; the game never sends this much
		}
		memcpy(data + size, p_buffers[index].pBufferData, p_buffers[index].dwBufferSize);
		size += p_buffers[index].dwBufferSize;
	}

	HostLockMutex(state->m_lock);
	if (state->m_log != NULL && size >= 12) {
		DWORD first;
		memcpy(&first, data + 8, 4);
		Trace(
			state,
			"send %08x to %08x flags %x (%u bytes)",
			(unsigned) first,
			(unsigned) p_target,
			(unsigned) p_flags,
			(unsigned) size
		);
	}
	if (state->m_role != 1 && state->m_role != 3) {
		HostUnlockMutex(state->m_lock);
		return DPNERR_NOCONNECTION;
	}
	LegoBool32 toSelf;
	LegoBool32 known = TRUE;
	if (p_target == DPNID_ALL_PLAYERS_GROUP) {
		toSelf = (p_flags & DPNSEND_NOLOOPBACK) == 0;
		for (LegoS32 index = 0; index < state->m_playerCount; ++index) {
			RemotePlayer* player = &state->m_players[index];
			if (p_flags & DPNSEND_GUARANTEED) {
				SendReliable(state, player, e_innerData, data, size);
			}
			else {
				SendUnreliable(state, player, data, size);
			}
		}
	}
	else if (p_target == state->m_myId) {
		toSelf = TRUE;
	}
	else {
		toSelf = FALSE;
		RemotePlayer* player = FindPlayer(state, p_target);
		if (player == NULL) {
			known = FALSE;
		}
		else if (p_flags & DPNSEND_GUARANTEED) {
			SendReliable(state, player, e_innerData, data, size);
		}
		else {
			SendUnreliable(state, player, data, size);
		}
	}
	if (!known) {
		HostUnlockMutex(state->m_lock);
		return DPNERR_INVALIDPLAYER;
	}
	if (toSelf) {
		PostReceive(state, state->m_myId, data, size);
	}
	DPNHANDLE handle = state->m_nextHandle++;
	if (p_handle != NULL) {
		*p_handle = handle;
	}
	if ((p_flags & DPNSEND_SYNC) != 0) {
		HostUnlockMutex(state->m_lock);
		return DPN_OK;
	}
	if ((p_flags & DPNSEND_NOCOMPLETE) == 0) {
		NetworkEvent* event = NewEvent(DPN_MSGID_SEND_COMPLETE, 0);
		event->m_message.m_sendComplete.dwSize = sizeof(DPNMSG_SEND_COMPLETE);
		event->m_message.m_sendComplete.hAsyncOp = handle;
		event->m_message.m_sendComplete.pvUserContext = p_context;
		event->m_message.m_sendComplete.hResultCode = DPN_OK;
		PostEvent(state, event);
	}
	HostUnlockMutex(state->m_lock);
	return DPNSUCCESS_PENDING;
}

HRESULT IDirectPlay8Peer::GetSendQueueInfo(DPNID p_player, DWORD* p_messages, DWORD* p_bytes, DWORD)
{
	HostNetworkPeerState* state = m_state;
	DWORD messages = 0;
	DWORD bytes = 0;
	HostLockMutex(state->m_lock);
	for (LegoS32 index = 0; index < state->m_playerCount; ++index) {
		RemotePlayer* player = &state->m_players[index];
		if (p_player == DPNID_ALL_PLAYERS_GROUP || p_player == state->m_myId || p_player == player->m_id) {
			messages += player->m_unackedCount;
			bytes += player->m_unackedBytes;
		}
	}
	HostUnlockMutex(state->m_lock);
	if (p_messages != NULL) {
		*p_messages = messages;
	}
	if (p_bytes != NULL) {
		*p_bytes = bytes;
	}
	return DPN_OK;
}

HRESULT IDirectPlay8Peer::Host(
	const DPN_APPLICATION_DESC* p_application,
	IDirectPlay8Address**,
	DWORD,
	const void*,
	const void*,
	void*,
	DWORD
)
{
	HostNetworkPeerState* state = m_state;
	if (state->m_thread == NULL) {
		return DPNERR_NOTREADY;
	}
	HostLockMutex(state->m_lock);
	if (state->m_role != 0 || !OpenSocket(state, state->m_basePort)) {
		HostUnlockMutex(state->m_lock);
		return DPNERR_GENERIC; // the port is taken: another copy hosts already
	}
	state->m_enumerating = FALSE;
	state->m_role = 1;
	state->m_token = NewToken();
	state->m_myId = 0x00010001;
	state->m_hostId = state->m_myId;
	state->m_nextId = state->m_myId + 1;
	state->m_playerCount = 0;
	state->m_application = p_application->guidApplication;
	state->m_instance = p_application->guidApplication;
	state->m_instance.Data1 ^= state->m_token;
	state->m_maxPlayers = p_application->dwMaxPlayers != 0 ? p_application->dwMaxPlayers : e_maxPlayers;
	memset(state->m_sessionName, 0, sizeof(state->m_sessionName));
	for (LegoS32 index = 0; p_application->pwszSessionName != NULL && p_application->pwszSessionName[index] != 0 &&
							index < e_nameChars - 1;
		 ++index) {
		state->m_sessionName[index] = p_application->pwszSessionName[index];
	}
	memset(state->m_acceptedNonce, 0, sizeof(state->m_acceptedNonce));
	PostCreatePlayer(state, state->m_myId);
	Trace(state, "hosting on port %u", (unsigned) state->m_boundPort);
	HostUnlockMutex(state->m_lock);
	return DPN_OK;
}

HRESULT IDirectPlay8Peer::SetPeerInfo(const DPN_PLAYER_INFO* p_info, PVOID, DPNHANDLE*, DWORD)
{
	HostNetworkPeerState* state = m_state;
	HostLockMutex(state->m_lock);
	memset(state->m_myName, 0, sizeof(state->m_myName));
	if ((p_info->dwInfoFlags & DPNINFO_NAME) != 0 && p_info->pwszName != NULL) {
		for (LegoS32 index = 0; index < e_nameChars - 1 && p_info->pwszName[index] != 0; ++index) {
			state->m_myName[index] = p_info->pwszName[index];
		}
	}
	HostUnlockMutex(state->m_lock);
	return DPN_OK;
}

HRESULT IDirectPlay8Peer::GetPeerInfo(DPNID p_player, DPN_PLAYER_INFO* p_info, DWORD* p_bytes, DWORD)
{
	HostNetworkPeerState* state = m_state;
	HostLockMutex(state->m_lock);
	const WCHAR* name;
	DWORD flags = 0;
	if (p_player != 0 && p_player == state->m_myId) {
		name = state->m_myName;
		flags |= DPNPLAYER_LOCAL;
	}
	else {
		RemotePlayer* player = FindPlayer(state, p_player);
		if (player == NULL) {
			HostUnlockMutex(state->m_lock);
			return DPNERR_INVALIDPLAYER;
		}
		name = player->m_name;
	}
	if (p_player == state->m_hostId) {
		flags |= DPNPLAYER_HOST;
	}
	LegoU32 length = 0;
	while (name[length] != 0) {
		++length;
	}
	DWORD needed = sizeof(DPN_PLAYER_INFO) + (length + 1) * sizeof(WCHAR);
	if (p_info == NULL || *p_bytes < needed) {
		*p_bytes = needed;
		HostUnlockMutex(state->m_lock);
		return DPNERR_BUFFERTOOSMALL;
	}
	WCHAR* text = (WCHAR*) (p_info + 1);
	memcpy(text, name, (length + 1) * sizeof(WCHAR));
	p_info->dwInfoFlags = DPNINFO_NAME;
	p_info->pwszName = text;
	p_info->pvData = NULL;
	p_info->dwDataSize = 0;
	p_info->dwPlayerFlags = flags;
	HostUnlockMutex(state->m_lock);
	return DPN_OK;
}

HRESULT IDirectPlay8Peer::TerminateSession(void*, DWORD, DWORD)
{
	HostNetworkPeerState* state = m_state;
	HostLockMutex(state->m_lock);
	if (state->m_role == 1) {
		for (LegoS32 index = 0; index < state->m_playerCount; ++index) {
			RemotePlayer* player = &state->m_players[index];
			for (LegoS32 copy = 0; copy < 3; ++copy) {
				SendSimple(state, player, e_kindTerminate, 0);
			}
		}
	}
	HostUnlockMutex(state->m_lock);
	return DPN_OK;
}

HRESULT IDirectPlay8Peer::Close(DWORD)
{
	HostNetworkPeerState* state = m_state;
	if (state->m_thread == NULL) {
		return DPN_OK;
	}
	HostLockMutex(state->m_lock);
	// Tell the others (three copies: no answer is awaited).
	for (LegoS32 index = 0; index < state->m_playerCount; ++index) {
		for (LegoS32 copy = 0; copy < 3; ++copy) {
			SendSimple(state, &state->m_players[index], state->m_role == 1 ? e_kindTerminate : e_kindLeave, 0);
		}
	}
	HostUnlockMutex(state->m_lock);

	state->m_stop = 1;
	HostJoinThread(state->m_thread);
	state->m_thread = NULL;

	// As DirectPlay's Close: every player is destroyed before it returns.
	HostLockMutex(state->m_lock);
	if (state->m_role == 2) {
		PostConnectComplete(state, E_ABORT);
	}
	while (state->m_playerCount > 0) {
		DPNID id = state->m_players[state->m_playerCount - 1].m_id;
		RemovePlayerAt(state, state->m_playerCount - 1);
		PostDestroyPlayer(state, id, 0);
	}
	if (state->m_myId != 0) {
		PostDestroyPlayer(state, state->m_myId, 0);
	}
	if (state->m_socket != HOST_INVALID_SOCKET) {
		HostCloseSocket(state->m_socket);
		state->m_socket = HOST_INVALID_SOCKET;
	}
	state->m_role = 0;
	state->m_myId = 0;
	state->m_hostId = 0;
	state->m_token = 0;
	state->m_enumerating = FALSE;
	HostUnlockMutex(state->m_lock);
	DeliverEvents(state);
	state->m_handler = NULL;
	Trace(state, "closed");
	return DPN_OK;
}

HRESULT HostNetworkCreate(const GUID& p_class, const GUID&, void** p_object)
{
	if (memcmp(&p_class, &CLSID_DirectPlay8Peer, sizeof(GUID)) == 0) {
		*p_object = new IDirectPlay8Peer();
	}
	else if (memcmp(&p_class, &CLSID_DirectPlay8Address, sizeof(GUID)) == 0) {
		*p_object = new IDirectPlay8Address();
	}
	else if (memcmp(&p_class, &CLSID_DirectPlay8LobbiedApplication, sizeof(GUID)) == 0) {
		*p_object = new IDirectPlay8LobbiedApplication();
	}
	else {
		*p_object = NULL;
		return E_NOINTERFACE;
	}
	return S_OK;
}

#else // !LR2_HOST_NETWORK_UDP: no network backend, no objects

IDirectPlay8Peer::IDirectPlay8Peer() : m_references(1), m_state(NULL)
{
}

IDirectPlay8Peer::~IDirectPlay8Peer()
{
}

HRESULT STDMETHODCALLTYPE IDirectPlay8Peer::QueryInterface(const GUID&, void** p_object)
{
	*p_object = NULL;
	return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE IDirectPlay8Peer::AddRef()
{
	return (ULONG) ++m_references;
}

ULONG STDMETHODCALLTYPE IDirectPlay8Peer::Release()
{
	LONG count = --m_references;
	if (count <= 0) {
		delete this;
		return 0;
	}
	return (ULONG) count;
}

HRESULT IDirectPlay8Peer::Initialize(PVOID, PFNDPNMESSAGEHANDLER, DWORD)
{
	return DPNERR_GENERIC;
}

HRESULT IDirectPlay8Peer::EnumServiceProviders(
	const GUID*,
	const GUID*,
	DPN_SERVICE_PROVIDER_INFO*,
	DWORD*,
	DWORD*,
	DWORD
)
{
	return DPNERR_GENERIC;
}

HRESULT IDirectPlay8Peer::EnumHosts(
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

HRESULT IDirectPlay8Peer::CancelAsyncOperation(DPNHANDLE, DWORD)
{
	return DPNERR_GENERIC;
}

HRESULT IDirectPlay8Peer::Connect(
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

HRESULT IDirectPlay8Peer::SendTo(DPNID, const DPN_BUFFER_DESC*, DWORD, DWORD, void*, DPNHANDLE*, DWORD)
{
	return DPNERR_GENERIC;
}

HRESULT IDirectPlay8Peer::GetSendQueueInfo(DPNID, DWORD*, DWORD*, DWORD)
{
	return DPNERR_GENERIC;
}

HRESULT IDirectPlay8Peer::Host(
	const DPN_APPLICATION_DESC*,
	IDirectPlay8Address**,
	DWORD,
	const void*,
	const void*,
	void*,
	DWORD
)
{
	return DPNERR_GENERIC;
}

HRESULT IDirectPlay8Peer::SetPeerInfo(const DPN_PLAYER_INFO*, PVOID, DPNHANDLE*, DWORD)
{
	return DPNERR_GENERIC;
}

HRESULT IDirectPlay8Peer::GetPeerInfo(DPNID, DPN_PLAYER_INFO*, DWORD*, DWORD)
{
	return DPNERR_GENERIC;
}

HRESULT IDirectPlay8Peer::Close(DWORD)
{
	return DPNERR_GENERIC;
}

HRESULT IDirectPlay8Peer::TerminateSession(void*, DWORD, DWORD)
{
	return DPNERR_GENERIC;
}

HRESULT HostNetworkCreate(const GUID&, const GUID&, void** p_object)
{
	*p_object = NULL;
	return E_NOINTERFACE;
}

#endif // LR2_HOST_NETWORK_UDP

#endif // !LR2_HOST_NETWORK_DPLAY

#endif // LR2_PLATFORM_LAYER
