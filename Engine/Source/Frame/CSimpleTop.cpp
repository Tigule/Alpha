#include <Base/Base.h>

#include "CSimpleTop.h"
#include "Frame/CSimpleFrame.h"

#include "Base/Activity.h"
#include "Base/Coordinate.h"
#include "Base/Handle.h"
#include "Event/CMouseEvent.h"
#include "Gxu/GxuFont.h"
#include "Os/OsTime.h"
#include "Services/Camera.h"
#include "Tempest/c3vector.h"

#include <string.h>

class FRAMEPRIORITY {
 public:
  CSimpleFrame *frame;
  UINT          priority;

  UINT SimpleSortedArrayValue() {
    return priority;
  }
};

class CFrameStrataNode {
 public:
  CFrameStrataNode() : batchDirty(0) {
  }

  ~CFrameStrataNode() {
    while (frames.Head()) {
      DEL(frames.Head());
    }

    SAFEITERATELIST(CRenderBatch, renderList, node) {
      renderList.UnlinkNode(node);
    }
  }

  BOOL IsEmpty() {
    return frames.IsEmpty();
  }

  BOOL AddFrame(CSimpleFrame *frame) {
    ASSERT(!frames.IsLinked(frame));
    frames.LinkNode(frame, LIST_TAIL, 0);

    if (!frame->IsBeingScrolled()) {
      batchDirty = -1;
    }

    if (frame->IsVisible()) {
      frame->RegisterForEvents();
    }

    return batchDirty != 0;
  }

  BOOL DelFrame(CSimpleFrame *frame) {
    ASSERT(frames.IsLinked(frame));
    frames.UnlinkNode(frame);

    if (!frame->IsBeingScrolled()) {
      batchDirty = -1;
    }

    if (frame->IsVisible()) {
      frame->UnregisterForEvents();
    }

    return batchDirty != 0;
  }

  void OnLayerUpdate(float elapsedSec) {
    ITERATELIST(CSimpleFrame, frames, frame) {
      if (frame->IsVisible()) {
        frame->OnLayerUpdate(elapsedSec);
      }
    }
  }

  BOOL BuildBatches() {
    if (batchDirty) {
      UINT layer;

      for (layer = 0; layer < NUM_SIMPLEFRAME_DRAWLAYERS; ++layer) {
        CRenderBatch *batch = &batches[layer];

        if (renderList.IsLinked(batch)) {
          renderList.UnlinkNode(batch);
        }

        if ((1 << layer) & batchDirty) {
          batch->Clear();
          ITERATELIST(CSimpleFrame, frames, frame) {
            if (frame->IsVisible() && !frame->IsBeingScrolled()) {
              frame->OnFrameRender(batch, layer);
            }
          }
          batch->Finish();
        }

        if (batch->Count() > 0) {
          renderList.LinkNode(batch, LIST_TAIL, 0);
        }
      }

      batchDirty = 0;
    }

    return batchDirty;
  }

  void RenderBatches() {
    ITERATELIST(CRenderBatch, renderList, batch) {
      CSimpleRender::DrawBatch(batch);
    }
  }

  LISTDECLEX(CSimpleFrame, topLink, frames);
  CRenderBatch batches[5];
  UINT         batchDirty;
  LISTDECLEX(CRenderBatch, renderLink, renderList);
};

class CFrameStrata {
 public:
  CFrameStrata() : batchDirty(0), levelsDirty(0), topLevel(0) {
  }

  ~CFrameStrata() {
    UINT count = levels.Count();
    UINT i;

    for (i = 0; i < count; ++i) {
      CFrameStrataNode *node = levels[i];

      DELIFUSED(node);
      levels[i] = NULL;
    }
  }

  BOOL EnumerateFrames(BOOL (*callback)(CSimpleFrame *, LPVOID), LPVOID param) {
    UINT i;

    for (i = 0; i < topLevel; ++i) {
      ITERATELIST(CSimpleFrame, levels[i]->frames, frame) {
        if (!callback(frame, param)) {
          return FALSE;
        }
      }
    }

    return TRUE;
  }

  void AddFrame(CSimpleFrame *frame) {
    UINT frameLevel = frame->GetFrameLevel();

    if (frameLevel >= levels.Count()) {
      UINT index = levels.Count();

      levels.SetCount(frameLevel + 1);
      while (index <= frameLevel) {
        levels[index++] = NEW(CFrameStrataNode);
      }
    }

    if (frameLevel >= topLevel) {
      topLevel = frameLevel + 1;
    }

    batchDirty |= levels[frameLevel]->AddFrame(frame);
    levelsDirty = 1;
  }

