#include <Base/Base.h>
#include <Frame/CSimpleTop.h>
#include <Frame/CSimpleModel.h>
#include <WowConst.h>
#include <MapDefs.h>
#include <WorldClient/World.h>
#include "Net/NetClient/NetClient.h"
#include "Object/ObjectClient/Unit_C.h"
#include "ObjectMgrClient/ObjectMgrClient.h"
#include "SoundInterface/SoundInterface.h"
#include "UIUtil/InputControl.h"
#include "WorldFrame.h"
#include "GameUI.h"
#include "DB/DBClient/DBCacheInstances.h"
#include "Object/ObjectClient/Player_C.h"
#include "Object/ObjectClient/Item_C.h"
#include <regex/regex.h>

#include <storm.h>

#include "DB/DBClient/AutoCode/ChrClassesRec.h"
#include "DB/DBClient/AutoCode/ChrRacesRec.h"
#include "DB/DBClient/AutoCode/SpellDurationRec.h"
#include "DB/DBClient/AutoCode/SpellRadiusRec.h"
#include "DB/DBClient/AutoCode/SpellRangeRec.h"
#include "DB/DBClient/AutoCode/SpellRec.h"
#include "DB/DBClient/DBCacheInstances.h"
#include "Object/ObjectClient/Unit_C.h"
#include "ObjectMgrClient/ObjectMgrClient.h"

#include <FrameScript/FrameScript.h>

static LPCSTR token = NULL;
static int    s_lastNumber = 0;

int  Spell_C_GetSpellLevel(int id, BOOL isPet);
int  Spell_C_GetManaCost(int id, BOOL isPet);
int  Spell_C_GetManaCostPerSecond(int id, BOOL isPet);
void Spell_C_GetMinMaxPoints(const SpellRec *srec, int effectIndex, int *min, int *max, UINT level, BOOL isPet);

bool QuestParserParseText(LPCSTR text, char *buf, UINT size, const WOWGUID &target, int restoreToken);

static bool QuestParserGenderConditional(char *buf, UINT size, const WOWGUID &target, const NameCache *nc) {
  CGUnit_C *unit = static_cast<CGUnit_C *>(ClntObjMgrObjectPtr(target, __FILE__, __LINE__));
  if (!unit && !nc) {
    return false;
  }

  if (unit && !unit->IsA(ID_PLAYER)) {
    nc = NULL;
  }

  while (*token && *token == ' ') {
    ++token;
  }
  if (!*token) {
    return true;
  }

  LPCSTR colon = SStrChr(token, ':');
  if (!colon) {
    return true;
  }

  LPCSTR semi = SStrChr(colon, ';');
  if (!semi) {
    return true;
  }

  UINT length;
  if (!(unit ? unit->GetSex() : nc->m_sex)) {
    length = colon - token;
  } else {
    token = colon + 1;
    while (*token == ' ') {
      ++token;
    }
    length = semi - token;
  }

  if (length) {
    UINT oldLen = SStrLen(buf);
    SStrPack(buf, token, size);
    buf[oldLen + length] = 0;
    while (buf[oldLen + --length] == ' ') {
      buf[oldLen + length] = 0;
      if (!length) {
        break;
      }
    }
  }

  token = semi + 1;

  char temp[1024];
  SStrCopy(temp, buf, sizeof(temp));
  QuestParserParseText(temp, buf, size, target, 1);

  return true;
}

static bool QuestParserReplaceText(char *buf, UINT size, const WOWGUID &target, const NameCache *nc) {
  CGUnit_C *unit = static_cast<CGUnit_C *>(ClntObjMgrObjectPtr(target, __FILE__, __LINE__));
  if (!unit && !nc) {
    return false;
  }
  if (unit && !unit->IsA(ID_PLAYER)) {
    nc = NULL;
  }

  switch (*token) {
    case 'N':
    case 'n':
      SStrPack(buf, unit ? unit->GetUnitName() : nc->m_name, size);
      break;

    case 'R':
    case 'r':
      if (!unit->IsA(ID_PLAYER)) {
        LPCSTR name = unit->GetUnitName();
        SStrPack(buf, name, size);
      } else {
        const ChrRacesRec *raceRec = g_chrRacesDB.GetRecord(unit->GetRace());
        char               race[32];
        SStrCopy(race, raceRec->m_name_lang[CURRENT_LANGUAGE], sizeof(race));
        if (*token == 'r') {
          SStrLower(race);
        }
        SStrPack(buf, race, size);
      }
      break;

    case 'C':
    case 'c': {
      UINT                 classID = unit ? unit->GetClass() : nc->m_race;
      const ChrClassesRec *classRec = g_chrClassesDB.GetRecord(classID);
      char                 classStr[32];
      SStrCopy(classStr, classRec->m_name_lang[CURRENT_LANGUAGE], sizeof(classStr));
      if (*token == 'c') {
        SStrLower(classStr);
      }
      SStrPack(buf, classStr, size);
      break;
    }

    case 'G':
    case 'g':
      if (*token) {
        ++token;
      }
      return QuestParserGenderConditional(buf, size, target, nc);

    case 'B':
    case 'b':
      SStrPack(buf, "\n", size);
      break;

    default:
      return false;
  }

  if (*token) {
    ++token;
  }
  return true;
}

