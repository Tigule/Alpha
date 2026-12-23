#include "MDLTypes.h"
#include "MDLStatus.h"
#include "Parser.h"
#include "TSet.h"
#include "Base/MsgBuffer.h"

#include <storm.h>
#include <stpl.h>

namespace MDL {
  LPCSTR       TokenText(MDLTOKEN token);
  void __cdecl WriteLine(TSGrowableArray<char> &buffer, LPCSTR format, ...);

  BOOL ReadVersion(Parser &parse, MDLDATA &data, CMDLStatus *status) {
    TSet errors;
    errors.Add(MDLTOK_FORMATVERSION, 1, 0);
    parse.Expect('{');

    LPCSTR   tokentext;
    MDLTOKEN token = parse.Token(&tokentext, 0);
    while (token != '}' && token) {
      if (!errors.Check(token)) {
        parse.FatalDuplicate(tokentext);
      }
      if (token == MDLTOK_FORMATVERSION) {
        data.version = parse.ExpectInt();
      } else {
        parse.FatalUnexpected(tokentext);
      }
      parse.Expect(',');
      token = parse.Token(&tokentext, 0);
    }
    parse.Expect('}', token, tokentext);
    errors.Complete(status);

    if (errors.Found(MDLTOK_FORMATVERSION) && data.version > 0x514) {
      status->Add(STATUS_FATAL, "Error: File version (%u) is newer than newest version (%u) supported by app\n", data.version, 0x514);
      return FALSE;
    }
    return !parse.FoundError();
  }

  BOOL WriteVersion(const MDLDATA &, TSGrowableArray<char> &buffer, CMDLStatus *) {
    WriteLine(buffer, "%s {\n", TokenText(MDLTOK_VERSION));
    WriteLine(buffer, "\t%s %d,\n", TokenText(MDLTOK_FORMATVERSION), 0x514);
    WriteLine(buffer, "}\n");
    return TRUE;
  }

  BOOL ReadBinVersion(CMsgBuffer &buf, UINT len, MDLDATA &data, CMDLStatus *status) {
    VALIDATE2(status != 0, return FALSE);
    if (len != 4) {
      status->Add(STATUS_ERROR, "Invalid VERX section detected in model.\n");
      return FALSE;
    }
    data.version = buf.GetUint();
    return TRUE;
  }

  BOOL WriteBinVersion(const MDLDATA &data, CMsgBuffer &buffer, CMDLStatus *) {
    buffer.AddDword('SREV');
    buffer.AddUint(4);
    buffer.AddUint(data.version);
    return TRUE;
  }
}  // namespace MDL
