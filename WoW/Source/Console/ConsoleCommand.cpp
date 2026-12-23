#include <Base/Base.h>

#include "ConsoleClient.h"

#include <Os/W32/OsFile.h>
#include <storm.h>
#include <stpl.h>

#include <ctype.h>
#include <new.h>
#include <stdio.h>
#include <string.h>

TSHashTable<CONSOLECOMMAND, HASHKEY_CONSTSTRI> g_consoleCommandHash;
UINT                                           g_commandHistoryIndex = 0;
char                                           g_commandHistory[32][80];
CONSOLECOMMANDHANDLER                          g_defaultCommand = NULL;
char                                           g_ExecBuffer[0x2000];

struct CategoryTranslation {
  CATEGORY categoryValue;
  char     categoryString[20];
};

static const char verstr[] = "WoW [" BUILD_TYPE "] Build " STRINGIFY(BUILD_VERSION) " (" __DATE__ ")";
static const char whitespace[] = " ,;\t\"\r\n";
static CategoryTranslation s_translation[8] = {
    {   DEBUG,    "debug"},
    {GRAPHICS, "graphics"},
    { CONSOLE,  "console"},
    {  COMBAT,   "combat"},
    {    GAME,     "game"},
    { DEFAULT,  "default"},
    {     NET,      "net"},
    {   SOUND,    "sound"}
};
static LPCSTR     NOHELPTEXT = "No help yet";
EXECMODE          g_ExecCreateMode = EM_NOTACTIVE;
static char       s_fileName[MAX_PATH];

static BOOL ValidateFileName(LPCSTR arguments) {
  if (strstr(arguments, "..")) {
    ConsoleWrite("File Name cannot contain '\\' or '..'", ERROR_COLOR);
    return FALSE;
  }
  if (strstr(arguments, "\\")) {
    ConsoleWrite("File Name cannot contain '\\' or '..'", ERROR_COLOR);
    return FALSE;
  }

  LPCSTR extension = SStrChrR(arguments, '.');
  if (extension && SStrCmpI(extension, ".wtf", 0x7FFFFFFF)) {
    ConsoleWrite("Only '.wtf' extensions are allowed", ERROR_COLOR);
    return FALSE;
  }

  return TRUE;
}

static BOOL CreateWTFFilePath(char *filename, UINT size) {
  char  buffer[MAX_PATH] = "";
  char *extension;

  SStrPack(buffer, "WTF\\", sizeof(buffer));
  SStrPack(buffer, filename, sizeof(buffer));
  extension = SStrChrR(filename, '.');
  if (extension) {
    if (SStrCmpI(extension, ".wtf", 0x7FFFFFFF)) {
      ConsoleWrite("File must have '.wtf' extension", ERROR_COLOR);
      return FALSE;
    }
  } else {
    SStrPack(buffer, ".wtf", sizeof(buffer));
  }

  SStrCopy(filename, buffer, size);
  return TRUE;
}

static BOOL ConsoleCommand_Help(LPCSTR command, LPCSTR arguments) {
  UINT index;

  (void)command;

  if (!*arguments) {
    char buffer[128] = "";

    ConsoleWrite("Console help categories: ", DEFAULT_COLOR);
    for (index = 0; index < 8;) {
      SStrPack(buffer, s_translation[index].categoryString, sizeof(buffer));
      if (++index < 8) {
        SStrPack(buffer, ", ", sizeof(buffer));
      }
    }
    ConsoleWrite(buffer, WARNING_COLOR);
    ConsoleWrite("For more information type 'help [command] or [category]'", WARNING_COLOR);
  } else {
    CATEGORY category = NONE;
    for (index = 0; index < 8; ++index) {
      if (!SStrCmpI(s_translation[index].categoryString, arguments, 0x7FFFFFFF)) {
        category = s_translation[index].categoryValue;
        break;
      }
    }

    if (category != NONE) {
      char buffer[128] = "";

      SStrPrintf(buffer, sizeof(buffer), "Commands registered for the category %s:", arguments);
      ConsoleWrite(buffer, WARNING_COLOR);

      UINT counter = 0;
      buffer[0] = 0;
      CONSTITERATELIST(CONSOLECOMMAND, g_consoleCommandHash, entry) {
        if (entry->m_category == category) {
          SStrPack(buffer, entry->GetString(), sizeof(buffer));
          SStrPack(buffer, ", ", sizeof(buffer));
          if (++counter == 8) {
            ConsoleWrite(buffer, DEFAULT_COLOR);
            buffer[0] = 0;
            counter = 0;
          }
        }
      }

      if (buffer[0]) {
        char *separator = SStrChrR(buffer, ',');
        if (separator) {
          *separator = 0;
        }
        ConsoleWrite(buffer, DEFAULT_COLOR);
      } else {
        ConsoleWrite("NONE", DEFAULT_COLOR);
      }
    }

    CONSOLECOMMAND *entry = g_consoleCommandHash.Ptr(arguments);
    if (entry) {
      char buffer[165];

      SStrPrintf(buffer, sizeof(buffer), "Help for command %s:", arguments);
      ConsoleWrite(buffer, WARNING_COLOR);
      LPCSTR helpText = entry->m_helpText;
      if (!helpText) {
        helpText = NOHELPTEXT;
      }
      SStrPrintf(buffer, sizeof(buffer), "     %s %s", arguments, helpText);
      ConsoleWrite(buffer, DEFAULT_COLOR);
    }
  }

  return TRUE;
}

