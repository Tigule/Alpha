#include <Base/Base.h>

#include "MDLFile/MDLTypes.h"
#include "AnimInternal.h"

typedef BYTE uint8;

BYTE *MDLFileBinarySeek(BYTE *fileData, UINT fileBytes, DWORD sectionTag);

static UINT SetTransformationFlags(CAnimObj *currobj) {
  UINT flags = 0;
  if (currobj->translation.TotalKeys()) {
    flags |= 1;
  }
  if (currobj->rotation.TotalKeys()) {
    flags |= 4;
  }
  if (currobj->scale.TotalKeys()) {
    flags |= 2;
  }
  return flags;
}

static void ValidateInheritanceFlags(CAnimData *animptr, CAnimObj *currobj, UINT parentFlags) {
  ASSERT(animptr);
  ASSERT(currobj);

  if (!(parentFlags & 1)) {
    currobj->flags &= ~1;
  }
  if (!(parentFlags & 4)) {
    currobj->flags &= ~4;
  }
  if (!(parentFlags & 2)) {
    currobj->flags &= ~2;
  }

  if (currobj->flags & 1) {
    parentFlags &= ~1;
  }
  if (currobj->flags & 4) {
    parentFlags &= ~4;
  }
  if (currobj->flags & 2) {
    parentFlags &= ~2;
  }
  parentFlags |= SetTransformationFlags(currobj);

  CAnimObj **child = currobj->childarray.Ptr();
  for (UINT i = currobj->childarray.Count(); i; --i, ++child) {
    ValidateInheritanceFlags(animptr, *child, parentFlags);
  }
}

static void ResolveStatusPtrs(CAnim *unique, CAnimData *shared) {
  UINT numObjects = shared->obj.Count();
  for (UINT i = 0; i < numObjects; ++i) {
    ASSERT(shared->obj[i]);
    switch (shared->obj[i]->type) {
      case OBJ_TYPE_HELPER:
        unique->status[i] = &unique->baseStatus[shared->obj[i]->splitIndex];
        break;
      case OBJ_TYPE_LIGHT:
        unique->status[i] = &unique->lightStatus[shared->obj[i]->splitIndex];
        break;
      case OBJ_TYPE_MODEL:
        unique->status[i] = &unique->modelStatus[shared->obj[i]->splitIndex];
        break;
      case OBJ_TYPE_EMITTER2:
        unique->status[i] = &unique->emitter2Status[shared->obj[i]->splitIndex];
        break;
      case OBJ_TYPE_RIBBON:
        unique->status[i] = &unique->ribbonStatus[shared->obj[i]->splitIndex];
        break;
      case OBJ_TYPE_EVENT:
        unique->status[i] = &unique->eventStatus[shared->obj[i]->splitIndex];
        break;
      case OBJ_TYPE_BONE:
        unique->status[i] = &unique->boneStatus[shared->obj[i]->splitIndex];
        break;
      default:
        ASSERT(0);
        break;
    }
  }
}

CAnimObj *AnimObjectCreateHelper(CAnimData *shared) {
  ASSERT(shared);
  UINT      index = shared->baseObjs.Count();
  CAnimObj *newobj = shared->baseObjs.New();
  ASSERT(newobj);
  newobj->splitIndex = index;
  return newobj;
}

CAnimLightObj *AnimObjectCreateLight(CAnimData *shared) {
  ASSERT(shared);
  UINT           index = shared->lightObjs.Count();
  CAnimLightObj *newobj = shared->lightObjs.New();
  ASSERT(newobj);
  newobj->splitIndex = index;
  return newobj;
}

CAnimModelObj *AnimObjectCreateAttachment(CAnimData *shared) {
  ASSERT(shared);
  UINT           index = shared->modelObjs.Count();
  CAnimModelObj *newobj = shared->modelObjs.New();
  ASSERT(newobj);
  newobj->splitIndex = index;
  return newobj;
}

CAnimBoneObj *AnimObjectCreateBone(CAnimData *shared) {
  ASSERT(shared);
  UINT          index = shared->boneObjs.Count();
  CAnimBoneObj *newobj = shared->boneObjs.New();
  ASSERT(newobj);
  newobj->splitIndex = index;
  return newobj;
}

CAnimEmitter2Obj *AnimObjectCreateEmitter2(CAnimData *shared) {
  ASSERT(shared);
  UINT              index = shared->emitter2Objs.Count();
  CAnimEmitter2Obj *newobj = shared->emitter2Objs.New();
  ASSERT(newobj);
  newobj->splitIndex = index;
  return newobj;
}

CAnimRibbonObj *AnimObjectCreateRibbon(CAnimData *shared) {
  ASSERT(shared);
  UINT            index = shared->ribbonObjs.Count();
  CAnimRibbonObj *newobj = shared->ribbonObjs.New();
  ASSERT(newobj);
  newobj->splitIndex = index;
  return newobj;
}

CAnimEventObj *AnimObjectCreateEvent(CAnimData *shared) {
  ASSERT(shared);
  UINT           index = shared->eventObjs.Count();
  CAnimEventObj *newobj = shared->eventObjs.New();
  ASSERT(newobj);
  newobj->splitIndex = index;
  return newobj;
}

