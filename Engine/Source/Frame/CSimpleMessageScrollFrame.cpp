#include <Base/Base.h>

#include "CSimpleMessageScrollFrame.h"

#include "FrameXML/LoadXML.h"
#include "FrameXML/XMLTree.h"
#include "Gxu/GxuFont.h"
#include "Services/TextBlock.h"

#include <malloc.h>

static const float DEFAULT_FADE_DURATION = 3.0f;
static const float DEFAULT_TIME_VISIBLE = 10.0f;

CSimpleMessageScrollFrame::CSimpleMessageScrollFrame(CSimpleFrame *parent, int maxLines) : CSimpleHyperlinkedFrame(parent) {
  ASSERT(maxLines > 0);

  m_atBottom = TRUE;
  m_fading = TRUE;
  m_numMessages = 0;
  m_maxMessages = maxLines;
  m_numDisplayed = 0;
  m_atTop = FALSE;
  m_textMaxSize = 0;
  m_fadeDuration = DEFAULT_FADE_DURATION;
  m_timeVisible = DEFAULT_TIME_VISIBLE;

  m_lines.SetCount(maxLines);

  m_currentScroll = 0;
  m_currentLine = -1;
}

CSimpleMessageScrollFrame::~CSimpleMessageScrollFrame() {
  m_lines.Clear();
  m_displayNodes.Clear();
  m_numDisplayed = 0;
  RefreshHyperlinks();
}

void CSimpleMessageScrollFrame::LoadXML(const XMLNode *node, CStatus *status) {
  CSimpleFrame::LoadXML(node, status);

  const XMLNode *child;
  for (child = node->GetChild(); child; child = child->GetSibling()) {
    if (!SStrCmpI(child->GetName(), "FontString", 0x7FFFFFFF)) {
      CSimpleFontString *string = LoadXML_String(child, this, status);
      m_attrib = *string;
      DELIFUSED(string);
    } else if (!SStrCmpI(child->GetName(), "TextInsets", 0x7FFFFFFF)) {
      float r;
      float l;
      float t;
      float b;

      if (LoadXML_Insets(child, l, r, t, b, status)) {
        SetMessageFrameInsets(r, l, t, b);
      }
    }
  }

  LPCSTR value = node->GetAttributeByName("fadeDuration");
  if (value && *value) {
    float fadeDuration = SStrToFloat(value);
    if (fadeDuration > 0.0f) {
      m_fadeDuration = fadeDuration;
    }
  }

  value = node->GetAttributeByName("displayDuration");
  if (value && *value) {
    float timeVisible = SStrToFloat(value);
    if (timeVisible > 0.0f) {
      m_timeVisible = timeVisible;
    }
  }

  value = node->GetAttributeByName("fade");
  if (value && *value) {
    m_fading = StringToBOOL(value);
  }

  value = node->GetAttributeByName("maxLines");
  if (value && *value) {
    if (SStrToInt(value) > 0) {
      SetMaxLines(SStrToInt(value));
    }
  }
}

void CSimpleMessageScrollFrame::SetMaxLines(int maxLines) {
  ASSERT(maxLines > 0);

  m_lines.Clear();
  m_displayNodes.Clear();
  m_numMessages = 0;
  m_maxMessages = maxLines;
  m_numDisplayed = 0;
  m_atBottom = TRUE;
  m_atTop = FALSE;
  m_lines.SetCount(maxLines);
  m_currentLine = -1;
  m_currentScroll = 0;
}

void CSimpleMessageScrollFrame::SetMessageFrameInsets(float right, float left, float top, float bottom) {
  m_messageFrameInset.l = left;
  m_messageFrameInset.r = right;
  m_messageFrameInset.b = top;
  m_messageFrameInset.t = bottom;

  if (IsRectValid()) {
    OnFrameSizeChanged(m_rect);
  }
}

void CSimpleMessageScrollFrame::SetTextLength(int size) {
  m_textMaxSize = size;

  UINT count = m_displayNodes.Count();
  while (count) {
    m_displayNodes[--count].string->SetTextLength(size);
  }
}

