#include <Base/Base.h>
#include "NetClient.h"

#include <ctype.h>
#include <new.h>
#include <stdlib.h>
#include <string.h>

#include "Base/CDataStore.h"
#include "Console/ConsoleClient.h"
#include "Glue/CGlueMgr.h"
#include "Net/NetInternal.h"
#include "ObjectMgrClient/ObjectMgrClient.h"
#include "Os/OsTime.h"

void WowConnectionResponse::WCGlobalLock() {
}

void WowConnectionResponse::WCGlobalUnlock() {
}

void WowConnectionResponse::WCDataReady(WowConnection *conn, DWORD timeStamp, BYTE *data, int len) {
}

void WowConnectionResponse::WCWriteReady(WowConnection *conn) {
}

NODEDECL(NETCLIENTNODE) {
  NETCLIENTNODE() {
  }

  NetClient *client;
};

struct CLIENT_NETSTATS {
  DWORD bytesSent;
  DWORD messagesSent;
  DWORD sendTimestamp;
  DWORD bytesReceived;
  DWORD messagesReceived;
  DWORD receivTimestamp;
  DWORD logTimestamp;
};

struct CLIENTNETGETREALMSDATA {
  void (*fcn)(CDataStore *, LPVOID);
  LPVOID     userData;
  CDataStore data;
};

class NetClientRedirect : public WowConnectionResponse {
  NetClient     *m_owner;
  WowConnection *m_conn;

 public:
  NetClientRedirect(NetClient *owner) {
    m_owner = owner;
    m_conn = NULL;
  }
  NetClientRedirect(const NetClientRedirect &redirect);
  virtual ~NetClientRedirect() {
    if (m_conn) {
      m_conn->SetResponse(0);
      m_conn->Release();
      m_conn = NULL;
    }
  }

  void Connect(LPCSTR host, WORD port) {
    if (m_conn) {
      m_conn->SetResponse(0);
      m_conn->Release();
    }

    m_conn = new (ALLOC(sizeof(WowConnection))) WowConnection(this, 0);
    m_conn->SetType(WOWC_TYPE_STREAM);
    m_conn->Connect(host, port, -1);
  }

  virtual void WCMessageReady(WowConnection *, DWORD, CDataStore *) {
    ASSERT(0);
  }

  virtual void WCConnected(WowConnection *, WowConnection *, DWORD, const NETCONNADDR *) {
  }

  virtual void WCDisconnected(WowConnection *conn, DWORD, const NETCONNADDR *addr) {
    if (m_owner) {
      m_owner->m_redirectHostPort[m_owner->m_redirectBytesRead] = 0;

      char *hostPort = m_owner->m_redirectHostPort;
      char *port = SStrChr(hostPort, ':');
      if (port) {
        *port++ = 0;
        m_owner->m_netState = NS_INITIALIZED;
        m_owner->Connect(m_owner->m_redirectHostPort, atoi(port));
      } else {
        m_owner->m_netState = NS_CONNECTING;
        m_owner->m_netEventQueue->AddEvent(EVENT_ID_NET_CANTCONNECT, conn, m_owner, 0, 0);
      }
    }
  }

  virtual void WCCantConnect(WowConnection *conn, DWORD, const NETCONNADDR *) {
    if (m_owner) {
      m_owner->m_netState = NS_CONNECTING;
      m_owner->m_netEventQueue->AddEvent(EVENT_ID_NET_CANTCONNECT, conn, m_owner, 0, 0);
    }
  }

  virtual void WCDataReady(WowConnection *conn, DWORD, BYTE *data, int bytes) {
    if (m_owner) {
      if (m_owner->m_redirectBytesRead + bytes > 1024) {
        m_conn->Disconnect();
        return;
      }

      memcpy(&m_owner->m_redirectHostPort[m_owner->m_redirectBytesRead], data, bytes);
      m_owner->m_redirectBytesRead += bytes;
    }
  }
};

static LISTDECL(NETCLIENTNODE, s_clientList);
static CLIENT_NETSTATS s_stats;
static HPROPCONTEXT    s_propContext;

static void LogStats() {
  char message[128];

  SStrPrintf(
      message, sizeof(message),
#if !BUILD_PORTABLE
      // %Lu is probably a typo from the original author holding shift or looking at too much float code that day.
      "Client net stats: %Lu bytes sent, %Lu bytes received, %Lu msec elapsed",
#elif defined(__LP64__)
      "Client net stats: %u bytes sent, %u bytes received, %u msec elapsed",
#else
      "Client net stats: %lu bytes sent, %lu bytes received, %lu msec elapsed",
#endif
      s_stats.bytesSent, s_stats.bytesReceived, OsGetAsyncTimeMs() - s_stats.logTimestamp
  );
  ConsoleWrite(message, DEFAULT_COLOR);
}

int NetClient::s_clientCount = 0;

