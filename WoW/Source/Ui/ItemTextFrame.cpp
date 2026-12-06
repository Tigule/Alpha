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

#include "ItemTextFrame.h"

#include "DB/DBClient/DBCacheInstances.h"
#include "DB/DBClient/AutoCode/PageTextMaterialRec.h"
#include "Object/ItemStats.h"
#include "Object/ObjectClient/GameObject_C.h"
#include "Object/ObjectClient/Item_C.h"
#include "Object/ObjectClient/Player_C.h"
#include "ObjectMgrClient/ObjectMgrClient.h"
#include "Ui/ChatFrame.h"
#include "Ui/GameUI.h"

#include <FrameScript/FrameScript.h>
#include <lauxlib.h>
#include <lua.h>
#include <string.h>

DWORDLONG            CGItemText::m_itemGUID;
UINT                 CGItemText::m_currentPage;
TSGrowableArray<int> CGItemText::m_pages;
char                 CGItemText::m_text[0x200];

void CGItemText::InitializeGame() {
  m_itemGUID = 0;
  m_currentPage = 0;
  m_pages.SetCount(2);
  m_pages[0] = 0;
  m_pages[1] = 0;
  m_text[0] = 0;
}

void CGItemText::ShutdownGame() {
  m_pages.Clear();
}

void CGItemText::EnterWorld() {
}

void CGItemText::LeaveWorld() {
  SetItem(0, 0);
}

void CGItemText::ItemTextCallback(int id, const DWORDLONG &guid, LPVOID, bool granted) {
  if (granted && m_itemGUID == guid) {
    SetItem(guid, 1);
  }
}

void CGItemText::SetItem(const DWORDLONG &item, int callback) {
  if (!callback && item && item == m_itemGUID) {
    CGGameUI::ClearInteractTarget(m_itemGUID);
    FrameScript_SignalEvent(276);
    return;
  }

  if (item != m_itemGUID) {
    CGGameUI::ClearInteractTarget(m_itemGUID);
    m_itemGUID = item;
    m_currentPage = 0;
    m_pages[0] = 0;
    m_pages[1] = 0;
    m_text[0] = 0;
    if (!m_itemGUID) {
      FrameScript_SignalEvent(276);
      return;
    }
  }

  CGObject_C *object = ClntObjMgrObjectPtr(item, __FILE__, __LINE__);
  if (!object) {
    m_itemGUID = 0;
    return;
  }

  int page = object->GetPageTextID(ItemTextCallback);
  if (!page) {
    return;
  }

  m_pages[0] = page;
  const PageTextCache_C *text = g_pageTextCache.GetRecord(m_pages[m_currentPage], object->GetGUID(), ItemTextCallback, 0);
  if (!text) {
    return;
  }

  CGGameUI::SetInteractTarget(item, MAX_SHOP_DISTANCE_SQUARED);
  FrameScript_SignalEvent(273);

  if (object->IsA(ID_ITEM)) {
    CGItem_C *itemObject = (CGItem_C *)object;
    if (!itemObject->IsTranslated()) {
      CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
      if (player) {
        CGObject_C *container = ClntObjMgrObjectPtr(itemObject->GetContainedIn(), __FILE__, __LINE__);
        if (container) {
          int slot = container->GetBag()->GetIndexOfObject(object->GetGUID());
          if (slot >= 0) {
            player->ReadItem(itemObject->GetContainedIn(), slot);
          }
        }
      }
    } else {
      DisplayText(item, 1);
    }
  } else {
    DisplayText(item, 1);
  }
}

