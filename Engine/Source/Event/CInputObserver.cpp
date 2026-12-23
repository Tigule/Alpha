#include "EvtInt.h"

#include "CInputObserver.h"
#include "CMouseEvent.h"
#include <stdio.h>

static const float EVENT_PRIORITY_BELOW_NORMAL = -1.0f;
static const float EVENT_PRIORITY_ABOVE_NORMAL = 1.0f;

static TRefCntPtr<CInputObserver> s_pInputObserver;

void InputObserverInitialize() {
}

void InputObserverDestroy() {
  s_pInputObserver = 0;
}

CInputObserver *CInputObserver::GetInputObserver() {
  if (!s_pInputObserver) {
    s_pInputObserver = NEW(CInputObserver);
  }

  return s_pInputObserver;
}

BOOL CInputObserver::OnChar(const EVENT_DATA_CHAR *pCharEvtData, LPVOID param) {
  CCharEvent charEvent(*pCharEvtData);
  charEvent.SetId(0x40060067);
  ((CInputObserver *)param)->DispatchEvent(charEvent);
  return TRUE;
}

BOOL CInputObserver::OnKeyDown(const EVENT_DATA_KEY *pKeyData, LPVOID param) {
  CKeyEvent keyEvent(*pKeyData);
  keyEvent.SetId(0x40060064);
  ((CInputObserver *)param)->DispatchEvent(keyEvent);
  return TRUE;
}

BOOL CInputObserver::OnKeyRepeat(const EVENT_DATA_KEY *pKeyData, LPVOID param) {
  CKeyEvent keyEvent(*pKeyData);
  keyEvent.SetId(0x40060065);
  ((CInputObserver *)param)->DispatchEvent(keyEvent);
  return TRUE;
}

BOOL CInputObserver::OnKeyUp(const EVENT_DATA_KEY *pKeyData, LPVOID param) {
  CKeyEvent keyEvent(*pKeyData);
  keyEvent.SetId(0x40060066);
  ((CInputObserver *)param)->DispatchEvent(keyEvent);
  return TRUE;
}

BOOL CInputObserver::OnMouseDown(const EVENT_DATA_MOUSE *pMouseData, LPVOID param) {
  CMouseEvent mouseEvent(*pMouseData);
  mouseEvent.SetId(0x400500C8);
  ((CInputObserver *)param)->DispatchEvent(mouseEvent);
  return TRUE;
}

BOOL CInputObserver::OnMouseUp(const EVENT_DATA_MOUSE *pMouseData, LPVOID param) {
  CMouseEvent mouseEvent(*pMouseData);
  mouseEvent.SetId(0x400500C9);
  ((CInputObserver *)param)->DispatchEvent(mouseEvent);
  return TRUE;
}

BOOL CInputObserver::OnMouseMove(const EVENT_DATA_MOUSE *pMouseData, LPVOID param) {
  CMouseEvent mouseEvent(*pMouseData);
  mouseEvent.SetId(0x400500CA);
  ((CInputObserver *)param)->DispatchEvent(mouseEvent);
  return TRUE;
}

BOOL CInputObserver::OnMouseWheel(const EVENT_DATA_MOUSE *pMouseData, LPVOID param) {
  CMouseEvent mouseEvent(*pMouseData);
  mouseEvent.SetId(0x400500CD);
  ((CInputObserver *)param)->DispatchEvent(mouseEvent);
  return TRUE;
}

BOOL CInputObserver::OnMouseMoveRelative(const EVENT_DATA_MOUSE *pMouseData, LPVOID param) {
  CMouseEvent mouseEvent(*pMouseData);
  mouseEvent.SetId(0x400500CB);
  ((CInputObserver *)param)->DispatchEvent(mouseEvent);
  return TRUE;
}

BOOL CInputObserver::OnMouseModeChanged(const EVENT_DATA_MOUSE *pMouseData, LPVOID param) {
  CMouseEvent mouseEvent(*pMouseData);
  mouseEvent.SetId(0x400500CC);
  ((CInputObserver *)param)->DispatchEvent(mouseEvent);
  return TRUE;
}

