#include <Base/Base.h>
#include <Gx/Gx.h>
#include <Tempest/caabox.h>
#include <Tempest/c33matrix.h>
#include <Tempest/c34matrix.h>
#include <Tempest/c44matrix.h>
#include <Tempest/c4vector.h>

#include <storm.h>
#include <stpl.h>

static float D3dCeil(float f) {
  return ceilf(floorf(f * 16.0f + 0.5) * 0.0625f);
}

static float OglFloor(float f) {
  return ceilf(floorf(f * 16.0f + 0.5) * 0.0625f);
}

static void PixSnap(const CGxCaps &caps, const NTempest::C3Vector &src, NTempest::C3Vector &dst) {
  if (!caps.m_pixelCenterOnEdge && caps.m_texelCenterOnEdge) {
    dst = NTempest::C3Vector(D3dCeil(src.x), D3dCeil(src.y), 1.0f);
  } else if (caps.m_pixelCenterOnEdge && caps.m_texelCenterOnEdge) {
    dst = NTempest::C3Vector(OglFloor(src.x), OglFloor(src.y), 1.0f);
  } else {
    ASSERT(0);
  }
}

void GxuXformCreateProjection(float fovyInRadians, float aspect, float minZ, float maxZ, NTempest::C44Matrix &dst) {
  VALIDATEBEGIN;
  VALIDATE(fovyInRadians > 0.0f && fovyInRadians < PI);
  VALIDATE(aspect > 0.0f);
  VALIDATE(minZ < maxZ);
  VALIDATEENDVOID;

  float halfHeight = tanf(fovyInRadians / NTempest::CMath::sqrt_(aspect * aspect + 1.0f) * 0.5f) * minZ;
  dst.a0 = minZ / (aspect * halfHeight);
  dst.b0 = 0.0f;
  dst.c0 = 0.0f;
  dst.d0 = 0.0f;

  dst.a1 = 0.0f;
  dst.b1 = minZ / halfHeight;
  dst.c1 = 0.0f;
  dst.d1 = 0.0f;

  dst.a2 = 0.0f;
  dst.b2 = 0.0f;
  dst.c2 = (minZ + maxZ) / (maxZ - minZ);
  dst.d2 = minZ * maxZ * -2.0f / (maxZ - minZ);

  dst.a3 = 0.0f;
  dst.b3 = 0.0f;
  dst.c3 = 1.0f;
  dst.d3 = 0.0f;
}

void GxuXformCreateOrtho(float minX, float maxX, float minY, float maxY, float minZ, float maxZ, NTempest::C44Matrix &dst) {
  VALIDATEBEGIN;
  VALIDATE(minX != maxX);
  VALIDATE(minY != maxY);
  VALIDATE(minZ < maxZ);
  VALIDATEENDVOID;

  dst.a0 = 2.0f / (maxX - minX);
  dst.b0 = 0.0f;
  dst.c0 = 0.0f;
  dst.d0 = -((minX + maxX) / (maxX - minX));

  dst.a1 = 0.0f;
  dst.b1 = 2.0f / (maxY - minY);
  dst.c1 = 0.0f;
  dst.d1 = -((minY + maxY) / (maxY - minY));

  dst.a2 = 0.0f;
  dst.b2 = 0.0f;
  dst.c2 = 2.0f / (maxZ - minZ);
  dst.d2 = -((minZ + maxZ) / (maxZ - minZ));

  dst.a3 = 0.0f;
  dst.b3 = 0.0f;
  dst.c3 = 0.0f;
  dst.d3 = 1.0f;
}

void GxuXformCreateOrtho(const NTempest::CAaBox &bounds, NTempest::C44Matrix &dst) {
  GxuXformCreateOrtho(bounds.b.x, bounds.b.y, bounds.b.z, bounds.t.x, bounds.t.y, bounds.t.z, dst);
}