void AnimObjectSetIndex(CAnimData *shared, CAnimObj *objptr, UINT index) {
  ASSERT(shared);
  ASSERT(objptr);
  if (index >= shared->obj.Count()) {
    FATALERROR(("Object \"%s\" has an ID (%d) that exceeds the number of objects (%d)\n", objptr->name, index, shared->obj.Count()));
  }
  if (shared->obj[index]) {
    FATALERROR(("Object \"%s\" has a duplicate object ID %d\n", objptr->name, index));
  }
  objptr->animObjId = index;
  shared->obj[index] = objptr;
}

CAnimObj *GetNodeByIndex(CAnimData *shared, UINT nodeIndex) {
  ASSERT(shared);
  ASSERT(nodeIndex < shared->obj.Count());
  return shared->obj[nodeIndex];
}

BOOL AnimObjectSetParent(CAnimData *shared, CAnimObj *objptr, UINT parentIndex) {
  ASSERT(shared);
  ASSERT(objptr);
  if (parentIndex == (UINT)-1) {
    *shared->headarray.New() = objptr;
    return TRUE;
  }

  CAnimObj *parent = GetNodeByIndex(shared, parentIndex);
  if (!parent) {
    return FALSE;
  }
  parent->childarray.New(objptr);
  return TRUE;
}

static KEYTYPE GetTrackType(UINT mdlTrackType, MDLTRACKTYPE forceType) {
  ASSERT(mdlTrackType < NUM_TRACK_TYPES);
  if (forceType != NUM_TRACK_TYPES) {
    switch (forceType) {
      case TRACK_NO_INTERP:
        mdlTrackType = TRACK_NO_INTERP;
        break;
      case TRACK_LINEAR:
        if (mdlTrackType > TRACK_LINEAR) {
          mdlTrackType = TRACK_LINEAR;
        }
        break;
    }
  }

  switch (mdlTrackType) {
    case TRACK_NO_INTERP:
      return KEYTYPE_NOINTERP;
    case TRACK_LINEAR:
      return KEYTYPE_LINEAR;
    case TRACK_BEZIER:
      return KEYTYPE_BEZIER;
    case TRACK_HERMITE:
    default:
      return KEYTYPE_HERMITE;
  }
}

template <class T, class U>
inline BYTE *AddKeyFramesType(BYTE *fileData, UINT fileBytes, DWORD tag, CAnimData *shared, CKeyFrameTrack<T, U> *interp, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(interp);

  if (fileBytes < 8 || *(DWORD *)fileData != tag) {
    return fileData;
  }

  fileData += sizeof(DWORD);
  UINT numKeys = *(UINT *)fileData;
  fileData += sizeof(UINT);
  ASSERT(numKeys > 0);

  KEYTYPE trackType = GetTrackType(*(UINT *)fileData, forceType);
  fileData += sizeof(UINT);
  interp->SetGlobalSequenceId(*(UINT *)fileData);
  fileData += sizeof(UINT);

  int timeAdjustment = interp->SequenceNeverChanges() ? *(int *)fileData : 0;
  interp->SetTrackType(trackType);
  interp->SetNumKeys(numKeys);

  if (trackType >= KEYTYPE_HERMITE) {
    for (UINT i = 0; i < numKeys; ++i) {
      int keyTime = *(int *)fileData;
      fileData += sizeof(int);
      const T *values = (const T *)fileData;
      interp->AddKey(keyTime - timeAdjustment, values[0], values[1], values[2]);
      fileData += 3 * sizeof(T);
    }
  } else {
    for (UINT i = 0; i < numKeys; ++i) {
      int keyTime = *(int *)fileData;
      fileData += sizeof(int);
      const T *value = (const T *)fileData;
      interp->AddKey(keyTime - timeAdjustment, value[0]);
      fileData += sizeof(T);
    }
  }

  interp->SetSequenceIndices(shared->seq);
  return fileData;
}

template <class T>
inline BYTE *AddKeyFramesBin(BYTE *fileData, UINT fileBytes, DWORD tag, CAnimData *shared, CKeyFrameTrack<T, T> *interp, MDLTRACKTYPE forceType) {
  return AddKeyFramesType(fileData, fileBytes, tag, shared, interp, forceType);
}

template <class T, class U>
inline void AddKeyFrames(CAnimData *shared, const MDLKEYTRACK<U> &keyTrack, CKeyFrameTrack<T, U> *interp, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(interp);

  UINT numKeys = keyTrack.keys.Count();
  if (numKeys == 0) {
    return;
  }

  const MDLKEYFRAME<U> *key = keyTrack.keys.Ptr();
  interp->SetGlobalSequenceId(keyTrack.globalSeqId);
  int     timeAdjustment = interp->SequenceNeverChanges() ? key[0].time : 0;
  KEYTYPE trackType = GetTrackType(keyTrack.type, forceType);
  interp->SetTrackType(trackType);
  interp->SetNumKeys(numKeys);

  if (trackType >= KEYTYPE_HERMITE)
    for (; numKeys != 0; --numKeys, ++key)
      interp->AddKey(key->time - timeAdjustment, key->value, key->inTan, key->outTan);
  else
    for (; numKeys != 0; --numKeys, ++key)
      interp->AddKey(key->time - timeAdjustment, key->value);

  interp->SetSequenceIndices(shared->seq);
}

