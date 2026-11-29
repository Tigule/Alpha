#include "../Base/Base.h"

#include "Tempest/c22matrix.h"
#include "Tempest/c2ivector.h"
#include "Tempest/c2vector.h"
#include "Tempest/c33matrix.h"
#include "Tempest/c34matrix.h"
#include "Tempest/c3ivector.h"
#include "Tempest/c3ray.h"
#include "Tempest/c3segment.h"
#include "Tempest/c3spline.h"
#include "Tempest/c3vector.h"
#include "Tempest/c44matrix.h"
#include "Tempest/c4ivector.h"
#include "Tempest/c4plane.h"
#include "Tempest/c4quaternion.h"
#include "Tempest/c4quaternioncompressed.h"
#include "Tempest/c4vector.h"
#include "Tempest/caabox.h"
#include "Tempest/caasphere.h"
#include "Tempest/ccone.h"
#include "Tempest/cdyntable.h"
#include "Tempest/cfacet.h"
#include "Tempest/cimvector.h"
#include "Tempest/cirange.h"
#include "Tempest/cirect.h"
#include "Tempest/cmath.h"
#include "Tempest/cmemblock.h"
#include "Tempest/cobbox.h"
#include "Tempest/cpriorityq.h"
#include "Tempest/crandom.h"
#include "Tempest/crange.h"
#include "Tempest/crect.h"
#include "Tempest/tempest_intersect.h"

namespace NTempest {

  float CMath::sinoid_(float x, const float oneOverPi) {
    float fraction;
    LONG  integer;
    float scaled = x * oneOverPi - 0.5f;
    split_(scaled, fraction, integer);
    float result = 1.0f - (6.0f - fraction * 4.0f) * fraction * fraction;
    return integer & 1 ? -result : result;
  }

  float CMath::cosoid_(float x, const float oneOverPi) {
    float fraction;
    LONG  integer;
    float scaled = x * oneOverPi;
    split_(scaled, fraction, integer);
    float result = 1.0f - (6.0f - fraction * 4.0f) * fraction * fraction;
    return integer & 1 ? -result : result;
  }

  LONG CMath::mulhw_(LONG x, LONG y) {
    return ((LONGLONG)x * y) >> 32;
  }

  DWORD CMath::mulhwu_(DWORD x, DWORD y) {
    return ((DWORDLONG)x * y) >> 32;
  }

  DWORD CMath::div3_(DWORD n) {
    return mulhwu_(0xAAAAAAAB, n) >> 1;
  }
  LONG CMath::div3_(LONG n) {
    return mulhw_(1431655766, n);
  }

  DWORD CMath::div5_(DWORD x) {
    x *= 3;
    x += x >> 4;
    x += x >> 8;
    x += x >> 16;
    return (x + 2) >> 4;
  }

  LONG CMath::div5_(LONG x) {
    x *= 3;
    x += x >> 4;
    x += x >> 8;
    x += x >> 16;
    return (x + 15) >> 4;
  }

  DWORD CMath::div9_(DWORD x) {
    x *= 7;
    x += x >> 6;
    x += x >> 12;
    x += x >> 24;
    return (x + 2) >> 6;
  }

  LONG CMath::div9_(LONG x) {
    x *= 7;
    x += x >> 6;
    x += x >> 12;
    x += x >> 24;
    return (x + 62) >> 6;
  }