static BOOL ConsoleCommand_Quit(LPCSTR command, LPCSTR arguments) {
  (void)command;
  (void)arguments;
  ConsolePostClose();
  return TRUE;
}

static BOOL ConsoleCommand_Ver(LPCSTR command, LPCSTR arguments) {
  (void)command;
  (void)arguments;
  ConsoleWrite(verstr, DEFAULT_COLOR);
  return TRUE;
}

BOOL ConsoleCommand_RunExec(LPCSTR cmd, LPCSTR arguments) {
  DWORD  bytes;
  LPVOID readData;
  int    verbose = 0;
  char   lineBuffer[128];
  LPCSTR bufferPtr;
  char   filename[MAX_PATH];
  char   param1[32];

  if (sscanf(arguments, "%s %s", filename, param1) < 1) {
    ConsoleWrite("Invalid number of parameters", ERROR_COLOR);
    ConsoleCommandWriteHelp(cmd);
    return FALSE;
  }

  if (!SStrCmpI(param1, "verbose", 0x7FFFFFFF)) {
    verbose = 1;
  }

  if (!CreateWTFFilePath(filename, sizeof(filename))) {
    return FALSE;
  }

  if (!SFile::LoadFile(filename, &readData, &bytes, 1, 0)) {
    char errorString[MAX_PATH];
    if (cmd) {
      SStrPrintf(errorString, sizeof(errorString), "Unable to load file %s", filename);
    } else {
      SStrPrintf(errorString, sizeof(errorString), "Unknown command: %s", arguments);
    }
    ConsoleWrite(errorString, ERROR_COLOR);
    return FALSE;
  }

  char *buffer = (char *)ALLOC(bytes + 1);
  memcpy(buffer, readData, bytes);
  SFile::Unload(readData);
  if (!buffer) {
    return FALSE;
  }

  buffer[bytes] = 0;
  bufferPtr = buffer;
  do {
    SStrTokenize(&bufferPtr, lineBuffer, sizeof(lineBuffer), "\r\n", 0);
    if (lineBuffer[0]) {
      if (verbose) {
        char tmp[MAX_PATH];
        SStrPrintf(tmp, sizeof(tmp), "Executing ->%s", lineBuffer);
        ConsoleWrite(tmp, ECHO_COLOR);
      }
      ConsoleCommandExecute(lineBuffer, 0);
    }
  } while (bufferPtr && *bufferPtr);

  FREE(buffer);
  return TRUE;
}

static BOOL ConsoleCommand_CreateExec(LPCSTR cmd, LPCSTR arguments) {
  char  folder[MAX_PATH];
  char  filePath[MAX_PATH];
  char *lastSlash;

  (void)cmd;

  if (!ValidateFileName(arguments)) {
    return FALSE;
  }

  SStrCopy(s_fileName, arguments, sizeof(s_fileName));
  SStrCopy(filePath, s_fileName, sizeof(filePath));
  if (!CreateWTFFilePath(filePath, sizeof(filePath))) {
    return FALSE;
  }

  if (SFile::FileExists(filePath)) {
    ConsoleWrite("File exists are you sure you want to Overwrite Y/N ?", WARNING_COLOR);
    g_ExecCreateMode = EM_PROMPTOVERWRITE;
    return FALSE;
  }

  SStrCopy(folder, filePath, 0x7FFFFFFF);
  lastSlash = SStrChrR(folder, '\\');
  if (lastSlash) {
    *lastSlash = 0;
  }

  if (!OsDirectoryExists(folder)) {
    ConsoleWrite("Error! WTF folder does not exist.", ERROR_COLOR);
    g_ExecCreateMode = EM_NOTACTIVE;
    return FALSE;
  }

  g_ExecCreateMode = EM_RECORDING;
  ConsoleWrite("Begin Typing the commands", ECHO_COLOR);
  return TRUE;
}