template <class T>
inline BYTE *AddNoInterpKeyFrames(BYTE *fileData, UINT fileBytes, DWORD tag, CAnimData *shared, CKeyFrameTrack<T, T> *interp) {
  ASSERT(shared);
  ASSERT(interp);

  if (fileBytes < 8 || *(DWORD *)fileData != tag) {
    return fileData;
  }

  fileData += sizeof(DWORD);
  UINT numKeys = *(UINT *)fileData;
  fileData += sizeof(UINT);
  ASSERT(numKeys > 0);

  fileData += sizeof(UINT);
  interp->SetGlobalSequenceId(*(UINT *)fileData);
  fileData += sizeof(UINT);

  int timeAdjustment = interp->SequenceNeverChanges() ? *(int *)fileData : 0;
  interp->SetTrackType(KEYTYPE_NOINTERP);
  interp->SetNumKeys(numKeys);

  for (UINT i = 0; i < numKeys; ++i) {
    int keyTime = *(int *)fileData;
    fileData += sizeof(int);
    interp->AddKey(keyTime - timeAdjustment, *(const T *)fileData);
    fileData += sizeof(T);
  }

  interp->SetSequenceIndices(shared->seq);
  return fileData;
}

template <class T, class K>
inline void AddNoInterpKeyFrames(CAnimData *shared, const MDLSIMPLEKEYTRACK<K> &keyTrack, CKeyFrameTrack<T, T> *interp) {
  ASSERT(shared);
  ASSERT(interp);

  if (keyTrack.keys.Count() && shared->seq.Count()) {
    const K *key = keyTrack.keys.Ptr();
    interp->SetGlobalSequenceId(keyTrack.globalSeqId);
    int timeAdjustment = interp->SequenceNeverChanges() ? key->time : 0;
    interp->SetTrackType(KEYTYPE_NOINTERP);
    interp->SetNumKeys(keyTrack.keys.Count());

    for (UINT i = keyTrack.keys.Count(); i; --i, ++key) {
      interp->AddKey(key->time - timeAdjustment, key->value);
    }

    interp->SetSequenceIndices(shared->seq);
  }
}

void AnimObjectSetEventTrack(CAnimData *shared, CAnimEventObj *objptr, const MDLSIMPLEKEYTRACK<MDLEVENTKEY> &keyTrack) {
  ASSERT(shared);
  ASSERT(objptr);
  if (keyTrack.keys.Count() && shared->seq.Count()) {
    const MDLEVENTKEY *keys = keyTrack.keys.Ptr();
    objptr->events.SetGlobalSequenceId(keyTrack.globalSeqId);
    int                timeAdjustment = objptr->events.SequenceNeverChanges() ? keys->time : 0;
    objptr->events.SetNumKeys(keyTrack.keys.Count(), sizeof(CKeyFrame));
    for (UINT i = keyTrack.keys.Count(); i; --i, ++keys) {
      objptr->events.AddKey(keys->time - timeAdjustment);
    }
    objptr->events.SetSequenceIndices(shared->seq);
  }
}

BYTE *AnimObjectSetEventTrack(BYTE *data, UINT bytesLeft, CAnimData *shared, CAnimEventObj *objptr) {
  ASSERT(shared);
  ASSERT(objptr);
  if (bytesLeft < 4 || *(DWORD *)data != 'TVEK') {
    return data;
  }

  BYTE *dataDone = data + bytesLeft;
  data += sizeof(DWORD);
  UINT numKeys = *(UINT *)data;
  data += sizeof(UINT);
  objptr->events.SetGlobalSequenceId(*(UINT *)data);
  data += sizeof(UINT);
  int timeAdjustment = objptr->events.SequenceNeverChanges() ? *(int *)data : 0;
  objptr->events.SetNumKeys(numKeys, sizeof(CKeyFrame));
  for (UINT i = 0; i < numKeys; ++i) {
    objptr->events.AddKey(*(int *)data - timeAdjustment);
    data += sizeof(int);
  }
  objptr->events.SetSequenceIndices(shared->seq);
  ASSERT(dataDone >= data);
  return data;
}

void AnimObjectSetTranslation(CAnimData *shared, CAnimObj *objptr, const MDLKEYTRACK<NTempest::C3Vector> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(objptr);
  AddKeyFrames(shared, keyTrack, &objptr->translation, forceType);
}

BYTE *AnimObjectSetTranslation(BYTE *fileData, UINT fileBytes, CAnimData *shared, CAnimObj *objptr, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(objptr);
  fileData = AddKeyFramesBin(fileData, fileBytes, 'RTGK', shared, &objptr->translation, forceType);
  return fileData;
}

void AnimObjectSetRotation(CAnimData *shared, CAnimObj *objptr, const MDLKEYTRACK<NTempest::C4Quaternion> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(objptr);
  AddKeyFrames(shared, keyTrack, &objptr->rotation, forceType);
}

BYTE *AnimObjectSetRotation(BYTE *fileData, UINT fileBytes, CAnimData *shared, CAnimObj *objptr, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(objptr);
  fileData = AddKeyFramesType(fileData, fileBytes, 'TRGK', shared, &objptr->rotation, forceType);
  return fileData;
}

void AnimObjectSetScaling(CAnimData *shared, CAnimObj *objptr, const MDLKEYTRACK<NTempest::C3Vector> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(objptr);
  AddKeyFrames(shared, keyTrack, &objptr->scale, forceType);
}

BYTE *AnimObjectSetScaling(BYTE *fileData, UINT fileBytes, CAnimData *shared, CAnimObj *objptr, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(objptr);
  fileData = AddKeyFramesBin(fileData, fileBytes, 'CSGK', shared, &objptr->scale, forceType);
  return fileData;
}

