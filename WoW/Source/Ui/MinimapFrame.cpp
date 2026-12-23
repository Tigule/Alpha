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

#include "MinimapFrame.h"
#include <Os/OsTime.h>

#include "Base/CDataStore.h"
#include "DayNight.h"
#include "DB/DBClient/DBCacheInstances.h"
#include "DB/DBClient/AutoCode/AreaPOIRec.h"
#include "Game/GameClient/Minimap.h"
#include "Object/ObjectClient/GameObject_C.h"
#include "Object/ObjectClient/Object_C.h"
#include "Object/ObjectClient/Player_C.h"
#include "ObjectMgrClient/ObjectMgrClient.h"
#include "Ui/ChatFrame.h"
#include "Ui/GameUI.h"
#include "Ui/PartyFrame.h"
#include "WowSvcs/WowSvcsClient/ClientServices.h"

#include <Base/Handle.h>
#include <Base/Status.h>
#include <Base/Coordinate.h>
#include <DB/WowLocale.h>
#include <Event/CMouseEvent.h>
#include <Frame/CSimpleModel.h>
#include <Frame/CSimpleRender.h>
#include <Frame/SimpleFrameRegistry.h>
#include <FrameXML/XMLTree.h>
#include <FrameScript/FrameScript.h>
#include <Services/Texture.h>
#include <Services/Camera.h>
#include <Tempest/c2vector.h>
#include <Tempest/c2ivector.h>
#include <Tempest/c3vector.h>
#include <Tempest/c44matrix.h>
#include <Tempest/caabox.h>
#include <Tempest/cimvector.h>
#include <storm.h>
#include <lauxlib.h>
#include <lua.h>

enum MINIMAP_OBJECT_TYPES {
  MINIMAP_OBJECT = 0,
  MINIMAP_MONSTER = 1,
  MINIMAP_PET = 2,
  MINIMAP_PLAYER = 3,
  MINIMAP_PARTY = 4,
  MINIMAP_NUM_TYPES = 5
};

struct POIINFO {
  UINT               icon;
  NTempest::C3Vector vertices[4];
  NTempest::C2Vector position;
  LPCSTR             string;
};

struct OBJINFO {
  WOWGUID            object;
  NTempest::C2Vector position;
};

struct MINIMAPINFO {
  CGPlayer_C        *player;
  NTempest::C3Vector currentPos;
  float              radius;
  float              layoutScale;
};

static struct {
  float blipSizeScale;
  UINT  color;
} s_miniMapTypeInfo[5] = {
    {1.0f, 0xFFFFFF00},
    {1.0f, 0xFFFF0000},
    {1.0f, 0xFF7F7FFF},
    {1.0f, 0xFF00FF00},
    {1.3f, 0xFF00FF00}
};

NTempest::C2Vector CGMinimapFrame::m_pingPosition;

static float const ICON_SIZE = 0.0125f;
static float const BLIP_SIZE = 0.00625f;
static float const ICON_HALF = ICON_SIZE * 0.5f;
static float const BLIP_HALF = BLIP_SIZE * 0.5f;
static float const POI_ARROW_RADIUS = 0.048f;
static float const MINIMAPSIDELENGTH = 0.108f;

static int      s_tooltipDisplay = 0;
static int      s_tooltipDisplayDistant = -1;
static int      s_tooltipDisplayParty = -1;
static int      s_initialized;
struct QUADINFO {
  NTempest::C2Vector m_UL;
  NTempest::C2Vector m_LR;
  NTempest::C2Vector m_conversion;

  QUADINFO(const NTempest::C2Vector &upperLeft, const NTempest::C2Vector &lowerRight, const NTempest::C2Vector &conversion)
      : m_UL(upperLeft), m_LR(lowerRight), m_conversion(conversion) {
  }
};
#define MAX_QUADDATA 1024

static const QUADINFO s_mapBoxExtents[4] = {
    QUADINFO(NTempest::C2Vector(0.0f, 0.0f), NTempest::C2Vector(0.5f, 0.5f), NTempest::C2Vector(0.0f, 0.0f)),
    QUADINFO(NTempest::C2Vector(0.5f, 0.0f), NTempest::C2Vector(1.0f, 0.5f), NTempest::C2Vector(1.0f, 0.0f)),
    QUADINFO(NTempest::C2Vector(0.5f, 0.5f), NTempest::C2Vector(1.0f, 1.0f), NTempest::C2Vector(1.0f, 1.0f)),
    QUADINFO(NTempest::C2Vector(0.0f, 0.5f), NTempest::C2Vector(0.5f, 1.0f), NTempest::C2Vector(0.0f, 1.0f))
};
static QUADDATA s_quadData[MAX_QUADDATA];

MinimapTexParams CGMinimapFrame::s_minimapTexParams;

static HTEXTURE                          s_iconTexture;
static HTEXTURE                          s_blipTexture;
static HTEXTURE                          s_minimapMaskTexture;
static TSGrowableArray<POIINFO>          s_POIInfo;
static NTempest::C2Vector                s_iconCoords[16][4];
static NTempest::C3Vector                s_iconVertices[4] = {
    NTempest::C2Vector(-ICON_HALF, -ICON_HALF), NTempest::C2Vector(ICON_HALF, -ICON_HALF),
    NTempest::C2Vector(-ICON_HALF, ICON_HALF), NTempest::C2Vector(ICON_HALF, ICON_HALF)
};
static NTempest::C3Vector s_blipVertices[4] = {
    NTempest::C2Vector(-BLIP_HALF, -BLIP_HALF), NTempest::C2Vector(BLIP_HALF, -BLIP_HALF),
    NTempest::C2Vector(-BLIP_HALF, BLIP_HALF), NTempest::C2Vector(BLIP_HALF, BLIP_HALF)
};
static TSGrowableArray<POIDIRECTIONDATA> s_POIDirectionData;
static TSGrowableArray<OBJINFO> s_miniMapObjects[5];
static PARTYMEMBERINFO          s_partyDirectionData[5];

inline NTempest::CRect &NTempest::CRect::operator-=(const NTempest::CRect &value) {
  t -= value.t;
  l -= value.l;
  b -= value.b;
  r -= value.r;
  return *this;
}

NTempest::C2Vector
CGMinimapFrame::WorldPosToMinimapFrameCoords(NTempest::C3Vector centerPoint, float radius, float x, float y, float layoutScale) {
  centerPoint.Set(x - centerPoint.x, y - centerPoint.y, 0.0f);
  centerPoint *= MINIMAPSIDELENGTH * layoutScale * 0.5f;
  centerPoint /= radius;
  return NTempest::C2Vector(MINIMAPSIDELENGTH * layoutScale * 0.5f - centerPoint.y, MINIMAPSIDELENGTH * layoutScale * 0.5f + centerPoint.x);
}