void CSimpleMessageScrollFrame::AddMessage(LPCSTR text, const CSimpleFontStringAttributes *attrib) {
  VALIDATE2(text, return);

  if (m_numMessages < m_maxMessages) {
    ++m_numMessages;
  }

  ++m_currentLine;
  if (m_currentLine >= m_maxMessages) {
    m_currentLine -= m_maxMessages;
  }

  int scrollDown = 0;
  int nextScroll = m_currentScroll - m_numDisplayed + 1;

  if (nextScroll < 0) {
    nextScroll += m_maxMessages;
  }

  if (m_currentLine == nextScroll) {
    scrollDown = 1;
  }

  CSimpleMessageScrollFrameLine &line = m_lines[m_currentLine];
  FREEIFUSED(line.string);
  line.string = SStrDupA(text, __FILE__, __LINE__);
  line.isVisible = TRUE;
  line.timeLeft = m_timeVisible;
  line.fadeLeft = m_fadeDuration;
  if (attrib) {
    line.attrib = *attrib;
  } else {
    line.attrib = m_attrib;
  }

  if (m_atBottom) {
    ScrollMessages(m_currentLine);
  } else if (scrollDown) {
    ScrollDown();
  }
}

UINT CSimpleMessageScrollFrame::AddMultiLine(char *text, const CSimpleFontStringAttributes *attrib) {
  if (m_messageFrameArea.r - m_messageFrameArea.l <= 0.0f) {
    return 0;
  }

  CSimpleFontString           string(0, 2, 1);
  CSimpleFontStringAttributes attributes;

  if (attrib) {
    attributes = *attrib;
  } else {
    attributes = *GetTextAttributes();
  }

  attributes.UpdateString(&string, 0);

  UINT *lineOffsets = (UINT *)_alloca(m_maxMessages * sizeof(*lineOffsets));
  UINT  lines = string.WrapText(text, m_messageFrameArea.r - m_messageFrameArea.l, lineOffsets, m_maxMessages);

  for (UINT i = 0; i < lines; ++i) {
    if (i < lines - 1) {
      char saved = text[lineOffsets[i + 1]];
      text[lineOffsets[i + 1]] = 0;
      AddMessage(text + lineOffsets[i], &attributes);
      text[lineOffsets[i + 1]] = saved;
    } else {
      AddMessage(text + lineOffsets[i], &attributes);
    }
  }

  return lines;
}

void CSimpleMessageScrollFrame::Clear() {
  m_numMessages = 0;
  m_currentLine = 0;
  m_currentScroll = 0;
  ScrollMessages(0);
  m_atTop = FALSE;
  m_currentLine = -1;
}

void CSimpleMessageScrollFrame::OnFrameSizeChanged(const NTempest::CRect &rect) {
  CSimpleFrame::OnFrameSizeChanged(rect);

  m_messageFrameArea.l = rect.l + m_messageFrameInset.l * m_layoutScale;
  m_messageFrameArea.r = rect.r - m_messageFrameInset.r * m_layoutScale;
  m_messageFrameArea.t = rect.t + m_messageFrameInset.t * m_layoutScale;
  m_messageFrameArea.b = rect.b - m_messageFrameInset.b * m_layoutScale;

  UINT  count = m_displayNodes.Count();
  float messageWidth = (m_messageFrameArea.r - m_messageFrameArea.l) / GetLayoutScale();
  for (UINT i = 0; i < count; ++i) {
    m_displayNodes[i].string->SetWidth(messageWidth);
  }

  ScrollMessages(m_currentScroll);
}

