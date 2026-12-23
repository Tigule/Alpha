#include "CGxDeviceD3d.h"

static const float   MaxLightRange = 10000.0f;
static const float   oo255 = 1.0f / 255.0f;
static _D3DLIGHT9    d3dLight;
static _D3DMATERIAL9 mat;

static _D3DBLEND             s_srcBlend[] = {D3DBLEND_ONE,       D3DBLEND_ONE,       D3DBLEND_SRCALPHA,  D3DBLEND_SRCALPHA,
                                             D3DBLEND_DESTCOLOR, D3DBLEND_DESTCOLOR, D3DBLEND_DESTCOLOR, D3DBLEND_INVSRCALPHA};
static _D3DBLEND             s_dstBlend[] = {D3DBLEND_ZERO, D3DBLEND_ZERO,     D3DBLEND_INVSRCALPHA, D3DBLEND_ONE,
                                             D3DBLEND_ZERO, D3DBLEND_SRCCOLOR, D3DBLEND_ONE,         D3DBLEND_ONE};
static _D3DTEXTUREFILTERTYPE s_filterModes[][3] = {
    { D3DTEXF_POINT,       D3DTEXF_POINT,   D3DTEXF_NONE},
    {D3DTEXF_LINEAR,      D3DTEXF_LINEAR,   D3DTEXF_NONE},
    {D3DTEXF_LINEAR,      D3DTEXF_LINEAR,  D3DTEXF_POINT},
    {D3DTEXF_LINEAR,      D3DTEXF_LINEAR, D3DTEXF_LINEAR},
    {D3DTEXF_LINEAR, D3DTEXF_ANISOTROPIC, D3DTEXF_LINEAR}
};
static _D3DTEXTUREADDRESS s_wrapModes[] = {D3DTADDRESS_CLAMP, D3DTADDRESS_WRAP};
static _D3DTEXTUREOP      s_texColorOps[] = {D3DTOP_SELECTARG1, D3DTOP_MODULATE, D3DTOP_BLENDTEXTUREALPHA, D3DTOP_ADD, D3DTOP_MODULATE2X};
static _D3DTEXTUREOP      s_texAlphaOps[] = {D3DTOP_SELECTARG1, D3DTOP_MODULATE, D3DTOP_SELECTARG2, D3DTOP_ADD, D3DTOP_MODULATE2X};
static _D3DFOGMODE           s_fogStyle[] = {D3DFOG_LINEAR, D3DFOG_EXP, D3DFOG_EXP2};
static _D3DCMPFUNC           s_cmpFunc[] = {D3DCMP_LESSEQUAL, D3DCMP_EQUAL, D3DCMP_GREATEREQUAL};
static _D3DCULL              s_cullmode[] = {D3DCULL_NONE, D3DCULL_CW};

static void SetD3dColor(_D3DCOLORVALUE &dst, const NTempest::CImVector &src, float scale);

static void SetD3dColor(_D3DCOLORVALUE &dst, const NTempest::CImVector &src, float scale) {
  dst.r = src.r * scale;
  dst.g = src.g * scale;
  dst.b = src.b * scale;
  dst.a = src.a * scale;
}

inline UINT CGxDeviceD3d::StateD3dLight::CalcChkSum(const _D3DLIGHT9 &light) {
  const DWORD *data = (const DWORD *)&light;
  UINT         count = sizeof(light) / sizeof(DWORD);
  UINT         chkSum = 0;

  while (count) {
    chkSum += (--count ^ *data++);
  }

  return chkSum;
}

inline int CGxDeviceD3d::StateD3dLight::operator!=(const _D3DLIGHT9 &light) {
  return chkSum != CalcChkSum(light);
}

