#include "CGxDeviceD3d.h"

static const char s_WndClassName[] = "GxWindowClassD3d";

CGxDeviceD3d *CGxDeviceD3d::m_thisDevice;

const _D3DFORMAT CGxDeviceD3d::s_GxFormatToD3dFormat[CGxFormat::Formats_Last] = {D3DFMT_R5G6B5, D3DFMT_X8R8G8B8, D3DFMT_A8R8G8B8, D3DFMT_A2R10G10B10,
                                                                                 D3DFMT_D16,    D3DFMT_D24X8,    D3DFMT_D24S8,    D3DFMT_D32};

LRESULT CALLBACK CGxDeviceD3d::WindowProcD3d(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
  CGxDeviceD3d *device = (CGxDeviceD3d *)GetWindowLongPtrA(hWnd, GWLP_USERDATA);

  switch (uMsg) {
    case WM_CREATE:
      SetWindowLongPtrA(hWnd, GWLP_USERDATA, (LONG_PTR)(((CREATESTRUCTA *)lParam)->lpCreateParams));
      return 0;

    case WM_ERASEBKGND:
      return 0;

    case WM_PAINT: {
      PAINTSTRUCT ps;
      BeginPaint(hWnd, &ps);
      EndPaint(hWnd, &ps);
      return 0;
    }

    case WM_SIZE: {
      NTempest::CRect rect;
      rect.t = 0.0f;
      rect.l = 0.0f;
      rect.b = HIWORD(lParam);
      rect.r = LOWORD(lParam);

      long sizeCode = 0;
      if (wParam == SIZE_MINIMIZED) {
        sizeCode = 1;
      } else if (wParam == SIZE_MAXHIDE) {
        sizeCode = 2;
      }
      device->DeviceWM(GxWM_Size, (LONG_PTR)&rect, sizeCode);
      break;
    }

    case WM_DISPLAYCHANGE: {
      NTempest::CRect rect;
      rect.t = 0.0f;
      rect.l = 0.0f;
      rect.b = HIWORD(lParam);
      rect.r = LOWORD(lParam);
      device->DeviceWM(GxWM_DisplayChange, (LONG_PTR)&rect, 0);
      break;
    }

    case WM_SYSCOMMAND:
      switch (wParam) {
        case SC_SCREENSAVE:
        case SC_MONITORPOWER:
          return 0;
      }
      break;
  }

  if (device && device->m_windowProc) {
    return device->m_windowProc(hWnd, uMsg, wParam, lParam);
  } else {
    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
  }
}

static WORD WindowClassCreate() {
  HINSTANCE   instance = GetModuleHandleA(0);
  WNDCLASSEXA wc;

  memset(&wc, 0, sizeof(wc));
  wc.cbSize = sizeof(wc);
  wc.style = CS_OWNDC;
  wc.lpfnWndProc = CGxDeviceD3d::WindowProcD3d;
  wc.hInstance = instance;
  wc.lpszClassName = s_WndClassName;
  wc.hIcon = (HICON)LoadImageA(instance, "BlizzardIcon.ico", IMAGE_ICON, 0, 0, LR_DEFAULTSIZE);
  wc.hCursor = LoadCursorA(instance, "BlizzardCursor.cur");
  if (!wc.hCursor) {
    wc.hCursor = LoadCursorA(instance, IDC_ARROW);
  }

  return RegisterClassExA(&wc);
}

static HWND WindowCreate(CGxDeviceD3d *dev, const CGxFormat &format) {
  HINSTANCE instance = GetModuleHandleA(0);
  DWORD style = format.window ? WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_CLIPSIBLINGS : WS_POPUP | WS_SYSMENU | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
  CGxFormat fmt = format;

  if (!fmt.size.x) {
    fmt.size.x = CW_USEDEFAULT;
  }
  if (!fmt.size.y) {
    fmt.size.y = CW_USEDEFAULT;
  }

  HWND window = CreateWindowExA(
      WS_EX_APPWINDOW, s_WndClassName, "A game in progress", style, fmt.pos.x, fmt.pos.y, fmt.size.x, fmt.size.y, 0, 0, instance, dev
  );
  ShowWindow(window, SW_SHOWNORMAL);
  return window;
}