BOOL CGMinimapFrame::ObjectEnumProc(WOWGUID object, LPVOID param) {
  MINIMAPINFO *info = (MINIMAPINFO *)param;
  FATALASSERT(info);

  if (object == ClntObjMgrGetActivePlayer()) {
    return TRUE;
  }

  CGPlayer_C *player = info->player;
  CGObject_C *objectPtr = ClntObjMgrObjectPtr(object, __FILE__, __LINE__);
  if (!objectPtr) {
    return TRUE;
  }

  if ((objectPtr->GetPosition() - info->currentPos).SquaredMag() > info->radius * info->radius) {
    return TRUE;
  }

  MINIMAP_OBJECT_TYPES type;
  switch (objectPtr->GetType()) {
    case HIER_TYPE_PLAYER:
      if (CGGameUI::IsPartyMember(object)) {
        return TRUE;
      }
    case HIER_TYPE_UNIT: {
      CGUnit_C *unit = (CGUnit_C *)objectPtr;
      if (unit->GetControlGUID() == ClntObjMgrGetActivePlayer()) {
        type = MINIMAP_PET;
      } else {
        if (unit->GetHealth() <= 0) {
          return TRUE;
        }
        type = MINIMAP_MONSTER;
        if (!player->CanTrack(unit)) {
          return TRUE;
        }
      }
      break;
    }
    case HIER_TYPE_GAMEOBJECT:
      type = MINIMAP_OBJECT;
      if (!player->CanTrack((CGGameObject_C *)objectPtr)) {
        return TRUE;
      }
      break;
    default:
      return TRUE;
  }

  OBJINFO           *objectInfo = s_miniMapObjects[type].New();
  NTempest::C3Vector pos = objectPtr->GetPosition();
  NTempest::C2Vector framePos = WorldPosToMinimapFrameCoords(info->currentPos, info->radius, pos.x, pos.y, info->layoutScale);
  objectInfo->object = object;
  objectInfo->position = framePos;
  return TRUE;
}

QUADDATA::QUADDATA() : m_texture(NULL) {
}

NTempest::CRect QUADDATA::NormalizeToQuad(UINT quad, NTempest::CRect clippedRect) {
  ASSERT(quad < MAX_QUADDATA);
  clippedRect -= NTempest::CRect(s_mapBoxExtents[quad].m_UL.y, s_mapBoxExtents[quad].m_UL.x, s_mapBoxExtents[quad].m_UL.y, s_mapBoxExtents[quad].m_UL.x);
  return NTempest::CRect(2.0f * clippedRect.t, 2.0f * clippedRect.l, 2.0f * clippedRect.b, 2.0f * clippedRect.r);
}

void QUADDATA::Render(UINT quad, const NTempest::CImVector &color) const {
  ASSERT(quad < MAX_QUADDATA);

  if (!(m_flags & 1) || !m_texture) {
    return;
  }

  CGxTex *texture = TextureGetGxTex(m_texture, 0, 0);
  if (!texture) {
    return;
  }

  GxRsSet(GxRs_Texture0, texture);
  GxRsSet(GxRs_TexBlend0, GxTexBlend_Mod);
  GxRsSet(GxRs_Texture1, TextureGetGxTex(s_minimapMaskTexture, 1, 0));
  GxRsSet(GxRs_TexBlend1, GxTexBlend_Mod);

  NTempest::C3Vector normal(0.0f, 0.0f, 1.0f);
  static WORD        vertIndices[4] = {0, 1, 2, 3};
  GxPrimLockVertexPtrs(
      4, verts, sizeof(NTempest::C3Vector), &normal, 0, &color, 0, 0, 0, texCoords, sizeof(NTempest::C2Vector), maskTexCoords,
      sizeof(NTempest::C2Vector)
  );
  GxPrimDrawElements(GxPrim_TriangleStrip, 4, vertIndices);
  GxPrimUnlockVertexPtrs();
  GxRsSet(GxRs_Texture1, 0);
}

void QUADDATA::UpdateData(UINT quad, const NTempest::C2Vector centerPoint, float radius, float layoutScale) {
  ASSERT(quad < MAX_QUADDATA);
  m_flags &= ~1u;
  if (quad >= 4) {
    return;
  }

  NTempest::CRect maskBox(centerPoint.y - radius, centerPoint.x - radius, centerPoint.y + radius, centerPoint.x + radius);
  NTempest::CRect clippedRect(
      max(maskBox.t, s_mapBoxExtents[quad].m_UL.y), max(maskBox.l, s_mapBoxExtents[quad].m_UL.x), min(maskBox.b, s_mapBoxExtents[quad].m_LR.y),
      min(maskBox.r, s_mapBoxExtents[quad].m_LR.x)
  );
  if (clippedRect.b <= s_mapBoxExtents[quad].m_UL.y || clippedRect.t >= s_mapBoxExtents[quad].m_LR.y ||
      clippedRect.r <= s_mapBoxExtents[quad].m_UL.x || clippedRect.l >= s_mapBoxExtents[quad].m_LR.x) {
    return;
  }

  GenerateVertTexInfo(clippedRect, quad, centerPoint, radius, maskBox, layoutScale);
  m_flags |= 1;
}

void CGMinimapFrame::OnLayerUpdate(float elapsedSec) {
  CSimpleFrame::OnLayerUpdate(elapsedSec);

  if (m_playerArrowFrame->ModelJustLoaded() || (!m_playerArrowFrame->IsUserFlagSet(MODEL_ARROW_LOADED) && m_playerArrowFrame->IsModelLoaded())) {
    SetPlayerArrowPosition();
  }

  CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (player) {
    UpdateArrowRotation(player->GetFacing());
  }
}

