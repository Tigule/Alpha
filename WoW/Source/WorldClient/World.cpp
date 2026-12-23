#include "Base/Base.h"
#include "Services/ParticleSystem2.h"
#include "Services/GfxSingletonManager.h"
#include <WowConst.h>
#include "AaBsp.h"
#include <MapDefs.h>

#include "World.h"
#include "Map.h"
#include "WorldClient/WorldParam.h"
#include "WorldClient/DetailDoodad.h"
#include "WorldClient/CSimpleDoodad.h"
#include "DayNight.h"

#include "WowSvcs/WowSvcsClient/ClientServices.h"

#include <Ftol.h>

#include "WorldCommon/WorldMath.h"

#include <Base/Activity.h>
#include <Base/CDataStore.h>
#include <Base/Handle.h>
#include <Anim/AnimTypes.h>
#include <Console/ConsoleClient.h>
#include <Console/ConsoleVar.h>
#include <Model/Model.h>
#include <Os/OsTime.h>
#include <Services/GfxSingletonManager.h>
#include <Services/Texture.h>
#include <Tempest/c33matrix.h>
#include <Tempest/cmath.h>

#include <float.h>
#include <stdio.h>
#include <storm.h>

static const float OO_COORD_TO_CHUNK = 1.0f / ((150.0f / 36.0f) * 8);

UINT                CWorld::frameCnt;
UINT                CWorld::chunkCnt;
UINT                CWorld::nChunksRender;
UINT                CWorld::nDoodadsRender;
UINT                CWorld::nPrimsRender;
NTempest::CiRect    CWorld::chunkRectHi;
NTempest::CiRect    CWorld::gbChunkRect;
NTempest::CiRect    CWorld::areaRect;
NTempest::C2iVector CWorld::chunkAoiSize;
int                 CWorld::prepareAll;
NTempest::C44Matrix CWorld::idMat;
NTempest::C4Vector  CWorld::texVect[8];
float               CWorld::detailDoodadDist = 100.0f;
float               CWorld::detailDoodadDistS;
static float        profTimes[30];
static int          profIdx = 0;
static float        profStartTime = 0.0f;
static float        profEndTime = 0.0f;
UINT                CWorld::detailDoodadDensity = 0;
int                 CWorld::detailDoodadTest;
UINT                CWorld::detailDoodadAlphaRef;
float               CWorld::textureLodDist = 777.0f;
float               CWorld::lodDist = 77.0f;
UINT                CWorld::lodMax = 3;
UINT                CWorld::lodMin = 2;
UINT                CWorld::pnEstimateVertex = 0;
UINT                CWorld::pnEstimateIndex = 0;
UINT                CWorld::pnt0EstimateVertex = 0;
UINT                CWorld::pnt0EstimateIndex = 0;
UINT                CWorld::pnct0EstimateVertex = 0;
UINT                CWorld::pnct0EstimateIndex = 0;
float               CWorld::farFog;
float               CWorld::farClip = 0.0f;
float               CWorld::nearClip;
float               CWorld::unitDrawDist;
NTempest::CAaBox    CWorld::groupAoi;
NTempest::CAaBox    CWorld::objectAoi;
DWORD               CWorld::enables;
float               CWorld::curTimeSec;
float               CWorld::tickTimeSec;
UINT                CWorld::curTimeMs;
UINT                CWorld::tickTimeMs;
DWORD               CWorld::enableLayerCnt;
UINT                CWorld::maxLights;
NTempest::CImVector CWorld::shadowColor;
UINT                CWorld::shadowModColor[64];
CGxTex             *CWorld::shadowModGxTex;
UINT                CWorld::shadowMipLevel;
UINT                CWorld::alphaMipLevel;
float               CWorld::texLodBias;
UINT                CWorld::texMaxAnisotropy;
UINT                CWorld::texMaxAnisotropyLog2;
Particulate        *CWorld::particulate;
int                 CWorld::bLoadSimpleDoodads;
int                 CWorld::bShowSimpleDoodads;
const UINT          CWorld::MAX_SOUND_EXT_LEVEL = 9999;
const UINT          CWorld::MIN_SOUND_EXT_LEVEL = 2;

NTempest::C44Matrix CWTriData::matrices[CWTriData::MaxBatches];
WORD                CWTriData::vertexIndices[CWTriData::MaxVertexIndices];
WORD                CWTriData::triIndices[CWTriData::MaxTriIndices];
CWTriData::Batch    CWTriData::batches[CWTriData::MaxBatches];
UINT                CWTriData::nMatrices;
UINT                CWTriData::nVertexIndices;
UINT                CWTriData::nTriIndices;
UINT                CWTriData::nBatches;

static float s_texDir[8][2] = {
    {-1.0f,  0.0f},
    {-1.0f,  1.0f},
    { 0.0f,  1.0f},
    { 1.0f,  1.0f},
    { 1.0f,  0.0f},
    { 1.0f, -1.0f},
    { 0.0f, -1.0f},
    {-1.0f, -1.0f}
};

extern void (*GxuLightSelect)(NTempest::C3Vector worldPos, const NTempest::C3Vector &cameraWorldPos, UINT maxLightsToUse);

static void UpdateShadowGxTex(EGxTexCommand cmd, UINT w, UINT h, UINT d, UINT mipLevel, LPVOID userArg, UINT &texelStrideInBytes, LPCVOID &texels);

