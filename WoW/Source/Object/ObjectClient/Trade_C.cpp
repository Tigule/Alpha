#include <Base/Base.h>
#include <Gx/Gx.h>
#include <MapDefs.h>
#include <WorldClient/World.h>
#include "Net/NetClient/NetClient.h"
#include <Frame/CSimpleTop.h>
#include "Object/ObjectClient/Unit_C.h"
#include "ObjectMgrClient/ObjectMgrClient.h"
#include "SoundInterface/SoundInterface.h"
#include "UIUtil/InputControl.h"
#include "Ui/WorldFrame.h"
#include "Ui/GameUI.h"
#include "Base/CDataStore.h"
#include "Console/ConsoleClient.h"
#include "Console/ConsoleCommand.h"
#include "DB/DBClient/DBCacheInstances.h"
#include "Object/ObjectClient/Item_C.h"
#include "Object/ObjectClient/Bag_C.h"
#include "Object/ObjectClient/Player_C.h"
#include "WowSvcs/WowSvcsClient/ClientServices.h"
#include <FrameScript/FrameScript.h>

#include "Base/CDataStore.h"
#include "Console/ConsoleClient.h"
#include "Console/ConsoleCommand.h"
#include "DB/DBClient/DBCacheInstances.h"
#include "Object/ObjectClient/Item_C.h"
#include "Object/ObjectClient/Bag_C.h"
#include "Object/ObjectClient/Player_C.h"
#include "ObjectMgrClient/ObjectMgrClient.h"
#include "Ui/GameUI.h"
#include "WowSvcs/WowSvcsClient/ClientServices.h"

#include <FrameScript/FrameScript.h>

static int       s_initiator;
static int       s_useCursorItem;
static DWORDLONG s_tradePartner;
static int       s_tradeProposedEnchantment[2];
static int       s_tradeProposedEnchantmentSlot[2];
UINT             s_tradeGold[2];
UINT             s_tradeStateIndex[2];

struct TradeItemData {
  UINT      entryID;
  UINT      displayID;
  UINT      count;
  UINT      enchantmentID;
  DWORDLONG creator;
};

TradeItemData s_tradeItems[2][8];

enum TRADE_STATUS {
  TRADE_STATUS_PLAYER_BUSY = 0,
  TRADE_STATUS_PROPOSED = 1,
  TRADE_STATUS_INITIATED = 2,
  TRADE_STATUS_CANCELLED = 3,
  TRADE_STATUS_ACCEPTED = 4,
  TRADE_STATUS_ALREADY_TRADING = 5,
  TRADE_STATUS_PLAYER_NOT_FOUND = 6,
  TRADE_STATUS_STATE_CHANGED = 7,
  TRADE_STATUS_COMPLETE = 8,
  TRADE_STATUS_UNACCEPTED = 9,
  TRADE_STATUS_TOO_FAR_AWAY = 10,
  TRADE_STATUS_WRONG_FACTION = 11,
  TRADE_STATUS_FAILED = 12,
  TRADE_STATUS_DEAD = 13,
  TRADE_STATUS_PETITION = 14,
  TRADE_STATUS_PLAYER_IGNORED = 15
};

