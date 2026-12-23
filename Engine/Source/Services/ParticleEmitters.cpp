#include <Base/Base.h>
#include "Os/OsTime.h"

#include "ParticleSystem2.h"

#include "Tempest/cmath.h"
#include "Tempest/c33matrix.h"
#include "Tempest/c4vector.h"

#include <math.h>
#include <stdio.h>

CPlaneParticleEmitter::CPlaneParticleEmitter() : m_width(0.0f), m_height(0.0f), m_latitude(0.0f), m_longitude(0.0f) {
  m_emitterType = PET_PLANE_EMITTER;
}

CPlaneParticleEmitter::CPlaneParticleEmitter(const CPlaneParticleEmitter &rhs, int deep)
    : CParticleEmitter2(rhs, deep) {
  m_width = rhs.m_width;
  m_height = rhs.m_height;
  m_latitude = rhs.m_latitude;
  m_longitude = rhs.m_longitude;
}

CPlaneParticleEmitter::~CPlaneParticleEmitter() {
}

void CPlaneParticleEmitter::CreateParticle(CParticle2 &p, float elapsedTime, const NTempest::C34Matrix &basis) {
  float age = NTempest::CRandom::real_(m_randSeed);
  p.m_keyFrame = 0;
  p.m_age = age * elapsedTime;
  p.m_position =
      NTempest::C3Vector(NTempest::CRandom::reals_(m_randSeed) * m_width * 0.5f, NTempest::CRandom::reals_(m_randSeed) * m_height * 0.5f, 0.0f);

  NTempest::C4Vector vel(0.0f, 0.0f, CalcVelocity(), 0.0f);
  if (*(DWORD *)&m_particleZsource) {
    NTempest::C3Vector zsvel = p.m_position - NTempest::C3Vector(0.0f, 0.0f, m_particleZsource);
    zsvel *= vel.z / zsvel.Mag();
    vel = NTempest::C4Vector(zsvel.x, zsvel.y, zsvel.z, 0.0f);
  } else {
    float rotY = NTempest::CRandom::reals_(m_randSeed) * m_latitude;
    float rotZ = NTempest::CRandom::reals_(m_randSeed) * m_longitude;
    float radial = NTempest::CMath::sin_(rotY) * vel.z;
    vel.z = NTempest::CMath::cos_(rotY) * vel.z;
    vel.y = NTempest::CMath::sin_(rotZ) * radial;
    vel.x = NTempest::CMath::cos_(rotZ) * radial;
  }

  if (m_useModelSpace) {
    p.m_velocity = vel;
  } else {
    p.m_velocity = vel * basis;
    p.m_position = p.m_position * basis;
    if (m_project)
      ProjectParticle(p);
  }
  if (m_instantVelLin)
    p.m_velocity += m_frameInstantVelLin * (NTempest::CRandom::reals_(m_randSeed) * m_particleVelocityVariation + 1.0f);
}

float CPlaneParticleEmitter::Width() {
  return m_width;
}
float CPlaneParticleEmitter::Height() {
  return m_height;
}
float CPlaneParticleEmitter::Latitude() {
  return m_latitude;
}
float CPlaneParticleEmitter::Longitude() {
  return m_longitude;
}
void CPlaneParticleEmitter::SetWidth(float width) {
  m_width = width;
}
void CPlaneParticleEmitter::SetHeight(float height) {
  m_height = height;
}
void CPlaneParticleEmitter::SetLatitude(float latInRadians) {
  m_latitude = latInRadians;
}
void CPlaneParticleEmitter::SetLongitude(float longInRadians) {
  m_longitude = longInRadians;
}

CSphereParticleEmitter::CSphereParticleEmitter()
    : m_innerRadius(0.0f), m_outerRadius(0.0f), m_latitude(0.0f), m_longitude(0.0f) {
  m_emitterType = PET_SPHERE_EMITTER;
}