void CWorld::Initialize() {
  enables |= CWorld::Enable_Doodads | CWorld::Enable_Chunks | CWorld::Enable_Sky | CWorld::Enable_Culling | CWorld::Enable_Shadow | CWorld::Enable_MapObjs | CWorld::Enable_MapObjLight | CWorld::Enable_MapObjTex | CWorld::Enable_DetailDoodads | CWorld::Enable_Water | CWorld::Enable_Particulates | CWorld::Enable_LowDetail;
  frameCnt = 0;
  chunkCnt = 0;
  enableLayerCnt = 4;
  prepareAll = 0;
  bShowSimpleDoodads = 0;
  bLoadSimpleDoodads = 0;
  shadowColor = 0xFFFFFFFF;

  for (UINT i = 0; i < 8; ++i) {
    texVect[i].x = 0.0f;
    texVect[i].y = 0.0f;
    texVect[i].z = 0.0f;
    texVect[i].w = 1.0f;
  }

  memset(shadowModColor, 0xFF, sizeof(shadowModColor));
  idMat.Identity();
  shadowModGxTex = NULL;

  GxTexCreate(
      GxTex_2d, 8, 8, 0, GxTex_Argb4444, GxTex_Argb8888, CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), shadowModColor, UpdateShadowGxTex,
      shadowModGxTex
  );

  detailDoodadAlphaRef = 128;
  detailDoodadTest = 0;
  detailDoodadDistS = detailDoodadDist * detailDoodadDist;
  FATALASSERT(farClip != 0.0f);

  CWorldScene::Initialize();
  CMap::Initialize();

  shadowMipLevel = CWorldParam::cvar_shadowLevel->GetInt();
  alphaMipLevel = 1;
  farFog = CWorldParam::cvar_farClip->GetFloat();
  groupAoi = NTempest::CAaBox(0.0f);
  lodMax = 3;
  lodMin = 2;
  objectAoi = NTempest::CAaBox(0.0f);

  particulate = NEW(Particulate)(1.0f / 36.0f, 30.0f, "Textures\\WaterPoop02.blp");

  ModelSetProject2dCallback(ModelGeoProjectCallback);
  AnimSetBoneProjectCallback(AnimBoneProjectCallback, 20.0f);
  ParticleSystemManager::SetProjectCallback(ParticleProjectCallback, 20.0f);

  ConsoleCommandRegister("showDetailDoodads", ConsoleCommand_ShowDetailDoodads, GRAPHICS, 0);
  ConsoleCommandRegister("maxLOD", ConsoleCommand_MaxLOD, GRAPHICS, 0);
  ConsoleCommandRegister("showCull", ConsoleCommand_ShowCull, GRAPHICS, 0);
  ConsoleCommandRegister("setShadow", ConsoleCommand_SetShadow, GRAPHICS, 0);
  ConsoleCommandRegister("mapObjLightMode", ConsoleCommand_MapObjLightMode, GRAPHICS, 0);
  ConsoleCommandRegister("waterShow", ConsoleCommand_WaterShow, GRAPHICS, 0);
  ConsoleCommandRegister("showWater", ConsoleCommand_WaterShow, GRAPHICS, 0);
  ConsoleCommandRegister("waterMaxLOD", ConsoleCommand_WaterMaxLOD, GRAPHICS, 0);
  ConsoleCommandRegister("waterWaves", ConsoleCommand_WaterWaves, GRAPHICS, 0);
  ConsoleCommandRegister("waterSpecular", ConsoleCommand_WaterSpecular, GRAPHICS, 0);
  ConsoleCommandRegister("waterRipples", ConsoleCommand_WaterRipples, GRAPHICS, 0);
  ConsoleCommandRegister("waterParticulates", ConsoleCommand_WaterParticulates, GRAPHICS, 0);
  ConsoleCommandRegister("showShadow", ConsoleCommand_ShowShadow, GRAPHICS, 0);
  ConsoleCommandRegister("showLowDetail", ConsoleCommand_ShowLowDetail, GRAPHICS, 0);
  ConsoleCommandRegister("showSimpleDoodads", ConsoleCommand_ShowSimpleDoodads, GRAPHICS, 0);
  ConsoleCommandRegister("detailDoodadAlpha", ConsoleCommand_DetailDoodadAlpha, GRAPHICS, 0);
  ConsoleCommandRegister("enumTextures", ConsoleCommand_EnumTextures, DEBUG, 0);
  ConsoleCommandRegister("enumTextureGxCache", ConsoleCommand_EnumTextureGxCache, DEBUG, 0);
}

void CWorld::Destroy() {
  CWorldParam::Destroy();
  CMap::Destroy();
  CWorldScene::Destroy();

  if (shadowModGxTex) {
    GxTexDestroy(shadowModGxTex);
  }
  shadowModGxTex = NULL;

  delete particulate;
}

void CWorld::LoadMap(LPCSTR mapName, NTempest::C3Vector &position, int preLoad) {
  FATALASSERT(mapName);

  PrepareAreaOfInterest(position, position);
  CMap::Load(mapName);
}

bool CWorld::MapIsDungeon() {
  return CMap::bDungeon;
}

void CWorld::UnloadMap() {
  CMap::Unload();
}

void CWorld::ClearCache() {
}

void CWorld::Preload(const NTempest::C3Vector &position) {
  PrepareAreaOfInterest(position, position);
  CMap::Preload();
}

void CWorld::PrepareUpdate(const NTempest::C3Vector &position, const NTempest::C3Vector &target) {
  ActivityBegin(ACTIVITY_WORLD);

  NTempest::CiRect oldGbChunkRect = gbChunkRect;
  PrepareAreaOfInterest(position, target);
  if (!NTempest::CiRect::Intersection(oldGbChunkRect, gbChunkRect).NotEmpty()) {
    prepareAll = 1;
  }


  ++frameCnt;
  CWorldScene::PrepareRender(position, target);
  CMap::PrepareUpdate();
  ActivityEnd(ACTIVITY_WORLD);
}

void CWorld::SetUpdateTime(float elapsedSec, DWORD pCurTimeMs) {
  curTimeMs = pCurTimeMs;
  tickTimeMs = Fast_ftol(elapsedSec * 1000.0f);
  curTimeSec = curTimeMs * 0.001f;
  tickTimeSec = elapsedSec;
}

void CWorld::Update() {
  ActivityBegin(ACTIVITY_WORLD);
  CalcFPS();
  for (UINT i = 0; i < 8; ++i) {
    texVect[i].x += tickTimeSec * s_texDir[i][0];
    texVect[i].y += tickTimeSec * s_texDir[i][1];
    if (texVect[i].x >= 64.0f) {
      texVect[i].x = 0.0f;
    }
    if (texVect[i].y >= 64.0f) {
      texVect[i].y = 0.0f;
    }
  }

  CWorldScene::Update();
  CMap::Update();
  UpdateDayNight(0, 0);
  farFog = DayNightGetInfo()->fogInfo.end;
  if ((enables & Enable_Particulates) && CWorldScene::camLiquid != 15) {
    particulate->Update();
  }
  ActivityEnd(ACTIVITY_WORLD);
}

void CWorld::SetEnvironment() {
  DNInfo *dnInfo = DayNightGetInfo();
  GxRsSet(GxRs_FogStart, dnInfo->fogInfo.start);
  GxRsSet(GxRs_FogEnd, dnInfo->fogInfo.end);
  GxRsSet(GxRs_FogColor, dnInfo->fogInfo.color);
}

void CWorld::UpdateDayNight(int forceFull, const NTempest::C3Vector *position) {
  DNInfo *dnInfo = DayNightGetInfo();
  if (forceFull) {
    if (position) {
      dnInfo->cameraPos = *position;
    }
    DayNightForceFullUpdate();
  } else {
    DayNightUpdateLighting();
  }

  SetShadowColor(dnInfo->shadowClr);
  CGxLight &gxLight = CMap::sunLight->gxLight;
  gxLight.m_dir = dnInfo->lightInfo.dir;
  gxLight.m_ambColor = dnInfo->lightInfo.ambColor;
  gxLight.m_dirColor = dnInfo->lightInfo.dirColor;
  gxLight.m_specColor = dnInfo->light.CloudArray[0];
  gxLight.m_specIntensity = 1.0f;
}

void CWorld::Render() {
  ActivityBegin(ACTIVITY_WORLD);
  if (enables & Enable_ShowTris) {
    GxMasterEnableSet(GxMasterEnable_PolygonFill, 0);
  }

  CWorldScene::Render();

  if ((enables & Enable_Particulates) && CWorldScene::camLiquid != 15) {
    ModelAddToScene(NTempest::C3Vector(), 0, Particulate::CustomRenderCallback, particulate, 0);
  }

  if (enables & Enable_ShowTris) {
    GxMasterEnableSet(GxMasterEnable_PolygonFill, 1);
  }

  CMap::ProjectLights();
  ActivityEnd(ACTIVITY_WORLD);
}

void CWorld::RenderAlpha() {
  ActivityBegin(ACTIVITY_WORLD);
  CWorldScene::RenderAlpha();
  ActivityEnd(ACTIVITY_WORLD);
}

UINT CWorld::QueryAreaId(float x, float y) {
  return CMap::QueryAreaId(x, y);
}

BOOL CWorld::QueryShadow(const NTempest::C3Vector &pos, NTempest::CImVector &argb) {
  if (CMap::QueryShadow(pos)) {
    argb = shadowColor;
    return TRUE;
  }

  argb = 0x01010101;
  return FALSE;
}

int CWorld::QueryObjectInside(HWORLDOBJECT hWorldObject) {
  CMapEntity *entity = (CMapEntity *)hWorldObject;

  FATALASSERT(entity);
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
  return entity->flagInside;
}

