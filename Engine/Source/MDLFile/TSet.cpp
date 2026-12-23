#include "TSet.h"
#include "MDLStatus.h"

#include <storm.h>

void TSet::Add(MDLTOKEN token, int needed, BOOL allowDuplicates) {
  FATALASSERT(count != 64);
  set[count].token = token;
  set[count].needed = needed;
  set[count].dupsOk = allowDuplicates;
  set[count++].seen = 0;
}

BOOL TSet::Check(MDLTOKEN token) {
  for (int i = 0; i < count; ++i) {
    if (set[i].token == token) {
      if (set[i].seen && !set[i].dupsOk) {
        return FALSE;
      }
      set[i].seen = 1;
      break;
    }
  }
  return TRUE;
}

int TSet::Found(MDLTOKEN token) {
  for (int i = 0; i < count; ++i) {
    if (set[i].token == token) {
      return set[i].seen;
    }
  }
  FATALERROR(("TSet::Found: found unregistered token 0x%x", token));
  return 1;
}

BOOL TSet::NotFound(MDLTOKEN token) {
  for (int i = 0; i < count; ++i) {
    if (set[i].token == token) {
      return !set[i].seen;
    }
  }
  FATALERROR(("TSet::NotFound: found unregistered token 0x%x", token));
  return TRUE;
}

void TSet::Complete(CMDLStatus *status) {
  VALIDATE2VOID(status);
  for (int i = 0; i < count; ++i) {
    if (set[i].needed && !set[i].seen) {
      status->FatalNotFound(set[i].token, -1);
    }
  }
}
