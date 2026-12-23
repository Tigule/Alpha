#include <windows.h>
#include <dsound.h>
#include <storm.h>
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define PRINTF_DEFAULT_LIMIT 0x100000

enum ArgumentSize {
  e_intSized = 0,
  e_pointerSized = 1,
  e_longLongSized = 2,
  e_doubleSized = 3,
  e_takesNoSpace = 4
};

struct SpecifierRange {
  LPCSTR begin;
  int    length;
  int    argument;
};

union ArgumentType {
  int      asInt;
  LPVOID   asPointer;
  LONGLONG asLongLong;
  double   asDouble;
};

static BOOL ParseFormatSpecifier(LPCSTR *specifierPtr, ArgumentSize *size, int *orderingPtr) {
  LPCSTR specifier = *specifierPtr;
  int    currentNumber = 0;
  BOOL   hasArgument;
  *size = e_intSized;

  for (;;) {
    char ch = *specifier++;
    if (isdigit(ch)) {
      currentNumber = currentNumber * 10 + ch - '0';
      continue;
    }
    if (ch == '$') {
      *orderingPtr = currentNumber ? currentNumber - 1 : 0;
      continue;
    }

    currentNumber = 0;
    switch (ch) {
      case 'C':
      case 'D':
      case 'U':
      case 'X':
      case 'c':
      case 'd':
      case 'i':
      case 'u':
      case 'x':
        hasArgument = TRUE;
        break;
      case 'P':
      case 'S':
      case 'p':
      case 's':
        hasArgument = TRUE;
        *size = e_pointerSized;
        break;
      case 'E':
      case 'F':
      case 'G':
      case 'e':
      case 'f':
      case 'g':
        hasArgument = TRUE;
        *size = e_doubleSized;
        break;
      case '%':
      case '\0':
        hasArgument = FALSE;
        *size = e_takesNoSpace;
        break;
      case 'l':
        if (*specifier == 'l') {
          specifier++;
          *size = e_longLongSized;
        }
        continue;
      case 'I':
        if (specifier[0] == '6' && specifier[1] == '4') {
          specifier += 2;
          *size = e_longLongSized;
        }
        continue;
      default:
        continue;
    }

    *specifierPtr = specifier;
    return hasArgument;
  }
}

static void RemoveOrderingFromFormatSpecifier(char *specifier) {
  char *dollarSign;
  char *firstDigit;

  dollarSign = strchr(specifier, '$');
  if (!dollarSign) {
    return;
  }

  firstDigit = dollarSign;
  while (isdigit(firstDigit[-1])) {
    firstDigit--;
  }

  memmove(firstDigit, dollarSign + 1, strlen(dollarSign));
}

static void FixUpLongLongFormatSpecifier(char *specifier) {
#ifdef _WIN32
  specifier = strstr(specifier, "ll");
  if (specifier) {
    memmove(specifier + 3, specifier + 2, strlen(specifier) - 1);
    memcpy(specifier, "I64", 3);
  }
#else
  specifier = strstr(specifier, "I64");
  if (specifier) {
    memcpy(specifier, "ll", 2);
    memmove(specifier + 2, specifier + 3, strlen(specifier + 3) + 1);
  }
#endif
}

int __cdecl vsnoprintf(char *out, int outSize, LPCSTR format, va_list argumentList) {
  LPCSTR         end = out + outSize - 1;
  ArgumentSize   argumentSizeList[256] = {e_intSized};
  ArgumentType   orderedArgumentList[256] = {0};
  SpecifierRange specifierRange[256] = {0};
  LPCSTR const   start = out;
  int            argumentIndex = 0;
  int            argumentCount = 0;
  LPCSTR         formatAt = format;
  int            specifierCount = 0;
  ArgumentSize   argumentSize;
  char           individualFormatSpecifier[256];

  for (;;) {
    char ch = *formatAt++;
    if (ch == '%') {
      LPCSTR begin = formatAt - 1;
      int    hasArgument = ParseFormatSpecifier(&formatAt, &argumentSize, &argumentIndex);
      specifierRange[specifierCount].begin = begin;
      specifierRange[specifierCount].length = formatAt - begin;
      specifierRange[specifierCount].argument = argumentIndex;
      specifierCount++;
      if (hasArgument > 0) {
        argumentSizeList[argumentIndex] = argumentSize;
        ++argumentIndex;
        if (argumentCount < argumentIndex) {
          argumentCount = argumentIndex;
        }
      }
    } else if (!ch) {
      break;
    }
  }

  for (int i = 0; i < argumentCount; ++i) {
    switch (argumentSizeList[i]) {
      case e_intSized:
        orderedArgumentList[i].asInt = va_arg(argumentList, int);
        break;
      case e_pointerSized:
        orderedArgumentList[i].asPointer = va_arg(argumentList, LPVOID);
        break;
      case e_longLongSized:
        orderedArgumentList[i].asLongLong = va_arg(argumentList, LONGLONG);
        break;
      case e_doubleSized:
        orderedArgumentList[i].asDouble = va_arg(argumentList, double);
        break;
      default:
        orderedArgumentList[i].asLongLong = 0;
        break;
    }
  }

  specifierCount = 0;
  while (out < end) {
    char ch = *format++;
    switch (ch) {
      case '\0':
        goto done;
      case '%': {
        SpecifierRange &range = specifierRange[specifierCount++];
        memcpy(individualFormatSpecifier, range.begin, range.length);
        individualFormatSpecifier[range.length] = 0;
        RemoveOrderingFromFormatSpecifier(individualFormatSpecifier);
        if (argumentSizeList[range.argument] == e_longLongSized) {
          FixUpLongLongFormatSpecifier(individualFormatSpecifier);
        }

        int written = 0;
        switch (argumentSizeList[range.argument]) {
          case e_intSized:
            written = _snprintf(out, end - out + 1, individualFormatSpecifier, orderedArgumentList[range.argument].asInt);
            break;
          case e_pointerSized:
            written = _snprintf(out, end - out + 1, individualFormatSpecifier, orderedArgumentList[range.argument].asPointer);
            break;
          case e_longLongSized:
            written = _snprintf(out, end - out + 1, individualFormatSpecifier, orderedArgumentList[range.argument].asLongLong);
            break;
          case e_doubleSized:
            written = _snprintf(out, end - out + 1, individualFormatSpecifier, orderedArgumentList[range.argument].asDouble);
            break;
          case e_takesNoSpace:
            written = _snprintf(out, end - out + 1, individualFormatSpecifier);
            break;
        }

#ifndef _WIN32
        if (written > end - out) {
          written = end - out;
        }
#endif
        out += written;
        format += range.length - 1;
        break;
      }
      default:
        *out++ = ch;
        break;
    }
  }

done:
  *out = 0;
  return out - start;
}

int __cdecl vsoprintf(char *out, LPCSTR format, va_list argumentList) {
  return vsnoprintf(out, PRINTF_DEFAULT_LIMIT, format, argumentList);
}

int __cdecl snoprintf(char *out, int outSize, LPCSTR format, ...) {
  int     result;
  va_list arglist;

  va_start(arglist, format);
  result = vsnoprintf(out, outSize, format, arglist);
  va_end(arglist);
  return result;
}

int __cdecl soprintf(char *out, LPCSTR format, ...) {
  int     result;
  va_list arglist;

  va_start(arglist, format);
  result = vsnoprintf(out, PRINTF_DEFAULT_LIMIT, format, arglist);
  va_end(arglist);
  return result;
}