void CGxDeviceD3d::IStateSync() {
  IStateSyncLights();
  IStateSyncEnables();
  IStateSyncMaterial();
  IRsSync(0);
  IStateSyncTransforms();

  if ((rand() & 0xFFF) != 0 || m_d3dDevice->TestCooperativeLevel() != 0) {
    return;
  }

  DWORD numPasses;
  long  result = m_d3dDevice->ValidateDevice(&numPasses);
  if (result == 0 && numPasses == 1) {
    return;
  }

  DbgPrintf("Gx: (WARN): Unsupported pipeline config expect graphical goo\n");

  switch (result) {
    case E_FAIL:
      break;
    case D3DERR_WRONGTEXTUREFORMAT:
      DbgPrintf("\tThe pixel format of the texture surface is not valid.\n");
      break;
    case D3DERR_UNSUPPORTEDCOLOROPERATION:
      DbgPrintf("\tThe device does not support a specified texture-blending operation for color values.\n");
      break;
    case D3DERR_UNSUPPORTEDCOLORARG:
      DbgPrintf("\tThe device does not support a specified texture-blending argument for color values.\n");
      break;
    case D3DERR_UNSUPPORTEDALPHAOPERATION:
      DbgPrintf("\tThe device does not support a specified texture-blending operation for the alpha channel.\n");
      break;
    case D3DERR_UNSUPPORTEDALPHAARG:
      DbgPrintf("\tThe device does not support a specified texture-blending argument for the alpha channel.\n");
      break;
    case D3DERR_TOOMANYOPERATIONS:
      DbgPrintf("\tThe application is requesting more texture-filtering operations than the device supports.\n");
      break;
    case D3DERR_CONFLICTINGTEXTUREFILTER:
      DbgPrintf("\tThe current texture filters cannot be used together.\n");
      break;
    case D3DERR_DEVICELOST:
      DbgPrintf("\tThe device has been lost but cannot be reset at this time. Therefore, rendering is not possible.\n");
      break;
    case D3DERR_DRIVERINTERNALERROR:
      DbgPrintf(
          "\tInternal driver error. Applications should generally shut down when receiving this error. For more information, see Driver Internal "
          "Errors.\n"
      );
      break;
    case D3DERR_UNSUPPORTEDFACTORVALUE:
      DbgPrintf("\tThe device does not support the specified texture factor value.\n");
      break;
    case D3DERR_UNSUPPORTEDTEXTUREFILTER:
      DbgPrintf("\tThe device does not support the specified texture filter.\n");
      break;
    default:
      DbgPrintf("\tUnknown\n");
      break;
  }
}

void CGxDeviceD3d::IStateSyncLights() {
  for (UINT whichLight = 0; whichLight != 8; ++whichLight) {
    CGxLight &light = m_appState.m_lights[whichLight];

    d3dLight.Type = light.m_isOmni ? D3DLIGHT_POINT : D3DLIGHT_DIRECTIONAL;
    SetD3dColor(d3dLight.Diffuse, light.m_dirColor, oo255 * light.m_dirIntensity);
    SetD3dColor(d3dLight.Ambient, light.m_ambColor, oo255 * light.m_ambIntensity);
    SetD3dColor(d3dLight.Specular, light.m_specColor, oo255 * light.m_specIntensity);

    if (light.m_isOmni) {
      NTempest::C3Vector tmp(light.m_dir.x, light.m_dir.y, light.m_dir.z);
      d3dLight.Position.x = tmp.x;
      d3dLight.Position.y = tmp.y;
      d3dLight.Position.z = tmp.z;
    } else {
      NTempest::C3Vector tmp(light.m_dir.x, light.m_dir.y, light.m_dir.z);
      if (NTempest::CMath::fnotequal_(tmp.SquaredMag(), 1.0f)) {
        tmp.Normalize();
      }
      d3dLight.Direction.x = tmp.x;
      d3dLight.Direction.y = tmp.y;
      d3dLight.Direction.z = tmp.z;
    }

    d3dLight.Range = MaxLightRange;
    d3dLight.Falloff = 1.0f;
    d3dLight.Attenuation0 = light.m_constantAttenuation;
    d3dLight.Attenuation1 = light.m_linearAttenuation;
    d3dLight.Attenuation2 = light.m_quadraticAttenuation;

    ISetLight(whichLight, d3dLight, light.m_enabled);
    m_hwState.m_lights[whichLight] = light;
  }
}

void CGxDeviceD3d::IStateSyncEnables() {
  DWORD app = m_appState.m_masterEnables;
  DWORD hw = m_hwState.m_masterEnables;

  if (app != hw) {
    int enable;
    if (NeedsUpdate(app, hw, 0, 0, 8, enable)) {
      m_d3dDevice->SetRenderState(D3DRS_FILLMODE, (enable != 0) + 2);
    }

    m_hwState.m_masterEnables = m_appState.m_masterEnables;
  }
}

