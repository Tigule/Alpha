#pragma once

#include "Tempest/cmath.h"

namespace NTempest {

  class CRgb565;
  class CArgb1555;
  class CArgb4444;
  class C3Vector;

  class CImVector {
   public:
    enum {
      eTransparent = 0,
      eOpaque = 256,
      eOpaque8bit = 255
    };

   protected:
    static BYTE s_a1Table[];
    static BYTE s_a4Table[];

    DWORD       SetC_(DWORD value, DWORD mask, DWORD shift) const;
    static BYTE ScaleC(DWORD value, DWORD scale);
    void Scale_(DWORD a) {
      DWORD dr;
      DWORD dg;
      DWORD db;
      Get(dr, dg, db);
      Set(0, (BYTE)((a * dr) >> 8), (BYTE)((a * dg) >> 8), (BYTE)((a * db) >> 8));
    }
    void        ScaleRGB_(DWORD scale);
    static BYTE ScaleC255(DWORD value, DWORD scale) {
      return (BYTE)((scale * value + 255) >> 8);
    }

    void Scale255_(DWORD a) {
      Set(0, ScaleC255(R_(*this), a), ScaleC255(G_(*this), a), ScaleC255(B_(*this), a));
    }

    void        Scale255RGB_(DWORD scale);
    void        Multiply_(const CImVector *source);

    void MultiplyRGB_(const CImVector *s) {
      *IV_() = MakeRGB(ScaleC255(R_(*s), R_(*this)), ScaleC255(G_(*s), G_(*this)), ScaleC255(B_(*s), B_(*this))) |
               (*this & eAlphaMask);
    }

    static BYTE BlendC(DWORD alpha, DWORD source, DWORD destination) {
      return (BYTE)(destination + ((alpha * (source - destination)) >> 8));
    }

    void        Blend_(DWORD alpha, const CImVector *source);

    void BlendRGB_(DWORD alpha, const CImVector *source) {
      DWORD dr;
      DWORD dg;
      DWORD db;
      DWORD d = *IV_();
      Get_(d, dr, dg, db);
      DWORD sr;
      DWORD sg;
      DWORD sb;
      Get_(*source->IV_(), sr, sg, sb);
      *IV_() = MakeRGB(BlendC(alpha, sr, dr), BlendC(alpha, sg, dg), BlendC(alpha, sb, db)) | (d & eAlphaMask);
    }

    void        BlendARGB_(DWORD alpha, const CImVector *source);

    void Blend255_(DWORD alpha, const CImVector *source) {
      if (alpha == 255) {
        *IV_() = *source->IV_();
        return;
      }

      DWORD dr;
      DWORD dg;
      DWORD db;
      Get(dr, dg, db);
      DWORD sr;
      DWORD sg;
      DWORD sb;
      source->Get(sr, sg, sb);
      Set(0, BlendC(alpha, sr, dr), BlendC(alpha, sg, dg), BlendC(alpha, sb, db));
    }

    void BlendRGB255_(DWORD alpha, const CImVector *source) {
      if (alpha == 255) {
        SetRGB(source);
        return;
      }

      DWORD d = *IV_();
      DWORD dr = R_(d);
      DWORD dg = G_(d);
      DWORD db = B_(d);
      DWORD s = *source->IV_();
      DWORD sr = R_(s);
      DWORD sg = G_(s);
      DWORD sb = B_(s);
      *IV_() = MakeRGB(BlendC(alpha, sr, dr), BlendC(alpha, sg, dg), BlendC(alpha, sb, db)) | (d & eAlphaMask);
    }

   public:
    BYTE b;
    BYTE g;
    BYTE r;
    BYTE a;

    enum {
      eAlphaMask = 0xFF000000,
      eNotAlphaMask = ~eAlphaMask,
      eRedMask = 0x00FF0000,
      eNotRedMask = ~eRedMask,
      eGreenMask = 0x0000FF00,
      eNotGreenMask = ~eGreenMask,
      eBlueMask = 0x000000FF,
      eNotBlueMask = ~eBlueMask
    };
    enum {
      eAlphaS = 24,
      eRedS = 16,
      eGreenS = 8,
      eBlueS = 0
    };

    CImVector(DWORD n = 0) {
      *(DWORD *)this = n;
    }

    CImVector(BYTE alpha, BYTE red, BYTE green, BYTE blue) {
      Set(alpha, red, green, blue);
    }

    CImVector(BYTE red, BYTE green, BYTE blue) {
      Set(0, red, green, blue);
    }

#if !defined(__LP64__)
    CImVector(const CImVector *value) {
      *(DWORD *)this = *(const DWORD *)value;
    }
#endif

    CImVector(const CImVector &value) {
      *(DWORD *)this = *(const DWORD *)&value;
    }

    ~CImVector() {
    }

