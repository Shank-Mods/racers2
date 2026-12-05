// The UDP stand-in for DirectPlay 8 (src/platform/host/hostnetworkudp.cpp)
// with three peers in one process over 127.0.0.1: host, find the session,
// join, player lists, sends (reliable and not, to one, to everyone, with and
// without loopback), refused joins, leaving and the end of the session.
// Prints "FAIL ..." lines and "failures N"; exit status = failures.
// Built and run by tests/test_network_udp.py.
#include "portable.h"
#include "platform/host/hostclock.h"
#include "platform/host/hostnetworktypes.h"
#include "platform/host/hostthread.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DPNSEND_GUARANTEED 0x0008
#define DPNSEND_NOLOOPBACK 0x0020
#define DPNPLAYER_LOCAL 0x0002
#define DPNPLAYER_HOST 0x0004

static int g_failures = 0;

static void Check(int p_condition, const char* p_what)
{
	printf("%s %s\n", p_condition ? "ok  " : "FAIL", p_what);
	if (!p_condition) {
		++g_failures;
	}
}

// What one peer's handler saw (the network thread writes, the test reads).
struct Seen {
	HostMutex* m_lock;
	int m_accept; // the answer to "who is there" and "may I join"
	int m_queries;
	int m_indications;
	DPNID m_created[16];
	int m_createdCount;
	DPNID m_destroyed[16];
	int m_destroyedCount;
	int m_connectCompletes;
	HRESULT m_connectResult;
	int m_sendCompletes;
	int m_terminated;
	int m_sessions;
	IDirectPlay8Address* m_sessionAddress;
	DPN_APPLICATION_DESC m_session;
	char m_sessionName[64];
	int m_received;
	DPNID m_lastSender;
	unsigned m_lastData[4];
	DWORD m_lastSize;
};

static HRESULT WINAPI Handler(PVOID p_context, DWORD p_id, PVOID p_message)
{
	Seen* seen = (Seen*) p_context;
	HRESULT result = DPN_OK;
	HostLockMutex(seen->m_lock);
	switch (p_id) {
	case DPN_MSGID_ENUM_HOSTS_QUERY:
		++seen->m_queries;
		result = seen->m_accept ? DPN_OK : E_FAIL;
		break;
	case DPN_MSGID_INDICATE_CONNECT:
		++seen->m_indications;
		result = seen->m_accept ? DPN_OK : E_FAIL;
		break;
	case DPN_MSGID_ENUM_HOSTS_RESPONSE: {
		DPNMSG_ENUM_HOSTS_RESPONSE* response = (DPNMSG_ENUM_HOSTS_RESPONSE*) p_message;
		++seen->m_sessions;
		if (seen->m_sessionAddress == NULL) {
			response->pAddressSender->Duplicate(&seen->m_sessionAddress);
			seen->m_session = *response->pApplicationDescription;
			int index = 0;
			for (; response->pApplicationDescription->pwszSessionName[index] != 0 && index < 63; ++index) {
				seen->m_sessionName[index] = (char) response->pApplicationDescription->pwszSessionName[index];
			}
			seen->m_sessionName[index] = 0;
			seen->m_session.pwszSessionName = NULL;
		}
		break;
	}
	case DPN_MSGID_CREATE_PLAYER:
		if (seen->m_createdCount < 16) {
			seen->m_created[seen->m_createdCount++] = ((DPNMSG_CREATE_PLAYER*) p_message)->dpnidPlayer;
		}
		break;
	case DPN_MSGID_DESTROY_PLAYER:
		if (seen->m_destroyedCount < 16) {
			seen->m_destroyed[seen->m_destroyedCount++] = ((DPNMSG_DESTROY_PLAYER*) p_message)->dpnidPlayer;
		}
		break;
	case DPN_MSGID_CONNECT_COMPLETE:
		++seen->m_connectCompletes;
		seen->m_connectResult = ((DPNMSG_CONNECT_COMPLETE*) p_message)->hResultCode;
		break;
	case DPN_MSGID_SEND_COMPLETE:
		++seen->m_sendCompletes;
		break;
	case DPN_MSGID_TERMINATE_SESSION:
		++seen->m_terminated;
		break;
	case DPN_MSGID_RECEIVE: {
		DPNMSG_RECEIVE* receive = (DPNMSG_RECEIVE*) p_message;
		++seen->m_received;
		seen->m_lastSender = receive->dpnidSender;
		seen->m_lastSize = receive->dwReceiveDataSize;
		memset(seen->m_lastData, 0, sizeof(seen->m_lastData));
		memcpy(seen->m_lastData, receive->pReceiveData,
			   receive->dwReceiveDataSize < sizeof(seen->m_lastData) ? receive->dwReceiveDataSize : sizeof(seen->m_lastData));
		break;
	}
	}
	HostUnlockMutex(seen->m_lock);
	return result;
}

