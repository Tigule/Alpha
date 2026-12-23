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

#include "GameUI.h"
#include "ActionBarFrame.h"
#include "ContainerFrame.h"
#include "MerchantFrame.h"
#include "DB/DBClient/DBCacheInstances.h"
#include "DB/DBClient/DBClient.h"
#include "DB/WowLocale.h"
#include "Object/ItemStats.h"
#include "Object/ObjectClient/Bag_C.h"
#include "Object/ObjectClient/Container_C.h"
#include "Object/ObjectClient/Item_C.h"
#include "Object/ObjectClient/Object_C.h"
#include "Object/ObjectClient/Player_C.h"
#include "Object/ObjectClient/Unit_C.h"
#include "ObjectMgrClient/ObjectMgrClient.h"
#include "UIUtil/Cursor.h"

#include <FrameScript/FrameScript.h>
#include <Frame/CSimpleRender.h>

#include <lauxlib.h>
#include <lua.h>
#include <storm.h>
#include <string.h>

int  Spell_C_GetItemCooldown(int itemID, UINT *duration, DWORD *startTime, UINT *enable);
bool Spell_C_IsTargeting();
bool Spell_C_CanTargetItems();
bool Spell_C_HandleSpriteClick(CGObject_C *object);
void Spell_C_StopTargeting();
void SetPortraitTexture(CSimpleTexture *texture, LPCSTR textureFile);

WOWGUID CGContainerInfo::m_containers[10];

static BOOL UpdateContainerContents(WOWGUID guid, UINT offset, UINT, LPCVOID prevValue, LPVOID) {
  CGContainerInfo::UpdateContents(guid);
  CGObject_C *object = ClntObjMgrObjectPtr(guid, __FILE__, __LINE__);
  if (object) {
    UINT     slot = (offset - 8) / 8;
    CGBag_C *bag = object->GetBag();
    WOWGUID  item = bag->GetItem(slot);
    if (*(const WOWGUID *)prevValue != item) {
      CGGameUI::UnlockItem(item);
    }
  }
  return TRUE;
}

static BOOL UpdateInvContents(WOWGUID guid, UINT offset, UINT, LPCVOID prevValue, LPVOID) {
  CGContainerInfo::UpdateContents(guid);
  CGObject_C *object = ClntObjMgrObjectPtr(guid, __FILE__, __LINE__);
  if (!object) {
    return TRUE;
  }

  offset /= sizeof(WOWGUID);
  WOWGUID item = ((CGPlayer_C *)object)->CGPlayer_C::GetBag()->GetItem(offset);
  if (*(const WOWGUID *)prevValue != item) {
    CGGameUI::UnlockItem(item);
  }
  return TRUE;
}

static BOOL InvUpdateHandler(WOWGUID, UINT, UINT, LPCVOID, LPVOID) {
  CGContainerInfo::UpdateContainers();
  return TRUE;
}

void CGContainerInfo::EnterWorld() {
  WOWGUID player = ClntObjMgrGetActivePlayer();
  ClntObjMgrSetObjMirrorHandler(player, CGPlayer_C::OffsetOf(ID_PLAYER) + offsetof(CGPlayerData, invSlots) + INVSLOT_BAG0 * sizeof(WOWGUID), NUM_BAG_SLOTS * sizeof(WOWGUID), InvUpdateHandler, 0, HANDLER_PRIORITY_NORMAL);
  for (int slot = BACKPACK_FIRST; slot <= BACKPACK_LAST; ++slot) {
    player = ClntObjMgrGetActivePlayer();
    ClntObjMgrSetObjMirrorHandler(player, CGPlayer_C::OffsetOf(ID_PLAYER) + offsetof(CGPlayerData, invSlots) + slot * sizeof(WOWGUID), sizeof(WOWGUID), UpdateInvContents, 0, HANDLER_PRIORITY_NORMAL);
  }
  player = ClntObjMgrGetActivePlayer();
  ClntObjMgrSetObjMirrorHandler(player, CGPlayer_C::OffsetOf(ID_PLAYER) + offsetof(CGPlayerData, invSlots) + BANKBAG_FIRST * sizeof(WOWGUID), NUM_BANKBAG_SLOTS * sizeof(WOWGUID), InvUpdateHandler, 0, HANDLER_PRIORITY_NORMAL);
  m_containers[0] = 0;
  memcpy(&m_containers[1], &m_containers[0], sizeof(m_containers) - sizeof(m_containers[0]));
  UpdateContainers();
}