  void DelFrame(CSimpleFrame *frame) {
    CFrameStrataNode *node = levels[frame->GetFrameLevel()];

    batchDirty |= node->DelFrame(frame);
    levelsDirty = 1;
  }

  CSimpleFrame *GetToplevelFrame(const NTempest::C2Vector &point) {
    NTempest::CRect rect;
    UINT            level = topLevel;

    while (level) {
      --level;

      ITERATELIST(CSimpleFrame, levels[level]->frames, frame) {
        if (frame->IsVisible() && frame->TestHitRect(point)) {
          return frame->GetToplevelFrame();
        }
      }
    }

    return NULL;
  }

  void RaiseFrame(CSimpleFrame *frame) {
    if (frame->IsOccluded()) {
      frame->SetFrameLevel(topLevel, 1);
    }
  }

  void OnFrameMovedOrResized(CSimpleFrame *frame) {
    levelsDirty = 1;
  }

  void OnFrameLayerChanged(CSimpleFrame *frame, UINT layer) {
    if (frame->IsBeingScrolled()) {
      frame->OnUpdateBatch(layer);
    } else {
      CFrameStrataNode *node = levels[frame->GetFrameLevel()];

      node->batchDirty |= 1 << layer;
      batchDirty = 1;
    }
  }

  void OnLayerWindowSizeChanged();

  void OnLayerUpdate(float elapsedSec) {
    UINT level;

    for (level = 0; level < topLevel; ++level) {
      levels[level]->OnLayerUpdate(elapsedSec);
    }
  }

  void CompressLevels() {
    UINT firstEmpty = (UINT)-1;
    UINT level = 0;

    while (level < topLevel) {
      if (levels[level]->IsEmpty()) {
        if (firstEmpty == (UINT)-1) {
          firstEmpty = level;
        }
        ++level;
      } else if (firstEmpty != (UINT)-1) {
        UINT delta = level - firstEmpty;

        for (UINT i = level; i < topLevel; ++i) {
          SAFEITERATELIST(CSimpleFrame, levels[i]->frames, node) {
            node->SetFrameLevel(node->GetFrameLevel() - delta, 0);
          }
        }

        topLevel -= delta;
        firstEmpty = (UINT)-1;
      } else {
        ++level;
      }
    }

    if (firstEmpty != (UINT)-1) {
      topLevel = firstEmpty;
    }
  }

  BOOL FrameOccluded(CSimpleFrame *thisFrame) {
    NTempest::CRect thisRect;
    NTempest::CRect otherRect;
    UINT            level = thisFrame->GetFrameLevel();

    for (; level < topLevel; ++level) {
      ITERATELIST(CSimpleFrame, levels[level]->frames, otherFrame) {
        if (thisFrame != otherFrame && !otherFrame->IsAncestor(thisFrame)) {
          thisFrame->GetRect(&thisRect);
          otherFrame->GetRect(&otherRect);
          if (thisRect.Intersect(otherRect).NotEmpty()) {
            return TRUE;
          }
        }
      }
    }

    return FALSE;
  }

  void CheckOcclusion() {
    UINT i;

    for (i = 0; i < topLevel; ++i) {
      ITERATELIST(CSimpleFrame, levels[i]->frames, frame) {
        if (frame->IsToplevel()) {
          frame->SetOccluded(FrameOccluded(frame));
        }
      }
    }
  }

  BOOL BuildBatches(int compress) {
    if (levelsDirty) {
      if (compress) {
        CompressLevels();
      }

      CheckOcclusion();
      levelsDirty = 0;
    }

    if (batchDirty) {
      UINT level;

      batchDirty = 0;
      for (level = 0; level < topLevel; ++level) {
        if (levels[level]->BuildBatches()) {
          batchDirty = 1;
        }
      }
    }

    return batchDirty;
  }

  void RenderBatches() {
    UINT level;

    for (level = 0; level < topLevel; ++level) {
      levels[level]->RenderBatches();
    }
  }

  int                              batchDirty;
  int                              levelsDirty;
  UINT                             topLevel;
  TSFixedArray<CFrameStrataNode *> levels;
};

static const float EVENT_PRIORITY_ABOVE_NORMAL = 1.0f;

static void PaintCursor(LPVOID, const RECTF *, const RECTF *, float);
static void PaintScreen(LPVOID, const RECTF *, const RECTF *, float elapsedSec);

CSimpleTop *CSimpleTop::s_instance = NULL;

