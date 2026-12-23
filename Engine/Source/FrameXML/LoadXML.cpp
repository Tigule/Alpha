#include "LoadXML.h"

#include "Base/Status.h"
#include "Frame/CSimpleRender.h"
#include "XMLTree.h"

#include <storm.h>

BOOL StringToFramePoint(LPCSTR string, FRAMEPOINT &point) {
  struct FRAMEPOINTNAME {
    FRAMEPOINT point;
    LPCSTR     name;
  };

  FRAMEPOINTNAME framePointNames[FRAMEPOINT_NUMPOINTS] = {
      {     FRAMEPOINT_BOTTOM,      "BOTTOM"},
      { FRAMEPOINT_BOTTOMLEFT,  "BOTTOMLEFT"},
      {FRAMEPOINT_BOTTOMRIGHT, "BOTTOMRIGHT"},
      {     FRAMEPOINT_CENTER,      "CENTER"},
      {        FRAMEPOINT_TOP,         "TOP"},
      {   FRAMEPOINT_TOPRIGHT,    "TOPRIGHT"},
      {    FRAMEPOINT_TOPLEFT,     "TOPLEFT"},
      {       FRAMEPOINT_LEFT,        "LEFT"},
      {      FRAMEPOINT_RIGHT,       "RIGHT"}
  };
  UINT index;

  for (index = 0; index < FRAMEPOINT_NUMPOINTS; ++index) {
    if (!SStrCmpI(framePointNames[index].name, string, 0x7FFFFFFF)) {
      point = framePointNames[index].point;
      return TRUE;
    }
  }

  return FALSE;
}

BOOL StringToDrawLayer(LPCSTR string, UINT &drawLayer) {
  struct DRAWLAYERNAME {
    UINT   drawLayer;
    LPCSTR name;
  };

  DRAWLAYERNAME drawLayerNames[5] = {
      {0, "BACKGROUND"},
      {1,     "BORDER"},
      {2,    "ARTWORK"},
      {3,    "OVERLAY"},
      {4,  "HIGHLIGHT"}
  };
  UINT index;

  for (index = 0; index < 5; ++index) {
    if (!SStrCmpI(drawLayerNames[index].name, string, 0x7FFFFFFF)) {
      drawLayer = drawLayerNames[index].drawLayer;
      return TRUE;
    }
  }

  return FALSE;
}

BOOL StringToBlendMode(LPCSTR string, EGxBlend &blendMode) {
  struct BLENDMODENAME {
    EGxBlend blendMode;
    LPCSTR   name;
  };

  BLENDMODENAME blendModeNames[4] = {
      {  GxBlend_Opaque,  "DISABLE"},
      {   GxBlend_Alpha,    "BLEND"},
      {GxBlend_AlphaKey, "ALPHAKEY"},
      {     GxBlend_Add,      "ADD"}
  };
  UINT index;

  for (index = 0; index < 4; ++index) {
    if (!SStrCmpI(blendModeNames[index].name, string, 0x7FFFFFFF)) {
      blendMode = blendModeNames[index].blendMode;
      return TRUE;
    }
  }

  return FALSE;
}

BOOL StringToJustify(LPCSTR string, UINT &justify) {
  struct JUSTIFYNAME {
    UINT   justify;
    LPCSTR name;
  };

  JUSTIFYNAME justifyNames[6] = {
      {0x01,   "LEFT"},
      {0x02, "CENTER"},
      {0x04,  "RIGHT"},
      {0x08,    "TOP"},
      {0x10, "MIDDLE"},
      {0x20, "BOTTOM"}
  };
  UINT index;

  for (index = 0; index < 6; ++index) {
    if (!SStrCmpI(justifyNames[index].name, string, 0x7FFFFFFF)) {
      justify = justifyNames[index].justify;
      return TRUE;
    }
  }

  return FALSE;
}

BOOL StringToBOOL(LPCSTR string) {
  return (string && !SStrCmpI(string, "true", 0x7FFFFFFF)) || SStrToInt(string);
}

BOOL LoadXML_Value(const XMLNode *node, float &value, CStatus *status) {
  const XMLNode *child;
  LPCSTR         attribute;

  value = 0.0f;

  child = node->GetChild();
  if (!child) {
    status->Add(STATUS_WARNING, "No child node in element: %s", node->GetName());
    return FALSE;
  }

  if (!SStrCmpI(child->GetName(), "AbsValue", 0x7FFFFFFF)) {
    attribute = child->GetAttributeByName("val");
    if (attribute && *attribute) {
      float pixels = SStrToFloat(attribute);
      value = (pixels / 1024.0f) * 0.8f;
    }

    return TRUE;
  }

  if (!SStrCmpI(child->GetName(), "RelValue", 0x7FFFFFFF)) {
    attribute = child->GetAttributeByName("val");
    if (attribute && *attribute) {
      value = SStrToFloat(attribute);
    }

    return TRUE;
  }

  status->Add(STATUS_WARNING, "Unknown child node in %s element: %s", node->GetName(), child->GetName());
  return FALSE;
}

