#ifdef WOW_STORM_ENTRYPOINT
#include <StormStartup.h>
#endif

#ifdef __APPLE__
#define BOOL OBJC_BOOL
#import <AppKit/AppKit.h>
#undef BOOL
#endif

#include <Base/Base.h>
#include <Gx/Gx.h>
#include <WowConst.h>

#include <Event/EvtApi.h>
#include <Base/CDataStore.h>
#include <Base/CmdLine.h>
#include <Base/Status.h>
#include <FrameScript/FrameScript.h>
#include <Os/W32/Debugging.h>
#include <Os/W32/OsGui.h>
#include <Os/W32/OsFile.h>
#include <Os/W32/OsMemory.h>
#include <Os/OsTime.h>
#include <Scrn/Scrn.h>
#include <Services/AsyncFileRead.h>
#include <Services/SysMessage.h>
#include <Tempest/c3vector.h>
#include <Tempest/crandom.h>
#include <storm.h>

#include "Console/ConsoleClient.h"
#include "Console/ConsoleVar.h"
#include "Client.h"

#ifdef __APPLE__
#include "Mac/Source/MacClient.h"

namespace MoreCocoa {
BOOL AutoReleaseFlush(LPCVOID, LPVOID);
}
#endif

#include "Glue/CGlueMgr.h"
#include "UIUtil/Tooltip.h"
#include "Ui/ChatFrame.h"
#include "Ui/WorldFrame.h"
#include "UIUtil/InputControl.h"
#include "WowSvcs/WowSvcsClient/ClientConnection.h"
#include "Object/Object.h"
#include "DB/DBClient/DBCacheInstances.h"
#include <MapDefs.h>
#include <Gxu/IGxuLight.h>
#include "SoundInterface/SoundInterface.h"
#include "DB/DBClient/AutoCode/MapRec.h"
#include "Game/GameTime.h"
#include "Object/MovementData.h"
#include "Object/ObjectClient/Item_C.h"
#include "Object/ObjectClient/GameObject_C.h"
#include "Object/ObjectClient/Object_C.h"
#include "Object/ObjectClient/Player_C.h"
#include "Object/ObjectClient/Unit_C.h"
#include "Object/ObjectClient/ZoneDebug.h"
#include "ObjectMgrClient/ObjectMgrClient.h"
#include "Ui/GameUI.h"
#include "WowSvcs/WowSvcsClient/ClientServices.h"
#include "WowSvcs/WowSvcsClient/FriendList.h"
#include "WorldClient/AreaList.h"
#include "WorldClient/World.h"

#include <stdio.h>
#include <string.h>

typedef void (*SPROCESSCOMPLETIONPROC)(LPVOID);

UINT ClientSetTimer(UINT timeout, CLIENTTIMERHANDLER handler, LPVOID param) {
  return EventSetTimer(timeout, handler, param);
}

UINT ClientSetTimer(UINT timeout, CLIENTGUIDTIMERHANDLER handler, WOWGUID guid, LPVOID param) {
  return EventSetTimer(timeout, handler, guid, param);
}

static BOOL ReceiveObjectRotation(LPVOID, NETMESSAGE msgId, DWORD time, CDataStore *msg) {
  float facing;
  float anchorfacing;

  msg->Get(facing);
  msg->Get(anchorfacing);
  ConsoleWriteA("facing: %g degrees, anchor: %g degrees", DEFAULT_COLOR, facing * 57.29578f, anchorfacing * 57.29578f);
  return TRUE;
}

void               OsIMEInitialize();
void               OsIMEDestroy();
void               TextureInitialize();
void               TextureDestroy();
void               ModelInitialize();
void               ModelDestroy();
void               ObjectAllocInitialize();
void               ObjectAllocDestroy();
void               ClientDBInitialize();
void               ClientDBShutdown();
void               ComponentInitialize();
void               ComponentShutdown();
BOOL               FrameXML_RegisterDefault();
void               FrameXML_ClearFactories();
void               GlueScriptEventsInitialize();
void               ScriptEventsInitialize();
void               CharCustomizationInitialize();
void               CharCustomizationShutdown();
void               CameraInitialize();
void               CameraDestroy();
void               SpellVisualsInitialize();
void               SpellVisualsShutdown();
void               SpellTableInitialize();
void               SpellTableDestroy();
void               PlayerNameInitialize();
void               PlayerNameShutdown();
void               WeaponTrailsInitialize();
void               WeaponTrailsShutdown();
void               ShadowInit();
void               ShadowDestroy();
void               LootInitialize();
void               LootDestroy();
void               TaxiMapInitialize();
void               TaxiMapShutdown();
void               Trade_C_Initialize();
void               Trade_C_Destroy();
void               SmartScreenRectClearAllGrids();
void               ValidateNameInitialize();
void               ValidateNameDestroy();
void               ViolenceLevelsInitialize();
void               ViolenceLevelsShutdown();
void               InstallGameConsoleCommands();
void               UninstallGameConsoleCommands();
void               WorldTextClearStrings();
BOOL               SCreateProcess(LPCSTR applicationName, char *commandLine, SPROCESSCOMPLETIONPROC completionProc, LPVOID completionParam);
BOOL               ModelCacheUpdate(DWORD currentTime, CStatus *status);
void               TextureCacheUpdate(DWORD currentTime, CStatus *status);
void               OsGetExePath(char *buffer, DWORD chars);
NTempest::CRndSeed g_rndSeed;
CVar              *g_realmNameVar;
CVar              *g_realmAddressVar;
HEVENTCONTEXT      g_clientEventContext;

static const ARGLIST s_wowArgList[17] = {
    {SCMD_TYPE_BOOL, 15,     "640x480", 0},
    {SCMD_TYPE_BOOL, 16,     "800x600", 0},
    {SCMD_TYPE_BOOL, 17,    "1024x768", 0},
    {SCMD_TYPE_BOOL, 18,    "1280x960", 0},
    {SCMD_TYPE_BOOL, 19,   "1280x1024", 0},
    {SCMD_TYPE_BOOL, 20,   "1600x1200", 0},
    {SCMD_TYPE_BOOL, 22,       "16bit", 0},
    {SCMD_TYPE_BOOL, 21,    "uptodate", 0},
    {SCMD_TYPE_BOOL, 26,     "nosound", 0},
    {SCMD_TYPE_BOOL, 24,    "nofixlag", 0},
    {SCMD_TYPE_BOOL, 28,         "d16", 0},
    {SCMD_TYPE_BOOL, 29,         "d24", 0},
    {SCMD_TYPE_BOOL, 30,         "d32", 0},
    {SCMD_TYPE_BOOL, 31,    "windowed", 0},
    {SCMD_TYPE_BOOL, 36,    "hwdetect", 0},
    {SCMD_TYPE_BOOL, 34,     "skiptos", 0},
    {SCMD_TYPE_BOOL, 35, "keepsession", 0}
};

static LPCSTR s_archiveNames[8] = {"Data\\model.MPQ",     "Data\\texture.MPQ", "Data\\sound.MPQ",  "Data\\misc.MPQ",
                                   "Data\\interface.MPQ", "Data\\fonts.MPQ",   "Data\\speech.MPQ", "Data\\dbc.MPQ"};

static SArchive          *s_archive[8];
LoginData                 s_loginData;
static CVar              *s_errorFileCvar;
static CVar              *s_errorsCvar;
static CVar              *s_minErrorLevelCvar;
static CVar              *s_maxErrorLevelCvar;
static CVar              *s_errorFilterCvar;
static CVar              *s_debugTargetInfoCvar;
static CVar              *s_debugShowGUIDsCvar;
static CVar              *s_desktopGammaCvar;
static CVar              *s_gammaCvar;
static CVar              *s_profanityFilterCvar;
static UINT               s_cacheUpdateTimerHandle;
static int                clientGameInitialized = 0;
static BYTE               s_newZoneID;
static NTempest::C3Vector s_newPosition;
static float              s_newFacing;
static LPCSTR             s_newMapname;

