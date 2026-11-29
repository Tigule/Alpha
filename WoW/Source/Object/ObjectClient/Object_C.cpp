#include <Base/Base.h>
#include <Gx/Gx.h>
#include <MapDefs.h>
#include <WorldClient/World.h>
#include "Net/NetClient/NetClient.h"
#include <Frame/CSimpleTop.h>
#include "Object/ObjectClient/Unit_C.h"
#include "ObjectMgrClient/ObjectMgrClient.h"
#include "SoundInterface/SoundInterface.h"
#include "UIUtil/InputControl.h"
#include "Ui/WorldFrame.h"
#include "Ui/GameUI.h"
#include "Base/CDataStore.h"
#include "Console/ConsoleClient.h"
#include "Console/ConsoleCommand.h"
#include "DB/DBClient/DBCacheInstances.h"
#include "Object/ObjectClient/Item_C.h"
#include "Object/ObjectClient/Bag_C.h"
#include "Object/ObjectClient/Player_C.h"
#include "WowSvcs/WowSvcsClient/ClientServices.h"
#include <FrameScript/FrameScript.h>

#include "Object_C.h"

#include "AnimCompiles.h"
#include "Container_C.h"
#include "Corpse_C.h"
#include "DynamicObject_C.h"
#include "GameObject_C.h"
#include "Item_C.h"
#include "Player_C.h"
#include "Unit_C.h"

#include <Base/Handle.h>
#include <Base/Status.h>
#include <Gx/Gx.h>
#include <Model/Model.h>
#include <Model/CollisionData.h>
#include <Os/OsTime.h>
#include <Os/W32/OSSystem.h>
#include <Services/SysMessage.h>
#include <Services/Texture.h>
#include <Tempest/c44matrix.h>
#include <Tempest/caabox.h>
#include <Tempest/cimvector.h>
#include <stpl.h>
#include <storm.h>

#include "Console/ConsoleCommand.h"
#include "Console/ConsoleVar.h"
#include "ObjectMgrClient/ObjectMgrClient.h"
#include "WorldClient/World.h"
#include "UIUtil/Camera.h"
#include "Ui/GameUI.h"
#include "Ui/WorldFrame.h"
#include "DayNight.h"

static LPCSTR s_boneNames[26] = {"ArmL",          "ArmR",         "ShoulderL",     "ShoulderR",    "SpineLow",    "Waist",  "Head",
                                 "Jaw",           "IndexFingerR", "MiddleFingerR", "PinkyFingerR", "RingFingerR", "ThumbR", "IndexFingerL",
                                 "MiddleFingerL", "PinkyFingerL", "RingFingerL",   "ThumbL",       "$BTH",        "$CSR",   "$CSL",
                                 "_Breath",       "_Name",        "_NameMount",    "$CHD",         "$CCH"};

static LPCSTR s_cameraNames[2] = {"Portrait", "Paperdoll"};
static CVar    *s_objectSelectionCircle;
static CVar    *s_debugTargetPath;
static CGxTex  *s_fadeTex;
static HTEXTURE s_selectionTexture;

static const float  Gx_MaxTexAspect = 8.0f;
static LPCSTR const ITEM_GROUNDMODEL_DIRPREFIX = "Item\\GroundObjects";

static UINT GenerateAnimFlags(UINT objectFlags) {
  UINT animFlags = 0;

  if (objectFlags & 2) {
    animFlags = 1;
  }
  if (objectFlags & 4) {
    animFlags |= 2;
  }
  if (objectFlags & 8) {
    animFlags |= 4;
  }

  return animFlags;
}

