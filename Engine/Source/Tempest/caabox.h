#ifndef ENGINE_SOURCE_TEMPEST_CAABOX_H
#define ENGINE_SOURCE_TEMPEST_CAABOX_H

#include "Tempest/c3vector.h"

namespace NTempest {

  template <class T>
  class CDynTable;

  class CAaBox {
   public:
    C3Vector b;
    C3Vector t;

    CAaBox(float value = 0.0f) : b(value), t(value) {
    }
    CAaBox(const C3Vector &value) : b(value), t(value) {
    }
    CAaBox(const C3Vector &bottom, const C3Vector &top) : b(bottom), t(top) {
    }
    ~CAaBox() {
    }
    float       *Access();

    const float *Access() const;
    void         Get(C3Vector &bottom, C3Vector &top) const;
    void         Set(float value);
    void         Set(const C3Vector &value);
    void         Set(const C3Vector &bottom, const C3Vector &top);
    CAaBox &operator+=(const CAaBox &value);

    CAaBox &operator+=(float value);
    CAaBox &operator-=(const CAaBox &value);
    CAaBox &operator-=(float value);
    CAaBox &operator*=(const CAaBox &value);
    CAaBox &operator*=(float value) {
      b *= value;
      t *= value;
      return *this;
    }
    CAaBox &operator/=(const CAaBox &value);
    CAaBox &operator/=(float value);
    CAaBox  operator-() const;

    BYTE NotEmpty() const {
      return b.x < t.x && b.y < t.y && b.z < t.z ? 1 : 0;
    }
    BYTE Empty() const;
    BYTE Encloses(const C3Vector &value) const;
    BYTE Encloses(const C2Vector &value) const {
      return value.x > b.x && value.y > b.y && value.x < t.x && value.y < t.y;
    }
    BYTE Encloses(const CAaBox &value) const;
    bool Contains(const C3Vector &value) const {
      return value >= b && value <= t;
    }
    BYTE Contains(const C2Vector &value) const;
    BYTE Contains(const CAaBox &value) const;
    BYTE InOpenR(const C3Vector &value) const;
    BYTE InOpenR(const CAaBox &value) const;
    bool Intersects(const CAaBox &value) const {
      return value.b <= t && value.t >= b;
    }
    BYTE Intersects2d(const CAaBox &value) const {
      return value.b.x <= t.x && value.b.y <= t.y && value.t.x >= b.x && value.t.y >= b.y;
    }

    float    Width() const {
      return t.x - b.x;
    }
    float    Height() const {
      return t.y - b.y;
    }
    float    Depth() const;
    C3Vector Diagonal() const {
      return t - b;
    }
    C3Vector Center() const {
      return (b + t) * 0.5f;
    }
    float    CenterX() const;
    void     CenterX(const CAaBox &value);
    float    CenterY() const;
    void     CenterY(const CAaBox &value);
    float    CenterZ() const;
    void     CenterZ(const CAaBox &value);
    void Stretch(const C3Vector &value) {
      b -= value;
      t += value;
    }

    void Stretch(float value);
    void StretchX(float value);
    void StretchY(float value);
    void StretchZ(float value);
    void Offset(const C3Vector &value) {
      b += value;
      t += value;
    }
    void OffsetX(float value);
    void OffsetY(float value);
    void OffsetZ(float value);
    void SetWidth(float value);
    void SetHeight(float value);
    void SetDepth(float value);
    void SetWidthTop(float value);
    void SetHeightTop(float value);
    void SetDepthTop(float value);
    void Enclose(const C3Vector &value) {
      b.Minimize(value);
      t.Maximize(value);
    }
    void SetWidthCenter(float value);
    void SetHeightCenter(float value);
    void SetDepthCenter(float value);
    void CenterAt(const C3Vector &value);
    void CenterAt(const CAaBox &value);
    void AlignBottom(const CAaBox &value);
    void AlignTop(const CAaBox &value);
    void AlignBottomX(const CAaBox &value);
    void AlignTopX(const CAaBox &value);
    void AlignBottomY(const CAaBox &value);
    void AlignTopY(const CAaBox &value);
    void AlignBottomZ(const CAaBox &value);
    void AlignTopZ(const CAaBox &value);

    static CAaBox Lerp(const CAaBox &a, const CAaBox &b, const CAaBox &t);
    static CAaBox Intersection(const CAaBox &a, const CAaBox &b);
    static CAaBox Intersection(const CAaBox &a, const CAaBox &b, const CAaBox &c);
    static CAaBox Union(const CAaBox &a, const CAaBox &b) {
      return CAaBox(C3Vector::Min(a.b, b.b), C3Vector::Max(a.t, b.t));
    }
    CAaBox        Intersect(const CAaBox &value);
    CAaBox        Unite(const CAaBox &value) {
      *this = Union(*this, value);
      return *this;
    }
    static CAaBox Bounding(const C3Vector *vectors, DWORD count);
    static CAaBox Bounding(const CDynTable<C3Vector> &vectors);

    static CAaBox Bounding(const CDynTable<DWORD> &indices, const CDynTable<C3Vector> &vectors);
  };

}  // namespace NTempest

#endif
