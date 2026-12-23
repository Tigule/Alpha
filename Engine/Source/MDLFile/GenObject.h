#pragma once

#include "MDLTypes.h"
#include "MDLStatus.h"
#include "Parser.h"
#include "Base/MsgBuffer.h"

class CMDLStatus;
class Parser;
class TSet;
union UTokenData;

namespace MDL {
  LPCSTR       TokenText(MDLTOKEN token);
  void __cdecl WriteLine(TSGrowableArray<char> &buffer, LPCSTR format, ...);
}  // namespace MDL

void         ReadFloatKeyData(Parser &parse, float *entry, UINT elements);
BOOL         ReadObjectPtrs(MDLDATA *data, CMDLStatus *status);
const float *WriteKeyData(TSGrowableArray<char> &buffer, const float *entry, UINT elements);
const UINT  *WriteUintKeyData(TSGrowableArray<char> &buffer, const UINT *entry, UINT elements);
void         AddObjectErrors(TSet &errors);
void         ReadObjectName(Parser &parse, char *name);
BOOL         ReadObjectBody(Parser &parse, MDLTOKEN savedToken, NTempest::C3Vector *pivot, MDLGENOBJECT *object, CMDLStatus *status);
void         ReadObjectEnd(TSet &errors, MDLDATA &data, MDLGENOBJECT *object, DWORD listIndex, DWORD listMask);
void         ReadBinObjectEnd(MDLDATA &data, MDLGENOBJECT *object, DWORD listIndex, DWORD listMask);
BOOL         IExpectAnimation(Parser &parse, MDLTOKEN *savedToken, LPCSTR *tokenText);
void         WriteObjectTrailer(const MDLGENOBJECT &object, TSGrowableArray<char> &buffer);
void         WriteObjectHeader(const MDLDATA &data, const MDLGENOBJECT &object, UINT title, int writeIndex, TSGrowableArray<char> &buffer);
void         WriteOptionalVertex(UINT title, LPCSTR indent, const NTempest::C3Vector &vertex, TSGrowableArray<char> &buffer);
void         WriteOptionalFloat(UINT title, LPCSTR indent, float value, TSGrowableArray<char> &buffer);
void         WriteBounds(const CMdlBounds &bounds, LPCSTR indent, TSGrowableArray<char> &buffer);
void         SkipUnknown(CMsgBuffer &buffer, UINT &totalRead);
UINT         GetBinGenObjectSize(const MDLGENOBJECT &object);
BOOL         WriteBinGenObject(const MDLGENOBJECT &object, CMsgBuffer &buffer, CMDLStatus *status);
BOOL         ReadBinGenObject(MDLGENOBJECT &object, CMsgBuffer &buffer, CMDLStatus *status, UINT &totalRead);
void         WriteBinQuatKeyFrames(const MDLKEYTRACK<NTempest::C4Quaternion> &track, DWORD magic, CMsgBuffer &buffer);
BOOL         ReadBinQuatKeyFrames(MDLKEYTRACK<NTempest::C4Quaternion> &track, CMsgBuffer &buffer, UINT &totalRead);
UINT         GetBinQuatKeyFramesSize(const MDLKEYTRACK<NTempest::C4Quaternion> &track);

template <class T>
inline MDLTOKEN ReadFloatTrackHeader(Parser &parse, MDLKEYTRACK<T> *keyTrack, LPCSTR *tokentext, UTokenData *value) {
  for (;;) {
    MDLTOKEN token = parse.Token(tokentext, value);
    switch (token) {
      case MDLTOK_DONTINTERP:
        if (keyTrack) {
          keyTrack->type = TRACK_NO_INTERP;
        }
        break;
      case MDLTOK_LINEAR:
        if (keyTrack) {
          keyTrack->type = TRACK_LINEAR;
        }
        break;
      case MDLTOK_HERMITE:
        if (keyTrack) {
          keyTrack->type = TRACK_HERMITE;
        }
        break;
      case MDLTOK_BEZIER:
        if (keyTrack) {
          keyTrack->type = TRACK_BEZIER;
        }
        break;
      case MDLTOK_GLOBALSEQID:
        if (keyTrack) {
          keyTrack->globalSeqId = parse.ExpectInt();
        } else {
          parse.ExpectInt();
        }
        break;
      default:
        return token;
    }
    parse.Expect(',');
  }
}

