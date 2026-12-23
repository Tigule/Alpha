#include <Base/Base.h>
#include "SoundInterface.h"
#include <Gx/Gx.h>
#include <WowConst.h>
#include <Gx/CGxDevice.h>
#include "Object/ObjectClient/Unit_C.h"
#include "ObjectMgrClient/ObjectMgrClient.h"
#include <MapDefs.h>
#include "WorldClient/World.h"

#include "Console/ConsoleClient.h"
#include "Object/ObjectClient/Object_C.h"

#include <stdio.h>
#include <storm.h>

struct CHUNKHASHOBJ : public TSHashObject<CHUNKHASHOBJ, HASHKEY_STRI> {
  char                      zoneName[128];
  char                      subZoneName[128];
  UINT                      chunkNumber;
  _FSOUND_REVERB_PROPERTIES desc;

  CHUNKHASHOBJ() {
    zoneName[0] = 0;
    subZoneName[0] = 0;
  }

  CHUNKHASHOBJ(const CHUNKHASHOBJ &rhs);

  void DumpInfo(int summary, int newlyCreated);
  void PrintInfo(FILE *outFile);
};

static UINT                                    s_currentChunk = 0;
static TSHashTable<CHUNKHASHOBJ, HASHKEY_STRI> s_chunkHash;
static TSGrowableArray<CHUNKHASHOBJ *>         s_chunkList;

void CHUNKHASHOBJ::PrintInfo(FILE *outFile) {
  FATALASSERT(outFile);

  fprintf(outFile, "%s_%s\n", zoneName, subZoneName);
#define SNDDEBUG_INT(index, name) fprintf(outFile, "%d\n", desc.name);
#define SNDDEBUG_FLOAT(index, name) fprintf(outFile, "%0.4f\n", desc.name);
#include "SndDebugCompiles.h"
#undef SNDDEBUG_INT
#undef SNDDEBUG_FLOAT
}

void CHUNKHASHOBJ::DumpInfo(int summary, int newlyCreated) {
  if (newlyCreated) {
    ConsoleWrite("Created:", DEFAULT_COLOR);
  }

  ConsolePrintf("[%03d]   \"%s_%s\" %s", chunkNumber, zoneName, subZoneName, chunkNumber == s_currentChunk ? "[CURRENT]" : "");
  if (!summary) {
#define SNDDEBUG_INT(index, name) ConsolePrintf("[%02d]: \"%s\": %d", index, #name, desc.name);
#define SNDDEBUG_FLOAT(index, name) ConsolePrintf("[%02d]: \"%s\": %g", index, #name, desc.name);
#include "SndDebugCompiles.h"
#undef SNDDEBUG_INT
#undef SNDDEBUG_FLOAT
  }
}

BOOL SndDebugListChunksINDOORS(LPCSTR command, LPCSTR arguments) {
  UINT i;
  for (i = 0; i < s_chunkList.Count(); ++i) {
    CHUNKHASHOBJ *obj = s_chunkList[i];
    ASSERT(obj);
    obj->DumpInfo(1, 0);
  }
  ConsolePrintf("listed %d entries", i);
  return TRUE;
}

BOOL CreateChunkINDOORS(LPCSTR command, LPCSTR arguments) {
  CGObject_C *object = ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__);
  if (!object) {
    ConsoleWrite("Error, can't locate current player!", DEFAULT_COLOR);
    return TRUE;
  }

  HWORLDOBJECT worldObject = object->GetWorldObject();
  if (!worldObject) {
    ConsoleWrite("Error, can't locate current player's worldobject!", DEFAULT_COLOR);
    return TRUE;
  }
  if (!CWorld::QueryObjectInside(worldObject)) {
    ConsoleWrite("Error, you don't seem to be indoors!", DEFAULT_COLOR);
    return TRUE;
  }

  LPCSTR subZoneName = CWorld::QueryChunkName();
  LPCSTR zoneName;
  CWorld::QueryMapObjFileName(worldObject, zoneName);
  ASSERT(zoneName && *zoneName);
  LPCSTR slash = SStrChrR(zoneName, '\\');
  if (slash) {
    zoneName = slash + 1;
  }

  char hashName[256];
  SStrPrintf(hashName, sizeof(hashName), "%s%s", subZoneName, zoneName);
  CHUNKHASHOBJ *chunk = s_chunkHash.Ptr(hashName);
  if (chunk) {
    chunk->DumpInfo(1, 0);
    return TRUE;
  }

  chunk = s_chunkHash.New(hashName, 0, 0);
  UINT count = s_chunkList.Count();
  *s_chunkList.New() = chunk;
  s_currentChunk = count;
  chunk->chunkNumber = count;
  SStrPrintf(chunk->zoneName, sizeof(chunk->zoneName), "%s", zoneName);
  SStrPrintf(chunk->subZoneName, sizeof(chunk->subZoneName), "%s", subZoneName);
  chunk->DumpInfo(1, 1);
  return TRUE;
}