void CGContainerInfo::LeaveWorld() {
  for (int i = 0; i < sizeof(m_containers) / sizeof(m_containers[0]); ++i) {
    if (m_containers[i]) {
      CGObject_C *object = ClntObjMgrObjectPtr(m_containers[i], __FILE__, __LINE__);
      if (object) {
        int slots = object->GetBag()->NumSlots();
        for (int item = 0; item < slots; ++item) {
          ClntObjMgrUnsetObjMirrorHandler(m_containers[i], CGContainer_C::OffsetOf(ID_CONTAINER) + offsetof(CGContainerData, m_slots) + item * sizeof(WOWGUID), UpdateContainerContents, 0);
        }
      }
      FrameScript_SignalEvent(306, "%d", i + 1);
    }
  }

  WOWGUID player;
  for (int slot = BACKPACK_FIRST; slot <= BACKPACK_LAST; ++slot) {
    player = ClntObjMgrGetActivePlayer();
    ClntObjMgrUnsetObjMirrorHandler(player, CGPlayer_C::OffsetOf(ID_PLAYER) + offsetof(CGPlayerData, invSlots) + slot * sizeof(WOWGUID), UpdateInvContents, 0);
  }
  player = ClntObjMgrGetActivePlayer();
  ClntObjMgrUnsetObjMirrorHandler(player, CGPlayer_C::OffsetOf(ID_PLAYER) + offsetof(CGPlayerData, invSlots) + INVSLOT_BAG0 * sizeof(WOWGUID), InvUpdateHandler, 0);
  player = ClntObjMgrGetActivePlayer();
  ClntObjMgrUnsetObjMirrorHandler(player, CGPlayer_C::OffsetOf(ID_PLAYER) + offsetof(CGPlayerData, invSlots) + BANKBAG_FIRST * sizeof(WOWGUID), InvUpdateHandler, 0);
}

void CGContainerInfo::UpdateContainers() {
  CGPlayer_C *object = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (!object) {
    return;
  }

  CGBag_C *inventory = object->CGPlayer_C::GetBag();
  for (int index = 0; index < sizeof(m_containers) / sizeof(m_containers[0]); ++index) {
    UINT    slot = index < NUM_BAG_SLOTS ? INVSLOT_BAG0 + index : BANKBAG_FIRST + index - NUM_BAG_SLOTS;
    WOWGUID container = inventory->GetItem(slot);
    if (container == m_containers[index]) {
      continue;
    }

    if (m_containers[index]) {
      CGObject_C *oldObject = ClntObjMgrObjectPtr(m_containers[index], __FILE__, __LINE__);
      if (oldObject) {
        CGBag_C *oldBag = oldObject->GetBag();
        int slots = oldBag->NumSlots();
        for (int item = 0; item < slots; ++item) {
          ClntObjMgrUnsetObjMirrorHandler(m_containers[index], CGContainer_C::OffsetOf(ID_CONTAINER) + offsetof(CGContainerData, m_slots) + item * sizeof(WOWGUID), UpdateContainerContents, 0);
        }
      }
      FrameScript_SignalEvent(306, "%d", index + 1);
    }

    if (container) {
      CGObject_C *newObject = ClntObjMgrObjectPtr(container, __FILE__, __LINE__);
      if (newObject) {
        CGBag_C *newBag = newObject->GetBag();
        int slots = newBag->NumSlots();
        for (int item = 0; item < slots; ++item) {
          ClntObjMgrSetObjMirrorHandler(container, CGContainer_C::OffsetOf(ID_CONTAINER) + offsetof(CGContainerData, m_slots) + item * sizeof(WOWGUID), sizeof(WOWGUID), UpdateContainerContents, 0, HANDLER_PRIORITY_NORMAL);
        }
      }
    }
    m_containers[index] = container;
  }
}

