#include <Base/Base.h>
#include <Frame/CSimpleTop.h>
#include <Frame/CSimpleModel.h>
#include <WowConst.h>
#include <MapDefs.h>
#include <WorldClient/World.h>
#include "Net/NetClient/NetClient.h"
#include "Object/ObjectClient/Unit_C.h"
#include "ObjectMgrClient/ObjectMgrClient.h"
#include "SoundInterface/SoundInterface.h"
#include "UIUtil/InputControl.h"
#include "WorldFrame.h"
#include "GameUI.h"
#include "DB/DBClient/DBCacheInstances.h"
#include "Object/ObjectClient/Player_C.h"
#include "Object/ObjectClient/Item_C.h"
#include <regex/regex.h>

#include "LootFrame.h"

#include "DB/DBClient/DBCacheInstances.h"
#include "DB/DBClient/DBClient.h"
#include "DB/DBClient/AutoCode/ItemDisplayInfoRec.h"
#include "FrameScript/FrameScript.h"
#include "FrameXML/LoadXML.h"
#include "Object/ItemStats.h"
#include "Object/ObjectClient/Object_C.h"
#include "Object/ObjectClient/Player_C.h"
#include "SoundInterface/SoundInterface.h"
#include "Ui/GameUI.h"

#include <Frame/CSimpleRender.h>
#include <lauxlib.h>
#include <lua.h>
#include <string.h>

#ifdef GetObject
#undef GetObject
#endif

class CGUnit_C;

void   SetPortraitTexture(CSimpleTexture *texture, const CGUnit_C *unit);
void   CurrencyBreakdown(int money, int coins[]);
LPCSTR CurrencyAbbreviation(int coinType);

static char buffer[MAX_PATH];
static char moneyBuf[128];

DWORDLONG    CGLootInfo::m_object;
int          CGLootInfo::m_coins;
CGLootSlot   CGLootInfo::m_loot[16];
LOOT_ACQUIRE CGLootInfo::m_lootType;
UINT         CGLootInfo::m_itemsPending;

void CGLootInfo::InitializeGame() {
  m_object = 0;
}

void CGLootInfo::ShutdownGame() {
}

void CGLootInfo::EnterWorld() {
}

void CGLootInfo::LeaveWorld() {
  CGGameUI::CloseLoot(1, 0);
}

void CGLootInfo::SetObject(CGObject_C *object, int coins, LOOT_ACQUIRE lootType) {
  if (m_object) {
    for (UINT index = 0; index < (sizeof(m_loot) / sizeof(m_loot[0])); ++index) {
      if (m_loot[index].pending) {
        g_itemDBCache.CancelCallback(m_loot[index].itemID, LootButtonItemStatsCallback, 0);
      }
    }
    m_object = 0;
    FrameScript_SignalEvent(252);
  }

  if (object) {
    m_object = object->GetGUID();
    m_coins = coins;
    m_lootType = lootType;
    memset(m_loot, 0, sizeof(m_loot));
    m_itemsPending = 0;

    UINT itemCount = 0;
    for (UINT slot = 0; slot < (sizeof(m_loot) / sizeof(m_loot[0])); ++slot) {
      UINT itemID = CGPlayer_C::GetLootItem(slot);
      if (itemID) {
        CGLootSlot &loot = m_loot[itemCount++];
        loot.itemID = itemID;
        loot.itemDisplayID = CGPlayer_C::GetLootItemDisplayID(slot);
        loot.quantity = CGPlayer_C::GetLootItemQuantity(slot);
        loot.slot = slot;
      }
    }

    for (UINT index = 0; index < itemCount; ++index) {
      CGLootSlot &loot = m_loot[index];
      if (g_itemDBCache.GetRecord(loot.itemID, m_object, LootButtonItemStatsCallback, 0)) {
        loot.pending = 0;
      } else {
        loot.pending = 1;
        ++m_itemsPending;
      }
    }

    if (!m_itemsPending) {
      FrameScript_SignalEvent(250);
    }
  }
}

void CGLootInfo::ClearSlot(BYTE _slot) {
  UINT index;

  for (index = 0; index < (sizeof(m_loot) / sizeof(m_loot[0])); ++index) {
    if (m_loot[index].itemID && _slot == m_loot[index].slot) {
      break;
    }
  }
  if (index < (sizeof(m_loot) / sizeof(m_loot[0]))) {
    if (m_loot[index].pending) {
      g_itemDBCache.CancelCallback(m_loot[index].itemID, LootButtonItemStatsCallback, 0);
    }

    memset(&m_loot[index], 0, sizeof(m_loot[index]));
    if (m_coins) {
      ++index;
    }
    FrameScript_SignalEvent(251, "%d", index + 1);
    if (!HasLoot()) {
      CGGameUI::CloseLoot(1, 0);
    }
  }
}