void GxuXformCreateLookAtSgCompat(
    const NTempest::C3Vector &eye,
    const NTempest::C3Vector &center,
    const NTempest::C3Vector &up,
    NTempest::C44Matrix      &dst
) {
  dst.Identity();

  NTempest::C3Vector zv = center - eye;
  VALIDATEBEGIN;
  VALIDATE(zv.SquaredMag() >= 0.01f);
  VALIDATE(up.SquaredMag() >= 0.01f);
  VALIDATEENDVOID;
  zv.Normalize();

  NTempest::C3Vector xv = NTempest::C3Vector::Cross(zv, up);
  xv.Normalize();
  NTempest::C3Vector yv = NTempest::C3Vector::Cross(xv, zv);
  yv.Normalize();

  *dst.Row0AsVec3() = NTempest::C3Vector(xv.x, yv.x, zv.x);
  *dst.Row1AsVec3() = NTempest::C3Vector(xv.y, yv.y, zv.y);
  *dst.Row2AsVec3() = NTempest::C3Vector(xv.z, yv.z, zv.z);

  dst.Translate(-eye);
}

void GxuXformCreateLookAtXXX(
    const NTempest::C3Vector &eye,
    const NTempest::C3Vector &center,
    const NTempest::C3Vector &up,
    NTempest::C44Matrix      &dst
) {
  dst.Identity();

  NTempest::C3Vector zv = center - eye;
  VALIDATEBEGIN;
  VALIDATE(zv.SquaredMag() >= 0.01f);
  VALIDATE(up.SquaredMag() >= 0.01f);
  VALIDATEENDVOID;
  zv.Normalize();

  NTempest::C3Vector xv = NTempest::C3Vector::Cross(up, zv);
  xv.Normalize();
  NTempest::C3Vector yv = NTempest::C3Vector::Cross(zv, xv);
  yv.Normalize();

  *dst.Row0AsVec3() = NTempest::C3Vector(xv.x, yv.x, zv.x);
  *dst.Row1AsVec3() = NTempest::C3Vector(xv.y, yv.y, zv.y);
  *dst.Row2AsVec3() = NTempest::C3Vector(xv.z, yv.z, zv.z);
  dst.Translate(-eye);
}

void GxuXformCalcFrustumCorners(const NTempest::C44Matrix &view, const NTempest::C44Matrix &proj, NTempest::C3Vector corners[8]) {
  NTempest::C44Matrix viewInv = view.Inverse(view.Determinant());
  NTempest::C44Matrix projInv = proj.Inverse(proj.Determinant());
  NTempest::C44Matrix inv = projInv * viewInv;
  float               zMin;
  float               zMax;

  if (NTempest::CMath::fabs_(proj.d3 - 1.0f) < 2.38418579e-7f) {
    corners[0] = NTempest::C3Vector(NTempest::C4Vector(-1.0f, -1.0f, -1.0f, 1.0f) * inv);
    corners[1] = NTempest::C3Vector(NTempest::C4Vector(-1.0f, 1.0f, -1.0f, 1.0f) * inv);
    corners[2] = NTempest::C3Vector(NTempest::C4Vector(1.0f, 1.0f, -1.0f, 1.0f) * inv);
    corners[3] = NTempest::C3Vector(NTempest::C4Vector(1.0f, -1.0f, -1.0f, 1.0f) * inv);
    corners[4] = NTempest::C3Vector(NTempest::C4Vector(-1.0f, -1.0f, 1.0f, 1.0f) * inv);
    corners[5] = NTempest::C3Vector(NTempest::C4Vector(-1.0f, 1.0f, 1.0f, 1.0f) * inv);
    corners[6] = NTempest::C3Vector(NTempest::C4Vector(1.0f, 1.0f, 1.0f, 1.0f) * inv);
    corners[7] = NTempest::C3Vector(NTempest::C4Vector(1.0f, -1.0f, 1.0f, 1.0f) * inv);
  } else {
    zMin = -(proj.d2 / (proj.c2 + 1.0f));
    zMax = -(proj.d2 / (proj.c2 - 1.0f));
    corners[0] = NTempest::C3Vector(NTempest::C4Vector(-zMin, -zMin, -zMin, zMin) * inv);
    corners[1] = NTempest::C3Vector(NTempest::C4Vector(-zMin, zMin, -zMin, zMin) * inv);
    corners[2] = NTempest::C3Vector(NTempest::C4Vector(zMin, zMin, -zMin, zMin) * inv);
    corners[3] = NTempest::C3Vector(NTempest::C4Vector(zMin, -zMin, -zMin, zMin) * inv);
    corners[4] = NTempest::C3Vector(NTempest::C4Vector(-zMax, -zMax, zMax, zMax) * inv);
    corners[5] = NTempest::C3Vector(NTempest::C4Vector(-zMax, zMax, zMax, zMax) * inv);
    corners[6] = NTempest::C3Vector(NTempest::C4Vector(zMax, zMax, zMax, zMax) * inv);
    corners[7] = NTempest::C3Vector(NTempest::C4Vector(zMax, -zMax, zMax, zMax) * inv);
  }
}

