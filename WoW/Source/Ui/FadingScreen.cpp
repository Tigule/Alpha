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

#include <Base/Handle.h>
#include <Event/EvtApi.h>
#include <Gx/Gx.h>
#include <Os/OsTime.h>
#include <Scrn/Scrn.h>
#include <Tempest/c2vector.h>
#include <Tempest/c3vector.h>
#include <Tempest/cimvector.h>


enum {
  FADING_NONE = 0,
  FADING_OUT = 1,
  FADING_IN = 2
};

static BYTE      s_fadingScreenEnabled = 0;
static BYTE      s_drawingFadingScreen = 0;
static HLAYER    s_fadingScreenLayer;
static int       s_fadingMode;
static float     s_fadingTime;
static DWORD     s_fadingStart;
static BYTE      s_fadingComplete;
static void (*s_fadedCallback)(LPVOID);
static LPVOID  s_fadedCallbackParam;
static CGxTex *s_textureHandle;

static void FadingScreenPaint(LPVOID param, const RECTF *rect, const RECTF *visibleRect, float alpha);

static BOOL EatEvent(LPCVOID data, LPVOID param) {
  return FALSE;
}

static void RegisterHandlers() {
  EventRegisterEx(EVENT_ID_CHAR, EatEvent, 0, 8.0f);
  EventRegisterEx(EVENT_ID_KEYDOWN, EatEvent, 0, 8.0f);
  EventRegisterEx(EVENT_ID_KEYUP, EatEvent, 0, 8.0f);
  EventRegisterEx(EVENT_ID_KEYDOWN_REPEATING, EatEvent, 0, 8.0f);
  EventRegisterEx(EVENT_ID_MOUSEDOWN, EatEvent, 0, 8.0f);
  EventRegisterEx(EVENT_ID_MOUSEUP, EatEvent, 0, 8.0f);
  EventRegisterEx(EVENT_ID_MOUSEMOVE, EatEvent, 0, 8.0f);
}

static void UnregisterHandlers() {
  EventUnregister(EVENT_ID_CHAR, EatEvent);
  EventUnregister(EVENT_ID_KEYDOWN, EatEvent);
  EventUnregister(EVENT_ID_KEYDOWN_REPEATING, EatEvent);
  EventUnregister(EVENT_ID_KEYUP, EatEvent);
  EventUnregister(EVENT_ID_MOUSEDOWN, EatEvent);
  EventUnregister(EVENT_ID_MOUSEUP, EatEvent);
  EventUnregister(EVENT_ID_MOUSEMOVE, EatEvent);
}

static void FadingScreenCleanup() {
  HandleClose((HOBJECT)s_fadingScreenLayer);
  GxTexDestroy(s_textureHandle);
  UnregisterHandlers();
  s_fadingScreenEnabled = 0;
  s_drawingFadingScreen = 0;
}

static void FadingScreenPaint(LPVOID, const RECTF *, const RECTF *, float) {
  static WORD indices[4] = {0, 1, 2, 3};
  static NTempest::C3Vector position[4] = {
      NTempest::C3Vector(0.0f, 0.0f, 0.0f), NTempest::C3Vector(1.0f, 0.0f, 0.0f), NTempest::C3Vector(0.0f, 1.0f, 0.0f),
      NTempest::C3Vector(1.0f, 1.0f, 0.0f)
  };
  static NTempest::C2Vector texCoord[4] = {
      NTempest::C2Vector(0.0f, 1.0f), NTempest::C2Vector(1.0f, 1.0f), NTempest::C2Vector(0.0f, 0.0f), NTempest::C2Vector(1.0f, 0.0f)
  };
  static NTempest::C3Vector normal(0.0f, 0.0f, 1.0f);

  BYTE                fadeComplete = 0;
  NTempest::CImVector color(0xFFFFFFFF);
  float               elapsed;

  if (s_fadingMode) {
    elapsed = 0.0f;
    if (s_drawingFadingScreen) {
      elapsed = (float)(OsGetAsyncTimeMs() - s_fadingStart) * 0.001f;
    } else {
      s_fadingStart = OsGetAsyncTimeMs();
    }

    if (elapsed >= s_fadingTime) {
      fadeComplete = 1;
      if (s_fadingMode == FADING_IN)
        color.SetA(255);
      else
        color.SetA(0);
    } else {
      BYTE fadeAlpha = NTempest::CMath::ftol_0_256_(elapsed / s_fadingTime * 255.0f);
      if (s_fadingMode == FADING_IN)
        color.SetA(fadeAlpha);
      else
        color.SetA(255 - fadeAlpha);
    }
  }

  GxRsPush();
  GxRsSet(GxRs_Lighting, 0);
  GxRsSet(GxRs_Fog, 0);
  GxRsSet(GxRs_Blend, GxBlend_Alpha);
  GxVertexShaderSelect(GxVS_PassThru);
  GxPrimLockVertexPtrs(4, position, sizeof(NTempest::C3Vector), &normal, 0, &color, 0, 0, 0, texCoord, sizeof(NTempest::C2Vector), 0, 0);
  GxRsSet(GxRs_Texture0, s_textureHandle);
  GxPrimDrawElements(GxPrim_TriangleStrip, 4, indices);
  GxPrimUnlockVertexPtrs();
  GxRsPop();

  s_drawingFadingScreen = 1;
  if (s_fadingComplete) {
    if (s_fadingMode == 1) {
      FadingScreenCleanup();
    }

    s_fadingMode = 0;
    s_fadingComplete = 0;
    if (s_fadedCallback) {
      s_fadedCallback(s_fadedCallbackParam);
    }
  } else if (fadeComplete) {
    s_fadingComplete = 1;
  }
}

void EnableFadingScreen(float fadeTime, void (*fadedCallback)(LPVOID), LPVOID param) {
  RECTF rect;

  if (s_fadingScreenEnabled) {
    FadingScreenCleanup();
  }

  GxTexCreate(8, 8, GxTex_Argb8888, CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), (LPVOID)0xFF000000, GxuUpdateSingleColorTexture, s_textureHandle);

  rect.left = 0.0f;
  rect.bottom = 0.0f;
  rect.right = 1.0f;
  rect.top = 1.0f;
  ScrnLayerCreate(&rect, 10.0f, fadeTime == 0.0f ? 6 : 7, 0, FadingScreenPaint, &s_fadingScreenLayer);
  RegisterHandlers();

  s_fadedCallback = fadedCallback;
  s_fadedCallbackParam = param;
  s_fadingScreenEnabled = 1;
  s_drawingFadingScreen = 0;
  s_fadingMode = 2;
  s_fadingTime = fadeTime;
  s_fadingComplete = 0;
}

void DisableFadingScreen(float fadeTime, void (*fadedCallback)(LPVOID), LPVOID param) {
  if (s_fadingScreenEnabled) {
    s_fadingTime = fadeTime;
    s_drawingFadingScreen = 0;
    s_fadingMode = 1;
    s_fadingComplete = 0;
    s_fadedCallback = fadedCallback;
    s_fadedCallbackParam = param;
  }
}