static BOOL CacheUpdateHandler(LPCVOID eventData, LPVOID arg);
static void CacheUpdateInitialize();
static void CacheUpdateShutdown();
static void ClientRegisterConsoleCommands();
static void ClientUnregisterConsoleCommands();
static BOOL ReceiveObjectRotation(LPVOID, NETMESSAGE msgId, DWORD time, CDataStore *msg);
static BOOL ClientChatHandler(LPVOID, NETMESSAGE msgID, DWORD timestamp, CDataStore *msg);
static BOOL ChannelNotifyHandler(LPVOID param, NETMESSAGE msgId, DWORD timestamp, CDataStore *msg);
static BOOL ClientTextEmoteHandler(LPVOID, NETMESSAGE msgID, DWORD timestamp, CDataStore *msg);
static BOOL ClientChannelListHandler(LPVOID param, NETMESSAGE msgId, DWORD timestamp, CDataStore *msg);
static BOOL MovementLoggingHandler(LPVOID param, NETMESSAGE msgID, DWORD time, CDataStore *msg);
static BOOL MovementFallLoggingHandler(LPVOID param, NETMESSAGE msgId, DWORD time, CDataStore *msg);
static BOOL LookupResultsHandler(LPVOID, NETMESSAGE msgID, DWORD timestamp, CDataStore *msg);
static BOOL ReceiveObjectPosition(LPVOID, NETMESSAGE msgId, DWORD time, CDataStore *msg);
static BOOL PlayedTimeHandler(LPVOID param, NETMESSAGE msgId, DWORD timestamp, CDataStore *msg);
static void FormatTime(char *buf, int len, int secs);
static BOOL NotifyHandler(LPVOID, NETMESSAGE msgID, DWORD timestamp, CDataStore *msg);
static BOOL TransferAbortedHandler(LPVOID param, NETMESSAGE msgId, DWORD timestamp, CDataStore *msg);
static BOOL TransferPendingHandler(LPVOID param, NETMESSAGE msgId, DWORD timestamp, CDataStore *msg);
static void MovementInit();
static BOOL LoadNewWorld(LPCVOID eventData, LPVOID param);
static BOOL NewWorldHandler(LPVOID, NETMESSAGE msgID, DWORD timestamp, CDataStore *msg);
static BOOL ClientIdle(LPCVOID data, LPVOID);
static BOOL ClientFocus(LPCVOID packetData, LPVOID);

typedef WOWGUID (*GETLOCALTARGETPROC)(CGPlayer_C *);

static bool ErrorDisplayCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg);
static bool ErrorDisplayMinLevelCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg);
static bool ErrorDisplayMaxLevelCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg);
static bool ErrorDisplayFilterCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg);
static bool DebugTargetInfoCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg);
static bool DebugShowGUIDsCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg);
static bool GammaCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg);
static bool DesktopGammaCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg);
static bool ProfanityFilterCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg);

static void DisplayErrorLevelStatus();
static void PrintFilterMask();
static BOOL SetFilterMask(LPCSTR filterString);

static BOOL CCommand_ReloadUI(LPCSTR command, LPCSTR arguments);
static BOOL CCommand_ToggleLighting(LPCSTR command, LPCSTR arguments);
static BOOL CCommand_ToggleFog(LPCSTR command, LPCSTR arguments);
static BOOL CCommand_ToggleDepthTesting(LPCSTR command, LPCSTR arguments);
static BOOL CCommand_ToggleDepthSetting(LPCSTR command, LPCSTR arguments);
static BOOL CCommand_ToggleCulling(LPCSTR command, LPCSTR arguments);
static BOOL CCommand_ToggleDblBuffer(LPCSTR command, LPCSTR arguments);
static BOOL CCommand_SetResolutionXY(LPCSTR command, LPCSTR arguments);
static BOOL CCommand_SetResolutionMode(LPCSTR command, LPCSTR arguments);
static BOOL CCommand_SetColorDepth(LPCSTR command, LPCSTR arguments);
static BOOL CCommand_SetAPI(LPCSTR command, LPCSTR arguments);
static BOOL CCommand_Bug(LPCSTR command, LPCSTR args);

static BOOL ClientChatHandler(LPVOID, NETMESSAGE msgID, DWORD timestamp, CDataStore *msg) {
  return CGChat::ChatHandler(msg);
}

static BOOL ChannelNotifyHandler(LPVOID, NETMESSAGE, DWORD, CDataStore *msg) {
  CGChat::ChannelNotify(msg);
  return TRUE;
}

static BOOL ClientTextEmoteHandler(LPVOID, NETMESSAGE msgID, DWORD timestamp, CDataStore *msg) {
  return CGChat::HandleTextEmote(msg);
}

static BOOL ClientChannelListHandler(LPVOID, NETMESSAGE, DWORD, CDataStore *msg) {
  CGChat::ChannelList(msg);
  return TRUE;
}

static BOOL DebugAIStateHandler(LPVOID, NETMESSAGE msgID, DWORD timestamp, CDataStore *msg) {
  CGTooltip *tooltip = CGGameUI::m_gameTooltip;
  WOWGUID    unit;
  msg->Get(unit);
  if (tooltip && tooltip->GetDebugUnit() != unit) {
    tooltip = NULL;
  }

  int numStrings;
  msg->Get(numStrings);
  for (int i = 0; i < numStrings; ++i) {
    char string[128];
    msg->GetString(string, sizeof(string));
    if (tooltip) {
      tooltip->AddLine(string, 0, 0);
    }
  }

  if (tooltip) {
    tooltip->CalculateSize();
    tooltip->SetDebugUnit(0);
  }
  return TRUE;
}

static BOOL MovementFallLoggingHandler(LPVOID param, NETMESSAGE msgId, DWORD time, CDataStore *msg) {
  if (CMovement::ToggleFallLogging()) {
    SysMsgAdd("MOVEMENT|Movement fall logging started", SYSMSG_INFO, 1);
    if (CGUnit_C::GetActiveMover()) {
      CMovement::FallLogWrite("Local mover guid (0x%016" FMT_I64 "X)\n", CGUnit_C::GetActiveMover());
    }

    WOWGUID     guid = ClntObjMgrGetActivePlayer();
    CGObject_C *object = ClntObjMgrObjectPtr(guid, __FILE__, __LINE__);
    if (object) {
      WOWGUID target = ((CGPlayer_C *)object)->GetLocalTarget();
      CMovement::FallLogWrite("Local target guid (0x%016" FMT_I64 "X)\n", target);
    }
  } else {
    SysMsgAdd("MOVEMENT|Movement fall logging stopped", SYSMSG_INFO, 1);
  }

  return TRUE;
}

static BOOL MovementLoggingHandler(LPVOID param, NETMESSAGE msgID, DWORD time, CDataStore *msg) {
  if (CMovement::ToggleLogging()) {
    SysMsgAdd("MOVEMENT|Movement logging started", SYSMSG_INFO, 1);
    if (CGUnit_C::GetActiveMover()) {
      CMovement::LogWrite("Local mover guid (0x%016" FMT_I64 "X)\n", CGUnit_C::GetActiveMover());
    }
  } else {
    SysMsgAdd("MOVEMENT|Movement logging stopped", SYSMSG_INFO, 1);
  }

  return TRUE;
}

