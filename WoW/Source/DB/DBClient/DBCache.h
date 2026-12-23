#ifndef WOW_SOURCE_DB_DBCLIENT_DBCACHE_H
#define WOW_SOURCE_DB_DBCLIENT_DBCACHE_H

#include <stpl.h>

#include "WowServices/WDataStore.h"
#include <WowConst.h>

class CDataStore;
class CGContainer_C;
class CGPlayer_C;

class HASHKEY_INT {
 public:
  HASHKEY_INT() {
  }

  HASHKEY_INT(int) {
  }

  HASHKEY_INT(UINT) {
  }

  bool operator==(const HASHKEY_INT &) const {
    return true;
  }

  HASHKEY_INT &operator=(const HASHKEY_INT &) {
    return *this;
  }
};

typedef void (*DBCACHECALLBACKPROC)(int result, const WOWGUID &guid, LPVOID arg, bool haveData);

NODEDECL(DBCACHECALLBACK) {
  DBCACHECALLBACKPROC m_callback;
  WOWGUID             m_guid;
  LPVOID              m_cbArg;
};

template <class RECORD, class KEY, class HASHKEY>
class DBCache {
 public:
  struct DBCACHEHASH : public TSHashObject<DBCACHEHASH, HASHKEY> {
    DBCACHEHASH() {
      memset(&m_record, 0, sizeof(m_record));
      m_haveData = false;
      m_temp = false;
    }
    DBCACHEHASH(const DBCACHEHASH &entry);

    ~DBCACHEHASH() {
      m_callbacks.Clear();
    }

    RECORD m_record;
    KEY    m_dbkey;
    bool   m_haveData;
    LISTDECL(DBCACHECALLBACK, m_callbacks);
    bool m_temp;
  };

  typedef DBCACHEHASH       *PDBCACHEHASH;
  typedef const DBCACHEHASH *PCDBCACHEHASH;

  DBCache(DWORD fileTag, LPCSTR fileName, NETMESSAGE singleQuery, NETMESSAGE multiQuery, bool requireGuids, bool persistent);
  DBCache(const DBCache<RECORD, KEY, HASHKEY> &cache);
  ~DBCache();

  const RECORD *GetRecord(KEY id, const WOWGUID &guid, DBCACHECALLBACKPROC cb, LPVOID cbArg);
  void          VerifyPack(CGContainer_C *container, DBCACHECALLBACKPROC callback, LPVOID arg);
  void          VerifyCache(CGPlayer_C *player, DBCACHECALLBACKPROC callback, LPVOID arg);
  void          AddItem(RECORD *item, KEY key);
  void          AddItems(CDataStore *msg, bool single);
  void          DenyItem(KEY key);
  void          CancelCallback(KEY id, DBCACHECALLBACKPROC cb, LPVOID cbArg);
  void          Load();
  void          Save();
  void          Clear();
  void          Invalidate(KEY id);
  void          SetTemporary(KEY id);

 private:
  TSHashTable<DBCACHEHASH, HASHKEY> m_table;
  DWORD                             m_fileTag;
  LPCSTR                            m_fileName;
  NETMESSAGE                        m_singleQueryMsg;
  NETMESSAGE                        m_multiQueryMsg;
  bool                              m_requireGuids;
  bool                              m_persistent;
};

#endif