void CGContainerInfo::UpdateContents(WOWGUID guid) {
  CGActionBar::UpdateUsable();
  if (guid == ClntObjMgrGetActivePlayer()) {
    FrameScript_SignalEvent(305, "%d", 0);
    return;
  }
  for (UINT index = 0; index < 10; ++index) {
    if (m_containers[index] == guid) {
      FrameScript_SignalEvent(305, "%d", index + 1);
      return;
    }
  }
}

void CGContainerInfo::UpdateCooldowns() {
  FrameScript_SignalEvent(307);
}

void CGContainerInfo::OpenContainer(WOWGUID container) {
  if (container == ClntObjMgrGetActivePlayer()) {
    FrameScript_SignalEvent(304, "%d", 0);
    return;
  }

  for (UINT index = 0; index < 10; ++index) {
    if (m_containers[index] == container) {
      FrameScript_SignalEvent(304, "%d", index + 1);
    }
  }
}

void CGContainerInfo::UpdateItem(WOWGUID item) {
  CGItem_C *itemPtr = static_cast<CGItem_C *>(ClntObjMgrObjectPtr(item, __FILE__, __LINE__));
  if (itemPtr) {
    if (itemPtr->GetOwner() == ClntObjMgrGetActivePlayer()) {
      UpdateContents(itemPtr->GetContainedIn());
    }
  }
}

static int Script_GetContainerNumSlots(lua_State *L) {
  if (!lua_isnumber(L, 1)) {
    luaL_error(L, "Usage: GetContainerNumSlots(index)");
    return 0;
  }
  if (!ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__)) {
    lua_pushnumber(L, 0.0);
    return 1;
  }
  int index = (int)lua_tonumber(L, 1) - 1;
  if (index == -1) {
    lua_pushnumber(L, 16.0);
    return 1;
  }
  if (index >= 0 && index < 10) {
    CGObject_C *object = ClntObjMgrObjectPtr(CGContainerInfo::GetContainer(index), __FILE__, __LINE__);
    if (object) {
      lua_pushnumber(L, object->GetBag()->NumSlots());
      return 1;
    }
  }
  lua_pushnumber(L, 0.0);
  return 1;
}

static int Script_GetContainerItemInfo(lua_State *L) {
  if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
    luaL_error(L, "Usage: GetContainerItemInfo(index, slot)");
    return 0;
  }
  CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (!player) {
    return 0;
  }
  CGBag_C *bag = NULL;
  int      index = (int)lua_tonumber(L, 1) - 1;
  if (index == -1) {
    bag = player->CGPlayer_C::GetBag();
  } else if (index >= 0 && index < 10) {
    CGObject_C *object = ClntObjMgrObjectPtr(CGContainerInfo::GetContainer(index), __FILE__, __LINE__);
    if (object) {
      bag = object->GetBag();
    }
  }
  int slot = (int)lua_tonumber(L, 2) - 1;
  if (bag == player->CGPlayer_C::GetBag()) {
    slot += BACKPACK_FIRST;
  }
  CGItem_C *item = bag && slot >= 0 && slot < (int)bag->NumSlots()
                       ? static_cast<CGItem_C *>(ClntObjMgrObjectPtr(bag->GetItem(slot), __FILE__, __LINE__))
                       : 0;
  if (!item) {
    return 0;
  }
  LPCSTR path = ClientDBStringLookup(SLOOKUP_INVENTORYICONPATH);
  LPCSTR separator = *path ? "\\" : "";
  char   buffer[MAX_PATH];
  SStrPrintf(buffer, sizeof(buffer), "%s%s%s", path, separator, item->GetInventoryArt());
  lua_pushstring(L, buffer);
  lua_pushnumber(L, item->GetStackCount());
  if (item->IsLocked()) {
    lua_pushnumber(L, 1.0);
  } else {
    lua_pushnil(L);
  }
  const ItemStats *stats = g_itemDBCache.GetRecord(item->GetEntryID(), 0, 0, 0);
  if (stats && stats->m_inventoryType) {
    lua_pushnumber(L, stats->m_overallQualityID);
  } else {
    lua_pushnumber(L, -1.0);
  }
  return 4;
}