static void WindowDestroy(HWND &hwnd) {
  DestroyWindow(hwnd);
  hwnd = NULL;
}

static void WindowClassDestroy(WORD &hClass) {
  UnregisterClassA((LPCSTR)hClass, GetModuleHandleA(0));
  hClass = 0;
}

CGxDeviceD3d::CGxDeviceD3d() {
  m_api = GxApi_Direct3d;
  m_hwnd = NULL;
  m_d3dLib = NULL;
  m_d3d = NULL;
  m_d3dDevice = NULL;
  m_d3dIsHwDevice = 0;
  m_d3dNeedsReset = FALSE;
  m_caps.m_colorFormat = GxCF_argb;
  memset(m_IB, 0, sizeof(m_IB));
  m_primType = GxPrims_Last;
  m_primIndexCount = 0;
  m_windowVisible = FALSE;
  memset(&m_desktopDisplayMode, 0, sizeof(m_desktopDisplayMode));
  m_deviceSupports32BitTextures = 0;

  ASSERT(m_thisDevice == 0);
  m_thisDevice = this;

  memset(m_deviceState, 0xFF, sizeof(m_deviceState));
  memset(m_texEnable, 0, sizeof(m_texEnable));
  m_processedVertexPtrs = FALSE;
  m_processedIndexPtrs = FALSE;
  m_rttColorSurface = NULL;
  m_rttDepthSurface = NULL;
  m_defColorSurface = NULL;
  m_defDepthSurface = NULL;
}

CGxDeviceD3d::~CGxDeviceD3d() {
  m_thisDevice = NULL;
}

BOOL CGxDeviceD3d::ILoadD3dLib(HINSTANCE &d3dLib, IDirect3D9 *&d3d) {
  typedef IDirect3D9 *(WINAPI * D3dCreateProc)(UINT);

  D3dCreateProc d3dCreateProc;

  d3dLib = NULL;
  d3d = NULL;

  d3dLib = LoadLibraryA("d3d9.dll");
  if (!d3dLib) {
    Log("CGxDeviceD3d::ILoadD3dLib(): unable to LoadLibrary()");
    goto finallylabel;
  }

  d3dCreateProc = (D3dCreateProc)GetProcAddress(d3dLib, "Direct3DCreate9");
  if (!d3dCreateProc) {
    Log("CGxDeviceD3d::ILoadD3dLib(): unable to GetProcAddress()");
    goto finallylabel;
  }

  d3d = d3dCreateProc(D3D_SDK_VERSION);
  if (!d3d) {
    Log("CGxDeviceD3d::ILoadD3dLib(): unable to d3dCreateProc()");
    goto finallylabel;
  }

  return TRUE;

finallylabel:
  IUnloadD3dLib(d3dLib, d3d);
  return FALSE;
}

void CGxDeviceD3d::IUnloadD3dLib(HINSTANCE &d3dLib, IDirect3D9 *&d3d) {
  if (d3d) {
    d3d->Release();
    d3d = NULL;
  }
  if (d3dLib) {
    FreeLibrary(d3dLib);
    d3dLib = NULL;
  }
}