void CSimpleMessageScrollFrame::OnLayerUpdate(float elapsedSec) {
  CSimpleFrame::OnLayerUpdate(elapsedSec);

  if (m_atBottom) {
    bool updateHyperlinks = false;

    for (int i = 0; i < m_numDisplayed; ++i) {
      CSimpleMessageScrollFrameDisplayNode &node = m_displayNodes[i];
      CSimpleMessageScrollFrameLine        *line = node.line;

      if (line->isVisible) {
        if (line->timeLeft != 0.0f) {
          line->timeLeft -= elapsedSec;
          if (line->timeLeft < 0.0f) {
            if (line->fadeLeft != 0.0f) {
              line->timeLeft = 0.0f;
            } else {
              line->isVisible = FALSE;
              node.string->Hide();
              updateHyperlinks = true;
            }
          }
        } else if (line->fadeLeft != 0.0f) {
          float fadeLeft = line->fadeLeft - elapsedSec;

          if (fadeLeft < 0.0f) {
            line->isVisible = FALSE;
            node.string->Hide();
            updateHyperlinks = true;
          } else {
            line->fadeLeft = fadeLeft;

            BYTE alpha = fadeLeft / m_fadeDuration * 255.0f;

            line->attrib.SetAlpha(alpha);
            node.attrib.SetAlpha(alpha);
            node.string->SetVertexColor(node.attrib.GetColor());
          }
        }
      }
    }

    if (updateHyperlinks) {
      RefreshHyperlinks();
    }
  }
}

void CSimpleMessageScrollFrame::PageUp() {
  int count = m_numDisplayed;
  if (count) {
    while (count--) {
      if (!ScrollUp()) {
        return;
      }
    }
  }

  ScrollDown();
}

void CSimpleMessageScrollFrame::PageDown() {
  int count = m_numDisplayed;
  if (count) {
    while (count--) {
      if (!ScrollDown()) {
        return;
      }
    }
  }

  ScrollUp();
}

BOOL CSimpleMessageScrollFrame::ScrollUp() {
  if (m_currentLine == -1) {
    return FALSE;
  }

  if (m_atTop) {
    RefreshMessages();
    return FALSE;
  }

  if (--m_currentScroll < 0) {
    m_currentScroll += m_maxMessages;
  }
  ScrollMessages(m_currentScroll);
  return TRUE;
}

BOOL CSimpleMessageScrollFrame::ScrollDown() {
  if (m_currentLine == -1) {
    return FALSE;
  }

  if (m_atBottom) {
    RefreshMessages();
    return FALSE;
  }

  if (++m_currentScroll >= m_maxMessages) {
    m_currentScroll -= m_maxMessages;
  }
  ScrollMessages(m_currentScroll);
  return TRUE;
}

void CSimpleMessageScrollFrame::ScrollToTop() {
  if (m_currentLine == -1) {
    return;
  }

  int first = 0;
  if (m_numMessages == m_maxMessages) {
    first = m_currentLine + 1;
    if (first == m_maxMessages) {
      first = 0;
    }
  }
  ScrollMessages(first);
}

void CSimpleMessageScrollFrame::ScrollToBottom() {
  if (m_currentLine != -1) {
    if (m_atBottom) {
      RefreshMessages();
    } else {
      ScrollMessages(m_currentLine);
    }
  }
}

void CSimpleMessageScrollFrame::ScrollMessages(int start) {
  float                          sizeAvailable;
  int                            current;
  int                            resetTimers;
  int                            maxMessages;
  float                          sizeNeeded;
  CSimpleFontString             *string;
  bool                           added;
  CSimpleMessageScrollFrameLine *line;
  int                            i;

  if (m_currentLine == -1) {
    return;
  }

  m_numDisplayed = 0;
  m_currentScroll = start;
  resetTimers = 0;
  if (start == m_currentLine) {
    if (!m_atBottom) {
      resetTimers = 1;
    }
    m_atBottom = TRUE;
  } else {
    m_atBottom = FALSE;
  }

  sizeAvailable = (m_messageFrameArea.b - m_messageFrameArea.t) / GetLayoutScale();
  maxMessages = m_numMessages;
  if (start != m_currentLine) {
    if (start < m_currentLine) {
      maxMessages += start - m_currentLine;
    } else {
      maxMessages += start - m_maxMessages - m_currentLine;
    }
  }

  current = start;
  for (i = 0; i < maxMessages; ++i) {
    added = false;
    if (i == m_displayNodes.Count()) {
      added = true;
      m_displayNodes.SetCount(i + 1);
    }

    line = &m_lines[current];
    UpdateNode(&m_displayNodes[i], line, resetTimers);

    string = m_displayNodes[i].string;
    if (added) {
      string->SetFrame(this, 2, 1);
      string->SetWidth((m_messageFrameArea.r - m_messageFrameArea.l) / GetLayoutScale());
      if (i == 0) {
        string->SetPoint(FRAMEPOINT_BOTTOMLEFT, this, FRAMEPOINT_BOTTOMLEFT, m_messageFrameInset.l, m_messageFrameInset.t, 1);
      } else {
        string->SetPoint(FRAMEPOINT_BOTTOMLEFT, m_displayNodes[i - 1].string, FRAMEPOINT_TOPLEFT, 0.0f, string->GetSpacing(), 1);
      }

      string->SetTextLength(m_textMaxSize);
    }

    sizeNeeded = string->GetSpacing() + string->GetStringHeight();
    if (sizeAvailable < sizeNeeded) {
      break;
    }

    if (line->isVisible) {
      string->Show();
    } else {
      string->Hide();
    }

    sizeAvailable -= sizeNeeded;
    if (--current < 0) {
      current += m_maxMessages;
    }

    ++m_numDisplayed;
  }

  if (i == maxMessages) {
    m_atTop = TRUE;
  } else {
    m_atTop = FALSE;
  }

  while (i < m_displayNodes.Count()) {
    m_displayNodes[i++].string->Hide();
  }

  RefreshHyperlinks();
}

