#ifndef WOW_SOURCE_UI_CONTAINERFRAME_H
#define WOW_SOURCE_UI_CONTAINERFRAME_H

#include "ObjectMgrClient/ObjectMgrClient.h"

class CGContainerInfo {
 public:
  static void    EnterWorld();
  static void    LeaveWorld();
  static void    UpdateContainers();
  static void    UpdateContents(WOWGUID guid);
  static void    UpdateCooldowns();
  static WOWGUID GetContainer(INT index) {
    if (index < sizeof(m_containers) / sizeof(m_containers[0])) {
      return m_containers[index];
    }
    return 0;
  }
  static void OpenContainer(WOWGUID container);
  static void UpdateItem(WOWGUID item);

 protected:
  static WOWGUID m_containers[10];
};

#endif