static void PaintCursor(LPVOID, const RECTF *, const RECTF *, float) {
  ActivityBegin(ACTIVITY_FRAMEMANAGER);

  CSimpleTop *top = CSimpleTop::GetInstance();
  ASSERT(top);
  top->DrawCursor();

  ActivityEnd(ACTIVITY_FRAMEMANAGER);
}

static void PaintScreen(LPVOID, const RECTF *, const RECTF *, float elapsedSec) {
  ActivityBegin(ACTIVITY_FRAMEMANAGER);

  CSimpleTop *top = CSimpleTop::GetInstance();
  ASSERT(top);
  top->OnLayerUpdate(elapsedSec);
  top->OnLayerRender();

  ActivityEnd(ACTIVITY_FRAMEMANAGER);
}

CSimpleTop::CSimpleTop()
    : m_cursor(NULL), m_cursorVisible(1), m_mouseFocus(NULL), m_mouseCapture(NULL), m_checkFocus(TRUE), m_mouseButtonCallback(NULL), m_displaySizeCallback(NULL) {
  float x;
  float y;
  UINT  i;

  ASSERT(!s_instance);
  s_instance = this;

  ScrnLayerCreate(0, 1.0f, 4, 0, PaintScreen, &m_screenLayer);
  ScrnLayerCreate(0, 8.0f, 5, 0, PaintCursor, &m_cursorLayer);

  EnableEvents();
  memset(m_keydownCapture, 0, sizeof(m_keydownCapture));

  NDCToDDC(1.0f, 1.0f, &m_rect.r, &m_rect.b);
  m_flags |= 1;

  memset(&m_layout, 0, sizeof(m_layout));
  for (i = 0; i < NUM_FRAME_STRATA; ++i) {
    m_strata[i] = NEW(CFrameStrata);
  }

  memset(&m_mousePosition, 0, sizeof(m_mousePosition));
  EventInputGetMousePosition(&x, &y);
  DDCToNDC(x, y, &m_mousePosition.x, &m_mousePosition.y);

  m_mousePosition.time = OsGetAsyncTimeMs();
  m_eventTime = m_mousePosition.time;
}

CSimpleTop::~CSimpleTop() {
  UINT             i;

  SetCursor(0);

  ITERATELIST(SIMPLEFRAMENODE, m_destroyed, iterNode) {
    DELIFUSED(iterNode->frame);
  }

  m_destroyed.Clear();

  for (i = 0; i < NUM_FRAME_STRATA; ++i) {
    DELIFUSED(m_strata[i]);
    m_strata[i] = NULL;
  }

  UINT strata = NUM_SIMPLEFRAME_DRAWLAYERS;
  while (strata--) {
    for (i = 0; i < NUM_SIMPLE_EVENTS; ++i) {
      ASSERT(m_eventqueue[i][strata].Count() == 0);
    }
  }

  DisableEvents();
  HandleClose((HOBJECT)m_screenLayer);
  HandleClose((HOBJECT)m_cursorLayer);
  s_instance = NULL;
}

void CSimpleTop::EnumerateFrames(BOOL (*callback)(CSimpleFrame *, LPVOID), LPVOID param) {
  UINT i;

  for (i = 0; i < NUM_FRAME_STRATA; ++i) {
    if (!m_strata[i]->EnumerateFrames(callback, param)) {
      break;
    }
  }
}

void CSimpleTop::ValidateDeletedFrame(CSimpleFrame *frame) {
}

void CSimpleTop::RegisterFrame(CSimpleFrame *frame) {
  m_strata[frame->GetFrameStrata()]->AddFrame(frame);
}

void CSimpleTop::UnregisterFrame(CSimpleFrame *frame) {
  m_strata[frame->GetFrameStrata()]->DelFrame(frame);
}

void CSimpleTop::NotifyFrameMovedOrResized(CSimpleFrame *frame) {
  m_strata[frame->GetFrameStrata()]->OnFrameMovedOrResized(frame);

  if (m_layout.frame) {
    m_strata[frame->GetFrameStrata()]->BuildBatches(m_mouseCapture == NULL);
    RaiseFrame(m_layout.frame, 0);
  }

  m_checkFocus = TRUE;
}

void CSimpleTop::NotifyFrameLayerChanged(CSimpleFrame *frame, UINT layer) {
  m_strata[frame->GetFrameStrata()]->OnFrameLayerChanged(frame, layer);
}