int CWorld::QueryObjectVisible(HWORLDOBJECT hWorldObject) {
  CMapEntity *entity = (CMapEntity *)hWorldObject;

  FATALASSERT(entity);
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
  return entity->flagVisible;
}

int CWorld::QueryMapObjZoneName(HWORLDOBJECT hWorldObject, LPCSTR &zoneName) {
  CMapEntity *entity = (CMapEntity *)hWorldObject;

  FATALASSERT(entity);
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
  return entity->QueryMapObjZoneName(zoneName);
}

int CWorld::QueryMapObjSubzoneName(HWORLDOBJECT hWorldObject, LPCSTR &subzoneName, UINT &subzoneId) {
  CMapEntity *entity = (CMapEntity *)hWorldObject;

  FATALASSERT(entity);
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
  return entity->QueryMapObjSubzoneName(subzoneName, subzoneId);
}

int CWorld::QueryMapObjFileName(HWORLDOBJECT hWorldObject, LPCSTR &fileName) {
  CMapEntity *entity = (CMapEntity *)hWorldObject;

  FATALASSERT(entity);
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
  return entity->QueryMapObjFileName(fileName);
}

bool CWorld::QueryMapObjMinimap(HWORLDOBJECT hWorldObject, const NTempest::CAaBox &aaBox, TSStackArray<MinimapQuad> &quads) {
  CMapEntity *entity = (CMapEntity *)hWorldObject;
  FATALASSERT(entity);
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
  return entity->QueryMapObjMinimap(aaBox, quads);
}

bool CWorld::QueryMapObjIDs(HWORLDOBJECT hWorldObject, UINT &wmoID, UINT &instanceID, UINT &groupID) {
  CMapEntity *entity = (CMapEntity *)hWorldObject;
  FATALASSERT(entity);
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
  if (entity->flagInside) {
    return entity->QueryMapObjIDs(wmoID, instanceID, groupID);
  }

  return false;
}

bool CWorld::QueryMapObjMatrix(HWORLDOBJECT hWorldObject, NTempest::C44Matrix *mtx, NTempest::C44Matrix *invMtx) {
  CMapEntity *entity = (CMapEntity *)hWorldObject;
  FATALASSERT(entity);
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
  if (entity->flagInside) {
    return entity->QueryMapObjMatrix(mtx, invMtx);
  }

  return false;
}

bool CWorld::QueryMapObjAreaTable(HWORLDOBJECT hWorldObject, const WMOAreaTableRec *&subzoneRec, const WMOAreaTableRec *&globalRec) {
  CMapEntity *entity = (CMapEntity *)hWorldObject;

  FATALASSERT(entity);
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
  if (entity->flagInside) {
    return entity->QueryMapObjAreaTable(subzoneRec, globalRec);
  }

  return false;
}

int CWorld::QueryMapObjFog(HWORLDOBJECT hWorldObject, SMOFog::Fogs &oFogs, float &oPct) {
  if (!hWorldObject) {
    return CMapEntity::QueryCameraFog(oFogs, oPct);
  }

  CMapEntity *entity = (CMapEntity *)hWorldObject;
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
  if (entity->flagInside) {
    return entity->QueryMapObjFog(oFogs, oPct);
  }
  return 0;
}

BOOL CWorld::QueryObjectLiquid(HWORLDOBJECT hWorldObject, UINT &liquid, float &surface, NTempest::C3Vector &flowDir, int &deep) {
  CMapEntity *entity = (CMapEntity *)hWorldObject;

  FATALASSERT(entity);
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
  if (entity->flagInLiquid) {
    surface = entity->lqSurface;
    flowDir = entity->lqDirection;
    liquid = entity->lqWhich;
    deep = entity->flagDeepLiquid;
    return TRUE;
  }

  return FALSE;
}

BOOL CWorld::QueryGroundType(HWORLDOBJECT hWorldObject, UINT &groundType) {
  CMapStaticEntity *entity = (CMapStaticEntity *)hWorldObject;
  FATALASSERT(entity);
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_Entity);

  if (entity->flagInside) {
    CMapObjDef      *mapObjDef;
    CMapObj         *mapObj;
    CMapObjDefGroup *mapObjDefGroup;
    CMapObjGroup    *mapObjGroup;
    if (entity->GetMapObjAndGroup(mapObjDef, mapObj, mapObjDefGroup, mapObjGroup)) {
      NTempest::C3Segment seg((entity->pos + NTempest::C3Vector(0.0f, 0.0f, 1.0f / 3.0f)) * mapObjDef->invMat,
                              (entity->pos - NTempest::C3Vector(0.0f, 0.0f, 1.0f / 3.0f)) * mapObjDef->invMat);
      float               t = 1.0f;
      CWTriData           triData;
      if (mapObjGroup->GetTris(triData, seg, t, mapObjDef, 8)) {
        SMOPoly *poly = mapObjGroup->GetPoly(triData.GetBatch(0).triIndices[0]);
        groundType = mapObj->GetMaterial(poly->mtlId)->groundType;
        return TRUE;
      }
    }
  } else {
    float              t = 1.0f;
    NTempest::C3Vector p0 = entity->pos + NTempest::C3Vector(0.0f, 0.0f, 1.0f / 3.0f);
    NTempest::C3Vector p1 = entity->pos - NTempest::C3Vector(0.0f, 0.0f, 1.0f / 3.0f);
    SMOPoly           *poly;
    CMapObj           *mapObj;
    if (CMap::VectorIntersectMapObjs(&p0, &p1, 0, 8, 0x2000, &t, &poly, &mapObj) && poly) {
      groundType = mapObj->GetMaterial(poly->mtlId)->groundType;
      return TRUE;
    }
    if (CMap::QueryGroundType(entity->pos, groundType)) {
      return TRUE;
    }
  }

  return FALSE;
}

bool CWorld::QueryMountAllowed(HWORLDOBJECT hWorldObject, bool &allowed) {
  CMapStaticEntity *entity = (CMapStaticEntity *)hWorldObject;
  FATALASSERT(entity);
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_Entity);

  if (entity->flagInside) {
    CMapObjDef      *mapObjDef;
    CMapObj         *mapObj;
    CMapObjDefGroup *mapObjDefGroup;
    CMapObjGroup    *mapObjGroup = NULL;
    FATALASSERT(entity->GetMapObjAndGroup(mapObjDef, mapObj, mapObjDefGroup, mapObjGroup));
    allowed = (mapObjGroup->GetFlags() & 0x8000) != 0;
    return true;
  }

  return false;
}

UINT_PTR CWorld::ObjectCreate(LPCSTR name, NTempest::C3Vector &pos, float angle, BOOL bWait, BOOL bSnap, uint64 param64) {
  CMapBaseObj     *baseObj;
  CMapBaseObjLink *link;

  if (SStrStr(name, ".wmo")) {
    CMapObjDef *mapObjDef = CMap::CreateMapObjDef(name, pos, angle, bWait);
    FATALASSERT(mapObjDef);
    mapObjDef->param64 = param64;
    link = CMap::AllocBaseObjLink(mapObjDef);
    link->ref = NULL;
    CMap::mapObjDefLinkList.LinkNode(link, LIST_TAIL, 0);
    baseObj = mapObjDef;
    if (bSnap) {
      CMap::SnapBaseObjToSubChunk(mapObjDef, pos, angle);
      CMap::UpdateMapObjDef(mapObjDef, pos, angle);
    }
  } else {
    CMapDoodadDef *doodadDef = CMap::CreateDoodadDef(name, pos, angle, bWait);
    FATALASSERT(doodadDef);
    link = CMap::AllocBaseObjLink(doodadDef);
    link->ref = NULL;
    CMap::doodadDefLinkList.LinkNode(link, LIST_TAIL, 0);
    baseObj = doodadDef;
    if (bSnap) {
      CMap::SnapBaseObjToSubChunk(doodadDef, pos, angle);
      CMap::UpdateDoodadDef(doodadDef, pos, angle);
    }
  }

  ++baseObj->refCount;
  return (UINT_PTR)baseObj;
}