BOOL CGMinimapFrame::OnLayerTrackUpdate(const CMouseEvent &evt) {
  s_tooltipDisplayDistant = -1;
  s_tooltipDisplayParty = -1;
  s_tooltipDisplay = 0;

  if (!CSimpleFrame::OnLayerTrackUpdate(evt)) {
    m_tooltip->Hide();
    return FALSE;
  }

  NTempest::CRect baseRect;
  GetRect(&baseRect);

  UINT count;
  for (count = 0; count < s_POIInfo.Count(); ++count) {
    float x = s_POIInfo[count].position.x + baseRect.l;
    float y = s_POIInfo[count].position.y + baseRect.t;

    if (x - ICON_HALF <= evt.x && x + ICON_HALF >= evt.x && y + ICON_HALF >= evt.y && y - ICON_HALF <= evt.y) {
      if (!m_tooltipText->GetText() || !s_POIInfo[count].string || SStrCmp(m_tooltipText->GetText(), s_POIInfo[count].string, 0x7FFFFFFF)) {
        m_tooltipText->SetText(s_POIInfo[count].string);
        m_tooltip->SetWidth(m_tooltipText->GetWidth() + 0.015f);
      }

      x = min(evt.x, 0.8f - m_tooltip->GetWidth() * 0.5f);
      m_tooltip->SetPoint(FRAMEPOINT_BOTTOM, CGGameUI::m_UISimpleParent, FRAMEPOINT_BOTTOMLEFT, x / m_layoutScale, evt.y / m_layoutScale, 1);
      m_tooltip->Show();
      s_tooltipDisplay = 1;
      return TRUE;
    }
  }

  for (UINT type = 0; type < 5; ++type) {
    UINT numObjects = s_miniMapObjects[type].Count();
    for (count = 0; count < numObjects; ++count) {
      NTempest::C2Vector framecoords = s_miniMapObjects[type][count].position;
      float x = framecoords.x + baseRect.l;
      float y = framecoords.y + baseRect.t;
      if (x - BLIP_HALF * s_miniMapTypeInfo[type].blipSizeScale <= evt.x && evt.x <= x + BLIP_HALF * s_miniMapTypeInfo[type].blipSizeScale &&
          y + BLIP_HALF * s_miniMapTypeInfo[type].blipSizeScale >= evt.y && y - BLIP_HALF * s_miniMapTypeInfo[type].blipSizeScale <= evt.y)
      {
        LPCSTR      string = NULL;
        CGObject_C *object = ClntObjMgrObjectPtr(s_miniMapObjects[type][count].object, __FILE__, __LINE__);
        if (object) {
          string = object->GetObjectName();
        } else {
          const NameCache *name = g_nameDBCache.GetRecord(s_miniMapObjects[type][count].object, 0, 0, 0);
          if (name) {
            string = name->m_name;
          }
        }

        if (string) {
          if (!m_tooltipText->GetText() || SStrCmp(m_tooltipText->GetText(), string, 0x7FFFFFFF)) {
            m_tooltipText->SetText(string);
            m_tooltip->SetWidth(m_tooltipText->GetWidth() + 0.015f);
          }

          x = min(evt.x, 0.8f - m_tooltip->GetWidth() * 0.5f);
          m_tooltip->SetPoint(
              FRAMEPOINT_BOTTOM, CGGameUI::m_UISimpleParent, FRAMEPOINT_BOTTOMLEFT, x / m_layoutScale, evt.y / m_layoutScale, 1
          );
          m_tooltip->Show();
          s_tooltipDisplay = 1;
          return TRUE;
        }
      }
    }
  }

  for (count = 0; count < 3; ++count) {
    if (m_rotatingArrowFrame[count]->IsVisible()) {
      NTempest::C3Vector pos = m_rotatingArrowFrame[count]->GetPosition() * GetLayoutScale();
      float              x = pos.x + baseRect.l;
      float              y = pos.y + baseRect.t;
      float              left = x;

      if (left <= evt.x && evt.x <= x + 0.015f && y + 0.001f <= evt.y && y + 0.016f >= evt.y) {
        if (!m_tooltipText->GetText() ||
            !s_POIDirectionData[count].POIName || SStrCmp(m_tooltipText->GetText(), s_POIDirectionData[count].POIName, 0x7FFFFFFF))
        {
          m_tooltipText->SetText(s_POIDirectionData[count].POIName);
          m_tooltip->SetWidth(m_tooltipText->GetWidth() + 0.015f);
        }

        x = min(evt.x, 0.8f - m_tooltip->GetWidth() * 0.5f);
        m_tooltip->SetPoint(
            FRAMEPOINT_BOTTOM, CGGameUI::m_UISimpleParent, FRAMEPOINT_BOTTOMLEFT, x / m_layoutScale, evt.y / m_layoutScale, 1
        );
        m_tooltip->Show();
        s_tooltipDisplayDistant = count;
        return TRUE;
      }
    }
  }

  for (count = 0; count < 5; ++count) {
    if (m_rotatingPartyFrame[count]->IsVisible()) {
      NTempest::C3Vector pos = m_rotatingPartyFrame[count]->GetPosition() * GetLayoutScale();
      float              x = pos.x + baseRect.l;
      float              y = pos.y + baseRect.t;
      float              left = x;

      if (left <= evt.x && evt.x <= x + 0.015f && y + 0.001f <= evt.y && y + 0.016f >= evt.y) {
        if (!m_tooltipText->GetText() ||
            !s_partyDirectionData[count].name || SStrCmp(m_tooltipText->GetText(), s_partyDirectionData[count].name, 0x7FFFFFFF))
        {
          m_tooltipText->SetText(s_partyDirectionData[count].name);
          m_tooltip->SetWidth(m_tooltipText->GetWidth() + 0.015f);
        }

        x = min(evt.x, 0.8f - m_tooltip->GetWidth() * 0.5f);
        m_tooltip->SetPoint(
            FRAMEPOINT_BOTTOM, CGGameUI::m_UISimpleParent, FRAMEPOINT_BOTTOMLEFT, x / m_layoutScale, evt.y / m_layoutScale, 1
        );
        m_tooltip->Show();
        s_tooltipDisplayParty = count;
        return TRUE;
      }
    }
  }

  m_tooltip->Hide();
  return TRUE;
}

void CGMinimapFrame::OnLayerCursorExit() {
  m_tooltip->Hide();
  s_tooltipDisplay = 0;
  s_tooltipDisplayDistant = -1;
  s_tooltipDisplayParty = -1;
}

void CGMinimapFrame::UpdateArrowRotation(float angle) {
  m_lastFacing = angle;
  m_playerArrowFrame->SetFacing(angle);
}

