#pragma once

#include <stpl.h>

class CParticleEmitter;
class CParticleEmitter2;
class CPlaneParticleEmitter;
class CSphereParticleEmitter;
class CSplineParticleEmitter;
class CRibbonEmitter;
class CWorld;

namespace NTempest {
  class C3Segment;
}

typedef int (*PARTICLEPROJECTCALLBACK)(const NTempest::C3Segment &segment, float &distance);

class CParticleStack {
 private:
  TSGrowableArray<UINT> m_stack;
  UINT                  m_stackPointer;

 public:
  CParticleStack() : m_stackPointer(0) {
  }

  CParticleStack(const CParticleStack &source) : m_stack(source.m_stack), m_stackPointer(source.m_stackPointer) {
  }

  void Push(UINT u) {
    ASSERT(m_stackPointer < m_stack.Count());
    m_stack[m_stackPointer++] = u;
  }

  UINT Pop() {
    ASSERT(m_stackPointer != 0);
    return m_stack[--m_stackPointer];
  }

  UINT Top() {
    ASSERT(m_stackPointer != 0);
    return m_stack[m_stackPointer - 1];
  }

  void Remove(UINT index) {
    m_stack[index] = Top();
    Pop();
  }

  BOOL IsEmpty() {
    return m_stackPointer == 0;
  }

  void Clear() {
    m_stackPointer = 0;
  }

  UINT Count() const {
    return m_stackPointer;
  }

  void SetCount(UINT count) {
    m_stack.SetCount(count);
  }

  void ReserveSpace(UINT count) {
    m_stack.ReserveSpace(count);
  }

  UINT operator[](UINT index) {
    return m_stack[index];
  }

  UINT operator[](UINT index) const {
    return m_stack[index];
  }
};
