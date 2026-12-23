#include <Base/Base.h>

#include "IGxuFont.h"

#include <Gx/Gx.h>

#include <freetype/ftmodule.h>

#include <malloc.h>
#include <new.h>

LPVOID FreeTypeAllocFunction(FT_Memory memory, long size) {
  ASSERT(size > 0);
  return ALLOC(size);
}

void FreeTypeFreeFunction(FT_Memory memory, LPVOID block) {
  FREEIFUSED(block);
}

LPVOID FreeTypeReallocFunction(FT_Memory memory, long currentSize, long newSize, LPVOID block) {
  ASSERT(newSize > 0);
  return SMemReAlloc(block, newSize, __FILE__, __LINE__, 0);
}

static FT_Library s_FTLibrary;
static LISTDECL(CGxFont, s_fonts);
static LISTDECL(CGxStringBatch, s_unusedBatches);
static float          s_pixelHeight;
static float          s_pixelWidth;
static CGxStringBatch s_stringBatch;
static FT_MemoryRec_  s_GxuMemoryRecord = {0, FreeTypeAllocFunction, FreeTypeFreeFunction, FreeTypeReallocFunction};

float SignOf(float value) {
  return value < 0.0f ? -1.0f : 1.0f;
}
FT_LibraryRec_ *GetFreeTypeLibrary() {
  return s_FTLibrary;
}
UINT GetScreenPixelHeight() {
  return g_heightPixels;
}
UINT GetScreenPixelWidth() {
  return g_widthPixels;
}
float ScreenToPixelHeight(int billboarded, float height) {
  float pixelCoords;

  if (billboarded) {
    return height;
  }

  pixelCoords = g_heightPixels * height;
  return (int)(pixelCoords + SignOf(pixelCoords) * 0.5f);
}
float ScreenToPixelWidth(int billboarded, float width) {
  float pixelCoords;

  if (billboarded) {
    return width;
  }

  pixelCoords = g_widthPixels * width;
  return (int)(pixelCoords + SignOf(pixelCoords) * 0.5f);
}
void GxuFontWindowSizeChanged() {
  static NTempest::CRect s_currentRect;
  NTempest::CRect        rect;

  GxCapsWindowSize(rect);
  if (rect.r - rect.l == 0.0f || rect.b - rect.t == 0.0f) {
    rect = NTempest::CRect(0.0f, 0.0f, 480.0f, 640.0f);
  }

  if (rect.t == s_currentRect.t && rect.l == s_currentRect.l && rect.b == s_currentRect.b && rect.r == s_currentRect.r) {
    return;
  }

  s_currentRect = rect;
  g_widthPixels = rect.r - rect.l;
  g_heightPixels = rect.b - rect.t;
  s_pixelWidth = g_widthPixels ? 1.0f / g_widthPixels : 0.0f;
  s_pixelHeight = g_heightPixels ? 1.0f / g_heightPixels : 0.0f;

  ITERATELIST(CGxFont, s_fonts, font) {
    font->HandleScreenSizeChange();
  }
}
void GxuFontInitialize() {
  FT_Error error = FT_New_Library(&s_GxuMemoryRecord, &s_FTLibrary);

  FT_Add_Default_Modules(s_FTLibrary);
  ASSERT(!error);
  ASSERT(s_FTLibrary);
  GxuFontWindowSizeChanged();
  IGxuStringInitialize();
}
void GxuFontShutdown() {
  IGxuStringShutdown();
  g_strings.Clear();
  s_fonts.Clear();
  s_unusedBatches.Clear();
  g_freeStrings.Clear();
  g_freeTextLineTextures.Clear();
  g_freeTextLines.Clear();

  if (s_FTLibrary) {
    FT_Done_Library(s_FTLibrary);
  }
  s_FTLibrary = NULL;
}