void QUADDATA::GenerateVertTexInfo(
    const NTempest::CRect    &rect,
    UINT                      quad,
    const NTempest::C2Vector &centerPoint,
    float                     radius,
    const NTempest::CRect    &maskBox,
    float                     layoutScale
) {
  FATALASSERT(( centerPoint.x + radius ) <= 1.0f);
  FATALASSERT(( centerPoint.y + radius ) <= 1.0f);
  FATALASSERT(centerPoint.x >= radius);
  FATALASSERT(centerPoint.y >= radius);
  FATALASSERT(rect.minx >= maskBox.minx);
  FATALASSERT(rect.maxx <= maskBox.maxx);
  FATALASSERT(rect.miny >= maskBox.miny);
  FATALASSERT(rect.maxy <= maskBox.maxy);

  NTempest::CRect maskBoxOffset(maskBox.t, maskBox.l, maskBox.t, maskBox.l);
  NTempest::CRect tempRect = rect - maskBoxOffset;

  maskTexCoords[0] = NTempest::C2Vector(tempRect.l / (radius + radius), tempRect.b / (radius + radius));
  maskTexCoords[1] = NTempest::C2Vector(tempRect.r / (radius + radius), tempRect.b / (radius + radius));
  maskTexCoords[2] = NTempest::C2Vector(tempRect.l / (radius + radius), tempRect.t / (radius + radius));
  maskTexCoords[3] = NTempest::C2Vector(tempRect.r / (radius + radius), tempRect.t / (radius + radius));

  NTempest::CRect mapTexCoords = NormalizeToQuad(quad, rect);
  texCoords[0] = NTempest::C2Vector(mapTexCoords.l, mapTexCoords.b);
  texCoords[1] = NTempest::C2Vector(mapTexCoords.r, mapTexCoords.b);
  texCoords[2] = NTempest::C2Vector(mapTexCoords.l, mapTexCoords.t);
  texCoords[3] = NTempest::C2Vector(mapTexCoords.r, mapTexCoords.t);

  tempRect = rect - maskBoxOffset;
  tempRect /= radius + radius;
  tempRect *= MINIMAPSIDELENGTH * layoutScale;
  tempRect.t = MINIMAPSIDELENGTH * layoutScale - tempRect.t;
  tempRect.b = MINIMAPSIDELENGTH * layoutScale - tempRect.b;

  verts[0] = NTempest::C3Vector(tempRect.l, tempRect.b, 0.0f);
  verts[1] = NTempest::C3Vector(tempRect.r, tempRect.b, 0.0f);
  verts[2] = NTempest::C3Vector(tempRect.l, tempRect.t, 0.0f);
  verts[3] = NTempest::C3Vector(tempRect.r, tempRect.t, 0.0f);
}

void CGMinimapFrame::UpdateGeometry(const NTempest::C2Vector &centerPoint, float radius) {
  for (UINT quad = 0; quad < MAX_QUADDATA; ++quad) {
    s_quadData[quad].UpdateData(quad, centerPoint, radius, m_layoutScale);
  }
}

void CGMinimapFrame::RenderObjectBlips(const DNInfo *dnInfo) {
  FATALASSERT(dnInfo);

  NTempest::C3Vector              verts[4];
  static NTempest::C3Vector       normal(0.0f, 0.0f, 1.0f);
  static const NTempest::C2Vector texCoords[4] = {
      NTempest::C2Vector(0.0f, 1.0f), NTempest::C2Vector(1.0f, 1.0f), NTempest::C2Vector(0.0f, 0.0f), NTempest::C2Vector(1.0f, 0.0f)
  };
  static const WORD vertIndices[4] = {0, 2, 1, 3};

  for (UINT type = 0; type < 5; ++type) {
    UINT count = s_miniMapObjects[type].Count();
    if (count && s_blipTexture) {
      GxRsSet(GxRs_Texture0, TextureGetGxTex(s_blipTexture, 1, 0));
      NTempest::CImVector white(0xFFFFFFFF);

      for (UINT index = 0; index < count; ++index) {
        NTempest::C2Vector framecoords = s_miniMapObjects[type][index].position;
        for (UINT vertex = 0; vertex < 4; ++vertex) {
          verts[vertex] = NTempest::C3Vector(framecoords.x, framecoords.y, 0.0f) + s_miniMapTypeInfo[type].blipSizeScale * s_blipVertices[vertex];
        }

        GxPrimLockVertexPtrs(4, verts, sizeof(NTempest::C3Vector), &normal, 0, &white, 0, 0, 0, s_iconCoords[type], sizeof(NTempest::C2Vector), 0, 0);
        GxPrimDrawElements(GxPrim_TriangleStrip, 4, vertIndices);
        GxPrimUnlockVertexPtrs();
      }
    }
  }
}

void CGMinimapFrame::OnFrameRender(CRenderBatch *batch, UINT layer) {
  CSimpleFrame::OnFrameRender(batch, layer);
  batch->QueueCallback(RenderCallback, this);
}

void CGMinimapFrame::RenderCallback(LPVOID param) {
  if (param) {
    ((CGMinimapFrame *)param)->Render();
  }
}

void CGMinimapFrame::RenderInsideSortQuads(QUADDATA *&rHead) {
  for (UINT index = 0; index < MAX_QUADDATA; ++index) {
    QUADDATA *quad = &s_quadData[index];
    if (quad->m_flags & 2) {
      QUADDATA **link;
      for (link = &rHead; *link; link = &(*link)->rLink) {
        if (quad->sortz <= (*link)->sortz) {
          break;
        }
      }
      quad->rLink = *link;
      *link = quad;
    }
  }
}

void CGMinimapFrame::RenderInsideQuad(QUADDATA *q) {
  static WORD idx[4] = {0, 1, 3, 2};
  float minX = q->aaBox.b.x;
  float minY = q->aaBox.b.y;
  float maxX = q->aaBox.t.x;
  NTempest::C3Vector t(maxX, q->aaBox.t.y, q->sortz);
  NTempest::C3Vector geo[4] = {
      NTempest::C3Vector(minX, minY, q->sortz), NTempest::C3Vector(t.x, minY, q->sortz), NTempest::C3Vector(maxX, t.y, q->sortz),
      NTempest::C3Vector(minX, t.y, q->sortz)
  };
  static NTempest::C2Vector tex[4] = {
      NTempest::C2Vector(0.0f, 1.0f), NTempest::C2Vector(1.0f, 1.0f), NTempest::C2Vector(1.0f, 0.0f), NTempest::C2Vector(0.0f, 0.0f)
  };
  NTempest::CImVector WHITE(0xFFFFFFFF);

  CGxTex *texture = TextureGetGxTex(q->m_texture, 0, 0);
  if (!texture) {
    s_minimapTexParams.asyncTexWait = 1;
    return;
  }

  GxRsSet(GxRs_Texture0, texture);
  GxPrimLockVertexPtrs(4, geo, sizeof(NTempest::C3Vector), 0, 0, &WHITE, 0, 0, 0, tex, sizeof(NTempest::C2Vector), 0, 0);
  GxPrimDrawElements(GxPrim_TriangleStrip, 4, idx);
  GxPrimUnlockVertexPtrs();
}