  LONG CMath::min_(LONG a, LONG b, LONG c) {
    a = min(a, b);
    return min(a, c);
  }
  LONG CMath::med_(LONG a, LONG b, LONG c) {
    return ((a - b) ^ (c - b)) < 0 ? b : ((a - b) ^ (a - c)) < 0 ? a : c;
  }
  LONG CMath::max_(LONG a, LONG b, LONG c) {
    a = max(a, b);
    return max(a, c);
  }
  LONG CMath::span_(LONG a, LONG b, LONG c) {
    return ((c - b) ^ (a - b)) < 0 ? iabs_(c - a) : ((a - c) ^ (a - b)) < 0 ? iabs_(c - b) : iabs_(a - b);
  }
  LONG CMath::mean_(LONG a, LONG b, LONG c) {
    return div3_(a + b + c);
  }
  LONG CMath::min_(LONG a, LONG b, LONG c, LONG d, LONG e) {
    a = min(a, b);
    a = min(a, d);
    a = min(a, e);
    return min(a, c);
  }
  LONG CMath::med_(LONG a, LONG b, LONG c, LONG d, LONG e) {
    LONG ablo, abhi, deLo, deHi;

    if (a > b) { ablo = b; abhi = a; } else { ablo = a; abhi = b; }
    if (e < d) { deHi = d; deLo = e; } else { deHi = e; deLo = d; }

    if (deHi < abhi) abhi = deHi;
    if (ablo > deLo) deLo = ablo;

    return med_(abhi, c, deLo);
  }
  LONG CMath::max_(LONG a, LONG b, LONG c, LONG d, LONG e) {
    a = max(a, b);
    a = max(a, d);
    a = max(a, e);
    return max(a, c);
  }
  LONG CMath::span_(LONG a, LONG b, LONG c, LONG d, LONG e) {
    LONG ablo, abhi, deLo, deHi;

    if (a > b) { ablo = b; abhi = a; } else { ablo = a; abhi = b; }
    if (e < d) { deHi = d; deLo = e; } else { deHi = e; deLo = d; }

    if (abhi > deHi) deHi = abhi;
    if (deLo < ablo) ablo = deLo;

    return span_(ablo, c, deHi);
  }
  LONG CMath::mean_(LONG a, LONG b, LONG c, LONG d, LONG e) {
    return div5_(a + b + c + d + e);
  }
  LONG CMath::min_(LONG a, LONG b, LONG c, LONG d, LONG e, LONG f, LONG g, LONG h, LONG i) {
    a = min(a, c);
    a = min(a, g);
    a = min(a, i);
    a = min(a, b);
    a = min(a, d);
    a = min(a, f);
    a = min(a, h);
    return min(a, e);
  }
  LONG CMath::med_(LONG a, LONG b, LONG c, LONG d, LONG e, LONG f, LONG g, LONG h, LONG i) {
    LONG t;
    if ((t = d - a) < 0) {
      a += t;
      d -= t;
    }
    if ((t = e - b) < 0) {
      b += t;
      e -= t;
    }
    if ((t = f - c) < 0) {
      c += t;
      f -= t;
    }
    if ((t = b - a) < 0) {
      a += t;
      b -= t;
    }
    if ((t = c - a) < 0) {
      a += t;
      c -= t;
    }
    if ((t = f - d) < 0) {
      d += t;
      f -= t;
    }
    if ((t = f - e) < 0) {
      e += t;
      f -= t;
    }
    if ((t = c - b) < 0) {
      b += t;
      c -= t;
    }
    if ((t = e - d) < 0) {
      d += t;
      e -= t;
    }
    if ((t = d - b) < 0) {
      b += t;
      d -= t;
    }
    if ((t = g - b) < 0) {
      b += t;
      g -= t;
    }
    if ((t = g - c) < 0) {
      c += t;
      g -= t;
    }
    if ((t = g - e) < 0) {
      e += t;
      g -= t;
    }
    if ((t = d - c) < 0) {
      c += t;
      d -= t;
    }
    if ((t = h - e) < 0) {
      e += t;
      h -= t;
    }
    if ((t = e - c) < 0) {
      c += t;
      e -= t;
    }
    if ((t = h - d) < 0) {
      d += t;
      h -= t;
    }
    if ((t = e - d) < 0) {
      d += t;
      e -= t;
    }
    if ((t = i - d) < 0) {
      d += t;
      i -= t;
    }
    if ((t = i - e) < 0) {
      e += t;
      i -= t;
    }
    return e;
  }
  LONG CMath::max_(LONG a, LONG b, LONG c, LONG d, LONG e, LONG f, LONG g, LONG h, LONG i) {
    a = max(a, c);
    a = max(a, g);
    a = max(a, i);
    a = max(a, b);
    a = max(a, d);
    a = max(a, f);
    a = max(a, h);
    return max(a, e);
  }
  LONG CMath::span_(LONG a, LONG b, LONG c, LONG d, LONG e, LONG f, LONG g, LONG h, LONG i) {
    LONG  lo;
    DWORD range;
    if (a > i) {
      lo = i;
      range = a - i;
    } else {
      lo = a;
      range = i - a;
      a = i;
    }
    if ((DWORD)(c - lo) > range) {
      if (c < lo)
        lo = c;
      else
        a = c;
      range = a - lo;
    }
    if ((DWORD)(g - lo) > range) {
      if (g < lo)
        lo = g;
      else
        a = g;
      range = a - lo;
    }
    if ((DWORD)(b - lo) > range) {
      if (b < lo)
        lo = b;
      else
        a = b;
      range = a - lo;
    }
    if ((DWORD)(d - lo) > range) {
      if (d < lo)
        lo = d;
      else
        a = d;
      range = a - lo;
    }
    if ((DWORD)(f - lo) > range) {
      if (f < lo)
        lo = f;
      else
        a = f;
      range = a - lo;
    }
    if ((DWORD)(h - lo) > range) {
      if (h < lo)
        lo = h;
      else
        a = h;
      range = a - lo;
    }
    if ((DWORD)(e - lo) > range) {
      if (e < lo)
        lo = e;
      else
        a = e;
      range = a - lo;
    }
    return range;
  }
  LONG CMath::mean_(LONG a, LONG b, LONG c, LONG d, LONG e, LONG f, LONG g, LONG h, LONG i) {
    return div9_(a + b + c + d + e + f + g + h + i);
  }