BOOL CInputObserver::OnIme(const EVENT_DATA_IME *pImeData, LPVOID param) {
  CImeEvent imeEvent(*pImeData);
  imeEvent.SetId(0x40060068);
  ((CInputObserver *)param)->DispatchEvent(imeEvent);
  return TRUE;
}

BOOL CInputObserver::OnWindowSize(const EVENT_DATA_SIZE *pSizeData, LPVOID param) {
  CSizeEvent sizeEvent(*pSizeData);
  sizeEvent.SetId(0x40040064);
  ((CInputObserver *)param)->DispatchEvent(sizeEvent);
  return TRUE;
}

BOOL CInputObserver::OnWindowFocus(const EVENT_DATA_FOCUS *pFocusData, LPVOID param) {
  CFocusEvent focusEvent(*pFocusData);
  focusEvent.SetId(0x40040065);
  ((CInputObserver *)param)->DispatchEvent(focusEvent);
  return TRUE;
}

void CInputObserver::RegisterKeyDown(CObserver *pObs) {
  if (!GetInputObserver()->IsEventRegistered(0x40060064)) {
    EventRegisterEx(EVENT_ID_KEYDOWN, (EVENTHANDLER)OnKeyDown, GetInputObserver(), EVENT_PRIORITY_NORMAL);
  }
  GetInputObserver()->RegisterEvent(0x40060064, 0x40060064, pObs);
}

void CInputObserver::UnregisterKeyDown(CObserver *pObs) {
  GetInputObserver()->UnregisterEvent(0x40060064, pObs);
  if (!GetInputObserver()->IsEventRegistered(0x40060064)) {
    EventUnregisterEx(EVENT_ID_KEYDOWN, (EVENTHANDLER)OnKeyDown, GetInputObserver(), 0xFFFFFFFF);
  }
}

void CInputObserver::RegisterKeyDownRepeating(CObserver *pObs) {
  if (!GetInputObserver()->IsEventRegistered(0x40060065)) {
    EventRegisterEx(EVENT_ID_KEYDOWN_REPEATING, (EVENTHANDLER)OnKeyRepeat, GetInputObserver(), EVENT_PRIORITY_BELOW_NORMAL);
  }
  GetInputObserver()->RegisterEvent(0x40060065, 0x40060065, pObs);
}

void CInputObserver::UnregisterKeyDownRepeating(CObserver *pObs) {
  GetInputObserver()->UnregisterEvent(0x40060065, pObs);
  if (!GetInputObserver()->IsEventRegistered(0x40060065)) {
    EventUnregisterEx(EVENT_ID_KEYDOWN_REPEATING, (EVENTHANDLER)OnKeyRepeat, GetInputObserver(), 0xFFFFFFFF);
  }
}

void CInputObserver::RegisterKeyUp(CObserver *pObs) {
  if (!GetInputObserver()->IsEventRegistered(0x40060066)) {
    EventRegisterEx(EVENT_ID_KEYUP, (EVENTHANDLER)OnKeyUp, GetInputObserver(), EVENT_PRIORITY_BELOW_NORMAL);
  }
  GetInputObserver()->RegisterEvent(0x40060066, 0x40060066, pObs);
}

void CInputObserver::UnregisterKeyUp(CObserver *pObs) {
  GetInputObserver()->UnregisterEvent(0x40060066, pObs);
  if (!GetInputObserver()->IsEventRegistered(0x40060066)) {
    EventUnregisterEx(EVENT_ID_KEYUP, (EVENTHANDLER)OnKeyUp, GetInputObserver(), 0xFFFFFFFF);
  }
}

void CInputObserver::RegisterChar(CObserver *pObs) {
  if (!GetInputObserver()->IsEventRegistered(0x40060067)) {
    EventRegisterEx(EVENT_ID_CHAR, (EVENTHANDLER)OnChar, GetInputObserver(), EVENT_PRIORITY_BELOW_NORMAL);
  }
  GetInputObserver()->RegisterEvent(0x40060067, 0x40060067, pObs);
}