void CGMinimapFrame::RenderInsideTexture() {
  NTempest::C44Matrix oldProjMtx;
  GxXformProjection(oldProjMtx);

  NTempest::C44Matrix projMtx;
  const float         orthoSize = s_minimapTexParams.size * 1.5f;
  GxuXformCreateOrtho(-orthoSize, orthoSize, -orthoSize, orthoSize, -1000.0f, 1000.0f, projMtx);
  GxXformSetProjection(projMtx);

  NTempest::C44Matrix oldViewMtx;
  GxXformView(oldViewMtx);
  GxXformSetView(NTempest::C44Matrix());

  GxRsPush();
  GxRsInit();
  GxRsSet(GxRs_Culling, 0);
  GxRsSet(GxRs_Lighting, 0);
  GxRsSet(GxRs_Fog, 0);
  GxRsSet(GxRs_DepthTest, 0);
  GxRsSet(GxRs_DepthWrite, 0);
  GxRsSet(GxRs_Blend, GxBlend_Alpha);

  GxXformPush(GxXform_World);
  GxXformIdentity(GxXform_World);
  GxXformMult(GxXform_World, s_minimapTexParams.worldRotation);
  GxXformTranslate(
      GxXform_World, NTempest::C3Vector(-s_minimapTexParams.localCenter.x, -s_minimapTexParams.localCenter.y, -s_minimapTexParams.localCenter.z)
  );

  s_minimapTexParams.asyncTexWait = 0;
  QUADDATA *rHead = NULL;
  RenderInsideSortQuads(rHead);
  for (QUADDATA *quad = rHead; quad; quad = quad->rLink) {
    RenderInsideQuad(quad);
  }

  GxXformPop(GxXform_World);
  GxXformSetView(oldViewMtx);
  GxXformSetProjection(oldProjMtx);
  GxRsPop();
}

void CGMinimapFrame::RenderInside(float minimapSize, const NTempest::C2Vector &localOffset) {
  NTempest::C44Matrix oldProjMtx;
  GxXformProjection(oldProjMtx);

  NTempest::C44Matrix projMtx;
  float orthoSize = minimapSize * 0.5f;
  GxuXformCreateOrtho(-orthoSize, orthoSize, -orthoSize, orthoSize, -1000.0f, 1000.0f, projMtx);
  GxXformSetProjection(projMtx);

  GxRsPush();
  GxRsSet(GxRs_TexGen0, GxTexGen_View);
  GxRsSet(GxRs_TextureShader0, GxTS_Affine);
  GxRsSet(GxRs_Texture0, s_minimapTexParams.texture);
  GxXformPush(GxXform_Tex0);
  GxXformTranslate(GxXform_Tex0, NTempest::C3Vector(0.0f, 1.0f, 0.0f));
  GxXformScale(GxXform_Tex0, NTempest::C3Vector(1.0f, -1.0f, 1.0f));
  GxXformTranslate(GxXform_Tex0, localOffset);
  const float ooOrthoSize = 1.0f / orthoSize;
  const float texScale = ooOrthoSize * (1.0f / 3.0f);
  GxXformScale(GxXform_Tex0, NTempest::C3Vector(texScale, texScale, texScale));

  GxRsSet(GxRs_TexGen1, GxTexGen_View);
  GxRsSet(GxRs_TextureShader1, GxTS_Affine);
  GxRsSet(GxRs_Texture1, TextureGetGxTex(s_minimapMaskTexture, 1, 0));
  GxXformPush(GxXform_Tex1);
  GxXformTranslate(GxXform_Tex1, NTempest::C3Vector(0.0f, 1.0f, 0.0f));
  GxXformScale(GxXform_Tex1, NTempest::C3Vector(1.0f, -1.0f, 1.0f));
  GxXformTranslate(GxXform_Tex1, NTempest::C3Vector(0.5f, 0.5f, 0.0f));
  const float maskScale = ooOrthoSize * 0.5f;
  GxXformScale(GxXform_Tex1, NTempest::C3Vector(maskScale, maskScale, maskScale));

  GxXformPush(GxXform_World);
  GxXformScale(GxXform_World, NTempest::C3Vector(orthoSize, orthoSize, orthoSize));

  static NTempest::C3Vector geo[4] = {
      NTempest::C3Vector(-1.0f, -1.0f, 0.0f), NTempest::C3Vector(-1.0f, 1.0f, 0.0f), NTempest::C3Vector(1.0f, 1.0f, 0.0f),
      NTempest::C3Vector(1.0f, -1.0f, 0.0f)
  };
  static NTempest::CImVector WHITE(0xFFFFFFFF);
  static WORD                idx[4] = {0, 1, 3, 2};
  GxPrimLockVertexPtrs(4, geo, sizeof(NTempest::C3Vector), 0, 0, &WHITE, 0, 0, 0, 0, 0, 0, 0);
  GxPrimDrawElements(GxPrim_TriangleStrip, 4, idx);
  GxPrimUnlockVertexPtrs();

  GxXformSetProjection(oldProjMtx);
  GxXformPop(GxXform_World);
  GxXformPop(GxXform_Tex1);
  GxXformPop(GxXform_Tex0);
  GxRsPop();
}

void CGMinimapFrame::MinimapTextureCallback(
    EGxTexCommand cmd,
    UINT          w,
    UINT          h,
    UINT          d,
    UINT          mipLevel,
    LPVOID        userArg,
    UINT         &texelStrideInBytes,
    LPCVOID      &texels
) {
  if (cmd == GxTex_Latch) {
    NTempest::CAaBox vp;

    GxXformViewport(vp.b.x, vp.t.x, vp.b.y, vp.t.y, vp.b.z, vp.t.z);
    GxDevSetRenderTarget(GxBuffers_Color, s_minimapTexParams.texture, 0);
    GxXformSetViewport(0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f);
    NTempest::CImVector saveClearColor = GxSceneClearColor();
    GxSceneSetClearColor(NTempest::CImVector(0xFF000000));
    GxSceneClear(1);
    GxSceneSetClearColor(saveClearColor);
    RenderInsideTexture();
    GxDevSetRenderTarget(GxBuffers_Color, 0, 0);
    GxXformSetViewport(vp.b.x, vp.t.x, vp.b.y, vp.t.y, vp.b.z, vp.t.z);
  }
}

