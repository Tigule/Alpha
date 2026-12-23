#pragma once

#include <storm.h>
#include <float.h>
#include <math.h>

typedef char             int8;
typedef short            int16;
typedef LONG             int32;
typedef __int64          int64;
typedef unsigned char    uint8;
typedef unsigned short   uint16;
typedef DWORD            uint32;
typedef unsigned __int64 uint64;
typedef int              nint;
typedef unsigned int     unint;
typedef float            real;
typedef double           lreal;
typedef char            *pointer;
typedef unsigned char   *upointer;
typedef nint            *npointer;
typedef unint           *unpointer;
typedef void            *vpointer;

namespace NTempest {

  enum ETempestError {
    eSuccess = 0,
    eFailure = 1,
    eFatalErr = 1,
    eIOErr = 100,
    eEndOfFileErr = 101,
    eFileNotFoundErr = 102,
    eDirNotFoundErr = 103,
    eDiskFullErr = 104,
    ePathErr = 105,
    ePermissionErr = 106,
    eFormatErr = 200,
    eVersionErr = 201,
    eTagcodeErr = 202,
    eKeycodeErr = 203,
    eNotFoundErr = 204,
    eDuplicatedErr = 205,
    eDamagedErr = 206,
    eMemoryErr = 207,
    eMemManagErr = 208,
    eExpansionErr = 209,
    eCreationErr = 210,
    eWrongTypeErr = 211,
    eStatusErr = 212,
    eParamErr = 213,
    eInUseErr = 214,
    eBusyErr = 215,
    eTooManyErr = 216,
    eNotEnoughErr = 217,
    eBufferErr = 218,
    eSizeErr = 219,
    eNestingErr = 220,
    eCanceledErr = 300,
    eCompletedErr = 301,
    eHandledErr = 302,
    eUnimplemErr = 303,
    eErrBaseU_ = 4095
  };

  class CMath {
   protected:
    static DWORD left1_(DWORD x) {
      return x << 1;
    }

   public:
    static double logoid_(double x, const double a, const double b, const double c, const double d, const double ln2);

    static double logoid2_(double x, const double a, const double b, const double c, const double d);

    static double logoid10_(double x, const double a, const double b, const double c, const double d, const double ln10);

    static double log2_(double x);

    static float  log2_(float x) {
      return (float)log2_((double)x);
    }

    static double exp2_(double x);

    static float  exp2_(float x) {
      return (float)exp2_((double)x);
    }

    static double log_(double x) {
      return log2_(x) * 0.6931471805599453;
    }

    static float log_(float x) {
      return log2_(x) * 0.69314718f;
    }

    static double log10_(double x) {
      return log10(x);
    }

    static float log10_(float x) {
      return (float)log10(x);
    }

    static double exp_(double x) {
      return exp(x);
    }

    static float exp_(float x) {
      return (float)exp(x);
    }

    static int16 ftol_round_n32768_32767_(real x) {
      return (short)(x + (x < 0.0f ? -0.5f : 0.5f));
    }

    static int16 ftol_n32767_32767_(real x) {
      return (short)x;
    }

    static uint8 ftol_round_0_256_(real x) {
      if (!(x >= -0.5f)) {
        SErrDisplayErrorFmt(STORM_ERROR_ASSERTION, __FILE__, __LINE__, FALSE, 1, "\"%s\", %s = %f", "x >= -0.5f", "x", x);
      }
      if (!(x <= 255.4999f)) {
        SErrDisplayErrorFmt(STORM_ERROR_ASSERTION, __FILE__, __LINE__, FALSE, 1, "\"%s\", %s = %f", "x <= 255.4999f", "x", x);
      }
      x += 512.5f;
#if !BUILD_PORTABLE
      return (BYTE)(*(DWORD *)&x >> 14);
#else
      UINT bits;
      memcpy(&bits, &x, sizeof(bits));
      return (BYTE)(bits >> 14);
#endif
    }

