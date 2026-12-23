#include <Base/Base.h>
#include "Os/OsTime.h"

#include "Services/RibbonEmitter.h"
#include "GfxSingletonManager.h"
#include "ParticleSystem.h"
#include "ParticleSystem2.h"
#include <stdio.h>

ParticleSystemManager *ParticleSystemManager::manager = NULL;
float                  ParticleSystemManager::scaler = 1.0f;
float                  ParticleSystemManager::sm_projectDistance;
int (*ParticleSystemManager::sm_projectCallback)(const NTempest::C3Segment &, float &);
RibbonManager *RibbonManager::manager = NULL;

void ParticleSystemManager::SetScaler(float scaler) {
  ParticleSystemManager::scaler = scaler < 0.0f ? 0.0f : (scaler > 1.0f ? 1.0f : scaler);
}

float ParticleSystemManager::GetScaler() {
  return scaler;
}

ParticleSystemManager *ParticleSystemManager::GetInstance() {
  if (!manager) {
    manager = NEW(ParticleSystemManager);
#ifdef _MSC_VER
    NTempest::CRndSeed randSeed((rand() << 16) | (rand() & 0xFFFF));
#else
    DWORD randLow = vc_rand() & 0xFFFF;
    NTempest::CRndSeed randSeed((vc_rand() << 16) | randLow);
#endif
    for (UINT i = 0; i < 128; ++i) {
      CParticleEmitter2::m_rndTable[i] = NTempest::CRandom::real_(randSeed);
    }

    ASSERT(manager);
  }
  return manager;
}

void ParticleSystemManager::Destroy() {
  DEL(manager);
  manager = NULL;
}

ParticleSystemManager::~ParticleSystemManager() {
  Flush();
}

void ParticleSystemManager::Flush() {
  UINT index;

  index = modelEmitters.Count();
  while (index) {
    modelEmitters[--index]->DecRef();
  }
  modelEmitters.SetCount(0);

  index = emitter2s.Count();
  while (index) {
    emitter2s[--index]->DecRef();
  }
  emitter2s.SetCount(0);

  index = deletedModelEmitters.Count();
  while (index) {
    deletedModelEmitters[--index]->DecRef();
  }
  deletedModelEmitters.SetCount(0);

  index = deletedEmitter2s.Count();
  while (index) {
    deletedEmitter2s[--index]->DecRef();
  }
  deletedEmitter2s.SetCount(0);
}

CParticleEmitter *ParticleSystemManager::CreateModelEmitter() {
  CParticleEmitter *res = (NEW(CParticleEmitter))->AddRef();
  *modelEmitters.New() = res;
  return res;
}

CPlaneParticleEmitter *ParticleSystemManager::CreateQuadEmitter() {
  CPlaneParticleEmitter *res = NEW(CPlaneParticleEmitter);
  res->AddRef();
  *emitter2s.New() = res;
  return res;
}

CSphereParticleEmitter *ParticleSystemManager::CreateSphereEmitter() {
  CSphereParticleEmitter *res = NEW(CSphereParticleEmitter);
  res->AddRef();
  *emitter2s.New() = res;
  return res;
}

CSplineParticleEmitter *ParticleSystemManager::CreateSplineEmitter() {
  CSplineParticleEmitter *res = NEW(CSplineParticleEmitter);
  res->AddRef();
  *emitter2s.New() = res;
  return res;
}

CParticleEmitter2 *ParticleSystemManager::DuplicateEmitter(const CParticleEmitter2 *emitter, int deep) {
  VALIDATE2(emitter != 0, return FALSE);

  CParticleEmitter2 *newEmitter = emitter->Clone(deep);
  newEmitter->AddRef();
  *emitter2s.New() = newEmitter;
  return newEmitter;
}

void ParticleSystemManager::UpdateEmitters(float elapsedTime, const NTempest::C3Vector &cameraPos, const NTempest::C3Vector &cameraTarg) {
  UINT index = modelEmitters.Count();
  while (index) {
    modelEmitters[--index]->Update(elapsedTime, cameraPos, cameraTarg);
  }

  index = deletedModelEmitters.Count();
  while (index) {
    deletedModelEmitters[--index]->Update(elapsedTime, cameraPos, cameraTarg);
    if (deletedModelEmitters[index]->m_alive.Count() <= 0) {
      CParticleEmitter *temp = deletedModelEmitters[index];
      deletedModelEmitters[index] = deletedModelEmitters[deletedModelEmitters.Count() - 1];
      deletedModelEmitters.SetCount(deletedModelEmitters.Count() - 1);
      temp->DecRef();
    }
  }

  index = emitter2s.Count();
  while (index) {
    emitter2s[--index]->SingletonMgrUpdate(elapsedTime, cameraPos, 0);
  }

  index = deletedEmitter2s.Count();
  while (index) {
    deletedEmitter2s[--index]->SingletonMgrUpdate(elapsedTime, cameraPos, 1);
    if (deletedEmitter2s[index]->m_alive.Count() <= 0) {
      CParticleEmitter2 *temp = deletedEmitter2s[index];
      deletedEmitter2s[index] = deletedEmitter2s[deletedEmitter2s.Count() - 1];
      deletedEmitter2s.SetCount(deletedEmitter2s.Count() - 1);
      temp->DecRef();
    }
  }
}