static const GUID g_application = {0x12345678, 0x1234, 0x5678, {1, 2, 3, 4, 5, 6, 7, 8}};

// Waits up to p_milliseconds for *p_value to reach p_target.
static int WaitFor(Seen* p_seen, const int* p_value, int p_target, LegoU32 p_milliseconds)
{
	LegoU32 start = HostReadMilliseconds();
	for (;;) {
		HostLockMutex(p_seen->m_lock);
		int value = *p_value;
		HostUnlockMutex(p_seen->m_lock);
		if (value >= p_target) {
			return 1;
		}
		if (HostReadMilliseconds() - start > p_milliseconds) {
			return 0;
		}
		HostSleep(5);
	}
}

static IDirectPlay8Peer* NewPeer(Seen* p_seen)
{
	memset(p_seen, 0, sizeof(*p_seen));
	p_seen->m_lock = HostCreateMutex();
	p_seen->m_accept = 1;
	void* object = NULL;
	HRESULT result = HostNetworkCreate(CLSID_DirectPlay8Peer, IID_IDirectPlay8Peer, &object);
	Check(result == S_OK && object != NULL, "create a peer");
	IDirectPlay8Peer* peer = (IDirectPlay8Peer*) object;
	Check(peer->Initialize(p_seen, Handler, 0) == DPN_OK, "initialise a peer");
	return peer;
}

static DPNID MyId(IDirectPlay8Peer* p_peer, Seen* p_seen)
{
	for (int index = 0; index < p_seen->m_createdCount; ++index) {
		DWORD bytes = 0;
		p_peer->GetPeerInfo(p_seen->m_created[index], NULL, &bytes, 0);
		DPN_PLAYER_INFO* info = (DPN_PLAYER_INFO*) calloc(1, bytes);
		info->dwSize = sizeof(DPN_PLAYER_INFO);
		HRESULT result = p_peer->GetPeerInfo(p_seen->m_created[index], info, &bytes, 0);
		DWORD flags = info->dwPlayerFlags;
		free(info);
		if (result == DPN_OK && (flags & DPNPLAYER_LOCAL) != 0) {
			return p_seen->m_created[index];
		}
	}
	return 0;
}

static HRESULT Send(IDirectPlay8Peer* p_peer, DPNID p_to, unsigned p_word, DWORD p_flags)
{
	unsigned data[4] = {p_word, 2, 3, 4};
	DPN_BUFFER_DESC buffer;
	buffer.dwBufferSize = sizeof(data);
	buffer.pBufferData = (BYTE*) data;
	DPNHANDLE handle = 0;
	return p_peer->SendTo(p_to, &buffer, 1, 0, (void*) 0x55, &handle, p_flags);
}

static void JoinFirstSession(IDirectPlay8Peer* p_peer, Seen* p_seen, const char* p_who)
{
	DPN_APPLICATION_DESC application;
	memset(&application, 0, sizeof(application));
	application.dwSize = sizeof(application);
	application.guidApplication = g_application;
	DPNHANDLE handle = 0;
	char what[128];
	sprintf(what, "%s: find sessions", p_who);
	Check(p_peer->EnumHosts(&application, NULL, NULL, NULL, 0, 0xffffffff, 0, 0xffffffff, NULL, &handle, 0) ==
			  DPNSUCCESS_PENDING,
		  what);
	sprintf(what, "%s: the session is found", p_who);
	Check(WaitFor(p_seen, &p_seen->m_sessions, 1, 3000), what);
	if (p_seen->m_sessionAddress == NULL) {
		return;
	}
	sprintf(what, "%s: its name", p_who);
	Check(strcmp(p_seen->m_sessionName, "ABC's Game") == 0, what);
	p_peer->CancelAsyncOperation(handle, 0);
	sprintf(what, "%s: join", p_who);
	Check(p_peer->Connect(&p_seen->m_session, p_seen->m_sessionAddress, NULL, NULL, NULL, NULL, 0, NULL, NULL,
						  &handle, 0) == DPNSUCCESS_PENDING,
		  what);
	sprintf(what, "%s: joined", p_who);
	Check(WaitFor(p_seen, &p_seen->m_connectCompletes, 1, 3000) && p_seen->m_connectResult == DPN_OK, what);
}