static void s_BlobFadeTex(EGxTexCommand cmd, UINT w, UINT h, UINT d, UINT mipLevel, LPVOID userArg, UINT &texelStrideInBytes, LPCVOID &texels) {
  static TSGrowableArray<NTempest::CImVector> s_texels;

  switch (cmd) {
    case GxTex_Lock:
      s_texels.SetCount(w * h);
      break;

    case GxTex_Latch: {
      if (mipLevel) {
        break;
      }

      texelStrideInBytes = w * sizeof(NTempest::CImVector);
      texels = s_texels.Ptr();

      for (UINT row = 0; row < h; ++row) {
        NTempest::CImVector *tex = s_texels.Ptr() + row * w;

        for (UINT column = 0; column < w; ++column) {
          float position = (float)column / (float)(w - 1) * 12.0f;
          float alpha;

          if (position < 2.0f) {
            alpha = position * 0.5f;
          } else if (position < 10.0f) {
            alpha = 1.0f;
          } else {
            alpha = (12.0f - position) * 0.5f;
            if (alpha <= 0.0f) {
              alpha = 0.0f;
            }
          }

          tex[column].Set((BYTE)(alpha * 255.0f), 255, 255, 255);
        }
      }
      break;
    }

    case GxTex_Unlock:
      s_texels.Clear();
      break;
  }
}

static void s_BlobFadeTex(EGxTexCommand cmd, UINT w, UINT h, UINT d, UINT mipLevel, LPVOID userArg, UINT &texelStrideInBytes, LPCVOID &texels);

inline BYTE IsA(OBJECT_TYPE type, OBJECT_TYPE_ID id) {
  return ((UINT)type >> id) & 1;
}

HMODEL ObjectModelCreate(LPCSTR filename, OBJECT_TYPE objectType, UINT mdlCreateFlags) {
  VALIDATE2(filename);

  CStatus      status;
  CModelCreate createData;

  createData.flags = mdlCreateFlags | 0x202A;
  if (CWorld::GetEnables() & CWorld::Enable_Anisotropic) {
    createData.flags |= (CWorld::GetTexMaxAnisotropyLog2() << 17) | 0x10000;
  } else if (CWorld::GetEnables() & CWorld::Enable_Trilinear) {
    createData.flags |= 0x1000;
  }

  if (IsA(objectType, ID_GAMEOBJECT)) {
    createData.sequenceNames = &g_animationNames[FIRST_GAMEOBJECTANIMATION];
    createData.numSequences = NUM_GAMEOBJECTANIMATIONS;
  } else if (IsA(objectType, ID_DYNAMICOBJECT)) {
    createData.sequenceNames = &g_animationNames[FIRST_EFFECTANIMATION];
    createData.numSequences = NUM_EFFECTANIMATIONS;
  } else {
    createData.flags |= 0x44;
    createData.boneNames = s_boneNames;
    createData.numBones = 26;
    createData.sequenceNames = g_animationNames;
    createData.numSequences = NUM_OBJECTANIMATIONS;
    createData.cameraNames = s_cameraNames;
    createData.numCameras = 2;
  }

  HMODEL model = ModelCreate(filename, &createData, &status);
  FATALASSERT(model);
  SysMsgAdd(status, 0x10);
  return model;
}

void CGObject_C::SetTypeID(OBJECT_TYPE_ID typeID) {
  switch (typeID) {
    case ID_OBJECT:
      m_obj->m_type = HIER_TYPE_OBJECT;
      break;
    case ID_ITEM:
      m_obj->m_type = HIER_TYPE_ITEM;
      break;
    case ID_CONTAINER:
      m_obj->m_type = HIER_TYPE_CONTAINER;
      break;
    case ID_UNIT:
      m_obj->m_type = HIER_TYPE_UNIT;
      break;
    case ID_PLAYER:
      m_obj->m_type = HIER_TYPE_PLAYER;
      break;
    case ID_GAMEOBJECT:
      m_obj->m_type = HIER_TYPE_GAMEOBJECT;
      break;
    case ID_DYNAMICOBJECT:
      m_obj->m_type = HIER_TYPE_DYNAMICOBJECT;
      break;
    case ID_CORPSE:
      m_obj->m_type = HIER_TYPE_CORPSE;
      break;
    default:
      FATALASSERT(0);
      break;
  }
}