void GxuXformCalcFrustumPlanes(const NTempest::C44Matrix &viewProj, NTempest::C4Vector planes[]) {
  planes[0] = viewProj.Col0() - viewProj.Col3();
  planes[1] = -viewProj.Col0() - viewProj.Col3();
  planes[2] = viewProj.Col1() - viewProj.Col3();
  planes[3] = -viewProj.Col1() - viewProj.Col3();
  planes[4] = viewProj.Col2() - viewProj.Col3();
  planes[5] = -viewProj.Col2() - viewProj.Col3();

  for (UINT i = 0; i < 6; ++i) {
    NTempest::C4Vector &plane = planes[i];
    float               mag = plane.x * plane.x + plane.y * plane.y + plane.z * plane.z;
    mag = 1.0f / NTempest::CMath::sqrt_(mag);
    plane *= mag;
  }
}

void GxuXformCalcFrustumBounds(
    const NTempest::C44Matrix &view,
    const NTempest::C44Matrix &proj,
    NTempest::C3Vector        &minBound,
    NTempest::C3Vector        &maxBound
) {
  NTempest::C3Vector corners[8];
  GxuXformCalcFrustumCorners(view, proj, corners);
  minBound = maxBound = corners[0];
  for (UINT i = 0; i < 8; ++i) {
    minBound.x = min(minBound.x, corners[i].x);
    minBound.y = min(minBound.y, corners[i].y);
    minBound.z = min(minBound.z, corners[i].z);
    maxBound.x = max(maxBound.x, corners[i].x);
    maxBound.y = max(maxBound.y, corners[i].y);
    maxBound.z = max(maxBound.z, corners[i].z);
  }
}

void GxuXformCalc2dScreenCoords(UINT count, const NTempest::C3Vector *src, NTempest::C3Vector *dst) {
  NTempest::CRect     winRect;
  NTempest::C3Vector  vpMin;
  NTempest::C3Vector  vpMax;
  NTempest::C44Matrix viewProj;
  GxCapsWindowSize(winRect);
  GxXformViewport(vpMin.x, vpMax.x, vpMin.y, vpMax.y, vpMin.z, vpMax.z);
  GxXformViewProj(viewProj);

  for (UINT i = 0; i != count; ++i) {
    dst[i].x = viewProj.a0 * src[i].x + viewProj.b0 * src[i].y + viewProj.d0;
    dst[i].y = viewProj.a1 * src[i].x + viewProj.b1 * src[i].y + viewProj.d1;
    dst[i].z = 1.0f;
    dst[i].x = (dst[i].x + 1.0f) * (vpMax.x - vpMin.x) * 0.5f + vpMin.x;
    dst[i].y = (dst[i].y + 1.0f) * (vpMax.y - vpMin.y) * 0.5f + vpMin.y;
    dst[i] = NTempest::C3Vector(dst[i].x * winRect.r, winRect.b - dst[i].y * winRect.b, 1.0f);
  }
}