struct LOOKUPRESULT {
  UINT id;
  char strings[3][64];
};

static BOOL LookupResultsHandler(LPVOID, NETMESSAGE msgID, DWORD timestamp, CDataStore *msg) {
  UINT numResults;
  UINT i;

  msg->Get(numResults);
  if (!numResults) {
    ConsoleWrite("No results", DEFAULT_COLOR);
    return TRUE;
  }

  LPVOID data;
  msg->GetDataInSitu(data, numResults * sizeof(LOOKUPRESULT));
  LOOKUPRESULT *results = (LOOKUPRESULT *)data;
  ASSERT(results);

  for (i = 0; i < numResults; ++i) {
    ConsoleWriteA("[%.04d] \"%s\" \"%s\" %s", DEFAULT_COLOR, results[i].id, results[i].strings[0], results[i].strings[1], results[i].strings[2]);
    OsOutputDebugString("[%.04d] \"%s\" \"%s\" %s\n", results[i].id, results[i].strings[0], results[i].strings[1], results[i].strings[2]);
  }

  return TRUE;
}

static BOOL ReceiveObjectPosition(LPVOID, NETMESSAGE msgId, DWORD time, CDataStore *msg) {
  NTempest::C3Vector position;

  msg->Get(position.x);
  msg->Get(position.y);
  msg->Get(position.z);
  ConsoleWriteA("%g, %g, %g", DEFAULT_COLOR, position.x, position.y, position.z);
  return TRUE;
}

static void FormatTime(char *buf, int len, int secs) {
  int days = secs / 86400;
  int hours = (secs - days * 86400) / 3600;

  SStrPrintf(buf, len, "%dd %dh %dm %ds", days, hours, (secs - (hours + days * 24) * 3600) / 60, secs % 60);
}

static BOOL PlayedTimeHandler(LPVOID, NETMESSAGE, DWORD, CDataStore *msg) {
  int  totalTime;
  int  levelTime;
  char buf[256];

  msg->Get(totalTime);
  msg->Get(levelTime);
  ConsolePrintf("Time played:");
  FormatTime(buf, sizeof(buf), totalTime);
  ConsolePrintf("Total: %s", buf);
  FormatTime(buf, sizeof(buf), levelTime);
  ConsolePrintf("Level: %s", buf);
  FrameScript_SignalEvent(0xF3u, "%d%d", totalTime, levelTime);
  return TRUE;
}

static BOOL TransferPendingHandler(LPVOID, NETMESSAGE, DWORD, CDataStore *msg) {
  CGGameUI::ClearClientControls();
  ConsolePrintf("World transfer pending...");
  EnableLoadingScreen();
  return TRUE;
}

static BOOL TransferAbortedHandler(LPVOID, NETMESSAGE, DWORD, CDataStore *msg) {
  ConsolePrintf("World transfer aborted...");
  DisableLoadingScreen();
  return TRUE;
}

static void MovementInit() {
  char buffer[MAX_PATH];

  if (!SRegLoadString("Wow\\Client", "MoveLogFile", 0, buffer, sizeof(buffer)) || !buffer[0]) {
    SRegSaveString("Wow\\Client", "MoveLogFile", 0, "ClientMovement.txt");
    SStrCopy(buffer, "ClientMovement.txt", sizeof(buffer));
  }

  MovementInitialize(buffer, true);
  EventRegisterEx(EVENT_ID_IDLE, MovementIdleMoveUnits, 0, 2.0f);
}

static BOOL LoadNewWorld(LPCVOID eventData, LPVOID param) {
  ClientServices_CharacterSetInGame(0);

  CWorld::UnloadMap();
  MovementDestroy();
  EventUnregister(EVENT_ID_IDLE, MovementIdleMoveUnits);
  ClntObjMgrDestroy();
  ClntObjMgrDestruct(ClntObjMgrGetCurrent());

  ClntObjMgrSetCurrent(ClntObjMgrCreate(PLAYER_NORMAL, 0));
  g_clientConnection->SetObjMgr(ClntObjMgrGetCurrent());
  ClntObjMgrSetNet(g_clientConnection);
  ClntObjMgrInitialize();
  MovementInit();
  ClntObjMgrSetMapID(s_newZoneID);

  CWorld::LoadMap(s_newMapname, s_newPosition, 1);

  CGWorldFrame *worldFrame = CGWorldFrame::GetActive();
  FATALASSERT(worldFrame);
  worldFrame->Camera()->SetPosition(s_newPosition);
  worldFrame->Camera()->SetFacing(s_newFacing, 0.0f, 0.0f);

  CDataStore msg;
  msg.Put(MSG_MOVE_WORLDPORT_ACK);
  msg.Finalize();
  ClientServices_Send(&msg);
  LoadingScreenRegisterWorldLoaded();
  return TRUE;
}

static BOOL NewWorldHandler(LPVOID, NETMESSAGE msgID, DWORD timestamp, CDataStore *msg) {
  ASSERT(msgID == SMSG_NEW_WORLD);

  msg->Get(s_newZoneID);
  msg->Get(s_newPosition.x);
  msg->Get(s_newPosition.y);
  msg->Get(s_newPosition.z);
  msg->Get(s_newFacing);

  if (!msg->IsRead()) {
    ConsoleWrite("Bad SMSG_NEW_WORLD\n", DEFAULT_COLOR);
    msg->Reset();
    return TRUE;
  }

  const MapRec *map = g_mapDB.GetRecord(s_newZoneID);
  if (!map) {
    ConsoleWrite("Bad SMSG_NEW_WORLD zoneID\n", DEFAULT_COLOR);
    return FALSE;
  }

  s_newMapname = map->m_Directory;
  EnableLoadingScreen();
  EventSetTimer(0u, LoadNewWorld, 0);
  return TRUE;
}

static bool ErrorDisplayCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg) {
  int enabled = SStrToInt(newValue);

  SysMsgEnable(enabled);
  ConsoleWrite(enabled ? "Error display enabled" : "Error display disabled", DEFAULT_COLOR);
  return true;
}

static void DisplayErrorLevelStatus() {
  char        buffer[80];
  SYSMSG_TYPE minLevel = SysMsgGetMinDisplayLevel();
  SYSMSG_TYPE maxLevel = SysMsgGetMaxDisplayLevel();

  if (minLevel == SYSMSG_INFO && maxLevel == SYSMSG_FATAL) {
    ConsoleWrite("Displaying all system messages", DEFAULT_COLOR);
    return;
  }

  SStrCopy(buffer, "Displaying ", sizeof(buffer));
  if (minLevel == maxLevel) {
    SStrPack(buffer, "only ", 0x7FFFFFFF);
  }

  switch (minLevel) {
    case SYSMSG_INFO:
      SStrPack(buffer, "informational messages", 0x7FFFFFFF);
      break;
    case SYSMSG_WARNING:
      SStrPack(buffer, "warnings", 0x7FFFFFFF);
      break;
    case SYSMSG_ERROR:
      SStrPack(buffer, "errors", 0x7FFFFFFF);
      break;
    case SYSMSG_FATAL:
      SStrPack(buffer, "fatal errors", 0x7FFFFFFF);
      break;
  }

  if (minLevel != maxLevel) {
    switch (maxLevel) {
      case SYSMSG_WARNING:
        SStrPack(buffer, " through warnings", 0x7FFFFFFF);
        break;
      case SYSMSG_ERROR:
        SStrPack(buffer, " through errors", 0x7FFFFFFF);
        break;
      case SYSMSG_FATAL:
        SStrPack(buffer, " through fatal errors", 0x7FFFFFFF);
        break;
    }
  }

  ConsoleWrite(buffer, DEFAULT_COLOR);
}

static bool ErrorDisplayMinLevelCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg) {
  int level = SStrToInt(newValue);

  if (level >= 0 && level < SYSMSG_NUMTYPES) {
    SysMsgSetMinDisplayLevel((SYSMSG_TYPE)level);
    DisplayErrorLevelStatus();
    return true;
  }

  ConsoleWriteA("%i is not valid, valid values are 0 - %i", DEFAULT_COLOR, level, SYSMSG_NUMTYPES - 1);
  return false;
}

static bool ErrorDisplayMaxLevelCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg) {
  int level = SStrToInt(newValue);

  if (level >= 0 && level < SYSMSG_NUMTYPES) {
    SysMsgSetMaxDisplayLevel((SYSMSG_TYPE)level);
    DisplayErrorLevelStatus();
    return true;
  }

  ConsoleWriteA("%i is not valid, valid values are 0 - %i", DEFAULT_COLOR, level, SYSMSG_NUMTYPES - 1);
  return false;
}

static void PrintFilterMask() {
  UINT filter = SysMsgGetFilter();

  if (filter == 0xFFFFFFFF) {
    ConsoleWrite("Now filtering: all messages", DEFAULT_COLOR);
    return;
  }

  char filters[80] = "";

  if (filter & 0x01) {
    SStrPack(filters, "general ", sizeof(filters));
  }
  if (filter & 0x02) {
    SStrPack(filters, "world ", sizeof(filters));
  }
  if (filter & 0x04) {
    SStrPack(filters, "ui ", sizeof(filters));
  }
  if (filter & 0x08) {
    SStrPack(filters, "animation ", sizeof(filters));
  }
  if (filter & 0x10) {
    SStrPack(filters, "models ", sizeof(filters));
  }
  if (filter & 0x20) {
    SStrPack(filters, "objects ", sizeof(filters));
  }

  ConsolePrintf("Now filtering: %s", filters);
}

static BOOL SetFilterMask(LPCSTR filterString) {
  char filter[64];
  char whitespace[] = "\t\r\n\" ";
  UINT categoryFilter = 0;
  int  invert = 0;

  SStrTokenize(&filterString, filter, sizeof(filter), whitespace, 0);
  while (filter[0]) {
    switch (filter[0]) {
      case 'A':
      case 'a':
        if (!SStrCmpI(filter, "all", 0x7FFFFFFF)) {
          categoryFilter = invert ? 0 : 0xFFFFFFFF;
        } else if (!SStrCmpI(filter, "animation", 0x7FFFFFFF)) {
          if (invert) {
            categoryFilter &= ~0x08;
          } else {
            categoryFilter |= 0x08;
          }
        } else {
          goto unknownFilter;
        }
        break;

      case 'E':
      case 'e':
        if (SStrCmpI(filter, "except", 0x7FFFFFFF)) {
          goto unknownFilter;
        }
        invert = 1;
        break;

      case 'G':
      case 'g':
        if (SStrCmpI(filter, "general", 0x7FFFFFFF)) {
          goto unknownFilter;
        }
        if (invert) {
          categoryFilter &= ~0x01;
        } else {
          categoryFilter |= 0x01;
        }
        break;

      case 'W':
      case 'w':
        if (SStrCmpI(filter, "world", 0x7FFFFFFF)) {
          goto unknownFilter;
        }
        if (invert) {
          categoryFilter &= ~0x02;
        } else {
          categoryFilter |= 0x02;
        }
        break;

      case 'U':
      case 'u':
        if (SStrCmpI(filter, "ui", 0x7FFFFFFF)) {
          goto unknownFilter;
        }
        if (invert) {
          categoryFilter &= ~0x04;
        } else {
          categoryFilter |= 0x04;
        }
        break;

      case 'M':
      case 'm':
        if (SStrCmpI(filter, "models", 0x7FFFFFFF)) {
          goto unknownFilter;
        }
        if (invert) {
          categoryFilter &= ~0x10;
        } else {
          categoryFilter |= 0x10;
        }
        break;

      case 'O':
      case 'o':
        if (SStrCmpI(filter, "objects", 0x7FFFFFFF)) {
          goto unknownFilter;
        }
        if (invert) {
          categoryFilter &= ~0x20;
        } else {
          categoryFilter |= 0x20;
        }
        break;

      case 'S':
      case 's':
        if (SStrCmpI(filter, "objects", 0x7FFFFFFF)) {
          goto unknownFilter;
        }
        if (invert) {
          categoryFilter &= ~0x40;
        } else {
          categoryFilter |= 0x40;
        }
        break;

      default:
        goto unknownFilter;
    }

    SStrTokenize(&filterString, filter, sizeof(filter), whitespace, 0);
  }

  SysMsgSetFilter(categoryFilter);
  return TRUE;

unknownFilter:
  ConsolePrintf("Unknown filter %s", filter);
  ConsoleWrite("Filters: general world ui animation models objects all", DEFAULT_COLOR);
  ConsoleWrite("         use \"except\" to invert mask", DEFAULT_COLOR);
  ConsoleWrite("         i.e.: all except objects", DEFAULT_COLOR);
  return FALSE;
}

static bool ErrorDisplayFilterCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg) {
  if (!SetFilterMask(newValue)) {
    return false;
  }

  PrintFilterMask();
  return true;
}

static bool DebugTargetInfoCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg) {
  int enabled = SStrToInt(newValue);

  if (enabled) {
    ConsoleWrite("Debug target tooltips enabled", DEFAULT_COLOR);
  } else {
    ConsoleWrite("Debug target tooltips disabled", DEFAULT_COLOR);
  }
  return true;
}

static bool DebugShowGUIDsCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg) {
  int enabled = SStrToInt(newValue);

  if (enabled) {
    ConsoleWrite("GUID tooltips enabled", DEFAULT_COLOR);
  } else {
    ConsoleWrite("GUID tooltips disabled", DEFAULT_COLOR);
  }
  return true;
}

static bool ErrorFileLogCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg) {
  char   curDir[MAX_PATH];
  LPCSTR dataDirectory;

  if (SStrToInt(newValue)) {
    dataDirectory = CmdLineGetString(CMD_DATA_DIR);
    if (dataDirectory && dataDirectory[0]) {
      SStrCopy(curDir, dataDirectory, 0x7FFFFFFF);
    } else {
      OsGetExePath(curDir, MAX_PATH);
    }

    SStrPack(curDir, "Logs.Client\\", MAX_PATH);
    SysMsgEnableFileLog(curDir);
  } else {
    SysMsgDisableFileLog();
  }

  return true;
}

static bool GammaCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg) {
  float v = SStrToFloat(newValue);

  if (s_desktopGammaCvar && !s_desktopGammaCvar->GetInt()) {
    GxDevSetGamma(v);
  }
  return true;
}

static bool DesktopGammaCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg) {
  CGxGammaRamp ramp;
  float        gamma;

  if (SStrToInt(newValue)) {
    GxDevSystemGammaRamp(ramp);
    GxDevSetGamma(ramp);
    return true;
  }

  gamma = s_gammaCvar ? s_gammaCvar->GetFloat() : 1.0f;
  GxDevSetGamma(gamma);
  return true;
}

static bool ProfanityFilterCallback(CVar *h, LPCSTR oldValue, LPCSTR newValue, LPVOID arg) {
  int enabled = SStrToInt(newValue);

  if (enabled) {
    ConsoleWrite("Profanity filter enabled", DEFAULT_COLOR);
  } else {
    ConsoleWrite("Profanity filter disabled", DEFAULT_COLOR);
  }
  CGChat::FilterChat(enabled);
  return true;
}