BOOL CGObject_C::ObjectModelSetSequence(HMODEL model, UINT sequence, UINT flags, LPCSTR modelName) {
  if (sequence > NUM_OBJECTANIMATIONS) {
    SysMsgPrintf(SYSMSG_ERROR, 8, "BADOBJECTANIMMODEL|%d|%s", sequence, modelName);
    return FALSE;
  }

  if (!(m_flags & 1)) {
    flags |= 8;
  }

  int result;
  if (flags & 1) {
    result = ModelSetSequence(model, sequence, GenerateAnimFlags(flags));
  } else {
    result = ModelSetRandomSequenceFidget(model, sequence, GenerateAnimFlags(flags));
  }
  if (result) {
    return TRUE;
  }

  switch (SErrGetLastError()) {
    case 1:
      ReportMissingAnimation(sequence, modelName);
      break;
    case 3:
      ReportNoAnimation(modelName);
      break;
  }
  return FALSE;
}

BOOL CGObject_C::ObjectModelSetBoneSequence(HMODEL model, UINT sequence, UINT objectID, UINT flags) {
  if (sequence > 135) {
    SysMsgPrintf(SYSMSG_ERROR, 8, "BADOBJECTANIM|%d", sequence);
    return FALSE;
  }

  if (!(m_flags & 1)) {
    flags |= 8;
  }

  int result;
  if (flags & 1) {
    result = ModelSetSequence(model, sequence, objectID, GenerateAnimFlags(flags));
  } else {
    result = ModelSetRandomSequenceFidget(model, sequence, objectID, GenerateAnimFlags(flags));
  }

  if (result) {
    return TRUE;
  }

  switch (SErrGetLastError()) {
    case 1:
      ReportMissingAnimation(sequence, 0);
      break;
    case 2:
      ReportMissingBone(objectID, 0);
      break;
    case 3:
      ReportNoAnimation(0);
      break;
  }

  return FALSE;
}

BOOL CGObject_C::InitModelFileName(char *modelFileName, UINT size) {
  FATALASSERT(modelFileName);

  LPCSTR name = NULL;
  switch (GetType()) {
    case HIER_TYPE_ITEM:
      name = ((CGItem_C *)this)->CGItem_C::GetModelFileName();
      if (name) {
        SStrPrintf(modelFileName, size, "%s\\%s", ITEM_GROUNDMODEL_DIRPREFIX, name);
      }
      return modelFileName[0] != 0;

    case HIER_TYPE_CONTAINER:
      name = ((CGItem_C *)this)->CGItem_C::GetModelFileName();
      if (name) {
        SStrPrintf(modelFileName, size, "%s\\%s", ITEM_GROUNDMODEL_DIRPREFIX, name);
      }
      return modelFileName[0] != 0;

    case HIER_TYPE_UNIT:
      name = ((CGUnit_C *)this)->CGUnit_C::GetModelFileName();
      break;

    case HIER_TYPE_PLAYER:
      name = ((CGPlayer_C *)this)->CGPlayer_C::GetModelFileName();
      break;

    case HIER_TYPE_GAMEOBJECT:
      name = ((CGGameObject_C *)this)->CGGameObject_C::GetModelFileName();
      break;

    case HIER_TYPE_DYNAMICOBJECT:
      name = ((CGDynamicObject_C *)this)->CGDynamicObject_C::GetModelFileName();
      if (name) {
        SStrPrintf(modelFileName, size, "%s", name);
      }
      return modelFileName[0] != 0;

    case HIER_TYPE_CORPSE:
      name = ((CGCorpse_C *)this)->CGCorpse_C::GetModelFileName();
      break;
  }

  if (name) {
    SStrCopy(modelFileName, name, size);
  } else {
    modelFileName[0] = 0;
  }
  return modelFileName[0] != 0;
}

void CGObject_C::SetStorage(DWORD *storage) {
  m_data = storage;
  m_obj = (CGObjectData *)storage;
}

