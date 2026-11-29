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

#include "WowSvcs/WowSvcsClient/ClientServices.h"
#include "ChatFrame.h"
#include "GameUI.h"
#include "SpellBookFrame.h"
#include "Object/ObjectClient/Object_C.h"
#include "Object/ObjectClient/Unit_C.h"
#include "ObjectMgrClient/ObjectMgrClient.h"
#include "WowSvcs/WowSvcsClient/FriendList.h"

#include <Base/CDataStore.h>
#include <FrameScript/FrameScript.h>

#include <lauxlib.h>
#include <lua.h>

class CGItem_C;
DWORDLONG Script_GetGUIDFromName(LPCSTR name);
bool      Spell_C_CastSpell(int spellID, const CGItem_C *item);
bool      Spell_C_HandleSpriteClick(CGObject_C *object);

class CGDuelInfo {
 public:
  static void InitializeGame();
  static void ShutdownGame();
  static void StartDuel();
  static void AcceptDuel();
  static void CancelDuel();

 private:
  static BOOL OnDuelRequested(LPVOID, NETMESSAGE msgId, DWORD eventTime, CDataStore *msg);
  static BOOL OnDuelOutOfBounds(LPVOID, NETMESSAGE msgId, DWORD eventTime, CDataStore *msg);
  static BOOL OnDuelInBounds(LPVOID, NETMESSAGE msgId, DWORD eventTime, CDataStore *msg);
  static BOOL OnDuelComplete(LPVOID, NETMESSAGE msgId, DWORD eventTime, CDataStore *msg);
  static BOOL OnDuelWinner(LPVOID, NETMESSAGE msgId, DWORD eventTime, CDataStore *msg);

 protected:
  static DWORDLONG m_arbiter;
};

DWORDLONG CGDuelInfo::m_arbiter;

void CGDuelInfo::InitializeGame() {
  ClientServices_SetMessageHandler(SMSG_DUEL_REQUESTED, OnDuelRequested, 0);
  ClientServices_SetMessageHandler(SMSG_DUEL_OUTOFBOUNDS, OnDuelOutOfBounds, 0);
  ClientServices_SetMessageHandler(SMSG_DUEL_INBOUNDS, OnDuelInBounds, 0);
  ClientServices_SetMessageHandler(SMSG_DUEL_COMPLETE, OnDuelComplete, 0);
  ClientServices_SetMessageHandler(SMSG_DUEL_WINNER, OnDuelWinner, 0);
}

void CGDuelInfo::ShutdownGame() {
  ClientServices_ClearMessageHandler(SMSG_DUEL_REQUESTED);
  ClientServices_ClearMessageHandler(SMSG_DUEL_OUTOFBOUNDS);
  ClientServices_ClearMessageHandler(SMSG_DUEL_INBOUNDS);
  ClientServices_ClearMessageHandler(SMSG_DUEL_COMPLETE);
  ClientServices_ClearMessageHandler(SMSG_DUEL_WINNER);
}

void CGDuelInfo::StartDuel() {
  Spell_C_CastSpell(CGSpellBook::GetDuelSpell(), 0);
}

void CGDuelInfo::AcceptDuel() {
  CDataStore msg;
  msg.Put(CMSG_DUEL_ACCEPTED);
  msg.Put(m_arbiter);
  msg.Finalize();
  ClientServices_Send(&msg);
}

void CGDuelInfo::CancelDuel() {
  CDataStore msg;
  msg.Put(CMSG_DUEL_CANCELLED);
  msg.Put(m_arbiter);
  msg.Finalize();
  ClientServices_Send(&msg);
}

BOOL CGDuelInfo::OnDuelRequested(LPVOID, NETMESSAGE msgId, DWORD eventTime, CDataStore *msg) {
  DWORDLONG requestedBy;
  msg->Get(m_arbiter);
  msg->Get(requestedBy);

  if (requestedBy == ClntObjMgrGetActivePlayer()) {
    CGGameUI::DisplayError(GERR_DUEL_REQUESTED);
    AcceptDuel();
  } else if (g_friendList->IsIgnored(requestedBy)) {
    CancelDuel();
    m_arbiter = 0;
  } else {
    CGUnit_C *unit = static_cast<CGUnit_C *>(ClntObjMgrObjectPtr(requestedBy, __FILE__, __LINE__));
    if (unit) {
      FrameScript_SignalEvent(363, "%s", unit->GetUnitName());
    }
  }
  return TRUE;
}

