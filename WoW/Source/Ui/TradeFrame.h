#ifndef WOW_SOURCE_UI_TRADEFRAME_H
#define WOW_SOURCE_UI_TRADEFRAME_H

#include "Ui/GameUI.h"

#include "Object/ObjectClient/Bag_C.h"

struct TradeItemData {
  UINT    entryID;
  UINT    displayID;
  UINT    count;
  UINT    enchantmentID;
  WOWGUID creator;
};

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
  static void SetTradePartner(WOWGUID partner);
  static WOWGUID GetTradePartner() {
    return m_tradingPlayer;
  }
  static BOOL    SetPlayerItem(int index, WOWGUID guid, WOWGUID bag, BYTE slot);
  static WOWGUID GetPlayerTradeSlot(int index) {
    return index >= 0 && index < 8 ? m_playerItems[index] : 0;
  }
  static void      GetPlayerItemInfo(int index, WOWGUID &guid, WOWGUID &bag, BYTE &slot) {
    guid = GetPlayerTradeSlot(index);
    if (guid) {
      bag = m_playerItemBag[index];
      slot = m_playerItemSlot[index];
    } else {
      bag = 0;
      slot = 0;
    }
  }
  static int GetTargetTradeItem(int index) {
    return index >= 0 && index < 8 ? m_targetItems[index] : 0;
  }
  static int GetTargetTradeItemCount(int index) {
    if (index >= 0 && index < 8) {
      return m_targetItemCount[index];
    }
    return 0;
  }
  static int GetTargetTradeItemEnachantment(int index) {
    if (index >= 0 && index < 8) {
      return m_targetItemEnchantment[index];
    }
    return 0;
  }
  static WOWGUID GetTargetTradeItemCreator(int index) {
    if (index >= 0 && index < 8) {
      return m_targetItemCreator[index];
    }
    return 0;
  }
  static void RemovePlayerItem(WOWGUID guid);
  static void UpdatePlayerItem(WOWGUID guid);
  static int GetPlayerEnchantSlot() {
    return m_playerEnchantSlot;
  }
  static int GetTargetEnchantSlot() {
    return m_targetEnchantSlot;
  }
  static void            UnlockTradeItems();
  static GAME_ERROR_TYPE GetGameError(BAG_RESULT bagResult, int myFailure);

 protected:
  static WOWGUID m_tradingPlayer;
  static int     m_playerAccepted;
  static int     m_targetAccepted;
  static WOWGUID m_playerItems[8];
  static WOWGUID m_playerItemBag[8];
  static BYTE    m_playerItemSlot[8];
  static int     m_targetItems[8];
  static int     m_targetItemCount[8];
  static int     m_targetItemEnchantment[8];
  static WOWGUID m_targetItemCreator[8];
  static int     m_playerEnchantSlot;
  static int     m_targetEnchantSlot;
  static UINT    m_playerMoney;
  static UINT    m_targetMoney;
};

#endif