  void CMath::normalize_(double &x, double &y) {
    double inverse = hypotinv_(x, y);
    x *= inverse;
    y *= inverse;
  }
  void CMath::normalize_(float &x, float &y) {
    float inverse = hypotinv_(x, y);
    x *= inverse;
    y *= inverse;
  }
  void CMath::normalize_(double &x, double &y, double &z) {
    double inverse = hypotinv_(x, y, z);
    x *= inverse;
    y *= inverse;
    z *= inverse;
  }
  void CMath::normalize_(float &x, float &y, float &z) {
    float inverse = hypotinv_(x, y, z);
    x *= inverse;
    y *= inverse;
    z *= inverse;
  }

#if !BUILD_PORTABLE
  float CMath::frsqrte_(float x, DWORD magic) {
    DWORD bits = *(DWORD *)&x;
    bits = magic - ((bits >> 1) & 0x3FFFFFFF);
    return *(float *)&bits;
  }
  double CMath::frsqrte_(double x, DWORD magic) {
    ((DWORD *)&x)[1] = magic - ((((DWORD *)&x)[1] >> 1) & 0x3FFFFFFF);
    return x;
  }
  float CMath::frsqrte_(float *x, DWORD magic) {
    *(DWORD *)x = magic - ((*(DWORD *)x >> 1) & 0x3FFFFFFF);
    return *x;
  }
  double CMath::frsqrte_(double *x, DWORD magic) {
    ((DWORD *)x)[1] = magic - ((((DWORD *)x)[1] >> 1) & 0x3FFFFFFF);
    return *x;
  }
  float CMath::fres_(float x, DWORD magic) {
    DWORD bits = magic - *(DWORD *)&x;
    return *(float *)&bits;
  }
  double CMath::fres_(double x, DWORD magic) {
    ((DWORD *)&x)[1] = magic - ((DWORD *)&x)[1];
    return x;
  }
  float CMath::fres_(float *x, DWORD magic) {
    *(DWORD *)x = magic - *(DWORD *)x;
    return *x;
  }
  double CMath::fres_(double *x, DWORD magic) {
    ((DWORD *)x)[1] = magic - ((DWORD *)x)[1];
    return *x;
  }
#else
  float CMath::frsqrte_(float x, DWORD magic) {
    UINT bits;
    memcpy(&bits, &x, sizeof(bits));
    bits = magic - ((bits >> 1) & 0x3FFFFFFF);
    memcpy(&x, &bits, sizeof(x));
    return x;
  }
  double CMath::frsqrte_(double x, DWORD magic) {
    UINT high;
    memcpy(&high, (BYTE *)&x + 4, sizeof(high));
    high = magic - ((high >> 1) & 0x3FFFFFFF);
    memcpy((BYTE *)&x + 4, &high, sizeof(high));
    return x;
  }
  float CMath::frsqrte_(float *x, DWORD magic) {
    UINT bits;
    memcpy(&bits, x, sizeof(bits));
    bits = magic - ((bits >> 1) & 0x3FFFFFFF);
    memcpy(x, &bits, sizeof(bits));
    return *x;
  }
  double CMath::frsqrte_(double *x, DWORD magic) {
    UINT high;
    memcpy(&high, (BYTE *)x + 4, sizeof(high));
    high = magic - ((high >> 1) & 0x3FFFFFFF);
    memcpy((BYTE *)x + 4, &high, sizeof(high));
    return *x;
  }
  float CMath::fres_(float x, DWORD magic) {
    UINT bits;
    memcpy(&bits, &x, sizeof(bits));
    bits = magic - bits;
    memcpy(&x, &bits, sizeof(x));
    return x;
  }
  double CMath::fres_(double x, DWORD magic) {
    UINT high;
    memcpy(&high, (BYTE *)&x + 4, sizeof(high));
    high = magic - high;
    memcpy((BYTE *)&x + 4, &high, sizeof(high));
    return x;
  }
  float CMath::fres_(float *x, DWORD magic) {
    UINT bits;
    memcpy(&bits, x, sizeof(bits));
    bits = magic - bits;
    memcpy(x, &bits, sizeof(bits));
    return *x;
  }
  double CMath::fres_(double *x, DWORD magic) {
    UINT high;
    memcpy(&high, (BYTE *)x + 4, sizeof(high));
    high = magic - high;
    memcpy((BYTE *)x + 4, &high, sizeof(high));
    return *x;
  }
#endif

