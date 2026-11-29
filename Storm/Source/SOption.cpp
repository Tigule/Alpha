#include <windows.h>
#include <dsound.h>
#include <storm.h>
#include <stdio.h>
#include <time.h>

static DWORD s_alloccount;
static DWORD s_freecount;

void StormOptCdThread(DWORD *threadId, LPVOID *hThread);

STORMOPTIONS g_opt;

void IncrementAllocCount() {
  ++s_alloccount;
}

void IncrementFreeCount() {
  ++s_freecount;
}

extern "C" BOOL APIENTRY StormGetOption(int optname, LPVOID optval, LPDWORD optlen) {
  VALIDATEBEGIN;
  VALIDATE(optval);
  VALIDATE(optlen);
  VALIDATEEND;
  SErrSetLastError(ERROR_INVALID_PARAMETER);
  switch (optname) {
    case 1:
      if (*optlen < sizeof(DWORD)) {
        return FALSE;
      }
      *(DWORD *)optval = g_opt.serrleaksilentwarning;
      *optlen = sizeof(DWORD);
      break;
    case 2:
      if (*optlen < sizeof(DWORD)) {
        return FALSE;
      }
      *(DWORD *)optval = g_opt.wavechunksize;
      *optlen = sizeof(DWORD);
      break;
    case 3:
      if (*optlen < sizeof(DWORD)) {
        return FALSE;
      }
      *(DWORD *)optval = g_opt.smemleaksilentwarning;
      *optlen = sizeof(DWORD);
      break;
    case 4:
      if (*optlen < sizeof(DWORD)) {
        return FALSE;
      }
      *(DWORD *)optval = g_opt.alignstreamingwavedata;
      *optlen = sizeof(DWORD);
      break;
    case 5:
      if (*optlen < sizeof(DWORD)) {
        return FALSE;
      }
      *(DWORD *)optval = g_opt.echotooutputdebugstring;
      *optlen = sizeof(DWORD);
      break;
    case 6:
      if (*optlen < 2 * sizeof(DWORD)) {
        return FALSE;
      }
      ((DWORD *)optval)[0] = s_alloccount;
      ((DWORD *)optval)[1] = s_freecount;
      *optlen = 2 * sizeof(DWORD);
      break;
    case 7:
      if (*optlen < sizeof(DWORD)) {
        return FALSE;
      }
      *(DWORD *)optval = g_opt.serrsuppresslogs;
      *optlen = sizeof(DWORD);
      break;
    case 8:
#ifdef _WIN32
      if (*optlen < 2 * sizeof(DWORD)) {
        return FALSE;
      }
      {
        DWORD  threadId;
        LPVOID hThread;

        StormOptCdThread(&threadId, &hThread);
        ((DWORD *)optval)[0] = threadId;
        ((DWORD *)optval)[1] = (DWORD)hThread;
      }
      *optlen = 2 * sizeof(DWORD);
      break;
#endif
    case 9:
      if (*optlen < sizeof(DWORD)) {
        return FALSE;
      }
      *(DWORD *)optval = g_opt.crcenabled;
      *optlen = sizeof(DWORD);
      break;
    case 10:
      if (*optlen < sizeof(DWORD)) {
        return FALSE;
      }
      *(DWORD *)optval = g_opt.orderedprintfenabled;
      *optlen = sizeof(DWORD);
      break;
    default:
      return FALSE;
  }

  SErrSetLastError(ERROR_SUCCESS);
  return TRUE;
}

extern "C" BOOL APIENTRY StormSetOption(int optname, LPVOID optval, DWORD optlen) {
  VALIDATEBEGIN;
  VALIDATE(optval);
  VALIDATEEND;
  SErrSetLastError(ERROR_INVALID_PARAMETER);
  switch (optname) {
    case 1:
      if (optlen != sizeof(DWORD)) {
        return FALSE;
      }
      g_opt.serrleaksilentwarning = *(DWORD *)optval;
      break;
    case 2:
      if (optlen != sizeof(DWORD)) {
        return FALSE;
      }
      if (!*(DWORD *)optval || ((*(DWORD *)optval - 1) ^ *(DWORD *)optval) != (*(DWORD *)optval + *(DWORD *)optval - 1)) {
        return FALSE;
      }
      g_opt.wavechunksize = *(DWORD *)optval;
      break;
    case 3:
      if (optlen != sizeof(DWORD)) {
        return FALSE;
      }
      g_opt.smemleaksilentwarning = *(DWORD *)optval;
      break;
    case 4:
      if (optlen != sizeof(DWORD)) {
        return FALSE;
      }
      g_opt.alignstreamingwavedata = *(DWORD *)optval;
      break;
    case 5:
      if (optlen != sizeof(DWORD)) {
        return FALSE;
      }
      g_opt.echotooutputdebugstring = *(DWORD *)optval;
      break;
    case 6:
      if (optlen != 2 * sizeof(DWORD)) {
        return FALSE;
      }
      s_alloccount = ((DWORD *)optval)[0];
      s_freecount = ((DWORD *)optval)[1];
      break;
    case 7:
      if (optlen != sizeof(DWORD)) {
        return FALSE;
      }
      g_opt.serrsuppresslogs = *(DWORD *)optval;
      break;
    case 8:
      return FALSE;
    case 9:
      if (optlen != sizeof(DWORD)) {
        return FALSE;
      }
      g_opt.crcenabled = *(DWORD *)optval != 0;
      break;
    case 10:
      if (optlen != sizeof(DWORD)) {
        return FALSE;
      }
      g_opt.orderedprintfenabled = *(DWORD *)optval != 0;
      break;
    default:
      return FALSE;
  }

  SErrSetLastError(ERROR_SUCCESS);
  return TRUE;
}