template <class T>
inline void ReadObjectFloatKeyframes(Parser &parse, MDLKEYTRACK<T> *keyframes) {
  MDLTOKEN   savedtoken;
  LPCSTR     tokentext;
  UTokenData value;
  UINT       elements = sizeof(T) / sizeof(float);
  long       actual = 0;
  long       count = parse.GetOptionalInt(&savedtoken, &tokentext, 0);
  if (count > 0 && keyframes)
    keyframes->keys.ReserveSpace(count);
  parse.Expect('{', savedtoken, tokentext);
  savedtoken = ReadFloatTrackHeader(parse, keyframes, &tokentext, &value);
  int noTangents = keyframes->type <= TRACK_LINEAR;
  for (; savedtoken == MDLTOK_LONG; savedtoken = parse.Token(&tokentext, &value)) {
    MDLKEYFRAME<T> *key = keyframes->keys.New();
    key->time = value.lVal;
    parse.Expect(':');
    ReadFloatKeyData(parse, (float *)&key->value, elements);
    parse.Expect(',');
    ++actual;
    if (noTangents)
      continue;
    parse.Expect(MDLTOK_INTAN);
    ReadFloatKeyData(parse, (float *)&key->inTan, elements);
    parse.Expect(',');
    parse.Expect(MDLTOK_OUTTAN);
    ReadFloatKeyData(parse, (float *)&key->outTan, elements);
    parse.Expect(',');
  }
  parse.Expect('}', savedtoken, tokentext);
  if (count >= 0 && actual != count)
    parse.WarningCount("key frames", count, actual);
}

template <class T>
inline MDLTOKEN ReadIntTrackHeader(Parser &parse, MDLSIMPLEKEYTRACK<T> *keyTrack, LPCSTR *tokentext, UTokenData *value) {
  for (;;) {
    MDLTOKEN token = parse.Token(tokentext, value);
    switch (token) {
      case MDLTOK_DONTINTERP:
        break;
      case MDLTOK_GLOBALSEQID:
        if (keyTrack) {
          keyTrack->globalSeqId = parse.ExpectInt();
        } else {
          parse.ExpectInt();
        }
        break;
      default:
        return token;
    }
    parse.Expect(',');
  }
}

template <class T>
inline void ReadObjectIntKeyframes(Parser &parse, MDLSIMPLEKEYTRACK<T> *keyframes) {
  MDLTOKEN   savedtoken;
  LPCSTR     tokentext;
  UTokenData value;
  T         *key = NULL;
  long       actual = 0;
  long       count = parse.GetOptionalInt(&savedtoken, &tokentext, 0);
  if (count > 0 && keyframes) {
    keyframes->keys.ReserveSpace(count);
  }
  parse.Expect('{', savedtoken, tokentext);
  savedtoken = ReadIntTrackHeader(parse, keyframes, &tokentext, &value);
  while (savedtoken == MDLTOK_LONG) {
    if (keyframes) {
      key = keyframes->keys.New();
      key->time = value.lVal;
    }
    parse.Expect(':');
    key->value = parse.ExpectInt();
    parse.Expect(',');
    ++actual;
    savedtoken = parse.Token(&tokentext, &value);
  }
  parse.Expect('}', savedtoken, tokentext);
  if (count >= 0 && actual != count) {
    parse.WarningCount("key frames", count, actual);
  }
}