void CGxDeviceD3d::ISetCaps() {
  m_caps.m_numTmus = m_d3dCaps.MaxSimultaneousTextures < 4 ? m_d3dCaps.MaxSimultaneousTextures : 4;
  m_caps.m_pixelCenterOnEdge = 0;
  m_caps.m_texelCenterOnEdge = 1;
  m_caps.m_maxTextureSize = m_d3dCaps.MaxTextureWidth <= 0x200 ? m_d3dCaps.MaxTextureWidth : 0x200;
  m_caps.m_texOpAdd = (m_d3dCaps.TextureOpCaps >> 6) & 1;
  m_caps.m_texOpMod2X = (m_d3dCaps.TextureOpCaps & 5) != 0;
  m_caps.m_maxIndex = m_d3dCaps.MaxVertexIndex;
  m_caps.m_texFilterTrilinear = (m_d3dCaps.TextureFilterCaps >> 17) & 1;
  m_caps.m_texFilterAnisotropic = (m_d3dCaps.TextureFilterCaps >> 10) & 1;
  m_caps.m_maxTexAnisotropy = m_d3dCaps.MaxAnisotropy;
  if (m_caps.m_texFilterAnisotropic && m_caps.m_maxTexAnisotropy < 2) {
    m_caps.m_texFilterAnisotropic = 0;
  }
  m_caps.m_depthBias = (m_d3dCaps.RasterCaps >> 26) & 1;
  m_caps.m_mipMapLodBias = (m_d3dCaps.RasterCaps >> 13) & 1;

  if (m_d3dCaps.PixelShaderVersion == 0xFFFF0200) {
    m_caps.m_pixelShaderTarget = CGxPixelShader::Target_ps_2_0;
  } else if (m_d3dCaps.PixelShaderVersion == 0xFFFF0104) {
    m_caps.m_pixelShaderTarget = CGxPixelShader::Target_ps_1_3;
  } else if (m_d3dCaps.PixelShaderVersion == 0xFFFF0103) {
    m_caps.m_pixelShaderTarget = CGxPixelShader::Target_ps_1_3;
  } else if (m_d3dCaps.PixelShaderVersion == 0xFFFF0102) {
    m_caps.m_pixelShaderTarget = CGxPixelShader::Target_ps_1_2;
  } else if (m_d3dCaps.PixelShaderVersion == 0xFFFF0101) {
    m_caps.m_pixelShaderTarget = CGxPixelShader::Target_ps_1_1;
  } else {
    m_caps.m_pixelShaderTarget = CGxPixelShader::Target_gx;
  }

  m_deviceSupports32BitTextures = ICheckTextureFormat(0, D3DFMT_A8R8G8B8);
  m_caps.m_texFmtDxt = ICheckTextureFormat(0, s_GxTexFmtToD3dFmt[GxTex_Dxt1]) && ICheckTextureFormat(0, s_GxTexFmtToD3dFmt[GxTex_Dxt3]) &&
                       ICheckTextureFormat(0, s_GxTexFmtToD3dFmt[GxTex_Dxt5]);
  if (m_d3dCaps.Caps2 & 0x40000000) {
    m_caps.m_generateMipMaps =
        ICheckTextureFormat(D3DUSAGE_AUTOGENMIPMAP, s_GxTexFmtToD3dFmt[GxTex_Argb8888]) &&
        ICheckTextureFormat(D3DUSAGE_AUTOGENMIPMAP, s_GxTexFmtToD3dFmt[GxTex_Argb4444]) &&
        ICheckTextureFormat(D3DUSAGE_AUTOGENMIPMAP, s_GxTexFmtToD3dFmt[GxTex_Argb1555]) &&
        ICheckTextureFormat(D3DUSAGE_AUTOGENMIPMAP, s_GxTexFmtToD3dFmt[GxTex_Rgb565]);
  }
  m_caps.m_rttFormat[GxTex_Argb8888] = ICheckTextureFormat(D3DUSAGE_RENDERTARGET, s_GxTexFmtToD3dFmt[GxTex_Argb8888]);
  m_caps.m_rttFormat[GxTex_Rgb565] = ICheckTextureFormat(D3DUSAGE_RENDERTARGET, s_GxTexFmtToD3dFmt[GxTex_Rgb565]);
}

BOOL CGxDeviceD3d::ICreateD3d() {
  if (!ILoadD3dLib(m_d3dLib, m_d3d)) {
    goto finallylabel;
  }

  if (m_d3d->GetDeviceCaps(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, &m_d3dCaps) < 0) {
    goto finallylabel;
  }

  if (m_desktopDisplayMode.Format == D3DFMT_UNKNOWN) {
    D3DDISPLAYMODE oldDisplayMode;
    if (m_d3d->GetAdapterDisplayMode(D3DADAPTER_DEFAULT, &oldDisplayMode) < 0) {
      goto finallylabel;
    }
    m_desktopDisplayMode = oldDisplayMode;
  }

  return TRUE;

finallylabel:
  IDestroyD3d();
  return FALSE;
}

