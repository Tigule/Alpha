#include <Base/Base.h>

#include "Frame/CSimpleTop.h"
#include "Frame/CSimpleHTML.h"

#include <lauxlib.h>
#include <lua.h>

static int CSimpleHTML_SetText(lua_State *L) {
  CSimpleHTML *object = (CSimpleHTML *)FrameScript_GetObjectThis(L);

  object->SetText(lua_tostring(L, 2), 0);
  return 0;
}

static int CSimpleHTML_SetTextColor(lua_State *L) {
  CSimpleHTML *object = (CSimpleHTML *)FrameScript_GetObjectThis(L);

  NTempest::CImVector color;
  FrameScript_GetColor(L, 2, color);

  for (UINT i = 0; i < NUM_HTML_TEXT_TYPES; ++i) {
    CSimpleFontStringAttributes attrib(object->GetTextAttributes((HTML_TEXT_TYPE)i));
    attrib.SetColor(color);
    object->SetTextAttributes(attrib, (HTML_TEXT_TYPE)i);
  }

  return 0;
}

static FrameScript_Method SimpleHTMLMethods[2] = {
    {     "SetText",      CSimpleHTML_SetText},
    {"SetTextColor", CSimpleHTML_SetTextColor}
};

TSHashTable<FrameScriptObject_Variable, HASHKEY_STR> CSimpleHTML::s_scriptMethods;

void CSimpleHTML::RegisterScriptMethods() {
  FrameScript_Object::FillScriptMethodTable(SimpleHTMLMethods, 2, s_scriptMethods);
}

void CSimpleHTML::UnregisterScriptMethods() {
  FrameScript_Object::EmptyScriptMethodTable(s_scriptMethods);
}

BOOL CSimpleHTML::LookupScriptMethod(lua_State *L, LPCSTR name) {
  if (FrameScript_Object::LookupScriptMethod(L, name, s_scriptMethods)) {
    return TRUE;
  }

  return CSimpleFrame::LookupScriptMethod(L, name);
}