template <class T>
inline void WriteTrackHeader(LPCSTR indent, const MDLKEYTRACK<T> &keyframes, TSGrowableArray<char> &buffer) {
  switch (keyframes.type) {
    case TRACK_NO_INTERP:
      MDL::WriteLine(buffer, "%s\t%s,\n", indent, MDL::TokenText(MDLTOK_DONTINTERP));
      break;
    case TRACK_LINEAR:
      MDL::WriteLine(buffer, "%s\t%s,\n", indent, MDL::TokenText(MDLTOK_LINEAR));
      break;
    case TRACK_HERMITE:
      MDL::WriteLine(buffer, "%s\t%s,\n", indent, MDL::TokenText(MDLTOK_HERMITE));
      break;
    case TRACK_BEZIER:
      MDL::WriteLine(buffer, "%s\t%s,\n", indent, MDL::TokenText(MDLTOK_BEZIER));
  }
  if (keyframes.globalSeqId != (UINT)-1)
    MDL::WriteLine(buffer, "%s\t%s %d,\n", indent, MDL::TokenText(MDLTOK_GLOBALSEQID), keyframes.globalSeqId);
}

template <class T>
inline void WriteFloatKeyFrames(UINT title, LPCSTR indent, const MDLKEYTRACK<T> &keyframes, TSGrowableArray<char> &buffer) {
  UINT numKeys = keyframes.keys.Count();
  if (!numKeys)
    return;
  MDL::WriteLine(buffer, "%s%s %d {\n", indent, MDL::TokenText(title), numKeys);
  WriteTrackHeader(indent, keyframes, buffer);
  const MDLKEYFRAME<T> *key = keyframes.keys.Ptr();
  int                   noTangents = keyframes.type <= TRACK_LINEAR;
  UINT                  elements = sizeof(T) / sizeof(float);
  for (UINT i = numKeys; i; --i, ++key) {
    MDL::WriteLine(buffer, "%s\t%d: ", indent, key->time);
    const float *data = WriteKeyData(buffer, (const float *)&key->value, elements);
    if (noTangents)
      continue;
    MDL::WriteLine(buffer, "%s\t\t%s ", indent, MDL::TokenText(MDLTOK_INTAN));
    data = WriteKeyData(buffer, data, elements);
    MDL::WriteLine(buffer, "%s\t\t%s ", indent, MDL::TokenText(MDLTOK_OUTTAN));
    data = WriteKeyData(buffer, data, elements);
  }
  MDL::WriteLine(buffer, "%s}\n", indent);
}

inline void WriteStaticKeyData(UINT title, LPCSTR indent, const float *staticData, UINT elements, TSGrowableArray<char> &buffer) {
  MDL::WriteLine(buffer, "%s%s %s ", indent, MDL::TokenText(MDLTOK_STATIC), MDL::TokenText(title));
  WriteKeyData(buffer, staticData, elements);
}

template <class T>
inline void WriteKeyFramesOrStatic(UINT title, LPCSTR indent, const MDLKEYTRACK<T> &keyframes, const float *staticData, UINT elements, TSGrowableArray<char> &buffer) {
  if (keyframes.keys.Count()) {
    WriteFloatKeyFrames(title, indent, keyframes, buffer);
  } else {
    WriteStaticKeyData(title, indent, staticData, elements, buffer);
  }
}

template <class T>
inline void WriteIntTrackHeader(LPCSTR indent, const MDLSIMPLEKEYTRACK<T> &keyframes, TSGrowableArray<char> &buffer) {
  if (keyframes.globalSeqId != (UINT)-1)
    MDL::WriteLine(buffer, "%s\t%s %d,\n", indent, MDL::TokenText(MDLTOK_GLOBALSEQID), keyframes.globalSeqId);
}

inline void WriteIntKeyFrames(UINT title, LPCSTR indent, const MDLSIMPLEKEYTRACK<MDLINTKEY> &keyframes, TSGrowableArray<char> &buffer) {
  UINT numKeys = keyframes.keys.Count();
  if (!numKeys) {
    return;
  }
  MDL::WriteLine(buffer, "%s%s %u {\n", indent, MDL::TokenText(title), numKeys);
  WriteIntTrackHeader(indent, keyframes, buffer);
  const MDLINTKEY *key = keyframes.keys.Ptr();
  for (UINT i = numKeys; i; --i, ++key)
    MDL::WriteLine(buffer, "%s\t%d: %u,\n", indent, key->time, key->value);
  MDL::WriteLine(buffer, "%s}\n", indent);
}