void CGxDeviceD3d::IDestroyD3d() {
  IDestroyD3dDevice();
  IUnloadD3dLib(m_d3dLib, m_d3d);
}

BOOL CGxDeviceD3d::ICheckTextureFormat(DWORD usage, _D3DFORMAT textureFormat) {
  return m_d3d->CheckDeviceFormat(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, m_devAdapterFormat, usage, D3DRTYPE_TEXTURE, textureFormat) == 0;
}

BOOL CGxDeviceD3d::IAllocBuffers() {
  for (UINT format = 0; format != GxVertexBufferFormats_Last; ++format) {
    ICreateBuffers((EGxVertexBufferFormat)format, 0x4000, m_VBL[GxBWF_Dynamic][format], 0xC000, m_IB[GxBWF_Dynamic][0]);

    if (!m_VBL[GxBWF_Dynamic][format].m_vbList.Count() || !m_IB[GxBWF_Dynamic][0]) {
      return FALSE;
    }

    for (int frequency = GxBWF_Low; frequency <= GxBWF_Medium; ++frequency) {
      BufReserve(
          (EGxBufWriteFreq)frequency, (EGxVertexBufferFormat)format, m_VBReserve[frequency][format],
          m_IBReserve[frequency][format]
      );
    }
  }

  return TRUE;
}

BOOL CGxDeviceD3d::ICreateD3dDevice(const CGxFormat &format) {
  bool hwTnL = format.hwTnL;
  if (hwTnL && !(m_d3dCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT)) {
    hwTnL = false;
  }
  m_d3dIsHwDevice = hwTnL;

  D3DPRESENT_PARAMETERS d3dpp;
  ISetPresentParms(d3dpp, format);

  long result = m_d3d->CreateDevice(
      D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, m_hwnd,
      hwTnL ? D3DCREATE_FPU_PRESERVE | D3DCREATE_HARDWARE_VERTEXPROCESSING : D3DCREATE_FPU_PRESERVE | D3DCREATE_SOFTWARE_VERTEXPROCESSING, &d3dpp,
      &m_d3dDevice
  );
  if (result < 0) {
    switch (result) {
      case D3DERR_DRIVERINTERNALERROR:
        Log("CGxDeviceD3d::ICreateD3dDevice(): D3D CreateDevice failure: Driver internal error");
        break;
      case D3DERR_OUTOFVIDEOMEMORY:
        Log("CGxDeviceD3d::ICreateD3dDevice(): D3D CreateDevice failure: Direct3D does not have enough display memory to perform the operation");
        break;
      case D3DERR_NOTAVAILABLE:
        Log("CGxDeviceD3d::ICreateD3dDevice(): D3D CreateDevice failure: This device does not support the queried technique");
        break;
      case D3DERR_INVALIDCALL:
        Log("CGxDeviceD3d::ICreateD3dDevice(): D3D CreateDevice failure: Invalid call");
        break;
    }
    m_d3dDevice = NULL;
    return FALSE;
  }

  m_devDepthFormat = d3dpp.AutoDepthStencilFormat;
  m_devAdapterFormat = d3dpp.BackBufferFormat;
  if (!IAllocBuffers()) {
    IDestroyD3dDevice();
    return FALSE;
  }

  ISetCaps();
  Log(m_caps);
  IStateSetD3DDefaults();
  DeviceSetGamma(m_gammaRamp);
  return TRUE;
}

void CGxDeviceD3d::IDestroyD3dDevice() {
  IReleaseD3dResources(1);
  if (m_d3dDevice) {
    m_d3dDevice->Release();
    m_d3dDevice = NULL;
  }
}

