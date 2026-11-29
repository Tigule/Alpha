#include <Base/Base.h>

#include "Frame/CSimpleHTML.h"

#include "Base/Status.h"
#include "FrameXML/LoadXML.h"
#include "FrameXML/XMLTree.h"
#include "Gxu/GxuFont.h"
#include "Services/TextBlock.h"

#include <storm.h>

CSimpleHTML::CSimpleHTML(CSimpleFrame *parent) : CSimpleHyperlinkedFrame(parent) {
}

CSimpleHTML::~CSimpleHTML() {
  ClearContent();
}

void CSimpleHTML::LoadXML(const XMLNode *node, CStatus *status) {
  CSimpleFrame::LoadXML(node, status);

  const XMLNode *child;
  for (child = node->GetChild(); child; child = child->GetSibling()) {
    if (!SStrCmpI(child->GetName(), "FontString", 0x7FFFFFFF)) {
      CSimpleFontString *string = LoadXML_String(child, this, status);
      m_attrib[HTML_TEXT_NORMAL] = *string;
      DELIFUSED(string);
      continue;
    }

    if (!SStrCmpI(child->GetName(), "FontStringHeader1", 0x7FFFFFFF)) {
      CSimpleFontString *string = LoadXML_String(child, this, status);
      m_attrib[HTML_TEXT_HEADER1] = *string;
      DELIFUSED(string);
      continue;
    }

    if (!SStrCmpI(child->GetName(), "FontStringHeader2", 0x7FFFFFFF)) {
      CSimpleFontString *string = LoadXML_String(child, this, status);
      m_attrib[HTML_TEXT_HEADER2] = *string;
      DELIFUSED(string);
      continue;
    }

    if (!SStrCmpI(child->GetName(), "FontStringHeader3", 0x7FFFFFFF)) {
      CSimpleFontString *string = LoadXML_String(child, this, status);
      m_attrib[HTML_TEXT_HEADER3] = *string;
      DELIFUSED(string);
      continue;
    }
  }
}

bool CSimpleHTML::SetText(LPCSTR text, CStatus *status) {
  static CStatus s_nullStatus;

  if (!status) {
    status = &s_nullStatus;
  }

  ClearContent();

  XMLTree *tree = XMLTree_Load(text, SStrLen(text));
  if (!tree) {
    AddText(text, m_attrib[HTML_TEXT_NORMAL]);
    return false;
  }

  const XMLNode *root = XMLTree_GetRoot(tree);
  if (SStrCmpI(root->GetName(), "HTML", 0x7FFFFFFF)) {
    status->Add(STATUS_WARNING, "Unknown element type: %s (expected HTML)", root->GetName());
    XMLTree_Free(tree);
    AddText(text, m_attrib[HTML_TEXT_NORMAL]);
    return false;
  }

  const XMLNode *child;
  for (child = root->GetChild(); child; child = child->GetSibling()) {
    if (!SStrCmpI(child->GetName(), "BODY", 0x7FFFFFFF)) {
      ParseBODY(child, status);
    } else {
      status->Add(STATUS_WARNING, "Unknown element type: %s (expected BODY)", child->GetName());
    }
  }

  XMLTree_Free(tree);
  return true;
}

void CSimpleHTML::ClearContent() {
  ITERATELIST(REGIONNODE, m_content, node) {
    DELIFUSED(node->region);
    ITERATE_DELETE;
  }

  m_layoutAnchor = NULL;
  m_layoutOffset = 0.0f;

  while (m_hyperlinks.Head()) {
    CSimpleHyperlinkButton *button = m_hyperlinks.Head();

    m_hyperlinks.UnlinkNode(button);
    ReleaseHyperlinkButton(button);
  }
}