CGObject_C::CGObject_C(DWORD *storage, DWORD, CClientObjCreate *)
    : CGObject(storage),
      m_renderScale(1.0f),
      m_highlightTypes(0),
      m_objectHeight(1.0f),
      m_worldObject(0),
      m_flags(0),
      m_fadeStartTime(0),
      m_fadeDuration(0),
      m_alpha(0),
      m_startAlpha(0),
      m_endAlpha(0),
      m_maxAlpha(255) {
  char modelFileName[MAX_PATH] = "";
  if (!InitModelFileName(modelFileName, sizeof(modelFileName))) {
    m_model = NULL;
    return;
  }

  UINT createFlags = 0;
  switch (GetType()) {
    case HIER_TYPE_UNIT:
      createFlags = 0x200;
    case HIER_TYPE_PLAYER:
      createFlags |= 0x100800;
      break;
    case HIER_TYPE_GAMEOBJECT:
      break;
    default:
      createFlags = 0x200;
      break;
  }

  m_model = ObjectModelCreate(modelFileName, GetType(), createFlags);
  ObjectModelSetSequence(m_model, 0, 0, modelFileName);
}

void CGObject_C::PostInit(const CClientObjCreate &init) {
  m_flags |= 8;
  m_renderScale = 1.0f;
  DoFade(255, ShouldFadeIn() ? 2000 : 0);
}

CGObject_C::~CGObject_C() {
  RemoveWorldObject();
  if (m_model) {
    HandleClose(m_model);
  }
}

void CGObject_C::AddWorldObject() {
  if (ClntObjMgrGetPlayerType()) {
    return;
  }

  if (m_worldObject) {
    SysMsgPrintf(SYSMSG_WARNING, 2, "OBJECTALREADYACTIVE|0x%016I64X", GetGUID());
    return;
  }

  UINT flags = 0;
  if (IsA(ID_GAMEOBJECT)) {
    flags = 3;
  }
  if (IsA(ID_DYNAMICOBJECT)) {
    flags |= 2;
  }

  m_worldObject = CWorld::AddObject(GetGUID(), 0, m_model, flags);
  UpdateWorldObject();

  if (m_model) {
    ModelSetLightSelectCallback(m_model, CWorld::SelectLight, (LPVOID)m_worldObject, 1);
  }
}

void CGObject_C::UpdateWorldObject() {
  if (ClntObjMgrGetPlayerType() || !m_worldObject) {
    return;
  }

  NTempest::CAaBox extents;
  if (m_model) {
    ModelGetExtents(m_model, &extents);
  }

  NTempest::C44Matrix tempMat;
  tempMat.Translate(GetPosition());

  float facing;
  if (IsA(ID_UNIT)) {
    facing = ((CGUnit_C *)this)->GetDisplayFacing();
  } else {
    facing = GetFacing();
  }

  tempMat.Rotate(facing, NTempest::C3Vector(0.0f, 0.0f, 1.0f), true);
  tempMat.Scale(GetScale());
  CWorld::UpdateObject(m_worldObject, tempMat, extents);
}

void CGObject_C::RemoveWorldObject() {
  if (ClntObjMgrGetPlayerType()) {
    return;
  }

  if (m_worldObject) {
    CWorld::RemoveObject(m_worldObject);
    m_worldObject = 0;

    if (m_model) {
      ModelSetLightSelectCallback(m_model, CWorld::SelectLight, 0, 1);
    }
  }
}

BOOL CGObject_C::SetBlock(UINT i, DWORD data) {
  switch (GetType()) {
    case HIER_TYPE_OBJECT:
      FATALASSERT(i < CGObject::TotalFields());
      break;
    case HIER_TYPE_ITEM:
      FATALASSERT(i < CGItem::TotalFields());
      break;
    case HIER_TYPE_CONTAINER:
      FATALASSERT(i < CGContainer::TotalFields());
      break;
    case HIER_TYPE_UNIT:
      FATALASSERT(i < CGUnit::TotalFields());
      break;
    case HIER_TYPE_PLAYER:
      FATALASSERT(i < CGPlayer::TotalFields());
      break;
    case HIER_TYPE_GAMEOBJECT:
      FATALASSERT(i < CGGameObject::TotalFields());
      break;
    case HIER_TYPE_DYNAMICOBJECT:
      FATALASSERT(i < CGDynamicObject::TotalFields());
      break;
    case HIER_TYPE_CORPSE:
      FATALASSERT(i < CGCorpse::TotalFields());
      break;
    default:
      break;
  }

  m_data[i] = data;
  return TRUE;
}

