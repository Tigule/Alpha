#include "MDLTypes.h"
#include "GenObject.h"
#include "MDLStatus.h"
#include "Parser.h"
#include "TSet.h"
#include "Base/MsgBuffer.h"

#include <storm.h>
#include <stpl.h>

namespace MDL {
  LPCSTR       TokenText(MDLTOKEN token);
  void __cdecl WriteLine(TSGrowableArray<char> &buffer, LPCSTR format, ...);
}  // namespace MDL

static void IAddParticleEmitterErrors(TSet &errors) {
  AddObjectErrors(errors);
  errors.Add(MDLTOK_EMISSION_RATE, 1, 0);
  errors.Add(MDLTOK_GRAVITY, 1, 0);
  errors.Add(MDLTOK_LATITUDE, 1, 0);
  errors.Add(MDLTOK_LONGITUDE, 1, 0);
  errors.Add(MDLTOK_VISIBILITY, 0, 0);
  errors.Add(MDLTOK_PARTICLE, 1, 0);
}

static void IAddParticleErrors(TSet &errors) {
  errors.Add(MDLTOK_LIFESPAN, 1, 0);
  errors.Add(MDLTOK_INIT_VELOCITY, 1, 0);
  errors.Add(MDLTOK_PATH, 1, 0);
}

static void IReadParticleKeyFrames(Parser &parse, MDLTOKEN savedtoken, LPCSTR tokenText, MDLPARTICLE *options) {
  switch (savedtoken) {
    case MDLTOK_LIFESPAN:
      ReadObjectFloatKeyframes(parse, &options->life);
      break;
    case MDLTOK_INIT_VELOCITY:
      ReadObjectFloatKeyframes(parse, &options->speed);
      break;
    case MDLTOK_PATH:
      SStrCopy(options->path, parse.ExpectString(), 260);
      parse.Expect(',');
      break;
    default:
      parse.FatalUnexpected(tokenText);
      parse.Expect(',');
      break;
  }
}

static void IReadParticleStaticData(Parser &parse, MDLTOKEN savedtoken, LPCSTR tokenText, MDLPARTICLE *options) {
  switch (savedtoken) {
    case MDLTOK_LIFESPAN:
      ReadFloatKeyData(parse, &options->staticLife, 1);
      break;
    case MDLTOK_INIT_VELOCITY:
      ReadFloatKeyData(parse, &options->staticSpeed, 1);
      break;
    default:
      parse.FatalUnexpected(tokenText);
      break;
  }
  parse.Expect(',');
}

static void IReadParticleOptions(Parser &parse, MDLPARTICLE *options) {
  TSet errors;
  IAddParticleErrors(errors);
  parse.Expect('{');
  LPCSTR   tokentext;
  MDLTOKEN savedtoken = parse.Token(&tokentext, 0);
  while (savedtoken != '}' && savedtoken) {
    int expectAnimation = IExpectAnimation(parse, &savedtoken, &tokentext);
    if (!errors.Check(savedtoken)) {
      parse.FatalDuplicate(tokentext);
    }
    if (expectAnimation) {
      IReadParticleKeyFrames(parse, savedtoken, tokentext, options);
    } else {
      IReadParticleStaticData(parse, savedtoken, tokentext, options);
    }
    savedtoken = parse.Token(&tokentext, 0);
  }
  parse.Expect('}', savedtoken, tokentext);
}

static void IReadParticleEmitterKeyFrames(Parser &parse, MDLTOKEN savedtoken, LPCSTR tokentext, MDLPARTICLEEMITTER *emitter) {
  switch (savedtoken) {
    case MDLTOK_EMISSION_RATE:
      ReadObjectFloatKeyframes(parse, &emitter->emissionRate);
      break;
    case MDLTOK_GRAVITY:
      ReadObjectFloatKeyframes(parse, &emitter->gravity);
      break;
    case MDLTOK_LATITUDE:
      ReadObjectFloatKeyframes(parse, &emitter->latitude);
      break;
    case MDLTOK_LONGITUDE:
      ReadObjectFloatKeyframes(parse, &emitter->longitude);
      break;
    case MDLTOK_VISIBILITY:
      ReadObjectFloatKeyframes(parse, &emitter->visibilityKeys);
      break;
    case MDLTOK_PARTICLE:
      IReadParticleOptions(parse, &emitter->particle);
      break;
    default:
      parse.FatalUnexpected(tokentext);
      break;
  }
}

