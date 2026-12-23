#ifndef WOW_SOURCE_WOWSVCS_WOWSVCSCLIENT_FRIENDLIST_H
#define WOW_SOURCE_WOWSVCS_WOWSVCSCLIENT_FRIENDLIST_H

#include <storm.h>

class CDataStore;

enum FRIEND_RESULT {
  FRIEND_DB_ERROR,
  FRIEND_LIST_FULL,
  FRIEND_ONLINE,
  FRIEND_OFFLINE,
  FRIEND_NOT_FOUND,
  FRIEND_REMOVED,
  FRIEND_ADDED_ONLINE,
  FRIEND_ADDED_OFFLINE,
  FRIEND_ALREADY,
  FRIEND_SELF,
  FRIEND_ENEMY,
  FRIEND_IGNORE_FULL,
  FRIEND_IGNORE_SELF,
  FRIEND_IGNORE_NOT_FOUND,
  FRIEND_IGNORE_ALREADY,
  FRIEND_IGNORE_ADDED,
  FRIEND_IGNORE_REMOVED
};

class FriendList {
 public:
  class Friend {
   public:
    Friend() {
      m_name = NULL;
      m_connected = 0;
      guid = 0;
    }

    ~Friend() {
      FREEIFUSED(m_name);
    }

    BYTE    m_connected;
    char   *m_name;
    WOWGUID guid;
    int     m_level;
    int     m_class;
    int     m_area;
};

  FriendList();

  ~FriendList();
  static void   RegisterScriptFunctions();
  static void   UnregisterScriptFunctions();
  static void   Initialize();
  static void   Destroy();
  void          AddFriends(CDataStore *msg);
  void          SetConnected(WOWGUID guid, bool connected);
  void          ShowFriends();
  void          AddFriend(LPCSTR name);
  void          RemoveFriend(LPCSTR name);
  void          RemoveFriend(WOWGUID guid);
  void          RemoveFriend(UINT index);
  void          SortFriends();
  UINT          GetNumFriends();
  const Friend *GetFriend(UINT index);
  void          SetFriendSelectionIndex(UINT index);
  int           GetFriendSelectionIndex();
  void          SortIgnore();
  UINT          GetNumIgnores();
  WOWGUID       GetIgnore(UINT index);
  bool          IsIgnored(WOWGUID guid);
  void          SetIgnoreSelectionIndex(UINT index);
  int           GetIgnoreSelectionIndex();
  void          HandleStatus(FRIEND_RESULT res, WOWGUID guid, CDataStore *msg);
  int           Added(WOWGUID guid);
  void          Removed(WOWGUID guid);
  void          SetName(WOWGUID guid, LPCSTR name);
  void          DecrementPendingFriendName();
  void          DecrementPendingIgnoreName();
  void          SendWho(LPCSTR str);
  void          AddOrDelIgnore(LPCSTR name);
  void          AddIgnore(LPCSTR name);
  void          DelIgnore(LPCSTR name);
  void          DelIgnore(WOWGUID guid);
  void          IgnoreList(CDataStore *msg);
  void          IgnoreAdded(WOWGUID guid, int sort);
  void          IgnoreRemoved(WOWGUID guid);

 private:
  Friend  m_friends[50];
  UINT    m_friendNamesPending;
  WOWGUID m_selectedFriend;
  WOWGUID m_ignore[25];
  UINT    m_ignoreNamesPending;
  WOWGUID m_selectedIgnore;
};

extern FriendList *g_friendList;

#endif