CSphereParticleEmitter::CSphereParticleEmitter(const CSphereParticleEmitter &rhs, int deep)
    : CParticleEmitter2(rhs, deep) {
  m_innerRadius = rhs.m_innerRadius;
  m_outerRadius = rhs.m_outerRadius;
  m_latitude = rhs.m_latitude;
  m_longitude = rhs.m_longitude;
  m_radiusRange = rhs.m_radiusRange;
}

CSphereParticleEmitter::~CSphereParticleEmitter() {
}

void CSphereParticleEmitter::CreateParticle(CParticle2 &p, float elapsedTime, const NTempest::C34Matrix &basis) {
  float age = NTempest::CRandom::real_(m_randSeed);
  p.m_keyFrame = 0;
  p.m_age = age * elapsedTime;
  float              rho = NTempest::CRandom::real_(m_randSeed) * m_radiusRange + m_innerRadius;
  float              theta = NTempest::CRandom::reals_(m_randSeed) * m_latitude;
  float              phi = NTempest::CRandom::reals_(m_randSeed) * m_longitude;
  NTempest::C3Vector cart(NTempest::CMath::cos_(phi) * NTempest::CMath::cos_(theta), NTempest::CMath::sin_(phi) * NTempest::CMath::cos_(theta), NTempest::CMath::sin_(theta));
  p.m_position = cart * rho;

  NTempest::C4Vector vel;
  if (*(DWORD *)&m_particleZsource) {
    NTempest::C3Vector zsvel = p.m_position - NTempest::C3Vector(0.0f, 0.0f, m_particleZsource);
    zsvel.Normalize();
    vel = NTempest::C4Vector(zsvel.x, zsvel.y, zsvel.z, 0.0f);
  } else if (m_zvelOnly)
    vel = NTempest::C4Vector(0.0f, 0.0f, 1.0f, 0.0f);
  else
    vel = NTempest::C4Vector(cart.x, cart.y, cart.z, 0.0f);
  vel *= CalcVelocity();
  if (m_useModelSpace) {
    p.m_velocity = vel;
  } else {
    p.m_velocity = vel * basis;
    p.m_position = p.m_position * basis;
    if (m_project)
      ProjectParticle(p);
  }
  if (m_instantVelLin)
    p.m_velocity += m_frameInstantVelLin * (NTempest::CRandom::reals_(m_randSeed) * m_particleVelocityVariation + 1.0f);
}

float CSphereParticleEmitter::InnerRadius() {
  return m_innerRadius;
}
float CSphereParticleEmitter::OuterRadius() {
  return m_outerRadius;
}
float CSphereParticleEmitter::Latitude() {
  return m_latitude;
}
float CSphereParticleEmitter::Longitude() {
  return m_longitude;
}
void CSphereParticleEmitter::SetWidth(float radius) {
  m_radiusRange = m_outerRadius - radius;
  m_innerRadius = radius;
}
void CSphereParticleEmitter::SetHeight(float radius) {
  m_outerRadius = radius;
  m_radiusRange = radius - m_innerRadius;
}
void CSphereParticleEmitter::SetLatitude(float latInRadians) {
  m_latitude = latInRadians;
}
void CSphereParticleEmitter::SetLongitude(float longInRadians) {
  m_longitude = longInRadians;
}

CSplineParticleEmitter::CSplineParticleEmitter() {
  m_start = 0.0f;
  m_end = 0.0f;
  m_latitude = 0.0f;
  m_radius = 0.0f;
  m_emitAtEnd = FALSE;
  m_requestedEmissionRate = 0.0f;
  m_emitterType = PET_SPLINE_EMITTER;
}

CSplineParticleEmitter::CSplineParticleEmitter(const CSplineParticleEmitter &rhs, int deep)
    : CParticleEmitter2(rhs, deep) {
  m_start = rhs.m_start;
  m_end = rhs.m_end;
  m_latitude = rhs.m_latitude;
  m_radius = rhs.m_radius;
  m_requestedEmissionRate = rhs.m_requestedEmissionRate;
  m_emitAtEnd = rhs.m_emitAtEnd;
  m_spline = rhs.m_spline;
}