void CWorld::ObjectUpdate(UINT_PTR id, NTempest::C3Vector &pos, float angle, BOOL bSnap) {
  CMapBaseObj *baseObj = (CMapBaseObj *)id;
  FATALASSERT(baseObj);
  if (bSnap) {
    CMap::SnapBaseObjToSubChunk(baseObj, pos, angle);
  }
  if (baseObj->GetType() & CMapBaseObj::Type_MapObjDef) {
    CMap::UpdateMapObjDef((CMapObjDef *)baseObj, pos, angle);
  } else {
    CMap::UpdateDoodadDef((CMapDoodadDef *)baseObj, pos, angle);
  }
}

bool CWorld::ObjectTestConvexVolume(UINT_PTR id, const NTempest::C3Vector &pos) {
  CMapBaseObj *baseObj = (CMapBaseObj *)id;
  FATALASSERT(baseObj);
  if (baseObj->GetType() & CMapBaseObj::Type_MapObjDef) {
    FATALASSERT(((CMapObjDef*)baseObj)->mapObj);
    return ((CMapObjDef *)baseObj)->mapObj->TestConvexVolume(pos);
  }

  return false;
}

void CWorld::ObjectGetExtents(UINT_PTR id, NTempest::CAaBox &extents) {
  CMapBaseObj *baseObj = (CMapBaseObj *)id;

  FATALASSERT(baseObj);
  if (baseObj->GetType() & CMapBaseObj::Type_MapObjDef) {
    CMapObjDef *mapObjDef = (CMapObjDef *)baseObj;
    FATALASSERT(mapObjDef->mapObj);
    mapObjDef->mapObj->GetBounds(extents);
  } else {
    ModelGetExtents(((CMapStaticEntity *)baseObj)->model, &extents);
  }
}

void CWorld::ObjectEnableCollision(UINT_PTR id, BOOL bEnable) {
  CMapBaseObj *baseObj = (CMapBaseObj *)id;
  ASSERT(baseObj);
  if (bEnable) {
    baseObj->flags &= ~CMapBaseObj::Flag_NoCollision;
  } else {
    baseObj->flags |= CMapBaseObj::Flag_NoCollision;
  }
}

void CWorld::ObjectDelete(UINT_PTR id) {
  CMapBaseObj *baseObj = (CMapBaseObj *)id;

  FATALASSERT(baseObj);
  CMapBaseObjLink *link = baseObj->parentLinkList.Head();
  while (1) {
    if ((INT_PTR)link <= 0) {
      break;
    }

    CMapBaseObjLink *next = baseObj->parentLinkList.RawNext(link);
    CMap::FreeBaseObjLink(link);
    link = next;
  }

  --baseObj->refCount;
  if (baseObj->GetType() & CMapBaseObj::Type_MapObjDef) {
    CMap::PurgeMapObjDef((CMapObjDef *)baseObj);
  } else {
    CMap::PurgeDoodadDef((CMapDoodadDef *)baseObj);
  }
}

void CWorld::SetObjectHandler(int (*handler)(LPVOID, DWORD, uint64, DWORD), LPVOID handlerParam) {
  CMap::entityHandler = handler;
  CMap::entityHandlerParam = handlerParam;
}

void CWorld::SetObjectCollisionHandler(int (*handler)(uint64, DWORD, WorldObjCollisionHandlerData *)) {
  CMap::entityCollisionHandler = handler;
}

HWORLDOBJECT CWorld::AddObject(uint64 param64, DWORD param32, HMODEL hModel, UINT objFlags) {
  CMapEntity *entity = CMap::AllocEntity();
  FATALASSERT(entity);

  entity->model = NULL;
  if (hModel) {
    entity->model = (HMODEL)HandleDuplicate(hModel);
  }
  entity->param64 = param64;
  entity->param32 = param32;
  entity->pos = NTempest::C3Vector(10000000.0f, 10000000.0f, 10000000.0f);
  entity->dirLightScale = 1.0f;
  entity->dirLightScaleTarget = 1.0f;
  entity->handler = NULL;
  entity->rFrameCount = 0;
  entity->flags = 0;
  entity->flagCollidable = (objFlags & 1) ? 1 : 0;
  entity->flagCastShadow = (objFlags & 2) ? 0 : 1;
  entity->ambient = CMap::sunLight->gxLight.m_ambColor;
  entity->ambientTarget = CMap::sunLight->gxLight.m_ambColor;

  return (HWORLDOBJECT)entity;
}

HWORLDOBJECT CWorld::AddDoodad(LPCSTR fileName, HMODEL hModel, const NTempest::C44Matrix &mat, UINT objFlags) {
  CMapDoodadDef *doodad = CMap::AllocDoodadDef();
  FATALASSERT(doodad);

  doodad->model = NULL;
  if (hModel) {
    doodad->model = (HMODEL)HandleDuplicate(hModel);
  }
  doodad->flagCollidable = (objFlags & 1) ? 1 : 0;
  doodad->flagCastShadow = (objFlags & 2) ? 0 : 1;
  doodad->flagAlwaysAnimate = objFlags >> 2;
  doodad->modelName = fileName;
  doodad->flags = CMapBaseObj::Flag_LightUpdate;
  doodad->mat = mat;
  doodad->scale = NTempest::CMath::sqrt_(mat.a0 * mat.a0 + mat.a1 * mat.a1 + mat.a2 * mat.a2);
  doodad->pos = *mat.Row3AsVec3();
  doodad->lMat.Identity();

  CMap::InitializeDoodadBounds(doodad);
  CMap::LinkEntity(doodad);
  return (HWORLDOBJECT)doodad;
}

HMODEL CWorld::GetModel(HWORLDOBJECT doodad) {
  CMapDoodadDef *entity = (CMapDoodadDef *)doodad;
  FATALASSERT(entity);
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_DoodadDef);
  return entity->model;
}

void CWorld::SetObjectRenderCallback(HWORLDOBJECT hWorldObject, void (*cb)(LPVOID, const NTempest::C44Matrix &), LPVOID param) {
  CMapDoodadDef *doodad = (CMapDoodadDef *)hWorldObject;
  FATALASSERT(doodad);
  FATALASSERT(doodad->GetType() & CMapBaseObj::Type_DoodadDef);
  doodad->RenderCB = cb;
  doodad->renderCBParam = param;
}

void CWorld::UpdateObject(HWORLDOBJECT hWorldObject, const NTempest::C44Matrix &mat, const NTempest::CAaBox &aaBox) {
  CMapBaseObj *baseObj = (CMapBaseObj *)hWorldObject;

  ActivityBegin(ACTIVITY_WORLD);
  FATALASSERT(baseObj);
  FATALASSERT(baseObj->GetType() & (CMapBaseObj::Type_Entity | CMapBaseObj::Type_DoodadDef));

  baseObj->pos = *mat.Row3AsVec3();
  baseObj->scale = mat.Row0AsVec3()->Mag();

  if (baseObj->scale != 1.0f) {
    NTempest::C33Matrix normMat = mat;
    normMat *= 1.0f / baseObj->scale;
    baseObj->rot.FromRotationMatrix(normMat);
  } else {
    baseObj->rot.FromRotationMatrix(mat);
  }

  NTempest::CAaBox nAaBox;
  CWorldMath::TransformAABox(mat, aaBox, nAaBox);
  baseObj->aaBox = nAaBox;
  baseObj->aaSphere.c = nAaBox.Center();
  baseObj->aaSphere.r = (nAaBox.t - baseObj->aaSphere.c).Mag();

  if (baseObj->GetType() & CMapBaseObj::Type_Entity) {
    CMap::UpdateEntity((CMapEntity *)baseObj);
  }
  ActivityEnd(ACTIVITY_WORLD);
}

