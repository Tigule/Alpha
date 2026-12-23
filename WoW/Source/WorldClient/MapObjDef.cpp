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

#include "WorldClient/Map.h"

CMapObjDefGroup::CMapObjDefGroup() {
  type |= Type_MapObjDefGroup;
  subzoneName = NULL;
  level = 0;
}

CMapObjDefGroup::~CMapObjDefGroup() {
  ASSERT(entityLinkList.Head() == 0);
  ASSERT(sceneLink.IsLinked() == 0);
}

void CMapObjDefGroup::SelectLights() {
  flags &= ~1u;

  GxLightSet(0, CMap::sunLight->gxLight, CWorldScene::camPos);

  UINT whichLight = 1;

  ITERATELIST(CMapBaseObjLink, lightLinkList, link) {
    CMapLight *light = (CMapLight *)link->owner;
    GxLightSet(whichLight, light->gxLight, CWorldScene::camPos);
    ++whichLight;
    if (whichLight == 8) {
      break;
    }
  }

  for (; whichLight != 8; ++whichLight) {
    GxLightEnable(whichLight, 0);
  }
}

void CMapObjDefGroup::UpdateLights() {
  flags |= 1u;

  {
    ITERATELIST(CMapBaseObjLink, doodadDefLinkList, link) {
      link->owner->flags |= 1u;
    }
  }

  {
    ITERATELIST(CMapBaseObjLink, entityLinkList, link) {
      link->owner->flags |= 1u;
    }
  }
}

void CMapObjDefGroup::Update(const NTempest::C44Matrix &newMat) {
  flags |= CMapBaseObj::Flag_LightUpdate;

  {
    ITERATELIST(CMapBaseObjLink, doodadDefLinkList, link) {
      ((CMapDoodadDef *)link->owner)->Update(newMat);
    }
  }

  {
    ITERATELIST(CMapBaseObjLink, entityLinkList, link) {
      link->owner->flags |= CMapBaseObj::Flag_LightUpdate;
    }
  }
}

CMapObjDef::CMapObjDef() {
  nameId = 0;
  mapObj = NULL;
  type |= Type_MapObjDef;
  zoneName = NULL;
  param64 = 0;
}

CMapObjDef::~CMapObjDef() {
  ASSERT(refCount==0);
}