static int Script_GetContainerItemLink(lua_State *L) {
  if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
    luaL_error(L, "Usage: GetContainerItemLink(index, slot)");
    return 0;
  }
  CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (!player) {
    return 0;
  }
  CGBag_C *bag = NULL;
  int      index = (int)lua_tonumber(L, 1) - 1;
  if (index == -1) {
    bag = player->CGPlayer_C::GetBag();
  } else if (index >= 0 && index < 10) {
    CGObject_C *object = ClntObjMgrObjectPtr(CGContainerInfo::GetContainer(index), __FILE__, __LINE__);
    if (object) {
      bag = object->GetBag();
    }
  }
  int slot = (int)lua_tonumber(L, 2) - 1;
  if (bag == player->CGPlayer_C::GetBag()) {
    slot += BACKPACK_FIRST;
  }
  CGItem_C *item = bag && slot >= 0 && slot < (int)bag->NumSlots()
                       ? static_cast<CGItem_C *>(ClntObjMgrObjectPtr(bag->GetItem(slot), __FILE__, __LINE__))
                       : 0;
  if (!item) {
    return 0;
  }
  const ItemStats *stats = g_itemDBCache.GetRecord(item->GetEntryID(), 0, 0, 0);
  if (!stats) {
    return 0;
  }
  char link[1024];
  SStrPrintf(link, sizeof(link), "|Hitem:%d|h[%s]|h", item->GetEntryID(), stats->m_displayName[0]);
  lua_pushstring(L, link);
  return 1;
}

static int Script_GetContainerItemCooldown(lua_State *L) {
  if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
    luaL_error(L, "Usage: GetContainerItemCooldown(index, slot)");
    return 0;
  }
  CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (player) {
    CGBag_C *bag = NULL;
    int      index = (int)lua_tonumber(L, 1) - 1;
    if (index == -1) {
      bag = player->CGPlayer_C::GetBag();
    } else if (index >= 0 && index < 10) {
      CGObject_C *object = ClntObjMgrObjectPtr(CGContainerInfo::GetContainer(index), __FILE__, __LINE__);
      if (object) {
        bag = object->GetBag();
      }
    }
    int slot = (int)lua_tonumber(L, 2) - 1;
    if (bag == player->CGPlayer_C::GetBag()) {
      slot += BACKPACK_FIRST;
    }
    if (bag && slot >= 0 && slot < (int)bag->NumSlots()) {
      CGItem_C *item = static_cast<CGItem_C *>(ClntObjMgrObjectPtr(bag->GetItem(slot), __FILE__, __LINE__));
      if (item) {
        DWORD startTime = 0;
        UINT  duration = 0;
        UINT  enable = 0;
        Spell_C_GetItemCooldown(item->GetEntryID(), &duration, &startTime, &enable);
        lua_pushnumber(L, (double)startTime * 0.001);
        lua_pushnumber(L, (double)duration * 0.001);
        lua_pushnumber(L, enable);
        return 3;
      }
    }
  }
  lua_pushnumber(L, 0.0);
  lua_pushnumber(L, 0.0);
  lua_pushnumber(L, 0.0);
  return 3;
}

