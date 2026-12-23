#include <winsock2.h>
#include <windows.h>
#include <Base/Base.h>
#include <time.h>

#include "OsGui.h"

#include <Gx/Gx.h>
#include <BLPFile/blp.h>

#include "Input.h"
#include "Debugging.h"

#include <storm.h>
#include <Tempest/cirect.h>
#include <commctrl.h>
#include <malloc.h>
#include <stdio.h>

#pragma pack(push, 2)
class CBasicDlgTemplate {
 public:
  CBasicDlgTemplate(WORD width, WORD height) {
    header.style = 0x80C00004;
    header.dwExtendedStyle = 0;
    header.cdit = 0;
    header.x = 0;
    header.y = 0;
    header.cx = width;
    header.cy = height;
    noMenu = 0;
    noClass = 0;
    noTitle = 0;
  }

  DLGTEMPLATE header;
  WORD        noMenu;
  WORD        noClass;
  WORD        noTitle;
};
#pragma pack(pop)

static HINSTANCE                     sAppInstance = NULL;
static LPVOID                        s_GxDevWindow = NULL;
static TSGrowableArray<COsDialog *>  sDialogs;
static TSGrowableArray<COsMenuBar *> sMenubars;
static int                           sMasterTooltipsEnabled = 1;
static int                           sMenuHotkeysEnabled = 1;
static HWND                          sGlobalTips = NULL;
static LPCSTR const                  OsGuiPointerProp = "OsGuiPointer";

#define OSGUI_CONTROL_ID_BASE 10

enum {
  OSGUI_CALLBACK_MENU = 0,
  OSGUI_CALLBACK_IDLE = 1,
  NUM_OSGUI_CALLBACKS = 2
};

struct OsGuiCallbackInfo {
  void (*function)(const OsGuiCallbackParams &);
  LPVOID userParam;
};
static OsGuiCallbackInfo sCallbacks[2] = {0};
static int               sIdleTimerID = 0;

LPCSTR            ControlClassName[20] = {
    "BUTTON",
    "BUTTON",
    "STATIC",
    "STATIC",
    "EDIT",
    "COMBOBOX",
    "LISTBOX",
    "BUTTON",
    "msctls_progress32",
    "msctls_trackbar32",
    "SysTreeView32",
    "BUTTON",
    "STATIC",
    "msctls_updown32",
    "BUTTON",
    "SysTabControl32",
    "SysListView32",
    "ToolbarWindow32",
    "SCROLLBAR",
    "STATIC"
};