class CGTradeInfo {
 public:
  static void EnterWorld();
  static void LeaveWorld();
  static void HandleTradeMessage(TRADE_STATUS status, BAG_RESULT bagResult, int myFailure, int itemID);
  static void PlayerAccept(int accept);
  static void TargetAccept(int accept);
  static void ClearAccept();
  static void Update(TradeItemData items[]);
  static void SetTradePartner(DWORDLONG partner);
  static DWORDLONG GetTradePartner() {
    return m_tradingPlayer;
  }
  static BOOL      SetPlayerItem(int index, DWORDLONG guid, DWORDLONG bag, BYTE slot);
  static DWORDLONG GetPlayerTradeSlot(int index);
  static void            GetPlayerItemInfo(int index, DWORDLONG &guid, DWORDLONG &bag, BYTE &slot) {
    if (index >= 0 && index < 8) {
      guid = m_playerItems[index];
      bag = m_playerItemBag[index];
      slot = m_playerItemSlot[index];
    } else {
      guid = 0;
      bag = 0;
      slot = 0;
    }
  }
  static int GetTargetTradeItem(int index) {
    return index >= 0 && index < 8 ? m_targetItems[index] : 0;
  }
  static int GetTargetTradeItemCount(int index) {
    return index >= 0 && index < 8 ? m_targetItemCount[index] : 0;
  }
  static int GetTargetTradeItemEnachantment(int index) {
    return index >= 0 && index < 8 ? m_targetItemEnchantment[index] : 0;
  }
  static DWORDLONG GetTargetTradeItemCreator(int index) {
    return index >= 0 && index < 8 ? m_targetItemCreator[index] : 0;
  }
  static void RemovePlayerItem(DWORDLONG guid);
  static void UpdatePlayerItem(DWORDLONG guid);
  static int GetPlayerEnchantSlot() {
    return m_playerEnchantSlot;
  }
  static int GetTargetEnchantSlot() {
    return m_targetEnchantSlot;
  }
  static void            UnlockTradeItems();
  static GAME_ERROR_TYPE GetGameError(BAG_RESULT bagResult, int myFailure);

 protected:
  static DWORDLONG m_tradingPlayer;
  static int       m_playerAccepted;
  static int       m_targetAccepted;
  static DWORDLONG m_playerItems[8];
  static DWORDLONG m_playerItemBag[8];
  static BYTE      m_playerItemSlot[8];
  static int       m_targetItems[8];
  static int       m_targetItemCount[8];
  static int       m_targetItemEnchantment[8];
  static DWORDLONG m_targetItemCreator[8];
  static int       m_playerEnchantSlot;
  static int       m_targetEnchantSlot;
  static UINT      m_playerMoney;
  static UINT      m_targetMoney;
};

void Trade_C_InitiateTrade(DWORDLONG target, int useCursorItem);
void Trade_C_AcceptTrade();
void Trade_C_UnacceptTrade();
void Trade_C_CancelTrade();
bool Trade_C_AddItem(DWORDLONG item, DWORDLONG itemContainer, UINT itemSlot, UINT tradeSlot);
void Trade_C_RemoveItem(UINT slot);

static BOOL CCommand_Trade(LPCSTR command, LPCSTR arguments) {
  CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (player) {
    Trade_C_InitiateTrade(player->GetLocalTarget(), 0);
  }
  return TRUE;
}

static BOOL CCommand_AddTradeItem(LPCSTR command, LPCSTR arguments) {
  DWORDLONG cursorItem;
  DWORDLONG cursorItemContainer;
  UINT      cursorItemSlot;
  CGGameUI::GetCursorItem(cursorItem, cursorItemContainer, cursorItemSlot);
  BYTE tradeSlot = arguments && *arguments ? SStrToInt(arguments) : 0;
  Trade_C_AddItem(cursorItem, cursorItemContainer, cursorItemSlot, tradeSlot);
  return TRUE;
}

static BOOL CCommand_ClearTradeItem(LPCSTR command, LPCSTR arguments) {
  CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (!player) {
    return TRUE;
  }

  BYTE tradeSlot = arguments && *arguments ? SStrToInt(arguments) : 0;
  Trade_C_RemoveItem(tradeSlot);
  return TRUE;
}

static BOOL CCommand_ClearTrade(LPCSTR command, LPCSTR arguments) {
  if (ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__)) {
    CDataStore msg;
    msg.Put(CMSG_CLEAR_TRADE_ITEM);
    msg.Put((BYTE)0xFF);
    msg.Finalize();
    ClientServices_Send(&msg);
  }
  return TRUE;
}