void CGxDeviceD3d::IStateSyncMaterial() {
  switch (m_vertexBufferFormat) {
    case GxVBF_PN:
    case GxVBF_PNT0:
    case GxVBF_PNT0T1:
      DsSet(Ds_DiffuseMaterialSource, 0);
      DsSet(Ds_AmbientMaterialSource, 0);
      break;
    case GxVBF_PNC:
    case GxVBF_PNCT0:
    case GxVBF_PNCT0T1:
    case GxVBF_PCT0:
    case GxVBF_PC:
    case GxVBF_PT0T1:
      DsSet(Ds_DiffuseMaterialSource, 1);
      DsSet(Ds_AmbientMaterialSource, 1);
      break;
    default:
      ASSERT(0);
      break;
  }
}

void CGxDeviceD3d::IStateSyncTransforms() {
  if (m_xforms[GxXform_World].m_dirty) {
    IXformSetWorld();
  }

  for (UINT tmu = 0; tmu < m_caps.m_numTmus; ++tmu) {
    int texture;
    RsGet((EGxRenderState)(GxRs_Texture0 + tmu), texture);
    if (texture && (m_xforms[tmu].m_dirty || m_texGen[tmu].m_dirty)) {
      IXformSetTex(tmu);
    }
  }
}

void CGxDeviceD3d::IStateSetD3DDefaults() {
  m_d3dDevice->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
  m_d3dDevice->SetRenderState(D3DRS_LOCALVIEWER, TRUE);
  m_d3dDevice->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);

  for (UINT whichLight = 0; whichLight != 8; ++whichLight) {
    CGxLight  &light = m_hwState.m_lights[whichLight];
    _D3DLIGHT9 d3dLight;
    memset(&d3dLight, 0, sizeof(d3dLight));

    d3dLight.Type = light.m_isOmni ? D3DLIGHT_POINT : D3DLIGHT_DIRECTIONAL;
    SetD3dColor(d3dLight.Diffuse, light.m_dirColor, oo255 * light.m_dirIntensity);
    SetD3dColor(d3dLight.Ambient, light.m_ambColor, oo255 * light.m_ambIntensity);
    SetD3dColor(d3dLight.Specular, light.m_specColor, oo255 * light.m_specIntensity);

    if (light.m_isOmni) {
      NTempest::C3Vector tmp(light.m_dir.x, light.m_dir.y, light.m_dir.z);
      d3dLight.Position.x = tmp.x;
      d3dLight.Position.y = tmp.y;
      d3dLight.Position.z = tmp.z;
    } else {
      NTempest::C3Vector tmp(light.m_dir.x, light.m_dir.y, light.m_dir.z);
      tmp.Normalize();
      d3dLight.Direction.x = tmp.x;
      d3dLight.Direction.y = tmp.y;
      d3dLight.Direction.z = tmp.z;
    }

    d3dLight.Range = MaxLightRange;
    d3dLight.Falloff = 1.0f;
    d3dLight.Attenuation0 = 1.0f;
    d3dLight.Attenuation1 = m_hwState.m_lightLinearFalloff;
    d3dLight.Attenuation2 = m_hwState.m_lightQuadraticFalloff;

    ISetLight(whichLight, d3dLight, light.m_enabled);
    m_hwState.m_lightsDirty[whichLight] = 1;
  }

  IForceLights();
  IRsForceUpdate();
  IRsSync(0);

  if (SUCCEEDED(m_d3dDevice->GetRenderTarget(0, &m_defColorSurface)) && SUCCEEDED(m_d3dDevice->GetDepthStencilSurface(&m_defDepthSurface))) {
    ISceneBegin(3);
  }
}

void CGxDeviceD3d::ISetLight(DWORD which, const _D3DLIGHT9 &value, int enabled) {
  StateD3dLight &state = m_d3dStatesLight[which];
  int            force = state.which == (DWORD)-1;

  if (force || state != value) {
    m_d3dDevice->SetLight(which, &value);
    state.val = value;
    state.chkSum = state.CalcChkSum(state.val);
  }

  if (force || state.enabled != enabled) {
    m_d3dDevice->LightEnable(which, enabled);
    state.enabled = enabled;
  }

  state.which = which;
}