void AnimObjectSetAttenuation(
    CAnimData                *shared,
    CAnimLightObj            *objptr,
    const MDLKEYTRACK<float> &startTrack,
    const MDLKEYTRACK<float> &endTrack,
    MDLTRACKTYPE              forceType
) {
  ASSERT(shared);
  ASSERT(objptr);
  AddKeyFrames(shared, startTrack, &objptr->attenstart, forceType);
  AddKeyFrames(shared, endTrack, &objptr->attenend, forceType);
}

BYTE *AnimObjectSetAttenuation(BYTE *fileData, UINT fileBytes, CAnimData *shared, CAnimLightObj *objptr, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(objptr);
  BYTE *data = AddKeyFramesBin(fileData, fileBytes, 'SALK', shared, &objptr->attenstart, forceType);
  return AddKeyFramesBin(data, fileBytes - (data - fileData), 'EALK', shared, &objptr->attenend, forceType);
}

void AnimObjectSetColor(CAnimData *shared, CAnimLightObj *objptr, const MDLKEYTRACK<C3Color> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(objptr);
  AddKeyFrames(shared, keyTrack, &objptr->color, forceType);
}

BYTE *AnimObjectSetColor(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimLightObj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'CALK', shared, &objptr->color, forceType);
  return data;
}

void AnimObjectSetIntensity(CAnimData *shared, CAnimLightObj *objptr, const MDLKEYTRACK<float> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(objptr);
  AddKeyFrames(shared, keyTrack, &objptr->intensity, forceType);
}

BYTE *AnimObjectSetIntensity(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimLightObj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'IALK', shared, &objptr->intensity, forceType);
  return data;
}

void AnimObjectSetAmbColor(CAnimData *shared, CAnimLightObj *objptr, const MDLKEYTRACK<C3Color> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(objptr);
  AddKeyFrames(shared, keyTrack, &objptr->ambColor, forceType);
}

BYTE *AnimObjectSetAmbColor(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimLightObj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'CBLK', shared, &objptr->ambColor, forceType);
  return data;
}

void AnimObjectSetAmbIntensity(CAnimData *shared, CAnimLightObj *objptr, const MDLKEYTRACK<float> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(objptr);
  AddKeyFrames(shared, keyTrack, &objptr->ambIntensity, forceType);
}

BYTE *AnimObjectSetAmbIntensity(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimLightObj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'IBLK', shared, &objptr->ambIntensity, forceType);
  return data;
}

void AnimObjectSetVisibilityTrack(CAnimData *shared, CAnimVisibleObj *objptr, const MDLKEYTRACK<float> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(objptr);
  AddKeyFrames(shared, keyTrack, &objptr->visibility, forceType);
}

BYTE *AnimObjectSetVisibilityTrack(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimVisibleObj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'SIVK', shared, &objptr->visibility, forceType);
  return data;
}

void AnimObjectSetParticleEmissionRate2(CAnimData *shared, CAnimEmitter2Obj *currobj, const MDLKEYTRACK<float> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(currobj);
  AddKeyFrames(shared, keyTrack, &currobj->emissionRate, forceType);
}

BYTE *AnimObjectSetParticleEmissionRate2(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimEmitter2Obj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'E2PK', shared, &objptr->emissionRate, forceType);
  return data;
}

void AnimObjectSetParticleGravity2(CAnimData *shared, CAnimEmitter2Obj *currobj, const MDLKEYTRACK<float> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(currobj);
  AddKeyFrames(shared, keyTrack, &currobj->gravity, forceType);
}

BYTE *AnimObjectSetParticleGravity2(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimEmitter2Obj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'G2PK', shared, &objptr->gravity, forceType);
  return data;
}

void AnimObjectSetParticleVariation2(CAnimData *shared, CAnimEmitter2Obj *currobj, const MDLKEYTRACK<float> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(currobj);
  AddKeyFrames(shared, keyTrack, &currobj->variation, forceType);
}

BYTE *AnimObjectSetParticleVariation2(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimEmitter2Obj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'R2PK', shared, &objptr->variation, forceType);
  return data;
}

void AnimObjectSetEmitterLongitude2(CAnimData *shared, CAnimEmitter2Obj *currobj, const MDLKEYTRACK<float> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(currobj);
  AddKeyFrames(shared, keyTrack, &currobj->longitude, forceType);
}

BYTE *AnimObjectSetEmitterLongitude2(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimEmitter2Obj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'NLPK', shared, &objptr->longitude, forceType);
  return data;
}

void AnimObjectSetEmitterLatitude2(CAnimData *shared, CAnimEmitter2Obj *currobj, const MDLKEYTRACK<float> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(currobj);
  AddKeyFrames(shared, keyTrack, &currobj->latitude, forceType);
}

BYTE *AnimObjectSetEmitterLatitude2(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimEmitter2Obj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'L2PK', shared, &objptr->latitude, forceType);
  return data;
}

void AnimObjectSetParticleSpeed2(CAnimData *shared, CAnimEmitter2Obj *currobj, const MDLKEYTRACK<float> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(currobj);
  AddKeyFrames(shared, keyTrack, &currobj->particleSpeed, forceType);
}

BYTE *AnimObjectSetParticleSpeed2(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimEmitter2Obj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'S2PK', shared, &objptr->particleSpeed, forceType);
  return data;
}

void AnimObjectSetParticleLength2(CAnimData *shared, CAnimEmitter2Obj *currobj, const MDLKEYTRACK<float> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(currobj);
  AddKeyFrames(shared, keyTrack, &currobj->length, forceType);
}