void CGObject_C::SetData(LPCVOID data, UINT bytes) {
  FATALASSERT(bytes <= sizeof(*m_obj));
  memcpy(m_obj, data, bytes);
}

UINT CGObject_C::OffsetOf(OBJECT_TYPE_ID type) {
  FATALASSERT(type == ID_OBJECT);
  return 0;
}

void CGObject_C::ReportMissingAnimation(UINT sequence, LPCSTR modelName) const {
  if (!modelName) {
    modelName = GetModelFileName();
  }
  if (!modelName) {
    modelName = "<unknown model>";
  }

  SysMsgPrintf(SYSMSG_WARNING, 8, "MODELMISSINGANIM|%s|%s|%d", modelName, g_animationNames[sequence], sequence);
}

void CGObject_C::ReportMissingAnimObj(LPCSTR message, UINT objectID, LPCSTR modelName) const {
  if (!modelName) {
    modelName = GetModelFileName();
  }
  if (!modelName) {
    modelName = "<unknown model>";
  }

  SysMsgPrintf(SYSMSG_WARNING, 8, "%s|%s|%s|%d", message, modelName, s_boneNames[objectID], objectID);
}

void CGObject_C::ReportMissingEventObject(UINT objectID, LPCSTR modelName) const {
  ReportMissingAnimObj("MODELMISSINGEVENTOBJ", objectID, modelName);
}

void CGObject_C::ReportMissingAttachment(UINT objectID, LPCSTR modelName) const {
  ReportMissingAnimObj("MODELMISSINGCONNECTION", objectID, modelName);
}

void CGObject_C::ReportMissingBone(UINT objectID, LPCSTR modelName) const {
  ReportMissingAnimObj("MODELMISSINGBONE", objectID, modelName);
}

void CGObject_C::ReportNoAnimation(LPCSTR modelName) {
  if (!modelName) {
    modelName = GetModelFileName();
  }
  if (!modelName) {
    modelName = "<unknown model>";
  }

  SysMsgPrintf(SYSMSG_ERROR, 8, "BADOBJECTNOANIM|%s", modelName);
}

ANIMENUMERATION Object_C_GetAnimIndex(LPCSTR animName) {
  if (!animName || !*animName) {
    return INVALID_ANIMATION;
  }
  for (UINT i = 0; i < FIRST_ITEMANIMATION + NUM_ITEMANIMATIONS; ++i) {
    if (!SStrCmp(animName, g_animationNames[i], 0x7FFFFFFF)) {
      return (ANIMENUMERATION)i;
    }
  }
  return INVALID_ANIMATION;
}

void CGObject_C::HideHighlightType(HIGHLIGHTTYPE type) {
  FATALASSERT(type < NUM_HIGHLIGHTTYPES);

  m_highlightTypes &= ~(1 << type);
  if (!m_highlightTypes) {
    ModelSetEmissiveColor(m_model, NTempest::CImVector(0ul), 1);
  }
}

void CGObject_C::ShowHighlightType(HIGHLIGHTTYPE type) {
  FATALASSERT(type < NUM_HIGHLIGHTTYPES);

  m_highlightTypes |= 1 << type;
  ModelSetEmissiveColor(m_model, NTempest::CImVector(*(DWORD *)&DayNightGetInfo()->lightInfo.ambColor), 1);
}

void CGObject_C::SetAnimated(int animated) {
  if (animated) {
    m_flags |= 1;
  } else {
    m_flags &= ~1U;
  }
}

void CGObject_C::Disable(int shutdown) {
  m_highlightTypes = 0;
  SetAnimated(0);
  m_flags |= 2;
  m_endAlpha = 0;
  m_alpha = 0;
}

void CGObject_C::Reenable() {
  m_flags = (m_flags & ~2U) | 4U;
  DoFade(255, ShouldFadeIn() ? 2000 : 0);
}

BOOL CGObject_C::ShouldRender(DWORD worldStatus) {
  if (!(worldStatus & 1)) {
    ModelProcessEvents(GetObjectModel(), GetPosition(), GetFacing(), NTempest::C3Vector(0.0f, 0.0f, 1.0f), 1.0f);
    m_flags &= ~0x10U;
    return FALSE;
  }

  m_flags |= 0x10;
  return TRUE;
}

