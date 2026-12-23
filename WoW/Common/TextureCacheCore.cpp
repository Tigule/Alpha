#include <Base/Base.h>
#include <Frame/CSimpleTop.h>
#include <Frame/CSimpleModel.h>
#include <WowConst.h>
#include "UIUtil/Camera.h"
#include "UIUtil/InputControl.h"
#include "UIUtil/Tooltip.h"
#include "Object/Object.h"
#include <MapDefs.h>
#include <WorldClient/World.h>
#include "Ui/GameUI.h"

#include "TextureCacheCore.h"

#include <Base/Status.h>
#include <Os/OsTime.h>

#include <new.h>
#include <stpl.h>

enum CACHEMODE {
  CACHEMODE_NONE = 0,
  CACHEMODE_SIZE = 1,
  CACHEMODE_ENTRIES = 2,
  CACHEMODE_TIME = 3,
  NUM_CACHEMODES = 4
};

struct CACHEENTRY : public TSHashObject<CACHEENTRY, HASHKEY_STRI>, public CHandleObject {
  LINKDECLEX(CACHEENTRY, m_cacheLink);
  HTEXTURE       m_texture;
  TEXTUREINFO    m_textureInfo;
  UINT           m_size;
  UINT           m_expireTime;
  int            m_uncached;
  HMIPPEDTEXTURE m_selfReference;

  CACHEENTRY() : m_texture(NULL), m_size(0), m_expireTime(0), m_uncached(0) {
  }

  virtual ~CACHEENTRY() {
    if (m_texture) {
      HandleClose(m_texture);
    }

    m_texture = NULL;
  }

  BOOL IsInUse() const {
    return GetRefCount() > 1;
  }
};

class CACHEOBJECT : public CHandleObject {
  friend HTEXTURECACHE TextureCacheCreateSizeCache(UINT cacheSize);
  friend HTEXTURECACHE TextureCacheCreateInstanceCache(UINT instances);
  friend HTEXTURECACHE TextureCacheCreatTimeCache(UINT milliSeconds);

 public:
  void           PurgeTextureCache();
  HMIPPEDTEXTURE GetTexture(LPCSTR fileName, TEXTUREINFO *info);
  CACHEOBJECT();
  virtual        ~CACHEOBJECT();

 protected:
  LISTDECLEX(CACHEENTRY, m_cacheLink, m_LRUList);
  TSHashTable<CACHEENTRY, HASHKEY_STRI> m_cacheTable;
  UINT                                  m_cacheSize;
  UINT                                  m_currentCacheSize;
  CACHEMODE                             m_cacheMode;
  UINT                                  m_cacheEntries;
  UINT                                  m_cacheTime;
};

void CACHEOBJECT::PurgeTextureCache() {
  CACHEENTRY *curr;
  CACHEENTRY *next;

  switch (m_cacheMode) {
    case CACHEMODE_SIZE:
      next = m_LRUList.Tail();
      while (TRUE) {
        curr = next;
        if (!curr || m_currentCacheSize <= m_cacheSize)
          break;
        next = m_LRUList.Prev(curr);
        if (curr->IsInUse())
          continue;

        m_currentCacheSize -= curr->m_size;
        ASSERT(curr->m_selfReference);
        HandleClose(curr->m_selfReference);
      }
      break;

    case CACHEMODE_ENTRIES: {
      UINT entriesFound;

      next = m_LRUList.Head();
      entriesFound = 0;
      while (TRUE) {
        curr = next;
        if (!curr || m_currentCacheSize <= m_cacheSize)
          break;
        next = m_LRUList.Next(curr);
        if (curr->IsInUse())
          continue;

        if (entriesFound >= m_cacheEntries) {
          m_currentCacheSize -= curr->m_size;
          ASSERT(curr->m_selfReference);
          HandleClose(curr->m_selfReference);
        } else {
          ++entriesFound;
        }
      }
      break;
    }

    case CACHEMODE_TIME: {
      UINT currentTime;

      next = m_LRUList.Head();
      currentTime = OsGetAsyncTimeMs();
      while (TRUE) {
        curr = next;
        if (!curr || m_currentCacheSize <= m_cacheSize)
          break;
        next = m_LRUList.Next(curr);
        if (curr->IsInUse())
          continue;

        if (currentTime >= curr->m_expireTime) {
          m_currentCacheSize -= curr->m_size;
          ASSERT(curr->m_selfReference);
          HandleClose(curr->m_selfReference);
        }
      }
      break;
    }

    default:
      ASSERT(!"Error, unrecognized cache mode!");
      break;
  }
}

CACHEOBJECT::CACHEOBJECT() : m_cacheSize(0x00100000), m_currentCacheSize(0), m_cacheMode(CACHEMODE_NONE) {
}

CACHEOBJECT::~CACHEOBJECT() {
  SAFEITERATELIST(CACHEENTRY, m_cacheTable, curr) {
    HandleClose(curr->m_selfReference);
  }
}