BYTE *AnimObjectSetParticleLength2(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimEmitter2Obj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'N2PK', shared, &objptr->length, forceType);
  return data;
}

void AnimObjectSetParticleWidth2(CAnimData *shared, CAnimEmitter2Obj *currobj, const MDLKEYTRACK<float> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(currobj);
  AddKeyFrames(shared, keyTrack, &currobj->width, forceType);
}

BYTE *AnimObjectSetParticleWidth2(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimEmitter2Obj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'W2PK', shared, &objptr->width, forceType);
  return data;
}

void AnimObjectSetParticleZsource2(CAnimData *shared, CAnimEmitter2Obj *currobj, const MDLKEYTRACK<float> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(currobj);
  AddKeyFrames(shared, keyTrack, &currobj->zsource, forceType);
}

BYTE *AnimObjectSetParticleZsource2(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimEmitter2Obj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'Z2PK', shared, &objptr->zsource, forceType);
  return data;
}

void AnimObjectSetParticleLifeSpan2(CAnimData *shared, CAnimEmitter2Obj *currobj, const MDLKEYTRACK<float> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(currobj);
  AddKeyFrames(shared, keyTrack, &currobj->lifeSpan, forceType);
}

BYTE *AnimObjectSetParticleLifeSpan2(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimEmitter2Obj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'FILK', shared, &objptr->lifeSpan, forceType);
  return data;
}

void AnimObjectSetRibbonHeightAbove(CAnimData *shared, CAnimRibbonObj *currobj, const MDLKEYTRACK<float> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(currobj);
  AddKeyFrames(shared, keyTrack, &currobj->heightAbove, forceType);
}

BYTE *AnimObjectSetRibbonHeightAbove(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimRibbonObj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'AHRK', shared, &objptr->heightAbove, forceType);
  return data;
}

void AnimObjectSetRibbonHeightBelow(CAnimData *shared, CAnimRibbonObj *currobj, const MDLKEYTRACK<float> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(currobj);
  AddKeyFrames(shared, keyTrack, &currobj->heightBelow, forceType);
}

BYTE *AnimObjectSetRibbonHeightBelow(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimRibbonObj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'BHRK', shared, &objptr->heightBelow, forceType);
  return data;
}

void AnimObjectSetRibbonSlot(CAnimData *shared, CAnimRibbonObj *currobj, const MDLSIMPLEKEYTRACK<MDLINTKEY> &keyTrack) {
  ASSERT(shared);
  ASSERT(currobj);
  AddNoInterpKeyFrames(shared, keyTrack, &currobj->slot);
}

BYTE *AnimObjectSetRibbonSlot(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimRibbonObj *objptr) {
  data = AddNoInterpKeyFrames(data, fileBytes, 'XTRK', shared, &objptr->slot);
  return data;
}

void AnimObjectSetRibbonColor(CAnimData *shared, CAnimRibbonObj *currobj, const MDLKEYTRACK<C3Color> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(currobj);
  AddKeyFrames(shared, keyTrack, &currobj->color, forceType);
}

BYTE *AnimObjectSetRibbonColor(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimRibbonObj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'OCRK', shared, &objptr->color, forceType);
  return data;
}

void AnimObjectSetRibbonAlpha(CAnimData *shared, CAnimRibbonObj *currobj, const MDLKEYTRACK<float> &keyTrack, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  ASSERT(currobj);
  AddKeyFrames(shared, keyTrack, &currobj->alpha, forceType);
}

BYTE *AnimObjectSetRibbonAlpha(BYTE *data, UINT fileBytes, CAnimData *shared, CAnimRibbonObj *objptr, MDLTRACKTYPE forceType) {
  data = AddKeyFramesBin(data, fileBytes, 'LARK', shared, &objptr->alpha, forceType);
  return data;
}

CAnim *AnimCreate(UINT objectCounts[], UINT numGeosets, UINT numCameras, UINT numMaterialLayers) {
  CAnimData *shared = NEWHANDLE(HANIMDATA, CAnimData);
  if (!shared) {
    return NULL;
  }

  shared->baseObjs.ReserveSpace(objectCounts[0]);
  shared->boneObjs.ReserveSpace(objectCounts[3]);
  shared->lightObjs.ReserveSpace(objectCounts[1]);
  shared->modelObjs.ReserveSpace(objectCounts[2]);
  shared->emitter2Objs.ReserveSpace(objectCounts[4]);
  shared->ribbonObjs.ReserveSpace(objectCounts[5]);
  shared->eventObjs.ReserveSpace(objectCounts[6]);

  UINT numObjects = 0;
  UINT *count = objectCounts;
  for (UINT type = 7; type; --type) {
    numObjects += *count++;
  }
  shared->obj.SetCount(numObjects);
  shared->obj.Zero();
  shared->geo.ReserveSpace(numGeosets);
  shared->geoIdToGeoAnimId.ReserveSpace(numGeosets);
  shared->cameraObjs.ReserveSpace(numCameras);
  shared->layers.ReserveSpace(numMaterialLayers);
  shared->objectOrder.SetCount(numObjects);
  for (UINT index = 0; index < numObjects; ++index) {
    shared->objectOrder[index] = index;
  }

  CAnim *unique = NEWHANDLE(HANIM, CAnim)(0);
  if (!unique) {
    delete shared;
    return NULL;
  }

  unique->baseStatus.SetCount(objectCounts[0]);
  unique->boneStatus.SetCount(objectCounts[3]);
  unique->lightStatus.SetCount(objectCounts[1]);
  unique->modelStatus.SetCount(objectCounts[2]);
  unique->emitter2Status.SetCount(objectCounts[4]);
  unique->ribbonStatus.SetCount(objectCounts[5]);
  unique->eventStatus.SetCount(objectCounts[6]);
  unique->status.SetCount(numObjects);
  unique->geosetStatus.SetCount(numGeosets);
  unique->cameraStatus.SetCount(numCameras);
  unique->layerStatus.SetCount(numMaterialLayers);
  unique->hdata = CREATEHANDLE(HANIMDATA, shared);
  return unique;
}