NetClient::NetClient() {
  m_netState = NS_UNINITIALIZED;
  m_netEventQueue = NULL;
  m_serverConnection = NULL;
  m_refCount = 0;
  m_deleteMe = 0;
  m_pingSent = 0;
  m_pingSequence = 0;
  m_bytesSent = 0;
  m_bytesReceived = 0;
  m_connectedTimestamp = 0;
  m_objMgr = NULL;
  m_saveObjMgr = NULL;
  m_redirect = NULL;

  NETCLIENTNODE *node = s_clientList.NewNode(LIST_TAIL, 0, 0);
  node->client = this;
}

NetClient::~NetClient() {
  Destroy();

  ITERATELIST(NETCLIENTNODE, s_clientList, node) {
    if (node->client == this) {
      ITERATE_DELETEANDBREAK
    }
  }
}

static void InitializePropContext() {
  if (PropGetSelectedContext() != s_propContext) {
    PropSelectContext(s_propContext);
  }
}

BOOL NetClient::Initialize() {
  ASSERT(m_netState == NS_UNINITIALIZED);

  if (!s_clientCount) {
    s_propContext = PropGetSelectedContext();
    if (!WowConnection::InitOsNet(0, InitializePropContext, 1, true)) {
      return FALSE;
    }
  }

  ++s_clientCount;

  m_netEventQueue = new (ALLOC(sizeof(NETEVENTQUEUE))) NETEVENTQUEUE(this);
  ASSERT(m_netEventQueue);

  memset(m_handlers, 0, sizeof(m_handlers));
  memset(m_handlerParams, 0, sizeof(m_handlerParams));

  m_serverConnection = new (ALLOC(sizeof(WowConnection))) WowConnection(this, 0);
  ASSERT(m_serverConnection);

  m_netState = NS_INITIALIZED;
  s_stats.logTimestamp = OsGetAsyncTimeMs();
  return TRUE;
}

void NetClient::Destroy() {
  if (m_netState != NS_UNINITIALIZED) {
    Disconnect();

    m_serverConnection->SetResponse(0);
    m_serverConnection->Release();
    m_serverConnection = NULL;

    memset(m_handlers, 0, sizeof(m_handlers));
    memset(m_handlerParams, 0, sizeof(m_handlerParams));

    DEL(m_netEventQueue);
    m_netEventQueue = NULL;

    DELIFUSED(m_redirect);

    --s_clientCount;
    if (!s_clientCount) {
      OsSleep(1);
      WowConnection::DestroyOsNet();
    }

    m_netState = NS_UNINITIALIZED;
    if (!s_clientCount) {
      LogStats();
    }
  }
}

BOOL NetClient::DelayedDelete() {
  BOOL result = FALSE;
  if (m_netState != NS_UNINITIALIZED) {
    Disconnect();
    m_netEventQueue->AddEvent(EVENT_ID_NET_DESTROY, 0, this, 0, 0);
    result = TRUE;
  }

  return result;
}

void NetClient::CancelRedirect() {
  if (m_netState == NS_REDIRECT_CONNECTING) {
    *m_redirectHandle = NULL;
    m_netState = NS_INITIALIZED;
  }
}

void NetClient::Connect(LPCSTR hostName) {
  char hostport[1024];

  ASSERT(hostName);

  CancelRedirect();
  ASSERT(m_netState == NS_INITIALIZED);

  m_redirectBytesRead = 0;
  WORD port = 9090;
  SStrCopy(hostport, hostName, sizeof(hostport));

  char *portString = SStrChr(hostport, ':');
  if (portString) {
    *portString = 0;
    port = atoi(portString + 1);
  }

  m_netState = NS_REDIRECT_CONNECTING;

  if (!m_redirect) {
    m_redirect = new (ALLOC(sizeof(NetClientRedirect))) NetClientRedirect(this);
  }

  m_redirect->Connect(hostport, port);
}

BOOL NetClient::Connect(LPCSTR hostName, WORD port) {
  ASSERT(m_netState == NS_INITIALIZED);

  m_netState = NS_CONNECTING;
  m_serverConnection->Connect(hostName, port, -1);
  return TRUE;
}

void NetClient::Disconnect() {
  CancelRedirect();

  if (m_netState == NS_CONNECTED) {
    m_netState = NS_DISCONNECTING;
    m_serverConnection->Disconnect();
  }
}

void NetClient::Send(CDataStore *msg) {
  if (m_netState == NS_CONNECTED) {
    DWORD bytes = msg->Size() - msg->Tell();

    if (bytes) {
      m_serverConnection->Send(msg);
      s_stats.bytesSent += bytes;
      m_bytesSent += bytes;
    }
  }
}

