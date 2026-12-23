#ifndef ENGINE_SOURCE_MDLFILE_TSET_H
#define ENGINE_SOURCE_MDLFILE_TSET_H

#include <Base/Base.h>
#include "Parser.h"

class CMDLStatus;

class TSet {
 public:
  TSet() : count(0) {
  }

  void Add(MDLTOKEN token, int needed, BOOL allowDuplicates);
  BOOL Check(MDLTOKEN token);
  int  Found(MDLTOKEN token);
  BOOL NotFound(MDLTOKEN token);
  void Complete(CMDLStatus *status);

 private:
  struct {
    MDLTOKEN token;
    int      needed;
    int      dupsOk;
    int      seen;
  } set[64];

  int count;
};

#endif