void CSimpleMessageScrollFrame::UpdateNode(CSimpleMessageScrollFrameDisplayNode *node, CSimpleMessageScrollFrameLine *line, int resetTimers) {
  if (resetTimers || !m_atBottom) {
    line->attrib.SetAlpha(0xFF);
    line->isVisible = TRUE;
    line->timeLeft = m_timeVisible;
    line->fadeLeft = m_fadeDuration;
  }

  if (line->string) {
    node->line = line;
    node->attrib = line->attrib;
    node->attrib.UpdateString(node->string, 0);
    node->string->SetText(line->string);
  } else {
    node->string->SetText("");
  }

  node->string->Resize(1);
}

void CSimpleMessageScrollFrame::RefreshMessages() {
  int index = m_numDisplayed;
  while (index) {
    CSimpleMessageScrollFrameDisplayNode &node = m_displayNodes[--index];
    CSimpleMessageScrollFrameLine        *line = node.line;
    line->attrib.SetAlpha(0xFF);
    line->isVisible = TRUE;
    line->timeLeft = m_timeVisible;
    line->fadeLeft = m_fadeDuration;
    node.string->SetVertexColor(line->attrib.GetColor());
    node.string->Show();
  }

  RefreshHyperlinks();
}

void CSimpleMessageScrollFrame::RefreshHyperlinks() {
  int                                   i;
  CSimpleMessageScrollFrameDisplayNode *node;
  const GXUFONTHYPERLINKINFO           *links;

  while (m_hyperlinks.Head()) {
    CSimpleHyperlinkButton *button = m_hyperlinks.Head();

    m_hyperlinks.UnlinkNode(button);
    ReleaseHyperlinkButton(button);
  }

  i = m_numDisplayed;
  while (i) {
    node = &m_displayNodes[--i];

    if (node->line->isVisible) {
      UINT linkCount = GxuFontStringHyperLinkInfo(node->string->GetString(), links);

      for (UINT linkIndex = 0; linkIndex < linkCount; ++linkIndex) {
        CSimpleHyperlinkButton *button = CreateHyperlinkButton();

        m_hyperlinks.LinkNode(button, LIST_TAIL, 0);
        button->SetHyperlink(node->string, &links[linkIndex]);
      }
    }
  }
}

CSimpleMessageScrollFrameDisplayNode::CSimpleMessageScrollFrameDisplayNode() {
  line = NULL;
  string = NEW(CSimpleFontStringRecord)(0, 1, 1);
  string->IncrRef();
  string->SetIgnoreNewlines(1);
}

CSimpleMessageScrollFrameDisplayNode::CSimpleMessageScrollFrameDisplayNode(const CSimpleMessageScrollFrameDisplayNode &rhs) {
  line = rhs.line;
  string = rhs.string;
  string->IncrRef();
  attrib = rhs.attrib;
  attrib.CopyFlags(rhs.attrib);
}

CSimpleMessageScrollFrameDisplayNode::~CSimpleMessageScrollFrameDisplayNode() {
  string->DecrRef();
}