void CInputObserver::UnregisterChar(CObserver *pObs) {
  GetInputObserver()->UnregisterEvent(0x40060067, pObs);
  if (!GetInputObserver()->IsEventRegistered(0x40060067)) {
    EventUnregisterEx(EVENT_ID_CHAR, (EVENTHANDLER)OnChar, GetInputObserver(), 0xFFFFFFFF);
  }
}

void CInputObserver::RegisterMouseDown(CObserver *pObs) {
  if (!GetInputObserver()->IsEventRegistered(0x400500C8)) {
    EventRegisterEx(EVENT_ID_MOUSEDOWN, (EVENTHANDLER)OnMouseDown, GetInputObserver(), EVENT_PRIORITY_ABOVE_NORMAL);
  }
  GetInputObserver()->RegisterEvent(0x400500C8, 0x400500C8, pObs);
}

void CInputObserver::UnregisterMouseDown(CObserver *pObs) {
  GetInputObserver()->UnregisterEvent(0x400500C8, pObs);
  if (!GetInputObserver()->IsEventRegistered(0x400500C8)) {
    EventUnregisterEx(EVENT_ID_MOUSEDOWN, (EVENTHANDLER)OnMouseDown, GetInputObserver(), 0xFFFFFFFF);
  }
}

void CInputObserver::RegisterMouseUp(CObserver *pObs) {
  if (!GetInputObserver()->IsEventRegistered(0x400500C9)) {
    EventRegisterEx(EVENT_ID_MOUSEUP, (EVENTHANDLER)OnMouseUp, GetInputObserver(), EVENT_PRIORITY_BELOW_NORMAL);
  }
  GetInputObserver()->RegisterEvent(0x400500C9, 0x400500C9, pObs);
}

void CInputObserver::UnregisterMouseUp(CObserver *pObs) {
  GetInputObserver()->UnregisterEvent(0x400500C9, pObs);
  if (!GetInputObserver()->IsEventRegistered(0x400500C9)) {
    EventUnregisterEx(EVENT_ID_MOUSEUP, (EVENTHANDLER)OnMouseUp, GetInputObserver(), 0xFFFFFFFF);
  }
}

void CInputObserver::RegisterMouseMove(CObserver *pObs) {
  if (!GetInputObserver()->IsEventRegistered(0x400500CA)) {
    EventRegisterEx(EVENT_ID_MOUSEMOVE, (EVENTHANDLER)OnMouseMove, GetInputObserver(), EVENT_PRIORITY_ABOVE_NORMAL);
  }
  GetInputObserver()->RegisterEvent(0x400500CA, 0x400500CA, pObs);
}

void CInputObserver::UnregisterMouseMove(CObserver *pObs) {
  GetInputObserver()->UnregisterEvent(0x400500CA, pObs);
  if (!GetInputObserver()->IsEventRegistered(0x400500CA)) {
    EventUnregisterEx(EVENT_ID_MOUSEMOVE, (EVENTHANDLER)OnMouseMove, GetInputObserver(), 0xFFFFFFFF);
  }
}

void CInputObserver::RegisterMouseWheel(CObserver *pObs) {
  if (!GetInputObserver()->IsEventRegistered(0x400500CD)) {
    EventRegisterEx(EVENT_ID_MOUSEWHEEL, (EVENTHANDLER)OnMouseWheel, GetInputObserver(), EVENT_PRIORITY_BELOW_NORMAL);
  }
  GetInputObserver()->RegisterEvent(0x400500CD, 0x400500CD, pObs);
}

void CInputObserver::UnregisterMouseWheel(CObserver *pObs) {
  GetInputObserver()->UnregisterEvent(0x400500CD, pObs);
  if (!GetInputObserver()->IsEventRegistered(0x400500CD)) {
    EventUnregisterEx(EVENT_ID_MOUSEWHEEL, (EVENTHANDLER)OnMouseWheel, GetInputObserver(), 0xFFFFFFFF);
  }
}

void CInputObserver::RegisterMouseMoveRelative(CObserver *pObs) {
  if (!GetInputObserver()->IsEventRegistered(0x400500CB)) {
    EventRegisterEx(EVENT_ID_MOUSEMOVE_RELATIVE, (EVENTHANDLER)OnMouseMoveRelative, GetInputObserver(), EVENT_PRIORITY_ABOVE_NORMAL);
  }
  GetInputObserver()->RegisterEvent(0x400500CB, 0x400500CB, pObs);
}