int GxuFontCreateFont(LPCSTR name, float fontHeight, CGxFont *&face, UINT flags) {
  CGxFont *newFace;
  int      result;

  VALIDATEBEGIN;
  VALIDATE(name);
  VALIDATE(*name);
  VALIDATE(( fontHeight < 1.0f ) && ( fontHeight > 0 ));
  VALIDATEEND;

  ASSERT(s_FTLibrary);

  newFace = new (SMemAlloc(sizeof(CGxFont), typeid(CGxFont).INTERNALRAWNAME(), SERR_LINECODE_OBJECT, SMEM_FLAG_ZEROMEMORY)) CGxFont;
  s_fonts.LinkNode(newFace, LIST_TAIL, 0);
  ASSERT(newFace);

  if (flags & 0x8) {
    flags |= 0x1;
  }
  if (flags & 0x10) {
    flags |= 0x2;
  }

  result = newFace->Initialize(name, flags, fontHeight);
  if (!result) {
    newFace->~CGxFont();
    SMemFree(newFace, typeid(CGxFont).INTERNALRAWNAME(), SERR_LINECODE_OBJECT, 0);
    newFace = NULL;
  }

  face = newFace;
  return result;
}
LPCSTR GxuFontGetFontName(CGxFont *fontName) {
  return fontName ? fontName->GetName() : 0;
}
UINT GxuFontGetFontFlags(CGxFont *fontName) {
  return fontName ? fontName->m_flags : 0;
}
void GxuFontDestroyFont(CGxFont *&face) {
  CGxFont *oldFace = face;

  if (oldFace) {
    oldFace->~CGxFont();
    SMemFree(oldFace, typeid(CGxFont).INTERNALRAWNAME(), SERR_LINECODE_OBJECT, 0);
  }
  face = NULL;
}
int GxuFontCreateString(
    CGxFont                   *face,
    LPCSTR                     text,
    float                      fontHeight,
    const NTempest::C3Vector  &position,
    float                      blockWidth,
    float                      blockHeight,
    float                      spacing,
    CGxString                *&string,
    EGxFontVJusts              vertJustification,
    EGxFontHJusts              horzJustification,
    UINT                       flags,
    const NTempest::CImVector &color,
    float                      charSpacing
) {
  CGxString *newString;
  int        result;

  VALIDATEBEGIN;
  VALIDATE(face);
  VALIDATE(text);
  VALIDATE(fontHeight || ( flags & EGxStringFlags_FixedSize ));
  VALIDATE(blockWidth);
  VALIDATE(blockHeight);
  VALIDATE(vertJustification < GxVJ_Last);
  VALIDATE(horzJustification < GxHJ_Last);
  VALIDATEEND;

  if (flags & 0x80) {
    flags &= ~0x1u;
  }
  if (face->m_flags & 0x9) {
    flags &= ~0x1u;
  }

  newString = CGxString::GetNewString(1);
  result =
      newString->Initialize(fontHeight, position, blockWidth, blockHeight, face, text, vertJustification, horzJustification, spacing, flags, color);
  if (!result) {
    GxuFontDestroyString(newString);
  }

  string = newString;
  return result;
}
void GxuFontDestroyString(CGxString *&string) {
  if (string) {
    string->Unlink();
    string->Recycle();
    string = NULL;
  }
}
int GxuFontRenderString(
    CGxFont                  *font,
    LPCSTR                    text,
    float                     textHeight,
    const NTempest::C3Vector &position,
    NTempest::CImVector       color,
    float                     blockWidth,
    float                     blockHeight,
    EGxFontVJusts             vertJustification,
    EGxFontHJusts             horzJustification,
    UINT                      flags,
    float                     spacing,
    float                     charSpacing
) {
  CGxString *newString;
  int        result;

  VALIDATEBEGIN;
  VALIDATE(textHeight || ( flags & EGxStringFlags_FixedSize ));
  VALIDATE(font);
  VALIDATE(text);
  VALIDATEEND;

  newString = CGxString::GetNewString(0);
  result =
      newString->Initialize(textHeight, position, blockWidth, blockHeight, font, text, vertJustification, horzJustification, spacing, flags, color);
  if (result) {
    newString->Render();
    result = 1;
  }
  if (newString) {
    newString->Recycle();
  }
  return result;
}
void GxuFontRender(CGxString *string) {
  if (string) {
    string->Render();
  }
}
void GxuFontRender(CGxString *string, const NTempest::C44Matrix &xform) {
  if (string) {
    string->Render(xform);
  }
}
float GxuFontGetStringHeight(CGxString *string) {
  return string ? string->GetStringHeight() : 0.0f;
}
CGxStringBatch *GxuFontCreateBatch() {
  CGxStringBatch *batch = s_unusedBatches.Head();

  if (batch) {
    s_unusedBatches.UnlinkNode(batch);
    return batch;
  }

  return s_unusedBatches.NewNode(LIST_UNLINKED, 0, 0);
}
BOOL GxuFontAddToBatch(CGxStringBatch *batch, CGxString *string) {
  if (!batch || !string) {
    return FALSE;
  }
  batch->AddString(string);
  return TRUE;
}
BOOL GxuFontRemoveFromBatch(CGxString *string) {
  if (!string) {
    return FALSE;
  }
  string->m_batchedStringLink.Unlink();
  return TRUE;
}
BOOL GxuFontRenderBatch(CGxStringBatch *batch) {
  if (!batch) {
    return FALSE;
  }
  batch->RenderBatch();
  return TRUE;
}
BOOL GxuFontClearBatch(CGxStringBatch *batch) {
  if (!batch) {
    return FALSE;
  }
  batch->Clear();
  return TRUE;
}
BOOL GxuFontDestroyBatch(CGxStringBatch *batch) {
  if (!batch) {
    return FALSE;
  }
  batch->Clear();
  s_unusedBatches.LinkNode(batch, LIST_TAIL, 0);
  return TRUE;
}
BOOL GxuFontAddToInternalBatch(CGxString *string) {
  if (!string) {
    return FALSE;
  }
  s_stringBatch.AddString(string);
  return TRUE;
}
void GxuFontRenderInternalBatch() {
  s_stringBatch.RenderBatch();
  s_stringBatch.Clear();
}
void GxuFontGetTextExtent(CGxFont *face, LPCSTR text, UINT numBytes, float height, float *extent, float charSpacing, UINT flags) {
  InternalGetTextExtent(face, text, numBytes, height, extent, flags);
}
void GxuFontGetWrapPoint(
    CGxFont *face,
    LPCSTR   text,
    float    fontHeight,
    float    blockWidth,
    UINT    *numBytes,
    float   *pExtent,
    LPCSTR  *pNextText,
    float    spacing,
    UINT     flags
) {
  VALIDATEBEGIN;
  VALIDATE(face);
  VALIDATE(text);
  VALIDATEENDVOID;

  CalcWrapPoint(face, text, fontHeight, blockWidth, numBytes, pExtent, pNextText, flags);
}
float GxuFontGetWrappedTextHeight(CGxFont *face, LPCSTR text, float fontHeight, float blockWidth, float lineSpacing, UINT flags) {
  UINT   advance;
  float  extent;
  UINT   wide;
  UINT   lines;
  LPCSTR nextText;

  VALIDATEBEGIN;
  VALIDATE(face);
  VALIDATE(text);
  VALIDATEEND;

  if (flags & 0x4) {
    fontHeight = GxuFontGetOneToOneHeight(face);
  }

  nextText = NULL;
  extent = 0.0f;
  lines = 0;
  do {
    if (!*text) {
      break;
    }

    QUOTEDCODE quoted = GxuDetermineQuotedCode(text, advance, 0, flags, wide, SStrLen(text));

    if (wide != '\n' && quoted != CODE_NEWLINE) {
      CalcWrapPoint(face, text, fontHeight, blockWidth, 0, &extent, &nextText, flags);
      text = nextText;
    } else {
      nextText = text + advance;
      text = nextText;
    }

    ++lines;
    if (flags & 0x2) {
      break;
    }
  } while (text);

  return (float)(lines - 1) * lineSpacing + (float)lines * fontHeight;
}
UINT GxuFontGetMaxCharsWithinWidth(
    CGxFont *face,
    LPCSTR   text,
    float    height,
    float    maxWidth,
    UINT     lineBytes,
    float   *extent,
    float    charSpacing,
    UINT     flags
) {
  return InternalGetMaxCharsWithinWidth(face, text, height, maxWidth, lineBytes, extent, flags, 0, 0, 0);
}
UINT GxuFontGetMaxCharsWithinWidthFromEnd(
    CGxFont *font,
    LPCSTR   text,
    float    fontHeight,
    float    width,
    UINT     lineBytes,
    float   *extent,
    float    charSpacing,
    UINT     flags
) {
  UINT   bytesInString;
  float  textExtent;
  float  remaining;
  float *widthArray;
  float *currentWidth;
  UINT   charsToRemove;
  UINT   numChars;

  ASSERT(font);

  if (!text || !*text || !lineBytes || width == 0.0f) {
    return 0;
  }

  widthArray = (float *)_alloca(sizeof(float) * lineBytes);
  numChars = InternalGetMaxCharsWithinWidth(
      font, text, fontHeight, 10000.0f, lineBytes, &textExtent, flags, &bytesInString, widthArray, widthArray + lineBytes
  );
  if (textExtent <= width) {
    if (extent) {
      *extent = textExtent;
    }
    return numChars;
  }

  remaining = textExtent - width;
  currentWidth = widthArray;
  for (charsToRemove = 0; charsToRemove < numChars; ++charsToRemove, ++currentWidth) {
    if (*currentWidth > remaining) {
      if (extent) {
        *extent = textExtent - *currentWidth;
      }
      return numChars - charsToRemove;
    }
  }

  if (extent) {
    *extent = 0.0f;
  }
  return 0;
}
UINT GxuFontWrapText(
    CGxFont *font,
    LPCSTR   text,
    UINT     lineBytes,
    float    fontHeight,
    float    blockWidth,
    UINT    *outputList,
    UINT     outputListElements,
    float    charSpacing,
    UINT     flags
) {
  UINT   unusedNumBytes;
  float  unusedExtents;
  UINT   advance;
  LPCSTR nextText;
  UINT   wide;
  LPCSTR originalText;
  UINT   lines;

  ASSERT(font);
  ASSERT(outputListElements);

  if (!text || !*text || !lineBytes || fontHeight == 0.0f || blockWidth == 0.0f) {
    return 0;
  }

  if (flags & 0x4) {
    fontHeight = GxuFontGetOneToOneHeight(font);
  }

  originalText = text;
  lines = 0;

  while (text && text < originalText + lineBytes) {
    QUOTEDCODE quoted;

    if (lines < outputListElements) {
      outputList[lines] = text - originalText;
    }
    ++lines;

    quoted = GxuDetermineQuotedCode(text, advance, 0, flags, wide, SStrLen(text));
    if (wide == '\n' || quoted == CODE_NEWLINE) {
      text += advance;
    } else {
      CalcWrapPoint(font, text, fontHeight, blockWidth, &unusedNumBytes, &unusedExtents, &nextText, flags);
      text = nextText;
    }
  }

  if (originalText[lineBytes - 1] == '\n') {
    if (lines < outputListElements) {
      outputList[lines] = lineBytes;
    }
    ++lines;
  }

  return lines;
}
float GxuFontGetOneToOneHeight(CGxFont *font) {
  VALIDATE2(font, return FALSE);

  ASSERT(font->m_cellHeight);
  ASSERT(font->m_cellHeight <= 32);

  return (float)font->m_pixelSize / (float)g_heightPixels;
}
LPCSTR
GxuFontStripEscapeCodes(LPCSTR inputString, UINT numBytes, UINT flags, char *buffer, UINT bufferSize) {
  static struct {
    UINT stripFlags;
    char charCode;
    int  addEscapeChar;
  } s_stripFlags[NUM_QUOTEDCODES] = {
      {0x100,  'C', 1},
      {0x100,  'R', 1},
      {0x200, '\n', 0},
      {0x800,  '|', 0},
      {0x400,  'H', 1},
      {0x400,  'h', 1},
      {0x000,  '-', 1}
  };
  UINT   advance;
  LPCSTR originalString;
  UINT   wide;
  UINT   remainingBytes;
  UINT   outputBytes;
  UINT   i;

  ASSERT(buffer);

  ASSERT(bufferSize);

  buffer[0] = 0;
  if (!inputString || !*inputString || !numBytes) {
    SStrPrintf(buffer, bufferSize, "%s", inputString);
    return inputString;
  }

  remainingBytes = numBytes;
  outputBytes = 0;
  while (*inputString && remainingBytes) {
    QUOTEDCODE quoted;

    originalString = inputString;
    quoted = GxuDetermineQuotedCode(inputString, advance, 0, 0, wide, remainingBytes);
    switch (quoted) {
      case CODE_COLORON:
      case CODE_COLORRESTORE:
      case CODE_HYPERLINKSTART:
        if (flags & s_stripFlags[quoted].stripFlags) {
          inputString += advance;
          remainingBytes -= advance;
          continue;
        }
        if (outputBytes >= bufferSize - advance) {
          break;
        }
        for (i = 0; i < advance; ++i) {
          buffer[outputBytes++] = *inputString++;
        }
        remainingBytes -= advance;
        continue;

      case CODE_NEWLINE:
      case CODE_PIPE:
      case CODE_HYPERLINKSTOP:
        remainingBytes -= advance;
        inputString += advance;
        if (flags & s_stripFlags[quoted].stripFlags) {
          continue;
        }
        if (outputBytes >= bufferSize - advance) {
          break;
        }
        if (s_stripFlags[quoted].addEscapeChar) {
          buffer[outputBytes++] = '|';
        }
        buffer[outputBytes++] = s_stripFlags[quoted].charCode;
        continue;
    }

    if (outputBytes >= bufferSize - advance) {
      break;
    }
    for (i = 0; i < advance; ++i) {
      buffer[outputBytes++] = originalString[i];
    }
    inputString += advance;
    remainingBytes -= advance;
  }

  buffer[outputBytes] = 0;
  return buffer;
}
BOOL GxuFontGetLastColorCode(LPCSTR string, UINT numBytes, NTempest::CImVector *color) {
  NTempest::CImVector colorCode;
  BOOL                found = FALSE;
  UINT                bytesLeft = numBytes;

  while (*string && bytesLeft) {
    UINT                advance;
    NTempest::CImVector foundColor;
    UINT                wide;

    switch (GxuDetermineQuotedCode(string, advance, &foundColor, 0, wide, bytesLeft)) {
    case CODE_COLORON:
      found = TRUE;
      colorCode = foundColor;
      break;
    case CODE_COLORRESTORE:
      found = FALSE;
      break;
    }

    string += advance;
    bytesLeft -= advance;
  }

  if (found) {
    *color = colorCode;
  }
  return found;
}
BOOL GxuFontGenerateColorString(char *buf, UINT bufSize, const NTempest::CImVector &color) {
  if (!buf || bufSize < 11) {
    return FALSE;
  }

  SStrPrintf(buf, bufSize, "|C%2.2x%2.2x%2.2x%2.2x", color.a, color.r, color.g, color.b);
  return TRUE;
}
BOOL GxuFontSetStringColor(CGxString *string, NTempest::CImVector newColor) {
  VALIDATE2(string, return FALSE);
  string->SetColor(newColor);
  return TRUE;
}
void GxuFontSetStringPosition(CGxString *string, const NTempest::C3Vector &pos) {
  VALIDATE2(string, return);
  string->SetStringPosition(pos);
}
void GxuFontSetCharSpacing(CGxString *string, float spacing) {
}
void GxuFontAddShadow(CGxString *string, const NTempest::CImVector &color, const NTempest::C2Vector &offset) {
  if (string && !string->IsBillboarded()) {
    string->AddShadow(offset, color);
  }
}
void GxuFontRemoveShadow(CGxString *string) {
  if (string) {
    string->RemoveShadow();
  }
}
CGxString *GxuFontDuplicateString(const CGxString *rhs) {
  return rhs ? rhs->Duplicate() : 0;
}
BOOL GxuFontGetStringWidth(CGxString *string, float *width) {
  ASSERT(width);

  if (string) {
    *width = string->GetSavedWidth();
  }
  return string != NULL;
}
BOOL GxuFontGetStringHeight(CGxString *string, float *height) {
  ASSERT(height);

  if (string) {
    *height = string->GetStringHeight();
  }
  return string != NULL;
}
UINT GxuFontStringHyperLinkInfo(const CGxString *string, const GXUFONTHYPERLINKINFO *&list) {
  if (!string) {
    return 0;
  }

  return string->GetHyperLinkInfo(list);
}
int GxuFontStringSetGradient(CGxString *string, int startCharacter, int length) {
  if (!string) {
    return -1;
  }

  return string->SetGradient(startCharacter, length);
}