template <class T>
static void ScaleTexels(const T *srcPixels, UINT srcW, UINT srcH, UINT srcStrideInBytes, T *dstPixels, UINT dstW, UINT dstH, UINT dstStrideInBytes) {
  UINT stepX = (srcW << 16) / dstW;
  UINT stepY = (srcH << 16) / dstH;
  UINT srcY = 0;
  for (UINT y = 0; y != dstH; ++y) {
    const T *srcRow = (const T *)((const BYTE *)srcPixels + HIWORD(srcY) * srcStrideInBytes);
    T       *dst = dstPixels;
    UINT     srcX = 0;
    for (UINT x = 0; x != dstW; ++x) {
      *dst++ = srcRow[HIWORD(srcX)];
      srcX += stepX;
    }
    srcY += stepY;
    dstPixels = (T *)((BYTE *)dstPixels + dstStrideInBytes);
  }
}

void GxuTexScale(
    LPCVOID      srcPixels,
    EGxTexFormat srcFormat,
    UINT         srcW,
    UINT         srcH,
    UINT         srcStrideInBytes,
    LPCVOID      dstPixels,
    EGxTexFormat dstFormat,
    UINT         dstW,
    UINT         dstH,
    UINT         dstStrideInBytes
) {
  ASSERT(srcFormat == dstFormat);
  VALIDATEBEGIN;
  VALIDATE(srcPixels);
  VALIDATE(srcFormat < GxTexFormats_Last);
  VALIDATE(dstPixels);
  VALIDATE(dstFormat < GxTexFormats_Last);
  VALIDATEENDVOID;

  if (srcFormat == GxTex_Argb8888 && dstFormat == GxTex_Argb8888) {
    ScaleTexels(
        (const DWORD *)srcPixels, srcW, srcH, srcStrideInBytes,
        (DWORD *)dstPixels, dstW, dstH, dstStrideInBytes
    );
  } else {
    ScaleTexels(
        (const WORD *)srcPixels, srcW, srcH, srcStrideInBytes,
        (WORD *)dstPixels, dstW, dstH, dstStrideInBytes
    );
  }
}

void GxuUpdateSingleColorTexture(
    EGxTexCommand cmd,
    UINT          w,
    UINT          h,
    UINT          d,
    UINT          mipLevel,
    LPVOID        userArg,
    UINT         &texelStrideInBytes,
    LPCVOID      &texels
) {
  UINT                       index;
  static NTempest::CImVector image[64];

  switch (cmd) {
    case GxTex_Lock:
      for (index = 0; index < 64; ++index) {
        image[index].Set((DWORD)userArg);
      }
      break;

    case GxTex_Latch:
      texelStrideInBytes = 4 * w;
      texels = image;
      break;
  }
}

BOOL GxuTestRayAndSphere(
    const NTempest::C3Vector &rayStart,
    const NTempest::C3Vector &rayDirection,
    const NTempest::C3Vector &sphereCenter,
    float                     sphereRadius,
    float                    &distance
) {
  using NTempest::IsUnitVector;

  distance = INFINITY;
  VALIDATE2(IsUnitVector(rayDirection));
  float centerDistance = NTempest::C3Vector::Dot(sphereCenter - rayStart, rayDirection);
  if (centerDistance < -sphereRadius) {
    return FALSE;
  }
  if ((rayStart + rayDirection * centerDistance - sphereCenter).SquaredMag() <= sphereRadius * sphereRadius) {
    distance = centerDistance;
    return TRUE;
  }
  return FALSE;
}

BOOL GxuTestSphereAndFrustumPlanes(const NTempest::C3Vector &sphereCenterInWorld, float sphereRadius, const NTempest::C4Vector planes[]) {
  BOOL result = TRUE;
  for (UINT i = 0; i != 6; ++i) {
    if (NTempest::C4Vector::Dot(planes[i], sphereCenterInWorld) - sphereRadius > 0.0f) {
      result = FALSE;
      break;
    }
  }
  return result;
}