BOOL LoadXML_Dimensions(const XMLNode *node, float &width, float &height, CStatus *status) {
  const XMLNode *child;
  LPCSTR         value;

  width = 0.0f;
  height = 0.0f;

  child = node->GetChild();
  if (!child) {
    status->Add(STATUS_WARNING, "No child node in element: %s", node->GetName());
    return FALSE;
  }

  if (!SStrCmpI(child->GetName(), "AbsDimension", 0x7FFFFFFF)) {
    value = child->GetAttributeByName("x");
    if (value && *value) {
      float pixels = SStrToFloat(value);
      width = (pixels / 1024.0f) * 0.8f;
    }

    value = child->GetAttributeByName("y");
    if (value && *value) {
      float pixels = SStrToFloat(value);
      height = (pixels / 1024.0f) * 0.8f;
    }

    return TRUE;
  }

  if (!SStrCmpI(child->GetName(), "RelDimension", 0x7FFFFFFF)) {
    value = child->GetAttributeByName("x");
    if (value && *value) {
      width = SStrToFloat(value);
    }

    value = child->GetAttributeByName("y");
    if (value && *value) {
      height = SStrToFloat(value);
    }

    return TRUE;
  }

  status->Add(STATUS_WARNING, "Unknown child node in %s element: %s", node->GetName(), child->GetName());
  return FALSE;
}

BOOL LoadXML_Insets(const XMLNode *node, float &left, float &right, float &top, float &bottom, CStatus *status) {
  const XMLNode *child;
  LPCSTR         attribute;

  left = 0.0f;
  right = 0.0f;
  top = 0.0f;
  bottom = 0.0f;

  child = node->GetChild();
  if (!child) {
    status->Add(STATUS_WARNING, "No child node in element: %s", node->GetName());
    return FALSE;
  }

  if (!SStrCmpI(child->GetName(), "AbsInset", 0x7FFFFFFF)) {
    attribute = child->GetAttributeByName("right");
    if (attribute && *attribute) {
      float pixels = SStrToFloat(attribute);
      right = (pixels / 1024.0f) * 0.8f;
    }

    attribute = child->GetAttributeByName("left");
    if (attribute && *attribute) {
      float pixels = SStrToFloat(attribute);
      left = (pixels / 1024.0f) * 0.8f;
    }

    attribute = child->GetAttributeByName("top");
    if (attribute && *attribute) {
      float pixels = SStrToFloat(attribute);
      top = (pixels / 1024.0f) * 0.8f;
    }

    attribute = child->GetAttributeByName("bottom");
    if (attribute && *attribute) {
      float pixels = SStrToFloat(attribute);
      bottom = (pixels / 1024.0f) * 0.8f;
    }

    return TRUE;
  }

  if (!SStrCmpI(child->GetName(), "RelInset", 0x7FFFFFFF)) {
    attribute = child->GetAttributeByName("right");
    if (attribute && *attribute) {
      right = SStrToFloat(attribute);
    }

    attribute = child->GetAttributeByName("left");
    if (attribute && *attribute) {
      left = SStrToFloat(attribute);
    }

    attribute = child->GetAttributeByName("top");
    if (attribute && *attribute) {
      top = SStrToFloat(attribute);
    }

    attribute = child->GetAttributeByName("bottom");
    if (attribute && *attribute) {
      bottom = SStrToFloat(attribute);
    }

    return TRUE;
  }

  status->Add(STATUS_WARNING, "Unknown child node in %s element: %s", node->GetName(), child->GetName());
  return FALSE;
}

BOOL LoadXML_Color(const XMLNode *node, NTempest::CImVector &color, CStatus *status) {
  LPCSTR attribute;
  float  red = 0.0f;
  float  green = 0.0f;
  float  blue = 0.0f;
  float  alpha = 1.0f;

  attribute = node->GetAttributeByName("r");
  if (attribute && *attribute) {
    red = max(min(SStrToFloat(attribute), 1.0f), 0.0f);
  }

  attribute = node->GetAttributeByName("g");
  if (attribute && *attribute) {
    green = max(min(SStrToFloat(attribute), 1.0f), 0.0f);
  }

  attribute = node->GetAttributeByName("b");
  if (attribute && *attribute) {
    blue = max(min(SStrToFloat(attribute), 1.0f), 0.0f);
  }

  attribute = node->GetAttributeByName("a");
  if (attribute && *attribute) {
    alpha = max(min(SStrToFloat(attribute), 1.0f), 0.0f);
  }

  color.Set(alpha, red, green, blue);
  return TRUE;
}

CSimpleTexture *LoadXML_Texture(const XMLNode *node, CSimpleFrame *frame, CStatus *status) {
  CSimpleTexture *texture = new (ALLOC(sizeof(CSimpleTexture))) CSimpleTexture(frame, 2, 1);

  texture->PreLoadXML(node, status);
  texture->LoadXML(node, status);
  texture->PostLoadXML(node, status);
  return texture;
}

CSimpleFontString *LoadXML_String(const XMLNode *node, CSimpleFrame *frame, CStatus *status) {
  CSimpleFontString *fontString = new (ALLOC(sizeof(CSimpleFontString))) CSimpleFontString(frame, 2, 1);

  fontString->PreLoadXML(node, status);
  fontString->LoadXML(node, status);
  fontString->PostLoadXML(node, status);
  return fontString;
}