void CGxDeviceD3d::ISetPresentParms(D3DPRESENT_PARAMETERS &d3dpp, const CGxFormat &format) {
  memset(&d3dpp, 0, sizeof(d3dpp));

  if (format.window) {
    D3DDISPLAYMODE currMode;
    if (m_d3d->GetAdapterDisplayMode(D3DADAPTER_DEFAULT, &currMode) < 0) {
      ASSERT(0);
      currMode.Format = m_desktopDisplayMode.Format;
    }
    d3dpp.Windowed = TRUE;
    d3dpp.BackBufferFormat = currMode.Format;
    d3dpp.FullScreen_RefreshRateInHz = 0;
  } else {
    d3dpp.BackBufferWidth = format.size.x;
    d3dpp.BackBufferHeight = format.size.y;
    d3dpp.BackBufferFormat = s_GxFormatToD3dFormat[format.colorFormat];
    d3dpp.BackBufferCount = 1;
    d3dpp.FullScreen_RefreshRateInHz = format.refreshRate;
  }

  d3dpp.hDeviceWindow = m_hwnd;
  d3dpp.SwapEffect = D3DSWAPEFFECT_DISCARD;
  d3dpp.EnableAutoDepthStencil = TRUE;
  d3dpp.AutoDepthStencilFormat = s_GxFormatToD3dFormat[format.depthFormat];
  d3dpp.Flags = D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
  d3dpp.PresentationInterval = format.vsync ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;
}

void CGxDeviceD3d::IReleaseD3dResources(int freeTextures) {
  for (UINT i = 0; i < 8; ++i) {
    StateD3dLight state;
    state.which = -1;
    state.chkSum = 0;
    m_d3dStatesLight[i] = state;
  }

  ITexForceRecreation(freeTextures);
  IShaderForceRecreation(freeTextures);

  ITERATELIST(CGxBuf, m_bufList, buf) {
    ((CGxBufD3d *)buf)->Release();
  }

  for (UINT frequency = 0; frequency < 4; ++frequency) {
    for (UINT format = 0; format < GxVertexBufferFormats_Last; ++format) {
      m_VBL[frequency][format].Release();
      if (m_IB[frequency][format]) {
        DEL(m_IB[frequency][format]);
        m_IB[frequency][format] = NULL;
      }
    }
  }

  memset(m_deviceState, 0xFF, sizeof(m_deviceState));

  if (m_defColorSurface) {
    m_defColorSurface->Release();
    m_defColorSurface = NULL;
  }
  if (m_defDepthSurface) {
    m_defDepthSurface->Release();
    m_defDepthSurface = NULL;
  }
  if (m_rttColorSurface) {
    m_rttColorSurface->Release();
    m_rttColorSurface = NULL;
  }
  if (m_rttDepthSurface) {
    m_rttDepthSurface->Release();
    m_rttDepthSurface = NULL;
  }
}

BOOL CGxDeviceD3d::DeviceCreate(GXWINDOWPROC windowProc, const CGxFormat &format) {
  m_ownhwnd = 1;

  HDC hDC = GetDC(0);
  if (GetDeviceGammaRamp(hDC, &m_systemGammaRamp)) {
    if (&m_gammaRamp != &m_systemGammaRamp) {
      m_gammaRamp = m_systemGammaRamp;
    }
  }
  ReleaseDC(0, hDC);

  m_hwndClass = WindowClassCreate();
  if (!m_hwndClass) {
    goto finallylabel;
  }

  if (!ICreateD3d()) {
    goto finallylabel;
  }

  if (!CGxDevice::DeviceCreate(windowProc, format)) {
    goto finallylabel;
  }

  return TRUE;

finallylabel:
  DeviceDestroy();
  return FALSE;
}

BOOL CGxDeviceD3d::DeviceCreate(UINT_PTR hwnd, const CGxFormat &format) {
  m_ownhwnd = 0;
  CGxDevice::DeviceCreate(hwnd, format);
  m_hwnd = (HWND)hwnd;
  ASSERT(!"FIX ME");
  if (!ICreateD3d()) {
    goto finallylabel;
  }

  return TRUE;

finallylabel:
  DeviceDestroy();
  return FALSE;
}

void CGxDeviceD3d::DeviceDestroy() {
  CGxDevice::DeviceDestroy();
  IDestroyD3d();
  if (m_hwnd && m_ownhwnd) {
    WindowDestroy(m_hwnd);
  }
  if (m_hwndClass) {
    WindowClassDestroy(m_hwndClass);
  }
}