static int Script_PickupContainerItem(lua_State *L) {
  if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
    luaL_error(L, "Usage: PickupContainerItem(index, slot)");
    return 0;
  }
  CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (!player || (!CGGameUI::HasPlayerControl() && !player->IsOnTaxi())) {
    return 0;
  }

  int      index = (int)lua_tonumber(L, 1) - 1;
  WOWGUID  containerGUID;
  CGBag_C *bag;
  if (index == -1) {
    bag = player->CGPlayer_C::GetBag();
    containerGUID = player->GetGUID();
  } else {
    if (index < 0 || index >= 10) {
      return 0;
    }
    CGObject_C *object = ClntObjMgrObjectPtr(CGContainerInfo::GetContainer(index), __FILE__, __LINE__);
    if (!object) {
      return 0;
    }
    bag = object->GetBag();
    containerGUID = object->GetGUID();
  }
  if (!bag) {
    return 0;
  }

  int slot = (int)lua_tonumber(L, 2) - 1;
  if (bag == player->CGPlayer_C::GetBag()) {
    slot += BACKPACK_FIRST;
  }
  if (slot < 0 || slot >= (int)bag->NumSlots()) {
    return 0;
  }
  WOWGUID cursorItem;
  WOWGUID cursorItemContainer;
  UINT    cursorItemSlot;
  CGGameUI::GetCursorItem(cursorItem, cursorItemContainer, cursorItemSlot);
  UINT virtualItem;
  UINT virtualSlot;
  CGGameUI::GetCursorVirtualItem(virtualItem, virtualSlot);
  CGItem_C *item = static_cast<CGItem_C *>(ClntObjMgrObjectPtr(bag->GetItem(slot), __FILE__, __LINE__));
  WOWGUID   itemGUID = item ? item->GetGUID() : 0;

  if (!cursorItem && !virtualItem) {
    if (!item || item->IsLocked()) {
      return 0;
    }
    if (Spell_C_IsTargeting() && Spell_C_CanTargetItems()) {
      Spell_C_HandleSpriteClick(item);
    } else if (CGPlayer_C::IsGiftWrapping()) {
      player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
      if (player) {
        player->GiftWrap(item);
      }
    } else {
      CGGameUI::SetCursorItem(itemGUID, containerGUID, slot, 1, 0);
      CGGameUI::LockItem(itemGUID);
    }
  } else if (cursorItem) {
    if (itemGUID == cursorItem) {
      CGGameUI::ClearCursor(1);
      return 0;
    }

    int split = CGGameUI::GetCursorStackSplit();
    if (split) {
      player->SplitItem(cursorItem, cursorItemContainer, cursorItemSlot, containerGUID, slot, split);
      CGGameUI::ClearCursor(0);
      return 0;
    }

    if (itemGUID && !cursorItemContainer) {
      return 0;
    }
    if (item && item->IsLocked()) {
      return 0;
    }
    CGGameUI::LockItem(itemGUID);
    player->SwapItems(cursorItem, cursorItemContainer, cursorItemSlot, containerGUID, slot, 0);
    CGGameUI::ClearCursor(0);
  } else {
    if (CGGameUI::GetCursorType() == UICURSOR_LOOT) {
      player->PutLootInSlot(containerGUID, slot, virtualSlot);
    } else if (CGGameUI::GetCursorType() == UICURSOR_MERCHANT) {
      if (!CGMerchantInfo::GetMerchant()) {
        return 0;
      }
      CGPlayer_C::XBuyItemInSlot(CGMerchantInfo::GetMerchant(), CGMerchantInfo::GetItem(virtualSlot)->m_itemType, 1, containerGUID, slot);
    }
    CGGameUI::ClearCursor(1);
  }
  return 0;
}

