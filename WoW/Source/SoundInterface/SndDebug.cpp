#include <Base/Base.h>
#include "SoundInterface.h"
#include <Gx/Gx.h>
#include <WowConst.h>
#include <Gx/CGxDevice.h>
#include "Object/ObjectClient/Unit_C.h"
#include "ObjectMgrClient/ObjectMgrClient.h"

#include "Console/ConsoleClient.h"
#include "Console/ConsoleCommand.h"
#include "Object/ObjectClient/Object_C.h"

#include "Event/EvtApi.h"
#include "Os/OsTime.h"

#include <stdio.h>
#include <storm.h>

static BOOL PingSound(LPCSTR command, LPCSTR arguments);
static BOOL RoomType(LPCSTR command, LPCSTR arguments);
static BOOL DebugTickHandler(LPCVOID dataPtr, LPVOID param);
static void SndDebugTick();

BOOL DumpChunksINDOORS(LPCSTR command, LPCSTR arguments);
BOOL ShowCurrentChunkINDOORS(LPCSTR command, LPCSTR arguments);
BOOL SetChunkPropertyINDOORS(LPCSTR command, LPCSTR arguments);
BOOL SetCurrentChunkINDOORS(LPCSTR command, LPCSTR arguments);
BOOL CreateChunkINDOORS(LPCSTR command, LPCSTR arguments);
BOOL SndDebugListChunksINDOORS(LPCSTR command, LPCSTR arguments);
BOOL DumpChunksOUTDOORS(LPCSTR command, LPCSTR arguments);
BOOL ShowCurrentChunkOUTDOORS(LPCSTR command, LPCSTR arguments);
BOOL SetChunkPropertyOUTDOORS(LPCSTR command, LPCSTR arguments);
BOOL SetCurrentChunkOUTDOORS(LPCSTR command, LPCSTR arguments);
BOOL CreateChunkOUTDOORS(LPCSTR command, LPCSTR arguments);
BOOL SndDebugListChunksOUTDOORS(LPCSTR command, LPCSTR arguments);
void SndDebugRegisterContinent(UINT continent);

static UINT               s_pingSound;
static UINT               s_pingFrequency;
static UINT               s_lastPingTime;
static NTempest::C3Vector s_pingPosition;

static BOOL PingSound(LPCSTR command, LPCSTR arguments) {
  if (arguments && *arguments) {
    s_lastPingTime = 0;
    sscanf(arguments, "%d %d", &s_pingSound, &s_pingFrequency);

    if (!s_pingSound) {
      ConsolePrintf("Disabling ping sound");
      return TRUE;
    }

    s_pingFrequency = max(s_pingFrequency, 100);

    CGObject_C *object = ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__);
    if (object) {
      s_pingPosition = object->GetPosition() + NTempest::C3Vector(0.0f, 0.0f, 2.0f);
    } else {
      Sound::GetListenerPosition(s_pingPosition);
    }

    ConsolePrintf("Ping sound %d set for interval of %d milliseconds", s_pingSound, s_pingFrequency);
  }

  return TRUE;
}

static BOOL RoomType(LPCSTR command, LPCSTR arguments) {
  UINT roomType;

  if (!arguments || (roomType = SStrToInt(arguments)) <= SNDROOMTYPE_PSYCHOTIC) {
    roomType = SNDROOMTYPE_PSYCHOTIC;
  }

  SndSetRoomType((SNDROOMTYPE)roomType);
  return TRUE;
}

static void SndDebugTick() {
  if (s_pingSound) {
    int currentTime = OsGetAsyncTimeMs();
    int nextPingTime = s_pingFrequency + s_lastPingTime;

    if (currentTime >= nextPingTime) {
      CGObject_C *object = ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__);
      if (object) {
        SndInterfacePlaySound(s_pingSound, s_pingPosition, -1, 1.0f);
        s_lastPingTime = currentTime;
      }
    }
  }
}

static BOOL DebugTickHandler(LPCVOID dataPtr, LPVOID param) {
  SndDebugTick();
  return TRUE;
}

void SndDebugInitialize() {
  ConsoleCommandRegister("SndDebugPingSound", PingSound, DEBUG, 0);
  ConsoleCommandRegister("SndDebugRoomType", RoomType, DEBUG, 0);
  EventRegister(EVENT_ID_IDLE, DebugTickHandler);
}

void SndDebugShutdown() {
  ConsoleCommandUnregister("SndDebugPingSound");
  ConsoleCommandUnregister("SndDebugRoomType");
  IndoorsShutdown();
  OutdoorsShutdown();
  s_pingSound = 0;
  EventUnregister(EVENT_ID_IDLE, DebugTickHandler);
}

void SndDebugDungeonTransition(int indoors, UINT continent) {
  ConsoleCommandUnregister("SndDebugListChunks");
  ConsoleCommandUnregister("SndDebugCreateChunk");
  ConsoleCommandUnregister("SndDebugSetCurrentChunk");
  ConsoleCommandUnregister("SndDebugSetChunkProperty");
  ConsoleCommandUnregister("SndDebugShowCurrentChunk");
  ConsoleCommandUnregister("SndDebugDumpChunks");

  if (indoors) {
    ConsoleCommandRegister("SndDebugDumpChunks", DumpChunksINDOORS, DEBUG, 0);
    ConsoleCommandRegister("SndDebugShowCurrentChunk", ShowCurrentChunkINDOORS, DEBUG, 0);
    ConsoleCommandRegister("SndDebugSetChunkProperty", SetChunkPropertyINDOORS, DEBUG, 0);
    ConsoleCommandRegister("SndDebugSetCurrentChunk", SetCurrentChunkINDOORS, DEBUG, 0);
    ConsoleCommandRegister("SndDebugCreateChunk", CreateChunkINDOORS, DEBUG, 0);
    ConsoleCommandRegister("SndDebugListChunks", SndDebugListChunksINDOORS, DEBUG, 0);
  } else {
    SndDebugRegisterContinent(continent);
    ConsoleCommandRegister("SndDebugDumpChunks", DumpChunksOUTDOORS, DEBUG, 0);
    ConsoleCommandRegister("SndDebugShowCurrentChunk", ShowCurrentChunkOUTDOORS, DEBUG, 0);
    ConsoleCommandRegister("SndDebugSetChunkProperty", SetChunkPropertyOUTDOORS, DEBUG, 0);
    ConsoleCommandRegister("SndDebugSetCurrentChunk", SetCurrentChunkOUTDOORS, DEBUG, 0);
    ConsoleCommandRegister("SndDebugCreateChunk", CreateChunkOUTDOORS, DEBUG, 0);
    ConsoleCommandRegister("SndDebugListChunks", SndDebugListChunksOUTDOORS, DEBUG, 0);
  }
}