int CGLootInfo::GetNumItems() {
  if (!m_object) {
    return 0;
  }

  int count = 0;

  for (UINT index = 0; index < (sizeof(m_loot) / sizeof(m_loot[0])); ++index) {
    if (m_loot[index].itemID > 0) {
      count = index + 1;
    }
  }

  if (m_coins) {
    ++count;
  }

  return count;
}

int CGLootInfo::GetLootItem(UINT slot) {
  if (!m_object) {
    return 0;
  }
  if (m_coins) {
    if (!slot) {
      return 0;
    }
    --slot;
  }
  FATALASSERT(slot < (sizeof(m_loot) / sizeof(m_loot[0])));
  return m_loot[slot].itemID;
}

int CGLootInfo::GetLootQuantity(UINT slot) {
  if (!m_object) {
    return 0;
  }
  if (m_coins) {
    if (!slot) {
      return 0;
    }
    --slot;
  }
  FATALASSERT(slot < (sizeof(m_loot) / sizeof(m_loot[0])));
  return m_loot[slot].quantity;
}

int CGLootInfo::GetLootQuality(UINT slot) {
  if (!m_object) {
    return 0;
  }
  if (m_coins) {
    if (!slot) {
      return 0;
    }
    --slot;
  }
  FATALASSERT(slot < (sizeof(m_loot) / sizeof(m_loot[0])));
  const ItemStats_C *stats = g_itemDBCache.GetRecord(m_loot[slot].itemID, 0, 0, 0);
  return stats && stats->m_inventoryType ? stats->m_overallQualityID : -1;
}

int CGLootInfo::GetLootCoin(UINT slot) {
  return m_object && m_coins > 0 && !slot ? m_coins : 0;
}

LPCSTR CGLootInfo::GetLootSlotTexture(UINT slot) {
  if (!m_object) {
    return NULL;
  }

  LPCSTR path = ClientDBStringLookup(SLOOKUP_INVENTORYICONPATH);
  SStrPrintf(buffer, sizeof(buffer), "%s%s", path, *path ? "\\" : "");

  if (m_coins) {
    if (!slot) {
      if (m_coins < 0) {
        return NULL;
      }
      SStrPack(
          buffer, m_coins < 10 ? "INV_Misc_Coin_05" : m_coins < 100 ? "INV_Misc_Coin_06" : m_coins < 1000 ? "INV_Misc_Coin_03"
          : m_coins < 10000 ? "INV_Misc_Coin_04" : m_coins < 100000 ? "INV_Misc_Coin_01" : "INV_Misc_Coin_02", sizeof(buffer)
      );
      return buffer;
    }
    --slot;
  }

  FATALASSERT(slot < (sizeof(m_loot) / sizeof(m_loot[0])));
  if (!m_loot[slot].itemID) {
    return NULL;
  }
  const ItemDisplayInfoRec *displayInfo = g_itemDisplayInfoDB.GetRecord(m_loot[slot].itemDisplayID);
  if (displayInfo && *displayInfo->m_inventoryIcon) {
    SStrPack(buffer, displayInfo->m_inventoryIcon, sizeof(buffer));
  } else {
    SStrPack(buffer, "INV_Misc_QuestionMark", sizeof(buffer));
  }
  return buffer;
}