static void IReadParticleEmitterStaticData(Parser &parse, MDLTOKEN savedtoken, LPCSTR tokenText, MDLPARTICLEEMITTER *emitter) {
  switch (savedtoken) {
    case MDLTOK_EMISSION_RATE:
      ReadFloatKeyData(parse, &emitter->staticEmissionRate, 1);
      break;
    case MDLTOK_GRAVITY:
      ReadFloatKeyData(parse, &emitter->staticGravity, 1);
      break;
    case MDLTOK_LATITUDE:
      ReadFloatKeyData(parse, &emitter->staticLatitude, 1);
      break;
    case MDLTOK_LONGITUDE:
      ReadFloatKeyData(parse, &emitter->staticLongitude, 1);
      break;
    default:
      parse.FatalUnexpected(tokenText);
      break;
  }
  parse.Expect(',');
}

static BOOL IReadParticleEmitterFlags(Parser &parse, MDLTOKEN savedtoken, MDLPARTICLEEMITTER *emitter) {
  switch (savedtoken) {
    case MDLTOK_EMITTER_USES_MDL:
      emitter->flags |= 0x8000;
      parse.Expect(',');
      return TRUE;
    case MDLTOK_EMITTER_USES_TGA:
      emitter->flags |= 0x10000;
      parse.Expect(',');
      return TRUE;
    default:
      return FALSE;
  }
}

static void IReadParticleEmitter(Parser &parse, TSet &errors, MDLPARTICLEEMITTER *emitter, CMDLStatus *status) {
  parse.Expect('{');
  LPCSTR   tokentext;
  MDLTOKEN savedtoken = parse.Token(&tokentext, 0);
  while (savedtoken != '}' && savedtoken) {
    int expectAnimation = IExpectAnimation(parse, &savedtoken, &tokentext);
    if (!errors.Check(savedtoken)) {
      parse.FatalDuplicate(tokentext);
    }
    if (!ReadObjectBody(parse, savedtoken, 0, emitter, status) && !IReadParticleEmitterFlags(parse, savedtoken, emitter)) {
      if (expectAnimation) {
        IReadParticleEmitterKeyFrames(parse, savedtoken, tokentext, emitter);
      } else {
        IReadParticleEmitterStaticData(parse, savedtoken, tokentext, emitter);
      }
    }
    savedtoken = parse.Token(&tokentext, 0);
  }
  parse.Expect('}', savedtoken, tokentext);
}

namespace MDL {

  BOOL ReadParticleEmitter(Parser &parse, MDLDATA &data, CMDLStatus *status) {
    TSet                errors;
    MDLPARTICLEEMITTER *emitter = data.particleEmitters.New();
    IAddParticleEmitterErrors(errors);
    ReadObjectName(parse, emitter->name);
    IReadParticleEmitter(parse, errors, emitter, status);
    ReadObjectEnd(errors, data, emitter, data.particleEmitters.Count() - 1, 0x50000000);
    errors.Complete(status);
    return !parse.FoundError();
  }

}  // namespace MDL

static void IWriteParticleOptions(const MDLPARTICLE &options, TSGrowableArray<char> &buffer) {
  MDL::WriteLine(buffer, "\t%s {\n", MDL::TokenText(MDLTOK_PARTICLE));
  WriteKeyFramesOrStatic(MDLTOK_LIFESPAN, "\t\t", options.life, &options.staticLife, 1, buffer);
  WriteKeyFramesOrStatic(MDLTOK_INIT_VELOCITY, "\t\t", options.speed, &options.staticSpeed, 1, buffer);
  if (SStrLen(options.path)) {
    MDL::WriteLine(buffer, "\t\t%s \"%s\",\n", MDL::TokenText(MDLTOK_PATH), (LPCSTR)options.path);
  }
  MDL::WriteLine(buffer, "\t}\n");
}

static void IWritePEFlags(const MDLPARTICLEEMITTER &emitter, TSGrowableArray<char> &buffer) {
  if (emitter.flags & 0x10000) {
    MDL::WriteLine(buffer, "\t%s,\n", MDL::TokenText(MDLTOK_EMITTER_USES_TGA));
  } else {
    MDL::WriteLine(buffer, "\t%s,\n", MDL::TokenText(MDLTOK_EMITTER_USES_MDL));
  }
}