HANIM AnimDuplicate(HANIM oldanim, UINT flags) {
  CAnim *oldUnique = (CAnim *)oldanim;
  VALIDATE2(oldUnique, return FALSE);

  CAnim *unique = NEWHANDLE(HANIM, CAnim)(0);
  if (!unique) {
    return NULL;
  }

  CAnimData *shared = (CAnimData *)oldUnique->hdata;
  *unique = *oldUnique;
  ResolveStatusPtrs(unique, shared);
  unique->hdata = CREATEHANDLE(HANIMDATA, shared);
  HANIM duplicate = CREATEHANDLE(HANIM, unique);
  AnimResetAnimationStatus(duplicate, flags & 1);
  return duplicate;
}

void AnimInit(CAnim *unique, CAnimData *shared) {
  ASSERT(unique);
  ASSERT(shared);
  ResolveStatusPtrs(unique, shared);

  CAnimObj **head = shared->headarray.Ptr();
  for (UINT i = shared->headarray.Count(); i; --i, ++head) {
    ValidateInheritanceFlags(shared, *head, 0);
  }
  if (!shared->Animates()) {
    shared->flags |= 4;
  }
  if (shared->Moves()) {
    shared->flags |= 2;
  }
  for (UINT geoset = 0; geoset < shared->geo.Count(); ++geoset) {
    if (shared->geo[geoset].visibility.TotalKeys()) {
      shared->flags |= 8;
    }
  }
  shared->flags |= 1;
}

void AnimAddMaterialLayer(CAnimData *shared, const MDLTEXLAYER &layerData, UINT layerId, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  if (layerData.alphaKeys.keys.Count() || layerData.flipKeys.keys.Count()) {
    CAnimMaterialLayer *layer = shared->layers.New();
    layer->layerId = layerId;
    AddKeyFrames(shared, layerData.alphaKeys, &layer->visibility, forceType);
    AddNoInterpKeyFrames(shared, layerData.flipKeys, &layer->flip);
  }
}

void AnimAddMaterialLayers(BYTE *fileData, UINT fileBytes, CAnim *unique, CAnimData *shared, MDLTRACKTYPE forceType) {
  BYTE *data = MDLFileBinarySeek(fileData, fileBytes, 'SLTM');
  if (!data) {
    return;
  }

  UINT sectionBytes = *(UINT *)data;
  data += sizeof(UINT);
  BYTE *dataDone = data + sectionBytes;
  UINT  numMaterials = *(UINT *)data;
  data += sizeof(UINT);
  UINT numLayers = *(UINT *)data;
  data += sizeof(UINT);

  unique->layerStatus.SetCount(numLayers);
  shared->layers.ReserveSpace(numLayers);

  UINT layerId = 0;
  for (UINT i = 0; i < numMaterials; ++i) {
    BYTE *materialDone = data + *(UINT *)data;
    data += 2 * sizeof(UINT);
    UINT numLayers = *(UINT *)data;
    data += sizeof(UINT);
    ASSERT(numLayers);

    for (UINT j = 0; j < numLayers; ++j) {
      BYTE *layerDone = data + *(UINT *)data;
      data += 28;
      if (data != layerDone) {
        CAnimMaterialLayer *layer = shared->layers.New();
        layer->layerId = layerId;
        data = AddKeyFramesBin(data, fileBytes - (data - fileData), 'ATMK', shared, &layer->visibility, forceType);
        data = AddNoInterpKeyFrames(data, fileBytes - (data - fileData), 'FTMK', shared, &layer->flip);
        ASSERT(data == layerDone);
      }
      ++layerId;
    }
    ASSERT(data == materialDone);
  }
  ASSERT(data == dataDone);
}

void AnimAddGeosets(BYTE *fileData, UINT fileBytes, CAnimData *shared, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  BYTE *data = MDLFileBinarySeek(fileData, fileBytes, 'AOEG');
  if (!data) {
    return;
  }

  UINT  numGeosets = 0;
  BYTE *geosets = MDLFileBinarySeek(fileData, fileBytes, 'SOEG');
  if (geosets) {
    numGeosets = *(UINT *)(geosets + sizeof(UINT));
  }

  UINT sectionBytes = *(UINT *)data;
  data += sizeof(UINT);
  BYTE *dataDone = data + sectionBytes;
  UINT  numGeosetAnims = *(UINT *)data;
  data += sizeof(UINT);

  shared->geo.SetCount(numGeosetAnims);
  shared->geoIdToGeoAnimId.SetCount(numGeosets);
  memset(shared->geoIdToGeoAnimId.Ptr(), 0xFF, shared->geoIdToGeoAnimId.Count() * sizeof(UINT));

  for (UINT i = 0; i < numGeosetAnims; ++i) {
    BYTE *geosetDone = data + *(UINT *)data;
    data += sizeof(UINT);
    UINT geosetId = *(UINT *)data;
    data += sizeof(UINT);
    shared->geoIdToGeoAnimId[geosetId] = i;
    shared->geo[i].sgGeosetId = geosetId;
    data += 20;

    data = AddKeyFramesBin(data, fileBytes - (data - fileData), 'OAGK', shared, &shared->geo[i].visibility, forceType);
    data = AddKeyFramesBin(data, fileBytes - (data - fileData), 'CAGK', shared, &shared->geo[i].color, forceType);
    ASSERT(geosetDone == data);
  }
  ASSERT(dataDone == data);
}