void CWorld::TickObject(HWORLDOBJECT hWorldObject) {
  CMapEntity *entity = (CMapEntity *)hWorldObject;
  FATALASSERT(entity);
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
  entity->Tick();
}

void CWorld::SetHidden(HWORLDOBJECT hWorldObject, int hidden) {
  CMapEntity *entity = (CMapEntity *)hWorldObject;
  FATALASSERT(entity);
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
  entity->flagHidden = hidden;
}

void CWorld::RemoveObject(HWORLDOBJECT hWorldObject) {
  CMapStaticEntity *entity = (CMapStaticEntity *)hWorldObject;
  FATALASSERT(entity);

  SAFEITERATELIST(CMapBaseObjLink, entity->parentLinkList, parentLink) {
    CMap::FreeBaseObjLink(parentLink);
  }

  if (entity->GetType() & CMapBaseObj::Type_DoodadDef) {
    CMap::PurgeDoodadDef((CMapDoodadDef *)entity);
    return;
  }

  if (entity->model) {
    HandleClose(entity->model);
  }

  SAFEITERATELIST(CMapCacheLight, entity->cacheLightList, cacheLight) {
    CMap::FreeCacheLight(cacheLight);
  }

  if (entity->GetType() & CMapBaseObj::Type_Entity) {
    CMap::FreeEntity((CMapEntity *)entity);
  } else {
    FATALASSERT(!("CWorld::RemoveObject(): unhandled type"));
  }
}

void CWorld::SetCameraTarget(HWORLDOBJECT hWorldObject) {
  CMapEntity *entity = (CMapEntity *)hWorldObject;
  FATALASSERT(entity);
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_Entity);
  CWorldScene::camTargEntity = entity;
}

void CWorld::TriDataToFacetData(const CWTriData &triData, CWFacetData &facetData, uint64 param64) {
  UINT startIndex = facetData.facets.Count();

  UINT i;
  for (i = 0; i < triData.GetNumBatches(); ++i) {
    const CWTriData::Batch &batch = triData.GetBatch(i);
    const WORD             *idx = batch.vertexIndices;

    for (UINT v = 0; v < batch.triCount; ++v, idx += 3) {
      NTempest::CFacet *facet = facetData.facets.New();
      facet->vertices[0] = batch.vertices[idx[0]] * *batch.matrix;
      facet->vertices[1] = batch.vertices[idx[1]] * *batch.matrix;
      facet->vertices[2] = batch.vertices[idx[2]] * *batch.matrix;
      facet->plane.Set(facet->vertices[0], facet->vertices[1], facet->vertices[2]);
    }
  }

  UINT endIndex = facetData.facets.Count();
  if (endIndex - startIndex) {
    facetData.gameObjects.SetCount(endIndex);
    for (i = startIndex; i < endIndex; ++i) {
      facetData.gameObjects[i] = param64;
    }
  }
}

void CWorld::SelectLight(LPVOID parm, NTempest::C3Vector worldPos, const NTempest::C3Vector &cameraWorldPos, UINT maxLightsToUse) {
  if (parm) {
    CMapBaseObj *baseObj = (CMapBaseObj *)parm;
    if (baseObj->camDist >= farFog) {
      return;
    }

    CMap::oldSelectLightParm = baseObj;
    baseObj->SelectLights();
  } else {
    CMap::oldSelectLightParm = NULL;
    GxuLightSelect(worldPos, cameraWorldPos, maxLightsToUse);
  }
}

float CWorld::CalcAltitude(float x, float y, float radius) {
  return CMap::PointIntersect(x, y, radius);
}

bool CWorld::Intersect(const NTempest::C3Vector *a, const NTempest::C3Vector *b, float radius, NTempest::C3Vector *ip, float *dist, UINT queryFlags) {
  FATALASSERT(*dist >= 0.0f && *dist <= 1.0f);
  ActivityBegin(ACTIVITY_WORLD);
  bool result = CMap::VectorIntersect(a, b, ip, dist, queryFlags);
  ActivityEnd(ACTIVITY_WORLD);
  return result;
}

bool CWorld::GetFacet(const NTempest::C3Segment &seg, float &t, NTempest::C4Plane &facet, UINT queryFlags) {
  ActivityBegin(ACTIVITY_WORLD);
  bool result = CMap::GetFacet(seg, t, facet, queryFlags);
  ActivityEnd(ACTIVITY_WORLD);
  return result;
}

void CWorld::GetFacets(const NTempest::CAaBox &aaBox, CWFacetData *facetData, UINT queryFlags) {
  ActivityBegin(ACTIVITY_WORLD);
  CMap::GetFacets(aaBox, facetData, queryFlags);
  ActivityEnd(ACTIVITY_WORLD);
}

void CWorld::GetFacets(const CWFrustum &frustum, CWFacetData *facetData, UINT queryFlags) {
  ActivityBegin(ACTIVITY_WORLD);
  CMap::GetFacets(frustum, facetData, queryFlags);
  ActivityEnd(ACTIVITY_WORLD);
}

bool CWorld::GetTris(const NTempest::CAaBox &aaBox, CWTriData &triData, UINT queryFlags) {
  ActivityBegin(ACTIVITY_WORLD);
  bool result = CMap::GetTris(aaBox, triData, queryFlags);
  ActivityEnd(ACTIVITY_WORLD);
  return result;
}

void CWorld::SetSoundEmitterHandlers(void (*create)(CWSoundEmitter &), void (*destroy)(DWORD)) {
  CMapChunk::SetSoundEmitterHandlers(create, destroy);
}

int CWorld::QueryLiquidStatus(const NTempest::C3Vector &point, UINT &liquid, float &surface, NTempest::C3Vector &waterDir) {
  int deep;
  return CMap::QueryLiquidStatus(point, liquid, surface, waterDir, deep);
}

BOOL CWorld::QueryLiquidSounds(HWORLDOBJECT hwObject, float radius, int *lbool, NTempest::C3Vector *ldelta) {
  FATALASSERT(lbool);
  FATALASSERT(ldelta);
  FATALASSERT(radius > 0.0f && radius < 16);

  CMapEntity *entity = (CMapEntity *)hwObject;
  FATALASSERT(entity);
  FATALASSERT(entity->GetType() & CMapBaseObj::Type_Entity);

  float ldsquared[9];
  for (UINT i = 0; i < 9; ++i) {
    ldsquared[i] = FLT_MAX;
  }
  memset(lbool, 0, 9 * sizeof(*lbool));

  if (entity->flagInside) {
    UINT closestExtLevel = MAX_SOUND_EXT_LEVEL;
    entity->QueryLiquidSounds(lbool, ldelta, ldsquared, closestExtLevel);
    if (closestExtLevel < MIN_SOUND_EXT_LEVEL) {
      CMap::QueryLiquidSounds(entity->pos, radius, lbool, ldelta, ldsquared);
    }
  } else {
    CMap::QueryLiquidSounds(entity->pos, radius, lbool, ldelta, ldsquared);
  }
  return TRUE;
}

