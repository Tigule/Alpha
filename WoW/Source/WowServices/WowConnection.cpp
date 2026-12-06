#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include "Base/Base.h"
#include "WowConnection.h"

#include "Base/CDataStore.h"
#include "Os/OsTime.h"
#include "WDataStore.h"
#include "WowConnectionNet.h"

#include <new>
#include <string.h>

static UINT s_destroyed;
bool (*WowConnection::m_verifyAddr)(const NETADDR *);
static WowConnectionNet *s_network;

UINT WowConnectionInitializer::count;

int WowConnection::CreateSocket() {
  return socket(AF_INET, SOCK_STREAM, 0);
}
void WowConnection::CloseSocket(sock_t sock) {
#ifdef _WIN32
  closesocket(sock);
#else
  close(sock);
#endif
}

void RegisterSocket(int sock) {
  (void)sock;
}
WowConnection::WowConnection(sock_t sock, sockaddr_in *addr, WowConnectionResponse *response) {
#ifdef _WIN32
  int len;
#else
  socklen_t len;
#endif

  Init(response, 0);

  len = sizeof(sockaddr_in);
  getpeername(sock, (sockaddr *)&m_peer, &len);
  len = sizeof(sockaddr_in);
  getsockname(sock, (sockaddr *)&m_peer.selfAddr, &len);
  m_sock = sock;
  m_connState = WOWC_CONNECTED;

  (void)addr;
}

WowConnection::WowConnection(WowConnectionResponse *response, void (*func)()) {
  Init(response, func);
}

WowConnection::~WowConnection() {
  ASSERT(m_refCount == 0);

  if (s_network) {
    s_network->Remove(this);
    s_network->PlatformDestruct(this);
  }

  if (m_sock >= 0) {
    CloseSocket(m_sock);
    m_sock = -1;
  }

  FREEIFUSED(m_readBuffer);

  SENDNODE *next;
  for (SENDNODE *sn = m_sendList.Head(); sn; sn = next) {
    next = m_sendList.Next(sn);
    m_sendList.UnlinkNode(sn);
    FreeSendNode(sn);
  }
}

int WowConnection::AddRef() {
  return SInterlockedIncrement((LONG *)&m_refCount);
}

int WowConnection::Release() {
  int ref = SInterlockedDecrement((LONG *)&m_refCount);

  if (ref <= 0) {
    if (s_network) {
      s_network->Delete(this);
    } else {
      DEL(this);
    }
  }

  return ref;
}

void WowConnection::Init(WowConnectionResponse *response, void (*func)()) {
  m_refCount = 1;
  m_responseRef = 0;
  m_sendDepth = 0;
  m_sendDepthBytes = 0;
  m_oldsock = -1;
  m_wantWriteNotification = 0;
  SetState(WOWC_UNINITIALIZED);
  m_threadInit = func;
  m_response = response;
  m_connectionFreed = 0;
  m_needBytes = 0;

  memset(&m_stats, 0, sizeof(m_stats));
  m_stats.m_connectTime = OsGetTime();
  m_stats.m_lastDataReceived = OsGetTime();

  m_haveSizeBytes = 0;
  m_listenPort = 0;
  m_retryConnection = 0;
  m_connectAddress = 0;
  m_connectPort = 0;
  m_connectRetryInterval = -1;
  memset(&m_peer, 0, sizeof(m_peer));
  m_bufferAutoSendSize = 0;
  m_serviceFlags = 0;
  m_serviceCount = 0;
  m_readBuffer = NULL;
  m_readBytes = 0;
  m_readBufferSize = 0;
  m_event = NULL;
  SetState(WOWC_INITIALIZED);
  m_type = WOWC_TYPE_MESSAGES;
}

void WowConnection::Disconnect() {
  m_lock.Enter();

  if (m_sock >= 0 && m_connState == WOWC_CONNECTED) {
    SetState(WOWC_DISCONNECTING);
  }

  m_lock.Leave();
}

void WowConnection::DoDisconnect() {
  WowConnectionResponse *response;
  int                    sock;

  m_lock.Enter();

  if (m_sock >= 0) {
    CloseSocket(m_sock);
  }

  SetState(WOWC_DISCONNECTED);
  AddRef();
  AcquireResponseRef();
  response = m_response;
  sock = m_sock;
  m_lock.Leave();

  if (response && sock >= 0) {
    response->WCDisconnected(this, OsGetAsyncTimeMs(), &m_peer);
  }

  m_lock.Enter();
  m_sock = -1;
  ReleaseResponseRef();
  m_lock.Leave();
  Release();
}