void AnimAddGeoset(CAnimData *shared, const MDLGEOSETANIMSECTION &geodata, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  UINT         geoAnimId = shared->geo.Count();
  CAnimGeoset &geo = *shared->geo.New();
  UINT         oldCount = shared->geoIdToGeoAnimId.Count();
  shared->geoIdToGeoAnimId.GrowToFit(geodata.geosetId, 0);
  if (oldCount < geodata.geosetId) {
    memset(&shared->geoIdToGeoAnimId[oldCount], 0xFF, (geodata.geosetId - oldCount) * sizeof(UINT));
  }
  shared->geoIdToGeoAnimId[geodata.geosetId] = geoAnimId;
  geo.sgGeosetId = geodata.geosetId;
  AddKeyFrames(shared, geodata.alphaKeys, &geo.visibility, forceType);
  AddKeyFrames(shared, geodata.colorKeys, &geo.color, forceType);
}

void AnimAddCameras(BYTE *fileData, UINT fileBytes, CAnimData *shared, MDLTRACKTYPE forceType) {
  BYTE *data = MDLFileBinarySeek(fileData, fileBytes, 'SMAC');
  if (!data) {
    return;
  }

  UINT sectionBytes = *(UINT *)data;
  data += sizeof(UINT);
  BYTE *dataDone = data + sectionBytes;
  UINT  numCameras = *(UINT *)data;
  data += sizeof(UINT);
  shared->cameraObjs.SetCount(numCameras);

  for (UINT i = 0; i < numCameras; ++i) {
    data += sizeof(UINT);
    SStrCopy(shared->cameraObjs[i].name, (LPCSTR)data, sizeof(shared->cameraObjs[i].name));
    data += sizeof(shared->cameraObjs[i].name);
    shared->cameraObjs[i].pivot = *(NTempest::C3Vector *)data;
    data += sizeof(NTempest::C3Vector) + 12;
    shared->cameraObjs[i].targetPivot = *(NTempest::C3Vector *)data;
    data += sizeof(NTempest::C3Vector);

    data = AddKeyFramesBin(data, fileBytes - (data - fileData), 'RTCK', shared, &shared->cameraObjs[i].translation, forceType);
    data = AddKeyFramesBin(data, fileBytes - (data - fileData), 'LRCK', shared, &shared->cameraObjs[i].roll, forceType);
    data = AddKeyFramesBin(data, fileBytes - (data - fileData), 'RTTK', shared, &shared->cameraObjs[i].targetTranslation, forceType);
    data = AddKeyFramesBin(data, fileBytes - (data - fileData), 'SIVK', shared, &shared->cameraObjs[i].visibility, forceType);
  }
  ASSERT(data == dataDone);
}

void AnimAddCamera(CAnimData *shared, const MDLCAMERASECTION &cameraData, MDLTRACKTYPE forceType) {
  ASSERT(shared);
  CAnimCameraObj *camera = shared->cameraObjs.New();
  AddKeyFrames(shared, cameraData.transkeys, &camera->translation, forceType);
  AddKeyFrames(shared, cameraData.rollkeys, &camera->roll, forceType);
  camera->pivot = cameraData.pivot;
  AddKeyFrames(shared, cameraData.target.transkeys, &camera->targetTranslation, forceType);
  camera->targetPivot = cameraData.target.pivot;
  AnimObjectSetVisibilityTrack(shared, camera, cameraData.visibilityKeys, forceType);
}

void AnimAddSequences(BYTE *fileData, UINT fileBytes, CAnim *unique, CAnimData *shared) {
  UINT  numSequences = 0;
  BYTE *seqDataDone = NULL;
  BYTE *data = MDLFileBinarySeek(fileData, fileBytes, 'SQES');
  if (data) {
    UINT sectionBytes = *(UINT *)data;
    data += sizeof(UINT);
    seqDataDone = data + sectionBytes;
    numSequences = *(UINT *)data;
    ASSERT(numSequences);
    data += sizeof(UINT);
  }

  shared->seq.SetCount(numSequences);
  for (UINT i = 0; i < numSequences; ++i) {
    SStrCopy(shared->seq[i].name, (LPCSTR)data, 80);
    data += 80;
    shared->seq[i].time.l = *(int *)data;
    data += sizeof(int);
    shared->seq[i].time.h = *(int *)data;
    data += sizeof(int);
    shared->seq[i].moveSpeed = *(float *)data;
    data += sizeof(float);
    shared->seq[i].flags = *(UINT *)data;
    data += sizeof(UINT);
    shared->seq[i].bounds.radius = *(float *)data;
    data += sizeof(float);
    shared->seq[i].bounds.extent.b = *(NTempest::C3Vector *)data;
    data += sizeof(NTempest::C3Vector);
    shared->seq[i].bounds.extent.t = *(NTempest::C3Vector *)data;
    data += sizeof(NTempest::C3Vector);
    shared->seq[i].randPickChance = NTempest::CMath::fint_n(*(float *)data * 32767.0f);
    data += sizeof(float);
    shared->seq[i].replay.l = *(int *)data;
    data += sizeof(int);
    shared->seq[i].replay.h = *(int *)data;
    data += sizeof(int);
    UINT blendTime = *(UINT *)data;
    data += sizeof(UINT);
    if (blendTime) {
      shared->seq[i].blendTime = blendTime;
    }
  }
  ASSERT(seqDataDone == data);

  unique->seq.SetCount(numSequences);

  UINT numGlobalSeqs = 0;
  seqDataDone = NULL;
  if (!data) {
    data = fileData;
  }
  data = MDLFileBinarySeek(data, fileBytes - (data - fileData), 'SBLG');
  if (data) {
    UINT sectionBytes = *(UINT *)data;
    data += sizeof(UINT);
    numGlobalSeqs = sectionBytes / sizeof(MDLGLOBALSEQSECTION);
    seqDataDone = data + sectionBytes;
    ASSERT((numGlobalSeqs * sizeof(MDLGLOBALSEQSECTION)) == sectionBytes);
  }

  unique->seqLastTime = IAnimGetCurrTimeMs();
  unique->globalSeqElapsed.SetCount(numGlobalSeqs);
  unique->globalSeqElapsed.Zero();
  shared->globalSeqLength.SetCount(numGlobalSeqs);
  memcpy(shared->globalSeqLength.Ptr(), data, numGlobalSeqs * sizeof(uint));
  ASSERT((data + numGlobalSeqs * sizeof(uint)) == seqDataDone);
}