int main()
{
	char port[32];
	sprintf(port, "LR2_NET_PORT=%u", 40000 + (unsigned) (HostReadMilliseconds() % 20000));
	putenv(port);

	Seen hostSeen;
	Seen aSeen;
	Seen bSeen;
	IDirectPlay8Peer* host = NewPeer(&hostSeen);
	IDirectPlay8Peer* a = NewPeer(&aSeen);
	IDirectPlay8Peer* b = NewPeer(&bSeen);

	DWORD bytes = 0;
	DWORD count = 0;
	Check(host->EnumServiceProviders(NULL, NULL, NULL, &bytes, &count, 0) == DPNERR_BUFFERTOOSMALL && count == 1,
		  "one service provider");
	DPN_SERVICE_PROVIDER_INFO* providers = (DPN_SERVICE_PROVIDER_INFO*) calloc(1, bytes);
	Check(host->EnumServiceProviders(NULL, NULL, providers, &bytes, &count, 0) == DPN_OK &&
			  providers[0].guid.Data1 == 0xebfe7ba0,
		  "it is TCP/IP");
	free(providers);

	// Host.
	WCHAR sessionName[] = {'A', 'B', 'C', '\'', 's', ' ', 'G', 'a', 'm', 'e', 0};
	DPN_APPLICATION_DESC application;
	memset(&application, 0, sizeof(application));
	application.dwSize = sizeof(application);
	application.guidApplication = g_application;
	application.dwMaxPlayers = 8;
	application.pwszSessionName = sessionName;
	Check(host->Host(&application, NULL, 1, NULL, NULL, NULL, 0) == DPN_OK, "host a session");
	Check(WaitFor(&hostSeen, &hostSeen.m_createdCount, 1, 1000), "the host's own player");
	DPNID hostId = MyId(host, &hostSeen);
	Check(hostId != 0, "the host's player is local");
	DWORD infoBytes = 0;
	host->GetPeerInfo(hostId, NULL, &infoBytes, 0);
	DPN_PLAYER_INFO* info = (DPN_PLAYER_INFO*) calloc(1, infoBytes);
	info->dwSize = sizeof(DPN_PLAYER_INFO);
	host->GetPeerInfo(hostId, info, &infoBytes, 0);
	Check(info->dwPlayerFlags == (DPNPLAYER_LOCAL | DPNPLAYER_HOST), "the host's player is the host");
	free(info);
	Check(b->Host(&application, NULL, 1, NULL, NULL, NULL, 0) != DPN_OK, "a second host on the same port fails");

	// Join: A, then B.
	JoinFirstSession(a, &aSeen, "A");
	Check(WaitFor(&aSeen, &aSeen.m_createdCount, 2, 1000), "A: two players");
	Check(aSeen.m_created[0] == hostId, "A: the host first");
	DPNID aId = MyId(a, &aSeen);
	Check(aId != 0 && aSeen.m_created[1] == aId, "A: then itself");
	Check(WaitFor(&hostSeen, &hostSeen.m_createdCount, 2, 1000) && hostSeen.m_created[1] == aId, "host: A joined");
	Check(hostSeen.m_indications == 1, "host: asked once");
	JoinFirstSession(b, &bSeen, "B");
	DPNID bId = MyId(b, &bSeen);
	Check(WaitFor(&bSeen, &bSeen.m_createdCount, 3, 1000) && bSeen.m_created[0] == hostId &&
			  bSeen.m_created[1] == aId && bSeen.m_created[2] == bId,
		  "B: host, A, itself");
	Check(WaitFor(&aSeen, &aSeen.m_createdCount, 3, 2000) && aSeen.m_created[2] == bId, "A: B joined");

	// Sends.
	Check(Send(a, hostId, 0x101, DPNSEND_GUARANTEED) == DPNSUCCESS_PENDING, "A sends to the host");
	Check(WaitFor(&hostSeen, &hostSeen.m_received, 1, 1000) && hostSeen.m_lastSender == aId &&
			  hostSeen.m_lastData[0] == 0x101 && hostSeen.m_lastSize == 16,
		  "host: received A's message");
	Check(WaitFor(&aSeen, &aSeen.m_sendCompletes, 1, 1000), "A: send complete");
	Check(Send(host, 0, 0x202, DPNSEND_GUARANTEED) == DPNSUCCESS_PENDING, "the host sends to everyone");
	Check(WaitFor(&hostSeen, &hostSeen.m_received, 2, 1000) && hostSeen.m_lastData[0] == 0x202 &&
			  hostSeen.m_lastSender == hostId,
		  "host: its own copy (loopback)");
	Check(WaitFor(&aSeen, &aSeen.m_received, 1, 1000) && aSeen.m_lastData[0] == 0x202, "A: the host's message");
	Check(WaitFor(&bSeen, &bSeen.m_received, 1, 1000) && bSeen.m_lastData[0] == 0x202, "B: the host's message");
	Check(Send(b, 0, 0x303, DPNSEND_NOLOOPBACK) == DPNSUCCESS_PENDING, "B sends (not guaranteed) to the others");
	Check(WaitFor(&aSeen, &aSeen.m_received, 2, 1000) && aSeen.m_lastData[0] == 0x303 && aSeen.m_lastSender == bId,
		  "A: B's message, directly");
	Check(WaitFor(&hostSeen, &hostSeen.m_received, 3, 1000) && hostSeen.m_lastData[0] == 0x303, "host: B's message");
	HostSleep(100);
	Check(bSeen.m_received == 1, "B: no copy of its own (no loopback)");
	Check(Send(a, bId, 0x404, DPNSEND_GUARANTEED) == DPNSUCCESS_PENDING, "A sends to B");
	Check(WaitFor(&bSeen, &bSeen.m_received, 2, 1000) && bSeen.m_lastData[0] == 0x404, "B: A's message");
	Check(Send(a, aId, 0x505, 0) == DPNSUCCESS_PENDING, "A sends to itself");
	Check(WaitFor(&aSeen, &aSeen.m_received, 3, 1000) && aSeen.m_lastData[0] == 0x505, "A: its own message");
	Check(Send(a, 0x7777, 0x606, 0) != DPNSUCCESS_PENDING, "sending to an unknown player fails");

	// Order of guaranteed messages.
	for (unsigned index = 0; index < 50; ++index) {
		Send(host, aId, 0x1000 + index, DPNSEND_GUARANTEED);
	}
	Check(WaitFor(&aSeen, &aSeen.m_received, 53, 2000) && aSeen.m_lastData[0] == 0x1000 + 49, "50 in a row, in order");
	DWORD queued = 99;
	DWORD queuedBytes = 99;
	HostSleep(200);
	host->GetSendQueueInfo(aId, &queued, &queuedBytes, 0);
	Check(queued == 0 && queuedBytes == 0, "all acknowledged");

	// A closed session: the host refuses.
	Seen cSeen;
	IDirectPlay8Peer* c = NewPeer(&cSeen);
	HostLockMutex(hostSeen.m_lock);
	hostSeen.m_accept = 0;
	HostUnlockMutex(hostSeen.m_lock);
	DPN_APPLICATION_DESC find;
	memset(&find, 0, sizeof(find));
	find.dwSize = sizeof(find);
	find.guidApplication = g_application;
	DPNHANDLE handle = 0;
	c->EnumHosts(&find, NULL, NULL, NULL, 0, 0xffffffff, 0, 0xffffffff, NULL, &handle, 0);
	Check(!WaitFor(&cSeen, &cSeen.m_sessions, 1, 1500), "a locked session is not listed");
	Check(hostSeen.m_queries >= 1, "host: was asked");
	c->Close(0);
	c->Release();

	// Leaving.
	Check(b->Close(0) == DPN_OK, "B leaves");
	Check(bSeen.m_destroyedCount == 3, "B: every player destroyed by Close");
	Check(WaitFor(&hostSeen, &hostSeen.m_destroyedCount, 1, 1000) && hostSeen.m_destroyed[0] == bId, "host: B left");
	Check(WaitFor(&aSeen, &aSeen.m_destroyedCount, 1, 1000) && aSeen.m_destroyed[0] == bId, "A: B left");
	Check(host->TerminateSession(NULL, 0, 0) == DPN_OK && host->Close(0) == DPN_OK, "the host ends the session");
	Check(WaitFor(&aSeen, &aSeen.m_terminated, 1, 1000), "A: the session ended");
	Check(aSeen.m_destroyedCount == 3, "A: the host and itself destroyed too");
	a->Close(0);
	if (aSeen.m_sessionAddress != NULL) {
		aSeen.m_sessionAddress->Release();
	}
	if (bSeen.m_sessionAddress != NULL) {
		bSeen.m_sessionAddress->Release();
	}

	// Start again on the same objects (the game: Close then Initialize).
	Check(host->Initialize(&hostSeen, Handler, 0) == DPN_OK, "initialise again after Close");
	Check(host->Host(&application, NULL, 1, NULL, NULL, NULL, 0) == DPN_OK, "host again on the same port");
	host->Close(0);

	host->Release();
	a->Release();
	b->Release();
	printf("failures %d\n", g_failures);
	return g_failures;
}
