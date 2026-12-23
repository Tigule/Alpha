#ifndef ENGINE_SOURCE_FRAME_CSIMPLERENDER_H
#define ENGINE_SOURCE_FRAME_CSIMPLERENDER_H

#include "Base/RCString.h"
#include "Frame/CLayoutFrame.h"
#include "FrameScript/FrameScript.h"
#include "Gx/Gx.h"
#include "Tempest/c2vector.h"
#include "Tempest/c3vector.h"
#include "Tempest/cimvector.h"

#include <stpl.h>

struct CSimpleBatchedTexture;
class CSimpleEditBox;
class CSimpleFrame;
class CSimpleFontString;
class CGGameUI;
class CSimpleHTML;
class CSimpleTexture;
struct CGxStringBatch;
typedef struct HTEXTBLOCK__ *HTEXTBLOCK;
typedef struct HTEXTFONT__  *HTEXTFONT;
typedef struct HTEXTURE__   *HTEXTURE;
struct CGxString;

LPCSTR     TextBlockGetFontName(HTEXTFONT font);
UINT       TextBlockGetFontFlags(HTEXTFONT font);
CGxString *TextBlockGetStringPtr(HTEXTBLOCK text);

class CRenderBatch;
class CSimpleMessageScrollFrame;

class CSimpleRender {
 public:
  static void DrawBatch(CRenderBatch *batch);

 protected:
  static NTempest::C3Vector s_normal;
  static WORD               s_indices[4];
};

NODEDECL(RENDERCALLBACKNODE) {
  RENDERCALLBACKNODE() {
  }

  void (*callback)(LPVOID);
  LPVOID param;
};

class CRenderBatch {
  friend class CSimpleRender;

 public:
  CRenderBatch();
  virtual ~CRenderBatch();
  void QueueTexture(CSimpleTexture *texture);
  void QueueFontString(CSimpleFontString *string);
  void QueueCallback(void (*callback)(LPVOID), LPVOID param);
  void Finish();
  void Clear();

  UINT Count() {
    return m_count;
  }

 protected:
  UINT                                   m_count;
  TSGrowableArray<CSimpleBatchedTexture> m_texturelist;
  CGxStringBatch                        *m_stringbatch;
  LISTDECL(RENDERCALLBACKNODE, m_callbacks);

 public:
  LINKDECLEX(CRenderBatch, renderLink);
};

class CSimpleFontStringAttributes {
  friend class CSimpleEditBox;
  friend class CSimpleHTML;

 public:
  CSimpleFontStringAttributes(const CSimpleFontStringAttributes *attrib = 0)
 {
    m_fontHeight = 0.0f;
    m_fontFlags = 0;
    m_styleFlags = 0x292;
    m_color.Set(1.0f, 1.0f, 1.0f, 1.0f);

    if (attrib) {
      *this = *attrib;
    }

    m_flags = FLAG_COMPLETE_UPDATE;
  }

  void                               SetFont(LPCSTR font, float fontHeight, UINT fontFlags) {
    m_font = font;
    m_fontHeight = fontHeight;
    m_fontFlags = fontFlags;
    m_flags |= FLAG_FONT_UPDATE;
  }

  BYTE HasFont() const {
    LPCSTR font = m_font;
    return font && *font;
  }

  LPCSTR GetFontName() const {
    return m_font;
  }

  float GetFontHeight() const {
    return m_fontHeight;
  }

  UINT GetFontFlags() const {
    return m_fontFlags;
  }

  void SetHorizontalAlignment(UINT alignment) {
    m_styleFlags &= ~0x7U;
    m_styleFlags |= alignment & 0x7;
    m_flags |= FLAG_STYLE_UPDATE;
  }

  void SetVerticalAlignment(UINT alignment) {
    m_styleFlags &= ~0x38U;
    m_styleFlags |= alignment & 0x38;
    m_flags |= FLAG_STYLE_UPDATE;
  }

  void SetStyleFlags(UINT flags) {
    m_styleFlags = flags;
    m_flags |= FLAG_STYLE_UPDATE;
  }