void CGObject_C::ObjectSetNotRendering() {
  m_flags &= ~0x10U;
}

void CGObject_C::SetObjectModel(HMODEL model) {
  RemoveWorldObject();
  m_model = model;
  if (model) {
    AddWorldObject();
    m_flags &= ~0x20u;
  }
}

int CGObject_C::AddAttachment(HMODEL parent, UINT parentIndex, HMODEL child, float scale) {
  FATALASSERT(m_model);

  int result = ModelAddLink(parent, parentIndex, child, scale);
  if (!result) {
    return result;
  }

  m_flags &= ~0x40;
  return 1;
}

void CGObject_C::Initialize() {
  s_objectSelectionCircle = CVar::Register("ObjectSelectionCircle", 0, 0, "1", 0, DEBUG, false, 0);
  s_debugTargetPath = CVar::Register("DebugTargetPath", 0, 0, "0", 0, DEBUG, false, 0);

  if (s_fadeTex)
    GxTexDestroy(s_fadeTex);

  static const UINT FADETEX_WIDTH = Gx_MaxTexAspect * 8.0f;
  static const UINT FADETEX_HEIGHT = 8;
  GxTexCreate(FADETEX_WIDTH, FADETEX_HEIGHT, GxTex_Argb8888, CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), 0, s_BlobFadeTex, s_fadeTex);

  if (s_selectionTexture) {
    HandleClose(s_selectionTexture);
  }

  CStatus status;
  s_selectionTexture = TextureCreate("Textures\\UnitSelectTexture.blp", CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 0);
}

void CGObject_C::Shutdown() {
  if (s_fadeTex) {
    GxTexDestroy(s_fadeTex);
  }
  s_fadeTex = NULL;

  if (s_selectionTexture) {
    HandleClose(s_selectionTexture);
  }
  s_selectionTexture = NULL;
}

void CGObject_C::PreAnimate(CGWorldFrame *worldFrame) {
  const DWORDLONG lockedGUID = CGGameUI::GetLockedTarget();
  if (GetGUID() == lockedGUID && GetGUID() != ClntObjMgrGetActivePlayer() && s_objectSelectionCircle->GetInt()) {
    RenderTargetSelection();
  }

  if (s_debugTargetPath->GetInt()) {
    const DWORDLONG guid = GetGUID();
    const DWORDLONG activePlayer = ClntObjMgrGetActivePlayer();

    if (guid == lockedGUID) {
      ((CGUnit_C *)this)->RenderDebugPathing();
    } else if (guid == activePlayer) {
      CGUnit_C *unit = (CGUnit_C *)this;

      if (!unit->IsClientControlled()) {
        unit->RenderDebugPathing();
      }
    }
  }

  BYTE alpha;
  if (!m_fadeStartTime) {
    alpha = m_endAlpha;
  } else {
    int elapsed = OsGetAsyncTimeMs() - m_fadeStartTime;
    if (elapsed > (int)m_fadeDuration) {
      m_fadeStartTime = 0;
      alpha = m_endAlpha;
    } else {
      if (elapsed < 0) {
        elapsed = 0;
      }
      float amount = (float)m_startAlpha + (float)elapsed / (float)m_fadeDuration *
                                                            ((float)m_endAlpha - (float)m_startAlpha);
      amount = NTempest::CMath::clamp_(amount * (1.0f / 255.0f), 0.0f, 1.0f);
      alpha = NTempest::CMath::ftol_0_256_(amount * 255.0f);
    }
  }

  if (alpha > m_maxAlpha) {
    alpha = m_maxAlpha;
  }
  if (alpha != m_alpha) {
    ModelSetVertexAlpha(m_model, alpha, 1);
    m_alpha = alpha;
  }

  UpdateRenderFacing();
}