BOOL GxuTestRayAndTriangle(
    const NTempest::C3Vector &rayStart,
    const NTempest::C3Vector &rayDirection,
    const NTempest::C3Vector &v0,
    const NTempest::C3Vector &v1,
    const NTempest::C3Vector &v2,
    float                    &distance
) {
  using NTempest::IsUnitVector;

  distance = INFINITY;

  VALIDATE2(IsUnitVector(rayDirection));

  NTempest::C3Vector e1 = v1 - v0;
  NTempest::C3Vector e2 = v2 - v0;
  NTempest::C3Vector p = NTempest::C3Vector::Cross(rayDirection, e2);
  float              f = NTempest::C3Vector::Dot(e1, p);

  if (NTempest::CMath::fabs_(f) < 2.38418579e-7f) {
    return FALSE;
  }

  f = 1.0f / f;
  NTempest::C3Vector s = rayStart - v0;
  float              u = NTempest::C3Vector::Dot(s, p) * f;
  if (u < 0.0f || u > 1.0f) {
    return FALSE;
  }

  NTempest::C3Vector q = NTempest::C3Vector::Cross(s, e1);
  float              v = NTempest::C3Vector::Dot(rayDirection, q) * f;
  if (v < 0.0f || u + v > 1.0f) {
    return FALSE;
  }

  distance = NTempest::C3Vector::Dot(e2, q) * f;
  return TRUE;
}
BOOL GxuTestRayAndMesh(
    const NTempest::C3Vector  &rayStart,
    const NTempest::C3Vector  &rayDirection,
    const NTempest::C34Matrix *modelToWorldMatrices,
    UINT                       matrixCount,
    UINT                       posCount,
    const NTempest::C3Vector  *pos,
    UINT                       posStride,
    UINT                       boneCount,
    const CGxPrimBone         *bone,
    UINT                       boneStride,
    EGxPrim                    primType,
    UINT                       indexCount,
    const WORD                *indices,
    float                     &distance,
    UINT                      &primIntersected
) {
  using NTempest::IsUnitVector;

  distance = INFINITY;
  primIntersected = 0;

  VALIDATEBEGIN;
  VALIDATE(IsUnitVector(rayDirection));
  VALIDATE(posCount);
  VALIDATE(pos);
  VALIDATE(primType == GxPrim_Triangles || primType == GxPrim_TriangleStrip || primType == GxPrim_TriangleFan);
  VALIDATE(indexCount >= 3);
  VALIDATEEND;

#line 759
  static TSFixedArray_<NTempest::C3Vector, 'GxuT', __LINE__> tmpVtx;
  NTempest::C34Matrix identity;
  if (!modelToWorldMatrices) {
    modelToWorldMatrices = &identity;
  }

  if (posCount > tmpVtx.Count()) {
    tmpVtx.SetCount(posCount);
  }
  UINT vndx;
  if (!bone) {
    for (vndx = 0; vndx != posCount; ++vndx) {
      tmpVtx[vndx] = *(const NTempest::C3Vector *)((const BYTE *)pos + vndx * posStride) * modelToWorldMatrices[0];
    }
  } else {
    for (vndx = 0; vndx != posCount; ++vndx) {
      FATALASSERT(boneStride ? vndx < boneCount : 1);
      BYTE id = bone[vndx * boneStride];
      FATALASSERT(id < matrixCount);
      tmpVtx[vndx] = *(const NTempest::C3Vector *)((const BYTE *)pos + vndx * posStride) * modelToWorldMatrices[id];
    }
  }

  switch (primType) {
    case GxPrim_Triangles: {
      float d;
      UINT  prim = 0;
      for (UINT ndx = 0; ndx < indexCount; ndx += 3, ++prim) {
        if (GxuTestRayAndTriangle(rayStart, rayDirection, tmpVtx[indices[ndx]], tmpVtx[indices[ndx + 1]], tmpVtx[indices[ndx + 2]], d) && d >= 0.0f &&
            d < distance)
        {
          distance = d;
          primIntersected = prim;
        }
      }
      break;
    }

    case GxPrim_TriangleStrip: {
      float d;
      for (UINT ndx = 2; ndx < indexCount; ++ndx) {
        if (GxuTestRayAndTriangle(rayStart, rayDirection, tmpVtx[indices[ndx - 2]], tmpVtx[indices[ndx - 1]], tmpVtx[indices[ndx]], d) && d >= 0.0f &&
            d < distance)
        {
          distance = d;
          primIntersected = ndx - 2;
        }
      }
      break;
    }

    case GxPrim_TriangleFan: {
      float d;
      for (UINT ndx = 2; ndx < indexCount; ++ndx) {
        if (GxuTestRayAndTriangle(rayStart, rayDirection, tmpVtx[indices[0]], tmpVtx[indices[ndx - 1]], tmpVtx[indices[ndx]], d) && d >= 0.0f &&
            d < distance)
        {
          distance = d;
          primIntersected = ndx - 2;
        }
      }
      break;
    }
  }

  return distance != INFINITY;
}