    static uint8 ftol_0_256_(real x) {
      if (!(x >= 0.0f)) {
        SErrDisplayErrorFmt(STORM_ERROR_ASSERTION, __FILE__, __LINE__, FALSE, 1, "\"%s\", %s = %f", "x >= 0.0f", "x", x);
      }
      if (!(x <= 255.9999f)) {
        SErrDisplayErrorFmt(STORM_ERROR_ASSERTION, __FILE__, __LINE__, FALSE, 1, "\"%s\", %s = %f", "x <= 255.9999f", "x", x);
      }
      x += 512.0f;
#if !BUILD_PORTABLE
      return (BYTE)(*(DWORD *)&x >> 14);
#else
      UINT bits;
      memcpy(&bits, &x, sizeof(bits));
      return (BYTE)(bits >> 14);
#endif
    }

    static uint8 ftol_0_1_(real x) {
      return ftol_0_256_(clamp_(x, 0.0f, 1.0f) * 255.0f);
    }

    static int8 iabs_(int8 x) {
      return x < 0 ? -x : x;
    }

    static int16 iabs_(int16 x) {
      return x < 0 ? -x : x;
    }

    static int32 iabs_(int32 x) {
      return x > 0 ? x : -x;
    }

    static int64 iabs_(int64 x) {
      return x < 0 ? -x : x;
    }

    static int8 inabs_(int8 x) {
      return x > 0 ? -x : x;
    }

    static int16 inabs_(int16 x) {
      return x > 0 ? -x : x;
    }

    static int32 inabs_(int32 x) {
      return x > 0 ? -x : x;
    }

    static int64 inabs_(int64 x) {
      return x > 0 ? -x : x;
    }

    static double fabs_(double x) {
      return fabs(x);
    }

    static float fabs_(float x) {
      return (float)fabs(x);
    }

    static double fnabs_(double x) {
      return x > 0.0 ? -x : x;
    }

    static float fnabs_(float x) {
      return x > 0.0f ? -x : x;
    }

    static double fmod_(double x, double y) {
      return fmod(x, y);
    }

    static float fmod_(float x, float y) {
      return (float)fmod(x, y);
    }

    static bool fequalz_(double x, double y, double e) {
      return fabs_(x - y) < e;
    }

    static bool fequalz_(float x, float y, float e) {
      return fabs_(x - y) < e;
    }

    static bool fequal_(double x, double y) {
      return fabs_(x - y) < 0.00000000000000044408921;
    }

    static bool fequal_(float x, float y) {
      return fabs_(x - y) < 0.00000023841858f;
    }

    static bool fequal4_(double x, double y) {
      return fabs_(x - y) < 0.00000000000000177635684;
    }

    static bool fequal4_(float x, float y) {
      return fabs_(x - y) < 0.00000095367432f;
    }

    static bool fequal8_(double x, double y) {
      return fabs_(x - y) < 0.00000000000000355271368;
    }

    static bool fequal8_(float x, float y) {
      return fabs_(x - y) < 0.00000190734863f;
    }

    static bool fnotequalz_(double x, double y, double e) {
      return !fequalz_(x, y, e);
    }

    static bool fnotequalz_(float x, float y, float e) {
      return !fequalz_(x, y, e);
    }

    static bool fnotequal_(double x, double y) {
      return !fequal_(x, y);
    }

    static bool fnotequal_(float x, float y) {
      return !fequal_(x, y);
    }

    static bool fnotequal4_(double x, double y) {
      return !fequal4_(x, y);
    }

    static bool fnotequal4_(float x, float y) {
      return !fequal4_(x, y);
    }

    static bool fnotequal8_(double x, double y) {
      return !fequal8_(x, y);
    }

    static bool fnotequal8_(float x, float y) {
      return !fequal8_(x, y);
    }

    static double fcleanupz_(double x, double y, double e) {
      return fequalz_(x, y, e) ? y : x;
    }

    static float fcleanupz_(float x, float y, float e) {
      return fequalz_(x, y, e) ? y : x;
    }

    static double fcleanup_(double x, double y) {
      return fequal_(x, y) ? y : x;
    }

    static float fcleanup_(float x, float y) {
      return fequal_(x, y) ? y : x;
    }

    static double fcleanup4_(double x, double y) {
      return fequal4_(x, y) ? y : x;
    }