static BOOL CCommand_ReloadUI(LPCSTR command, LPCSTR arguments) {
  CGlueMgr::Reload();
  CGGameUI::Reload();
  return TRUE;
}

static BOOL CCommand_ToggleLighting(LPCSTR command, LPCSTR arguments) {
  int enabled = SStrToInt(arguments);

  GxMasterEnableSet(GxMasterEnable_Lighting, enabled);
  ConsoleWrite(enabled ? "Lighting enabled" : "Lighting disabled", DEFAULT_COLOR);
  return TRUE;
}

static BOOL CCommand_ToggleFog(LPCSTR command, LPCSTR arguments) {
  int enabled = SStrToInt(arguments);

  GxMasterEnableSet(GxMasterEnable_Fog, enabled);
  ConsoleWrite(enabled ? "Fog enabled" : "Fog disabled", DEFAULT_COLOR);
  return TRUE;
}

static BOOL CCommand_ToggleDepthTesting(LPCSTR command, LPCSTR arguments) {
  int enabled = !GxMasterEnable(GxMasterEnable_DepthTest);

  GxMasterEnableSet(GxMasterEnable_DepthTest, enabled);
  ConsoleWrite(enabled ? "Depth Testing enabled" : "Depth Testing disabled", DEFAULT_COLOR);
  return TRUE;
}

static BOOL CCommand_ToggleDepthSetting(LPCSTR command, LPCSTR arguments) {
  int enabled = !GxMasterEnable(GxMasterEnable_DepthWrite);

  GxMasterEnableSet(GxMasterEnable_DepthWrite, enabled);
  ConsoleWrite(enabled ? "Depth Writing enabled" : "Depth Writing disabled", DEFAULT_COLOR);
  return TRUE;
}

static BOOL CCommand_ToggleCulling(LPCSTR command, LPCSTR arguments) {
  int enabled = !GxMasterEnable(GxMasterEnable_Culling);

  GxMasterEnableSet(GxMasterEnable_Culling, enabled);
  ConsoleWrite(enabled ? "Back Face Culling enabled" : "Back Face Culling disabled", DEFAULT_COLOR);
  return TRUE;
}

static BOOL CCommand_ToggleDblBuffer(LPCSTR command, LPCSTR arguments) {
  int enabled = !GxMasterEnable(GxMasterEnable_DoubleBuffering);

  GxMasterEnableSet(GxMasterEnable_DoubleBuffering, enabled);
  ConsoleWrite(enabled ? "Double Buffering enabled" : "DoubleBuffering disabled", DEFAULT_COLOR);
  return TRUE;
}

static BOOL CCommand_SetResolutionXY(LPCSTR command, LPCSTR arguments) {
  return TRUE;
}

static BOOL CCommand_SetResolutionMode(LPCSTR command, LPCSTR arguments) {
  return TRUE;
}

static BOOL CCommand_SetColorDepth(LPCSTR command, LPCSTR arguments) {
  return TRUE;
}

static BOOL CCommand_SetAPI(LPCSTR command, LPCSTR arguments) {
  return TRUE;
}

static BOOL CCommand_Bug(LPCSTR command, LPCSTR args) {
  UINT reportType;

  if (!SStrCmpI(command, "bug", 0x7FFFFFFF)) {
    reportType = REPORT_TYPE_BUG;
  } else if (!SStrCmpI(command, "suggestion", 0x7FFFFFFF)) {
    reportType = REPORT_TYPE_SUGGESTION;
  } else if (!SStrCmpI(command, "note", 0x7FFFFFFF)) {
    reportType = REPORT_TYPE_NOTE;
  } else {
    return TRUE;
  }

  if (ClientServices_Report(reportType, args, "")) {
    ConsolePrintf("%s submitted", command);
  } else {
    ConsolePrintf("%s submission failed", command);
  }
  return TRUE;
}

static void ClientRegisterConsoleCommands() {
  ConsoleCommandRegister("reloadUI", CCommand_ReloadUI, GRAPHICS, 0);
  ConsoleCommandRegister("light", CCommand_ToggleLighting, GRAPHICS, 0);
  ConsoleCommandRegister("fog", CCommand_ToggleFog, GRAPHICS, 0);
  ConsoleCommandRegister("DepthTest", CCommand_ToggleDepthTesting, GRAPHICS, 0);
  ConsoleCommandRegister("DepthSet", CCommand_ToggleDepthSetting, GRAPHICS, 0);
  ConsoleCommandRegister("culling", CCommand_ToggleCulling, GRAPHICS, 0);
  ConsoleCommandRegister("dblbuffer", CCommand_ToggleDblBuffer, GRAPHICS, 0);
  ConsoleCommandRegister(
      "resxy", CCommand_SetResolutionXY, GRAPHICS,
      "x y: sets the screen resolution to x by y pixels.  If no parameters "
      "are given, the current resolution will be displayed."
  );
  ConsoleCommandRegister(
      "resmode", CCommand_SetResolutionMode, GRAPHICS,
      "x: sets the screen resolution mode x, which is a number from 0 to 3.  "
      "If no parameter is given, the possible modes will be displayed."
  );
  ConsoleCommandRegister(
      "bitdepth", CCommand_SetColorDepth, GRAPHICS,
      "16 or 32: sets the color depth 16 or 32 bits.  If no parameter is "
      "given, the current color depth will be displayed."
  );
  ConsoleCommandRegister(
      "3dapi", CCommand_SetAPI, GRAPHICS,
      "toggles the 3D API between OpenGL and Direct3D.  Changes won't take "
      "effect until the game is restarted."
  );
  ConsoleCommandRegister("Bug", CCommand_Bug, DEBUG, 0);
  ConsoleCommandRegister("Suggestion", CCommand_Bug, DEBUG, 0);
  ConsoleCommandRegister("Note", CCommand_Bug, DEBUG, 0);

  s_errorsCvar = CVar::Register("Errors", 0, 0, "0", ErrorDisplayCallback, DEBUG, false, 0);
  s_minErrorLevelCvar = CVar::Register("ErrorLevelMin", 0, 0, "1", ErrorDisplayMinLevelCallback, DEBUG, false, 0);
  s_maxErrorLevelCvar = CVar::Register("ErrorLevelMax", 0, 0, "3", ErrorDisplayMaxLevelCallback, DEBUG, false, 0);
  s_errorFilterCvar = CVar::Register("ErrorFilter", 0, 0, "all", ErrorDisplayFilterCallback, DEBUG, false, 0);
  s_debugTargetInfoCvar =
      CVar::Register("debugTargetInfo", "Toggle debug target tooltips on or off", 0, "0", DebugTargetInfoCallback, DEBUG, false, 0);
  s_debugShowGUIDsCvar = CVar::Register("showGUIDs", "Toggle debug GUID tooltips on or off", 0, "0", DebugShowGUIDsCallback, DEBUG, false, 0);
  s_desktopGammaCvar = CVar::Register("DesktopGamma", 0, 0, "0", DesktopGammaCallback, GRAPHICS, false, 0);
  s_gammaCvar = CVar::Register("Gamma", 0, 0, "1.0", GammaCallback, GRAPHICS, false, 0);
  g_realmNameVar = CVar::Register("realmName", "Last realm connected to", 0, "Friends and Family", 0, NET, false, 0);
  g_realmAddressVar = CVar::Register("realmAddress", "Address of last realm", 0, "172.16.9.12", 0, NET, false, 0);
  s_profanityFilterCvar = CVar::Register("profanityFilter", "Toggle profanity filter", 0, "1", ProfanityFilterCallback, GAME, false, 0);
}