BOOL GxuTestRayAndRigidMeshInModelSpace(
    const NTempest::C3Vector &rayStart,
    const NTempest::C3Vector &rayDirection,
    UINT                      posCount,
    const NTempest::C3Vector *pos,
    EGxPrim                   primType,
    UINT                      indexCount,
    const WORD               *indices,
    float                    &distance,
    UINT                     &primIntersected
) {
  using NTempest::IsUnitVector;

  distance = INFINITY;
  primIntersected = 0;
  VALIDATEBEGIN;
  VALIDATE(IsUnitVector(rayDirection));
  VALIDATE(posCount);
  VALIDATE(pos);
  VALIDATE(primType == GxPrim_Triangles || primType == GxPrim_TriangleStrip || primType == GxPrim_TriangleFan);
  VALIDATE(indexCount >= 3);
  VALIDATEEND;

  switch (primType) {
    case GxPrim_Triangles: {
      float d;
      UINT  prim = 0;
      for (UINT ndx = 0; ndx < indexCount; ndx += 3, ++prim) {
        if (GxuTestRayAndTriangle(rayStart, rayDirection, pos[indices[ndx]], pos[indices[ndx + 1]], pos[indices[ndx + 2]], d) && d < distance) {
          distance = d;
          primIntersected = prim;
        }
      }
      break;
    }
    case GxPrim_TriangleStrip: {
      float d;
      for (UINT ndx = 2; ndx < indexCount; ++ndx) {
        if (GxuTestRayAndTriangle(rayStart, rayDirection, pos[indices[ndx - 2]], pos[indices[ndx - 1]], pos[indices[ndx]], d) && d < distance) {
          distance = d;
          primIntersected = ndx - 2;
        }
      }
      break;
    }
    case GxPrim_TriangleFan: {
      float d;
      for (UINT ndx = 2; ndx < indexCount; ++ndx) {
        if (GxuTestRayAndTriangle(rayStart, rayDirection, pos[indices[0]], pos[indices[ndx - 1]], pos[indices[ndx]], d) && d < distance) {
          distance = d;
          primIntersected = ndx - 2;
        }
      }
      break;
    }
  }
  return distance != INFINITY;
}

UINT GxuClipCalcCode(const NTempest::C44Matrix &viewProj, const NTempest::C3Vector &pos) {
  NTempest::C4Vector clipVert = NTempest::C4Vector(pos) * viewProj;
  float              cc[6];
  cc[0] = clipVert.w - clipVert.x;
  cc[1] = clipVert.x + clipVert.w;
  cc[2] = clipVert.w - clipVert.y;
  cc[3] = clipVert.y + clipVert.w;
  cc[4] = clipVert.w - clipVert.z;
  cc[5] = clipVert.z + clipVert.w;
  UINT code = 0;
  code = (code >> 1) | (*(UINT *)&cc[0] & 0x80000000);
  code = (code >> 1) | (*(UINT *)&cc[1] & 0x80000000);
  code = (code >> 1) | (*(UINT *)&cc[2] & 0x80000000);
  code = (code >> 1) | (*(UINT *)&cc[3] & 0x80000000);
  code = (code >> 1) | (*(UINT *)&cc[4] & 0x80000000);
  code = (code >> 1) | (*(UINT *)&cc[5] & 0x80000000);
  return code >> 26;
}