static BOOL ConsoleCommand_AppendExec(LPCSTR cmd, LPCSTR arguments) {
  char errorString[MAX_PATH];
  char filePath[MAX_PATH];

  (void)cmd;

  if (!ValidateFileName(arguments)) {
    return FALSE;
  }

  SStrCopy(s_fileName, arguments, sizeof(s_fileName));
  SStrCopy(filePath, s_fileName, sizeof(filePath));
  if (!CreateWTFFilePath(filePath, sizeof(filePath))) {
    return FALSE;
  }

  if (!SFile::FileExists(filePath)) {
    SStrPrintf(errorString, sizeof(errorString), "Unable to find file %s", filePath);
    ConsoleWrite(errorString, ERROR_COLOR);
    g_ExecCreateMode = EM_NOTACTIVE;
    return FALSE;
  }

  g_ExecCreateMode = EM_APPEND;
  ConsoleWrite("Begin Typing the commands", ECHO_COLOR);
  return TRUE;
}

static BOOL ConsoleCommand_CloseExec(LPCSTR cmd, LPCSTR arguments) {
  char       filePath[MAX_PATH];
  HOSFILE    file;
  DWORD      count;

  (void)cmd;
  (void)arguments;

  if (g_ExecCreateMode < EM_APPEND || g_ExecCreateMode > EM_WRITEFILE) {
    ConsoleWrite("You must type 'new' 'filename' to begin creating an Exec file", WARNING_COLOR);
    return TRUE;
  }

  SStrCopy(filePath, s_fileName, sizeof(filePath));
  if (CreateWTFFilePath(filePath, sizeof(filePath))) {
    file = OsCreateFile(filePath, 0x40000000, 0, 2, 0x80, 0x3F3F3F3F);
    if (file == HOSFILE_INVALID) {
      ConsoleWrite("Error trying to create the file.", ERROR_COLOR);
    } else {
      if (g_ExecCreateMode == EM_APPEND) {
        OsSetFilePointer(file, 0, 2);
      }

      count = 0;
      OsWriteFile(file, g_ExecBuffer, SStrLen(g_ExecBuffer), &count);
      if (!count) {
        ConsoleWrite("Error Writing ExecFile", ERROR_COLOR);
      } else {
        ConsoleWrite("File written successfully", ECHO_COLOR);
      }
      OsCloseFile(file);
    }
  }

  g_ExecCreateMode = EM_NOTACTIVE;
  SStrCopy(g_ExecBuffer, "", 0x7FFFFFFF);
  return TRUE;
}

static BOOL ConsoleCommand_TypeExec(LPCSTR cmd, LPCSTR arguments) {
  DWORD  bytes;
  LPVOID readData;
  char   lineBuffer[128];
  LPCSTR bufferPtr;
  char   filePath[MAX_PATH];

  (void)cmd;

  if (!ValidateFileName(arguments)) {
    return FALSE;
  }

  SStrCopy(filePath, arguments, sizeof(filePath));
  if (!CreateWTFFilePath(filePath, sizeof(filePath))) {
    return FALSE;
  }

  if (!SFile::LoadFile(filePath, &readData, &bytes, 1, 0)) {
    char errorString[MAX_PATH];
    SStrPrintf(errorString, sizeof(errorString), "Unable to load file %s", filePath);
    ConsoleWrite(errorString, ERROR_COLOR);
    return FALSE;
  }

  char *buffer = (char *)ALLOC(bytes + 1);
  memcpy(buffer, readData, bytes);
  SFile::Unload(readData);
  if (!buffer) {
    return FALSE;
  }

  buffer[bytes] = 0;
  bufferPtr = buffer;
  do {
    SStrTokenize(&bufferPtr, lineBuffer, sizeof(lineBuffer), "\r\n", 0);
    if (lineBuffer[0]) {
      ConsoleWrite(lineBuffer, DEFAULT_COLOR);
    }
  } while (bufferPtr && *bufferPtr);

  FREE(buffer);
  return TRUE;
}