void CInputObserver::UnregisterMouseMoveRelative(CObserver *pObs) {
  GetInputObserver()->UnregisterEvent(0x400500CB, pObs);
  if (!GetInputObserver()->IsEventRegistered(0x400500CB)) {
    EventUnregisterEx(EVENT_ID_MOUSEMOVE_RELATIVE, (EVENTHANDLER)OnMouseMoveRelative, GetInputObserver(), 0xFFFFFFFF);
  }
}

void CInputObserver::RegisterMouseModeChanged(CObserver *pObs) {
  if (!GetInputObserver()->IsEventRegistered(0x400500CC)) {
    EventRegisterEx(EVENT_ID_MOUSEMODE_CHANGED, (EVENTHANDLER)OnMouseModeChanged, GetInputObserver(), EVENT_PRIORITY_BELOW_NORMAL);
  }
  GetInputObserver()->RegisterEvent(0x400500CC, 0x400500CC, pObs);
}

void CInputObserver::UnregisterMouseModeChanged(CObserver *pObs) {
  GetInputObserver()->UnregisterEvent(0x400500CC, pObs);
  if (!GetInputObserver()->IsEventRegistered(0x400500CC)) {
    EventUnregisterEx(EVENT_ID_MOUSEMODE_CHANGED, (EVENTHANDLER)OnMouseModeChanged, GetInputObserver(), 0xFFFFFFFF);
  }
}

void CInputObserver::RegisterIme(CObserver *pObs) {
  if (!GetInputObserver()->IsEventRegistered(0x40060068)) {
    EventRegisterEx(EVENT_ID_IME, (EVENTHANDLER)OnIme, GetInputObserver(), EVENT_PRIORITY_NORMAL);
  }
  GetInputObserver()->RegisterEvent(0x40060068, 0x40060068, pObs);
}

void CInputObserver::UnregisterIme(CObserver *pObs) {
  GetInputObserver()->UnregisterEvent(0x40060068, pObs);
  if (!GetInputObserver()->IsEventRegistered(0x40060068)) {
    EventUnregisterEx(EVENT_ID_IME, (EVENTHANDLER)OnIme, GetInputObserver(), 0xFFFFFFFF);
  }
}

void CInputObserver::RegisterWindowSize(CObserver *pObs) {
  if (!GetInputObserver()->IsEventRegistered(0x40040064)) {
    EventRegisterEx(EVENT_ID_SIZE, (EVENTHANDLER)OnWindowSize, GetInputObserver(), EVENT_PRIORITY_NORMAL);
  }
  GetInputObserver()->RegisterEvent(0x40040064, 0x40040064, pObs);
}

void CInputObserver::UnregisterWindowSize(CObserver *pObs) {
  GetInputObserver()->UnregisterEvent(0x40040064, pObs);
  if (!GetInputObserver()->IsEventRegistered(0x40040064)) {
    EventUnregisterEx(EVENT_ID_SIZE, (EVENTHANDLER)OnWindowSize, GetInputObserver(), 0xFFFFFFFF);
  }
}

void CInputObserver::RegisterWindowFocus(CObserver *pObs) {
  if (!GetInputObserver()->IsEventRegistered(0x40040065)) {
    EventRegisterEx(EVENT_ID_FOCUS, (EVENTHANDLER)OnWindowFocus, GetInputObserver(), EVENT_PRIORITY_NORMAL);
  }
  GetInputObserver()->RegisterEvent(0x40040065, 0x40040065, pObs);
}

void CInputObserver::UnregisterWindowFocus(CObserver *pObs) {
  GetInputObserver()->UnregisterEvent(0x40040065, pObs);
  if (!GetInputObserver()->IsEventRegistered(0x40040065)) {
    EventUnregisterEx(EVENT_ID_FOCUS, (EVENTHANDLER)OnWindowFocus, GetInputObserver(), 0xFFFFFFFF);
  }
}

void CInputObserver::SetMouseMode(MOUSEMODE mode, UINT holdButton) {
  EventSetMouseMode(mode, holdButton);
}