  void CMath::split_(double xlr, double &xf, LONG &xi) {
    xi = xlr;
    xi = xlr < 0.0 ? xi - 1 : xi;
    xf = xlr - xi;
  }
  void CMath::split_(float xr, float &xf, LONG &xi) {
    xi = fint_(xr);
    xi = xr < 0.0f ? xi - 1 : xi;
    xf = xr - xi;
  }
  void CMath::splitr_(double xlr, double &xf, double &xi) {
    xi = (LONG)xlr;
    xi = xlr < 0.0 ? xi - 1.0 : xi;
    xf = xlr - xi;
  }
  void CMath::splitr_(float xr, float &xf, float &xi) {
    xi = fint_(xr);
    xi = xr < 0.0f ? xi - 1.0f : xi;
    xf = xr - xi;
  }

  float CMath::step_(float x, float a) {
    return x < a ? 0.0f : 1.0f;
  }
  float CMath::pulse_(float x, float a, float b) {
    return step_(x, a) - step_(x, b);
  }
  float CMath::bstep_(float x, float a, float b) {
    return clamp_((x - a) / (b - a), 0.0f, 1.0f);
  }
  float CMath::smoothstep_(float x, float a, float b) {
    if (x < a)
      return 0.0f;
    if (x >= b)
      return 1.0f;
    float t = (x - a) / (b - a);
    return t * (3.0f - 2.0f * t) * t;
  }
  double CMath::gammai_(float x, float g) {
    return pow(x, g);
  }
  double CMath::gamma_(float x, float g) {
    return gammai_(x, 1.0f / g);
  }
  double CMath::bias_(float x, float g) {
    return pow_(x, log2_(g) * -1.0f);
  }
  double CMath::gain_(float x, float g) {
    return x < 0.5f ? bias_(x + x, 1.0f - g) * 0.5 : 1.0 - bias_(2.0f - (x + x), 1.0f - g) * 0.5;
  }
  double CMath::sinc_(double x, double a) {
    double v = x * a * 3.141592653589793;
    return sin(v) / v;
  }
  double CMath::sinc_(double x) {
    double v = x * 3.141592653589793;
    return sin(v) / v;
  }
  float CMath::sinc_(float x, float a) {
    float v = x * a * 3.1415927f;
    return sin(v) / v;
  }
  float CMath::sinc_(float x) {
    float v = x * 3.1415927f;
    return sin(v) / v;
  }

}  // namespace NTempest