void CSimpleTop::RegisterForEvent(CSimpleFrame *frame, CSimpleEventType event, UINT priority) {
  CSimpleSortedArray<FRAMEPRIORITY *> *queue;
  FRAMEPRIORITY                       *entry;

  ASSERT(frame->IsInitialized());
  ASSERT(frame->IsVisible());
  ASSERT(event < NUM_SIMPLE_EVENTS);

  queue = &m_eventqueue[event][frame->GetFrameStrata()];
  if (priority == (UINT)-1) {
    priority = frame->GetFrameLevel();
  }

  entry = NEW(FRAMEPRIORITY);
  entry->frame = frame;
  entry->priority = priority;
  queue->Insert(entry);

  if (event == SIMPLE_EVENT_MOUSE) {
    m_checkFocus = TRUE;
  }
}

void CSimpleTop::UnregisterForEvent(CSimpleFrame *frame, CSimpleEventType event) {
  CSimpleSortedArray<FRAMEPRIORITY *> *queue;
  FRAMEPRIORITY                       *entry;
  UINT                                 count;

  ASSERT(event < NUM_SIMPLE_EVENTS);

  queue = &m_eventqueue[event][frame->GetFrameStrata()];
  count = queue->Count();
  {
  for (UINT i = 0; i < count; ++i) {
    entry = (*queue)[i];
    if (entry->frame == frame) {
      queue->Remove(i);
      DEL(entry);
      if (event == SIMPLE_EVENT_KEY) {
        for (UINT i = 0; i < KEY_LAST; ++i) {
          if (frame == m_keydownCapture[i]) {
            m_keydownCapture[i] = NULL;
          }
        }
      } else if (event == SIMPLE_EVENT_MOUSE) {
        if (frame == m_mouseCapture) {
          m_mouseCapture = NULL;
        }
        if (frame == m_mouseFocus) {
          m_mouseFocus = NULL;
          m_checkFocus = TRUE;
          frame->OnLayerCursorExit();
        }
      }
      break;
    }
  }
  }
}

void CSimpleTop::RegisterForDelete(CSimpleFrame *frame) {
  SIMPLEFRAMENODE *node = m_destroyed.NewNode(LIST_TAIL, 0, 0);

  node->frame = frame;
}

void CSimpleTop::SetCursor(HMODEL cursor) {
  if (m_cursor) {
    HandleClose(m_cursor);
  }

  if (cursor) {
    m_cursor = (HMODEL)HandleDuplicate(cursor);
  } else {
    m_cursor = NULL;
  }
}

BOOL CSimpleTop::RaiseFrame(const NTempest::C2Vector &pt) {
  UINT i;

  for (i = NUM_SIMPLEFRAME_DRAWLAYERS; i;) {
    CFrameStrata *strata = m_strata[--i];
    CSimpleFrame *frame = strata->GetToplevelFrame(pt);

    if (frame) {
      RaiseFrame(frame, 0);
      return TRUE;
    }
  }

  return FALSE;
}

BOOL CSimpleTop::RaiseFrame(CSimpleFrame *frame, int checkOcclusion) {
  CSimpleFrame *topframe = frame->GetToplevelFrame();

  if (topframe) {
    if (checkOcclusion) {
      if (!topframe->IsRectValid() || topframe->IsResizePending()) {
        topframe->Resize(1);
      }

      topframe->SetOccluded(m_strata[topframe->GetFrameStrata()]->FrameOccluded(topframe));
    }

    m_strata[topframe->GetFrameStrata()]->RaiseFrame(topframe);

    return TRUE;
  }

  return FALSE;
}

BOOL CSimpleTop::LowerFrame(CSimpleFrame *frame) {
  return FALSE;
}

BOOL CSimpleTop::StartMoveOrResizeFrame(CSimpleFrame *frame, const CMouseEvent &start, int resize) {
  if (!frame->FlattenFrame(this, 0.0f, 0.0f, 0.0f, 0.0f, &m_layout.final)) {
    return FALSE;
  }

  frame->SetUserPlaced(1);
  m_layout.last.x = start.x;
  m_layout.last.y = start.y;

  if (resize) {
    NTempest::C2Vector pt(m_layout.last.x - m_layout.final.l, m_layout.last.y - m_layout.final.t);
    float              size = m_layout.final.Width() * 0.25f;
    float              size_y = m_layout.final.Height() * 0.25f;

    if (pt.x < size) {
      if (pt.y < size_y) {
        m_layout.anchor = FRAMEPOINT_BOTTOMLEFT;
      } else if (pt.y < size_y * 3.0f) {
        m_layout.anchor = FRAMEPOINT_LEFT;
      } else {
        m_layout.anchor = FRAMEPOINT_TOPLEFT;
      }
    } else if (pt.x < size * 3.0f) {
      if (pt.y < size_y) {
        m_layout.anchor = FRAMEPOINT_BOTTOM;
      } else if (pt.y < size_y * 3.0f) {
        m_layout.anchor = FRAMEPOINT_CENTER;
      } else {
        m_layout.anchor = FRAMEPOINT_TOP;
      }
    } else {
      if (pt.y < size_y) {
        m_layout.anchor = FRAMEPOINT_BOTTOMRIGHT;
      } else if (pt.y < size_y * 3.0f) {
        m_layout.anchor = FRAMEPOINT_RIGHT;
      } else {
        m_layout.anchor = FRAMEPOINT_TOPRIGHT;
      }
    }
  } else {
    m_layout.anchor = FRAMEPOINT_CENTER;
  }

  m_layout.frame = frame;
  return TRUE;
}