static BOOL CCommand_AcceptTrade(LPCSTR command, LPCSTR arguments) {
  if (ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__)) {
    Trade_C_AcceptTrade();
  }
  return TRUE;
}

static BOOL CCommand_CancelTrade(LPCSTR command, LPCSTR arguments) {
  if (ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__)) {
    Trade_C_CancelTrade();
  }
  return TRUE;
}

static BOOL CCommand_ShowTrade(LPCSTR, LPCSTR) {
  for (BYTE player = 0; player < 2; ++player) {
    if (!player) {
      ConsoleWrite("You are offering:", DEFAULT_COLOR);
    } else {
      ConsoleWrite("He is offering:", DEFAULT_COLOR);
    }
    for (BYTE slot = 0; slot < 8; ++slot) {
      ConsolePrintf("%d: item=%d, display=%d", slot, s_tradeItems[player][slot].entryID, s_tradeItems[player][slot].displayID);
    }
  }
  return TRUE;
}

static BOOL CCommand_TradeGold(LPCSTR, LPCSTR arguments) {
  UINT       gold = arguments ? SStrToInt(arguments) : 0;
  CDataStore msg;
  msg.Put(CMSG_SET_TRADE_GOLD);
  msg.Put(gold);
  msg.Finalize();
  ClientServices_Send(&msg);
  return TRUE;
}

static BOOL CCommand_UnacceptTrade(LPCSTR, LPCSTR) {
  Trade_C_UnacceptTrade();
  return TRUE;
}