    static DWORD MakeARGB(BYTE alpha, BYTE red, BYTE green, BYTE blue) {
      return ((DWORD)alpha << 24) | ((DWORD)red << 16) | ((DWORD)green << 8) | (DWORD)blue;
    }

    static DWORD MakeRGB(BYTE red, BYTE green, BYTE blue) {
      return ((DWORD)red << 16) | ((DWORD)green << 8) | (DWORD)blue;
    }

    static DWORD A_(DWORD value);
    DWORD        A_() const;

    static DWORD R_(DWORD value) {
      return (value >> eRedS) & 0xFF;
    }

    DWORD        R_() const;

    static DWORD G_(DWORD value) {
      return (value >> eGreenS) & 0xFF;
    }

    DWORD        G_() const;

    static DWORD B_(DWORD value) {
      return value & 0xFF;
    }

    DWORD        B_() const;

    static void Get_(DWORD value, DWORD &red, DWORD &green, DWORD &blue) {
      red = R_(value);
      green = G_(value);
      blue = B_(value);
    }

    static void  Get_(DWORD value, DWORD &alpha, DWORD &red, DWORD &green, DWORD &blue);
    static void  Get_(DWORD value, float &alpha, float &red, float &green, float &blue);
    static DWORD Neg(DWORD value);
    void         Neg();
    static DWORD NegRGB(DWORD value);
    void         NegRGB();
    static DWORD Desaturate(DWORD value);
    void         Desaturate();
    static DWORD NegA(DWORD value);
    void         NegA();
    static DWORD NegR(DWORD value);
    void         NegR();
    static DWORD NegG(DWORD value);
    void         NegG();
    static DWORD NegB(DWORD value);
    void         NegB();
    static BYTE Gray(DWORD value) {
      return (BYTE)((151 * G_(value) + 77 * R_(value) + 28 * B_(value)) >> 8);
    }

    BYTE Gray() const {
      return Gray(*IV_());
    }

    DWORD *IV_() const {
      return (DWORD *)((CImVector *)this);
    }

    DWORD Get() const;
    void Get(DWORD &red, DWORD &green, DWORD &blue) const {
      Get_(*IV_(), red, green, blue);
    }

    void  Get(DWORD &alpha, DWORD &red, DWORD &green, DWORD &blue) const;
    void  Get(float &alpha, float &red, float &green, float &blue) const;
    DWORD GetRGB() const;

    void SetA(BYTE alpha) {
      *IV_() = ((DWORD)alpha << eAlphaS) | (*IV_() & eNotAlphaMask);
    }

    void SetR(BYTE red);

    void SetG(BYTE green) {
      *IV_() = ((DWORD)green << eGreenS) | (*IV_() & eNotGreenMask);
    }

    void SetB(BYTE blue);

    void Set(BYTE alpha, BYTE red, BYTE green, BYTE blue) {
      *IV_() = MakeARGB(alpha, red, green, blue);
    }

    void  Set(BYTE red, BYTE green, BYTE blue);

    void  Set(const CImVector &value);
#if !defined(__LP64__)
    void  Set(const CImVector *value);
#endif

    void Set(DWORD value) {
      *IV_() = value;
    }

    void Set(float alpha, float red, float green, float blue) {
      *IV_() = MakeARGB(
          (BYTE)CMath::fuint_n(alpha * 255.0f), (BYTE)CMath::fuint_n(red * 255.0f),
          (BYTE)CMath::fuint_n(green * 255.0f), (BYTE)CMath::fuint_n(blue * 255.0f)
      );
    }

    void  SetRGB(BYTE red, BYTE green, BYTE blue);
    void  SetRGB(const CImVector &value);
    void SetRGB(const CImVector *source) {
      *IV_() ^= (*IV_() ^ *source->IV_()) & 0x00FFFFFF;
    }
    void  SetRGB(DWORD value);

    void From565(BYTE r5, BYTE g6, BYTE b5) {
      *IV_() = (255 << eAlphaS) | (r5 << (eRedS + 3)) | (g6 << (eGreenS + 2)) | (b5 << (eBlueS + 3));
    }

    void  From1555(BYTE alpha, BYTE red, BYTE green, BYTE blue);
    void  From4444(BYTE alpha, BYTE red, BYTE green, BYTE blue);
    void  FromARGB(BYTE alpha, const CImVector &rgb);

    DWORD operator~() const;
    operator DWORD() const {
      return *IV_();
    }