LPCSTR CGLootInfo::GetLootSlotText(UINT slot) {
  if (!m_object) {
    return NULL;
  }
  if (m_coins) {
    if (!slot) {
      if (m_coins < 0) {
        return NULL;
      }
      char buf[64];
      char coinName[32];
      int  coins[3];
      CurrencyBreakdown(m_coins, coins);
      int first = 1;
      for (int coin = 2; coin >= 0; --coin) {
        if (coins[coin]) {
          LPCSTR text = CurrencyAbbreviation(coin);
          text = FrameScript_GetText(text, -1, GENDER_NOT_APPLICABLE);
          SStrCopy(coinName, text, sizeof(coinName));
          if (first) {
            SStrPrintf(moneyBuf, sizeof(moneyBuf), "%d %s%s", coins[coin], coinName, coin > 0 ? "\n" : "");
            first = 0;
          } else {
            SStrPrintf(buf, sizeof(buf), "%d %s%s", coins[coin], coinName, coin > 0 ? "\n" : "");
            SStrPack(moneyBuf, buf, sizeof(moneyBuf));
          }
        }
      }
      return moneyBuf;
    }
    --slot;
  }

  FATALASSERT(slot < (sizeof(m_loot) / sizeof(m_loot[0])));
  if (!m_loot[slot].itemID) {
    return NULL;
  }
  const ItemStats_C *stats = g_itemDBCache.GetRecord(m_loot[slot].itemID, m_object, 0, 0);
  if (!stats) {
    return NULL;
  }
  return stats->m_displayName[0];
}

LPCSTR CGLootInfo::GetLootSlotLink(UINT slot, char *link, UINT size) {
  if (!m_object) {
    return NULL;
  }
  if (m_coins) {
    if (!slot) {
      return NULL;
    }
    --slot;
  }
  FATALASSERT(slot < (sizeof(m_loot) / sizeof(m_loot[0])));
  if (!m_loot[slot].itemID) {
    return NULL;
  }
  const ItemStats_C *stats = g_itemDBCache.GetRecord(m_loot[slot].itemID, m_object, 0, 0);
  if (stats) {
    SStrPrintf(link, size, "|Hitem:%d|h[%s]|h", m_loot[slot].itemID, stats->m_displayName[0]);
    return link;
  }
  return NULL;
}

LOOT_ACQUIRE CGLootInfo::GetLootType() {
  return m_lootType;
}

void CGLootInfo::CoinsCleared() {
  if (m_coins > 0) {
    m_coins = -1;
    FrameScript_SignalEvent(251, "%d", 1);
  }
}

BOOL CGLootInfo::LootSlot(UINT slot, int force) {
  CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (!player) {
    return TRUE;
  }

  UINT origSlot = slot;
  if (m_coins) {
    if (!slot) {
      if (m_coins > 0) {
        SndInterfacePlayInterfaceSound("LOOTWINDOWCOINSOUND");
        player->LootMoney();
        m_coins = -1;
        FrameScript_SignalEvent(251, "%d", 1);
        if (!HasLoot()) {
          CGGameUI::CloseLoot(1, 0);
        }
      }
      return TRUE;
    }
    --slot;
  }

  FATALASSERT(slot < (sizeof(m_loot) / sizeof(m_loot[0])));
  if (!m_loot[slot].itemID) {
    return TRUE;
  }

  const ItemStats_C *stats = g_itemDBCache.GetRecord(m_loot[slot].itemID, m_object, 0, 0);
  FATALASSERT(stats);
  if (stats->m_bonding == 1 && !force) {
    FrameScript_SignalEvent(268, "%u", origSlot + 1);
  } else {
    SndInterfacePlayItemSound(ITEMSOUND_PICKUP, stats->m_displayInfoID);
    player->AutoStoreLootItem(m_loot[slot].slot);
  }
  return TRUE;
}

BOOL CGLootInfo::HasLoot() {
  if (!ClntObjMgrObjectPtr(m_object, __FILE__, __LINE__)) {
    return FALSE;
  }

  if (m_coins > 0) {
    return TRUE;
  }

  for (UINT index = 0; index < (sizeof(m_loot) / sizeof(m_loot[0])); ++index) {
    if (m_loot[index].itemID) {
      return TRUE;
    }
  }

  return FALSE;
}

void CGLootInfo::LootButtonItemStatsCallback(int id, const DWORDLONG &guid, LPVOID, bool) {
  for (UINT index = 0; index < (sizeof(m_loot) / sizeof(m_loot[0])); ++index) {
    if (m_loot[index].pending && m_loot[index].itemID == id) {
      m_loot[index].pending = 0;
    }
  }

  if (!--m_itemsPending) {
    FrameScript_SignalEvent(250);
  }
}

static int Script_SetLootPortrait(lua_State *L) {
  CSimpleTexture *texture = (CSimpleTexture *)FrameScript_GetObjectThis(L);

  CGObject_C *object = ClntObjMgrObjectPtr(CGLootInfo::GetObject(), __FILE__, __LINE__);
  if (object && object->IsA(ID_UNIT)) {
    SetPortraitTexture(texture, (CGUnit_C *)object);
    lua_pushnumber(L, 1.0);
  } else {
    texture->SetTexture(0);
    lua_pushnil(L);
  }
  return 1;
}