static BOOL TradeStatusHandler(LPVOID, NETMESSAGE, DWORD, CDataStore *netmsg) {
  UINT statusint;
  netmsg->Get(statusint);
  TRADE_STATUS status = (TRADE_STATUS)statusint;
  BAG_RESULT   bagResult = BAG_OK;
  BYTE         failureForMe = 0;
  int          itemID = 0;
  LPCSTR       message = NULL;
  char         buf[256];
  char         msgbuf[100];
  DWORDLONG    guid;
  int          clearTrade = 0;

  switch (statusint) {
    case 0:
      message = FrameScript_GetText("PLAYER_BUSY", -1, GENDER_NOT_APPLICABLE);
      SStrCopy(buf, message, sizeof(buf));
      message = s_initiator ? buf : 0;
      clearTrade = 1;
      break;
    case 15: {
      CGUnit_C *partner = static_cast<CGUnit_C *>(ClntObjMgrObjectPtr(s_tradePartner, __FILE__, __LINE__));
      message = NULL;
      if (partner) {
        SStrPrintf(msgbuf, sizeof(msgbuf), FrameScript_GetText("ERR_IGNORING_YOU_S", -1, GENDER_NOT_APPLICABLE), partner->GetUnitName());
        message = msgbuf;
      }
      clearTrade = 1;
      break;
    }
    case 1:
      netmsg->Get(guid);
      s_tradePartner = guid;
      break;
    case 2: {
      CGUnit_C *partner = static_cast<CGUnit_C *>(ClntObjMgrObjectPtr(s_tradePartner, __FILE__, __LINE__));
      message = FrameScript_GetText("TRADE_INITIATED", -1, GENDER_NOT_APPLICABLE);
      SStrCopy(buf, message, sizeof(buf));
      SStrPrintf(msgbuf, sizeof(msgbuf), buf, partner ? partner->GetUnitName() : "???");
      message = msgbuf;
      s_tradeStateIndex[0] = 1;
      s_tradeStateIndex[1] = 1;
      memset(s_tradeItems, 0, sizeof(s_tradeItems));
      s_tradeGold[0] = 0;
      s_tradeGold[1] = 0;
      s_tradeProposedEnchantment[0] = 0;
      s_tradeProposedEnchantmentSlot[0] = 0;
      s_tradeProposedEnchantment[1] = 0;
      s_tradeProposedEnchantmentSlot[1] = 0;
      break;
    }
    case 3:
    case 14:
      message = FrameScript_GetText("TRADE_CANCELLED", -1, GENDER_NOT_APPLICABLE);
      SStrCopy(buf, message, sizeof(buf));
      message = buf;
      clearTrade = 1;
      memset(s_tradeItems, 0, sizeof(s_tradeItems));
      s_tradeGold[0] = 0;
      s_tradeGold[1] = 0;
      break;
    case 12:
      bagResult = (BAG_RESULT)netmsg->GetInt();
      failureForMe = netmsg->GetUchar();
      itemID = netmsg->GetInt();
      message = FrameScript_GetText("TRADE_FAILED", -1, GENDER_NOT_APPLICABLE);
      SStrCopy(buf, message, sizeof(buf));
      message = buf;
      clearTrade = 1;
      memset(s_tradeItems, 0, sizeof(s_tradeItems));
      s_tradeGold[0] = 0;
      s_tradeGold[1] = 0;
      break;
    case 4:
      message = FrameScript_GetText("TRADE_ACCEPTED", -1, GENDER_NOT_APPLICABLE);
      SStrCopy(buf, message, sizeof(buf));
      message = buf;
      break;
    case 5:
      message = FrameScript_GetText("ALREADY_TRADING", -1, GENDER_NOT_APPLICABLE);
      SStrCopy(buf, message, sizeof(buf));
      message = buf;
      clearTrade = 1;
      break;
    case 6:
      message = FrameScript_GetText("PLAYER_NOT_FOUND", -1, GENDER_NOT_APPLICABLE);
      SStrCopy(buf, message, sizeof(buf));
      message = buf;
      clearTrade = 1;
      break;
    case 7:
      message = FrameScript_GetText("TRADE_STATE_CHANGED", -1, GENDER_NOT_APPLICABLE);
      SStrCopy(buf, message, sizeof(buf));
      message = buf;
      break;
    case 8:
      message = FrameScript_GetText("TRADE_COMPLETE", -1, GENDER_NOT_APPLICABLE);
      SStrCopy(buf, message, sizeof(buf));
      message = buf;
      clearTrade = 1;
      memset(s_tradeItems, 0, sizeof(s_tradeItems));
      s_tradeGold[0] = 0;
      s_tradeGold[1] = 0;
      break;
    case 9:
      message = FrameScript_GetText("TRADE_UNACCEPTED", -1, GENDER_NOT_APPLICABLE);
      SStrCopy(buf, message, sizeof(buf));
      message = buf;
      break;
    case 10:
      message = FrameScript_GetText("TOO_FAR_TO_TRADE", -1, GENDER_NOT_APPLICABLE);
      SStrCopy(buf, message, sizeof(buf));
      message = buf;
      clearTrade = 1;
      break;
    case 13:
      message = FrameScript_GetText("TRADE_TARGET_DEAD", -1, GENDER_NOT_APPLICABLE);
      SStrCopy(buf, message, sizeof(buf));
      message = buf;
      clearTrade = 1;
      break;
    default:
      message = FrameScript_GetText("TRADE_STATUS_UNKNOWN", -1, GENDER_NOT_APPLICABLE);
      SStrCopy(buf, message, sizeof(buf));
      message = buf;
      break;
  }

  CGTradeInfo::HandleTradeMessage(status, bagResult, failureForMe != 0, itemID);
  if (clearTrade) {
    s_initiator = 0;
    s_tradePartner = 0;
  }
  if (message) {
    ConsoleWriteA(message, DEFAULT_COLOR);
  }
  return TRUE;
}