WowConnection::SENDNODE *WowConnection::NewSendNode(LPVOID data, int size, bool raw) {
  SENDNODE *sn = (SENDNODE *)WDataStore::AllocBuffer(size + sizeof(SENDNODE) + 3);

  if (sn) {
    new (sn) SENDNODE((BYTE *)(sn + 1), size, data, raw);
  }

  return sn;
}

void WowConnection::FreeSendNode(SENDNODE *sn) {
  WDataStore::FreeBuffer(sn, sn->datasize + sizeof(SENDNODE) + 3);
}

WC_SEND_RESULT WowConnection::Send(CDataStore *msg) {
  UINT   size = msg->Size();
  LPVOID data;

  msg->GetDataInSitu(data, size);
  WC_SEND_RESULT result = WC_SEND_ERROR;
  SENDNODE      *sn = NewSendNode(data, size, false);

  m_lock.Enter();
  if (m_connState == WOWC_CONNECTED) {
    ASSERT(m_sock >= 0);
    if (m_sendList.IsEmpty()) {
#ifdef _WIN32
      int sent = send(m_sock, (LPCSTR)sn->data, sn->size, 0);
#else
      int sent = write(m_sock, sn->data, sn->size);
#endif
      if (sent != sn->size) {
        if (sent > 0) {
          sn->offset += sent;
          result = WC_SEND_QUEUED;
#ifdef _WIN32
        } else if (WSAGetLastError() != WSAEWOULDBLOCK) {
#else
        } else if (errno != EWOULDBLOCK && errno != EINTR && errno != EINPROGRESS) {
#endif
          SetState(WOWC_DISCONNECTING);
          result = WC_SEND_ERROR;
        }

        m_sendList.LinkNode(sn, LIST_LINK_BEFORE, 0);
        ++m_sendDepth;
        m_sendDepthBytes += sn->size;

        if (m_sendDepth >= 100000U) {
          SetState(WOWC_DISCONNECTING);
          result = WC_SEND_ERROR;
        }

        s_network->PlatformChangeState(this, GetState());
      } else {
        FreeSendNode(sn);
        result = WC_SEND_SENT;
      }
    } else {
      m_sendList.LinkNode(sn, LIST_LINK_BEFORE, 0);
      ++m_sendDepth;
      m_sendDepthBytes += sn->size;
      s_network->PlatformChangeState(this, GetState());
      result = WC_SEND_QUEUED;
    }
  } else {
    FreeSendNode(sn);
  }

  m_lock.Leave();
  return result;
}