static void IWriteParticleEmitter(const MDLDATA &data, const MDLPARTICLEEMITTER &emitter, int needObjIds, TSGrowableArray<char> &buffer) {
  WriteObjectHeader(data, emitter, MDLTOK_PARTICLEEMITTER, needObjIds, buffer);
  IWritePEFlags(emitter, buffer);
  WriteKeyFramesOrStatic(MDLTOK_EMISSION_RATE, "\t", emitter.emissionRate, &emitter.staticEmissionRate, 1, buffer);
  WriteKeyFramesOrStatic(MDLTOK_GRAVITY, "\t", emitter.gravity, &emitter.staticGravity, 1, buffer);
  WriteKeyFramesOrStatic(MDLTOK_LONGITUDE, "\t", emitter.longitude, &emitter.staticLongitude, 1, buffer);
  WriteKeyFramesOrStatic(MDLTOK_LATITUDE, "\t", emitter.latitude, &emitter.staticLatitude, 1, buffer);
  WriteFloatKeyFrames(MDLTOK_VISIBILITY, "\t", emitter.visibilityKeys, buffer);
  IWriteParticleOptions(emitter.particle, buffer);
  WriteObjectTrailer(emitter, buffer);
}

namespace MDL {

  BOOL WriteParticleEmitters(const MDLDATA &data, TSGrowableArray<char> &buffer, CMDLStatus *) {
    if (data.model.animationFile[0]) {
      return TRUE;
    }
    UINT numEmitters = data.particleEmitters.Count();
    int needObjIds = numEmitters != data.objects.Count();
    const MDLPARTICLEEMITTER *pEmit = data.particleEmitters.Ptr();
    for (UINT i = numEmitters; i; --i, ++pEmit) {
      IWriteParticleEmitter(data, *pEmit, needObjIds, buffer);
    }
    return TRUE;
  }

}  // namespace MDL

static UINT GetBinParticleEmitterSize(const MDLPARTICLEEMITTER &section) {
  UINT size = GetBinGenObjectSize(section) + 288;
  size += GetBinFloatKeyFramesSize(section.emissionRate);
  size += GetBinFloatKeyFramesSize(section.gravity);
  size += GetBinFloatKeyFramesSize(section.longitude);
  size += GetBinFloatKeyFramesSize(section.latitude);
  size += GetBinFloatKeyFramesSize(section.particle.life);
  size += GetBinFloatKeyFramesSize(section.particle.speed);
  size += GetBinFloatKeyFramesSize(section.visibilityKeys);
  return size;
}

static void IWriteBinParticleEmitter(const MDLPARTICLEEMITTER &section, CMsgBuffer &buf, CMDLStatus *status) {
  buf.AddUint(GetBinParticleEmitterSize(section));
  WriteBinGenObject(section, buf, status);
  buf.AddFloat(section.staticEmissionRate);
  buf.AddFloat(section.staticGravity);
  buf.AddFloat(section.staticLongitude);
  buf.AddFloat(section.staticLatitude);
  buf.AddTcharArray(section.particle.path, 260, 1);
  buf.AddFloat(section.particle.staticLife);
  buf.AddFloat(section.particle.staticSpeed);
  WriteBinFloatKeyFrames(section.emissionRate, 'EEPK', buf);
  WriteBinFloatKeyFrames(section.gravity, 'GEPK', buf);
  WriteBinFloatKeyFrames(section.longitude, 'NLPK', buf);
  WriteBinFloatKeyFrames(section.latitude, 'TLPK', buf);
  WriteBinFloatKeyFrames(section.particle.life, 'LEPK', buf);
  WriteBinFloatKeyFrames(section.particle.speed, 'SEPK', buf);
  WriteBinFloatKeyFrames(section.visibilityKeys, 'SIVK', buf);
}