static void ClientUnregisterConsoleCommands() {
  ConsoleCommandUnregister("reloadUI");
  ConsoleCommandUnregister("light");
  ConsoleCommandUnregister("fog");
  ConsoleCommandUnregister("DepthTest");
  ConsoleCommandUnregister("DepthSet");
  ConsoleCommandUnregister("culling");
  ConsoleCommandUnregister("dblbuffer");
  ConsoleCommandUnregister("fullscreen");
  ConsoleCommandUnregister("resxy");
  ConsoleCommandUnregister("resmode");
  ConsoleCommandUnregister("bitdepth");
  ConsoleCommandUnregister("3dapi");
  ConsoleCommandUnregister("Bug");
  ConsoleCommandUnregister("Suggestion");
  ConsoleCommandUnregister("Note");
}

static BOOL CacheUpdateHandler(LPCVOID eventData, LPVOID arg) {
  CStatus status;
  DWORD   time = OsGetAsyncTimeMs();

  ModelCacheUpdate(time, &status);
  TextureCacheUpdate(time, &status);
  SysMsgAdd(status, 1);
  s_cacheUpdateTimerHandle = EventSetTimer(250u, CacheUpdateHandler, 0);
  return TRUE;
}

static void CacheUpdateInitialize() {
  s_cacheUpdateTimerHandle = EventSetTimer(250u, CacheUpdateHandler, 0);
}

static void CacheUpdateShutdown() {
  if (s_cacheUpdateTimerHandle) {
    EventKillTimer(s_cacheUpdateTimerHandle, CacheUpdateHandler, "CacheUpdateHandler");
  }
}

static BOOL PollNet(LPCVOID, LPVOID) {
  ClientServices_PollEventQueue();
  return TRUE;
}

static void WowClientInit() {
  ObjectAllocInitialize();
  SysMsgInitialize();
  ClientDBInitialize();
  ComponentInitialize();
  ClientRegisterConsoleCommands();
  SndInterfaceInitialize();
  FrameScript_Initialize();
  FrameXML_RegisterDefault();
  CGGameUI::RegisterFrameFactories();
  GlueScriptEventsInitialize();
  ScriptEventsInitialize();
  CharCustomizationInitialize();
  ClientServices_Initialize(&s_loginData);
  ZoneDebugInitialize();
  DBCache_Initialize();
  DBCache_RegisterHandlers();
  CWorld::Initialize();
  GxuLightInitialize();
  GxuLightBucketSizeSet(16.665f);
  CGlueMgr::Initialize();
  CGlueMgr::SetScreen("login");
  InputControlInitialize();
  CameraInitialize();
  SpellVisualsInitialize();
  ValidateNameInitialize();
  EventRegister(EVENT_ID_POLL, PollNet);
}

static BOOL InitializeHandlerPlayer(LPCVOID, LPVOID) {
  ASSERT(EventIsContextInteractive());

  BaseInitializeContext();
  ScrnInitialize(0);
  ConsoleScreenInitialize("World of Warcraft");
  s_errorFileCvar = CVar::Register("ErrorFileLog", 0, 0, "0", ErrorFileLogCallback, DEBUG, false, 0);
  AsyncFileReadInitialize();
  TextureInitialize();
  ModelInitialize();
  CacheUpdateInitialize();
#ifdef __APPLE__
  EventSetTimer(15000u, MoreCocoa::AutoReleaseFlush, 0);
#endif
  WowClientInit();
  ConsoleCommandExecute("run autoexec.wtf", 1);
  return TRUE;
}

static void WowClientDestroy() {
  ValidateNameDestroy();
  SpellVisualsShutdown();
  CameraDestroy();
  InputControlDestroy();
  CGlueMgr::Shutdown();
  DBCache_ClearHandlers();
  DBCache_Destroy();
  ZoneDebugDestroy();
  CharCustomizationShutdown();
  FrameXML_ClearFactories();
  FrameScript_Destroy();
  SndInterfaceDestroy();
  ClientUnregisterConsoleCommands();
  ComponentShutdown();
  ClientDBShutdown();
  SysMsgShutdown();
  ObjectAllocDestroy();
}

static BOOL DestroyHandlerPlayer(LPCVOID, LPVOID) {
  ASSERT(EventIsContextInteractive());

  ClientDestroyGame(0, 0, 0);
  WowClientDestroy();
  ClientServices_Destroy();
  CacheUpdateShutdown();
  ModelDestroy();
  CWorld::Destroy();
  TextureDestroy();
  AsyncFileReadDestroy();
  GxuLightShutdown();
  ConsoleScreenDestroy();
  ScrnDestroy();
  BaseDestroyContext();
  return TRUE;
}

static BOOL NotifyHandler(LPVOID, NETMESSAGE msgID, DWORD timestamp, CDataStore *msg) {
  char text[256];

  msg->GetString(text, sizeof(text));
  ConsoleWriteA("Notification received: %s", ERROR_COLOR, text);
  return TRUE;
}

static void SetPaths() {
  char   buffer[MAX_PATH];
  LPCSTR path;

  SFile::DisableSFileCheckDisk();
  SFile::EnableDirectAccess(3);

  path = CmdLineGetString(CMD_DATA_DIR);
  if (!path[0]) {
    OsGetExePath(buffer, MAX_PATH);
    path = buffer;
  }

  SFile::SetBasePath(path);
  SFile::SetDataPath("Data\\");
  OsSetCurrentDirectory(path);
}

static void OpenArchives() {
  UINT i;

  for (i = 0; i < 8; ++i) {
    if (!SFile::OpenArchive(s_archiveNames[i], 0, 0, &s_archive[i])) {
      s_archive[i] = NULL;
    }
  }
}

static void ShutdownFileAccess() {
  UINT i;

  for (i = 0; i < 8; ++i) {
    if (s_archive[i]) {
      SFile::CloseArchive(s_archive[i]);
    }
  }
}

static void ProcessCommandLine() {
  SCmdRegisterArgList(s_wowArgList, 17);
  CmdLineProcess();
}

static bool InitializeGlobal() {
  char  windowTitle[MAX_PATH];
  int   active;
  FILE *sessionFile;

  ProcessCommandLine();
  COsSharedMemory shm;

  if (shm.Initialize("WowData", 0, 1)) {
    memset(&s_loginData, 0, sizeof(s_loginData));
  } else {
    memcpy(&s_loginData, shm.Data(), sizeof(s_loginData));
    memset(shm.Data(), 0, sizeof(s_loginData));
    ((BYTE *)shm.Data())[sizeof(s_loginData)] = 1;
    shm.Destroy();
  }

  SetPaths();

  if (!s_loginData.m_loginServerID) {
    sessionFile = fopen("wow.ses", "rb");
    if (sessionFile) {
      fread(&s_loginData, 1, sizeof(s_loginData), sessionFile);
      fclose(sessionFile);
    }
  }

  if (!s_loginData.m_account[0] || !CmdLineGetBool((CMDOPT)21)) {
    OsGuiMessageBox(0, 0, "This program must be launched by the updater", "Launch error");
    return FALSE;
  }

  ClientServices_SetAccountName(s_loginData.m_account);
  active = 1;
  StormSetOption(10, &active, sizeof(active));
  OpenArchives();
  ConsoleCommandInitialize();
  CVar::Initialize("Config.wtf");
  SStrCopy(windowTitle, "World of Warcraft", 0x7FFFFFFF);
  ConsoleDeviceInitialize(windowTitle, true);
  BaseInitializeGlobal();
  EventInitialize(1, 0);
  OsIMEInitialize();
  g_rndSeed.SetSeed(OsGetAsyncTimeMs());
  g_clientEventContext = EventCreateContextEx(1, InitializeHandlerPlayer, DestroyHandlerPlayer, 10, 0);

  return TRUE;
}

