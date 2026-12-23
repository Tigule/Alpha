#include "Base/Base.h"
#include "Services/ParticleSystem2.h"
#include "Services/GfxSingletonManager.h"
#include <WowConst.h>
#include "AaBsp.h"
#include <MapDefs.h>

#include "World.h"
#include "WorldClient/Map.h"
#include "WorldClient/WorldParam.h"
#include "WorldClient/DetailDoodad.h"
#include "WorldClient/CSimpleDoodad.h"
#include "DayNight.h"

#include "Base/Handle.h"

void CMap::Unload() {
  Purge();

  for (UINT i = 0; i < 4096; ++i) {
    if (areaLowTable[i]) {
      DEL(areaLowTable[i]);
      areaLowTable[i] = NULL;
    }
  }

  doodadNames.Clear();
  doodadNamesIndex.Clear();
  mapObjNames.Clear();
  mapObjNamesIndex.Clear();

  CMapBaseObjLink *link;
  CMapBaseObjLink *next;
  for (link = mapObjDefLinkList.Head(); (INT_PTR)link > 0 ? (next = mapObjDefLinkList.RawNext(link), 1) : 0; link = next) {
    CMapObjDef *mapObjDef = (CMapObjDef *)link->owner;
    FreeBaseObjLink(link);
    PurgeMapObjDef(mapObjDef);
  }

  for (link = doodadDefLinkList.Head(); (INT_PTR)link > 0 ? (next = doodadDefLinkList.RawNext(link), 1) : 0; link = next) {
    CMapDoodadDef *doodadDef = (CMapDoodadDef *)link->owner;
    FreeBaseObjLink(link);
    PurgeDoodadDef(doodadDef);
  }

  FATALASSERT(doodadDefLinkList.Head() == 0);
  FATALASSERT(mapObjDefLinkList.Head() == 0);

  CMapObj::ClearCache(1);
  if (wdtFile) {
    SFile::Close(wdtFile);
  }
  wdtFile = NULL;
  DayNightDestroy();
  DestroyLight(sunLight);
  bActive = FALSE;
  bDungeon = FALSE;
}

void DNGlare::Destroy() {
  if (m_texid) {
    HandleClose(m_texid);
  }
}

void DNPlanet::Destroy() {
  if (m_texid) {
    HandleClose(m_texid);
  }
}

void DNStars::Destroy() {
  if (m_hModel) {
    HandleClose(m_hModel);
  }
}