WC_SEND_RESULT WowConnection::SendRaw(BYTE *data, int len) {
  WC_SEND_RESULT result = WC_SEND_ERROR;

  m_lock.Enter();

  if (m_connState == WOWC_CONNECTED) {
    ASSERT(m_sock >= 0);
    if (m_sendList.IsEmpty()) {
#ifdef _WIN32
      int sent = send(m_sock, (LPCSTR)data, len, 0);
#else
      int sent = write(m_sock, data, len);
#endif
      if (sent != len) {
#ifdef _WIN32
        if (sent < 0 && WSAGetLastError() == WSAEWOULDBLOCK) {
#else
        if (sent < 0 && (errno == EWOULDBLOCK || errno == EINTR || errno == EINPROGRESS)) {
#endif
          sent = 0;
        }

        if (sent >= 0) {

          SENDNODE *sn = NewSendNode(data + sent, len - sent, true);
          m_sendList.LinkNode(sn, LIST_LINK_BEFORE, 0);
          ++m_sendDepth;
          m_sendDepthBytes += sn->size;
          s_network->PlatformChangeState(this, GetState());
          result = WC_SEND_QUEUED;
        } else {
          SetState(WOWC_DISCONNECTING);
          result = WC_SEND_ERROR;
        }
      } else {
        result = WC_SEND_SENT;
      }
    } else {
      SENDNODE *sn = NewSendNode(data, len, true);
      m_sendList.LinkNode(sn, LIST_LINK_BEFORE, 0);
      ++m_sendDepth;
      m_sendDepthBytes += sn->size;
      result = WC_SEND_QUEUED;
    }
  }

  m_lock.Leave();
  return result;
}

void WowConnection::CheckConnect() {
  int sockerr;
#ifdef _WIN32
  int sockerrlen = sizeof(sockerr);
#else
  socklen_t sockerrlen = sizeof(sockerr);
#endif

  if (getsockopt(m_sock, SOL_SOCKET, SO_ERROR, (char *)&sockerr, &sockerrlen) == 0) {
    if (sockerr) {
      CloseSocket(m_sock);
      m_sock = -1;
      SetState(WOWC_DISCONNECTED);
      AddRef();
      AcquireResponseRef();
      WowConnectionResponse *response = m_response;
      m_lock.Leave();

      if (response) {
        response->WCCantConnect(this, OsGetAsyncTimeMs(), &m_peer);
      }
    } else {
      SetState(WOWC_CONNECTED);
      AddRef();
      AcquireResponseRef();
      WowConnectionResponse *response = m_response;
      m_lock.Leave();

#ifdef _WIN32
      int len = sizeof(sockaddr_in);
#else
      socklen_t len = sizeof(sockaddr_in);
#endif
      getpeername(m_sock, (sockaddr *)&m_peer, &len);
      len = sizeof(sockaddr_in);
      getsockname(m_sock, (sockaddr *)&m_peer.selfAddr, &len);
      response->WCConnected(this, 0, OsGetAsyncTimeMs(), &m_peer);
    }

    m_lock.Enter();
    ReleaseResponseRef();
    Release();
  }
}

void WowConnection::CheckAccept() {
  sockaddr_in            addr;
#ifdef _WIN32
  int                    len;
#else
  socklen_t              len;
#endif
  WowConnectionResponse *response;
  int                    i;

  for (i = 0; i < 1000; ++i) {
    len = sizeof(addr);
    int sock = accept(m_sock, (sockaddr *)&addr, &len);

    if (sock < 0) {
      break;
    }

    {
#ifdef _WIN32
      DWORD on = 1;
      ioctlsocket(sock, FIONBIO, &on);
#else
      fcntl(sock, F_SETFL, fcntl(sock, F_GETFL, 0) | O_NONBLOCK);
#endif
    }
    WowConnection *conn = new (ALLOC(sizeof(WowConnection))) WowConnection(sock, &addr, m_response);

    AddRef();
    AcquireResponseRef();
    response = m_response;
    m_lock.Leave();

    if (response) {
      response->WCConnected(this, conn, OsGetAsyncTimeMs(), &conn->m_peer);
    }

    if (!s_network->m_connections.IsLinked(conn)) {
      s_network->Add(conn);
    }

    m_lock.Enter();
    ReleaseResponseRef();
    Release();
  }
}

void WowConnection::DoWrites() {
  AddRef();
  m_lock.Enter();

  BYTE disconnected = 0;

  if (m_connState == WOWC_CONNECTING) {
    CheckConnect();
    goto finallylabel;
  }

  if (!m_sendList.Head()) {
    goto finallylabel;
  }

  do {
    SENDNODE *sn = m_sendList.Head();
    if (!sn) {
      break;
    }

    int writeLen = min(sn->size - sn->offset, 1024);
    ASSERT(writeLen > 0);
#ifdef _WIN32
    int w = send(m_sock, (LPCSTR)(sn->data + sn->offset), writeLen, 0);
#else
    int w = write(m_sock, sn->data + sn->offset, writeLen);
#endif
    if (w != writeLen) {
      ASSERT(w < writeLen);
      if (w > 0) {
        sn->offset += w;
        break;
      }

#ifdef _WIN32
      if (w >= 0 || WSAGetLastError() == WSAEWOULDBLOCK) {
#else
      if (w >= 0 || errno == EWOULDBLOCK || errno == EINTR || errno == EINPROGRESS) {
#endif
        break;
      }

      disconnected = 1;
    } else {
      if (writeLen == sn->size - sn->offset) {
        m_sendList.UnlinkNode(sn);
        --m_sendDepth;
        m_sendDepthBytes -= sn->size;
        ASSERT(m_sendDepthBytes >= 0);
        ASSERT(m_sendDepth >= 0);
        FreeSendNode(sn);
      } else {
        sn->offset += writeLen;
      }
    }
  } while (m_sendList.Head() && !disconnected);

finallylabel:
  WowConnectionResponse *response = NULL;
  int                    sock = -1;
  BYTE                   sendWriteNotify = 0;

  if (disconnected) {
    AcquireResponseRef();
    response = m_response;
    CloseSocket(m_sock);
    sock = m_sock;
    SetState(WOWC_DISCONNECTED);
  } else if (m_wantWriteNotification && m_sendList.IsEmpty()) {
    sendWriteNotify = 1;
    m_wantWriteNotification = 0;
    AcquireResponseRef();
    response = m_response;
  }

  m_lock.Leave();

  if (disconnected) {
    if (response && sock >= 0) {
      response->WCDisconnected(this, OsGetAsyncTimeMs(), &m_peer);
    }

    m_lock.Enter();
    m_sock = -1;
    ReleaseResponseRef();
    m_lock.Leave();
  } else if (sendWriteNotify) {
    if (response) {
      response->WCWriteReady(this);
    }

    m_lock.Enter();
    ReleaseResponseRef();
    m_lock.Leave();
  }

  Release();
}

void WowConnection::DoMessageReads() {
  int bytesRead;

  if (!m_readBuffer) {
    m_readBuffer = (BYTE *)ALLOC(1024);
    m_readBufferSize = 1024;
    m_readBytes = 0;
  }

  do {
    int sizeWanted = -1;
    int sizeBytesWanted = 2;

    if (m_readBytes >= 2) {
      if (m_readBuffer[0] & 0x80) {
        sizeBytesWanted = 3;

        if (m_readBytes >= 3) {
          sizeWanted = ((((m_readBuffer[0] & 0x7f) << 8) | m_readBuffer[1]) << 8) | m_readBuffer[2];
          sizeWanted += sizeBytesWanted;
        }
      } else {
        sizeWanted = ((m_readBuffer[0] & 0x7f) << 8) | m_readBuffer[1];
        sizeWanted += sizeBytesWanted;
      }
    }

    if (m_readBytes >= m_readBufferSize) {
      m_readBuffer = (BYTE *)SMemReAlloc(m_readBuffer, m_readBufferSize + 1024, __FILE__, __LINE__, 0);
      m_readBufferSize += 1024;
    }

    int sizeToRead;

    if (sizeWanted < 0) {
      sizeToRead = sizeBytesWanted;
      ASSERT(sizeToRead <= m_readBufferSize - m_readBytes);
    } else {
      sizeToRead = min(m_readBufferSize - m_readBytes, sizeWanted - m_readBytes);
      ASSERT(sizeToRead <= sizeWanted - m_readBytes);
    }

    ASSERT(sizeToRead >= 0);
    if (sizeToRead > 0) {
      do {
#ifdef _WIN32
        bytesRead = recv(m_sock, (char *)(m_readBuffer + m_readBytes), sizeToRead, 0);
      } while (bytesRead < 0 && WSAGetLastError() == WSAEINTR);
#else
        bytesRead = read(m_sock, m_readBuffer + m_readBytes, sizeToRead);
      } while (bytesRead < 0 && errno == EINTR);
#endif
    } else {
      bytesRead = 0;
    }

    if (bytesRead <= 0 && sizeToRead > 0) {
#ifdef _WIN32
      if (bytesRead < 0 && WSAGetLastError() == WSAEWOULDBLOCK) {
#else
      if (bytesRead < 0 && errno == EWOULDBLOCK) {
#endif
        return;
      }

      AcquireResponseRef();
      WowConnectionResponse *response = m_response;
      CloseSocket(m_sock);
      SetState(WOWC_DISCONNECTED);
      int sock = m_sock;
      m_lock.Leave();

      if (response && sock >= 0) {
        response->WCDisconnected(this, OsGetAsyncTimeMs(), &m_peer);
      }

      m_lock.Enter();
      m_sock = -1;
      ReleaseResponseRef();
      return;
    }

    m_readBytes += bytesRead;
    if (sizeWanted >= 0 && m_readBytes >= sizeWanted) {
      CDataStore msg(m_readBuffer + sizeBytesWanted, sizeWanted - sizeBytesWanted);
      AcquireResponseRef();
      WowConnectionResponse *response = m_response;
      m_lock.Leave();

      if (response) {
        response->WCMessageReady(this, OsGetAsyncTimeMs(), &msg);
      }

      m_lock.Enter();
      m_readBytes = 0;
      ReleaseResponseRef();
    }
  } while (bytesRead > 0);
}

void WowConnection::DoStreamReads() {
  BYTE buf[4096];
  int  bytesRead;

  while (1) {
    do {
#ifdef _WIN32
      bytesRead = recv(m_sock, (char *)buf, sizeof(buf), 0);
    } while (bytesRead < 0 && WSAGetLastError() == WSAEINTR);
#else
      bytesRead = read(m_sock, buf, sizeof(buf));
    } while (bytesRead < 0 && errno == EINTR);
#endif

    if (bytesRead <= 0) {
      break;
    }

    AcquireResponseRef();
    WowConnectionResponse *response = m_response;
    m_lock.Leave();

    if (response) {
      response->WCDataReady(this, OsGetAsyncTimeMs(), buf, bytesRead);
    }

    m_lock.Enter();
    ReleaseResponseRef();
  }

#ifdef _WIN32
  if (bytesRead < 0 && WSAGetLastError() == WSAEWOULDBLOCK) {
#else
  if (bytesRead < 0 && errno == EWOULDBLOCK) {
#endif
    return;
  }

  AcquireResponseRef();
  WowConnectionResponse *response = m_response;
  CloseSocket(m_sock);
  SetState(WOWC_DISCONNECTED);
  int sock = m_sock;
  m_lock.Leave();

  if (response && sock >= 0) {
    response->WCDisconnected(this, OsGetAsyncTimeMs(), &m_peer);
  }

  m_lock.Enter();
  m_sock = -1;
  ReleaseResponseRef();
}

void WowConnection::DoReads() {
  AddRef();
  m_lock.Enter();

  if (m_connState == WOWC_LISTENING) {
    CheckAccept();
    m_lock.Leave();
    Release();
    return;
  }

  if (m_connState == WOWC_CONNECTED) {
    switch (m_type) {
      case WOWC_TYPE_STREAM:
        DoStreamReads();
        break;
      case WOWC_TYPE_MESSAGES:
        DoMessageReads();
        break;
    }
  }

  m_lock.Leave();
  Release();
}

void WowConnection::DoExceptions() {
  AddRef();
  m_lock.Enter();

  if (m_connState == WOWC_CONNECTING) {
    CheckConnect();
  }

  m_lock.Leave();
  Release();
}

void WowConnection::StartConnect() {
  sockaddr_in addr;

  if (m_sock >= 0) {
    CloseSocket(m_sock);
    m_sock = -1;
  }

  m_sock = CreateSocket();

  if (m_sock >= 0) {
#ifdef _WIN32
    DWORD on = 1;
    ioctlsocket(m_sock, FIONBIO, &on);
#else
    fcntl(m_sock, F_SETFL, fcntl(m_sock, F_GETFL, 0) | O_NONBLOCK);
#endif

    addr.sin_family = AF_INET;
    addr.sin_port = htons(m_connectPort);
    addr.sin_addr.s_addr = m_connectAddress;

    if (connect(m_sock, (sockaddr *)&addr, sizeof(addr)) < 0) {
#ifdef _WIN32
      if (WSAGetLastError() != WSAEWOULDBLOCK) {
#else
      if (errno != EWOULDBLOCK && errno != EINTR && errno != EINPROGRESS) {
#endif
        CloseSocket(m_sock);
        m_sock = -1;
        SetState(WOWC_ERROR);
        return;
      }
    } else {
      ASSERT(0);
      SetState(WOWC_ERROR);
      return;
    }
  }

  if (!netlink.IsLinked()) {
    s_network->Add(this);
  }

  SetState(WOWC_CONNECTING);
}

bool WowConnection::Connect(LPCSTR address, int retryms) {
  char   name[256];
  LPCSTR colon = SStrChr(address, ':');

  if (colon) {
    m_connectPort = SStrToInt(colon + 1);
    SStrCopy(name, address, min(colon - address + 1, sizeof(name)));
  } else {
    m_connectPort = 0;
    SStrCopy(name, address, sizeof(name));
  }

  Connect(name, m_connectPort, retryms);
  return true;
}

bool WowConnection::Connect(DWORD addr, WORD port, int retryms) {
  m_connectAddress = addr;
  m_connectPort = port;
  StartConnect();

  (void)retryms;
  return true;
}

bool WowConnection::Connect(LPCSTR address, WORD port, int retryms) {
  hostent *host = gethostbyname(address);

  if (host) {
    BYTE *addressBytes = (BYTE *)host->h_addr_list[0];
    m_connectAddress = (DWORD)addressBytes[0] | ((DWORD)addressBytes[1] << 8) |
                       ((DWORD)addressBytes[2] << 16) | ((DWORD)addressBytes[3] << 24);
  } else {
    m_connectAddress = 0;
  }

  m_connectPort = port;
  StartConnect();

  (void)retryms;
  return true;
}

bool WowConnection::Reconnect() {
  StartConnect();
  return true;
}

bool WowConnection::Listen(WORD port) {
  sockaddr_in addr;

  if (m_sock >= 0) {
    return false;
  }

  m_sock = CreateSocket();
  if (m_sock < 0) {
    return false;
  }

  addr.sin_family = AF_INET;
  m_listenPort = port;
  addr.sin_addr.s_addr = INADDR_ANY;
  addr.sin_port = htons(port);
  if (bind(m_sock, (sockaddr *)&addr, sizeof(addr)) < 0) {
    CloseSocket(m_sock);
    m_sock = -1;
    return false;
  }

  if (listen(m_sock, 10000) < 0) {
    CloseSocket(m_sock);
    m_sock = -1;
    return false;
  }

#ifdef _WIN32
  {
    DWORD on = 1;
    ioctlsocket(m_sock, FIONBIO, &on);
  }
#else
  fcntl(m_sock, F_SETFL, fcntl(m_sock, F_GETFL, 0) | O_NONBLOCK);
#endif
  s_network->Add(this);
  SetState(WOWC_LISTENING);
  return true;
}

void WowConnection::StopListening() {
}

char *WowConnection::GetStringAddress(char *buf, int size) {
  DWORD addr = ((sockaddr_in *)&m_peer)->sin_addr.s_addr;

  SStrPrintf(buf, size, "%d.%d.%d.%d:%u", addr & 0xff, (addr >> 8) & 0xff, (addr >> 16) & 0xff, addr >> 24, ntohs(((sockaddr_in *)&m_peer)->sin_port));
  return buf;
}

int WowConnection::InitOsNet(bool (*fcn)(const NETADDR *), void (*threadinit)(), int numThreads, bool useEngine) {
  WDataStore::StaticInitialize();
  m_verifyAddr = fcn;
  s_destroyed = 0;
  s_network = new (ALLOC(sizeof(WowConnectionNet))) WowConnectionNet(numThreads, threadinit);
  s_network->PlatformInit(useEngine);
  s_network->Start();
  return 1;
}

void WowConnection::DestroyOsNet() {
  ASSERT(!s_destroyed);
  s_destroyed = 1;
  s_network->Stop();
  s_network->PlatformDestroy();
  DEL(s_network);
  s_network = NULL;
  WDataStore::StaticDestroy();
}

bool WowConnection::IsDestroyed() {
  return s_destroyed != 0;
}

void WowConnectionInitializer::Initialize() {
}

void WowConnectionInitializer::Destroy() {
}

void WowConnection::SetResponse(WowConnectionResponse *response) {
  while (true) {
    m_responseLock.Enter();
    if (!m_responseRef || m_responseRefThread == SGetCurrentThreadId()) {
      break;
    }
    m_responseLock.Leave();
    OsSleep(50);
  }

  m_response = response;
  m_responseLock.Leave();
}

void WowConnection::AcquireResponseRef() {
  m_responseLock.Enter();
  ASSERT(m_responseRef == 0 || GetState() == WOWC_LISTENING);
  ++m_responseRef;
  m_responseRefThread = SGetCurrentThreadId();
  m_responseLock.Leave();
}

void WowConnection::ReleaseResponseRef() {
  m_responseLock.Enter();
  ASSERT(m_responseRef > 0);
  --m_responseRef;
  m_responseLock.Leave();
}

void WowConnection::SetState(WOW_CONN_STATE state) {
  WOW_CONN_STATE oldState = m_connState;
  m_connState = state;
  s_network->PlatformChangeState(this, oldState);
}

void WowConnection::SetType(WOWC_TYPE type) {
  m_lock.Enter();
  m_type = type;
  m_lock.Leave();
}

void WowConnection::RequestWriteNotification() {
  m_lock.Enter();
  m_wantWriteNotification = 1;
  m_lock.Leave();
  s_network->PlatformChangeState(this, GetState());
}

bool WowConnection::GetLocal(NETADDR &addr) {
#ifdef _WIN32
  int size = sizeof(addr);
#else
  socklen_t size = sizeof(addr);
#endif

  return getsockname(m_sock, (sockaddr *)&addr, &size) == 0;
}

DWORD WowConnection::GetAddr(NETADDR &addr) {
  return ((sockaddr_in *)&addr)->sin_addr.s_addr;
}

WORD WowConnection::GetPort(NETADDR &addr) {
  return ((sockaddr_in *)&addr)->sin_port;
}

void WowConnection::SetPort(NETADDR &addr, WORD port) {
  ((sockaddr_in *)&addr)->sin_port = htons(port);
}