  void SetColor(const NTempest::CImVector &color) {
    m_color = color;
    m_flags |= FLAG_COLOR_UPDATE;
  }

  void SetAlpha(BYTE alpha) {
    m_color.a = alpha;
    m_flags |= FLAG_COLOR_UPDATE;
  }

  const NTempest::CImVector &GetColor() const {
    return m_color;
  }

  void AddShadow(const NTempest::CImVector &color, const NTempest::C2Vector &offset) {
    m_shadowColor = color;
    m_shadowOffset = offset;
    m_flags |= FLAG_SHADOW_UPDATE;
  }

  void SetSpacing(float spacing) {
    m_spacing = spacing;
    m_flags |= FLAG_SPACING_UPDATE;
  }

  float GetSpacing() const {
    return m_spacing;
  }

  void UpdateString(CSimpleFontString *string, int force);
  const CSimpleFontStringAttributes &operator=(const CSimpleFontString &rhs);
  const CSimpleFontStringAttributes &operator=(const CSimpleFontStringAttributes &rhs);
  void CopyFlags(const CSimpleFontStringAttributes &rhs);

  enum {
    FLAG_FONT_UPDATE = 0x01,
    FLAG_STYLE_UPDATE = 0x02,
    FLAG_COLOR_UPDATE = 0x04,
    FLAG_SHADOW_UPDATE = 0x08,
    FLAG_SPACING_UPDATE = 0x10,
    FLAG_COMPLETE_UPDATE = 0x1F
  };

 protected:
  int                 m_flags;
  RCString            m_font;
  float               m_fontHeight;
  UINT                m_fontFlags;
  float               m_spacing;
  UINT                m_styleFlags;
  NTempest::CImVector m_color;
  NTempest::CImVector m_shadowColor;
  NTempest::C2Vector  m_shadowOffset;
};

class CSimpleRegion : public CLayoutFrame {
 public:
  CSimpleRegion(CSimpleFrame *frame, UINT drawlayer, int show);
  virtual ~CSimpleRegion();
  virtual CLayoutFrame *GetLayoutParent();
  void                       SetVertexColor(const NTempest::CImVector &color);
  void                       GetVertexColor(NTempest::CImVector &color) const;

  const NTempest::CImVector *GetGxColor() const {
    return m_GxColor;
  }

  virtual void          OnGxColorChanged();
  void Show();
  void Hide();

  BOOL IsVisible() {
    return m_visible;
  }

  void SetFrame(CSimpleFrame *frame, UINT drawlayer, int show);
  void OnRegionChanged();
  virtual void          Draw(CRenderBatch *batch) = 0;
  virtual void          ClearFromSimpleRegistry() = 0;

  CSimpleFrame *GetParentFrame() {
    return m_frame;
  }

 protected:
  BYTE                       m_color_a;
  NTempest::CImVector        m_color;
  const NTempest::CImVector *m_GxColor;
  CSimpleFrame              *m_frame;
  UINT                       m_drawlayer;
  BOOL                       m_visible;
};

class CSimpleFontString : public FrameScript_Object, public CSimpleRegion {
  friend class CRenderBatch;
  friend class CSimpleEditBox;
  friend class CSimpleFontStringAttributes;
  friend class CSimpleHTML;
  friend class CSimpleMessageScrollFrame;

 public:
  CSimpleFontString(CSimpleFrame *frame, UINT drawlayer, int show);
  virtual ~CSimpleFontString();
  void                  PreLoadXML(const XMLNode *node, CStatus *status);
  virtual void          LoadXML(const XMLNode *node, CStatus *status);
  void                  PostLoadXML(const XMLNode *node, CStatus *status);
  BOOL                  AddToRegistry(LPCSTR name, UINT context);

  virtual LPCSTR GetName() const {
    return m_name;
  }

  void                  SetAttributes(CSimpleFontStringAttributes &attrib) {
    attrib.UpdateString(this, 0);
  }

  BOOL   SetFont(LPCSTR font, float fontHeight, UINT fontFlags);
  void  SetTextHeight(float height);
  void   SetTextLength(int size);

  int GetTextLength() {
    return m_text ? SStrLen(m_text) : 0;
  }