BOOL SetCurrentChunkINDOORS(LPCSTR command, LPCSTR arguments) {
  if (arguments && *arguments) {
    UINT chunk = SStrToUnsigned(arguments);
    if (chunk >= s_chunkList.Count()) {
      ConsoleWrite("Error, invalid chunk # specified!", DEFAULT_COLOR);
    } else {
      s_currentChunk = chunk;
      ConsolePrintf("Current chunk set to %d", chunk);
    }
  } else {
    ConsoleWrite("Error, this command needs a parameter, use \"ShowCurrentChunk\" to list chunks.", DEFAULT_COLOR);
  }
  return TRUE;
}

BOOL ShowCurrentChunkINDOORS(LPCSTR command, LPCSTR arguments) {
  if (!s_chunkList.Count()) {
    ConsoleWrite("No chunks created, use \"SndDebugCreateChunk\" to create a chunk for your current position", DEFAULT_COLOR);
    return TRUE;
  }
  if (s_currentChunk >= s_chunkList.Count()) {
    ConsoleWrite("Error, the current chunk is greater than the number of chunks..something is wrong!", DEFAULT_COLOR);
    return TRUE;
  }
  CHUNKHASHOBJ *obj = s_chunkList[s_currentChunk];
  ASSERT(obj);
  obj->DumpInfo(0, 0);
  return TRUE;
}

BOOL SetChunkPropertyINDOORS(LPCSTR command, LPCSTR arguments) {
  if (s_currentChunk > s_chunkList.Count()) {
    ConsoleWrite("Error: the current chunk is invalid, contact Jeff", DEFAULT_COLOR);
    return TRUE;
  }

  CHUNKHASHOBJ *obj = s_chunkList[s_currentChunk];
  ASSERT(obj);
  UINT  prefNumber;
  float value;
  _FSOUND_REVERB_PROPERTIES *desc = &obj->desc;
  sscanf(arguments, "%d %f", &prefNumber, &value);
  int intValue = value;

  switch (prefNumber) {
    case 1:
    case 22:
      desc->Environment = intValue;
      break;
    case 2:
      desc->DecayTime = value;
      break;
    case 3:
      desc->EnvSize = value;
      break;
    case 4:
      desc->EnvDiffusion = value;
      break;
    case 5:
      desc->Room = intValue;
      break;
    case 6:
      desc->RoomHF = intValue;
      break;
    case 7:
      desc->DecayHFRatio = value;
      break;
    case 8:
      desc->Reflections = intValue;
      break;
    case 9:
      desc->ReflectionsDelay = value;
      break;
    case 10:
      desc->Reverb = intValue;
      break;
    case 11:
      desc->ReverbDelay = value;
      break;
    case 12:
      desc->RoomRolloffFactor = value;
      break;
    case 13:
      desc->AirAbsorptionHF = value;
      break;
    case 14:
      desc->RoomLF = intValue;
      break;
    case 15:
      desc->DecayLFRatio = value;
      break;
    case 16:
      desc->EchoTime = value;
      break;
    case 17:
      desc->EchoDepth = value;
      break;
    case 18:
      desc->ModulationTime = value;
      break;
    case 19:
      desc->ModulationDepth = value;
      break;
    case 20:
      desc->HFReference = value;
      break;
    case 21:
      desc->LFReference = value;
      break;
    default:
      ConsolePrintf("Error, unregonized property %d!", prefNumber);
      break;
  }

  SndInterfaceSetProviderPrefs(*desc, *desc);
  return TRUE;
}

BOOL DumpChunksINDOORS(LPCSTR command, LPCSTR arguments) {
  UINT chunks = s_chunkList.Count();
  if (!chunks) {
    ConsoleWrite("Error, no chunk info found!", DEFAULT_COLOR);
    return TRUE;
  }

  FILE *outFile = NULL;
  char  buffer[128];
  for (UINT fileNumber = 0; fileNumber < 100; ++fileNumber) {
    SStrPrintf(buffer, sizeof(buffer), "SndEAXChunkInfo_INDOORS_%02d.txt", fileNumber);
    outFile = fopen(buffer, "w+t");
    if (outFile) {
      break;
    }
  }
  if (!outFile) {
    ConsoleWrite("Error, cannot create output file!", DEFAULT_COLOR);
    return TRUE;
  }

  fprintf(outFile, "%d\n", chunks);
  for (UINT i = 0; i < chunks; ++i) {
    ASSERT(s_chunkList[i]);
    s_chunkList[i]->PrintInfo(outFile);
  }
  fclose(outFile);
  return TRUE;
}

void IndoorsShutdown() {
  s_chunkHash.Clear();
  s_chunkList.Clear();
}