static BOOL TradeExtendedStatusHandler(LPVOID, NETMESSAGE, DWORD, CDataStore *msg) {
  BYTE whichPlayer;
  msg->Get(whichPlayer);
  FATALASSERT(whichPlayer == 0 || whichPlayer == 1);

  msg->Get(s_tradeStateIndex[whichPlayer]);
  msg->Get(s_tradeGold[whichPlayer]);
  for (int i = 0; i < 8; ++i) {
    memset(&s_tradeItems[whichPlayer][i], 0, sizeof(TradeItemData));
  }
  msg->Get(s_tradeProposedEnchantment[whichPlayer]);
  msg->Get(s_tradeProposedEnchantmentSlot[whichPlayer]);

  while (msg->Tell() < msg->Size()) {
    BYTE index;
    msg->Get(index);
    msg->Get(s_tradeItems[whichPlayer][index].entryID);
    msg->Get(s_tradeItems[whichPlayer][index].displayID);
    msg->Get(s_tradeItems[whichPlayer][index].count);
    msg->Get(s_tradeItems[whichPlayer][index].enchantmentID);
    msg->Get(s_tradeItems[whichPlayer][index].creator);
  }
  FATALASSERT(msg->IsRead() && msg->IsValid());
  CGTradeInfo::Update(s_tradeItems[1]);
  char buf[128];
  LPCSTR text = FrameScript_GetText("TRADE_ITEMS_MODIFIED", -1, GENDER_NOT_APPLICABLE);
  SStrCopy(buf, text, sizeof(buf));
  ConsoleWriteA(buf, DEFAULT_COLOR);
  return TRUE;
}

DWORDLONG Trade_C_GetTradeTarget() {
  return s_tradePartner;
}

int Trade_C_IsInitiator() {
  return s_initiator;
}

BOOL Trade_C_UseCursorItem() {
  return s_initiator && s_useCursorItem;
}

BOOL Trade_C_GetProposedEnchantment(UINT player, int &spellID, int &slot) {
  if (s_tradeProposedEnchantment[player] > 0) {
    spellID = s_tradeProposedEnchantment[player];
    slot = s_tradeProposedEnchantmentSlot[player];
    return TRUE;
  }
  return FALSE;
}

static void TradeNameCallback(int id, const DWORDLONG &guid, LPVOID, bool granted) {
  if (granted) {
    const NameCache *name = g_nameDBCache.GetRecord(guid, 0, 0, 0);
    if (name) {
      CGGameUI::DisplayError(GERR_INITIATE_TRADE_S, name->m_name);
    }
  }
}

void Trade_C_InitiateTrade(DWORDLONG target, int useCursorItem) {
  CDataStore msg;
  msg.Put(CMSG_INITIATE_TRADE);
  msg.Put(target);
  msg.Finalize();
  ClientServices_Send(&msg);

  s_initiator = 1;
  s_useCursorItem = useCursorItem;
  const NameCache *name = g_nameDBCache.GetRecord(target, target, TradeNameCallback, 0);
  if (name) {
    CGGameUI::DisplayError(GERR_INITIATE_TRADE_S, name->m_name);
  }
}

void Trade_C_BeginTrade() {
  CDataStore msg;
  msg.Put(CMSG_BEGIN_TRADE);
  msg.Finalize();
  ClientServices_Send(&msg);
}

void Trade_C_PlayerBusy() {
  CDataStore msg;
  msg.Put(CMSG_BUSY_TRADE);
  msg.Finalize();
  ClientServices_Send(&msg);
}

void Trade_C_PlayerIgnored() {
  CDataStore msg;
  msg.Put(CMSG_IGNORE_TRADE);
  msg.Finalize();
  ClientServices_Send(&msg);
}

void Trade_C_AcceptTrade() {
  CDataStore msg;
  msg.Put(CMSG_ACCEPT_TRADE);
  msg.Put((int)s_tradeStateIndex[1]);
  msg.Finalize();
  ClientServices_Send(&msg);
}

void Trade_C_UnacceptTrade() {
  CDataStore msg;
  msg.Put(CMSG_UNACCEPT_TRADE);
  msg.Finalize();
  ClientServices_Send(&msg);
}

void Trade_C_CancelTrade() {
  CDataStore msg;
  msg.Put(CMSG_CANCEL_TRADE);
  msg.Finalize();
  ClientServices_Send(&msg);
}