void CGObject_C::Animate() {
  if (ClntObjMgrGetPlayerType()) {
    return;
  }

  NTempest::C34Matrix worldMatrix;
  GetWorldMatrix(&worldMatrix);

  NTempest::C34Matrix camRelativeMatrix = worldMatrix;
  NTempest::C3Vector &cameraPosition = CGWorldFrame::GetActiveCamera()->Position();
  camRelativeMatrix.d0 -= cameraPosition.x;
  camRelativeMatrix.d1 -= cameraPosition.y;
  camRelativeMatrix.d2 -= cameraPosition.z;
  Animate(camRelativeMatrix);
}

inline NTempest::C3Vector CGCamera::Target() const {
  return m_position + Forward();
}

void CGObject_C::Animate(const NTempest::C34Matrix &camRelativeMatrix) {
  HMODEL model = m_model;
  FATALASSERT(model);

  CGCamera *camera = CGWorldFrame::GetActiveCamera();
  ModelAnimate(
      model, camRelativeMatrix, GetScale() * GetRenderScale(), camera->Position(), camera->Target() - camera->Position()
  );
}

BOOL CGObject_C::IsObjectModelLoaded() const {
  return m_flags & 0x20;
}

int CGObject_C::AreAttachmentsLoaded() const {
  return m_flags & 0x40;
}

BOOL CGObject_C::UpdateAttachmentLoadStatus() {
  if ((m_flags & 0x40) || !m_model || !ModelIsLoaded(m_model, 1)) {
    return FALSE;
  }

  m_flags |= 0x40;
  return TRUE;
}

BOOL CGObject_C::UpdateModelLoadStatus() {
  if ((m_flags & 0x20) || !m_model || !ModelIsLoaded(m_model, 0)) {
    return FALSE;
  }

  m_flags |= 0x20;
  UpdateObjectHeight(m_model);
  UpdateWorldObject();
  return TRUE;
}

void CGObject_C::GetWorldMatrix(NTempest::C34Matrix *worldMatrix) const {
  HMODEL model = GetObjectModel();
  float  scale = m_renderScale;
  ModelGetStandingMatrix(model, GetPosition(), GetGroundNormal(), GetRenderFacing(), GetScale() * scale, worldMatrix);
}

void CGObject_C::UpdateObjectHeight(HMODEL model) {
  NTempest::CAaBox extents;
  ModelGetExtents(model, &extents);
  m_objectHeight = extents.t.z - extents.b.z;
}

void CGObject_C::SetCircleRenderStates() const {
  if (!s_selectionTexture || !s_fadeTex) {
    return;
  }

  GxRsSet(GxRs_Blend, 3);
  GxRsSet(GxRs_Culling, 0);
  GxRsSet(GxRs_Lighting, 0);
  GxRsSet(GxRs_DepthWrite, 0);
  GxRsSet(GxRs_Texture0, TextureGetGxTex(s_selectionTexture, 1, 0));
  GxRsSet(GxRs_Texture1, s_fadeTex);
}

void CGObject_C::PostReenable() {
  m_flags &= ~4U;
}

BOOL CGObject_C::IsPostInited() const {
  return m_flags & 8;
}