inline void WriteStaticUintKeyData(UINT title, LPCSTR indent, const UINT *staticData, UINT elements, TSGrowableArray<char> &buffer) {
  MDL::WriteLine(buffer, "%s%s %s ", indent, MDL::TokenText(MDLTOK_STATIC), MDL::TokenText(title));
  WriteUintKeyData(buffer, staticData, elements);
}

inline void WriteKeyFramesOrStatic(UINT title, LPCSTR indent, const MDLSIMPLEKEYTRACK<MDLINTKEY> &keyframes, const UINT *staticData, UINT elements, TSGrowableArray<char> &buffer) {
  if (keyframes.keys.Count()) {
    WriteIntKeyFrames(title, indent, keyframes, buffer);
  } else {
    WriteStaticUintKeyData(title, indent, staticData, elements, buffer);
  }
}

template <class T>
inline void WriteBinFloatKeyFrames(const MDLKEYTRACK<T> &keyframes, DWORD magicParam, CMsgBuffer &buf) {
  UINT numKeys = keyframes.keys.Count();
  if (!numKeys) {
    return;
  }
  buf.AddDword(magicParam);
  buf.AddUint(numKeys);
  buf.AddUint(keyframes.type);
  buf.AddUint(keyframes.globalSeqId);
  UINT elements = sizeof(T) / sizeof(float);
  if (keyframes.type > TRACK_LINEAR) {
    elements = 3 * sizeof(T) / sizeof(float);
  }
  const MDLKEYFRAME<T> *key = keyframes.keys.Ptr();
  for (UINT i = numKeys; i; --i, ++key) {
    buf.AddInt(key->time);
    buf.AddFloatArray((const float *)&key->value, elements);
  }
}

template <class T>
inline UINT GetBinFloatKeyFramesSize(const MDLKEYTRACK<T> &keyframes) {
  if (!keyframes.keys.Count()) {
    return 0;
  }
  UINT dataSize = sizeof(T);
  if (keyframes.type > TRACK_LINEAR) {
    dataSize = 3 * sizeof(T);
  }
  return (dataSize + 4) * keyframes.keys.Count() + 16;
}

template <class T>
inline BOOL ReadBinFloatKeyFrames(MDLKEYTRACK<T> &keyframes, CMsgBuffer &buf, UINT &totalRead) {
  if (buf.Bytes() < 3 * sizeof(UINT)) {
    return FALSE;
  }
  UINT numKeys = buf.GetUint();
  totalRead += sizeof(UINT);
  if (!numKeys) {
    return FALSE;
  }
  keyframes.type = (MDLTRACKTYPE)buf.GetUint();
  totalRead += sizeof(UINT);
  keyframes.globalSeqId = buf.GetUint();
  totalRead += sizeof(UINT);
  keyframes.keys.SetCount(numKeys);
  MDLKEYFRAME<T> *key = keyframes.keys.Ptr();
  int             keySize = sizeof(int) + sizeof(T);
  UINT            elements = sizeof(T) / sizeof(float);
  if (keyframes.type > TRACK_LINEAR) {
    keySize = sizeof(int) + 3 * sizeof(T);
    elements = 3 * sizeof(T) / sizeof(float);
  }
  if ((int)(keySize * numKeys) > buf.Bytes()) {
    return FALSE;
  }
  for (UINT i = numKeys; i; --i, ++key) {
    key->time = buf.GetInt();
    totalRead += sizeof(int);
    buf.GetFloatArray((float *)&key->value, elements);
    totalRead += elements * sizeof(float);
  }
  return TRUE;
}