static BOOL ReadBinParticleEmitter(CMsgBuffer &buf, MDLPARTICLEEMITTER *pEmit, CMDLStatus *status, UINT &totalRead) {
  UINT sectionLength = buf.GetUint();
  UINT localBytesRead = 4;
  if (!ReadBinGenObject(*pEmit, buf, status, localBytesRead)) {
    status->Add(STATUS_ERROR, "Error reading gen object portion of particle emitter.\n");
    return FALSE;
  }
  pEmit->staticEmissionRate = buf.GetFloat();
  localBytesRead += 4;
  pEmit->staticGravity = buf.GetFloat();
  localBytesRead += 4;
  pEmit->staticLongitude = buf.GetFloat();
  localBytesRead += 4;
  pEmit->staticLatitude = buf.GetFloat();
  localBytesRead += 4;
  buf.GetTcharArray(pEmit->particle.path, 260);
  localBytesRead += 260;
  pEmit->particle.staticLife = buf.GetFloat();
  localBytesRead += 4;
  pEmit->particle.staticSpeed = buf.GetFloat();
  localBytesRead += 4;
  while (localBytesRead < sectionLength) {
    DWORD tag = buf.GetDword();
    localBytesRead += 4;
    switch (tag) {
      case 'EEPK':
        if (!ReadBinFloatKeyFrames(pEmit->emissionRate, buf, localBytesRead)) {
          status->Add(STATUS_ERROR, "Error reading emission rate portion of particle emitter.\n");
          return FALSE;
        }
        break;
      case 'GEPK':
        if (!ReadBinFloatKeyFrames(pEmit->gravity, buf, localBytesRead)) {
          status->Add(STATUS_ERROR, "Error reading gravity portion of particle emitter.\n");
          return FALSE;
        }
        break;
      case 'NLPK':
        if (!ReadBinFloatKeyFrames(pEmit->longitude, buf, localBytesRead)) {
          status->Add(STATUS_ERROR, "Error reading longitude portion of particle emitter.\n");
          return FALSE;
        }
        break;
      case 'TLPK':
        if (!ReadBinFloatKeyFrames(pEmit->latitude, buf, localBytesRead)) {
          status->Add(STATUS_ERROR, "Error reading latitude portion of particle emitter.\n");
          return FALSE;
        }
        break;
      case 'LEPK':
        if (!ReadBinFloatKeyFrames(pEmit->particle.life, buf, localBytesRead)) {
          status->Add(STATUS_ERROR, "Error reading particle life portion of particle emitter.\n");
          return FALSE;
        }
        break;
      case 'SEPK':
        if (!ReadBinFloatKeyFrames(pEmit->particle.speed, buf, localBytesRead)) {
          status->Add(STATUS_ERROR, "Error reading particle speed portion of particle emitter.\n");
          return FALSE;
        }
        break;
      case 'SIVK':
        if (!ReadBinFloatKeyFrames(pEmit->visibilityKeys, buf, localBytesRead)) {
          status->Add(STATUS_ERROR, "Error reading visibility keys portion of particle emitter.\n");
          return FALSE;
        }
        break;
      default:
        SkipUnknown(buf, localBytesRead);
        break;
    }
    if (localBytesRead > sectionLength) {
      status->FatalOverran("ParticleEmitters", -1);
      return FALSE;
    }
  }
  totalRead += localBytesRead;
  return TRUE;
}

namespace MDL {

  BOOL WriteBinParticleEmitters(const MDLDATA &data, CMsgBuffer &buf, CMDLStatus *status) {
    if (data.model.animationFile[0]) {
      return TRUE;
    }
    if (!data.particleEmitters.Count()) {
      return TRUE;
    }
    buf.AddDword('MERP');
    UINT numEmitters = data.particleEmitters.Count();
    UINT totalSize = 4;
    UINT i;
    for (i = 0; i < numEmitters; ++i) {
      totalSize += GetBinParticleEmitterSize(data.particleEmitters[i]);
    }
    buf.AddUint(totalSize);
    buf.AddUint(numEmitters);
    for (i = 0; i < numEmitters; ++i) {
      IWriteBinParticleEmitter(data.particleEmitters[i], buf, status);
    }
    return TRUE;
  }

  BOOL ReadBinParticleEmitters(CMsgBuffer &buf, UINT length, MDLDATA &data, CMDLStatus *status) {
    UINT totalRead = 4;
    UINT numEmitters = buf.GetUint();
    data.particleEmitters.SetCount(0);
    data.particleEmitters.ReserveSpace(numEmitters);
    while (totalRead < length) {
      MDLPARTICLEEMITTER *emitter = data.particleEmitters.New();
      if (!emitter) {
        status->FatalFlunked("ParticleEmitter", -1);
        return FALSE;
      }
      if (!ReadBinParticleEmitter(buf, emitter, status, totalRead)) {
        status->Add(STATUS_ERROR, "Error reading particle emitter.\n");
        return FALSE;
      }
      if (totalRead > length) {
        status->FatalOverran("ParticleEmitter Section", -1);
        return FALSE;
      }
      ReadBinObjectEnd(data, emitter, data.particleEmitters.Count() - 1, 0x50000000);
    }
    return TRUE;
  }

}  // namespace MDL
