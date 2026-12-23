#pragma once

#include "Tempest/c2vector.h"
#include "Tempest/c3ivector.h"
#include "Tempest/cmath.h"
#include "Base/CDataStore.h"

namespace NTempest {

#ifndef _MSC_VER
  class C4Vector;
#endif

  class C3Vector {
   public:
    float x;
    float y;
    float z;

    enum {
      eComponents = 3
    };

    enum EAxis {
      C3AXIS_X,
      C3AXIS_Y,
      C3AXIS_Z
    };

    C3Vector(float value = 0.0f) : x(value), y(value), z(value) {
    }

    C3Vector(float x, float y, float z) : x(x), y(y), z(z) {
    }

    C3Vector(const C2Vector &a) : x(a.x), y(a.y), z(0.0f) {
    }

    C3Vector(const C3iVector &a) : x((float)a.x), y((float)a.y), z((float)a.z) {
    }

#ifndef _MSC_VER
    C3Vector(const C4Vector &a);
#endif

    ~C3Vector() {
    }

    C3Vector asC3Vector() const {
      return *this;
    }
    const C3Vector *asFloatPtr() const {
      return this;
    }
    void Get(float &tx, float &ty, float &tz) const {
      tx = x;
      ty = y;
      tz = z;
    }
    void Set(float tx, float ty, float tz) {
      x = tx;
      y = ty;
      z = tz;
    }

    operator C2Vector() const {
      return *(const C2Vector *)this;
    }

    C3Vector &operator+=(const C3Vector &a) {
      x += a.x;
      y += a.y;
      z += a.z;
      return *this;
    }

    C3Vector &operator+=(float a) {
      x += a;
      y += a;
      z += a;
      return *this;
    }

    C3Vector &operator-=(const C3Vector &a) {
      x -= a.x;
      y -= a.y;
      z -= a.z;
      return *this;
    }

    C3Vector &operator-=(float a) {
      x -= a;
      y -= a;
      z -= a;
      return *this;
    }

    C3Vector &operator*=(const C3Vector &a) {
      x *= a.x;
      y *= a.y;
      z *= a.z;
      return *this;
    }

    C3Vector &operator*=(float a) {
      x *= a;
      y *= a;
      z *= a;
      return *this;
    }

    C3Vector &operator/=(const C3Vector &a) {
      x /= a.x;
      y /= a.y;
      z /= a.z;
      return *this;
    }

    C3Vector &operator/=(float a) {
      float inverse = 1.0f / a;
      x *= inverse;
      y *= inverse;
      z *= inverse;
      return *this;
    }

    C3Vector operator-() const {
      return C3Vector(-x, -y, -z);
    }

#line 81
    const float &operator[](UINT sub) const { ASSERT(sub < eComponents); return (&x)[sub]; }
    float &operator[](UINT sub) { ASSERT(sub < eComponents); return (&x)[sub]; }
#line 140

    float SquaredMag() const {
      return x * x + y * y + z * z;
    }

    float Mag() const {
      return CMath::sqrt_(SquaredMag());
    }

    float SumC() const {
      return x + y + z;
    }
    bool IsUnit() const {
      return CMath::fabs_(SquaredMag() - 1.0f) < 0.0009765625f;
    }

    void Normalize() {
      float ooMag = CMath::hypotinv_(x, y, z);

      x *= ooMag;
      y *= ooMag;
      z *= ooMag;
    }

    void SafeNormalize() {
      float mag = Mag();
      if (CMath::fnotequal_(mag, 0.0f)) {
        *this /= mag;
      }
    }
    void Scale(const float magnitude) {
      SafeNormalize();
      *this *= magnitude;
    }

    EAxis MajorAxis() const;
    EAxis MinorAxis() const;

    static C3Vector Min(const C3Vector &a, const C3Vector &b) {
      return C3Vector(min(a.x, b.x), min(a.y, b.y), min(a.z, b.z));
    }

    static C3Vector Max(const C3Vector &a, const C3Vector &b) {
      return C3Vector(max(a.x, b.x), max(a.y, b.y), max(a.z, b.z));
    }

    void Minimize(const C3Vector &a) {
      *this = Min(*this, a);
    }

    void Maximize(const C3Vector &a) {
      *this = Max(*this, a);
    }