void CGMinimapFrame::Render() {
  static float ONETHIRD = 0.33333334f;
  if (!s_minimapMaskTexture || !(CLayoutFrame::m_flags & 1) || !s_initialized) {
    return;
  }

  CGPlayer_C *playerPtr = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (!playerPtr) {
    return;
  }

  NTempest::CRect viewRect;
  if (!GetRect(&viewRect)) {
    return;
  }

  NTempest::C44Matrix saved_proj;
  NTempest::C44Matrix saved_view;
  float               minX;
  float               maxX;
  float               minY;
  float               maxY;
  float               minZ;
  float               maxZ;
  GxXformProjection(saved_proj);
  GxXformView(saved_view);
  GxXformViewport(minX, maxX, minY, maxY, minZ, maxZ);

  CameraSetupScreenProjection(viewRect, NTempest::C2Vector(viewRect.l, viewRect.t), 0.0f);
  DDCToNDC(viewRect.l, viewRect.t, &viewRect.l, &viewRect.t);
  DDCToNDC(viewRect.r, viewRect.b, &viewRect.r, &viewRect.b);
  GxXformSetViewport(viewRect.l, viewRect.r, viewRect.t, viewRect.b, 0.0f, 1.0f);
  GxSceneClear(2);

  NTempest::C2Vector centerPoint;
  float              radius;
  NTempest::C3Vector currentPos = playerPtr->GetPosition();
  int                updateNeeded =
      MinimapUpdate(playerPtr->GetWorldObject(), CGPlayer_C::GetNewContinentID(), playerPtr->GetPosition(), centerPoint, radius, s_quadData, s_minimapTexParams);
  if (updateNeeded && !s_minimapTexParams.inside) {
    FATALASSERT(radius >= 0.0f);
    UpdateGeometry(centerPoint, radius);
  }

  static NTempest::C3Vector normal(0.0f, 0.0f, 1.0f);
  GxRsPush();
  GxRsSet(GxRs_Culling, 0);
  GxRsSet(GxRs_Lighting, 0);
  GxRsSet(GxRs_Fog, 0);
  GxRsSet(GxRs_DepthTest, 0);
  GxRsSet(GxRs_DepthWrite, 0);
  GxRsSet(GxRs_Blend, GxBlend_Alpha);

  DNInfo             *dnInfo = DayNightGetInfo();
  NTempest::CImVector color = dnInfo->lightInfo.dirColor;
  NTempest::CImVector ambient = dnInfo->lightInfo.ambColor;
  UINT                brightness = ambient.Gray() + 96;
  if (brightness > 255) {
    brightness = 255;
  }
  ambient.BlendRGB(brightness, 0xFFFFFFFF);
  color.BlendRGB(192, ambient);
  GxVertexShaderSelect(GxVS_PassThru);

  UINT i;
  if (s_minimapTexParams.inside) {
    NTempest::C44Matrix oldViewMtx;
    GxXformView(oldViewMtx);
    GxXformSetView(NTempest::C44Matrix());
    if (s_minimapTexParams.updateTexture) {
      GxTexUpdate(s_minimapTexParams.texture, 0, 0, 0, 0, 0);
    }

    const NTempest::C3Vector offset = NTempest::C44Matrix::mul3v33m_(s_minimapTexParams.localOffset, s_minimapTexParams.worldRotation);
    NTempest::C2Vector texOffset(
        offset.x * (1.0f / s_minimapTexParams.size) * ONETHIRD + 0.5f, offset.y * (1.0f / s_minimapTexParams.size) * ONETHIRD + 0.5f
    );
    RenderInside(s_minimapTexParams.size, texOffset);
    GxXformSetView(oldViewMtx);
  } else {
    for (i = 0; i < MAX_QUADDATA; ++i) {
      s_quadData[i].Render(i, color);
    }
  }

  int                                        updatePOI;
  const TSGrowableArray<const AreaPOIRec *> &poi = MinimapGetPOI(updatePOI);
  if (updatePOI) {
    s_POIInfo.SetCount(poi.Count());
    for (i = 0; i < s_POIInfo.Count(); ++i) {
      s_POIInfo[i].icon = poi[i]->m_icon;
      s_POIInfo[i].string = poi[i]->m_name_lang[CURRENT_LANGUAGE];
    }
  }

  NTempest::CImVector white(0xFFFFFFFF);
  const float         worldRadius = MinimapGetWorldRadius();
  static const WORD   iconVertIndices[4] = {0, 2, 1, 3};
  for (i = 0; i < s_POIInfo.Count(); ++i) {
    if (s_POIInfo[i].icon >= 0 && s_POIInfo[i].icon <= 15) {
      NTempest::C2Vector POICoord =
          WorldPosToMinimapFrameCoords(currentPos, worldRadius, poi[i]->m_x, poi[i]->m_y, m_layoutScale);
      for (UINT vertex = 0; vertex < 4; ++vertex) {
        s_POIInfo[i].vertices[vertex] = NTempest::C3Vector(POICoord) + s_iconVertices[vertex];
      }

      if (s_iconTexture) {
        GxRsSet(GxRs_Texture0, TextureGetGxTex(s_iconTexture, 1, 0));
        GxPrimLockVertexPtrs(
            4, s_POIInfo[i].vertices, sizeof(NTempest::C3Vector), &normal, 0, &white, 0, 0, 0, s_iconCoords[s_POIInfo[i].icon], sizeof(NTempest::C2Vector), 0,
            0
        );
        GxPrimDrawElements(GxPrim_TriangleStrip, 4, iconVertIndices);
        GxPrimUnlockVertexPtrs();
        s_POIInfo[i].position = NTempest::C2Vector(POICoord.x, POICoord.y);
      }
    }
  }

  MinimapGetDistantPOI(s_POIDirectionData);
  MinimapGetPartyMembers(s_partyDirectionData);
  if (s_minimapTexParams.inside) {
    for (i = 0; i < 3; ++i) {
      m_rotatingArrowFrame[i]->Hide();
      if (s_tooltipDisplayDistant == (int)i && !s_tooltipDisplay) {
        m_tooltip->Hide();
      }
    }
  } else {
    for (i = 0; i < s_POIDirectionData.Count(); ++i) {
      m_rotatingArrowFrame[i]->Show();
    }
    for (i = s_POIDirectionData.Count(); i < 3; ++i) {
      m_rotatingArrowFrame[i]->Hide();
      if (s_tooltipDisplayDistant == (int)i && !s_tooltipDisplay) {
        m_tooltip->Hide();
      }
    }
  }
  s_tooltipDisplayDistant = -1;

  for (i = 0; i < 5; ++i) {
    if (s_partyDirectionData[i].showArrow) {
      m_rotatingPartyFrame[i]->Show();
    } else {
      m_rotatingPartyFrame[i]->Hide();
      if (s_tooltipDisplayParty == (int)i && !s_tooltipDisplay) {
        m_tooltip->Hide();
      }
    }
  }
  s_tooltipDisplayParty = -1;

  if (!s_minimapTexParams.inside) {
    for (i = s_POIDirectionData.Count(); i--;) {
      const float        rotation = s_POIDirectionData[i].rotation;
      const float x = NTempest::CMath::sin_(rotation) * POI_ARROW_RADIUS * -0.95f;
      const float y = NTempest::CMath::cos_(rotation) * POI_ARROW_RADIUS * 0.95f;
      NTempest::C3Vector position(x + POI_ARROW_RADIUS, y + POI_ARROW_RADIUS, 0.0f);
      m_rotatingArrowFrame[i]->SetPosition(position);
      m_rotatingArrowFrame[i]->SetFacing(rotation);
      m_rotatingArrowFrame[i]->SetScale(0.4f);
    }
  }

  for (i = 0; i < 5; ++i) {
    if (s_partyDirectionData[i].showArrow) {
      const float        rotation = s_partyDirectionData[i].rotation;
      const float x = NTempest::CMath::sin_(rotation) * POI_ARROW_RADIUS * -0.95f;
      const float y = NTempest::CMath::cos_(rotation) * POI_ARROW_RADIUS * 0.95f;
      NTempest::C3Vector position(x + POI_ARROW_RADIUS, y + POI_ARROW_RADIUS, 0.0f);
      m_rotatingPartyFrame[i]->SetPosition(position);
      m_rotatingPartyFrame[i]->SetFacing(rotation);
      m_rotatingPartyFrame[i]->SetScale(0.133f);
    }
  }

  if (updateNeeded || !m_lastBlipUpdate || OsGetAsyncTimeMs() - m_lastBlipUpdate >= 1000) {
    m_lastBlipUpdate = OsGetAsyncTimeMs();
    if (!m_lastBlipUpdate) {
      m_lastBlipUpdate = 1;
    }

    for (i = 0; i < 5; ++i) {
      s_miniMapObjects[i].SetCount(0);
    }

    MINIMAPINFO info;
    info.player = playerPtr;
    info.currentPos = currentPos;
    info.radius = worldRadius;
    info.layoutScale = m_layoutScale;
    ClntObjMgrEnumVisibleObjects(ObjectEnumProc, &info);

    for (i = 0; i < 5; ++i) {
      if (s_partyDirectionData[i].showBlip) {
        OBJINFO *objectInfo = s_miniMapObjects[4].New();
        objectInfo->object = s_partyDirectionData[i].guid;
        objectInfo->position = WorldPosToMinimapFrameCoords(
            info.currentPos, info.radius, s_partyDirectionData[i].position.x, s_partyDirectionData[i].position.y, info.layoutScale
        );
      }
    }
  }

  RenderObjectBlips(dnInfo);
  GxRsPop();
  GxXformSetProjection(saved_proj);
  GxXformSetView(saved_view);
  GxXformSetViewport(minX, maxX, minY, maxY, minZ, maxZ);
}