    void Scale(DWORD scale) {
      Scale_(scale);
    }
    void ScaleRGB(DWORD scale);
    void Scale255(DWORD scale) {
      Scale255_(scale);
    }
    void Scale255RGB(DWORD scale) {
      DWORD d = *IV_();
      DWORD dr;
      DWORD dg;
      DWORD db;
      Get_(d, dr, dg, db);
      *IV_() = MakeRGB((scale * dr + 255) >> 8, (scale * dg + 255) >> 8, (scale * db + 255) >> 8) |
               (d & eAlphaMask);
    }
    void ScaleA(DWORD scale);
    void ScaleA255(DWORD scale);
    void Multiply(const CImVector *source);
    void MultiplyRGB(const CImVector *s) {
      MultiplyRGB_(s);
    }

    void Blend(const CImVector *source);
    void Blend(DWORD source);
    void Blend(DWORD alpha, const CImVector *source);
    void Blend(DWORD alpha, DWORD source);

    void BlendRGB(const CImVector *source);
    void BlendRGB(DWORD source);
    void BlendRGB(DWORD alpha, const CImVector *source);
    void BlendRGB(DWORD alpha, DWORD source);

    void BlendARGB(DWORD alpha, const CImVector *source);
    void BlendARGB(DWORD alpha, DWORD source);
    void Blend255(DWORD alpha, const CImVector *source) {
      if (alpha) {
        Blend255_(alpha, source);
      }
    }

    void Blend255(DWORD alpha, DWORD source) {
      CImVector s(source);
      Blend255(alpha, &s);
    }

    void Blend255RGB(DWORD alpha, const CImVector *source) {
      if (alpha) {
        BlendRGB255_(alpha, source);
      }
    }

    void Blend255RGB(DWORD alpha, DWORD source) {
      if (alpha) {
        BlendRGB255_(alpha, (const CImVector *)&source);
      }
    }

    CImVector &operator=(const CImVector &c) {
      *IV_() = *c.IV_();
      return *this;
    }
    CImVector &operator=(DWORD n) {
      *IV_() = n;
      return *this;
    }
    CImVector &operator=(const CRgb565 &c);
    CImVector &operator=(const CArgb1555 &c);
    CImVector &operator=(const CArgb4444 &c);
    CImVector &operator=(const C3Vector &c);

    operator C3Vector() const;

    const BYTE &operator[](DWORD index) const {
      ASSERT(index < 4);
      return (&b)[index];
    }

    BYTE &operator[](DWORD index) {
      ASSERT(index < 4);
      return (&b)[index];
    }
  };

  inline void CImVector::BlendRGB(DWORD alpha, DWORD source) {
    CImVector src(source);
    BlendRGB_(alpha, &src);
  }

  class CRgb565 {
   private:
    static BYTE BlendC(DWORD alpha, DWORD source, DWORD destination) {
      return (BYTE)(destination + ((alpha * (source - destination)) >> 8));
    }

   public:
    WORD b : 5;
    WORD g : 6;
    WORD r : 5;

    enum {
      eRedMask = 0xF800,
      eNotRedMask = ~eRedMask,
      eGreenMask = 0x07C0,
      eNotGreenMask = ~eGreenMask,
      eBlueMask = 0x001F,
      eNotBlueMask = ~eBlueMask
    };
    enum {
      eRedS = 11,
      eGreenS = 5,
      eBlueS = 0
    };

    CRgb565() {
    }

    CRgb565(BYTE r5, BYTE g6, BYTE b5) {
      *(WORD *)this = (((r5 << 6) | g6) << 5) | b5;
    }

    CRgb565(WORD value) {
      *(WORD *)this = value;
    }

    CImVector MakeArgb() const {
      return CImVector(0xFF, r << 3, g << 2, b << 3);
    }
    void From565(BYTE r5, BYTE g6, BYTE b5) {
      *this = (r5 << eRedS) | (g6 << eGreenS) | (b5 << eBlueS);
    }
    void           From888(UINT red, UINT green, UINT blue);
    void           From555(BYTE red, BYTE green, BYTE blue);
    void           From444(BYTE red, BYTE green, BYTE blue);
    void           FromARGB(BYTE alpha, const CRgb565 &rgb);

    operator WORD() const {
      return *(const WORD *)this;
    }

    CRgb565 &operator=(WORD value) {
      *(WORD *)this = value;
      return *this;
    }

    CRgb565 &operator=(const CRgb565 &value) {
      return *this = (WORD)value;
    }

    CRgb565 &operator=(const CImVector &c) {
      r = c.r >> 3;
      g = c.g >> 2;
      b = c.b >> 3;
      return *this;
    }

    CRgb565 &operator=(const CArgb1555 &value);
    CRgb565 &operator=(const CArgb4444 &value);

    static CRgb565 Blend(DWORD alpha, const CRgb565 &source, const CRgb565 &destination) {
      BYTE r = BlendC(alpha, source.r, destination.r);
      BYTE g = BlendC(alpha, source.g, destination.g);
      BYTE b = BlendC(alpha, source.b, destination.b);
      return CRgb565(r, g, b);
    }
  };