void ParticleSystemManager::RenderParticleEmitter(LPVOID param1, int param2) {
  ((CParticleEmitter *)param1)->Render();
}

void ParticleSystemManager::RenderParticleEmitter2(LPVOID param1, int param2) {
  ((CParticleEmitter2 *)param1)->Render();
}

void ParticleSystemManager::RenderEmitters() {
  UINT index = deletedEmitter2s.Count();
  while (index) {
    CParticleEmitter2 *emitter = deletedEmitter2s[--index];
    ModelAddToScene(*(NTempest::C3Vector *)&emitter->m_modelToWorld.d0, 0, RenderParticleEmitter2, emitter, 0);
  }
}

void ParticleSystemManager::DeleteModelEmitter(CParticleEmitter *emitter) {
  VALIDATE2(emitter != 0, return);

  emitter->DecRef();
  UINT index = modelEmitters.Count();
  while (index) {
    --index;
    if (modelEmitters[index] == emitter) {
      *deletedModelEmitters.New() = modelEmitters[index];
      modelEmitters[index] = modelEmitters[modelEmitters.Count() - 1];
      modelEmitters.SetCount(modelEmitters.Count() - 1);
    }
  }
}

void ParticleSystemManager::DeleteEmitter2(CParticleEmitter2 *emitter) {
  VALIDATE2(emitter != 0, return);

  emitter->DecRef();
  UINT index = emitter2s.Count();
  while (index) {
    --index;
    if (emitter2s[index] == emitter) {
      *deletedEmitter2s.New() = emitter2s[index];
      emitter2s[index] = emitter2s[emitter2s.Count() - 1];
      emitter2s.SetCount(emitter2s.Count() - 1);
    }
  }
}

RibbonManager *RibbonManager::GetInstance() {
  if (!manager) {
    manager = NEW(RibbonManager);
  }
  return manager;
}

void RibbonManager::Destroy() {
  DEL(manager);
  manager = NULL;
}

RibbonManager::~RibbonManager() {
  Flush();
}

void RibbonManager::Flush() {
  UINT index;

  index = emitters.Count();
  while (index) {
    emitters[--index]->DecRef();
  }
  emitters.SetCount(0);

  index = deletedEmitters.Count();
  while (index) {
    deletedEmitters[--index]->DecRef();
  }
  deletedEmitters.SetCount(0);
}

CRibbonEmitter *RibbonManager::CreateEmitter() {
  CRibbonEmitter *res = (NEW(CRibbonEmitter))->AddRef();
  *emitters.New() = res;
  return res;
}

CRibbonEmitter *RibbonManager::DuplicateEmitter(const CRibbonEmitter *emitter) {
  VALIDATE2(emitter != 0, return FALSE);

  CRibbonEmitter *newEmitter = emitter->Clone();
  newEmitter->AddRef();
  *emitters.New() = newEmitter;
  return newEmitter;
}

void RibbonManager::UpdateEmitters(float elapsedTime, const NTempest::C3Vector &cameraPos, const NTempest::C3Vector &cameraTarg) {
  UINT index = emitters.Count();
  while (index) {
    emitters[--index]->SingletonMgrUpdate(elapsedTime, cameraPos, 1);
  }

  index = deletedEmitters.Count();
  while (index) {
    deletedEmitters[--index]->SingletonMgrUpdate(elapsedTime, cameraPos, 1);
    if (deletedEmitters[index]->IsDead()) {
      CRibbonEmitter *temp = deletedEmitters[index];
      deletedEmitters[index] = deletedEmitters[deletedEmitters.Count() - 1];
      deletedEmitters.SetCount(deletedEmitters.Count() - 1);
      temp->DecRef();
    }
  }
}

void RibbonManager::RenderEmitter(LPVOID param1, int param2) {
  ((CRibbonEmitter *)param1)->Render();
}

void RibbonManager::RenderEmitters() {
  UINT index = deletedEmitters.Count();
  while (index) {
    CRibbonEmitter *emitter = deletedEmitters[--index];
    ModelAddToScene(emitter->m_currPos, 0, RenderEmitter, emitter, 0);
  }
}

void RibbonManager::DeleteEmitter(CRibbonEmitter *emitter) {
  VALIDATE2(emitter != 0, return);

  emitter->DecRef();

  UINT index = emitters.Count();
  while (index) {
    --index;
    if (emitters[index] == emitter) {
      *deletedEmitters.New() = emitters[index];
      emitters[index] = emitters[emitters.Count() - 1];
      emitters.SetCount(emitters.Count() - 1);
      return;
    }
  }
}