typedef LRESULT (*OSWINDOWPROC)(LPVOID, UINT, WPARAM, LPARAM);
void              OsSetWindowProc(OSWINDOWPROC windowproc);
LRESULT           OsGuiWindowProc(LPVOID _hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
void              OsGuiSetCursor(int inCursor);
void              OsGuiGetCursorPosition(int *outX, int *outY);
void              OsGuiSetWindowRect(LPVOID inWindow, const NTempest::CiRect &inRect);
void              OsGuiSetWindowIcon(LPVOID inWindow, LPCSTR inName);
HICON             sWinCursor(int inCursor);
static HBITMAP    sBitmapFromImageData(int inWidth, int inHeight, LPVOID inData, HDC inDC);
static HBITMAP    sMaskFromImageData(int inWidth, int inHeight, LPVOID inData, HDC inDC);

static HWND sCreateTooltips(HWND inOwner) {
  HWND tips = CreateWindowExA(
      0, TOOLTIPS_CLASSA, 0, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, inOwner, 0,
      sAppInstance, 0
  );
  SetWindowPos(tips, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  SendMessageA(tips, TTM_SETMAXTIPWIDTH, 0, 300);
  SendMessageA(tips, TTM_ACTIVATE, sMasterTooltipsEnabled, 0);
  return tips;
}

static HWND sGetGlobalTips() {
  if (!sGlobalTips) {
    sGlobalTips = sCreateTooltips(0);
  }
  return sGlobalTips;
}

static void sEnableGlobalTips(int inVal) {
  if (sGlobalTips) {
    SendMessageA(sGlobalTips, TTM_ACTIVATE, inVal, 0);
  }
}

static LPVOID sGetOsGuiPointer(HWND hwnd) {
  return GetPropA(hwnd, OsGuiPointerProp);
}

static void sSetOsGuiPointer(HWND hwnd, LPVOID data) {
  SetPropA(hwnd, OsGuiPointerProp, data);
}

static void sRemoveOsGuiPointer(HWND hwnd) {
  RemovePropA(hwnd, OsGuiPointerProp);
}

static void sDoCallback(int inCB, int type, int subtype) {
  VALIDATE2(inCB >= 0 && inCB < NUM_OSGUI_CALLBACKS, return);

  if (sCallbacks[inCB].function) {
    OsGuiCallbackParams params;
    params.type = type;
    params.subType = subtype;
    params.code = 0;
    params.user = sCallbacks[inCB].userParam;
    sCallbacks[inCB].function(params);
  }
}

static void CALLBACK sIdleTimerProc(HWND, UINT, UINT_PTR, DWORD) {
  sDoCallback(1, 0, 0);
}

static void sStartIdle() {
  if (!sIdleTimerID) {
    sIdleTimerID = SetTimer(0, 0, 50, sIdleTimerProc);
  }
}

static void sStopIdle() {
  if (sIdleTimerID) {
    KillTimer(0, sIdleTimerID);
    sIdleTimerID = 0;
  }
}

static int sMenuReal2RawID(int inID) {
  switch (inID) {
    case 1:
      return 64188;
    case 2:
      return 64189;
  }
  return inID;
}

static int sMenuRaw2RealID(int inID) {
  switch (inID) {
    case 64188:
      return 1;
    case 64189:
      return 2;
  }
  return inID;
}

void OsGuiMenuSelect(int menuID, int itemID) {
  PostMessageA(GetActiveWindow(), WM_COMMAND, MAKEWORD(itemID, menuID), 0);
}

static void sWinRectToCiRect(const tagRECT *winRect, NTempest::CiRect *outRect) {
  outRect->l = winRect->left;
  outRect->r = winRect->right;
  outRect->t = winRect->top;
  outRect->b = winRect->bottom;
}

static void sCiRectToWinRect(const NTempest::CiRect *inRect, tagRECT *outRect) {
  outRect->left = inRect->l;
  outRect->right = inRect->r;
  outRect->top = inRect->t;
  outRect->bottom = inRect->b;
}

void OsGuiInitialize() {
  OsSetWindowProc(OsGuiWindowProc);
  INITCOMMONCONTROLSEX initCtrls;
  initCtrls.dwSize = sizeof(initCtrls);
  initCtrls.dwICC = 0x2E;
  BOOL success = InitCommonControlsEx(&initCtrls);
  ASSERT(success);
}

void OsGuiDestroy() {
  OsSetWindowProc(0);
  if (sGlobalTips) {
    DestroyWindow(sGlobalTips);
    sGlobalTips = NULL;
  }
}

void OsGuiSetApplicationInfo(LPVOID inData) {
  sAppInstance = (HINSTANCE)inData;
}

void OsGuiSetMenuCommandCallback(void (*inFunc)(const OsGuiCallbackParams &), LPVOID inParam) {
  sCallbacks[0].function = inFunc;
  sCallbacks[0].userParam = inParam;
}

void OsGuiSetIdleCallback(void (*inFunc)(const OsGuiCallbackParams &), LPVOID inParam) {
  sCallbacks[1].function = inFunc;
  sCallbacks[1].userParam = inParam;
}

BOOL OsGuiProcessMessage(LPVOID inMsgData) {
  MSG *message = (MSG *)inMsgData;

  if (!sAppInstance) {
    return FALSE;
  }

  int handled = 0;
  if (sMenuHotkeysEnabled) {
    for (UINT index = 0; index < sMenubars.Count(); ++index) {
      HACCEL accelTable = (HACCEL)sMenubars[index]->GetAccelerators();
      if (accelTable) {
        HWND menuWindow = (HWND)sMenubars[index]->GetWindow();
        HWND activeWindow = (HWND)OsGuiGetWindow(1);
        BOOL canTranslate = menuWindow == activeWindow;
        if (!canTranslate) {
          COsDialog *dialog = (COsDialog *)sGetOsGuiPointer(activeWindow);
          if (dialog && dialog->HasFlag(0x10)) {
            canTranslate = menuWindow == dialog->GetParentWindow();
          }
        }
        if (canTranslate && TranslateAcceleratorA(menuWindow, accelTable, message)) {
          handled = 1;
          if (message->message != WM_KEYDOWN || message->wParam != VK_DELETE) {
            return TRUE;
          }
          break;
        }
      }
    }
  }

  for (UINT index = 0; index < sDialogs.Count(); ++index) {
    if (sDialogs[index]->ProcessMessage(message)) {
      handled = 1;
      break;
    }
  }

  if (sGlobalTips) {
    SendMessageA((HWND)sGlobalTips, TTM_RELAYEVENT, 0, (LPARAM)message);
  }

  return handled;
}

void OsGuiEnableTooltips(int inVal) {
  if (inVal != sMasterTooltipsEnabled) {
    sMasterTooltipsEnabled = inVal;
    sEnableGlobalTips(inVal);
    for (UINT i = 0; i < sDialogs.Count(); ++i) {
      sDialogs[i]->EnableTooltips(sMasterTooltipsEnabled);
    }
  }
}

void OsGuiEnableMenuHotkeys(int inVal) {
  sMenuHotkeysEnabled = inVal;
}

static int sKeyToVirtKey(int key) {
  if ((key >= '0' && key <= 'Z')) {
    return key;
  }
  if (key >= 768 && key <= 779) {
    return key - 656;
  }
  if (key >= 258 && key <= 266) {
    return key - 161;
  }
  switch (key) {
    case 0:
      return VK_SHIFT;
    case 1:
      return VK_CONTROL;
    case 2:
      return VK_MENU;
    case 32:
      return VK_SPACE;
    case 256:
      return 0xC0;
    case 512:
      return VK_ESCAPE;
    case 513:
      return VK_RETURN;
    case 514:
      return VK_BACK;
    case 515:
      return VK_TAB;
    case 516:
      return VK_LEFT;
    case 517:
      return VK_UP;
    case 518:
      return VK_RIGHT;
    case 519:
      return VK_DOWN;
    case 520:
      return VK_INSERT;
    case 521:
      return VK_DELETE;
    case 522:
      return VK_HOME;
    case 523:
      return VK_END;
    case 524:
      return VK_PRIOR;
    case 525:
      return VK_NEXT;
    case 526:
      return VK_CAPITAL;
    case 527:
      return VK_NUMLOCK;
    case 528:
      return VK_SCROLL;
    case 529:
      return VK_PAUSE;
    case 530:
      return VK_SNAPSHOT;
    default:
      ASSERT(0);
      return -1;
  }
}

static void sHotkeyToAccel(OsGuiMenuHotkey *hotkey, tagACCEL *accel) {
  accel->fVirt = FVIRTKEY;
  if (hotkey->modKeyID & 2) {
    accel->fVirt |= FCONTROL;
  }
  if (hotkey->modKeyID & 1) {
    accel->fVirt |= FSHIFT;
  }
  if (hotkey->modKeyID & 4) {
    accel->fVirt |= FALT;
  }
  accel->key = (WORD)sKeyToVirtKey(hotkey->keyID);
}

static void sGetHotkeyText(int keyID, int modID, char *buf, int bufSize) {
  char modText[20];
  *buf = 0;
  modText[0] = 0;
  if (modID & 2) {
    SStrPack(modText, "Ctrl+", sizeof(modText));
  }
  if (modID & 1) {
    SStrPack(modText, "Shift+", sizeof(modText));
  }
  if (modID & 4) {
    SStrPack(modText, "Alt+", sizeof(modText));
  }

  char keyText[50];
  keyText[0] = 0;
  if ((keyID >= '0' && keyID <= '9') || (keyID >= 'A' && keyID <= 'Z')) {
    keyText[0] = (char)keyID;
    keyText[1] = 0;
  } else if (keyID >= 768 && keyID <= 779) {
    SStrPrintf(keyText, sizeof(keyText), "F%1d", keyID - 767);
  } else {
    switch (keyID) {
      case 32:
        SStrCopy(keyText, "Space", sizeof(keyText));
        break;
      case 274:
        SStrCopy(keyText, "[", sizeof(keyText));
        break;
      case 275:
        SStrCopy(keyText, "]", sizeof(keyText));
        break;
      case 512:
        SStrCopy(keyText, "Esc", sizeof(keyText));
        break;
      case 513:
        SStrCopy(keyText, "Enter", sizeof(keyText));
        break;
      case 514:
        SStrCopy(keyText, "Backspace", sizeof(keyText));
        break;
      case 515:
        SStrCopy(keyText, "Tab", sizeof(keyText));
        break;
      case 521:
        SStrCopy(keyText, "Delete", sizeof(keyText));
        break;
      case 517:
        SStrCopy(keyText, "Up", sizeof(keyText));
        break;
      case 519:
        SStrCopy(keyText, "Down", sizeof(keyText));
        break;
      case 516:
        SStrCopy(keyText, "Left", sizeof(keyText));
        break;
      case 518:
        SStrCopy(keyText, "Right", sizeof(keyText));
        break;
      default:
        SStrCopy(keyText, "Unknown", sizeof(keyText));
        break;
    }
  }
  if (keyText[0]) {
    SStrPrintf(buf, bufSize, "%s%s", modText, keyText);
  }
}

static int sNCodeToItemCode(int nCode, int ctrlType) {
  struct OsGuiCodeTranslation {
    int ctrlType;
    int winCode;
    int osGuiCode;
  };

  static const OsGuiCodeTranslation table[18] = {
      { 0,    0,  0},
      { 1,    0,  0},
      { 4,  768,  2},
      { 4,  512, 13},
      { 5,    1,  2},
      { 6,    1,  2},
      { 6,    2,  1},
      { 7,    0,  2},
      {10, -402,  2},
      {10,   -3,  1},
      {10, -411,  8},
      {10,   -7, 14},
      {10,   -8, 13},
      {11,    0,  0},
      {13,    4,  2},
      {14,    0,  2},
      {15, -551,  2},
      {16,   -3,  1}
  };

  for (UINT i = 0; i < sizeof(table) / sizeof(table[0]); ++i) {
    if (ctrlType == table[i].ctrlType && nCode == table[i].winCode) {
      return table[i].osGuiCode;
    }
  }
  return -1;
}

static int sHandleDrawItem(LPARAM lParam) {
  DRAWITEMSTRUCT *draw = (DRAWITEMSTRUCT *)lParam;
  COsControl     *control = (COsControl *)sGetOsGuiPointer(draw->hwndItem);
  if (!control) {
    return 0;
  }

  UINT state = 0;
  if (draw->itemState & ODS_DISABLED) {
    state |= 1;
  }
  if (draw->itemState & ODS_FOCUS) {
    state |= 2;
  }
  if (draw->itemState & ODS_SELECTED) {
    state |= 4;
  }

  NTempest::CiRect drawRect;
  sWinRectToCiRect(&draw->rcItem, &drawRect);
  return control->OnDraw(draw->hDC, state, drawRect);
}

static LPVOID sHandleCtlColor(WPARAM wParam, LPARAM lParam) {
  COsControl *control = (COsControl *)sGetOsGuiPointer((HWND)lParam);
  if (!control) {
    return NULL;
  }
  return control->OnSetColors((LPVOID)wParam);
}

static INT_PTR CALLBACK sDlgProc(HWND hdlg, UINT msg, WPARAM wParam, LPARAM lParam) {
  COsDialog *dialog = (COsDialog *)sGetOsGuiPointer(hdlg);
  switch (msg) {
    case WM_ACTIVATE:
      if (dialog && LOWORD(wParam)) {
        return dialog->OnEvent(-1, 18, 0);
      }
      return 0;
    case WM_CLOSE:
      if (dialog) {
        return dialog->OnEvent(-1, 6, 0);
      }
      return 0;
    case WM_SIZE:
      if (dialog) {
        return dialog->OnEvent(-1, 7, 0);
      }
      return 0;
    case WM_GETMINMAXINFO:
      if (dialog) {
        int minX;
        int minY;
        dialog->GetMinSize(&minX, &minY);
        MINMAXINFO *minMaxInfo = (MINMAXINFO *)lParam;
        if (minX != -1) {
          minMaxInfo->ptMinTrackSize.x = minX;
        }
        if (minY != -1) {
          minMaxInfo->ptMinTrackSize.y = minY;
        }
      }
      return 0;
    case WM_DRAWITEM:
      return sHandleDrawItem(lParam);
    case WM_NOTIFY: {
      NMHDR      *notify = (NMHDR *)lParam;
      COsControl *control = (COsControl *)sGetOsGuiPointer(notify->hwndFrom);
      if (control) {
        return control->OnNotify(notify->code, notify);
      }
      return 0;
    }
    case WM_ENTERIDLE:
      sDoCallback(1, 0, 0);
      return 0;
    case WM_HSCROLL:
    case WM_VSCROLL:
      if (lParam) {
        COsControl *control = (COsControl *)sGetOsGuiPointer((HWND)lParam);
        if (control) {
          return control->OnScroll(wParam);
        }
      }
      return 0;
    case WM_CONTEXTMENU: {
      int x = LOWORD(lParam);
      int y = HIWORD(lParam);
      if ((HWND)wParam == hdlg && dialog) {
        return dialog->OnContextMenu(x, y);
      } else {
        COsControl *control = (COsControl *)sGetOsGuiPointer((HWND)wParam);
        if (control) {
          return control->OnContextMenu(x, y);
        }
      }
      return 0;
    }
    case WM_COMMAND:
      if (!lParam) {
        if (wParam == IDOK || wParam == IDCANCEL) {
          if (!dialog) {
            return 0;
          }
          int         accept = wParam == IDOK;
          COsControl *control = dialog->FindControl(GetFocus());
          if (control && (accept ? control->OnReturn() : control->OnEscape())) {
            return 1;
          }
          return accept ? dialog->OnAccept() : dialog->OnCancel();
        }
        if (dialog && GetMenu((HWND)dialog->GetHandle())) {
          int command = sMenuRaw2RealID(LOWORD(wParam));
          return dialog->OnEvent(-2, command, 0);
        }
        return 0;
      } else {
        COsControl *control = (COsControl *)sGetOsGuiPointer((HWND)lParam);
        if (control) {
          return control->OnCommand(wParam);
        }
        return 0;
      }
    case WM_INITDIALOG:
      return 1;
    case WM_CTLCOLORBTN:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORSCROLLBAR:
    case WM_CTLCOLORSTATIC:
      return (INT_PTR)sHandleCtlColor(wParam, lParam);
    case WM_LBUTTONDOWN:
      if (dialog) {
        return dialog->OnMouseDown();
      }
      return 0;
    case WM_LBUTTONUP:
      if (dialog) {
        return dialog->OnMouseUp();
      }
      return 0;
    case WM_MOUSEMOVE:
      if (dialog) {
        dialog->OnMouseMove(LOWORD(lParam), HIWORD(lParam));
      }
      return 0;
    case 0x20A: {
      COsControl *control = dialog->FindControl(GetFocus());
      if (control) {
        control->OnMouseWheel((short)HIWORD(wParam) / 120);
      }
      return 0;
    }
    case WM_ENTERMENULOOP:
    case WM_ENTERSIZEMOVE:
      sStartIdle();
      return 0;
    case WM_EXITMENULOOP:
    case WM_EXITSIZEMOVE:
      sStopIdle();
      return 0;
    case WM_MOUSELEAVE:
      if (dialog) {
        dialog->OnMouseLeave();
      }
      return 0;
  }
  return 0;
}

static BOOL CALLBACK sDisableWindow(HWND hwnd, LPARAM param) {
  TSGrowableArray<LPVOID> *windows = (TSGrowableArray<LPVOID> *)param;
  if ((HINSTANCE)GetWindowLongPtrA(hwnd, GWLP_HINSTANCE) != sAppInstance)
    return TRUE;
  if (IsWindowEnabled(hwnd)) {
    EnableWindow(hwnd, FALSE);
    *windows->New() = hwnd;
  }
  return TRUE;
}

static INT_PTR CALLBACK sEditBoxProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
static INT_PTR CALLBACK sDividerProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

COsControl::COsControl(COsDialog *inDialog, int inType, short inID, UINT inFlags) {
  mDialog = inDialog;
  Initialize(mDialog->GetHandle(), inType, inID, inFlags);
  mDialog->AddControl(this);
}

COsControl::COsControl(LPVOID inWindow, int inType, short inID, UINT inFlags) {
  mDialog = NULL;
  Initialize(inWindow, inType, inID, inFlags);
}

COsControl::~COsControl() {
  if (!mDialog) {
    sRemoveOsGuiPointer((HWND)mHandle);
    DestroyWindow((HWND)mHandle);
  }
  DELIFUSED(mContextMenu);
}

void COsControl::GetTextSize(LPCSTR inText, int *outW, int *outH) {
  HDC     dc = GetDC((HWND)mHandle);
  HFONT oldFont = (HFONT)SelectObject(dc, (HFONT)SendMessageA((HWND)mHandle, WM_GETFONT, 0, 0));
  SIZE  size;
  int   textLen = SStrLen(inText);
  GetTextExtentPoint32A(dc, inText, textLen, &size);
  SelectObject(dc, oldFont);
  ReleaseDC((HWND)mHandle, dc);
  *outW = size.cx;
  if (outH) {
    *outH = size.cy;
  }
}

void COsControl::GetTextSize(int *outW, int *outH) {
  char text[MAX_PATH];
  GetText(text, sizeof(text));
  GetTextSize(text, outW, outH);
}

COsMenu::COsMenu(BYTE inID, LPCSTR inTitle) {
  SStrCopy(mTitle, inTitle, 0x7FFFFFFF);
  mMenuHandle = CreateMenu();
  mID = inID;
}

COsMenu::COsMenu() {
  mTitle[0] = 0;
  mID = 0xFF;
  mMenuHandle = CreatePopupMenu();
}

COsMenu::~COsMenu() {
  DestroyMenu((HMENU)mMenuHandle);
}

void COsMenu::Clear() {
  int count = GetNumItems();
  while (count-- > 0) {
    RemoveItem(0);
  }
}

void COsMenu::RemoveItem(int inPos) {
  DeleteMenu((HMENU)mMenuHandle, inPos, MF_BYPOSITION);
  RemoveHotkey(inPos);
}

int COsMenu::GetNumItems() {
  return GetMenuItemCount((HMENU)mMenuHandle);
}

BOOL COsMenu::GetHotkey(int inPos, OsGuiMenuHotkey *outHotkey) {
  ASSERT(inPos >= 0 && inPos < (int) mHotkeys.Count());
  if (mHotkeys[inPos].keyID == -1) {
    return FALSE;
  }
  *outHotkey = mHotkeys[inPos];
  return TRUE;
}

void COsMenu::AddHotkey(int inPos) {
  mHotkeys.New();
  for (int i = mHotkeys.Count() - 1; i > inPos; --i) {
    mHotkeys[i] = mHotkeys[i - 1];
  }
  mHotkeys[inPos].keyID = -1;
}

void COsMenu::RemoveHotkey(int inPos) {
  int numKeys = mHotkeys.Count();
  for (int i = inPos; i < numKeys - 1; ++i) {
    mHotkeys[i] = mHotkeys[i + 1];
  }
  mHotkeys.SetCount(numKeys - 1);
}

void COsMenu::AppendHotkeyText(char *inText, const OsGuiMenuHotkey &inHotkey) {
  char keyText[52];
  sGetHotkeyText(inHotkey.keyID, inHotkey.modKeyID, keyText, 50);
  SStrPack(inText, "\t", 0x7FFFFFFF);
  SStrPack(inText, keyText, 0x7FFFFFFF);
}

void COsMenu::AddTextItem(int inPos, LPCSTR inText, OsGuiMenuHotkey *inHotkey) {
  char itemText[MAX_PATH];
  SStrCopy(itemText, inText, 0x7FFFFFFF);
  if (inHotkey) {
    AppendHotkeyText(itemText, *inHotkey);
  }

  MENUITEMINFOA menuInfo;
  menuInfo.cbSize = sizeof(menuInfo);
  menuInfo.fMask = MIIM_TYPE | MIIM_ID;
  menuInfo.fType = MFT_STRING;
  menuInfo.dwTypeData = itemText;
  menuInfo.wID = sMenuReal2RawID((mID << 8) | inPos);
  InsertMenuItemA((HMENU)mMenuHandle, inPos, TRUE, &menuInfo);

  AddHotkey(inPos);
  if (inHotkey) {
    mHotkeys[inPos] = *inHotkey;
  }
}

void COsMenu::AddSubMenu(int inPos, LPCSTR inTitle, COsMenu *inMenu) {
  AddTextItem(inPos, inTitle, 0);

  MENUITEMINFOA menuInfo;
  menuInfo.cbSize = sizeof(menuInfo);
  menuInfo.fMask = MIIM_SUBMENU;
  menuInfo.hSubMenu = (HMENU)inMenu->GetMenuHandle();
  SetMenuItemInfoA((HMENU)mMenuHandle, inPos, TRUE, &menuInfo);
  AddHotkey(inPos);
}

void COsMenu::AddSeparator(int inPos) {
  MENUITEMINFOA menuInfo;
  menuInfo.cbSize = sizeof(menuInfo);
  menuInfo.fMask = MIIM_TYPE | MIIM_ID;
  menuInfo.fType = MFT_SEPARATOR;
  menuInfo.wID = 0xFFFF;
  InsertMenuItemA((HMENU)mMenuHandle, inPos, TRUE, &menuInfo);
  AddHotkey(inPos);
}

void COsMenu::EnableItem(int inPos, int inVal) {
  MENUITEMINFOA menuInfo;
  menuInfo.cbSize = sizeof(menuInfo);
  menuInfo.fMask = MIIM_STATE;
  GetMenuItemInfoA((HMENU)mMenuHandle, inPos, TRUE, &menuInfo);
  if (inVal) {
    menuInfo.fState &= ~(MFS_DISABLED | MFS_GRAYED);
  } else {
    menuInfo.fState |= MFS_DISABLED | MFS_GRAYED;
  }
  SetMenuItemInfoA((HMENU)mMenuHandle, inPos, TRUE, &menuInfo);
}

void COsMenu::CheckItem(int inPos, int inVal) {
  MENUITEMINFOA menuInfo;
  menuInfo.cbSize = sizeof(menuInfo);
  menuInfo.fMask = MIIM_STATE;
  GetMenuItemInfoA((HMENU)mMenuHandle, inPos, TRUE, &menuInfo);
  if (inVal) {
    menuInfo.fState |= MFS_CHECKED;
  } else {
    menuInfo.fState &= ~MFS_CHECKED;
  }
  SetMenuItemInfoA((HMENU)mMenuHandle, inPos, TRUE, &menuInfo);
}

void COsMenu::SetItemText(int inPos, LPCSTR inText) {
  char itemText[MAX_PATH];
  char oldText[MAX_PATH];
  SStrCopy(itemText, inText, 0x7FFFFFFF);
  OsGuiMenuHotkey hotkey;
  if (GetHotkey(inPos, &hotkey)) {
    AppendHotkeyText(itemText, hotkey);
  }

  MENUITEMINFOA menuInfo;
  menuInfo.cbSize = sizeof(menuInfo);
  menuInfo.fMask = 0x40;
  menuInfo.dwTypeData = oldText;
  menuInfo.cch = sizeof(oldText);
  GetMenuItemInfoA((HMENU)mMenuHandle, inPos, TRUE, &menuInfo);
  if (SStrCmp(oldText, itemText, 0x7FFFFFFF)) {
    menuInfo.dwTypeData = itemText;
    SetMenuItemInfoA((HMENU)mMenuHandle, inPos, TRUE, &menuInfo);
  }
}

COsMenuBar::COsMenuBar(LPVOID inWindowHandle) {
  mWindowHandle = inWindowHandle;
  mMenuBarHandle = CreateMenu();
  SetMenu((HWND)mWindowHandle, (HMENU)mMenuBarHandle);
  mAccelerators = NULL;
  *sMenubars.New() = this;
}

COsMenuBar::~COsMenuBar() {
  DestroyMenu((HMENU)mMenuBarHandle);
  if (mAccelerators) {
    DestroyAcceleratorTable((HACCEL)mAccelerators);
  }

  int id = -1;
  for (int i = 0; i < (int)sMenubars.Count(); ++i) {
    if (sMenubars[i] == this) {
      id = i;
      break;
    }
  }
  ASSERT(id != -1);
  UINT last = sMenubars.Count() - 1;
  sMenubars[id] = sMenubars[last];
  sMenubars.SetCount(last);
}

void COsMenuBar::Set(TSGrowableArray<COsMenu *> &inMenus) {
  int count = inMenus.Count();
  mMenus.Set(count, inMenus.Ptr());
  for (int i = 0; i < count; ++i) {
    COsMenu      *menu = mMenus[i];
    MENUITEMINFOA menuInfo;
    menuInfo.cbSize = sizeof(menuInfo);
    menuInfo.fMask = MIIM_TYPE;
    menuInfo.fType = MFT_STRING;
    menuInfo.dwTypeData = menu->GetTitle();
    InsertMenuItemA((HMENU)mMenuBarHandle, i, TRUE, &menuInfo);
    menuInfo.fMask = MIIM_SUBMENU;
    menuInfo.hSubMenu = (HMENU)menu->GetMenuHandle();
    SetMenuItemInfoA((HMENU)mMenuBarHandle, i, TRUE, &menuInfo);
  }
  UpdateAccelerators();
  Refresh();
}

void COsMenuBar::UpdateAccelerators() {
  if (mAccelerators) {
    DestroyAcceleratorTable((HACCEL)mAccelerators);
    mAccelerators = NULL;
  }

  TSGrowableArray<ACCEL> accels;
  for (int index = 0; index < (int)mMenus.Count(); ++index) {
    COsMenu *menu = mMenus[index];
    for (int m = 0; m < menu->GetNumItems(); ++m) {
      OsGuiMenuHotkey hotkey;
      if (menu->GetHotkey(m, &hotkey)) {
        ACCEL accEntry;
        sHotkeyToAccel(&hotkey, &accEntry);
        accEntry.cmd = (WORD)((menu->GetID() << 8) | m);
        *accels.New() = accEntry;
      }
    }
  }

  if (accels.Count() > 0) {
    mAccelerators = CreateAcceleratorTableA(accels.Ptr(), accels.Count());
    ASSERT(mAccelerators != 0);
  }
}

void COsMenuBar::Refresh() {
  DrawMenuBar((HWND)mWindowHandle);
}

COsDialog::COsDialog(LPVOID inWindowHandle, UINT inFlags) {
  mCallback = NULL;
  mCallbackParam = NULL;
  mTooltips = NULL;
  mCancelButton = NULL;
  mTrackMouse = 0;
  mTooltipsEnabled = sMasterTooltipsEnabled;
  mMinSize.x = -1;
  mMinSize.y = -1;
  mContextMenu = NULL;
  mContextMenuEnabled = 1;
  mFlags = inFlags;

  CBasicDlgTemplate dlgTemplate(10, 10);
  if (inFlags & 0x2) {
    dlgTemplate.header.style = 0x00CF0000;
  }
  if (inFlags & 0x1) {
    dlgTemplate.header.style |= 0x00040000;
  }
  if (inFlags & 0x8) {
    dlgTemplate.header.style |= 0x00080000;
  }

  ASSERT(sAppInstance != 0);
  mHandle = CreateDialogIndirectParamA(sAppInstance, &dlgTemplate.header, (HWND)inWindowHandle, sDlgProc, 0);
  sSetOsGuiPointer((HWND)mHandle, this);
  *sDialogs.New() = this;
  ApplyModality(1);
}

COsDialog::~COsDialog() {
  ApplyModality(0);

  UINT i;
  for (i = 0; i < mControls.Count(); ++i) {
    DeleteControl(mControls[i]);
  }
  mControls.Clear();

  DELIFUSED(mContextMenu);
  if (mTooltips) {
    DestroyWindow((HWND)mTooltips);
  }
  sRemoveOsGuiPointer((HWND)mHandle);
  DestroyWindow((HWND)mHandle);

  int id = -1;
  for (i = 0; i < sDialogs.Count(); ++i) {
    if (sDialogs[i] == this) {
      id = i;
      break;
    }
  }
  ASSERT(id != -1);
  UINT last = sDialogs.Count() - 1;
  sDialogs[id] = sDialogs[last];
  sDialogs.SetCount(last);
}

void COsDialog::ApplyModality(int inVal) {
  if (inVal) {
    VALIDATE2(mDisabledWindows.Count() == 0, return);
    if (mFlags & 0x4) {
      HWND parent = (HWND)GetParentWindow();
      if (parent) {
        sDisableWindow(parent, (LPARAM)&mDisabledWindows);
      }
    }
  } else {
    for (UINT i = 0; i < mDisabledWindows.Count(); ++i) {
      EnableWindow((HWND)mDisabledWindows[i], TRUE);
    }
    mDisabledWindows.Clear();
  }
}

LPVOID COsDialog::GetParentWindow() {
  return GetParent((HWND)mHandle);
}

LPVOID COsDialog::GetTooltips() {
  if (!mTooltips) {
    mTooltips = sCreateTooltips((HWND)mHandle);
  }
  return mTooltips;
}

void COsDialog::EnableTooltips(int inVal) {
  mTooltipsEnabled = inVal;
  if (mTooltips) {
    SendMessageA((HWND)mTooltips, TTM_ACTIVATE, inVal, 0);
  }
}

void COsDialog::AddControl(COsControl *inControl) {
  *mControls.New() = inControl;
  HWND parent = GetParent((HWND)inControl->GetHandle());
  if (parent != mHandle) {
    SetParent((HWND)inControl->GetHandle(), (HWND)mHandle);
  }
}

int COsDialog::FindControl(COsControl *inControl) {
  for (UINT i = 0; i < mControls.Count(); ++i) {
    if (mControls[i] == inControl) {
      return i;
    }
  }
  return -1;
}

void COsDialog::DeleteControl(COsControl *inControl) {
  DetachControl(inControl);
  inControl->OnDestroy();
  sRemoveOsGuiPointer((HWND)inControl->mHandle);
  DestroyWindow((HWND)inControl->mHandle);
  DEL(inControl);
}

void COsDialog::DetachControl(COsControl *inControl) {
  int index = FindControl(inControl);
  if (index != -1) {
    UINT last = mControls.Count() - 1;
    mControls[index] = mControls[last];
    mControls.SetCount(last);
  }
}

COsControl *COsDialog::FindControl(LPVOID inHandle) {
  for (UINT i = 0; i < mControls.Count(); ++i) {
    if (mControls[i]->IsHandleFromControl(inHandle)) {
      return mControls[i];
    }
  }
  return NULL;
}

int COsDialog::ProcessMessage(LPVOID inMsgData) {
  MSG        *message = (MSG *)inMsgData;
  COsControl *control;

  if (message->wParam == VK_ESCAPE && message->message == WM_KEYDOWN) {
    control = FindControl(message->hwnd);
    if (control && control->GetType() == 4 && (GetWindowLongA((HWND)control->GetHandle(), GWL_STYLE) & 0x04)) {
      return OnCancel();
    }
  }

  if (message->message == WM_CHAR) {
    control = FindControl(message->hwnd);
    if (control) {
      char c = (char)message->wParam;
      int  allowed;

      if (control->GetType() == 4) {
        allowed = ((COsEditBox *)control)->IsCharacterAllowed(c);
      } else if (control->GetType() == 10) {
        allowed = ((COsTreeView *)control)->IsCharacterAllowed(c);
      } else {
        allowed = 1;
      }

      if (!allowed) {
        OsGuiBeep();
        return 1;
      }
    }
  }

  if (message->wParam == VK_RETURN && message->message == WM_KEYDOWN) {
    control = FindControl(message->hwnd);

    if (control && (control->GetType() == 6 || control->GetType() == 10 || control->GetType() == 16) && control->OnReturn()) {
      return 1;
    }
  }

  if (IsInFront() && message->wParam == VK_TAB && message->message == WM_KEYDOWN && OsGuiIsModifierKeyDown(0) && OnControlTab()) {
    return 1;
  }

  return IsDialogMessageA((HWND)mHandle, message);
}

void COsDialog::CheckEvents() {
  MSG message;
  if (PeekMessageA(&message, 0, 0, 0, PM_NOREMOVE)) {
    GetMessageA(&message, 0, 0, 0);
    ProcessMessage(&message);
  }
}

void COsDialog::SetTrackMouse(int inVal) {
  mTrackMouse = inVal;
  if (inVal) {
    mMouseInside = IsMouseInside();
    mNeedNewTrack = TRUE;
  }
}

BOOL COsDialog::IsMouseInside() {
  POINT cursPoint;
  RECT  dlgRect;
  return GetCursorPos(&cursPoint) && GetWindowRect((HWND)mHandle, &dlgRect) && cursPoint.x > dlgRect.left &&
         cursPoint.x < dlgRect.right && cursPoint.y > dlgRect.top && cursPoint.y < dlgRect.bottom;
}

void COsDialog::SetCallback(void (*inFunc)(const OsGuiCallbackParams &), LPVOID inParam) {
  mCallback = inFunc;
  mCallbackParam = inParam;
}

void COsDialog::BringToFront() {
  HWND window = GetWindow((HWND)mHandle, 6);
  if (!window) {
    window = (HWND)mHandle;
  }
  OsGuiBringWindowToFront(window);
}

BOOL COsDialog::IsInFront() {
  return GetHandle() == OsGuiGetWindow(2);
}

void COsDialog::SetInputFocus() {
  SetFocus((HWND)mHandle);
}

void COsDialog::Show(int inVal) {
  ShowWindow((HWND)mHandle, inVal ? SW_SHOW : SW_HIDE);
}

BOOL COsDialog::IsShowing() {
  return IsWindowVisible((HWND)mHandle);
}

BOOL COsDialog::IsEnabled() {
  return IsWindowEnabled((HWND)mHandle);
}

void COsDialog::SetRedraw(int inVal) {
  SendMessageA((HWND)mHandle, WM_SETREDRAW, inVal, 0);
}

void COsDialog::Refresh(int inErase) {
  if (IsShowing()) {
    InvalidateRect((HWND)mHandle, 0, inErase);
  }
}

void COsDialog::SetPosition(int inX, int inY) {
  SetWindowPos((HWND)mHandle, 0, inX, inY, 0, 0, SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOSIZE);
}

void COsDialog::GetPosition(int *outX, int *outY, int inClient) {
  WINDOWINFO wInfo;
  wInfo.cbSize = sizeof(wInfo);
  GetWindowInfo((HWND)mHandle, &wInfo);
  if (inClient) {
    *outX = wInfo.rcClient.left;
    *outY = wInfo.rcClient.top;
  } else {
    *outX = wInfo.rcWindow.left;
    *outY = wInfo.rcWindow.top;
  }
}

void COsDialog::SetSize(int inW, int inH) {
  SetWindowPos((HWND)mHandle, 0, 0, 0, inW, inH, SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOMOVE);
}

void COsDialog::GetSize(int *outW, int *outH, int inClientOnly) {
  NTempest::CiRect rect = OsGuiGetWindowRect(mHandle, inClientOnly);
  *outW = rect.r - rect.l;
  *outH = rect.b - rect.t;
}

void COsDialog::SetMinSize(int inW, int inH) {
  mMinSize.x = inW;
  mMinSize.y = inH;
}

BOOL COsDialog::GetMinSize(int *outW, int *outH) {
  *outW = mMinSize.x;
  *outH = mMinSize.y;
  return mMinSize.x > -1 || mMinSize.y > -1;
}

void COsDialog::SetTitle(LPCSTR inText) {
  SetWindowTextA((HWND)mHandle, inText);
}

BOOL COsDialog::OnAccept() {
  return TRUE;
}

int COsDialog::OnCancel() {
  if (mCancelButton && !mCancelButton->OnEvent(mCancelButton->GetID(), 0, 0)) {
    return OnEvent(mCancelButton->GetID(), 0, 0);
  }

  return 1;
}

BOOL COsDialog::OnMouseDown() {
  for (UINT i = 0; i < mControls.Count(); ++i) {
    mControls[i]->OnMouseDown();
  }
  return FALSE;
}

BOOL COsDialog::OnMouseUp() {
  for (UINT i = 0; i < mControls.Count(); ++i) {
    mControls[i]->OnMouseUp();
  }
  return FALSE;
}

int COsDialog::OnMouseLeave() {
  if (mTrackMouse) {
    BOOL wasInside = mMouseInside;
    mNeedNewTrack = TRUE;
    mMouseInside = IsMouseInside();
    if (!mMouseInside && wasInside) {
      return OnEvent(-1, 4, 0);
    }
  }
  return 0;
}

BOOL COsDialog::OnMouseMove(int inX, int inY) {
  for (UINT i = 0; i < mControls.Count(); ++i) {
    mControls[i]->OnMouseMove(inX, inY);
  }

  if (!mTrackMouse) {
    return FALSE;
  }

  BOOL wasInside = mMouseInside;
  mMouseInside = IsMouseInside();
  if (mNeedNewTrack) {
    TRACKMOUSEEVENT trackInfo;
    trackInfo.cbSize = sizeof(trackInfo);
    trackInfo.dwFlags = TME_LEAVE;
    trackInfo.hwndTrack = (HWND)mHandle;
    BOOL success = _TrackMouseEvent(&trackInfo);
    ASSERT(success);
    mNeedNewTrack = FALSE;
  }

  if (mMouseInside && !wasInside) {
    return OnEvent(-1, 3, 0);
  }
  return FALSE;
}

BOOL COsDialog::OnEvent(int inItemID, int inNotifyCode, int inCode) {
  if (mCallback) {
    OsGuiCallbackParams params;

    params.type = inItemID;
    params.subType = inNotifyCode;
    params.code = inCode;
    params.user = mCallbackParam;
    mCallback(params);
  }

  return TRUE;
}

BOOL COsDialog::OnControlTab() {
  int         controlCount = (int)mControls.Count();
  COsControl *control = NULL;

  for (int index = 0; index < controlCount; ++index) {
    if (mControls[index]->GetType() == 15) {
      control = mControls[index];
      break;
    }
  }

  if (!control) {
    return FALSE;
  }
  return ((COsTabControl *)control)->OnControlTab();
}

void COsDialog::SetContextMenu(COsMenu *inMenu) {
  DELIFUSED(mContextMenu);
  mContextMenu = inMenu;
  ASSERT(mContextMenu->GetID() == 0xFF);
}

int COsDialog::OnContextMenu(int inX, int inY) {
  if (!mContextMenuEnabled || !mContextMenu) {
    return 0;
  }

  int itemID =
      TrackPopupMenu((HMENU)mContextMenu->GetMenuHandle(), TPM_RETURNCMD | TPM_NONOTIFY, inX, inY, 0, (HWND)mHandle, 0);
  return itemID ? OnEvent(-3, itemID | 0xFFFF0000, 0) : 0;
}

BOOL COsDialog::HasFlag(UINT inFlag) {
  return (mFlags & inFlag) != 0;
}

BOOL COsDialog::CanDoClipboardAction(int inAction) {
  COsControl *control = FindControl(GetFocus());
  return control ? control->CanDoClipboardAction(inAction) : 0;
}

BOOL COsDialog::DoClipboardAction(int inAction) {
  COsControl *control = FindControl(GetFocus());
  return control ? control->DoClipboardAction(inAction) : 0;
}

static const UINT ControlStyles[20] = {0x00010000, 0x00000080, 0x00000100, 0x0000010E, 0x00810080, 0x00210003, 0x00A10001,
                                       0x00010006, 0x00800001, 0x00000001, 0x00810033, 0x0000000B, 0x00000007, 0x00000020,
                                       0x00000009, 0x00000000, 0x00A1000D, 0x00001100, 0x00000000, 0x00040100};
static const UINT ControlStylesExt[20] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const UINT ControlFont[20] = {0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

void COsControl::Initialize(LPVOID inWindow, int inType, short inID, UINT inFlags) {
  ASSERT(inType >= 0 && inType < NUM_OSGUI_CONTROL_TYPES);
  ASSERT(inID == -1 || inID >= OSGUI_CONTROL_ID_BASE);

  mID = inID;
  mCallback = NULL;
  mCallbackParam = NULL;
  mContextMenu = NULL;
  mRedrawLevel = 0;
  mType = inType;
  mFlags = inFlags;
  mContextMenuEnabled = 1;

  UINT style = ControlStyles[inType] | WS_CHILD | WS_VISIBLE;
  UINT extFlags = ControlStylesExt[inType];
  if (inFlags & 0x8) {
    style &= ~WS_VISIBLE;
  }
  if (inFlags & 0x1) {
    style |= WS_THICKFRAME;
  }
  if (inFlags & 0x2) {
    style |= WS_HSCROLL;
  }
  if (inFlags & 0x4) {
    style |= WS_VSCROLL;
  }
  if (inFlags & 0x10) {
    style |= WS_BORDER;
  }
  if (inFlags & 0x20) {
    extFlags |= WS_EX_TRANSPARENT;
  }

  switch (inType) {
    case OSGUI_CONTROL_STATICTEXT:
      if (inFlags & 0x10000) {
        style |= SS_SUNKEN;
      }
      break;
    case OSGUI_CONTROL_EDITBOX:
      if (inFlags & 0x10000) {
        style = (style & ~(ES_AUTOHSCROLL | ES_MULTILINE | ES_AUTOVSCROLL)) | ES_MULTILINE | ES_AUTOVSCROLL;
      }
      if (inFlags & 0x20000) {
        style |= ES_WANTRETURN;
      }
      break;
    case OSGUI_CONTROL_LISTBOX:
      if (inFlags & 0x10000) {
        style |= LBS_MULTIPLESEL | LBS_EXTENDEDSEL;
      }
      break;
    case OSGUI_CONTROL_RADIOBUTTON:
      if (inFlags & 0x10000) {
        style |= WS_GROUP | WS_TABSTOP;
      }
      break;
    case OSGUI_CONTROL_TREEVIEW:
      if (inFlags & 0x10000) {
        style &= ~TVS_DISABLEDRAGDROP;
      }
      if (inFlags & 0x20000) {
        style |= TVS_EDITLABELS;
      }
      if (inFlags & 0x80000) {
        style = (style & ~TVS_HASBUTTONS) | TVS_SINGLEEXPAND;
      }
      break;
    case OSGUI_CONTROL_STATICBOX:
      if (inFlags & 0x10000) {
        style = (style & ~SS_BLACKFRAME) | SS_WHITERECT;
      }
      if (inFlags & 0x20000) {
        style = (style & ~SS_BLACKFRAME) | SS_ETCHEDFRAME;
      }
      if (inFlags & 0x40000) {
        style = (style & ~SS_BLACKFRAME) | SS_OWNERDRAW;
      }
      break;
    case OSGUI_CONTROL_SPINBUTTON:
      if (inFlags & 0x10000) {
        style |= UDS_HORZ;
      }
      if (inFlags & 0x20000) {
        style |= UDS_WRAP;
      }
      break;
    case OSGUI_CONTROL_SCROLLBAR:
      if (inFlags & 0x10000) {
        style |= SBS_VERT;
      }
      if (inFlags & 0x20000) {
        style |= WS_TABSTOP;
      }
      break;
  }

  ASSERT(sAppInstance != 0);
  mHandle = CreateWindowExA(
      extFlags, ControlClassName[mType], "", style, 0, 0, 0, 0, (HWND)inWindow, (HMENU)((int)mID),
      sAppInstance, 0
  );
  if (!mHandle) {
    DWORD error = GetLastError();
    if (!(error == 0L)) {
      SErrDisplayErrorFmt(
          STORM_ERROR_ASSERTION, __FILE__, __LINE__, FALSE, 1,
          isprint((error >> 24) & 0xFF) && isprint((error >> 16) & 0xFF) && isprint((error >> 8) & 0xFF) && isprint(error & 0xFF)
              ? "\"%s\", %s = %ld (0x%08X, '%c%c%c%c')"
              : "\"%s\", %s = %ld (0x%08X)",
          "error == 0L", "error", error, error, (error >> 24) & 0xFF, (error >> 16) & 0xFF, (error >> 8) & 0xFF, error & 0xFF
      );
    }
  }

  SetFont(ControlFont[mType]);
  sSetOsGuiPointer((HWND)mHandle, this);
}

void COsControl::SetRedraw(int inVal) {
  int send = 0;
  if (!inVal) {
    send = mRedrawLevel == 0;
    ++mRedrawLevel;
  } else {
    send = mRedrawLevel == 1;
    if (mRedrawLevel > 0) {
      --mRedrawLevel;
    }
  }
  if (send) {
    SendMessageA((HWND)mHandle, WM_SETREDRAW, inVal, 0);
  }
}

void COsControl::Refresh(int inErase) {
  InvalidateRect((HWND)mHandle, 0, inErase);
}

void COsControl::SetCallback(void (*inFunc)(const OsGuiCallbackParams &), LPVOID inParam) {
  mCallback = inFunc;
  mCallbackParam = inParam;
}

BOOL COsControl::OnEvent(int inItemID, int inNotifyCode, int inCode) {
  if (mCallback) {
    OsGuiCallbackParams params;

    params.type = inItemID;
    params.subType = inNotifyCode;
    params.code = inCode;
    params.user = mCallbackParam;
    mCallback(params);
    return TRUE;
  }

  return FALSE;
}

BOOL COsControl::SendEvent(int inEvent, int inCode) {
  if (OnEvent(mID, inEvent, inCode)) {
    return TRUE;
  }

  if (mDialog) {
    return mDialog->OnEvent(mID, inEvent, inCode);
  }

  return FALSE;
}

void COsControl::SetFont(int inFont) {
  HGDIOBJ font;
  switch (inFont) {
    case 0:
      font = GetStockObject(ANSI_VAR_FONT);
      break;
    case 1:
      font = GetStockObject(SYSTEM_FONT);
      break;
    case 2:
      font = GetStockObject(ANSI_FIXED_FONT);
      break;
    default:
      return;
  }
  if (font) {
    SendMessageA((HWND)mHandle, WM_SETFONT, (WPARAM)font, 1);
  }
}

void COsControl::SetInputFocus() {
  if (mDialog->GetHandle() == OsGuiGetWindow(1)) {
    SetFocus((HWND)mHandle);
  }
}

void COsControl::LoseInputFocus() {
  if (HasInputFocus()) {
    SetFocus(GetParent((HWND)mHandle));
  }
}

BOOL COsControl::HasInputFocus() {
  return GetFocus() == mHandle;
}

void COsControl::SetText(LPCSTR inText) {
  SetWindowTextA((HWND)mHandle, inText);
  OnTextChange();
}

void COsControl::GetText(char *outText, int inBufSize) {
  GetWindowTextA((HWND)mHandle, outText, inBufSize);
}

int COsControl::GetTextLength() {
  return GetWindowTextLengthA((HWND)mHandle);
}

void COsControl::Show(int inVal) {
  ShowWindow((HWND)mHandle, inVal ? SW_SHOW : SW_HIDE);
}

BOOL COsControl::IsShowing() {
  return IsWindowVisible((HWND)mHandle);
}

void COsControl::Enable(int inVal) {
  EnableWindow((HWND)mHandle, inVal);
}

BOOL COsControl::IsEnabled() {
  return IsWindowEnabled((HWND)mHandle);
}

void COsControl::SetPosition(int inX, int inY) {
  SetWindowPos((HWND)mHandle, 0, inX, inY, 0, 0, SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOSIZE);
}

void COsControl::GetPosition(int *outX, int *outY, int inParentRelative) {
  RECT rect;
  GetWindowRect((HWND)mHandle, &rect);
  int x = rect.left;
  int y = rect.top;
  if (inParentRelative) {
    HWND parent = GetParent((HWND)mHandle);
    if (parent) {
      NTempest::CiRect prect = OsGuiGetWindowRect(parent, 1);
      x -= prect.l;
      y -= prect.t;
    }
  }
  *outX = x;
  *outY = y;
}

void COsControl::SetSize(int inW, int inH) {
  SetWindowPos((HWND)mHandle, 0, 0, 0, inW, inH, SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOMOVE);
  OnSizeChange();
}

void COsControl::GetSize(int *outW, int *outH) {
  RECT rect;
  GetWindowRect((HWND)mHandle, &rect);
  *outW = rect.right - rect.left;
  *outH = rect.bottom - rect.top;
}

void COsControl::SetTooltip(LPCSTR inText) {
  HWND tips;
  HWND owner;
  if (!mDialog) {
    tips = sGetGlobalTips();
    owner = GetParent((HWND)mHandle);
  } else {
    tips = (HWND)mDialog->GetTooltips();
    owner = (HWND)mDialog->GetHandle();
  }
  if (tips) {
    TOOLINFOA toolinfo;
    toolinfo.cbSize = sizeof(toolinfo);
    toolinfo.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    toolinfo.hwnd = owner;
    toolinfo.uId = (UINT_PTR)mHandle;
    toolinfo.hinst = sAppInstance;
    toolinfo.lpszText = (char *)inText;
    if (!SendMessageA(tips, TTM_ADDTOOLA, 0, (LPARAM)&toolinfo)) {
      OsOutputDebugString("Warning: COsControl::SetTooltip - TTM_ADDTOOL failed\n");
    }
  }
}

void COsControl::SetContextMenu(COsMenu *inMenu) {
  DELIFUSED(mContextMenu);
  mContextMenu = inMenu;
  ASSERT(mContextMenu->GetID() == 0xFF);
}

int COsControl::OnContextMenu(int inX, int inY) {
  if (!mContextMenuEnabled || !mContextMenu) {
    return 0;
  }

  SendEvent(17, 0);
  int result =
      TrackPopupMenu((HMENU)mContextMenu->GetMenuHandle(), TPM_RETURNCMD | TPM_NONOTIFY, inX, inY, 0, (HWND)mHandle, 0);
  if (!result) {
    return 0;
  }
  int code = result | (mID << 16);
  return OnEvent(-3, code, 0);
}

BOOL COsControl::IsHandleFromControl(LPVOID inHandle) {
  return inHandle == mHandle;
}

int COsControl::OnNotify(int inCode, LPVOID) {
  int event = sNCodeToItemCode(inCode, mType);
  return event == -1 ? 0 : SendEvent(event, 0);
}

int COsControl::OnCommand(int inParam) {
  int event = sNCodeToItemCode(HIWORD(inParam), mType);
  return event == -1 ? 0 : SendEvent(event, 0);
}

int COsControl::OnScroll(int inParam) {
  int event = sNCodeToItemCode(LOWORD(inParam), mType);
  return event == -1 ? 0 : SendEvent(event, 0);
}

COsButton::COsButton(COsDialog *inDialog, short inID, UINT inFlags) : COsControl(inDialog, 0, inID, inFlags) {
}

void COsButton::SetDefaultButton() {
  if (mDialog) {
    SendMessageA((HWND)mDialog->GetHandle(), DM_SETDEFID, mID, 0);
  }
}

void COsButton::SetCancelButton() {
  if (mDialog) {
    mDialog->SetCancelButton(this);
  }
}

void COsButton::SetHighlight(int inVal) {
  int enabled = IsEnabled();
  Enable(0);
  SendMessageA((HWND)mHandle, BM_SETSTATE, inVal, 0);
  Enable(enabled);
}

void COsImageButton::OnDestroy() {
  HBITMAP bitmap = (HBITMAP)SendMessageA((HWND)mHandle, BM_GETIMAGE, IMAGE_BITMAP, 0);
  if (bitmap) {
    DeleteObject(bitmap);
  }
}

void COsImageButton::SetImage(int inWidth, int inHeight, LPVOID inData) {
  HDC     dc = GetDC((HWND)mHandle);
  HBITMAP bitmap = sBitmapFromImageData(inWidth, inHeight, inData, dc);
  HBITMAP oldBitmap =
      (HBITMAP)SendMessageA((HWND)mHandle, BM_SETIMAGE, IMAGE_BITMAP, (LPARAM)bitmap);
  if (oldBitmap) {
    DeleteObject(oldBitmap);
  }
  ReleaseDC((HWND)mHandle, dc);
}

void COsImageButton::SetHighlight(int inVal) {
  int enabled = IsEnabled();
  Enable(0);
  SendMessageA((HWND)mHandle, BM_SETSTATE, inVal, 0);
  Enable(enabled);
}

BOOL COsImageButton::IsPushed() {
  return SendMessageA((HWND)mHandle, BM_GETSTATE, 0, 0) == BST_PUSHED;
}

void COsStaticText::Initialize() {
  mTextColor.a = 0;
}

void COsStaticText::SetJustification(int inJust) {
  LONG style = GetWindowLongA((HWND)mHandle, GWL_STYLE);
  style &= ~3;
  switch (inJust) {
    case 0:
      style |= SS_LEFT;
      break;
    case 1:
      style |= SS_CENTER;
      break;
    case 2:
      style |= SS_RIGHT;
      break;
  }
  SetWindowLongA((HWND)mHandle, GWL_STYLE, style);
}

void COsStaticText::SetTextColor(const NTempest::CImVector &inColor) {
  NTempest::CImVector newColor(inColor);
  newColor.a = 0xFF;
  if (*mTextColor.IV_() != *newColor.IV_()) {
    mTextColor = newColor;
    Refresh(1);
  }
}

LPVOID COsStaticText::OnSetColors(LPVOID inContext) {
  if (!mTextColor.a) {
    return NULL;
  }

  HDC dc = (HDC)inContext;
  ::SetTextColor(dc, RGB(mTextColor.r, mTextColor.g, mTextColor.b));
  SetBkColor(dc, GetSysColor(COLOR_BTNFACE));
  return GetSysColorBrush(COLOR_BTNFACE);
}

void COsStaticImage::OnDestroy() {
  HBITMAP bitmap = (HBITMAP)SendMessageA((HWND)mHandle, STM_GETIMAGE, IMAGE_BITMAP, 0);
  if (bitmap) {
    DeleteObject(bitmap);
  }
}

void COsStaticImage::SetImage(int inWidth, int inHeight, LPVOID inData) {
  HDC     dc = GetDC((HWND)mHandle);
  HBITMAP bitmap = sBitmapFromImageData(inWidth, inHeight, inData, dc);
  HBITMAP oldBitmap =
      (HBITMAP)SendMessageA((HWND)mHandle, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)bitmap);
  if (oldBitmap) {
    DeleteObject(oldBitmap);
  }
  ReleaseDC((HWND)mHandle, dc);
}

void COsStaticImage::ClearImage() {
  int sizeX;
  int sizeY;
  GetSize(&sizeX, &sizeY);
  HBITMAP bitmap = (HBITMAP)SendMessageA((HWND)mHandle, STM_SETIMAGE, IMAGE_BITMAP, 0);
  if (bitmap) {
    DeleteObject(bitmap);
  }
  SetSize(sizeX, sizeY);
}

COsCheckbox::COsCheckbox(COsDialog *inDialog, short inID) : COsControl(inDialog, 7, inID, 0) {
  mSettingSize = FALSE;
  mMaxWidth = 0;
  OnTextChange();
}

COsCheckbox::COsCheckbox(LPVOID inWindow, short inID) : COsControl(inWindow, 7, inID, 0) {
  mSettingSize = FALSE;
  mMaxWidth = 0;
  OnTextChange();
}

COsEditBox::COsEditBox(COsDialog *inDialog, short inID, UINT inFlags) : COsControl(inDialog, 4, inID, inFlags) {
  Initialize();
}

COsEditBox::COsEditBox(LPVOID inWindow, short inID, UINT inFlags) : COsControl(inWindow, 4, inID, inFlags) {
  Initialize();
}

void COsEditBox::Initialize() {
  mFiltersEnabled = 0;
  mFilters = 0;
  mSelSize = 0;
  SetWindowLongPtrA((HWND)mHandle, GWLP_WNDPROC, (LONG_PTR)sEditBoxProc);
}

void COsEditBox::UpdateSelection() {
  int selectionSize = GetSelectionSize();
  if (selectionSize != mSelSize) {
    mSelSize = selectionSize;
    SendEvent(19, 0);
  }
}

BOOL COsEditBox::OnReturn() {
  return SendEvent(12, 0);
}

void COsEditBox::SetTextLimit(int inSize) {
  SendMessageA((HWND)mHandle, EM_LIMITTEXT, inSize, 0);
}

void COsEditBox::SelectAll() {
  SendMessageA((HWND)mHandle, EM_SETSEL, 0, -1);
}

int COsEditBox::GetSelectionSize() {
  UINT selStart;
  UINT selEnd;
  SendMessageA((HWND)mHandle, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd);
  return selEnd - selStart;
}

void COsEditBox::EnableFilters(int inVal) {
  mFiltersEnabled = inVal;
}

void COsEditBox::SetFilter(UINT inFilter, int inVal) {
  if (inVal) {
    mFilters |= inFilter;
  } else {
    mFilters &= ~inFilter;
  }
}

static BOOL sIsCharacterAllowed(char inChar, UINT inFilters) {
  if (inChar >= 0 && inChar < 0x20) {
    return TRUE;
  }

  if (inFilters & 0x01) {
    if (inChar >= 'a' && inChar <= 'z') {
      return TRUE;
    }
    if (inChar >= 'A' && inChar <= 'Z') {
      return TRUE;
    }
  }

  if ((inFilters & 0x02) && inChar >= '0' && inChar <= '9') {
    return TRUE;
  }

  if ((inFilters & 0x04) && (inChar == '+' || inChar == '-')) {
    return TRUE;
  }

  if ((inFilters & 0x08) && inChar == '.') {
    return TRUE;
  }

  if ((inFilters & 0x10) && inChar == ' ') {
    return TRUE;
  }

  if ((inFilters & 0x20) && inChar == '_') {
    return TRUE;
  }

  return (inFilters & 0x40) && inChar >= 0 && inChar < 0x7F;
}

BOOL COsEditBox::IsCharacterAllowed(char inChar) {
  if (!mFiltersEnabled) {
    return TRUE;
  }

  return sIsCharacterAllowed(inChar, mFilters);
}

BOOL COsEditBox::CanDoClipboardAction(int inAction) {
  switch (inAction) {
    case 0:
    case 1:
    case 3:
      return GetSelectionSize() > 0;
    case 2: {
      if (!OpenClipboard((HWND)mHandle)) {
        return FALSE;
      }
      int result = GetClipboardData(CF_TEXT) != NULL;
      CloseClipboard();
      return result;
    }
    case 4:
      return TRUE;
    case 5:
      return SendMessageA((HWND)mHandle, EM_CANUNDO, 0, 0);
    default:
      return FALSE;
  }
}

BOOL COsEditBox::DoClipboardAction(int inAction) {
  switch (inAction) {
    case 0:
      SendMessageA((HWND)mHandle, WM_CUT, 0, 0);
      return TRUE;
    case 1:
      SendMessageA((HWND)mHandle, WM_COPY, 0, 0);
      return TRUE;
    case 3:
      SendMessageA((HWND)mHandle, WM_CLEAR, 0, 0);
      return TRUE;
    case 2:
      SendMessageA((HWND)mHandle, WM_PASTE, 0, 0);
      return TRUE;
    case 4:
      SelectAll();
      return TRUE;
    case 5:
      SendMessageA((HWND)mHandle, EM_UNDO, 0, 0);
      return TRUE;
    default:
      return FALSE;
  }
}

void COsPopupMenu::SetSize(int inW, int inH) {
  mBaseHeight = inH;
  COsControl::SetSize(inW, inH);
  AdjustHeight();
}

void COsPopupMenu::SetValue(int inVal) {
  SendMessageA((HWND)mHandle, CB_SETCURSEL, inVal, 0);
}

int COsPopupMenu::GetValue() {
  return SendMessageA((HWND)mHandle, CB_GETCURSEL, 0, 0);
}

void COsPopupMenu::ClearItems() {
  SendMessageA((HWND)mHandle, CB_RESETCONTENT, 0, 0);
}

int COsPopupMenu::GetNumItems() {
  return SendMessageA((HWND)mHandle, CB_GETCOUNT, 0, 0);
}

void COsPopupMenu::InsertItem(LPCSTR inText, int inPos) {
  BOOL wasEmpty = GetNumItems() == 0;
  SendMessageA((HWND)mHandle, CB_INSERTSTRING, inPos, (LPARAM)inText);
  AdjustHeight();
  if (wasEmpty) {
    SetValue(0);
  }
}

void COsPopupMenu::SetItemHeight(int inHeight) {
  SendMessageA((HWND)mHandle, CB_SETITEMHEIGHT, 0, inHeight);
  AdjustHeight();
}

int COsPopupMenu::GetItemHeight() {
  return SendMessageA((HWND)mHandle, CB_GETITEMHEIGHT, 0, 0);
}

void COsPopupMenu::AdjustHeight() {
  int itemHeight = GetItemHeight();
  int height = (GetNumItems() + 2) * itemHeight;
  if (height >= mMaxHeight) {
    height = mMaxHeight;
  }
  int sizeX;
  int sizeY;
  GetSize(&sizeX, &sizeY);
  COsControl::SetSize(sizeX, height);
}

void COsPopupMenu::SetMaxHeight(int inHeight) {
  mMaxHeight = inHeight;
  AdjustHeight();
}

void COsPopupMenu::DeleteItem(int inPos) {
  SendMessageA((HWND)mHandle, CB_DELETESTRING, inPos, 0);
  AdjustHeight();
}

void COsPopupMenu::SetItemText(int inPos, LPCSTR inText) {
  DeleteItem(inPos);
  InsertItem(inText, inPos);
}

COsListBox::COsListBox(COsDialog *inDialog, short inID, UINT inFlags) : COsControl(inDialog, 6, inID, inFlags) {
}

COsListBox::~COsListBox() {
}

void COsListBox::SetValue(int inVal) {
  VALIDATE2((mFlags & OSGUI_LISTBOX_MULTISEL) == 0, return);
  SendMessageA((HWND)mHandle, LB_SETCURSEL, inVal, 0);
}

int COsListBox::GetValue() {
  VALIDATE2((mFlags & OSGUI_LISTBOX_MULTISEL) == 0, return -1);
  return SendMessageA((HWND)mHandle, LB_GETCURSEL, 0, 0);
}

void COsListBox::SelectItem(int inPos, int inVal) {
  VALIDATE2((mFlags & OSGUI_LISTBOX_MULTISEL) != 0, return);
  SendMessageA((HWND)mHandle, LB_SETSEL, inVal, inPos);
}

BOOL COsListBox::IsItemSelected(int inPos) {
  VALIDATE2((mFlags & OSGUI_LISTBOX_MULTISEL) != 0, return FALSE);
  return SendMessageA((HWND)mHandle, LB_GETSEL, inPos, 0);
}

void COsListBox::SelectAll(int inVal) {
  VALIDATE2((mFlags & OSGUI_LISTBOX_MULTISEL) != 0, return);
  int count = GetNumItems();
  for (int i = 0; i < count; ++i) {
    SelectItem(i, inVal);
  }
}

void COsListBox::ClearItems() {
  SendMessageA((HWND)mHandle, LB_RESETCONTENT, 0, 0);
}

int COsListBox::GetNumItems() {
  return SendMessageA((HWND)mHandle, LB_GETCOUNT, 0, 0);
}

void COsListBox::InsertItem(LPCSTR inText, int inPos) {
  SendMessageA((HWND)mHandle, LB_INSERTSTRING, inPos, (LPARAM)inText);
}

void COsListBox::DeleteItem(int inPos) {
  if (inPos == -1) {
    inPos = GetNumItems() - 1;
  }
  SendMessageA((HWND)mHandle, LB_DELETESTRING, inPos, 0);
}

void COsListBox::SetItemText(int inPos, LPCSTR inText) {
  DeleteItem(inPos);
  InsertItem(inText, inPos);
}

int COsListBox::GetItemTextLength(int inPos) {
  return SendMessageA((HWND)mHandle, LB_GETTEXTLEN, inPos, 0);
}

void COsListBox::GetItemText(int inPos, char *inBuf, int inBufSize) {
  int textLen = GetItemTextLength(inPos);
  VALIDATE2(inBufSize > textLen, return);
  SendMessageA((HWND)mHandle, LB_GETTEXT, inPos, (LPARAM)inBuf);
}

void COsListBox::SetItemHeight(int inHeight) {
  SendMessageA((HWND)mHandle, LB_SETITEMHEIGHT, 0, inHeight);
}

int COsListBox::GetItemHeight() {
  return SendMessageA((HWND)mHandle, LB_GETITEMHEIGHT, 0, 0);
}

int COsListBox::OnContextMenu(int inX, int inY) {
  int posX;
  int posY;
  GetPosition(&posX, &posY, 0);
  posX = inX - posX;
  posY = inY - posY;
  int item = SendMessageA((HWND)mHandle, LB_ITEMFROMPOINT, 0, MAKELPARAM(posX, posY));
  if (item >= 0 && item < GetNumItems()) {
    if (!(mFlags & 0x10000)) {
      int oldItem = GetValue();
      SetValue(item);
      if (oldItem != item) {
        SendEvent(2, 0);
      }
    } else {
      SelectAll(0);
      SelectItem(item, 1);
      SendEvent(2, 0);
    }
    return COsControl::OnContextMenu(inX, inY);
  }
  return 0;
}

BOOL COsListBox::OnReturn() {
  return SendEvent(9, 0);
}

void COsCheckbox::SetMaxWidth(int inWidth) {
  mMaxWidth = inWidth;
  OnTextChange();
}

void COsCheckbox::SetValue(int inVal) {
  SendMessageA((HWND)mHandle, BM_SETCHECK, inVal != 0, 0);
}

BOOL COsCheckbox::GetValue() {
  return SendMessageA((HWND)mHandle, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

void COsCheckbox::ClearValue() {
  SendMessageA((HWND)mHandle, BM_SETCHECK, BST_INDETERMINATE, 0);
}

BOOL COsCheckbox::HasValue() {
  return SendMessageA((HWND)mHandle, BM_GETCHECK, 0, 0) != BST_INDETERMINATE;
}

BOOL COsCheckbox::OnEvent(int inItemID, int inNotifyCode, int inCode) {
  if (inNotifyCode == 2 && !HasValue()) {
    SetValue(0);
  }
  return COsControl::OnEvent(inItemID, inNotifyCode, inCode);
}

void COsCheckbox::OnTextChange() {
  int textW;
  GetTextSize(&textW, 0);
  int width = textW + 20;
  if (mMaxWidth > 0 && width >= mMaxWidth) {
    width = mMaxWidth;
  }

  int ctrlW;
  int ctrlH;
  GetSize(&ctrlW, &ctrlH);
  if (ctrlW != width || ctrlH != 16) {
    mSettingSize = TRUE;
    SetSize(width, 16);
    mSettingSize = FALSE;
  }
}

void COsCheckbox::OnSizeChange() {
  if (!mSettingSize) {
    char text[MAX_PATH];
    GetText(text, sizeof(text));
    OsOutputDebugString("Unnecessary COsCheckbox::SetSize for '%s'\n", text);
    OnTextChange();
  }
}

COsListView::COsListView(COsDialog *inDialog, short inID, UINT inFlags) : COsControl(inDialog, 16, inID, inFlags) {
  static const UINT lvExtStyle = LVS_EX_FULLROWSELECT;
  SendMessageA((HWND)mHandle, LVM_SETEXTENDEDLISTVIEWSTYLE, lvExtStyle, lvExtStyle);

  HWND header = (HWND)SendMessageA((HWND)mHandle, LVM_GETHEADER, 0, 0);
  sSetOsGuiPointer(header, this);
  if (!(mFlags & 0x10000)) {
    SetWindowLongA(header, GWL_STYLE, GetWindowLongA(header, GWL_STYLE) & ~2);
  }

  mNumCols = 0;
}

COsListView::~COsListView() {
}

COsToolBar::COsToolBar(COsDialog *inDialog, short inID, UINT inFlags) : COsControl(inDialog, 17, inID, inFlags) {
  InitializeToolBar();
}

COsToolBar::COsToolBar(LPVOID inWindow, short inID, UINT inFlags) : COsControl(inWindow, 17, inID, inFlags) {
  InitializeToolBar();
}

COsToolBar::~COsToolBar() {
  ImageList_Destroy((HIMAGELIST)mImageList);
}

COsPopupMenu::COsPopupMenu(COsDialog *inDialog, short inID) : COsControl(inDialog, 5, inID, 0) {
  NTempest::CiRect sb = OsGuiGetScreenBounds();
  mMaxHeight = sb.Height() / 2 - 20;
  mBaseHeight = 0;
}

COsPopupMenu::~COsPopupMenu() {
}

COsProgressBar::COsProgressBar(COsDialog *inDialog, short inID) : COsControl(inDialog, 8, inID, 0) {
}

void COsProgressBar::SetValue(int inVal) {
  SendMessageA((HWND)mHandle, PBM_SETPOS, inVal, 0);
}

int COsProgressBar::GetValue() {
  return SendMessageA((HWND)mHandle, PBM_GETPOS, 0, 0);
}

COsRadioButton::COsRadioButton(COsDialog *inDialog, short inID, UINT inFlags) : COsControl(inDialog, 14, inID, inFlags) {
}

COsSlider::COsSlider(COsDialog *inDialog, short inID) : COsControl(inDialog, 9, inID, 0) {
}

void COsSlider::SetMinValue(int inVal) {
  SendMessageA((HWND)mHandle, TBM_SETRANGEMIN, 1, inVal);
}

void COsSlider::SetMaxValue(int inVal) {
  SendMessageA((HWND)mHandle, TBM_SETRANGEMAX, 1, inVal);
}

void COsSlider::SetValue(int inVal) {
  SendMessageA((HWND)mHandle, TBM_SETPOS, 1, inVal);
}

int COsSlider::GetValue() {
  return SendMessageA((HWND)mHandle, TBM_GETPOS, 0, 0);
}

static HBITMAP sBitmapFromImageData(int inWidth, int inHeight, LPVOID inData, HDC inDC) {
  BITMAPINFO bmInfo;
  bmInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bmInfo.bmiHeader.biWidth = inWidth;
  bmInfo.bmiHeader.biHeight = -inHeight;
  bmInfo.bmiHeader.biPlanes = 1;
  bmInfo.bmiHeader.biBitCount = 32;
  bmInfo.bmiHeader.biCompression = BI_RGB;
  bmInfo.bmiHeader.biSizeImage = 0;
  bmInfo.bmiHeader.biXPelsPerMeter = 0;
  bmInfo.bmiHeader.biYPelsPerMeter = 0;
  bmInfo.bmiHeader.biClrUsed = 0;
  bmInfo.bmiHeader.biClrImportant = 0;
  return CreateDIBitmap(inDC, &bmInfo.bmiHeader, CBM_INIT, inData, &bmInfo, DIB_RGB_COLORS);
}

static HBITMAP sMaskFromImageData(int inWidth, int inHeight, LPVOID inData, HDC inDC) {
  int   rowBytes = (inWidth - 1) / 8 + 1;
  BYTE *bits = (BYTE *)_alloca(rowBytes * inHeight * 2);
  memset(bits, 0, rowBytes * inHeight * 2);
  BYTE *rgba = (BYTE *)inData;
  for (int y = 0; y < inHeight; ++y) {
    for (int x = 0; x < inWidth; ++x) {
      if (!rgba[(y * inWidth + x) * 4 + 3]) {
        UINT column = x / 8;
        bits[y * rowBytes * 2 + column] |= 1 << (7 - x % 8);
      }
    }
  }

  BITMAPINFO *info = (BITMAPINFO *)ALLOC(sizeof(BITMAPINFOHEADER) + 2 * sizeof(RGBQUAD));
  info->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info->bmiHeader.biWidth = inWidth;
  info->bmiHeader.biHeight = -inHeight;
  info->bmiHeader.biPlanes = 1;
  info->bmiHeader.biBitCount = 1;
  info->bmiHeader.biCompression = BI_RGB;
  info->bmiHeader.biSizeImage = 0;
  info->bmiHeader.biXPelsPerMeter = 0;
  info->bmiHeader.biYPelsPerMeter = 0;
  info->bmiHeader.biClrUsed = 0;
  info->bmiHeader.biClrImportant = 0;
  RGBQUAD rgb1 = {0, 0, 0, 0};
  info->bmiColors[0] = rgb1;
  RGBQUAD rgb2 = {0xFF, 0xFF, 0xFF, 0xFF};
  info->bmiColors[1] = rgb2;
  HBITMAP bitmap = CreateDIBitmap(inDC, &info->bmiHeader, CBM_INIT, bits, info, DIB_RGB_COLORS);
  FREE(info);
  return bitmap;
}

COsImageButton::COsImageButton(COsDialog *inDialog, short inID, UINT inFlags) : COsControl(inDialog, 1, inID, inFlags) {
}

COsImageButton::COsImageButton(LPVOID inWindow, short inID, UINT inFlags) : COsControl(inWindow, 1, inID, inFlags) {
}

COsImageButton::~COsImageButton() {
}

COsTextButton::COsTextButton(COsDialog *inDialog, short inID) : COsControl(inDialog, 11, inID, 0) {
  mActiveColor.Set(0xFF000000);
  mPushedColor.Set(0xFFFFFFFF);
  mGreyedColor.Set(0xFF808080);
  mUnderline = 1;
}

COsStaticText::COsStaticText(COsDialog *inDialog, short inID, UINT inFlags) : COsControl(inDialog, 2, inID, inFlags), mTextColor(0ul) {
  Initialize();
}

COsStaticText::COsStaticText(LPVOID inWindow, short inID, UINT inFlags) : COsControl(inWindow, 2, inID, inFlags), mTextColor(0ul) {
  Initialize();
}

COsStaticImage::COsStaticImage(COsDialog *inDialog, short inID) : COsControl(inDialog, 3, inID, 0) {
}

COsStaticImage::~COsStaticImage() {
}

static INT_PTR CALLBACK sEditBoxProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  COsEditBox *editBox = (COsEditBox *)sGetOsGuiPointer(hwnd);
  if (editBox) {
    switch (msg) {
      case WM_KEYDOWN:
      case WM_KEYUP:
      case WM_MOUSEMOVE:
      case WM_LBUTTONDOWN:
      case WM_LBUTTONUP:
      case WM_RBUTTONDOWN:
      case WM_RBUTTONUP:
        editBox->UpdateSelection();
        break;
    }
  }
  return CallWindowProcA((WNDPROC)GetClassLongPtrA(hwnd, GCLP_WNDPROC), hwnd, msg, wParam, lParam);
}

static INT_PTR CALLBACK sTreeViewProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  COsTreeView *tree = (COsTreeView *)sGetOsGuiPointer(hwnd);
  if (tree) {
    BOOL handled = FALSE;
    switch (msg) {
      case WM_LBUTTONDOWN:
        handled = tree->OnMouseDown();
        break;
      case WM_LBUTTONUP:
        handled = tree->OnMouseUp();
        break;
    }
    if (handled) {
      return 0;
    }
  }
  return CallWindowProcA((WNDPROC)GetClassLongPtrA(hwnd, GCLP_WNDPROC), hwnd, msg, wParam, lParam);
}

COsTreeView::COsTreeView(COsDialog *inDialog, short inID, UINT inFlags) : COsControl(inDialog, 10, inID, inFlags) {
  InitializeTreeView();
}

COsTreeView::COsTreeView(LPVOID inWindow, short inID, UINT inFlags) : COsControl(inWindow, 10, inID, inFlags) {
  InitializeTreeView();
}

COsTreeView::~COsTreeView() {
  DestroyDragImage();
  ImageList_Destroy((HIMAGELIST)mImages);
}

void COsTreeView::InitializeTreeView() {
  mDragImage = NULL;
  mDragging = 0;
  mDragHandler = NULL;
  mDragHandlerParam = NULL;
  memset(&mDragInfo, 0, sizeof(mDragInfo));
  mDragInfo.treeView = this;
  mCanEditFunc = NULL;
  mCanEditParam = NULL;
  mExpandFunc = NULL;
  mExpandParam = NULL;
  mTextLimit = -1;
  mFiltersEnabled = 0;
  mFilters = 0;
  SetWindowLongPtrA((HWND)mHandle, GWLP_WNDPROC, (LONG_PTR)sTreeViewProc);

  mImages = ImageList_Create(16, 16, 0x21, 1, 1);
  SendMessageA((HWND)mHandle, TVM_SETIMAGELIST, TVSIL_NORMAL, (LPARAM)mImages);

  BYTE blank[1024];
  memset(blank, 0, sizeof(blank));
  SetItemImage(0, 16, 16, blank);
}

void COsTreeView::SetBackgroundColor(const NTempest::CImVector &inColor) {
  SendMessageA((HWND)mHandle, TVM_SETBKCOLOR, 0, RGB(inColor.r, inColor.g, inColor.b));
}

void COsTreeView::ClearItems() {
  SendMessageA((HWND)mHandle, TVM_DELETEITEM, 0, (LPARAM)TVI_ROOT);
}

void COsTreeView::DeleteItem(LPVOID inItem) {
  SendMessageA((HWND)mHandle, TVM_DELETEITEM, 0, (LPARAM)inItem);
}

LPVOID COsTreeView::InsertItem(LPVOID inParent, LPVOID inAfter, LPCSTR inText) {
  TVINSERTSTRUCTA insertInfo;
  insertInfo.hParent = (HTREEITEM)inParent;
  insertInfo.hInsertAfter = (HTREEITEM)inAfter;
  if (!inAfter) {
    insertInfo.hInsertAfter = TVI_FIRST;
  } else if (inAfter == (LPVOID)0xFFFF) {
    insertInfo.hInsertAfter = TVI_LAST;
  }
  insertInfo.item.mask = TVIF_TEXT;
  insertInfo.item.pszText = (char *)inText;

  LPVOID item = (LPVOID)SendMessageA((HWND)mHandle, TVM_INSERTITEMA, 0, (LPARAM)&insertInfo);
  InitParams(item);
  return item;
}

void COsTreeView::SetItemText(LPVOID inItem, LPCSTR inText) {
  TVITEMA itemInfo;
  itemInfo.mask = TVIF_TEXT;
  itemInfo.pszText = (char *)inText;
  itemInfo.hItem = (HTREEITEM)inItem;
  SendMessageA((HWND)mHandle, TVM_SETITEMA, 0, (LPARAM)&itemInfo);
}

void COsTreeView::GetItemText(LPVOID inItem, char *inBuf, int inBufSize) {
  TVITEMA itemInfo;
  itemInfo.mask = TVIF_TEXT;
  itemInfo.pszText = inBuf;
  itemInfo.cchTextMax = inBufSize;
  itemInfo.hItem = (HTREEITEM)inItem;
  SendMessageA((HWND)mHandle, TVM_GETITEMA, 0, (LPARAM)&itemInfo);
}

void COsTreeView::SetItemParam(LPVOID inItem, LPVOID inParam) {
  GetParams(inItem)->user = inParam;
}

LPVOID COsTreeView::GetItemParam(LPVOID inItem) {
  return GetParams(inItem)->user;
}

void COsTreeView::SetItemColor(LPVOID inItem, const NTempest::CImVector &inColor) {
  OsGuiTreeItemParams *params = GetParams(inItem);
  NTempest::CImVector  newColor(inColor);
  newColor.a = 0xFF;
  if (*params->color.IV_() != *newColor.IV_()) {
    params->color = newColor;
    RefreshItem(inItem);
  }
}

void COsTreeView::ResetItemColor(LPVOID inItem) {
  OsGuiTreeItemParams *params = GetParams(inItem);
  if (params->color.a) {
    params->color.a = 0;
    RefreshItem(inItem);
  }
}

NTempest::CImVector COsTreeView::GetItemColor(LPVOID inItem) {
  OsGuiTreeItemParams *params = GetParams(inItem);
  return params->color;
}

LPVOID COsTreeView::GetItemParent(LPVOID inItem) {
  return (LPVOID)SendMessageA((HWND)mHandle, TVM_GETNEXTITEM, TVGN_PARENT, (LPARAM)inItem);
}

BOOL COsTreeView::GetItemNumChildren(LPVOID inItem) {
  int    count = 0;
  LPVOID item = (LPVOID)SendMessageA((HWND)mHandle, TVM_GETNEXTITEM, TVGN_CHILD, (LPARAM)inItem);
  while (item) {
    item = (LPVOID)SendMessageA((HWND)mHandle, TVM_GETNEXTITEM, TVGN_NEXT, (LPARAM)item);
    ++count;
  }
  return count;
}

LPVOID COsTreeView::GetItemChild(LPVOID inItem, int inIndex) {
  int    index = 0;
  LPVOID item = (LPVOID)SendMessageA((HWND)mHandle, TVM_GETNEXTITEM, TVGN_CHILD, (LPARAM)inItem);
  while (item) {
    if (index == inIndex) {
      return item;
    }
    item = (LPVOID)SendMessageA((HWND)mHandle, TVM_GETNEXTITEM, TVGN_NEXT, (LPARAM)item);
    ++index;
  }
  return NULL;
}

void COsTreeView::EnumerateItems(LPVOID inParent, void (*inFunc)(COsTreeView *, LPVOID, LPVOID), LPVOID inParam) {
  inFunc(this, inParent, inParam);
  LPVOID item = (LPVOID)SendMessageA((HWND)mHandle, TVM_GETNEXTITEM, TVGN_CHILD, (LPARAM)inParent);
  while (item) {
    EnumerateItems(item, inFunc, inParam);
    item = (LPVOID)SendMessageA((HWND)mHandle, TVM_GETNEXTITEM, TVGN_NEXT, (LPARAM)item);
  }
}

void COsTreeView::EnumerateAllItems(void (*inFunc)(COsTreeView *, LPVOID, LPVOID), LPVOID inParam) {
  LPVOID root = (LPVOID)SendMessageA((HWND)mHandle, TVM_GETNEXTITEM, TVGN_ROOT, 0);
  if (root) {
    EnumerateItems(root, inFunc, inParam);
  }
}

void COsTreeView::SetItemImage(LPVOID inItem, int inWidth, int inHeight, LPVOID inData) {
  HDC     dc;
  HBITMAP hbmp;
  int     numImages;
  HBITMAP hmask;

  VALIDATE2(inWidth == 16, return);
  VALIDATE2(inHeight == 16, return);

  dc = GetDC((HWND)mHandle);
  hbmp = sBitmapFromImageData(16, 16, inData, dc);
  hmask = sMaskFromImageData(16, 16, inData, dc);
  numImages = ImageList_GetImageCount((HIMAGELIST)mImages);

  if (!inItem) {
    if (!numImages) {
      ImageList_Add((HIMAGELIST)mImages, hbmp, hmask);
    } else {
      ImageList_Replace((HIMAGELIST)mImages, 0, hbmp, hmask);
      Refresh(1);
    }
  } else {
    TVITEMA itemInfo;
    itemInfo.mask = TVIF_IMAGE | TVIF_SELECTEDIMAGE;
    itemInfo.hItem = (HTREEITEM)inItem;
    SendMessageA((HWND)mHandle, TVM_GETITEMA, 0, (LPARAM)&itemInfo);

    if (itemInfo.iImage > 0 && itemInfo.iImage < numImages) {
      ImageList_Replace((HIMAGELIST)mImages, itemInfo.iImage, hbmp, hmask);
      Refresh(1);
    } else {
      int image;
      if ((int)mUnusedImageIDs.Count() > 0) {
        image = *mUnusedImageIDs.Top();
        mUnusedImageIDs.SetCount(mUnusedImageIDs.Count() - 1);
        ImageList_Replace((HIMAGELIST)mImages, image, hbmp, hmask);
      } else {
        image = ImageList_Add((HIMAGELIST)mImages, hbmp, hmask);
      }

      if (image != -1) {
        itemInfo.iSelectedImage = image;
        itemInfo.iImage = image;
        itemInfo.mask = TVIF_IMAGE | TVIF_SELECTEDIMAGE;
        itemInfo.hItem = (HTREEITEM)inItem;
        SendMessageA((HWND)mHandle, TVM_SETITEMA, 0, (LPARAM)&itemInfo);
      }
    }
  }

  DeleteObject(hbmp);
  DeleteObject(hmask);
  ReleaseDC((HWND)mHandle, dc);
}

void COsTreeView::ExpandItem(LPVOID inItem, int inVal) {
  SendMessageA((HWND)mHandle, TVM_EXPAND, inVal ? TVE_EXPAND : TVE_COLLAPSE, (LPARAM)inItem);
}

BOOL COsTreeView::IsItemExpanded(LPVOID inItem) {
  return (SendMessageA((HWND)mHandle, TVM_GETITEMSTATE, (WPARAM)inItem, TVIS_EXPANDED) & TVIS_EXPANDED) != 0;
}

void COsTreeView::OnSizeChange() {
}

void COsTreeView::OnExpandedItem(LPVOID inItem) {
  if (mExpandFunc) {
    mExpandFunc(inItem, mExpandParam);
  }
}

void COsTreeView::EnsureItemVisible(LPVOID inItem) {
  SendMessageA((HWND)mHandle, TVM_ENSUREVISIBLE, 0, (LPARAM)inItem);
}

LPVOID COsTreeView::GetSelectedItem() {
  if (mFlags & 0x40000) {
    OsGuiTVSelectionInfo info;
    GetSelectionInfo(&info);
    return info.firstSelection;
  }

  return (LPVOID)SendMessageA((HWND)mHandle, TVM_GETNEXTITEM, TVGN_CARET, 0);
}

struct OsGuiTVSIResults {
  OsGuiTVSelectionInfo info;
  LPVOID               lastSelected;
  LPVOID               lastProcessed;
};

static void sTVGetSelectInfo(COsTreeView *inView, LPVOID inItem, LPVOID inParam) {
  OsGuiTVSIResults *info = (OsGuiTVSIResults *)inParam;
  if (inView->IsItemSelected(inItem)) {
    ++info->info.numSelected;
    if (info->info.numSelected == 1) {
      info->info.firstSelection = inItem;
      info->info.flags |= 3;
    } else {
      if (info->info.flags & 1) {
        LPVOID firstParent = inView->GetItemParent(info->info.firstSelection);
        if (inView->GetItemParent(inItem) != firstParent) {
          info->info.flags &= ~1U;
        }
      }
      if (info->info.flags & 2) {
        if (info->lastSelected != info->lastProcessed) {
          info->info.flags &= ~2U;
        }
      }
    }
    info->lastSelected = inItem;
  }
  info->lastProcessed = inItem;
}

static void sTVSelect(COsTreeView *inView, LPVOID inItem, LPVOID inParam) {
  inView->SelectItem(inItem, *(int *)inParam);
}

void COsTreeView::SelectItem(LPVOID inItem, int inVal) {
  if (!(mFlags & 0x40000)) {
    SendMessageA((HWND)mHandle, TVM_SELECTITEM, TVGN_CARET, inVal ? (LPARAM)inItem : 0);
  } else {
    TVITEMA itemInfo;
    itemInfo.mask = TVIF_STATE;
    itemInfo.state = inVal ? TVIS_SELECTED : 0;
    itemInfo.stateMask = TVIS_SELECTED;
    itemInfo.hItem = (HTREEITEM)inItem;
    SendMessageA((HWND)mHandle, TVM_SETITEMA, 0, (LPARAM)&itemInfo);
    SendEvent(2, 0);
  }
}

BOOL COsTreeView::IsItemSelected(LPVOID inItem) {
  if (!(mFlags & 0x40000)) {
    return GetSelectedItem() == inItem;
  }
  return (SendMessageA((HWND)mHandle, TVM_GETITEMSTATE, (WPARAM)inItem, TVIS_SELECTED) & TVIS_SELECTED) != 0;
}

void COsTreeView::GetSelectionInfo(OsGuiTVSelectionInfo *outInfo) {
  OsGuiTVSIResults results;
  memset(&results, 0, sizeof(results));
  EnumerateAllItems(sTVGetSelectInfo, &results);
  *outInfo = results.info;
}

void COsTreeView::SelectAll(int inVal) {
  EnumerateAllItems(sTVSelect, &inVal);
}

void COsTreeView::EditItem(LPVOID inItem) {
  SetInputFocus();
  SendMessageA((HWND)mHandle, TVM_EDITLABELA, 0, (LPARAM)inItem);
}

BOOL COsTreeView::OnMouseDown() {
  if (!(mFlags & 0x40000)) {
    return FALSE;
  }
  LPVOID item = FindItemUnderCursor();
  SetInputFocus();
  SendMessageA((HWND)mHandle, TVM_SELECTITEM, TVGN_CARET, 0);
  return item != NULL;
}

BOOL COsTreeView::OnMouseUp() {
  if (mDragging) {
    OnEndDrag();
    mDragging = 0;
    return FALSE;
  }
  if (!(mFlags & 0x40000)) {
    return FALSE;
  }

  LPVOID item = FindItemUnderCursor();
  int    shift = OsGuiIsModifierKeyDown(1);
  int    ctrl = OsGuiIsModifierKeyDown(0);
  int    selected = IsItemSelected(item);
  if (shift) {
    return FALSE;
  }
  if (ctrl) {
    SelectItem(item, !selected);
  } else {
    SelectAll(0);
    SelectItem(item, 1);
  }
  return TRUE;
}

LPVOID COsTreeView::FindItemUnderCursor() {
  int cursX = 0;
  int cursY = 0;
  OsGuiGetCursorPosition(&cursX, &cursY);
  int ctrlX = 0;
  int ctrlY = 0;
  GetPosition(&ctrlX, &ctrlY, 0);

  TVHITTESTINFO htInfo;
  htInfo.pt.x = cursX - ctrlX;
  htInfo.pt.y = cursY - ctrlY;
  SendMessageA((HWND)mHandle, TVM_HITTEST, 0, (LPARAM)&htInfo);
  if (htInfo.flags & TVHT_ONITEM) {
    return htInfo.hItem;
  }
  return NULL;
}

BOOL COsTreeView::OnReturn() {
  if (GetEditControl()) {
    SendMessageA((HWND)mHandle, TVM_ENDEDITLABELNOW, 0, 0);
    return TRUE;
  }
  return SendEvent(9, 0);
}

BOOL COsTreeView::OnEscape() {
  if (GetEditControl()) {
    SendMessageA((HWND)mHandle, TVM_ENDEDITLABELNOW, 1, 0);
    return TRUE;
  }
  return FALSE;
}

int COsTreeView::OnNotify(int inCode, LPVOID inParam) {
  switch (inCode) {
    case TVN_BEGINLABELEDITA:
    case TVN_ENDLABELEDITA: {
      NMTVDISPINFOA *editInfo = (NMTVDISPINFOA *)inParam;
      int accepted;
      if (inCode == TVN_ENDLABELEDITA) {
        accepted = OnEndEdit(editInfo->item.hItem, editInfo->item.pszText);
      } else {
        accepted = OnBeginEdit(editInfo->item.hItem);
      }
      if (!accepted) {
        if (inCode == TVN_BEGINLABELEDITA) {
          OnEscape();
          SetInputFocus();
          return 1;
        }
        return 0;
      }
      break;
    }
    case TVN_BEGINDRAGA: {
      NMTREEVIEWA *treeInfo = (NMTREEVIEWA *)inParam;
      POINT        point = treeInfo->ptDrag;
      OnBeginDrag(treeInfo->itemNew.hItem, point.x, point.y);
      return 1;
    }
    case TVN_ITEMEXPANDEDA: {
      NMTREEVIEWA *treeInfo = (NMTREEVIEWA *)inParam;
      OnExpandedItem(treeInfo->itemNew.hItem);
      return 1;
    }
    case TVN_KEYDOWN: {
      NMTVKEYDOWN *keyInfo = (NMTVKEYDOWN *)inParam;
      switch (keyInfo->wVKey) {
        case VK_ESCAPE:
          return OnEscape();
        case VK_RETURN:
          return OnReturn();
        case VK_DELETE:
          return SendEvent(10, 0);
        case VK_TAB:
          return SendEvent(11, 0);
      }
      break;
    }
    case TVN_DELETEITEMA:
      OnDeleteItem(((NMTREEVIEWA *)inParam)->itemOld.hItem);
      break;
    case TVN_SELCHANGINGA:
      if (mFlags & 0x40000) {
        return 1;
      }
      break;
    case NM_CUSTOMDRAW: {
      NMTVCUSTOMDRAW *drawInfo = (NMTVCUSTOMDRAW *)inParam;
      switch (drawInfo->nmcd.dwDrawStage) {
        case CDDS_PREPAINT:
          if (mDialog) {
            SetWindowLongPtrA((HWND)mDialog->GetHandle(), DWLP_MSGRESULT, CDRF_NOTIFYITEMDRAW);
          }
          return CDRF_NOTIFYITEMDRAW;
        case CDDS_ITEMPREPAINT: {
          LPVOID item = (LPVOID)drawInfo->nmcd.dwItemSpec;
          if (!IsItemSelected(item)) {
            OsGuiTreeItemParams *params = GetParams(item);
            NTempest::CImVector  color = params->color;
            if (color.a) {
              drawInfo->clrText = RGB(color.r, color.g, color.b);
            }
          }
          break;
        }
      }
      break;
    }
  }

  return COsControl::OnNotify(inCode, inParam);
}

LPVOID COsTreeView::GetEditControl() {
  return (LPVOID)SendMessageA((HWND)mHandle, TVM_GETEDITCONTROL, 0, 0);
}

BOOL COsTreeView::IsHandleFromControl(LPVOID inHandle) {
  LPVOID editControl = GetEditControl();
  if (editControl && inHandle == editControl) {
    return TRUE;
  }
  return mHandle == inHandle;
}

void COsTreeView::EnableDragDrop(int inVal) {
  LONG style = GetWindowLongA((HWND)mHandle, GWL_STYLE);
  if (inVal) {
    style &= ~TVS_DISABLEDRAGDROP;
  } else {
    style |= TVS_DISABLEDRAGDROP;
  }
  SetWindowLongA((HWND)mHandle, GWL_STYLE, style);
}

void COsTreeView::SetDragDropHandler(int (*inFunc)(const OsGuiTVDDInfo &, LPVOID), LPVOID inParam) {
  mDragHandler = inFunc;
  mDragHandlerParam = inParam;
}

void COsTreeView::CreateDragImage(LPVOID inItem) {
  DestroyDragImage();
  mDragImage = (LPVOID)SendMessageA((HWND)mHandle, TVM_CREATEDRAGIMAGE, 0, (LPARAM)inItem);
}

void COsTreeView::DestroyDragImage() {
  if (mDragImage) {
    ImageList_Destroy((HIMAGELIST)mDragImage);
    mDragImage = NULL;
  }
}

NTempest::CiRect COsTreeView::GetItemRect(LPVOID inItem) {
  NTempest::CiRect itemRect(0);
  RECT             wRect;
  *(LPVOID *)&wRect = inItem;
  SendMessageA((HWND)mHandle, TVM_GETITEMRECT, 1, (LPARAM)&wRect);
  sWinRectToCiRect(&wRect, &itemRect);
  return itemRect;
}

void COsTreeView::RefreshItem(LPVOID inItem) {
  RECT wRect;
  *(LPVOID *)&wRect = inItem;
  SendMessageA((HWND)mHandle, TVM_GETITEMRECT, 1, (LPARAM)&wRect);
  InvalidateRect((HWND)mHandle, &wRect, 0);
}

LPVOID COsTreeView::GetFirstVisibleItem() {
  return (LPVOID)SendMessageA((HWND)mHandle, TVM_GETNEXTITEM, TVGN_FIRSTVISIBLE, 0);
}

void COsTreeView::SetFirstVisibleItem(LPVOID inItem) {
  SetRedraw(0);
  LPVOID lastVisible = (LPVOID)SendMessageA((HWND)mHandle, TVM_GETNEXTITEM, TVGN_LASTVISIBLE, 0);
  EnsureItemVisible(lastVisible);
  EnsureItemVisible(inItem);
  SetRedraw(1);
}

int COsTreeView::RunDragHandler() {
  if (!mDragHandler) {
    return 0;
  }
  return mDragHandler(mDragInfo, mDragHandlerParam);
}

void COsTreeView::OnBeginDrag(LPVOID inItem, int inX, int inY) {
  SetInputFocus();
  SelectItem(inItem, 1);
  mDragInfo.action = 0;
  mDragInfo.dragItem = inItem;
  mDragInfo.targItem = inItem;
  mDragInfo.targX = inX;
  mDragInfo.targY = inY;
  if (!RunDragHandler()) {
    return;
  }

  CreateDragImage(inItem);
  int wx;
  int wy;
  GetPosition(&wx, &wy, 0);
  int              mx = inX + wx;
  int              my = inY + wy;
  NTempest::CiRect itemRect = GetItemRect(inItem);
  int              dragY = my - itemRect.t - wy;
  int              dragX = mx - itemRect.l - wx + 16;
  int              cx;
  int              cy;
  mDialog->GetPosition(&cx, &cy, 0);
  ImageList_BeginDrag((HIMAGELIST)mDragImage, 0, dragX, dragY);
  ImageList_DragEnter((HWND)mDialog->GetHandle(), mx - cx, my - cy);
  SetCapture((HWND)mDialog->GetHandle());
  mDragInfo.dragItem = inItem;
  mDragging = 1;
}

void COsTreeView::OnMouseMove(int inX, int inY) {
  if (!mDragging) {
    return;
  }

  int lx;
  int ly;
  int wx;
  int wy;
  int cx;
  int cy;
  mDialog->GetPosition(&lx, &ly, 1);
  mDialog->GetPosition(&wx, &wy, 0);
  GetPosition(&cx, &cy, 0);
  int x = lx + inX;
  int y = ly + inY;
  ImageList_DragMove(x - wx, y - wy);

  TVHITTESTINFO hitTest;
  hitTest.pt.x = x - cx;
  hitTest.pt.y = y - cy;
  SendMessageA((HWND)mHandle, TVM_HITTEST, 0, (LPARAM)&hitTest);
  mDragInfo.targItem = hitTest.hItem;
  mDragInfo.targX = 0;
  mDragInfo.targY = 0;
  if (hitTest.hItem) {
    NTempest::CiRect itemRect = GetItemRect(hitTest.hItem);
    mDragInfo.targX = x - itemRect.l - cx;
    mDragInfo.targY = y - itemRect.t - cy;
  }
  mDragInfo.action = 1;
  RunDragHandler();
}

void COsTreeView::SetDropTarget(LPVOID inItem) {
  ImageList_DragShowNolock(0);
  SendMessageA((HWND)mHandle, TVM_SELECTITEM, TVGN_DROPHILITE, (LPARAM)inItem);
  ImageList_DragShowNolock(1);
}

void COsTreeView::SetInsertionMark(LPVOID inItem, int inAfter) {
  ImageList_DragShowNolock(0);
  SendMessageA((HWND)mHandle, TVM_SETINSERTMARK, inAfter, (LPARAM)inItem);
  ImageList_DragShowNolock(1);
}

void COsTreeView::OnEndDrag() {
  ImageList_EndDrag();
  ImageList_DragLeave((HWND)mDialog->GetHandle());
  DestroyDragImage();
  ReleaseCapture();
  SetDropTarget(0);
  SetInsertionMark(0, 0);
  SelectItem(mDragInfo.dragItem, 1);
  mDragInfo.action = 2;
  RunDragHandler();
}

int COsTreeView::OnBeginEdit(LPVOID inItem) {
  int result;
  if (mCanEditFunc && !(result = mCanEditFunc(inItem, mCanEditParam))) {
    return result;
  }
  if (mTextLimit != -1) {
    HWND editControl = (HWND)GetEditControl();
    if (editControl) {
      SendMessageA(editControl, EM_LIMITTEXT, mTextLimit, 0);
    }
  }
  return 1;
}

BOOL COsTreeView::OnEndEdit(LPVOID inItem, LPCSTR inNewText) {
  if (!inNewText || !*inNewText) {
    return FALSE;
  }
  SetItemText(inItem, inNewText);
  return TRUE;
}

void COsTreeView::SetTextLimit(int inSize) {
  mTextLimit = inSize;
}

void COsTreeView::EnableFilters(int inVal) {
  mFiltersEnabled = inVal;
}

void COsTreeView::SetFilter(UINT inFilter, int inVal) {
  if (inVal) {
    mFilters |= inFilter;
  } else {
    mFilters &= ~inFilter;
  }
}

BOOL COsTreeView::IsCharacterAllowed(char inChar) {
  if (!GetEditControl()) {
    return TRUE;
  }

  if (!mFiltersEnabled) {
    return TRUE;
  }

  return sIsCharacterAllowed(inChar, mFilters);
}

void COsTreeView::SetCanEditFunction(int (*inFunc)(LPVOID, LPVOID), LPVOID inParam) {
  mCanEditFunc = inFunc;
  mCanEditParam = inParam;
}

void COsTreeView::SetExpandFunction(void (*inFunc)(LPVOID, LPVOID), LPVOID inParam) {
  mExpandFunc = inFunc;
  mExpandParam = inParam;
}

void COsTreeView::OnDeleteItem(LPVOID inItem) {
  TVITEMA itemInfo;
  itemInfo.mask = TVIF_IMAGE;
  itemInfo.hItem = (HTREEITEM)inItem;
  SendMessageA((HWND)mHandle, TVM_GETITEMA, 0, (LPARAM)&itemInfo);
  int imageCount = ImageList_GetImageCount((HIMAGELIST)mImages);
  if (itemInfo.iImage > 0 && itemInfo.iImage < imageCount) {
    *mUnusedImageIDs.New() = itemInfo.iImage;
  }
  GetParams(inItem)->used = 0;
}

int COsTreeView::FindUnusedParams() {
  int numParams = mItemParams.Count();
  for (int i = 0; i < numParams; ++i) {
    if (!mItemParams[i].used) {
      return i;
    }
  }
  return -1;
}

void COsTreeView::InitParams(LPVOID inItem) {
  int paramID = FindUnusedParams();
  if (paramID == -1) {
    mItemParams.New();
    paramID = mItemParams.Count() - 1;
  }
  mItemParams[paramID].used = 1;
  mItemParams[paramID].color = 0;
  mItemParams[paramID].user = NULL;

  TVITEMA itemInfo;
  itemInfo.mask = TVIF_PARAM;
  itemInfo.hItem = (HTREEITEM)inItem;
  itemInfo.lParam = paramID;
  SendMessageA((HWND)mHandle, TVM_SETITEMA, 0, (LPARAM)&itemInfo);
}

OsGuiTreeItemParams *COsTreeView::GetParams(LPVOID inItem) {
  TVITEMA itemInfo;
  itemInfo.mask = TVIF_PARAM;
  itemInfo.hItem = (HTREEITEM)inItem;
  SendMessageA((HWND)mHandle, TVM_GETITEMA, 0, (LPARAM)&itemInfo);
  int paramID = itemInfo.lParam;
  VALIDATE2(paramID >= 0 && paramID < (int)mItemParams.Count(), return FALSE);
  return &mItemParams[paramID];
}

BOOL COsTextButton::OnDraw(LPVOID inContext, UINT inState, NTempest::CiRect &inRect) {
  HDC                 dc = (HDC)inContext;
  NTempest::CImVector color = mActiveColor;
  if (inState & 1) {
    color = mGreyedColor;
  } else if (inState & 4) {
    color = mPushedColor;
  }

  COLORREF winColor = RGB(color.r, color.g, color.b);
  HPEN     pen = CreatePen(PS_SOLID, 1, winColor);
  HPEN     oldPen = (HPEN)SelectObject(dc, pen);
  COLORREF oldColor = SetTextColor(dc, winColor);

  RECT drawRect;
  sCiRectToWinRect(&inRect, &drawRect);
  HBRUSH bgBrush = CreateSolidBrush(GetBkColor(dc));
  FillRect(dc, &drawRect, bgBrush);

  char text[MAX_PATH];
  GetText(text, sizeof(text));
  int textLength = SStrLen(text);
  DrawTextA(dc, text, textLength, &drawRect, DT_WORDBREAK);

  if (mUnderline) {
    SIZE textSize;
    GetTextExtentPoint32A(dc, text, textLength, &textSize);
    int y = drawRect.top + textSize.cy;
    int x = drawRect.left + textSize.cx;
    MoveToEx(dc, drawRect.left, y, 0);
    LineTo(dc, x, y);
  }

  SelectObject(dc, oldPen);
  SetTextColor(dc, oldColor);
  DeleteObject(pen);
  DeleteObject(bgBrush);
  return TRUE;
}

void COsStaticBox::ClearTransparentRects() {
  mTransRect.SetCount(0);
  Refresh(1);
}

void COsStaticBox::AddTransparentRect(const NTempest::CiRect &inRect) {
  *mTransRect.New() = inRect;
  Refresh(1);
}

BOOL COsStaticBox::OnDraw(LPVOID inContext, UINT, NTempest::CiRect &inRect) {
  HDC  dc = (HDC)inContext;
  RECT drawRect;
  sCiRectToWinRect(&inRect, &drawRect);
  HRGN drawRgn = CreateRectRgnIndirect(&drawRect);

  for (UINT i = 0; i < mTransRect.Count(); ++i) {
    RECT transRect;
    sCiRectToWinRect(&mTransRect[i], &transRect);
    HRGN transparentRegion = CreateRectRgnIndirect(&transRect);
    CombineRgn(drawRgn, drawRgn, transparentRegion, RGN_DIFF);
    DeleteObject(transparentRegion);
  }

  int    oldBkMode = SetBkMode(dc, TRANSPARENT);
  HBRUSH brush = CreateSolidBrush(GetBkColor(dc));
  FillRgn(dc, drawRgn, brush);
  SetBkMode(dc, oldBkMode);
  DeleteObject(brush);
  DeleteObject(drawRgn);
  return TRUE;
}

static INT_PTR CALLBACK sSpinButtonProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  COsSpinButton *spin = (COsSpinButton *)sGetOsGuiPointer(hwnd);
  if (spin && msg == WM_LBUTTONUP) {
    spin->OnSpinMouseUp();
  }
  return CallWindowProcA((WNDPROC)GetClassLongPtrA(hwnd, GCLP_WNDPROC), hwnd, msg, wParam, lParam);
}

COsSpinButton::COsSpinButton(COsDialog *inDialog, short inID, UINT inFlags) : COsControl(inDialog, 13, inID, inFlags) {
  Initialize();
}

COsSpinButton::COsSpinButton(LPVOID inWindow, short inID, UINT inFlags) : COsControl(inWindow, 13, inID, inFlags) {
  Initialize();
}

void COsSpinButton::Initialize() {
  SetWindowLongPtrA((HWND)mHandle, GWLP_WNDPROC, (LONG_PTR)sSpinButtonProc);
}

void COsSpinButton::OnSpinMouseUp() {
  SendEvent(5, 0);
}

void COsSpinButton::SetValueRange(int inMinVal, int inMaxVal) {
  SendMessageA((HWND)mHandle, UDM_SETRANGE32, inMinVal, inMaxVal);
}

void COsSpinButton::SetValue(int inVal) {
  SendMessageA((HWND)mHandle, UDM_SETPOS32, 0, inVal);
}

int COsSpinButton::GetValue() {
  return SendMessageA((HWND)mHandle, UDM_GETPOS32, 0, 0);
}

void COsRadioButton::SetValue(int inVal) {
  SendMessageA((HWND)mHandle, BM_SETCHECK, inVal != 0, 0);
}

BOOL COsRadioButton::GetValue() {
  return SendMessageA((HWND)mHandle, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

void COsTabControl::SetValue(int inVal) {
  SendMessageA((HWND)mHandle, TCM_SETCURSEL, inVal, 0);
}

int COsTabControl::GetValue() {
  return SendMessageA((HWND)mHandle, TCM_GETCURSEL, 0, 0);
}

void COsTabControl::InsertItem(LPCSTR inText, int inPos) {
  TCITEMA itemInfo;
  itemInfo.mask = TCIF_TEXT;
  itemInfo.pszText = (char *)inText;
  if (inPos == -1) {
    inPos = GetNumItems();
  }
  SendMessageA((HWND)mHandle, TCM_INSERTITEMA, inPos, (LPARAM)&itemInfo);
}

int COsTabControl::GetNumItems() {
  return (int)SendMessageA((HWND)mHandle, TCM_GETITEMCOUNT, 0, 0);
}

BOOL COsTabControl::OnControlTab() {
  int shiftDown = OsGuiIsModifierKeyDown(1);
  int value = GetValue();
  int numItems = GetNumItems();

  if (shiftDown) {
    --value;
  } else {
    ++value;
  }

  if (value < 0) {
    value = numItems - 1;
  }

  if (value >= numItems) {
    value = 0;
  }

  SetValue(value);
  SendEvent(2, 0);
  return TRUE;
}

void COsListView::InsertColumn(int inPos) {
  if (inPos == -1) {
    inPos = GetNumColumns();
  }

  LVCOLUMNA colInfo;
  colInfo.mask = LVCF_FMT | LVCF_WIDTH | LVCF_TEXT | LVCF_SUBITEM;
  colInfo.fmt = LVCFMT_LEFT;
  colInfo.cx = 50;
  colInfo.iSubItem = inPos;
  colInfo.pszText = "";
  SendMessageA((HWND)mHandle, LVM_INSERTCOLUMNA, inPos, (LPARAM)&colInfo);
  ++mNumCols;
}

void COsListView::DeleteColumn(int inPos) {
  SendMessageA((HWND)mHandle, LVM_DELETECOLUMN, inPos, 0);
  --mNumCols;
}

int COsListView::GetNumColumns() {
  return mNumCols;
}

void COsListView::InsertRow(int inPos) {
  if (inPos == -1) {
    inPos = GetNumRows();
  }

  LVITEMA item;
  item.mask = LVIF_PARAM;
  item.iItem = inPos;
  item.iSubItem = 0;
  item.lParam = 0;
  SendMessageA((HWND)mHandle, LVM_INSERTITEMA, 0, (LPARAM)&item);
}

void COsListView::DeleteRow(int inPos) {
  SendMessageA((HWND)mHandle, LVM_DELETEITEM, inPos, 0);
}

void COsListView::ClearRows() {
  SendMessageA((HWND)mHandle, LVM_DELETEALLITEMS, 0, 0);
}

int COsListView::GetNumRows() {
  return SendMessageA((HWND)mHandle, LVM_GETITEMCOUNT, 0, 0);
}

void COsListView::SetRowColor(int inPos, const NTempest::CImVector &inColor) {
  LVITEMA item;
  item.lParam = *inColor.IV_();
  item.mask = LVIF_PARAM;
  item.iItem = inPos;
  item.iSubItem = 0;
  SendMessageA((HWND)mHandle, LVM_SETITEMA, 0, (LPARAM)&item);
}

NTempest::CImVector COsListView::GetRowColor(int inPos) {
  LVITEMA item;
  item.mask = LVIF_PARAM;
  item.iItem = inPos;
  item.iSubItem = 0;
  SendMessageA((HWND)mHandle, LVM_GETITEMA, 0, (LPARAM)&item);
  return NTempest::CImVector((DWORD)item.lParam);
}

void COsListView::SetItemText(int inRow, int inCol, LPCSTR inText) {
  LVITEMA item;
  item.mask = LVIF_TEXT;
  item.pszText = (char *)inText;
  item.iItem = inRow;
  item.iSubItem = inCol;
  SendMessageA((HWND)mHandle, LVM_SETITEMA, 0, (LPARAM)&item);
}

void COsListView::GetItemText(int inRow, int inCol, char *inBuf, int inBufSize) {
  LVITEMA item;
  item.mask = LVIF_TEXT;
  item.pszText = inBuf;
  item.cchTextMax = inBufSize;
  item.iItem = inRow;
  item.iSubItem = inCol;
  SendMessageA((HWND)mHandle, LVM_GETITEMA, 0, (LPARAM)&item);
}

void COsListView::SetColumnWidth(int inCol, int inWidth) {
  SendMessageA((HWND)mHandle, LVM_SETCOLUMNWIDTH, inCol, (WORD)inWidth);
}

int COsListView::GetColumnWidth(int inCol) {
  return SendMessageA((HWND)mHandle, LVM_GETCOLUMNWIDTH, inCol, 0);
}

void COsListView::SetColumnTitle(int inCol, LPCSTR inText) {
  LVCOLUMNA colInfo;
  colInfo.mask = LVCF_TEXT;
  colInfo.pszText = (char *)inText;
  SendMessageA((HWND)mHandle, LVM_SETCOLUMNA, inCol, (LPARAM)&colInfo);
}

void COsListView::GetColumnTitle(int inCol, char *inBuf, int inBufSize) {
  LVCOLUMNA colInfo;
  colInfo.mask = LVCF_TEXT;
  colInfo.pszText = inBuf;
  colInfo.cchTextMax = inBufSize;
  SendMessageA((HWND)mHandle, LVM_GETCOLUMNA, inCol, (LPARAM)&colInfo);
}

void COsListView::SetColumnJustification(int inCol, int inJustify) {
  int format;
  switch (inJustify) {
    case 0:
      format = LVCFMT_LEFT;
      break;
    case 1:
      format = LVCFMT_CENTER;
      break;
    case 2:
      format = LVCFMT_RIGHT;
      break;
    default:
      return;
  }

  LVCOLUMNA colInfo;
  colInfo.mask = LVCF_FMT;
  colInfo.fmt = format;
  SendMessageA((HWND)mHandle, LVM_SETCOLUMNA, inCol, (LPARAM)&colInfo);
}

void COsListView::EnsureRowVisible(int inRow) {
  SendMessageA((HWND)mHandle, LVM_ENSUREVISIBLE, inRow, 0);
}

void COsListView::SetValue(int inVal) {
  if (inVal < 0 || inVal >= GetNumRows()) {
    inVal = -1;
  }

  static const UINT SelectedState = LVIS_FOCUSED | LVIS_SELECTED;
  LVITEMA           item;
  item.iItem = inVal;
  item.iSubItem = 0;
  item.mask = LVIF_STATE;
  item.stateMask = SelectedState;
  item.state = inVal == -1 ? 0 : SelectedState;
  SendMessageA((HWND)mHandle, LVM_SETITEMSTATE, inVal, (LPARAM)&item);
}

int COsListView::GetValue() {
  int numRows = GetNumRows();
  for (int i = 0; i < numRows; ++i) {
    if (SendMessageA((HWND)mHandle, LVM_GETITEMSTATE, i, LVIS_SELECTED)) {
      return i;
    }
  }
  return -1;
}

void COsListView::OnSizeChange() {
}

void COsListView::OnSelectionChange() {
  SendEvent(2, 0);
}

void COsListView::OnColumnClick(int inCol) {
  SendEvent(15, inCol);
}

int COsListView::OnNotify(int inCode, LPVOID inParam) {
  switch (inCode) {
    case LVN_KEYDOWN:
      switch (((NMLVKEYDOWN *)inParam)->wVKey) {
        case VK_DELETE:
          return SendEvent(10, 0);
        case VK_RETURN:
          return OnReturn();
      }
      break;
    case -301:
      return SendEvent(16, 0);
    case LVN_COLUMNCLICK:
      OnColumnClick(((NMLISTVIEW *)inParam)->iSubItem);
      return 1;
    case NM_CUSTOMDRAW: {
      NMLVCUSTOMDRAW *drawInfo = (NMLVCUSTOMDRAW *)inParam;
      switch (drawInfo->nmcd.dwDrawStage) {
        case CDDS_PREPAINT:
          if (mDialog) {
            SetWindowLongPtrA((HWND)mDialog->GetHandle(), DWLP_MSGRESULT, CDRF_NOTIFYITEMDRAW);
          }
          return CDRF_NOTIFYITEMDRAW;
        case CDDS_ITEMPREPAINT: {
          NTempest::CImVector color = GetRowColor((int)drawInfo->nmcd.dwItemSpec);
          if (color.a) {
            drawInfo->clrText = RGB(color.r, color.g, color.b);
          }
          break;
        }
      }
      break;
    }
    case LVN_ITEMCHANGED: {
      NMLISTVIEW *listInfo = (NMLISTVIEW *)inParam;
      if ((listInfo->uChanged & LVIF_STATE) && ((listInfo->uOldState ^ listInfo->uNewState) & LVIS_SELECTED)) {
        OnSelectionChange();
        return 1;
      }
      break;
    }
  }

  return COsControl::OnNotify(inCode, inParam);
}

BOOL COsListView::OnReturn() {
  return SendEvent(9, 0);
}

void COsToolBar::InitializeToolBar() {
  SendMessageA((HWND)mHandle, TB_SETEXTENDEDSTYLE, 0, TBSTYLE_EX_MIXEDBUTTONS);
  mImageList = ImageList_Create(16, 16, 0x21, 1, 1);
  SendMessageA((HWND)mHandle, TB_SETIMAGELIST, 0, (LPARAM)mImageList);
}

void COsToolBar::SetButtonSize(int inW, int inH) {
  SendMessageA((HWND)mHandle, TB_SETBUTTONSIZE, 0, MAKELPARAM(inW, inH));
}

void COsToolBar::GetButtonSize(int *outW, int *outH) {
  UINT size = SendMessageA((HWND)mHandle, TB_GETBUTTONSIZE, 0, 0);
  *outW = LOWORD(size);
  *outH = HIWORD(size);
}

void COsToolBar::Clear() {
  for (int i = GetNumButtons(); i >= 0; --i) {
    RemoveButton(i);
  }
}

void COsToolBar::AddButton(int inPos) {
  if (inPos == -1) {
    inPos = GetNumButtons();
  }

  TBBUTTON buttonInfo;
  buttonInfo.iBitmap = -2;
  buttonInfo.idCommand = inPos;
  buttonInfo.fsState = TBSTATE_ENABLED;
  buttonInfo.fsStyle = TBSTYLE_BUTTON;
  buttonInfo.dwData = 0;
  buttonInfo.iString = 0;
  SendMessageA((HWND)mHandle, TB_INSERTBUTTON, inPos, (LPARAM)&buttonInfo);
}

void COsToolBar::AddSeparator(int inPos) {
  if (inPos == -1) {
    inPos = GetNumButtons();
  }

  TBBUTTON buttonInfo;
  buttonInfo.iBitmap = -2;
  buttonInfo.idCommand = inPos;
  buttonInfo.fsState = 0;
  buttonInfo.fsStyle = TBSTYLE_SEP;
  buttonInfo.dwData = 0;
  buttonInfo.iString = -1;
  SendMessageA((HWND)mHandle, TB_INSERTBUTTON, inPos, (LPARAM)&buttonInfo);
}

void COsToolBar::RemoveButton(int inPos) {
  SendMessageA((HWND)mHandle, TB_DELETEBUTTON, inPos, 0);
}

int COsToolBar::GetNumButtons() {
  return SendMessageA((HWND)mHandle, TB_BUTTONCOUNT, 0, 0);
}

void COsToolBar::SetButtonImage(int inPos, int inWidth, int inHeight, LPVOID inData) {
  TBBUTTONINFOA buttonInfo;
  buttonInfo.cbSize = sizeof(buttonInfo);
  buttonInfo.dwMask = 0x80000001;
  SendMessageA((HWND)mHandle, TB_GETBUTTONINFO, inPos, (LPARAM)&buttonInfo);

  HDC     dc = GetDC((HWND)mHandle);
  HBITMAP bitmap = sBitmapFromImageData(inWidth, inHeight, inData, dc);
  HBITMAP hmask = sMaskFromImageData(inWidth, inHeight, inData, dc);
  if (buttonInfo.iImage != -2) {
    ImageList_Replace((HIMAGELIST)mImageList, buttonInfo.iImage, bitmap, hmask);
    Refresh(1);
  } else {
    int imageIndex = ImageList_Add((HIMAGELIST)mImageList, bitmap, hmask);
    if (imageIndex != -1) {
      buttonInfo.iImage = imageIndex;
      SendMessageA((HWND)mHandle, TB_SETBUTTONINFO, inPos, (LPARAM)&buttonInfo);
    }
  }

  DeleteObject(bitmap);
  DeleteObject(hmask);
  ReleaseDC((HWND)mHandle, dc);
}

void COsToolBar::SetButtonText(int inPos, LPCSTR inText) {
  TBBUTTONINFOA buttonInfo;
  buttonInfo.cbSize = sizeof(buttonInfo);
  buttonInfo.dwMask = 0x80000002;
  buttonInfo.pszText = (char *)inText;
  SendMessageA((HWND)mHandle, TB_SETBUTTONINFO, inPos, (LPARAM)&buttonInfo);
}

void COsToolBar::GetButtonText(int inPos, char *inBuf, int inBufSize) {
  TBBUTTONINFOA buttonInfo;
  buttonInfo.cbSize = sizeof(buttonInfo);
  buttonInfo.dwMask = 2;
  buttonInfo.pszText = inBuf;
  buttonInfo.cchText = inBufSize;
  SendMessageA((HWND)mHandle, TB_GETBUTTONINFO, inPos, (LPARAM)&buttonInfo);
}

void COsToolBar::EnableButton(int inPos, int inVal) {
  TBBUTTONINFOA buttonInfo;
  buttonInfo.cbSize = sizeof(buttonInfo);
  buttonInfo.dwMask = 0x80000004;
  SendMessageA((HWND)mHandle, TB_GETBUTTONINFO, inPos, (LPARAM)&buttonInfo);
  if (inVal) {
    buttonInfo.fsState |= TBSTATE_ENABLED;
  } else {
    buttonInfo.fsState &= ~TBSTATE_ENABLED;
  }
  SendMessageA((HWND)mHandle, TB_SETBUTTONINFO, inPos, (LPARAM)&buttonInfo);
}

void COsToolBar::CheckButton(int inPos, int inVal) {
  TBBUTTONINFOA buttonInfo;
  buttonInfo.cbSize = sizeof(buttonInfo);
  buttonInfo.dwMask = 0x80000004;
  SendMessageA((HWND)mHandle, TB_GETBUTTONINFO, inPos, (LPARAM)&buttonInfo);
  if (inVal) {
    buttonInfo.fsState |= TBSTATE_CHECKED;
  } else {
    buttonInfo.fsState &= ~TBSTATE_CHECKED;
  }
  SendMessageA((HWND)mHandle, TB_SETBUTTONINFO, inPos, (LPARAM)&buttonInfo);
}

int COsToolBar::OnCommand(int inParam) {
  return SendEvent(0, inParam);
}

static int sConvertScrollMsg(int inWParam) {
  int result = -1;
  switch (LOWORD(inWParam)) {
    case SB_THUMBPOSITION:
      result = 0;
      break;
    case SB_THUMBTRACK:
      result = 1;
      break;
    case SB_LINEDOWN:
      result = 2;
      break;
    case SB_LINEUP:
      result = 3;
      break;
    case SB_PAGEDOWN:
      result = 4;
      break;
    case SB_PAGEUP:
      result = 5;
      break;
    case SB_BOTTOM:
      result = 6;
      break;
    case SB_TOP:
      result = 7;
      break;
  }
  return result;
}

static int sProcessScrollMessage(LPVOID inWindow, int inBarType, int inScrollMsg, int inInc) {
  SCROLLINFO info;
  info.cbSize = sizeof(info);
  info.fMask = SIF_ALL;
  GetScrollInfo((HWND)inWindow, inBarType, &info);

  int oldPos = info.nPos;
  int newPos = oldPos;
  switch (inScrollMsg) {
    case 0:
    case 1:
      newPos = info.nTrackPos;
      break;
    case 2:
      newPos += inInc;
      break;
    case 3:
      newPos -= inInc;
      break;
    case 4:
      newPos += info.nPage;
      break;
    case 5:
      newPos -= info.nPage;
      break;
    case 6:
      newPos = info.nMax;
      break;
    case 7:
      newPos = info.nMin;
      break;
  }

  int maxPos = info.nMax - info.nPage + 1;
  if (newPos > maxPos) {
    newPos = maxPos;
  }
  if (newPos < info.nMin) {
    newPos = info.nMin;
  }
  if (newPos != oldPos) {
    SetScrollPos((HWND)inWindow, inBarType, newPos, TRUE);
  }
  return oldPos - newPos;
}

COsScrollBar::COsScrollBar(COsDialog *inDialog, short inID, UINT inFlags) : COsControl(inDialog, 18, inID, inFlags) {
  Initialize();
}

COsScrollBar::COsScrollBar(LPVOID inWindow, short inID, UINT inFlags) : COsControl(inWindow, 18, inID, inFlags) {
  Initialize();
}

void COsScrollBar::Initialize() {
  mRealMin = 0;
  mRealMax = 100;
  SetPageSize(1);
  UpdateRangeValues();
}

void COsScrollBar::SetRange(int inMin, int inMax) {
  mRealMin = inMin;
  mRealMax = inMax;
  UpdateRangeValues();
}

void COsScrollBar::SetPageSize(int inVal) {
  mPageSize = inVal;
  SCROLLINFO info;
  info.cbSize = sizeof(info);
  info.fMask = SIF_PAGE;
  info.nPage = inVal;
  SetScrollInfo((HWND)mHandle, SB_CTL, &info, TRUE);
  UpdateRangeValues();
}

void COsScrollBar::UpdateRangeValues() {
  int scrollMin = mRealMin;
  int scrollMax = mRealMax + (mPageSize - 1 > 0 ? mPageSize - 1 : 0);
  SendMessageA((HWND)mHandle, SBM_SETRANGEREDRAW, scrollMin, scrollMax);

  SCROLLINFO info;
  info.cbSize = sizeof(info);
  info.fMask = SIF_RANGE;
  info.nMin = scrollMin;
  info.nMax = scrollMax;
  SetScrollInfo((HWND)mHandle, SB_CTL, &info, TRUE);
}

void COsScrollBar::SetValue(int inVal) {
  SendMessageA((HWND)mHandle, SBM_SETPOS, inVal, TRUE);

  SCROLLINFO info;
  info.cbSize = sizeof(info);
  info.fMask = SIF_POS;
  info.nPos = inVal;
  SetScrollInfo((HWND)mHandle, SB_CTL, &info, TRUE);
}

int COsScrollBar::GetValue() {
  return SendMessageA((HWND)mHandle, SBM_GETPOS, 0, 0);
}

int COsScrollBar::OnScroll(int inParam) {
  int scrollMessage = sConvertScrollMsg(inParam);
  if (scrollMessage == -1 || !sProcessScrollMessage(mHandle, SB_CTL, scrollMessage, 1)) {
    return 0;
  }
  return SendEvent(2, 0);
}

BOOL COsScrollBar::OnMouseWheel(int inDelta) {
  if (!inDelta) {
    return FALSE;
  }

  int scrollMessage = (inDelta > 0) + 2;
  if (sProcessScrollMessage(mHandle, SB_CTL, scrollMessage, abs(inDelta))) {
    return SendEvent(2, 0);
  }
  return TRUE;
}

COsDivider::COsDivider(COsDialog *inDialog, short inID, UINT inFlags) : COsControl(inDialog, 19, inID, inFlags), mDragStartPos(0) {
  Initialize();
}

COsDivider::COsDivider(LPVOID inWindow, short inID, UINT inFlags) : COsControl(inWindow, 19, inID, inFlags), mDragStartPos(0) {
  Initialize();
}

COsDivider::~COsDivider() {
}

void COsDivider::Initialize() {
  mDragging = FALSE;
  mTracking = 0;
  mMaxPos = 100000;
  mMinPos = -100000;
  SetWindowLongPtrA((HWND)mHandle, GWLP_WNDPROC, (LONG_PTR)sDividerProc);
}

void COsDivider::UpdateCursor() {
  if (mTracking) {
    OsGuiSetCursor((mFlags & 0x10000) ? 3 : 2);
  } else {
    OsGuiSetCursor(0);
  }
}

void COsDivider::OnDivMouseDown() {
  SetCapture((HWND)mHandle);
  mDragging = TRUE;
  OsGuiGetCursorPosition(&mDragStartMouseX, &mDragStartMouseY);

  NTempest::CiRect parentRect = OsGuiGetWindowRect(GetParent((HWND)mHandle), 1);
  NTempest::CiRect controlRect = OsGuiGetWindowRect(mHandle, 0);
  mDragStartPos = controlRect;
  mDragStartPos.l -= parentRect.l;
  mDragStartPos.r -= parentRect.l;
  mDragStartPos.t -= parentRect.t;
  mDragStartPos.b -= parentRect.t;
  UpdateCursor();
}

void COsDivider::OnDivMouseMove(int, int) {
  TRACKMOUSEEVENT track;
  if (!mTracking) {
    track.cbSize = sizeof(track);
    track.dwFlags = TME_LEAVE;
    track.hwndTrack = (HWND)mHandle;
    mTracking = _TrackMouseEvent(&track);
  }
  UpdateCursor();

  if (mDragging) {
    int curMouseX = 0;
    int curMouseY = 0;
    OsGuiGetCursorPosition(&curMouseX, &curMouseY);
    int dx = curMouseX - mDragStartMouseX;
    int dy = curMouseY - mDragStartMouseY;
    NTempest::CiRect newPos = mDragStartPos;

    if (mFlags & 0x10000) {
      newPos.t += dy;
      if (newPos.t <= mMinPos) {
        newPos.t = mMinPos;
      }
      if (newPos.t >= mMaxPos) {
        newPos.t = mMaxPos;
      }
      newPos.b += newPos.t - mDragStartPos.t;
    } else {
      newPos.l += dx;
      if (newPos.l <= mMinPos) {
        newPos.l = mMinPos;
      }
      if (newPos.l >= mMaxPos) {
        newPos.l = mMaxPos;
      }
      newPos.r += newPos.l - mDragStartPos.l;
    }

    OsGuiSetWindowRect(mHandle, newPos);
    sDoCallback(1, 0, 0);
  }
}

void COsDivider::OnDivMouseUp() {
  if (mDragging) {
    ReleaseCapture();
    mDragging = FALSE;
    SendEvent(2, 0);
  }
  UpdateCursor();
}

void COsDivider::OnDivMouseLeave() {
  mTracking = 0;
  UpdateCursor();
}

void COsDivider::SetPositionRange(int inMin, int inMax) {
  mMinPos = inMin;
  mMaxPos = inMax;
}

static INT_PTR CALLBACK sDividerProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  COsDivider *divider = (COsDivider *)sGetOsGuiPointer(hwnd);
  if (divider) {
    switch (msg) {
      case WM_LBUTTONDOWN:
        divider->OnDivMouseDown();
        break;
      case WM_MOUSEMOVE:
        divider->OnDivMouseMove((short)LOWORD(lParam), (short)HIWORD(lParam));
        break;
      case WM_LBUTTONUP:
        divider->OnDivMouseUp();
        break;
      case WM_MOUSELEAVE:
        divider->OnDivMouseLeave();
        break;
    }
  }
  return CallWindowProcA((WNDPROC)GetClassLongPtrA(hwnd, GCLP_WNDPROC), hwnd, msg, wParam, lParam);
}

COsWindow::COsWindow(LPVOID inWindow) {
  mHandle = inWindow;
  mMinSize.x = -1;
  mMinSize.y = -1;
  sSetOsGuiPointer((HWND)inWindow, this);
}

COsWindow::~COsWindow() {
  sRemoveOsGuiPointer((HWND)mHandle);
}

HICON sWinCursor(int inCursor) {
  VALIDATE2(inCursor >= 0 && inCursor < OSGUI_NUM_CURSORS, return FALSE);
  LPCSTR cursorName;
  switch (inCursor) {
    case 0:
      cursorName = IDC_ARROW;
      break;

    case 1:
      cursorName = IDC_WAIT;
      break;

    case 2:
      cursorName = IDC_SIZEWE;
      break;

    case 3:
      cursorName = IDC_SIZENS;
      break;

    default:
      return NULL;
  }

  return LoadCursorA(0, cursorName);
}

void OsGuiSetCursor(int inCursor) {
  HCURSOR cursor = sWinCursor(inCursor);
  if (cursor) {
    SetCursor(cursor);
  }
}

void OsGuiShowCursor(int inVal) {
  ShowCursor(inVal);
}

void OsGuiGetCursorPosition(int *outX, int *outY) {
  POINT p;
  if (GetCursorPos(&p)) {
    *outX = p.x;
    *outY = p.y;
  }
}

void OsGuiSetWindowTitle(LPVOID inWindow, LPCSTR inText) {
  SetWindowTextA((HWND)inWindow, inText);
}

void OsGuiSetWindowIcon(LPVOID inWindow, LPCSTR inName) {
  HICON oldIcon = (HICON)SetClassLongPtrA((HWND)inWindow, GCLP_HICON, (LONG_PTR)LoadImageA(GetModuleHandleA(0), inName, IMAGE_ICON, 32, 32, 0));
  if (oldIcon) {
    DestroyIcon(oldIcon);
  }
  oldIcon = (HICON)SetClassLongPtrA((HWND)inWindow, GCLP_HICONSM, (LONG_PTR)LoadImageA(GetModuleHandleA(0), inName, IMAGE_ICON, 16, 16, 0));
  if (oldIcon) {
    DestroyIcon(oldIcon);
  }
}

NTempest::CiRect OsGuiGetWindowRect(LPVOID inWindow, int inClientOnly) {
  WINDOWINFO windInfo;
  windInfo.cbSize = sizeof(windInfo);
  GetWindowInfo((HWND)inWindow, &windInfo);

  RECT             wRect = inClientOnly ? windInfo.rcClient : windInfo.rcWindow;
  NTempest::CiRect outRect;
  sWinRectToCiRect(&wRect, &outRect);
  return outRect;
}

void OsGuiSetWindowRect(LPVOID inWindow, const NTempest::CiRect &inRect) {
  SetWindowPos((HWND)inWindow, 0, inRect.l, inRect.t, inRect.Width(), inRect.Height(), SWP_NOZORDER | SWP_NOACTIVATE);
}

void OsGuiBringWindowToFront(LPVOID inWindow) {
  BringWindowToTop((HWND)inWindow);
}

void OsGuiShowWindow(LPVOID inWindow, int inVal) {
  SetWindowPos((HWND)inWindow, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | (inVal ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
}

void OsGuiEnableWindow(LPVOID inWindow, int inVal) {
  EnableWindow((HWND)inWindow, inVal);
}

int OsGuiWindowEnabled(LPVOID inWindow) {
  return IsWindowEnabled((HWND)inWindow);
}

LPVOID OsGuiGetWindow(int inWindowType) {
  switch (inWindowType) {
    case 0:
      ASSERT(s_GxDevWindow);
      return s_GxDevWindow;

    case 1:
      return GetActiveWindow();

    case 2:
      return GetForegroundWindow();
  }

  return NULL;
}

void OsGuiSetGxWindow(LPVOID window) {
  s_GxDevWindow = window;
}

void OsGuiMaximizeWindow(LPVOID inWindow, int inVal) {
  HWND wnd = (HWND)inWindow;
  ShowWindow(wnd, IsWindowVisible(wnd) ? (inVal ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL) : (inVal ? SW_SHOWMAXIMIZED : SW_HIDE));
}

BOOL OsGuiWindowMaximized(LPVOID inWindow) {
  WINDOWPLACEMENT wp;
  wp.length = sizeof(wp);
  GetWindowPlacement((HWND)inWindow, &wp);
  return wp.showCmd == SW_SHOWMAXIMIZED;
}

void OsGuiMinimizeWindow(LPVOID inWindow, int inVal) {
  HWND wnd = (HWND)inWindow;
  ShowWindow(wnd, IsWindowVisible(wnd) ? (inVal ? SW_SHOWMINIMIZED : SW_SHOWNORMAL) : (inVal ? SW_MINIMIZE : SW_HIDE));
}

BOOL OsGuiWindowMinimized(LPVOID inWindow) {
  WINDOWPLACEMENT wp;
  wp.length = sizeof(wp);
  GetWindowPlacement((HWND)inWindow, &wp);
  return wp.showCmd == SW_SHOWMINIMIZED;
}

NTempest::CiRect OsGuiGetWindowRestoredRect(LPVOID inWindow) {
  WINDOWPLACEMENT wp;
  wp.length = sizeof(wp);
  GetWindowPlacement((HWND)inWindow, &wp);

  NTempest::CiRect restRect;
  sWinRectToCiRect(&wp.rcNormalPosition, &restRect);
  return restRect;
}
void OsGuiSetWindowRestoredRect(LPVOID inWindow, const NTempest::CiRect &inRect) {
  WINDOWPLACEMENT wp;
  wp.length = sizeof(wp);
  GetWindowPlacement((HWND)inWindow, &wp);
  RECT winRect;
  sCiRectToWinRect(&inRect, &winRect);
  wp.rcNormalPosition = winRect;
  wp.showCmd = IsWindowVisible((HWND)inWindow) ? SW_SHOWNA : SW_HIDE;
  SetWindowPlacement((HWND)inWindow, &wp);
}

BOOL OsGuiWindowIsCursorInside(LPVOID inWindow, int inClientOnly) {
  int cx = 0;
  int cy = 0;
  OsGuiGetCursorPosition(&cx, &cy);
  POINT cursor = {cx, cy};
  BOOL result;
  if (WindowFromPoint(cursor) == inWindow) {
    result = TRUE;
    if (inClientOnly) {
      NTempest::CiRect winRect = OsGuiGetWindowRect(inWindow, 1);
      result = winRect.Contains(NTempest::C2iVector(cx, cy));
    }
  } else {
    result = FALSE;
  }
  return result;
}

NTempest::CiRect OsGuiGetScreenBounds() {
  RECT             workArea;
  NTempest::CiRect sb;
  SystemParametersInfoA(SPI_GETWORKAREA, 0, &workArea, 0);
  sWinRectToCiRect(&workArea, &sb);
  return sb;
}

void OsGuiBeep() {
  MessageBeep(0);
}

int OsGuiMessageBox(LPVOID inParentWindow, int inStyle, LPCSTR inMessage, LPCSTR inTitle) {
  UINT messageBoxStyle = 0;
  int  result;

  switch (inStyle) {
    case 0:
      messageBoxStyle = MB_OK;
      break;
    case 1:
      messageBoxStyle = MB_OKCANCEL;
      break;
    case 2:
      messageBoxStyle = MB_YESNO;
      break;
    case 3:
      messageBoxStyle = MB_YESNOCANCEL;
      break;
  }

  if (!inTitle) {
    inTitle = "";
  }
  result = 2;
  switch (MessageBoxA((HWND)inParentWindow, inMessage, inTitle, messageBoxStyle)) {
    case IDOK:
    case IDYES:
      result = 0;
      break;
    case IDNO:
      result = 1;
      break;
  }
  return result;
}

BOOL OsGuiIsModifierKeyDown(int inKey) {
  int virtualKey;

  ASSERT(inKey >= 0 && inKey < OSGUI_NUM_MOD_KEYS);

  switch (inKey) {
    case 0:
      virtualKey = VK_CONTROL;
      break;

    case 1:
      virtualKey = VK_SHIFT;
      break;

    case 2:
      virtualKey = VK_MENU;
      break;

    default:
      ASSERT(0);
      return FALSE;
  }

  return (GetKeyState(virtualKey) & 0xF000) != 0;
}

void OsGuiGetHotkeyText(const OsGuiMenuHotkey &inHotkey, char *inBuf, int inBufSize) {
  sGetHotkeyText(inHotkey.keyID, inHotkey.modKeyID, inBuf, inBufSize);
}

NTempest::CImVector OsGuiGetColor(int inColorType) {
  NTempest::CImVector color;
  DWORD               value;
  int                 index = -1;

  switch (inColorType) {
    case 0:
      index = COLOR_BTNFACE;
      break;
    case 1:
      index = COLOR_WINDOW;
      break;
  }

  if (index == -1) {
    return color;
  }

  value = GetSysColor(index);
  color.r = GetRValue(value);
  color.g = GetGValue(value);
  color.b = GetBValue(value);
  color.a = 0xFF;

  return color;
}

void COsWindow::SetMinSize(int inW, int inH) {
  mMinSize.x = inW;
  mMinSize.y = inH;
}

void COsWindow::GetMinSize(int *outW, int *outH) {
  *outW = mMinSize.x;
  *outH = mMinSize.y;
}

void COsWindow::SetCursor(int inCursor) {
  HCURSOR cursor = sWinCursor(inCursor);
  if (cursor) {
    SetClassLongPtrA((HWND)mHandle, GCLP_HCURSOR, (LONG_PTR)cursor);
  }
}

void COsWindow::SetIcon(LPCSTR inName) {
  OsGuiSetWindowIcon(mHandle, inName);
}

void COsWindow::SetInputFocus() {
  SetFocus((HWND)mHandle);
}

LRESULT OsGuiWindowProc(LPVOID _hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
  HWND hwnd = (HWND)_hWnd;
  switch (uMsg) {
    case WM_COMMAND:
      if (!lParam) {
        if ((wParam >> 16) == 0 || (wParam >> 16) == 1) {
          int command = sMenuRaw2RealID(LOWORD(wParam));
          sDoCallback(0, (command >> 8) & 0xFF, command & 0xFF);
        }
        break;
      } else {
        COsControl *control = (COsControl *)sGetOsGuiPointer((HWND)lParam);
        if (!control) {
          return 0;
        }
        return control->OnCommand(wParam);
      }
    case WM_NOTIFY: {
      NMHDR      *notify = (NMHDR *)lParam;
      COsControl *control = (COsControl *)sGetOsGuiPointer(notify->hwndFrom);
      if (!control) {
        return 0;
      }
      return control->OnNotify(notify->code, notify);
    }
    case WM_ENTERIDLE:
      sDoCallback(1, 0, 0);
      break;
    case WM_HSCROLL:
    case WM_VSCROLL:
      if (lParam) {
        COsControl *control = (COsControl *)sGetOsGuiPointer((HWND)lParam);
        if (!control) {
          return 0;
        }
        return control->OnScroll(wParam);
      }
      break;
    case WM_DRAWITEM:
      return sHandleDrawItem(lParam);
    case WM_ENTERMENULOOP:
    case WM_ENTERSIZEMOVE:
      sStartIdle();
      return 0;
    case WM_EXITMENULOOP:
    case WM_EXITSIZEMOVE:
      sStopIdle();
      return 0;
    case WM_CTLCOLORBTN:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORSCROLLBAR:
    case WM_CTLCOLORSTATIC:
      return (LRESULT)sHandleCtlColor(wParam, lParam);
  }

  COsWindow *window = (COsWindow *)sGetOsGuiPointer(hwnd);
  if (window) {
    switch (uMsg) {
      case WM_GETMINMAXINFO: {
        int minX;
        int minY;
        window->GetMinSize(&minX, &minY);
        MINMAXINFO *minMaxInfo = (MINMAXINFO *)lParam;
        if (minX != -1) {
          minMaxInfo->ptMinTrackSize.x = minX;
        }
        if (minY != -1) {
          minMaxInfo->ptMinTrackSize.y = minY;
        }
        return 0;
      }
      case WM_SIZE:
        window->OnResize();
        break;
    }
  }
  return DefWindowProcA(hwnd, uMsg, wParam, lParam);
}

void COsWindow::OnResize() {
}