void CGMinimapFrame::Initialize(int continentID) {
  s_initialized = 1;
  MinimapInitialize(continentID);

  CStatus status;

  s_minimapMaskTexture = TextureCreate("Textures\\MinimapMask", CGxTexFlags(GxTex_LinearMipNearest, 0, 0, 0, 0, 0, 1), &status, 0);
  FATALASSERT(s_minimapMaskTexture);

  s_iconTexture = TextureCreate("Interface\\Minimap\\POIIcons", CGxTexFlags(GxTex_LinearMipNearest, 0, 0, 0, 0, 0, 1), &status, 0);
  FATALASSERT(s_iconTexture);

  s_blipTexture = TextureCreate("Interface\\Minimap\\ObjectIcons", CGxTexFlags(GxTex_LinearMipNearest, 0, 0, 0, 0, 0, 1), &status, 0);
  FATALASSERT(s_blipTexture);

  s_minimapTexParams.size = 10.0f;

  EGxTexFormat format = GxTex_Unknown;
  if (GxCaps().m_rttFormat[GxTex_Argb8888]) {
    format = GxTex_Argb8888;
  } else if (GxCaps().m_rttFormat[GxTex_Rgb565]) {
    format = GxTex_Rgb565;
  } else {
    FATALASSERT(!("CGMinimapFrame::Initialize(): can't get render target for minimap"));
  }

  GxTexCreate(256, 256, format, CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 1, 1), 0, MinimapTextureCallback, s_minimapTexParams.texture);

  for (int icon = 0; icon < sizeof(s_iconCoords) / sizeof(s_iconCoords[0]); ++icon) {
    s_iconCoords[icon][0].Set((icon % 4) * 32, (icon / 4 + 1) * 32);
    s_iconCoords[icon][1].Set((icon % 4 + 1) * 32, (icon / 4 + 1) * 32);
    s_iconCoords[icon][2].Set((icon % 4) * 32, (icon / 4) * 32);
    s_iconCoords[icon][3].Set((icon % 4 + 1) * 32, (icon / 4) * 32);

    s_iconCoords[icon][0] *= NTempest::C2Vector(0.0078125f);
    s_iconCoords[icon][1] *= NTempest::C2Vector(0.0078125f);
    s_iconCoords[icon][2] *= NTempest::C2Vector(0.0078125f);
    s_iconCoords[icon][3] *= NTempest::C2Vector(0.0078125f);
  }
}

void CGMinimapFrame::Shutdown() {
  MinimapShutdown();

  for (UINT quad = 0; quad < MAX_QUADDATA; ++quad) {
    if (s_quadData[quad].m_texture) {
      HandleClose(s_quadData[quad].m_texture);
      s_quadData[quad].m_texture = NULL;
    }
    s_quadData[quad].m_flags = 0;
    s_quadData[quad].m_areaNum = NTempest::C2iVector(-1, -1);
  }

  if (s_iconTexture) {
    HandleClose(s_iconTexture);
  }
  s_iconTexture = NULL;

  if (s_blipTexture) {
    HandleClose(s_blipTexture);
  }
  s_blipTexture = NULL;

  if (s_minimapMaskTexture) {
    HandleClose(s_minimapMaskTexture);
  }
  s_minimapMaskTexture = NULL;

  if (s_minimapTexParams.texture) {
    GxTexDestroy(s_minimapTexParams.texture);
  }
  s_minimapTexParams.texture = NULL;

  s_POIInfo.Clear();
  for (UINT type = 0; type < 5; ++type) {
    s_miniMapObjects[type].Clear();
  }
}

CGMinimapFrame::CGMinimapFrame(CSimpleFrame *parent) : CSimpleFrame(parent), m_lastFacing(-10000.0f), m_lastBlipUpdate(0) {
  EnableEvent(SIMPLE_EVENT_MOUSE, -1);
}

void CGMinimapFrame::SetPlayerArrowPosition() {
  NTempest::C3Vector offset(m_playerArrowFrame->GetWidth() * 0.5f, m_playerArrowFrame->GetHeight() * 0.5f, 0.0f);
  m_playerArrowFrame->SetPosition(offset);
  m_playerArrowFrame->SetUserFlag(MODEL_ARROW_LOADED, 1);
}