void CSimpleHTML::ParseBODY(const XMLNode *node, CStatus *status) {
  const XMLNode *child;

  for (child = node->GetChild(); child; child = child->GetSibling()) {
    if (!SStrCmpI(child->GetName(), "H1", 0x7FFFFFFF)) {
      ParseP(child, HTML_TEXT_HEADER1, status);
    } else if (!SStrCmpI(child->GetName(), "H2", 0x7FFFFFFF)) {
      ParseP(child, HTML_TEXT_HEADER2, status);
    } else if (!SStrCmpI(child->GetName(), "H3", 0x7FFFFFFF)) {
      ParseP(child, HTML_TEXT_HEADER3, status);
    } else if (!SStrCmpI(child->GetName(), "P", 0x7FFFFFFF)) {
      ParseP(child, HTML_TEXT_NORMAL, status);
    } else if (!SStrCmpI(child->GetName(), "BR", 0x7FFFFFFF)) {
      AddText("\n", m_attrib[HTML_TEXT_NORMAL]);
    } else if (!SStrCmpI(child->GetName(), "IMG", 0x7FFFFFFF)) {
      ParseIMG(child, status);
    } else {
      status->Add(STATUS_WARNING, "Unknown element type: %s", child->GetName());
    }
  }
}

void CSimpleHTML::ParseP(const XMLNode *node, HTML_TEXT_TYPE textType, CStatus *status) {
  LPCSTR                       body;
  LPCSTR                       link;
  CSimpleFontStringAttributes *attrib;
  int                          extralen;
  int                          offset;
  UINT                         flag;

  attrib = &m_attrib[textType];

  if (!(LPCSTR)attrib->m_font) {
    attrib = &m_attrib[HTML_TEXT_NORMAL];
  }

  attrib->m_styleFlags = (attrib->m_styleFlags & ~0x7U) | 0x1;
  attrib->m_flags |= CSimpleFontStringAttributes::FLAG_STYLE_UPDATE;

  LPCSTR value = node->GetAttributeByName("align");
  if (value && *value && StringToJustify(value, flag)) {
    attrib->m_styleFlags = (attrib->m_styleFlags & ~0x7U) | (flag & 0x7);
    attrib->m_flags |= CSimpleFontStringAttributes::FLAG_STYLE_UPDATE;
  }

  body = node->GetBody();
  char *text = SStrDupA(body ? body : "", __FILE__, __LINE__);
  offset = 0;
  const XMLNode *child;

  for (child = node->GetChild(); child; child = child->GetSibling()) {
    if (!SStrCmpI(child->GetName(), "BR", 0x7FFFFFFF)) {
      char *newText = (char *)ALLOC(SStrLen(text) + 2);
      UINT  childOffset = child->GetParentBodyOffset() + offset;

      SStrCopy(newText, text, childOffset + 1);
      SStrPack(newText, "\n", 0x7FFFFFFF);
      if (text[childOffset]) {
        SStrPack(newText, text + childOffset + 1, 0x7FFFFFFF);
      }

      FREE(text);
      text = newText;
    } else if (!SStrCmpI(child->GetName(), "A", 0x7FFFFFFF)) {
      body = child->GetBody();
      link = child->GetAttributeByName("href");

      if (body && *body && link && *link) {
        extralen = SStrLen(link) + SStrLen(body) + 6;
        char *newText = (char *)ALLOC(SStrLen(text) + extralen + 1);
        UINT  childOffset = child->GetParentBodyOffset() + offset;

        SStrCopy(newText, text, childOffset + 2);
        SStrPack(newText, "|H", 0x7FFFFFFF);
        SStrPack(newText, link, 0x7FFFFFFF);
        SStrPack(newText, "|h", 0x7FFFFFFF);
        SStrPack(newText, body, 0x7FFFFFFF);
        SStrPack(newText, "|h", 0x7FFFFFFF);
        if (text[childOffset]) {
          SStrPack(newText, text + childOffset + 1, 0x7FFFFFFF);
        }

        FREE(text);
        text = newText;
        offset += extralen;
      }
    } else {
      status->Add(STATUS_WARNING, "Unknown element type: %s", child->GetName());
    }
  }

  AddText(text, *attrib);
  FREE(text);
}

