#pragma once

#include "GxuLight.h"
#include <storm.h>
#include <stpl.h>

struct CGxuLight;
struct CLightList;

class CGxuLightLink {
 public:
  CGxuLight  *m_light;
  CLightList *m_list;
  float       m_fitness;
  LINKDECLEX(CGxuLightLink, m_lightLink);
  LINKDECLEX(CGxuLightLink, m_listLink);
};

struct CLightList : public TSHashObject<CLightList, HASHKEY_DWORD> {
  LISTDECLEX(CGxuLightLink, m_listLink, m_links);

  CLightList() {
  }

  static LISTDECLEX(CGxuLightLink, m_listLink, s_dirLightList);
  static TSHashTableReuse<CLightList, HASHKEY_DWORD, 1> s_lightHashTable;
};