bool QuestParserParseText(LPCSTR text, char *buf, UINT size, const WOWGUID &target, int restoreToken) {
  LPCSTR           oldToken;
  const NameCache *nc;
  UINT             length;
  UINT             oldLen;
  bool             error;

  FATALASSERT(text);
  FATALASSERT(buf);

  oldToken = token;
  error = false;
  nc = g_nameDBCache.GetRecord(target, 0, 0, 0);
  buf[0] = 0;
  token = SStrChr(text, '$');

  while (token && *token) {
    length = token - text;
    if (length) {
      oldLen = SStrLen(buf);
      SStrPack(buf, text, size);
      buf[oldLen + length] = 0;
    }

    ++token;
    if (!QuestParserReplaceText(buf, size, target, nc)) {
      SStrPack(buf, "$", size);
      error = true;
    }

    text = token;
    token = SStrChr(token, '$');
  }

  SStrPack(buf, text, size);
  if (restoreToken) {
    token = oldToken;
  }
  return !error;
}

static bool SpellParserGenderConditional(char *buf, UINT size) {
  CGUnit_C *player = static_cast<CGUnit_C *>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), __FILE__, __LINE__));
  if (!player) {
    return false;
  }
  while (*token && *token == ' ') {
    ++token;
  }
  if (!*token) {
    return true;
  }

  LPCSTR colon = SStrChr(token, ':');
  if (!colon) {
    return true;
  }

  LPCSTR semi = SStrChr(colon, ';');
  if (!semi) {
    return true;
  }

  UINT length;
  if (!player->GetSex()) {
    length = colon - token;
  } else {
    token = colon + 1;
    while (*token == ' ') {
      ++token;
    }
    length = semi - token;
  }

  if (length) {
    UINT oldLen = SStrLen(buf);
    SStrPack(buf, token, size);
    buf[oldLen + length] = 0;
    while (buf[oldLen + --length] == ' ') {
      buf[oldLen + length] = 0;
      if (!length) {
        break;
      }
    }
  }

  token = semi + 1;
  return true;
}

static bool SpellParserPluralConditional(char *buf, UINT size, int ordinal) {
  while (*token && *token == ' ') {
    ++token;
  }
  if (!*token) {
    return true;
  }

  LPCSTR colon = SStrChr(token, ':');
  if (!colon) {
    return true;
  }

  LPCSTR semi = SStrChr(colon, ';');
  if (!semi) {
    return true;
  }

  UINT length;
  if (!FrameScript_GetPluralIndex(ordinal)) {
    length = colon - token;
  } else {
    token = colon + 1;
    while (*token == ' ') {
      ++token;
    }
    length = semi - token;
  }

  if (length) {
    UINT oldLen = SStrLen(buf);
    SStrPack(buf, token, size);
    buf[oldLen + length] = 0;
    while (buf[oldLen + --length] == ' ') {
      buf[oldLen + length] = 0;
      if (!length) {
        break;
      }
    }
  }

  token = semi + 1;
  return true;
}

