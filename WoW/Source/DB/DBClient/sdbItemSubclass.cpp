#include "DBClient.h"
#include <WowConst.h>
#include <WowSvcs/WowSvcsClient/ClientServices.h>

#include "AutoCode/ItemSubClassRec.h"

#include <string.h>
#include <storm.h>
#include <stpl.h>

const int NUM_ITEMCLASSES = 16;

static TSFixedArray<const ItemSubClassRec *> s_itemSubClassList[NUM_ITEMCLASSES];

void SDBItemSubclassInitialize() {
  int counts[NUM_ITEMCLASSES];
  int i;

  for (i = 0; i < NUM_ITEMCLASSES; ++i) {
    counts[i] = 0;
  }

  for (i = 0; i < g_itemSubClassDB.GetNumRecords(); ++i) {
    const ItemSubClassRec *rec = g_itemSubClassDB.GetRecordByIndex(i);

    if (rec->m_classID >= 0) {
      ASSERT(rec->m_classID < NUM_ITEMCLASSES);

      if (counts[rec->m_classID] <= rec->m_subClassID) {
        counts[rec->m_classID] = rec->m_subClassID + 1;
      }
    }
  }

  for (i = 0; i < sizeof(s_itemSubClassList) / sizeof(s_itemSubClassList[0]); ++i) {
    s_itemSubClassList[i].SetCount(counts[i]);
  }

  for (i = 0; i < g_itemSubClassDB.GetNumRecords(); ++i) {
    const ItemSubClassRec *rec = g_itemSubClassDB.GetRecordByIndex(i);

    if (rec->m_classID >= 0) {
      ASSERT(s_itemSubClassList[rec->m_classID].Count() > (uint)rec->m_subClassID);
      s_itemSubClassList[rec->m_classID][rec->m_subClassID] = rec;
    }
  }
}

void SDBItemSubclassDestroy() {
}

const ItemSubClassRec *SDBItemSubclassGetSubClassRec(UINT classID, UINT subClassID) {
  if (classID >= NUM_ITEMCLASSES) {
    return NULL;
  }

  if (subClassID >= s_itemSubClassList[classID].Count()) {
    return NULL;
  }

  return s_itemSubClassList[classID][subClassID];
}