    static float fcleanup4_(float x, float y) {
      return fequal4_(x, y) ? y : x;
    }

    static double fcleanup8_(double x, double y) {
      return fequal8_(x, y) ? y : x;
    }

    static float fcleanup8_(float x, float y) {
      return fequal8_(x, y) ? y : x;
    }

    static uint32 fuint_n(real r) {
      r >= .0f ? (void)0
                : (void)SErrDisplayErrorFmt(STORM_ERROR_ASSERTION, __FILE__, __LINE__, FALSE, 1, "\"%s\", %s = %f", "r >= .0f", "r", r);
      return r + 0.5f;
    }

    static uint32 fuint_(real r) {
      r >= .0f ? (void)0
                : (void)SErrDisplayErrorFmt(STORM_ERROR_ASSERTION, __FILE__, __LINE__, FALSE, 1, "\"%s\", %s = %f", "r >= .0f", "r", r);
      return (DWORD)r;
    }

    static uint32 fuint_pi(real r) {
      return (DWORD)(r + 0.5f);
    }

    static LONG fint_(float x) {
      return x > .0f ? (LONG)fuint_(x) : -(LONG)fuint_(-x);
    }

    static LONG fint_n(float x) {
      return x > .0f ? (LONG)fuint_n(x) : -(LONG)fuint_n(-x);
    }

    static LONG fint_pi(float x) {
      return (LONG)(x + 0.5f);
    }

    static LONG fint_mi(float x) {
      return (LONG)(x - 0.5f);
    }

    static LONG fint_si(float x) {
      return (LONG)(x + (x < 0.0f ? -0.5f : 0.5f));
    }

#if !BUILD_PORTABLE
    static real int32asreal_(int32 x) {
      return *(float *)&x;
    }

    static int32 realasint32_(real x) {
      return *(LONG *)&x;
    }

    static lreal int64aslreal_(int64 x) {
      return *(double *)&x;
    }

    static int64 lrealasint64_(lreal x) {
      return *(LONGLONG *)&x;
    }
#else
    static real int32asreal_(int32 x) {
      real r;
      memcpy(&r, &x, sizeof(r));
      return r;
    }

    static int32 realasint32_(real x) {
      int bits;
      memcpy(&bits, &x, sizeof(bits));
      return bits;
    }

    static lreal int64aslreal_(int64 x) {
      lreal r;
      memcpy(&r, &x, sizeof(r));
      return r;
    }

    static int64 lrealasint64_(lreal x) {
      int64 bits;
      memcpy(&bits, &x, sizeof(bits));
      return bits;
    }
#endif

    static DWORD rotl16_(DWORD x) {
      return rotl_(x, 16);
    }

    static DWORD rotl15_(DWORD x) {
      return rotl_(x, 15);
    }

    static DWORD rotl14_(DWORD x) {
      return rotl_(x, 14);
    }

    static DWORD rotl13_(DWORD x) {
      return rotl_(x, 13);
    }

    static DWORD rotl12_(DWORD x) {
      return rotl_(x, 12);
    }

    static DWORD rotl11_(DWORD x) {
      return rotl_(x, 11);
    }

    static DWORD rotl10_(DWORD x) {
      return rotl_(x, 10);
    }

    static DWORD rotl9_(DWORD x) {
      return rotl_(x, 9);
    }

    static DWORD rotl8_(DWORD x) {
      return rotl_(x, 8);
    }

    static DWORD rotl7_(DWORD x) {
      return rotl_(x, 7);
    }

    static DWORD rotl6_(DWORD x) {
      return rotl_(x, 6);
    }

    static DWORD rotl5_(DWORD x) {
      return rotl_(x, 5);
    }

    static DWORD rotl4_(DWORD x) {
      return rotl_(x, 4);
    }

    static DWORD rotl3_(DWORD x) {
      return rotl_(x, 3);
    }

    static DWORD rotl2_(DWORD x) {
      return rotl_(x, 2);
    }

    static DWORD rotl1_(DWORD x) {
      return rotl_(x, 1);
    }

    static DWORD rotl_(DWORD x, DWORD n) {
      return x << n | x >> (32 - n);
    }