BOOL CGxDeviceD3d::DeviceSetFormat(const CGxFormat &format) {
  ASSERT(m_ownhwnd);
  Log("CGxDeviceD3d::DeviceSetFormat():");
  Log(format);

  IDestroyD3dDevice();
  WindowDestroy(m_hwnd);
  m_hwnd = WindowCreate(this, format);
  if (!m_hwnd) {
    goto finallylabel;
  }

  if (!ICreateD3dDevice(format)) {
    goto finallylabel;
  }

  if (!CGxDevice::DeviceSetFormat(format)) {
    goto finallylabel;
  }

  m_context = TRUE;
  return TRUE;

finallylabel:
  Log("CGxDeviceD3d::DeviceSetFormat(): unable to set format!");
  IDestroyD3dDevice();
  WindowDestroy(m_hwnd);
  return FALSE;
}

void CGxDeviceD3d::DeviceSetBaseMipLevel(UINT baseMipLevel) {
  CGxDevice::DeviceSetBaseMipLevel(baseMipLevel);
  ITexForceRecreation(1);
}

void CGxDeviceD3d::DeviceSetGamma(float gamma) {
  CGxDevice::DeviceSetGamma(gamma);

  if ((m_d3dCaps.Caps2 & 0x00020000) && !IDevIsWindowed()) {
    m_d3dDevice->SetGammaRamp(0, 0, (const D3DGAMMARAMP *)&m_gammaRamp);
  }
}

void CGxDeviceD3d::DeviceSetGamma(const CGxGammaRamp &ramp) {
  CGxDevice::DeviceSetGamma(ramp);

  if ((m_d3dCaps.Caps2 & 0x00020000) && !IDevIsWindowed()) {
    m_d3dDevice->SetGammaRamp(0, 0, (const D3DGAMMARAMP *)&m_gammaRamp);
  }
}

void CGxDeviceD3d::DeviceSetTextureQuality(int force32) {
  CGxDevice::DeviceSetTextureQuality(force32);
  ITexForceRecreation(1);
}

DWORD_PTR CGxDeviceD3d::DeviceWindow() {
  return (DWORD_PTR)m_hwnd;
}

void CGxDeviceD3d::DeviceReadPixels(NTempest::CiRect &rect, TSGrowableArray<NTempest::CImVector> &pixels) {
  int                width;
  IDirect3DSurface9 *bb;

  ClampRectToWindow(rect);

  width = rect.r - rect.l;
  int height = rect.b - rect.t;
  pixels.SetCount(height * width);

  if (m_d3dDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb) >= 0) {
    _D3DSURFACE_DESC desc;
    bb->GetDesc(&desc);

    _D3DLOCKED_RECT r;
    if (bb->LockRect(&r, 0, D3DLOCK_READONLY | D3DLOCK_NOSYSLOCK) >= 0) {
      switch (desc.Format) {
        case D3DFMT_A8R8G8B8:
        case D3DFMT_X8R8G8B8: {
          BYTE *dst = (BYTE *)pixels.Ptr();
          for (int y = height; y; --y) {
            memcpy(dst, r.pBits, width * sizeof(NTempest::CImVector));
            r.pBits = (BYTE *)r.pBits + r.Pitch;
            dst += width * sizeof(NTempest::CImVector);
          }
          break;
        }

        case D3DFMT_R5G6B5: {
          BYTE *dst = (BYTE *)pixels.Ptr();
          for (int y = height; y; --y) {
            WORD *src = (WORD *)r.pBits;
            for (int x = width; x; --x) {
              dst[3] = 0xFF;
              dst[2] = (*src >> 8) & 0xF8;
              dst[1] = (*src >> 3) & 0xFC;
              dst[0] = *src << 3;
              dst += 4;
              ++src;
            }
            r.pBits = (BYTE *)r.pBits + r.Pitch;
          }
          break;
        }

        case D3DFMT_X1R5G5B5:
        case D3DFMT_A1R5G5B5: {
          BYTE *dst = (BYTE *)pixels.Ptr();
          for (int y = height; y; --y) {
            WORD *src = (WORD *)r.pBits;
            for (int x = width; x; --x) {
              dst[3] = 0xFF;
              dst[2] = (*src >> 7) & 0xF8;
              dst[1] = (*src >> 2) & 0xF8;
              dst[0] = *src << 3;
              dst += 4;
              ++src;
            }
            r.pBits = (BYTE *)r.pBits + r.Pitch;
          }
          break;
        }

        default:
          memset(pixels.Ptr(), 0xFF, height * width * sizeof(NTempest::CImVector));
          break;
      }

      bb->UnlockRect();
    }

    bb->Release();
  }
}