static int Script_GetNumLootItems(lua_State *L) {
  lua_pushnumber(L, CGLootInfo::GetNumItems());
  return 1;
}

static int Script_GetLootSlotInfo(lua_State *L) {
  if (!lua_isnumber(L, 1)) {
    luaL_error(L, "Usage: GetLootSlotInfo(slot)");
    return 0;
  }
  UINT slot = (UINT)lua_tonumber(L, 1) - 1;
  lua_pushstring(L, CGLootInfo::GetLootSlotTexture(slot));
  lua_pushstring(L, CGLootInfo::GetLootSlotText(slot));
  lua_pushnumber(L, CGLootInfo::GetLootQuantity(slot));
  lua_pushnumber(L, CGLootInfo::GetLootQuality(slot));
  return 4;
}

static int Script_GetLootSlotLink(lua_State *L) {
  if (!lua_isnumber(L, 1)) {
    luaL_error(L, "Usage: GetLootSlotLink(slot)");
    return 0;
  }
  int  slot = (int)lua_tonumber(L, 1) - 1;
  char link[1024];
  lua_pushstring(L, CGLootInfo::GetLootSlotLink(slot, link, sizeof(link)));
  return 1;
}

static int Script_LootSlotIsItem(lua_State *L) {
  if (!lua_isnumber(L, 1)) {
    luaL_error(L, "Usage: LootSlotIsItem(slot)");
    return 0;
  }
  int slot = (int)lua_tonumber(L, 1) - 1;
  if (CGLootInfo::GetLootItem(slot) > 0) {
    lua_pushnumber(L, 1.0);
  } else {
    lua_pushnil(L);
  }
  return 1;
}

static int Script_LootSlotIsCoin(lua_State *L) {
  if (!lua_isnumber(L, 1)) {
    luaL_error(L, "Usage: LootSlotIsCoin(slot)");
    return 0;
  }
  int slot = (int)lua_tonumber(L, 1) - 1;
  if (CGLootInfo::GetLootCoin(slot) > 0) {
    lua_pushnumber(L, 1.0);
  } else {
    lua_pushnil(L);
  }
  return 1;
}

static int Script_LootSlot(lua_State *L) {
  if (!lua_isnumber(L, 1)) {
    luaL_error(L, "Usage: LootSlot(slot [, force])");
    return 0;
  }
  int slot = (int)lua_tonumber(L, 1) - 1;
  int force = 0;
  if (lua_isnumber(L, 2)) {
    force = lua_tonumber(L, 2);
  }
  lua_pushnumber(L, CGLootInfo::LootSlot(slot, force));
  return 1;
}

static int Script_CloseLoot(lua_State *L) {
  CGGameUI::CloseLoot(1, 0);
  int displayError = 0;
  if (lua_isnumber(L, 1)) {
    displayError = lua_tonumber(L, 1);
  } else if (lua_isstring(L, 1)) {
    displayError = StringToBOOL(lua_tostring(L, 1));
  }
  if (displayError) {
    CGGameUI::DisplayError(GERR_LOOT_NO_UI);
  }
  return 0;
}

static int Script_IsFishingLoot(lua_State *L) {
  if (CGLootInfo::GetLootType() == LOOT_ACQUIRE_FISHING) {
    lua_pushnumber(L, 1.0);
  } else {
    lua_pushnil(L);
  }
  return 1;
}

static FrameScript_Method s_ScriptFunctions[9] = {
    {"SetLootPortrait", Script_SetLootPortrait},
    {"GetNumLootItems", Script_GetNumLootItems},
    {"GetLootSlotInfo", Script_GetLootSlotInfo},
    {"GetLootSlotLink", Script_GetLootSlotLink},
    { "LootSlotIsItem",  Script_LootSlotIsItem},
    { "LootSlotIsCoin",  Script_LootSlotIsCoin},
    {       "LootSlot",        Script_LootSlot},
    {      "CloseLoot",       Script_CloseLoot},
    {  "IsFishingLoot",   Script_IsFishingLoot}
};

void LootInfoRegisterScriptFunctions() {
  for (UINT i = 0; i < 9; ++i) {
    FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
  }
}

void LootInfoUnregisterScriptFunctions() {
  for (UINT i = 0; i < 9; ++i) {
    FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
  }
}