static void DestroyGlobal() {
  SMemSetDebugFlags(0, 8);
  OsIMEDestroy();
  EventDestroy();
  BaseDestroyGlobal();
  ConsoleDeviceDestroy();
  CVar::Destroy();
  ConsoleCommandDestroy();
  ShutdownFileAccess();
}

static BOOL ClientIdle(LPCVOID data, LPVOID) {
  ClientGameTimeTickHandler(data, 0);
  Player_C_ZoneUpdateHandler(data, 0);
  CGPlayer_C::GMIdle();
  return TRUE;
}

static BOOL ClientFocus(LPCVOID packetData, LPVOID) {
  Player_C_AppFocusMovementHandler(*(const int *)packetData);
  return TRUE;
}

void ClientKillTimer(UINT timerId, CLIENTTIMERHANDLER handlerAddress, LPCSTR handlerName) {
  EventKillTimer(timerId, handlerAddress, handlerName);
}

void ClientPostClose() {
  EventPostClose();
}

void ClientInitializeGame(UINT continentID, NTempest::C3Vector position) {
  GxMasterEnableSet(GxMasterEnable_Fog, 1);
  ClntObjMgrInitializeShared();

  ClntObjMgr *mgr = ClntObjMgrCreate(PLAYER_NORMAL, 0);
  ClntObjMgrSetCurrent(mgr);
  g_clientConnection->SetObjMgr(mgr);
  ClntObjMgrSetNet(g_clientConnection);
  ClntObjMgrSetCurrent(mgr);
  ClntObjMgrInitialize();

  SndInterfaceWorldInitialize();
  CGGameUI::InitializeGame();
  PlayerNameInitialize();
  WeaponTrailsInitialize();
  CGObject_C::Initialize();
  SpellTableInitialize();
  CGUnit_C::Initialize();
  CGGameObject_C::Initialize();
  PlayerClientInitialize();
  CGPlayer_C::Initialize();
  CGItem_C::Initialize();
  LootInitialize();
  AreaListInitialize();
  TaxiMapInitialize();
  FriendList::Initialize();
  SmartScreenRectClearAllGrids();
  Trade_C_Initialize();

  MovementInit();
  EventRegister(EVENT_ID_IDLE, ClientIdle);
  EventRegister(EVENT_ID_FOCUS, ClientFocus);
  ClientInitializeGameTime();
  InstallGameConsoleCommands();

  ClientServices_SetMessageHandler(SMSG_QUERY_OBJECT_POSITION, ReceiveObjectPosition, 0);
  ClientServices_SetMessageHandler(SMSG_QUERY_OBJECT_ROTATION, ReceiveObjectRotation, 0);
  ClientServices_SetMessageHandler(SMSG_MESSAGECHAT, ClientChatHandler, 0);
  ClientServices_SetMessageHandler(SMSG_TEXT_EMOTE, ClientTextEmoteHandler, 0);
  ClientServices_SetMessageHandler(SMSG_DEBUG_AISTATE, DebugAIStateHandler, 0);
  ClientServices_SetMessageHandler(SMSG_DBLOOKUP, LookupResultsHandler, 0);
  ClientServices_SetMessageHandler(MSG_MOVE_TOGGLE_LOGGING, MovementLoggingHandler, 0);
  ClientServices_SetMessageHandler(MSG_MOVE_TOGGLE_FALL_LOGGING, MovementFallLoggingHandler, 0);
  ClientServices_SetMessageHandler(SMSG_NEW_WORLD, NewWorldHandler, 0);
  ClientServices_SetMessageHandler(SMSG_NOTIFICATION, NotifyHandler, 0);
  ClientServices_SetMessageHandler(SMSG_PLAYED_TIME, PlayedTimeHandler, 0);
  ClientServices_SetMessageHandler(SMSG_TRANSFER_PENDING, TransferPendingHandler, 0);
  ClientServices_SetMessageHandler(SMSG_TRANSFER_ABORTED, TransferAbortedHandler, 0);
  ClientServices_SetMessageHandler(SMSG_CHANNEL_NOTIFY, ChannelNotifyHandler, 0);
  ClientServices_SetMessageHandler(SMSG_CHANNEL_LIST, ClientChannelListHandler, 0);

  const MapRec *map = g_mapDB.GetRecord(continentID);
  if (!map) {
    FATALERROR(("Bad zone ID %i", continentID));
  }
  ClntObjMgrSetMapID(continentID);
  ViolenceLevelsInitialize();
  CWorld::LoadMap(map->m_Directory, position, 1);
  LoadingScreenRegisterWorldLoaded();
  clientGameInitialized = 1;
}

void ClientDestroyGame(int connected, int resumeUI, int loginError) {
  if (!clientGameInitialized) {
    return;
  }

  EventUnregister(EVENT_ID_IDLE, ClientIdle);
  EventUnregister(EVENT_ID_FOCUS, ClientFocus);
  ClientServices_ClearMessageHandler(SMSG_QUERY_OBJECT_POSITION);
  ClientServices_ClearMessageHandler(SMSG_QUERY_OBJECT_ROTATION);
  ClientServices_ClearMessageHandler(SMSG_MESSAGECHAT);
  ClientServices_ClearMessageHandler(SMSG_TEXT_EMOTE);
  ClientServices_ClearMessageHandler(SMSG_DEBUG_AISTATE);
  ClientServices_ClearMessageHandler(SMSG_DBLOOKUP);
  ClientServices_ClearMessageHandler(MSG_MOVE_TOGGLE_LOGGING);
  ClientServices_ClearMessageHandler(MSG_MOVE_TOGGLE_FALL_LOGGING);
  ClientServices_ClearMessageHandler(SMSG_NEW_WORLD);
  ClientServices_ClearMessageHandler(SMSG_NOTIFICATION);
  ClientServices_ClearMessageHandler(SMSG_PLAYED_TIME);
  ClientServices_ClearMessageHandler(SMSG_TRANSFER_PENDING);
  ClientServices_ClearMessageHandler(SMSG_TRANSFER_ABORTED);
  ClientServices_ClearMessageHandler(SMSG_CHANNEL_NOTIFY);
  ClientServices_ClearMessageHandler(SMSG_CHANNEL_LIST);

  UninstallGameConsoleCommands();
  Trade_C_Destroy();
  FriendList::Destroy();
  TaxiMapShutdown();
  AreaListShutdown();
  WorldTextClearStrings();
  CGItem_C::Shutdown();
  CGPlayer_C::Shutdown();
  PlayerClientShutdown();
  LootDestroy();
  SpellTableDestroy();
  CGUnit_C::Shutdown();
  CGGameObject_C::Shutdown();
  CGObject_C::Shutdown();
  MovementDestroy();
  EventUnregisterEx(EVENT_ID_IDLE, MovementIdleMoveUnits, 0, 0xFFFFFFFF);

  ClntObjMgrDestroy();
  CGUnit_C::PostShutdown();
  ViolenceLevelsShutdown();
  ClientDestroyGameTime();
  CWorld::UnloadMap();
  WeaponTrailsShutdown();
  PlayerNameShutdown();
  CGGameUI::ShutdownGame();
  SndInterfaceWorldDestroy();

  ClntObjMgrDestruct(ClntObjMgrGetCurrent());
  ClntObjMgrDestroyShared();
  clientGameInitialized = 0;
  DisableLoadingScreen();

  if (resumeUI) {
    CGlueMgr::Resume();
    if (loginError) {
      CGlueMgr::m_idleState = CGlueMgr::IDLE_WORLD_LOGIN;
    }
    CGlueMgr::SetScreen(connected ? "charselect" : "login");
  }
}