UINT CWorld::SceneCamLiquidStatus() {
  return CWorldScene::camLiquid;
}

void CWorld::WaterRipple(const NTempest::C3Vector &pos, float len, float time, float amp, float vel, float freq) {
  CMap::WaterRipple(pos, len, time, amp, vel, freq);
}

float CWorld::GetFramerate() {
  float elapsed = 0.0f;
  int   index = profIdx;
  for (int count = 0; count < 30; ++count) {
    elapsed += profTimes[index++];
    if (index == 30) {
      index = 0;
    }
  }

  elapsed *= 1.0f / 30.0f;
  if (elapsed < 0.01f) {
    return 100.0f;
  }

  return 1.0f / elapsed;
}

UINT CWorld::GetPrimsRendered() {
  return CWorldScene::nPrimsRendered;
}

UINT CWorld::GetChunksRendered() {
  return CWorldScene::nChunksRendered;
}

UINT CWorld::GetDoodadsRendered() {
  return CWorldScene::nDoodadsRendered;
}

void CWorld::GetCounts(int counts[]) {
  CMap::GetCounts(counts);
}

LPCSTR CWorld::QueryChunkName() {
  return CWorldScene::currentChunkName;
}

const NTempest::C3Vector &CWorld::GetCamPos() {
  return CWorldScene::camPos;
}

const NTempest::C3Vector &CWorld::GetCamTarget() {
  return CWorldScene::camTarg;
}

void CWorld::SetShadowColor(NTempest::CImVector &color) {
  shadowColor = color;
}

void CWorld::SetDetailDoodadDensity(UINT density) {
  int  chunkWidth;
  UINT estimate;
  UINT vertices;

  if (detailDoodadDensity == density) {
    return;
  }

  detailDoodadDensity = density;
  CMap::ClearDetailDoodads();

  chunkWidth = 2 - (int)(detailDoodadDist * -0.030000001f);
  estimate = chunkWidth * chunkWidth * detailDoodadDensity;
  vertices = estimate << 7;

  if (vertices > pnct0EstimateVertex) {
    UINT indices = estimate * 192;

    pnct0EstimateVertex = vertices;
    pnct0EstimateIndex = indices;
    GxBufReserve(GxBWF_Medium, GxVBF_PNCT0, vertices, indices);
  }
}

void CWorld::SetNearClip(float nearClip) {
  CWorld::nearClip = nearClip;
}

void CWorld::SetFarClip(float farClip) {
  if (CWorld::farClip != farClip) {
    CWorld::farClip = farClip;
    chunkAoiSize.x = 1 - (int)(farClip * -0.030000001f);
    chunkAoiSize.y = 1 - (int)(farClip * -0.030000001f);

    int estimate = chunkAoiSize.y * chunkAoiSize.x * 4 / 2;
    if ((UINT)(estimate * 145) > pnEstimateVertex) {
      pnEstimateVertex = estimate * 145;
      pnEstimateIndex = estimate * 768;
      GxBufReserve(GxBWF_Low, GxVBF_PN, pnEstimateVertex, pnEstimateIndex);
    }

    if (pnt0EstimateVertex < 0x18000) {
      pnt0EstimateVertex = 0x18000;
      pnt0EstimateIndex = 0x20000;
      GxBufReserve(GxBWF_Low, GxVBF_PNT0, 0x18000, 0x20000);
      GxBufReserve(GxBWF_Low, GxVBF_PT0T1, 0x10000, 0x10000);
    }
  }
}

void CWorld::SetTexLodBias(float bias) {
  texLodBias = bias;
}

void CWorld::SetTexAnisotropy(UINT anisotropy) {
  texMaxAnisotropy = anisotropy;
  texMaxAnisotropyLog2 = 0;
  for (UINT i = anisotropy >> 1; i; i >>= 1) {
    ++texMaxAnisotropyLog2;
  }
}

bool CWorld::SetLodDist(float dist) {
  if (dist < 50.0f || dist > 250.0f) {
    return false;
  }

  lodDist = dist;
  return true;
}

bool CWorld::SetTextureLodDist(float dist) {
  if (dist < 80.0f || dist > 777.0f) {
    return false;
  }

  textureLodDist = dist;
  return true;
}

void CWorld::CalcFPS() {
  profTimes[profIdx] = tickTimeSec;
  if (++profIdx == 30) {
    profIdx = 0;
  }
}

void CWorld::PrepareAreaOfInterest(const NTempest::C3Vector &position, const NTempest::C3Vector &target) {
  float mx = -(position.y - 17066.666f);
  float my = -(position.x - 17066.666f);

  int cy = Fast_ftol(OO_COORD_TO_CHUNK * my);
  int cx = Fast_ftol(OO_COORD_TO_CHUNK * mx);

  chunkRectHi.minx = cx - chunkAoiSize.x;
  chunkRectHi.miny = cy - chunkAoiSize.y;
  chunkRectHi.maxx = cx + chunkAoiSize.x;
  chunkRectHi.maxy = cy + chunkAoiSize.y;

  FATALASSERT(chunkRectHi.maxx > 0);
  FATALASSERT(chunkRectHi.minx <= (64*16));
  FATALASSERT(chunkRectHi.maxy > 0);
  FATALASSERT(chunkRectHi.miny <= (64*16));

  if (chunkRectHi.minx < 0) {
    chunkRectHi.minx = 0;
  }
  if (chunkRectHi.maxx >= 64 * 16) {
    chunkRectHi.maxx = 64 * 16 - 1;
  }
  if (chunkRectHi.miny < 0) {
    chunkRectHi.miny = 0;
  }
  if (chunkRectHi.maxy >= 64 * 16) {
    chunkRectHi.maxy = 64 * 16 - 1;
  }

  gbChunkRect.minx = chunkRectHi.minx - 1;
  gbChunkRect.maxx = chunkRectHi.maxx + 1;
  gbChunkRect.miny = chunkRectHi.miny - 1;
  gbChunkRect.maxy = chunkRectHi.maxy + 1;

  if (gbChunkRect.minx < 0) {
    gbChunkRect.minx = 0;
  }
  if (gbChunkRect.maxx >= 64 * 16) {
    gbChunkRect.maxx = 64 * 16 - 1;
  }
  if (gbChunkRect.miny < 0) {
    gbChunkRect.miny = 0;
  }
  if (gbChunkRect.maxy >= 64 * 16) {
    gbChunkRect.maxy = 64 * 16 - 1;
  }

  areaRect.minx = gbChunkRect.minx >> 4;
  areaRect.miny = gbChunkRect.miny >> 4;
  areaRect.maxx = gbChunkRect.maxx >> 4;
  areaRect.maxy = gbChunkRect.maxy >> 4;

  groupAoi.b = position - 150.0f;
  groupAoi.t = position + NTempest::C3Vector(150.0f);
  objectAoi.b = position - farClip;
  objectAoi.t = position + NTempest::C3Vector(farClip);
}

static void UpdateShadowGxTex(EGxTexCommand cmd, UINT w, UINT h, UINT d, UINT mipLevel, LPVOID userArg, UINT &texelStrideInBytes, LPCVOID &texels) {
  switch (cmd) {
    case GxTex_Lock:
      return;

    case GxTex_Latch:
      texelStrideInBytes = 4 * w;
      texels = userArg;
      return;
  }
}

void CWorld::ModelGeoProjectCallback(const NTempest::CAaBox &worldBox, NTempest::CImVector color, const NTempest::C44Matrix &basis) {
  ProjectTex2d(worldBox, color, &basis, 0.5f);
}

