#pragma once

#include "Services/IParticleMisc.h"

#include <Tempest/c3vector.h>
#include <stpl.h>

class ParticleSystemManager {
 public:
  typedef PARTICLEPROJECTCALLBACK ProjectCallback;

 private:
  friend class CWorld;

  static ParticleSystemManager *manager;
  static float                  scaler;
  static int (*sm_projectCallback)(const NTempest::C3Segment &segment, float &distance);
  static float                  sm_projectDistance;

  TSGrowableArray<CParticleEmitter *>  modelEmitters;
  TSGrowableArray<CParticleEmitter2 *> emitter2s;
  TSGrowableArray<CParticleEmitter *>  deletedModelEmitters;
  TSGrowableArray<CParticleEmitter2 *> deletedEmitter2s;

  static void RenderParticleEmitter(LPVOID param1, int param2);
  static void RenderParticleEmitter2(LPVOID param1, int param2);

 public:
  ~ParticleSystemManager();

  static ParticleSystemManager *GetInstance();
  static void                   Destroy();
  static void                   SetScaler(float scaler);
  static float                  GetScaler();

  static void SetProjectCallback(PARTICLEPROJECTCALLBACK callback, float distance) {
    sm_projectCallback = callback;
    sm_projectDistance = distance;
  }

  static PARTICLEPROJECTCALLBACK GetProjectCallback() {
    return sm_projectCallback;
  }

  static float GetProjectDistance() {
    return sm_projectDistance;
  }

  CParticleEmitter       *CreateModelEmitter();
  CPlaneParticleEmitter  *CreateQuadEmitter();
  CSphereParticleEmitter *CreateSphereEmitter();
  CSplineParticleEmitter *CreateSplineEmitter();
  CParticleEmitter2      *DuplicateEmitter(const CParticleEmitter2 *emitter, int deep);
  void                    Flush();
  void                    UpdateEmitters(float elapsedTime, const NTempest::C3Vector &cameraPos, const NTempest::C3Vector &cameraTarg);
  void                    DeleteModelEmitter(CParticleEmitter *emitter);
  void                    DeleteEmitter2(CParticleEmitter2 *emitter);
  void                    RenderEmitters();
};

class RibbonManager {
 private:
  static RibbonManager *manager;

  TSGrowableArray<CRibbonEmitter *> emitters;
  TSGrowableArray<CRibbonEmitter *> deletedEmitters;

  static void RenderEmitter(LPVOID param1, int param2);

 public:
  ~RibbonManager();

  static RibbonManager *GetInstance();
  static void           Destroy();
  CRibbonEmitter       *CreateEmitter();
  CRibbonEmitter       *DuplicateEmitter(const CRibbonEmitter *emitter);
  void                  Flush();
  void                  UpdateEmitters(float elapsedTime, const NTempest::C3Vector &cameraPos, const NTempest::C3Vector &cameraTarg);
  void                  DeleteEmitter(CRibbonEmitter *emitter);
  void                  RenderEmitters();
};