void CSimpleHTML::ParseIMG(const XMLNode *node, CStatus *status) {
  UINT   align = 0x1;
  LPCSTR value = node->GetAttributeByName("align");

  if (value && *value) {
    StringToJustify(value, align);
  }

  float w = 0.0f;
  float h = 0.0f;

  value = node->GetAttributeByName("width");
  if (value && *value) {
    w = 0.8f * (SStrToFloat(value) * 0.0009765625f);
  }

  value = node->GetAttributeByName("height");
  if (value && *value) {
    h = 0.8f * (SStrToFloat(value) * 0.0009765625f);
  }

  CSimpleTexture *texture = NEW(CSimpleTexture)(this, 2, 1);

  texture->SetWidth(w);
  texture->SetHeight(h);
  switch (align) {
    case 0x1:
      if (m_layoutAnchor) {
        texture->SetPoint(FRAMEPOINT_TOPLEFT, m_layoutAnchor, FRAMEPOINT_BOTTOMLEFT, 0.0f, m_layoutOffset, 1);
      } else {
        texture->SetPoint(FRAMEPOINT_TOPLEFT, this, FRAMEPOINT_TOPLEFT, 0.0f, 0.0f, 1);
      }
      break;

    case 0x2:
      if (m_layoutAnchor) {
        texture->SetPoint(FRAMEPOINT_TOP, m_layoutAnchor, FRAMEPOINT_BOTTOM, 0.0f, m_layoutOffset, 1);
      } else {
        texture->SetPoint(FRAMEPOINT_TOP, this, FRAMEPOINT_TOP, 0.0f, 0.0f, 1);
      }
      break;

    case 0x4:
      if (m_layoutAnchor) {
        texture->SetPoint(FRAMEPOINT_TOPRIGHT, m_layoutAnchor, FRAMEPOINT_BOTTOMRIGHT, 0.0f, m_layoutOffset, 1);
      } else {
        texture->SetPoint(FRAMEPOINT_TOPRIGHT, this, FRAMEPOINT_TOPRIGHT, 0.0f, 0.0f, 1);
      }
      break;
  }

  texture->SetTexture(node->GetAttributeByName("src"), 0);
  m_layoutOffset -= texture->GetHeight();

  REGIONNODE *regionNode = m_content.NewNode(LIST_TAIL, 0, 0);

  regionNode->region = texture;
}

void CSimpleHTML::AddText(LPCSTR text, CSimpleFontStringAttributes &attrib) {
  CSimpleFontString *string = NEW(CSimpleFontString)(this, 2, 1);

  if (m_layoutAnchor) {
    string->SetPoint(FRAMEPOINT_TOPLEFT, m_layoutAnchor, FRAMEPOINT_BOTTOMLEFT, 0.0f, m_layoutOffset, 1);
  } else {
    string->SetPoint(FRAMEPOINT_TOPLEFT, this, FRAMEPOINT_TOPLEFT, 0.0f, 0.0f, 1);
  }

  string->SetWidth(GetWidth());
  attrib.UpdateString(string, 1);
  string->SetText(text);
  string->Resize(1);

  m_layoutAnchor = string;
  m_layoutOffset = 0.0f;

  REGIONNODE *regionNode = m_content.NewNode(LIST_TAIL, 0, 0);

  regionNode->region = string;

  const GXUFONTHYPERLINKINFO *links;
  UINT                        linkCount = GxuFontStringHyperLinkInfo(string->GetString(), links);

  for (UINT i = 0; i < linkCount; ++i) {
    CSimpleHyperlinkButton *button = CreateHyperlinkButton();

    m_hyperlinks.LinkNode(button, LIST_TAIL, 0);
    button->SetHyperlink(string, &links[i]);
  }
}