  void   SetText(int value);
  void   SetText(LPCSTR text);
  void   GetText(char *buffer, int bufferBytes) const;

  LPCSTR GetText() const {
    return m_text && *m_text ? m_text : 0;
  }

  void SetHorizontalAlignment(UINT alignment) {
    SetStyleFlags((m_styleFlags & ~0x7) | (alignment & 0x7));
  }

  UINT GetHorizontalAlignment() const {
    return m_styleFlags & 0x7;
  }

  void SetVerticalAlignment(UINT alignment) {
    SetStyleFlags((m_styleFlags & ~0x38) | (alignment & 0x38));
  }

  UINT GetVerticalAlignment() const {
    return m_styleFlags & 0x38;
  }

  virtual void          OnGxColorChanged();
  void SetJustificationOffset(float x, float y);

  void SetTextColor(float red, float green, float blue, float alpha);

  void SetTextColor(const NTempest::CImVector &color) {
    SetVertexColor(color);
  }

  void GetTextColor(NTempest::CImVector &color) const {
    GetVertexColor(color);
  }

  void SetStyleFlags(UINT flags) {
    if (flags != m_styleFlags) {
      m_styleFlags = flags;
      if (m_string) {
        UpdateString(0);
      }
    }
  }

  UINT GetStyleFlags() const {
    return m_styleFlags;
  }

  void SetCanWrapOnSpace(BOOL canWrap) {
    ChangeStyleFlags(0x1000, canWrap);
  }

  void SetFixedColor(int fixed) {
    ChangeStyleFlags(0x400, fixed);
  }

  void SetIgnoreColorCodes(int ignore) {
    ChangeStyleFlags(0x2000, ignore);
  }

  void SetIgnoreNewlines(int ignore) {
    ChangeStyleFlags(0x4000, ignore);
  }

  void SetIgnoreHyperlinks(int ignore) {
    ChangeStyleFlags(0x8000, ignore);
  }

  void  SetSpacing(float spacing);

  float GetSpacing() const {
    return m_spacing;
  }

  void  AddShadow(const NTempest::CImVector &color, const NTempest::C2Vector &offset);
  void  RemoveShadow();

  BOOL  HasShadow() const {
    return (m_styleFlags & 0x100) != 0;
  }

  bool  SetAlphaGradient(int startChar, int length);
  void         UpdateString(const NTempest::CRect *rect);

  LPCSTR GetFontName() const {
    return m_font ? TextBlockGetFontName(m_font) : 0;
  }

  float GetFontHeight() const {
    return m_fontHeight;
  }

  UINT GetFontFlags() const {
    return m_font ? TextBlockGetFontFlags(m_font) : 0;
  }

  float GetStringWidth();
  float GetStringHeight();
  virtual float         GetWidth();
  virtual float         GetHeight();

  void GetShadowColor(NTempest::CImVector &color) const {
    color = m_shadowColor;
  }

  void GetShadowOffset(NTempest::C2Vector &offset) const {
    offset.Set(m_shadowOffset.x, m_shadowOffset.y);
  }

  float GetTextWidth(LPCSTR text, UINT textBytes);
  UINT  WrapText(LPCSTR text, float maxWidth, UINT *lineOffsets, UINT maxLines);
  UINT  GetNumCharsWithinWidth(LPCSTR text, UINT textBytes, float maxWidth);
  UINT  GetNumCharsWithinWidthFromEnd(LPCSTR text, UINT textBytes, float maxWidth);
  virtual void          SetLayoutScale(float scale, bool force);
  virtual void OnFrameSizeChanged(const NTempest::CRect &rect);

  CGxString *GetString() {
    CGxString *string = NULL;

    if (m_string) {
      string = TextBlockGetStringPtr(m_string);
    }

    return string;
  }

  virtual void Draw(CRenderBatch *batch);
  virtual void ClearFromSimpleRegistry();
  virtual CLayoutFrame *GetLayoutFrameByName(LPCSTR name);
  static void RegisterScriptMethods();
  static void UnregisterScriptMethods();

