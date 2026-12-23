#include <windows.h>
#include <dsound.h>
#include <storm.h>
#include <stpl.h>

#include "../Zlib/zlib.h"
#include <limits.h>
#include <stdio.h>
#include <sys/stat.h>

void __cdecl SOutputDebugString(LPCSTR format, ...);

NODEDECL(ASYNCREAD) {
 public:
  SFile       *fileptr;
  LPVOID       buffer;
  DWORD        bytestoread;
  SOVERLAPPED *overlapped;
};

struct NoPaqCompHdr {
  UINT uncompressedSize;
  char signature[4];
  MD5  md5;
};

struct FILEMAP : TSHashObject<FILEMAP, HASHKEY_STRI> {
  FILEMAP() : realname(NULL) {
  }

  ~FILEMAP() {
    FREEIFUSED(realname);
  }

  char      *realname;
  SFILE_TYPE type;
};

bool s_bSFileCheckDisk = true;
bool s_findFileHashInitialized = false;
bool s_useOldFindFile = false;

typedef TSHashTable<FILEMAP, HASHKEY_STRI> FileMapTable;

static FileMapTable s_fileMap;
static BYTE         s_exitReadThread = 0;
static BYTE         s_readThreadInitialized = 0;
static SEvent       s_readQueueEvent(FALSE, FALSE);
static SCritSect    s_readQueueLock;
static SThread      s_readThread;
static LISTDECL(ASYNCREAD, s_readQueue);
static DWORD s_directaccess = 0;
static char  s_basepath[MAX_PATH];
static char  s_datapath[MAX_PATH];
static char  s_datapath2[MAX_PATH];
static char  s_initialbasepath[MAX_PATH];

#ifndef _WIN32
static void convert_slashes(char *path) {
  char *curr;

  for (curr = path; *curr; ++curr) {
    if (*curr == '\\') {
      *curr = '/';
    }
  }

  while ((curr = SStrStr(path, "./")) != NULL) {
    while (*curr) {
      *curr = curr[2];
      if (!*curr) {
        break;
      }
      ++curr;
    }
  }

  while ((curr = SStrStr(path, "//")) != NULL) {
    while (*curr) {
      *curr = curr[1];
      ++curr;
    }
  }
}

static void convert_case(char *path, char *name) {
  struct stat    stats;
  char          *end;
  char          *slash;
  DIR           *dir;
  struct dirent *entry;

  end = SStrChr(name, '/');
  if (end) {
    *end = 0;
  }
  if (stat(path, &stats)) {
    slash = SStrChrR(path, '/');
    if (slash) {
      *slash = 0;
      dir = opendir(path);
      *slash = '/';
    } else {
      dir = opendir(".");
    }
    if (dir) {
      while ((entry = readdir(dir)) != NULL) {
        if (!SStrCmpI(entry->d_name, name, 0x7FFFFFFF)) {
          SStrCopy(name, entry->d_name, 0x7FFFFFFF);
          break;
        }
      }
      closedir(dir);
    }
  }
  if (end) {
    *end = '/';
    convert_case(path, end + 1);
  }
}

#undef _stat
struct _stat : stat {};

static int _stat(char *path, struct _stat *stats) {
  convert_slashes(path);
  if (!stat(path, stats)) {
    return 0;
  }
  convert_case(path, path);
  return stat(path, stats);
}
#endif