void AnimAddSequences(
    CAnim                                      *unique,
    CAnimData                                  *shared,
    const TSGrowableArray<MDLSEQUENCESSECTION> &sequences,
    const TSGrowableArray<MDLGLOBALSEQSECTION> &globalSeqs
) {
  ASSERT(unique);
  ASSERT(shared);
  ASSERT(sequences.Count() <= uint8(0xff));
  ASSERT(globalSeqs.Count() <= uint8(0xff));

  UINT numSequences = sequences.Count();
  shared->seq.SetCount(numSequences);
  UINT i;
  for (i = 0; i < numSequences; ++i) {
    SStrCopy(shared->seq[i].name, sequences[i].name, 80);
    shared->seq[i].time = sequences[i].time;
    shared->seq[i].moveSpeed = sequences[i].movespeed;
    shared->seq[i].flags = sequences[i].flags;
    shared->seq[i].randPickChance = NTempest::CMath::fint_n(sequences[i].frequency * 32767.0f);
    shared->seq[i].replay = sequences[i].replay;
    shared->seq[i].bounds = sequences[i].bounds;
    shared->seq[i].blendTime = sequences[i].blendTime;
  }

  unique->seq.SetCount(numSequences);
  UINT numGlobalSeqs = globalSeqs.Count();
  unique->seqLastTime = IAnimGetCurrTimeMs();
  unique->globalSeqElapsed.SetCount(numGlobalSeqs);
  unique->globalSeqElapsed.Zero();
  shared->globalSeqLength.SetCount(numGlobalSeqs);
  for (i = 0; i < numGlobalSeqs; ++i)
    shared->globalSeqLength[i] = globalSeqs[i].length;
}

void AnimAddTextureAnims(BYTE *fileData, UINT fileBytes, CAnim *unique, CAnimData *shared, MDLTRACKTYPE forceType) {
  ASSERT(unique);
  ASSERT(shared);
  BYTE *data = MDLFileBinarySeek(fileData, fileBytes, 'NAXT');
  if (!data) {
    return;
  }

  UINT sectionBytes = *(UINT *)data;
  data += sizeof(UINT);
  BYTE *dataDone = data + sectionBytes;
  UINT  numTexAnims = *(UINT *)data;
  data += sizeof(UINT);
  shared->tex.SetCount(numTexAnims);

  for (UINT i = 0; i < numTexAnims; ++i) {
    BYTE *animDone = data + *(UINT *)data;
    data += sizeof(UINT);
    data = AddKeyFramesBin(data, fileBytes - (data - fileData), 'TATK', shared, &shared->tex[i].translation, forceType);
    data = AddKeyFramesType(data, fileBytes - (data - fileData), 'RATK', shared, &shared->tex[i].rotation, forceType);
    data = AddKeyFramesBin(data, fileBytes - (data - fileData), 'SATK', shared, &shared->tex[i].scale, forceType);
    ASSERT(animDone == data);
  }
  ASSERT(dataDone == data);

  unique->textureStatus.SetCount(numTexAnims);
}

void AnimAddTextureAnim(CAnim *unique, CAnimData *shared, const TSGrowableArray<MDLTEXANIMSECTION> &textureAnims, MDLTRACKTYPE forceType) {
  ASSERT(unique);
  ASSERT(shared);

  shared->tex.SetCount(textureAnims.Count());
  CAnimTransform          *texAnim = shared->tex.Ptr();
  const MDLTEXANIMSECTION *textureAnim = textureAnims.Ptr();
  for (UINT i = textureAnims.Count(); i; --i, ++texAnim, ++textureAnim) {
    AddKeyFrames(shared, textureAnim->transkeys, &texAnim->translation, forceType);
    AddKeyFrames(shared, textureAnim->rotkeys, &texAnim->rotation, forceType);
    AddKeyFrames(shared, textureAnim->scalekeys, &texAnim->scale, forceType);
  }

  unique->textureStatus.SetCount(textureAnims.Count());
}