bool Trade_C_AddItem(DWORDLONG item, DWORDLONG itemContainer, UINT itemSlot, UINT tradeSlot) {
  CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (!player) {
    return false;
  }

  CGItem_C *itemPtr = static_cast<CGItem_C *>(ClntObjMgrObjectPtr(item, __FILE__, __LINE__));
  if (!itemPtr) {
    return false;
  }
  if (itemPtr->IsBound()) {
    return false;
  }

  BYTE       itemContainerIndex = player->FindSlotIndex(itemContainer);
  CDataStore msg;
  msg.Put(CMSG_SET_TRADE_ITEM);
  msg.Put((BYTE)tradeSlot);
  msg.Put(itemContainerIndex);
  msg.Put((BYTE)itemSlot);
  msg.Finalize();
  ClientServices_Send(&msg);
  return true;
}

void Trade_C_RemoveItem(UINT slot) {
  CDataStore msg;
  msg.Put(CMSG_CLEAR_TRADE_ITEM);
  msg.Put((BYTE)slot);
  msg.Finalize();
  ClientServices_Send(&msg);
}

void Trade_C_AddMoney(UINT money) {
  if (money) {
    UINT       gold = s_tradeGold[0] + money;
    CDataStore msg;
    msg.Put(CMSG_SET_TRADE_GOLD);
    msg.Put(gold);
    msg.Finalize();
    ClientServices_Send(&msg);
  }
}

void Trade_C_RemoveMoney(UINT money) {
  if (money) {
    if (money <= s_tradeGold[0]) {
      UINT       gold = s_tradeGold[0] - money;
      CDataStore msg;
      msg.Put(CMSG_SET_TRADE_GOLD);
      msg.Put(gold);
      msg.Finalize();
      ClientServices_Send(&msg);
    }
  }
}

UINT Trade_C_GetPlayerTradeGold() {
  return s_tradeGold[0];
}

UINT Trade_C_GetTargetTradeGold() {
  return s_tradeGold[1];
}

void Trade_C_Initialize() {
  ConsoleCommandRegister("trade", CCommand_Trade, GAME, 0);
  ConsoleCommandRegister("addtradeitem", CCommand_AddTradeItem, GAME, 0);
  ConsoleCommandRegister("cleartradeitem", CCommand_ClearTradeItem, GAME, 0);
  ConsoleCommandRegister("cleartrade", CCommand_ClearTrade, GAME, 0);
  ConsoleCommandRegister("accepttrade", CCommand_AcceptTrade, GAME, 0);
  ConsoleCommandRegister("canceltrade", CCommand_CancelTrade, GAME, 0);
  ConsoleCommandRegister("showtrade", CCommand_ShowTrade, GAME, 0);
  ConsoleCommandRegister("tradegold", CCommand_TradeGold, GAME, 0);
  ConsoleCommandRegister("unaccepttrade", CCommand_UnacceptTrade, GAME, 0);
  ClientServices_SetMessageHandler(SMSG_TRADE_STATUS, TradeStatusHandler, 0);
  ClientServices_SetMessageHandler(SMSG_TRADE_STATUS_EXTENDED, TradeExtendedStatusHandler, 0);
}

void Trade_C_Destroy() {
  ConsoleCommandUnregister("trade");
  ConsoleCommandUnregister("addtradeitem");
  ConsoleCommandUnregister("cleartradeitem");
  ConsoleCommandUnregister("cleartrade");
  ConsoleCommandUnregister("accepttrade");
  ConsoleCommandUnregister("canceltrade");
  ConsoleCommandUnregister("showtrade");
  ConsoleCommandUnregister("tradegold");
  ConsoleCommandUnregister("unaccepttrade");

  ClientServices_ClearMessageHandler(SMSG_TRADE_STATUS);
  ClientServices_ClearMessageHandler(SMSG_TRADE_STATUS_EXTENDED);
}