void AddDirectoryToHash(LPCSTR top, LPCSTR sub, SDIR *dir) {
  char         namebuf[MAX_PATH];
  struct _stat stats;
  DWORD        toplen;
  int          pathlen;
  char        *relative;
  char        *filename;
  SDIRENT     *entry;

  toplen = SStrLen(top);
  ASSERT(toplen + SStrLen(sub) < 260 - 1);

  SStrCopy(namebuf, top, MAX_PATH);
  if (namebuf[toplen - 1] != '\\') {
    namebuf[toplen] = '\\';
    namebuf[toplen + 1] = 0;
    ++toplen;
  }
  relative = namebuf + toplen;
  SStrCopy(relative, sub, MAX_PATH - toplen);
  pathlen = SStrLen(namebuf);
  if (namebuf[pathlen - 1] != '\\') {
    namebuf[pathlen] = '\\';
    namebuf[pathlen + 1] = 0;
    ++pathlen;
  }

  filename = namebuf + pathlen;

  while ((entry = SFile::ReadDir(dir)) != NULL) {
    if (SStrCmp(entry->d_name, ".", INT_MAX) && SStrCmp(entry->d_name, "..", INT_MAX)) {
      SStrCopy(filename, entry->d_name, MAX_PATH - pathlen);
#ifdef _WIN32
      if (!_stat(namebuf, &stats)) {
#else
      char statname[MAX_PATH];
      SStrCopy(statname, namebuf, MAX_PATH);
      if (!_stat(statname, &stats)) {
#endif
        if (stats.st_mode & 0x4000) {
          if (!*s_datapath || SStrCmp(relative, s_datapath, SStrLen(relative))) {
#ifdef _WIN32
            SDIR *child = SFile::OpenDir(namebuf);
#else
            char opendirname[MAX_PATH];
            SStrCopy(opendirname, namebuf, MAX_PATH);
            _stat(opendirname, &stats);
            SDIR *child = SFile::OpenDir(opendirname);
#endif

            if (child) {
              AddDirectoryToHash(top, relative, child);
              SFile::CloseDir(child);
            }
          }
        } else if (stats.st_mode & 0x8000) {
          char *extension = SStrChrR(namebuf, '.');

          char *actual = SStrDupA(namebuf, __FILE__, __LINE__);
#ifndef _WIN32
          _stat(actual, &stats);
#endif

          FILEMAP *mapped = NULL;

          if (extension) {
            if (!SStrCmpI(extension, ".bz", INT_MAX)) {
              *extension = 0;
              if (!s_fileMap.Ptr(relative)) {
                mapped = s_fileMap.New(relative, 0, 0);
                mapped->type = SFILE_COMPRESSED;
              }
            } else if (!SStrCmpI(extension, ".MPQ", INT_MAX)) {
              *extension = 0;
              if (!s_fileMap.Ptr(relative)) {
                mapped = s_fileMap.New(relative, 0, 0);
                mapped->type = SFILE_PAQ;
              }
            }
          }

          if (!mapped) {
            if (!s_fileMap.Ptr(relative)) {
              mapped = s_fileMap.New(relative, 0, 0);
              mapped->type = SFILE_PLAIN;
            }
          }

          if (mapped) {
            mapped->realname = actual;
          } else {
            FREE(actual);
          }
        }
      }
    }
  }
}

void BuildFileSystemHash() {
  LPCSTR base;
  SDIR  *basedir;
  SDIR  *dir;
  char   datapath[MAX_PATH];
#ifndef _WIN32
  char         opendirname[MAX_PATH];
  struct _stat stats;
#endif

  base = s_basepath;
  basedir = SFile::OpenDir(base);
  if (!basedir) {
    base = ".";
    basedir = SFile::OpenDir(base);
  }

  SStrCopy(s_initialbasepath, s_basepath, MAX_PATH);
  ASSERT(basedir);
  AddDirectoryToHash(base, "", basedir);
  SFile::CloseDir(basedir);

  SStrCopy(datapath, base, MAX_PATH);
  SStrPack(datapath, "\\", MAX_PATH);
  SStrPack(datapath, s_datapath, MAX_PATH);
#ifdef _WIN32
  dir = SFile::OpenDir(datapath);
#else
  SStrCopy(opendirname, datapath, MAX_PATH);
  _stat(opendirname, &stats);
  dir = SFile::OpenDir(opendirname);
#endif
  if (dir) {
    AddDirectoryToHash(datapath, "", dir);
    SFile::CloseDir(dir);
  }

  if (*s_datapath2) {
    SStrCopy(datapath, s_datapath2, MAX_PATH);
#ifdef _WIN32
    dir = SFile::OpenDir(datapath);
#else
    SStrCopy(opendirname, datapath, MAX_PATH);
    _stat(opendirname, &stats);
    dir = SFile::OpenDir(opendirname);
#endif
    if (dir) {
      AddDirectoryToHash(datapath, "", dir);
      SFile::CloseDir(dir);
    }
  }
  s_findFileHashInitialized = true;
}

static int OldFindFile(LPCSTR filename, char *realname, int len, DWORD flags, SFILE_TYPE *type);

static int FindFile(LPCSTR filename, char *realname, int len, DWORD flags, SFILE_TYPE *type) {
  LPCSTR   base;
  FILEMAP *mapped;

  if (s_useOldFindFile || (filename[0] == '\\' && filename[1] == '\\') || filename[1] == ':') {
    return OldFindFile(filename, realname, len, flags, type);
  }

  if (!s_findFileHashInitialized) {
    BuildFileSystemHash();
  }

  base = SStrChrR(filename, '\\');
  base = base ? base + 1 : filename;
  mapped = s_fileMap.Ptr(base);
  if (mapped) {
    SStrCopy(realname, mapped->realname, len);
    *type = mapped->type;
    return TRUE;
  }

  mapped = s_fileMap.Ptr(filename);
  if (mapped) {
    SStrCopy(realname, mapped->realname, len);
    *type = mapped->type;
    return TRUE;
  }

  if (SStrCmp(s_initialbasepath, s_basepath, INT_MAX)) {
    char fuckedWithPath[MAX_PATH];

    SStrCopy(fuckedWithPath, s_basepath, INT_MAX);
    SStrPack(fuckedWithPath, "\\", INT_MAX);
    SStrPack(fuckedWithPath, filename, INT_MAX);
    mapped = s_fileMap.Ptr(fuckedWithPath);
    if (mapped) {
      SStrCopy(realname, mapped->realname, len);
      *type = mapped->type;
    }
  }

  if (!s_bSFileCheckDisk) {
    flags &= ~3u;
  }
  if (SFileFileExistsEx(NULL, filename, flags)) {
    SStrCopy(realname, filename, len);
    *type = SFILE_OLD_SFILE;
    return TRUE;
  }
  return FALSE;
}

void APIENTRY SFile::EnableHash(bool enable) {
  s_useOldFindFile = !enable;
}

void APIENTRY SFile::RebuildHash() {
  s_fileMap.Clear();
  s_findFileHashInitialized = false;
}

static int OldFindFile(LPCSTR filename, char *realname, int len, DWORD flags, SFILE_TYPE *type) {
  struct _stat stats;
  LPCSTR       backslash;

  SStrCopy(realname, s_basepath, len);
  SStrPack(realname, filename, len);
  if (!_stat(realname, &stats) && (stats.st_mode & 0x8000)) {
    *type = SFILE_PLAIN;
    return TRUE;
  }

  backslash = SStrChrR(filename, '\\');
  if (backslash) {
    SStrCopy(realname, s_basepath, len);
    SStrPack(realname, backslash + 1, len);
    if (!_stat(realname, &stats) && (stats.st_mode & 0x8000)) {
      *type = SFILE_PLAIN;
      return TRUE;
    }
  }

  SStrCopy(realname, s_basepath, len);
  SStrPack(realname, s_datapath, len);
  SStrPack(realname, filename, len);
  if (!_stat(realname, &stats)) {
    if (!(stats.st_mode & 0x8000)) {
      return FALSE;
    }
    *type = SFILE_PLAIN;
    return TRUE;
  }

  SStrPack(realname, ".bz", len);
  if (!_stat(realname, &stats)) {
    if (!(stats.st_mode & 0x8000)) {
      return FALSE;
    }
    *type = SFILE_COMPRESSED;
    return TRUE;
  }

  if (*s_basepath) {
    SStrCopy(realname, s_datapath, len);
    SStrPack(realname, filename, len);
    if (!_stat(realname, &stats) && (stats.st_mode & 0x8000)) {
      *type = SFILE_PLAIN;
      return TRUE;
    }
    SStrPack(realname, ".bz", len);
    if (!_stat(realname, &stats) && (stats.st_mode & 0x8000)) {
      *type = SFILE_COMPRESSED;
      return TRUE;
    }
  }

  SStrCopy(realname, s_basepath, len);
  SStrPack(realname, s_datapath, len);
  SStrPack(realname, filename, len);
  SStrPack(realname, ".MPQ", len);
  if (!_stat(realname, &stats)) {
    if (!(stats.st_mode & 0x8000)) {
      return FALSE;
    }
    *type = SFILE_PAQ;
    return TRUE;
  }

  if (*s_datapath2) {
    SStrCopy(realname, s_basepath, len);
    SStrPack(realname, s_datapath2, len);
    SStrPack(realname, filename, len);
    if (!_stat(realname, &stats)) {
      if (!(stats.st_mode & 0x8000)) {
        return FALSE;
      }
      *type = SFILE_PLAIN;
      return TRUE;
    }
  }

  if (ZipFileFileExists(filename)) {
    SStrCopy(realname, filename, len);
    *type = SFILE_ZIP_FILE;
    return TRUE;
  }

  if (!s_bSFileCheckDisk) {
    flags &= ~3u;
  }
  if (SFileFileExistsEx(NULL, filename, flags)) {
    SStrCopy(realname, filename, len);
    *type = SFILE_OLD_SFILE;
    return TRUE;
  }
  return FALSE;
}

SFile::SFile(SFILE_TYPE type) {
  m_type = type;
  m_fileptr = NULL;
  m_archive = NULL;
  m_filename = NULL;
  m_zbuffer = NULL;
  m_hsfile = NULL;
  m_zipFile = NULL;
  m_haveMD5 = 0;
  m_closeAfterLoad = 0;
  m_actualname = NULL;
  m_asyncCount = 0;
  m_zstream = NULL;
}

SFile::~SFile() {
  ASSERT(!m_asyncCount);
  if (m_zstream) {
    inflateEnd(m_zstream);
    FREE(m_zstream);
  }
  if (m_filename) {
    FREE(m_filename);
  }
  if (m_actualname) {
    FREE(m_actualname);
  }
  if (m_zbuffer) {
    FREE(m_zbuffer);
  }
}

static DWORD BuildDefaultOpenFlags() {
  DWORD flags;

  flags = 0;
  if (s_directaccess & 1) {
    flags |= 1;
  }
  if (s_directaccess & 2) {
    flags |= 2;
  }
  if (!s_directaccess) {
    flags |= 1;
  }
  return flags;
}

void SFile::DoAsyncRead(ASYNCREAD *ptr) {
  DWORD savedOffset;
  int   closeAfterLoad;

  if (!(ptr->fileptr->m_filename != (char *)0xdddddddd)) {
    SErrDisplayError(STORM_ERROR_ASSERTION, __FILE__, __LINE__, "ptr->fileptr->m_filename != (char *)0xdddddddd", FALSE, 1);
  }

  ptr->fileptr->m_lock.Enter();
  if (!(ptr->fileptr->m_asyncCount == 1)) {
    SErrDisplayError(STORM_ERROR_ASSERTION, __FILE__, __LINE__, "ptr->fileptr->m_asyncCount == 1", FALSE, 1);
  }
  closeAfterLoad = ptr->fileptr->m_closeAfterLoad;

  switch (ptr->fileptr->m_type) {
    case 0:
      savedOffset = ftell((FILE *)ptr->fileptr->m_fileptr);
      fseek((FILE *)ptr->fileptr->m_fileptr, ptr->overlapped->Offset, SEEK_SET);
      fread(ptr->buffer, 1, ptr->bytestoread, (FILE *)ptr->fileptr->m_fileptr);
      fseek((FILE *)ptr->fileptr->m_fileptr, savedOffset, SEEK_SET);
      break;

    case 1:
      savedOffset = ptr->fileptr->m_curOffset;
      if (ptr->overlapped->Offset) {
        SFile::SetFilePointer(ptr->fileptr, ptr->overlapped->Offset, NULL, FILE_BEGIN);
      }
      DoZRead(ptr->fileptr, ptr->buffer, ptr->bytestoread, NULL);
      SFile::SetFilePointer(ptr->fileptr, savedOffset, NULL, FILE_BEGIN);
      break;

    case 2:
    case 3:
      savedOffset = SFileSetFilePointer((HSFILE)ptr->fileptr->m_hsfile, 0, NULL, FILE_CURRENT);
      if (ptr->overlapped->Offset) {
        SFileSetFilePointer((HSFILE)ptr->fileptr->m_hsfile, ptr->overlapped->Offset, NULL, FILE_BEGIN);
      }
      SFileReadFileEx2((HSFILE)ptr->fileptr->m_hsfile, ptr->buffer, ptr->bytestoread, NULL, NULL, 0, NULL);
      SFileSetFilePointer((HSFILE)ptr->fileptr->m_hsfile, savedOffset, NULL, FILE_BEGIN);
      break;

    case 4:
      savedOffset = ZipFileGetFilePointer(ptr->fileptr->m_zipFile);
      if (ptr->overlapped->Offset) {
        ZipFileSetFilePointer(ptr->fileptr->m_zipFile, ptr->overlapped->Offset, FILE_BEGIN);
      }
      ZipFileReadFile(ptr->fileptr->m_zipFile, ptr->buffer, ptr->bytestoread, NULL);
      ZipFileSetFilePointer(ptr->fileptr->m_zipFile, savedOffset, FILE_BEGIN);
      break;
  }

  if (!(ptr->fileptr->m_asyncCount == 1)) {
    SErrDisplayError(STORM_ERROR_ASSERTION, __FILE__, __LINE__, "ptr->fileptr->m_asyncCount == 1", FALSE, 1);
  }
  --ptr->fileptr->m_asyncCount;
  ptr->fileptr->m_lock.Leave();
  ptr->overlapped->hEvent->Set();
  if (closeAfterLoad) {
    SFile::Close(ptr->fileptr);
  }
}

UINT APIENTRY SFile::ReadProc(LPVOID) {
  ASYNCREAD *request;

  for (;;) {
    do {
    } while (s_readQueueEvent.Wait(INFINITE) != WAIT_OBJECT_0);

    s_readQueueLock.Enter();
    if (s_exitReadThread) {
      s_exitReadThread = FALSE;
      return 0;
    }

    request = s_readQueue.Head();
    while (request) {
      s_readQueue.UnlinkNode(request);
      s_readQueueLock.Leave();
      DoAsyncRead(request);
      delete request;
      s_readQueueLock.Enter();
      request = s_readQueue.Head();
    }
    s_readQueueLock.Leave();
  }
}

void SFile::InitializeReadThread() {
  if (!s_readThreadInitialized) {
    SThread::Create(ReadProc, NULL, s_readThread, NULL);
    s_readThreadInitialized = TRUE;
  }
}

void SFile::QueueReadRequest(SFile *fileptr, LPVOID buffer, DWORD bytestoread, SOVERLAPPED *overlapped) {
  ASYNCREAD *request;

  ASSERT(!fileptr->m_asyncCount);
  ++fileptr->m_asyncCount;
  s_readQueueLock.Enter();
  InitializeReadThread();
  request = s_readQueue.NewNode(LIST_TAIL, 0, 0);
  request->bytestoread = bytestoread;
  request->fileptr = fileptr;
  request->buffer = buffer;
  request->overlapped = overlapped;
  s_readQueueEvent.Set();
  s_readQueueLock.Leave();
}

int SFile::DoZRead(SFile *fileptr, LPVOID buffer, DWORD bytestoread, DWORD *bytesread) {
  int result;
  int read;

  fileptr->m_zstream->avail_out = bytestoread;
  fileptr->m_zstream->next_out = (Bytef *)buffer;
  for (;;) {
    if (!fileptr->m_zstream->avail_in) {
      fileptr->m_zstream->next_in = fileptr->m_zbuffer;
      read = fread(fileptr->m_zstream->next_in, 1, 0x1000, (FILE *)fileptr->m_fileptr);
      if (read > 0) {
        fileptr->m_zstream->avail_in = read;
      }
    }

    result = inflate(fileptr->m_zstream, Z_SYNC_FLUSH);
    if (!fileptr->m_zstream->avail_out) {
      if (bytesread) {
        *bytesread = bytestoread;
      }
      fileptr->m_curOffset += bytestoread;
      return TRUE;
    }
    if (result == Z_STREAM_END) {
      if (bytesread) {
        *bytesread = bytestoread - fileptr->m_zstream->avail_out;
      }
      fileptr->m_curOffset += bytestoread - fileptr->m_zstream->avail_out;
      return bytestoread - fileptr->m_zstream->avail_out > 0;
    }
    if (result != Z_OK) {
      return FALSE;
    }
  }
}

DWORD APIENTRY SFile::Open(LPCSTR filename, SFile **file) {
  return SFile::OpenEx(NULL, filename, BuildDefaultOpenFlags(), file);
}

DWORD APIENTRY SFile::OpenEx(SArchive *archive, LPCSTR filename, DWORD flags, SFile **file) {
  char       realname[MAX_PATH];
  SFILE_TYPE type;

  *file = NULL;
  if (!archive) {
    if (FindFile(filename, realname, MAX_PATH, flags, &type)) {
      *file = NEW(SFile)(type);
      switch (type) {
        case SFILE_PLAIN: {
          (*file)->m_fileptr = fopen(realname, "rb");
          if (!(*file)->m_fileptr) {
            delete *file;
            *file = NULL;
            return FALSE;
          }
          (*file)->m_filename = SStrDupA(realname, __FILE__, __LINE__);
          return 2;
        }

        case SFILE_COMPRESSED: {
          (*file)->m_fileptr = fopen(realname, "rb");
          if (!(*file)->m_fileptr) {
            delete *file;
            *file = NULL;
            return FALSE;
          }
          (*file)->m_filename = SStrDupA(realname, __FILE__, __LINE__);
          (*file)->m_actualname = SStrDupA(filename, __FILE__, __LINE__);

          char *extension = SStrChrR((*file)->m_filename, '.');
          if (extension && !SStrCmpI(extension, ".bz", INT_MAX)) {
            *extension = 0;
          }
          NoPaqCompHdr header;
          fread(&header, 1, sizeof(header), (FILE *)(*file)->m_fileptr);
          if (memcmp(header.signature, "BZ00", 4)) {
            delete *file;
            *file = NULL;
            return FALSE;
          }
          (*file)->m_size = header.uncompressedSize;
          (*file)->m_md5 = header.md5;
          (*file)->m_haveMD5 = TRUE;
          (*file)->m_curOffset = 0;
          (*file)->m_zbuffer = (BYTE *)ALLOC(0x1000);
          ASSERT(!(*file)->m_zstream);
          (*file)->m_zstream = (z_stream *)ALLOC(sizeof(z_stream));
          (*file)->m_zstream->avail_in = 0;
          (*file)->m_zstream->zalloc = NULL;
          (*file)->m_zstream->zfree = NULL;
          (*file)->m_zstream->opaque = NULL;
          int err = inflateInit_((*file)->m_zstream, "1.1.3", sizeof(z_stream));
          ASSERT(err == 0);
          return 3;
        }

        case SFILE_PAQ: {
          (*file)->m_archive = NEW(SArchive);
          if (!SFileOpenArchive(realname, 0, 0, (HSARCHIVE *)&(*file)->m_archive->m_archive)) {
            delete *file;
            *file = NULL;
            return FALSE;
          }

          LPCSTR basename = SStrChrR(filename, '\\');
          if (!basename) {
            basename = filename - 1;
          }
          if (!SFileOpenFileEx((HSARCHIVE)(*file)->m_archive->m_archive, basename + 1, 0, (HSFILE *)&(*file)->m_hsfile)) {
            SFileCloseArchive((HSARCHIVE)(*file)->m_archive->m_archive);
            delete *file;
            *file = NULL;
            return FALSE;
          }
          (*file)->m_filename = SStrDupA(filename, __FILE__, __LINE__);
          if (flags & SFILE2_LOAD_MD5) {
            if (!SFileGetFileMD5((HSFILE)(*file)->m_hsfile, (BYTE *)&(*file)->m_md5) || (*file)->m_md5 == MD5(0, 0, 0, 0)) {
              (*file)->m_haveMD5 = FALSE;
            } else {
              (*file)->m_haveMD5 = TRUE;
            }
          }
          return TRUE;
        }

        case SFILE_OLD_SFILE: {
          if (!SFileOpenFileEx(NULL, filename, flags, (HSFILE *)&(*file)->m_hsfile)) {
            delete *file;
            *file = NULL;
            return FALSE;
          }
          (*file)->m_filename = SStrDupA(filename, __FILE__, __LINE__);
          if (flags & SFILE2_LOAD_MD5) {
            if (!SFileGetFileMD5((HSFILE)(*file)->m_hsfile, (BYTE *)&(*file)->m_md5) || (*file)->m_md5 == MD5(0, 0, 0, 0)) {
              (*file)->m_haveMD5 = FALSE;
            } else {
              (*file)->m_haveMD5 = TRUE;
            }
          }
          return TRUE;
        }

        case SFILE_ZIP_FILE: {
          (*file)->m_zipFile = ZipFileOpenFile(filename, 0);
          if (!(*file)->m_zipFile) {
            delete *file;
            *file = NULL;
            return FALSE;
          }
          (*file)->m_filename = SStrDupA(filename, __FILE__, __LINE__);
          if (flags & SFILE2_LOAD_MD5) {
            char md5filename[MAX_PATH];
            SStrCopy(md5filename, filename, INT_MAX);
            SStrPack(md5filename, ".md5", INT_MAX);
            ZipFileFCB *md5file = ZipFileOpenFile(md5filename, 0);
            if (md5file) {
              (*file)->m_haveMD5 = ZipFileReadFile(md5file, &(*file)->m_md5, sizeof((*file)->m_md5), NULL);
              ZipFileCloseFile(md5file);
            }
          }
          return 4;
        }
      }
    }
  } else {
    switch (archive->m_type) {
      case SARCHIVE_MPQ: {
        HSFILE sfile;
        if (!SFileOpenFileEx((HSARCHIVE)archive->m_archive, filename, 0, &sfile)) {
          return FALSE;
        }
        *file = NEW(SFile)(SFILE_OLD_SFILE);
        (*file)->m_hsfile = sfile;
        (*file)->m_filename = SStrDupA(filename, __FILE__, __LINE__);
        if (flags & SFILE2_LOAD_MD5) {
          if (!SFileGetFileMD5((HSFILE)(*file)->m_hsfile, (BYTE *)&(*file)->m_md5) || (*file)->m_md5 == MD5(0, 0, 0, 0)) {
            (*file)->m_haveMD5 = FALSE;
          } else {
            (*file)->m_haveMD5 = TRUE;
          }
        }
        return TRUE;
      }

      case SARCHIVE_ZIP: {
        *file = NEW(SFile)(SFILE_ZIP_FILE);
        (*file)->m_zipFile = ZipFileOpenFile(filename, (DWORD_PTR)archive->m_archive);
        if (!(*file)->m_zipFile) {
          delete *file;
          *file = NULL;
          return FALSE;
        }
        (*file)->m_filename = SStrDupA(filename, __FILE__, __LINE__);
        if (flags & SFILE2_LOAD_MD5) {
          char md5filename[MAX_PATH];
          SStrCopy(md5filename, filename, INT_MAX);
          SStrPack(md5filename, ".md5", INT_MAX);
          ZipFileFCB *md5file = ZipFileOpenFile(md5filename, (DWORD_PTR)archive->m_archive);
          if (md5file) {
            (*file)->m_haveMD5 = ZipFileReadFile(md5file, &(*file)->m_md5, sizeof((*file)->m_md5), NULL);
            ZipFileCloseFile(md5file);
          }
        }
        return 4;
      }
    }
  }
  return FALSE;
}

DWORD APIENTRY
SFile::Read(SFile *fileptr, LPVOID buffer, DWORD bytestoread, DWORD *bytesread, SOVERLAPPED *overlapped, _TASYNCPARAMBLOCK *asyncparam) {
  SCritSect *lock;
  int        result;

  (void)asyncparam;
  ASSERT(fileptr);
  if (!bytestoread) {
    if (overlapped) {
      overlapped->hEvent->Set();
    }
    if (bytesread) {
      *bytesread = 0;
      return TRUE;
    }
  } else if (!overlapped) {
    lock = &fileptr->m_lock;
    lock->Enter();
    switch (fileptr->m_type) {
      case SFILE_PLAIN:
        result = fread(buffer, 1, bytestoread, (FILE *)fileptr->m_fileptr);
        if (result >= 0) {
          if (bytesread) {
            *bytesread = result;
          }
          lock->Leave();
          return result > 0;
        }
        return FALSE;

      case SFILE_COMPRESSED:
        result = DoZRead(fileptr, buffer, bytestoread, bytesread);
        lock->Leave();
        return result;

      case SFILE_PAQ:
      case SFILE_OLD_SFILE: {
        DWORD localBytesRead;

        localBytesRead = 0;
        result = SFileReadFileEx2((HSFILE)fileptr->m_hsfile, buffer, bytestoread, &localBytesRead, NULL, 0, NULL) || localBytesRead > 0;
        if (bytesread) {
          *bytesread = localBytesRead;
        }
        lock->Leave();
        return result;
      }

      case SFILE_ZIP_FILE: {
        DWORD localBytesRead;

        localBytesRead = 0;
        result = ZipFileReadFile(fileptr->m_zipFile, buffer, bytestoread, (UINT *)&localBytesRead) || localBytesRead > 0;
        if (bytesread) {
          *bytesread = localBytesRead;
        }
        lock->Leave();
        return result;
      }

      default:
        ASSERT(0);
        lock->Leave();
        return FALSE;
    }
  } else {
    QueueReadRequest(fileptr, buffer, bytestoread, overlapped);
  }
  return TRUE;
}

DWORD APIENTRY SFile::LoadFile(LPCSTR filename, LPVOID *buffer, DWORD *bytes, DWORD extraBytes, SOVERLAPPED *overlapped) {
  return SFile::Load(NULL, filename, buffer, bytes, extraBytes, BuildDefaultOpenFlags(), overlapped);
}

DWORD APIENTRY SFile::Load(SArchive *archive, LPCSTR filename, LPVOID *buffer, DWORD *bytes, DWORD extraBytes, DWORD flags, SOVERLAPPED *overlapped) {
  SFile *file;
  BYTE  *target;
  DWORD  size;
  BOOL   ok;

  if (!SFile::OpenEx(archive, filename, flags, &file)) {
    return FALSE;
  }

  size = SFile::GetFileSize(file, NULL);
  target = (BYTE *)ALLOC(size + extraBytes);
  if (overlapped) {
    file->m_closeAfterLoad = TRUE;
  }

  ok = SFile::Read(file, target, size, bytes, overlapped, NULL);
  if (!ok) {
    SFile::Close(file);
    return FALSE;
  }

  if (extraBytes) {
    memset(target + size, 0, extraBytes);
  }
  *buffer = target;
  if (bytes) {
    *bytes = size;
  }
  if (!overlapped) {
    SFile::Close(file);
  }
  return TRUE;
}

int APIENTRY SFile::Unload(LPVOID buffer) {
  FREE(buffer);
  return TRUE;
}

DWORD APIENTRY SFile::Close(SFile *file) {
  ASSERT(file);
  ASSERT(file->m_asyncCount == 0);
  if (file->m_fileptr) {
    fclose((FILE *)file->m_fileptr);
  }
  if (file->m_hsfile) {
    SFileCloseFile((HSFILE)file->m_hsfile);
  }
  if (file->m_zipFile) {
    ZipFileCloseFile(file->m_zipFile);
  }
  if (file->m_archive) {
    if (file->m_archive->m_archive) {
      SFileCloseArchive((HSARCHIVE)file->m_archive->m_archive);
    }
    delete file->m_archive;
  }
  delete file;
  return TRUE;
}

int APIENTRY SFile::GetActualFileName(SFile *file, char *buffer, DWORD bufferchars) {
  ASSERT(file);
  if (file->m_actualname) {
    SStrCopy(buffer, file->m_actualname, bufferchars);
  } else {
    SStrCopy(buffer, file->m_filename, bufferchars);
  }
  return TRUE;
}

DWORD APIENTRY SFile::GetFileSize(SFile *file, DWORD *filesizehigh) {
  struct _stat stats;

  ASSERT(file);
  ASSERT(file->m_filename != (char *)0xdddddddd);

  switch (file->m_type) {
    case SFILE_PLAIN:
      if (!file->m_fileptr) {
        return 0;
      }
      if (filesizehigh) {
        *filesizehigh = 0;
      }
      return _fstat(_fileno((FILE *)file->m_fileptr), &stats) ? 0 : (DWORD)stats.st_size;

    case SFILE_COMPRESSED:
      return file->m_size;

    case SFILE_PAQ:
    case SFILE_OLD_SFILE:
      return SFileGetFileSize((HSFILE)file->m_hsfile, filesizehigh);

    case SFILE_ZIP_FILE:
      return ZipFileGetFileSize(file->m_zipFile);
  }
  return 0;
}

int APIENTRY SFile::GetBasePath(char *buffer, DWORD bufferchars) {
  SStrCopy(buffer, s_basepath, bufferchars);
  return TRUE;
}

int APIENTRY SFile::SetBasePath(LPCSTR path) {
  SStrCopy(s_basepath, path, MAX_PATH);
  if (*s_basepath && s_basepath[SStrLen(s_basepath) - 1] != '\\') {
    SStrPack(s_basepath, "\\", MAX_PATH);
  }
  SFileSetBasePath(path);
  return TRUE;
}

int APIENTRY SFile::SetDataPath(LPCSTR path) {
  SStrCopy(s_datapath, path, MAX_PATH);
  if (*s_datapath && s_datapath[SStrLen(s_datapath) - 1] != '\\') {
    SStrPack(s_datapath, "\\", MAX_PATH);
  }
  return TRUE;
}

int APIENTRY SFile::SetDataPathAlternate(LPCSTR path) {
  SStrCopy(s_datapath2, path, MAX_PATH);
  if (*s_datapath2 && s_datapath[SStrLen(s_datapath2) - 1] != '\\') {
    SStrPack(s_datapath2, "\\", MAX_PATH);
  }
  return TRUE;
}

int APIENTRY SFile::FileExists(LPCSTR filename) {
  char realname[MAX_PATH];
  SFILE_TYPE type;
  return FindFile(filename, realname, MAX_PATH, BuildDefaultOpenFlags(), &type);
}

DWORD APIENTRY SFile::SetFilePointer(SFile *file, LONG distancetomove, LONG *distancetomovehigh, DWORD movemethod) {
  DWORD result = 0;

  ASSERT(file);

  file->m_lock.Enter();
  switch (file->m_type) {
    case SFILE_PLAIN:
      switch (movemethod) {
        case FILE_BEGIN:
          fseek((FILE *)file->m_fileptr, distancetomove, SEEK_SET);
          break;
        case FILE_CURRENT:
          fseek((FILE *)file->m_fileptr, distancetomove, SEEK_CUR);
          break;
        case FILE_END:
          fseek((FILE *)file->m_fileptr, distancetomove, SEEK_END);
          break;
        default:
          ASSERT(0);
          break;
      }
      result = ftell((FILE *)file->m_fileptr);
      break;

    case SFILE_COMPRESSED:
      switch (movemethod) {
        case FILE_BEGIN:
          if (distancetomove < (LONG)file->m_curOffset) {
            inflateEnd(file->m_zstream);
            file->m_zstream->avail_in = 0;
            file->m_zstream->next_in = file->m_zbuffer;
            int err = inflateInit_(file->m_zstream, "1.1.3", sizeof(z_stream));
            ASSERT(err == 0);
            fseek((FILE *)file->m_fileptr, sizeof(NoPaqCompHdr), SEEK_SET);
            file->m_curOffset = 0;
          } else {
            distancetomove -= file->m_curOffset;
          }

        case FILE_CURRENT: {
          LONG skipped = 0;
          while (skipped < distancetomove) {
            BYTE  buffer[0x1000];
            DWORD bytesRead;
            DWORD amount = distancetomove - skipped;
            if (amount > sizeof(buffer)) {
              amount = sizeof(buffer);
            }
            if (!DoZRead(file, buffer, amount, &bytesRead)) {
              file->m_lock.Leave();
              return 0;
            }
            skipped += bytesRead;
          }
          break;
        }
      }
      result = file->m_curOffset;
      break;

    case SFILE_PAQ:
    case SFILE_OLD_SFILE:
      result = SFileSetFilePointer((HSFILE)file->m_hsfile, distancetomove, distancetomovehigh, movemethod);
      break;

    case SFILE_ZIP_FILE:
      result = ZipFileSetFilePointer(file->m_zipFile, distancetomove, movemethod);
      break;

    default:
      ASSERT(0);
      break;
  }
  file->m_lock.Leave();
  return result;
}

int APIENTRY SFile::EnableDirectAccess(DWORD access) {
  s_directaccess = access;
  SFileEnableDirectAccess(access);
  return TRUE;
}

void APIENTRY SFile::DisableSFileCheckDisk() {
  s_bSFileCheckDisk = false;
}

void APIENTRY SFile::CreateOverlapped(SOVERLAPPED *overlapped) {
  ASSERT(overlapped);
  overlapped->hEvent = NEW(SEvent)(TRUE, FALSE);
}

void APIENTRY SFile::DestroyOverlapped(SOVERLAPPED *overlapped) {
  ASSERT(overlapped);
  if (overlapped->hEvent) {
    delete overlapped->hEvent;
    overlapped->hEvent = NULL;
  }
}

void APIENTRY SFile::ResetOverlapped(SOVERLAPPED *overlapped) {
  ASSERT(overlapped);
  overlapped->hEvent->Reset();
}

void APIENTRY SFile::WaitOverlapped(SOVERLAPPED *overlapped) {
  ASSERT(overlapped);
  overlapped->hEvent->Wait(INFINITE);
}

int APIENTRY SFile::PollOverlapped(SOVERLAPPED *overlapped) {
  ASSERT(overlapped);
  return overlapped->hEvent->Wait(0) == WAIT_OBJECT_0;
}

void SFile::Destroy() {
  s_readQueueLock.Enter();
  s_exitReadThread = TRUE;
  s_readQueueEvent.Set();
  s_readQueueLock.Leave();
  if (s_readThreadInitialized && s_readThread.Wait(5000) != WAIT_OBJECT_0) {
    SOutputDebugString("SFile read thread did not exit");
  }
  s_fileMap.Clear();
  s_findFileHashInitialized = false;
}

int APIENTRY SFile::OpenArchive(LPCSTR archivename, int priority, DWORD flags, SArchive **handle) {
  LPCSTR dot;
  int    result;

  *handle = NEW(SArchive);
  (*handle)->m_archive = NULL;
  dot = SStrChrR(archivename, '.');
  if (dot && !SStrCmpI(dot, ".mpq", INT_MAX)) {
    (*handle)->m_type = SARCHIVE_MPQ;
    result = SFileOpenArchive(archivename, priority, flags, (HSARCHIVE *)&(*handle)->m_archive);
  } else {
    (*handle)->m_type = SARCHIVE_ZIP;
    (*handle)->m_archive = (LPVOID)ZipFileOpenArchive(archivename);
    result = (*handle)->m_archive != NULL;
  }
  if (!result) {
    delete *handle;
    *handle = NULL;
  }
  return result;
}

int APIENTRY SFile::CloseArchive(SArchive *archive) {
  int result;

  ASSERT(archive);
  if (archive->m_type == SARCHIVE_ZIP) {
    result = ZipFileCloseArchive((DWORD_PTR)archive->m_archive);
  } else {
    result = SFileCloseArchive((HSARCHIVE)archive->m_archive);
  }
  delete archive;
  return result;
}

int APIENTRY SFile::GetMD5(SFile *file, MD5 &sum) {
  ASSERT(file);
  switch (file->m_type) {
    case SFILE_PLAIN:
      return FALSE;
    case SFILE_COMPRESSED:
    case SFILE_PAQ:
    case SFILE_OLD_SFILE:
    case SFILE_ZIP_FILE:
      if (file->m_haveMD5) {
        sum = file->m_md5;
        return TRUE;
      }
      break;
  }
  return FALSE;
}

int APIENTRY SFile::List(SArchive *archive, int (*cb)(LPCSTR filename, LPVOID param), LPVOID param) {
  ASSERT(archive);
  switch (archive->m_type) {
    case SARCHIVE_ZIP:
      return ZipFileList((DWORD_PTR)archive->m_archive, cb, param);
    case SARCHIVE_MPQ: {
      BYTE *list;
      DWORD size;
      if (SFile::Load(archive, "(listfile)", (LPVOID *)&list, &size, 0, 0, NULL)) {
        BYTE  line[MAX_PATH];
        BYTE *end = list + size;
        BYTE *cursor = list;
        BYTE *output = line;
        line[0] = 0;
        while (cursor < end) {
          if (*cursor == '\r' || *cursor == '\n') {
            *output = 0;
            if (line[0]) {
              LPCSTR extension = SStrChrR((LPCSTR)line, '.');
              if ((!extension || SStrCmpI(extension, ".md5", INT_MAX)) && !cb((LPCSTR)line, param)) {
                break;
              }
              output = line;
            }
          } else if (output < line + sizeof(line) - 1) {
            *output++ = *cursor;
          }
          ++cursor;
        }
        SFile::Unload(list);
        return TRUE;
      }
      break;
    }
  }
  return FALSE;
}