BOOL CSimpleTop::StartMoveOrResizeFrame(const CMouseEvent &start, int resize) {
  CSimpleFrame *frame = NULL;
  UINT          i = NUM_SIMPLEFRAME_DRAWLAYERS;

  while (i-- && !frame) {
    frame = m_strata[i]->GetToplevelFrame(NTempest::C2Vector(start.x, start.y));
  }

  if (!frame) {
    return FALSE;
  }

  if (!resize && !frame->IsMovable()) {
    return FALSE;
  }

  if (resize && !frame->IsResizable()) {
    return FALSE;
  }

  return StartMoveOrResizeFrame(frame, start, resize);
}

void CSimpleTop::MoveOrResizeFrame(const CMouseEvent &evt) {
  NTempest::C2Vector delta = NTempest::C2Vector(evt.x, evt.y) - m_layout.last;

  if (delta.x != 0.0f || delta.y != 0.0f) {
    m_layout.frame->DragBy(delta.x, delta.y, m_layout.anchor, &m_layout.final);
  }

  m_layout.last += delta;
}

void CSimpleTop::StopMoveOrResizeFrame() {
  m_layout.frame = NULL;
}

void CSimpleTop::OnLayerUpdate(float elapsedSec) {
  UINT strata;

  if (!m_destroyed.IsEmpty()) {
    ITERATELIST(SIMPLEFRAMENODE, m_destroyed, iterNode) {
      DELIFUSED(iterNode->frame);
    }

    m_destroyed.Clear();
  }

  while (CLayoutFrame::ResizePending()) {
  }

  for (strata = 0; strata < NUM_FRAME_STRATA; ++strata) {
    m_strata[strata]->OnLayerUpdate(elapsedSec);
  }

  while (CLayoutFrame::ResizePending()) {
  }

  if (m_checkFocus) {
    m_checkFocus = FALSE;
    OnMouseMove(&m_mousePosition, this);
  }
}

void CSimpleTop::OnLayerRender() {
  CameraSetupScreenProjection(m_rect, NTempest::C2Vector(0.0f), 0.0f);

  for (UINT strataIndex = 0; strataIndex < NUM_FRAME_STRATA; ++strataIndex) {
    m_strata[strataIndex]->BuildBatches(m_mouseCapture == NULL);
    m_strata[strataIndex]->RenderBatches();
  }
}

void CSimpleTop::EnableEvents() {
  EventRegisterEx(EVENT_ID_CHAR, (EVENTHANDLER)OnChar, this, EVENT_PRIORITY_ABOVE_NORMAL);
  EventRegisterEx(EVENT_ID_IME, (EVENTHANDLER)OnIme, this, EVENT_PRIORITY_ABOVE_NORMAL);
  EventRegisterEx(EVENT_ID_KEYDOWN, (EVENTHANDLER)OnKeyDown, this, EVENT_PRIORITY_ABOVE_NORMAL);
  EventRegisterEx(EVENT_ID_KEYUP, (EVENTHANDLER)OnKeyUp, this, EVENT_PRIORITY_ABOVE_NORMAL);
  EventRegisterEx(EVENT_ID_KEYDOWN_REPEATING, (EVENTHANDLER)OnKeyDownRepeat, this, EVENT_PRIORITY_ABOVE_NORMAL);
  EventRegisterEx(EVENT_ID_MOUSEMOVE, (EVENTHANDLER)OnMouseMove, this, EVENT_PRIORITY_ABOVE_NORMAL);
  EventRegisterEx(EVENT_ID_MOUSEMOVE_RELATIVE, (EVENTHANDLER)OnMouseMoveRelative, this, EVENT_PRIORITY_ABOVE_NORMAL);
  EventRegisterEx(EVENT_ID_MOUSEDOWN, (EVENTHANDLER)OnMouseDown, this, EVENT_PRIORITY_ABOVE_NORMAL);
  EventRegisterEx(EVENT_ID_MOUSEUP, (EVENTHANDLER)OnMouseUp, this, EVENT_PRIORITY_ABOVE_NORMAL);
  EventRegisterEx(EVENT_ID_MOUSEWHEEL, (EVENTHANDLER)OnMouseWheel, this, EVENT_PRIORITY_ABOVE_NORMAL);
  EventRegisterEx(EVENT_ID_SIZE, (EVENTHANDLER)OnDisplaySizeChanged, this, EVENT_PRIORITY_ABOVE_NORMAL);
}