CSplineParticleEmitter::~CSplineParticleEmitter() {
}

void CSplineParticleEmitter::CreateParticle(CParticle2 &p, float elapsedTime, const NTempest::C34Matrix &basis) {
  float age = NTempest::CRandom::real_(m_randSeed);
  p.m_keyFrame = 0;
  p.m_age = age * elapsedTime;
  float t;
  if (m_emitAtEnd) {
    t = m_end;
    m_emitAtEnd = FALSE;
  } else
    t = m_start + (m_end - m_start) * NTempest::CRandom::real_(m_randSeed);
  m_spline.Pos(t, p.m_position, NTempest::C3Spline::EVAL_ARCLENGTH);

  NTempest::C4Vector vel(0.0f, 0.0f, CalcVelocity(), 0.0f);
  if (*(DWORD *)&m_particleZsource) {
    NTempest::C3Vector zsvel = p.m_position - NTempest::C3Vector(0.0f, 0.0f, m_particleZsource);
    zsvel *= vel.z / zsvel.Mag();
    vel = NTempest::C4Vector(zsvel.x, zsvel.y, zsvel.z, 0.0f);
  } else if (*(DWORD *)&m_latitude) {
    NTempest::C3Vector tangent;
    m_spline.Vel(t, tangent, NTempest::C3Spline::EVAL_ARCLENGTH);
    tangent.Normalize();
    float              angle = NTempest::CRandom::reals_(m_randSeed) * m_latitude;
    NTempest::C3Vector posVector = NTempest::C3Vector(0.0f, 0.0f, 1.0f) * NTempest::C33Matrix::Rotation(angle, tangent, true);
    if (*(DWORD *)&m_radius)
      p.m_position += posVector * m_radius * NTempest::CRandom::real_(m_randSeed);
    vel = NTempest::C4Vector(posVector.x * vel.z, posVector.y * vel.z, posVector.z * vel.z, 0.0f);
  }

  if (m_useModelSpace) {
    p.m_velocity = vel;
  } else {
    p.m_velocity = vel * basis;
    p.m_position = p.m_position * basis;
    if (m_project)
      ProjectParticle(p);
  }
  if (m_instantVelLin)
    p.m_velocity += m_frameInstantVelLin * (NTempest::CRandom::reals_(m_randSeed) * m_particleVelocityVariation + 1.0f);
}

float CSplineParticleEmitter::Start() {
  return m_start;
}
float CSplineParticleEmitter::End() {
  return m_end;
}
float CSplineParticleEmitter::Latitude() {
  return m_latitude;
}
float CSplineParticleEmitter::Radius() {
  return m_radius;
}
void CSplineParticleEmitter::SetWidth(float start) {
  m_start = start < 0.0f ? 0.0f : (start > 1.0f ? 1.0f : start);
}
void CSplineParticleEmitter::SetHeight(float end) {
  end = end < 0.0f ? 0.0f : (end > 1.0f ? 1.0f : end);
  if (NTempest::CMath::fnotequal_(end, m_end)) {
    m_emitAtEnd = TRUE;
    m_end = end;
    SetActualEmissionRate();
  }
}
void CSplineParticleEmitter::SetLatitude(float latInRadians) {
  m_latitude = latInRadians;
}
void CSplineParticleEmitter::SetLongitude(float radius) {
  m_radius = radius;
}
void CSplineParticleEmitter::SetEmissionRate(float particlesPerSecond) {
  m_requestedEmissionRate = particlesPerSecond;
  SetActualEmissionRate();
}
void CSplineParticleEmitter::SetSpline(const NTempest::C3Vector *points, UINT numPoints) {
  m_spline.SetPoints(points, numPoints);
}
