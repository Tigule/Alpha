#ifndef WOW_SOURCE_UI_TABARDCREATIONFRAME_H
#define WOW_SOURCE_UI_TABARDCREATIONFRAME_H

class CGTabardCreationFrame {
 public:
  static void EnterWorld();
  static void LeaveWorld();
  static void Open(const WOWGUID &vendor);
  static void Close();
  static void ClearVendor() {
    m_vendor = 0;
  }
  static WOWGUID GetVendor() {
    return m_vendor;
  }

 private:
  static WOWGUID m_vendor;
};

#endif