static BOOL ConsoleCommand_DirWtf(LPCSTR cmd, LPCSTR arguments) {
  DWORD      bytes;
  LPCSTR     readBuffer;
  const char endOfLine[4] = " \r\n";
  LPVOID     readData;
  char       line[80];

  (void)cmd;
  (void)arguments;

  if (!SFile::LoadFile("wtfdir.txt", &readData, &bytes, 0, 0)) {
    ConsoleWrite("Unable to open wtfDir.txt", ERROR_COLOR);
    return FALSE;
  }

  ConsoleWrite("The wtf files are :", ECHO_COLOR);
  char *buffer = (char *)readData;
  buffer[bytes - 1] = 0;
  readBuffer = buffer;
  do {
    SStrTokenize(&readBuffer, line, sizeof(line), endOfLine, 0);
    if (!line[0]) {
      break;
    }
    ConsoleWrite(line, ECHO_COLOR);
  } while (line[0]);

  ConsoleWrite("[end]", ECHO_COLOR);
  SFile::Unload(readData);
  return TRUE;
}

CONSOLECOMMAND *ParseCommand(LPCSTR commandLine, LPCSTR *command, LPCSTR *arguments) {
  static char cmd[32];
  LPCSTR      args;

  ASSERT(commandLine);

  args = commandLine;
  SStrTokenize(&args, cmd, sizeof(cmd), whitespace, 0);
  if (command) {
    *command = cmd;
  }

  if (arguments) {
    while (isspace(*args)) {
      ++args;
    }
    *arguments = args;
  }

  return g_consoleCommandHash.Ptr(cmd);
}

UINT ConsoleCommandHistoryDepth() {
  return 32;
}

LPCSTR ConsoleCommandHistory(UINT offset) {
  return g_commandHistory[(g_commandHistoryIndex - offset - 1) & 0x1F];
}

BOOL ConsoleCommandRegister(LPCSTR command, CONSOLECOMMANDHANDLER handler, CATEGORY category, LPCSTR helpText) {
  CONSOLECOMMAND *entry;

  ASSERT(command);
  ASSERT(handler);

  if (SStrLen(command) >= 32) {
    return FALSE;
  }

  if (g_consoleCommandHash.Ptr(command)) {
    return FALSE;
  }

  entry = g_consoleCommandHash.New(command, 0, 0);
  entry->m_handler = handler;
  entry->m_helpText = helpText;
  entry->m_category = category;
  return TRUE;
}

void ConsoleCommandUnregister(LPCSTR command) {
  CONSOLECOMMAND *entry = g_consoleCommandHash.Ptr(command);

  if (!entry) {
    return;
  }

  g_consoleCommandHash.Delete(entry);
}

BOOL ConsoleCommandComplete(LPCSTR partial, LPCSTR *previous, int direction) {
  UINT            partialLength;
  CONSOLECOMMAND *entry;

  ASSERT(previous);

  if (!*previous) {
    entry = g_consoleCommandHash.Head();
  } else {
    entry = g_consoleCommandHash.Ptr(*previous);
    if (!entry) {
      return FALSE;
    }

    if (direction) {
      entry = g_consoleCommandHash.Prev(entry);
    } else {
      entry = g_consoleCommandHash.Next(entry);
    }
  }

  partialLength = SStrLen(partial);
  while (entry) {
    if (!SStrCmpI(partial, entry->GetString(), partialLength)) {
      *previous = entry->GetString();
      return TRUE;
    }

    if (direction) {
      entry = g_consoleCommandHash.Prev(entry);
    } else {
      entry = g_consoleCommandHash.Next(entry);
    }
  }

  return FALSE;
}

void ConsoleCommandWriteHelp(LPCSTR cmd) {
  ConsoleCommand_Help("help", cmd);
}

void ConsoleCommandRegisterDefault(CONSOLECOMMANDHANDLER handler) {
  g_defaultCommand = handler;
}

void ConsoleCommandInitialize() {
  ConsoleCommandRegister("help", ConsoleCommand_Help, DEFAULT, 0);
  ConsoleCommandRegister("quit", ConsoleCommand_Quit, DEFAULT, 0);
  ConsoleCommandRegister("ver", ConsoleCommand_Ver, DEFAULT, 0);
  ConsoleCommandRegister("run", ConsoleCommand_RunExec, CONSOLE, "[File Name] Runs a wtf file from the WTF folder");
  ConsoleCommandRegister("new", ConsoleCommand_CreateExec, CONSOLE, "[File Name] starts recording a new script");
  ConsoleCommandRegister("append", ConsoleCommand_AppendExec, CONSOLE, "[File Name] adds command to the end of an existing file");
  ConsoleCommandRegister("end", ConsoleCommand_CloseExec, CONSOLE, "Stops recording script");
  ConsoleCommandRegister("type", ConsoleCommand_TypeExec, CONSOLE, "[File Name] types the script to the console");
  ConsoleCommandRegister("dirwtf", ConsoleCommand_DirWtf, CONSOLE, "Lists the WTF files");
}

void ConsoleCommandDestroy() {
  g_consoleCommandHash.Clear();
}