static int Script_SplitContainerItem(lua_State *L) {
  if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
    luaL_error(L, "Usage: SplitContainerItem(index, slot, amount)");
    return 0;
  }
  CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (!player || (!CGGameUI::HasPlayerControl() && !player->IsOnTaxi())) {
    return 0;
  }

  int      index = (int)lua_tonumber(L, 1) - 1;
  WOWGUID  containerGUID;
  CGBag_C *bag;
  if (index == -1) {
    bag = player->CGPlayer_C::GetBag();
    containerGUID = player->GetGUID();
  } else {
    if (index < 0 || index >= 10) {
      return 0;
    }
    CGObject_C *object = ClntObjMgrObjectPtr(CGContainerInfo::GetContainer(index), __FILE__, __LINE__);
    if (!object) {
      return 0;
    }
    bag = object->GetBag();
    containerGUID = object->GetGUID();
  }
  if (!bag) {
    return 0;
  }

  int slot = (int)lua_tonumber(L, 2) - 1;
  if (bag == player->CGPlayer_C::GetBag()) {
    slot += BACKPACK_FIRST;
  }
  if (slot < 0 || slot >= (int)bag->NumSlots()) {
    return 0;
  }
  CGItem_C *item = static_cast<CGItem_C *>(ClntObjMgrObjectPtr(bag->GetItem(slot), __FILE__, __LINE__));
  WOWGUID   itemGUID = item ? item->GetGUID() : 0;
  if (!item || item->IsLocked()) {
    return 0;
  }
  int split = lua_tonumber(L, 3);
  if (split < 1 || split > item->GetStackCount()) {
    return 0;
  }
  CGGameUI::ClearCursor(1);
  Spell_C_StopTargeting();
  if (split == item->GetStackCount()) {
    CGGameUI::SetCursorItem(itemGUID, containerGUID, slot, 1, 0);
    CGGameUI::LockItem(itemGUID);
    return 0;
  }

  CGGameUI::SetCursorItem(itemGUID, containerGUID, slot, 1, split);
  CGGameUI::LockItem(itemGUID);
  return 0;
}

static int Script_UseContainerItem(lua_State *L) {
  if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
    luaL_error(L, "Usage: UseContainerItem(index, slot)");
    return 0;
  }
  if (!CGGameUI::HasPlayerControl()) {
    return 0;
  }
  CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (!player) {
    return 0;
  }

  int      index = (int)lua_tonumber(L, 1) - 1;
  WOWGUID  container;
  CGBag_C *bag;
  if (index == -1) {
    bag = player->CGPlayer_C::GetBag();
    container = player->GetGUID();
  } else {
    if (index < 0 || index >= 4) {
      return 0;
    }
    CGObject_C *object = ClntObjMgrObjectPtr(CGContainerInfo::GetContainer(index), __FILE__, __LINE__);
    if (!object) {
      return 0;
    }
    bag = object->GetBag();
    container = object->GetGUID();
  }
  if (!bag) {
    return 0;
  }

  int slot = (int)lua_tonumber(L, 2) - 1;
  if (bag == player->CGPlayer_C::GetBag()) {
    slot += BACKPACK_FIRST;
  }
  if (slot < 0 || slot >= (int)bag->NumSlots()) {
    return 0;
  }
  CGGameUI::ClearCursor(1);
  CGItem_C *item = static_cast<CGItem_C *>(ClntObjMgrObjectPtr(bag->GetItem(slot), __FILE__, __LINE__));
  WOWGUID   itemGUID = item ? item->GetGUID() : 0;
  if (!item || item->IsLocked()) {
    return 0;
  }
  if (CGMerchantInfo::GetMerchant()) {
    CGPlayer_C::SellItem(CGMerchantInfo::GetMerchant(), itemGUID, 0);
    CGGameUI::LockItem(itemGUID);
  } else if (item->IsA(TYPE_CONTAINER)) {
    player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
    if (player) {
      player->AutoEquipItem(container, slot, 0);
      CGGameUI::LockItem(itemGUID);
    }
  } else {
    item->Use();
  }
  return 0;
}