    static C3Vector Lerp(const C3Vector &a, const C3Vector &b, const C3Vector &t) {
      return C3Vector(a.x + (b.x - a.x) * t.x, a.y + (b.y - a.y) * t.y, a.z + (b.z - a.z) * t.z);
    }

    static float Dot(const C3Vector &l, const C3Vector &r);
    static C3Vector Cross(const C3Vector &l, const C3Vector &r);

    static C3Vector Cross(const C2Vector &l, const C3Vector &r) {
      return C3Vector(l.y * r.z, -l.x * r.z, l.x * r.y - l.y * r.x);
    }

    static C3Vector Cross(const C3Vector &l, const C2Vector &r) {
      return C3Vector(-l.z * r.y, l.z * r.x, l.x * r.y - l.y * r.x);
    }

    static C3Vector ProjectionOnPlane(const C3Vector &vector, const C3Vector &normal) {
      float distance = Dot(vector, normal);
      return C3Vector(vector.x - normal.x * distance, vector.y - normal.y * distance, vector.z - normal.z * distance);
    }

    static C3Vector NearestOnPlane(const C3Vector &point, const C3Vector &planePoint, const C3Vector &normal) {
      C3Vector offset(point.x - planePoint.x, point.y - planePoint.y, point.z - planePoint.z);
      float    distance = Dot(offset, normal);
      return C3Vector(point.x - normal.x * distance, point.y - normal.y * distance, point.z - normal.z * distance);
    }

  };

  inline BOOL IsUnitVector(C3Vector vector) {
    return CMath::fabs_(vector.SquaredMag() - 1.0f) < 0.0009765625f;
  }

  inline bool operator==(const C3Vector &l, const C3Vector &r) {
    return l.x == r.x && l.y == r.y && l.z == r.z;
  }

  inline bool operator!=(const C3Vector &l, const C3Vector &r) {
    return l.x != r.x || l.y != r.y || l.z != r.z;
  }

  inline bool operator<=(const C3Vector &l, const C3Vector &r) {
    return l.x <= r.x && l.y <= r.y && l.z <= r.z;
  }

  inline bool operator>=(const C3Vector &l, const C3Vector &r) {
    return l.x >= r.x && l.y >= r.y && l.z >= r.z;
  }

  inline C3Vector operator+(const C3Vector &l, const C3Vector &r) {
    return C3Vector(l.x + r.x, l.y + r.y, l.z + r.z);
  }

  inline C3Vector operator-(const C3Vector &l, const C3Vector &r) {
    return C3Vector(l.x - r.x, l.y - r.y, l.z - r.z);
  }

  inline C3Vector operator+(const C3Vector &l, float r) {
    return C3Vector(l.x + r, l.y + r, l.z + r);
  }

  inline C3Vector operator-(const C3Vector &l, float r) {
    return C3Vector(l.x - r, l.y - r, l.z - r);
  }

  inline C3Vector operator*(const C3Vector &l, float r) {
    return C3Vector(l.x * r, l.y * r, l.z * r);
  }

  inline C3Vector operator/(const C3Vector &l, float r) {
    return C3Vector(l.x / r, l.y / r, l.z / r);
  }

  inline C3Vector operator*(float l, const C3Vector &r) {
    return C3Vector(l * r.x, l * r.y, l * r.z);
  }

  inline C3Vector operator/(float l, const C3Vector &r) {
    return C3Vector(l / r.x, l / r.y, l / r.z);
  }

  inline float C3Vector::Dot(const C3Vector &l, const C3Vector &r) {
    return l.x * r.x + l.y * r.y + l.z * r.z;
  }

  inline C3Vector C3Vector::Cross(const C3Vector &l, const C3Vector &r) {
    return C3Vector(l.y * r.z - l.z * r.y, l.z * r.x - l.x * r.z, l.x * r.y - l.y * r.x);
  }

  inline CDataStore &operator<<(CDataStore &s_, const C3Vector &d_) {
    s_ << d_.x;
    s_ << d_.y;
    s_ << d_.z;
    return s_;
  }

  inline C3iVector::C3iVector(const C3Vector &vector)
      : x((LONG)vector.x), y((LONG)vector.y), z((LONG)vector.z) {
  }

}  // namespace NTempest