void CSimpleTop::DisableEvents() {
  EventUnregisterEx(EVENT_ID_CHAR, (EVENTHANDLER)OnChar, this, -1);
  EventUnregisterEx(EVENT_ID_IME, (EVENTHANDLER)OnIme, this, -1);
  EventUnregisterEx(EVENT_ID_KEYDOWN, (EVENTHANDLER)OnKeyDown, this, -1);
  EventUnregisterEx(EVENT_ID_KEYUP, (EVENTHANDLER)OnKeyUp, this, -1);
  EventUnregisterEx(EVENT_ID_KEYDOWN_REPEATING, (EVENTHANDLER)OnKeyDownRepeat, this, -1);
  EventUnregisterEx(EVENT_ID_MOUSEMOVE, (EVENTHANDLER)OnMouseMove, this, -1);
  EventUnregisterEx(EVENT_ID_MOUSEMOVE_RELATIVE, (EVENTHANDLER)OnMouseMoveRelative, this, -1);
  EventUnregisterEx(EVENT_ID_MOUSEDOWN, (EVENTHANDLER)OnMouseDown, this, -1);
  EventUnregisterEx(EVENT_ID_MOUSEUP, (EVENTHANDLER)OnMouseUp, this, -1);
  EventUnregisterEx(EVENT_ID_MOUSEWHEEL, (EVENTHANDLER)OnMouseWheel, this, -1);
  EventUnregisterEx(EVENT_ID_SIZE, (EVENTHANDLER)OnDisplaySizeChanged, this, -1);
}

void CSimpleTop::DrawCursor() {
  if (m_cursor && m_cursorVisible) {
    CameraSetupScreenProjection(m_rect, NTempest::C2Vector(0.0f), 0.0f);

    NTempest::C2Vector mousePosition(0.0f);
    NDCToDDC(m_mousePosition.x, m_mousePosition.y, &mousePosition.x, &mousePosition.y);

    ModelAnimate(
        m_cursor, NTempest::C3Vector(mousePosition.x, mousePosition.y, 0.0f), 0.0f, NTempest::C3Vector(0.0f, 0.0f, 1.0f), 1.0f,
        NTempest::C3Vector(0.0f), NTempest::C3Vector(0.0f)
    );
    ModelAddToScene(m_cursor, 0);
    ModelRenderScene(0);
  }
}

BOOL CSimpleTop::OnChar(const EVENT_DATA_CHAR *pCharEvtData, LPVOID param) {
  CSimpleTop *top = (CSimpleTop *)param;
  int         eaten = 0;
  CCharEvent  charEvent(*pCharEvtData);

  charEvent.SetId(0x40060067);
  UINT strata = NUM_SIMPLEFRAME_DRAWLAYERS;
  while (strata-- && !eaten) {
    CSimpleSortedArray<FRAMEPRIORITY *> *queue;
    FRAMEPRIORITY                      **entry;

    queue = &top->m_eventqueue[SIMPLE_EVENT_CHAR][strata];
    queue->IterateBegin();
    while ((entry = queue->IterateNext()) && !eaten) {
      eaten = (*entry)->frame->OnLayerChar(charEvent);
    }
  }

  return !eaten;
}

BOOL CSimpleTop::OnIme(const EVENT_DATA_IME *pImeData, LPVOID param) {
  CSimpleTop *top = (CSimpleTop *)param;
  int         eaten = 0;
  CImeEvent   imeEvent(*pImeData);

  imeEvent.SetId(0x40060068);
  UINT strata = NUM_SIMPLEFRAME_DRAWLAYERS;
  while (strata-- && !eaten) {
    CSimpleSortedArray<FRAMEPRIORITY *> *queue;
    FRAMEPRIORITY                      **entry;

    queue = &top->m_eventqueue[SIMPLE_EVENT_CHAR][strata];
    queue->IterateBegin();
    while ((entry = queue->IterateNext()) && !eaten) {
      eaten = (*entry)->frame->OnLayerIme(imeEvent);
    }
  }

  return !eaten;
}