void CGMinimapFrame::PostLoadXML(const XMLNode *node, CStatus *status) {
  CSimpleFrame::PostLoadXML(node, status);

  UINT index;
  for (index = 0; index < 3; ++index) {
    m_rotatingArrowFrame[index] = NEW(CSimpleModel)(this);
    m_rotatingArrowFrame[index]->SetPoint(FRAMEPOINT_CENTER, this, FRAMEPOINT_CENTER, 0.003f, 0.003f, 1);
    m_rotatingArrowFrame[index]->SetWidth(0.1f);
    m_rotatingArrowFrame[index]->SetHeight(0.1f);
    m_rotatingArrowFrame[index]->Hide();
    m_rotatingArrowFrame[index]->SetModel(node->GetAttributeByName("minimapLandmarkModel"), 0, status);
  }

  for (index = 0; index < 5; ++index) {
    m_rotatingPartyFrame[index] = NEW(CSimpleModel)(this);
    m_rotatingPartyFrame[index]->SetPoint(FRAMEPOINT_CENTER, this, FRAMEPOINT_CENTER, 0.003f, 0.003f, 1);
    m_rotatingPartyFrame[index]->SetWidth(0.1f);
    m_rotatingPartyFrame[index]->SetHeight(0.1f);
    m_rotatingPartyFrame[index]->Hide();
    m_rotatingPartyFrame[index]->SetModel(node->GetAttributeByName("minimapPartyMemberModel"), 0, status);
  }

  m_playerArrowFrame = NEW(CSimpleModel)(this);
  m_playerArrowFrame->SetPoint(FRAMEPOINT_CENTER, this, FRAMEPOINT_CENTER, 0.001f, 0.001f, 1);
  m_playerArrowFrame->SetModel(node->GetAttributeByName("minimapPlayerModel"), 0, status);
  if (m_playerArrowFrame->IsModelLoaded()) {
    SetPlayerArrowPosition();
  } else {
    m_playerArrowFrame->SetUserFlag(MODEL_ARROW_LOADED, 0);
  }

  char name[128];
  SStrPrintf(name, sizeof(name), "%sTooltip", GetName());
  m_tooltip = SimpleFrameRegistryGetEntry(name, 0);
  if (m_tooltip) {
    SStrPrintf(name, sizeof(name), "%sTooltipText", GetName());
    m_tooltipText = SimpleFontStringRegistryGetEntry(name, 0);
    FATALASSERT(m_tooltipText);
  }
  FATALASSERT(m_tooltip);
}

void CGMinimapFrame::SetPingPosition(const WOWGUID &sender, const NTempest::C2Vector &pos) {
  CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (!player) {
    return;
  }

  m_pingPosition = pos;

  char name[32] = "player";
  for (int index = 0; index < 4; ++index) {
    if (sender == CGGameUI::GetPartyMember(index)) {
      SStrPrintf(name, sizeof(name), "party%d", index + 1);
      break;
    }
  }

  NTempest::C2Vector diff = pos - (NTempest::C2Vector)player->GetPosition();
  diff /= MinimapGetViewRadius() * 2.0f;
  FrameScript_SignalEvent(337, "%s%f%f", name, -diff.y, diff.x);
}

static int CGMinimapFrame_GetZoomLevels(lua_State *L) {
  lua_pushnumber(L, MinimapGetZoomLevels());
  return 1;
}

static int CGMinimapFrame_GetZoom(lua_State *L) {
  lua_pushnumber(L, MinimapGetZoom());
  return 1;
}

static int CGMinimapFrame_SetZoom(lua_State *L) {
  if (lua_isnumber(L, 2)) {
    MinimapSetZoom(lua_tonumber(L, 2));
    return 0;
  }
  luaL_error(L, "Usage: SetZoom(level)");
  return 0;
}

static int CGMinimapFrame_PingLocation(lua_State *L);
static int CGMinimapFrame_GetPingPosition(lua_State *L);

static FrameScript_Method CGMinimapFrameMethods[5] = {
    {  "GetZoomLevels",   CGMinimapFrame_GetZoomLevels},
    {        "GetZoom",         CGMinimapFrame_GetZoom},
    {        "SetZoom",         CGMinimapFrame_SetZoom},
    {   "PingLocation",    CGMinimapFrame_PingLocation},
    {"GetPingPosition", CGMinimapFrame_GetPingPosition}
};

TSHashTable<FrameScriptObject_Variable, HASHKEY_STR> CGMinimapFrame::s_scriptMethods;

static int CGMinimapFrame_PingLocation(lua_State *L) {
  CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (!player) {
    return 0;
  }

  float x = 0.0f;
  float y = 0.0f;
  float viewSize = MinimapGetViewRadius() * 2.0f;
  if (lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
    CGMinimapFrame *object = (CGMinimapFrame *)FrameScript_GetObjectThis(L);
    y = -(((float)lua_tonumber(L, 2) / 1024.0f) * 0.8f);
    x = (float)lua_tonumber(L, 3);
    x = (x / 1024.0f) * 0.8f;
    x = x / object->GetWidth() * viewSize;
    y = y / object->GetHeight() * viewSize;
  }

  x += player->GetPosition().x;
  y += player->GetPosition().y;

  if (CGPartyInfo::GetMember(0)) {
    CDataStore msg;
    msg.Put(MSG_MINIMAP_PING);
    msg.Put(x);
    msg.Put(y);
    msg.Finalize();
    ClientServices_Send(&msg);
  } else {
    CGMinimapFrame::SetPingPosition(ClntObjMgrGetActivePlayer(), NTempest::C2Vector(x, y));
  }
  return 0;
}

static int CGMinimapFrame_GetPingPosition(lua_State *L) {
  CGPlayer_C *player = static_cast<CGPlayer_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (!player) {
    lua_pushnumber(L, 0.0);
    lua_pushnumber(L, 0.0);
  } else {
    NTempest::C2Vector diff = CGMinimapFrame::GetPingPosition() - (NTempest::C2Vector)player->GetPosition();
    diff /= MinimapGetViewRadius() * 2.0f;
    lua_pushnumber(L, -diff.y);
    lua_pushnumber(L, diff.x);
  }
  return 2;
}

void CGMinimapFrame::RegisterScriptMethods() {
  FrameScript_Object::FillScriptMethodTable(CGMinimapFrameMethods, 5, s_scriptMethods);
}

void CGMinimapFrame::UnregisterScriptMethods() {
  FrameScript_Object::EmptyScriptMethodTable(s_scriptMethods);
}

BOOL CGMinimapFrame::LookupScriptMethod(lua_State *L, LPCSTR name) {
  if (FrameScript_Object::LookupScriptMethod(L, name, s_scriptMethods)) {
    return TRUE;
  }
  return CSimpleFrame::LookupScriptMethod(L, name);
}