BOOL CWorld::ParticleProjectCallback(const NTempest::C3Segment &seg, float &z) {
  float             segT = 1.0f;
  NTempest::C4Plane facet;

  if (GetFacet(seg, segT, facet, 0x111)) {
    z = (seg.end.z - seg.start.z) * segT + seg.start.z;
    return TRUE;
  }

  return FALSE;
}

BOOL CWorld::AnimBoneProjectCallback(const NTempest::C3Segment &seg, float &z) {
  float             segT = 1.0f;
  NTempest::C4Plane facet;

  if (GetFacet(seg, segT, facet, 0x111)) {
    z = (seg.end.z - seg.start.z) * segT + seg.start.z;
    return TRUE;
  }

  return FALSE;
}

BOOL CWorld::ConsoleCommand_ShowDetailDoodads(LPCSTR, LPCSTR) {
  if (enables & Enable_DetailDoodads) {
    ConsoleWrite("Detail doodads disabled.", DEFAULT_COLOR);
    enables &= ~Enable_DetailDoodads;
  } else {
    ConsoleWrite("Detail doodads enabled.", DEFAULT_COLOR);
    enables |= Enable_DetailDoodads;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_ShowMapObjBSP(LPCSTR, LPCSTR) {
  if (enables & Enable_MapObjBSP) {
    ConsoleWrite("BSP render disabled.", DEFAULT_COLOR);
    enables &= ~Enable_MapObjBSP;
  } else {
    ConsoleWrite("BSP render enabled.", DEFAULT_COLOR);
    enables |= Enable_MapObjBSP;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_DebugBSP(LPCSTR, LPCSTR) {
  if (enables & Enable_DebugBSP) {
    ConsoleWrite("BSP debug disabled.", DEFAULT_COLOR);
    enables &= ~Enable_DebugBSP;
  } else {
    ConsoleWrite("BSP debug enabled.", DEFAULT_COLOR);
    enables |= Enable_DebugBSP;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_ShowTerrain(LPCSTR, LPCSTR) {
  if (enables & Enable_Chunks) {
    ConsoleWrite("Terrain disabled.", DEFAULT_COLOR);
    enables &= ~Enable_Chunks;
  } else {
    ConsoleWrite("Terrain enabled.", DEFAULT_COLOR);
    enables |= Enable_Chunks;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_ShowDoodads(LPCSTR, LPCSTR) {
  if (enables & Enable_Doodads) {
    ConsoleWrite("Terrain doodads disabled.", DEFAULT_COLOR);
    enables &= ~Enable_Doodads;
  } else {
    ConsoleWrite("Terrain doodads enabled.", DEFAULT_COLOR);
    enables |= Enable_Doodads;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_ShowAABoxes(LPCSTR, LPCSTR) {
  if (enables & Enable_AABoxes) {
    ConsoleWrite("Terrain doodads AA Box visuals disabled.", DEFAULT_COLOR);
    enables &= ~Enable_AABoxes;
  } else {
    ConsoleWrite("Terrain doodads AA Box visuals enabled.", DEFAULT_COLOR);
    enables |= Enable_AABoxes;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_ShowCollision(LPCSTR, LPCSTR) {
  if (enables & Enable_Collision) {
    ConsoleWrite("Terrain doodads collision visuals disabled.", DEFAULT_COLOR);
    enables &= ~Enable_Collision;
  } else {
    ConsoleWrite("Terrain doodads collision visuals enabled.", DEFAULT_COLOR);
    enables |= Enable_Collision;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_MaxLOD(LPCSTR, LPCSTR arguments) {
  UINT maxLod;

  sscanf(arguments, "%d", &maxLod);
  if (maxLod > 3) {
    maxLod = 3;
  } else if (maxLod < 2) {
    maxLod = 2;
  }

  lodMax = maxLod;
  return TRUE;
}

BOOL CWorld::ConsoleCommand_ShowCull(LPCSTR, LPCSTR) {
  if (enables & Enable_Culling) {
    ConsoleWrite("Terrain culling disabled.", DEFAULT_COLOR);
    enables &= ~Enable_Culling;
  } else {
    ConsoleWrite("Terrain culling enabled.", DEFAULT_COLOR);
    enables |= Enable_Culling;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_SetShadow(LPCSTR, LPCSTR arguments) {
  float               color[4];
  NTempest::CImVector argb;

  sscanf(arguments, "%f %f %f %f", &color[0], &color[1], &color[2], &color[3]);

  for (int component = 0; component < 4; ++component) {
    if (color[component] < 0.0f || color[component] > 1.0f) {
      goto shadowColorRangeInvalid;
    }
  }

  argb.Set(
      (BYTE)(color[0] * 255.0f), (BYTE)(color[1] * 255.0f), (BYTE)(color[2] * 255.0f),
      (BYTE)(color[3] * 255.0f)
  );
  SetShadowColor(argb);
  return TRUE;

shadowColorRangeInvalid:
  ConsoleWrite("Color values must be in range (0.0,1.0).", DEFAULT_COLOR);
  return FALSE;
}

BOOL CWorld::ConsoleCommand_ShowMapObjLight(LPCSTR, LPCSTR) {
  if (enables & Enable_MapObjLight) {
    ConsoleWrite("MapObj lighting disabled.", DEFAULT_COLOR);
    enables &= ~Enable_MapObjLight;
  } else {
    ConsoleWrite("MapObj lighting enabled.", DEFAULT_COLOR);
    enables |= Enable_MapObjLight;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_MapObjLightMode(LPCSTR, LPCSTR) {
  if (enables & Enable_VertexLight) {
    ConsoleWrite("MapObj lightmaps enabled.", DEFAULT_COLOR);
    enables &= ~Enable_VertexLight;
  } else {
    ConsoleWrite("MapObj vertex light enabled.", DEFAULT_COLOR);
    enables |= Enable_VertexLight;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_ShowMapObjTex(LPCSTR, LPCSTR) {
  if (enables & Enable_MapObjTex) {
    ConsoleWrite("MapObj textures disabled.", DEFAULT_COLOR);
    enables &= ~Enable_MapObjTex;
  } else {
    ConsoleWrite("MapObj textures enabled.", DEFAULT_COLOR);
    enables |= Enable_MapObjTex;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_ShowCrappyBatches(LPCSTR, LPCSTR) {
  if (enables & Enable_CrappyBatches) {
    ConsoleWrite("Crappy batches disabled.", DEFAULT_COLOR);
    enables &= ~Enable_CrappyBatches;
  } else {
    ConsoleWrite("Crappy batches enabled.", DEFAULT_COLOR);
    enables |= Enable_CrappyBatches;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_ShowMapObjs(LPCSTR, LPCSTR) {
  if (enables & Enable_MapObjs) {
    ConsoleWrite("Map objects disabled.", DEFAULT_COLOR);
    enables &= ~Enable_MapObjs;
  } else {
    ConsoleWrite("Map objects enabled.", DEFAULT_COLOR);
    enables |= Enable_MapObjs;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_ShowPortals(LPCSTR, LPCSTR) {
  if (enables & Enable_Portals) {
    ConsoleWrite("Portal display disabled.", DEFAULT_COLOR);
    enables &= ~Enable_Portals;
  } else {
    ConsoleWrite("Portal display enabled.", DEFAULT_COLOR);
    enables |= Enable_Portals;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_PortalVis(LPCSTR, LPCSTR) {
  if (enables & Enable_PortalVis) {
    ConsoleWrite("Portal vis disabled.", DEFAULT_COLOR);
    enables &= ~Enable_PortalVis;
  } else {
    ConsoleWrite("Portal vis enabled.", DEFAULT_COLOR);
    enables |= Enable_PortalVis;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_WaterShow(LPCSTR, LPCSTR) {
  if (enables & Enable_Water) {
    ConsoleWrite("Water disabled", DEFAULT_COLOR);
    enables &= ~Enable_Water;
  } else {
    ConsoleWrite("Water enabled", DEFAULT_COLOR);
    enables |= Enable_Water;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_WaterMaxLOD(LPCSTR, LPCSTR arguments) {
  sscanf(arguments, "%d", &CMapArea::ccWaterMaxLOD);
  if (CMapArea::ccWaterMaxLOD > 4) {
    CMapArea::ccWaterMaxLOD = 4;
    return TRUE;
  }
  if (CMapArea::ccWaterMaxLOD < 0) {
    CMapArea::ccWaterMaxLOD = 0;
  }
  return TRUE;
}

BOOL CWorld::ConsoleCommand_WaterWaves(LPCSTR, LPCSTR arguments) {
  sscanf(arguments, "%d", &CMapArea::ccWaterWaves);
  return TRUE;
}

BOOL CWorld::ConsoleCommand_WaterSpecular(LPCSTR, LPCSTR arguments) {
  sscanf(arguments, "%d", &CMapArea::ccWaterSpecular);
  return TRUE;
}

BOOL CWorld::ConsoleCommand_WaterRipples(LPCSTR, LPCSTR arguments) {
  sscanf(arguments, "%d", &CMapArea::ccWaterRipples);
  return TRUE;
}

BOOL CWorld::ConsoleCommand_WaterParticulates(LPCSTR, LPCSTR) {
  if (enables & Enable_Particulates) {
    ConsoleWrite("Particulates disabled", DEFAULT_COLOR);
    enables &= ~Enable_Particulates;
  } else {
    ConsoleWrite("Particulates enabled", DEFAULT_COLOR);
    enables |= Enable_Particulates;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_Proj(LPCSTR, LPCSTR) {
  GxMasterEnableSet(GxMasterEnable_NormalProjection, !GxMasterEnable(GxMasterEnable_NormalProjection));
  return TRUE;
}

BOOL CWorld::ConsoleCommand_ShowTris(LPCSTR, LPCSTR) {
  if (Enable_ShowTris & enables) {
    enables &= ~Enable_ShowTris;
  } else {
    enables |= Enable_ShowTris;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_ShowNormals(LPCSTR, LPCSTR) {
  if (Enable_ShowNormals & enables) {
    enables &= ~Enable_ShowNormals;
  } else {
    enables |= Enable_ShowNormals;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_DebugZones(LPCSTR command, LPCSTR arguments) {
  BYTE on;
  if (Enable_ZoneBounds & enables) {
    ConsoleWrite("Zone boundary visuals disabled", DEFAULT_COLOR);
    enables &= ~Enable_ZoneBounds;
    on = 0;
  } else {
    ConsoleWrite("Zone boundary visuals enabled", DEFAULT_COLOR);
    enables |= Enable_ZoneBounds;
    on = 1;
  }

  CDataStore msg;
  msg.Put(CMSG_ZONE_MAP);
  msg.Put(on);
  msg.Finalize();
  ClientServices_Send(&msg);
  return TRUE;
}

BOOL CWorld::ConsoleCommand_ShowQuery(LPCSTR, LPCSTR) {
  if (enables & Enable_ShowQuery) {
    ConsoleWrite("show query disabled.", DEFAULT_COLOR);
    enables &= ~Enable_ShowQuery;
  } else {
    ConsoleWrite("show query enabled.", DEFAULT_COLOR);
    enables |= Enable_ShowQuery;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_DetailDoodadTest(LPCSTR, LPCSTR) {
  if (detailDoodadTest) {
    ConsoleWrite("Detail doodad debug test disabled.", DEFAULT_COLOR);
    detailDoodadTest = 0;
  } else {
    ConsoleWrite("Detail doodad debug test enabled.", DEFAULT_COLOR);
    detailDoodadTest = 1;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_DetailDoodadAlpha(LPCSTR, LPCSTR arguments) {
  UINT alphaRef;

  sscanf(arguments, "%d", &alphaRef);
  if (alphaRef > 255) {
    ConsoleWrite("Alpha ref range 0 - 255.", DEFAULT_COLOR);
  } else {
    detailDoodadAlphaRef = alphaRef;
  }
  return TRUE;
}

BOOL CWorld::ConsoleCommand_GroupOnly(LPCSTR, LPCSTR) {
  if (CMapObj::maxRLevel == CMapObj::DEFAULT_RLEVEL) {
    CMapObj::maxRLevel = 0;
    ConsoleWrite("Rendering only current group", DEFAULT_COLOR);
  } else {
    CMapObj::maxRLevel = CMapObj::DEFAULT_RLEVEL;
    ConsoleWrite("Rendering all visible groups (standard)", DEFAULT_COLOR);
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_ShowShadow(LPCSTR, LPCSTR) {
  if (enables & Enable_Shadow) {
    ConsoleWrite("Terrain shadow disabled.", DEFAULT_COLOR);
    enables &= ~Enable_Shadow;
  } else {
    ConsoleWrite("Terrain shadow enabled.", DEFAULT_COLOR);
    enables |= Enable_Shadow;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_ShowLowDetail(LPCSTR, LPCSTR) {
  if (enables & Enable_LowDetail) {
    ConsoleWrite("Terrain low detail disabled.", DEFAULT_COLOR);
    enables &= ~Enable_LowDetail;
  } else {
    ConsoleWrite("Terrain low detail enabled.", DEFAULT_COLOR);
    enables |= Enable_LowDetail;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_ShowSimpleDoodads(LPCSTR, LPCSTR) {
  if (bShowSimpleDoodads) {
    ConsoleWrite("Simple doodads disabled.", DEFAULT_COLOR);
    bShowSimpleDoodads = 0;
  } else {
    ConsoleWrite("Simple doodads enabled.", DEFAULT_COLOR);
    bShowSimpleDoodads = 1;
  }

  return TRUE;
}

BOOL CWorld::ConsoleCommand_EnumTextures(LPCSTR, LPCSTR name) {
  char  buffer[256];
  char  timeStamp[256];
  HSLOG log;

  if (!*name) {
    ConsoleWrite("Must specify log file name.", DEFAULT_COLOR);
    return FALSE;
  }

  OsGetTimeStamp(timeStamp, sizeof(timeStamp));
  SStrPrintf(buffer, sizeof(buffer), "%s_%s.log", name, timeStamp);
  SLogCreate(buffer, 1, &log);
  TextureLogTextures(log);
  SLogWrite(log, "Terrain Texture in Mbytes:\t\t%.2f", (float)CMap::GetTextureUseage() / 1048576.0f);
  SLogClose(log);
  return TRUE;
}

BOOL CWorld::ConsoleCommand_EnumTextureGxCache(LPCSTR, LPCSTR name) {
  char  buffer[256];
  char  timeStamp[256];
  HSLOG log;

  if (!*name) {
    ConsoleWrite("Must specify log file name.", DEFAULT_COLOR);
    return FALSE;
  }

  OsGetTimeStamp(timeStamp, sizeof(timeStamp));
  SStrPrintf(buffer, sizeof(buffer), "%s_%s.log", name, timeStamp);
  SLogCreate(buffer, 1, &log);
  TextureLogGxCache(log);
  SLogClose(log);
  return TRUE;
}