UINT Bot_QueryAreaId(float x, float y) {
  return CWorld::QueryAreaId(x, y);
}

BOOL Bot_GeneratePath(const NTempest::C3Vector &, const NTempest::C3Vector &, TSStackArray<NTempest::C3Vector> &) {
  return FALSE;
}

BOOL Bot_GetWanderPoint(const NTempest::C3Vector &, float, const NTempest::C3Vector &, const NTempest::C3Vector &, float, NTempest::C3Vector &) {
  return FALSE;
}

void BotClientSetAccount(LPCSTR, LPCSTR) {
}

void BotClientAddKnownSpell(CGPlayer_C *, int) {
}

void BotClientLoseTarget(const CGUnit_C *) {
}

static void LogZoneInfo(CGPlayer_C *player, char *log, DWORD size) {
  NTempest::C3Vector location(player->GetPosition());
  char               text[MAX_PATH];
  UINT               area;

  SStrPack(log, "Local Zone: ", size);
  area = CWorld::QueryAreaId(location.x, location.y);
  AreaListGetName(ClntObjMgrGetMapID(), area >> 16, area & 0xFFFF, text, sizeof(text), 1);
  SStrPack(log, text, size);
  SStrPack(log, "\r\n", size);
}

static BOOL ClientIsValidPointer(LPCVOID address, DWORD size, int forWriting) {
  return SMemIsValidPointer(address, size, forWriting) != FALSE;
}

static void LogObjectInfo(LPCSTR label, CGObject_C *object, char *log, DWORD size) {
  char    text[MAX_PATH];
  WOWGUID guid;

  if (!ClientIsValidPointer(object, 0x30, FALSE)) {
    return;
  }

  NTempest::C3Vector pos(object->GetPosition());
  guid = object->GetGUID();

  SStrPrintf(text, sizeof(text), "%s: %s, %016I64X, (%g,%g,%g)\r\n", label, object->GetObjectName(), guid, pos.x, pos.y, pos.z);
  SStrPack(log, text, size);
}

static BOOL APIENTRY WowLogHeader(char *log, DWORD size) {
  CGPlayer_C *player;
  CGObject_C *object;
  WOWGUID     guid;

  SStrPrintf(log, size, "WoWBuild: %d\r\n", BUILD_VERSION);

  if (!ClntObjMgrIsValid(0)) {
    return TRUE;
  }

  guid = ClntObjMgrGetActivePlayer();
  player = (CGPlayer_C *)ClntObjMgrObjectPtr(guid, __FILE__, __LINE__);
  if (!player || !ClientIsValidPointer(player, 0x1860, FALSE)) {
    return TRUE;
  }

  LogZoneInfo(player, log, size);
  LogObjectInfo("Local Player", player, log, size);

  object = ClntObjMgrObjectPtr(player->GetLocalTarget(), __FILE__, __LINE__);
  if (object) {
    LogObjectInfo("Local Target", object, log, size);
  }

  object = ClntObjMgrObjectPtr(CGGameUI::GetCurrentObjectTrack(), __FILE__, __LINE__);
  if (object) {
    LogObjectInfo("Current Object Track", object, log, size);
  }

  object = ClntObjMgrObjectPtr(CGGameUI::GetInteractTarget(), __FILE__, __LINE__);
  if (object) {
    LogObjectInfo("Interact Target", object, log, size);
  }

  object = ClntObjMgrObjectPtr(CGGameUI::GetLockedTarget(), __FILE__, __LINE__);
  if (object) {
    LogObjectInfo("Locked Target", object, log, size);
  }

  object = ClntObjMgrObjectPtr(CGGameUI::GetLastEnemyTarget(), __FILE__, __LINE__);
  if (object) {
    LogObjectInfo("Last Enemy Target", object, log, size);
  }

  object = ClntObjMgrObjectPtr(CGGameUI::GetCursorItem(), __FILE__, __LINE__);
  if (object) {
    LogObjectInfo("Cursor Item", object, log, size);
  }

  return TRUE;
}

#ifndef __linux__
static void LaunchWoWError(LPCSTR logFileName) {
#ifdef _WIN32
  char cmd[520];

#if defined(_DEBUG)
  SStrPrintf(cmd, sizeof(cmd), "%s %s", "WowErrorD.exe", logFileName);
  SCreateProcess("WowErrorD.exe", cmd, 0, 0);
#elif defined(ASSERTIONS_ENABLED)
  SStrPrintf(cmd, sizeof(cmd), "%s %s", "WowErrorAE.exe", logFileName);
  SCreateProcess("WowErrorAE.exe", cmd, 0, 0);
#else
  SStrPrintf(cmd, sizeof(cmd), "%s %s", "WowError.exe", logFileName);
  SCreateProcess("WowError.exe", cmd, 0, 0);
#endif
#elif defined(__APPLE__)
  NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
  NSString          *application = [[[NSBundle mainBundle] resourcePath] stringByAppendingPathComponent:@"WoWError.app"];
  NSWorkspace       *workspace = [NSWorkspace sharedWorkspace];

  if ([workspace isFilePackageAtPath:application]) {
    [workspace openFile:[NSString stringWithUTF8String:logFileName] withApplication:application];
  }

  [pool release];
#endif
}

static BOOL APIENTRY SendErrorLog(DWORD code, LPCSTR msg, LPCSTR file, int line, LPCSTR details) {
  char log[MAX_PATH];

  if (SErrGetLogLastPath(log, sizeof(log))) {
    LaunchWoWError(log);
  }

  return TRUE;
}
#endif

#if !BUILD_PORTABLE
// if you're seeing this and working on 3494+... this branch is not applicable there
// when mac was ported they moved to CommonMain and had WinMain call it
int APIENTRY WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
#else
int CommonMain() {
#endif
  StormInitialize();
  SErrCatchUnhandledExceptions();

  DWORD sendErrorLogs = 1;
  if (!SRegLoadValue("Wow\\Client", "SendErrorLogs", 0, &sendErrorLogs)) {
    sendErrorLogs = 1;
    SRegSaveValue("Wow\\Client", "SendErrorLogs", 0, sendErrorLogs);
  }

#if defined(_DEBUG)
  SErrSetLogTitleString("World of WarCraft: Debug Build (build " STRINGIFY(BUILD_VERSION) ")");
#elif defined(ASSERTIONS_ENABLED)
  SErrSetLogTitleString("World of WarCraft: Assertions Enabled Build (build " STRINGIFY(BUILD_VERSION) ")");
#else
  SErrSetLogTitleString("World of WarCraft (build " STRINGIFY(BUILD_VERSION) ")");
#endif
  SErrSetLogCallback(WowLogHeader);

#ifndef __linux__
  if (sendErrorLogs) {
    SErrRegisterHandler(SendErrorLog);
  }
#endif

#ifdef __APPLE__
  MacClient::Initialize();
#endif

  if (InitializeGlobal()) {
    EventDoMessageLoop();
    DestroyGlobal();
  }

#ifdef __APPLE__
  MacClient::Destroy();
#endif

  StormDestroy();
  return 0;
}

#if defined(_WIN32) && BUILD_PORTABLE
int APIENTRY WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
  return CommonMain();
}
#elif defined(__linux__)
BOOL OsSetArgs(char *const *argv, bool resolveRealPath, bool writeDataPath);

int main(int argc, char **argv) {
  OsSetArgs(argv, true, false);
  return CommonMain();
}
#endif