static int Script_ShowContainerSellCursor(lua_State *L) {
  if (Spell_C_IsTargeting()) {
    return 0;
  }
  if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
    luaL_error(L, "Usage: ShowContainerSellCursor(index, slot)");
    return 0;
  }
  CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (!player) {
    return 0;
  }
  int      index = (int)lua_tonumber(L, 1) - 1;
  CGBag_C *bag;
  if (index == -1) {
    bag = player->CGPlayer_C::GetBag();
  } else {
    if (index < 0 || index >= 4) {
      return 0;
    }
    CGObject_C *container = ClntObjMgrObjectPtr(CGContainerInfo::GetContainer(index), __FILE__, __LINE__);
    if (!container) {
      return 0;
    }
    bag = container->GetBag();
  }
  if (bag) {
    int slot = (int)lua_tonumber(L, 2) - 1;
    if (bag == player->CGPlayer_C::GetBag()) {
      slot += 23;
    }
    if (slot >= 0 && slot < (int)bag->NumSlots()) {
      CGItem_C *item = static_cast<CGItem_C *>(ClntObjMgrObjectPtr(bag->GetItem(slot), __FILE__, __LINE__));
      if (item && !item->IsLocked()) {
        CursorModelSetSequence(BUY_CURSOR);
      }
    }
  }
  return 0;
}

static int Script_SetBagPortaitTexture(lua_State *L) {
  CSimpleTexture *texture = (CSimpleTexture *)FrameScript_GetObjectThis(L);
  if (!lua_isnumber(L, 2)) {
    luaL_error(L, "Usage: SetBagPortaitTexture(tetxure, slot)");
    return 0;
  }
  int index = (int)lua_tonumber(L, 2) - 1;
  if (index == -1) {
    return 0;
  }
  if (index < 0 || index >= 10) {
    luaL_error(L, "Invalid slot in SetBagPortaitTexture");
    return 0;
  }
  texture->SetTexture(0);
  WOWGUID   container = CGContainerInfo::GetContainer(index);
  CGItem_C *item = static_cast<CGItem_C *>(ClntObjMgrObjectPtr(container, __FILE__, __LINE__));
  if (item) {
    LPCSTR path = ClientDBStringLookup(SLOOKUP_INVENTORYICONPATH);
    LPCSTR separator = *path ? "\\" : "";
    char   buffer[MAX_PATH];
    SStrPrintf(buffer, sizeof(buffer), "%s%s%s.blp", path, separator, item->GetInventoryArt());
    SetPortraitTexture(texture, buffer);
  }
  return 0;
}

static int Script_GetBagName(lua_State *L) {
  if (!lua_isnumber(L, 1)) {
    luaL_error(L, "Usage: GetBagName(index)");
    return 0;
  }
  if (ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__)) {
    int index = (int)lua_tonumber(L, 1) - 1;
    if (index == -1) {
      lua_pushstring(L, FrameScript_GetText("BACKPACK_TOOLTIP", -1, GENDER_NOT_APPLICABLE));
      return 1;
    }
    if (index >= 0 && index < 10) {
      CGItem_C *item = static_cast<CGItem_C *>(ClntObjMgrObjectPtr(CGContainerInfo::GetContainer(index), __FILE__, __LINE__));
      if (item) {
        const ItemStats *stats = g_itemDBCache.GetRecord(item->GetEntryID(), 0, 0, 0);
        if (stats) {
          lua_pushstring(L, stats->m_displayName[0]);
          return 1;
        }
      }
    }
  }
  lua_pushnil(L);
  return 1;
}

static FrameScript_Method s_ScriptFunctions[10] = {
    {    "GetContainerNumSlots",     Script_GetContainerNumSlots},
    {    "GetContainerItemInfo",     Script_GetContainerItemInfo},
    {    "GetContainerItemLink",     Script_GetContainerItemLink},
    {"GetContainerItemCooldown", Script_GetContainerItemCooldown},
    {     "PickupContainerItem",      Script_PickupContainerItem},
    {      "SplitContainerItem",       Script_SplitContainerItem},
    {        "UseContainerItem",         Script_UseContainerItem},
    { "ShowContainerSellCursor",  Script_ShowContainerSellCursor},
    {    "SetBagPortaitTexture",     Script_SetBagPortaitTexture},
    {              "GetBagName",               Script_GetBagName}
};

void ContainerRegisterScriptFunctions() {
  for (UINT i = 0; i < 10; ++i) {
    FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
  }
}

void ContainerUnregisterScriptFunctions() {
  for (UINT i = 0; i < 10; ++i) {
    FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
  }
}