BOOL CSimpleTop::OnKeyDown(const EVENT_DATA_KEY *pKeyData, LPVOID param) {
  CSimpleTop *top = (CSimpleTop *)param;
  int         eaten = 0;
  CKeyEvent   keyEvent(*pKeyData);

  top->m_eventTime = keyEvent.time;
  keyEvent.SetId(0x40060064);
  UINT strata = NUM_SIMPLEFRAME_DRAWLAYERS;
  while (strata-- && !eaten) {
    CSimpleSortedArray<FRAMEPRIORITY *> *queue;
    FRAMEPRIORITY                      **entry;

    queue = &top->m_eventqueue[SIMPLE_EVENT_KEY][strata];
    queue->IterateBegin();
    while ((entry = queue->IterateNext()) && !eaten) {
      CSimpleFrame *frame = (*entry)->frame;

      eaten = frame->OnLayerKeyDown(keyEvent);
      if (eaten) {
        top->m_keydownCapture[pKeyData->key] = frame;
      }
    }
  }

  return !eaten;
}

BOOL CSimpleTop::OnKeyUp(const EVENT_DATA_KEY *pKeyData, LPVOID param) {
  CSimpleTop   *top = (CSimpleTop *)param;
  int           eaten = 0;
  CSimpleFrame *frame = top->m_keydownCapture[pKeyData->key];

  top->m_eventTime = pKeyData->time;
  if (frame) {
    CKeyEvent keyEvent(*pKeyData);

    keyEvent.SetId(0x40060066);
    frame->OnLayerKeyUp(keyEvent);
    eaten = 1;
  } else {
    if (pKeyData->key == KEY_PRINTSCREEN) {
      eaten = !OnKeyDown(pKeyData, param);
    }

    top->m_keydownCapture[pKeyData->key] = NULL;
  }

  return !eaten;
}

BOOL CSimpleTop::OnKeyDownRepeat(const EVENT_DATA_KEY *pKeyData, LPVOID param) {
  CSimpleTop   *top = (CSimpleTop *)param;
  CSimpleFrame *frame = top->m_keydownCapture[pKeyData->key];
  int           eaten = 0;

  top->m_eventTime = pKeyData->time;
  if (frame) {
    CKeyEvent keyEvent(*pKeyData);

    keyEvent.SetId(0x40060065);
    frame->OnLayerKeyDownRepeat(keyEvent);
    eaten = 1;
  }

  return !eaten;
}

BOOL CSimpleTop::OnMouseMove(const EVENT_DATA_MOUSE *pMouseData, LPVOID param) {
  CSimpleTop  *top = (CSimpleTop *)param;
  CMouseEvent  mouseEvent(*pMouseData);

  mouseEvent.SetId(0x400500CA);

  CSimpleFrame *last_focus = top->m_mouseFocus;
  CSimpleFrame *next_focus = NULL;

  top->m_eventTime = pMouseData->time;
  top->m_mousePosition = *pMouseData;

  if (top->m_layout.frame) {
    CMouseEvent mouseEvent(*pMouseData);

    top->MoveOrResizeFrame(mouseEvent);
    return FALSE;
  }

  UINT strata = NUM_SIMPLEFRAME_DRAWLAYERS;
  while (strata-- && !next_focus) {
    CSimpleSortedArray<FRAMEPRIORITY *> *queue;
    FRAMEPRIORITY                      **entry;

    queue = &top->m_eventqueue[SIMPLE_EVENT_MOUSE][strata];
    queue->IterateBegin();
    while ((entry = queue->IterateNext()) != NULL) {
      CSimpleFrame *frame = (*entry)->frame;

      if (frame->OnLayerTrackUpdate(mouseEvent)) {
        next_focus = frame;
        break;
      }
    }
  }

  if (next_focus != last_focus) {
    top->m_mouseFocus = next_focus;
    if (last_focus) {
      last_focus->OnLayerCursorExit();
    }
    if (next_focus) {
      next_focus->OnLayerCursorEnter();
    }
  }

  return next_focus == NULL;
}

BOOL CSimpleTop::OnMouseMoveRelative(const EVENT_DATA_MOUSE *pMouseData, LPVOID param) {
  CSimpleTop   *top = (CSimpleTop *)param;
  CSimpleFrame *frame = top->m_mouseFocus;
  int           eaten = 0;

  top->m_eventTime = pMouseData->time;
  if (frame) {
    CMouseEvent mouseEvent(*pMouseData);

    mouseEvent.SetId(0x400500CB);
    frame->OnLayerMouseMoveRelative(mouseEvent);
    eaten = 1;
  }

  return !eaten;
}