LPCSTR g_animationNames[] = {
    "Stand",
    "Death",
    "Spell",
    "Stop",
    "Walk",
    "Run",
    "Dead",
    "Rise",
    "StandWound",
    "CombatWound",
    "CombatCritical",
    "ShuffleLeft",
    "ShuffleRight",
    "Walkbackwards",
    "Stun",
    "HandsClosed",
    "AttackUnarmed",
    "Attack1H",
    "Attack2H",
    "Attack2HL",
    "ParryUnarmed",
    "Parry1H",
    "Parry2H",
    "Parry2HL",
    "ShieldBlock",
    "ReadyUnarmed",
    "Ready1H",
    "Ready2H",
    "Ready2HL",
    "ReadyBow",
    "Dodge",
    "SpellPrecast",
    "SpellCast",
    "SpellCastArea",
    "NPCWelcome",
    "NPCGoodbye",
    "Block",
    "JumpStart",
    "Jump",
    "JumpEnd",
    "Fall",
    "SwimIdle",
    "Swim",
    "SwimLeft",
    "SwimRight",
    "SwimBackwards",
    "AttackBow",
    "FireBow",
    "ReadyRifle",
    "AttackRifle",
    "Loot",
    "ReadySpellDirected",
    "ReadySpellOmni",
    "SpellCastDirected",
    "SpellCastOmni",
    "BattleRoar",
    "ReadyAbility",
    "Special1H",
    "Special2H",
    "ShieldBash",
    "EmoteTalk",
    "EmoteEat",
    "EmoteWork",
    "EmoteUseStanding",
    "EmoteTalkExclamation",
    "EmoteTalkQuestion",
    "EmoteBow",
    "EmoteWave",
    "EmoteCheer",
    "EmoteDance",
    "EmoteLaugh",
    "EmoteSleep",
    "EmoteSitGround",
    "EmoteRude",
    "EmoteRoar",
    "EmoteKneel",
    "EmoteKiss",
    "EmoteCry",
    "EmoteChicken",
    "EmoteBeg",
    "EmoteApplaud",
    "EmoteShout",
    "EmoteFlex",
    "EmoteShy",
    "EmotePoint",
    "Attack1HPierce",
    "Attack2HLoosePierce",
    "AttackOff",
    "AttackOffPierce",
    "Sheath",
    "HipSheath",
    "Mount",
    "RunRight",
    "RunLeft",
    "MountSpecial",
    "Kick",
    "SitGroundDown",
    "SitGround",
    "SitGroundUp",
    "SleepDown",
    "Sleep",
    "SleepUp",
    "SitChairLow",
    "SitChairMed",
    "SitChairHigh",
    "LoadBow",
    "LoadRifle",
    "AttackThrown",
    "ReadyThrown",
    "HoldBow",
    "HoldRifle",
    "HoldThrown",
    "LoadThrown",
    "EmoteSalute",
    "KneelStart",
    "KneelLoop",
    "KneelEnd",
    "AttackUnarmedOff",
    "SpecialUnarmed",
    "StealthWalk",
    "StealthStand",
    "Knockdown",
    "EatingLoop",
    "UseStandingLoop",
    "ChannelCastDirected",
    "ChannelCastOmni",
    "Whirlwind",
    "Birth",
    "UseStandingStart",
    "UseStandingEnd",
    "Howl",
    "Drown",
    "Drowned",
    "FishingCast",
    "FishingLoop",

    "Stand",
    "Closed",
    "Open",
    "Opened",
    "Close",
    "Destroy",
    "Destroyed",
    "Rebuild",
    "Custom0",
    "Custom1",
    "Custom2",
    "Custom3",

    "Stand",
    "Hold",
    "Decay",

    "Stand",
    "InFlight",
    "BowPull",
    "BowRelease"
};

int CGObject_C::ObjectIsRendering() const {
  return m_flags & 0x10;
}

BOOL CGObject_C::IsDisabled() const {
  return m_flags & 2;
}

BOOL CGObject_C::IsInReenable() const {
  return m_flags & 4;
}

void CGObject_C::DoFade(BYTE alpha, UINT fadeTimeMs) {
  if (alpha != m_endAlpha) {
    m_endAlpha = alpha;
    m_fadeStartTime = OsGetAsyncTimeMs();
    m_fadeDuration = fadeTimeMs;
    m_startAlpha = m_alpha;
  }
}

HMODEL CGObject_C::GetCharacterModel(int *mounted) const {
  if (mounted) {
    *mounted = 0;
  }

  return (HMODEL)HandleDuplicate(m_model);
}

bool Object_C_AnimHasHitEvent(int anim) {
  FATALASSERT(anim < NUM_OBJECTANIMATIONS);
  return g_seqInformation[anim].flags & 1;
}
static BOOL UpdateAllWorldObjectsCallback(DWORDLONG obj, LPVOID) {
  CGObject_C *object = ClntObjMgrObjectPtr(obj, __FILE__, __LINE__);
  if (object) {
    object->UpdateWorldObject();
  }
  return TRUE;
}

void CGObject_C::UpdateAllWorldObjects() {
  ClntObjMgrEnumVisibleObjects(UpdateAllWorldObjectsCallback, 0);
}