void CGxDeviceD3d::IForceLights() {
  for (UINT i = 0; i < 8; ++i) {
    StateD3dLight &state = m_d3dStatesLight[i];
    if (state.which != (DWORD)-1) {
      m_d3dDevice->SetLight(state.which, &state.val);
      m_d3dDevice->LightEnable(state.which, state.enabled);
    }
  }
}

void CGxDeviceD3d::DsSet(EDeviceState state, DWORD val) {
  ASSERT(state < DeviceStates_Last);
  if (DsGet(state) == val) {
    return;
  }

  switch (state) {
    case Ds_SrcBlend:
      m_d3dDevice->SetRenderState(D3DRS_SRCBLEND, val);
      break;
    case Ds_DstBlend:
      m_d3dDevice->SetRenderState(D3DRS_DESTBLEND, val);
      break;
    case Ds_TssMagFilter0:
    case Ds_TssMagFilter1:
    case Ds_TssMagFilter2:
    case Ds_TssMagFilter3:
      m_d3dDevice->SetSamplerState(state - Ds_TssMagFilter0, D3DSAMP_MAGFILTER, val);
      break;
    case Ds_TssMinFilter0:
    case Ds_TssMinFilter1:
    case Ds_TssMinFilter2:
    case Ds_TssMinFilter3:
      m_d3dDevice->SetSamplerState(state - Ds_TssMinFilter0, D3DSAMP_MINFILTER, val);
      break;
    case Ds_TssMipFilter0:
    case Ds_TssMipFilter1:
    case Ds_TssMipFilter2:
    case Ds_TssMipFilter3:
      m_d3dDevice->SetSamplerState(state - Ds_TssMipFilter0, D3DSAMP_MIPFILTER, val);
      break;
    case Ds_TssWrapU0:
    case Ds_TssWrapU1:
    case Ds_TssWrapU2:
    case Ds_TssWrapU3:
      m_d3dDevice->SetSamplerState(state - Ds_TssWrapU0, D3DSAMP_ADDRESSU, val);
      break;
    case Ds_TssWrapV0:
    case Ds_TssWrapV1:
    case Ds_TssWrapV2:
    case Ds_TssWrapV3:
      m_d3dDevice->SetSamplerState(state - Ds_TssWrapV0, D3DSAMP_ADDRESSV, val);
      break;
    case Ds_TssTTF0:
    case Ds_TssTTF1:
    case Ds_TssTTF2:
    case Ds_TssTTF3:
      m_d3dDevice->SetTextureStageState(state - Ds_TssTTF0, D3DTSS_TEXTURETRANSFORMFLAGS, val);
      break;
    case Ds_TssMaxAnisotropy0:
    case Ds_TssMaxAnisotropy1:
    case Ds_TssMaxAnisotropy2:
    case Ds_TssMaxAnisotropy3:
      m_d3dDevice->SetSamplerState(state - Ds_TssMaxAnisotropy0, D3DSAMP_MAXANISOTROPY, val);
      break;
    case Ds_DiffuseMaterialSource:
      m_d3dDevice->SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, val);
      break;
    case Ds_AmbientMaterialSource:
      m_d3dDevice->SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, val);
      break;
    case Ds_AlphaBlendEnable:
      m_d3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, val);
      break;
    case Ds_AlphaTestEnable:
      m_d3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, val);
      break;
    default:
      ASSERT(0);
      break;
  }

  m_deviceState[state] = val;
}