void CGItemText::DisplayText(const DWORDLONG &item, int useSkill) {
  if (item != m_itemGUID) {
    return;
  }

  CGObject_C *object = ClntObjMgrObjectPtr(item, __FILE__, __LINE__);
  if (!object) {
    return;
  }

  const PageTextCache_C *text = g_pageTextCache.GetRecord(m_pages[m_currentPage], object->GetGUID(), ItemTextCallback, 0);
  if (!text) {
    return;
  }

  if (m_pages.Count() == m_currentPage + 2) {
    m_pages.SetCount(m_pages.Count() * 2);
  }
  m_pages[m_currentPage + 1] = text->m_nextPage;

  if (object->GetType() & TYPE_ITEM) {
    CGItem_C *itemObject = (CGItem_C *)object;
    if (itemObject->IsTranslated()) {
      SStrCopy(m_text, text->m_text, sizeof(m_text));
    } else {
      const ItemStats_C *stats = g_itemDBCache.GetRecord(object->GetEntryID(), 0, 0, 0);
      FATALASSERT(stats);

      UINT skill = 0;
      if (useSkill) {
        CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
        if (player) {
          player->GetLanguageSkill(stats->m_languageID, skill);
        }
      }

      CGChat::TranslateMessage(stats->m_languageID, skill, text->m_text, m_text, sizeof(m_text), 1);
    }
  } else if (object->GetType() & TYPE_GAMEOBJECT) {
    UINT language = ((CGGameObject_C *)object)->GetPageTextLanguage();

    UINT skill = 0;
    if (useSkill) {
      CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
      if (player) {
        player->GetLanguageSkill(language, skill);
      }
    }

    CGChat::TranslateMessage(language, skill, text->m_text, m_text, sizeof(m_text), 1);
  }

  FrameScript_SignalEvent(275);
}

void CGItemText::PrevPage() {
  if (m_itemGUID && m_currentPage > 0) {
    --m_currentPage;
    DisplayText(m_itemGUID, 1);
  }
}

void CGItemText::NextPage() {
  if (m_itemGUID && m_pages[m_currentPage + 1] > 0) {
    ++m_currentPage;
    DisplayText(m_itemGUID, 1);
  }
}

static int Script_ItemTextGetItem(lua_State *L) {
  LPCSTR      name = NULL;
  CGObject_C *object = ClntObjMgrObjectPtr(CGItemText::GetItem(), __FILE__, __LINE__);
  if (object) {
    name = object->GetObjectName();
  }
  lua_pushstring(L, name);
  return 1;
}

static int Script_ItemTextGetMaterial(lua_State *L) {
  CGObject_C *object = ClntObjMgrObjectPtr(CGItemText::GetItem(), __FILE__, __LINE__);
  if (object) {
    int material = 0;
    if (object->IsA(ID_ITEM)) {
      const ItemStats_C *stats = g_itemDBCache.GetRecord(object->GetEntryID(), 0, 0, 0);
      if (stats) {
        material = stats->m_pageMaterial;
      }
    } else if (object->IsA(ID_GAMEOBJECT)) {
      material = ((CGGameObject_C *)object)->GetPageTextMaterial();
    }
    if (material > 0) {
      const PageTextMaterialRec *rec = g_pageTextMaterialDB.GetRecord(material);
      if (rec) {
        lua_pushstring(L, rec->m_name);
        return 1;
      }
    }
  }
  lua_pushnil(L);
  return 1;
}

static int Script_ItemTextGetPage(lua_State *L) {
  lua_pushnumber(L, CGItemText::GetCurrentPage() + 1);
  return 1;
}

static int Script_ItemTextGetText(lua_State *L) {
  lua_pushstring(L, CGItemText::GetText());
  return 1;
}

static int Script_ItemTextHasNextPage(lua_State *L) {
  if (CGItemText::HasNextPage()) {
    lua_pushnumber(L, 1.0);
  } else {
    lua_pushnil(L);
  }
  return 1;
}

static int Script_ItemTextPrevPage(lua_State *L) {
  CGItemText::PrevPage();
  return 0;
}

static int Script_ItemTextNextPage(lua_State *L) {
  CGItemText::NextPage();
  return 0;
}

static int Script_CloseItemText(lua_State *) {
  CGItemText::SetItem(0, 0);
  return 0;
}

static FrameScript_Method s_ScriptFunctions[8] = {
    {    "ItemTextGetItem",     Script_ItemTextGetItem},
    {"ItemTextGetMaterial", Script_ItemTextGetMaterial},
    {    "ItemTextGetPage",     Script_ItemTextGetPage},
    {    "ItemTextGetText",     Script_ItemTextGetText},
    {"ItemTextHasNextPage", Script_ItemTextHasNextPage},
    {   "ItemTextPrevPage",    Script_ItemTextPrevPage},
    {   "ItemTextNextPage",    Script_ItemTextNextPage},
    {      "CloseItemText",       Script_CloseItemText}
};

void ItemTextRegisterScriptFunctions() {
  for (UINT i = 0; i < 8; ++i) {
    FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
  }
}

void ItemTextUnregisterScriptFunctions() {
  for (UINT i = 0; i < 8; ++i) {
    FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
  }
}