 protected:
  virtual BOOL LookupScriptMethod(lua_State *L, LPCSTR name);
  static TSHashTable<FrameScriptObject_Variable, HASHKEY_STR> s_scriptMethods;
  char               *m_name;
  UINT                m_registryContext;
  HTEXTFONT           m_font;
  float               m_fontHeight;
  int                 m_textMaxSize;
  int                 m_textCurSize;
  char               *m_text;
  float               m_spacing;
  HTEXTBLOCK          m_string;
  float               m_cachedWidth;
  float               m_cachedHeight;
  NTempest::CImVector m_shadowColor;
  NTempest::C2Vector  m_shadowOffset;
  NTempest::C2Vector  m_justificationOffset;
  int                 m_alphaGradientStart;
  int                 m_alphaGradientLength;
  UINT                m_styleFlags;

  void ChangeStyleFlags(UINT flags, int set) {
    UINT styleFlags = m_styleFlags;
    if (set) {
      styleFlags |= flags;
    } else {
      styleFlags &= ~flags;
    }
    SetStyleFlags(styleFlags);
  }
};

class CSimpleTexture : public FrameScript_Object, public CSimpleRegion {
  friend class CRenderBatch;
  friend class CGGameUI;
  friend class CSimpleButton;
  friend class CSimpleStatusBar;

 public:
  CSimpleTexture(CSimpleFrame *frame, UINT drawlayer, int show);
  virtual ~CSimpleTexture();
  void                  PreLoadXML(const XMLNode *node, CStatus *status);
  virtual void          LoadXML(const XMLNode *node, CStatus *status);
  void                  PostLoadXML(const XMLNode *node, CStatus *status);
  BOOL                  AddToRegistry(LPCSTR name, UINT context);

  virtual LPCSTR GetName() const {
    return m_name;
  }

  BOOL                  SetTexture(LPCSTR file, int uvWrapping);
  BOOL                  SetTexture(const NTempest::CImVector &color);
  BOOL                  SetTexture(HTEXTURE texHandle);
  void                  SetBlendMode(EGxBlend mode);
  void                  SetTexCoord(const NTempest::CRect &rect);
  void                  SetTexCoord(const NTempest::C2Vector *texCoord);

  void                  SetTexCoordModifiesPosition(int modifies) {
    m_TexCoordModifiesPosition = modifies;
  }

  void          TexCorrectRect(NTempest::CRect &rect);
  void          SetPosition(const NTempest::CRect &rect);

  HTEXTURE GetHTEXTURE() {
    return m_texture;
  }

  CGxTex       *GetTexture();

  EGxBlend GetAlphaMode() {
    return m_alphamode;
  }

  const NTempest::C3Vector *GetPosition() {
    return m_position;
  }

  const NTempest::C2Vector *GetTexCoord() {
    return m_texCoord;
  }

  virtual float GetWidth();
  virtual float GetHeight();
  virtual void  OnFrameSizeChanged(const NTempest::CRect &rect);
  virtual void Draw(CRenderBatch *batch);
  virtual void ClearFromSimpleRegistry();

  static void SetTextureFilterMode(EGxTexFilter mode) {
    s_textureFilterMode = mode;
  }

  virtual CLayoutFrame *GetLayoutFrameByName(LPCSTR name);
  static void RegisterScriptMethods();
  static void UnregisterScriptMethods();

 protected:
  virtual BOOL LookupScriptMethod(lua_State *L, LPCSTR name);

  static TSHashTable<FrameScriptObject_Variable, HASHKEY_STR> s_scriptMethods;

  char              *m_name;
  UINT               m_registryContext;
  HTEXTURE           m_texture;
  EGxBlend           m_alphamode;
  NTempest::C3Vector m_position[4];
  NTempest::C2Vector m_texCoord[4];
  int                m_TexCoordModifiesPosition;

  static EGxTexFilter s_textureFilterMode;
};

struct CSimpleBatchedTexture {
  DWORD_PTR                  textureID;
  const NTempest::C3Vector  *position;
  const NTempest::C2Vector  *texCoord;
  EGxBlend                   alphamode;
  const NTempest::CImVector *GxColor;
};

#endif