void GxuSnapTexelsToPixels(const NTempest::C3Vector pos[], NTempest::C2Vector tex[], UINT texW, UINT texH) {
  UINT                i;
  NTempest::C3Vector  posScr[4];
  NTempest::C3Vector  iposScr[4];
  NTempest::C3Vector  iposCntr;
  NTempest::C3Vector  texScr[4];
  NTempest::C33Matrix iposM33;
  NTempest::C33Matrix texM33;
  const CGxCaps       caps = GxCaps();

  GxuXformCalc2dScreenCoords(4, pos, posScr);
  texScr[0] = texScr[1] = tex[0];
  for (i = 0; i != 4; ++i) {
    PixSnap(caps, posScr[i], iposScr[i]);
    iposCntr += iposScr[i] * 0.25f;
    texScr[0].x = min(texScr[0].x, tex[i].x);
    texScr[0].y = min(texScr[0].y, tex[i].y);
    texScr[1].x = max(texScr[1].x, tex[i].x);
    texScr[1].y = max(texScr[1].y, tex[i].y);
  }

  float texArea = (texScr[1].x - texScr[0].x) * (texScr[1].y - texScr[0].y) * (float)texW * (float)texH;
  for (i = 0; i != 4; ++i) {
    if (iposScr[i].x > iposCntr.x)
      iposScr[i].x -= 1.0f;
    if (iposScr[i].y > iposCntr.y)
      iposScr[i].y -= 1.0f;
  }

  iposCntr = NTempest::C3Vector::Cross(iposScr[2] - iposScr[1], iposScr[0] - iposScr[1]);
  float pixArea = iposCntr.SquaredMag();
  if (pixArea < 1.0f) {
    return;
  }

  pixArea = NTempest::CMath::sqrt_(pixArea) * 2.0f;
  UINT mip = 0;
  for (pixArea *= 1.5f; pixArea <= texArea; ++mip)
    texArea *= 0.5f;

  texW >>= mip;
  texH >>= mip;
  if (!texW || !texH) {
    return;
  }

  float texCenterX = (texScr[1].x + texScr[0].x) * (float)texW * 0.5f;
  float texCenterY = (texScr[1].y + texScr[0].y) * (float)texH * 0.5f;
  for (i = 0; i != 4; ++i) {
    texScr[i].x = (float)texW * tex[i].x;
    texScr[i].y = (float)texH * tex[i].y;
    if (texScr[i].x < texCenterX) {
      texScr[i].x += 0.5f;
    } else {
      texScr[i].x -= 0.5f;
    }
    if (texScr[i].y < texCenterY) {
      texScr[i].y += 0.5f;
    } else {
      texScr[i].y -= 0.5f;
    }
  }

  for (i = 0; i != 3; ++i) {
    iposM33[i][0] = iposScr[i].x;
    iposM33[i][1] = iposScr[i].y;
    iposM33[i][2] = 1.0f;
    texM33[i][0] = texScr[i].x;
    texM33[i][1] = texScr[i].y;
    texM33[i][2] = 1.0f;
  }

  NTempest::C33Matrix fromPixToTexM33 = iposM33.Inverse(iposM33.Determinant()) * texM33;
  for (i = 0; i != 4; ++i) {
    iposCntr = posScr[i] * fromPixToTexM33;
    tex[i].Set(iposCntr.x, iposCntr.y);
    tex[i].x *= (1.0f / (float)texW);
    tex[i].y *= (1.0f / (float)texH);
  }
}