BOOL CSimpleTop::OnMouseDown(const EVENT_DATA_MOUSE *pMouseData, LPVOID param) {
  CSimpleTop *top = (CSimpleTop *)param;
  int         eaten = 0;
  int (*callback)(const CMouseEvent &) = top->m_mouseButtonCallback;
  CMouseEvent mouseEvent(*pMouseData);

  mouseEvent.SetId(0x400500C8);
  top->m_eventTime = pMouseData->time;

  if (top->m_layout.enabled && (EventIsKeyDown(KEY_CONTROL) || EventIsKeyDown(KEY_ALT))) {
    top->StartMoveOrResizeFrame(mouseEvent, EventIsKeyDown(KEY_CONTROL));
    return FALSE;
  }

  if (callback && callback(mouseEvent)) {
    return FALSE;
  }

  CSimpleFrame *frame = top->m_mouseCapture;
  if (!frame) {
    frame = top->m_mouseFocus;
  }

  if (frame) {
    frame->Raise();
    if (frame->GetTitleRegion() && frame->GetTitleRegion()->PtInFrameRect(NTempest::C2Vector(mouseEvent.x, mouseEvent.y))) {
      top->StartMoveOrResizeFrame(frame, mouseEvent, 0);
    } else {
      top->m_mouseCapture = frame;
      frame->OnLayerMouseDown(mouseEvent);
    }

    eaten = 1;
  }

  return !eaten;
}

BOOL CSimpleTop::OnMouseUp(const EVENT_DATA_MOUSE *pMouseData, LPVOID param) {
  CSimpleTop   *top = (CSimpleTop *)param;
  CSimpleFrame *frame = top->m_mouseCapture;
  int           eaten = 0;

  top->m_eventTime = pMouseData->time;
  if (top->m_layout.frame) {
    top->StopMoveOrResizeFrame();
    return FALSE;
  }

  if (frame) {
    CMouseEvent mouseEvent(*pMouseData);

    mouseEvent.SetId(0x400500C9);
    frame->OnLayerMouseUp(mouseEvent);
    eaten = 1;
    if (!mouseEvent.buttonState) {
      top->m_mouseCapture = NULL;
    }
  }

  return !eaten;
}

BOOL CSimpleTop::OnMouseWheel(const EVENT_DATA_MOUSE *pMouseData, LPVOID param) {
  CSimpleTop        *top = (CSimpleTop *)param;
  int                eaten = 0;
  CMouseEvent        mouseEvent(*pMouseData);

  mouseEvent.SetId(0x400500CD);

  NTempest::C2Vector pt;
  top->GetMousePosition(pt);

  UINT strata = NUM_SIMPLEFRAME_DRAWLAYERS;
  while (strata-- && !eaten) {
    CSimpleSortedArray<FRAMEPRIORITY *> *queue;
    FRAMEPRIORITY                      **entry;

    queue = &top->m_eventqueue[SIMPLE_EVENT_MOUSEWHEEL][strata];
    queue->IterateBegin();
    while ((entry = queue->IterateNext()) && !eaten) {
      CSimpleFrame *frame = (*entry)->frame;

      if (frame->TestHitRect(pt)) {
        eaten = frame->OnLayerMouseWheel(mouseEvent);
      }
    }
  }

  return !eaten;
}

BOOL CSimpleTop::OnDisplaySizeChanged(const EVENT_DATA_SIZE *pSizeData, LPVOID param) {
  CSimpleTop *top = (CSimpleTop *)param;
  int (*callback)(const CSizeEvent &) = top->m_displaySizeCallback;

  GxuFontWindowSizeChanged();
#if BUILD_FIXES
  // tigule: window resizing wasn't recalculating text widths without a UI reload, sometimes showing "Logi" instead of "Login"
  for (UINT i = 0; i < NUM_FRAME_STRATA; ++i) {
    for (UINT level = 0; level < top->m_strata[i]->topLevel; ++level) {
      ITERATELIST(CSimpleFrame, top->m_strata[i]->levels[level]->frames, frame) {
        if (!frame->GetParent()) {
          frame->SetLayoutScale(frame->GetLayoutScale(), true);
        }
      }
    }
  }
#endif
  if (callback) {
    CSizeEvent sizeEvent(*pSizeData);

    sizeEvent.SetId(0x40040064);
    callback(sizeEvent);
  }

  return TRUE;
}