inline BOOL ReadBinUintKeyFrames(MDLSIMPLEKEYTRACK<MDLINTKEY> &keyframes, CMsgBuffer &buf, UINT &totalRead) {
  if (buf.Bytes() < 2 * sizeof(UINT)) {
    return FALSE;
  }
  UINT numKeys = buf.GetUint();
  totalRead += sizeof(UINT);
  if (!numKeys) {
    return FALSE;
  }
  buf.GetUint();
  totalRead += sizeof(UINT);
  keyframes.globalSeqId = buf.GetUint();
  totalRead += sizeof(UINT);
  keyframes.keys.SetCount(numKeys);
  MDLINTKEY *key = keyframes.keys.Ptr();
  if ((int)(numKeys * sizeof(MDLINTKEY)) > buf.Bytes()) {
    return FALSE;
  }
  for (UINT i = numKeys; i; --i, ++key) {
    key->time = buf.GetInt();
    totalRead += sizeof(int);
    buf.GetUintArray(&key->value, 1);
    totalRead += sizeof(UINT);
  }
  return TRUE;
}

inline UINT GetBinUintKeyFramesSize(const MDLSIMPLEKEYTRACK<MDLINTKEY> &keyframes) {
  if (!keyframes.keys.Count()) {
    return 0;
  }
  return keyframes.keys.Count() * sizeof(MDLINTKEY) + 16;
}

inline void WriteBinUintKeyFrames(const MDLSIMPLEKEYTRACK<MDLINTKEY> &keyframes, DWORD magicParam, CMsgBuffer &buf) {
  UINT numKeys = keyframes.keys.Count();
  if (!numKeys) {
    return;
  }
  buf.AddDword(magicParam);
  buf.AddUint(numKeys);
  buf.AddUint(0);
  buf.AddUint(keyframes.globalSeqId);
  const MDLINTKEY *key = keyframes.keys.Ptr();
  for (UINT i = numKeys; i; --i, ++key) {
    buf.AddInt(key->time);
    buf.AddUintArray(&key->value, 1);
  }
}

inline BOOL IReadBinUintSection(CMsgBuffer &buf, DWORD title, LPCSTR name, TSGrowableArray<UINT> *section, UINT *localBytesRead, CMDLStatus *status) {
  DWORD found = buf.GetDword();
  *localBytesRead += 4;
  if (found != title) {
    status->Add(STATUS_ERROR, "Invalid %s section.\n", name);
    return FALSE;
  }
  UINT count = buf.GetUint();
  *localBytesRead += 4;
  if (!count) {
    return TRUE;
  }
  section->SetCount(count);
  buf.GetUintArray(section->Ptr(), count);
  *localBytesRead += count * section->SizeOfElement();
  return TRUE;
}

inline BOOL IReadBinUintSection(CMsgBuffer &buf, DWORD title, LPCSTR name, TSGrowableArray<WORD> *section, UINT *localBytesRead, CMDLStatus *status) {
  DWORD found = buf.GetDword();
  *localBytesRead += 4;
  if (found != title) {
    status->Add(STATUS_ERROR, "Invalid %s section.\n", name);
    return FALSE;
  }
  UINT count = buf.GetUint();
  *localBytesRead += 4;
  if (!count) {
    return TRUE;
  }
  section->SetCount(count);
  buf.GetWordArray(section->Ptr(), count);
  *localBytesRead += count * section->SizeOfElement();
  return TRUE;
}

inline BOOL IReadBinUintSection(CMsgBuffer &buf, DWORD title, LPCSTR name, TSGrowableArray<BYTE> *section, UINT *localBytesRead, CMDLStatus *status) {
  DWORD found = buf.GetDword();
  *localBytesRead += 4;
  if (found != title) {
    status->Add(STATUS_ERROR, "Invalid %s section.\n", name);
    return FALSE;
  }
  UINT count = buf.GetUint();
  *localBytesRead += 4;
  if (!count) {
    return TRUE;
  }
  section->SetCount(count);
  buf.GetData(section->Ptr(), count);
  *localBytesRead += count;
  return TRUE;
}