void NetClient::SetMessageHandler(NETMESSAGE msgId, BOOL (*handler)(LPVOID, NETMESSAGE, DWORD, CDataStore *), LPVOID param) {
  ASSERT(msgId < NUM_MSG_TYPES);
  ASSERT(handler);
  ASSERT(m_handlers[msgId] == 0);

  m_handlers[msgId] = handler;
  m_handlerParams[msgId] = param;
}

void NetClient::ClearMessageHandler(NETMESSAGE msgId) {
  ASSERT(msgId < NUM_MSG_TYPES);

  m_handlers[msgId] = NULL;
  m_handlerParams[msgId] = NULL;
}

void NetClient::ProcessMessage(DWORD timeStamp, CDataStore *msg) {
  ++s_stats.messagesReceived;

  DWORD dwid;
  msg->Get(dwid);
  NETMESSAGE id = (NETMESSAGE)dwid;

  if (id >= NUM_MSG_TYPES) {
    SErrDisplayErrorFmt(
        STORM_ERROR_ASSERTION, __FILE__, __LINE__, FALSE, 1,
        isprint(((DWORD)id >> 24) & 0xFF) && isprint(((DWORD)id >> 16) & 0xFF) && isprint(((DWORD)id >> 8) & 0xFF) &&
                isprint((DWORD)id & 0xFF)
            ? "\"%s\", %s = %ld (0x%08X, '%c%c%c%c')"
            : "\"%s\", %s = %ld (0x%08X)",
        "id < NUM_MSG_TYPES", "id", id, id, ((DWORD)id >> 24) & 0xFF, ((DWORD)id >> 16) & 0xFF,
        ((DWORD)id >> 8) & 0xFF, (DWORD)id & 0xFF
    );
  }

  if (m_handlers[id]) {
    m_handlers[id](m_handlerParams[id], id, timeStamp, msg);

    if (!msg->IsRead() || !msg->IsValid()) {
      ConsolePrintf("Message ID %d %s read", id, msg->IsRead() ? "over" : "under");
    }
  } else {
    msg->Reset();
  }
}

void NetClient::WCMessageReady(WowConnection *conn, DWORD timeStamp, CDataStore *msg) {
  DWORD  bytes = msg->Size();
  LPVOID data;

  msg->GetDataInSitu(data, bytes);
  SInterlockedExchangeAdd((LONG *)&m_bytesReceived, msg->Size());

  msg->Seek(0);

  int msgID;
  msg->Get(msgID);
  if (msgID == SMSG_PONG) {
    PongHandler(msg);
  } else {
    msg->Seek(msg->Size());
    m_netEventQueue->AddEvent(EVENT_ID_NET_DATA, conn, this, data, bytes);
  }
}

void NetClient::WCConnected(WowConnection *conn, WowConnection *inbound, DWORD timeStamp, const NETCONNADDR *addr) {
  m_pingLock.Enter();

  m_connectedTimestamp = timeStamp;
  m_bytesReceived = 0;
  m_bytesSent = 0;
  m_latencyStart = 0;
  m_latencyEnd = 0;
  m_pingSent = OsGetAsyncTimeMsPrecise();

  m_pingLock.Leave();

  m_netEventQueue->AddEvent(EVENT_ID_NET_CONNECT, conn, this, 0, 0);
}

void NetClient::WCDisconnected(WowConnection *conn, DWORD timeStamp, const NETCONNADDR *addr) {
  DisplayNetworkStats();

  if (m_netEventQueue) {
    m_netEventQueue->AddEvent(EVENT_ID_NET_DISCONNECT, conn, this, 0, 0);
  }
}

void NetClient::WCCantConnect(WowConnection *conn, DWORD timeStamp, const NETCONNADDR *addr) {
  m_netEventQueue->AddEvent(EVENT_ID_NET_CANTCONNECT, conn, this, 0, 0);
}

BOOL NetClient::HandleData(DWORD timeReceived, LPVOID data, int size) {
  PushObjMgr();

  ASSERT(m_netState == NS_CONNECTED || m_netState == NS_DISCONNECTING);

  s_stats.bytesReceived += size + 2;
  if (m_netState == NS_CONNECTED) {
    CDataStore theMessage((BYTE *)data, size);
    ProcessMessage(timeReceived, &theMessage);
  }

  PopObjMgr();
  return TRUE;
}

BOOL NetClient::HandleConnect() {
  PushObjMgr();

  ASSERT(m_netState == NS_CONNECTING);
  m_netState = NS_CONNECTED;

  PopObjMgr();
  return TRUE;
}

BOOL NetClient::HandleDisconnect() {
  PushObjMgr();

  ASSERT(m_netState == NS_CONNECTED || m_netState == NS_DISCONNECTING);
  m_netState = NS_INITIALIZED;
  CGlueMgr::NetDisconnectHandler(this, 0);

  PopObjMgr();
  return TRUE;
}