void CGxDeviceD3d::DeviceReadDepths(NTempest::CiRect &rect, TSGrowableArray<float> &depths) {
  ClampRectToWindow(rect);
  depths.SetCount((rect.b - rect.t) * (rect.r - rect.l));
  ASSERT(!"CGxDeviceD3d::DeviceReadDepth() not coded");
  memset(depths.Ptr(), 0, depths.Count() * sizeof(float));
}

void CGxDeviceD3d::DeviceWM(EGxWM wm, LONG_PTR param1, LONG_PTR param2) {
  const NTempest::CRect &rect = *(const NTempest::CRect *)param1;

  switch (wm) {
    case GxWM_Size:
      if (param2 == 1 || param2 == 2) {
        m_windowVisible = FALSE;
        m_context = FALSE;
      } else {
        m_windowVisible = TRUE;
        m_d3dNeedsReset = TRUE;
        DeviceSetDefWindow(rect);
      }
      break;

    case GxWM_DisplayChange:
      if (m_windowVisible) {
        m_d3dNeedsReset = TRUE;
        DeviceSetDefWindow(rect);
      }
      break;
  }
}

void CGxDeviceD3d::DeviceSetRenderTarget(EGxBuffer buffer, CGxTex *gxTex, UINT plane) {
  TextureTarget &target = m_textureTarget[buffer];
  if (target.m_texture == gxTex && target.m_plane == plane) {
    return;
  }

  CGxDevice::DeviceSetRenderTarget(buffer, gxTex, plane);

  if (target.m_apiSpecific) {
    ((IDirect3DSurface9 *)target.m_apiSpecific)->Release();
    target.m_apiSpecific = NULL;
  }

  if (gxTex) {
    ASSERT(gxTex->m_apiSpecificData);

    if (gxTex->m_target == GxTex_CubeMap) {
      ((IDirect3DCubeTexture9 *)gxTex->m_apiSpecificData)
          ->GetCubeMapSurface(s_d3dCubeMapFaces[plane], 0, (IDirect3DSurface9 **)&target.m_apiSpecific);
    } else {
      ((IDirect3DTexture9 *)gxTex->m_apiSpecificData)->GetSurfaceLevel(0, (IDirect3DSurface9 **)&target.m_apiSpecific);
    }
  }

  IDirect3DSurface9 *colorSurface = m_defColorSurface;
  if (m_textureTarget[GxBuffers_Color].m_apiSpecific || m_textureTarget[GxBuffers_Depth].m_apiSpecific) {
    colorSurface = (IDirect3DSurface9 *)m_textureTarget[GxBuffers_Color].m_apiSpecific;
  }
  m_d3dDevice->SetRenderTarget(0, colorSurface);

  XformSetViewport(m_viewport.x.l, m_viewport.x.h, m_viewport.y.l, m_viewport.y.h, m_viewport.z.l, m_viewport.z.h);
}

void CGxDeviceD3d::DeviceOverride(EGxOverride override, DWORD value) {
  CGxDevice::DeviceOverride(override, value);

  if (override == GxOverride_PixelShader) {
    ASSERT(value >= CGxPixelShader::Target_ps_1_1 && value <= CGxPixelShader::Target_ps_2_0);
    m_caps.m_pixelShaderTarget = (CGxPixelShader::Target)value;
  }
}