BOOL CGDuelInfo::OnDuelOutOfBounds(LPVOID, NETMESSAGE msgId, DWORD eventTime, CDataStore *msg) {
  FrameScript_SignalEvent(364);
  return TRUE;
}

BOOL CGDuelInfo::OnDuelInBounds(LPVOID, NETMESSAGE msgId, DWORD eventTime, CDataStore *msg) {
  FrameScript_SignalEvent(365);
  return TRUE;
}

BOOL CGDuelInfo::OnDuelComplete(LPVOID, NETMESSAGE msgId, DWORD eventTime, CDataStore *msg) {
  BYTE started;
  msg->Get(started);
  if (m_arbiter) {
    if (!started) {
      CGGameUI::DisplayError(GERR_DUEL_CANCELLED);
    }
    m_arbiter = 0;
    FrameScript_SignalEvent(366);
  }
  return TRUE;
}

BOOL CGDuelInfo::OnDuelWinner(LPVOID, NETMESSAGE msgId, DWORD eventTime, CDataStore *msg) {
  BYTE fled;
  char message[1024];
  char beaten[48];
  char winner[48];
  msg->Get(fled);
  msg->GetString(winner, sizeof(winner));
  msg->GetString(beaten, sizeof(beaten));
  if (fled) {
    SStrPrintf(message, sizeof(message), FrameScript_GetText("DUEL_WINNER_RETREAT", -1, GENDER_NOT_APPLICABLE), winner, beaten);
  } else {
    SStrPrintf(message, sizeof(message), FrameScript_GetText("DUEL_WINNER_KNOCKOUT", -1, GENDER_NOT_APPLICABLE), winner, beaten);
  }
  CGChat::AddChatMessage(message, SLASH_CMD_SYSTEM, 0, 0, 0, 0, 0);
  return TRUE;
}

static int Script_StartDuel(lua_State *L) {
  CGDuelInfo::StartDuel();
  if (lua_isstring(L, 1)) {
    DWORDLONG   guid = CGGameUI::ClosestObjectMatch(lua_tostring(L, 1), TYPE_UNIT);
    CGObject_C *object = ClntObjMgrObjectPtr(guid, __FILE__, __LINE__);
    if (object) {
      Spell_C_HandleSpriteClick(object);
    }
  }
  return 0;
}

static int Script_StartDuelUnit(lua_State *L) {
  if (lua_isstring(L, 1)) {
    CGDuelInfo::StartDuel();
    DWORDLONG   guid = Script_GetGUIDFromName(lua_tostring(L, 1));
    CGObject_C *object = ClntObjMgrObjectPtr(guid, __FILE__, __LINE__);
    if (object) {
      Spell_C_HandleSpriteClick(object);
    }
    return 0;
  }
  luaL_error(L, "Usage: StartDuelUnit(\"unit\")");
  return 0;
}

static int Script_AcceptDuel(lua_State *L) {
  CGDuelInfo::AcceptDuel();
  return 0;
}

static int Script_CancelDuel(lua_State *L) {
  CGDuelInfo::CancelDuel();
  return 0;
}

static FrameScript_Method s_ScriptFunctions[4] = {
    {    "StartDuel",     Script_StartDuel},
    {"StartDuelUnit", Script_StartDuelUnit},
    {   "AcceptDuel",    Script_AcceptDuel},
    {   "CancelDuel",    Script_CancelDuel}
};

void DuelInfoRegisterScriptFunctions() {
  for (UINT i = 0; i < 4; ++i) {
    FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
  }
}

void DuelInfoUnregisterScriptFunctions() {
  for (UINT i = 0; i < 4; ++i) {
    FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
  }
}