    static DWORD rotr_(DWORD x, DWORD n) {
      return x >> n | x << (32 - n);
    }

    static DWORD rotr1_(DWORD x) {
      return rotr_(x, 1);
    }

    static DWORD rotr2_(DWORD x) {
      return rotr_(x, 2);
    }

    static DWORD rotr3_(DWORD x) {
      return rotr_(x, 3);
    }

    static DWORD rotr4_(DWORD x) {
      return rotr_(x, 4);
    }

    static DWORD rotr5_(DWORD x) {
      return rotr_(x, 5);
    }

    static DWORD rotr6_(DWORD x) {
      return rotr_(x, 6);
    }

    static DWORD rotr7_(DWORD x) {
      return rotr_(x, 7);
    }

    static DWORD rotr8_(DWORD x) {
      return rotr_(x, 8);
    }

    static DWORD rotr9_(DWORD x) {
      return rotr_(x, 9);
    }

    static DWORD rotr10_(DWORD x) {
      return rotr_(x, 10);
    }

    static DWORD rotr11_(DWORD x) {
      return rotr_(x, 11);
    }

    static DWORD rotr12_(DWORD x) {
      return rotr_(x, 12);
    }

    static DWORD rotr13_(DWORD x) {
      return rotr_(x, 13);
    }

    static DWORD rotr14_(DWORD x) {
      return rotr_(x, 14);
    }

    static DWORD rotr15_(DWORD x) {
      return rotr_(x, 15);
    }

    static DWORD rotr16_(DWORD x) {
      return rotr_(x, 16);
    }

    static double cos_(double x) {
      return cos(x);
    }

    static float cos_(float x) {
      return (float)cos(x);
    }

    static double sin_(double x) {
      return sin(x);
    }

    static float sin_(float x) {
      return (float)sin(x);
    }

    static void sincos_(float x, float &s, float &c) {
      s = sin_(x);
      c = cos_(x);
    }

    static void sincos_(double x, double &s, double &c) {
      s = sin_(x);
      c = cos_(x);
    }

    static double tan_(double x) {
      return tan(x);
    }

    static float tan_(float x) {
      return (float)tan(x);
    }

    static double acos_(double x) {
      return acos(x);
    }

    static float acos_(float x) {
      return acosf(x);
    }

    static double asin_(double x) {
      return asin(x);
    }

    static float asin_(float x) {
      return (float)asin(x);
    }

    static double atan_(double x) {
      return atan(x);
    }

    static float atan_(float x) {
      return (float)atan(x);
    }

    static double atan2_(double y, double x) {
      return atan2(y, x);
    }

    static float atan2_(float y, float x) {
      return (float)atan2(y, x);
    }

    static float sinoid_(float x, const float oneOverPi);

    static float cosoid_(float x, const float oneOverPi);

    static float atanoid_(float x, const float piOverTwo);

    static double pow_(double x, double y) {
      return pow(x, y);
    }

    static float pow_(float x, float y) {
      return (float)pow(x, y);
    }

    static double hypot_(double x, double y) {
      return sqrt_(x * x + y * y);
    }

    static float hypot_(float x, float y) {
      return sqrt_(x * x + y * y);
    }

    static double hypot_(double x, double y, double z) {
      return sqrt_(x * x + y * y + z * z);
    }

    static float hypot_(float x, float y, float z) {
      return sqrt_(x * x + y * y + z * z);
    }

    static double hypot_(double x, double y, double z, double w) {
      return sqrt_(x * x + y * y + z * z + w * w);
    }

    static float hypot_(float x, float y, float z, float w) {
      return sqrt_(x * x + y * y + z * z + w * w);
    }

    static double hypotinv_(double x, double y) {
      return sqrtinv_(x * x + y * y);
    }

    static float hypotinv_(float x, float y) {
      return sqrtinv_(x * x + y * y);
    }

    static double hypotinv_(double x, double y, double z) {
      return sqrtinv_(x * x + y * y + z * z);
    }

    static float hypotinv_(float x, float y, float z) {
      return sqrtinv_(x * x + y * y + z * z);
    }