BOOL NetClient::HandleCantConnect() {
  PushObjMgr();

  ASSERT(m_netState == NS_CONNECTING);
  m_netState = NS_INITIALIZED;

  PopObjMgr();
  return TRUE;
}

static BOOL WINAPI GetRealmsEventHandler(HNETCONN conn, const NETCONNADDR *connAddr, NETNOTE note, LPVOID user, LPCVOID data, DWORD bytes, DWORD *bytesProcessed) {
  if (bytesProcessed) {
    *bytesProcessed = bytes;
  }

  CLIENTNETGETREALMSDATA &connectionData = *(CLIENTNETGETREALMSDATA *)user;

  switch (note) {
    case NETNOTE_CONNECT:
      return TRUE;

    case NETNOTE_DATA:
      connectionData.data.PutData(data, bytes);
      return TRUE;

    case NETNOTE_DISCONNECT:
      connectionData.data.Finalize();
      connectionData.fcn(&connectionData.data, connectionData.userData);
      DEL(&connectionData);
      return TRUE;

    case NETNOTE_CANTCONNECT:
      connectionData.fcn(0, connectionData.userData);
      DEL(&connectionData);
      return TRUE;
  }

  return FALSE;
}

void ClientNetGetRealms(LPCSTR serverAddress, void (*fcn)(CDataStore *, LPVOID), LPVOID userData) {
  ASSERT(serverAddress);
  ASSERT(fcn);

  CLIENTNETGETREALMSDATA *connectionData = NEW(CLIENTNETGETREALMSDATA);
  ASSERT(connectionData);

  connectionData->fcn = fcn;
  connectionData->userData = userData;

  OsTcpConnect(OsNetGetHostAddr(serverAddress), 9100, GetRealmsEventHandler, connectionData, 0, 0);
}

void NetClient::PongHandler(CDataStore *msg) {
  DWORD sequence;

  m_pingLock.Enter();
  msg->Get(sequence);

  if (sequence != m_pingSequence) {
    ConsolePrintf("Received pong with old sequence");
  } else {
    m_latency[m_latencyEnd] = OsGetAsyncTimeMsPrecise() - m_pingSent;

    ++m_latencyEnd;
    if (m_latencyEnd >= 16) {
      m_latencyEnd = 0;
    }

    if (m_latencyEnd == m_latencyStart) {
      ++m_latencyStart;
      if (m_latencyStart >= 16) {
        m_latencyStart = 0;
      }
    }
  }

  m_pingLock.Leave();
}

void NetClient::Ping() {
  CDataStore msg;

  m_pingLock.Enter();
  m_pingSent = OsGetAsyncTimeMsPrecise();
  msg.Put(CMSG_PING);
  msg.Put(++m_pingSequence);
  m_pingLock.Leave();

  msg.Finalize();
  Send(&msg);
}

void NetClient::DisplayNetworkStats() {
  float bandwidthIn;
  float bandwidthOut;
  DWORD latency;

  m_pingLock.Enter();
  OsGetAsyncTimeMs();
  GetNetStats(bandwidthIn, bandwidthOut, latency);
  m_pingLock.Leave();
}

void NetClient::GetNetStats(float &bandwidthIn, float &bandwidthOut, DWORD &latency) {
  m_pingLock.Enter();

  DWORD connectedTime = OsGetAsyncTimeMs() - m_connectedTimestamp;
  bandwidthIn = m_bytesReceived * 0.0009765625f / (connectedTime * 0.001f);
  bandwidthOut = m_bytesSent * 0.0009765625f / (connectedTime * 0.001f);

  DWORD count = 0;
  DWORD total = 0;
  DWORD current = m_latencyStart;

  for (; current != m_latencyEnd; ++current) {
    if (current >= 16) {
      current = 0;
      if (!m_latencyEnd) {
        break;
      }
    }

    total += m_latency[current];
    ++count;
  }

  latency = count > 0 ? total / count : 0;

  m_pingLock.Leave();
}

void NetClient::HandleIdle() {
  if ((LONG)(OsGetAsyncTimeMsPrecise() - m_pingSent - 30000) >= 0) {
    Ping();
  }
}

void NetClient::PushObjMgr() {
  if (m_objMgr) {
    ASSERT(!m_saveObjMgr);

    m_saveObjMgr = ClntObjMgrGetCurrent();
    ClntObjMgrSetCurrent(m_objMgr);
  }
}

void NetClient::PopObjMgr() {
  if (m_objMgr) {
    ClntObjMgrSetCurrent(m_saveObjMgr);
  }
  m_saveObjMgr = NULL;
}

void NetClient::PollEventQueue() {
  m_netEventQueue->Poll();
}

UINT NetClient::GetAddr() {
  NETADDR addr;

  if (!m_serverConnection) {
    return 0;
  }

  m_serverConnection->GetLocal(addr);
  return WowConnection::GetAddr(addr);
}