  class CArgb1555 {
   public:
    WORD b : 5;
    WORD g : 5;
    WORD r : 5;
    WORD a : 1;

    enum {
      eAlphaMask = 0x8000,
      eNotAlphaMask = ~eAlphaMask,
      eRedMask = 0x7C00,
      eNotRedMask = ~eRedMask,
      eGreenMask = 0x03E0,
      eNotGreenMask = ~eGreenMask,
      eBlueMask = 0x001F,
      eNotBlueMask = ~eBlueMask
    };
    enum {
      eAlphaS = 15,
      eRedS = 10,
      eGreenS = 5,
      eBlueS = 0
    };

    CArgb1555() {
    }

    CArgb1555(BYTE alpha, BYTE red, BYTE green, BYTE blue) {
      a = alpha;
      r = red;
      g = green;
      b = blue;
    }

    CArgb1555(WORD value) {
      *(WORD *)this = value;
    }

    void       From1555(BYTE alpha, BYTE red, BYTE green, BYTE blue);
    void From565(BYTE r5, BYTE g6, BYTE b5) {
      *this = (1 << eAlphaS) | (r5 << eRedS) | ((g6 >> 1) << eGreenS) | (b5 << eBlueS);
    }
    void       From4444(BYTE alpha, BYTE red, BYTE green, BYTE blue);
    void       From8888(BYTE alpha, BYTE red, BYTE green, BYTE blue);
    void       FromARGB(BYTE alpha, const CArgb1555 &rgb);

    operator WORD() const {
      return *(const WORD *)this;
    }

    CArgb1555 &operator=(WORD value) {
      *(WORD *)this = value;
      return *this;
    }

    CArgb1555 &operator=(const CArgb1555 &value) {
      return *this = (WORD)value;
    }

    CArgb1555 &operator=(const CRgb565 &c);
    CArgb1555 &operator=(const CArgb4444 &value);

    CArgb1555 &operator=(const CImVector &c) {
      a = c.a >> 7;
      r = c.r >> 3;
      g = c.g >> 3;
      b = c.b >> 3;
      return *this;
    }
  };

  class CArgb4444 {
   protected:
    static BYTE s_a1Table[];

   public:
    WORD b : 4;
    WORD g : 4;
    WORD r : 4;
    WORD a : 4;

    enum {
      eAlphaMask = 0xF000,
      eNotAlphaMask = ~eAlphaMask,
      eRedMask = 0x0F00,
      eNotRedMask = ~eRedMask,
      eGreenMask = 0x00F0,
      eNotGreenMask = ~eGreenMask,
      eBlueMask = 0x000F,
      eNotBlueMask = ~eBlueMask
    };
    enum {
      eAlphaS = 12,
      eRedS = 8,
      eGreenS = 4,
      eBlueS = 0
    };

    CArgb4444() {
    }

    CArgb4444(BYTE alpha, BYTE red, BYTE green, BYTE blue) {
      a = alpha;
      r = red;
      g = green;
      b = blue;
    }

    CArgb4444(WORD value) {
      *(WORD *)this = value;
    }

    void       From1555(BYTE alpha, BYTE red, BYTE green, BYTE blue);
    void From565(BYTE r5, BYTE g6, BYTE b5) {
      *this = (15 << eAlphaS) | ((r5 >> 1) << eRedS) | ((g6 >> 2) << eGreenS) | ((b5 >> 1) << eBlueS);
    }
    void       From4444(BYTE alpha, BYTE red, BYTE green, BYTE blue);
    void       From8888(BYTE alpha, BYTE red, BYTE green, BYTE blue);
    void       FromARGB(BYTE alpha, const CArgb4444 &rgb);

    operator WORD() const {
      return *(const WORD *)this;
    }

    CArgb4444 &operator=(const WORD value) {
      *(WORD *)this = value;
      return *this;
    }

    CArgb4444 &operator=(const CArgb4444 &value) {
      return *this = (WORD)value;
    }

    CArgb4444 &operator=(const CRgb565 &c) {
      From565(c.r, c.g, c.b);
      return *this;
    }

    CArgb4444 &operator=(const CArgb1555 &value);

    CArgb4444 &operator=(const CImVector &c) {
      a = c.a >> 4;
      r = c.r >> 4;
      g = c.g >> 4;
      b = c.b >> 4;
      return *this;
    }
  };

  inline CImVector &CImVector::operator=(const CRgb565 &c) {
    From565(c.r, c.g, c.b);
    return *this;
  }

  inline CArgb1555 &CArgb1555::operator=(const CRgb565 &c) {
    From565(c.r, c.g, c.b);
    return *this;
  }

  void RGBtoHSV(const C3Vector &rgb, C3Vector &hsv);
  void HSVtoRGB(const C3Vector &hsv, C3Vector &rgb);

}  // namespace NTempest