    static double hypotinv_(double x, double y, double z, double w) {
      return sqrtinv_(x * x + y * y + z * z + w * w);
    }

    static float hypotinv_(float x, float y, float z, float w) {
      return sqrtinv_(x * x + y * y + z * z + w * w);
    }

    static bool solvequad_(double a, double b, double c, double &r1, double &r2);

    static bool solvequad_(float a, float b, float c, float &r1, float &r2);

    static void normalize_(double &x, double &y);

    static void normalize_(float &x, float &y);

    static void normalize_(double &x, double &y, double &z);

    static void normalize_(float &x, float &y, float &z);

    static bool xsectunitsphere_(double x, double y, double z, double dx, double dy, double dz, const double r2);

    static bool xsectunitcube_(double x, double y, double z, double dx, double dy, double dz) {
      double minimum = 0.0;
      double maximum = HUGE_VAL;
      double origins[3] = {x, y, z};
      double directions[3] = {dx, dy, dz};
      for (DWORD i = 0; i < 3; ++i) {
        if (directions[i] == 0.0) {
          if (origins[i] < -1.0 || origins[i] > 1.0) {
            return false;
          }
        } else {
          double first = (-1.0 - origins[i]) / directions[i];
          double second = (1.0 - origins[i]) / directions[i];
          if (first > second) {
            double exchange = first;
            first = second;
            second = exchange;
          }
          if (first > minimum)
            minimum = first;
          if (second < maximum)
            maximum = second;
          if (minimum > maximum)
            return false;
        }
      }
      return maximum >= 0.0;
    }

    static float  frsqrte_(float x, DWORD magic);

    static double frsqrte_(double x, DWORD magic);

    static float  frsqrte_(float *x, DWORD magic);

    static double frsqrte_(double *x, DWORD magic);

    static float  fres_(float x, DWORD magic);

    static double fres_(double x, DWORD magic);

    static float  fres_(float *x, DWORD magic);

    static double fres_(double *x, DWORD magic);

    static LONG   mulhw_(LONG x, LONG y);

    static DWORD  mulhwu_(DWORD x, DWORD y);

    static DWORD  div3_(DWORD x);

    static LONG   div3_(LONG x);

    static DWORD  div5_(DWORD x);

    static LONG   div5_(LONG x);

    static DWORD  div9_(DWORD x);

    static LONG   div9_(LONG x);

    static LONG   min_(LONG a, LONG b, LONG c);

    static LONG   min_(LONG a, LONG b, LONG c, LONG d, LONG e);

    static LONG   min_(LONG a, LONG b, LONG c, LONG d, LONG e, LONG f, LONG g, LONG h, LONG i);

    static LONG   med_(LONG a, LONG b, LONG c);

    static LONG   med_(LONG a, LONG b, LONG c, LONG d, LONG e);

    static LONG   med_(LONG a, LONG b, LONG c, LONG d, LONG e, LONG f, LONG g, LONG h, LONG i);

    static LONG   max_(LONG a, LONG b, LONG c);

    static LONG   max_(LONG a, LONG b, LONG c, LONG d, LONG e);

    static LONG   max_(LONG a, LONG b, LONG c, LONG d, LONG e, LONG f, LONG g, LONG h, LONG i);

    static LONG   span_(LONG a, LONG b, LONG c);

    static LONG   span_(LONG a, LONG b, LONG c, LONG d, LONG e);

    static LONG   span_(LONG a, LONG b, LONG c, LONG d, LONG e, LONG f, LONG g, LONG h, LONG i);

    static LONG   mean_(LONG a, LONG b, LONG c);

    static LONG   mean_(LONG a, LONG b, LONG c, LONG d, LONG e);

    static LONG   mean_(LONG a, LONG b, LONG c, LONG d, LONG e, LONG f, LONG g, LONG h, LONG i);

    static DWORD sqrt_(DWORD x);

    static float sqrt_(float x) {
      x >= .0f ? (void)0
                : (void)SErrDisplayErrorFmt(STORM_ERROR_ASSERTION, __FILE__, __LINE__, FALSE, 1, "\"%s\", %s = %f", "x >= .0f", "x", x);
      return (float)sqrt(x);
    }