HMIPPEDTEXTURE CACHEOBJECT::GetTexture(LPCSTR fileName, TEXTUREINFO *info) {
  CACHEENTRY *object;
  char        altFileName[0x104];

  ASSERT(fileName);
  ASSERT(info);

  object = m_cacheTable.Ptr(fileName);
  if (object) {
    m_LRUList.LinkNode(object, LIST_HEAD, 0);
    object->m_expireTime = OsGetAsyncTimeMs() + m_cacheTime;
    *info = object->m_textureInfo;
    return CREATEHANDLE(HMIPPEDTEXTURE, object);
  }

  object = m_cacheTable.New(fileName, 0, 0);

  CStatus status;

  object->m_texture = TextureLoadImage(fileName);
  if (!object->m_texture) {
    TEXFILETYPE fileType = TextureDiscoverFileType(fileName);

    TexturePickAlternateFilename(fileName, fileType, altFileName, sizeof(altFileName));
    object->m_texture = TextureLoadImage(altFileName);
  }

  if (!object->m_texture) {
    m_cacheTable.Delete(fileName);
    return NULL;
  }

  m_LRUList.LinkNode(object, LIST_HEAD, 0);
  object->m_expireTime = OsGetAsyncTimeMs() + m_cacheTime;
  object->m_size = 0x7FFF;
  m_currentCacheSize += object->m_size;
  object->m_selfReference = CREATEHANDLE(HMIPPEDTEXTURE, object);
  ASSERT(object->m_selfReference);
  *info = object->m_textureInfo;
  return (HMIPPEDTEXTURE)HandleDuplicate(object->m_selfReference);
}

HTEXTURECACHE TextureCacheCreateSizeCache(UINT cacheSize) {
  LPVOID       storage;
  CACHEOBJECT *cacheObject;

  if (!cacheSize) {
    return NULL;
  }

  storage = SMemAlloc(sizeof(CACHEOBJECT), "HTEXTURECACHE", SERR_LINECODE_OBJECT, 0);
  cacheObject = storage ? new (storage) CACHEOBJECT : 0;
  if (!cacheObject) {
    return NULL;
  }

  cacheObject->m_cacheSize = cacheSize;
  cacheObject->m_cacheMode = CACHEMODE_SIZE;
  return CREATEHANDLE(HTEXTURECACHE, cacheObject);
}

HTEXTURECACHE TextureCacheCreateInstanceCache(UINT instances) {
  LPVOID       storage;
  CACHEOBJECT *cacheObject;

  if (!instances) {
    return NULL;
  }

  storage = SMemAlloc(sizeof(CACHEOBJECT), "HTEXTURECACHE", SERR_LINECODE_OBJECT, 0);
  cacheObject = storage ? new (storage) CACHEOBJECT : 0;
  if (!cacheObject) {
    return NULL;
  }

  cacheObject->m_cacheEntries = instances;
  cacheObject->m_cacheMode = CACHEMODE_ENTRIES;
  return CREATEHANDLE(HTEXTURECACHE, cacheObject);
}

HTEXTURECACHE TextureCacheCreatTimeCache(UINT milliSeconds) {
  LPVOID       storage;
  CACHEOBJECT *cacheObject;

  if (!milliSeconds) {
    return NULL;
  }

  storage = SMemAlloc(sizeof(CACHEOBJECT), "HTEXTURECACHE", SERR_LINECODE_OBJECT, 0);
  cacheObject = storage ? new (storage) CACHEOBJECT : 0;
  if (!cacheObject) {
    return NULL;
  }

  cacheObject->m_cacheTime = milliSeconds;
  cacheObject->m_cacheMode = CACHEMODE_TIME;
  return CREATEHANDLE(HTEXTURECACHE, cacheObject);
}

HMIPPEDTEXTURE TextureCacheGetTexture(HTEXTURECACHE cache, LPCSTR fileName, TEXTUREINFO *info) {
  CACHEOBJECT *cacheObject = (CACHEOBJECT *)cache;

  VALIDATEBEGIN;
  VALIDATE(cache);
  VALIDATE(fileName);
  VALIDATE(info);
  VALIDATEEND;

  cacheObject->PurgeTextureCache();
  return cacheObject->GetTexture(fileName, info);
}

const MipBits *TextureCacheGetImage(HMIPPEDTEXTURE texture) {
  CACHEENTRY *object = (CACHEENTRY *)texture;

  if (!object) {
    return NULL;
  }

  return TextureGetMips(object->m_texture, 1);
}

BOOL TextureCacheGetInfo(HMIPPEDTEXTURE texture, TEXTUREINFO &info, BOOL bForce) {
  CACHEENTRY *object = (CACHEENTRY *)texture;

  if (!object) {
    return FALSE;
  }

  if (!object->m_textureInfo.width) {
    if (!TextureGetInfo(
            object->m_texture, object->m_textureInfo.width, object->m_textureInfo.height, object->m_textureInfo.format, object->m_textureInfo.opaque,
            object->m_textureInfo.alphaBits, bForce
        ))
    {
      return FALSE;
    }

    object->m_textureInfo.levels = TextureCalcMipCount(object->m_textureInfo.width, object->m_textureInfo.height);
  }

  info = object->m_textureInfo;
  return TRUE;
}

HMIPPEDTEXTURE TextureCacheAllocUncachedImage(EGxTexFormat format, UINT width, UINT height, TEXTUREINFO *textureInfo) {
  CACHEENTRY *newObj;

  ASSERT(!( width & ( width - 1 ) ));
  ASSERT(!( height & ( height - 1 ) ));
  ASSERT(format < GxTexFormats_Last);
  ASSERT(textureInfo);

  newObj = NEWHANDLE(HMIPPEDTEXTURE, CACHEENTRY);
  ASSERT(newObj);

  newObj->m_texture = TextureAllocImage(format, width, height);
  newObj->m_textureInfo.width = width;
  newObj->m_textureInfo.height = height;
  newObj->m_textureInfo.levels = TextureCalcMipCount(width, height);
  newObj->m_textureInfo.format = format;
  newObj->m_uncached = 1;
  *textureInfo = newObj->m_textureInfo;

  return CREATEHANDLE(HMIPPEDTEXTURE, newObj);
}