static int SpellParserReplaceText(char *buf, UINT size, const SpellRec *spell, int level, BOOL isPet) {
  if (!spell) {
    return 0;
  }

  UINT effect = 0;
  int  foundIndex = 0;
  if (token[1] >= '1' && token[1] <= '9') {
    effect = token[1] - '1';
    foundIndex = 1;
  }
  if (effect >= 3) {
    effect = 0;
  }

  switch (*token) {
    case 'G':
    case 'g':
      if (*token) {
        ++token;
      }
      return SpellParserGenderConditional(buf, size);

    case 'L':
    case 'l':
      if (*token) {
        ++token;
      }
      return SpellParserPluralConditional(buf, size, s_lastNumber);

    case 'M':
    case 'O':
    case 'S':
    case 'm':
    case 'o':
    case 's': {
      char points[32];
      int  min;
      int  max;
      Spell_C_GetMinMaxPoints(spell, effect, &min, &max, level, isPet);

      if (*token == 'o' || *token == 'O') {
        int period = spell->m_effectAuraPeriod[effect];
        if (!period) {
          period = 5000;
        }
        if (period > 0) {
          const SpellDurationRec *duration = g_spellDurationDB.GetRecord(spell->m_durationIndex);
          if (duration) {
            int milliseconds = min(duration->m_duration + level * duration->m_durationPerLevel, duration->m_maxDuration);
            if (milliseconds > 0) {
              min = min * milliseconds / period;
              max = max * milliseconds / period;
            } else {
              min = 0;
              max = 0;
            }
          }
        } else {
          min = 0;
          max = 0;
        }
      }

      s_lastNumber = abs(*token == 'M' ? max : min);
      if (*token == 'm') {
        SStrPrintf(points, sizeof(points), "%d", abs(min));
      } else if (*token == 'M') {
        SStrPrintf(points, sizeof(points), "%d", abs(max));
      } else if (min == max) {
        SStrPrintf(points, sizeof(points), "%d", abs(min));
      } else {
        SStrPrintf(points, sizeof(points), FrameScript_GetText("SPELL_POINTS_SPREAD_TEMPLATE", -1, GENDER_NOT_APPLICABLE), abs(min), abs(max));
      }
      SStrPack(buf, points, size);
      break;
    }

    case 'A':
    case 'a': {
      char                  string[32];
      int                   radius = 0;
      const SpellRadiusRec *radiusRec = g_spellRadiusDB.GetRecord(spell->m_effectRadiusIndex[effect]);
      if (radiusRec) {
        radius = (int)radiusRec->m_radius;
      }
      SStrPrintf(string, sizeof(string), "%d", radius);
      SStrPack(buf, string, size);
      break;
    }

    case 'D':
    case 'd': {
      const SpellDurationRec *duration = g_spellDurationDB.GetRecord(spell->m_durationIndex);
      if (duration) {
        char durationString[64];
        int  milliseconds = min(duration->m_duration + level * duration->m_durationPerLevel, duration->m_maxDuration);
        if (milliseconds > 0) {
          char   temp[64];
          BOOL   minutes = milliseconds >= 60000;
          LPCSTR format = FrameScript_GetText(minutes ? "SPELL_DURATION_MIN" : "SPELL_DURATION_SEC", -1, GENDER_NOT_APPLICABLE);
          SStrCopy(temp, format, sizeof(temp));
          SStrPrintf(durationString, sizeof(durationString), temp, milliseconds / (minutes ? 60000 : 1000));
        } else {
          LPCSTR format = FrameScript_GetText("SPELL_DURATION_UNTIL_CANCELLED", -1, GENDER_NOT_APPLICABLE);
          SStrCopy(durationString, format, sizeof(durationString));
        }
        SStrPack(buf, durationString, size);
      }
      break;
    }

    case 'R':
    case 'r': {
      const SpellRangeRec *range = g_spellRangeDB.GetRecord(spell->m_rangeIndex > 1 ? spell->m_rangeIndex : 1);
      if (range) {
        SStrPack(buf, range->m_displayName_lang[CURRENT_LANGUAGE], size);
      }
      break;
    }

    case 'C':
    case 'c': {
      char string[32];
      int  id = spell->m_ID;
      SStrPrintf(string, sizeof(string), "%d", Spell_C_GetManaCost(id, isPet));
      SStrPack(buf, string, size);
      break;
    }

    case 'P':
    case 'p': {
      char string[32];
      int  id = spell->m_ID;
      SStrPrintf(string, sizeof(string), "%d", Spell_C_GetManaCostPerSecond(id, isPet));
      SStrPack(buf, string, size);
      break;
    }

    case 'X':
    case 'x': {
      char string[32];
      s_lastNumber = spell->m_effectChainTargets[effect];
      SStrPrintf(string, sizeof(string), "%d", spell->m_effectChainTargets[effect]);
      SStrPack(buf, string, size);
      break;
    }

    case 'T':
    case 't': {
      char string[32];
      int  period = (spell->m_procFlags & 8) ? 5000 : spell->m_effectAuraPeriod[effect];
      SStrPrintf(string, sizeof(string), "%d", period / 1000);
      SStrPack(buf, string, size);
      break;
    }

    default:
      return 0;
  }

  if (*token) {
    ++token;
    if (foundIndex) {
      ++token;
    }
  }

  return 1;
}

BOOL SpellParserParseText(const SpellRec *spell, char *buf, UINT size, BOOL isPet) {
  FATALASSERT(spell);
  FATALASSERT(buf);
  int error = 0;
  buf[0] = 0;
  LPCSTR text = spell->m_description_lang[CURRENT_LANGUAGE];
  token = SStrChr(text, '$');
  int level = Spell_C_GetSpellLevel(spell->m_ID, isPet);
  while (token && *token) {
    UINT length = token - text;
    if (length) {
      UINT oldLen = SStrLen(buf);
      SStrPack(buf, text, size);
      buf[oldLen + length] = 0;
    }
    ++token;
    if (!SpellParserReplaceText(buf, size, spell, level, isPet)) {
      SStrPack(buf, "$", size);
      error = 1;
    }
    text = token;
    token = SStrChr(token, '$');
  }
  SStrPack(buf, text, size);
  return error == 0;
}