void CGxDeviceD3d::ISetTexture(UINT tmu, CGxTex *tex) {
  if (tmu >= m_caps.m_numTmus) {
    return;
  }

  if (tex) {
    ASSERT(!(tex->m_flags.m_renderTarget && tex->m_needsUpdate));
    ITexBind(tex);
    ITexMarkAsUpdated(tex);
    HRESULT res = m_d3dDevice->SetTexture(tmu, (IDirect3DBaseTexture9 *)tex->m_apiSpecificData);
    ASSERT(res == ((HRESULT)0x00000000L));

    const _D3DTEXTUREFILTERTYPE *filter = s_filterModes[tex->m_flags.m_filter];

    DsSet((EDeviceState)(Ds_TssMagFilter0 + tmu), filter[0]);
    DsSet((EDeviceState)(Ds_TssMinFilter0 + tmu), filter[1]);
    DsSet((EDeviceState)(Ds_TssMipFilter0 + tmu), filter[2]);
    DsSet((EDeviceState)(Ds_TssWrapU0 + tmu), s_wrapModes[tex->m_flags.m_wrapU]);
    DsSet((EDeviceState)(Ds_TssWrapV0 + tmu), s_wrapModes[tex->m_flags.m_wrapV]);
    DsSet((EDeviceState)(Ds_TssMaxAnisotropy0 + tmu), tex->m_flags.m_maxAnisotropy);

    if (!m_texEnable[tmu]) {
      m_texEnable[tmu] = 1;
      ISetTexBlend(tmu, (EGxTexBlend)(*(UINT *)&mAppRenderStates[GxRs_TexBlend0 + tmu].mValue));
      mAppRenderStates[GxRs_TexBlend0 + tmu].mDirty = 0;
    }
  } else {
    m_d3dDevice->SetTexture(tmu, 0);
    if (m_texEnable[tmu]) {
      m_texEnable[tmu] = 0;
      m_d3dDevice->SetTextureStageState(tmu, D3DTSS_COLOROP, D3DTOP_DISABLE);
      m_d3dDevice->SetTextureStageState(tmu, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    }
  }
}

void CGxDeviceD3d::ISetTexGen(UINT tmu, EGxTexGen texGen) {
  if (tmu >= m_caps.m_numTmus) {
    return;
  }

  switch (texGen) {
    case GxTexGen_Disable:
      m_d3dDevice->SetTextureStageState(tmu, D3DTSS_TEXCOORDINDEX, tmu);
      m_texGen[tmu].Identity();
      return;
    case GxTexGen_ViewReflection:
    case GxTexGen_SphereMap:
      m_d3dDevice->SetTextureStageState(tmu, D3DTSS_TEXCOORDINDEX, tmu | 0x30000);
      break;
    case GxTexGen_Object:
    case GxTexGen_World:
    case GxTexGen_View:
      m_d3dDevice->SetTextureStageState(tmu, D3DTSS_TEXCOORDINDEX, tmu | 0x20000);
      break;
    case GxTexGen_ViewNormal:
      m_d3dDevice->SetTextureStageState(tmu, D3DTSS_TEXCOORDINDEX, tmu | 0x10000);
      m_texGen[tmu].Identity();
      return;
    default:
      ASSERT(0);
      break;
  }

  switch (texGen) {
    case GxTexGen_SphereMap: {
      NTempest::C44Matrix mat;
      mat.a0 = 0.5f;
      mat.b1 = 0.5f;
      mat.d0 = 0.5f;
      mat.d1 = 0.5f;
      m_texGen[tmu].Top() = mat;
      break;
    }
    case GxTexGen_Object:
    case GxTexGen_World: {
      NTempest::C44Matrix texMat = m_xforms[GxXform_View].TopConst();
      float tmp;
      tmp = texMat.a1;
      texMat.a1 = texMat.b0;
      texMat.b0 = tmp;
      tmp = texMat.a2;
      texMat.a2 = texMat.c0;
      texMat.c0 = tmp;
      tmp = texMat.b2;
      texMat.b2 = texMat.c1;
      texMat.c1 = tmp;
      texMat.d0 *= -1.0f;
      texMat.d1 *= -1.0f;
      texMat.d2 *= -1.0f;
      if (texGen == GxTexGen_Object) {
        texMat = texMat * m_xforms[GxXform_World].TopConst().Inverse();
      }
      m_texGen[tmu].Top() = texMat;
      break;
    }
    default:
      m_texGen[tmu].Identity();
      break;
  }
}

void CGxDeviceD3d::ISetTexLodBias(UINT tmu, float bias) {
  if (m_caps.m_mipMapLodBias && tmu < m_caps.m_numTmus) {
    m_d3dDevice->SetSamplerState(tmu, D3DSAMP_MIPMAPLODBIAS, *(UINT *)&bias);
  }
}

void CGxDeviceD3d::ISetTexBlend(UINT tmu, EGxTexBlend blend) {
  if (tmu < m_caps.m_numTmus && m_texEnable[tmu]) {
    m_d3dDevice->SetTextureStageState(tmu, D3DTSS_COLOROP, s_texColorOps[blend]);
    m_d3dDevice->SetTextureStageState(tmu, D3DTSS_ALPHAOP, s_texAlphaOps[blend]);
  }
}

void CGxDeviceD3d::IRsSendToHw(EGxRenderState which) {
  CGxAppRenderState &state = mAppRenderStates[which];
  int                intVal;

  intVal = 0;

  switch (which) {
    case GxRs_PolygonOffset:
      if (m_caps.m_depthBias) {
        m_d3dDevice->SetRenderState(D3DRS_DEPTHBIAS, state.mValue.GetAsFloat() * 16.0f);
      }
      break;
    case GxRs_MatDiffuse:
    case GxRs_MatEmissive:
    case GxRs_MatSpecular:
    case GxRs_MatSpecularExp:
      SetD3dColor(mat.Diffuse, mAppRenderStates[GxRs_MatDiffuse].mValue.GetAsCArgb(), oo255);
      SetD3dColor(mat.Emissive, mAppRenderStates[GxRs_MatEmissive].mValue.GetAsCArgb(), oo255);
      SetD3dColor(mat.Specular, mAppRenderStates[GxRs_MatSpecular].mValue.GetAsCArgb(), oo255);
      mat.Ambient = mat.Diffuse;
      mat.Power = mAppRenderStates[GxRs_MatSpecularExp].mValue.GetAsFloat();
      m_d3dDevice->SetMaterial(&mat);
      mAppRenderStates[GxRs_MatDiffuse].mDirty = 0;
      mAppRenderStates[GxRs_MatEmissive].mDirty = 0;
      mAppRenderStates[GxRs_MatSpecular].mDirty = 0;
      mAppRenderStates[GxRs_MatSpecularExp].mDirty = 0;
      break;
    case GxRs_NormalizeNormals:
      m_d3dDevice->SetRenderState(D3DRS_NORMALIZENORMALS, state.mValue.GetAsInt() != 0);
      break;
    case GxRs_SceneAmbient:
      m_d3dDevice->SetRenderState(D3DRS_AMBIENT, *state.mValue.GetAsCArgb().IV_());
      break;
    case GxRs_Blend:
      intVal = state.mValue.GetAsInt();
      if (intVal == GxBlend_Opaque || intVal == GxBlend_AlphaKey) {
        DsSet(Ds_AlphaBlendEnable, 0);
      } else {
        DsSet(Ds_AlphaBlendEnable, 1);
        DsSet(Ds_SrcBlend, s_srcBlend[intVal]);
        DsSet(Ds_DstBlend, s_dstBlend[intVal]);
      }
      break;
    case GxRs_AlphaRef:
      intVal = state.mValue.GetAsInt();
      if (intVal > 0) {
        m_d3dDevice->SetRenderState(D3DRS_ALPHAREF, state.mValue.GetAsInt());
        DsSet(Ds_AlphaTestEnable, 1);
      } else {
        DsSet(Ds_AlphaTestEnable, 0);
      }
      break;
    case GxRs_FogStyle:
      if ((m_d3dCaps.RasterCaps & D3DPRASTERCAPS_FOGTABLE) && (m_d3dCaps.RasterCaps & D3DPRASTERCAPS_WFOG)) {
        m_d3dDevice->SetRenderState(D3DRS_FOGTABLEMODE, s_fogStyle[state.mValue.GetAsInt()]);
      } else {
        m_d3dDevice->SetRenderState(D3DRS_FOGVERTEXMODE, s_fogStyle[state.mValue.GetAsInt()]);
      }
      break;
    case GxRs_FogStart:
      m_d3dDevice->SetRenderState(D3DRS_FOGSTART, state.mValue.GetAsInt());
      break;
    case GxRs_FogEnd:
      m_d3dDevice->SetRenderState(D3DRS_FOGEND, state.mValue.GetAsInt());
      break;
    case GxRs_FogDensity:
      m_d3dDevice->SetRenderState(D3DRS_FOGDENSITY, state.mValue.GetAsInt());
      break;
    case GxRs_FogColor:
      m_d3dDevice->SetRenderState(D3DRS_FOGCOLOR, *state.mValue.GetAsCArgb().IV_());
      break;
    case GxRs_Lighting:
      if (m_appState.m_masterEnables & 1) {
        intVal = state.mValue.GetAsInt() != 0;
      }
      m_d3dDevice->SetRenderState(D3DRS_LIGHTING, intVal);
      break;
    case GxRs_Fog:
      if (m_appState.m_masterEnables & 2) {
        intVal = state.mValue.GetAsInt() != 0;
      }
      m_d3dDevice->SetRenderState(D3DRS_FOGENABLE, intVal);
      break;
    case GxRs_DepthTest:
    case GxRs_DepthFunc: {
      DWORD              enabled = m_appState.m_masterEnables & 4;
      CGxAppRenderState &depthTest = mAppRenderStates[GxRs_DepthTest];
      if (enabled && depthTest.mValue.GetAsInt()) {
        m_d3dDevice->SetRenderState(D3DRS_ZFUNC, s_cmpFunc[mAppRenderStates[GxRs_DepthFunc].mValue.GetAsInt()]);
      } else {
        m_d3dDevice->SetRenderState(D3DRS_ZFUNC, D3DCMP_ALWAYS);
      }
      mAppRenderStates[GxRs_DepthTest].mDirty = 0;
      mAppRenderStates[GxRs_DepthFunc].mDirty = 0;
      break;
    }
    case GxRs_DepthWrite:
      if (m_appState.m_masterEnables & 8) {
        intVal = state.mValue.GetAsInt() != 0;
      }
      m_d3dDevice->SetRenderState(D3DRS_ZWRITEENABLE, intVal);
      break;
    case GxRs_Culling:
      if (m_appState.m_masterEnables & 0x10) {
        intVal = state.mValue.GetAsInt() != 0;
      }
      m_d3dDevice->SetRenderState(D3DRS_CULLMODE, s_cullmode[intVal]);
      break;
    case GxRs_Texture0: ISetTexture(0, (CGxTex *)state.mValue.GetAsPointer()); break;
    case GxRs_Texture1: ISetTexture(1, (CGxTex *)state.mValue.GetAsPointer()); break;
    case GxRs_Texture2: ISetTexture(2, (CGxTex *)state.mValue.GetAsPointer()); break;
    case GxRs_Texture3: ISetTexture(3, (CGxTex *)state.mValue.GetAsPointer()); break;
    case GxRs_TexBlend0: ISetTexBlend(0, (EGxTexBlend)state.mValue.GetAsInt()); break;
    case GxRs_TexBlend1: ISetTexBlend(1, (EGxTexBlend)state.mValue.GetAsInt()); break;
    case GxRs_TexBlend2: ISetTexBlend(2, (EGxTexBlend)state.mValue.GetAsInt()); break;
    case GxRs_TexBlend3: ISetTexBlend(3, (EGxTexBlend)state.mValue.GetAsInt()); break;
    case GxRs_TexGen0: ISetTexGen(0, (EGxTexGen)state.mValue.GetAsInt()); break;
    case GxRs_TexGen1: ISetTexGen(1, (EGxTexGen)state.mValue.GetAsInt()); break;
    case GxRs_TexGen2: ISetTexGen(2, (EGxTexGen)state.mValue.GetAsInt()); break;
    case GxRs_TexGen3: ISetTexGen(3, (EGxTexGen)state.mValue.GetAsInt()); break;
    case GxRs_TexLodBias0: ISetTexLodBias(0, state.mValue.GetAsFloat()); break;
    case GxRs_TexLodBias1: ISetTexLodBias(1, state.mValue.GetAsFloat()); break;
    case GxRs_TexLodBias2: ISetTexLodBias(2, state.mValue.GetAsFloat()); break;
    case GxRs_TexLodBias3: ISetTexLodBias(3, state.mValue.GetAsFloat()); break;
    case GxRs_TextureShader0:
    case GxRs_TextureShader1:
    case GxRs_TextureShader2:
    case GxRs_TextureShader3:
      return;
    case GxRs_PixelShader:
      IBindPixelShader((CGxPixelShader *)state.mValue.GetAsPointer());
      break;
    case GxRs_VertexShader:
      IBindVertexShader((CGxVertexShader *)state.mValue.GetAsPointer());
      break;
    default:
      ASSERT(0);
      break;
  }
}