    static double sqrt_(double x) {
      x >= .0f ? (void)0
                : (void)SErrDisplayErrorFmt(STORM_ERROR_ASSERTION, __FILE__, __LINE__, FALSE, 1, "\"%s\", %s = %f", "x >= .0f", "x", x);
      return sqrt(x);
    }

    static float sqrt_(float x, float y) {
      return sqrt_(x * x + y * y);
    }

    static double sqrt_(double x, double y) {
      return sqrt_(x * x + y * y);
    }

    static float sqrtinv_(float x) {
      return 1.0f / sqrt_(x);
    }

    static double sqrtinv_(double x) {
      return 1.0 / sqrt_(x);
    }

    static float sqrtx_(float x) {
      return x * sqrt_(x);
    }

    static double sqrtx_(double x) {
      return x * sqrt_(x);
    }

    static float sqrtxinv_(float x) {
      return x * sqrtinv_(x);
    }

    static double sqrtxinv_(double x) {
      return x * sqrtinv_(x);
    }

    static int isnan_(double x) {
      return _isnan(x);
    }

    static int isinf_(double x) {
      return !_finite(x);
    }

    static void  invertarray_(double *a, DWORD n);

    static void  sqrtarray_(double *a, DWORD n);

    static void  sqrtinvarray_(double *a, DWORD n);

    static float cbrt_(float x) {
      return pow_(x, 1.0f / 3.0f);
    }

    static double cbrt_(double x) {
      return pow_(x, 1.0 / 3.0);
    }

    static DWORD cntlzw_(DWORD x) {
      DWORD n = 0;
      while (n < 32 && !(x & 0x80000000)) {
        ++n;
        x <<= 1;
      }
      return n;
    }

    static void  split_(double x, double &fraction, LONG &integer);

    static void  split_(float x, float &fraction, LONG &integer);

    static void  splitr_(double x, double &fraction, double &integer);

    static void  splitr_(float x, float &fraction, float &integer);

    static float copysign_(float x, float y) {
      int32 ix = realasint32_(x);
      int32 iy = realasint32_(y);
      return int32asreal_(iy ^ ((ix ^ iy) & 0x7FFFFFFF));
    }

    static double copysign_(double x, double y) {
      return _copysign(x, y);
    }

    static LONG iclamp_(LONG x, DWORD high) {
      return x < 0 ? 0 : (DWORD)x > high ? high : x;
    }

    static LONG iclamp_(LONG x, LONG low, LONG high) {
      return x < low ? low : x > high ? high : x;
    }

    static void iclamp_x(LONG &x, DWORD high) {
      x = iclamp_(x, high);
    }

    static void iclamp_x(DWORD &x, DWORD high) {
      if (x > high)
        x = high;
    }

    static void iclamp_x(LONG &x, LONG low, LONG high) {
      x = iclamp_(x, low, high);
    }

    static void iclamp_x(DWORD &x, LONG low, LONG high) {
      x = iclamp_(x, low, high);
    }

    static double clamp_(double x, double low, double high) {
      return x < low ? low : x > high ? high : x;
    }

    static float clamp_(float x, float low, float high) {
      return x < low ? low : x > high ? high : x;
    }

    static void clamp_x(double &x, double low, double high) {
      x = clamp_(x, low, high);
    }

    static void clamp_x(float &x, float low, float high) {
      x = clamp_(x, low, high);
    }

    static float  step_(float x, float a);

    static float  pulse_(float x, float a, float b);

    static float  bstep_(float x, float a, float b);

    static float  smoothstep_(float x, float a, float b);

    static double gammai_(float x, float g);

    static double gamma_(float x, float g);

    static double bias_(float x, float g);

    static double gain_(float x, float g);

    static double sinc_(double x, double a);

    static float  sinc_(float x, float a);

    static double sinc_(double x);

    static float  sinc_(float x);

    static double spline_(double x, double *k, DWORD n);

    static float  spline_(float x, float *k, DWORD n);

    static void   Initialize();

    static void   Terminate();
  };

}  // namespace NTempest
